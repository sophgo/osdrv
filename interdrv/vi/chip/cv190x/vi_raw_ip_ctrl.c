#include "vi_reg.h"
#include "vi_raw_ip_ctrl.h"
#include "vi_subsys_ctrl.h"
#include "inc/vi_params.h"

/*******************************************************************************
 *	RAW IPs config
 ******************************************************************************/
void ispblk_blc_dg_wb_config(struct isp_ctx *ctx, enum isp_blk_id_t blk_id, bool enable)
{
	uintptr_t blc_db_wb = ctx->phys_regs[blk_id];
	union reg_blc_dg_wb_base_config base_config;

	base_config.raw = ISP_RD_REG(blc_db_wb, reg_blc_dg_wb_t, base_config);
	base_config.bits.blc_le_enable = enable;
	base_config.bits.wbg_le_enable = enable;

	ISP_WR_BITS(blc_db_wb, reg_blc_dg_wb_t, auto_cg_en, hw_auto_cg_en, 1);
	ISP_WR_REG(blc_db_wb, reg_blc_dg_wb_t, base_config, base_config.raw);
}


/**
 * ispblk_dpc_set_static - set defect pixels for static dpc.
 *
 * @param ctx: global settings
 * @param offset: mem-offset for 4k tile
 * @param bps: array of defect pixels. [23:12]-row, [11:0]-col.
 * @param count: number of defect pixels.
 */

void ispblk_dpc_set_static(struct isp_ctx *ctx, enum isp_raw_path_e path,
			     u16 offset, u32 *bps, u16 count)
{
#ifdef TODO_VI
	uintptr_t dpc = ctx->phys_regs[ISP_BLK_ID_DPC];
	u16 i = 0;

	ISP_WR_BITS(dpc, reg_isp_dpc_t, dpc_17, dpc_mem_prog_mode, 1);

	ISP_WR_REG(dpc, reg_isp_dpc_t, dpc_mem_st_addr, 0x80000000 | offset);

	for (i = 0; (i < count) && (i < 4096); ++i)
		ISP_WR_REG(dpc, reg_isp_dpc_t, dpc_mem_w0, 0x80000000 | *(bps + i));

	// write 1 3-fff-fff to end
	ISP_WR_REG(dpc, reg_isp_dpc_t, dpc_mem_w0, 0x83ffffff);
	ISP_WR_BITS(dpc, reg_isp_dpc_t, dpc_17, dpc_mem_prog_mode, 0);
#endif
}

void ispblk_dpc_config(struct isp_ctx *ctx, bool enable, u8 test_case)
{
	uintptr_t dpc = ctx->phys_regs[ISP_BLK_ID_DPC];
	union reg_isp_dpc_base_config base_config;

	base_config.raw = ISP_RD_REG(dpc, reg_isp_dpc_t, base_config);
	base_config.bits.dpc_enable = enable;
	base_config.bits.ge_enable = enable;
	base_config.bits.spc_enable = enable;
	ISP_WR_REG(dpc, reg_isp_dpc_t, base_config, base_config.raw);

	if (test_case == 1) { // test static dpc
		base_config.raw = ISP_RD_REG(dpc, reg_isp_dpc_t, base_config);
		base_config.bits.dpc_enable = 0;
		base_config.bits.spc_enable = 1;
		ISP_WR_REG(dpc, reg_isp_dpc_t, base_config, base_config.raw);
	} else if (test_case == 2) { // test dynamic dpc
		base_config.raw = ISP_RD_REG(dpc, reg_isp_dpc_t, base_config);
		base_config.bits.dpc_enable = 1;
		base_config.bits.spc_enable = 0;
		ISP_WR_REG(dpc, reg_isp_dpc_t, base_config, base_config.raw);
	}

	ISP_WR_BITS(dpc, reg_isp_dpc_t, auto_cg_en, hw_auto_cg_en, 1);
}

void ispblk_af_enable(struct isp_ctx *ctx, bool enable)
{
	uintptr_t sts = ctx->phys_regs[ISP_BLK_ID_AF];

	ISP_WR_BITS(sts, reg_isp_af_t, kickoff, af_enable, enable);
	ISP_WR_BITS(sts, reg_isp_af_t, dmi_enable, dmi_enable, enable);
	ISP_WR_BITS(sts, reg_isp_af_t, enables, af_horizon_0_enable, enable);
	ISP_WR_BITS(sts, reg_isp_af_t, enables, af_horizon_1_enable, enable);
	ISP_WR_BITS(sts, reg_isp_af_t, enables, af_vertical_0_enable, enable);
	ISP_WR_BITS(sts, reg_isp_af_t, enables, af_hlc_enable, 1);
	ISP_WR_REG(sts, reg_isp_af_t, bypass, !enable);
}

void ispblk_af_update(struct isp_ctx *ctx)
{
	uintptr_t sts = ctx->phys_regs[ISP_BLK_ID_AF];
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_isp_af_af_kickoff kickoff;

	/* 读寄存器 enable 状态，disabled 则 skip */
	kickoff.raw = ISP_RD_REG(sts, reg_isp_af_t, kickoff);
	if (!kickoff.bits.af_enable)
		return;

	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_af_tile_cfg *c = &tp->tile[idx].af;

		ISP_WR_REG(sts, reg_isp_af_t, block_num_x,  c->block_num_x.raw);
		ISP_WR_REG(sts, reg_isp_af_t, block_num_y,  c->block_num_y.raw);
		ISP_WR_REG(sts, reg_isp_af_t, block_width,  c->block_w.raw);
		ISP_WR_REG(sts, reg_isp_af_t, block_height, c->block_h.raw);
		ISP_WR_REG(sts, reg_isp_af_t, offset_x,     c->offset_x.raw);
		ISP_WR_BITS(sts, reg_isp_af_t, offset_x, af_offset_x, c->offset_x.bits.af_offset_x);
		vi_pr(VI_DBG, "  T%d: AF bw=%d bh=%d nx=%d ny=%d ox=%d oy=%d wo=%d\n",
		      idx, c->block_w.raw, c->block_h.raw,
		      c->block_num_x.raw, c->block_num_y.raw,
		      c->offset_x.bits.af_offset_x, c->offset_x.bits.af_offset_y,
		      c->dma.offset);
	} else {
		int numx = 17, numy = 15;

		ISP_WR_BITS(sts, reg_isp_af_t, offset_x, af_offset_x, 0x8);
		ISP_WR_BITS(sts, reg_isp_af_t, offset_x, af_offset_y, 0x2);
		ISP_WR_REG(sts, reg_isp_af_t, block_width, (ctx->cfg_info.img.w - 16) / numx);
		ISP_WR_REG(sts, reg_isp_af_t, block_height, (ctx->cfg_info.img.h - 4) / numy);
		ISP_WR_REG(sts, reg_isp_af_t, block_num_x, 17);
		ISP_WR_REG(sts, reg_isp_af_t, block_num_y, 15);

		vi_pr(VI_DBG, "  NT: AF in numx=17 numy=15 img=%dx%d bw=%d bh=%d ofst_x=8 ofst_y=2\n",
		      ctx->cfg_info.img.w, ctx->cfg_info.img.h,
		      (ctx->cfg_info.img.w - 16) / numx, (ctx->cfg_info.img.h - 4) / numy);
	}

	ISP_WR_REG(sts, reg_isp_af_t, image_width, ctx->cfg_info.img.w - 1);
	ISP_WR_BITS(sts, reg_isp_af_t, mxn_image_width_m1, af_mxn_image_width, ctx->cfg_info.img.w - 1);
	ISP_WR_BITS(sts, reg_isp_af_t, mxn_image_width_m1, af_mxn_image_height, ctx->cfg_info.img.h - 1);
}

void ispblk_af_config(struct isp_ctx *ctx, bool enable)
{
	ispblk_af_enable(ctx, enable);
	if (!enable)
		return;
	ispblk_af_update(ctx);
}

void ispblk_aehist_update(struct isp_ctx *ctx)
{
	uintptr_t ae = ctx->phys_regs[ISP_BLK_ID_AE];
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_isp_ae_hist_ae_enable_le en;

	/* 读寄存器 enable 状态（ae_enable_le），disabled 则 skip */
	en.raw = ISP_RD_REG(ae, reg_isp_ae_hist_t, ae_enable_le);
	if (!en.bits.ae_enable_le)
		return;

	/* tile mode: per-tile AE hist shadow
	 * Excel AE 8tile (sheet18) R19-R25:
	 *   reg_tile_mode / sts_ae0_offsetx/y / sts_ae0_numxm1/numym1 / sts_ae0_width/height
	 * DMA base addr (R27/R29) 由 post_sts_update per-tile 写，此处不重复. */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_ae_tile_cfg *c = &tp->tile[idx].ae;

		ISP_WR_REG(ae, reg_isp_ae_hist_t, tile_mode,    c->tile_mode.raw);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae_offsetx, c->offsetx.raw);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae_offsety, c->offsety.raw);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae_numxm1,  c->numx_m1.raw);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae_numym1,  c->numy_m1.raw);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae_width,   c->blk_w.raw);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae_height,  c->blk_h.raw);

		vi_pr(VI_DBG, "  T%d: AE ox=%d oy=%d nxm=%d nym=%d bw=%d bh=%d tm=%d wo=%d\n",
		      idx,
		      c->offsetx.bits.sts_ae0_offsetx, c->offsety.bits.sts_ae0_offsety,
		      c->numx_m1.raw, c->numy_m1.raw,
		      c->blk_w.raw, c->blk_h.raw,
		      c->tile_mode.bits.tile_mode, c->blk_dma.offset);
	} else {
		/* 非 tile：从 per-frame 输入 cfg.ae.nm_* + img.w/h 按 Excel AE sheet D 列
		 * (Normal Mode 全图处理) 算。tun_cfg 不写几何，update_setting 是非 tile
		 * 几何唯一写入者。无 tuning 时用 cv190x_tile_calc 兜底默认 (1/5/33/29)。 */
		struct isp_ae_frame_cfg *f = &ctx->pipe[pipe].cfg.ae;
		u32 nm_nx = f->nm_numx_m1 + 1, nm_ny = f->nm_numy_m1 + 1;

		ISP_WR_BITS(ae, reg_isp_ae_hist_t, tile_mode,    tile_mode, 0);	/* D19 */
		ISP_WR_BITS(ae, reg_isp_ae_hist_t, sts_ae_offsetx, sts_ae0_offsetx, f->nm_offsetx);	/* D20 */
		ISP_WR_BITS(ae, reg_isp_ae_hist_t, sts_ae_offsety, sts_ae0_offsety, f->nm_offsety);	/* D21 */
		ISP_WR_BITS(ae, reg_isp_ae_hist_t, sts_ae_numxm1,  sts_ae0_numxm1, f->nm_numx_m1);	/* D22 */
		ISP_WR_BITS(ae, reg_isp_ae_hist_t, sts_ae_numym1,  sts_ae0_numym1, f->nm_numy_m1);	/* D23 */
		/* D24/D25: blk_w/h = (img - offset) / num (与 isp_tile_ae_calc 一致) */
		ISP_WR_BITS(ae, reg_isp_ae_hist_t, sts_ae_width,   sts_ae0_width,
			    (ctx->cfg_info.img.w - f->nm_offsetx) / nm_nx);
		ISP_WR_BITS(ae, reg_isp_ae_hist_t, sts_ae_height,  sts_ae0_height,
			    (ctx->cfg_info.img.h - f->nm_offsety) / nm_ny);

		vi_pr(VI_DBG, "  NT: AE in nm_ox=%d nm_oy=%d numx_m1=%d numy_m1=%d blk_w=%d blk_h=%d\n",
		      f->nm_offsetx, f->nm_offsety, f->nm_numx_m1, f->nm_numy_m1,
		      (ctx->cfg_info.img.w - f->nm_offsetx) / nm_nx,
		      (ctx->cfg_info.img.h - f->nm_offsety) / nm_ny);
	}
}

void ispblk_aehist_enable(struct isp_ctx *ctx, bool enable)
{
	uintptr_t ae = ctx->phys_regs[ISP_BLK_ID_AE];
	union reg_isp_ae_hist_sts_ae0_hist_enable ae_enable;

	ae_enable.raw = ISP_RD_REG(ae, reg_isp_ae_hist_t, sts_ae0_hist_enable);
	ae_enable.bits.sts_ae0_hist_enable	= enable;
	ae_enable.bits.ae_algo_enable	= enable;
	ISP_WR_REG(ae, reg_isp_ae_hist_t, sts_ae0_hist_enable, ae_enable.raw);

	ISP_WR_BITS(ae, reg_isp_ae_hist_t, ae_enable_le, ae_enable_le, enable);
	ISP_WR_BITS(ae, reg_isp_ae_hist_t, hw_auto_cg_en, hw_auto_cg_en, 1);
}

void ispblk_aehist_config(struct isp_ctx *ctx, bool enable)
{
	ispblk_aehist_enable(ctx, enable);
	if (!enable)
		return;
	ispblk_aehist_update(ctx);
}

void ispblk_bnr_config(struct isp_ctx *ctx, bool enable)
{
	uintptr_t bnr = ctx->phys_regs[ISP_BLK_ID_BNR];

	ISP_WR_BITS(bnr, reg_bnr_t, bnr_00, hw_auto_cg_en, 1);
	ISP_WR_BITS(bnr, reg_bnr_t, bnr_00, u1_bnr_enable, enable);
}

void ispblk_lscr_enable(struct isp_ctx *ctx, bool enable)
{
	uintptr_t lscr = ctx->phys_regs[ISP_BLK_ID_LSCR];
	union reg_isp_lscr_sc_wrap_1 wrap1;

	wrap1.raw = ISP_RD_REG(lscr, reg_isp_lscr_t, sc_wrap_1);
	wrap1.bits.lscr_enable = enable;
	wrap1.bits.blc_enable = enable;

	ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_1, wrap1.raw);

	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, bypass, !enable);
	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, hw_auto_cg_en, enable);
}

void ispblk_lscr_update(struct isp_ctx *ctx)
{
	uintptr_t lscr = ctx->phys_regs[ISP_BLK_ID_LSCR];
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_isp_lscr_sc_wrap_1 wrap1;
	u8 bayer_fmt = ctx->pipe[pipe].cfg.rgb_color_mode;

	/* 读寄存器 enable 状态（lscr_enable），disabled 则 skip */
	wrap1.raw = ISP_RD_REG(lscr, reg_isp_lscr_t, sc_wrap_1);
	if (!wrap1.bits.lscr_enable)
		return;

	/* tile mode: per-tile LSCR shadow（不写 LUT） */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_lscr_tile_cfg *c = &tp->tile[idx].lscr;

		ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_3, c->wrap_3.raw);
		ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_27, c->wrap_27.raw);
		ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_28, c->wrap_28.raw);
		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_25, llsc_tile_num, c->tile_num_reg);

		vi_pr(VI_DBG, "  T%d: LSCR tn=%d il=%d gw=%d vy=%d cx=%d cy=%d lr=%d/%d ud=%d/%d tnr=%d\n",
		      idx, ctx->pipe[pipe].hw_param.tile_num,
		      ctx->pipe[pipe].hw_param.is_left[idx],
		      ctx->pipe[pipe].hw_param.img_w_guard_band,
		      ctx->pipe[pipe].hw_param.row_y[idx] - ctx->pipe[pipe].hw_param.overlap_top[idx],
		      c->wrap_3.bits.lscr_centerx, c->wrap_3.bits.lscr_centery,
		      c->wrap_27.bits.llsc_tile_left_guard_band,
		      c->wrap_27.bits.llsc_tile_right_guard_band,
		      c->wrap_28.bits.llsc_tile_up_guard_band,
		      c->wrap_28.bits.llsc_tile_down_guard_band,
		      c->tile_num_reg);
	} else {
		union reg_isp_lscr_sc_wrap_3 wrap3;
		union reg_isp_lscr_sc_wrap_27 wrap27;
		union reg_isp_lscr_sc_wrap_28 wrap28;

		/* 非 tile：tile 专属寄存器的退化值（Excel llsc 8tile D 列）
		 *   centerx = full_img_width/2, centery = full_img_height/2
		 *   llsc_tile_num = 0, 四向 guard band = 0 */
		wrap3.raw = 0;
		wrap3.bits.lscr_centerx = ctx->cfg_info.img.w / 2;
		wrap3.bits.lscr_centery = ctx->cfg_info.img.h / 2;
		ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_3, wrap3.raw);

		wrap27.raw = 0;
		ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_27, wrap27.raw);

		wrap28.raw = 0;
		ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_28, wrap28.raw);

		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_25, llsc_tile_num, 0);

		vi_pr(VI_DBG, "  NT: LSCR in img=%dx%d bayer=%d cx=%d cy=%d\n",
		      ctx->cfg_info.img.w, ctx->cfg_info.img.h,
		      ctx->pipe[pipe].cfg.rgb_color_mode,
		      ctx->cfg_info.img.w / 2, ctx->cfg_info.img.h / 2);
	}

	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, lsc_bayer_starting, bayer_fmt);
	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, hw_auto_cg_en, 1);
	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, shdw_update_1t, 1);
	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, trig_str_1t, 1);
}

void ispblk_clsc_update(struct isp_ctx *ctx)
{
	uintptr_t lsc = ctx->phys_regs[ISP_BLK_ID_LSC];
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_isp_lsc_sc_wrap_0 wrap0;
	struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;

	/* 读寄存器 enable 状态（lsc_enable），disabled 则 skip */
	wrap0.raw = ISP_RD_REG(lsc, reg_isp_lsc_t, sc_wrap_0);
	if (!wrap0.bits.lsc_enable)
		return;

	/* tile mode: per-tile CLSC shadow
	 * Excel clsc 8tile (sheet16) R27/R28: reg_lsc_imgx0/imgy0 per-tile;
	 * R6/R7: reg_lsc_xstep/ystep global (per-frame, 所有 tile 共享).
	 * reg_lsc_starting/ending_blk 已由 ispblk_rawtop_config 写 raw_top0. */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_clsc_tile_cfg *c = &tp->tile[idx].clsc;

		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_5, lsc_imgx0, c->imgx0);
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_6, lsc_imgy0, c->imgy0);
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_7, lsc_xstep, tp->global.clsc_xstep);
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_7, lsc_ystep, tp->global.clsc_ystep);

		vi_pr(VI_DBG, "  T%d: CLSC il=%d gw=%d vy=%d x0=%d y0=%d xs=%d ys=%d bs=%d be=%d\n",
		      idx,
		      tp->is_left[idx], tp->img_w_guard_band,
		      tp->row_y[idx] - tp->overlap_top[idx],
		      c->imgx0, c->imgy0,
		      tp->global.clsc_xstep, tp->global.clsc_ystep,
		      c->blk_start, c->blk_end);
	} else {
		/* 非 tile：参考 cv184x ispblk_clsc_config 算法 (mesh_num=37)。
		 * tile_init 非 tile 不跑，global.clsc_* 未算，此处从 img.w/h 自算。 */
		u32 mesh_num = 37;
		u32 inner_blk = mesh_num - 1 - 2;	/* 34 */
		u32 outer_blk = inner_blk + 2;		/* 36 */
		u32 W = ctx->cfg_info.img.w, H = ctx->cfg_info.img.h;
		u32 mesh_x_unit = (inner_blk * (1u << 15)) / W;
		u32 mesh_y_unit = (inner_blk * (1u << 15)) / H;
		u32 xstep = mesh_x_unit + 1;
		u32 ystep = mesh_y_unit + 1;
		u32 img_w_mesh = W * xstep;
		u32 img_h_mesh = H * ystep;
		u32 imgx0 = (outer_blk * (1u << 15) - img_w_mesh) / 2;
		u32 imgy0 = (outer_blk * (1u << 15) - img_h_mesh) / 2;

		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_5, lsc_imgx0, imgx0);
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_6, lsc_imgy0, imgy0);
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_7, lsc_xstep, xstep);
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_7, lsc_ystep, ystep);

		vi_pr(VI_DBG, "  NT: CLSC in mesh=37 img=%dx%d inner=%d outer=%d xstep=%d ystep=%d imgx0=%d imgy0=%d\n",
		      W, H, inner_blk, outer_blk, xstep, ystep, imgx0, imgy0);
	}

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, hw_auto_cg_en, 1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_1, shdw_update_1t, 1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, trig_str_1t, 1);
}

void ispblk_clsc_config(struct isp_ctx *ctx, bool en)
{
	uintptr_t lsc = ctx->phys_regs[ISP_BLK_ID_LSC];
	int pipe = ctx->cfg_info.slot.pipe;

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, hw_auto_cg_en, 1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, lsc_bayer_starting,
		    ctx->pipe[pipe].cfg.rgb_color_mode);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, lsc_enable, en);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_11, dma_enable_lsc, en);

	if (en)
		ispblk_clsc_update(ctx);

	vi_pr(VI_DBG, "clsc config: en=%d (centralized LSC)\n", en);
}

void ispblk_clsc_dma_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num,
			    uint64_t buf_addr)
{
	uintptr_t lsc = ctx->phys_regs[ISP_BLK_ID_LSC];

	(void)raw_num;

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_11, lsc_dma_addr_high8,
		    (buf_addr >> 32) & 0xFFFFFFFF);
	ISP_WR_REG(lsc, reg_isp_lsc_t, sc_wrap_12, (buf_addr & 0xFFFFFFFF));

	vi_pr(VI_DBG, "clsc dma config: addr=0x%llx (centralized LSC)\n", buf_addr);
}

void ispblk_lscr_config(struct isp_ctx *ctx, bool enable, const u16 *data, u32 size)
{
	ispblk_lscr_enable(ctx, enable);
	if (!enable)
		return;
	ispblk_lscr_update(ctx);

	/* LUT 仅在非 tile 模式且 init 时加载 */
	{
		int pipe = ctx->cfg_info.slot.pipe;

		if (ctx->pipe[pipe].hw_param.tile_num <= 1) {
			uintptr_t lscr = ctx->phys_regs[ISP_BLK_ID_LSCR];
			uintptr_t addr = lscr + _OFST(reg_isp_lscr_t, sc_wrap_6);
			uint32_t val = 0;

			REG_ARRAY_UPDATE2_SIZE(addr, data, size);
		}
	}
}

void ispblk_drc_enable(struct isp_ctx *ctx, bool enable)
{
	uintptr_t drc = ctx->phys_regs[ISP_BLK_ID_DRC];

	ISP_WR_BITS(drc, reg_drc_t, drc_ctrl, drc_en, enable);
}

void ispblk_drc_update(struct isp_ctx *ctx)
{
	uintptr_t drc = ctx->phys_regs[ISP_BLK_ID_DRC];
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_drc_drc_ctrl ctrl;

	/* 读寄存器 enable 状态，disabled 则 skip */
	ctrl.raw = ISP_RD_REG(drc, reg_drc_t, drc_ctrl);
	if (!ctrl.bits.drc_en)
		return;

	/* tile mode: 写 per-tile DRC shadow 值 */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_drc_tile_cfg *c = &tp->tile[idx].drc;

		/* drc_ctrl tile enable 位 (v1.6 R46/41/72/77 均=1): tile mode 下
		 * crop/insert/scale_dn_crop/scale_up_crop 必须打开, 否则 tile 拼接错位。
		 * bayer_type (v1.6 R93): 左tile=reg_img_bayerid; 右tile insert 点数为奇
		 *   则取 bayerid_nxt(bit0翻转), 偶则 bayerid。reg_img_bayerid=rgb_color_mode。
		 * RMW 保留 tuning 设的 drc_en/tc_en/simg_lpf/intensity/strength。
		 * (poly_crop_en/rdma_poly_crop_en 打包在 poly_crop_w/rdma_poly_crop bit31,
		 *  由 tile_calc 已设; 此处补 drc_ctrl 内的 crop/insert en + bayer_type) */
		{
			u8 bayerid = ctx->pipe[pipe].cfg.rgb_color_mode;
			u8 btype = c->bayer_flip ? (bayerid ^ 1u) : bayerid;

			ctrl.bits.crop_en = c->crop_en;
			ctrl.bits.insert_en = c->insert_en;
			ctrl.bits.scale_dn_crop_en = c->scale_dn_crop_en;
			ctrl.bits.scale_up_crop_en = c->scale_up_crop_en;
			ctrl.bits.bayer_type = btype;
			ISP_WR_REG(drc, reg_drc_t, drc_ctrl, ctrl.raw);
		}

		ISP_WR_REG(drc, reg_drc_t, simg_size,      c->simg_size.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_size_rcp,   c->simg_size_rcp.raw);
		ISP_WR_REG(drc, reg_drc_t, fimg_size,       c->fimg_size.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_num,        c->simg_num.raw);
		ISP_WR_REG(drc, reg_drc_t, rdma_poly_crop,  c->rdma_poly_crop.raw);
		ISP_WR_REG(drc, reg_drc_t, poly_crop_w,     c->poly_crop_w.raw);
		ISP_WR_REG(drc, reg_drc_t, tile_full_image, c->tile_full_image.raw);
		ISP_WR_REG(drc, reg_drc_t, out_crop_w,      c->out_crop_w.raw);
		ISP_WR_REG(drc, reg_drc_t, out_crop_h,      c->out_crop_h.raw);
		ISP_WR_REG(drc, reg_drc_t, src_insert_w,    c->src_insert_w.raw);
		ISP_WR_REG(drc, reg_drc_t, src_insert_h,    c->src_insert_h.raw);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_v_up,  c->addr_ofst_v_up.raw);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_v_down, c->addr_ofst_v_down.raw);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_h_up,  c->addr_ofst_h_up.raw);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_h_down, c->addr_ofst_h_down.raw);
		ISP_WR_REG(drc, reg_drc_t, scale_down_crop_w, c->scale_dn_crop_w.raw);
		ISP_WR_REG(drc, reg_drc_t, scale_down_crop_h, c->scale_dn_crop_h.raw);
		ISP_WR_REG(drc, reg_drc_t, scale_up_crop_w, c->scale_up_crop_w.raw);
		ISP_WR_REG(drc, reg_drc_t, scale_up_crop_h, c->scale_up_crop_h.raw);
		ISP_WR_REG(drc, reg_drc_t, scale_up_offset, c->scale_up_offset.raw);
		ISP_WR_REG(drc, reg_drc_t, tile_mode,       c->tile_mode.raw);
		ISP_WR_REG(drc, reg_drc_t, img_y_start_end, c->img_y_start_end.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_y_start_end, c->simg_y_start_end.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_pxl_num_rcp_00, c->simg_pxl_rcp_00.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_pxl_num_rcp_01, c->simg_pxl_rcp_01.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_pxl_num_rcp_10, c->simg_pxl_rcp_10.raw);
		ISP_WR_REG(drc, reg_drc_t, simg_pxl_num_rcp_11, c->simg_pxl_rcp_11.raw);

		/* bnum (v1.6 R30): 一行 poly 字节数 = (poly_crop_w_end-w_start+1)*8,
		 * 与 WDMA seglen 同义 (c->wdma.len)。硬件默认 128 恰等标准值, 但
		 * subimg 变化时须随 poly 宽度更新, 显式写避免依赖 reset 默认。 */
		ISP_WR_BITS(drc, reg_drc_t, bcnt, bnum, c->wdma.len);

		vi_pr(VI_DBG, "  T%d: DRC sw=%d sh=%d sx=%d sy=%d tmw=%d tmh=%d pe=%d vu=%d vd=%d wo=%d ro=%d\n",
		      idx,
		      ctx->pipe[pipe].cfg.drc.sw_m1, ctx->pipe[pipe].cfg.drc.sh_m1,
		      c->simg_num.bits.simg_x_num_m1, c->simg_num.bits.simg_y_num_m1,
		      c->tile_full_image.bits.tm_fimg_w, c->tile_full_image.bits.tm_fimg_h,
		      c->poly_crop_w.bits.poly_crop_h_end,
		      c->addr_ofst_v_up.bits.addr_ofst_v_up,
		      c->addr_ofst_v_down.bits.addr_ofst_v_down,
		      c->wdma.offset, c->rdma.offset);
	} else {
		/* 非 tile：从 per-frame 输入 ctx->pipe[pipe].cfg.drc.sw_m1/sh_m1（tuning cache，
		 * cv190x_tile_calc 兜底默认 18/14）+ img.w/h 按全图公式算全 26 寄存器。
		 * tile 专属寄存器填退化值（tile_mode=0, crop/insert=全图, addr_ofst=0）。
		 * tun_cfg 不再写几何，update_setting 是非 tile 几何唯一写入者。 */
		u32 sw_m1 = ctx->pipe[pipe].cfg.drc.sw_m1;
		u32 sh_m1 = ctx->pipe[pipe].cfg.drc.sh_m1;
		u32 sw = sw_m1 + 1, sh = sh_m1 + 1;
		u32 W = ctx->cfg_info.img.w, H = ctx->cfg_info.img.h;
		u32 subimg_x = W / sw, subimg_y = H / sh;
		u32 ratio_h = (W * 64) / sw, ratio_v = (H * 64) / sh;
		u32 tm_fimg_w = sw * subimg_x - 1, tm_fimg_h = sh * subimg_y - 1;
		union reg_drc_simg_num simg_num;
		union reg_drc_simg_size simg_size;
		union reg_drc_simg_size_rcp simg_size_rcp;
		union reg_drc_fimg_size fimg_size;
		union reg_drc_tile_full_image tile_full_image;
		union reg_drc_rdma_poly_crop rdma_poly_crop;
		union reg_drc_poly_crop_w poly_crop_w;
		union reg_drc_out_crop_w out_crop_w;
		union reg_drc_out_crop_h out_crop_h;
		union reg_drc_src_insert_w src_insert_w;
		union reg_drc_src_insert_h src_insert_h;
		union reg_drc_scale_down_crop_w scale_dn_crop_w;
		union reg_drc_scale_down_crop_h scale_dn_crop_h;
		union reg_drc_scale_up_crop_w scale_up_crop_w;
		union reg_drc_scale_up_crop_h scale_up_crop_h;
		union reg_drc_scale_up_offset scale_up_offset;
		union reg_drc_img_y_start_end img_y_start_end;
		union reg_drc_simg_y_start_end simg_y_start_end;

		/* drc_ctrl: 非 tile 显式清 tile 边界 enable = 0, 防止 tile→非 tile
		 * 切换时 crop/insert/scale 残留 (=1) 导致非 tile 错做 tile 拼接。
		 * bayer_type: insert_w_start=0 (偶) → =rgb_color_mode (v1.6 R93 公式,
		 *   非 tile 无 bit0 翻转), 同时复位 tile 右tile (bayerid^1) 泄漏值。
		 * RMW 保留 tuning 设的 drc_en/tc_en/simg_lpf/intensity/strength。 */
		ctrl.bits.crop_en = 0;
		ctrl.bits.insert_en = 0;
		ctrl.bits.scale_dn_crop_en = 0;
		ctrl.bits.scale_up_crop_en = 0;
		ctrl.bits.bayer_type = ctx->pipe[pipe].cfg.rgb_color_mode;
		ISP_WR_REG(drc, reg_drc_t, drc_ctrl, ctrl.raw);

		simg_num.raw = 0;
		simg_num.bits.simg_x_num_m1 = sw_m1;
		simg_num.bits.simg_y_num_m1 = sh_m1;
		simg_num.bits.tm_simg_x_num_m1 = sw_m1;
		simg_num.bits.tm_simg_y_num_m1 = sh_m1;
		ISP_WR_REG(drc, reg_drc_t, simg_num, simg_num.raw);

		simg_size.raw = 0;
		simg_size.bits.ratio_h = ratio_h;
		simg_size.bits.ratio_v = ratio_v;
		ISP_WR_REG(drc, reg_drc_t, simg_size, simg_size.raw);

		simg_size_rcp.raw = 0;
		simg_size_rcp.bits.ratio_h_rcp = (sw * 65536) / W;
		simg_size_rcp.bits.ratio_v_rcp = (sh * 65536) / H;
		ISP_WR_REG(drc, reg_drc_t, simg_size_rcp, simg_size_rcp.raw);

		fimg_size.raw = 0;
		fimg_size.bits.fimg_w_m1 = W - 1;
		fimg_size.bits.fimg_h_m1 = H - 1;
		ISP_WR_REG(drc, reg_drc_t, fimg_size, fimg_size.raw);

		tile_full_image.raw = 0;
		tile_full_image.bits.tm_fimg_w = tm_fimg_w;
		tile_full_image.bits.tm_fimg_h = tm_fimg_h;
		ISP_WR_REG(drc, reg_drc_t, tile_full_image, tile_full_image.raw);

		ISP_WR_BITS(drc, reg_drc_t, tile_mode, tm, 0);

		rdma_poly_crop.raw = 0;
		rdma_poly_crop.bits.rdma_poly_crop_w_start = 0;
		rdma_poly_crop.bits.rdma_poly_crop_w_end = sw_m1;
		rdma_poly_crop.bits.rdma_poly_crop_h_start = 0;
		rdma_poly_crop.bits.rdma_poly_crop_h_end = sh_m1;
		rdma_poly_crop.bits.rdma_poly_crop_en = 1;
		ISP_WR_REG(drc, reg_drc_t, rdma_poly_crop, rdma_poly_crop.raw);

		poly_crop_w.raw = 0;
		poly_crop_w.bits.poly_crop_w_start = 0;
		poly_crop_w.bits.poly_crop_w_end = sw / 2 - 1;
		poly_crop_w.bits.poly_crop_h_start = 0;
		poly_crop_w.bits.poly_crop_h_end = sh_m1;
		poly_crop_w.bits.poly_crop_en = 1;
		ISP_WR_REG(drc, reg_drc_t, poly_crop_w, poly_crop_w.raw);

		out_crop_w.raw = 0;
		out_crop_w.bits.crop_w_start = 0;
		out_crop_w.bits.crop_w_end = W - 1;
		ISP_WR_REG(drc, reg_drc_t, out_crop_w, out_crop_w.raw);

		out_crop_h.raw = 0;
		out_crop_h.bits.crop_h_start = 0;
		out_crop_h.bits.crop_h_end = H - 1;
		ISP_WR_REG(drc, reg_drc_t, out_crop_h, out_crop_h.raw);

		src_insert_w.raw = 0;
		src_insert_w.bits.insert_w_start = 0;
		src_insert_w.bits.insert_w_end = W - 1;
		ISP_WR_REG(drc, reg_drc_t, src_insert_w, src_insert_w.raw);

		src_insert_h.raw = 0;
		src_insert_h.bits.insert_h_start = 0;
		src_insert_h.bits.insert_h_end = H - 1;
		ISP_WR_REG(drc, reg_drc_t, src_insert_h, src_insert_h.raw);

		ISP_WR_REG(drc, reg_drc_t, addr_ofst_v_up, 0);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_v_down, 0);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_h_up, 0);
		ISP_WR_REG(drc, reg_drc_t, addr_ofst_h_down, 0);

		scale_dn_crop_w.raw = 0;
		scale_dn_crop_w.bits.scale_dn_crop_w_start = 0;
		scale_dn_crop_w.bits.scale_dn_crop_w_end = tm_fimg_w;
		ISP_WR_REG(drc, reg_drc_t, scale_down_crop_w, scale_dn_crop_w.raw);

		scale_dn_crop_h.raw = 0;
		scale_dn_crop_h.bits.scale_dn_crop_h_start = 0;
		scale_dn_crop_h.bits.scale_dn_crop_h_end = tm_fimg_h;
		ISP_WR_REG(drc, reg_drc_t, scale_down_crop_h, scale_dn_crop_h.raw);

		scale_up_crop_w.raw = 0;
		scale_up_crop_w.bits.scale_up_crop_w_start = 0;
		scale_up_crop_w.bits.scale_up_crop_w_end = tm_fimg_w;
		ISP_WR_REG(drc, reg_drc_t, scale_up_crop_w, scale_up_crop_w.raw);

		scale_up_crop_h.raw = 0;
		scale_up_crop_h.bits.scale_up_crop_h_start = 0;
		scale_up_crop_h.bits.scale_up_crop_h_end = H - 1;
		ISP_WR_REG(drc, reg_drc_t, scale_up_crop_h, scale_up_crop_h.raw);

		scale_up_offset.raw = 0;
		scale_up_offset.bits.scale_up_ofst_x = ratio_h / 2;
		scale_up_offset.bits.scale_up_ofst_y = ratio_v / 2;
		ISP_WR_REG(drc, reg_drc_t, scale_up_offset, scale_up_offset.raw);

		img_y_start_end.raw = 0;
		img_y_start_end.bits.fimg_y_start = 0;
		img_y_start_end.bits.fimg_y_end = tm_fimg_h;
		ISP_WR_REG(drc, reg_drc_t, img_y_start_end, img_y_start_end.raw);

		simg_y_start_end.raw = 0;
		simg_y_start_end.bits.simg_y_start = 0;
		simg_y_start_end.bits.simg_y_end = sh_m1;
		ISP_WR_REG(drc, reg_drc_t, simg_y_start_end, simg_y_start_end.raw);

		ISP_WR_BITS(drc, reg_drc_t, simg_pxl_num_rcp_00, simg_pxl_num_rcp_yn_xn,
			    1048576 / (subimg_x * subimg_y));
		ISP_WR_BITS(drc, reg_drc_t, simg_pxl_num_rcp_01, simg_pxl_num_rcp_yn_xe,
			    1048576 / ((subimg_x + 1) * subimg_y));
		ISP_WR_BITS(drc, reg_drc_t, simg_pxl_num_rcp_10, simg_pxl_num_rcp_ye_xn,
			    1048576 / (subimg_x * (subimg_y + 1)));
		ISP_WR_BITS(drc, reg_drc_t, simg_pxl_num_rcp_11, simg_pxl_num_rcp_ye_xe,
			    1048576 / ((subimg_x + 1) * (subimg_y + 1)));

		vi_pr(VI_DBG, "  NT: DRC in sw_m1=%d sh_m1=%d img=%dx%d subimg=%dx%d ratio=%d/%d tm_fimg=%dx%d\n",
		      sw_m1, sh_m1, W, H, subimg_x, subimg_y,
		      ratio_h, ratio_v, tm_fimg_w, tm_fimg_h);
	}
}

void ispblk_local_blc_config(struct isp_ctx *ctx, bool enable)
{
	uintptr_t rawtop0 = ctx->phys_regs[ISP_BLK_ID_RAWTOP0];
	uintptr_t rawtop1 = ctx->phys_regs[ISP_BLK_ID_RAWTOP1];

	ISP_WR_BITS(rawtop0, reg_raw_top0_t, blc_v2_ctrl0, ob_enable, enable);
	ISP_WR_BITS(rawtop0, reg_raw_top0_t, blc_v2_ctrl0, lbc_enable, enable);

	ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg4, blc_enable, enable);
}

void ispblk_drc_config(struct isp_ctx *ctx, bool enable)
{
	ispblk_drc_enable(ctx, enable);
	if (!enable)
		return;
	ispblk_drc_update(ctx);
}

void ispblk_cfa_config(struct isp_ctx *ctx, enum isp_blk_id_t blk_id)
{
	uintptr_t cfa = ctx->phys_regs[blk_id];
	union reg_cfa_cfa_reg0 reg_0;

	reg_0.raw = ISP_RD_REG(cfa, reg_cfa_t, cfa_reg0);
//	reg_0.bits.cfa_shdw_sel = 1;
	reg_0.bits.cfa_enable	= 1;
	//reg_0.bits.cfa_fcr_enable = 1;
	//reg_0.bits.cfa_moire_enable = 1;
	ISP_WR_REG(cfa, reg_cfa_t, cfa_reg0, reg_0.raw);
}

int rawtop_init_cv190x(struct isp_ctx *ctx)
{
	ispblk_rawtop_config(ctx);

	ispblk_local_blc_config(ctx, false);

	ispblk_clsc_config(ctx, false);

	ispblk_aehist_config(ctx, true);

	ispblk_dpc_config(ctx, false, 0);

	ispblk_af_config(ctx, true);

	ispblk_bnr_config(ctx, false);

	ispblk_blc_dg_wb_config(ctx, ISP_BLK_ID_BLC_DG_WB, false);

	ispblk_lscr_config(ctx, false, lscr_lut, ARRAY_SIZE(lscr_lut));

	ispblk_drc_config(ctx, true);

	ispblk_cfa_config(ctx, ISP_BLK_ID_CFA);

	return 0;
}

/*******************************************************************************
 *	Rawtop config (moved from vi_subsys_ctrl.c)
 ******************************************************************************/
void ispblk_rawtop_config(struct isp_ctx *ctx)
{
	uintptr_t rawtop0 = ctx->phys_regs[ISP_BLK_ID_RAWTOP0];
	uintptr_t rawtop1 = ctx->phys_regs[ISP_BLK_ID_RAWTOP1];
	union reg_raw_top0_raw_2 rawtop0_raw_2;
	union reg_raw_top0_raw_3 rawtop0_raw_3;
	union reg_raw_top0_pass_sel pass_sel;
	union reg_raw_top1_raw_2 rawtop1_raw_2;
	union reg_raw_top1_raw_4 rawtop1_raw_4;
	union reg_raw_top1_chk_sum_en chk_sum_en;
	union reg_raw_top0_raw_bayer_type_topleft raw0_bayer_type;
	union reg_raw_top1_raw_bayer_type raw_bayer_type_topleft;
	int pipe = ctx->cfg_info.slot.pipe;
	u8 bayer_fmt = ctx->pipe[pipe].cfg.rgb_color_mode;

	/* tile mode: 写 per-tile raw_top 值 */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;
		struct isp_top_tile_cfg *t = &tp->tile[idx].top;
		struct isp_clsc_tile_cfg *cl = &tp->tile[idx].clsc;
		uintptr_t rcrop;

		ISP_WR_REG(rawtop0, reg_raw_top0_t, raw_2, t->raw_2.raw);
		ISP_WR_REG(rawtop0, reg_raw_top0_t, raw_3, t->raw_3.raw);
		ISP_WR_BITS(rawtop0, reg_raw_top0_t, clsc_ctrl, lsc_starting_blk, cl->blk_start);
		ISP_WR_BITS(rawtop0, reg_raw_top0_t, clsc_ctrl, lsc_ending_blk,  cl->blk_end);

		/* [raw_top1] 1x bayer mirror: size = (tw-1, th-1), same as raw_top0
		 * (Excel sheet1 [raw_top1] R38-41). raw_2/full_img_size/raw_crop share the
		 * 14+2+14 bit layout → one local covers all three. Use global tw/th directly. */
		{
			union reg_raw_top1_raw_2 r1;

			r1.raw = 0;
			r1.bits.img_widthm_1_1x  = tp->tw[idx] - 1;
			r1.bits.img_heightm_1_1x = tp->th[idx] - 1;
			ISP_WR_REG(rawtop1, reg_raw_top1_t, raw_2,         r1.raw);
			ISP_WR_REG(rawtop1, reg_raw_top1_t, full_img_size, r1.raw);
			ISP_WR_REG(rawtop1, reg_raw_top1_t, raw_crop,      r1.raw);
		}
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, tile_crop, tile_crop_enable, 1);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, raw_top_lsc_tile_mode_ctrl, llsc_tile_mode_en_top, 1);

		/* [raw_isp_crop] PRE_RAW_VI_SEL_CROP_LE: full-tile crop window (0..tw-1, 0..th-1) */
		rcrop = ctx->phys_regs[ISP_BLK_ID_PRE_RAW_VI_SEL_CROP_LE];
		ISP_WR_BITS(rcrop, reg_crop_t, crop_0, crop_enable, 1);
		{
			union reg_crop_crop_1 rcy;
			union reg_crop_crop_2 rcx;

			rcy.raw = 0; rcx.raw = 0;   /* crop_start_x/y = 0 */
			rcy.bits.crop_end_y = tp->th[idx] - 1;
			rcx.bits.crop_end_x = tp->tw[idx] - 1;
			ISP_WR_REG(rcrop, reg_crop_t, crop_1, rcy.raw);
			ISP_WR_REG(rcrop, reg_crop_t, crop_2, rcx.raw);
		}

		vi_pr(VI_DBG, "  T%d: RAWTOP tn=%d tw=%d th=%d clsc=%d/%d tc_en=1\n",
		      idx, tp->tile_num, tp->tw[idx], tp->th[idx],
		      cl->blk_start, cl->blk_end);
	} else {
		rawtop0_raw_2.raw = 0;
		rawtop0_raw_2.bits.img_widthm_1_2x = ctx->cfg_info.img.w - 1;
		rawtop0_raw_2.bits.img_heightm_1_2x = ctx->cfg_info.img.h - 1;
		ISP_WR_REG(rawtop0, reg_raw_top0_t, raw_2, rawtop0_raw_2.raw);

		rawtop0_raw_3.raw = 0;
		rawtop0_raw_3.bits.img_widthm_0 = ctx->cfg_info.img.w - 1;
		rawtop0_raw_3.bits.img_heightm_0 = ctx->cfg_info.img.h - 1;
		ISP_WR_REG(rawtop0, reg_raw_top0_t, raw_3, rawtop0_raw_3.raw);

		raw0_bayer_type.raw = 0;
		raw0_bayer_type.bits.bayer_type_2x = bayer_fmt;
		raw0_bayer_type.bits.bayer_type_precrop = bayer_fmt;
		ISP_WR_REG(rawtop0, reg_raw_top0_t, raw_bayer_type_topleft, raw0_bayer_type.raw);

		rawtop1_raw_4.raw = ISP_RD_REG(rawtop1, reg_raw_top1_t, raw_4);
		if (ctx->pipe[pipe].cfg.is_yuv_sensor) { //YUV sensor
			if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_BYPASS) {
				rawtop1_raw_4.bits.yuv_path = 1;
			}
		} else {
			rawtop1_raw_4.bits.yuv_path = 0;
		}
		ISP_WR_REG(rawtop1, reg_raw_top1_t, raw_4, rawtop1_raw_4.raw);

		chk_sum_en.raw = ISP_RD_REG(rawtop1, reg_raw_top1_t, chk_sum_en);
		chk_sum_en.bits.chk_sum_en = 1;
		ISP_WR_REG(rawtop1, reg_raw_top1_t, chk_sum_en, chk_sum_en.raw);

		//LLSC open
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, ip_bypass, bypass_map_curve, 0);
		//MAP_CURVE open
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, ip_bypass, bypass_llsc, 0);

		//hdr config
		pass_sel.raw = ISP_RD_REG(rawtop0, reg_raw_top0_t, pass_sel);
		if (!_is_fe_post_slice(ctx)) {
			pass_sel.bits.pass_sel = 0;
			pass_sel.bits.pass_cnt_m1 = 0;
			pass_sel.bits.pass_sel_bnr = 0;
			pass_sel.bits.pass_cnt_m1_bnr = 0;
		} else {
			pass_sel.bits.pass_sel = 1;
			pass_sel.bits.pass_sel_bnr = 1;
			pass_sel.bits.fifo_reverse_2x = 1;
		}
		ISP_WR_REG(rawtop0, reg_raw_top0_t, pass_sel, pass_sel.raw);

		rawtop1_raw_2.raw = 0;
		rawtop1_raw_2.bits.img_widthm_1_1x = ctx->cfg_info.img.w - 1;
		rawtop1_raw_2.bits.img_heightm_1_1x = ctx->cfg_info.img.h - 1;
		ISP_WR_REG(rawtop1, reg_raw_top1_t, raw_2, rawtop1_raw_2.raw);

		raw_bayer_type_topleft.raw = 0;
		raw_bayer_type_topleft.bits.bayer_type_1x = bayer_fmt;
		ISP_WR_REG(rawtop1, reg_raw_top1_t, raw_bayer_type, raw_bayer_type_topleft.raw);

		/* 非 tile: 清除 tile 专属寄存器，防止上一帧 tile 拆留泄漏 */
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, tile_crop, tile_crop_enable, 0);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, raw_top_lsc_tile_mode_ctrl, llsc_tile_mode_en_top, 0);
		ISP_WR_BITS(rawtop0, reg_raw_top0_t, clsc_ctrl, lsc_starting_blk, 0);
		ISP_WR_BITS(rawtop0, reg_raw_top0_t, clsc_ctrl, lsc_ending_blk, 0x24);
		{
			uintptr_t rcrop = ctx->phys_regs[ISP_BLK_ID_PRE_RAW_VI_SEL_CROP_LE];

			ISP_WR_BITS(rcrop, reg_crop_t, crop_0, crop_enable, 0);
		}

		vi_pr(VI_DBG, "  NT: RAWTOP img=%dx%d bay=%d yuv=%d yp=%d ps=%d sl=%d\n",
		      ctx->cfg_info.img.w, ctx->cfg_info.img.h, bayer_fmt,
		      ctx->pipe[pipe].cfg.is_yuv_sensor,
		      rawtop1_raw_4.bits.yuv_path,
		      pass_sel.bits.pass_sel, _is_fe_post_slice(ctx));
	}
}

void ispblk_rawtop_cfg_update(struct isp_ctx *ctx, const u8 pipe)
{
	uintptr_t bnr = ctx->phys_regs[ISP_BLK_ID_BNR];
	uintptr_t lscr = ctx->phys_regs[ISP_BLK_ID_LSCR];
	uintptr_t blc_db_wb = ctx->phys_regs[ISP_BLK_ID_BLC_DG_WB];
	uintptr_t dpc = ctx->phys_regs[ISP_BLK_ID_DPC];
	uintptr_t cfa = ctx->phys_regs[ISP_BLK_ID_CFA];

	// close raw_top ip
	if (ctx->pipe[pipe].cfg.is_yuv_sensor || ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP) { //bypass isp
		//AF
		ispblk_af_enable(ctx, false);

		//LSCR
		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, lscr_enable, 0);
		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, blc_enable, 0);
		// ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, img_width, ctx->pipe[pipe].cfg.post_img_w - 1);
		// ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, img_height, ctx->pipe[pipe].cfg.post_img_h - 1);
		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, lsc_bayer_starting,
								ctx->pipe[pipe].cfg.rgb_color_mode);
		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_25, lscr_dma_enable, 0);
		//BNR
		ISP_WR_BITS(bnr, reg_bnr_t, bnr_00, u1_bnr_enable, 0);
		//BLC
		ISP_WR_BITS(blc_db_wb, reg_blc_dg_wb_t, base_config, blc_le_enable, 0);
		ISP_WR_BITS(blc_db_wb, reg_blc_dg_wb_t, base_config, wbg_le_enable, 0);
		//DPC
		ISP_WR_BITS(dpc, reg_isp_dpc_t, base_config, dpc_enable, 0);
		ISP_WR_BITS(dpc, reg_isp_dpc_t, base_config, spc_enable, 0);
		//GE
		ISP_WR_BITS(dpc, reg_isp_dpc_t, base_config, ge_enable, 0);
		//DRC
		ispblk_drc_enable(ctx, false);
		//CFA
		ISP_WR_BITS(cfa, reg_cfa_t, cfa_reg0, cfa_enable, !ctx->pipe[pipe].cfg.is_yuv_sensor);
	} else {
		//AF
		ispblk_af_config(ctx, true);
		//DRC
		ispblk_drc_enable(ctx, false);
		//LSCR
		// img_width/img_height not available on cv190x sc_wrap_1
		// ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, img_width, ctx->pipe[pipe].cfg.post_img_w - 1);
		// ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, img_height, ctx->pipe[pipe].cfg.post_img_h - 1);
		ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_0, lsc_bayer_starting, ctx->pipe[pipe].cfg.rgb_color_mode);
	}
}
