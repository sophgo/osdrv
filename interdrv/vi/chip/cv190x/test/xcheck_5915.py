#!/usr/bin/env python3
"""xcheck_ldci.py — multi-point C vs Excel cross-check for LDCI tile calc.

For each sweep point (blk_num_h/v, roi_x/y/w/h, histsample), this:
  1. recomputes the Excel "ldci 8tile mode" sheet via the formulas engine
     (patching sheet8 B17/B18/B20-B26), and the TOP sheet R52-55 guard bands;
  2. runs the compiled C probe (./ldci_probe) with the same params;
  3. diffs every per-tile field and reports PASS/FAIL.

Constraints honored in the sweep table: blk_num_h/v > 32, histsample_step > 1.
Build the probe first (see EXStr at bottom / run.sh).
"""
import sys, os, zipfile, subprocess
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.join(os.path.dirname(__file__), 'excel_gold'))
import excel_gold as gold

M = '{http://schemas.openxmlformats.org/spreadsheetml/2006/main}'
LDCI_SHEET_FILE = 'xl/worksheets/sheet8.xml'
COLS = ['E', 'G', 'I', 'K', 'M', 'O', 'Q', 'S']       # tile0..7 on ldci sheet
TOP_COLS = ['B', 'C', 'D', 'E', 'F', 'G', 'H', 'I']   # tile0..7 on top sheet

# ── sweep points: (name, bnh, bnv, hist, align, rx, ry, rw, rh) ──
POINTS = [
    ("59_15",  59, 15, 7, 4, 200, 230, 300, 200),
    ("62_34",  62, 34, 7, 4, 200, 230, 300, 200),
    ("48_40",  48, 40, 5, 4, 300, 128, 400, 300),
    ("40_36",  40, 36, 3, 4, 500,  50, 200, 600),
    # extra blk_num variety
    ("50_50",  50, 50, 4, 4, 100, 100, 500, 400),
    ("63_63",  63, 63, 9, 4, 960, 540, 400, 300),
    ("33_33",  33, 33, 2, 4,  50, 800, 900, 200),
    ("55_20",  55, 20, 6, 4, 700, 300, 250, 250),
    # roi edge cases
    ("62_34_roi0",   62, 34, 7, 4,   0,   0, 1920, 1080),  # full-frame roi
    ("62_34_roiR",   62, 34, 7, 4, 1500, 900, 300, 300),   # roi in right/bottom
    ("48_40_roiTiny",48, 40, 5, 4, 960, 540,  16,  16),    # tiny roi center
    ("40_36_hist2",  40, 36, 2, 4, 400, 400, 300, 300),    # min histsample (>1)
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

def excel_gold_for(bnh, bnv, hist, rx, ry, rw, rh):
    zin = zipfile.ZipFile(gold.XLSX)
    raw = {n: zin.read(n) for n in zin.namelist()}
    zin.close()
    tree = ET.fromstring(raw[LDCI_SHEET_FILE])
    for ref, val in [('B17', bnh), ('B18', bnv), ('B22', hist),
                     ('B23', rx), ('B24', rw), ('B25', ry), ('B26', rh)]:
        _patch(tree, ref, val)
    raw[LDCI_SHEET_FILE] = ET.tostring(tree, encoding='utf-8', xml_declaration=True)
    san, *_ = gold._sanitize_bytes(raw)
    tmp = '/tmp/_xck.xlsx'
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
    try:
        return int(round(float(v)))
    except (TypeError, ValueError):
        return v

# Excel row → field name. ldci sheet rows:
LDCI_ROWS = {
    46: 'bnh', 47: 'bnh_bm', 48: 'bnh_full', 40: 'crop_wstr', 49: 'roi_off',
    50: 'roi_x', 51: 'roi_y', 52: 'roi_w', 53: 'roi_h', 22: 'hist_input',
    54: '1stpix', 56: 'lmap', 57: 'rdma', 60: 'saxy', 61: 'upnp',
    62: 'bnv', 63: 'bnv_bm', 64: 'bnv_full',
}
# top sheet rows for guard bands
TOP_ROWS = {52: 'top_lgb', 53: 'top_rgb', 54: 'top_upgb', 55: 'top_dngb'}

def excel_fields(comp, hist):
    lc = comp.get('LDCI 8TILE MODE', {})
    tc = comp.get('PHOBOS3 ISP TOP TILE MODE', {})
    out = {}
    for r, nm in LDCI_ROWS.items():
        if nm == 'hist_input':
            continue
        out[nm] = [geti(lc, f'{c}{r}') for c in COLS]
    # histsample_step is a per-tile reg but Excel stores it as global input B22;
    # C writes it into every tile's roi_ctl → gold = hist on all tiles.
    out['hist'] = [hist] * 8
    for r, nm in TOP_ROWS.items():
        out[nm] = [geti(tc, f'{c}{r}') for c in TOP_COLS]
    return out

def run_probe(pt):
    _, bnh, bnv, hist, align, rx, ry, rw, rh = pt
    r = subprocess.run(['./ldci_probe', str(bnh), str(bnv), str(hist),
                        str(align), str(rx), str(ry), str(rw), str(rh)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f'probe failed: {r.stderr}')
    out = {}
    for line in r.stdout.splitlines():
        parts = line.split(',')
        if parts[0] in ('blk_w', 'blk_h'):
            out[parts[0]] = int(parts[1])
        elif len(parts) == 9:
            out[parts[0]] = [int(x) for x in parts[1:]]
    return out

# fields present in BOTH C probe and Excel gold (compared)
CMP_FIELDS = ['bnh', 'bnh_bm', 'bnh_full', 'crop_wstr', 'roi_off', 'roi_x',
              'roi_y', 'roi_w', 'roi_h', 'hist', '1stpix', 'lmap', 'rdma',
              'saxy', 'upnp', 'bnv', 'bnv_bm', 'bnv_full',
              'top_lgb', 'top_rgb', 'top_upgb', 'top_dngb']

def main():
    total = bad = 0
    for pt in POINTS:
        name, bnh, bnv, hist, align, rx, ry, rw, rh = pt
        comp = excel_gold_for(bnh, bnv, hist, rx, ry, rw, rh)
        ex = excel_fields(comp, hist)
        c = run_probe(pt)
        pt_bad = []
        for fld in CMP_FIELDS:
            g = ex.get(fld)
            cc = c.get(fld)
            total += 1
            if g != cc:
                bad += 1
                pt_bad.append(f'{fld}: C={cc} XL={g}')
        status = 'PASS' if not pt_bad else 'FAIL'
        print(f'[{status}] {name} (bnh={bnh} bnv={bnv} hist={hist} '
              f'roi=({rx},{ry},{rw},{rh}))  blk_w={c.get("blk_w")} blk_h={c.get("blk_h")}')
        for b in pt_bad:
            print(f'        {b}')
    print(f'\n{total-bad}/{total} field-rows match across {len(POINTS)} points')
    print('*** ALL MATCH ***' if bad == 0 else '*** HAS DIFFS ***')
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
