// SPDX-License-Identifier: GPL-2.0
/*
 * vi_tile_calc.c - cv190x ISP Tile Mode pre-calculation
 *
 * Implements the calc functions declared in
 * osdrv/interdrv/vi/chip/common/inc/vi_tile_ops.h.  Mirrors the formulas
 * derived from "Phobos3 ISP Tile Mode Auto Calculator" with v6 layout
 * (per-tile-shared values folded into tile_hw_param.global).
 *
 * All calc functions are pure software: they fill tile_hw_param.{global,
 * tile[]} from the inputs in tile_hw_param.{img_*, tile_num, ...}.  The
 * caller is responsible for writing the cached values into hardware.
 *
 * Geometry produced by tile_hw_param_calc():
 *   count_h x count_v = 1x1 / 2x1 / 2x2 / 2x4 for tile_num 1/2/4/8
 *   row_advance      = per-row step without overlap
 *   tw[i], th[i]     = tile width/height with guard-band
 *   row_y[i]         = tile origin in full image (no overlap)
 *   is_left[i]       = column index == 0
 *   overlap_top/bot  = guard-band on top/bottom edge for tile i
 */

/*
 * Pure software tile calc: fills tile_hw_param.{global,tile[]} from geometry
 * inputs.  vi_tile_ops.h provides types + ROUNDUP; vi_pr/VI_DBG come from
 * vi_common.h (kernel) or vi_tile_shim.h (host test, via vi_reg_types.h).
 * The kernel glue that binds these into struct tile_ops lives in vi_tile_ctrl.c;
 * the userspace unit test compiles this file directly.
 */
#include "vi_tile_ops.h"
#if defined(__KERNEL__) || defined(CONFIG_KERNEL_RHINO) || defined(CONFIG_KERNEL_RTT)
#include "vi_common.h"   /* vi_pr / VI_DBG (kernel) */
#endif

/* Excel gold ("Phobos3 ISP Tile Mode Auto Calculator", sheet1 R46/R51):
 * reg_tile_num field = 2 encodes 8-tile (2x4) mode; raw=0 disables tile mode.
 * This is a mode code, NOT the software tile count (p->tile_num=8). */
#define TILE_MODE_REG_TILE_NUM_8TILE	2u

/* AE DMA memory layout is fixed: 16 blocks for the left tile, 34 blocks per
 * row, and the weight table starts after 34x30 blocks (Excel R27/R29).
 */
#define AE_DMA_LEFT_BLK_X		16u
#define AE_DMA_TOTAL_BLK_X		34u
#define AE_DMA_TOTAL_BLK_Y		30u

/* -------------------------------------------------------------------------
 * Geometry cache - shared by every IP calc below
 * ------------------------------------------------------------------------- */
void tile_hw_param_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 gw = p->img_w_guard_band;
	u32 gh = p->img_h_guard_band;
	u32 i;

	p->count_h = (n >= 2) ? 2 : 1;
	p->count_v = n / p->count_h;

	if (n >= 8)
		p->row_advance = p->tile_height_base;
	else if (n == 4)
		p->row_advance = ROUNDUP(p->img_height / 2, 16);
	else
		p->row_advance = p->img_height;

	for (i = 0; i < TILE_NUM_MAX; i++) {
		u32 col, row;

		if (i >= n) {
			p->tw[i] = 0;
			p->th[i] = 0;
			p->col[i] = 0;
			p->row[i] = 0;
			p->is_left[i] = 0;
			p->overlap_top[i] = 0;
			p->overlap_bot[i] = 0;
			p->row_y[i] = 0;
			continue;
		}

		col = i % p->count_h;
		row = i / p->count_h;
		p->col[i] = col;
		p->row[i] = row;
		p->is_left[i] = (col == 0) ? 1 : 0;
		p->overlap_top[i] = (row > 0) ? gh : 0;
		p->overlap_bot[i] = (n <= 2) ? 0
			: ((row < p->count_v - 1) ? gh : 0);
		p->row_y[i] = row * p->row_advance;

		if (p->count_h == 1)
			p->tw[i] = p->img_width;
		else if (col == 0)
			p->tw[i] = p->img_width / 2 + gw;
		else
			p->tw[i] = p->img_width + 2 * gw - p->tw[i - 1];

		if (n == 1 || n == 2) {
			p->th[i] = p->img_height;
		} else if (n == 4) {
			u32 top_valid = ROUNDUP(p->img_height / 2, 16);

			p->th[i] = (row == 0) ? (top_valid + gh)
				: (p->img_height - top_valid + gh);
		} else {
			u32 base = p->tile_height_base;

			if (row == 0)
				p->th[i] = base + gh;
			else if (row < p->count_v - 1)
				p->th[i] = base + 2 * gh;
			else
				p->th[i] = p->img_height
					- (p->count_v - 1) * base + gh;
		}
	}
}

/* -------------------------------------------------------------------------
 * TOP - rawtop / rgbtop / yuvtop / yuvcrop / yuvdma
 * ------------------------------------------------------------------------- */
void isp_tile_top_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 gw = p->img_w_guard_band;
	u32 gh = p->img_h_guard_band;
	u32 y_stride = ROUNDUP(p->img_width, 16);

	u32 i;
	for (i = 0; i < n; i++) {
		u32 tw = p->tw[i];
		u32 th = p->th[i];
		u32 wm1 = tw - 1;
		u32 hm1 = th - 1;
		u32 is_left = p->is_left[i];
		u32 seglen = (n <= 1) ? ROUNDUP(p->img_width, 16)
			: ROUNDUP(tw - gw, 16);
		struct isp_top_tile_cfg *t = &p->tile[i].top;
		u32 s0_sx, s0_ex, s0_sy, s0_ey;
		u32 y_off, uv_off;

		t->raw_2.bits.img_widthm_1_2x  = wm1;
		t->raw_2.bits.img_heightm_1_2x = hm1;
		t->raw_3.bits.img_widthm_0  = wm1;
		t->raw_3.bits.img_heightm_0 = hm1;

		t->rgb_imgw = tw;
		t->rgb_imgh = th;
		/* Excel gold sheet1 [rgb_top]: reg_tile_mode_en=1, reg_tile_num=2 */
		t->rgb_mode.raw = 0;
		if (n > 1) {
			t->rgb_mode.bits.tile_mode_en = 1;
			t->rgb_mode.bits.tile_num     = TILE_MODE_REG_TILE_NUM_8TILE;
		}

		t->yuv_size.bits.yuv_top_imgw_m1 = wm1;
		t->yuv_size.bits.yuv_top_imgh_m1 = hm1;
		/* Excel gold sheet1 [yuv_top]: tile_mode_en=1, tile_num=2, tile_crop_enable=1 */
		t->yuv_mode.raw = 0;
		if (n > 1) {
			t->yuv_mode.bits.tile_mode_en     = 1;
			t->yuv_mode.bits.tile_num         = TILE_MODE_REG_TILE_NUM_8TILE;
			t->yuv_mode.bits.tile_crop_enable = 1;
		}
		/* [yuv_top] guard_band_ctrl:
		 *   guard_width = gw (水平物理 guard band, Excel R4 img_w_guard_band, 所有 tile 一致)
		 *   ldci_up/down_guard_band (R54-55) 及 ldci_left/right_guard_band (R52-53)
		 *   依赖 blk_w/blk_h (LDCI blk_num tunable), top_calc 无此输入, 故改由
		 *   ldci_internal_calc backfill (ldci calc 保证在 top_calc 之后运行). */
		t->yuv_gb.bits.guard_width = gw;

		s0_sx = is_left ? 0 : gw;
		s0_ex = is_left ? (tw - 1 - gw) : (tw - 1);
		s0_sy = p->overlap_top[i];
		s0_ey = (n <= 2) ? hm1
			: (p->overlap_bot[i] ? (th - 1 - gh) : hm1);

		/* per-tile yuvcrop: Y 用 crop_1(start_y+end_y) + crop_2(start_x+end_x)
		 * C 为半分辨率, 独立 crop_1/crop_2 */
		t->yuvcrop_y.bits.crop_start_y   = s0_sy;
		t->yuvcrop_y.bits.crop_end_y     = s0_ey;
		t->yuvcrop_y_x.bits.crop_start_x = s0_sx;
		t->yuvcrop_y_x.bits.crop_end_x   = s0_ex;

		t->yuvcrop_c.bits.crop_start_y   = s0_sy / 2;
		t->yuvcrop_c.bits.crop_end_y     = (s0_ey + 1) / 2 - 1;
		t->yuvcrop_c_x.bits.crop_start_x = is_left ? 0u : (gw / 2);
		t->yuvcrop_c_x.bits.crop_end_x   = is_left ? ((s0_ex + 1) / 2 - 1) : (tw / 2 - 1);

		y_off = ROUNDUP(p->row_y[i] * y_stride
				+ p->col[i] * seglen, 16);
		uv_off = ROUNDUP((p->row_y[i] / 2) * y_stride
				+ p->col[i] * seglen, 16);

		t->yuv_y_dma.offset = y_off;
		t->yuv_y_dma.stride = y_stride;
		t->yuv_y_dma.len    = seglen;
		t->yuv_y_dma.num    = 0;

		t->yuv_uv_dma.offset = uv_off;
		/* P2-FIX: Excel yuv_uv_dma stride = Y stride (1920),
		 * not half-width stride (960). NV12 UV plane uses same
		 * stride as Y plane in byte terms.
		 */
		t->yuv_uv_dma.stride = y_stride;
		t->yuv_uv_dma.len    = seglen;
		t->yuv_uv_dma.num    = 0;
	}
}

/* -------------------------------------------------------------------------
 * DRC
 *
 * All register values verified against "DRC_Tile_Mode_Auto_Calculator_
 * v1.6.xlsx" (DRC 8tile mode sheet, formulas engine re-checked per sw/sh).
 *
 * Coordinate convention: img_y_start_end and simg_y_start_end use
 * TILE-LOCAL coordinates (0-based within each tile's tm_fimg grid),
 * matching hardware expectation.
 *
 * Excel B6/B7 (subimg_x/y = img_w/(sw+1), img_h/(sh+1)) 是实数; 即使
 * sw+1/sh+1 不整除图像宽高 (如 sw_m1=33/43), 下面也按精确有理数复刻每条
 * Excel 公式; 显式 ROUNDDOWN/CEILING 按公式执行, Excel 未显式取整的
 * 小数寄存器值按四舍五入量化。中间量全用 u64/s64, 无浮点 (rv64 安全)。
 * ------------------------------------------------------------------------- */
/* Excel CEILING(x, 1), x = num/den, num >= 0, den > 0 */
static u32 drc_ceil_div(u64 num, u64 den)
{
	return (u32)((num + den - 1) / den);
}

/* Excel General 单元格读数: x = num/den, num >= 0, den > 0。
 * .5 按 round-half-even, 与 formulas 引擎/数值读取一致。
 */
static u32 drc_round_div(u64 num, u64 den)
{
	u64 q = num / den;
	u64 r = num % den;

	if (2 * r > den || (2 * r == den && (q & 1u)))
		q++;
	return (u32)q;
}

/* Excel FLOOR(x), x = num/den, den > 0 (num 可为负) */
static s64 drc_floor_div_s64(s64 num, s64 den)
{
	s64 q = num / den;

	if ((num % den) != 0 && num < 0)
		q--;
	return q;
}

/* Excel CEILING(x, 1), x = num/den, den > 0 (num 可为负) */
static s64 drc_ceil_div_s64(s64 num, s64 den)
{
	if (num >= 0)
		return (num + den - 1) / den;
	return -((-num) / den);
}

/* Excel MOD(ratio_v/2 + 64*(up_rem/sh_cnt), ratio_v), 结果 ROUNDDOWN 取整。
 * up_rem/sh_cnt 即实数 scale_up_crop_h_start (v1.6 R27/R80)。
 */
static u32 drc_mod_real(u32 ratio_v, u64 up_rem, u64 sh_cnt)
{
	u64 a = (u64)ratio_v * sh_cnt + 128ull * up_rem;
	u64 b = 2ull * sh_cnt;

	return (u32)(a / b - (u64)ratio_v * (a / (b * ratio_v)));
}

static void drc_internal_calc(struct tile_hw_param *p, u32 sw_m1, u32 sh_m1)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u64 sw_cnt = (u64)sw_m1 + 1;	/* Excel B4+1: 水平子图切分数 */
	u64 sh_cnt = (u64)sh_m1 + 1;	/* Excel B5+1: 垂直子图切分数 */
	u32 ratio_h = (u32)((u64)p->img_width * 64 / sw_cnt);
	u32 ratio_v = (u32)((u64)p->img_height * 64 / sh_cnt);
	u32 rcp_h = (u32)(sw_cnt * 65536 / p->img_width);
	u32 rcp_v = (u32)(sh_cnt * 65536 / p->img_height);
	/* Accumulate rdma/wdma offsets across tiles */
	u32 rdma_acc = 0;
	u32 wdma_acc = 0;
	u32 i;
	/* --- poly stride/bnum 用的中间量 (v1.6 R30/R70) ---
	 * pwe_left: 左tile poly w_end = FLOOR((sw+1)/2)-1 (=15)。
	 * v1.6 R70 v_down = (ph+1)*(左bnum+右bnum); 左右 bnum 相同
	 * = (pwe_left+1)*8, 故 bnum_bsum = (sw_m1+1)*8 = DMA stride。
	 */
	/* count=1 时 Excel 结果为 -1; 寄存器打包处按 6-bit 二补数截断。 */
	s32 pwe_left   = (s32)(sw_cnt / 2) - 1;
	u32 bnum_bsum  = (u32)(pwe_left + 1) * 8 * 2;
	/* --- per-row precompute (v1.6 poly_crop_h_end R35, addr_ofst_v R70-71) ---
	 * 这些字段有跨行依赖 (末行 ph 依赖前几行; vup 依赖 checker 位置累积),
	 * 故先按 row 预算, 再在 tile 循环里按 row 取。全图绝对坐标, 与 subimg 联动。 */
	s32 ph_row[TILE_NUM_MAX / 2] = {0};	/* poly_crop_h_end per row (signed: 末行可为负) */
	u32 vup_row[TILE_NUM_MAX / 2] = {0};	/* addr_ofst_v_up per row */
	u32 vdn_row[TILE_NUM_MAX / 2] = {0};	/* addr_ofst_v_down per row */
	u32 dnhs_row[TILE_NUM_MAX / 2] = {0};	/* scale_dn_crop_h_start per row */
	u32 dnhe_row[TILE_NUM_MAX / 2] = {0};	/* scale_dn_crop_h_end per row */
	u32 cv = p->count_v;
	u32 ch = p->count_h;

	if (p->img_width == 0 || p->img_height == 0 || ratio_v == 0)
		return;

	{
		u32 r;
		s32 ph_sum = 0;
		for (r = 0; r < cv; r++) {
			u32 ti  = r * ch;			/* 该 row 的左 tile 索引 */
			u32 fhr = p->th[ti] - 1;
			u32 otr = p->overlap_top[ti];
			u32 obr = p->overlap_bot[ti];
			if (r < cv - 1) {
				/* v1.6 R35: CEIL((fh-ot-ob)/B7) - 1, B7=H/sh_cnt 实数 */
				u64 eff = fhr - otr - obr;

				ph_row[r] = (s32)drc_ceil_div(eff * sh_cnt,
							      p->img_height) - 1;
				ph_sum += ph_row[r];
				vdn_row[r] = (u32)(ph_row[r] + 1) * bnum_bsum;
			} else {
				/* 末行 (Excel R35 t6): sh_m1 - Σ(前行 ph) - (count_v-1)
				 * 可为负 (极粗 subimg 下末行 sub-img 数 < tile 行数);
				 * 保持 signed 传入 dn_hs 计算, 仅寄存器写入时截 6-bit。 */
				ph_row[r] = (s32)sh_m1 - ph_sum - (s32)(cv - 1);
				vdn_row[r] = 0;	/* 末行无下方 tile */
			}
		}
		/* vup (addr_ofst_v_up) 硬件 dump frame_0 为准:
		 * v1.6 R71: blk[r] = FLOOR(valid_y[r+1]/B7) - FLOOR(valid_y[r]/B7),
		 * valid_y = row_y - overlap_top (= tile_crop_y_start)。必须用 FLOOR
		 * (含该像素的 block-mean 行号); CEIL 会取到边界之后的块。
		 * HW: {2048,2048,2816,2816,2560,2560,0,0}。
		 * (旧版 calculator R61 用 CEIL 差分 → 与硬件不符, v1.6 已改对)
		 */
		{
			u32 r;
			for (r = 0; r + 1 < cv; r++) {
				u32 tc = r * ch, tn = (r + 1) * ch;
				u64 vc = p->row_y[tc] - p->overlap_top[tc];
				u64 vn = p->row_y[tn] - p->overlap_top[tn];
				u64 blk = vn * sh_cnt / p->img_height
					- vc * sh_cnt / p->img_height;

				vup_row[r] = blk * bnum_bsum;
			}	/* vup_row[cv-1] 保持 0 (末行无上方 tile) */
		}
		/* scale_dn_crop_h_start/end per row (v1.6 R75-76 链式精确展开,
		 * B7=H/sh_cnt 实数; 非法输入产生小数 → 各自独立 ROUNDDOWN):
		 *  dn_hs[r] = FLOOR((cum*H - tcys*sh_cnt) / sh_cnt)
		 *  dn_he[r] = FLOOR(((cum+ph+1)*H - (tcys+1)*sh_cnt) / sh_cnt)
		 * 末行: dn_he=fhr; dn_hs=fhr+1-CEIL((ph+1)*H/sh_cnt)
		 * tile_crop_y_start[r] (Excel R66): r0=0, r1=thb-gh, r≥2=(thb-gh)+(r-1)*thb
		 */
		{
			u32 r;
			s32 cum = 0;
			for (r = 0; r < cv; r++) {
				u32 ti   = r * ch;
				u32 fhr  = p->th[ti] - 1;
				u32 tcys = (r == 0) ? 0
					: ((p->tile_height_base - p->img_h_guard_band)
						+ (r - 1) * p->tile_height_base);
				if (r == cv - 1) {
					s64 k = (s64)ph_row[r] + 1;
					s64 span = drc_ceil_div_s64(
						k * (s64)p->img_height,
						(s64)sh_cnt);
					s64 hs = (s64)fhr + 1 - span;

					dnhe_row[r] = fhr;
					dnhs_row[r] = (hs > 0) ? (u32)hs : 0;
				} else {
					s64 num_s = (s64)cum * p->img_height
						- (s64)tcys * (s64)sh_cnt;
					s64 cum_e = (s64)cum + ph_row[r] + 1;
					s64 num_e = cum_e * p->img_height
						- (s64)(tcys + 1) * (s64)sh_cnt;
					s64 hs = drc_floor_div_s64(num_s,
							(s64)sh_cnt);

					dnhs_row[r] = (hs > 0) ? (u32)hs : 0;
					dnhe_row[r] = (u32)drc_floor_div_s64(
							num_e, (s64)sh_cnt);
				}
				cum += ph_row[r] + 1;
			}
		}
	}

	for (i = 0; i < n; i++) {
		u32 fw = p->tw[i] - 1;
		u32 fh = p->th[i] - 1;
		u32 is_left = p->is_left[i];
		u64 up_rem;	/* valid_y*B7 的小数余数分子 (B7=H/sh_cnt) */
		u32 sx, sy;
		u32 rw_start, rw_end;	/* rdma_poly_crop */
		u32 ph_end;		/* poly_crop_h_end */
		u32 tmw, tmh;
		u32 iws, iwe;
		u32 v_up, v_down;
		u32 up_hs;	/* scale_up_crop_h_start = valid_y % subimg_y (跨 fimg_y/scale_up_ofst_y 复用) */
		u32 ro = p->row[i];	/* row index 0..count_v-1 */
		struct isp_drc_tile_cfg *c = &p->tile[i].drc;

		/* scale_up_crop_h_start (v1.6 R80): valid_y = row_y - overlap_top;
		 * start = valid_y mod B7 (实数模)
		 *       = FLOOR((valid_y*sh_cnt mod H) / sh_cnt)。
		 * 硬件确认 = {0,0,16,16,6,6,26,26}。fimg_y_start/end 与 scale_up_ofst_y 均依赖它。 */
		{
			u64 v = p->row_y[i] - p->overlap_top[i];

			up_rem = (v * sh_cnt) % p->img_height;
			up_hs = (u32)(up_rem / sh_cnt);
		}

		/* ---- simg_x_num_m1 ---- v1.6 R38:
		 *   CEIL((fimg_w_m1 + 2)/subimg_x) - 1 = CEIL((tw+1)/subimg_x) - 1
		 * 默认 tw=1088, subimg_x=60 → CEIL(1089/60)=19, sx=18。
		 * 注意分子是 tw+1 而非 tw: subimg_x 恰好整除 tw 时二者不同
		 * (如 sw_m1=59/subimg_x=32: v1.6 sx=34, 旧式只有 33)。
		 */
		sx = drc_ceil_div((u64)(fw + 2) * sw_cnt, p->img_width) - 1;

		/* ---- simg_y_num_m1 ---- v1.6 Excel R39 (按行分档):
		 *   row0        : CEIL((fh+1)/subimg_y) 再偶数对齐
		 *   row1..row-2 : CEIL((fh+1)/subimg_y) + 1
		 *   末行 row-1  : CEIL((fh+1)/subimg_y) - 1
		 * (旧代码非末行统一偶数对齐、末行用 FLOOR, 仅 31/35 巧合, 47/23 等暴露偏差) */
		{
			u64 c1num = (u64)(fh + 1) * sh_cnt;	/* (fh+1)*B7 分子 */

			if (ro == 0)
				/* v1.6 R39: CEILING((fh+1)/B7, 2) */
				sy = 2u * drc_ceil_div(c1num, 2ull * p->img_height);
			else if (ro == p->count_v - 1)
				sy = drc_ceil_div(c1num, p->img_height) - 1u;
			else
				sy = drc_ceil_div(c1num, p->img_height) + 1u;
		}

		/* ---- POLY_CROP_W (0xCC) ---- 硬件 dump frame_0 为准
		 * w_end:  左=FLOOR((sw+1)/2)-1=pwe_left(15), 右=simg_x_num_m1=sx(18)
		 * w_start:左=0, 右=右w_end - pwe_left (=18-15=3)
		 * h_start=0, h_end=ph_row[ro] (跨行预算)
		 * (v1.6 R32-33: 右tile w_start/w_end = sx-pwe_left / sx, 与硬件 dump 3/18 一致)
		 */
		{
			u32 pw_end_r = sx;			/* 右tile poly w_end = simg_x_num_m1 */
			u32 pw_str_r = pw_end_r - (u32)pwe_left; /* 右tile poly w_start */
			ph_end = (u32)ph_row[ro] & 0x3f;	/* 6-bit field, 负值按二补数截断 */
			c->poly_crop_w.raw =
				(1u << 31)			/* en */
				| (ph_end << 22)		/* h_end [27:22] */
				| (0u << 16)			/* h_start [21:16] */
				| (is_left
					? (((u32)pwe_left & 0x3fu) << 6) | 0u /* left */
					: (pw_end_r << 6) | pw_str_r	/* right */
				  );
		}

		/* ---- RDMA_POLY_CROP (0x28) ---- v1.6 R82-86:
		 *   w_start: left=0, right=1
		 *   w_end:   left=sx=18, right=sx+1=19
		 *   h_start: 0
		 *   h_end:   sy (=simg_y_num_m1)
		 *   en: simg_x_num (sx+1) 为奇数, 即 sx 偶数时打开; sx 奇数时关闭
		 */
		rw_start = is_left ? 0 : 1;
		rw_end   = is_left ? sx : (sx + 1);
		c->rdma_poly_crop.raw =
			(((sx & 1u) ? 0u : 1u) << 31)	/* en = IF(MOD(sx,2),0,1) */
			| (sy << 22)			/* h_end [27:22] */
			| (0u << 16)			/* h_start [21:16] */
			| (rw_end << 6)			/* w_end [11:6] */
			| (rw_start << 0);		/* w_start [5:0] */

		/* ---- TILE_FULL_IMAGE (0xD0) ----
		 * tmw = (sx+1) * B6 - 1 = 19*60-1=1139
		 * tmh = (sy+1) * B7 - 1  e.g. (14+1)*30-1=449
		 * (B6/B7 实数; 非整除输入产生小数 → ROUNDDOWN 取整)
		 */
		tmw = drc_round_div((u64)(sx + 1) * p->img_width - sw_cnt, sw_cnt);
		tmh = drc_round_div((u64)(sy + 1) * p->img_height - sh_cnt, sh_cnt);

		/* ---- insert / crop w ----
		 * iws/cws: left=0, right=tmw-fw (=1139-1087=52)
		 * iwe/cwe: left=fw(=1087), right=tmw(=1139)
		 */
		iws = is_left ? 0 : (tmw - fw);
		iwe = is_left ? fw : tmw;

		/* v1.6 R41/46/72/77: 8-tile 下 crop/insert/scale crop 全开;
		 * R93: ISODD(insert_w_start) 按原始小数的整数部分判断。
		 */
		c->crop_en = 1;
		c->insert_en = 1;
		c->scale_dn_crop_en = 1;
		c->scale_up_crop_en = 1;
		c->bayer_flip = 0;
		if (!is_left) {
			u64 raw_iws = (u64)(sx + 1) * p->img_width
				- (u64)(fw + 1) * sw_cnt;

			c->bayer_flip = (u32)((raw_iws / sw_cnt) & 1u);
		}

		/* ---- img_y_start_end (0x118) ---- 硬件 dump frame_0 为准
		 * fimg_y_start = scale_up_crop_h_start(=up_hs), fimg_y_end = scale_up_crop_h_end。
		 * HW: ys={0,0,16,16,6,6,26,26} ye={383,383,463,463,453,453,209,209}。
		 * (Excel fimg_y 列填 0/tmh, 但 Excel 自己的 scale_up_crop_h 列即硬件值,
		 *  Excel 内部两列不自洽; 以硬件为准) */
		c->img_y_start_end.bits.fimg_y_start = up_hs;
			c->img_y_start_end.bits.fimg_y_end   = up_hs + p->th[i] - 1;

		/* ---- simg_y_start_end (0x114) ----
		 * TILE-LOCAL simg coordinates.
		 * simg_y_start [5:0]=0, simg_y_end [11:6]=sy.
		 * NOTE: 6-bit fields, NOT 16-bit like other *_start_end registers.
		 */
		c->simg_y_start_end.bits.simg_y_start = 0u;
			c->simg_y_start_end.bits.simg_y_end   = sy;

		/* ---- addr_ofst_v_up/down (v1.6 R70-71, byte addresses) ----
		 * 由 per-row 预算 (ph_row / checker 累积) 得到, 与 subimg 联动。
		 * v_down = (ph_row[ro]+1) * bnum_bsum (非末行), 末行=0
		 * v_up   = vup_row[ro] (末行=0)
		 */
		v_up   = (ro == p->count_v - 1) ? 0 : vup_row[ro];
		v_down = (ro == p->count_v - 1) ? 0 : vdn_row[ro];
		c->addr_ofst_v_up.bits.addr_ofst_v_up = v_up;
		c->addr_ofst_v_down.bits.addr_ofst_v_down = v_down;

		/* ---- scale_dn_crop_w (0xEC) / scale_up_crop_w (0xF4) ----
		 * w_start=0, w_end=tmw(=1139) for all tiles.
		 * Register layout: [13:0] start, [29:16] end.
		 */
		c->scale_dn_crop_w.bits.scale_dn_crop_w_end   = tmw;
			c->scale_dn_crop_w.bits.scale_dn_crop_w_start = 0u;
		c->scale_up_crop_w.bits.scale_up_crop_w_end   = tmw;
			c->scale_up_crop_w.bits.scale_up_crop_w_start = 0u;

		/* ---- scale_dn_crop_h (0xF0) ---- Excel R65-66, per-row 预算 */
		c->scale_dn_crop_h.bits.scale_dn_crop_h_start = dnhs_row[ro];
		c->scale_dn_crop_h.bits.scale_dn_crop_h_end   = dnhe_row[ro];

		/* ---- scale_up_crop_h (0xF8) ----
		 * up_h_start = up_hs (valid_y % subimg_y, 已在循环顶部算)
		 * end = start + th - 1 (th includes guard-band).
		 */
		c->scale_up_crop_h.bits.scale_up_crop_h_start = up_hs;
			c->scale_up_crop_h.bits.scale_up_crop_h_end   = up_hs + p->th[i] - 1;

		/* ---- write per-tile registers ---- */
		/* fimg_size: fimg_w_m1 [13:0], fimg_h_m1 [29:16] */
		c->fimg_size.bits.fimg_w_m1 = fw;
			c->fimg_size.bits.fimg_h_m1 = fh;
		/* simg_num: sx [5:0], sy [13:8], tm_simg_x [21:16], tm_simg_y [29:24]
		 * Excel DRC8 R22/R23: tm_simg_x/y_num_m1 = full-image simg 切分数 - 1
		 *   = CEIL(img_width/subimg_x)-1 = 31, CEIL(img_height/subimg_y)-1 = 35
		 *   (global, 所有 tile 相同) */
		c->simg_num.bits.simg_x_num_m1 = sx;
			c->simg_num.bits.simg_y_num_m1 = sy;
		c->simg_num.bits.tm_simg_x_num_m1 = sw_m1;	/* v1.6 R22 = B4 */
		c->simg_num.bits.tm_simg_y_num_m1 = sh_m1;	/* v1.6 R23 = B5 */
		/* tile_full_image: tmw [13:0], tmh [29:16] */
		c->tile_full_image.bits.tm_fimg_w = tmw;
			c->tile_full_image.bits.tm_fimg_h = tmh;
		/* out_crop_w: start [13:0]=iws, end [29:16]=iwe */
		c->out_crop_w.bits.crop_w_start = iws;
			c->out_crop_w.bits.crop_w_end   = iwe;
		/* out_crop_h: start [13:0]=0, end [29:16]=fh */
		c->out_crop_h.bits.crop_h_start = 0u;
			c->out_crop_h.bits.crop_h_end   = fh;
		/* src_insert_w: start [13:0]=iws, end [29:16]=iwe */
		c->src_insert_w.bits.insert_w_start = iws;
			c->src_insert_w.bits.insert_w_end   = iwe;
		/* src_insert_h: start [13:0]=0, end [29:16]=fh */
		c->src_insert_h.bits.insert_h_start = 0u;
			c->src_insert_h.bits.insert_h_end   = fh;
		c->tile_mode.bits.tm = (n <= 1) ? 0 : n;
		c->simg_size.bits.ratio_h = ratio_h & 0xFFFFu;
			c->simg_size.bits.ratio_v = ratio_v & 0xFFFFu;
		c->simg_size_rcp.bits.ratio_h_rcp = rcp_h;
			c->simg_size_rcp.bits.ratio_v_rcp = rcp_v;
		/* scale_up_ofst_x/y (硬件 dump frame_0 为准):
		 * x = ratio_h/2 (横向插值初始).
		 * y = MOD(ratio_v/2 + 64*scale_up_crop_h_start, ratio_v)。
		 *   系数 64 = Q6 相位单位 (1 像素=64 相位), tile mode 下需偏移 64*insert 点数。
		 *   (Excel R27 全填 ratio_v/2=960, 与硬件 {960,960,64,64,1344,1344,704,704} 不符, 以硬件为准) */
		/* v1.6 R26 = ratio_h/2; 非整除输入可为 .5, 统一按读数规则量化 */
		c->scale_up_offset.bits.scale_up_ofst_x = drc_round_div(ratio_h, 2u);
			c->scale_up_offset.bits.scale_up_ofst_y =
				(u32)drc_mod_real(ratio_v, up_rem, sh_cnt);
		/* addr_ofst_h_down/up (Excel R77-78, 硬件 trace/dump 确认 FRAME0):
		 * down = 0x10000 (Q16=1.0), up = 0。左右 tile 相同。
		 * (Excel 注释为逐帧: FRAME1 down=0/up=0x10000, FRAME2=FRAME0; 当前驱动
		 *  不做逐帧覆写, calc 代表 FRAME0 基值。旧代码把 up/down 配反且加 left/right
		 *  条件, 与 Excel+硬件 dump 均不符, 此处修正。) */
		c->addr_ofst_h_up.bits.addr_ofst_h_up = 0u;
		c->addr_ofst_h_down.bits.addr_ofst_h_down = (1u << 16);	/* Q16: 1.0 */

		/* simg_pxl_num_rcp (v1.6 R51-54):
		 * ROUNDDOWN(2^20/((B6+a)*(B7+b)))
		 * = FLOOR(2^20*sw_cnt*sh_cnt / ((W+a*sw_cnt)*(H+b*sh_cnt)))
		 */
		{
			u64 num = (1ull << 20) * sw_cnt * sh_cnt;
			u64 wh  = (u64)p->img_width * p->img_height;
			u64 hs  = sw_cnt * p->img_height;
			u64 ws  = (u64)p->img_width * sh_cnt;

			c->simg_pxl_rcp_00.bits.simg_pxl_num_rcp_yn_xn =
				(u32)(num / wh);
			c->simg_pxl_rcp_01.bits.simg_pxl_num_rcp_yn_xe =
				(u32)(num / (wh + hs));
			c->simg_pxl_rcp_10.bits.simg_pxl_num_rcp_ye_xn =
				(u32)(num / (wh + ws));
			c->simg_pxl_rcp_11.bits.simg_pxl_num_rcp_ye_xe =
				(u32)(num / (wh + ws + hs + sw_cnt * sh_cnt));
		}

			/* ---- DMA parameters (v1.6 DRC8 R96-R147) ----
			 * stride = (sw_m1+1)*8 (整行 poly 字节, R100/R119)
			 *   非 roundup 到 256: Excel 公式直给, full_simg_x 4对齐 → *8 已 16 对齐。
			 * WDMA seglen = poly_bytes = (pwe_left+1)*8 (左tile poly 行, R111)
			 * RDMA seglen = 8*(sx+1) (整 tile simg 行宽, R121)
			 * RDMA 右tile offset = (sw_m1 - sx)*8 (v1.6 R116:
			 *   CEILING(reg_subimg_width - poly_crop_w_end_right)*8)
			 */
		{
			u32 poly_bytes  = (u32)(pwe_left + 1) * 8;
			u32 dma_stride  = (u32)(sw_cnt * 8);
			u32 rdma_len    = 8 * (sx + 1);
			u32 rdma_roff   = (sw_m1 - sx) * 8;

			/* ---- DMA: WDMA (blk_mean output) ---- */
			if (is_left) {
				c->wdma.offset = wdma_acc;
				c->wdma.stride = dma_stride;
				c->wdma.len = poly_bytes;
				c->wdma.num = 0;	/* Excel 无 reg_segnum → 不配 (sel=0 HW) */
			} else {
				c->wdma.offset = wdma_acc + poly_bytes;
				c->wdma.stride = dma_stride;
				c->wdma.len = poly_bytes;
				c->wdma.num = 0;	/* Excel 无 reg_segnum → 不配 (sel=0 HW) */
				if (ro < p->count_v - 1)
					/* v1.6 R106: WDMA 基址按 stride*(poly_h_end+1)
					 * 逐行累加; 4对齐时恰等 v_down, 非整除输入二者不同。
					 */
					wdma_acc += (u32)(ph_row[ro] + 1) * dma_stride;
			}

			/* ---- DMA: RDMA (poly_in read for up-scale) ---- */
			if (is_left) {
				c->rdma.offset = rdma_acc;
				c->rdma.stride = dma_stride;
				c->rdma.len    = rdma_len;
				c->rdma.num    = 0;	/* Excel 无 reg_segnum → 不配 (sel=0 HW) */
			} else {
				c->rdma.offset = rdma_acc + rdma_roff;
				c->rdma.stride = dma_stride;
				c->rdma.len    = rdma_len;
				c->rdma.num    = 0;	/* Excel 无 reg_segnum → 不配 (sel=0 HW) */
								rdma_acc += v_up;
			}
		}
	}

}

void isp_tile_drc_calc(struct tile_hw_param *p)
{
	drc_internal_calc(p, 31, 35);
}

void isp_tile_drc_update(struct tile_hw_param *p, u32 sw_m1, u32 sh_m1)
{
	vi_pr(VI_DBG, "DRC update: sw_m1=%u, sh_m1=%u\n", sw_m1, sh_m1);

	drc_internal_calc(p, sw_m1, sh_m1);
}

/* -------------------------------------------------------------------------
 * CNR
 * ------------------------------------------------------------------------- */
static void cnr_internal_calc(struct tile_hw_param *p, u32 scale)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 gw = p->img_w_guard_band / 2;	/* half-width guard band = 64 */
	u32 gh = p->img_h_guard_band;		/* = 64 */
	u32 full_w = (n <= 1) ? p->img_width : (p->img_width / 2); /* = 960 */
	u32 imgw = full_w / 2 + gw;		/* = 544, constant across tiles */

	/* ---- DMA accumulator (Excel K33-K34) ---- */
	u32 rdma_acc = 0;
	u32 wdma_acc = 0;

	u32 i;
	for (i = 0; i < n; i++) {
		u32 th = p->th[i];
		u32 is_left = p->is_left[i];
		struct isp_cnr_tile_cfg *c = &p->tile[i].cnr;

		/* --- img size (Excel K17-K18) --- */
		c->imgw = imgw;
		c->imgh = th;

		/* --- ppm_crop (Excel A-B columns, per-tile) --- */
		c->ppm_xs = is_left ? 0 : (full_w - imgw);	/* 0 or 416 */
		c->ppm_xe = is_left ? (imgw - 1) : (full_w - 1); /* 543 or 959 */
		c->ppm_ys = p->overlap_top[i];
		c->ppm_ye = p->overlap_bot[i] ? (th - 1 - gh) : (th - 1);

		/* --- motion (÷4) --- */
		c->motion_imgw_m1 = (imgw + 3) / 4 - 1;
		c->motion_imgh_m1 = (th + 3) / 4 - 1;
		c->motion_ppm_xs  = (c->ppm_xs + 3) / 4;
		c->motion_ppm_xe  = (c->ppm_xe + 1 + 3) / 4 - 1;
		c->motion_ppm_ys  = (c->ppm_ys + 3) / 4;
		c->motion_ppm_ye  = (c->ppm_ye + 1 + 3) / 4 - 1;

		/* --- scl down --- */
		c->scl_ys = c->ppm_ys / scale;
		c->scl_ye = (c->ppm_ye + 1) / scale;

		/* --- tile_mode (Excel K16) --- */
		c->tile_mode = n - 1;

		/* --- LCA src img size (Excel K17-K18) --- */
		c->lca_src_img_h.raw = imgw;	/* = 544 */
		c->lca_src_img_v.raw = th;		/* per-tile height */

		/* --- LCA sub img size (Excel K19-K20) ---
		 * sub_img = src_img / scale (÷8)
		 */
		c->lca_sub_img_h.raw = imgw / scale;	/* = 68 */
		c->lca_sub_img_v.raw = th / scale;		/* per-tile */

		/* --- LCA scale factor (Excel K21-K24) ---
		 * init_ofs: fixed -32768; sfact: 65536/scale = 8192
		 */
		c->lca_h_sfact_init_ofs.bits.cnr_lca_h_sfact_init_ofs = (u32)(-32768 & 0x1FFFF);
		c->lca_v_sfact_init_ofs.bits.cnr_lca_v_sfact_init_ofs = (u32)(-32768 & 0x1FFFF);
		c->lca_h_sfact.raw = 65536u / scale;
		c->lca_v_sfact.raw = 65536u / scale;

		/* --- RDMA img size (Excel K25-K26) ---
		 * rdma_img_w = sub_img_h (even), rdma_img_h = sub_img_v
		 */
		c->rdma_img_w.raw = c->lca_sub_img_h.raw;	/* = 68 */
		c->rdma_img_h = c->lca_sub_img_v.raw;	/* per-tile */

		/* --- SCL down in crop (Excel K27-K31) --- */
		c->scl_down_crop_en.raw = 1;
		c->scl_down_crop_sx.raw = is_left ? 0 : gw;		/* 0 or 64 */
		c->scl_down_crop_ex.raw = is_left ? (imgw - gw - 1) : (imgw - 1); /* 479 or 543 */
		/* Excel: left=479, right=543. 479=imgw-65? imgw-gw-1=544-64-1=479 */
		c->scl_down_crop_sy.raw = p->overlap_top[i];	/* 0 or 64 */
		{
			u32 valid_h = th - p->overlap_top[i] - p->overlap_bot[i];
			c->scl_down_crop_ey.raw = p->overlap_top[i] + valid_h - 1;
		}

		/* --- subimg_w (Excel K32 = N5 = CEIL(full_img_w/scale)) ---
		 * 随 scale 变 (scale=8→120, scale=16→60), 不可硬编码。 */
		c->subimg_w.raw = (full_w + scale - 1) / scale;

		/* --- DMA (Excel K33-K34, K44) ---
		 * wdma_stride (K44) = ROUNDUP(subimg_w*3, 16), 随 scale 变
		 * (scale=8→368, scale=16→192)。 */
		c->wdma.stride = ((c->subimg_w.raw * 3 + 15) / 16) * 16;
		if (is_left) {
			c->rdma.offset = rdma_acc;
			c->wdma.offset = wdma_acc;
		} else {
			/* T1 offset: rdma=sub_img_h*2+20=156, wdma=sub_img_h*2+44=180 (constant) */
			c->rdma.offset = rdma_acc + c->lca_sub_img_h.raw * 2 + 20;
			c->wdma.offset = wdma_acc + c->lca_sub_img_h.raw * 2 + 44;
			/* rdma row_step varies by rdma_img_h; wdma always 40*stride */
			{
				u32 r_lines = (c->rdma_img_h * 2 + 2) / 3;
				r_lines = (r_lines + 7) & ~7u;
				rdma_acc += r_lines * c->wdma.stride;
			}
			wdma_acc += 40 * c->wdma.stride;
		}
		/* --- IFE2 out crop (Excel K35) --- */
		c->ife2_out_crop_en.raw = 0;

		/* --- SCL down ctrl (Excel K38-K39) ---
		 * scl_down_mode (K39) = IF(scale==8, 1, 2), 随 scale 变。 */
		c->scl_down_ctrl.bits.scl_down_ctrl_en = 1;
		c->scl_down_ctrl.bits.scl_down_mode = (scale == 8) ? 1 : 2;

		/* --- MMP SCL input (Excel K40-K41) --- */
		c->mmp_scl_size.bits.mmp_scl_in_imgw = imgw / 2;		/* = 272 */
		c->mmp_scl_size.bits.mmp_scl_in_imgh = th / 4;		/* per-tile */
	}

	p->global.cnr_scale = scale;
	p->global.cnr_full_img_w = full_w;
}

void isp_tile_cnr_calc(struct tile_hw_param *p)
{
	cnr_internal_calc(p, 8);
}

void isp_tile_cnr_update(struct tile_hw_param *p, u32 scale)
{
	cnr_internal_calc(p, scale);
}

/* -------------------------------------------------------------------------
 * LDCI - per-tile LDCI regs + top yuv guard-band (R52-55) backfill.
 *
 * 严格照搬 Excel "ldci 8tile mode" sheet 公式 (D/E/G...S 列), 使 blk_num_h/v
 * 任意取值 (含 59/15 与 62/34) 均与 Excel 对齐。关键: valid_left 用
 * blkmean_left*blk_w (Excel B10), 非 img_width/2; blk_num_v / v_blkmean / DMA
 * offset 基于全图绝对 y 坐标 (Excel I 列), 非 tile 局部高度。
 *
 * 记号 (对应 Excel cell): blk_w=D34, blk_h=D35, e47=左h_blkmean=CEIL(blk_ht/2),
 * B10=valid_left=e47*blk_w, G4=右tile起点x=img_w-tw_left, G2=tw_left-1,
 * h_full=blk_ht, lmap_stride=CEIL(h_full/16)*16。
 * ------------------------------------------------------------------------- */
static void ldci_internal_calc(struct tile_hw_param *p,
			       u32 blk_ht, u32 blk_vt,
			       u32 histsample, u32 pixel_align,
			       u32 roi_x, u32 roi_y, u32 roi_w, u32 roi_h)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 blk_w = ((p->img_width / blk_ht) / 2) * 2;
	u32 blk_h = ((p->img_height / blk_vt) / 2) * 2;
	u32 rcp_h = (blk_w == 0) ? 0 : ((1u << 16) / blk_w);
	u32 rcp_v = (blk_h == 0) ? 0 : ((1u << 16) / blk_h);
	u32 rcp = (blk_w == 0 || blk_h == 0) ? 0
		: ((1u << 27) / (blk_w * blk_h));
	u32 i;

	/* Excel 中间量 (all-tile 共用) */
	u32 e47        = (blk_ht + 1) / 2;		/* CEIL(blk_ht/2) = 左 h_blkmean */
	u32 valid_left = e47 * blk_w;			/* Excel B10 */
	u32 h_full     = blk_ht;			/* Excel R48 */
	u32 lmap_stride = ((h_full + 15) / 16) * 16;	/* CEIL(h_full/16)*16 */
	u32 tw_left    = (p->count_h == 1) ? p->img_width
					   : (p->img_width / 2 + p->img_w_guard_band);
	u32 g4         = p->img_width - tw_left;	/* 右 tile 起点 x (Excel G4) */
	u32 g2         = tw_left - 1;			/* 左 tile 终点 x (Excel G2) */
	u32 crop_wstr_r = (blk_w == 0) ? 0		/* 右 crop_w_str: CEIL(g4/blk_w)*blk_w-g4 */
			: (((g4 + blk_w - 1) / blk_w) * blk_w - g4);
	u32 g47        = (blk_ht >= e47) ? (blk_ht - e47) : 0;	/* 右 h_blkmean */
	u32 g57        = (blk_w == 0) ? 0		/* 右 rdma 增量 (Excel G57) */
			: (((g4 + blk_w - 1) / blk_w) - 2);

	/* band 边界 (Excel B13/B14/B15/B16): 逐纵向 tile-row 的 valid-zone y 上界 */
	u32 thb        = p->tile_height_base;
	u32 band_lo[TILE_NUM_MAX] = {0};
	u32 band_hi[TILE_NUM_MAX] = {0};

	/* v_blkmean 累减: e63/i63/m63/q63 = FLOOR((band_end-39)/blk_h) - 前累积
	 * band_end 用全图绝对 y (Excel I2/I8/I14/B4) */
	u32 vbm_cum = 0;			/* 已累积的 v_blkmean (供 lmap/rdma 用) */
	u32 lmap_left_acc = 0;			/* 左 tile lmap 基址 = Σprev_v_blkmean*stride */

	for (i = 0; i < n; i++) {
		u32 tw = p->tw[i];
		u32 th = p->th[i];
		u32 is_left = p->is_left[i];
		u32 row = p->row[i];
		u32 start_y = p->row_y[i] - p->overlap_top[i];	/* 全图绝对起点 y (Excel I7/I13/I19) */
		u32 end_y   = start_y + th - 1;			/* 全图绝对终点 y (Excel I2/I8/I14) */
		u32 floory  = (blk_h == 0) ? 0 : (start_y / blk_h);
		struct isp_ldci_tile_cfg *c = &p->tile[i].ldci;
		u32 bnh, bnv, v_blkmean;
		u32 sa_y;

		/* 纵向带边界: top-row band_hi=thb, 中间 = row 累积*thb, 末 row = img_height */
		band_lo[i] = row * thb;
		band_hi[i] = (row == p->count_v - 1) ? p->img_height : ((row + 1) * thb);

		c->crop_en.raw = 0;
		c->crop_en.bits.ldci_crop_enable = 1;
		c->crop_w.raw = 0;
		c->crop_w.bits.ldci_crop_w_str = is_left ? 0 : crop_wstr_r;	/* R40 */
		c->crop_w.bits.ldci_crop_w_end = tw - 1;			/* R41 */
		c->crop_h.raw = 0;
		c->crop_h.bits.ldci_crop_h_str = 0;
		c->crop_h.bits.ldci_crop_h_end = th - 1;			/* R43 */

		/* blk_num_h (R46): 左=CEIL(tw_left/blk_w); 右=h_full-CEIL(g4/blk_w) */
		if (is_left)
			bnh = (blk_w == 0) ? 0 : ((tw_left + blk_w - 1) / blk_w);
		else
			bnh = (blk_w == 0) ? 0 : (h_full - ((g4 + blk_w - 1) / blk_w));
		c->blk_num.raw = 0;
		c->blk_num.bits.ldci_blk_num_h = bnh;
		c->blk_num.bits.ldci_blk_num_h_fullimage = h_full;		/* R48 */
		/* blk_num_h_blkmean (R47): 左=CEIL(blk_ht/2); 右=blk_ht-左 */
		c->blk_num.bits.ldci_blk_num_h_blkmean = is_left ? e47 : g47;

		/* blk_num_v (R62): 全图绝对坐标
		 *  top-row (row0): CEIL((end_y+1)/blk_h)+2
		 *  中间 row:       min(CEIL((end_y+1)/blk_h)+2, blk_vt) - (floory>=2 ? floory-2 : 0)
		 *  末 row:         blk_vt - (floory>=2 ? floory-2 : floory) */
		if (blk_h == 0) {
			bnv = 0;
		} else if (row == 0) {
			bnv = ((end_y + 1 + blk_h - 1) / blk_h) + 2;
		} else if (row == p->count_v - 1) {
			u32 corr = (floory >= 2) ? (floory - 2) : floory;
			bnv = blk_vt - corr;
		} else {
			u32 base = ((end_y + 1 + blk_h - 1) / blk_h) + 2;
			u32 corr = (floory >= 2) ? (floory - 2) : 0;
			if (base > blk_vt)
				base = blk_vt;
			bnv = base - corr;
		}
		c->blk_num.bits.ldci_blk_num_v = bnv;

		/* v_blkmean (R63) 累减: 前 row 用 FLOOR((end_y-39)/blk_h)-前累积 (E63/I63/M63);
		 * 末 row 用 FLOOR(img_height/blk_h)-前累积 (Q63, 注意无 -39)。
		 * 同一 row 的左右 tile v_blkmean 相同; 仅左 tile 计算并推进累积,
		 * 右 tile 直接复用左 tile (i-1) 已算值。 */
		if (is_left) {
			u32 floor_bm;
			if (row == p->count_v - 1)
				floor_bm = (blk_h == 0) ? 0 : (p->img_height / blk_h);
			else
				floor_bm = (blk_h == 0 || end_y < 39) ? 0
					: ((end_y - 39) / blk_h);
			v_blkmean = (floor_bm >= vbm_cum) ? (floor_bm - vbm_cum) : 0;
		} else {
			v_blkmean = p->tile[i - 1].ldci.blk_num_v_blkmean;
		}
		c->blk_num_v_blkmean = v_blkmean;

		c->tile_pad.raw = 0;
		c->tile_pad.bits.ldci_tile_vir_width_lft = 0;	/* R44 fix 0 */
		c->tile_pad.bits.ldci_tile_vir_width_rgt = 0;	/* R45 fix 0 */
		/* l_pad/r_pad (R58-59): 左 tile l=0,r=2; 右 tile l=2,r=0 */
		c->tile_pad.bits.ldci_left_padding_blk  = is_left ? 0 : 2;
		c->tile_pad.bits.ldci_right_padding_blk = is_left ? 2 : 0;

		/* start_axis_y (R60): 全图绝对 start_y % blk_h; top-row=0 */
		sa_y = (blk_h == 0 || row == 0) ? 0 : (start_y % blk_h);
		c->down_restrict.raw = 0;
		c->down_restrict.bits.ldci_starting_axis_y = sa_y;
		/* up_no_pad (R61): top-row=0; 否则 MIN(FLOOR(start_y/blk_h), 2) */
		c->down_restrict.bits.ldci_up_no_padding_blk =
			(row == 0) ? 0 : ((floory >= 2) ? 2 : floory);

		/* ROI (Excel R49-54): band 谓词 + valid_left=B10
		 *  roi_start_x: 左=IF(roi_x>B10,0,roi_x); 右=IF(roi_x>B10,roi_x-B10,0)
		 *  roi_width:   左=roi_w;                 右=IF(roi_x>B10,roi_w,roi_w+roi_x-B10)
		 *  roi_start_y: row0=roi_y; 否则 IF(roi_y>band_lo,roi_y-band_lo,0)
		 *  roi_height:  IF(roi_y>=band_hi || roi_y+roi_h<=band_lo, 0,
		 *                  MIN(roi_y+roi_h,band_hi)-MAX(roi_y,band_lo))
		 *  roi_en_off:  左=NOT(roi_x<B10 && roi_x+roi_w>=0     && roi_y<band_hi && roi_y+roi_h>=band_lo)
		 *               右=NOT(roi_x<B12 && roi_x+roi_w>=B10   && roi_y<band_hi && roi_y+roi_h>=band_lo)
		 *  1st_pix:     左=0; 右=MOD(B10, hist+1) */
		{
			u32 lo = band_lo[i], hi = band_hi[i];
			s32 ry_hi = (s32)roi_y;
			s32 rw_end = (s32)roi_y + (s32)roi_h;
			int y_ov = (ry_hi < (s32)hi) && (rw_end >= (s32)lo);
			int x_ov = is_left
				? ((s32)roi_x < (s32)valid_left && (s32)roi_x + (s32)roi_w >= 0)
				: ((s32)roi_x < (s32)p->img_width && (s32)roi_x + (s32)roi_w >= (s32)valid_left);
			c->roi_ctl.raw = 0;
			c->roi_ctl.bits.dci_histsample_step = histsample;	/* R22 入参 */
			c->roi_ctl.bits.dci_roi_en_one_tile_off = (y_ov && x_ov) ? 0 : 1;
			c->roi_ctl.bits.dci_roi_enable = (y_ov && x_ov) ? 0 : 1;

			c->roi_axis_0.raw = 0;
			if (is_left)
				c->roi_axis_0.bits.dci_roi_start_x = (roi_x > valid_left) ? 0 : roi_x;
			else
				c->roi_axis_0.bits.dci_roi_start_x = (roi_x > valid_left) ? (roi_x - valid_left) : 0;
			c->roi_axis_0.bits.dci_roi_start_y = (row == 0) ? roi_y
				: ((roi_y > lo) ? (roi_y - lo) : 0);

			c->roi_axis_1.raw = 0;
			if (is_left)
				c->roi_axis_1.bits.dci_roi_width = roi_w;
			else
				c->roi_axis_1.bits.dci_roi_width = (roi_x > valid_left) ? roi_w
					: (u32)((s32)roi_w + (s32)roi_x - (s32)valid_left);
			{
				s32 top = (ry_hi > (s32)lo) ? ry_hi : (s32)lo;
				s32 bot = (rw_end < (s32)hi) ? rw_end : (s32)hi;
				int empty = (ry_hi >= (s32)hi) || (rw_end <= (s32)lo);
				c->roi_axis_1.bits.dci_roi_height = empty ? 0u : (u32)(bot - top);
			}
			c->first_pix_step = is_left ? 0 : (valid_left % (histsample + 1));
		}

		/* DMA offsets (Excel R56-57)
		 *  lmap_wdma: 左=Σprev_v_blkmean*stride; 右=左+左tile_h_blkmean(=e47)
		 *  rdma:      左=(floory>=2)?(floory-2)*stride:0; 右=左+g57 */
		if (is_left) {
			c->lmap_wdma.offset = lmap_left_acc;
			c->rdma.offset = (floory >= 2) ? (floory - 2) * lmap_stride : 0;
		} else {
			c->lmap_wdma.offset = lmap_left_acc + e47;
			c->rdma.offset = p->tile[i - 1].ldci.rdma.offset + g57;
			/* 一行处理完 (左+右), 推进累积供下一行左 tile */
			vbm_cum += v_blkmean;
			lmap_left_acc = vbm_cum * lmap_stride;
		}

		/* top yuv guard-band 回填 (Excel top sheet R52-55, 依赖 blk_w/blk_h)
		 *  R52 left_gb:  左tile=0;              右tile=blk_w*e47-g4-crop_wstr_r
		 *  R53 right_gb: 左tile=g2+1-blk_w*e47; 右tile=0
		 *  R54 up_gb:    row0=0; 否则 vbm_before_row*blk_h - start_y
		 *  R55 down_gb:  末row=0; 否则 (end_y+1) - vbm_thru_row*blk_h */
		{
			union reg_yuv_top_ldci_tile_mode_ctrl_2 *lr = &p->tile[i].top.yuv_ldci_lr;
			u32 up_gb, down_gb;
			/* vbm_before: 本 row 之前已累积的 v_blkmean;
			 * vbm_thru:   含本 row 的累积。左 tile 时 vbm_cum 尚未加本行,
			 * 右 tile 时已加本行 v_blkmean, 故分别换算。 */
			u32 vbm_before = is_left ? vbm_cum : (vbm_cum - v_blkmean);
			u32 vbm_thru   = vbm_before + v_blkmean;

			lr->bits.ldci_left_guard_band  = is_left ? 0u
				: (blk_w * e47 - g4 - crop_wstr_r);
			lr->bits.ldci_right_guard_band = is_left
				? (g2 + 1 - blk_w * e47) : 0u;

			up_gb = (row == 0) ? 0u
				: (vbm_before * blk_h - start_y);
			down_gb = (row == p->count_v - 1) ? 0u
				: ((end_y + 1) - vbm_thru * blk_h);
			p->tile[i].top.yuv_gb.bits.ldci_up_guard_band   = up_gb;
			p->tile[i].top.yuv_gb.bits.ldci_down_guard_band = down_gb;
		}
	}

	p->global.ldci_blk_w            = blk_w;
	p->global.ldci_blk_h            = blk_h;
	p->global.ldci_recip_h          = rcp_h;
	p->global.ldci_recip_v          = rcp_v;
	p->global.ldci_recip            = rcp;
	p->global.ldci_histsample_step  = histsample;
	p->global.ldci_pixel_align      = pixel_align;
}

void isp_tile_ldci_calc(struct tile_hw_param *p)
{
	ldci_internal_calc(p, 59, 15, 7, 4, 200, 230, 300, 200);
}

void isp_tile_ldci_update(struct tile_hw_param *p,
			  u32 blk_ht, u32 blk_vt,
			  u32 histsample, u32 pixel_align,
			  u32 roi_x, u32 roi_y, u32 roi_w, u32 roi_h)
{
	vi_pr(VI_DBG, "LDCI: blk_ht=%d blk_vt=%d hist=%d roi=(%d,%d,%d,%d)\n",
		      blk_ht, blk_vt, histsample,
		      roi_x, roi_y, roi_w, roi_h);
	ldci_internal_calc(p, blk_ht, blk_vt, histsample, pixel_align, roi_x, roi_y, roi_w, roi_h);
}

/* -------------------------------------------------------------------------
 * DPCM
 * ------------------------------------------------------------------------- */
/* FE(csibdg) 的 dpcm DMA 几何：只依赖 img_w + guard_w，与 tile 调度无关。
 * tile_init 与 _isp_pre_fe_dma_setup 共用，单一真源。
 *   fake   = guard_w / 32
 *   stride = FLOOR(((img_w+fake)*6/8+255)/256) * 256
 *   seglen = (img_w + 3*fake) * 6 / 8
 * 出参可为 NULL（调用方只需部分值）。*/
void vi_tile_dpcm_fe_geom(u32 img_w, u32 guard_w,
			  u32 *stride, u32 *seglen, u32 *fake)
{
	u32 f = guard_w / 32;

	if (fake)
		*fake = f;
	if (stride)
		*stride = ROUNDUP(((img_w + f) * 6 / 8 + 255) / 256, 1) * 256;
	if (seglen)
		*seglen = (img_w + 3 * f) * 6 / 8;
}

void isp_tile_dpcm_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	/* Excel tunable: dma_st_dpcm_mode = 7 (12-6-12 mode) */
	u32 mode = 7;
	u32 fake, stride, csi_seglen, i;
	vi_tile_dpcm_fe_geom(p->img_width, p->img_w_guard_band,
			     &stride, &csi_seglen, &fake);

	for (i = 0; i < n; i++) {
		u32 tw = p->tw[i];
		u32 is_left = p->is_left[i];
		struct isp_dpcm_tile_cfg *c = &p->tile[i].dpcm;

		/* [pre_raw_vi_sel] sel0/sel9 (dpcm mode writes sel9, NOT sel1; Excel DPCM8) */
		/* sel9.frame_widthm1_dpcm: Excel DPCM8 R31 — left col=tw-1+fake (1091),
		 * right col=tw-1 (1087); left tile re-inits dpcm state with fake pix. */
		c->sel9.bits.frame_widthm1_dpcm = is_left ? (tw - 1 + fake) : (tw - 1);
		c->sel0.bits.dpcm_tile_mode_en = is_left ? 0 : 1;
		c->sel0.bits.tile_number       = is_left ? 0 : 1;
		c->sel0.bits.dpcm_bypass       = 0;
		c->sel0.bits.fake_pix_bypass   = 0;
		c->sel0.bits.dma_ld_dpcm_mode  = mode;	/* dpcm: 7 (12-6-12), matches non-tile dpcm path */
		/* TODO(Excel-faithful): DPCM8 R31-33 show sel0 dpcm_tile_mode_en / tile_number
		 * / dpcm_bypass are REVERSED vs Excel (Excel: is_left?1:0, left col=1; driver
		 * gives is_left?0:1). Verified via DPCM8 R39 DMA basel (tile1=base0=driver0=left).
		 * Not fixed here — it reverses EXISTING behavior; needs explicit go-ahead. */

		/* DMA offsets */
		{
			u32 valid_y = p->row_y[i] - p->overlap_top[i];
			u32 line_off = valid_y * stride;
			u32 px_start = (p->img_width / 2 - p->img_w_guard_band + fake) * 6 / 8;
			u32 segL = (tw + fake) * 6 / 8;		/* = 819 */
			u32 segR = ROUNDUP(tw * 6 / 8, 16);	/* = 816 */
			u32 total_seg = (p->img_width + fake) * 6 / 8;	/* = 1443 */

			if (is_left) {
				/* [dma_ctl_raw_vi_sel_le_b] RDMA vi_sel: 全 tile 配置 (Excel R37-43).
				 * left: seglen=segL(819); right: seglen=segR(816) */
				c->rdma_vi.offset = line_off;
				c->rdma_vi.stride = stride;
				c->rdma_vi.len    = segL;
				c->rdma_vi.num    = 0;
				c->rdma_rx.offset = 0;
				c->rdma_rx.stride = 0;
				c->rdma_rx.len    = 0;
				c->rdma_rx.num    = 0;
			} else {
				c->rdma_vi.offset = line_off + px_start;
				c->rdma_vi.stride = stride;
				c->rdma_vi.len    = segR;
				c->rdma_vi.num    = 0;
				c->rdma_rx.offset = line_off + total_seg;
				c->rdma_rx.stride = stride;
				c->rdma_rx.len    = 6;
				c->rdma_rx.num    = 0;
			}
		}
	}

	p->global.dpcm_fake_pix_num   = fake;
	p->global.dpcm_dma_st_mode.raw = mode;
	p->global.dpcm_dma_ld_mode.raw = 7;
	p->global.dpcm_csi_bdg_seglen = csi_seglen;
	p->global.dpcm_csi_bdg_stride = stride;
}

/* [dma_ctl_raw_vi_sel_le_b] non-dpcm RDMA per-tile (Excel top sheet rows 97-111).
 * Mirrors Excel: stride=img_width*3/2 (2880), seglen=tile_width*3/2 (1632),
 * basel offset = (row_y-overlap_top)*stride + (right ? (img_w-tile_w)*3/2 : 0).
 * ALL tiles (unlike dpcm rdma_vi which is right-only). offset is relative;
 * runtime adds the vi_sel_le buf base via ispblk_dma_config_tile. */
void isp_tile_vi_sel_le_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 stride = p->img_width * 3 / 2;
	u32 i;

	for (i = 0; i < n; i++) {
		struct isp_dpcm_tile_cfg *c = &p->tile[i].dpcm;
		u32 tw = p->tw[i];
		u32 valid_y = p->row_y[i] - p->overlap_top[i];
		u32 line_off = valid_y * stride;
		u32 col_off = p->is_left[i] ? 0 : (p->img_width - tw) * 3 / 2;

		c->vi_sel_le.offset = line_off + col_off;
		c->vi_sel_le.stride = stride;
		c->vi_sel_le.len    = tw * 3 / 2;
		c->vi_sel_le.num    = 0;
	}
}

void isp_tile_lscr_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 gw = p->img_w_guard_band;
	u32 hw = p->img_width / 2;
	u32 hh = p->img_height / 2;

	u32 i;
	for (i = 0; i < n; i++) {
		u32 tx = p->is_left[i] ? 0 : (p->img_width / 2 - gw);
		/* Excel tile start_y uses valid-zone coords (row*base - gh),
		 * which equals row_y[i] - overlap_top[i].
		 */
		u32 ty = p->row_y[i] - p->overlap_top[i];
		struct isp_lscr_tile_cfg *c = &p->tile[i].lscr;

		c->wrap_0.raw = 0;
		c->wrap_0.bits.bypass = 0;
		c->wrap_0.bits.hw_auto_cg_en = 1;
		c->wrap_3.raw = 0;
		c->wrap_3.bits.lscr_centerx = hw - tx;
		c->wrap_3.bits.lscr_centery = hh - ty;
		c->wrap_27.raw = 0;
		c->wrap_27.bits.llsc_tile_left_guard_band  = p->is_left[i] ?  0 : gw;
		c->wrap_27.bits.llsc_tile_right_guard_band = p->is_left[i] ? gw :  0;
		c->wrap_28.raw = 0;
		c->wrap_28.bits.llsc_tile_up_guard_band   = p->overlap_top[i];
		c->wrap_28.bits.llsc_tile_down_guard_band = p->overlap_bot[i];
		c->tile_num_reg = n - 1;
		c->tile_mode_en_top = (n > 1) ? 1 : 0;
	}
}

/* -------------------------------------------------------------------------
 * CLSC
 * ------------------------------------------------------------------------- */
void isp_tile_clsc_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 gw = p->img_w_guard_band;

	/* --- clsc step calculation (from Excel sheet14: clsc step计算) ---
	 * Inputs: mesh_x_num=37, mesh_y_num=37 (LSC grid, tunable)
	 *   OUTER_BLOCK_SIZE=1, F_D=15 (shift bits, fixed constants)
	 *
	 * Formulas:
	 *   inner_blk  = mesh_num - 1 - 2*OUTER_BLOCK_SIZE  (= mesh_num - 3)
	 *   mesh_unit  = QUOTIENT(inner_blk << F_D, img_dim)  (Q15 format / pixels)
	 *   step       = mesh_unit + 1
	 *   outer_blk  = inner_blk + 2 (= mesh_num - 1)
	 *   offset     = QUOTIENT(outer_blk * (1<<F_D) - img_dim * step, 2)
	 */
	u32 mesh_x = 37, mesh_y = 37;
	#define OUTER_BLK_SZ  1
	#define FD            15
	u32 inner_x = mesh_x - 1 - 2 * OUTER_BLK_SZ;	/* = 34 */
	u32 inner_y = mesh_y - 1 - 2 * OUTER_BLK_SZ;	/* = 34 */
	u32 unit_x  = (inner_x << FD) / p->img_width;	/* = 580 */
	u32 unit_y  = (inner_y << FD) / p->img_height;	/* = 1031 */
	u32 xstep   = unit_x + 1;			/* = 581 */
	u32 ystep   = unit_y + 1;			/* = 1032 */
	u32 outer_x = inner_x + 2;			/* = 36 = blk_total */
	u32 ix0 = ((outer_x << FD) - p->img_width  * xstep) / 2;	/* = 32064 */
	u32 iy0 = ((outer_x << FD) - p->img_height * ystep) / 2;	/* = 32544 */
	#undef OUTER_BLK_SZ
	#undef FD

	u32 i;
	for (i = 0; i < n; i++) {
		u32 tx = p->is_left[i] ? 0 : (p->img_width / 2 - gw);
		/* Excel valid-zone start_y = row_y - overlap_top */
		u32 ty = p->row_y[i] - p->overlap_top[i];
		u32 tile_w = p->img_width / 2 + gw;	/* Excel B5 img_width (1088) */
		struct isp_clsc_tile_cfg *c = &p->tile[i].clsc;

		c->imgx0 = ix0 + xstep * tx;
		c->imgy0 = iy0 + ystep * ty;
		/* Excel row 29-30 (reg_lsc_starting/ending_blk):
		 *   left  blk_start = 0 (fix)
		 *   left  blk_end   = INT((imgx0 + xstep*img_width)/32768) + (row==0?2:6)
		 *                     where 6 = 2 + gb_blk_w(4), row>0 有 up guard band
		 *   right blk_start = INT((imgx0 + xstep*(full_img_width-img_width))/32768) - 1
		 *   right blk_end   = outer_x = 36 (total blocks, fix)
		 *   img_width = tile_w = img_width/2 + gw = 1088
		 */
		if (p->is_left[i]) {
			u32 base = (ix0 + xstep * tile_w) >> 15;

			c->blk_start = 0;
			c->blk_end = base + ((p->row[i] == 0) ? 2 : 6);
		} else {
			c->blk_start = ((ix0 + xstep * tx) >> 15) - 1;
			c->blk_end = outer_x;
		}
		c->bayer_type = 0;
	}

	p->global.clsc_xstep      = xstep;
	p->global.clsc_ystep      = ystep;
	p->global.clsc_imgx0_base = ix0;
	p->global.clsc_imgy0_base = iy0;
}

/* -------------------------------------------------------------------------
 * AE
 * ------------------------------------------------------------------------- */
void isp_tile_ae_calc(struct tile_hw_param *p, u32 nm_ox, u32 nm_oy,
		       u32 nm_numx_m1, u32 nm_numy_m1)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 gw = p->img_w_guard_band;
	/* AE normal-mode tunable (Excel AE sheet D 列, 由调用方从 pipe cfg.ae 传入)。
	 * blk_w/h 用公式算 (Excel D24/D25), 不硬编码:
	 *   blk_w = INT((img_width  - nm_offsetx) / (nm_numx_m1 + 1))   = 56
	 *   blk_h = INT((img_height - nm_offsety) / (nm_numy_m1 + 1))   = 35
	 * global_oy = nm_offsety (Excel D21=5, row0 offsety 起始) */
	u32 nm_nx  = nm_numx_m1 + 1;
	u32 nm_ny  = nm_numy_m1 + 1;
	/* Guard the divides: ae_numx/numy are __u8, so tuning writing 0 makes
	 * nm_numx_m1 = 0-1 wrap to 0xFFFFFFFF (u32) => nm_nx = 0 => oops.
	 * Use ternaries so the initializers can't divide by zero. */
	u32 blk_w  = (nm_nx == 0) ? 0 : (p->img_width  - nm_ox) / nm_nx;
	u32 blk_h  = (nm_ny == 0) ? 0 : (p->img_height - nm_oy) / nm_ny;
	u32 global_oy = nm_oy;
	u32 is_8tile = (n == 8);
	u32 left_blk = is_8tile ? AE_DMA_LEFT_BLK_X :
		((blk_w == 0) ? 0 :
		 (p->tw[0] - p->img_w_guard_band) / blk_w - 1);
	u32 row_ny_m1[4] = {0};
	u32 i;
	u32 dma_acc = 0;	/* DMA accumulator across AE tiles */

	if (nm_nx == 0 || nm_ny == 0 || blk_w == 0 || blk_h == 0) {
		vi_pr(VI_DBG, "isp_tile_ae_calc: invalid params (nx %u ny %u bw %u bh %u img %ux%u ox %u oy %u)\n",
		       nm_nx, nm_ny, blk_w, blk_h, p->img_width, p->img_height, nm_ox, nm_oy);
		return;
	}

	p->global.ae_left_blk_num = left_blk;

	if (is_8tile) {
		u32 prev_ny_m1 = 0;
		u32 r;

		for (r = 0; r < p->count_v; r++) {
			u32 cumulative_valid = 0;
			u32 k;

			for (k = 0; k <= r; k++) {
				u32 tidx = k * p->count_h;

				cumulative_valid += p->th[tidx] -
					p->overlap_top[tidx] -
					p->overlap_bot[tidx];
			}

			if (r == 0) {
				row_ny_m1[r] = cumulative_valid / blk_h - 1;
			} else if (r < p->count_v - 1) {
				row_ny_m1[r] =
					((cumulative_valid - nm_ox) / blk_h -
					 (prev_ny_m1 + r)) - 1;
			} else {
				row_ny_m1[r] = AE_DMA_TOTAL_BLK_Y -
					prev_ny_m1 - p->count_v;
			}
			prev_ny_m1 += row_ny_m1[r];
		}
	}

	for (i = 0; i < n; i++) {
		u32 tw = p->tw[i];
		u32 th = p->th[i];
		u32 is_left = p->is_left[i];
		u32 ty = p->row_y[i] - p->overlap_top[i]; /* valid-zone y */
		struct isp_ae_tile_cfg *c = &p->tile[i].ae;

		/* --- Excel rows 17-18: img size --- */
		c->imgw = tw;
		c->imgh = th;

		/* --- Excel rows 40-59: ppm_crop --- */
		c->ppm_xs = is_left ? 0 : (p->img_width / 2 - gw);
		c->ppm_xe = is_left ? (tw - 1) : (p->img_width - 1);
		c->ppm_ys = ty;
		c->ppm_ye = ty + th - 1;

		/* --- Excel row 19: tile_mode --- */
		c->tile_mode.raw = n - 1;

		/* --- Excel row 20: offsetx ---
		 * 8-tile: right = left + 16 blocks - tile crop start.
		 * Other modes keep the legacy guard-band shortcut.
		 */
		if (is_8tile) {
			s32 right_x = nm_ox + left_blk * blk_w -
				(p->img_width / 2 - gw);

			c->offsetx.raw = is_left ? nm_ox : (u32)right_x;
		} else {
			c->offsetx.raw = is_left ? nm_ox : (gw / 2 + nm_ox);
		}

		/* --- Excel rows 24-25: blk_w/h (tunable) --- */
		c->blk_w.raw = blk_w;
		c->blk_h.raw = blk_h;

		/* --- Excel row 22: numx_m1 ---
		 * Left  = left_blk_num - 1 = 16 - 1 = 15
		 * Right = total - left - 1 = 34 - 16 - 1 = 17
		 */
		{
			u32 total_blk = is_8tile ? AE_DMA_TOTAL_BLK_X :
				p->img_width / blk_w;
			u32 left_blk = p->global.ae_left_blk_num; /* = 16, Excel row 9 */
			c->numx_m1.raw = (is_left ? left_blk : total_blk - left_blk) - 1;
		}

		/* --- Excel row 23: numy_m1 ---
		 * FLOOR(valid_h / blk_h) - 1
		 * Row 0: FLOOR(320/35)-1=8, Row 3: FLOOR(120/35)-1=2
		 */
		{
			u32 valid_h = th - p->overlap_top[i] - p->overlap_bot[i];
			c->numy_m1.raw = is_8tile ? row_ny_m1[p->row[i]] :
				(valid_h / blk_h) - 1;
		}

		/* --- Excel row 21: offsety ---
		 * Row 0: global_oy = 5
		 * Row > 0: prev_accum_end - valid_y
		 *   prev_accum_end = global_oy + blk_h * Σ(prev_numy_m1 + 1)
		 */
		if (p->row[i] == 0) {
			c->offsety.raw = global_oy;
		} else {
			u32 cum_blocks = global_oy;
			u32 r; for (r = 0; r < p->row[i]; r++) {
				u32 r_ny;

				if (is_8tile) {
					r_ny = row_ny_m1[r];
				} else {
					u32 tidx = r * p->count_h;
					u32 rth = p->th[tidx];
					u32 r_vh = rth - p->overlap_top[tidx] -
						p->overlap_bot[tidx];

					r_ny = (r_vh / blk_h) - 1;
				}
				cum_blocks += (r_ny + 1) * blk_h;
			}
			c->offsety.raw = cum_blocks - ty;
		}

			/* --- Excel rows 26-27: DMA blk_dma.offset ---
			 * Accumulates across all previous tile rows.
			 * T(n+1) = sum over previous rows of total*8*(ny+1) blocks.
			 * --- Excel row 29: DMA wgt_dma.offset ---
			 * Set BEFORE accumulating this tile's row (last tile gets total so far).
			 */
			#define AE_BPB  8	/* bytes per block */
			{
				u32 row_bytes = (is_8tile ? AE_DMA_TOTAL_BLK_X :
						 p->img_width / blk_w) * AE_BPB;

				if (i == 0) {
					c->blk_dma.offset = 0;
				} else if (p->is_left[i]) {
					c->blk_dma.offset = dma_acc;
				} else {
					u32 l_bytes = is_8tile ?
						AE_DMA_LEFT_BLK_X * AE_BPB :
						(p->tile[i - 1].ae.numx_m1.raw + 1) *
						AE_BPB;

					c->blk_dma.offset =
						p->tile[i - 1].ae.blk_dma.offset +
						l_bytes;
				}
				c->wgt_dma.offset = (i == n - 1)
					? (is_8tile ? AE_DMA_TOTAL_BLK_X *
						      AE_DMA_TOTAL_BLK_Y * AE_BPB :
					      dma_acc) : 0;
				if (p->is_left[i] || i == n - 1)
					dma_acc += row_bytes * (c->numy_m1.raw + 1);
			}
			#undef AE_BPB
	}

	/* Excel tunable: left_tile_block_num = 16 (must be even).
	 * Right tile gets 34 - 16 = 18 blocks.
	 */
	/* ae_left_blk_num already set at top of function */
}

/* -------------------------------------------------------------------------
 * AF
 * ------------------------------------------------------------------------- */
bool isp_af_cfg_valid(u32 img_width, u32 img_height,
		      u32 offset_x, u32 offset_y,
		      u32 block_num_x, u32 block_num_y,
		      bool tile_mode)
{
	u32 stat_pix = img_width / 2;
	u32 num_x_max = tile_mode ? AF_TILE_BLOCK_NUM_X_MAX :
				   AF_BLOCK_NUM_REG_MAX;
	u32 num_y_max = tile_mode ? AF_TILE_BLOCK_NUM_Y_MAX :
				   AF_BLOCK_NUM_REG_MAX;
	u32 block_w;
	u32 block_h;

	if (block_num_x == 0 || block_num_x > num_x_max ||
	    block_num_y == 0 || block_num_y > num_y_max ||
	    img_width < 16 || img_height < 4 ||
	    offset_x < 8 || offset_x > img_width - 8 ||
	    offset_y < 2 || offset_y > img_height - 2 ||
	    offset_x >= stat_pix ||
	    (tile_mode && (block_num_x & 1)))
		return false;

	if (tile_mode)
		block_num_x /= 2;

	block_w = (stat_pix - offset_x) / block_num_x;
	block_h = (img_height - offset_y) / block_num_y;

	return block_w >= 15 && block_w <= AF_BLOCK_SIZE_MAX &&
	       block_h >= 15 && block_h <= AF_BLOCK_SIZE_MAX &&
	       block_h * block_num_y + offset_y < img_height;
}

void isp_tile_af_calc(struct tile_hw_param *p, u32 offset_x, u32 offset_y,
		      u32 block_num_x, u32 block_num_y)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 bn_x = block_num_x / 2;
	u32 bn_y_full = block_num_y;
	u32 offset_x0 = offset_x;
	u32 offset_y0 = offset_y;
	/* Excel: full-image block_num_x is split evenly across left/right tiles.
	 * block_w = ROUNDDOWN((stat_pix - offset_x0) / bn_x, 0)
	 *   block_h = ROUNDDOWN((img_h - offset_y0) / bn_y_full, 0)
	 *   stat_pix = img_width / 2 = half-width domain (Y-only statistics)
	 */
	u32 stat_pix = p->img_width / 2;
	u32 tile1_start = p->img_width / 2 - p->img_w_guard_band; /* = full_w - tile_w */
	u32 bw = (stat_pix - offset_x0) / bn_x;
	u32 bh = (p->img_height - offset_y0) / bn_y_full;
	u32 row_bny[TILE_NUM_MAX] = {0};	/* block_num_y per row (col0 tile) */
	u32 dma_offset = 0;
	u32 i;

	/* First pass: per-row block_num_y.
	 * rows 0..count_v-2: FLOOR((row_tile_height - offset_y)/bh)
	 *   offset_y[0] = offset_y0; offset_y[r>0] = cumulative block_line_end
	 *   minus the row's valid-zone start_y (= row_y - overlap_top).
	 * Last row absorbs the remainder so the column sums to bn_y_full.
	 */
	{
		u32 r;
		u32 sum = 0;
		for (r = 0; r < p->count_v; r++) {
			u32 col0 = r * p->count_h;	/* left tile index of row r */
			u32 th = p->th[col0];
			u32 ofs_y;

			if (r == 0) {
				ofs_y = offset_y0;
			} else {
				u32 line_start = p->row_y[col0]
					- p->overlap_top[col0];
				ofs_y = (sum * bh + offset_y0) - line_start;
			}

			if (r == p->count_v - 1)
				row_bny[r] = bn_y_full - sum;	/* remainder */
			else
				row_bny[r] = (bh == 0) ? 0
					: ((th - ofs_y) / bh);
			sum += row_bny[r];
		}
	}

	for (i = 0; i < n; i++) {
		u32 r = p->row[i];
		u32 col0 = r * p->count_h;
		struct isp_af_tile_cfg *c = &p->tile[i].af;

		c->block_num_y.raw = row_bny[r];
		c->block_num_x.raw = bn_x;
		c->block_w.raw = bw;
		c->block_h.raw = bh;
		/* offset_x + offset_y share reg_isp_af_af_offset_x */
		c->offset_x.raw = 0;
		c->offset_x.bits.af_offset_x = p->is_left[i]
			? offset_x0
			: (bw * bn_x + offset_x0 - tile1_start);
		/* offset_y: row 0 = offset_y0;
		 *           row r>0 = (sum_prev*bh + offset_y0) - line_start[r]
		 */
		if (r == 0) {
			c->offset_x.bits.af_offset_y = offset_y0;
		} else {
			u32 k;
			u32 sum_prev = 0;
			u32 line_start = p->row_y[col0] - p->overlap_top[col0];

			for (k = 0; k < r; k++)
				sum_prev += row_bny[k];
			c->offset_x.bits.af_offset_y = (sum_prev * bh + offset_y0) - line_start;
		}
		/* Excel seglen/stride = bn_x * block_num_y * 2 * 16.
		 * The output buffer is laid out sequentially by tile, so each
		 * tile's base offset is the sum of preceding tile strides.
		 */
		c->dma.len    = bn_x * c->block_num_y.raw * 2 * 16;
		c->dma.stride = c->dma.len;
		c->dma.offset = dma_offset;
		dma_offset += c->dma.stride;
		c->dma.num    = 1;
	}

	p->global.af_block_num_x = bn_x;
	p->global.af_block_w     = bw;
	p->global.af_block_h     = bh;
}

/* -------------------------------------------------------------------------
 * MATF - DMA offset computation for Y/C/Motion channels (Excel rows 16-21)
 * ------------------------------------------------------------------------- */
void isp_tile_matf_calc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 base_h   = p->tile_height_base;	/* = 320 */
	u32 stride_y = p->img_width;		/* = 1920 */
	u32 left_w   = p->img_width / 2;	/* = 960 */
	u32 guard_w  = p->img_w_guard_band;	/* = 128 */
	u32 guard_h  = p->img_h_guard_band;	/* = 64 */
	u32 seg_w    = left_w;			/* 写入 seglen = 960 (左右各半有效宽) */
	u32 seg_rd   = left_w + guard_w;	/* 读出 seglen = 1088 (含单侧 guard 重叠) */

	/* DMA accumulators */
	u32 y_st_acc = 0, c_st_acc = 0, mo_st_acc = 0;
	u32 y_ld_acc = 0, c_ld_acc = 0, mo_ld_acc = 0;

	u32 i;
	for (i = 0; i < n; i++) {
		struct isp_matf_tile_cfg *c = &p->tile[i].matf;
		u32 is_left = p->is_left[i];
		/* valid_h = 写入高(不含overlap); rd_h = 读出高(含上下 guard overlap=th) */
		u32 valid_h = p->th[i] - p->overlap_top[i] - p->overlap_bot[i];
		u32 rd_h    = p->th[i];

		c->img_w = p->tw[i];
		c->img_h = p->th[i];

		if (is_left) {
			c->st_y.offset  = y_st_acc;
			c->st_c.offset  = c_st_acc;
			c->st_mo.offset = mo_st_acc;
			c->ld_y.offset  = y_ld_acc;
			c->ld_c.offset  = c_ld_acc;
			c->ld_mo.offset = mo_ld_acc;
		} else {
			/* WDMA: T1 offset = left_w (or /4 for mo) */
			c->st_y.offset  = y_st_acc + left_w;
			c->st_c.offset  = c_st_acc + left_w;
			c->st_mo.offset = mo_st_acc + left_w / 4;

			/* RDMA: T1 offset = left_w - guard_w */
			c->ld_y.offset  = y_ld_acc + left_w - guard_w;
			c->ld_c.offset  = c_ld_acc + left_w - guard_w;
			c->ld_mo.offset = mo_ld_acc + (left_w - guard_w) / 4;

			/* Row step same for all rows */
			y_st_acc  += base_h * stride_y;
			c_st_acc  += (base_h / 2) * stride_y;
			mo_st_acc += (base_h / 4) * (stride_y / 4);

			/* RDMA row step */
			y_ld_acc  += (p->row[i] == 0) ? ((base_h - guard_h) * stride_y) : (base_h * stride_y);
			c_ld_acc  += (p->row[i] == 0) ? ((base_h - guard_h) / 2 * stride_y) : (base_h / 2 * stride_y);
			mo_ld_acc += (p->row[i] == 0) ? ((base_h - guard_h) / 4 * (stride_y / 4)) : ((base_h / 4) * (stride_y / 4));
		}

		/* Y/C ringbuffer: 写入 valid_h(不含overlap), 读出 rd_h(含guard=th)
		 * stride=1920, 写 len=960, 读 len=1088(含单侧guard). UV 半高.
		 * offset 由 acc 累加(同 Excel 行16-21), num/len/stride 补全供 post_dma_update 用.
		 * MO 保持单 buffer: offset 已设, num/len/stride 沿用现有路径(本阶段不改) */
		c->st_y.stride = stride_y;  c->st_y.len = seg_w;  c->st_y.num = valid_h;
		c->ld_y.stride = stride_y;  c->ld_y.len = seg_rd; c->ld_y.num = rd_h;
		c->st_c.stride = stride_y;  c->st_c.len = seg_w;  c->st_c.num = (valid_h + 1) / 2;
		c->ld_c.stride = stride_y;  c->ld_c.len = seg_rd; c->ld_c.num = (rd_h + 1) / 2;
	}
}
