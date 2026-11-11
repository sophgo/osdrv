/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __VI_TILE_OPS_H__
#define __VI_TILE_OPS_H__

/*
 * vi_tile_ops.h - ISP Tile Mode pre-calculation interface (v6)
 *
 * Requires 84 union reg_* types from vi_reg_fields.h (via vi_tun_cfg.h).
 * vi_reg_types.h is a guarded gateway that picks the right include path for
 * kernel builds (uapi/) vs host test builds (vi_tile_shim.h stub).
 */
#include "vi_reg_types.h"

#define TILE_NUM_MAX 8
#ifndef ROUNDUP
#define ROUNDUP(v, a) ((((v) + (a) - 1) / (a)) * (a))
#endif

/* forward declaration for compilation units that include vi_tile_ops.h
 * before struct isp_ctx is defined (e.g. vi_tun_ip_ctrl.h)
 */
struct isp_ctx;

struct dma_setting {
	u32 offset, stride, len, num;
};

struct isp_tile_global {
	u32 ldci_blk_w, ldci_blk_h;
	u32 ldci_recip_h, ldci_recip_v, ldci_recip;
	/* blk_num_h/v_fullimage 在 isp_ldci_tile_cfg (per-frame 输入变量, tuning 缓存) */
	u32 ldci_histsample_step, ldci_pixel_align;
	u32 clsc_xstep, clsc_ystep;
	u32 clsc_imgx0_base, clsc_imgy0_base;
	u32 af_block_num_x, af_block_w, af_block_h;
	u32 ae_left_blk_num;
	u32 dpcm_fake_pix_num;
	union reg_isp_csi_bdg_bdg_dma_dpcm_mode   dpcm_dma_st_mode;
	union reg_isp_csi_bdg_bdg_dma_ld_dpcm_mode dpcm_dma_ld_mode;
	u32 dpcm_csi_bdg_seglen, dpcm_csi_bdg_stride;
	u32 cnr_scale, cnr_full_img_w;
};

struct isp_top_tile_cfg {
	union reg_raw_top0_raw_2		raw_2;
	union reg_raw_top0_raw_3		raw_3;
	u32 rgb_imgw, rgb_imgh;
	union reg_rgb_top_tile_mode_ctrl	rgb_mode;
	union reg_yuv_top_yuv_top_imgw_m1	yuv_size;
	union reg_yuv_top_yuv_tile_mode_ctrl	yuv_mode;
	union reg_yuv_top_guard_band_ctrl	yuv_gb;
	/* [yuv_top] ldci_tile_mode_ctrl_2: left/right guard band (Excel sheet1 R52-53) */
	union reg_yuv_top_ldci_tile_mode_ctrl_2	yuv_ldci_lr;
	/* per-tile yuvcrop: Y 用 crop_1(y start/end) + crop_2(x start/end), C 同 */
	union reg_crop_crop_1			yuvcrop_y;	/* Y: crop_start_y + crop_end_y */
	union reg_crop_crop_2			yuvcrop_y_x;	/* Y: crop_start_x + crop_end_x */
	union reg_crop_crop_1			yuvcrop_c;	/* C: crop_start_y + crop_end_y (半分辨率) */
	union reg_crop_crop_2			yuvcrop_c_x;	/* C: crop_start_x + crop_end_x (半分辨率) */
	struct dma_setting			yuv_y_dma;
	struct dma_setting			yuv_uv_dma;
};

struct isp_drc_tile_cfg {
	/* 因变量 (calc 算出的 per-tile 寄存器值)。
	 * per-frame 输入 sw_m1/sh_m1 已上提至 isp_pipe.cfg.drc (isp_drc_frame_cfg)。 */
	union reg_drc_simg_size			simg_size;
	union reg_drc_simg_size_rcp		simg_size_rcp;
	union reg_drc_fimg_size			fimg_size;
	union reg_drc_simg_num			simg_num;
	union reg_drc_rdma_poly_crop		rdma_poly_crop;
	union reg_drc_poly_crop_w		poly_crop_w;
	union reg_drc_tile_full_image		tile_full_image;
	union reg_drc_out_crop_w		out_crop_w;
	union reg_drc_out_crop_h		out_crop_h;
	union reg_drc_src_insert_w		src_insert_w;
	union reg_drc_src_insert_h		src_insert_h;
	union reg_drc_addr_ofst_v_up		addr_ofst_v_up;
	union reg_drc_addr_ofst_v_down		addr_ofst_v_down;
	union reg_drc_addr_ofst_h_up		addr_ofst_h_up;
	union reg_drc_addr_ofst_h_down		addr_ofst_h_down;
	union reg_drc_scale_down_crop_w		scale_dn_crop_w;
	union reg_drc_scale_down_crop_h		scale_dn_crop_h;
	union reg_drc_scale_up_crop_w		scale_up_crop_w;
	union reg_drc_scale_up_crop_h		scale_up_crop_h;
	union reg_drc_scale_up_offset		scale_up_offset;
	union reg_drc_tile_mode			tile_mode;
	union reg_drc_img_y_start_end		img_y_start_end;
	union reg_drc_simg_y_start_end		simg_y_start_end;
	union reg_drc_simg_pxl_num_rcp_00	simg_pxl_rcp_00;
	union reg_drc_simg_pxl_num_rcp_01	simg_pxl_rcp_01;
	union reg_drc_simg_pxl_num_rcp_10	simg_pxl_rcp_10;
	union reg_drc_simg_pxl_num_rcp_11	simg_pxl_rcp_11;
	struct dma_setting			wdma;
	struct dma_setting			rdma;
	/* drc_ctrl 内的 tile 使能位与 bayer 翻转条件 (v1.6 R41/46/72/77/93)。
	 * bayer_flip=1 表示右 tile insert 点数为奇数, 写寄存器时取 bayerid^1。
	 */
	u8					crop_en;
	u8					insert_en;
	u8					scale_dn_crop_en;
	u8					scale_up_crop_en;
	u8					bayer_flip;
};

struct isp_cnr_tile_cfg {
	/* img size (Excel K17-K18) */
	u32 imgw, imgh;
	u32 ppm_xs, ppm_xe, ppm_ys, ppm_ye;
	/* motion (÷4) */
	u32 motion_imgw_m1, motion_imgh_m1;
	u32 motion_ppm_xs, motion_ppm_xe, motion_ppm_ys, motion_ppm_ye;
	/* scl down */
	u32 scl_ys, scl_ye;
	/* tile_mode (Excel K16) */
	u32 tile_mode;
	/* LCA src img size (Excel K17-K18) */
	union reg_cnr_cnr_lca_src_img_size_h	lca_src_img_h;
	union reg_cnr_cnr_lca_src_img_size_v	lca_src_img_v;
	/* LCA sub img size (Excel K19-K20) */
	union reg_cnr_cnr_lca_sub_img_size_h	lca_sub_img_h;
	union reg_cnr_cnr_lca_sub_img_size_v	lca_sub_img_v;
	/* LCA scale factor (Excel K21-K24) */
	union reg_cnr_cnr_lca_h_sfact_init_ofs	lca_h_sfact_init_ofs;
	union reg_cnr_cnr_lca_v_sfact_init_ofs	lca_v_sfact_init_ofs;
	union reg_cnr_cnr_lca_h_sfact		lca_h_sfact;
	union reg_cnr_cnr_lca_v_sfact		lca_v_sfact;
	/* RDMA img size (Excel K25-K26) */
	union reg_cnr_tile_mode_rdma_img_width	rdma_img_w;
	u32 rdma_img_h;
	/* SCL down in crop (Excel K27-K31) */
	union reg_cnr_cnr_scl_down_in_crop_en	scl_down_crop_en;
	union reg_cnr_cnr_scl_down_in_crop_start_x scl_down_crop_sx;
	union reg_cnr_cnr_scl_down_in_crop_end_x   scl_down_crop_ex;
	union reg_cnr_cnr_scl_down_in_crop_start_y scl_down_crop_sy;
	union reg_cnr_cnr_scl_down_in_crop_end_y   scl_down_crop_ey;
	/* subimg_w (Excel K32) */
	union reg_cnr_subimg_w_under_notile_mode subimg_w;
	/* DMA (Excel K33-K34, K44) — offset + stride via dma_setting */
	struct dma_setting rdma;
	struct dma_setting wdma;
	/* IFE2 out crop (Excel K35) */
	union reg_cnr_tile_mode_ife2_out_crop_en ife2_out_crop_en;
	/* SCL down ctrl (Excel K38-K39) */
	union reg_cnr_scl_down_ctrl	scl_down_ctrl;
	/* MMP SCL input size (Excel K40-K41) */
	union reg_cnr_mmp_scl_in_size	mmp_scl_size;
};

struct isp_ldci_tile_cfg {
	/* 因变量 (calc 算出的 per-tile 寄存器值)。
	 * per-frame 输入 blk_num_h/v_fullimage, histsample, pixel_align, roi_x/y/w/h
	 * 已上提至 isp_pipe.cfg.ldci (isp_ldci_frame_cfg)。 */
	/* crop: per-tile window */
	union reg_ldci_ldci_crop_width              crop_w;
	union reg_ldci_ldci_crop_height             crop_h;
	union reg_ldci_ldci_crop_enable             crop_en;
	/* blk_num: h/v counts per tile */
	union reg_ldci_ldci_blk_num                 blk_num;
	u32 blk_num_v_blkmean;          /* in reg_ldci_luma_prot_lut4, shared with LUT */
	/* virtual width + padding */
	union reg_ldci_ldci_tile_mode_padding       tile_pad;
	/* start axis / upward padding */
	union reg_ldci_ldci_tile_mode_downward_restrict down_restrict;
	/* ROI */
	union reg_ldci_ldci_roi_ctl                 roi_ctl;
	union reg_ldci_ldci_roi_axis_0              roi_axis_0;
	union reg_ldci_ldci_roi_axis_1              roi_axis_1;
	/* first_pix_step: in reg_ldci_hw_ctl (shared with per-frame force_ck_en/shdw_sel) */
	u32 first_pix_step;
	/* DMA offsets (Excel rows 56-57): reg_basel=RDMA, reg_ldci_lmap_wdma_basel=WDMA */
	struct dma_setting rdma;      /* reg_basel: lmap RDMA per-tile offset */
	struct dma_setting lmap_wdma; /* reg_ldci_lmap_wdma_basel: lmap WDMA per-tile offset */
};

/* DPCM DMA: 统一用 struct dma_setting (offset=stride 基偏移, stride/len/num)。
 * 原 struct dpcm_dma (basel + 3 union) 与 dma_setting 异曲同工, calc 全用 .raw
 * 赋值, 统一后可直接传 ispblk_dma_config_tile, 无需转换。 */

struct isp_dpcm_tile_cfg {
	/* [pre_raw_vi_sel] sel0: tile_mode_en, dpcm_bypass, tile_number, dma_ld_dpcm_mode */
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_0	sel0;
	/* [pre_raw_vi_sel] sel1: frame_widthm1 */
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_1	sel1;
	/* [pre_raw_vi_sel] sel9: frame_widthm1_dpcm (dpcm per-tile width, Excel DPCM8 R30) */
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_9	sel9;

	/* [dma_ctl_raw_vi_sel_le_b] RDMA vi_sel (read DDR, ALL tiles; Excel DPCM8 R37-43).
	 * 原 wdma 字段误命名, 其值即 raw_vi_sel_le RDMA (seglen 819/816), 已并入 rdma_vi. */
	struct dma_setting	rdma_vi;
	/* [dma_ctl_dpcm_rx_tile] RDMA rx_tile (read DDR, only right tiles; Excel R44-50) */
	struct dma_setting	rdma_rx;

	/* [dma_ctl_raw_vi_sel_le_b] non-dpcm RDMA (read DDR, ALL tiles, 1.5 bytes/pixel).
	 * Excel top sheet rows 97-111. offset per-tile relative (runtime adds buf base);
	 * stride=img_width*3/2, len(seglen)=tile_width*3/2, num=1. */
	struct dma_setting	vi_sel_le;
};

struct isp_lscr_tile_cfg {
	union reg_isp_lscr_sc_wrap_0  wrap_0;   /* bypass, hw_auto_cg_en, lsc_bayer_starting, ... */
	union reg_isp_lscr_sc_wrap_3  wrap_3;   /* lscr_centerx, lscr_centery */
	union reg_isp_lscr_sc_wrap_27 wrap_27;  /* llsc_tile_left/right_guard_band */
	union reg_isp_lscr_sc_wrap_28 wrap_28;  /* llsc_tile_up/down_guard_band */
	u32 tile_num_reg;                       /* metadata: N-1 (dump compat only) */
	u32 tile_mode_en_top;                   /* metadata: 1 if tile mode (dump compat only) */
};

struct isp_clsc_tile_cfg {
	u32 imgx0, imgy0; u32 blk_start, blk_end; u32 bayer_type;
};

struct isp_ae_tile_cfg {
	/* 因变量 (calc 算出的 per-tile 寄存器值)。
	 * per-frame 输入 nm_* 已上提至 isp_pipe.cfg.ae (isp_ae_frame_cfg)。 */
	u32 imgw, imgh; u32 ppm_xs, ppm_xe, ppm_ys, ppm_ye;
	union reg_isp_ae_hist_tile_mode		tile_mode;
	union reg_isp_ae_hist_sts_ae_offsetx	offsetx;
	union reg_isp_ae_hist_sts_ae_offsety	offsety;
	union reg_isp_ae_hist_sts_ae_numxm1	numx_m1;
	union reg_isp_ae_hist_sts_ae_numym1	numy_m1;
	union reg_isp_ae_hist_sts_ae_width	blk_w;
	union reg_isp_ae_hist_sts_ae_height	blk_h;
	struct dma_setting blk_dma;	/* reg_blk_dma_base_addr_l (offset/stride/len/num) */
	struct dma_setting wgt_dma;	/* reg_wgt_dma_base_addr_l (offset/stride/len/num) */
};

struct isp_af_tile_cfg {
	union reg_isp_af_af_block_num_x	block_num_x;
	union reg_isp_af_af_block_num_y	block_num_y;
	union reg_isp_af_af_block_width	block_w;
	union reg_isp_af_af_block_height	block_h;
	union reg_isp_af_af_offset_x		offset_x;   /* contains both af_offset_x + af_offset_y */
	struct dma_setting dma;
};

struct isp_matf_tile_cfg {
	u32 img_w, img_h;	/* tile image size (Excel rows 31-32) */
	struct dma_setting st_y;    /* TNR_ST_Y  WDMA (offset / stride / len / num) */
	struct dma_setting st_c;    /* TNR_ST_C  WDMA */
	struct dma_setting st_mo;   /* TNR_ST_MO WDMA */
	struct dma_setting ld_y;    /* TNR_LD_Y  RDMA */
	struct dma_setting ld_c;    /* TNR_LD_C  RDMA */
	struct dma_setting ld_mo;   /* TNR_LD_MO RDMA */
};

struct tile_hw_param {
	u32 img_width, img_height;
	u32 img_w_guard_band, img_h_guard_band;
	u32 tile_num, tile_height_base;
	u32 count_h, count_v, row_advance;
	u32 tw[TILE_NUM_MAX], th[TILE_NUM_MAX];
	u32 col[TILE_NUM_MAX], row[TILE_NUM_MAX];
	u32 row_y[TILE_NUM_MAX], is_left[TILE_NUM_MAX];
	u32 overlap_top[TILE_NUM_MAX], overlap_bot[TILE_NUM_MAX];
	struct isp_tile_global global;
	struct {
		struct isp_top_tile_cfg		top;
		struct isp_drc_tile_cfg		drc;
		struct isp_cnr_tile_cfg		cnr;
		struct isp_ldci_tile_cfg	ldci;
		struct isp_dpcm_tile_cfg	dpcm;
		struct isp_lscr_tile_cfg	lscr;
		struct isp_clsc_tile_cfg	clsc;
		struct isp_ae_tile_cfg		ae;
		struct isp_af_tile_cfg		af;
		struct isp_matf_tile_cfg	matf;
	} tile[TILE_NUM_MAX];
};

struct tile_ops {
	int (*calc)(struct isp_ctx *ctx, struct tile_hw_param *p);
	int (*update_calc)(struct isp_ctx *ctx, struct tile_hw_param *p);	/* 每 tile 前刷新 */
	int (*tile_init)(struct isp_ctx *ctx, u8 pipe);	/* tile mode 初始化：判断 + 填参 + calc */
};

/* tile mode 分辨率 gate 纯函数：供 FE DMA 首配前判断是否启用 tile，
 * 与 cv190x_tile_init gate 判据一致。*/
int vi_tile_is_tile_res(u32 w, u32 h);

void tile_hw_param_calc(struct tile_hw_param *p);
void isp_tile_top_calc(struct tile_hw_param *p);
void isp_tile_drc_calc(struct tile_hw_param *p);
void isp_tile_drc_update(struct tile_hw_param *p, u32 sw_m1, u32 sh_m1);
void isp_tile_cnr_calc(struct tile_hw_param *p);
void isp_tile_cnr_update(struct tile_hw_param *p, u32 scale);
void isp_tile_ldci_calc(struct tile_hw_param *p);
void isp_tile_ldci_update(struct tile_hw_param *p, u32 blk_ht, u32 blk_vt,
			  u32 histsample, u32 pixel_align,
			  u32 roi_x, u32 roi_y, u32 roi_w, u32 roi_h);
void isp_tile_dpcm_calc(struct tile_hw_param *p);
/* FE(csibdg) dpcm DMA 几何纯函数：只依赖 img_w + guard_w，tile_init 与
 * _isp_pre_fe_dma_setup 共用，单一真源。出参可为 NULL。*/
void vi_tile_dpcm_fe_geom(u32 img_w, u32 guard_w,
			  u32 *stride, u32 *seglen, u32 *fake);
void isp_tile_vi_sel_le_calc(struct tile_hw_param *p);	/* non-dpcm vi_sel_le_b RDMA, Excel rows 97-111 */
void isp_tile_lscr_calc(struct tile_hw_param *p);
void isp_tile_clsc_calc(struct tile_hw_param *p);
void isp_tile_ae_calc(struct tile_hw_param *p, u32 nm_ox, u32 nm_oy,
		      u32 nm_numx_m1, u32 nm_numy_m1);

#define AF_BLOCK_NUM_REG_MAX	31
#define AF_TILE_BLOCK_NUM_X_MAX	34
#define AF_TILE_BLOCK_NUM_Y_MAX	15
#define AF_BLOCK_SIZE_MAX	511
#define AF_BLOCK_BYTES		32

bool isp_af_cfg_valid(u32 img_width, u32 img_height,
		      u32 offset_x, u32 offset_y,
		      u32 block_num_x, u32 block_num_y,
		      bool tile_mode);
void isp_tile_af_calc(struct tile_hw_param *p, u32 offset_x, u32 offset_y,
		      u32 block_num_x, u32 block_num_y);
void isp_tile_matf_calc(struct tile_hw_param *p);

#endif /* __VI_TILE_OPS_H__ */
