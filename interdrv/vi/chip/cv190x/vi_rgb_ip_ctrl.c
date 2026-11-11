#include "vi_reg.h"
#include "cmdq.h"
#include "vi_rgb_ip_ctrl.h"
#include "vi_subsys_ctrl.h"
#include "inc/vi_params.h"

/****************************************************************************
 * Global parameters
 ****************************************************************************/
#define LTM_DARK_TONE_LUT_SIZE   0x100
#define LTM_BRIGHT_TONE_LUT_SIZE 0x100
#define LTM_GLOBAL_LUT_SIZE      0x100

/*******************************************************************************
 *	RGB IPs config
 ******************************************************************************/
void ispblk_edge_ext_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t ee_ext = ctx->phys_regs[ISP_BLK_ID_PRE_EE_EXT];

	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, hw_auto_cg_en, 1);
	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_enable, en);
}

void ispblk_ccm_config(struct isp_ctx *ctx, enum isp_blk_id_t blk_id, bool en, const struct isp_ccm_cfg *cfg)
{
	uintptr_t ccm = ctx->phys_regs[blk_id];

	ISP_WR_BITS(ccm, reg_isp_ccm_t, ccm_ctrl, ccm_shdw_sel, 1);
	ISP_WR_BITS(ccm, reg_isp_ccm_t, ccm_ctrl, ccm_enable, en);

	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_00, cfg->coef[0][0]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_01, cfg->coef[0][1]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_02, cfg->coef[0][2]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_10, cfg->coef[1][0]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_11, cfg->coef[1][1]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_12, cfg->coef[1][2]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_20, cfg->coef[2][0]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_21, cfg->coef[2][1]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_22, cfg->coef[2][2]);
}

void ispblk_gamma_config(struct isp_ctx *ctx, bool en, u8 sel, const u16 *data, u8 inv)
{
	uintptr_t gamma = ctx->phys_regs[ISP_BLK_ID_RGBGAMMA];
	int16_t i;
	union reg_isp_gamma_gamma_prog_data reg_data;
	union reg_isp_gamma_gamma_prog_ctrl prog_ctrl;

	prog_ctrl.raw = ISP_RD_REG(gamma, reg_isp_gamma_t, gamma_prog_ctrl);
	prog_ctrl.bits.gamma_wsel    = sel;
	prog_ctrl.bits.gamma_prog_en = 1;
	prog_ctrl.bits.gamma_prog_1to3_en = 1;
	ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_ctrl, prog_ctrl.raw);

	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_st_addr, gamma_st_addr, 0);
	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_st_addr, gamma_st_w, 1);

	if (inv) {
		for (i = 80; i >= 0; i -= 2) {
			reg_data.raw = 0;
			reg_data.bits.gamma_data_e = data[i];
			reg_data.bits.gamma_data_o = data[i + 1];
			reg_data.bits.gamma_w = 1;
			ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_data, reg_data.raw);
		}

		// set max to 0
		ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_max, 0);
	} else {
		for (i = 0; i < 82; i += 2) {
			reg_data.raw = 0;
			reg_data.bits.gamma_data_e = data[i];
			reg_data.bits.gamma_data_o = data[i + 1];
			reg_data.bits.gamma_w = 1;
			ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_data, reg_data.raw);
		}
	}

	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_ctrl, gamma_rsel, sel);
	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_ctrl, gamma_prog_en, 0);
}

void ispblk_gamma_enable(struct isp_ctx *ctx, bool enable)
{
	uintptr_t gamma = ctx->phys_regs[ISP_BLK_ID_RGBGAMMA];

	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_ctrl, gamma_enable, enable);
}

/**
 * ispblk_rgbdither_config - setup rgb dither.
 *
 * @param ctx: global settings
 * @param en: rgb dither enable
 * @param mod_en: 0: mod 32, 1: mod 29
 * @param histidx_en: refer to previous dither number enable
 * @param fmnum_en: refer to frame index enable
 */
void ispblk_rgbdither_config(struct isp_ctx *ctx, bool en, bool mod_en,
			    bool histidx_en, bool fmnum_en)
{
	uintptr_t rgbdither = ctx->phys_regs[ISP_BLK_ID_RGB_DITHER];
	union reg_isp_rgb_dither_rgb_dither reg;

	reg.raw = 0;
	reg.bits.rgb_dither_enable = en;
	reg.bits.rgb_dither_mod_en = mod_en;
	reg.bits.rgb_dither_histidx_en = histidx_en;
	reg.bits.rgb_dither_fmnum_en = fmnum_en;
	reg.bits.rgb_dither_shdw_sel = 1;
	reg.bits.crop_widthm1 = ctx->cfg_info.img.w - 1;
	reg.bits.crop_heightm1 = ctx->cfg_info.img.h - 1;

	ISP_WR_REG(rgbdither, reg_isp_rgb_dither_t, rgb_dither, reg.raw);
}

#if 0 /* CLUT not available in cv190x */
void ispblk_clut_cmdq_config(struct isp_ctx *ctx, const u8 pipe, bool en,
			int16_t *r_lut, int16_t *g_lut, int16_t *b_lut)
{
	uintptr_t clut = ctx->phys_regs[ISP_BLK_ID_CLUT];
	u16 r_idx, g_idx, b_idx;
	uint32_t      ctrl;
	uint32_t prog_addr;
	uint32_t prog_data;
	u32 clut_phy_reg = ISP_TOP_PHY_REG_BASE + ISP_BLK_BA_CLUT;
	u32 idx = 0;
	u16 cmd_idx = 0;

	union cmdq_set *cmd_start = (union cmdq_set *)ctx->pipe[pipe].cfg.cmdq_buf.vir_addr;

	osal_ion_cache_invalidate(ctx->pipe[pipe].cfg.cmdq_buf.phy_addr,
				  ctx->pipe[pipe].cfg.cmdq_buf.vir_addr,
				  ctx->pipe[pipe].cfg.cmdq_buf.buf_size);

	ctrl.raw = ISP_RD_REG(clut, reg_isp_clut_t, clut_ctrl);
	ctrl.bits.prog_en = 1;

	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 clut_phy_reg + _OFST(reg_isp_clut_t, clut_ctrl),
			 ctrl.raw);

	for (b_idx = 0; b_idx < 17; b_idx++) {
		for (g_idx = 0; g_idx < 17; g_idx++) {
			for (r_idx = 0; r_idx < 17; r_idx++) {
				idx = b_idx * 289 + g_idx * 17 + r_idx;

				prog_addr.raw = 0;
				prog_addr.bits.sram_r_idx = r_idx;
				prog_addr.bits.sram_g_idx = g_idx;
				prog_addr.bits.sram_b_idx = b_idx;
				cmdq_set_package(&cmd_start[cmd_idx++].reg,
						 clut_phy_reg + _OFST(reg_isp_clut_t, clut_prog_addr),
						 prog_addr.raw);

				prog_data.raw = 0;
				prog_data.bits.sram_wdata = b_lut[idx] + (g_lut[idx] << 10) + (r_lut[idx] << 20);
				prog_data.bits.sram_wr = 1;
				cmdq_set_package(&cmd_start[cmd_idx++].reg,
						 clut_phy_reg + _OFST(reg_isp_clut_t, clut_prog_data),
						 prog_data.raw);
			}
		}
	}

	ctrl.bits.clut_enable = en;
	ctrl.bits.prog_en = 0;
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			clut_phy_reg + _OFST(reg_isp_clut_t, clut_ctrl),
			ctrl.raw);

	osal_ion_cache_flush(ctx->pipe[pipe].cfg.cmdq_buf.phy_addr,
				ctx->pipe[pipe].cfg.cmdq_buf.vir_addr,
				ctx->pipe[pipe].cfg.cmdq_buf.buf_size);

	ctx->pipe[pipe].cfg.cmdq_buf.cmd_idx = cmd_idx;
}
#endif /* CLUT not available in cv190x */

#if 0 /* CLUT not available in cv190x */
void ispblk_clut_config(struct isp_ctx *ctx, bool en, bool is_rdma_mode,
		uint16_t *r_lut, uint16_t *g_lut, uint16_t *b_lut)
{
	uintptr_t clut = ctx->phys_regs[ISP_BLK_ID_CLUT];
	u16 r_idx, g_idx, b_idx;
	uint32_t      ctrl;
	uint32_t prog_addr;
	uint32_t prog_data;
	u32 idx = 0;
	uint32_t *clut_phy = NULL;
	u32 raw_num = ctx->cfg_info.slot.raw_num;

	ISP_WR_BITS(clut, reg_isp_clut_t, lut_fill_select, fill_sel_sw, is_rdma_mode);

	if (!is_rdma_mode) {
		ctrl.raw = ISP_RD_REG(clut, reg_isp_clut_t, clut_ctrl);
		ctrl.bits.prog_en = 1;
		ISP_WR_REG(clut, reg_isp_clut_t, clut_ctrl, ctrl.raw);
	}

	for (b_idx = 0; b_idx < 17; b_idx++) {
		for (g_idx = 0; g_idx < 17; g_idx++) {
			for (r_idx = 0; r_idx < 17; r_idx++) {
				idx = b_idx * 289 + g_idx * 17 + r_idx;

				if (!is_rdma_mode) {
					prog_addr.raw = 0;
					prog_addr.bits.sram_r_idx = r_idx;
					prog_addr.bits.sram_g_idx = g_idx;
					prog_addr.bits.sram_b_idx = b_idx;
					ISP_WR_REG(clut, reg_isp_clut_t, clut_prog_addr, prog_addr.raw);

					prog_data.raw = 0;
					prog_data.bits.sram_wdata = b_lut[idx] + (g_lut[idx] << 10) +
								    (r_lut[idx] << 20);
					prog_data.bits.sram_wr = 1;
					ISP_WR_REG(clut, reg_isp_clut_t, clut_prog_data, prog_data.raw);
				} else {
					clut_phy = (uint32_t *)osal_phys_to_virt(ctx->pipe[raw_num].bufpool.addrs.clut);
					clut_phy[idx] = b_lut[idx] + (g_lut[idx] << 10) + (r_lut[idx] << 20);
				}
			}
		}
	}

	if (!is_rdma_mode)
		ctrl.bits.prog_en = 0;

	ctrl.bits.clut_enable = en;
	ISP_WR_REG(clut, reg_isp_clut_t, clut_ctrl, ctrl.raw);
}
#endif /* CLUT not available in cv190x */

void ispblk_hst_cctrl_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t hsv = ctx->phys_regs[ISP_BLK_ID_HSV_CCTRL];
	union reg_hsv_cctrl_reg0 reg0;

	reg0.raw = 0;
	reg0.bits.u1_enable = en;
	reg0.bits.u1_huerot_enable = en;
	reg0.bits.u1_false_color_suppression_enable = en;
	reg0.bits.hw_auto_cg_en = en;
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_reg0, reg0.raw);

}

void ispblk_csc_config(struct isp_ctx *ctx)
{
	uintptr_t csc = ctx->phys_regs[ISP_BLK_ID_CSC];

	ISP_WR_BITS(csc, reg_isp_csc_t, reg_0, csc_enable, 1);
}

int rgbtop_init_cv190x(struct isp_ctx *ctx)
{
	ispblk_rgbtop_config(ctx);

	ispblk_ccm_config(ctx, ISP_BLK_ID_CCM, false, &ccm_hw_cfg);

	ispblk_edge_ext_config(ctx, false);

	ispblk_gamma_config(ctx, false, 0, gamma_data, 0);
	ispblk_gamma_enable(ctx, false);

	ispblk_rgbdither_config(ctx, true, false, false, false);

	ispblk_hst_cctrl_config(ctx, false);

	ispblk_csc_config(ctx);

	return 0;
}

/*******************************************************************************
 *	RGBtop config (moved from vi_subsys_ctrl.c)
 ******************************************************************************/
void ispblk_rgbtop_config(struct isp_ctx *ctx)
{
	uintptr_t rgbtop = ctx->phys_regs[ISP_BLK_ID_RGBTOP];
	union reg_rgb_top_patgen_05 patgen_05;
	int pipe = ctx->cfg_info.slot.pipe;

	/* tile mode: 写 per-tile rgb_top 值 */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_top_tile_cfg *t = &tp->tile[idx].top;

		patgen_05.raw = 0;
		patgen_05.bits.rgbtop_imgw = t->rgb_imgw;
		patgen_05.bits.rgbtop_imgh = t->rgb_imgh;
		ISP_WR_REG(rgbtop, reg_rgb_top_t, patgen_05, patgen_05.raw);
		ISP_WR_REG(rgbtop, reg_rgb_top_t, tile_mode_ctrl, t->rgb_mode.raw);

		vi_pr(VI_DBG, "  T%d: RGBTOP in tile_num=%d rgb_imgw=%d rgb_imgh=%d\n",
		      idx, tp->tile_num, t->rgb_imgw, t->rgb_imgh);
	} else {
		patgen_05.raw = 0;

		patgen_05.bits.rgbtop_imgw = ctx->cfg_info.img.w;
		patgen_05.bits.rgbtop_imgh = ctx->cfg_info.img.h;
		ISP_WR_REG(rgbtop, reg_rgb_top_t, patgen_05, patgen_05.raw);

		/* 非 tile: 清除 tile 专属寄存器，防止上一帧 tile 拆留泄漏 */
		ISP_WR_REG(rgbtop, reg_rgb_top_t, tile_mode_ctrl, 0);

		vi_pr(VI_DBG, "  NT: RGBTOP in img=%dx%d\n",
		      ctx->cfg_info.img.w, ctx->cfg_info.img.h);
	}
}

void ispblk_rgbtop_cfg_update(struct isp_ctx *ctx, const u8 pipe)
{
	uintptr_t ccm = ctx->phys_regs[ISP_BLK_ID_CCM];
	uintptr_t gamma = ctx->phys_regs[ISP_BLK_ID_RGBGAMMA];
	uintptr_t ee_ext = ctx->phys_regs[ISP_BLK_ID_PRE_EE_EXT];
	uintptr_t csc = ctx->phys_regs[ISP_BLK_ID_CSC];

	// close raw_top ip
	if (ctx->pipe[pipe].cfg.is_yuv_sensor || ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP) { //bypass isp
		//CCM
		ISP_WR_BITS(ccm, reg_isp_ccm_t, ccm_ctrl, ccm_enable, 0);
		//RGB_GAMMA
		ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_ctrl, gamma_enable, 0);
		//EE_EXIT
		ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_enable, 0);
		//CSC
		ISP_WR_BITS(csc, reg_isp_csc_t, reg_0, csc_enable, !ctx->pipe[pipe].cfg.is_yuv_sensor);
		//RGB_dither
		ispblk_rgbdither_config(ctx, false, false, false, false);
	} else {
		//RGB_dither
		ispblk_rgbdither_config(ctx, true, false, false, false);
	}
}