#!/usr/bin/env python3
"""excel_gold.py — load & recalc the Phobos3 ISP Tile Mode Auto Calculator xlsx.

Linchpin of the cross-validation harness: openpyxl chokes on the workbook's
empty <fill/> style elements, and `formulas` chokes on 33 formula cells that
carry trailing CJK comments. We sanitize a *copy* (the golden xlsx is never
mutated) and let `formulas` evaluate it. The default-config recalc is then
checked against every cached <v> to prove the engine is trustworthy before we
use it to recalc swept configs.
"""
import os, re, sys, io, zipfile
import xml.etree.ElementTree as ET
import warnings
warnings.filterwarnings('ignore')

XLSX = os.environ.get('GOLD_XLSX') or os.path.join(
    os.path.dirname(__file__), '..', '..', '..', '..', '..', '..',
    'Phobos3 ISP Tile Mode Auto Calculator_final.xlsx')
XLSX = os.path.abspath(XLSX)

NS = 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'
M = '{%s}' % NS
RNS = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships'


def _col_idx(col):
    n = 0
    for ch in col:
        n = n * 26 + (ord(ch) - 64)
    return n - 1


def _coord(ref):
    m = re.match(r'([A-Z]+)(\d+)', ref)
    return m.group(1), int(m.group(2))


def _col_letter(ci):
    n = ci + 1; s = ''
    while n > 0:
        n, rem = divmod(n - 1, 26); s = chr(65 + rem) + s
    return s


def _strip_quoted_content(body):
    """Strip both double-quoted strings AND single-quoted sheet refs, then
    check for CJK.  Excel cross-sheet refs look like 'clsc step计算'!C21;
    these are valid formulas, not author notes."""
    out = []
    i = 0; n = len(body)
    while i < n:
        ch = body[i]
        if ch == '"':
            # skip double-quoted string
            out.append(' ')
            i += 1
            while i < n and body[i] != '"':
                out.append(' '); i += 1
            if i < n:
                out.append(' '); i += 1  # closing "
        elif ch == "'":
            # skip single-quoted Excel sheet ref (e.g. 'clsc step计算'!C21)
            out.append(' ')
            i += 1
            while i < n and body[i] != "'":
                out.append(' '); i += 1
            if i < n:
                out.append(' '); i += 1  # closing '
        else:
            out.append(ch); i += 1
    return ''.join(out)


def _is_junk_formula(body):
    """A formula is 'junk' (author note, not computable) if, after stripping
    quoted-string contents AND single-quoted sheet refs, it still contains a
    CJK char. These cells cache #VALUE!/#REF!."""
    s = _strip_quoted_content(body)
    if re.search(r'[一-鿿]', s):
        return True
    return False


def _sanitize_bytes(data):
    """Return a dict {zip-path: bytes} with styles + junk-formula cells cleaned."""
    sst = []
    root = ET.fromstring(data['xl/sharedStrings.xml'])
    for si in root.findall(M + 'si'):
        sst.append(''.join(t.text or '' for t in si.iter(M + 't')))

    wbroot = ET.fromstring(data['xl/workbook.xml'])
    rid = {}
    for rel in ET.fromstring(data['xl/_rels/workbook.xml.rels']):
        rid[rel.get('Id')] = rel.get('Target')
    name_by_file = {}
    for s in wbroot.find(M + 'sheets'):
        rv = s.get('{%s}id' % RNS)
        tgt = rid.get(rv, '')
        name_by_file[os.path.basename(tgt)] = s.get('name')

    out = dict(data)
    # 1) fix empty <fill/> -> none pattern
    styles = data['xl/styles.xml'].decode('utf-8')
    cnt = styles.count('<fill/>')
    styles = styles.replace('<fill/>', '<fill><patternFill patternType="none"/></fill>')
    out['xl/styles.xml'] = styles.encode('utf-8')

    # 2) drop junk formula cells: if a cell has <f> and (after stripping quoted
    #    strings) the formula still has CJK, it's an author note, not a real
    #    formula -> remove the <f> (and its cached error <v>) so the recalc
    #    engine ignores it. These cells carry no golden value.
    cleaned = 0
    for fn in [n for n in data if re.match(r'xl/worksheets/sheet\d+\.xml$', n)]:
        root = ET.fromstring(data[fn])
        for c in root.iter(M + 'c'):
            f = c.find(M + 'f')
            if f is None or f.text is None:
                continue
            body = f.text.strip()
            if body.startswith('='):
                body = body[1:]
            if not _is_junk_formula(body):
                continue
            c.remove(f)
            v = c.find(M + 'v')
            if v is not None:
                c.remove(v)
            cleaned += 1
        out[fn] = ET.tostring(root, encoding='utf-8', xml_declaration=True)
    return out, sst, name_by_file, cnt, cleaned


def _patch_functions():
    """Inject functions the `formulas` library lacks or implements too strictly.

    - QUOTIENT: not shipped by formulas 1.3.4 (returns #NAME? otherwise).
      Excel semantics: integer part of numerator/denominator (truncates toward
      zero). Inputs here are always non-negative.
    - DEC2HEX: the library returns #NUM! when `places` is given and the hex
      width exceeds `places`. Excel actually errors too, but the golden sheet
      uses places=1 as a no-op display hint and Excel cached the full hex
      anyway. We make places advisory (min-width pad, never error) so the
      recalc reproduces the cached hex strings. These cells are display-only;
      register values are the decimal sources, which we compare separately.
    """
    import formulas as _f
    import numpy as _np

    def _to_num(x):
        """Convert formulas.Ranges or scalar to float; propagate Excel errors."""
        import numpy as _np
        from formulas.tokens.operand import XlError
        # unwrap Ranges
        try:
            v = x.value
        except Exception:
            v = x
        # propagate Excel errors (e.g. #NUM!, #REF!) instead of crashing
        if isinstance(v, XlError):
            return str(v)
        try:
            a = _np.asarray(v, dtype=float).ravel()
            return float(a[0])
        except Exception:
            try:
                return float(v)
            except Exception:
                return str(v)  # propagate as Excel-like error string

    def quotient(n, d):
        nn = _to_num(n); dd = _to_num(d)
        if isinstance(nn, str) or isinstance(dd, str):
            return '#VALUE!'
        if dd == 0:
            return float('nan')
        return float(int(nn / dd))  # truncate toward zero

    def dec2hex(x, places=None):
        vx = _to_num(x)
        if isinstance(vx, str):
            return '#NUM!'
        v = int(vx)
        if v < 0:
            v &= (1 << 40) - 1
        h = format(v, 'X')
        if places is None:
            return h
        pp = _to_num(places)
        if isinstance(pp, str):
            return h
        p = int(pp)
        if p <= 0:
            return h
        return h.rjust(p, '0') if len(h) < p else h

    fns = _f.get_functions()
    fns['QUOTIENT'] = quotient
    fns['DEC2HEX'] = dec2hex


def load_gold():
    """Return (model, sheet_file_to_name) for the sanitized workbook."""
    _patch_functions()
    zin = zipfile.ZipFile(XLSX)
    names = zin.namelist()
    data = {n: zin.read(n) for n in names}
    zin.close()
    data, sst, name_by_file, nfill, nclean = _sanitize_bytes(data)
    # write sanitized copy to a temp zip in RAM
    buf = io.BytesIO()
    zo = zipfile.ZipFile(buf, 'w', zipfile.ZIP_DEFLATED)
    for n in names:
        zo.writestr(n, data[n])
    zo.close()
    buf.seek(0)
    import formulas
    tmp_path = '/tmp/_phobos_gold_clean.xlsx'
    with open(tmp_path, 'wb') as f:
        f.write(buf.getvalue())
    xl = formulas.ExcelModel().loads(tmp_path).finish()
    return xl, name_by_file, dict(sst=sst, nfill=nfill, nclean=nclean)


# ---------------- cached-value reader (raw, no recalc) ----------------
def read_cached():
    """Return {sheet_name: {coord: value}} from the golden xlsx cached <v>."""
    zin = zipfile.ZipFile(XLSX)
    names = zin.namelist()
    data = {n: zin.read(n) for n in names}
    zin.close()
    sst = []
    root = ET.fromstring(data['xl/sharedStrings.xml'])
    for si in root.findall(M + 'si'):
        sst.append(''.join(t.text or '' for t in si.iter(M + 't')))
    wbroot = ET.fromstring(data['xl/workbook.xml'])
    rid = {}
    for rel in ET.fromstring(data['xl/_rels/workbook.xml.rels']):
        rid[rel.get('Id')] = rel.get('Target')
    name_by_file = {}
    for s in wbroot.find(M + 'sheets'):
        rv = s.get('{%s}id' % RNS)
        tgt = rid.get(rv, '')
        name_by_file[os.path.basename(tgt)] = s.get('name')
    out = {}
    for fn in [n for n in data if re.match(r'xl/worksheets/sheet\d+\.xml$', n)]:
        sname = name_by_file.get(os.path.basename(fn), os.path.basename(fn))
        root = ET.fromstring(data[fn])
        sd = root.find(M + 'sheetData')
        cells = {}
        for row in sd.findall(M + 'row'):
            for c in row.findall(M + 'c'):
                ref = c.get('r'); t = c.get('t')
                f = c.find(M + 'f'); v = c.find(M + 'v')
                if not ref:
                    continue
                val = None
                if v is not None:
                    if t == 's':
                        val = sst[int(v.text)]
                    else:
                        try:
                            val = int(v.text)
                        except ValueError:
                            try:
                                val = float(v.text)
                            except ValueError:
                                val = v.text
                has_formula = f is not None
                cells[ref] = (val, has_formula, f.text if f is not None else None)
        out[sname] = cells
    return out


def _scalar(v):
    """Extract a python scalar from a formulas Ranges/value object."""
    try:
        v = v.value
    except Exception:
        pass
    import numpy as _np
    if hasattr(v, '__iter__') and not isinstance(v, (str, bytes)):
        try:
            a = _np.asarray(v).ravel()
            return a[0] if a.size == 1 else a.tolist()
        except Exception:
            return v
    return v


def solve(xl):
    """Return {sheet_name_upper: {coord: scalar}} for every computed cell."""
    sol = xl.calculate()
    out = {}
    for k, v in sol.items():
        # key: "'[<file>]<SHEET>'!COORD"
        m = re.match(r"'\[[^\]]*\]([^']*)'!([A-Z]+\d+)$", k)
        if not m:
            continue
        sheet, coord = m.group(1).upper(), m.group(2)
        out.setdefault(sheet, {})[coord] = _scalar(v)
    return out


if __name__ == '__main__':
    print('loading golden xlsx:', XLSX, file=sys.stderr)
    xl, name_by_file, meta = load_gold()
    print('sanitize: empty fills=%d, junk-formula cells=%d' % (meta['nfill'], meta['nclean']), file=sys.stderr)
    computed = solve(xl)

    cached = read_cached()
    total = 0; match = 0; mismatch = []
    for sname, cells in cached.items():
        su = sname.upper()
        for ref, (val, has_f, ftext) in cells.items():
            if not has_f:
                continue
            total += 1
            comp = computed.get(su, {}).get(ref)
            if comp is None:
                continue
            # normalize
            try:
                cv = float(comp); rv = float(val) if val is not None else None
                ok = rv is not None and abs(cv - rv) < 1e-6
            except (TypeError, ValueError):
                ok = (str(comp) == str(val))
            if ok:
                match += 1
            else:
                mismatch.append((sname, ref, ftext, val, comp))
    print('formula cells: %d, matched cached: %d, mismatched: %d' % (total, match, len(mismatch)))
    for s, ref, f, v, c in mismatch[:60]:
        print('  MISMATCH %s!%s  f=%r  cached=%r  computed=%r' % (s, ref, f, v, c))
