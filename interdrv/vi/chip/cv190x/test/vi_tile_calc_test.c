/* vi_tile_calc_test.c — Host-side validation of vi_tile_calc.c
 *
 * Mirrors the kernel tile-mode calc against golden values derived from
 * the Phobos3 ISP Tile Mode Auto Calculator xlsx. Two modes:
 *   default     : run PASS/FAIL checks (655 total)
 *   --dump      : emit per-tile register tables for visual Excel diff
 */
#include <stdio.h>
#include <string.h>
#include "vi_tile_ops.h"

static int pass_count = 0;
static int fail_count = 0;
static int dump_mode  = 0;

#define CHECK(name, got, exp) do { \
	if ((got) == (exp)) { pass_count++; \
		if (!dump_mode) printf("  PASS: %s\n", name); } \
	else { fail_count++; \
		printf("  FAIL: %s  got=%u exp=%u\n", name, (u32)(got), (u32)(exp)); } } while (0)

/* ----------------- table-dump helpers ----------------- */
#define LABEL_W  36  /* label column width, accommodates "field_name [hi:lo]" */
#define VAL_W     9  /* value column width: " %8u |" */

/* FILLV: fill u32 v[8] from per-tile .bits field expression (expr uses i) */
#define FILLV(v, expr) do { for (u32 i = 0; i < n; i++) v[i] = (expr); } while (0)

static void dump_sep(void)
{
	printf("  --------------------------------------|");
	for (int i = 0; i < 8; i++) printf("---------|");
	printf("\n");
}

static void dump_header(void)
{
	dump_sep();
	printf("  %-*s |", LABEL_W, "register");
	for (int i = 0; i < 8; i++) printf("    T%1d   |", i);
	printf("\n");
	dump_sep();
}

static void dump_reg_row(const char *name, const u32 *v)
{
	printf("  %-*s |", LABEL_W, name);
	for (int i = 0; i < 8; i++) printf(" %8u |", v[i]);
	printf("\n");
}

/* print a per-tile field directly from struct field using .bits access */
static void dump_fld(const char *name, u32 t0, u32 t1, u32 t2, u32 t3,
		     u32 t4, u32 t5, u32 t6, u32 t7)
{
	u32 v[8] = {t0, t1, t2, t3, t4, t5, t6, t7};
	dump_reg_row(name, v);
}

static void dump_global_val(const char *name, u32 val)
{
	printf("  %-*s   %u\n", LABEL_W, name, val);
}

static void dump_global_s32(const char *name, u32 val)
{
	printf("  %-*s   %d\n", LABEL_W, name, (s32)val);
}

static void dump_reg_row_hex(const char *name, const u32 *v)
{
	printf("  %-*s |", LABEL_W, name);
	for (int i = 0; i < 8; i++) printf(" %#8x |", v[i]);
	printf("\n");
}

static void dump_reg_row_s32(const char *name, const u32 *v)
{
	printf("  %-*s |", LABEL_W, name);
	for (int i = 0; i < 8; i++) printf(" %8d |", (s32)v[i]);
	printf("\n");
}

/* print a value shared by all tiles (common/fixed), once per table */
static void dump_shared(const char *name, u32 val)
{
	printf("  %-*s | %8u | %8s | %8s | %8s | %8s | %8s | %8s | %8s |\n",
	       LABEL_W, name, val, "(shared)", "", "", "", "", "", "");
}

/* ----------------- init ----------------- */
static void init_param(struct tile_hw_param *p, u32 n)
{
	memset(p, 0, sizeof(*p));
	p->img_width = 1920;
	p->img_height = 1080;
	p->img_w_guard_band = 128;
	p->img_h_guard_band = 64;
	p->tile_num = n;
	p->tile_height_base = 320;
	tile_hw_param_calc(p);

	/* per-frame 输入 (DRC sw_m1/sh_m1, AE nm_*, LDCI blk_num_h/v_fullimage,
	 * histsample, pixel_align, roi_x/y/w/h) 已上提至 pipe cfg (cfg.drc/cfg.ae/cfg.ldci)，
	 * test 无 ctx 不填；test 只测 tile calc (calc 不读 per-frame 输入)，
	 * update_calc/update 由 driver 调用时从 cfg 读，test 块调用传 Excel 常量。 */
}

/* ----------------- geometry tests ----------------- */
static void test_geometry_all_modes(void)
{
	struct tile_hw_param p;

	init_param(&p, 8);
	CHECK("8tile count_h", p.count_h, 2);
	CHECK("8tile count_v", p.count_v, 4);
	CHECK("8tile row_advance", p.row_advance, 320);
	{
		u32 exp_tw[8] = {1088, 1088, 1088, 1088, 1088, 1088, 1088, 1088};
		u32 exp_th[8] = {384, 384, 448, 448, 448, 448, 184, 184};
		u32 exp_ry[8] = {0, 0, 320, 320, 640, 640, 960, 960};
		u32 exp_ot[8] = {0, 0, 64, 64, 64, 64, 64, 64};
		u32 exp_ob[8] = {64, 64, 64, 64, 64, 64, 0, 0};
		char d[64];
		for (u32 i = 0; i < 8; i++) {
			snprintf(d, 64, "8tile T%u tw", i);     CHECK(d, p.tw[i], exp_tw[i]);
			snprintf(d, 64, "8tile T%u th", i);     CHECK(d, p.th[i], exp_th[i]);
			snprintf(d, 64, "8tile T%u row_y", i);  CHECK(d, p.row_y[i], exp_ry[i]);
			snprintf(d, 64, "8tile T%u overlap_top", i); CHECK(d, p.overlap_top[i], exp_ot[i]);
			snprintf(d, 64, "8tile T%u overlap_bot", i); CHECK(d, p.overlap_bot[i], exp_ob[i]);
		}
	}

	init_param(&p, 4);
	CHECK("4tile count_h", p.count_h, 2);
	CHECK("4tile count_v", p.count_v, 2);
	CHECK("4tile row_advance", p.row_advance, 544);
	CHECK("4tile th[0]", p.th[0], 608);
	CHECK("4tile th[2]", p.th[2], 600);

	init_param(&p, 2);
	CHECK("2tile count_h", p.count_h, 2);
	CHECK("2tile th[0]", p.th[0], 1080);

	init_param(&p, 1);
	CHECK("1tile count_h", p.count_h, 1);
	CHECK("1tile tw[0]", p.tw[0], 1920);
}

/* ----------------- TOP 8-tile ----------------- */
static void test_top_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_top_calc(&p);

	for (u32 i = 0; i < 8; i++) {
		struct isp_top_tile_cfg *t = &p.tile[i].top;
		char d[64];
		u32 wm1 = 1087, hm1 = p.th[i] - 1;
		snprintf(d, 64, "TOP8 T%u raw2 wm1", i); CHECK(d, t->raw_2.raw & 0xFFFF, wm1);
		snprintf(d, 64, "TOP8 T%u raw3 hm1", i); CHECK(d, t->raw_3.raw >> 16, hm1);
		snprintf(d, 64, "TOP8 T%u yuv_size wm1", i); CHECK(d, t->yuv_size.raw & 0xFFFF, wm1);
		snprintf(d, 64, "TOP8 T%u yuv_size hm1", i); CHECK(d, t->yuv_size.raw >> 16, hm1);

		u32 sx = (i & 1) ? 128 : 0;
		u32 ex = (i & 1) ? 1087 : 959;
		u32 sy = (i < 2) ? 0 : 64;
		u32 ey = (i < 6) ? (p.th[i] - 1 - 64) : (p.th[i] - 1);
		snprintf(d, 64, "TOP8 T%u Y sx", i); CHECK(d, t->yuvcrop_y_x.bits.crop_start_x, sx);
		snprintf(d, 64, "TOP8 T%u Y ex", i); CHECK(d, t->yuvcrop_y_x.bits.crop_end_x, ex);
		snprintf(d, 64, "TOP8 T%u Y sy", i); CHECK(d, t->yuvcrop_y.bits.crop_start_y, sy);
		snprintf(d, 64, "TOP8 T%u Y ey", i); CHECK(d, t->yuvcrop_y.bits.crop_end_y, ey);
		snprintf(d, 64, "TOP8 T%u C sx", i); CHECK(d, t->yuvcrop_c_x.bits.crop_start_x, sx >> 1);
		snprintf(d, 64, "TOP8 T%u C ex", i); CHECK(d, t->yuvcrop_c_x.bits.crop_end_x, (ex + 1) / 2 - 1);
		snprintf(d, 64, "TOP8 T%u C sy", i); CHECK(d, t->yuvcrop_c.bits.crop_start_y, sy / 2);
		snprintf(d, 64, "TOP8 T%u C ey", i); CHECK(d, t->yuvcrop_c.bits.crop_end_y, (ey + 1) / 2 - 1);
		snprintf(d, 64, "TOP8 T%u yuv_y_dma.len", i); CHECK(d, t->yuv_y_dma.len, 960);
		snprintf(d, 64, "TOP8 T%u yuv_y_dma.offset", i); CHECK(d, t->yuv_y_dma.offset, 960 * (i & 1) + p.row_y[i] * 1920);
		snprintf(d, 64, "TOP8 T%u yuv_uv_dma.stride", i); CHECK(d, t->yuv_uv_dma.stride, 1920);

		/* P0: tile_mode_ctrl (Excel sheet1 R45-46/R50-51: en=1, num=2; yuv crop_en=1) */
		snprintf(d, 64, "TOP8 T%u rgb tile_mode_en", i); CHECK(d, t->rgb_mode.bits.tile_mode_en, 1);
		snprintf(d, 64, "TOP8 T%u rgb tile_num", i);     CHECK(d, t->rgb_mode.bits.tile_num, 2);
		snprintf(d, 64, "TOP8 T%u yuv tile_mode_en", i);  CHECK(d, t->yuv_mode.bits.tile_mode_en, 1);
		snprintf(d, 64, "TOP8 T%u yuv tile_num", i);      CHECK(d, t->yuv_mode.bits.tile_num, 2);
		snprintf(d, 64, "TOP8 T%u yuv tile_crop_en", i);   CHECK(d, t->yuv_mode.bits.tile_crop_enable, 1);
		/* raw_top1 raw_2/full_img_size/raw_crop + yuv_crop_ctrl + raw_isp_crop are written
		 * in config from global tp->tw/th (no per-tile struct field); values = (tw-1,th-1),
		 * already CHECKed via raw2/yuv_size above. ldci left/right/up/down guard (Excel
		 * R52-55) 依赖 blk_num, 由 isp_tile_ldci_* backfill, 见 test_ldci_8tile. */
	}
}

/* ----------------- DRC 8-tile ----------------- */
static void test_drc_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_drc_calc(&p);

	static const u32 g_fw[]    = {1087, 1087, 1087, 1087, 1087, 1087, 1087, 1087};
	static const u32 g_fh[]    = {383, 383, 447, 447, 447, 447, 183, 183};
	static const u32 g_sx[]    = {18, 18, 18, 18, 18, 18, 18, 18};
	static const u32 g_sy[]    = {14, 14, 16, 16, 16, 16, 6, 6};
	static const u32 g_tmw[]   = {1139, 1139, 1139, 1139, 1139, 1139, 1139, 1139};
	static const u32 g_tmh[]   = {449, 449, 509, 509, 509, 509, 209, 209};
	/* img_y_start_end: tile-local (0 to tmh) */
	static const u32 g_img_ys[] = {0, 0, 16, 16, 6, 6, 26, 26};
	static const u32 g_img_ye[] = {383, 383, 463, 463, 453, 453, 209, 209};
	/* simg_y_start_end: tile-local (0 to sy) */
	static const u32 g_simg_ys[] = {0, 0, 0, 0, 0, 0, 0, 0};
	static const u32 g_simg_ye[] = {14, 14, 16, 16, 16, 16, 6, 6};
	/* poly_crop_h_end: non-last=10, last=2 */
	static const u32 g_ph_end[] = {10, 10, 10, 10, 10, 10, 2, 2};
	/* addr_ofst_v: byte addresses */
	static const u32 g_v_up[]   = {2048, 2048, 2816, 2816, 2560, 2560, 0, 0};
	static const u32 g_v_down[] = {2816, 2816, 2816, 2816, 2816, 2816, 0, 0};
	/* scale_dn_crop_h: per-row start/end */
	static const u32 g_dn_hs[]  = {0, 0, 74, 74, 84, 84, 94, 94};
	static const u32 g_dn_he[]  = {329, 329, 403, 403, 413, 413, 183, 183};
	/* scale_up_crop_h: per-row start/end */
	static const u32 g_up_hs[]  = {0, 0, 16, 16, 6, 6, 26, 26};
	static const u32 g_up_he[]  = {383, 383, 463, 463, 453, 453, 209, 209};
	/* rdma_poly_crop: w_start(left=0,right=1), w_end(left=18,right=19) */
	static const u32 g_rw_start[] = {0, 1, 0, 1, 0, 1, 0, 1};
	static const u32 g_rw_end[]   = {18, 19, 18, 19, 18, 19, 18, 19};
	/* wdma: all tiles have stride=256, len=128 */
	static const u32 g_wdma_off[] = {0, 128, 2816, 2944, 5632, 5760, 8448, 8576};
	/* rdma: left accumulates, right=left+104 */
	static const u32 g_rdma_off[] = {0, 104, 2048, 2152, 4864, 4968, 7424, 7528};
	/* scale_up_ofst_y = MOD(ratio_v/2 + 64*scale_up_crop_h_start, ratio_v), HW dump 真值 */
	static const u32 g_up_ofy[] = {960, 960, 64, 64, 1344, 1344, 704, 704};

	for (u32 i = 0; i < 8; i++) {
		struct isp_drc_tile_cfg *c = &p.tile[i].drc;
		char d[64];
		/* 0x04 FIMG_SIZE: fimg_w_m1 [13:0], fimg_h_m1 [29:16] */
		snprintf(d, 64, "DRC8 T%u fw (fimg_w_m1)", i);
		CHECK(d, c->fimg_size.bits.fimg_w_m1, g_fw[i]);
		snprintf(d, 64, "DRC8 T%u fh (fimg_h_m1)", i);
		CHECK(d, c->fimg_size.bits.fimg_h_m1, g_fh[i]);

		/* 0x08 SIMG_NUM: sx [5:0], sy [13:8] */
		snprintf(d, 64, "DRC8 T%u sx (simg_x_num_m1)", i);
		CHECK(d, c->simg_num.bits.simg_x_num_m1, g_sx[i]);
		snprintf(d, 64, "DRC8 T%u sy (simg_y_num_m1)", i);
		CHECK(d, c->simg_num.bits.simg_y_num_m1, g_sy[i]);

		/* 0xD0 TILE_FULL_IMAGE: tmw [13:0], tmh [29:16] */
		snprintf(d, 64, "DRC8 T%u tmw (tm_fimg_w)", i);
		CHECK(d, c->tile_full_image.bits.tm_fimg_w, g_tmw[i]);
		snprintf(d, 64, "DRC8 T%u tmh (tm_fimg_h)", i);
		CHECK(d, c->tile_full_image.bits.tm_fimg_h, g_tmh[i]);

		/* 0xCC POLY_CROP_W: h_end [27:22] */
		snprintf(d, 64, "DRC8 T%u poly_crop_h_end", i);
		CHECK(d, c->poly_crop_w.bits.poly_crop_h_end, g_ph_end[i]);

		/* 0x28 RDMA_POLY_CROP: w_start [5:0], w_end [11:6] */
		snprintf(d, 64, "DRC8 T%u rdma_poly_w_start", i);
		CHECK(d, c->rdma_poly_crop.bits.rdma_poly_crop_w_start, g_rw_start[i]);
		snprintf(d, 64, "DRC8 T%u rdma_poly_w_end", i);
		CHECK(d, c->rdma_poly_crop.bits.rdma_poly_crop_w_end, g_rw_end[i]);
		snprintf(d, 64, "DRC8 T%u rdma_poly_en", i);
		CHECK(d, c->rdma_poly_crop.bits.rdma_poly_crop_en, 1);

		/* 0x118 IMG_Y_START_END: fimg_y_start [13:0], fimg_y_end [29:16] */
		snprintf(d, 64, "DRC8 T%u img_y_start (fimg_y_start)", i);
		CHECK(d, c->img_y_start_end.bits.fimg_y_start, g_img_ys[i]);
		snprintf(d, 64, "DRC8 T%u img_y_end (fimg_y_end)", i);
		CHECK(d, c->img_y_start_end.bits.fimg_y_end, g_img_ye[i]);

		/* 0x114 SIMG_Y_START_END: simg_y_start [5:0], simg_y_end [11:6] */
		snprintf(d, 64, "DRC8 T%u simg_y_start", i);
		CHECK(d, c->simg_y_start_end.bits.simg_y_start, g_simg_ys[i]);
		snprintf(d, 64, "DRC8 T%u simg_y_end", i);
		CHECK(d, c->simg_y_start_end.bits.simg_y_end, g_simg_ye[i]);

		/* 0xE4/0xE8 ADDR_OFST_V: full 32-bit */
		snprintf(d, 64, "DRC8 T%u addr_ofst_v_up", i);
		CHECK(d, c->addr_ofst_v_up.bits.addr_ofst_v_up, g_v_up[i]);
		snprintf(d, 64, "DRC8 T%u addr_ofst_v_down", i);
		CHECK(d, c->addr_ofst_v_down.bits.addr_ofst_v_down, g_v_down[i]);

		/* 0xF0 SCALE_DOWN_CROP_H: start [13:0], end [29:16] */
		snprintf(d, 64, "DRC8 T%u scale_dn_crop_h_start", i);
		CHECK(d, c->scale_dn_crop_h.bits.scale_dn_crop_h_start, g_dn_hs[i]);
		snprintf(d, 64, "DRC8 T%u scale_dn_crop_h_end", i);
		CHECK(d, c->scale_dn_crop_h.bits.scale_dn_crop_h_end, g_dn_he[i]);

		/* 0xF8 SCALE_UP_CROP_H: start [13:0], end [29:16] */
		snprintf(d, 64, "DRC8 T%u scale_up_crop_h_start", i);
		CHECK(d, c->scale_up_crop_h.bits.scale_up_crop_h_start, g_up_hs[i]);
		snprintf(d, 64, "DRC8 T%u scale_up_crop_h_end", i);
		CHECK(d, c->scale_up_crop_h.bits.scale_up_crop_h_end, g_up_he[i]);

		/* 0xEC/0xF4 SCALE_DN/UP_CROP_W: start [13:0]=0, end [29:16]=1139 */
		snprintf(d, 64, "DRC8 T%u scale_dn_crop_w_start", i);
		CHECK(d, c->scale_dn_crop_w.bits.scale_dn_crop_w_start, 0);
		snprintf(d, 64, "DRC8 T%u scale_dn_crop_w_end", i);
		CHECK(d, c->scale_dn_crop_w.bits.scale_dn_crop_w_end, 1139);
		snprintf(d, 64, "DRC8 T%u scale_up_crop_w_start", i);
		CHECK(d, c->scale_up_crop_w.bits.scale_up_crop_w_start, 0);
		snprintf(d, 64, "DRC8 T%u scale_up_crop_w_end", i);
		CHECK(d, c->scale_up_crop_w.bits.scale_up_crop_w_end, 1139);

		/* WDMA/RDMA (dma_setting: plain u32) */
		snprintf(d, 64, "DRC8 T%u wdma.offset", i); CHECK(d, c->wdma.offset, g_wdma_off[i]);
		snprintf(d, 64, "DRC8 T%u wdma.stride", i); CHECK(d, c->wdma.stride, 256);
		snprintf(d, 64, "DRC8 T%u wdma.len", i);    CHECK(d, c->wdma.len, 128);
		snprintf(d, 64, "DRC8 T%u rdma.offset", i); CHECK(d, c->rdma.offset, g_rdma_off[i]);
		snprintf(d, 64, "DRC8 T%u rdma.stride", i); CHECK(d, c->rdma.stride, 256);
		snprintf(d, 64, "DRC8 T%u rdma.len", i);    CHECK(d, c->rdma.len, 152);

		/* global/shared per-tile: SIMG_SIZE, SIMG_SIZE_RCP, SCALE_UP_OFFSET, ADDR_OFST_H */
		snprintf(d, 64, "DRC8 T%u simg_size ratio_h", i);
		CHECK(d, c->simg_size.bits.ratio_h, 3840);
		snprintf(d, 64, "DRC8 T%u simg_size ratio_v", i);
		CHECK(d, c->simg_size.bits.ratio_v, 1920);
		snprintf(d, 64, "DRC8 T%u simg_size_rcp rcp_h", i);
		CHECK(d, c->simg_size_rcp.bits.ratio_h_rcp, 1092);
		snprintf(d, 64, "DRC8 T%u simg_size_rcp rcp_v", i);
		CHECK(d, c->simg_size_rcp.bits.ratio_v_rcp, 2184);
		snprintf(d, 64, "DRC8 T%u scale_up_ofst_x", i);
		CHECK(d, c->scale_up_offset.bits.scale_up_ofst_x, 1920);
		snprintf(d, 64, "DRC8 T%u scale_up_ofst_y", i);
		CHECK(d, c->scale_up_offset.bits.scale_up_ofst_y, g_up_ofy[i]);
		snprintf(d, 64, "DRC8 T%u addr_ofst_h_up", i);
		CHECK(d, c->addr_ofst_h_up.bits.addr_ofst_h_up, 0);
		snprintf(d, 64, "DRC8 T%u addr_ofst_h_down", i);
		CHECK(d, c->addr_ofst_h_down.bits.addr_ofst_h_down, 65536);
		snprintf(d, 64, "DRC8 T%u simg_pxl_num_rcp_yn_xn", i);
		CHECK(d, c->simg_pxl_rcp_00.bits.simg_pxl_num_rcp_yn_xn, 582);
		snprintf(d, 64, "DRC8 T%u crop_en", i);
		CHECK(d, c->crop_en, 1);
		snprintf(d, 64, "DRC8 T%u insert_en", i);
		CHECK(d, c->insert_en, 1);
		snprintf(d, 64, "DRC8 T%u scale_dn_crop_en", i);
		CHECK(d, c->scale_dn_crop_en, 1);
		snprintf(d, 64, "DRC8 T%u scale_up_crop_en", i);
		CHECK(d, c->scale_up_crop_en, 1);
		snprintf(d, 64, "DRC8 T%u bayer_flip", i);
		CHECK(d, c->bayer_flip, 0);
	}
}

/* ----------------- DRC sweep (reg_subimg_width/height, 每个 = x-1, x 4对齐) -----------------
 * 验证随 subimg 联动的字段 (曾在 31/35 特化硬编码, 换 subimg 暴露):
 * scale_up_ofst_x/y, poly_crop_h_end, poly_crop_w_end/start, addr_ofst_v_up/down,
 * scale_dn_crop_h_start/end。金值来自 formulas 引擎重算 v1.6 Excel
 * "DRC 8tile mode" (xcheck: 12 组 sw/sh, 4608/4608 field-cells 全对;
 * 含 33/35 非法非整除输入 — B6/B7 按实数公式复刻)。
 * poly_h_end 为 6-bit 寄存器, 末行极粗 subimg 可为负 → 按 &0x3f 截断。 */
struct drc_sweep_gold {
	const char *name;
	u32 sw_m1, sh_m1;
	u32 sx, tmw, rdma_w_end_l, rdma_w_end_r, rdma_en, pxl_nn;
	u32 bayer_flip[8];
	u32 up_ofx[8], up_ofy[8];
	u32 poly_h_end[8];	/* 已按 6-bit 截断 */
	u32 poly_w_end_L[8], poly_w_str_R[8];
	u32 vup[8], vdown[8];
	u32 dn_hs[8], dn_he[8];
	/* DMA (v1.6 DRC8 R96-R147): stride=(sw_m1+1)*8, wdma_len=poly_bytes,
	 * rdma_len=8*(sx+1), rdma右tile_off=(sw_m1-sx)*8 (v1.6 R116)。
	 */
	u32 wdma_off[8], rdma_off[8];
	u32 wdma_str, wdma_len, rdma_str, rdma_len;
};

static const struct drc_sweep_gold DRC_SWEEP[] = {
	{ "15/19", 15, 19,
	  9, 1199, 9, 10, 0, 161,
	  {0, 0, 0, 0, 0, 0, 0, 0},
	  {3840, 3840, 3840, 3840, 3840, 3840, 3840, 3840}, {1728, 1728, 832, 832, 576, 576, 320, 320},
	  {5, 5, 5, 5, 5, 5, 1, 1}, {7, 9, 7, 9, 7, 9, 7, 9}, {0, 2, 0, 2, 0, 2, 0, 2},
	  {512, 512, 768, 768, 768, 768, 0, 0}, {768, 768, 768, 768, 768, 768, 0, 0},
	  {0, 0, 68, 68, 72, 72, 76, 76}, {323, 323, 391, 391, 395, 395, 183, 183},
	  {0, 64, 768, 832, 1536, 1600, 2304, 2368}, {0, 48, 512, 560, 1280, 1328, 2048, 2096},
	  128, 64, 128, 80 },
	{ "47/23", 47, 23,
	  27, 1119, 27, 28, 0, 582,
	  {0, 0, 0, 0, 0, 0, 0, 0},
	  {1280, 1280, 1280, 1280, 1280, 1280, 1280, 1280}, {1440, 1440, 544, 544, 864, 864, 1184, 1184},
	  {7, 7, 7, 7, 7, 7, 63, 63}, {23, 27, 23, 27, 23, 27, 23, 27}, {0, 4, 0, 4, 0, 4, 0, 4},
	  {1920, 1920, 2688, 2688, 2688, 2688, 0, 0}, {3072, 3072, 3072, 3072, 3072, 3072, 0, 0},
	  {0, 0, 104, 104, 144, 144, 184, 184}, {359, 359, 463, 463, 503, 503, 183, 183},
	  {0, 192, 3072, 3264, 6144, 6336, 9216, 9408}, {0, 160, 1920, 2080, 4608, 4768, 7296, 7456},
	  384, 192, 384, 224 },
	{ "63/59", 63, 59,
	  36, 1109, 36, 37, 1, 1941,
	  {0, 0, 0, 0, 0, 0, 0, 0},
	  {960, 960, 960, 960, 960, 960, 960, 960}, {576, 576, 832, 832, 576, 576, 320, 320},
	  {17, 17, 17, 17, 17, 17, 5, 5}, {31, 36, 31, 36, 31, 36, 31, 36}, {0, 5, 0, 5, 0, 5, 0, 5},
	  {7168, 7168, 9216, 9216, 8704, 8704, 0, 0}, {9216, 9216, 9216, 9216, 9216, 9216, 0, 0},
	  {0, 0, 68, 68, 72, 72, 76, 76}, {323, 323, 391, 391, 395, 395, 183, 183},
	  {0, 256, 9216, 9472, 18432, 18688, 27648, 27904}, {0, 216, 7168, 7384, 16384, 16600, 25088, 25304},
	  512, 256, 512, 296 },
	{ "11/11", 11, 11,
	  6, 1119, 6, 7, 1, 72,
	  {0, 0, 0, 0, 0, 0, 0, 0},
	  {5120, 5120, 5120, 5120, 5120, 5120, 5120, 5120}, {2880, 2880, 1984, 1984, 5184, 5184, 2624, 2624},
	  {3, 3, 3, 3, 3, 3, 63, 63}, {5, 6, 5, 6, 5, 6, 5, 6}, {0, 1, 0, 1, 0, 1, 0, 1},
	  {192, 192, 384, 384, 288, 288, 0, 0}, {384, 384, 384, 384, 384, 384, 0, 0},
	  {0, 0, 104, 104, 144, 144, 184, 184}, {359, 359, 463, 463, 503, 503, 183, 183},
	  {0, 48, 384, 432, 768, 816, 1152, 1200}, {0, 40, 192, 232, 576, 616, 864, 904},
	  96, 48, 96, 56 },
	{ "59/7", 59, 7,
	  34, 1119, 34, 35, 1, 242,
	  {0, 0, 0, 0, 0, 0, 0, 0},
	  {1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024}, {4320, 4320, 3424, 3424, 6624, 6624, 1184, 1184},
	  {2, 2, 2, 2, 2, 2, 62, 62}, {29, 34, 29, 34, 29, 34, 29, 34}, {0, 5, 0, 5, 0, 5, 0, 5},
	  {480, 480, 1440, 1440, 960, 960, 0, 0}, {1440, 1440, 1440, 1440, 1440, 1440, 0, 0},
	  {0, 0, 149, 149, 234, 234, 319, 319}, {404, 404, 553, 553, 638, 638, 183, 183},
	  {0, 240, 1440, 1680, 2880, 3120, 4320, 4560}, {0, 200, 480, 680, 1920, 2120, 2880, 3080},
	  480, 240, 480, 280 },
	{ "23/39", 23, 39,
	  13, 1119, 13, 14, 0, 485,
	  {0, 0, 0, 0, 0, 0, 0, 0},
	  {2560, 2560, 2560, 2560, 2560, 2560, 2560, 2560}, {864, 864, 1696, 1696, 1440, 1440, 1184, 1184},
	  {11, 11, 11, 11, 11, 11, 3, 3}, {11, 13, 11, 13, 11, 13, 11, 13}, {0, 2, 0, 2, 0, 2, 0, 2},
	  {1728, 1728, 2304, 2304, 2304, 2304, 0, 0}, {2304, 2304, 2304, 2304, 2304, 2304, 0, 0},
	  {0, 0, 68, 68, 72, 72, 76, 76}, {323, 323, 391, 391, 395, 395, 183, 183},
	  {0, 96, 2304, 2400, 4608, 4704, 6912, 7008}, {0, 80, 1728, 1808, 4032, 4112, 6336, 6416},
	  192, 96, 192, 112 },
	{ "33/35", 33, 35,
	  19, 1128, 19, 20, 0, 618,
	  {0, 1, 0, 1, 0, 1, 0, 1},
	  {1807, 1807, 1807, 1807, 1807, 1807, 1807, 1807}, {960, 960, 64, 64, 1344, 1344, 704, 704},
	  {10, 10, 10, 10, 10, 10, 2, 2}, {16, 19, 16, 19, 16, 19, 16, 19}, {0, 3, 0, 3, 0, 3, 0, 3},
	  {2176, 2176, 2992, 2992, 2720, 2720, 0, 0}, {2992, 2992, 2992, 2992, 2992, 2992, 0, 0},
	  {0, 0, 74, 74, 84, 84, 94, 94}, {329, 329, 403, 403, 413, 413, 183, 183},
	  {0, 136, 2992, 3128, 5984, 6120, 8976, 9112}, {0, 112, 2176, 2288, 5168, 5280, 7888, 8000},
	  272, 136, 272, 160 },
};

static void test_drc_sweep(void)
{
	char d[80];
	for (u32 gi = 0; gi < sizeof(DRC_SWEEP) / sizeof(DRC_SWEEP[0]); gi++) {
		const struct drc_sweep_gold *g = &DRC_SWEEP[gi];
		struct tile_hw_param p;
		init_param(&p, 8);
		isp_tile_drc_update(&p, g->sw_m1, g->sh_m1);
		for (u32 i = 0; i < 8; i++) {
			struct isp_drc_tile_cfg *c = &p.tile[i].drc;
		snprintf(d, 80, "DRCsw[%s] T%u sx", g->name, i);
		CHECK(d, c->simg_num.bits.simg_x_num_m1, g->sx);
		snprintf(d, 80, "DRCsw[%s] T%u tmw", g->name, i);
		CHECK(d, c->tile_full_image.bits.tm_fimg_w, g->tmw);
		snprintf(d, 80, "DRCsw[%s] T%u rdma_w_end", g->name, i);
		CHECK(d, c->rdma_poly_crop.bits.rdma_poly_crop_w_end,
		      p.is_left[i] ? g->rdma_w_end_l : g->rdma_w_end_r);
		snprintf(d, 80, "DRCsw[%s] T%u rdma_en", g->name, i);
		CHECK(d, c->rdma_poly_crop.bits.rdma_poly_crop_en, g->rdma_en);
		snprintf(d, 80, "DRCsw[%s] T%u pxl_nn", g->name, i);
		CHECK(d, c->simg_pxl_rcp_00.bits.simg_pxl_num_rcp_yn_xn, g->pxl_nn);
		snprintf(d, 80, "DRCsw[%s] T%u bayer_flip", g->name, i);
		CHECK(d, c->bayer_flip, g->bayer_flip[i]);
			snprintf(d, 80, "DRCsw[%s] T%u up_ofx", g->name, i);
			CHECK(d, c->scale_up_offset.bits.scale_up_ofst_x, g->up_ofx[i]);
			snprintf(d, 80, "DRCsw[%s] T%u up_ofy", g->name, i);
			CHECK(d, c->scale_up_offset.bits.scale_up_ofst_y, g->up_ofy[i]);
			snprintf(d, 80, "DRCsw[%s] T%u poly_h_end", g->name, i);
			CHECK(d, c->poly_crop_w.bits.poly_crop_h_end, g->poly_h_end[i]);
			snprintf(d, 80, "DRCsw[%s] T%u poly_w_end", g->name, i);
			CHECK(d, c->poly_crop_w.bits.poly_crop_w_end, g->poly_w_end_L[i]);
			snprintf(d, 80, "DRCsw[%s] T%u poly_w_str", g->name, i);
			CHECK(d, c->poly_crop_w.bits.poly_crop_w_start,
			      p.is_left[i] ? 0 : g->poly_w_str_R[i]);
			snprintf(d, 80, "DRCsw[%s] T%u vup", g->name, i);
			CHECK(d, c->addr_ofst_v_up.bits.addr_ofst_v_up, g->vup[i]);
			snprintf(d, 80, "DRCsw[%s] T%u vdown", g->name, i);
			CHECK(d, c->addr_ofst_v_down.bits.addr_ofst_v_down, g->vdown[i]);
			snprintf(d, 80, "DRCsw[%s] T%u dn_hs", g->name, i);
			CHECK(d, c->scale_dn_crop_h.bits.scale_dn_crop_h_start, g->dn_hs[i]);
			snprintf(d, 80, "DRCsw[%s] T%u dn_he", g->name, i);
			CHECK(d, c->scale_dn_crop_h.bits.scale_dn_crop_h_end, g->dn_he[i]);
			snprintf(d, 80, "DRCsw[%s] T%u wdma_off", g->name, i);
			CHECK(d, c->wdma.offset, g->wdma_off[i]);
			snprintf(d, 80, "DRCsw[%s] T%u rdma_off", g->name, i);
			CHECK(d, c->rdma.offset, g->rdma_off[i]);
			snprintf(d, 80, "DRCsw[%s] T%u wdma_str", g->name, i);
			CHECK(d, c->wdma.stride, g->wdma_str);
			snprintf(d, 80, "DRCsw[%s] T%u wdma_len", g->name, i);
			CHECK(d, c->wdma.len, g->wdma_len);
			snprintf(d, 80, "DRCsw[%s] T%u rdma_str", g->name, i);
			CHECK(d, c->rdma.stride, g->rdma_str);
			snprintf(d, 80, "DRCsw[%s] T%u rdma_len", g->name, i);
			CHECK(d, c->rdma.len, g->rdma_len);
		}
	}
}

/* ----------------- CNR sweep (scale ∈ {8,16}) -----------------
 * CNR 缩放倍率 (Excel B9) 只能取 8 或 16。验证随 scale 联动的全局寄存器
 * (曾在 scale=8 特化硬编码): subimg_w, scl_down_mode, wdma_stride, sub_img/sfact。
 * 金值来自 Excel CNR 8tile sheet 公式 (cnr_probe 对 scale=8/16 双验证)。 */
static void test_cnr_sweep(void)
{
	struct { u32 scale, sub_img_h, sfact, subimg_w, scl_mode, wdma_stride; } gold[] = {
		{  8, 68, 8192, 120, 1, 368 },
		{ 16, 34, 4096,  60, 2, 192 },
	};
	char d[80];
	for (u32 gi = 0; gi < 2; gi++) {
		struct tile_hw_param p;
		init_param(&p, 8);
		isp_tile_cnr_update(&p, gold[gi].scale);
		struct isp_cnr_tile_cfg *c = &p.tile[0].cnr;
		snprintf(d, 80, "CNRsw[s%u] sub_img_h", gold[gi].scale);
		CHECK(d, c->lca_sub_img_h.raw, gold[gi].sub_img_h);
		snprintf(d, 80, "CNRsw[s%u] sfact_h", gold[gi].scale);
		CHECK(d, c->lca_h_sfact.raw, gold[gi].sfact);
		snprintf(d, 80, "CNRsw[s%u] subimg_w", gold[gi].scale);
		CHECK(d, c->subimg_w.raw, gold[gi].subimg_w);
		snprintf(d, 80, "CNRsw[s%u] scl_down_mode", gold[gi].scale);
		CHECK(d, c->scl_down_ctrl.bits.scl_down_mode, gold[gi].scl_mode);
		snprintf(d, 80, "CNRsw[s%u] wdma_stride", gold[gi].scale);
		CHECK(d, c->wdma.stride, gold[gi].wdma_stride);
	}
}

/* ----------------- LDCI 8-tile (sweep: blk_num_h/v + gb + hist + roi) -----------------
 * 金值全部来自 formulas 引擎重算 Excel "ldci 8tile mode" sheet (遵循 excel-gold
 * process rule: 不得从 C 反推)。每组 = {输入} + 21 个 per-tile 字段 gold。
 * 覆盖 59/15 (原始) + 62/34 (用户目标) + 48/40 + 40/36 (blk_num>32, hist>1 约束点)。 */
struct ldci_gold {
	const char *name;
	u32 bnh, bnv, hist, align, rx, ry, rw, rh;	/* 输入 */
	u32 blk_w, blk_h, recip_v, recip_h, recip;	/* global (Excel R34-38) */
	u32 g_bnh[8], g_bnh_bm[8], g_bnh_full[8];
	u32 g_crop_wstr[8], g_roi_off[8], g_roi_x[8], g_roi_y[8];
	s32 g_roi_w[8];					/* 可为负 */
	u32 g_roi_h[8], g_1stpix[8], g_lmap[8], g_rdma[8];
	u32 g_saxy[8], g_upnp[8], g_bnv[8], g_bnv_bm[8];
	u32 g_top_lgb[8], g_top_rgb[8], g_top_upgb[8], g_top_dngb[8];
};

static const struct ldci_gold LDCI_GOLD[] = {
	{ "59/15", 59, 15, 7, 4, 200, 230, 300, 200, 32, 72, 910, 2048, 58254,
	  {34,33,34,33,34,33,34,33}, {30,29,30,29,30,29,30,29}, {59,59,59,59,59,59,59,59},
	  {0,0,0,0,0,0,0,0}, {0,1,0,1,1,1,1,1}, {200,0,200,0,200,0,200,0}, {230,230,0,0,0,0,0,0},
	  {300,-460,300,-460,300,-460,300,-460}, {90,90,110,110,0,0,0,0}, {0,0,0,0,0,0,0,0},
	  {0,30,256,286,576,606,832,862}, {0,24,64,88,384,408,640,664},
	  {0,0,40,40,0,0,32,32}, {0,0,2,2,2,2,2,2}, {8,8,11,11,9,9,5,5}, {4,4,5,5,4,4,2,2},
	  {0,128,0,128,0,128,0,128}, {128,0,128,0,128,0,128,0},
	  {0,0,32,32,72,72,40,40}, {96,96,56,56,88,88,0,0} },
	{ "62/34", 62, 34, 7, 4, 200, 230, 300, 200, 30, 30, 2184, 2184, 149130,
	  {37,34,37,34,37,34,37,34}, {31,31,31,31,31,31,31,31}, {62,62,62,62,62,62,62,62},
	  {0,8,0,8,0,8,0,8}, {0,1,0,1,1,1,1,1}, {200,0,200,0,200,0,200,0}, {230,230,0,0,0,0,0,0},
	  {300,-430,300,-430,300,-430,300,-430}, {90,90,110,110,0,0,0,0}, {0,2,0,2,0,2,0,2},
	  {0,31,704,735,1408,1439,2048,2079}, {0,26,384,410,1088,1114,1728,1754},
	  {0,0,16,16,6,6,26,26}, {0,0,2,2,2,2,2,2}, {15,15,20,20,17,17,7,7}, {11,11,11,11,10,10,4,4},
	  {0,90,0,90,0,90,0,90}, {158,0,158,0,158,0,158,0},
	  {0,0,74,74,84,84,64,64}, {54,54,44,44,64,64,0,0} },
	{ "48/40", 48, 40, 5, 4, 300, 128, 400, 300, 40, 26, 2520, 1638, 129055,
	  {28,27,28,27,28,27,28,27}, {24,24,24,24,24,24,24,24}, {48,48,48,48,48,48,48,48},
	  {0,8,0,8,0,8,0,8}, {0,1,0,1,1,1,1,1}, {300,0,300,0,300,0,300,0}, {128,128,0,0,0,0,0,0},
	  {400,-260,400,-260,400,-260,400,-260}, {192,192,108,108,0,0,0,0}, {0,0,0,0,0,0,0,0},
	  {0,24,624,648,1200,1224,1776,1800}, {0,19,336,355,960,979,1536,1555},
	  {0,0,22,22,4,4,12,12}, {0,0,2,2,2,2,2,2}, {17,17,23,23,20,20,8,8}, {13,13,12,12,12,12,4,4},
	  {0,120,0,120,0,120,0,120}, {128,0,128,0,128,0,128,0},
	  {0,0,82,82,74,74,66,66}, {46,46,54,54,62,62,0,0} },
	{ "40/36", 40, 36, 3, 4, 500, 50, 200, 600, 48, 30, 2184, 1365, 93206,
	  {23,22,23,22,23,22,23,22}, {20,20,20,20,20,20,20,20}, {40,40,40,40,40,40,40,40},
	  {0,32,0,32,0,32,0,32}, {0,1,0,1,0,1,1,1}, {500,0,500,0,500,0,500,0}, {50,50,0,0,0,0,0,0},
	  {200,-260,200,-260,200,-260,200,-260}, {270,270,320,320,10,10,0,0}, {0,0,0,0,0,0,0,0},
	  {0,20,528,548,1056,1076,1536,1556}, {0,16,288,304,816,832,1296,1312},
	  {0,0,16,16,6,6,26,26}, {0,0,2,2,2,2,2,2}, {15,15,20,20,19,19,9,9}, {11,11,11,11,10,10,4,4},
	  {0,96,0,96,0,96,0,96}, {128,0,128,0,128,0,128,0},
	  {0,0,74,74,84,84,64,64}, {54,54,44,44,64,64,0,0} },
	/* 追加 sweep 点: blk_num (33..63, 含边界>32) + roi 边界 (全帧/右下/微型) + hist(2..9) */
	{ "50/50", 50, 50, 4, 4, 100, 100, 500, 400, 38, 20, 3276, 1724, 176602,
	  {29,28,29,28,29,28,29,28}, {25,25,25,25,25,25,25,25}, {50,50,50,50,50,50,50,50},
	  {0,4,0,4,0,4,0,4}, {0,1,0,1,1,1,1,1}, {100,0,100,0,100,0,100,0}, {100,100,0,0,0,0,0,0},
	  {500,-350,500,-350,500,-350,500,-350}, {220,220,180,180,0,0,0,0}, {0,0,0,0,0,0,0,0},
	  {0,25,1088,1113,2112,2137,3136,3161}, {0,20,640,660,1664,1684,2688,2708},
	  {0,0,16,16,16,16,16,16}, {0,0,2,2,2,2,2,2}, {22,22,28,28,24,24,8,8}, {17,17,16,16,16,16,5,5},
	  {0,114,0,114,0,114,0,114}, {138,0,138,0,138,0,138,0},
	  {0,0,84,84,84,84,84,84}, {44,44,44,44,44,44,0,0} },
	{ "63/63", 63, 63, 9, 4, 960, 540, 400, 300, 30, 16, 4096, 2184, 279620,
	  {37,35,37,35,37,35,37,35}, {32,31,32,31,32,31,32,31}, {63,63,63,63,63,63,63,63},
	  {0,8,0,8,0,8,0,8}, {1,1,1,0,1,0,1,1}, {960,0,960,0,960,0,960,0}, {540,540,220,220,0,0,0,0},
	  {400,400,400,400,400,400,400,400}, {0,0,100,100,200,200,0,0}, {0,0,0,0,0,0,0,0},
	  {0,32,1344,1376,2624,2656,3904,3936}, {0,26,896,922,2176,2202,3456,3482},
	  {0,0,0,0,0,0,0,0}, {0,0,2,2,2,2,2,2}, {26,26,32,32,29,29,9,9}, {21,21,20,20,20,20,6,6},
	  {0,120,0,120,0,120,0,120}, {128,0,128,0,128,0,128,0},
	  {0,0,80,80,80,80,80,80}, {48,48,48,48,48,48,0,0} },
	{ "33/33", 33, 33, 2, 4, 50, 800, 900, 200, 58, 32, 2048, 1129, 72315,
	  {19,18,19,18,19,18,19,18}, {17,16,17,16,17,16,17,16}, {33,33,33,33,33,33,33,33},
	  {0,38,0,38,0,38,0,38}, {1,1,1,1,0,1,0,1}, {50,0,50,0,50,0,50,0}, {800,800,480,480,160,160,0,0},
	  {900,-36,900,-36,900,-36,900,-36}, {0,0,0,0,160,160,40,40}, {0,2,0,2,0,2,0,2},
	  {0,17,480,497,960,977,1440,1457}, {0,13,288,301,768,781,1248,1261},
	  {0,0,0,0,0,0,0,0}, {0,0,2,2,2,2,2,2}, {14,14,18,18,17,17,7,7}, {10,10,10,10,10,10,3,3},
	  {0,116,0,116,0,116,0,116}, {102,0,102,0,102,0,102,0},
	  {0,0,64,64,64,64,64,64}, {64,64,64,64,64,64,0,0} },
	{ "55/20", 55, 20, 6, 4, 700, 300, 250, 250, 34, 54, 1213, 1927, 73103,
	  {32,30,32,30,32,30,32,30}, {28,27,28,27,28,27,28,27}, {55,55,55,55,55,55,55,55},
	  {0,18,0,18,0,18,0,18}, {0,1,0,1,1,1,1,1}, {700,0,700,0,700,0,700,0}, {300,300,0,0,0,0,0,0},
	  {250,-2,250,-2,250,-2,250,-2}, {20,20,230,230,0,0,0,0}, {0,0,0,0,0,0,0,0},
	  {0,28,384,412,768,796,1152,1180}, {0,23,128,151,512,535,896,919},
	  {0,0,40,40,36,36,32,32}, {0,0,2,2,2,2,2,2}, {10,10,14,14,12,12,6,6}, {6,6,6,6,6,6,2,2},
	  {0,102,0,102,0,102,0,102}, {136,0,136,0,136,0,136,0},
	  {0,0,68,68,72,72,76,76}, {60,60,56,56,52,52,0,0} },
	{ "62/34 roi0", 62, 34, 7, 4, 0, 0, 1920, 1080, 30, 30, 2184, 2184, 149130,
	  {37,34,37,34,37,34,37,34}, {31,31,31,31,31,31,31,31}, {62,62,62,62,62,62,62,62},
	  {0,8,0,8,0,8,0,8}, {0,0,0,0,0,0,0,0}, {0,0,0,0,0,0,0,0}, {0,0,0,0,0,0,0,0},
	  {1920,990,1920,990,1920,990,1920,990}, {320,320,320,320,320,320,120,120}, {0,2,0,2,0,2,0,2},
	  {0,31,704,735,1408,1439,2048,2079}, {0,26,384,410,1088,1114,1728,1754},
	  {0,0,16,16,6,6,26,26}, {0,0,2,2,2,2,2,2}, {15,15,20,20,17,17,7,7}, {11,11,11,11,10,10,4,4},
	  {0,90,0,90,0,90,0,90}, {158,0,158,0,158,0,158,0},
	  {0,0,74,74,84,84,64,64}, {54,54,44,44,64,64,0,0} },
	{ "62/34 roiR", 62, 34, 7, 4, 1500, 900, 300, 300, 30, 30, 2184, 2184, 149130,
	  {37,34,37,34,37,34,37,34}, {31,31,31,31,31,31,31,31}, {62,62,62,62,62,62,62,62},
	  {0,8,0,8,0,8,0,8}, {1,1,1,1,1,0,1,0}, {0,570,0,570,0,570,0,570}, {900,900,580,580,260,260,0,0},
	  {300,300,300,300,300,300,300,300}, {0,0,0,0,60,60,120,120}, {0,2,0,2,0,2,0,2},
	  {0,31,704,735,1408,1439,2048,2079}, {0,26,384,410,1088,1114,1728,1754},
	  {0,0,16,16,6,6,26,26}, {0,0,2,2,2,2,2,2}, {15,15,20,20,17,17,7,7}, {11,11,11,11,10,10,4,4},
	  {0,90,0,90,0,90,0,90}, {158,0,158,0,158,0,158,0},
	  {0,0,74,74,84,84,64,64}, {54,54,44,44,64,64,0,0} },
	{ "48/40 tiny", 48, 40, 5, 4, 960, 540, 16, 16, 40, 26, 2520, 1638, 129055,
	  {28,27,28,27,28,27,28,27}, {24,24,24,24,24,24,24,24}, {48,48,48,48,48,48,48,48},
	  {0,8,0,8,0,8,0,8}, {1,1,1,0,1,1,1,1}, {960,0,960,0,960,0,960,0}, {540,540,220,220,0,0,0,0},
	  {16,16,16,16,16,16,16,16}, {0,0,16,16,0,0,0,0}, {0,0,0,0,0,0,0,0},
	  {0,24,624,648,1200,1224,1776,1800}, {0,19,336,355,960,979,1536,1555},
	  {0,0,22,22,4,4,12,12}, {0,0,2,2,2,2,2,2}, {17,17,23,23,20,20,8,8}, {13,13,12,12,12,12,4,4},
	  {0,120,0,120,0,120,0,120}, {128,0,128,0,128,0,128,0},
	  {0,0,82,82,74,74,66,66}, {46,46,54,54,62,62,0,0} },
	{ "40/36 h2", 40, 36, 2, 4, 400, 400, 300, 300, 48, 30, 2184, 1365, 93206,
	  {23,22,23,22,23,22,23,22}, {20,20,20,20,20,20,20,20}, {40,40,40,40,40,40,40,40},
	  {0,32,0,32,0,32,0,32}, {1,1,0,1,0,1,1,1}, {400,0,400,0,400,0,400,0}, {400,400,80,80,0,0,0,0},
	  {300,-260,300,-260,300,-260,300,-260}, {0,0,240,240,60,60,0,0}, {0,0,0,0,0,0,0,0},
	  {0,20,528,548,1056,1076,1536,1556}, {0,16,288,304,816,832,1296,1312},
	  {0,0,16,16,6,6,26,26}, {0,0,2,2,2,2,2,2}, {15,15,20,20,19,19,9,9}, {11,11,11,11,10,10,4,4},
	  {0,96,0,96,0,96,0,96}, {128,0,128,0,128,0,128,0},
	  {0,0,74,74,84,84,64,64}, {54,54,44,44,64,64,0,0} },
};

static void test_ldci_8tile(void)
{
	char d[80];
	for (u32 gi = 0; gi < sizeof(LDCI_GOLD) / sizeof(LDCI_GOLD[0]); gi++) {
		const struct ldci_gold *g = &LDCI_GOLD[gi];
		struct tile_hw_param p;
		init_param(&p, 8);
		isp_tile_top_calc(&p);	/* guard band 依赖 top 几何 (row_y/th) */
		isp_tile_ldci_update(&p, g->bnh, g->bnv, g->hist, g->align,
				     g->rx, g->ry, g->rw, g->rh);

		snprintf(d, 80, "LDCI[%s] blk_w", g->name); CHECK(d, p.global.ldci_blk_w, g->blk_w);
		snprintf(d, 80, "LDCI[%s] blk_h", g->name); CHECK(d, p.global.ldci_blk_h, g->blk_h);
		snprintf(d, 80, "LDCI[%s] recip_v", g->name); CHECK(d, p.global.ldci_recip_v, g->recip_v);
		snprintf(d, 80, "LDCI[%s] recip_h", g->name); CHECK(d, p.global.ldci_recip_h, g->recip_h);
		snprintf(d, 80, "LDCI[%s] recip", g->name); CHECK(d, p.global.ldci_recip, g->recip);

		for (u32 i = 0; i < 8; i++) {
			struct isp_ldci_tile_cfg *c = &p.tile[i].ldci;
			struct isp_top_tile_cfg *t = &p.tile[i].top;
			s32 rw_got = (s32)c->roi_axis_1.bits.dci_roi_width;
			if (rw_got & 0x1000) rw_got -= 0x2000;	/* 13-bit signed */

			snprintf(d, 80, "LDCI[%s] T%u bnh", g->name, i);
			CHECK(d, c->blk_num.bits.ldci_blk_num_h, g->g_bnh[i]);
			snprintf(d, 80, "LDCI[%s] T%u bnh_bm", g->name, i);
			CHECK(d, c->blk_num.bits.ldci_blk_num_h_blkmean, g->g_bnh_bm[i]);
			snprintf(d, 80, "LDCI[%s] T%u bnh_full", g->name, i);
			CHECK(d, c->blk_num.bits.ldci_blk_num_h_fullimage, g->g_bnh_full[i]);
			snprintf(d, 80, "LDCI[%s] T%u crop_wstr", g->name, i);
			CHECK(d, c->crop_w.bits.ldci_crop_w_str, g->g_crop_wstr[i]);
			/* Excel R39/R41-45: crop_en=1, crop_w_end=tw-1, crop_h_str=0,
			 * crop_h_end=th-1, tile_vir_width_lft/rgt=0 (几何派生/常量) */
			snprintf(d, 80, "LDCI[%s] T%u crop_en", g->name, i);
			CHECK(d, c->crop_en.bits.ldci_crop_enable, 1);
			snprintf(d, 80, "LDCI[%s] T%u crop_w_end", g->name, i);
			CHECK(d, c->crop_w.bits.ldci_crop_w_end, p.tw[i] - 1);
			snprintf(d, 80, "LDCI[%s] T%u crop_h_str", g->name, i);
			CHECK(d, c->crop_h.bits.ldci_crop_h_str, 0);
			snprintf(d, 80, "LDCI[%s] T%u crop_h_end", g->name, i);
			CHECK(d, c->crop_h.bits.ldci_crop_h_end, p.th[i] - 1);
			snprintf(d, 80, "LDCI[%s] T%u vir_lft", g->name, i);
			CHECK(d, c->tile_pad.bits.ldci_tile_vir_width_lft, 0);
			snprintf(d, 80, "LDCI[%s] T%u vir_rgt", g->name, i);
			CHECK(d, c->tile_pad.bits.ldci_tile_vir_width_rgt, 0);
			snprintf(d, 80, "LDCI[%s] T%u roi_off", g->name, i);
			CHECK(d, c->roi_ctl.bits.dci_roi_en_one_tile_off, g->g_roi_off[i]);
			snprintf(d, 80, "LDCI[%s] T%u roi_x", g->name, i);
			CHECK(d, c->roi_axis_0.bits.dci_roi_start_x, g->g_roi_x[i]);
			snprintf(d, 80, "LDCI[%s] T%u roi_y", g->name, i);
			CHECK(d, c->roi_axis_0.bits.dci_roi_start_y, g->g_roi_y[i]);
			snprintf(d, 80, "LDCI[%s] T%u roi_w", g->name, i);
			CHECK(d, rw_got, g->g_roi_w[i]);
			snprintf(d, 80, "LDCI[%s] T%u roi_h", g->name, i);
			CHECK(d, c->roi_axis_1.bits.dci_roi_height, g->g_roi_h[i]);
			snprintf(d, 80, "LDCI[%s] T%u 1stpix", g->name, i);
			CHECK(d, c->first_pix_step, g->g_1stpix[i]);
			snprintf(d, 80, "LDCI[%s] T%u lmap", g->name, i);
			CHECK(d, c->lmap_wdma.offset, g->g_lmap[i]);
			snprintf(d, 80, "LDCI[%s] T%u rdma", g->name, i);
			CHECK(d, c->rdma.offset, g->g_rdma[i]);
			snprintf(d, 80, "LDCI[%s] T%u saxy", g->name, i);
			CHECK(d, c->down_restrict.bits.ldci_starting_axis_y, g->g_saxy[i]);
			snprintf(d, 80, "LDCI[%s] T%u upnp", g->name, i);
			CHECK(d, c->down_restrict.bits.ldci_up_no_padding_blk, g->g_upnp[i]);
			snprintf(d, 80, "LDCI[%s] T%u bnv", g->name, i);
			CHECK(d, c->blk_num.bits.ldci_blk_num_v, g->g_bnv[i]);
			snprintf(d, 80, "LDCI[%s] T%u bnv_bm", g->name, i);
			CHECK(d, c->blk_num_v_blkmean, g->g_bnv_bm[i]);
			snprintf(d, 80, "LDCI[%s] T%u top_lgb", g->name, i);
			CHECK(d, t->yuv_ldci_lr.bits.ldci_left_guard_band, g->g_top_lgb[i]);
			snprintf(d, 80, "LDCI[%s] T%u top_rgb", g->name, i);
			CHECK(d, t->yuv_ldci_lr.bits.ldci_right_guard_band, g->g_top_rgb[i]);
			snprintf(d, 80, "LDCI[%s] T%u top_upgb", g->name, i);
			CHECK(d, t->yuv_gb.bits.ldci_up_guard_band, g->g_top_upgb[i]);
			snprintf(d, 80, "LDCI[%s] T%u top_dngb", g->name, i);
			CHECK(d, t->yuv_gb.bits.ldci_down_guard_band, g->g_top_dngb[i]);
		}
	}
}

/* ----------------- CLSC 8-tile ----------------- */
static void test_clsc_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_clsc_calc(&p);

	for (u32 i = 0; i < 8; i++) {
		struct isp_clsc_tile_cfg *c = &p.tile[i].clsc;
		char d[64];
		snprintf(d, 64, "CLSC8 T%u imgx0", i); CHECK(d, c->imgx0, p.is_left[i] ? 32064 : 515456);
		snprintf(d, 64, "CLSC8 T%u blk_start", i); CHECK(d, c->blk_start, p.is_left[i] ? 0 : 14);
		snprintf(d, 64, "CLSC8 T%u blk_end", i); CHECK(d, c->blk_end,
			p.is_left[i] ? ((i < 2) ? 22 : 26) : 36);
	}
	CHECK("CLSC8 global xstep", p.global.clsc_xstep, 581);
	CHECK("CLSC8 global ystep", p.global.clsc_ystep, 1032);
	CHECK("CLSC8 global imgx0_base", p.global.clsc_imgx0_base, 32064);
	CHECK("CLSC8 global imgy0_base", p.global.clsc_imgy0_base, 32544);
}

/* ----------------- LSCR 8-tile ----------------- */
static void test_lscr_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_lscr_calc(&p);

	for (u32 i = 0; i < 8; i++) {
		struct isp_lscr_tile_cfg *c = &p.tile[i].lscr;
		char d[64];
		snprintf(d, 64, "LSCR8 T%u centerx", i); CHECK(d, c->wrap_3.bits.lscr_centerx, p.is_left[i] ? 960 : 128);
		snprintf(d, 64, "LSCR27 T%u left",  i); CHECK(d, c->wrap_27.bits.llsc_tile_left_guard_band,  p.is_left[i] ?   0 : 128);
		snprintf(d, 64, "LSCR27 T%u right", i); CHECK(d, c->wrap_27.bits.llsc_tile_right_guard_band, p.is_left[i] ? 128 :   0);
	}
	CHECK("LSCR8 tile_num_reg", p.tile[0].lscr.tile_num_reg, 7);
	CHECK("LSCR8 tile_mode_en_top", p.tile[0].lscr.tile_mode_en_top, 1);
}

/* ----------------- AE 8-tile ----------------- */
static void test_ae_8tile(void)
{
	struct tile_hw_param p;
	static const u32 blk_off[] = {0, 128, 2448, 2576, 4896, 5024, 7344, 7472};
	static const u32 wgt_off[] = {0, 0, 0, 0, 0, 0, 0, 8160};
	init_param(&p, 8);
	isp_tile_ae_calc(&p, 1, 5, 33, 29);

	for (u32 i = 0; i < 8; i++) {
		struct isp_ae_tile_cfg *c = &p.tile[i].ae;
		char d[64];
		snprintf(d, 64, "AE8 T%u imgw", i); CHECK(d, c->imgw, p.tw[i]);
		snprintf(d, 64, "AE8 T%u imgh", i); CHECK(d, c->imgh, p.th[i]);
		snprintf(d, 64, "AE8 T%u ppm_xs", i); CHECK(d, c->ppm_xs, p.is_left[i] ? 0 : 832);
		snprintf(d, 64, "AE8 T%u ppm_xe", i); CHECK(d, c->ppm_xe, p.is_left[i] ? 1087 : 1919);
		snprintf(d, 64, "AE8 T%u blk_dma_offset", i); CHECK(d, c->blk_dma.offset, blk_off[i]);
		snprintf(d, 64, "AE8 T%u wgt_dma_offset", i); CHECK(d, c->wgt_dma.offset, wgt_off[i]);
	}
	CHECK("AE8 global left_blk_num", p.global.ae_left_blk_num, 16);
}

static void test_ae_dma_stride_8tile(void)
{
	struct tile_hw_param p;
	static const u32 blk_off[] = {0, 128, 2176, 2304, 4624, 4752, 7072, 7200};
	static const u32 wgt_off[] = {0, 0, 0, 0, 0, 0, 0, 8160};
	char d[64];
	u32 i;

	init_param(&p, 8);
	isp_tile_ae_calc(&p, 0, 0, 31, 29);

	for (i = 0; i < 8; i++) {
		snprintf(d, sizeof(d), "AE8 blk_w60 T%u blk_dma_offset", i);
		CHECK(d, p.tile[i].ae.blk_dma.offset, blk_off[i]);
		snprintf(d, sizeof(d), "AE8 blk_w60 T%u wgt_dma_offset", i);
		CHECK(d, p.tile[i].ae.wgt_dma.offset, wgt_off[i]);
	}
}

/* ----------------- AF 8-tile ----------------- */
static void test_af_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_af_calc(&p, 8, 2, 34, 15);

	for (u32 i = 0; i < 8; i++) {
		struct isp_af_tile_cfg *c = &p.tile[i].af;
		char d[64];
		static const u32 bny[] = {5, 5, 4, 4, 5, 5, 1, 1};
		static const u32 ofy[] = {2, 2, 101, 101, 65, 65, 100, 100};
		static const u32 seglen[] = {2720, 2720, 2176, 2176, 2720, 2720, 544, 544};
		static const u32 offset[] = {0, 2720, 5440, 7616, 9792, 12512, 15232, 15776};
		snprintf(d, 64, "AF8 T%u block_num_y", i); CHECK(d, c->block_num_y.raw, bny[i]);
		snprintf(d, 64, "AF8 T%u offset_x", i); CHECK(d, c->offset_x.bits.af_offset_x, p.is_left[i] ? 8 : 128);
		snprintf(d, 64, "AF8 T%u offset_y", i); CHECK(d, c->offset_x.bits.af_offset_y, ofy[i]);
		snprintf(d, 64, "AF8 T%u dma.len", i); CHECK(d, c->dma.len, seglen[i]);
		snprintf(d, 64, "AF8 T%u dma.stride", i); CHECK(d, c->dma.stride, seglen[i]);
		snprintf(d, 64, "AF8 T%u dma.offset", i); CHECK(d, c->dma.offset, offset[i]);
	}
	CHECK("AF8 global block_num_x", p.global.af_block_num_x, 17);
	CHECK("AF8 global block_w", p.global.af_block_w, 56);
	CHECK("AF8 global block_h", p.global.af_block_h, 71);
}

static void test_af_8tile_dynamic(void)
{
	struct tile_hw_param p;

	init_param(&p, 8);
	isp_tile_af_calc(&p, 12, 4, 32, 14);

	for (u32 i = 0; i < 8; i++) {
		struct isp_af_tile_cfg *c = &p.tile[i].af;
		char d[64];
		static const u32 bny[] = {5, 5, 4, 4, 4, 4, 1, 1};
		static const u32 ofy[] = {4, 4, 128, 128, 112, 112, 96, 96};
		static const u32 seglen[] = {2560, 2560, 2048, 2048,
					     2048, 2048, 512, 512};
		static const u32 offset[] = {0, 2560, 5120, 7168,
					     9216, 11264, 13312, 13824};
		snprintf(d, 64, "AF8D T%u block_num_x", i); CHECK(d, c->block_num_x.raw, 16);
		snprintf(d, 64, "AF8D T%u block_num_y", i); CHECK(d, c->block_num_y.raw, bny[i]);
		snprintf(d, 64, "AF8D T%u block_w", i); CHECK(d, c->block_w.raw, 59);
		snprintf(d, 64, "AF8D T%u block_h", i); CHECK(d, c->block_h.raw, 76);
		snprintf(d, 64, "AF8D T%u offset_x", i);
		CHECK(d, c->offset_x.bits.af_offset_x, p.is_left[i] ? 12 : 124);
		snprintf(d, 64, "AF8D T%u offset_y", i);
		CHECK(d, c->offset_x.bits.af_offset_y, ofy[i]);
		snprintf(d, 64, "AF8D T%u dma.len", i); CHECK(d, c->dma.len, seglen[i]);
		snprintf(d, 64, "AF8D T%u dma.stride", i); CHECK(d, c->dma.stride, seglen[i]);
		snprintf(d, 64, "AF8D T%u dma.offset", i); CHECK(d, c->dma.offset, offset[i]);
	}
	CHECK("AF8D global block_num_x", p.global.af_block_num_x, 16);
	CHECK("AF8D global block_w", p.global.af_block_w, 59);
	CHECK("AF8D global block_h", p.global.af_block_h, 76);
}

static void test_af_cfg_validation(void)
{
	CHECK("AF valid default", isp_af_cfg_valid(1920, 1080, 8, 2, 34, 15, true), 1);
	CHECK("AF valid non-tile", isp_af_cfg_valid(1920, 1080, 8, 2, 17, 15, false), 1);
	CHECK("AF valid max counts", isp_af_cfg_valid(1920, 1080, 8, 2, 34, 15, true), 1);
	CHECK("AF invalid offset_x", isp_af_cfg_valid(1920, 1080, 7, 2, 34, 15, true), 0);
	CHECK("AF invalid offset_y", isp_af_cfg_valid(1920, 1080, 8, 1, 34, 15, true), 0);
	CHECK("AF invalid odd tile x", isp_af_cfg_valid(1920, 1080, 8, 2, 33, 15, true), 0);
	CHECK("AF invalid block_num", isp_af_cfg_valid(1920, 1080, 8, 2, 35, 15, true), 0);
	CHECK("AF invalid tile y", isp_af_cfg_valid(1920, 1080, 8, 2, 34, 16, true), 0);
	CHECK("AF invalid non-tile x", isp_af_cfg_valid(1920, 1080, 8, 2, 32, 15, false), 0);
	CHECK("AF invalid block_w", isp_af_cfg_valid(1920, 1080, 920, 2, 34, 15, true), 0);
	CHECK("AF invalid block_h", isp_af_cfg_valid(1920, 1080, 8, 2, 34, 72, true), 0);
	CHECK("AF invalid exact_height", isp_af_cfg_valid(1920, 1080, 8, 2, 34, 7, true), 0);
}

/* ----------------- DPCM 8-tile ----------------- */
static void test_dpcm_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_dpcm_calc(&p);

	for (u32 i = 0; i < 8; i++) {
		struct isp_dpcm_tile_cfg *c = &p.tile[i].dpcm;
		char d[64];
		snprintf(d, 64, "DPCM8 T%u frame_widthm1_dpcm", i); CHECK(d, c->sel9.bits.frame_widthm1_dpcm, p.is_left[i] ? 1091u : 1087u);
		snprintf(d, 64, "DPCM8 T%u tile_mode_en", i); CHECK(d, c->sel0.bits.dpcm_tile_mode_en, p.is_left[i] ? 0 : 1);
		snprintf(d, 64, "DPCM8 T%u tile_num", i); CHECK(d, c->sel0.bits.tile_number, p.is_left[i] ? 0 : 1);
	}
	CHECK("DPCM8 global fake_pix_num", p.global.dpcm_fake_pix_num, 4);
	CHECK("DPCM8 global csi_bdg_seglen", p.global.dpcm_csi_bdg_seglen, 1449);
}

/* ----------------- vi_sel_le (non-dpcm RDMA) ----------------- */
static void test_vi_sel_le_8tile(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_vi_sel_le_calc(&p);
	{
		/* Excel rows 97-111. basel = 0x40000000 + offset
		 * (ini: 40000000/400004e0/400b4000/400b44e0/40195000/401954e0/40276000/402764e0) */
		u32 exp_off[8] = {0, 1248, 737280, 738528, 1658880, 1660128, 2580480, 2581728};
		char d[64];
		for (u32 i = 0; i < 8; i++) {
			struct dma_setting *v = &p.tile[i].dpcm.vi_sel_le;
			snprintf(d, 64, "vi_sel_le T%u offset", i);  CHECK(d, v->offset, exp_off[i]);
			snprintf(d, 64, "vi_sel_le T%u stride", i);  CHECK(d, v->stride, 2880u);
			snprintf(d, 64, "vi_sel_le T%u seglen", i);  CHECK(d, v->len, 1632u);
			snprintf(d, 64, "vi_sel_le T%u segnum", i);  CHECK(d, v->num, 0u);
		}
	}
}

/* ----------------- global values ----------------- */
static void test_global_values(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	isp_tile_cnr_calc(&p);
	isp_tile_ae_calc(&p, 1, 5, 33, 29);
	isp_tile_af_calc(&p, 8, 2, 34, 15);
	isp_tile_clsc_calc(&p);
	isp_tile_dpcm_calc(&p);
	isp_tile_ldci_calc(&p);

	CHECK("global cnr_scale", p.global.cnr_scale, 8);
	CHECK("global cnr_full_img_w", p.global.cnr_full_img_w, 960);
	CHECK("global ae_left_blk_num", p.global.ae_left_blk_num, 16);
	CHECK("global af_block_num_x", p.global.af_block_num_x, 17);
	CHECK("global af_block_w", p.global.af_block_w, 56);
	CHECK("global af_block_h", p.global.af_block_h, 71);
	CHECK("global clsc_xstep", p.global.clsc_xstep, 581);
	CHECK("global clsc_ystep", p.global.clsc_ystep, 1032);
	CHECK("global clsc_imgx0_base", p.global.clsc_imgx0_base, 32064);
	CHECK("global clsc_imgy0_base", p.global.clsc_imgy0_base, 32544);
	CHECK("global dpcm_fake_pix_num", p.global.dpcm_fake_pix_num, 4);
	CHECK("global ldci_blk_w", p.global.ldci_blk_w, 32);
	CHECK("global ldci_blk_h", p.global.ldci_blk_h, 72);
	/* CHECK dpcm test below */
	CHECK("global dpcm_csi_bdg_seglen", p.global.dpcm_csi_bdg_seglen, 1449);
}

/* ===================================================================== *
 * Dump mode — per-tile register tables for Excel diff
 * ===================================================================== */
static void dump_geometry(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	printf("\n[GEOMETRY]\n");
	printf("  tile_num=%u  count_h=%u  count_v=%u  row_advance=%u\n",
		p->tile_num, p->count_h, p->count_v, p->row_advance);
	dump_header();
	for (u32 i = 0; i < n; i++) v[i] = p->tw[i];  dump_reg_row("tw", v);
	for (u32 i = 0; i < n; i++) v[i] = p->th[i];  dump_reg_row("th", v);
	for (u32 i = 0; i < n; i++) v[i] = p->col[i];  dump_reg_row("col", v);
	for (u32 i = 0; i < n; i++) v[i] = p->row[i];  dump_reg_row("row", v);
	for (u32 i = 0; i < n; i++) v[i] = p->is_left[i];  dump_reg_row("is_left", v);
	for (u32 i = 0; i < n; i++) v[i] = p->overlap_top[i];  dump_reg_row("overlap_top", v);
	for (u32 i = 0; i < n; i++) v[i] = p->overlap_bot[i];  dump_reg_row("overlap_bot", v);
	for (u32 i = 0; i < n; i++) v[i] = p->row_y[i];  dump_reg_row("row_y", v);
}

static void dump_top(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	printf("\n[TOP]\n"); dump_header();
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.raw_2.bits.img_heightm_1_2x;        dump_reg_row("img_heightm_1_2x [29:16]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.raw_3.bits.img_heightm_0;        dump_reg_row("img_heightm_0 [29:16]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_size.bits.yuv_top_imgh_m1;     dump_reg_row("yuv_top_imgh_m1 [29:16]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_size.bits.yuv_top_imgw_m1;  dump_reg_row("yuv_top_imgw_m1 [13:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_y_x.bits.crop_start_x; dump_reg_row("Y crop_start_x [13:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_y_x.bits.crop_end_x;   dump_reg_row("Y crop_end_x [29:16]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_y.bits.crop_start_y;   dump_reg_row("Y crop_start_y [13:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_y.bits.crop_end_y;     dump_reg_row("Y crop_end_y [29:16]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_c_x.bits.crop_start_x; dump_reg_row("C crop_start_x [13:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_c_x.bits.crop_end_x;   dump_reg_row("C crop_end_x [29:16]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_c.bits.crop_start_y;   dump_reg_row("C crop_start_y [13:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuvcrop_c.bits.crop_end_y;     dump_reg_row("C crop_end_y [29:16]", v);

	printf("\n  [yuv_gb]\n"); dump_header();
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_gb.raw & 0x3FFF;        dump_reg_row("yuv_gb.guard_width [13:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = (p->tile[i].top.yuv_gb.raw >> 14) & 0x1FF; dump_reg_row("yuv_gb.ldci_up_guard_band [22:14]", v);
	for (u32 i = 0; i < n; i++) v[i] = (p->tile[i].top.yuv_gb.raw >> 23) & 0x1FF; dump_reg_row("yuv_gb.ldci_down_guard_band [31:23]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_y_dma.len;             dump_reg_row("yuv_y_dma.len (seglen)", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_y_dma.offset;         dump_reg_row("yuv_y_dma.offset (y_off)", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_y_dma.stride;         dump_reg_row("yuv_y_dma.stride", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_uv_dma.stride;        dump_reg_row("yuv_uv_dma.stride", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_uv_dma.offset;        dump_reg_row("yuv_uv_dma.offset (uv_off)", v);

	printf("\n  [tile_mode_ctrl + ldci_lr (struct) ; raw_top1/yuv_crop/rawcrop (from tw/th)]\n"); dump_header();
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.rgb_mode.bits.tile_mode_en;     dump_reg_row("rgb tile_mode_en [0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.rgb_mode.bits.tile_num;          dump_reg_row("rgb tile_num [3:1]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_mode.bits.tile_mode_en;     dump_reg_row("yuv tile_mode_en [0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_mode.bits.tile_num;          dump_reg_row("yuv tile_num [3:1]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_mode.bits.tile_crop_enable;  dump_reg_row("yuv tile_crop_enable [4]", v);
	/* raw_top1 raw_2/full_img_size/raw_crop + yuv_crop_ctrl = (tw-1, th-1);
	 * config writes them from global tw/th (no per-tile struct field). */
	for (u32 i = 0; i < n; i++) v[i] = p->tw[i] - 1;  dump_reg_row("raw_top1/yuv_crop imgw_m1 [13:0] (=tw-1)", v);
	for (u32 i = 0; i < n; i++) v[i] = p->th[i] - 1;  dump_reg_row("raw_top1/yuv_crop imgh_m1 [29:16] (=th-1)", v);
	/* raw_isp_crop (PRE_RAW_VI_SEL_CROP_LE): full-tile window (0..tw-1, 0..th-1) */
	for (u32 i = 0; i < n; i++) v[i] = 0;            dump_reg_row("rawcrop start_y [13:0] (=0)", v);
	for (u32 i = 0; i < n; i++) v[i] = p->th[i] - 1; dump_reg_row("rawcrop end_y [29:16] (=th-1)", v);
	for (u32 i = 0; i < n; i++) v[i] = 0;            dump_reg_row("rawcrop start_x [13:0] (=0)", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tw[i] - 1; dump_reg_row("rawcrop end_x [29:16] (=tw-1)", v);
	/* yuv ldci left/right guard (Excel sheet1 R52-53) */
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_ldci_lr.bits.ldci_left_guard_band;  dump_reg_row("ldci_left_guard_band [8:0]", v);
	for (u32 i = 0; i < n; i++) v[i] = p->tile[i].top.yuv_ldci_lr.bits.ldci_right_guard_band; dump_reg_row("ldci_right_guard_band [24:16]", v);
}

static void dump_drc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ===== Excel register order by hardware offset ===== */

	/* 0x04 FIMG_SIZE [13:0]=fimg_w_m1, [29:16]=fimg_h_m1 */
	printf("\n[DRC]  0x04 FIMG_SIZE\n"); dump_header();
	FILLV(v, p->tile[i].drc.fimg_size.bits.fimg_w_m1); dump_reg_row("  fimg_w_m1 [13:0]", v);
	FILLV(v, p->tile[i].drc.fimg_size.bits.fimg_h_m1); dump_reg_row("  fimg_h_m1 [29:16]", v);

	/* 0x08 SIMG_NUM [5:0]=simg_x_num_m1, [13:8]=simg_y_num_m1 */
	printf("\n[DRC]  0x08 SIMG_NUM\n"); dump_header();
	FILLV(v, p->tile[i].drc.simg_num.bits.simg_x_num_m1); dump_reg_row("  simg_x_num_m1 [5:0]", v);
	FILLV(v, p->tile[i].drc.simg_num.bits.simg_y_num_m1); dump_reg_row("  simg_y_num_m1 [13:8]", v);

	/* 0x0C SIMG_SIZE <shared> [15:0]=ratio_h, [31:16]=ratio_v */
	printf("\n[DRC]  0x0C SIMG_SIZE  + 0x10 SIMG_SIZE_RCP  (all tiles share)\n"); dump_header();
	dump_shared("  ratio_h [15:0]",       p->tile[0].drc.simg_size.bits.ratio_h);
	dump_shared("  ratio_v [31:16]",      p->tile[0].drc.simg_size.bits.ratio_v);
	dump_shared("  ratio_h_rcp [15:0]",   p->tile[0].drc.simg_size_rcp.bits.ratio_h_rcp);
	dump_shared("  ratio_v_rcp [31:16]",  p->tile[0].drc.simg_size_rcp.bits.ratio_v_rcp);

	/* 0x28 RDMA_POLY_CROP */
	printf("\n[DRC]  0x28 RDMA_POLY_CROP\n"); dump_header();
	FILLV(v, p->tile[i].drc.rdma_poly_crop.bits.rdma_poly_crop_w_start); dump_reg_row("  rdma_poly_crop_w_start [5:0]", v);
	FILLV(v, p->tile[i].drc.rdma_poly_crop.bits.rdma_poly_crop_w_end);   dump_reg_row("  rdma_poly_crop_w_end [11:6]", v);
	FILLV(v, p->tile[i].drc.rdma_poly_crop.bits.rdma_poly_crop_h_start); dump_reg_row("  rdma_poly_crop_h_start [21:16]", v);
	FILLV(v, p->tile[i].drc.rdma_poly_crop.bits.rdma_poly_crop_h_end);   dump_reg_row("  rdma_poly_crop_h_end [27:22]", v);
	FILLV(v, p->tile[i].drc.rdma_poly_crop.bits.rdma_poly_crop_en);      dump_reg_row("  rdma_poly_crop_en [31]", v);

	/* 0xCC POLY_CROP_W */
	printf("\n[DRC]  0xCC POLY_CROP_W\n"); dump_header();
	FILLV(v, p->tile[i].drc.poly_crop_w.bits.poly_crop_w_start); dump_reg_row("  poly_crop_w_start [5:0]", v);
	FILLV(v, p->tile[i].drc.poly_crop_w.bits.poly_crop_w_end);   dump_reg_row("  poly_crop_w_end [11:6]", v);
	FILLV(v, p->tile[i].drc.poly_crop_w.bits.poly_crop_h_start); dump_reg_row("  poly_crop_h_start [21:16]", v);
	FILLV(v, p->tile[i].drc.poly_crop_w.bits.poly_crop_h_end);   dump_reg_row("  poly_crop_h_end [27:22]", v);
	FILLV(v, p->tile[i].drc.poly_crop_w.bits.poly_crop_en);      dump_reg_row("  poly_crop_en [31]", v);

	/* 0xD0 TILE_FULL_IMAGE + tile_mode <shared> */
	printf("\n[DRC]  0xD0 TILE_FULL_IMAGE\n"); dump_header();
	FILLV(v, p->tile[i].drc.tile_full_image.bits.tm_fimg_w); dump_reg_row("  tm_fimg_w [13:0]", v);
	FILLV(v, p->tile[i].drc.tile_full_image.bits.tm_fimg_h); dump_reg_row("  tm_fimg_h [29:16]", v);
	dump_shared("  tile_mode", p->tile[0].drc.tile_mode.raw);

	/* 0xD4 OUT_CROP_W + 0xD8 OUT_CROP_H */
	printf("\n[DRC]  0xD4 OUT_CROP_W  + 0xD8 OUT_CROP_H\n"); dump_header();
	FILLV(v, p->tile[i].drc.out_crop_w.bits.crop_w_start); dump_reg_row("  crop_w_start [13:0]", v);
	FILLV(v, p->tile[i].drc.out_crop_w.bits.crop_w_end);   dump_reg_row("  crop_w_end [29:16]", v);
	FILLV(v, p->tile[i].drc.out_crop_h.bits.crop_h_start); dump_reg_row("  crop_h_start [13:0]", v);
	FILLV(v, p->tile[i].drc.out_crop_h.bits.crop_h_end);   dump_reg_row("  crop_h_end [29:16]", v);

	/* 0xDC SRC_INSERT_W + 0xE0 SRC_INSERT_H */
	printf("\n[DRC]  0xDC SRC_INSERT_W  + 0xE0 SRC_INSERT_H\n"); dump_header();
	FILLV(v, p->tile[i].drc.src_insert_w.bits.insert_w_start); dump_reg_row("  insert_w_start [13:0]", v);
	FILLV(v, p->tile[i].drc.src_insert_w.bits.insert_w_end);   dump_reg_row("  insert_w_end [29:16]", v);
	FILLV(v, p->tile[i].drc.src_insert_h.bits.insert_h_start); dump_reg_row("  insert_h_start [13:0]", v);
	FILLV(v, p->tile[i].drc.src_insert_h.bits.insert_h_end);   dump_reg_row("  insert_h_end [29:16]", v);

	/* 0xE4 ADDR_OFST_V_UP + 0xE8 ADDR_OFST_V_DOWN */
	printf("\n[DRC]  0xE4 ADDR_OFST_V_UP  + 0xE8 ADDR_OFST_V_DOWN\n"); dump_header();
	FILLV(v, p->tile[i].drc.addr_ofst_v_up.bits.addr_ofst_v_up);     dump_reg_row("  addr_ofst_v_up [31:0]", v);
	FILLV(v, p->tile[i].drc.addr_ofst_v_down.bits.addr_ofst_v_down); dump_reg_row("  addr_ofst_v_down [31:0]", v);

	/* 0xEC SCALE_DOWN_CROP_W + 0xF0 SCALE_DOWN_CROP_H */
	printf("\n[DRC]  0xEC SCALE_DOWN_CROP_W  + 0xF0 SCALE_DOWN_CROP_H\n"); dump_header();
	FILLV(v, p->tile[i].drc.scale_dn_crop_w.bits.scale_dn_crop_w_start); dump_reg_row("  scale_dn_crop_w_start [13:0]", v);
	FILLV(v, p->tile[i].drc.scale_dn_crop_w.bits.scale_dn_crop_w_end);   dump_reg_row("  scale_dn_crop_w_end [29:16]", v);
	FILLV(v, p->tile[i].drc.scale_dn_crop_h.bits.scale_dn_crop_h_start); dump_reg_row("  scale_dn_crop_h_start [13:0]", v);
	FILLV(v, p->tile[i].drc.scale_dn_crop_h.bits.scale_dn_crop_h_end);   dump_reg_row("  scale_dn_crop_h_end [29:16]", v);

	/* 0xF4 SCALE_UP_CROP_W + 0xF8 SCALE_UP_CROP_H */
	printf("\n[DRC]  0xF4 SCALE_UP_CROP_W  + 0xF8 SCALE_UP_CROP_H\n"); dump_header();
	FILLV(v, p->tile[i].drc.scale_up_crop_w.bits.scale_up_crop_w_start); dump_reg_row("  scale_up_crop_w_start [13:0]", v);
	FILLV(v, p->tile[i].drc.scale_up_crop_w.bits.scale_up_crop_w_end);   dump_reg_row("  scale_up_crop_w_end [29:16]", v);
	FILLV(v, p->tile[i].drc.scale_up_crop_h.bits.scale_up_crop_h_start); dump_reg_row("  scale_up_crop_h_start [13:0]", v);
	FILLV(v, p->tile[i].drc.scale_up_crop_h.bits.scale_up_crop_h_end);   dump_reg_row("  scale_up_crop_h_end [29:16]", v);

	/* 0x110 SCALE_UP_OFFSET <shared> [15:0]=x, [31:16]=y */
	printf("\n[DRC]  0x110 SCALE_UP_OFFSET  (all tiles share)\n"); dump_header();
	dump_shared("  scale_up_ofst_x [15:0]",  p->tile[0].drc.scale_up_offset.bits.scale_up_ofst_x);
	dump_shared("  scale_up_ofst_y [31:16]", p->tile[0].drc.scale_up_offset.bits.scale_up_ofst_y);

	/* 0x114 SIMG_Y_START_END + 0x118 IMG_Y_START_END */
	printf("\n[DRC]  0x114 SIMG_Y_START_END  + 0x118 IMG_Y_START_END\n"); dump_header();
	FILLV(v, p->tile[i].drc.simg_y_start_end.bits.simg_y_start); dump_reg_row("  simg_y_start [5:0]", v);
	FILLV(v, p->tile[i].drc.simg_y_start_end.bits.simg_y_end);   dump_reg_row("  simg_y_end [11:6]", v);
	FILLV(v, p->tile[i].drc.img_y_start_end.bits.fimg_y_start);  dump_reg_row("  fimg_y_start [13:0]", v);
	FILLV(v, p->tile[i].drc.img_y_start_end.bits.fimg_y_end);    dump_reg_row("  fimg_y_end [29:16]", v);

	/* --- extra: simg_pxl_num_rcp <shared> --- */
	printf("\n[DRC]  simg_pxl_num_rcp  (all tiles share)\n"); dump_header();
	dump_shared("  simg_pxl_rcp_yn_xn [19:0]", p->tile[0].drc.simg_pxl_rcp_00.bits.simg_pxl_num_rcp_yn_xn);
	dump_shared("  simg_pxl_rcp_yn_xe [19:0]", p->tile[0].drc.simg_pxl_rcp_01.bits.simg_pxl_num_rcp_yn_xe);
	dump_shared("  simg_pxl_rcp_ye_xn [19:0]", p->tile[0].drc.simg_pxl_rcp_10.bits.simg_pxl_num_rcp_ye_xn);
	dump_shared("  simg_pxl_rcp_ye_xe [19:0]", p->tile[0].drc.simg_pxl_rcp_11.bits.simg_pxl_num_rcp_ye_xe);

	/* --- extra: addr_ofst_h_up/down --- */
	printf("\n[DRC]  addr_ofst_h_up / addr_ofst_h_down\n"); dump_header();
	FILLV(v, p->tile[i].drc.addr_ofst_h_up.bits.addr_ofst_h_up);     dump_reg_row("  addr_ofst_h_up [31:0]", v);
	FILLV(v, p->tile[i].drc.addr_ofst_h_down.bits.addr_ofst_h_down); dump_reg_row("  addr_ofst_h_down [31:0]", v);

	/* --- DMA: WDMA_CTL + RDMA_CTL --- */
	printf("\n[DRC]  WDMA_CTL (DMA per-tile)\n"); dump_header();
	FILLV(v, p->tile[i].drc.wdma.offset); dump_reg_row("  wdma.offset", v);
	FILLV(v, p->tile[i].drc.wdma.stride); dump_reg_row("  wdma.stride (256)", v);
	FILLV(v, p->tile[i].drc.wdma.len);    dump_reg_row("  wdma.len    (128)", v);
	FILLV(v, p->tile[i].drc.wdma.num);    dump_reg_row("  wdma.num    (1)", v);

	printf("\n[DRC]  RDMA_CTL (DMA per-tile)\n"); dump_header();
	FILLV(v, p->tile[i].drc.rdma.offset); dump_reg_row("  rdma.offset", v);
	FILLV(v, p->tile[i].drc.rdma.stride); dump_reg_row("  rdma.stride (256)", v);
	FILLV(v, p->tile[i].drc.rdma.len);    dump_reg_row("  rdma.len    (152)", v);
	FILLV(v, p->tile[i].drc.rdma.num);    dump_reg_row("  rdma.num    (1)", v);
}

static void dump_ldci(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ==== LDCI per-tile registers (Excel rows 32-64, cols E-S) ==== */

	printf("\n[LDCI]  yuv_top_img size\n"); dump_header();
	FILLV(v, p->tile[i].top.yuv_size.bits.yuv_top_imgw_m1); dump_reg_row("  yuv_top_imgw_m1 [13:0]", v);
	FILLV(v, p->tile[i].top.yuv_size.bits.yuv_top_imgh_m1); dump_reg_row("  yuv_top_imgh_m1 [29:16]", v);

	printf("\n[LDCI]  crop\n"); dump_header();
	FILLV(v, p->tile[i].ldci.crop_en.raw);  dump_reg_row("  crop_enable (all=1)", v);
	FILLV(v, p->tile[i].ldci.crop_w.bits.ldci_crop_w_str);   dump_reg_row("  crop_w_str", v);
	FILLV(v, p->tile[i].ldci.crop_w.bits.ldci_crop_w_end);   dump_reg_row("  crop_w_end", v);
	FILLV(v, p->tile[i].ldci.crop_h.bits.ldci_crop_h_str);   dump_reg_row("  crop_h_str", v);
	FILLV(v, p->tile[i].ldci.crop_h.bits.ldci_crop_h_end);   dump_reg_row("  crop_h_end", v);

	printf("\n[LDCI]  blk_num\n"); dump_header();
	FILLV(v, p->tile[i].ldci.blk_num.bits.ldci_blk_num_h);          dump_reg_row("  blk_num_h", v);
	FILLV(v, p->tile[i].ldci.blk_num.bits.ldci_blk_num_h_blkmean);  dump_reg_row("  blk_num_h_blkmean", v);
	FILLV(v, p->tile[i].ldci.blk_num.bits.ldci_blk_num_v);          dump_reg_row("  blk_num_v", v);
	FILLV(v, p->tile[i].ldci.blk_num_v_blkmean);  dump_reg_row("  blk_num_v_blkmean", v);

	printf("\n[LDCI]  vir_width / axis\n"); dump_header();
	FILLV(v, p->tile[i].ldci.tile_pad.bits.ldci_tile_vir_width_lft);  dump_reg_row("  tile_vir_width_lft", v);
	FILLV(v, p->tile[i].ldci.tile_pad.bits.ldci_tile_vir_width_rgt);  dump_reg_row("  tile_vir_width_rgt", v);
	FILLV(v, p->tile[i].ldci.first_pix_step); dump_reg_row("  first_pix_step", v);
	FILLV(v, p->tile[i].ldci.down_restrict.bits.ldci_starting_axis_y);  dump_reg_row("  start_axis_y", v);
	FILLV(v, p->tile[i].ldci.down_restrict.bits.ldci_up_no_padding_blk);  dump_reg_row("  up_no_padding_blk", v);

	printf("\n[LDCI]  padding_blk\n"); dump_header();
	FILLV(v, p->tile[i].ldci.tile_pad.bits.ldci_left_padding_blk);  dump_reg_row("  left_padding_blk", v);
	FILLV(v, p->tile[i].ldci.tile_pad.bits.ldci_right_padding_blk);  dump_reg_row("  right_padding_blk", v);

	printf("\n[LDCI]  DCI ROI\n"); dump_header();
	FILLV(v, p->tile[i].ldci.roi_ctl.bits.dci_roi_enable);  dump_reg_row("  roi_en (0=hit)", v);
	FILLV(v, p->tile[i].ldci.roi_axis_0.bits.dci_roi_start_x);   dump_reg_row("  roi_start_x", v);
	FILLV(v, p->tile[i].ldci.roi_axis_0.bits.dci_roi_start_y);   dump_reg_row("  roi_start_y", v);
	/* sign-extend roi_width/roi_height from 13-bit bitfield back to s32 for display */
	for (u32 i = 0; i < n; i++)
		v[i] = (s32)((p->tile[i].ldci.roi_axis_1.bits.dci_roi_width) << (32 - 13)) >> (32 - 13);
	dump_reg_row_s32("  roi_width (signed)", v);
	for (u32 i = 0; i < n; i++)
		v[i] = (s32)((p->tile[i].ldci.roi_axis_1.bits.dci_roi_height) << (32 - 13)) >> (32 - 13);
	dump_reg_row_s32("  roi_height (signed)", v);

	/* ==== LDCI DMA offsets (Excel rows 56-57) ==== */
	printf("\n[LDCI]  DMA offsets (lmap_wdma / rdma)\n"); dump_header();
	FILLV(v, p->tile[i].ldci.lmap_wdma.offset); dump_reg_row("  lmap_wdma.offset", v);
	FILLV(v, p->tile[i].ldci.rdma.offset);      dump_reg_row("  rdma.offset (reg_basel)", v);

	/* ==== LDCI global (Excel col D: non-tile calculations) ==== */
	printf("\n  [LDCI tunable (Excel col D)]\n");
	/* blk_num_h/v_fullimage 已上提至 cfg.ldci (无 ctx 不 dump)；histsample/pixel_align 在 global */
	dump_global_val("histsample_step",       p->global.ldci_histsample_step);
	dump_global_val("pixel_align",           p->global.ldci_pixel_align);

	printf("\n  [LDCI IP-internal computed]\n");
	dump_global_val("blk_width  (blk_w)",    p->global.ldci_blk_w);
	dump_global_val("blk_height (blk_h)",    p->global.ldci_blk_h);
	dump_global_val("reciprocal_h",          p->global.ldci_recip_h);
	dump_global_val("reciprocal_v",          p->global.ldci_recip_v);
	dump_global_val("reciprocal",            p->global.ldci_recip);
}
static void dump_cnr(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ==== CNR per-tile (Excel K16-K44, cols L-Z = T1-T8) ==== */
	printf("\n[CNR]  K16-K18: tile_mode / img_size\n"); dump_header();
	FILLV(v, p->tile[i].cnr.tile_mode);       dump_reg_row("  K16 reg_tile_mode (N-1)", v);
	FILLV(v, p->tile[i].cnr.lca_src_img_h.raw);    dump_reg_row("  K17 lca_src_img_size_h", v);
	FILLV(v, p->tile[i].cnr.lca_src_img_v.raw);    dump_reg_row("  K18 lca_src_img_size_v", v);

	printf("\n[CNR]  K19-K24: LCA sub/scale\n"); dump_header();
	FILLV(v, p->tile[i].cnr.lca_sub_img_h.raw);    dump_reg_row("  K19 lca_sub_img_size_h", v);
	FILLV(v, p->tile[i].cnr.lca_sub_img_v.raw);    dump_reg_row("  K20 lca_sub_img_size_v", v);
	FILLV(v, p->tile[i].cnr.lca_h_sfact_init_ofs.raw); dump_reg_row_s32("  K21 lca_h_sfact_init_ofs (signed)", v);
	FILLV(v, p->tile[i].cnr.lca_v_sfact_init_ofs.raw); dump_reg_row_s32("  K22 lca_v_sfact_init_ofs (signed)", v);
	FILLV(v, p->tile[i].cnr.lca_h_sfact.raw);      dump_reg_row("  K23 lca_h_sfact", v);
	FILLV(v, p->tile[i].cnr.lca_v_sfact.raw);      dump_reg_row("  K24 lca_v_sfact", v);

	printf("\n[CNR]  K25-K32: RDMA / SCL down crop\n"); dump_header();
	FILLV(v, p->tile[i].cnr.rdma_img_w.raw);       dump_reg_row("  K25 rdma_img_width", v);
	FILLV(v, p->tile[i].cnr.rdma_img_h);       dump_reg_row("  K26 rdma_img_height", v);
	FILLV(v, p->tile[i].cnr.scl_down_crop_en.raw);  dump_reg_row("  K27 scl_down_crop_en", v);
	FILLV(v, p->tile[i].cnr.scl_down_crop_sx.raw);  dump_reg_row("  K28 scl_down_crop_start_x", v);
	FILLV(v, p->tile[i].cnr.scl_down_crop_ex.raw);  dump_reg_row("  K29 scl_down_crop_end_x", v);
	FILLV(v, p->tile[i].cnr.scl_down_crop_sy.raw);  dump_reg_row("  K30 scl_down_crop_start_y", v);
	FILLV(v, p->tile[i].cnr.scl_down_crop_ey.raw);  dump_reg_row("  K31 scl_down_crop_end_y", v);
	FILLV(v, p->tile[i].cnr.subimg_w.raw);          dump_reg_row("  K32 subimg_w", v);

	printf("\n[CNR]  K33-K44: DMA / IFE2 / SCL / MMP\n"); dump_header();
	FILLV(v, p->tile[i].cnr.rdma.offset);        dump_reg_row("  K33 rdma.offset", v);
	FILLV(v, p->tile[i].cnr.wdma.offset); dump_reg_row("  K34 wdma.offset (rel to T0)", v);
	FILLV(v, p->tile[i].cnr.ife2_out_crop_en.raw);  dump_reg_row("  K35 ife2_out_crop_en", v);
	FILLV(v, p->tile[i].cnr.scl_down_ctrl.bits.scl_down_ctrl_en);  dump_reg_row("  K38 scl_down_ctrl_en", v);
	FILLV(v, p->tile[i].cnr.scl_down_ctrl.bits.scl_down_mode);     dump_reg_row("  K39 scl_down_mode", v);
	FILLV(v, p->tile[i].cnr.mmp_scl_size.bits.mmp_scl_in_imgw);      dump_reg_row("  K40 mmp_scl_in_imgw [13:0]", v);
	FILLV(v, p->tile[i].cnr.mmp_scl_size.bits.mmp_scl_in_imgh);      dump_reg_row("  K41 mmp_scl_in_imgh [29:16]", v);
	FILLV(v, p->tile[i].cnr.wdma.stride);      dump_reg_row("  K44 wdma.stride", v);

	printf("\n[CNR]  ppm / motion\n"); dump_header();
	FILLV(v, p->tile[i].cnr.imgw);   dump_reg_row("  imgw", v);
	FILLV(v, p->tile[i].cnr.imgh);   dump_reg_row("  imgh", v);
	FILLV(v, p->tile[i].cnr.ppm_xs); dump_reg_row("  ppm_xs", v);
	FILLV(v, p->tile[i].cnr.ppm_xe); dump_reg_row("  ppm_xe", v);
	FILLV(v, p->tile[i].cnr.ppm_ys); dump_reg_row("  ppm_ys", v);
	FILLV(v, p->tile[i].cnr.ppm_ye); dump_reg_row("  ppm_ye", v);

	printf("\n  [CNR global]\n");
	dump_global_val("cnr_scale", p->global.cnr_scale);
	dump_global_val("cnr_full_img_w", p->global.cnr_full_img_w);
}

/* ----------------- dump helpers for remaining IPs ----------------- */
static void dump_clsc(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ==== CLSC per-tile (Excel rows 27-30, cols E-S = T1-T8) ==== */
	printf("\n[CLSC]\n"); dump_header();
	FILLV(v, p->tile[i].clsc.imgx0);      dump_reg_row("  reg_lsc_imgx0", v);
	FILLV(v, p->tile[i].clsc.imgy0);      dump_reg_row("  reg_lsc_imgy0", v);
	FILLV(v, p->tile[i].clsc.blk_start);  dump_reg_row("  reg_lsc_starting_blk", v);
	FILLV(v, p->tile[i].clsc.blk_end);    dump_reg_row("  reg_lsc_ending_blk", v);
	FILLV(v, p->tile[i].clsc.bayer_type); dump_reg_row("  reg_bayer_type_precrop", v);

	/* ==== CLSC global / tunable (Excel rows 6-9, col B) ==== */
	printf("\n  [CLSC tunable (Excel col B)]\n");
	dump_global_val("reg_lsc_xstep",   p->global.clsc_xstep);
	dump_global_val("reg_lsc_ystep",   p->global.clsc_ystep);
	dump_global_val("reg_lsc_imgx0",   p->global.clsc_imgx0_base);
	dump_global_val("reg_lsc_imgy0",   p->global.clsc_imgy0_base);
}

static void dump_lscr(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ==== LSCR/LLSC per-tile (Excel rows 32-39, cols E-S = T1-T8) ==== */
	printf("\n[LSCR]\n"); dump_header();
	FILLV(v, p->tile[i].lscr.tile_num_reg);     dump_reg_row("  reg_llsc_tile_num", v);
	FILLV(v, p->tile[i].lscr.tile_mode_en_top); dump_reg_row("  reg_llsc_tile_mode_en_top", v);
	FILLV(v, p->tile[i].lscr.wrap_3.bits.lscr_centerx); dump_reg_row("  reg_lscr_centerx", v);
	/* sign-extend centery from 14-bit hardware register back to s32 for display */
	for (u32 i = 0; i < n; i++)
		v[i] = (s32)((p->tile[i].lscr.wrap_3.bits.lscr_centery) << (32 - 14)) >> (32 - 14);
	dump_reg_row_s32("  reg_lscr_centery", v);
	FILLV(v, p->tile[i].lscr.wrap_27.bits.llsc_tile_left_guard_band);   dump_reg_row("  reg_llsc_tile_left_gb", v);
	FILLV(v, p->tile[i].lscr.wrap_27.bits.llsc_tile_right_guard_band);  dump_reg_row("  reg_llsc_tile_right_gb", v);
	FILLV(v, p->tile[i].lscr.wrap_28.bits.llsc_tile_up_guard_band);     dump_reg_row("  reg_llsc_tile_up_gb", v);
	FILLV(v, p->tile[i].lscr.wrap_28.bits.llsc_tile_down_guard_band);   dump_reg_row("  reg_llsc_tile_down_gb", v);
}

static void dump_ae(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ==== AE per-tile (Excel rows 17-29, cols E-S = T1-T8) ==== */
	printf("\n[AE]  img / ppm_crop (rows 17-18)\n"); dump_header();
	FILLV(v, p->tile[i].ae.imgw);   dump_reg_row("  isp_top_img_width", v);
	FILLV(v, p->tile[i].ae.imgh);   dump_reg_row("  isp_top_img_height", v);
	FILLV(v, p->tile[i].ae.ppm_xs); dump_reg_row("  src_ppm_crop_x_start", v);
	FILLV(v, p->tile[i].ae.ppm_xe); dump_reg_row("  src_ppm_crop_x_end", v);
	FILLV(v, p->tile[i].ae.ppm_ys); dump_reg_row("  src_ppm_crop_y_start", v);
	FILLV(v, p->tile[i].ae.ppm_ye); dump_reg_row("  src_ppm_crop_y_end", v);

	printf("\n[AE]  sts_ae / blk params (rows 19-25)\n"); dump_header();
	FILLV(v, p->tile[i].ae.tile_mode.raw); dump_reg_row("  reg_tile_mode (N-1)", v);
	FILLV(v, p->tile[i].ae.offsetx.raw);   dump_reg_row("  reg_sts_ae0_offsetx", v);
	FILLV(v, p->tile[i].ae.offsety.raw);   dump_reg_row("  reg_sts_ae0_offsety", v);
	FILLV(v, p->tile[i].ae.numx_m1.raw);   dump_reg_row("  reg_sts_ae0_numxm1", v);
	FILLV(v, p->tile[i].ae.numy_m1.raw);   dump_reg_row("  reg_sts_ae0_numym1", v);
	FILLV(v, p->tile[i].ae.blk_w.raw);     dump_reg_row("  reg_sts_ae0_width", v);
	FILLV(v, p->tile[i].ae.blk_h.raw);     dump_reg_row("  reg_sts_ae0_height", v);

	printf("\n[AE]  DMA (rows 26-27)\n"); dump_header();
	FILLV(v, p->tile[i].ae.blk_dma.offset); dump_reg_row("  reg_blk_dma_addr_l", v);
	FILLV(v, p->tile[i].ae.wgt_dma.offset); dump_reg_row("  reg_wgt_dma_addr_l", v);

	/* ==== AE tunable (Excel row 9) ==== */
	printf("\n  [AE tunable (Excel col B)]\n");
	dump_global_val("left_blk_num (Excel:左Tile Block数量)", p->global.ae_left_blk_num);
}

static void dump_af(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* ==== AF per-tile (Excel rows 25-39, cols B-I = T0-T7) ==== */
	printf("\n[AF]  block params (rows 25-30)\n"); dump_header();
	FILLV(v, p->tile[i].af.block_num_x.raw); dump_reg_row("  reg_af_block_num_x", v);
	FILLV(v, p->tile[i].af.block_num_y.raw); dump_reg_row("  reg_af_block_num_y", v);
	FILLV(v, p->tile[i].af.block_w.raw);     dump_reg_row("  reg_af_block_width", v);
	FILLV(v, p->tile[i].af.block_h.raw);     dump_reg_row("  reg_af_block_height", v);
	FILLV(v, p->tile[i].af.offset_x.bits.af_offset_x);   dump_reg_row("  reg_af_offset_x", v);
	FILLV(v, p->tile[i].af.offset_x.bits.af_offset_y);   dump_reg_row("  reg_af_offset_y", v);

	printf("\n[AF]  DMA (rows 32-39)\n"); dump_header();
	FILLV(v, p->tile[i].af.dma.offset); dump_reg_row("  dma.offset", v);
	FILLV(v, p->tile[i].af.dma.stride); dump_reg_row("  dma.stride", v);
	FILLV(v, p->tile[i].af.dma.len);    dump_reg_row("  dma.len (seglen)", v);

	printf("\n  [AF global]\n");
	dump_global_val("block_num_x", p->global.af_block_num_x);
	dump_global_val("block_w", p->global.af_block_w);
	dump_global_val("block_h", p->global.af_block_h);
}

static void dump_matf(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	printf("\n[MATF]  DMA offsets (Excel rows 16-21)\n"); dump_header();
	FILLV(v, p->tile[i].matf.st_y.offset);  dump_reg_row("  st_y.offset  (WDMA)", v);
	FILLV(v, p->tile[i].matf.st_c.offset);  dump_reg_row("  st_c.offset  (WDMA)", v);
	FILLV(v, p->tile[i].matf.st_mo.offset); dump_reg_row("  st_mo.offset (WDMA)", v);
	FILLV(v, p->tile[i].matf.ld_y.offset);  dump_reg_row("  ld_y.offset  (RDMA)", v);
	FILLV(v, p->tile[i].matf.ld_c.offset);  dump_reg_row("  ld_c.offset  (RDMA)", v);
	FILLV(v, p->tile[i].matf.ld_mo.offset); dump_reg_row("  ld_mo.offset (RDMA)", v);
}

/* ----------------- MATF ringbuffer 多帧地址 dump + 校验 ----------------- */
static u32 matf_gcd(u32 a, u32 b) { while (b) { u32 r = a % b; a = b; b = r; } return a; }

/* 模型: ring_rows = img_h + tile_height_base + img_h_guard_band
 *       W_N = (phase + frm × step) % buf, step = img_w × img_h
 *       R_N = (phase + (frm-1) × step) % buf
 *       每 tile: ST addr = base + (W + st.offset) % buf
 *                LD addr = base + (R + ld.offset) % buf  (frm==0/reset: LD bypass)
 * 校验: 无单行内部跨 up(seglen<stride 保证), reset 帧 LD bypass
 * per-pipe: frm_num/bufpool/hw_param 各路独立, 多路自适应(不硬编码)
 */
static void dump_matf_ring_addr(struct tile_hw_param *p, u32 nframe)
{
	u32 stride = p->img_width;		/* 1920 (per-pipe hw_param) */
	u32 img_h  = p->img_height;		/* 1080 */
	u32 X = p->tile_height_base + p->img_h_guard_band;	/* 384 */
	u32 ring_rows = img_h + X;		/* 1464 */
	u32 buf_y  = stride * ring_rows;	/* 1920×1464 */
	u32 buf_uv = buf_y / 2;			/* 1920×732 */
	u32 step   = stride * img_h;		/* 1920×1080 */
	u32 phase_y = stride * 4;		/* Y 4 行相位 */
	u32 phase_uv = phase_y / 2;		/* UV 2 行相位 */
	u32 f, t;
	u32 off0_sy[8], off0_ly[8], off0_sc[8], off0_lc[8];
	u32 boundary_hits = 0;

	u32 period_y  = ring_rows / matf_gcd(img_h, ring_rows);
	u32 period_uv = (ring_rows / 2) / matf_gcd(img_h / 2, ring_rows / 2);

	/* 几何参数表 (per-pipe, 多路自适应) */
	printf("\n[MATF ringbuffer 几何参数] (per-pipe: 从 hw_param 取, 不硬编码, 多路自适应)\n");
	printf("  stride=%u img_h=%u X=%u(step_base%u+guard_h%u) ring_rows=%u ",
	       stride, img_h, X, p->tile_height_base, p->img_h_guard_band,
	       ring_rows);
	printf("buf_y=%u(%u行) buf_uv=%u(%u行) step=%u\n",
	       buf_y, buf_y / stride, buf_uv, buf_uv / stride, step);
	printf("  周期(回到phase): Y %u帧, UV %u帧, Y phase=%u行, UV phase=%u行\n",
	       period_y, period_uv, phase_y / stride, phase_uv / stride);

	/* per-tile offset 表 (几何恒定, isp_tile_matf_calc 算一次) */
	printf("  [per-tile offset (isp_tile_matf_calc 算一次, 跨帧恒定)]\n");
	printf("    tile st_y.off ld_y.off st_c.off ld_c.off | st_y.len ld_y.len st_c.len ld_c.len | st_y.num ld_y.num st_c.num ld_c.num\n");
	for (t = 0; t < 8; t++) {
		struct isp_matf_tile_cfg *c = &p->tile[t].matf;
		printf("    T%u   %8u %8u %8u %8u | %7u %7u %7u %7u | %7u %7u %7u %7u\n",
		       t, c->st_y.offset, c->ld_y.offset, c->st_c.offset, c->ld_c.offset,
		       c->st_y.len, c->ld_y.len, c->st_c.len, c->ld_c.len,
		       c->st_y.num, c->ld_y.num, c->st_c.num, c->ld_c.num);
		off0_sy[t] = c->st_y.offset; off0_ly[t] = c->ld_y.offset;
		off0_sc[t] = c->st_c.offset; off0_lc[t] = c->ld_c.offset;
	}

	/* 每帧宽表: 写off/addr/末(h) | 读off/addr/末(h,seg) | 判定 */
	printf("  [每帧 addr = (W_N + offset) %% buf, 宽表对照]  ");
	printf("(W_N=(phase+frm×step)%%buf, R_N=(phase+(frm-1)×step)%%buf; ");
	printf("reset帧 LD bypass)\n");
	printf("  帧tile |   W行   R行 |    写off    写addr       写末( 写h) |    读off    读addr       读末( 读h,读seg) |   判定\n");
	printf("  ------------------------------------------------------------------------------------------------------\n");
	for (f = 0; f < nframe; f++) {
		u64 w_y = (phase_y + (u64)f * step) % buf_y;
		u64 r_y = (phase_y + ((f > 0) ? ((u64)f - 1) * step : 0)) % buf_y;
		int is_rst = (f == 0);

		for (t = 0; t < 8; t++) {
			struct isp_matf_tile_cfg *c = &p->tile[t].matf;
			u32 wa_y = (u32)((w_y + c->st_y.offset) % buf_y);
			u32 ra_y = is_rst ? 0 : (u32)((r_y + c->ld_y.offset) % buf_y);
			u32 we_y = wa_y + (c->st_y.num - 1) * stride + c->st_y.len;
			u32 re_y = is_rst ? 0 : (ra_y + (c->ld_y.num - 1) * stride + c->ld_y.len);
			int w_cross = (we_y > buf_y);
			int r_cross = (!is_rst && re_y > buf_y);
			int w_inner = 0, r_inner = 0;
			for (u32 k = 0; k < c->st_y.num; k++) {
				u32 ra = wa_y + k * stride;
				if (ra < buf_y && ra + c->st_y.len > buf_y) { w_inner = 1; break; }
			}
			if (!is_rst) for (u32 k = 0; k < c->ld_y.num; k++) {
				u32 ra = ra_y + k * stride;
				if (ra < buf_y && ra + c->ld_y.len > buf_y) { r_inner = 1; break; }
			}
			if ((wa_y / stride) % 32 == 0 ||
			    (!is_rst && (ra_y / stride) % 32 == 0)) {
				printf("  !! 帧%u T%u W/R起始行命中32行边界 W=%u R=%u\n",
				       f, t, wa_y / stride, is_rst ? 0 : ra_y / stride);
				boundary_hits++;
			}
			const char *judge;
			if (w_inner && r_inner) judge = "读写跨up!";
			else if (w_inner)       judge = "写跨up!";
			else if (r_inner)       judge = "读跨up!";
			else if (w_cross && r_cross) judge = "读写绕回";
			else if (w_cross)       judge = "写绕回";
			else if (r_cross)       judge = "读绕回";
			else                    judge = "OK";
			printf("  %2u%4u  | %5llu %5llu | %8u %8u %9u(%4u) | %8u %8u %9u(%4u,%4u) | %s\n",
			       f, t, w_y / stride, r_y / stride,
			       c->st_y.offset, wa_y, we_y, c->st_y.num,
			       c->ld_y.offset, ra_y, re_y, c->ld_y.num, c->ld_y.len,
			       judge);
			if (w_inner || r_inner) { printf("  !! 帧%u T%u %s单行内部跨up\n", f, t, w_inner ? (r_inner ? "读写" : "写") : "读"); fail_count++; }
			if (f > 0 && (c->st_y.offset != off0_sy[t] || c->ld_y.offset != off0_ly[t] ||
				      c->st_c.offset != off0_sc[t] || c->ld_c.offset != off0_lc[t])) {
				printf("  !! 帧%u T%u offset 变化 (calc 不应每帧改)\n", f, t);
				fail_count++;
			}
		}
		printf("  \n");
	}
	printf("  (* 判定: OK=图内, 写/读/读写绕回=整行跨buf末尾(硬件low/up自动), 跨up!=单行内部跨(危险))\n");
	printf("  Y phase=4行时, 32行边界命中数: %u\n", boundary_hits);
	if (boundary_hits)
		fail_count++;
}

static void dump_dpcm(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	/* [pre_raw_vi_sel] rows 30-36 */
	printf("\n[DPCM]  pre_raw_vi_sel (rows 30-36)\n"); dump_header();
	FILLV(v, p->tile[i].dpcm.sel9.bits.frame_widthm1_dpcm); dump_reg_row("  sel9: frame_widthm1_dpcm [13:0]", v);
	FILLV(v, p->tile[i].dpcm.sel0.bits.dpcm_tile_mode_en); dump_reg_row("  sel0: dpcm_tile_mode_en", v);
	FILLV(v, p->tile[i].dpcm.sel0.bits.tile_number);       dump_reg_row("  sel0: tile_number", v);
	FILLV(v, p->tile[i].dpcm.sel0.bits.dpcm_bypass);       dump_reg_row("  sel0: dpcm_bypass", v);
	FILLV(v, p->tile[i].dpcm.sel0.bits.fake_pix_bypass);   dump_reg_row("  sel0: fake_pix_bypass", v);
	FILLV(v, p->tile[i].dpcm.sel0.bits.dma_ld_dpcm_mode);  dump_reg_row("  sel0: dma_ld_dpcm_mode", v);

	/* dma_ctl_raw_vi_sel_le_b RDMA vi_sel (Excel rows 37-43). base_sel 由调用方
	 * buf_addr 决定 (非 calc 字段, 不 dump); stride/seglen/segnum *_sel 可由值推断 */
	printf("\n[DPCM]  dma_ctl_raw_vi_sel_le_b RDMA vi_sel (Excel rows 37-43)\n"); dump_header();
	FILLV(v, p->tile[i].dpcm.rdma_vi.offset); dump_reg_row_hex("  reg_basel (hex)", v);
	FILLV(v, (p->tile[i].dpcm.rdma_vi.stride != 0)); dump_reg_row("  reg_stride_sel (1=sw,0=hw)", v);
	FILLV(v, p->tile[i].dpcm.rdma_vi.stride);         dump_reg_row("  reg_stride (1536)", v);
	FILLV(v, (p->tile[i].dpcm.rdma_vi.len != 0));     dump_reg_row("  reg_seglen_sel (1=sw,0=hw)", v);
	FILLV(v, p->tile[i].dpcm.rdma_vi.len);            dump_reg_row("  reg_seglen (819/816)", v);
	FILLV(v, p->tile[i].dpcm.rdma_vi.num);            dump_reg_row("  reg_segnum (=1)", v);

	/* dma_ctl_dpcm_rx_tile (RDMA RX, only right tiles) rows 44-50.
	 * 左 tile 全 0 -> hw mode(不配), 右 tile offset/stride=1536/seglen=6 */
	printf("\n[DPCM]  dma_ctl_dpcm_rx_tile (RDMA RX, rows 44-50)\n"); dump_header();
	FILLV(v, p->tile[i].dpcm.rdma_rx.offset);          dump_reg_row_hex("  reg_basel (hex)", v);
	FILLV(v, (p->tile[i].dpcm.rdma_rx.stride != 0));   dump_reg_row("  reg_stride_sel (1=sw,0=hw)", v);
	FILLV(v, p->tile[i].dpcm.rdma_rx.stride);           dump_reg_row("  reg_stride (1536)", v);
	FILLV(v, (p->tile[i].dpcm.rdma_rx.len != 0));      dump_reg_row("  reg_seglen_sel (1=sw,0=hw)", v);
	FILLV(v, p->tile[i].dpcm.rdma_rx.len);              dump_reg_row("  reg_seglen (=6)", v);
	FILLV(v, p->tile[i].dpcm.rdma_rx.num);              dump_reg_row("  reg_segnum (=1)", v);

	/* global */
	printf("\n  [DPCM tile params]\n");
	dump_global_val("fake_pix_num", p->global.dpcm_fake_pix_num);
	printf("\n  [reg_isp_csi_bdg0 / dma_ctl_csi0_bdg0_b (CSI BDG, rows 51-60)]\n");
	dump_global_val("dma_st_dpcm_mode", p->global.dpcm_dma_st_mode.raw);
	dump_global_val("dma_ld_dpcm_mode", p->global.dpcm_dma_ld_mode.raw);
	dump_global_val("fake_pix_bypass", 0);
	dump_global_val("seglen (all channels)", p->global.dpcm_csi_bdg_seglen);
	dump_global_val("stride (all channels)", p->global.dpcm_csi_bdg_stride);
}

/* [dma_ctl_raw_vi_sel_le_b] non-dpcm RDMA per-tile (Excel rows 97-111).
 * basel = 0x40000000 + offset (ini: 40000000/400004e0/400b4000/...) */
static void dump_vi_sel_le(struct tile_hw_param *p)
{
	u32 n = (p->tile_num <= 1) ? 1 : p->tile_num;
	u32 v[8];

	printf("\n[vi_sel_le]  dma_ctl_raw_vi_sel_le_b (non-dpcm RDMA, Excel rows 97-111)\n");
	dump_header();
	FILLV(v, p->tile[i].dpcm.vi_sel_le.offset); dump_reg_row_hex("  reg_basel offset (hex)", v);
	FILLV(v, p->tile[i].dpcm.vi_sel_le.stride); dump_reg_row("  reg_stride (2880)", v);
	FILLV(v, p->tile[i].dpcm.vi_sel_le.len);    dump_reg_row("  reg_seglen (1632)", v);
	FILLV(v, p->tile[i].dpcm.vi_sel_le.num);    dump_reg_row("  reg_segnum (0, HW mode)", v);
}

static void run_dump_all(void)
{
	struct tile_hw_param p;
	init_param(&p, 8);
	dump_geometry(&p);
	isp_tile_top_calc(&p);
	isp_tile_drc_calc(&p);  dump_drc(&p);
	isp_tile_ldci_calc(&p); dump_top(&p);   /* dump_top 在 ldci 后: yuv_gb 已 backfill */
	dump_ldci(&p);
	isp_tile_cnr_calc(&p);  dump_cnr(&p);
	isp_tile_clsc_calc(&p); dump_clsc(&p);
	isp_tile_lscr_calc(&p); dump_lscr(&p);
	isp_tile_ae_calc(&p, 1, 5, 33, 29);   dump_ae(&p);
	isp_tile_af_calc(&p, 8, 2, 34, 15);   dump_af(&p);
	isp_tile_matf_calc(&p); dump_matf(&p);
	dump_matf_ring_addr(&p, 64);	/* ringbuffer 多帧地址 (覆盖61周期 + reset) */
	isp_tile_dpcm_calc(&p); dump_dpcm(&p);
	isp_tile_vi_sel_le_calc(&p); dump_vi_sel_le(&p);
}

int main(int argc, char *argv[])
{
	for (int j = 1; j < argc; j++) {
		if (strcmp(argv[j], "--dump") == 0) dump_mode = 1;
	}

	if (dump_mode) {
		printf("=== Tile Calc Register Dump (1920x1080, gw=128, gh=64, 8-tile) ===\n");
		printf("=== Compare each row against Excel sheet column ===\n");
		run_dump_all();
		return 0;
	}

	printf("=== Tile Calc Validation (1920x1080, gw=128, gh=64) ===\n");
	printf("=== Golden values from Excel (not md-derived) ===\n");
	test_geometry_all_modes();
	test_top_8tile();
	test_drc_8tile();
	test_drc_sweep();
	test_cnr_sweep();
	test_ldci_8tile();
	test_clsc_8tile();
	test_lscr_8tile();
	test_ae_8tile();
	test_ae_dma_stride_8tile();
	test_af_8tile();
	test_af_8tile_dynamic();
	test_af_cfg_validation();
	test_dpcm_8tile();
	test_vi_sel_le_8tile();
	test_global_values();
	printf("\n=== RESULT: %d PASS / %d FAIL ===\n", pass_count, fail_count);
	return (fail_count > 0) ? 1 : 0;
}
