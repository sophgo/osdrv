#include "vi_reg.h"
#include "vi_fe_ip_ctrl.h"
#include "vi_drv.h"

#define CLK_600MHZ		(600000000)
#define CLK_400MHZ		(400000000)
#define CLK_300MHZ		(300000000)
#define CLK_200MHZ		(200000000)
#define DEF_FPS			(30)
#define MIN_VBLANKING		(112)

/*******************************************************************************
 *	FE IPs config
 ******************************************************************************/
static void _patgen_config_timing(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];
	u8 frm = ctx->csi[raw_num].cfg.is_yuv_sensor
		? (ctx->csi[raw_num].cfg.mux_mode + 1)
		: (ctx->csi[raw_num].cfg.is_hdr_on ? 2 : 1);
	u16 pat_height = (ctx->csi[raw_num].cfg.geom.csibdg_height * frm - 1);
	u8 fps = ctx->csi[raw_num].cfg.frm.patgen_fps ? ctx->csi[raw_num].cfg.frm.patgen_fps : DEF_FPS;
	u16 htt = 0, vtt = 0;

	if (phy_raw == ISP_PRERAW1) {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_mde_v_size, vmde_str, 0x00);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_mde_v_size, vmde_stp, pat_height);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_mde_h_size, hmde_str, 0x00);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_mde_h_size, hmde_stp,
								ctx->csi[raw_num].cfg.geom.csibdg_width - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fde_v_size, vfde_str, 0x10);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fde_v_size, vfde_stp, 0x10 + pat_height);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fde_h_size, hfde_str, 0x10);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fde_h_size, hfde_stp,
								0x10 + ctx->csi[raw_num].cfg.geom.csibdg_width - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_hsync_ctrl, hs_str, 4);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_hsync_ctrl, hs_stp, 5);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_vsync_ctrl, vs_str, 4);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_vsync_ctrl, vs_stp, 5);
	} else {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_mde_v_size, vmde_str, 0x00);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_mde_v_size, vmde_stp, pat_height);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_mde_h_size, hmde_str, 0x00);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_mde_h_size, hmde_stp,
								ctx->csi[raw_num].cfg.geom.csibdg_width - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fde_v_size, vfde_str, 0x10);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fde_v_size, vfde_stp, 0x10 + pat_height);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fde_h_size, hfde_str, 0x10);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fde_h_size, hfde_stp,
								0x10 + ctx->csi[raw_num].cfg.geom.csibdg_width - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_hsync_ctrl, hs_str, 4);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_hsync_ctrl, hs_stp, 5);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_vsync_ctrl, vs_str, 4);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_vsync_ctrl, vs_stp, 5);
	}

	if (patgen_vblanking < MIN_VBLANKING)
		patgen_vblanking = MIN_VBLANKING;

	vtt = pat_height * patgen_vblanking / 100;
	if (vtt == 0) {
		vi_pr(VI_ERR, "patgen: vtt=0 (pat_height=%d vblanking=%d), skip htt calc\n",
				pat_height, patgen_vblanking);
		htt = 0;
		goto tt_size;
	}

	switch (raw_num) {
	case ISP_PRERAW0:
		htt = CLK_200MHZ / fps / vtt;
		break;
	case ISP_PRERAW1:
		htt = CLK_200MHZ / fps / vtt;
		break;
	default:
		htt = CLK_200MHZ / fps / vtt;
		break;
	}

	htt = (htt > 0x3FFF) ? 0x3FFF : htt;
	vtt = (vtt > 0x3FFF) ? 0x3FFF : vtt;

tt_size:

	if (phy_raw == ISP_PRERAW1) {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_tgen_tt_size, vtt, vtt);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_tgen_tt_size, htt, htt);
	} else {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_tgen_tt_size, vtt, vtt);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_tgen_tt_size, htt, htt);
	}

	vi_pr(VI_INFO, "VTT(%d) HTT(%d) fps(%d)\n", vtt, htt, fps);
}

static void _patgen_config_pat(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];

	if (phy_raw == ISP_PRERAW1) {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, gra_inv, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, auto_en, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, dith_en, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, snow_en, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, fix_mc, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, dith_md, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, bayer_id, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_idx_ctrl, pat_prd, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_idx_ctrl, pat_idx, phy_raw);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_color_0, pat_r, 0xfff);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_color_0, pat_g, 0xfff);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_color_1, pat_b, 0xfff);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_background_color_0, fde_r, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_background_color_0, fde_g, 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_background_color_1, fde_b, 2);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fix_color_0, mde_r, 0x457);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fix_color_0, mde_g, 0x8ae);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_fix_color_1, mde_b, 0xd05);
	} else {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, gra_inv, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, auto_en, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, dith_en, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, snow_en, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, fix_mc, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, dith_md, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, bayer_id, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_idx_ctrl, pat_prd, 0);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_idx_ctrl, pat_idx, 0x17);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_color_0, pat_r, 0xfff);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_color_0, pat_g, 0xfff);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_color_1, pat_b, 0xfff);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_background_color_0, fde_r, 0);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_background_color_0, fde_g, 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_background_color_1, fde_b, 2);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fix_color_0, mde_r, 0x457);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fix_color_0, mde_g, 0x8ae);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_fix_color_1, mde_b, 0xd05);
	}
}

void ispblk_csidbg_dma_wr_en(
	struct isp_ctx *ctx,
	const enum sop_isp_raw raw_num,
	const enum sop_isp_fe_chn_num chn_num,
	const u8 en)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];

	if (phy_raw == ISP_PRERAW1) {
		switch (chn_num) {
		case ISP_FE_CH0:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch0_dma_wr_enable, en);
			break;
		case ISP_FE_CH1:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch1_dma_wr_enable, en);
			break;
		case ISP_FE_CH2:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch2_dma_wr_enable, en);
			break;
		case ISP_FE_CH3:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch3_dma_wr_enable, en);
			break;
		default:
			break;
		}
	} else {
		switch (chn_num) {
		case ISP_FE_CH0:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch0_dma_wr_enable, en);
			break;
		case ISP_FE_CH1:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch1_dma_wr_enable, en);
			break;
		case ISP_FE_CH2:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch2_dma_wr_enable, en);
			break;
		case ISP_FE_CH3:
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch3_dma_wr_enable, en);
			break;
		default:
			break;
		}
	}
}

void ispblk_csibdg_wdma_crop_config(struct isp_ctx *ctx, const enum sop_isp_raw raw_num, struct vi_rect crop, u8 en)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];

	if (phy_raw == ISP_PRERAW1) {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, wdma_ch0_crop_en, st_ch0_crop_en, en);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, wdma_ch0_horz_crop, st_ch0_horz_crop_start, crop.x);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, wdma_ch0_horz_crop, st_ch0_horz_crop_end, crop.x + crop.w - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, wdma_ch0_vert_crop, st_ch0_vert_crop_start, crop.y);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, wdma_ch0_vert_crop, st_ch0_vert_crop_end, crop.y + crop.h - 1);
	} else {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch0_crop_en, st_ch0_crop_en, en);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch0_horz_crop, st_ch0_horz_crop_start, crop.x);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch0_horz_crop, st_ch0_horz_crop_end, crop.x + crop.w - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch0_vert_crop, st_ch0_vert_crop_start, crop.y);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch0_vert_crop, st_ch0_vert_crop_end, crop.y + crop.h - 1);

		if (ctx->csi[raw_num].cfg.is_hdr_on) {
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch1_crop_en, st_ch1_crop_en, en);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch1_horz_crop, st_ch1_horz_crop_start, crop.x);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch1_horz_crop, st_ch1_horz_crop_end, crop.x + crop.w - 1);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch1_vert_crop, st_ch1_vert_crop_start, crop.y);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, wdma_ch1_vert_crop, st_ch1_vert_crop_end, crop.y + crop.h - 1);
		}
	}

	vi_pr(VI_DBG, "Preraw_%d, crop_x:y:w:h=%d:%d:%d:%d\n", raw_num, crop.x, crop.y, crop.w, crop.h);
}

void ispblk_csibdg_update_size(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];

	if (phy_raw == ISP_PRERAW1) {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_size, ch0_frame_widthm1,
					ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_size, ch0_frame_heightm1,
					ctx->csi[raw_num].cfg.geom.csibdg_height - 1);
	} else {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_size, ch0_frame_widthm1,
					ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_size, ch0_frame_heightm1,
					ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_size, ch1_frame_widthm1,
					ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_size, ch1_frame_heightm1,
					ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch2_size, ch2_frame_widthm1,
					ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch2_size, ch2_frame_heightm1,
					ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch3_size, ch3_frame_widthm1,
					ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch3_size, ch3_frame_heightm1,
					ctx->csi[raw_num].cfg.geom.csibdg_height - 1);
	}
}

void ispblk_csibdg_crop_update(struct isp_ctx *ctx, enum sop_isp_raw raw_num, bool en)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];
	struct vi_rect crop, crop_se;

	crop.x = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].x;
	crop.y = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].y;
	crop.w = (ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].x + ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].w) - 1;
	crop.h = (ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].y + ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].h) - 1;

	if (phy_raw == ISP_PRERAW1) {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_crop_en, ch0_crop_en, en);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_horz_crop, ch0_horz_crop_start, crop.x);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_horz_crop, ch0_horz_crop_end, crop.w);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_vert_crop, ch0_vert_crop_start, crop.y);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_vert_crop, ch0_vert_crop_end, crop.h);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, bayer_id,
			    ctx->csi[raw_num].cfg.rgb_color_mode_pre_crop);
	} else {
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_crop_en, ch0_crop_en, en);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_horz_crop, ch0_horz_crop_start, crop.x);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_horz_crop, ch0_horz_crop_end, crop.w);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_vert_crop, ch0_vert_crop_start, crop.y);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_vert_crop, ch0_vert_crop_end, crop.h);

		if (ctx->csi[raw_num].cfg.is_hdr_on) {
			crop_se.x = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH1].x;
			crop_se.y = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH1].y;
			crop_se.w = (ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH1].x
					+ ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH1].w) - 1;
			crop_se.h = (ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH1].y
					+ ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH1].h) - 1;

			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_crop_en, ch1_crop_en, en);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_horz_crop, ch1_horz_crop_start, crop_se.x);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_horz_crop, ch1_horz_crop_end, crop_se.w);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_vert_crop, ch1_vert_crop_start, crop_se.y);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_vert_crop, ch1_vert_crop_end, crop_se.h);
		}

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, bayer_id,
			    ctx->csi[raw_num].cfg.rgb_color_mode_pre_crop);
	}
}

void ispblk_csibdg_reset(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	uintptr_t isptopb = ctx->phys_regs[ISP_BLK_ID_ISPTOP];

	switch (raw_num) {
	case ISP_PRERAW0:
		ISP_WR_BITS(isptopb, reg_isp_top_t, sw_rst, csi0_rst, 1);
		/* code */
		break;
	case ISP_PRERAW1:
		ISP_WR_BITS(isptopb, reg_isp_top_t, sw_rst, csi1_rst, 1);
		break;
	default:
		break;
	}

	ISP_WR_REG(isptopb, reg_isp_top_t, sw_rst, 0x0);
}

int ispblk_csibdg_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];
	u8 csi_mode = 0;

	if (phy_raw == ISP_PRERAW1) {
		union reg_isp_csi_bdg_fe1_bdg_top_ctrl top_ctrl;
		union reg_isp_csi_bdg_fe1_bdg_interrupt_ctrl int_ctrl;
		union reg_isp_csi_bdg_fe1_ch0_ai_isp_transform ch0_ai_isp_transform;

		top_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl);
		top_ctrl.bits.reset_mode	= 0;
		top_ctrl.bits.abort_mode	= 0;
		top_ctrl.bits.csi_in_format	= 0;
		top_ctrl.bits.ch_num		= ctx->csi[raw_num].cfg.is_hdr_on;

		if (!_is_all_online(ctx)) { //fe->dram->be->post
			top_ctrl.bits.ch0_dma_wr_enable = 1;
			top_ctrl.bits.ch1_dma_wr_enable = ctx->csi[raw_num].cfg.is_hdr_on;
		} else {
			top_ctrl.bits.ch0_dma_wr_enable = 0;
			top_ctrl.bits.ch1_dma_wr_enable = 0;
		}

		if (ctx->csi[raw_num].cfg.is_patgen_en) {
			csi_mode = 3;
			top_ctrl.bits.pxl_data_sel = 1;
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, pat_en, 1);

			_patgen_config_timing(ctx, raw_num);
			_patgen_config_pat(ctx, raw_num);
		} else {
			top_ctrl.bits.pxl_data_sel = 0;
			csi_mode = 1;
		}

		top_ctrl.bits.csi_mode	= csi_mode;
		if (ctx->csi[raw_num].cfg.is_patgen_en)
			top_ctrl.bits.vs_mode	= 0;
		else
			top_ctrl.bits.vs_mode	= ctx->csi[raw_num].cfg.is_stagger_vsync;
		ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, top_ctrl.raw);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_size, ch0_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_size, ch0_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		if (ctx->csi[raw_num].cfg.is_dpcm_on) {
			if (ctx->csi[raw_num].cfg.is_tile_en) {
				union reg_isp_csi_bdg_bdg_dma_dpcm_mode dpcm;
				union reg_isp_csi_bdg_bdg_dma_dpcm_ctrl dpcm_ctrl;
				
				dpcm.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode);
				dpcm.bits.dma_st_dpcm_mode = 0x7; //12->6 mode
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode, dpcm.raw);

				dpcm_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_ctrl);
				dpcm_ctrl.bits.tile_mode = 1;
				dpcm_ctrl.bits.dpcm_bypass = 0;
				dpcm_ctrl.bits.fake_pix_bypass = 0;  /* fake_pix_bypass=0: prepend 4 fake pixels per row */
				dpcm_ctrl.bits.tx_tile1_str = 832;
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_ctrl, dpcm_ctrl.raw);
			} else {
				union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_mode dpcm;
				union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_ctrl dpcm_ctrl;

				dpcm.bits.dma_st_dpcm_mode = 0x7; //12->6 mode
				dpcm.bits.dpcm_xstr = 8191;
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode, dpcm.raw);

				dpcm_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_ctrl);
				dpcm_ctrl.bits.tile_mode = 0;
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_ctrl, dpcm_ctrl.raw);
			}
		} else {
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode, dma_st_dpcm_mode, 0);
		}

		int_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_interrupt_ctrl);
		int_ctrl.bits.ch0_vs_int_en		= 1;
		int_ctrl.bits.ch0_trig_int_en		= 0;
		int_ctrl.bits.line_intp_en		= ctx->csi[raw_num].cfg.is_mux_dev;
		ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_interrupt_ctrl, int_ctrl.raw);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, bayer_id,
							ctx->csi[raw_num].cfg.rgb_color_mode_pre_crop);

		//ai isp cfg
		ch0_ai_isp_transform.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, ch0_ai_isp_transform);
		ch0_ai_isp_transform.bits.ai_isp_transform_en_ch0 = ctx->csi[raw_num].cfg.ai_cfg.is_raw_planar;
		ch0_ai_isp_transform.bits.out_format_ch0 = ctx->csi[raw_num].cfg.ai_cfg.fmt; //12bit
		ch0_ai_isp_transform.bits.round_mode_ch0 = ctx->csi[raw_num].cfg.ai_cfg.round;
		ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, ch0_ai_isp_transform, ch0_ai_isp_transform.raw);

		ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, bayer_type, ctx->csi[raw_num].cfg.rgb_color_mode);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, bayer_type_clk_gate_yuv_swap, bayer_type_post_crop_multich,
							ctx->csi[raw_num].cfg.rgb_color_mode);
	} else {
		union reg_isp_csi_bdg_bdg_top_ctrl top_ctrl;
		union reg_isp_csi_bdg_bdg_interrupt_ctrl int_ctrl;
		union reg_isp_csi_bdg_ch0_ai_isp_transform ch0_ai_isp_transform;
		union reg_isp_csi_bdg_ch1_ai_isp_transform ch1_ai_isp_transform;

		top_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl);
		top_ctrl.bits.reset_mode	= 0;
		top_ctrl.bits.abort_mode	= 0;
		top_ctrl.bits.csi_in_format	= 0;
		top_ctrl.bits.ch_num		= ctx->csi[raw_num].cfg.is_hdr_on;

		if (!_is_all_online(ctx)) { //fe->dram->be->post
			top_ctrl.bits.ch0_dma_wr_enable = 1;
			top_ctrl.bits.ch1_dma_wr_enable = ctx->csi[raw_num].cfg.is_hdr_on;
		} else {
			top_ctrl.bits.ch0_dma_wr_enable = 0;
			top_ctrl.bits.ch1_dma_wr_enable = 0;
		}

		if (ctx->csi[raw_num].cfg.is_patgen_en) {
			csi_mode = 3;
			top_ctrl.bits.pxl_data_sel = 1;
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, pat_en, 1);

			_patgen_config_timing(ctx, raw_num);
			_patgen_config_pat(ctx, raw_num);
		} else {
			top_ctrl.bits.pxl_data_sel = 0;

			csi_mode = 1;
		}

		top_ctrl.bits.csi_mode	= csi_mode;
		if (ctx->csi[raw_num].cfg.is_patgen_en)
			top_ctrl.bits.vs_mode	= 0;
		else
			top_ctrl.bits.vs_mode	= ctx->csi[raw_num].cfg.is_stagger_vsync;
		ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, top_ctrl.raw);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_size, ch0_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_size, ch0_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_size, ch1_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_size, ch1_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch2_size, ch2_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch2_size, ch2_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch3_size, ch3_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch3_size, ch3_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		if (ctx->csi[raw_num].cfg.is_dpcm_on) {
			if (ctx->csi[raw_num].cfg.is_tile_en) {
				union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_mode dpcm;
				union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_ctrl dpcm_ctrl;
				
				dpcm.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode);
				dpcm.bits.dma_st_dpcm_mode = 0x7; //12->6 mode
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode, dpcm.raw);

				dpcm_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_ctrl);
				dpcm_ctrl.bits.tile_mode = 1;
				dpcm_ctrl.bits.dpcm_bypass = 0;
				dpcm_ctrl.bits.fake_pix_bypass = 0;  /* fake_pix_bypass=0: prepend 4 fake pixels per row */
				dpcm_ctrl.bits.tx_tile1_str = 832;
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_ctrl, dpcm_ctrl.raw);
			} else {
				union reg_isp_csi_bdg_bdg_dma_dpcm_mode dpcm;
				union reg_isp_csi_bdg_bdg_dma_dpcm_ctrl dpcm_ctrl;

				dpcm.bits.dma_st_dpcm_mode = 0x7; //12->6 mode
				dpcm.bits.dpcm_xstr = 8191;
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_dma_dpcm_mode, dpcm.raw);

				dpcm_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_dma_dpcm_ctrl);
				dpcm_ctrl.bits.tile_mode = 0;
				ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_dma_dpcm_ctrl, dpcm_ctrl.raw);
			}
		} else {
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_dma_dpcm_mode, dma_st_dpcm_mode, 0);
		}

		int_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_interrupt_ctrl);
		int_ctrl.bits.ch0_vs_int_en		= 1;
		int_ctrl.bits.ch1_vs_int_en		= 1;
		int_ctrl.bits.ch2_vs_int_en		= 1;
		int_ctrl.bits.ch3_vs_int_en		= 1;
		int_ctrl.bits.ch0_trig_int_en		= 0;
		int_ctrl.bits.ch1_trig_int_en		= 0;
		int_ctrl.bits.ch2_trig_int_en		= 0;
		int_ctrl.bits.ch3_trig_int_en		= 0;
		int_ctrl.bits.line_intp_en		= ctx->csi[raw_num].cfg.is_mux_dev;

		ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_interrupt_ctrl, int_ctrl.raw);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, bayer_id,
							ctx->csi[raw_num].cfg.rgb_color_mode_pre_crop);

		//ai isp cfg
		ch0_ai_isp_transform.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_t, ch0_ai_isp_transform);
		ch0_ai_isp_transform.bits.ai_isp_transform_en_ch0 = ctx->csi[raw_num].cfg.ai_cfg.is_raw_planar;
		ch0_ai_isp_transform.bits.out_format_ch0 = ctx->csi[raw_num].cfg.ai_cfg.fmt; //12bit
		ch0_ai_isp_transform.bits.round_mode_ch0 = ctx->csi[raw_num].cfg.ai_cfg.round;
		ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, ch0_ai_isp_transform, ch0_ai_isp_transform.raw);

		if (ctx->csi[raw_num].cfg.is_hdr_on) {
			ch1_ai_isp_transform.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_t, ch1_ai_isp_transform);
			ch1_ai_isp_transform.bits.ai_isp_transform_en_ch1 = ctx->csi[raw_num].cfg.ai_cfg.is_raw_planar;
			ch1_ai_isp_transform.bits.out_format_ch1 = ctx->csi[raw_num].cfg.ai_cfg.fmt; //12bit
			ch1_ai_isp_transform.bits.round_mode_ch1 = ctx->csi[raw_num].cfg.ai_cfg.round;
			ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, ch1_ai_isp_transform, ch1_ai_isp_transform.raw);
		}

		ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, bayer_type, ctx->csi[raw_num].cfg.rgb_color_mode);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, bayer_type_clk_gate_yuv_swap, bayer_type_post_crop_multich,
							ctx->csi[raw_num].cfg.rgb_color_mode);
	}

	return 0;
}

void ispblk_csibdg_yuv_bypass_config(struct isp_ctx *ctx, const enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = csibdg_find_hwid(phy_raw);
	uintptr_t csibdg = ctx->phys_regs[id];
	u8 csi_mode = 1, pxl_data_sel = 0, csi_in_fmt = 1;
	u8 stagger_vsync = ctx->csi[raw_num].cfg.is_stagger_vsync;
	u8 chn_num = ctx->csi[raw_num].cfg.mux_mode;

	if (ctx->csi[raw_num].cfg.is_patgen_en) {
		csi_mode = 3;
		pxl_data_sel = 1;
		csi_in_fmt = 0;
		stagger_vsync = 0;

		_patgen_config_timing(ctx, raw_num);
		_patgen_config_pat(ctx, raw_num);

		if (phy_raw == ISP_PRERAW1)
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_pat_gen_ctrl, pat_en, 1);
		else
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_pat_gen_ctrl, pat_en, 1);
	}

	/*
	 * MIPI--->MUX use FE0 or FE1
	 *      |->No Mux use FE0 or FE1 -> chn_num = 0
	 * BT----->MUX use csibdg lite
	 *      |->No Mux use FE0 or FE1 -> chn_num = 0
	 */
	vi_pr(VI_DBG, "csibdg_yuv[%d], chn_num[%d], inf_mode[%d]\n",
	      raw_num, chn_num, ctx->csi[raw_num].cfg.inf_mode);

	if (phy_raw == ISP_PRERAW1) {
		union reg_isp_csi_bdg_fe1_bdg_top_ctrl csibdg_ctrl;

		if (chn_num == 0 || (ctx->csi[raw_num].cfg.inf_mode >= VI_MODE_MIPI_YUV420_NORMAL &&
		    ctx->csi[raw_num].cfg.inf_mode <= VI_MODE_MIPI_YUV422)) {
			csibdg_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl);
			csibdg_ctrl.bits.reset_mode		= 0;
			csibdg_ctrl.bits.abort_mode		= 1;
			csibdg_ctrl.bits.csi_mode		= csi_mode;
			csibdg_ctrl.bits.csi_in_format		= csi_in_fmt;
			csibdg_ctrl.bits.csi_in_yuv_format	= 0;
			csibdg_ctrl.bits.y_only			= 0;
			csibdg_ctrl.bits.yuv2bay_enable		= 0;
			csibdg_ctrl.bits.ch_num			= chn_num;
			csibdg_ctrl.bits.multi_ch_frame_sync_en	= 0;
			csibdg_ctrl.bits.pxl_data_sel		= pxl_data_sel;
			ISP_WR_REG(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, csibdg_ctrl.raw);
		}

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, vs_mode, stagger_vsync);

		if (!_is_all_online(ctx)) // sensor->fe->dram
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch0_dma_wr_enable, true);
		else // sensor->fe->yuvtop
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch0_dma_wr_enable, false);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch1_dma_wr_enable, (chn_num > 0) ? true : false);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch2_dma_wr_enable, (chn_num > 1) ? true : false);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch3_dma_wr_enable, (chn_num > 2) ? true : false);

		if (ctx->csi[raw_num].cfg.is_422_to_420) {
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch0_dma_420_wr_enable, true);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_top_ctrl, ch1_dma_420_wr_enable,
										(chn_num > 0) ? true : false);
			//only chn0 support avg mode
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, csi_bdg_dma_dpcm_mode, avg_mode, true);
		}

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_size, ch0_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, ch0_size, ch0_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		// pre_raw must input UYVY or VYUY
		if (ctx->csi[raw_num].cfg.is_yuv_sensor &&
			ctx->csi[raw_num].cfg.scene_mode != ISP_SCENE_BYPASS) {
			if (ctx->csi[raw_num].cfg.data_seq == VI_DATA_SEQ_YUYV ||
					ctx->csi[raw_num].cfg.data_seq == VI_DATA_SEQ_YVYU) {
				ISP_WR_BITS(csibdg, reg_isp_csi_bdg_fe1_t, bayer_type_clk_gate_yuv_swap, yuv_ch_swap_en, 1);
			}
		}
	} else {
		union reg_isp_csi_bdg_bdg_top_ctrl csibdg_ctrl;

		if (chn_num == 0 || (ctx->csi[raw_num].cfg.inf_mode >= VI_MODE_MIPI_YUV420_NORMAL &&
		    ctx->csi[raw_num].cfg.inf_mode <= VI_MODE_MIPI_YUV422)) {
			csibdg_ctrl.raw = ISP_RD_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl);
			csibdg_ctrl.bits.reset_mode		= 0;
			csibdg_ctrl.bits.abort_mode		= 1;
			csibdg_ctrl.bits.csi_mode		= csi_mode;
			csibdg_ctrl.bits.csi_in_format		= csi_in_fmt;
			csibdg_ctrl.bits.csi_in_yuv_format	= 0;
			csibdg_ctrl.bits.y_only			= 0;
			csibdg_ctrl.bits.yuv2bay_enable		= 0;
			csibdg_ctrl.bits.ch_num			= chn_num;
			csibdg_ctrl.bits.multi_ch_frame_sync_en	= 0;
			csibdg_ctrl.bits.pxl_data_sel		= pxl_data_sel;
			ISP_WR_REG(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, csibdg_ctrl.raw);
		}

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, vs_mode, stagger_vsync);

		if (!_is_all_online(ctx)) // sensor->fe->dram
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch0_dma_wr_enable, true);
		else // sensor->fe->yuvtop
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch0_dma_wr_enable, false);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch1_dma_wr_enable, (chn_num > 0) ? true : false);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch2_dma_wr_enable, (chn_num > 1) ? true : false);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch3_dma_wr_enable, (chn_num > 2) ? true : false);

		if (ctx->csi[raw_num].cfg.is_422_to_420) {
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch0_dma_420_wr_enable, true);
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_top_ctrl, ch1_dma_420_wr_enable,
										(chn_num > 0) ? true : false);
			//only chn0 support avg mode
			ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, csi_bdg_dma_dpcm_mode, avg_mode, true);
		}

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_size, ch0_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch0_size, ch0_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_size, ch1_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch1_size, ch1_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch2_size, ch2_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch2_size, ch2_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch3_size, ch3_frame_widthm1,
						ctx->csi[raw_num].cfg.geom.csibdg_width - 1);
		ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, ch3_size, ch3_frame_heightm1,
						ctx->csi[raw_num].cfg.geom.csibdg_height - 1);

		// pre_raw must input UYVY or VYUY
		if (ctx->csi[raw_num].cfg.is_yuv_sensor &&
			ctx->csi[raw_num].cfg.scene_mode != ISP_SCENE_BYPASS) {
			if (ctx->csi[raw_num].cfg.data_seq == VI_DATA_SEQ_YUYV ||
					ctx->csi[raw_num].cfg.data_seq == VI_DATA_SEQ_YVYU) {
				ISP_WR_BITS(csibdg, reg_isp_csi_bdg_t, bayer_type_clk_gate_yuv_swap, yuv_ch_swap_en, 1);
			}
		}
	}
}

/*******************************************************************************
 *	Preraw config (moved from vi_subsys_ctrl.c)
 ******************************************************************************/
void ispblk_preraw_fe_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = fe_find_hwid(phy_raw);
	uintptr_t preraw_fe = ctx->phys_regs[id];
	u32 width = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].w;
	u32 height = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].h;
	union reg_pre_raw_fe_pre_raw_ctrl raw_ctrl;
	union reg_pre_raw_fe_pre_raw_frame_size  frm_size;

	frm_size.raw = 0;

	raw_ctrl.raw = ISP_RD_REG(preraw_fe, reg_pre_raw_fe_t, pre_raw_ctrl);
	raw_ctrl.bits.bayer_type_le = ctx->csi[raw_num].cfg.rgb_color_mode;
	raw_ctrl.bits.bayer_type_se = ctx->csi[raw_num].cfg.rgb_color_mode;
	ISP_WR_REG(preraw_fe, reg_pre_raw_fe_t, pre_raw_ctrl, raw_ctrl.raw);

	frm_size.bits.frame_widthm1 = width - 1;
	frm_size.bits.frame_heightm1 = height - 1;
	ISP_WR_REG(preraw_fe, reg_pre_raw_fe_t, pre_raw_frame_size, frm_size.raw);
}

struct _csi_bdg_chn_dbg_i ispblk_csibdg_chn_dbg(
	struct isp_ctx *ctx,
	enum sop_isp_raw raw_num,
	enum sop_isp_fe_chn_num chn_num)
{
	int id = -1;
	uintptr_t ba = 0;
	struct _csi_bdg_chn_dbg_i chn_dbg;

	if (raw_num == ISP_PRERAW1) {
		id = csibdg_find_hwid(raw_num);
		ba = ctx->phys_regs[id];

		switch (chn_num) {
		case ISP_FE_CH0:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_3);
			break;
		case ISP_FE_CH1:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_3);
			break;
		case ISP_FE_CH2:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_3);
			break;
		case ISP_FE_CH3:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_fe1_t, ch0_debug_3);
			break;
		default:
			break;
		}
	} else {
		id = csibdg_find_hwid(raw_num);
		ba = ctx->phys_regs[id];

		switch (chn_num) {
		case ISP_FE_CH0:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_3);
			break;
		case ISP_FE_CH1:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_3);
			break;
		case ISP_FE_CH2:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_3);
			break;
		case ISP_FE_CH3:
			chn_dbg.dbg_0 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_0);
			chn_dbg.dbg_1 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_1);
			chn_dbg.dbg_2 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_2);
			chn_dbg.dbg_3 = ISP_RD_REG(ba, reg_isp_csi_bdg_t, ch0_debug_3);
			break;
		default:
			break;
		}

	}

	return chn_dbg;
}

struct _fe_dbg_i ispblk_fe_dbg_info(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	int id = fe_find_hwid(phy_raw);
	uintptr_t preraw_fe = ctx->phys_regs[id];
	struct _fe_dbg_i data;

	data.fe_idle_sts = ISP_RD_REG(preraw_fe, reg_pre_raw_fe_t, pre_raw_debug_state);
	data.fe_done_sts = ISP_RD_REG(preraw_fe, reg_pre_raw_fe_t, fe_idle_info);

	return data;
}

/*******************************************************************************
 *	CLSC (Lens Shading Correction) — cv190x FE 侧遗留
 *
 *	cv190x 的 CLSC 是 raw_top 集中式 block，配置全部在 vi_raw_ip_ctrl.c
 *	(ispblk_clsc_config / ispblk_clsc_update / ispblk_clsc_dma_config)。
 *	raw_dump 期间 FE-CLSC 的挂起/恢复经 vi_chip_ops.fe_raw_dump_suspend/resume
 *	抽象，cv190x 置 NULL。此处仅保留 FE 遗留的 clsc_find_hwid stub。
 ******************************************************************************/
int clsc_find_hwid(enum sop_isp_raw raw_num, enum sop_isp_fe_chn_num chn)
{
	(void)raw_num;
	(void)chn;
	vi_pr(VI_ERR, "clsc_find_hwid: N/A on cv190x (centralized LSC in rawtop)\n");
	return ISP_BLK_ID_PRE_RAW_FE0; /* fallback; caller should guard with enable check */
}
