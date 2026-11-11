#include "vi_reg.h"
#include "vi_yuv_ip_ctrl.h"
#include "comm_math.h"
#include "vi_drv.h"
#include "vi_subsys_ctrl.h"
#include "inc/vi_params.h"

#define DEFAULT_K	2
#define CPLX_SHIFT	3
#define PEN_POS_SHIFT	4

/*TODO maybe need change by Product*/
#define TARGET_CR	80//, 55, 68, 80, 93, 100

struct vi_fbc_cfg fbc_cfg = {
	.cu_size	= 8,
	.target_cr	= TARGET_CR,
	.is_lossless	= 0,
	.y_bs_size	= 0,
	.c_bs_size	= 0,
	.y_buf_size	= 0,
	.c_buf_size	= 0,
};

/***************************************************************************
 * CA global setting
 ***************************************************************************/
u8 ca_y_lut[] = {
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
};

u8 cp_y_lut[] = {
0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175,
176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

u8 cp_u_lut[] = {
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51,
};

u8 cp_v_lut[] = {
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153, 153,
};

/*******************************************************************************
 *	YUV IPs config
 ******************************************************************************/

/**
 * ispblk_yuvdither_config - setup yuv dither.
 *
 * @param ctx: global settings
 * @param sel: y(0)/uv(1)
 * @param en: dither enable
 * @param mod_en: 0: mod 32, 1: mod 29
 * @param histidx_en: refer to previous dither number enable
 * @param fmnum_en: refer to frame index enable
 */
int ispblk_yuvdither_config(struct isp_ctx *ctx, u8 sel, bool en,
			    bool mod_en, bool histidx_en, bool fmnum_en)
{
	uintptr_t dither = ctx->phys_regs[ISP_BLK_ID_YUV_DITHER];

	if (sel == 0) {
		union reg_isp_yuv_dither_y_dither reg;

		reg.raw = 0;
		reg.bits.y_dither_enable = en;
		reg.bits.y_dither_mod_enable = mod_en;
		reg.bits.y_dither_histidx_enable = histidx_en;
		reg.bits.y_dither_fmnum_enable = fmnum_en;
		reg.bits.y_dither_shdw_sel = 1;
		reg.bits.y_dither_widthm1 = ctx->cfg_info.img.w - 1;
		reg.bits.y_dither_heightm1 = ctx->cfg_info.img.h - 1;

		ISP_WR_REG(dither, reg_isp_yuv_dither_t, y_dither, reg.raw);
	} else if (sel == 1) {
		union reg_isp_yuv_dither_uv_dither reg;

		reg.raw = 0;
		reg.bits.uv_dither_enable = en;
		reg.bits.uv_dither_mod_enable = mod_en;
		reg.bits.uv_dither_histidx_enable = histidx_en;
		reg.bits.uv_dither_fmnum_enable = fmnum_en;
		reg.bits.uv_dither_widthm1 = (ctx->cfg_info.img.w >> 1) - 1;
		reg.bits.uv_dither_heightm1 = (ctx->cfg_info.img.h >> 1) - 1;

		ISP_WR_REG(dither, reg_isp_yuv_dither_t, uv_dither, reg.raw);
	}

	return 0;
}

int ispblk_ee_front_back_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t ee_front = ctx->phys_regs[ISP_BLK_ID_PRE_EE_FRONT];
	uintptr_t ee_back = ctx->phys_regs[ISP_BLK_ID_PRE_EE_BACK];

	ISP_WR_BITS(ee_front, reg_ee_add_t, ee_add_reg0, hw_auto_cg_en, 1);
	ISP_WR_BITS(ee_front, reg_ee_add_t, ee_add_reg0, ee_enable, en);

	ISP_WR_BITS(ee_back, reg_ee_add_t, ee_add_reg0, hw_auto_cg_en, 1);
	ISP_WR_BITS(ee_back, reg_ee_add_back_t, ee_add_b_reg0, ee_enable, en);

	return 0;
}

void ispblk_dci_map_config(struct isp_ctx *ctx, u8 sel, const u16 *data)
{
	uintptr_t ldci_map = ctx->phys_regs[ISP_BLK_ID_LDCI_MAP_CORE];
	union reg_ldci_map_lut_ldci_map_ctl ldci_map_ctl;
	union reg_ldci_map_lut_ldci_rw_ctl ldci_rw_ctl;
	int i = 0;

	//step 1 config map enable
	ldci_map_ctl.raw = 0;
	ldci_map_ctl.bits.shdw_sel = 1;
	ldci_map_ctl.bits.map_en = 1;
	ldci_map_ctl.bits.map_prog_hdk_dis = 0;
	ldci_map_ctl.bits.ck_enable = 1;
	ISP_WR_REG(ldci_map, reg_ldci_map_lut_t, ldci_map_ctl, ldci_map_ctl.raw);

	//step 2 program enable
	ISP_WR_BITS(ldci_map, reg_ldci_map_lut_t, ldci_map_ctl, lut_prog_en, 1);

	//step 3 config lut sel
	ldci_rw_ctl.raw = ISP_RD_REG(ldci_map, reg_ldci_map_lut_t, ldci_rw_ctl);
	ldci_rw_ctl.bits.lut_wsel = sel;
	ldci_rw_ctl.bits.lut_rsel = sel;
	ISP_WR_REG(ldci_map, reg_ldci_map_lut_t, ldci_rw_ctl, ldci_rw_ctl.raw);

	//step 4 start w1t
	ISP_WR_BITS(ldci_map, reg_ldci_map_lut_t, ldci_rw_ctl, lut_st_w1t, 1);

	//step 5 start w1t
	for (i = 0; i < 256; i++) {
		ISP_WR_BITS(ldci_map, reg_ldci_map_lut_t, ldci_rw_ctl, lut_wdata, data[i]);
		ISP_WR_BITS(ldci_map, reg_ldci_map_lut_t, ldci_rw_ctl, lut_w1t, 1);
	}

	ISP_WR_BITS(ldci_map, reg_ldci_map_lut_t, ldci_map_ctl, lut_prog_en, 0);
}

void ispblk_ldci_enable(struct isp_ctx *ctx, bool ldci_en, bool dci_en)
{
	uintptr_t ldci = ctx->phys_regs[ISP_BLK_ID_LDCI];
	uintptr_t isptop = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	union reg_ldci_ldci_ctl ldci_ctl;

	ldci_ctl.raw = ISP_RD_REG(ldci, reg_ldci_t, ldci_ctl);
	ldci_ctl.bits.ldci_enable = ldci_en;
	ldci_ctl.bits.dci_enable = dci_en;
	ISP_WR_REG(ldci, reg_ldci_t, ldci_ctl, ldci_ctl.raw);
	ISP_WR_BITS(ldci, reg_ldci_t, ldci_hw_ctl, ldci_force_ck_en, 1);
	ISP_WR_BITS(isptop, reg_isp_top_t, ip_enable2, yuv_ldci_enable, ldci_en || dci_en);
}

void ispblk_ldci_update(struct isp_ctx *ctx)
{
	uintptr_t ldci = ctx->phys_regs[ISP_BLK_ID_LDCI];
	enum sop_isp_raw pipe = ctx->cfg_info.slot.pipe;

	/* tile mode: per-tile LDCI shadow */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_ldci_tile_cfg *c = &tp->tile[idx].ldci;
		union reg_ldci_ldci_luma_prot_lut4 lut4;

		ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_width, c->crop_w.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_height, c->crop_h.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_enable, c->crop_en.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_blk_num, c->blk_num.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_tile_mode_padding,         c->tile_pad.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_tile_mode_downward_restrict, c->down_restrict.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_roi_ctl,                   c->roi_ctl.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_roi_axis_0,                c->roi_axis_0.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_roi_axis_1,                c->roi_axis_1.raw);

		/* RMW: blk_num_v_blkmean + blk_num_v_fullimage in luma_prot_lut4
		 * (shared with LUT data). Excel R63 (v_blkmean) + R64 (v_fullimage). */
		lut4.raw = ISP_RD_REG(ldci, reg_ldci_t, ldci_luma_prot_lut4);
		lut4.bits.ldci_blk_num_v_blkmean   = c->blk_num_v_blkmean;
		lut4.bits.ldci_blk_num_v_fullimage = ctx->pipe[pipe].cfg.ldci.blk_num_v_fullimage;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut4, lut4.raw);

		ISP_WR_BITS(ldci, reg_ldci_t, ldci_hw_ctl, dci_1st_pix_step, c->first_pix_step);

		//same with idx 0
		ISP_WR_BITS(ldci, reg_ldci_t, ldci_blk_num, ldci_blk_num_h_fullimage, ctx->pipe[pipe].cfg.ldci.blk_num_h_fullimage);
		ISP_WR_BITS(ldci, reg_ldci_t, ldci_blk_size, ldci_blk_width, tp->global.ldci_blk_w);
		ISP_WR_BITS(ldci, reg_ldci_t, ldci_blk_size, ldci_blk_height, tp->global.ldci_blk_h);

		ISP_WR_BITS(ldci, reg_ldci_t, ldci_reciprocal_0, ldci_reciprocal_h, tp->global.ldci_recip_h);
		ISP_WR_BITS(ldci, reg_ldci_t, ldci_reciprocal_0, ldci_reciprocal_v, tp->global.ldci_recip_v);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_reciprocal_1, tp->global.ldci_recip);

		vi_pr(VI_DBG, "  T%d: LDCI bh=%d bv=%d nh=%d nv=%d bw=%d bh=%d sa=%d ugb=%d dgb=%d re=%d ro=%d lo=%d\n",
		      idx,
		      ctx->pipe[pipe].cfg.ldci.blk_num_h_fullimage,
		      ctx->pipe[pipe].cfg.ldci.blk_num_v_fullimage,
		      c->blk_num.bits.ldci_blk_num_h, c->blk_num.bits.ldci_blk_num_v,
		      tp->global.ldci_blk_w, tp->global.ldci_blk_h,
		      c->down_restrict.bits.ldci_starting_axis_y,
		      tp->tile[idx].top.yuv_gb.bits.ldci_up_guard_band,
		      tp->tile[idx].top.yuv_gb.bits.ldci_down_guard_band,
		      c->roi_ctl.bits.dci_roi_enable,
		      c->rdma.offset, c->lmap_wdma.offset);
	} else {
		/* 非 tile：从 per-frame 输入 cfg.ldci + img.w/h 按 Excel LDCI sheet D 列
		 * (全图处理) 填全。tile 专属寄存器填退化值 (crop_enable=0, padding=0,
		 * starting_axis_y=0, 1st_pix_step=0)。tun_cfg 不写几何，update_setting
		 * 是非 tile 几何唯一写入者。 */
		struct isp_ldci_frame_cfg *f = &ctx->pipe[pipe].cfg.ldci;
		u32 img_w = ctx->cfg_info.img.w, img_h = ctx->cfg_info.img.h;
		u32 blk_num_h = f->blk_num_h_fullimage;
		u32 blk_num_v = f->blk_num_v_fullimage;
		/* D34/D35: blk_size = FLOOR(FLOOR(img/blk_num,1)/2,1)*2 (向下对齐偶数) */
		u32 blk_w = blk_num_h ? (img_w / blk_num_h) / 2 * 2 : 0;
		u32 blk_h = blk_num_v ? (img_h / blk_num_v) / 2 * 2 : 0;
		union reg_ldci_ldci_crop_width crop_w;
		union reg_ldci_ldci_crop_height crop_h;
		union reg_ldci_ldci_crop_enable crop_en;
		union reg_ldci_ldci_blk_num blk_num;
		union reg_ldci_ldci_tile_mode_padding tile_pad;
		union reg_ldci_ldci_tile_mode_downward_restrict down_restrict;
		union reg_ldci_ldci_roi_ctl roi_ctl;
		union reg_ldci_ldci_roi_axis_0 roi_axis_0;
		union reg_ldci_ldci_roi_axis_1 roi_axis_1;
		union reg_ldci_ldci_luma_prot_lut4 lut4;
		union reg_ldci_ldci_hw_ctl hw_ctl;
		union reg_ldci_ldci_blk_size blk_size;
		union reg_ldci_ldci_reciprocal_0 recip_0;
		union reg_ldci_ldci_reciprocal_1 recip_1;

		/* crop: 非 tile 不裁剪, 但 crop 范围填全图 (D39-D43) */
		crop_w.raw = 0;
		crop_w.bits.ldci_crop_w_str = 0;
		crop_w.bits.ldci_crop_w_end = img_w - 1;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_width, crop_w.raw);

		crop_h.raw = 0;
		crop_h.bits.ldci_crop_h_str = 0;
		crop_h.bits.ldci_crop_h_end = img_h - 1;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_height, crop_h.raw);

		crop_en.raw = 0;
		crop_en.bits.ldci_crop_enable = 0;	/* D39=0 */
		ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_enable, crop_en.raw);

		/* blk_num: h/v/h_blkmean/h_fullimage = blk_num_*_fullimage (D46-D48, D62-D64) */
		blk_num.raw = 0;
		blk_num.bits.ldci_blk_num_h = blk_num_h;
		blk_num.bits.ldci_blk_num_v = blk_num_v;
		blk_num.bits.ldci_blk_num_h_blkmean = blk_num_h;
		blk_num.bits.ldci_blk_num_h_fullimage = blk_num_h;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_blk_num, blk_num.raw);

		/* tile_mode_padding: 全 0 (D44/D45/D58/D59) */
		tile_pad.raw = 0;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_tile_mode_padding, tile_pad.raw);

		/* downward_restrict: starting_axis_y=0, up_no_padding_blk=0 (D60/D61) */
		down_restrict.raw = 0;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_tile_mode_downward_restrict, down_restrict.raw);

		/* roi_ctl: histsample=histsample_step, roi_enable=1, en_one_tile_off=0 (D49) */
		roi_ctl.raw = 0;
		roi_ctl.bits.dci_histsample_step = f->histsample_step;
		roi_ctl.bits.dci_roi_enable = 1;
		roi_ctl.bits.dci_roi_en_one_tile_off = 0;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_roi_ctl, roi_ctl.raw);

		/* roi_axis_0: start_x/y = roi_x/y (D50/D51) */
		roi_axis_0.raw = 0;
		roi_axis_0.bits.dci_roi_start_x = f->roi_x;
		roi_axis_0.bits.dci_roi_start_y = f->roi_y;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_roi_axis_0, roi_axis_0.raw);

		/* roi_axis_1: width/height = roi_w/roi_h (D52/D53, 全图=roi 原值) */
		roi_axis_1.raw = 0;
		roi_axis_1.bits.dci_roi_width = f->roi_w;
		roi_axis_1.bits.dci_roi_height = f->roi_h;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_roi_axis_1, roi_axis_1.raw);

		/* RMW luma_prot_lut4: v_blkmean + v_fullimage = blk_num_v_fullimage (D63/D64) */
		lut4.raw = ISP_RD_REG(ldci, reg_ldci_t, ldci_luma_prot_lut4);
		lut4.bits.ldci_blk_num_v_blkmean = blk_num_v;
		lut4.bits.ldci_blk_num_v_fullimage = blk_num_v;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut4, lut4.raw);

		/* hw_ctl: dci_1st_pix_step=0 (D54), 保留 force_ck_en/shdw_sel */
		hw_ctl.raw = ISP_RD_REG(ldci, reg_ldci_t, ldci_hw_ctl);
		hw_ctl.bits.dci_1st_pix_step = 0;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_hw_ctl, hw_ctl.raw);

		/* blk_size: width/height (D34/D35) */
		blk_size.raw = 0;
		blk_size.bits.ldci_blk_width = blk_w;
		blk_size.bits.ldci_blk_height = blk_h;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_blk_size, blk_size.raw);

		/* reciprocal_0: v=65536/blk_h (D36), h=65536/blk_w (D37) */
		recip_0.raw = 0;
		recip_0.bits.ldci_reciprocal_v = blk_h ? (65536u / blk_h) : 0;
		recip_0.bits.ldci_reciprocal_h = blk_w ? (65536u / blk_w) : 0;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_reciprocal_0, recip_0.raw);

		/* reciprocal_1: 2^27/(blk_w*blk_h) (D38) */
		recip_1.raw = 0;
		recip_1.bits.ldci_reciprocal = (blk_w && blk_h) ? ((1u << 27) / (blk_w * blk_h)) : 0;
		ISP_WR_REG(ldci, reg_ldci_t, ldci_reciprocal_1, recip_1.raw);

		vi_pr(VI_DBG, "  NT: LDCI in blk_num_h=%d blk_num_v=%d blk_w=%d blk_h=%d roi=(%d,%d,%d,%d) hist=%d\n",
		      blk_num_h, blk_num_v, blk_w, blk_h,
		      f->roi_x, f->roi_y, f->roi_w, f->roi_h,
		      f->histsample_step);
	}
}

void ispblk_ldci_config(struct isp_ctx *ctx, bool ldci_en, bool dci_en)
{
	ispblk_ldci_enable(ctx, ldci_en, dci_en);
	if (!ldci_en && !dci_en)
		return;
	ispblk_ldci_update(ctx);
}

int ispblk_ee_back_config(struct isp_ctx *ctx, bool en)
{
	// uintptr_t ee = ctx->phys_regs[ISP_BLK_ID_PRE_EE_BACK];

	return 0;
}

int ispblk_post_ee_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t post_ee = ctx->phys_regs[ISP_BLK_ID_POST_EE];

	ISP_WR_BITS(post_ee, reg_isp_ee_t, reg_00, hw_auto_cg_en, 1);
	ISP_WR_BITS(post_ee, reg_isp_ee_t, reg_00, ee_enable, en);

	return 0;
}

void ispblk_matf_config(struct isp_ctx *ctx, bool en, u8 test_case)
{
 	uintptr_t matf = ctx->phys_regs[ISP_BLK_ID_TNR];
	uintptr_t isptop = ctx->phys_regs[ISP_BLK_ID_ISPTOP];

	ISP_WR_BITS(matf, reg_matf_t, reg_1, tnr_enable, en ? 0x1 : 0);
 	ISP_WR_BITS(matf, reg_matf_t, reg_0, dma_enable, en ? 0x3F : 0x0);

	ISP_WR_BITS(isptop, reg_isp_top_t, ip_enable2, yuv_3dnr_enable, en);
}

/* MATF tile 寄存器 update (参考 ispblk_drc_update: tile/非 tile 兼顾)
 * tile mode: 写 per-tile sw_tile_height + 全局 tile_num/guard/tile_cfg_sw (Excel sheet22 行26-32)
 * 非 tile:   退化值 (tile_num=0, tile_cfg_sw=0) 确保不进入 tile mode
 * 由 cv190x_post_update_setting 在 middle IP 列表调用 (has_tile return 之前, tile/非 tile 都执行)
 */
void ispblk_matf_update(struct isp_ctx *ctx)
{
	uintptr_t matf = ctx->phys_regs[ISP_BLK_ID_TNR];
	uintptr_t wdma = ctx->phys_regs[ISP_BLK_ID_WDMA_CORE1];
	uintptr_t rdma = ctx->phys_regs[ISP_BLK_ID_RDMA_CORE1];
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_matf_1 reg_1;

	reg_1.raw = ISP_RD_REG(matf, reg_matf_t, reg_1);
	if (!reg_1.bits.tnr_enable)
		return;

	ISP_WR_BITS(matf, reg_matf_t, reg_0, dma_crop_enable, 0);
	ISP_WR_BITS(matf, reg_matf_t, reg_45, drop_mode_write, 1);

	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;

		/* 全局寄存器: 首 tile 配一次 */
		if (idx == 0) {
			u64 base_y = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_Y][BUF_IDX0];
			u64 y_size = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y);
			u64 base_uv = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_C][BUF_IDX0];
			u64 uv_size = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C);

			ISP_WR_BITS(matf, reg_matf_t, reg_0, tile_num, tp->tile_num);
			ISP_WR_BITS(matf, reg_matf_t, reg_45, guard_width, tp->img_w_guard_band);
			ISP_WR_BITS(matf, reg_matf_t, reg_45, guard_height, tp->img_h_guard_band);

			ISP_WR_REG(wdma, reg_wdma_core_t, ring_bdr_lmt_en, (1 << ISP_DMA_ID_TNR_ST_Y) | (1 << ISP_DMA_ID_TNR_ST_C));
			ISP_WR_REG(wdma, reg_wdma_core_t, ring_addr_low11, base_y);
			ISP_WR_REG(wdma, reg_wdma_core_t, ring_addr_up11, base_y + y_size);
			ISP_WR_REG(wdma, reg_wdma_core_t, ring_addr_low12, base_uv);
			ISP_WR_REG(wdma, reg_wdma_core_t, ring_addr_up12, base_uv + uv_size);

			ISP_WR_REG(rdma, reg_rdma_core_t, ring_bdr_lmt_en, (1 << ISP_DMA_ID_TNR_LD_Y) | (1 << ISP_DMA_ID_TNR_LD_C));
			ISP_WR_REG(rdma, reg_rdma_core_t, ring_addr_low5, base_y);
			ISP_WR_REG(rdma, reg_rdma_core_t, ring_addr_up5, base_y + y_size);
			ISP_WR_REG(rdma, reg_rdma_core_t, ring_addr_low6, base_uv);
			ISP_WR_REG(rdma, reg_rdma_core_t, ring_addr_up6, base_uv + uv_size);

			vi_pr(VI_INFO, "wdma low11~up11[0x%llx, 0x%llx], low12~up12[0x%llx, 0x%llx]\n",
			      base_y, base_y + y_size,
			      base_uv, base_uv + uv_size);
			vi_pr(VI_INFO, "rdma low5~up5[0x%llx, 0x%llx], low6~up6[0x%llx, 0x%llx]\n",
			      base_y, base_y + y_size,
			      base_uv, base_uv + uv_size);
		}

		vi_pr(VI_DBG, "  T%d: MATF in tile_num=%d gw=%d gh=%d sw_tile_h=%d st_y=%d ld_y=%d st_c=%d ld_c=%d\n",
		      idx, tp->tile_num, tp->img_w_guard_band, tp->img_h_guard_band,
		      tp->th[idx],
		      tp->tile[idx].matf.st_y.offset, tp->tile[idx].matf.ld_y.offset,
		      tp->tile[idx].matf.st_c.offset, tp->tile[idx].matf.ld_c.offset);
	} else {
		ISP_WR_REG(wdma, reg_wdma_core_t, ring_bdr_lmt_en, 0);
		ISP_WR_REG(rdma, reg_rdma_core_t, ring_bdr_lmt_en, 0);
		ISP_WR_BITS(matf, reg_matf_t, reg_0, tile_num, 0);
		ISP_WR_BITS(matf, reg_matf_t, reg_45, guard_width, 0);
		ISP_WR_BITS(matf, reg_matf_t, reg_45, guard_height, 0);
		ISP_WR_BITS(matf, reg_matf_t, reg_46, sw_tile_height, 0);

		vi_pr(VI_DBG, "  NT: MATF in ring_en=0 tile_num=0 (degenerate)\n");
	}
}

/* yuvcrop 统一入口 (合并自 ispblk_yuvcrop_output_config):
 * is_offline_scaler==false → 禁用 crop (DMA off); ==true → enable DMA + 配 crop
 * tile: per-tile crop_1/crop_2; 非 tile: 全图 crop (postout_crop / scene_mode)
 * 由 cv190x_post_update_setting 调用 */
void ispblk_yuvcrop_update(struct isp_ctx *ctx, struct tile_hw_param *p)
{
	int pipe = ctx->cfg_info.slot.pipe;
	bool is_online = !ctx->pipe[pipe].cfg.is_offline_scaler;

	if (is_online) { //for online scaler, disable yuv crop
		ispblk_crop_enable(ctx, ISP_BLK_ID_YUV_CROP_Y, false);
		ispblk_crop_enable(ctx, ISP_BLK_ID_YUV_CROP_C, false);
		return;
	}

	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		u8 idx = ctx->pipe[pipe].tile_idx;
		struct isp_top_tile_cfg *t = &p->tile[idx].top;
		uintptr_t cropb_y = ctx->phys_regs[ISP_BLK_ID_YUV_CROP_Y];
		uintptr_t cropb_c = ctx->phys_regs[ISP_BLK_ID_YUV_CROP_C];

		ISP_WR_BITS(cropb_y, reg_crop_t, crop_0, crop_enable, true);
		ISP_WR_BITS(cropb_c, reg_crop_t, crop_0, crop_enable, true);
		ISP_WR_REG(cropb_y, reg_crop_t, crop_1, t->yuvcrop_y.raw);
		ISP_WR_REG(cropb_y, reg_crop_t, crop_2, t->yuvcrop_y_x.raw);
		ISP_WR_REG(cropb_c, reg_crop_t, crop_1, t->yuvcrop_c.raw);
		ISP_WR_REG(cropb_c, reg_crop_t, crop_2, t->yuvcrop_c_x.raw);

		vi_pr(VI_DBG, "  T%d: YUVCROP il=%d gw=%d tw=%d th=%d Y=%d/%d/%d/%d C=%d/%d/%d/%d\n",
		      idx, p->is_left[idx], p->img_w_guard_band,
		      p->tw[idx], p->th[idx],
		      t->yuvcrop_y.bits.crop_start_y, t->yuvcrop_y.bits.crop_end_y,
		      t->yuvcrop_y_x.bits.crop_start_x, t->yuvcrop_y_x.bits.crop_end_x,
		      t->yuvcrop_c.bits.crop_start_y, t->yuvcrop_c.bits.crop_end_y,
		      t->yuvcrop_c_x.bits.crop_start_x, t->yuvcrop_c_x.bits.crop_end_x);
	} else {
		struct vi_rect crop;

		if (ctx->pipe[pipe].cfg.is_postout_crop) {
			crop = ctx->pipe[pipe].cfg.postout_crop;

			ispblk_crop_config(ctx, ISP_BLK_ID_YUV_CROP_Y, crop);
			crop.x >>= 1;
			crop.y >>= 1;
			crop.w >>= 1;
			crop.h >>= 1;
			ispblk_crop_config(ctx, ISP_BLK_ID_YUV_CROP_C, crop);
		} else {
			if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_BYPASS) {
				crop.x = 0;
				crop.y = 0;
				crop.w = ctx->cfg_info.img.w;
				crop.h = ctx->cfg_info.img.h;
				ispblk_crop_config(ctx, ISP_BLK_ID_YUV_CROP_Y, crop);
				crop.x >>= 1;
				crop.y >>= 1;
				crop.w >>= 1;
				crop.h >>= 1;
				ispblk_crop_config(ctx, ISP_BLK_ID_YUV_CROP_C, crop);
			}
			ispblk_crop_enable(ctx, ISP_BLK_ID_YUV_CROP_Y, false);
			ispblk_crop_enable(ctx, ISP_BLK_ID_YUV_CROP_C, false);
		}
	}
}

void ispblk_cnr_enable(struct isp_ctx *ctx, bool en)
{
	uintptr_t cnr = ctx->phys_regs[ISP_BLK_ID_CNR];
	union reg_cnr_cnr_ctrl_hw_only cnr_ctrl_hw;
	union reg_cnr_cnr_ctrl_sw_hw cnr_ctrl_sw_hw;

	cnr_ctrl_hw.raw = ISP_RD_REG(cnr, reg_cnr_t, cnr_ctrl_hw_only);
	cnr_ctrl_hw.bits.cnr_enable = en;
	cnr_ctrl_hw.bits.hw_auto_cg_en = 1;
	ISP_WR_REG(cnr, reg_cnr_t, cnr_ctrl_hw_only, cnr_ctrl_hw.raw);

	cnr_ctrl_sw_hw.raw = ISP_RD_REG(cnr, reg_cnr_t, cnr_ctrl_sw_hw);
	cnr_ctrl_sw_hw.bits.cnr_cmf_en = en;
	cnr_ctrl_sw_hw.bits.cnr_lca_enable = en;
	cnr_ctrl_sw_hw.bits.cnr_ife2_filter_en = en;
	cnr_ctrl_sw_hw.bits.cnr_chra_en = en;
	cnr_ctrl_sw_hw.bits.cnr_chra_sat_outbld_en = 0;
	ISP_WR_REG(cnr, reg_cnr_t, cnr_ctrl_sw_hw, cnr_ctrl_sw_hw.raw);
}

void ispblk_cnr_dyn_scale_rate(struct isp_ctx *ctx)
{
	uintptr_t cnr = ctx->phys_regs[ISP_BLK_ID_CNR];
	enum sop_isp_raw pipe = ctx->cfg_info.slot.pipe;

	/* tile mode: 写 per-tile CNR 缩放参数 */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_cnr_tile_cfg *c = &tp->tile[idx].cnr;

		/* Excel CNR 8tile K16-K41, 按 Excel 行序写 per-tile shadow */
		ISP_WR_BITS(cnr, reg_cnr_t, cnr_ctrl_hw_only, tile_mode, tp->tile_num - 1);	/* K16 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_src_img_size_h,   c->lca_src_img_h.raw);	/* K17 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_src_img_size_v,   c->lca_src_img_v.raw);	/* K18 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_sub_img_size_h,   c->lca_sub_img_h.raw);	/* K19 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_sub_img_size_v,   c->lca_sub_img_v.raw);	/* K20 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_h_sfact_init_ofs, c->lca_h_sfact_init_ofs.raw);	/* K21 (固定 -32768) */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_v_sfact_init_ofs, c->lca_v_sfact_init_ofs.raw);	/* K22 (固定 -32768) */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_h_sfact,          c->lca_h_sfact.raw);	/* K23 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_v_sfact,          c->lca_v_sfact.raw);	/* K24 */
		ISP_WR_REG(cnr, reg_cnr_t, tile_mode_rdma_img_width, c->rdma_img_w.raw);	/* K25 */
		/* K26 rdma_img_height: reg_cnr_t 无此成员, 硬件经 DMA 路径覆盖 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_en,      c->scl_down_crop_en.raw);	/* K27 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_start_x, c->scl_down_crop_sx.raw);	/* K28 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_end_x,   c->scl_down_crop_ex.raw);	/* K29 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_start_y, c->scl_down_crop_sy.raw);	/* K30 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_end_y,   c->scl_down_crop_ey.raw);	/* K31 */
		ISP_WR_REG(cnr, reg_cnr_t, subimg_w_under_notile_mode,   c->subimg_w.raw);	/* K32 */
		/* K33/K34 rdma/wdma base addr: post_dma_update 经 ispblk_dma_config_tile 写 */
		ISP_WR_REG(cnr, reg_cnr_t, tile_mode_ife2_out_crop_en,  c->ife2_out_crop_en.raw);	/* K35 */
		ISP_WR_REG(cnr, reg_cnr_t, scl_down_ctrl,               c->scl_down_ctrl.raw);	/* K38-K39 */
		ISP_WR_REG(cnr, reg_cnr_t, mmp_scl_in_size,              c->mmp_scl_size.raw);	/* K40-K41 */

		vi_pr(VI_DBG, "  T%d: CNR tm=%d src=%dx%d sub=%dx%d sc=%d/%d/%d/%d wo=%d ro=%d\n",
		      idx, tp->tile_num - 1,
		      c->lca_src_img_h.bits.cnr_lca_src_img_size_h,
		      c->lca_src_img_v.bits.cnr_lca_src_img_size_v,
		      c->lca_sub_img_h.bits.cnr_lca_sub_img_size_h,
		      c->lca_sub_img_v.bits.cnr_lca_sub_img_size_v,
		      c->scl_down_crop_sx.bits.cnr_scl_down_in_crop_start_x,
		      c->scl_down_crop_ex.bits.cnr_scl_down_in_crop_end_x,
		      c->scl_down_crop_sy.bits.cnr_scl_down_in_crop_start_y,
		      c->scl_down_crop_ey.bits.cnr_scl_down_in_crop_end_y,
		      c->wdma.offset, c->rdma.offset);
	} else {
		union reg_cnr_scl_down_ctrl scl_down_ctrl;
		u32 cnr_pre_scale_shift = ctx->pipe[pipe].cfg.cnr_pre_scale_shift;
		u32 cnr_cur_scale_shift = ctx->pipe[pipe].cfg.cnr_cur_scale_shift;
		int lca_src_w, lca_src_h, lca_sub_w, lca_sub_h, fact;

		lca_src_w = ctx->pipe[pipe].cfg.crop.w >> 1;
		lca_src_h = ctx->pipe[pipe].cfg.crop.h;
		lca_sub_w = ISP_ALIGN(lca_src_w, 1 << cnr_pre_scale_shift) >> cnr_pre_scale_shift;
		lca_sub_h = ISP_ALIGN(lca_src_h, 1 << cnr_pre_scale_shift) >> cnr_pre_scale_shift;
		fact = 0x10000 >> cnr_pre_scale_shift;

		ISP_WR_BITS(cnr, reg_cnr_t, cnr_ctrl_hw_only, tile_mode, 0);
		/* H4 fix: RMW 而非写未初始化 .raw */
		scl_down_ctrl.raw = ISP_RD_REG(cnr, reg_cnr_t, scl_down_ctrl);
		scl_down_ctrl.bits.scl_down_ctrl_en = 1;
		scl_down_ctrl.bits.scl_down_mode = (cnr_cur_scale_shift >= 2) ? (cnr_cur_scale_shift - 2) : 0;
		ISP_WR_REG(cnr, reg_cnr_t, scl_down_ctrl, scl_down_ctrl.raw);

		ISP_WR_BITS(cnr, reg_cnr_t, mmp_scl_in_size, mmp_scl_in_imgw, ctx->pipe[pipe].cfg.crop.w >> 2);
		ISP_WR_BITS(cnr, reg_cnr_t, mmp_scl_in_size, mmp_scl_in_imgh, ctx->pipe[pipe].cfg.crop.h >> 2);

		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_h_sfact, fact);
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_v_sfact, fact);

		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_src_img_size_h, lca_src_w);
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_src_img_size_v, lca_src_h);
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_sub_img_size_h, lca_sub_w);
		ISP_WR_REG(cnr, reg_cnr_t, cnr_lca_sub_img_size_v, lca_sub_h);

		/* 非 tile: 清除 tile 专属寄存器，防止上一帧 tile 拆留泄漏 */
		ISP_WR_REG(cnr, reg_cnr_t, tile_mode_rdma_img_width, 0);		/* K25 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_en, 0);		/* K27 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_start_x, 0);	/* K28 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_end_x, 0);	/* K29 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_start_y, 0);	/* K30 */
		ISP_WR_REG(cnr, reg_cnr_t, cnr_scl_down_in_crop_end_y, 0);	/* K31 */
		ISP_WR_REG(cnr, reg_cnr_t, subimg_w_under_notile_mode, 0);	/* K32 */
		ISP_WR_REG(cnr, reg_cnr_t, tile_mode_ife2_out_crop_en, 0);	/* K35 */

		vi_pr(VI_DBG, "  NT: CNR in pre_shift=%d cur_shift=%d src=%dx%d sub=%dx%d fact=%d\n",
		      cnr_pre_scale_shift, cnr_cur_scale_shift,
		      lca_src_w, lca_src_h, lca_sub_w, lca_sub_h, fact);
	}
}

void ispblk_cnr_config(struct isp_ctx *ctx, bool en, bool pfc_en, u8 str_mode, u8 test_case)
{
	ispblk_cnr_enable(ctx, en);
	if (en)
		ispblk_cnr_dyn_scale_rate(ctx);
}

int ispblk_postee_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t ee = ctx->phys_regs[ISP_BLK_ID_PRE_EE_BACK];
	union reg_isp_ee_00  reg_0;

	reg_0.raw = ISP_RD_REG(ee, reg_isp_ee_t, reg_00);
	reg_0.bits.ee_enable = en;
	ISP_WR_REG(ee, reg_isp_ee_t, reg_00, reg_0.raw);

	return 0;
}

void ispblk_ca_config(struct isp_ctx *ctx, bool en, u8 mode)
{
	uintptr_t cacp = ctx->phys_regs[ISP_BLK_ID_CA];
	u16 i = 0;
	union reg_ca_04 wdata;

	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_enable, en);

	/*
	 * A disabled block is gated by cacp_enable and never reads the LUT
	 * memory, so skip the whole table program instead of rewriting it.
	 * Whoever enables the block again programs the table in the same
	 * update (see ispblk_cacp_tun_cfg).
	 */
	if (!en)
		return;

	// 0 CA mode, 1 Cp mode
	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_mode, mode);

	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_iso_ratio, 64);

	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_mem_sw_mode, 1);

	if (mode == 0) {
		for (i = 0; i < sizeof(ca_y_lut) / sizeof(u8); i++) {
			wdata.raw = 0;
			wdata.bits.cacp_mem_d = ca_y_lut[i];
			wdata.bits.cacp_mem_w = 1;
			ISP_WR_REG(cacp, reg_ca_t, reg_04, wdata.raw);
		}
	} else { //cp mode
		for (i = 0; i < sizeof(cp_y_lut) / sizeof(u8); i++) {
			wdata.raw = 0;
			wdata.bits.cacp_mem_d = ((cp_v_lut[i]) | (cp_u_lut[i] << 8) | (cp_y_lut[i] << 16));
			wdata.bits.cacp_mem_w = 1;
			ISP_WR_REG(cacp, reg_ca_t, reg_04, wdata.raw);
		}
	}

	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_mem_sw_mode, 0);
}

void ispblk_ca_lite_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t ca_lite = ctx->phys_regs[ISP_BLK_ID_CA_LITE];

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_00, ca_lite_enable, en);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_04, ca_lite_lut_in_0, 0x0);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_04, ca_lite_lut_in_1, 0x80);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_08, ca_lite_lut_in_2, 0x100);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_08, ca_lite_lut_in_3, 0x100);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_0c, ca_lite_lut_in_4, 0x100);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_0c, ca_lite_lut_in_5, 0x100);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_10, ca_lite_lut_out_0, 0x100);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_10, ca_lite_lut_out_1, 0x80);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_14, ca_lite_lut_out_2, 0x40);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_14, ca_lite_lut_out_3, 0x40);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_18, ca_lite_lut_out_4, 0x40);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_18, ca_lite_lut_out_5, 0x40);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_1c, ca_lite_lut_slp_0, 0x0);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_1c, ca_lite_lut_slp_1, 0x0);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_20, ca_lite_lut_slp_2, 0x0);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_20, ca_lite_lut_slp_3, 0x0);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_24, ca_lite_lut_slp_4, 0x0);
}

void ispblk_ycur_config(struct isp_ctx *ctx, bool en, u8 sel, const u16 *data)
{
	uintptr_t ycur = ctx->phys_regs[ISP_BLK_ID_YCURVE];
	u16 i;
	union reg_isp_ycurv_ycur_prog_data reg_data;

	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_prog_en, 1);

	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_wsel, sel);
	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_st_addr, ycur_st_addr, 0);
	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_st_addr, ycur_st_w, 1);
	ISP_WR_REG(ycur, reg_isp_ycurv_t, ycur_prog_max, data[64]);
	for (i = 0; i < 64; i += 2) {
		reg_data.raw = 0;
		reg_data.bits.ycur_data_e = data[i];
		reg_data.bits.ycur_data_o = data[i + 1];
		reg_data.bits.ycur_w = 1;
		ISP_WR_REG(ycur, reg_isp_ycurv_t, ycur_prog_data, reg_data.raw);
	}

	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_rsel, sel);
	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_prog_en, 0);
}

void ispblk_ycur_enable(struct isp_ctx *ctx, bool enable, u8 sel)
{
	uintptr_t ycur = ctx->phys_regs[ISP_BLK_ID_YCURVE];

	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_ctrl, ycur_enable, enable);
	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_rsel, sel);
}

void ispblk_yuvtop_out_config(struct isp_ctx *ctx, bool online2sc)
{
	uintptr_t yuvtop = ctx->phys_regs[ISP_BLK_ID_YUVTOP];

	//bypass_v = 1 -> 422P online to scaler
	ISP_WR_BITS(yuvtop, reg_yuv_top_t, yuv_ctrl_mars3, bypass_v_1, online2sc);
}

int yuvtop_init_cv190x(struct isp_ctx *ctx)
{
	ispblk_yuvtop_config(ctx);

	ispblk_yuvdither_config(ctx, 0, true, true, true, true);
	ispblk_yuvdither_config(ctx, 1, true, true, true, true);

	ispblk_dci_map_config(ctx, 1, dci_map_lut_50);

	ispblk_ldci_config(ctx, true, false);

	ispblk_ee_front_back_config(ctx, false);

	ispblk_post_ee_config(ctx, false);

	ispblk_matf_config(ctx, ctx->is_3dnr_on, 0);

	ispblk_ycur_config(ctx, false, 0, ycur_data);
	ispblk_ycur_enable(ctx, false, 0);

	ispblk_ca_config(ctx, false, 1);
	ispblk_ca_lite_config(ctx, false);

	ispblk_cnr_config(ctx, true, 0, 0, 0);

	ispblk_crop_enable(ctx, ISP_BLK_ID_YUV_CROP_Y, false);
	ispblk_crop_enable(ctx, ISP_BLK_ID_YUV_CROP_C, false);

	return 0;
}

/*******************************************************************************
 *	YUVtop config (moved from vi_subsys_ctrl.c)
 ******************************************************************************/
void ispblk_yuvtop_config(struct isp_ctx *ctx)
{
	uintptr_t yuvtop = ctx->phys_regs[ISP_BLK_ID_YUVTOP];
	union reg_yuv_top_yuv_top_imgw_m1 imgw_m1;
	int pipe = ctx->cfg_info.slot.pipe;
	u32 width = ctx->cfg_info.img.w;
	u32 height = ctx->cfg_info.img.h;

	/* tile mode: 写 per-tile yuv_top 值 */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_top_tile_cfg *t = &tp->tile[idx].top;

		ISP_WR_REG(yuvtop, reg_yuv_top_t, yuv_top_imgw_m1,    t->yuv_size.raw);
		ISP_WR_REG(yuvtop, reg_yuv_top_t, yuv_tile_mode_ctrl, t->yuv_mode.raw);
		ISP_WR_REG(yuvtop, reg_yuv_top_t, guard_band_ctrl,    t->yuv_gb.raw);
		/* [yuv_top] yuv_crop_ctrl = (tw-1, th-1), same as yuv_top_imgw_m1 (Excel/ini);
		 * img_width_full = full image width (MATF8 R28=1920); ldci left/right guard (R52-53).
		 * Constructed from global tw/th directly (no per-tile struct field). */
		ISP_WR_BITS(yuvtop, reg_yuv_top_t, yuv_ctrl, img_width_full, width);
		/* [yuv_top] ldci_tile_mode_ctrl_2: only guard_band fields are tile-computed
		 * (Excel TOP R52-53). padding_blk 属 LDCI block (LDCI8 R58-59), 不在此写,
		 * 用 ISP_WR_BITS 避免整写清零 yuv_top 副本的 padding_blk 位. */
		ISP_WR_BITS(yuvtop, reg_yuv_top_t, ldci_tile_mode_ctrl_2, ldci_left_guard_band,
			    t->yuv_ldci_lr.bits.ldci_left_guard_band);
		ISP_WR_BITS(yuvtop, reg_yuv_top_t, ldci_tile_mode_ctrl_2, ldci_right_guard_band,
			    t->yuv_ldci_lr.bits.ldci_right_guard_band);
		{
			union reg_yuv_top_yuv_crop_ctrl yc;

			yc.raw = 0;
			yc.bits.yuv_top_imgw_crop_m1 = tp->tw[idx] - 1;
			yc.bits.yuv_top_imgh_crop_m1 = tp->th[idx] - 1;
			ISP_WR_REG(yuvtop, reg_yuv_top_t, yuv_crop_ctrl, yc.raw);
		}
		/* guard_band_ctrl: guard_width + ldci_up/down_guard_band 全由 calc 填好
		 * (Excel TOP R4 guard=gw, R54-55 up/down per-tile), t->yuv_gb.raw 整写. */
		/* crop is configured separately by ispblk_crop_config */

		vi_pr(VI_DBG, "  T%d: YUVTOP tn=%d tw=%d th=%d il=%d gw=%d lr=%d/%d ugb=%d dgb=%d\n",
		      idx, tp->tile_num, tp->tw[idx], tp->th[idx],
		      tp->is_left[idx], tp->img_w_guard_band,
		      t->yuv_ldci_lr.bits.ldci_left_guard_band,
		      t->yuv_ldci_lr.bits.ldci_right_guard_band,
		      t->yuv_gb.bits.ldci_up_guard_band,
		      t->yuv_gb.bits.ldci_down_guard_band);
	} else {
		imgw_m1.raw = 0;
		imgw_m1.bits.yuv_top_imgw_m1 = width - 1;
		imgw_m1.bits.yuv_top_imgh_m1 = height - 1;
		ISP_WR_REG(yuvtop, reg_yuv_top_t, yuv_top_imgw_m1, imgw_m1.raw);

		ISP_WR_BITS(yuvtop, reg_yuv_top_t, yuv_ctrl_mars3, drop_mode, 1);

		//bypass_v = 1 -> 422P online to scaler
		ISP_WR_BITS(yuvtop, reg_yuv_top_t, yuv_ctrl_mars3, bypass_v_1,
					!ctx->pipe[pipe].cfg.is_offline_scaler);

		/* 非 tile: 清除 tile 专属寄存器，防止上一帧 tile 残留泄漏 */
		ISP_WR_REG(yuvtop, reg_yuv_top_t, yuv_tile_mode_ctrl, 0);
		ISP_WR_REG(yuvtop, reg_yuv_top_t, guard_band_ctrl, 0);
		ISP_WR_REG(yuvtop, reg_yuv_top_t, ldci_tile_mode_ctrl_2, 0);
		ISP_WR_REG(yuvtop, reg_yuv_top_t, yuv_crop_ctrl, 0);

		vi_pr(VI_DBG, "  NT: YUVTOP in img=%dx%d offline_scaler=%d uv_swap=%d\n",
		      width, height,
		      ctx->pipe[pipe].cfg.is_offline_scaler, ctx->pipe[pipe].cfg.is_uv_swap);
	}

	ISP_WR_BITS(yuvtop, reg_yuv_top_t, yuv_ctrl_mars3, uv_swap_en,
					ctx->pipe[pipe].cfg.is_uv_swap && ctx->pipe[pipe].cfg.is_offline_scaler);
}

void ispblk_yuvtop_cfg_update(struct isp_ctx *ctx, const u8 pipe)
{
	uintptr_t ee_front = ctx->phys_regs[ISP_BLK_ID_PRE_EE_FRONT];
	uintptr_t ee_back = ctx->phys_regs[ISP_BLK_ID_PRE_EE_BACK];
	uintptr_t post_ee = ctx->phys_regs[ISP_BLK_ID_POST_EE];
	uintptr_t cacp = ctx->phys_regs[ISP_BLK_ID_CA];
	uintptr_t ca_lite = ctx->phys_regs[ISP_BLK_ID_CA_LITE];
	uintptr_t ycur = ctx->phys_regs[ISP_BLK_ID_YCURVE];

	//close yuv_top ip
	if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP) { //bypass isp
		//PRE_EE
		ISP_WR_BITS(ee_front, reg_ee_add_t, ee_add_reg0, ee_enable, 0);
		ISP_WR_BITS(ee_back, reg_ee_add_back_t, ee_add_b_reg0, ee_enable, 0);
		//EE
		ISP_WR_BITS(post_ee, reg_isp_ee_t, reg_00, ee_enable, 0);
		//TNR
		ispblk_yuvdither_config(ctx, 0, false, false, false, false);
		ispblk_yuvdither_config(ctx, 1, false, false, false, false);
		//CNR
		ispblk_cnr_enable(ctx, false);
		//CACP
		ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_enable, 0);
		//CA_LITE
		ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_00, ca_lite_enable, 0);
		//YCUR
		ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_ctrl, ycur_enable, 0);
	} else {
		//TNR
		ispblk_yuvdither_config(ctx, 0, true, true, true, true);
		ispblk_yuvdither_config(ctx, 1, true, true, true, true);
		//CNR
		ispblk_cnr_config(ctx, true, 0, 0, 0);
	}
	//LDCI&DCI
	ispblk_ldci_enable(ctx, false, false);
}

void ispblk_yuvcrop_dma_enable(struct isp_ctx *ctx, u8 pipe, bool is_bypass)
{
	bool is_offline_scaler = ctx->pipe[pipe].cfg.is_offline_scaler;
	bool dma_enable = is_bypass || is_offline_scaler;

	ispblk_dma_enable(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_Y, dma_enable, is_bypass);
	ispblk_dma_enable(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_C, dma_enable, is_bypass);
}

void ispblk_yuvcrop_setaddr(struct isp_ctx *ctx, u64 y_addr, u64 c_addr)
{
	ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_Y, y_addr);
	ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_C, c_addr);
}

void ispblk_yuvcrop_crop_config(struct isp_ctx *ctx, struct vi_rect crop)
{
	ispblk_crop_config(ctx, ISP_BLK_ID_YUV_CROP_Y, crop);
	crop.w >>= 1;
	crop.h >>= 1;
	ispblk_crop_config(ctx, ISP_BLK_ID_YUV_CROP_C, crop);
}

void ispblk_post_cnr_dma_update(struct isp_ctx *ctx, u8 pipe)
{
	u64 cnr_y = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y][BUF_IDX0];

	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_W, cnr_y);
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_R, cnr_y);
	/* cv190x: no CNR_C_W/C_R DMA blocks */
}
