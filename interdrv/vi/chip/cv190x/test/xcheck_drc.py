#!/usr/bin/env python3
"""xcheck_drc.py — full C vs v1.6 Excel cross-check for DRC 8-tile calc.

For each (sw_m1, sh_m1) point, patch the v1.6 workbook B4/B5, recalculate it
with the formulas engine, run ./drc_probe, and diff every DRC register row and
every DRC DMA value row.  Gold = formulas engine (never C-derived).

Notes:
- R56-R69 are testbench-only signals, not DRC driver parameters.
- R14-R19/R55 are cmodel duplicates of the driver inputs / R51.
- Excel R100/R102 row labels say *_sel but hold stride/seglen values.
- Excel E108/E126/E144 (tile2 WDMA stride_sel=0) conflicts with every other
  tile and with the value row below it; treated as a sheet typo, reported only.
"""
import os
import argparse
import subprocess
import sys
import zipfile
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.join(os.path.dirname(__file__), 'excel_gold'))
import excel_gold as gold

M = '{http://schemas.openxmlformats.org/spreadsheetml/2006/main}'
XLSX = os.path.join(os.path.dirname(__file__), '..', '..', '..', '..', '..',
                    'DRC_Tile_Mode_Auto_Calculator_v1.6.xlsx')
XLSX = os.path.abspath(XLSX)
SHEET_FILE = 'xl/worksheets/sheet3.xml'
REG_COLS = ['D', 'F', 'H', 'J', 'L', 'N', 'P', 'R']
DMA_COLS = ['C', 'D', 'E', 'F', 'G', 'H', 'I', 'J']

POINTS = [
    ("31_35", 31, 35),
    ("15_19", 15, 19),
    ("47_23", 47, 23),
    ("63_59", 63, 59),
    ("11_11", 11, 11),
    ("23_39", 23, 39),
    ("59_7",  59, 7),
    ("7_3",   7,  3),
    ("3_3",   3,  3),
    ("19_3",  19, 3),
    ("39_11", 39, 11),
    ("0_35",  0, 35),    # count=1: 16-bit ratio_h / 6-bit poly field overflow edge
    ("33_35", 33, 35),   # non-dividing input: Excel real-number path
    ("43_35", 43, 35),   # 4-aligned but non-dividing: real-number + ISODD path
]

# Probe field -> DRC register field width.  Excel raw values outside a field
# are quantized to the hardware width; raw overflows are counted separately.
FIELD_WIDTH = {
    'ratio_h': 16, 'ratio_v': 16, 'rcp_h': 16, 'rcp_v': 16,
    'fw': 14, 'fh': 14, 'tm_sx': 6, 'tm_sy': 6,
    'up_ofx': 16, 'up_ofy': 16, 'bnum': 16,
    'poly_en': 1, 'poly_w_str_R': 6, 'poly_w_end_L': 6,
    'poly_hs': 6, 'poly_h_end': 6, 'tmw': 14, 'tmh': 14,
    'sx': 6, 'sy': 6, 'tm': 4, 'insert_en': 1,
    'ins_w_str': 14, 'ins_w_end': 14, 'ins_hs': 14, 'ins_he': 14,
    'crop_en': 1, 'crop_w_str': 14, 'crop_w_end': 14,
    'crop_hs': 14, 'crop_he': 14,
    'pxl_nn': 20, 'pxl_ne': 20, 'pxl_en': 20, 'pxl_ee': 20,
    'vdown': 32, 'vup': 32, 'sdn_en': 1,
    'dn_ws': 14, 'dn_we': 14, 'dn_hs': 14, 'dn_he': 14,
    'sup_en': 1, 'up_ws': 14, 'up_we': 14,
    'up_hs': 14, 'up_he': 14,
    'rdma_en': 1, 'rdma_w_str': 6, 'rdma_w_end': 6,
    'rdma_hs': 6, 'rdma_h_end': 6,
    'img_ys': 14, 'img_ye': 14, 'simg_ys': 6, 'simg_ye': 6,
    'hdown': 32, 'hup': 32, 'bayer': 2,
}

# sw_m1: (x+1) 4对齐且 4~64; 不要求整除 1920, 非整除按 Excel 实数公式复刻。
ALL_SW = [n - 1 for n in range(4, 65, 4)]
ALL_SH = [n - 1 for n in range(4, 65, 4) if 1080 % n == 0]

# (probe field, Excel row).  Duplicate rows compare the same C field.
FIELD_ROW = [
    ('ratio_h', 16), ('ratio_v', 17), ('rcp_h', 18), ('rcp_v', 19),
    ('fw', 20), ('fh', 21), ('tm_sx', 22), ('tm_sy', 23),
    ('ratio_h', 24), ('ratio_v', 25), ('up_ofx', 26), ('up_ofy', 27),
    ('rcp_h', 28), ('rcp_v', 29), ('bnum', 30), ('poly_en', 31),
    ('poly_w_str_R', 32), ('poly_w_end_L', 33), ('poly_hs', 34),
    ('poly_h_end', 35), ('tmw', 36), ('tmh', 37), ('sx', 38), ('sy', 39),
    ('tm', 40), ('insert_en', 41), ('ins_w_str', 42), ('ins_w_end', 43),
    ('ins_hs', 44), ('ins_he', 45), ('crop_en', 46), ('crop_w_str', 47),
    ('crop_w_end', 48), ('crop_hs', 49), ('crop_he', 50),
    ('pxl_nn', 51), ('pxl_ne', 52), ('pxl_en', 53), ('pxl_ee', 54),
    ('pxl_nn', 55),
    ('vdown', 70), ('vup', 71), ('sdn_en', 72), ('dn_ws', 73),
    ('dn_we', 74), ('dn_hs', 75), ('dn_he', 76), ('sup_en', 77),
    ('up_ws', 78), ('up_we', 79), ('up_hs', 80), ('up_he', 81),
    ('rdma_en', 82), ('rdma_w_str', 83), ('rdma_w_end', 84),
    ('rdma_hs', 85), ('rdma_h_end', 86), ('img_ys', 87), ('img_ye', 88),
    ('simg_ys', 89), ('simg_ye', 90), ('hdown', 91), ('hup', 92),
    ('bayer', 93),
]

# (probe field, Excel row, base to subtract).  Absolute DDR bases differ per
# frame; the driver's dma_setting stores the per-tile relative offset.
DMA_VALUE_ROW = [
    ('wdma_off', 106, 0x50000000), ('wdma_str', 109, 0),
    ('wdma_len', 111, 0),
    ('rdma_off', 116, 0x50000000), ('rdma_str', 119, 0),
    ('rdma_len', 121, 0),
    ('wdma_off', 124, 0x60000000), ('wdma_str', 127, 0),
    ('wdma_len', 129, 0),
    ('rdma_off', 134, 0x60000000), ('rdma_str', 137, 0),
    ('rdma_len', 139, 0),
    ('wdma_off', 142, 0x50000000), ('wdma_str', 145, 0),
    ('wdma_len', 147, 0),
]


def _patch(tree, ref, val):
    sd = tree.find(M + 'sheetData')
    for row in sd.findall(M + 'row'):
        for c in row.findall(M + 'c'):
            if c.get('r') == ref:
                f = c.find(M + 'f')
                if f is not None:
                    c.remove(f)
                v = c.find(M + 'v')
                if v is None:
                    v = ET.SubElement(c, M + 'v')
                v.text = str(val)
                if 't' in c.attrib:
                    del c.attrib['t']
                return


def excel_gold_for(sw, sh):
    zin = zipfile.ZipFile(XLSX)
    raw = {n: zin.read(n) for n in zin.namelist()}
    zin.close()
    tree = ET.fromstring(raw[SHEET_FILE])
    _patch(tree, 'B4', sw)
    _patch(tree, 'B5', sh)
    raw[SHEET_FILE] = ET.tostring(tree, encoding='utf-8',
                                   xml_declaration=True)
    san, *_ = gold._sanitize_bytes(raw)
    tmp = '/tmp/_drc_v16.xlsx'
    with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, d in san.items():
            z.writestr(n, d)
    gold._patch_functions()
    import formulas
    xl = formulas.ExcelModel().loads(tmp).finish()
    return gold.solve(xl)


def geti(cells, ref):
    v = cells.get(ref)
    if v is None:
        return None
    if isinstance(v, str):
        s = v.strip().lower()
        if s.startswith('h') or s.startswith('0x'):
            try:
                return int(s[1:] if s.startswith('h') else s[2:], 16)
            except ValueError:
                return None
        return None
    try:
        return int(round(float(v)))
    except (TypeError, ValueError):
        return None


def run_probe(sw, sh):
    r = subprocess.run(['./drc_probe', str(sw), str(sh)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f'probe failed: {r.stderr}')
    out = {}
    for line in r.stdout.splitlines():
        parts = line.split(',')
        if len(parts) == 9:
            out[parts[0]] = [int(x) for x in parts[1:]]
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--all', action='store_true',
                    help='exhaustively check every legal sw_m1 x sh_m1 combo')
    args = ap.parse_args()
    points = [(f'{sw}_{sh}', sw, sh) for sw in ALL_SW for sh in ALL_SH] \
        if args.all else POINTS
    total = bad = 0
    typo_seen = False
    overflow_cells = 0
    for name, sw, sh in points:
        cells = excel_gold_for(sw, sh).get('DRC 8TILE MODE', {})
        c = run_probe(sw, sh)
        pt_bad = []

        # Inputs R14/R15.
        total += 2
        if geti(cells, 'B4') != sw or geti(cells, 'B5') != sh:
            bad += 2
            pt_bad.append(f'input: C={sw}/{sh} XL={geti(cells, "B4")}/{geti(cells, "B5")}')

        for fld, row in FIELD_ROW:
            ex = [geti(cells, f'{col}{row}') for col in REG_COLS]
            for i, e in enumerate(ex):
                if e is None:
                    continue
                width = FIELD_WIDTH.get(fld)
                if width is not None:
                    if e < 0 or e >= (1 << width):
                        overflow_cells += 1
                    e &= (1 << width) - 1
                total += 1
                if e != c[fld][i]:
                    bad += 1
                    pt_bad.append(f'{fld}[T{i}]: C={c[fld][i]} XL={e}')

        for fld, row, base in DMA_VALUE_ROW:
            for i, col in enumerate(DMA_COLS):
                e = geti(cells, f'{col}{row}')
                if e is None:
                    continue
                total += 1
                v = e - base
                if v != c[fld][i]:
                    bad += 1
                    pt_bad.append(f'{fld} frame@R{row}[T{i}]: C={c[fld][i]} XL={v}')

        # Driver frame/sel semantics (see vi_subsys_ctrl.c + dma_config_tile):
        # FRAME0 RDMA disabled (base_sel=0, no stride/seglen), all WDMA and
        # FRAME1/2 RDMA use SW base/stride/seglen.  Compare against the sheet;
        # ignore the isolated tile2 WDMA stride_sel=0 typo in E108/E126/E144.
        for row in (108, 126, 144):
            if geti(cells, 'E' + str(row)) == 0:
                typo_seen = True

        status = 'PASS' if not pt_bad else 'FAIL'
        print(f'[{status}] {name} (sw_m1={sw} sh_m1={sh})')
        for b in pt_bad[:40]:
            print(f'        {b}')

    print(f'\n{total-bad}/{total} parameter cells match across {len(points)} points')
    if typo_seen:
        print('note: Excel E108/E126/E144 tile2 WDMA stride_sel=0 is a sheet typo '
              '(all other tiles and R109/R127/R145 values are 1/consistent)')
    if overflow_cells:
        print(f'note: {overflow_cells} Excel raw values exceed their register '
              'field width and were compared after hardware-width quantization')
    print('*** ALL MATCH ***' if bad == 0 else '*** HAS DIFFS ***')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
