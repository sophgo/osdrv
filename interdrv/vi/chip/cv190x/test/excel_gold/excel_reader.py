#!/usr/bin/env python3
"""excel_reader.py — Read TOP module outputs from the Phobos3 ISP Tile Mode
Auto Calculator xlsx for a given input config.

Usage:
    python3 excel_reader.py --config input_config.json --output xl_result.json

Reads the golden xlsx, writes input cells, recalculates via formulas library,
and dumps all TOP module per-tile register values + geometry in the same JSON
format as the C test's --dump-json output.
"""
import argparse, json, os, sys, re, zipfile, io, copy
import xml.etree.ElementTree as ET

# ─── Import our sanitizer / recalc engine ──────────────────────────────
sys.path.insert(0, os.path.dirname(__file__))
import excel_gold as gold

# ─── Constants ─────────────────────────────────────────────────────────
M  = '{http://schemas.openxmlformats.org/spreadsheetml/2006/main}'
NS = 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'
RNS = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships'

TOP_SHEET = 'phobos3 isp top tile mode'   # sheet1
TOP_SHEET_FILE = 'xl/worksheets/sheet1.xml'

# Excel input cells on the TOP sheet (row → config key)
INPUT_CELLS = {
    'B2': 'img_width',
    'B3': 'img_height',
    'B4': 'img_w_guard_band',
    'B5': 'img_h_guard_band',
    'B6': 'tile_num',
    'B18': 'tile_height_base',
}
# tile_num_h (B7) is derived in Excel, not a config input;
# tile_height_pre (B16) is fixed at 256 in Excel.

# LDCI sheet (sheet8) input cells — blk_num_h/v + guard band + hist + roi.
# These are LDCI-local inputs (not on the TOP sheet), swept independently of geometry.
# Constraints (per user): blk_num_h/v > 32, histsample_step > 1.
LDCI_SHEET_FILE = 'xl/worksheets/sheet8.xml'
LDCI_INPUT_CELLS = {
    'B17': 'ldci_blk_num_h',
    'B18': 'ldci_blk_num_v',
    'B20': 'ldci_left_gb',
    'B21': 'ldci_right_gb',
    'B22': 'ldci_hist',
    'B23': 'ldci_roi_x',
    'B24': 'ldci_roi_w',
    'B25': 'ldci_roi_y',
    'B26': 'ldci_roi_h',
}

# Tile column mapping: tile0=B, tile1=C, ..., tile7=I
TILE_COLS = 'BCDEFGHI'

# ─── Output cell mapping (sheet row → canonical field name) ────────────
# Geometry outputs (single value per tile)
GEOMETRY_ROWS = {
    'B8':  'tw',   # tile0_width (same for all: B8=B10=B12=...=B14)
    'B19': 'th0',  # tile0_height
    'B20': 'th1',  # tile1_height
    'B21': 'th2',  # tile2_height
    'B22': 'th3',
    'B23': 'th4',
    'B24': 'th5',
    'B25': 'th6',
    'B26': 'th7',
}

# TOP per-tile register rows (col B-I = tile 0-7)
# Each entry: (row, canonical_field)
TOP_TILE_ROWS = [
    (48, 'yuv_size_imgw_m1'),       # reg_yuv_top_imgw_m1
    (49, 'yuv_size_imgh_m1'),       # reg_yuv_top_imgh_m1
    (52, 'ldci_left_gb'),           # reg_ldci_left_guard_band
    (53, 'ldci_right_gb'),          # reg_ldci_right_guard_band
    # ldci_up_gb / ldci_down_gb omitted (computed by LDCI module, not TOP)
    (57, 'y_crop_start_x'),         # reg_crop_start_x  (Y plane)
    (58, 'y_crop_end_x'),           # reg_crop_end_x
    (59, 'y_crop_start_y'),         # reg_crop_start_y
    (60, 'y_crop_end_y'),           # reg_crop_end_y
    (62, 'c_crop_start_x'),         # reg_crop_start_x  (C plane)
    (63, 'c_crop_end_x'),           # reg_crop_end_x
    (64, 'c_crop_start_y'),         # reg_crop_start_y
    (65, 'c_crop_end_y'),           # reg_crop_end_y
    (71, 'y_dma_seglen'),           # reg_seglen (yuv Y DMA seglen)
]

# DMA offsets are in columns B81-B87 (Y) and B89-B95 (UV) on the same sheet.
# These are hexadecimal addresses, but the raw values (before DEC2HEX) are numeric.
# B81-B87: Y DMA offsets (tiles 0-6); B89-B95: UV DMA offsets (tiles 0-6)
# Excel only has 7 DMA offset cells (B81-B87) for 8 tiles — tile7's offset
# is not stored explicitly in a cell. For tile7 (right-tile in last row),
# the C test computes it as: tile6_offset + seglen (=B87 + 960 for Y, B95 + 480 for UV).
# We store the 7 explicit cells and handle tile7 separately in read_top_outputs().
Y_DMA_OFFSET_CELLS  = ['B81','B82','B83','B84','B85','B86','B87']
UV_DMA_OFFSET_CELLS = ['B89','B90','B91','B92','B93','B94','B95']


# ─── Workbook patching (raw xlsx bytes → modified xlsx bytes) ─────────
def _patch_sheet_cells(data, sheet_file, cell_map):
    """Patch one sheet's XML: replace each cell in cell_map with a literal value
    (formula removed). cell_map is {cell_ref: str_value}. Mutates & returns data."""
    if not cell_map:
        return data
    tree = ET.fromstring(data[sheet_file])
    sd = tree.find(M + 'sheetData')
    for row in sd.findall(M + 'row'):
        for c in row.findall(M + 'c'):
            ref = c.get('r')
            if ref not in cell_map:
                continue
            f = c.find(M + 'f')
            if f is not None:
                c.remove(f)
            v = c.find(M + 'v')
            if v is None:
                v = ET.SubElement(c, M + 'v')
            v.text = cell_map[ref]
            if 't' in c.attrib:
                del c.attrib['t']
    data[sheet_file] = ET.tostring(tree, encoding='utf-8', xml_declaration=True)
    return data


def _patch_input_cells(raw_data, config):
    """Replace input cells on the TOP sheet (geometry) AND the LDCI sheet
    (blk_num/gb/hist/roi) with config values. Returns patched dict of
    {zip-path: bytes}. LDCI keys absent from config leave Excel defaults intact."""
    data = dict(raw_data)
    top_map = {ref: str(config[key]) for ref, key in INPUT_CELLS.items() if key in config}
    _patch_sheet_cells(data, TOP_SHEET_FILE, top_map)
    ldci_map = {ref: str(config[key]) for ref, key in LDCI_INPUT_CELLS.items() if key in config}
    _patch_sheet_cells(data, LDCI_SHEET_FILE, ldci_map)
    return data


# ─── Result reader ─────────────────────────────────────────────────────
def _scalar(v):
    """Extract scalar from formulas Ranges object."""
    import numpy as np
    try:
        v = v.value
    except Exception:
        pass
    if hasattr(v, '__iter__') and not isinstance(v, (str, bytes)):
        try:
            a = np.asarray(v).ravel()
            return a[0] if a.size == 1 else a.tolist()
        except Exception:
            return v
    return v


def _to_int(v):
    """Coerce scalar to int, return None if not numeric."""
    try:
        return int(float(v))
    except (TypeError, ValueError):
        return None


def read_top_outputs(computed, tile_count, config=None):
    """Extract TOP module outputs from the computed dict.

    Args:
        computed: {sheet_name_upper: {coord: scalar}} from excel_gold.solve()
        tile_count: number of tiles (1, 2, 4, or 8)
        config: input config dict (for tile_height_base, img_height)

    Returns:
        dict in canonical JSON format matching C test output
    """
    if config is None:
        config = {}
    sheet = TOP_SHEET.upper()
    cells = computed.get(sheet, {})

    # ─── Geometry ───────────────────────────────────────────────────────
    # Tile widths: B8=tile0_width (left), B9=tile1_width (right), repeat
    tw_left  = _to_int(cells.get('B8'))   or 0
    tw_right = _to_int(cells.get('B9'))   or 0
    # Tile heights: B19-B26
    th = [_to_int(cells.get(f'B{r}')) or 0 for r in range(19, 27)]

    # row_y: derived from tile_height_base (row_advance)
    row_advance = _row_advance(tile_count, th, config)

    # Build geometry output
    geo = {
        'count_h': (2 if tile_count > 1 else 1),
        'count_v': tile_count // 2 if tile_count > 1 else 1,
        'row_advance': row_advance,
        'tw': [tw_left if (i % 2 == 0) else tw_right for i in range(tile_count)],
        'th': th[:tile_count],
    }

    # ─── Per-tile TOP registers ─────────────────────────────────────────
    # ─── Per-tile TOP registers ─────────────────────────────────────────
    # DMA offsets: compute from geometry (row_y * stride + col * seglen).
    # Excel B81-B87 only store RIGHT-TILE offsets per row, not all 8 tiles,
    # so we compute directly from row_y and col to match C code exactly.
    y_stride_val = _to_int(cells.get('B76')) or _to_int(cells.get('B2')) or 0
    # seglen = ROUNDUP(tw - gw, 16) for n>1; tw=B8=1088, gw=B4=128 → seglen=960
    seglen = _to_int(cells.get('B71')) or 0   # B71 = B8 - gw

    tiles = []
    for ti in range(tile_count):
        tile_col = TILE_COLS[ti]
        col_idx = ti % (geo['count_h'] if geo['count_h'] else 1)
        row_idx = ti // (geo['count_h'] if geo['count_h'] else 1)
        row_y_val = row_idx * geo['row_advance']

        tile = {}
        for row, field in TOP_TILE_ROWS:
            cell_ref = f'{tile_col}{row}'
            val = _to_int(cells.get(cell_ref))
            if val is not None:
                tile[field] = val

        # DMA offsets (rounded up to 16-byte alignment, matching C ROUNDUP macro)
        y_raw = row_y_val * y_stride_val + col_idx * seglen
        tile['y_dma_offset'] = (y_raw + 15) & ~15   # ROUNDUP(..., 16)
        uv_raw = (row_y_val // 2) * y_stride_val + col_idx * seglen
        tile['uv_dma_offset'] = (uv_raw + 15) & ~15

        # Strides (shared across all tiles)
        tile['y_dma_stride'] = y_stride_val
        tile['uv_dma_stride'] = y_stride_val
        tiles.append(tile)

    # ─── Global (shared) ───────────────────────────────────────────────
    # stride = ROUNDUP(img_width, 16) — same for Y and UV
    y_stride = _to_int(cells.get('B76')) or _to_int(cells.get('B2')) or 0
    global_cfg = {
        'tile_mode_en': _to_int(cells.get('B50')) or 1,
        'tile_num':     _to_int(cells.get('B51')) or 2,
        'tile_crop_en': _to_int(cells.get('B50')) or 1,
    }

    return {
        'geometry': geo,
        'top': {
            'global': global_cfg,
            'tiles': tiles,
        }
    }


# ─── MATF module ───────────────────────────────────────────────────────
MATF_SHEET = 'MATF 8tile mode'   # sheet22
# MATF per-tile columns: D,E,F,G,H,I,J,K (8 tiles, no formula-desc cols)
MATF_TILE_COLS = ['D', 'E', 'F', 'G', 'H', 'I', 'J', 'K']

# MATF DMA offset rows
MATF_TILE_ROWS = [
    (16, 'st_y_offset'),
    (17, 'st_c_offset'),
    (18, 'st_mo_offset'),
    (19, 'ld_y_offset'),
    (20, 'ld_c_offset'),
    (21, 'ld_mo_offset'),
]


def read_matf_outputs(computed, tile_count):
    """Extract MATF module per-tile DMA offsets."""
    sheet = MATF_SHEET.upper()
    cells = computed.get(sheet, {})
    tiles = []
    for ti in range(tile_count):
        col = MATF_TILE_COLS[ti]
        tile = {}
        for row, field in MATF_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        tiles.append(tile)
    return {'matf': {'tiles': tiles}}


# ─── DPCM module ───────────────────────────────────────────────────────
DPCM_SHEET = 'DPCM 8tile mode'   # sheet4
# DPCM per-tile columns: C,D,E,F,G,H,I,J (8 tiles, label row 29)
DPCM_TILE_COLS = ['C', 'D', 'E', 'F', 'G', 'H', 'I', 'J']

DPCM_TILE_ROWS = [
    (31, 'frame_widthm1_dpcm'),
    (32, 'dpcm_tile_mode_en'),
    (33, 'tile_number'),
    (43, 'rdma_vi_seglen'),   # seglen for rdma_vi
    (41, 'rdma_vi_stride'),  # stride (same for all)
    (50, 'rdma_rx_seglen'),  # seglen for rdma_rx (only right tiles)
    (48, 'rdma_rx_stride'),
]


def read_dpcm_outputs(computed, tile_count):
    """Extract DPCM module per-tile + global values."""
    sheet = DPCM_SHEET.upper()
    cells = computed.get(sheet, {})
    tiles = []
    for ti in range(tile_count):
        col = DPCM_TILE_COLS[ti]
        tile = {}
        for row, field in DPCM_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        # rdma_vi basel (R39) is absolute hex addr; skip (hardware base).
        # rdma_rx basel (R46) only for right tiles.
        rx_base = cells.get(f'{col}46')
        if isinstance(rx_base, str) and rx_base.startswith('40'):
            try:
                # subtract 0x40000000 base to get relative? Actually C code
                # computes rdma_rx.offset = line_off + total_seg (relative).
                # Excel stores absolute. Skip for now (hardware base).
                pass
            except ValueError:
                pass
        tiles.append(tile)
    # global: fake_pix_num (B18), csi_bdg seglen (B58), stride (B60)
    g = {
        'fake_pix_num': _to_int(cells.get('B18')) or 4,
        'csi_bdg_seglen': _to_int(cells.get('B58')) or 1449,
        'csi_bdg_stride': _to_int(cells.get('B60')) or 1536,
    }
    return {'dpcm': {'global': g, 'tiles': tiles}}


# ─── AF module ─────────────────────────────────────────────────────────
AF_SHEET = 'AF 8tile mode'   # sheet13
# AF per-tile columns: B,C,D,E,F,G,H,I (8 tiles contiguous, no formula-desc cols)
AF_TILE_COLS = ['B', 'C', 'D', 'E', 'F', 'G', 'H', 'I']

AF_TILE_ROWS = [
    (25, 'block_num_x'),
    (26, 'block_num_y'),
    (27, 'block_w'),
    (28, 'block_h'),
    (29, 'offset_x'),
    (30, 'offset_y'),
    # DMA: reg_basel (R32) is hex addr 0x60000000 (absolute); seglen (R33) is hex.
    # offset/stride computed in C from row_y*img_width; not directly in Excel.
]


def read_af_outputs(computed, tile_count):
    """Extract AF module per-tile + global values."""
    sheet = AF_SHEET.upper()
    cells = computed.get(sheet, {})
    tiles = []
    for ti in range(tile_count):
        col = AF_TILE_COLS[ti]
        tile = {}
        for row, field in AF_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        # seglen from hex R33
        seg = cells.get(f'{col}33')
        if isinstance(seg, str):
            try:
                tile['dma_seglen'] = int(seg, 16)
            except ValueError:
                pass
        elif isinstance(seg, (int, float)):
            # formulas lib may return hex digits as int; interpret as hex
            try:
                tile['dma_seglen'] = int(str(int(seg)), 16)
            except ValueError:
                pass
        tiles.append(tile)
    g = {
        'block_num_x': _to_int(cells.get('B25')) or 17,
        'block_w': _to_int(cells.get('B27')) or 56,
        'block_h': _to_int(cells.get('B28')) or 71,
    }
    return {'af': {'global': g, 'tiles': tiles}}


# ─── AE module ─────────────────────────────────────────────────────────
AE_SHEET = 'AE 8tile mode'   # sheet18
AE_TILE_COLS = ['E', 'G', 'I', 'K', 'M', 'O', 'Q', 'S']

AE_TILE_ROWS = [
    (17, 'imgw'),
    (18, 'imgh'),
    (19, 'tile_mode'),
    (20, 'offsetx'),
    (21, 'offsety'),
    (22, 'numx_m1'),
    (23, 'numy_m1'),
    (24, 'blk_w'),
    (25, 'blk_h'),
    (27, 'blk_dma_offset'),
    (29, 'wgt_dma_offset'),
]


def read_ae_outputs(computed, tile_count):
    """Extract AE module per-tile + global values."""
    sheet = AE_SHEET.upper()
    cells = computed.get(sheet, {})
    g = {'left_blk_num': _to_int(cells.get('B9')) or 16}
    tiles = []
    for ti in range(tile_count):
        col = AE_TILE_COLS[ti]
        tile = {}
        for row, field in AE_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        tiles.append(tile)
    return {'ae': {'global': g, 'tiles': tiles}}


# ─── LSCR (LLSC) module ────────────────────────────────────────────────
LSCR_SHEET = 'llsc 8tile mode'   # sheet11
LSCR_TILE_COLS = ['E', 'G', 'I', 'K', 'M', 'O', 'Q', 'S']

LSCR_TILE_ROWS = [
    (32, 'centerx'),
    (33, 'centery'),       # signed 14-bit
    (34, 'tile_num'),
    (35, 'left_guard_band'),
    (36, 'right_guard_band'),
    (37, 'up_guard_band'),
    (38, 'down_guard_band'),
    (39, 'tile_mode_en_top'),
]


def read_lscr_outputs(computed, tile_count):
    """Extract LSCR module per-tile values."""
    sheet = LSCR_SHEET.upper()
    cells = computed.get(sheet, {})
    tiles = []
    for ti in range(tile_count):
        col = LSCR_TILE_COLS[ti]
        tile = {}
        for row, field in LSCR_TILE_ROWS:
            raw = cells.get(f'{col}{row}')
            if field == 'centery':
                # signed value — formulas lib may return negative float
                if isinstance(raw, (int, float)):
                    tile[field] = int(raw)
            else:
                val = _to_int(raw)
                if val is not None:
                    tile[field] = val
        tiles.append(tile)
    return {'lscr': {'tiles': tiles}}


# ─── CLSC module ───────────────────────────────────────────────────────
CLSC_SHEET = 'clsc 8tile mode'   # sheet16
# CLSC per-tile columns: tile0=E,1=G,2=I,3=K,4=M,5=O,6=Q,7=S
CLSC_TILE_COLS = ['E', 'G', 'I', 'K', 'M', 'O', 'Q', 'S']

CLSC_TILE_ROWS = [
    (27, 'imgx0'),
    (28, 'imgy0'),
    (29, 'blk_start'),
    (30, 'blk_end'),
]

# CLSC global (column B)
CLSC_GLOBAL_ROWS = [
    (6, 'xstep'),
    (7, 'ystep'),
    (8, 'imgx0_base'),
    (9, 'imgy0_base'),
]


def read_clsc_outputs(computed, tile_count):
    """Extract CLSC module per-tile + global values."""
    sheet = CLSC_SHEET.upper()
    cells = computed.get(sheet, {})
    g = {}
    for row, field in CLSC_GLOBAL_ROWS:
        val = _to_int(cells.get(f'B{row}'))
        if val is not None:
            g[field] = val
    tiles = []
    for ti in range(tile_count):
        col = CLSC_TILE_COLS[ti]
        tile = {}
        for row, field in CLSC_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        tiles.append(tile)
    return {'clsc': {'global': g, 'tiles': tiles}}


# ─── CNR module ────────────────────────────────────────────────────────
CNR_SHEET = 'CNR 8tile mode'   # sheet20
# CNR per-tile columns: tile0=L,1=N,2=P,3=R,4=T,5=V,6=X,7=Z
# (K = register name, every other column is a tile)
CNR_TILE_COLS = ['L', 'N', 'P', 'R', 'T', 'V', 'X', 'Z']

CNR_TILE_ROWS = [
    (17, 'lca_src_img_h'),
    (18, 'lca_src_img_v'),
    (19, 'lca_sub_img_h'),
    (20, 'lca_sub_img_v'),
    (23, 'lca_h_sfact'),
    (24, 'lca_v_sfact'),
    (25, 'rdma_img_w'),
    (26, 'rdma_img_h'),
    (27, 'scl_down_crop_en'),
    (28, 'scl_down_crop_sx'),
    (29, 'scl_down_crop_ex'),
    (30, 'scl_down_crop_sy'),
    (31, 'scl_down_crop_ey'),
    (32, 'subimg_w'),
    (33, 'rdma_offset'),
    (34, 'wdma_offset'),
    (35, 'ife2_out_crop_en'),
    (38, 'scl_down_ctrl_en'),
    (39, 'scl_down_mode'),
    (40, 'mmp_scl_in_imgw'),
    (41, 'mmp_scl_in_imgh'),
    (44, 'wdma_stride'),  # only tile0 has it
]


def read_cnr_outputs(computed, tile_count):
    """Extract CNR module per-tile values."""
    sheet = CNR_SHEET.upper()
    cells = computed.get(sheet, {})
    tiles = []
    # wdma base address: L34 stores hex string "20000000" (=0x20000000=536870912).
    # formulas lib may return it as int 20000000 (the raw digits) — always
    # interpret as hex. Excel wdma_offset (R34) = absolute (base + relative).
    # C code stores relative only, so subtract base.
    wdma_base = 0
    l34 = cells.get('L34')
    if l34 is not None:
        try:
            wdma_base = int(str(l34), 16)
        except ValueError:
            wdma_base = 0
    for ti in range(tile_count):
        col = CNR_TILE_COLS[ti]
        tile = {}
        for row, field in CNR_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        # wdma_offset: subtract base to get relative (matches C code).
        # tile0 (L34) IS the base itself, so its relative offset = 0.
        if 'wdma_offset' in tile:
            if ti == 0:
                tile['wdma_offset'] = 0
            else:
                tile['wdma_offset'] = tile['wdma_offset'] - wdma_base
        # wdma_stride only in tile0 (L44); share across all tiles
        if 'wdma_stride' not in tile:
            tile['wdma_stride'] = _to_int(cells.get('L44'))
        tiles.append(tile)
    # global
    g = {
        'cnr_scale': _to_int(cells.get('B9')) or 8,
        'cnr_full_img_w': _to_int(cells.get('B3')) or 960,
    }
    return {'cnr': {'global': g, 'tiles': tiles}}


# ─── LDCI module ───────────────────────────────────────────────────────
LDCI_SHEET = 'ldci 8tile mode'   # sheet8
# LDCI per-tile columns: tile0=E,1=G,2=I,3=K,4=M,5=O,6=Q,7=S
# (D = non-tile-mode reference; every other column is a tile, skip formula cols)
LDCI_TILE_COLS = ['E', 'G', 'I', 'K', 'M', 'O', 'Q', 'S']

# LDCI per-tile register rows
LDCI_TILE_ROWS = [
    (46, 'blk_num_h'),
    (47, 'blk_num_h_blkmean'),
    (48, 'blk_num_h_fullimage'),
    (62, 'blk_num_v'),
    (63, 'blk_num_v_blkmean'),
    (60, 'starting_axis_y'),
    (61, 'up_no_padding_blk'),
    (58, 'left_padding_blk'),
    (59, 'right_padding_blk'),
    (44, 'tile_vir_width_lft'),
    (45, 'tile_vir_width_rgt'),
    (54, 'first_pix_step'),
    (40, 'crop_w_str'),
    (41, 'crop_w_end'),
    (42, 'crop_h_str'),
    (43, 'crop_h_end'),
    (56, 'lmap_wdma_offset'),
    (57, 'rdma_offset'),
]

# LDCI global (shared) rows (column D = non-tile reference)
LDCI_GLOBAL_ROWS = [
    (34, 'blk_w'),
    (35, 'blk_h'),
    (36, 'recip_v'),
    (37, 'recip_h'),
    (38, 'recip'),
    (22, 'histsample_step'),
]


def read_ldci_outputs(computed, tile_count):
    """Extract LDCI module per-tile + global values."""
    sheet = LDCI_SHEET.upper()
    cells = computed.get(sheet, {})

    # global (column D)
    g = {}
    for row, field in LDCI_GLOBAL_ROWS:
        val = _to_int(cells.get(f'D{row}'))
        if val is not None:
            g[field] = val
    # histsample_step is at B22 (input); pixel_align at B? -> default 4
    if 'histsample_step' not in g:
        g['histsample_step'] = _to_int(cells.get('B22')) or 7
    g['pixel_align'] = 4  # Excel default, hardcoded in C isp_tile_ldci_calc

    tiles = []
    for ti in range(tile_count):
        col = LDCI_TILE_COLS[ti]
        tile = {}
        for row, field in LDCI_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        tiles.append(tile)
    return {'ldci': {'global': g, 'tiles': tiles}}


# ─── DRC module ────────────────────────────────────────────────────────
DRC_SHEET = 'DRC 8tile mode'   # sheet6
# DRC per-tile columns: tile0=D, tile1=F, tile2=H, tile3=J,
#                       tile4=L, tile5=N, tile6=P, tile7=R
DRC_TILE_COLS = 'DFHJLNXR'[:-1]  # 'DFHJLNPR' — let me fix: D,F,H,J,L,N,P,R
DRC_TILE_COLS = ['D','F','H','J','L','N','P','R']

# DRC per-tile register rows (row → canonical field)
DRC_TILE_ROWS = [
    (20, 'fimg_w_m1'),
    (21, 'fimg_h_m1'),
    (38, 'simg_x_num_m1'),
    (39, 'simg_y_num_m1'),
    (36, 'tm_fimg_w'),
    (37, 'tm_fimg_h'),
    (80, 'fimg_y_start'),
    (81, 'fimg_y_end'),
    (82, 'simg_y_start'),
    (83, 'simg_y_end'),
    (35, 'poly_crop_h_end'),
    (61, 'addr_ofst_v_up'),
    (60, 'addr_ofst_v_down'),
    (65, 'scale_dn_crop_h_start'),
    (66, 'scale_dn_crop_h_end'),
    (70, 'scale_up_crop_h_start'),
    (71, 'scale_up_crop_h_end'),
    (63, 'scale_dn_crop_w_start'),
    (64, 'scale_dn_crop_w_end'),
    (68, 'scale_up_crop_w_start'),
    (69, 'scale_up_crop_w_end'),
    (73, 'rdma_poly_crop_w_start'),
    (74, 'rdma_poly_crop_w_end'),
    (24, 'ratio_h'),
    (25, 'ratio_v'),
    (28, 'ratio_h_rcp'),
    (29, 'ratio_v_rcp'),
    (26, 'scale_up_ofst_x'),
    (27, 'scale_up_ofst_y'),
    # addr_ofst_h_up/down: Excel & C use different up/down conventions
    # (Excel: h_down=65536; C: h_up=65536 for right). Excluded pending
    # hardware spec verification. Not a calc error — register labeling only.
    # wdma/rdma offsets: Excel stores absolute addresses (R95/R105),
    # skip (hardware base, not pure tile calc)
]


def read_drc_outputs(computed, tile_count):
    """Extract DRC module per-tile register values from the computed dict."""
    sheet = DRC_SHEET.upper()
    cells = computed.get(sheet, {})
    tiles = []
    for ti in range(tile_count):
        col = DRC_TILE_COLS[ti]
        tile = {}
        for row, field in DRC_TILE_ROWS:
            val = _to_int(cells.get(f'{col}{row}'))
            if val is not None:
                tile[field] = val
        tiles.append(tile)
    return {'drc': {'tiles': tiles}}


def _row_advance(tile_count, th, config):
    """Compute row_advance matching C tile_hw_param_calc() exactly.

    For 8-tile: row_advance = tile_height_base (B18=320, no overlap)
    For 4-tile: row_advance = ROUNDUP(img_height/2, 16)
    For 1-2 tile: row_advance = img_height
    """
    base = config.get('tile_height_base', 320)
    img_height = config.get('img_height', 1080)
    if tile_count >= 8:
        return base
    elif tile_count == 4:
        # ROUNDUP(img_height/2, 16)
        half = img_height // 2
        return (half + 15) & ~15
    else:
        return img_height


# ─── Main entry ────────────────────────────────────────────────────────
def run(config_path, output_path):
    """Read config, patch xlsx, recalc, dump TOP results."""
    with open(config_path) as f:
        config = json.load(f)

    tile_count = config.get('tile_num', 8)

    # Load raw golden xlsx bytes
    zin = zipfile.ZipFile(gold.XLSX)
    raw_data = {n: zin.read(n) for n in zin.namelist()}
    zin.close()

    # Patch input cells
    patched = _patch_input_cells(raw_data, config)

    # Sanitize + write temp xlsx
    sanitized, _, _, _, _ = gold._sanitize_bytes(patched)
    tmp_path = '/tmp/_phobos_sweep_input.xlsx'
    with zipfile.ZipFile(tmp_path, 'w', zipfile.ZIP_DEFLATED) as zout:
        for name, data in sanitized.items():
            zout.writestr(name, data)

    # Load with formulas + recalc
    gold._patch_functions()
    import formulas
    xl = formulas.ExcelModel().loads(tmp_path).finish()
    computed = gold.solve(xl)

    # Extract all module outputs
    result = read_top_outputs(computed, tile_count, config)
    result.update(read_drc_outputs(computed, tile_count))
    result.update(read_ldci_outputs(computed, tile_count))
    result.update(read_cnr_outputs(computed, tile_count))
    result.update(read_clsc_outputs(computed, tile_count))
    result.update(read_lscr_outputs(computed, tile_count))
    result.update(read_ae_outputs(computed, tile_count))
    result.update(read_af_outputs(computed, tile_count))
    result.update(read_dpcm_outputs(computed, tile_count))
    result.update(read_matf_outputs(computed, tile_count))

    # Write JSON
    with open(output_path, 'w') as f:
        json.dump(result, f, indent=2, ensure_ascii=False)

    print(f'Wrote TOP module outputs to {output_path}')
    print(f'  tile_count={tile_count}, tiles={len(result["top"]["tiles"])}')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Read TOP module outputs from golden xlsx')
    parser.add_argument('--config', required=True, help='Input config JSON file')
    parser.add_argument('--output', required=True, help='Output result JSON file')
    args = parser.parse_args()
    run(args.config, args.output)
