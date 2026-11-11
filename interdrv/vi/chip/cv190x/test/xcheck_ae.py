#!/usr/bin/env python3
"""xcheck_ae.py — multi-point C vs Excel cross-check for AE 8-tile calc.

Sweeps the AE normal-mode tunable (offsetx/offsety/numxm1/numym1 = Excel
D20-D23 on the AE sheet), recomputes via the formulas engine, and diffs the
per-tile registers against ./ae_probe. Gold = formulas engine.
"""
import sys, os, zipfile, subprocess
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.join(os.path.dirname(__file__), 'excel_gold'))
import excel_gold as gold

M = '{http://schemas.openxmlformats.org/spreadsheetml/2006/main}'
AE_FILE = 'xl/worksheets/sheet18.xml'
COLS = ['E', 'G', 'I', 'K', 'M', 'O', 'Q', 'S']

# sweep points: (name, offsetx, offsety, numxm1, numym1)
# numxm1/numym1 chosen so blk_w/blk_h divide cleanly-ish across the image.
POINTS = [
    ("ox1_oy5_33_29", 1, 5, 33, 29),   # default
    ("ox0_oy0_31_29", 0, 0, 31, 29),
    ("ox2_oy8_33_27", 2, 8, 33, 27),
    ("ox4_oy4_29_23", 4, 4, 29, 23),
]

FIELD_ROW = {
    'imgw': 17, 'imgh': 18, 'tile_mode': 19, 'offsetx': 20, 'offsety': 21,
    'numx_m1': 22, 'numy_m1': 23, 'blk_w': 24, 'blk_h': 25,
    'blk_dma_offset': 27, 'wgt_dma_offset': 29,
}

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

def gold_for(ox, oy, nx, ny):
    zin = zipfile.ZipFile(gold.XLSX)
    raw = {n: zin.read(n) for n in zin.namelist()}
    zin.close()
    tree = ET.fromstring(raw[AE_FILE])
    _patch(tree, 'D20', ox)
    _patch(tree, 'D21', oy)
    _patch(tree, 'D22', nx)
    _patch(tree, 'D23', ny)
    raw[AE_FILE] = ET.tostring(tree, encoding='utf-8', xml_declaration=True)
    san, *_ = gold._sanitize_bytes(raw)
    with zipfile.ZipFile('/tmp/_ae.xlsx', 'w', zipfile.ZIP_DEFLATED) as z:
        for n, d in san.items():
            z.writestr(n, d)
    gold._patch_functions()
    import formulas
    return gold.solve(formulas.ExcelModel().loads('/tmp/_ae.xlsx').finish())

def geti(cells, ref):
    v = cells.get(ref)
    if v is None:
        return None
    if str(v).upper() == 'NA':
        return 0
    try:
        return int(round(float(v)))
    except (TypeError, ValueError):
        return v

def run_probe(ox, oy, nx, ny):
    r = subprocess.run(['./ae_probe', str(ox), str(oy), str(nx), str(ny)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(r.stderr)
    out = {}
    for line in r.stdout.splitlines():
        parts = line.split(',')
        if len(parts) == 9:
            out[parts[0]] = [int(x) for x in parts[1:]]
    return out

def main():
    total = bad = 0
    for name, ox, oy, nx, ny in POINTS:
        cells = gold_for(ox, oy, nx, ny).get('AE 8TILE MODE', {})
        c = run_probe(ox, oy, nx, ny)
        pt_bad = []
        for fld, row in FIELD_ROW.items():
            ex = [geti(cells, f'{col}{row}') for col in COLS]
            cv = c.get(fld)
            if cv is None:
                continue
            total += 8
            for i in range(8):
                if ex[i] != cv[i]:
                    bad += 1
                    pt_bad.append(f'{fld}[T{i}]: C={cv[i]} XL={ex[i]}')
        status = 'PASS' if not pt_bad else 'FAIL'
        print(f'[{status}] {name}')
        for b in pt_bad[:24]:
            print(f'        {b}')
    print(f'\n{total-bad}/{total} field-cells match across {len(POINTS)} points')
    print('*** ALL MATCH ***' if bad == 0 else '*** HAS DIFFS ***')
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
