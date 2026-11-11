// SPDX-License-Identifier: GPL-2.0
/*
 * vi_tile_ctrl.c - cv190x ISP Tile Mode kernel glue
 *
 * Kernel-only control layer for tile mode.  Binds the pure calc functions
 * from vi_tile_calc.c into the driver's struct tile_ops, pulls the per-frame
 * tunable inputs out of the pipe cfg, and provides the resolution gate + init.
 *
 * This file is NOT part of the userspace tile calc test build (which compiles
 * only vi_tile_calc.c).  Everything here depends on struct isp_ctx and the
 * kernel register headers, so it stays out of the pure calc translation unit.
 */

#include "vi_tile_ops.h"
#include "vi_reg.h"
#include "vi_raw_ip_ctrl.h"
#include "vi_rgb_ip_ctrl.h"
#include "vi_yuv_ip_ctrl.h"
#include "vi_fe_ip_ctrl.h"
#include "inc/vi_params.h"

/* =========================================================================
 * tile_ops binding (referenced by vi_subsys_ctrl.c)
 * ========================================================================= */
static void cv190x_af_cfg_default(struct isp_ctx *ctx, u8 pipe,
				   bool tile_mode)
{
	if (!tile_mode)
		return;

	ctx->pipe[pipe].cfg.af.offset_x = 8;
	ctx->pipe[pipe].cfg.af.offset_y = 2;
	ctx->pipe[pipe].cfg.af.block_num_x = AF_TILE_BLOCK_NUM_X_MAX;
	ctx->pipe[pipe].cfg.af.block_num_y = 15;
}

static int cv190x_tile_calc(struct isp_ctx *ctx, struct tile_hw_param *p)
{
	u8 pipe = ctx->cfg_info.slot.pipe;

	/* 仅含不随 per-frame tunable 变化的 calc: 几何 + top + dpcm + vi_sel_le.
	 * 随参数变的 (drc/cnr/ldci/clsc/ae/af) 在 cv190x_tile_update_calc 中重算.
	 * per-frame tunable 输入由 tuning_update 缓存到 pipe cfg; 此处仅设
	 * 驱动侧 init 默认值 (首次 tuning_update 前的兜底). */
	tile_hw_param_calc(p);
	isp_tile_top_calc(p);
	isp_tile_dpcm_calc(p);
	isp_tile_vi_sel_le_calc(p);
	isp_tile_lscr_calc(p);
	isp_tile_clsc_calc(p);
	isp_tile_matf_calc(p);	/* MATF: per-tile offset/num/len/stride (几何恒定, init 一次) */

	/* DRC per-frame 输入兜底 (Excel DRC sheet: sw_m1=18, sh_m1=14)。
	 * 首次 tuning_update 前的兜底，cache 在 pipe cfg.drc (per-frame) */
	ctx->pipe[pipe].cfg.drc.sw_m1 = 31;
	ctx->pipe[pipe].cfg.drc.sh_m1 = 35;

	/* AE per-frame 输入兜底 (Excel AE sheet D20-D23: ox=1, oy=5, numx_m1=33, numy_m1=29) */
	ctx->pipe[pipe].cfg.ae.nm_offsetx = 1;
	ctx->pipe[pipe].cfg.ae.nm_offsety = 5;
	ctx->pipe[pipe].cfg.ae.nm_numx_m1 = 33;
	ctx->pipe[pipe].cfg.ae.nm_numy_m1 = 29;

	/* LDCI per-frame 输入兜底 (Excel LDCI sheet): blk_num_h_full=62, v_full=34,
	 * histsample=7, pixel_align=4, roi=(200,230,300,200) */
	ctx->pipe[pipe].cfg.ldci.blk_num_h_fullimage = 62;
	ctx->pipe[pipe].cfg.ldci.blk_num_v_fullimage = 34;
	ctx->pipe[pipe].cfg.ldci.histsample_step = 7;
	ctx->pipe[pipe].cfg.ldci.pixel_align = 4;
	ctx->pipe[pipe].cfg.ldci.roi_x = 200;
	ctx->pipe[pipe].cfg.ldci.roi_y = 230;
	ctx->pipe[pipe].cfg.ldci.roi_w = 300;
	ctx->pipe[pipe].cfg.ldci.roi_h = 200;
	ctx->pipe[pipe].cfg.cnr_pre_scale_shift = 3;

	return 0;
}

static int cv190x_tile_update_calc(struct isp_ctx *ctx, struct tile_hw_param *p)
{
	u8 pipe = ctx->cfg_info.slot.pipe;

	vi_pr(VI_DBG, "tile_update_calc: pipe=%d tile_num=%d\n", pipe, p->tile_num);

	/* 重算随 per-frame tunable 变化的 calc — tunable 由 tuning_update 缓存到 pipe
	 * cfg (per-frame 输入); per-frame 共享输入从 ctx->pipe[pipe].cfg 取.
	 * top/dpcm/vi_sel_le 不随 tunable 变, 已由 cv190x_tile_calc 算好, 此处不重算. */
	isp_tile_drc_update(p, ctx->pipe[pipe].cfg.drc.sw_m1, ctx->pipe[pipe].cfg.drc.sh_m1);

	/* CNR: 从 ctx 读 pre_scale_shift，scale = 1 << shift */
	vi_pr(VI_DBG, "  CNR: scale=%d (shift=%d)\n", 1u << ctx->pipe[pipe].cfg.cnr_pre_scale_shift,
	      		ctx->pipe[pipe].cfg.cnr_pre_scale_shift);
	isp_tile_cnr_update(p, 1u << ctx->pipe[pipe].cfg.cnr_pre_scale_shift);

	/* LDCI: blk_num/histsample/roi from pipe cfg.ldci (tuning_update cached) */
	isp_tile_ldci_update(p,
			     ctx->pipe[pipe].cfg.ldci.blk_num_h_fullimage,
			     ctx->pipe[pipe].cfg.ldci.blk_num_v_fullimage,
			     ctx->pipe[pipe].cfg.ldci.histsample_step,
			     ctx->pipe[pipe].cfg.ldci.pixel_align,
			     ctx->pipe[pipe].cfg.ldci.roi_x,
			     ctx->pipe[pipe].cfg.ldci.roi_y,
			     ctx->pipe[pipe].cfg.ldci.roi_w,
			     ctx->pipe[pipe].cfg.ldci.roi_h);

	isp_tile_ae_calc(p,
			  ctx->pipe[pipe].cfg.ae.nm_offsetx,
			  ctx->pipe[pipe].cfg.ae.nm_offsety,
			  ctx->pipe[pipe].cfg.ae.nm_numx_m1,
			  ctx->pipe[pipe].cfg.ae.nm_numy_m1);
	isp_tile_af_calc(p,
			 ctx->pipe[pipe].cfg.af.offset_x,
			 ctx->pipe[pipe].cfg.af.offset_y,
			 ctx->pipe[pipe].cfg.af.block_num_x,
			 ctx->pipe[pipe].cfg.af.block_num_y);
	return 0;
}

/* tile mode 分辨率 gate：与 cv190x_tile_init 判据一致，纯函数无依赖。
 * 供 vi_csi_start_streaming 在 FE DMA 首配前置位 is_tile_en，
 * 使 ispblk_dma_* 的 CSIx_BDG0 case 能走 tile 分支算正确 stride/seglen。*/
int vi_tile_is_tile_res(u32 w, u32 h)
{
	return (w > 1088 && (h == 1080 || h == 1296));
}

static int cv190x_tile_init(struct isp_ctx *ctx, u8 pipe)
{
	struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
	bool tile_mode = vi_tile_is_tile_res(ctx->pipe[pipe].cfg.crop.w,
					     ctx->pipe[pipe].cfg.crop.h);

	cv190x_af_cfg_default(ctx, pipe, tile_mode);

	/* gate: is_tile_en 已由 vi_csi_start_streaming 据 FE geom.crop 置位。
	 * 非则 tile_init skip——保持 hw_param 清零，BE 侧 post_update_setting 不走 tile。*/
	if (!tile_mode) {
		vi_pr(VI_INFO, "pipe_%d tile_init: skip (is_tile_en=0)\n", pipe);
		return 0;
	}

	vi_pr(VI_INFO, "tile_init: pipe=%d %dx%d tile_num=8 gb=128x64 base=320\n",
	      pipe, ctx->cfg_info.img.w, ctx->cfg_info.img.h);

	osal_memset(tp, 0, sizeof(*tp));
	tp->tile_num         = 8;
	tp->img_width        = ctx->pipe[pipe].cfg.crop.w;
	tp->img_height       = ctx->pipe[pipe].cfg.crop.h;
	tp->img_w_guard_band = 128;
	tp->img_h_guard_band = 64;
	tp->tile_height_base = 320;

	cv190x_tile_calc(ctx, tp);
	ctx->pipe[pipe].tile_idx = 0;
	return 1;
}

const struct tile_ops cv190x_tile_ops = {
	.calc           = cv190x_tile_calc,
	.update_calc    = cv190x_tile_update_calc,
	.tile_init      = cv190x_tile_init,
};
