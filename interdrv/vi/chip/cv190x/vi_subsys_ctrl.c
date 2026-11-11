#include "vi_reg.h"
#include "vi_subsys_ctrl.h"
#include "vi_fe_ip_ctrl.h"
#include "vi_drv.h"
#include "base_ctx.h"
#include "vi_dump_common.h"
#include "vi_tile_ops.h"

#ifdef __KERNEL__
#include <linux/kernel.h>
#else
#include <stdio.h>
#endif

extern const struct tile_ops cv190x_tile_ops;

/*******************************************************************************
 *	Subsys config
 ******************************************************************************/
void ispblk_isptop_fe_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num, bool en)
{
	uintptr_t isptopb = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	union reg_isp_top_ctrl_mode_sel0 trig_sel0;
	union reg_isp_top_ctrl_mode_sel1 trig_sel1;
	union reg_isp_top_ip_enable3 ip_enable3;
	union reg_isp_top_dma_share_en dma_share_en;
	uint8_t pre_fe_trig_by_hw = 0;
	uint8_t mux = ctx->csi[raw_num].cfg.mux_mode;

	if (ctx->is_rawreplay) { // RAW replay
		pre_fe_trig_by_hw = 0x0;
	} else if (!ctx->csi[raw_num].cfg.is_yuv_sensor) { //RGB sensor
		pre_fe_trig_by_hw = ctx->csi[raw_num].cfg.is_hdr_on ? 0x3 : 0x1;
	} else { //YUV sensor
		if (mux <= VI_WORK_MODE_4MULTIPLEX)
			pre_fe_trig_by_hw = (1 << (mux + 1)) - 1;
		else
			pre_fe_trig_by_hw = 0;
	}

	ip_enable3.raw = ISP_RD_REG(isptopb, reg_isp_top_t, ip_enable3);
	trig_sel0.raw = ISP_RD_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0);
	trig_sel1.raw = ISP_RD_REG(isptopb, reg_isp_top_t, ctrl_mode_sel1);
	dma_share_en.raw = ISP_RD_REG(isptopb, reg_isp_top_t, dma_share_en);
	switch (raw_num) {
	case ISP_PRERAW0:
		ip_enable3.bits.csi0_ae_l_enable = 0;
		ip_enable3.bits.csi0_ae_s_enable = 0;
		ip_enable3.bits.csi0_clsc_l_enable = 0;
		ip_enable3.bits.csi0_clsc_s_enable = 0;
		trig_sel0.bits.trig_str_sel_fe0 = pre_fe_trig_by_hw;
		trig_sel0.bits.shaw_up_sel_fe0 = pre_fe_trig_by_hw;
		trig_sel1.bits.pq_up_sel_fe0 = pre_fe_trig_by_hw;
		break;
	case ISP_PRERAW1:
		ip_enable3.bits.csi1_ae_l_enable = 0;
		ip_enable3.bits.csi1_ae_s_enable = 0;
		ip_enable3.bits.csi1_clsc_l_enable = 0;
		ip_enable3.bits.csi1_clsc_s_enable = 0;
		trig_sel0.bits.trig_str_sel_fe1 = pre_fe_trig_by_hw;
		trig_sel0.bits.shaw_up_sel_fe1 = pre_fe_trig_by_hw;
		trig_sel1.bits.pq_up_sel_fe1 = pre_fe_trig_by_hw;
		dma_share_en.bits.fe1_wdma_enable = en;
		break;
	default:
		// No action is required for the default case as it handles unsupported raw_num values.
		break;
	}

	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0, trig_sel0.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel1, trig_sel1.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, ip_enable3, ip_enable3.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, dma_share_en, dma_share_en.raw);
}

//split isptop_config and isptop_fe_config
void ispblk_isptop_config(struct isp_ctx *ctx)
{
	uintptr_t isptopb = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	u8 pre_be_trig_by_hw = 0;
	u8 post_trig_by_hw = 0;
	u8 raw_num = ctx->cfg_info.slot.raw_num;
	u8 pipe = ctx->cfg_info.slot.pipe;

	union reg_isp_top_int_event0_en ev0_en;
	union reg_isp_top_int_event1_en ev1_en;
	union reg_isp_top_int_event2_en ev2_en;
	union reg_isp_top_ctrl_mode_sel0 trig_sel0;
	union reg_isp_top_ctrl_mode_sel1 trig_sel1;
	union reg_isp_top_scenarios_ctrl scene_ctrl;

	ev0_en.raw = ev1_en.raw = ev2_en.raw = 0;
	scene_ctrl.raw = 0;

	trig_sel0.raw = ISP_RD_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0);
	trig_sel1.raw = ISP_RD_REG(isptopb, reg_isp_top_t, ctrl_mode_sel1);

	if (ctx->is_rawreplay || _is_fe_post_offline(ctx))
		pre_be_trig_by_hw = 0x0;
	else {
		if (ctx->csi[raw_num].cfg.is_yuv_sensor)
			pre_be_trig_by_hw = 0x0;
		else { //Single RGB sensor
			if (ctx->is_hdr_on)
				pre_be_trig_by_hw = 0x3;
			else
				pre_be_trig_by_hw = 0x1;
		}
	}

	// fly mode or single sensor and slice buffer mode on. post trigger by vsync
	if (!ctx->is_rawreplay && (_is_all_online(ctx) || (_is_fe_post_slice(ctx))))
		post_trig_by_hw = 0x1;
	else //trigger by SW
		post_trig_by_hw = 0x0;

	//pre_fe0
	ev0_en.bits.frame_done_enable_fe0	= 0xF;
	ev2_en.bits.frame_start_enable_fe0	= 0xF;

	//pre_fe1
	ev0_en.bits.frame_done_enable_fe1	= 0xF;
	ev2_en.bits.frame_start_enable_fe1	= 0xF;

	//pre_be
	ev0_en.bits.frame_done_enable_be	= 0x3;
	trig_sel0.bits.trig_str_sel_be		= pre_be_trig_by_hw;
	trig_sel0.bits.shaw_up_sel_be		= pre_be_trig_by_hw;
	trig_sel1.bits.pq_up_sel_be		= pre_be_trig_by_hw;

	//postraw
	ev0_en.bits.frame_done_enable_post	= 0x1;
	ev0_en.bits.shaw_done_enable_post	= 0x1;
	trig_sel0.bits.trig_str_sel_raw		= post_trig_by_hw;
	trig_sel0.bits.shaw_up_sel_raw		= post_trig_by_hw;
	trig_sel1.bits.pq_up_sel_raw		= post_trig_by_hw;
	trig_sel0.bits.trig_str_sel_post	= post_trig_by_hw;
	trig_sel0.bits.shaw_up_sel_post		= post_trig_by_hw;
	trig_sel1.bits.pq_up_sel_post		= post_trig_by_hw;

	//csibdg_lite
	ev2_en.bits.int_bdg0_lite_enable	= 0x1;
	ev2_en.bits.cmdq_int_enable		= 0x1;
	ev2_en.bits.line_intp_enable_fe0	= 0x1;
	ev2_en.bits.line_intp_enable_fe1	= 0x1;

	//err int
	ev2_en.bits.frame_err_enable		= 0x1;
	ev2_en.bits.int_dma_err_enable		= 0x1;

	//scenario_ctrl mode
	//single sensor
	scene_ctrl.raw = ISP_RD_REG(isptopb, reg_isp_top_t, scenarios_ctrl);
	scene_ctrl.bits.pre2be_l_enable		= _is_all_online(ctx);
	scene_ctrl.bits.pre2be_s_enable		= 0;
	scene_ctrl.bits.pre2yuv_422_enable	= 0;
	//multi sensors
	scene_ctrl.bits.be2raw_l_enable		= 1;
	scene_ctrl.bits.be2raw_s_enable		= 1;
	// multi sensors or raw replay
	scene_ctrl.bits.be_rdma_l_enable	= !_is_all_online(ctx);
	scene_ctrl.bits.be_rdma_s_enable	= !_is_all_online(ctx) &&
							  ctx->cfg_info.is_hdr_on;

	scene_ctrl.bits.hdr_enable		= ctx->cfg_info.is_hdr_on;
	// to verify ip, turn off hw lut of rgbgamma, ynr, and cnr.
	scene_ctrl.bits.hw_auto_enable		= 0;
	scene_ctrl.bits.ai_isp_enable		= ctx->is_ai_isp;

	scene_ctrl.bits.be_src_sel		= raw_num;
	scene_ctrl.bits.yuv_edge_en		= 1;

	scene_ctrl.bits.dst2dma			= ctx->pipe[pipe].cfg.is_offline_scaler;

	ISP_WR_REG(isptopb, reg_isp_top_t, int_event0, 0xFFFFFFFF);
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event1, 0xFFFFFFFF);
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event2, 0xFFFFFFFF);

	ISP_WR_REG(isptopb, reg_isp_top_t, int_event0_en, ev0_en.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event1_en, ev1_en.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event2_en, ev2_en.raw);

	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0, trig_sel0.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel1, trig_sel1.raw);

	ISP_WR_REG(isptopb, reg_isp_top_t, scenarios_ctrl, scene_ctrl.raw);

	ISP_WR_BITS(isptopb, reg_isp_top_t, dummy, dbus_sel, 4);
	//ISP_WR_REG(isptopb, reg_isp_top_t, reg_1c, 7);

	//af llsc clsc
	// ISP_WR_REG(isptopb, reg_isp_top_t, ip_enable1, 0x3c000010);
	// ISP_WR_REG(isptopb, reg_isp_top_t, ip_enable2, 0x63);
	// ISP_WR_REG(isptopb, reg_isp_top_t, ip_enable3, 0xCC0);
}

void isp_intr_set_mask(struct isp_ctx *ctx)
{
	uintptr_t isp_top = ctx->phys_regs[ISP_BLK_ID_ISPTOP];

	ISP_WR_REG(isp_top, reg_isp_top_t, int_event0_en, 0);
	ISP_WR_REG(isp_top, reg_isp_top_t, int_event1_en, 0);
	ISP_WR_REG(isp_top, reg_isp_top_t, int_event2_en, 0);
}

void isp_reset(struct isp_ctx *ctx)
{
	uintptr_t isptopb = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	union reg_isp_top_ctrl_mode_sel0 mode_sel0;

	// disable interrupt
	isp_intr_set_mask(ctx);

	// switch back to hw trig.
	mode_sel0.raw = ISP_RD_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0);
	mode_sel0.bits.trig_str_sel_fe0  = 0xf;
	mode_sel0.bits.trig_str_sel_fe1  = 0xf;
	mode_sel0.bits.trig_str_sel_be   = 0x3;
	mode_sel0.bits.trig_str_sel_raw  = 0x1;
	mode_sel0.bits.trig_str_sel_post = 0x1;
	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0, mode_sel0.raw);

	// reset
	//AXI_RST first, then reset other
	//work round reset
	ISP_WR_REG(isptopb, reg_isp_top_t, sw_rst, 0x3ff);
	ISP_WR_REG(isptopb, reg_isp_top_t, sw_rst, 0x0);


	// clear intr
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event0, 0xFFFFFFFF);
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event1, 0xFFFFFFFF);
	ISP_WR_REG(isptopb, reg_isp_top_t, int_event2, 0xFFFFFFFF);
}

/*******************************************************************************
 *	Subsys Debug Infomation
 ******************************************************************************/

struct _post_dbg_i ispblk_post_dbg_info(struct isp_ctx *ctx)
{
	uintptr_t isptopb = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	struct _post_dbg_i data;

	data.top_sts_0 = ISP_RD_REG(isptopb, reg_isp_top_t, blk_idle);
	data.top_sts_1 = ISP_RD_REG(isptopb, reg_isp_top_t, blk_idle_1);

	return data;
}

struct _dma_dbg_i ispblk_dma_dbg_info(struct isp_ctx *ctx)
{
	uintptr_t wdma_com_1 = ctx->phys_regs[ISP_BLK_ID_WDMA_CORE1];
	uintptr_t rdma_com_1 = ctx->phys_regs[ISP_BLK_ID_RDMA_CORE1];
	struct _dma_dbg_i data = {0};

	data.wdma_err[0]  = ISP_RD_REG(wdma_com_1, reg_wdma_core_t, norm_status0);
	data.wdma_idle[0] = ISP_RD_REG(wdma_com_1, reg_wdma_core_t, norm_status1);

	data.rdma_err[0]  = ISP_RD_REG(rdma_com_1, reg_rdma_core_t, norm_status0);
	data.rdma_idle[0] = ISP_RD_REG(rdma_com_1, reg_rdma_core_t, norm_status1);

	data.wdma_cnt = 1;
	data.rdma_cnt = 1;
	return data;
}

/*******************************************************************************
 *	DMA SW Mode — CSI side
 ******************************************************************************/
void csi_dma_set_sw_mode_cv190x(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	bool is_tile_en = ctx->csi[raw_num].cfg.is_tile_en;

	switch (phy_raw) {
	case ISP_PRERAW0:
		ispblk_dma_set_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG0, is_tile_en, is_tile_en, false);
		ispblk_dma_set_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG1, is_tile_en, is_tile_en, false);
		ispblk_dma_set_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG2, is_tile_en, is_tile_en, false);
		ispblk_dma_set_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG3, is_tile_en, is_tile_en, false);
		break;
	case ISP_PRERAW1:
		ispblk_dma_set_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI1_BDG0, is_tile_en, is_tile_en, false);
		break;
	default:
		vi_pr(VI_ERR, "raw_num(%d) is wrong\n", raw_num);
		break;
	}
}

/*******************************************************************************
 *	DMA SW Mode — ISP side
 ******************************************************************************/
void isp_dma_set_sw_mode_cv190x(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE,
			_is_fe_post_slice(ctx) ? false : true);

	/* RAWTOP */
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_AF_W, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_AE_W, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LSCR_HIST, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_DRC_POLY_R, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_DRC_POLY_W, false);

	/* YUVTOP */
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LDCI_W, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LDCI_R, false);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_C, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_MO, false);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CNR_Y_W, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CNR_Y_R, true);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_Y, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_C, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_MO, false);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_Y, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_C, false);
}

/*******************************************************************************
 *	Chip Ops Instance
 ******************************************************************************/
int rawtop_init_cv190x(struct isp_ctx *ctx);
int rgbtop_init_cv190x(struct isp_ctx *ctx);
int yuvtop_init_cv190x(struct isp_ctx *ctx);

/*******************************************************************************
 *	Post DMA Update — consolidated post-frame DMA config
 ******************************************************************************/
void post_dma_update_cv190x(struct isp_ctx *ctx, u8 pipe, u32 frm_num)
{
	uintptr_t lsc = ctx->phys_regs[ISP_BLK_ID_LSC];
	u64 drc_poly_cur, drc_poly_pre, ldci_lmap_cur, ldci_lmap_pre;
	u64 cnr_y_cur, cnr_y_pre;
	u64 r_y_addr, r_uv_addr, w_y_addr, w_uv_addr;
	u64 w_mo_addr, r_mo_addr;
	u8 cur_idx, pre_idx;
	u64 clsc_r;

	cur_idx = frm_num % BUF_MAX;
	pre_idx = (frm_num + 1) % BUF_MAX;

	/* CLSC LSC RDMA: set clsc buffer address directly */
	if (!ctx->pipe[pipe].cfg.is_yuv_sensor) {
		//lsc
		clsc_r = ctx->pipe[pipe].bufpool.addrs.clsc_r;
		ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_11, lsc_dma_addr_high8, (clsc_r >> 32) & 0xFFFFFFFF);
		ISP_WR_REG(lsc, reg_isp_lsc_t, sc_wrap_12, (clsc_r & 0xFFFFFFFF));
	}

	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;

		if (!ctx->pipe[pipe].cfg.is_yuv_sensor) {
			/* DRC poly DMA: per-tile wdma/rdma */
			drc_poly_cur = ctx->pipe[pipe].bufpool.addrs.drc_poly[cur_idx];
			drc_poly_pre = ctx->pipe[pipe].bufpool.addrs.drc_poly[pre_idx];
			ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_DRC_POLY_W,
					       drc_poly_cur, &tp->tile[idx].drc.wdma);
			/* 首帧 (frm_num==0) DRC RDMA 关闭: 8 tile 的 poly_in base_sel 需配 0
			 * (硬件 dump FRAME0 base_sel=0, FRAME1/2=1)。传 buf_addr=0 →
			 * ispblk_dma_config_tile 置 base_sel=0 (HW mode, RDMA disable)。 */
			ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_DRC_POLY_R,
					       (frm_num == 0) ? 0 : drc_poly_pre,
					       &tp->tile[idx].drc.rdma);
		}

		if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_ISP) {
			if (ctx->is_3dnr_on) {
				/* tile ringbuffer: 单块 tdnr[BUF_IDX0], W_N=(frm×step)%buf 纯模运算
				 * per-pipe: frm_num/bufpool/hw_param 各路独立, 多路自适应(不硬编码)
				 * 写入=有效区(calc off+valid_h), 读出=含guard(calc rd_off+rd_h)
				 * Use the original 1464-row ring and keep the 4-row
				 * phase offset away from 32-row block boundaries.
				 * MO ping-pong: W=cur, R=pre (FBC keeps single buffer).
				 */
				u32 stride = tp->img_width;
				u32 ring_rows = tp->img_height +
					tp->tile_height_base + tp->img_h_guard_band;
				u32 buf_y = stride * ring_rows;
				u32 buf_uv = buf_y / 2;
				u32 step = stride * tp->img_height;
				u32 step_uv = step / 2;
				u32 phase_y = stride * 4;
				u32 phase_uv = phase_y / 2;
				u64 base_y = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_Y][BUF_IDX0];
				u64 base_uv = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_C][BUF_IDX0];
				struct dma_setting st_y = tp->tile[idx].matf.st_y;
				struct dma_setting ld_y = tp->tile[idx].matf.ld_y;
				struct dma_setting st_c = tp->tile[idx].matf.st_c;
				struct dma_setting ld_c = tp->tile[idx].matf.ld_c;
				/* u64 防溢出: 多路长运行 frm_num 累积大 */
				u64 w_y = (phase_y + (u64)frm_num * step) % buf_y;
				u64 r_y = (frm_num == 0) ? phase_y :
					  (phase_y + ((u64)frm_num - 1) * step) % buf_y;
				u64 w_uv = (phase_uv + (u64)frm_num * step_uv) % buf_uv;
				u64 r_uv = (frm_num == 0) ? phase_uv :
					    (phase_uv + ((u64)frm_num - 1) * step_uv) % buf_uv;
				/* 首帧 LD bypass(isp_first_frm_reset 已关 RDMA); 运行中 reset
				 * (first_frm_rst, frm_num≠0) 靠 isp_first_frm_reset 关 RDMA, 此处正常配无碍 */

				/* Keep each tile base inside [low, up), matching the
				 * ring-buffer DMA address pattern used by the 512x512 flow.
				 */
				st_y.offset = (w_y + st_y.offset) % buf_y;
				ld_y.offset = (r_y + ld_y.offset) % buf_y;
				st_c.offset = (w_uv + st_c.offset) % buf_uv;
				ld_c.offset = (r_uv + ld_c.offset) % buf_uv;

				w_y_addr  = base_y;
				r_y_addr  = base_y;
				w_uv_addr = base_uv;
				r_uv_addr = base_uv;
				if (ctx->is_fbc_on) {
					w_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][BUF_IDX0];
					r_mo_addr = w_mo_addr;
				} else {
					w_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][cur_idx];
					r_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][pre_idx];
				}

				ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, w_y_addr, &st_y);
				ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_Y, r_y_addr, &ld_y);
				ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_C, w_uv_addr, &st_c);
				ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_C, r_uv_addr, &ld_c);
				ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_MO, w_mo_addr, &tp->tile[idx].matf.st_mo);
				ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_MO, r_mo_addr, &tp->tile[idx].matf.ld_mo);
			}

			/*ldci */
			ldci_lmap_cur = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[cur_idx];
			ldci_lmap_pre = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[pre_idx];
			/* RDMA: per-tile offset via dma_config_tile (reg_basel) */
			ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_LDCI_R,
					       ldci_lmap_pre, &tp->tile[idx].ldci.rdma);
			/* WDMA: write LDCI internal reg_ldci_lmap_wdma_basel with per-tile offset */
			{
				uintptr_t ldcib = ctx->phys_regs[ISP_BLK_ID_LDCI];
				u64 wdma_addr = ldci_lmap_cur + tp->tile[idx].ldci.lmap_wdma.offset;
				ISP_WR_REG(ldcib, reg_ldci_t, ldci_lmap_wdma_base_l, (u32)(wdma_addr & 0xFFFFFFFF));
				ISP_WR_REG(ldcib, reg_ldci_t, ldci_lmap_wdma_base_h, (u32)((wdma_addr >> 32) & 0xFFFFFFFF));
				/* hist WDMA base = pre-frame lmap addr (full 64-bit, was truncated to _l only) */
				ISP_WR_REG(ldcib, reg_ldci_t, ldci_hist_wdma_base_l, (u32)(ldci_lmap_pre & 0xFFFFFFFF));
				ISP_WR_REG(ldcib, reg_ldci_t, ldci_hist_wdma_base_h, (u32)((ldci_lmap_pre >> 32) & 0xFFFFFFFF));
				/* WDMA DMA_CTL: base address only (no tile offset, offset is in LDCI internal reg) */
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_W, wdma_addr);
			}

			/* CNR DMA: per-tile wdma/rdma, W→cur, R→pre */
			cnr_y_cur = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y][cur_idx];
			cnr_y_pre = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y][pre_idx];
			ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_CNR_Y_W,
					       cnr_y_cur, &tp->tile[idx].cnr.wdma);
			ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_CNR_Y_R,
					       cnr_y_pre, &tp->tile[idx].cnr.rdma);
		}

		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_Y,
					ctx->pipe[pipe].bufpool.addrs.y_buf,
					&tp->tile[idx].top.yuv_y_dma);
		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_C,
					ctx->pipe[pipe].bufpool.addrs.c_buf,
					&tp->tile[idx].top.yuv_uv_dma);

		return;
	}

	/* 非 tile 模式: 恢复 DMA sw mode sel 位。
	 * tile 路径 ispblk_dma_config_tile 显式覆写 sel 位 (base_sel/stride_sel/
	 * seglen_sel/segnum_sel)，而非 tile 路径 ispblk_dma_config 不写 sel 位，
	 * 会继承上一帧的值。双路 tile+非 tile 交替时，非 tile 帧继承 tile 帧的
	 * sel 位 → DMA 模式错乱。此处恢复到 isp_dma_set_sw_mode_cv190x 的 init 值。 */
	isp_dma_set_sw_mode_cv190x(ctx, ctx->cfg_info.slot.raw_num);

	/* 非 tile 模式 */
	if (!ctx->pipe[pipe].cfg.is_yuv_sensor) {
		// DRC poly
		drc_poly_cur = ctx->pipe[pipe].bufpool.addrs.drc_poly[cur_idx];
		drc_poly_pre = ctx->pipe[pipe].bufpool.addrs.drc_poly[pre_idx];
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_DRC_POLY_W, drc_poly_cur);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_DRC_POLY_R, drc_poly_pre);
	}

	if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_ISP) {
		if (ctx->is_3dnr_on) {
			r_y_addr = w_y_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_Y][BUF_IDX0];
			r_uv_addr = w_uv_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_C][BUF_IDX0];
			if (ctx->is_fbc_on) {
				r_mo_addr = w_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][BUF_IDX0];
			} else {
				w_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][cur_idx];
				r_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][pre_idx];
			}

			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, w_y_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_Y, r_y_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C, w_uv_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_C, r_uv_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MO, w_mo_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_MO, r_mo_addr);
		}

		ldci_lmap_cur = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[cur_idx];
		ldci_lmap_pre = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[pre_idx];
		/* WDMA: 写 LDCI 内部 reg_ldci_lmap_wdma_basel（与 tile 路径一致，无 per-tile offset） */
		{
			uintptr_t ldcib = ctx->phys_regs[ISP_BLK_ID_LDCI];

			ISP_WR_REG(ldcib, reg_ldci_t, ldci_lmap_wdma_base_l,
				   (u32)(ldci_lmap_cur & 0xFFFFFFFF));
			ISP_WR_REG(ldcib, reg_ldci_t, ldci_lmap_wdma_base_h,
				   (u32)((ldci_lmap_cur >> 32) & 0xFFFFFFFF));
			/* hist WDMA base = pre-frame lmap addr (was missing in non-tile path) */
			ISP_WR_REG(ldcib, reg_ldci_t, ldci_hist_wdma_base_l,
				   (u32)(ldci_lmap_pre & 0xFFFFFFFF));
			ISP_WR_REG(ldcib, reg_ldci_t, ldci_hist_wdma_base_h,
				   (u32)((ldci_lmap_pre >> 32) & 0xFFFFFFFF));
		}
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_W, ldci_lmap_cur);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_R, ldci_lmap_pre);

		cnr_y_cur = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y][cur_idx];
		cnr_y_pre = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y][pre_idx];
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_W, cnr_y_cur);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_R, cnr_y_pre);

		ispblk_yuvcrop_setaddr(ctx, ctx->pipe[pipe].bufpool.addrs.y_buf,
		                       ctx->pipe[pipe].bufpool.addrs.c_buf);
	}
}

/*******************************************************************************
 *	Post Stats Buffer Swap
 ******************************************************************************/
void post_sts_buf_swap_cv190x(struct isp_ctx *ctx, u8 pipe)
{
	uintptr_t lsc_r = ctx->phys_regs[ISP_BLK_ID_LSCR];
	uintptr_t ae = ctx->phys_regs[ISP_BLK_ID_AE];
	struct _membuf *pool;
	unsigned long flags;
	u64 llsc_hist, ae_phy_addr, ae_blk_phy_addr, ae_wgt_phy_addr;
	u8 idx;
	bool first_tile;

	pool = &ctx->pipe[pipe].bufpool;
	first_tile = (ctx->pipe[pipe].tile_idx == 0);
	ae_wgt_phy_addr = 0;

	/* ---- Post stats (AF, LSCR_HIST) ---- */
	osal_spin_lock_irqsave(&pool->sync.post_sts_lock, &flags);
	if (pool->sync.post_sts_in_use == 1) {
		osal_spin_unlock_irqrestore(&pool->sync.post_sts_lock, &flags);
		vi_pr(VI_DBG, "post sts is in use\n");
		return;
	}
	if (first_tile)
		pool->sync.post_sts_busy_idx ^= 1;
	osal_spin_unlock_irqrestore(&pool->sync.post_sts_lock, &flags);

	idx = pool->sync.post_sts_busy_idx ^ 1;

	/* tile mode: AF DMA uses per-tile dma_setting */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int tix = ctx->pipe[pipe].tile_idx;
		ae_phy_addr = pool->sync.sts_mem[idx].ae_le.phy_addr;

		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_AF_W,
				       pool->sync.sts_mem[idx].af.phy_addr,
				       &tp->tile[tix].af.dma);

		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_AE_W, 0, &tp->tile[tix].ae.blk_dma);

		//ae
		ae_blk_phy_addr = ae_phy_addr + tp->tile[tix].ae.blk_dma.offset;
		ISP_WR_REG(ae, reg_isp_ae_hist_t, blk_dma_base_addr_h,
			   (ae_blk_phy_addr >> 32) & 0xFFFFFFFF);
		ISP_WR_REG(ae, reg_isp_ae_hist_t, blk_dma_base_addr_l,
			   ae_blk_phy_addr & 0xFFFFFFFF);
		if (ctx->pipe[pipe].tile_idx == (ctx->pipe[pipe].hw_param.tile_num - 1)) {
			ae_wgt_phy_addr = ae_phy_addr + tp->tile[tix].ae.wgt_dma.offset;
			ISP_WR_REG(ae, reg_isp_ae_hist_t, wgt_dma_base_addr_l, (ae_wgt_phy_addr) & 0xFFFFFFFF);
			ISP_WR_REG(ae, reg_isp_ae_hist_t, wgt_dma_base_addr_h, (ae_wgt_phy_addr) >> 32 & 0xFFFFFFFF);
		}

		vi_pr(VI_INFO, "tile mode: tile_idx=%d, ae_offset=0x%x, ae_addr=0x%llx, wgt_addr=0x%llx\n",
		       tix, tp->tile[tix].ae.blk_dma.offset,
		       pool->sync.sts_mem[idx].ae_le.phy_addr, ae_wgt_phy_addr);
	} else {
		/* 非 tile: sel 位由 post_dma_update 入口的 isp_dma_set_sw_mode_cv190x
		 * 统一恢复 (AF_W/AE_W/LSCR_HIST 均含于其中)，此处只配地址。 */
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_AF_W,
				  pool->sync.sts_mem[idx].af.phy_addr);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_AE_W,
				  pool->sync.sts_mem[idx].ae_le.phy_addr);
	}

	llsc_hist = pool->sync.sts_mem[idx].lsc_hist.phy_addr;
	ISP_WR_BITS(lsc_r, reg_isp_lscr_t, sc_wrap_25, lscr_dma_addr_high8, ((llsc_hist >> 32) & 0xFFFFFFFF));
	ISP_WR_BITS(lsc_r, reg_isp_lscr_t, sc_wrap_26, lscr_dma_addr_low32, (llsc_hist & 0xFFFFFFFF));
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LSCR_HIST, llsc_hist);
}

/*******************************************************************************
 *	YUV Crop DMA helpers
 ******************************************************************************/

int ispblk_clsc_dma_get_size(struct isp_ctx *ctx, u8 pipe)
{
	return ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_CLSC_R);
}

int ispblk_clut_dma_get_size(struct isp_ctx *ctx, u8 pipe)
{
	return 0;
}

/*******************************************************************************
 *	Pre VI Sel DMA helpers
 ******************************************************************************/
void ispblk_pre_vi_sel_buf_config(struct isp_ctx *ctx, u8 pipe,
				  u64 le_addr, u32 le_size, bool is_raw_planar,
				  u64 se_addr, u32 se_size)
{
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE, le_addr);

	vi_pr(VI_DBG, "pre vi sel buf config: le_addr(0x%llx) le_size(%d) is_raw_planar(%d) se_addr(0x%llx) se_size(%d)\n",
		le_addr, le_size, is_raw_planar, se_addr, se_size);
}

void ispblk_pre_vi_sel_dma_config(struct isp_ctx *ctx, u8 pipe, u64 le_addr, u64 se_addr)
{
	struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
	u32 idx = ctx->pipe[pipe].tile_idx;

	if (tp->tile_num > 1 && !ctx->pipe[pipe].cfg.is_dpcm_on) {
		/* tile mode + non-dpcm: per-tile vi_sel_le RDMA (Excel rows 97-111).
		 * basel = le_addr + per-tile offset; stride/seglen/segnum from calc.
		 * Must be called per-tile (tile_idx advances) at the postraw entry. */
		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE,
				       le_addr, &tp->tile[idx].dpcm.vi_sel_le);
	} else if (tp->tile_num > 1 && ctx->pipe[pipe].cfg.is_dpcm_on) {
		/* tile mode + dpcm:
		 * - rdma_vi ([dma_ctl_raw_vi_sel_le_b] RDMA, Excel R37-43): 全 tile 配置,
		 *   buf_addr=le_addr -> base=le_addr+offset, stride=1536, seglen=819(L)/816(R).
		 * - rdma_rx ([dma_ctl_dpcm_rx_tile] RDMA, Excel R44-50): 仅右 tile,
		 *   左 tile buf_addr=0 -> base_sel=0(HW mode, disable); 右 tile buf_addr=le_addr. */
		u32 is_left = tp->is_left[idx];
		u64 rx_buf = is_left ? 0 : le_addr;

		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_VI_SEL_DPCM_RX,
				       rx_buf, &tp->tile[idx].dpcm.rdma_rx);
		ispblk_dma_config_tile(ctx, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE,
				       le_addr, &tp->tile[idx].dpcm.rdma_vi);
	} else {
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE, le_addr);
	}
	vi_pr(VI_DBG, "pre vi sel dma config: le_addr(0x%llx) se_addr(0x%llx) tile_idx=%d dpcm=%d\n",
	      le_addr, se_addr, idx, ctx->pipe[pipe].cfg.is_dpcm_on);
}

void ispblk_preraw_vi_sel_config(struct isp_ctx *ctx)
{
	uintptr_t vi_sel = ctx->phys_regs[ISP_BLK_ID_PRE_RAW_VI_SEL];
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_1 vi_sel_1;
	int pipe = ctx->cfg_info.slot.pipe;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_11 vi_reg_11;
	u8 bayer_fmt = ctx->pipe[pipe].cfg.rgb_color_mode;

	/* tile mode: 写 per-tile pre_raw_vi_sel 值 */
	if (ctx->pipe[pipe].hw_param.tile_num > 1) {
		struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
		int idx = ctx->pipe[pipe].tile_idx;

		vi_sel_1.raw = 0;
		vi_sel_1.bits.frame_widthm1 = tp->tw[idx] - 1;
		vi_sel_1.bits.frame_heightm1 = tp->th[idx] - 1;
		ISP_WR_REG(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_1, vi_sel_1.raw);

		if (ctx->pipe[pipe].cfg.is_dpcm_on) {
			/* dpcm tile: per-tile dpcm config (sel0/sel9 from dpcm calc; Excel DPCM8
			 * writes sel9.frame_widthm1_dpcm, NOT sel1).
			 * sel0/sel9 用 ISP_WR_BITS 只写 calc 赋值的字段，避免整写清零
			 * csi_in_format / yuv_swap_en / dpcm_rx_xstr / ring_buff_xxx /
			 * crop_enable_xxx 等 per-frame/sensor 配置 (Excel 无 per-tile 值). */
			struct isp_dpcm_tile_cfg *c = &tp->tile[idx].dpcm;

			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dpcm_tile_mode_en,
				    c->sel0.bits.dpcm_tile_mode_en);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, tile_number,
				    c->sel0.bits.tile_number);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dpcm_bypass,
				    c->sel0.bits.dpcm_bypass);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, fake_pix_bypass,
				    c->sel0.bits.fake_pix_bypass);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dma_ld_dpcm_mode,
				    c->sel0.bits.dma_ld_dpcm_mode);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_9, frame_widthm1_dpcm,
				    c->sel9.bits.frame_widthm1_dpcm);
		} else {
			/* sel0: non-dpcm (csi_in_format + dpcm off) */
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, csi_in_format,
				    ctx->pipe[pipe].cfg.is_yuv_sensor ? 1 : 0);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dma_ld_dpcm_mode, 0);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dpcm_rx_xstr, 0);
		}

		vi_pr(VI_DBG, "  T%d: VI_SEL in tile_num=%d is_left=%d tw=%d th=%d dpcm=%d yuv_sensor=%d\n",
		      idx, tp->tile_num, tp->is_left[idx], tp->tw[idx], tp->th[idx],
		      ctx->pipe[pipe].cfg.is_dpcm_on, ctx->pipe[pipe].cfg.is_yuv_sensor);
	} else {
		vi_sel_1.raw = 0;
		vi_sel_1.bits.frame_widthm1 = ctx->cfg_info.img.w - 1;
		vi_sel_1.bits.frame_heightm1 = ctx->cfg_info.img.h - 1;
		ISP_WR_REG(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_1, vi_sel_1.raw);

		if (ctx->pipe[pipe].cfg.is_yuv_sensor) { //YUV sensor
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, csi_in_format, 1);
			//dpcm off
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dma_ld_dpcm_mode, 0);
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dpcm_rx_xstr, 0);
		} else { //RGB sensor
			ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, csi_in_format, 0);
			if (!_is_all_online(ctx) && ctx->pipe[pipe].cfg.is_dpcm_on) {
				ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dma_ld_dpcm_mode, 7);
				ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dpcm_rx_xstr, 8191);
			} else {
				ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dma_ld_dpcm_mode, 0);
				ISP_WR_BITS(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_0, dpcm_rx_xstr, 0);
			}
		}

		vi_reg_11.raw = ISP_RD_REG(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_11);
		vi_reg_11.bits.ai_isp_transform_en = ctx->cfg_info.ai_cfg.is_raw_planar;
		vi_reg_11.bits.bayer_type = bayer_fmt;
		vi_reg_11.bits.in_format_le = ctx->cfg_info.ai_cfg.fmt;
		vi_reg_11.bits.in_format_se = ctx->cfg_info.ai_cfg.fmt;
		vi_reg_11.bits.round_mode_le = ctx->cfg_info.ai_cfg.round;
		vi_reg_11.bits.round_mode_se = ctx->cfg_info.ai_cfg.round;
		ISP_WR_REG(vi_sel, reg_pre_raw_vi_sel_t, pre_raw_vi_sel_11, vi_reg_11.raw);

		vi_pr(VI_DBG, "  NT: VI_SEL in img=%dx%d bayer=%d yuv_sensor=%d dpcm=%d all_online=%d\n",
		      ctx->cfg_info.img.w, ctx->cfg_info.img.h, bayer_fmt,
		      ctx->pipe[pipe].cfg.is_yuv_sensor, ctx->pipe[pipe].cfg.is_dpcm_on,
		      _is_all_online(ctx));
	}
}

/*******************************************************************************
 *	FBC TNR SW mode helper
 ******************************************************************************/
void ispblk_fbc_tnr_hw_mode(struct isp_ctx *ctx)
{
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_C, false);
}


/*******************************************************************************
 *	Pre VI Sel YUV bypass config
 ******************************************************************************/
void ispblk_pre_vi_sel_yuv_config(struct isp_ctx *ctx, u64 buf_addr,
				  enum sop_isp_raw raw_num)
{
	ispblk_dma_yuv_bypass_config(ctx, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE,
				     buf_addr, raw_num);
}

/*******************************************************************************
 *	Dump blocks init (cv190x)
 ******************************************************************************/
void ispblk_dump_blocks_init(struct isp_ctx *ctx, void *blocks, u32 max_blocks)
{
	struct isp_dump_info *_blocks = (struct isp_dump_info *)blocks;

	(void)max_blocks;
#define BLK_INFO(_para, _name, _struct) \
	do {\
		_para[ISP_BLK_ID_##_name].phy_base = ISP_BLK_BA_##_name + ISP_TOP_PHY_REG_BASE;\
		_para[ISP_BLK_ID_##_name].reg_base = ctx->phys_regs[ISP_BLK_ID_##_name];\
		_para[ISP_BLK_ID_##_name].blk_size = sizeof(struct _struct) / 4;\
	} while (0)

	BLK_INFO(_blocks, PRE_RAW_FE0, reg_pre_raw_fe_t);
	BLK_INFO(_blocks, CSIBDG0, reg_isp_csi_bdg_t);
	BLK_INFO(_blocks, DMA_CTL_CSI0_BDG0, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CSI0_BDG1, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CSI0_BDG2, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CSI0_BDG3, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, PRE_RAW_FE1, reg_pre_raw_fe_t);
	BLK_INFO(_blocks, CSIBDG1, reg_isp_csi_bdg_t);
	BLK_INFO(_blocks, DMA_CTL_CSI1_BDG0, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, WDMA_CORE1, reg_wdma_core_t);

	BLK_INFO(_blocks, RAWTOP0, reg_raw_top0_t);
	BLK_INFO(_blocks, RAWTOP1, reg_raw_top1_t);
	BLK_INFO(_blocks, LSC, reg_isp_lsc_t);
	BLK_INFO(_blocks, DMA_CTL_CLSC_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_AE_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, BNR, reg_bnr_t);
	BLK_INFO(_blocks, BLC_DG_WB, reg_blc_dg_wb_t);
	BLK_INFO(_blocks, DPC, reg_isp_dpc_t);
	BLK_INFO(_blocks, AF, reg_isp_af_t);
	BLK_INFO(_blocks, DMA_CTL_AF_W, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, LSCR, reg_isp_lscr_t);
	BLK_INFO(_blocks, DMA_CTL_LSCR_HIST, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DRC, reg_drc_t);
	BLK_INFO(_blocks, DMA_CTL_DRC_POLY_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_DRC_POLY_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, CFA, reg_cfa_t);

	BLK_INFO(_blocks, RGBTOP, reg_rgb_top_t);
	BLK_INFO(_blocks, PRE_EE_EXT, reg_ee_ext_t);
	BLK_INFO(_blocks, CCM, reg_isp_ccm_t);
	BLK_INFO(_blocks, RGBGAMMA, reg_isp_gamma_t);
	BLK_INFO(_blocks, RGB_DITHER, reg_isp_rgb_dither_t);
	// BLK_INFO(_blocks, CLUT, reg_isp_clut_t); // not available in cv190x
	BLK_INFO(_blocks, CSC, reg_isp_csc_t);

	BLK_INFO(_blocks, YUVTOP, reg_yuv_top_t);
	BLK_INFO(_blocks, YUV_DITHER, reg_isp_yuv_dither_t);
	BLK_INFO(_blocks, PRE_EE_FRONT, reg_ee_add_t);
	BLK_INFO(_blocks, PRE_EE_BACK, reg_ee_add_back_t);
	BLK_INFO(_blocks, LDCI, reg_ldci_t);
	BLK_INFO(_blocks, DMA_CTL_LDCI_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_LDCI_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, LDCI_MAP_CORE, reg_ldci_map_lut_t);
	BLK_INFO(_blocks, TNR, reg_matf_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_C, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_MO, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_C, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_MO, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, CNR, reg_cnr_t);
	BLK_INFO(_blocks, DMA_CTL_CNR_Y_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CNR_Y_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, HSV_CCTRL, reg_hsv_t);
	BLK_INFO(_blocks, CA, reg_ca_t);
	BLK_INFO(_blocks, CA_LITE, reg_ca_lite_t);
	BLK_INFO(_blocks, POST_EE, reg_isp_ee_t);
	BLK_INFO(_blocks, YCURVE, reg_isp_ycurv_t);
	BLK_INFO(_blocks, YUV_CROP_Y, reg_crop_t);
	BLK_INFO(_blocks, DMA_CTL_YUV_CROP_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, YUV_CROP_C, reg_crop_t);
	BLK_INFO(_blocks, DMA_CTL_YUV_CROP_C, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, ISPTOP, reg_isp_top_t);
	BLK_INFO(_blocks, RDMA_CORE1, reg_rdma_core_t);
	BLK_INFO(_blocks, PRE_RAW_VI_SEL, reg_pre_raw_vi_sel_t);
	BLK_INFO(_blocks, DMA_CTL_PRE_RAW_VI_SEL_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_VI_SEL_DPCM_RX, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, PRE_RAW_VI_SEL_CROP_LE, reg_crop_t);
#undef BLK_INFO
}

/*******************************************************************************
 *	Dump register (cv190x) — chip op
 ******************************************************************************/
static int dump_register_cv190x(struct isp_ctx *ctx, int pipe, void *addr, int *size)
{
	static struct isp_dump_info m_block[256];
	uint32_t i = 0, j = 0;
	int ret = 0;
	int pos = JSON_START_POS;
	int val = 0;
	char name[32] = {0};
	uint32_t length = 0;
	uintptr_t reg_base;
	uintptr_t reg_addr;
	uint32_t data;

	ispblk_dump_blocks_init(ctx, m_block, 256);

	pos += sprintf(addr + pos, "{\n");

	for (i = 0; i < ISP_BLK_ID_MAX; i++) {
		if (!m_block[i].reg_base)
			continue;
		pos += sprintf(addr + pos, "\t\"0x%08X\": {\n", (uint32_t)m_block[i].phy_base);

		for (j = 0; j < m_block[i].blk_size; j++) {
			val = ISP_RD_REG_BA((uintptr_t)(m_block[i].reg_base + j * 0x4));
			pos += sprintf(addr + pos, "\t\t\"h%02x\": %u,\n", (j * 4), val);
		}

		pos += sprintf(addr + pos, "\t\t\"size\": %u\n\t},\n", m_block[i].blk_size);
	}

	//DPC
	{
		uint32_t *data_dpc = NULL;

		length = 4095;

		data_dpc = osal_vmalloc(sizeof(uint32_t) * length);

		if (data_dpc) {
			reg_base = m_block[ISP_BLK_ID_DPC].reg_base;

			DUMP_LUT_BASE(data_dpc, 0xFFFFFF, 0x48, 0x4C, 0x4C);

			snprintf(name, sizeof(name), "dpc_tbl");
			FPRINTF_TBL(data_dpc);

			osal_vfree(data_dpc);

			vi_pr(VI_DBG, "DPC\n");
		}
	}

	//rgbgamma
	{
		struct gamma_tbl rgb_gamma = {
			.name = "rgb_gamma",
			.length = 82,
			.addr = m_block[ISP_BLK_ID_RGBGAMMA].reg_base,
			.enable = {
				.addr_ofs = 0x0,
				.val_ofs = 0,
			},
			.shdw_sel = {
				.addr_ofs = 0x0,
				.val_ofs = 1,
			},
			.force_clk_enable = {
				.addr_ofs = 0x0,
				.val_ofs = 2,
			},
			.prog_en = {
				.addr_ofs = 0x4,
				.val_ofs = 8,
			},
			.raddr = {
				.addr_ofs = 0x14,
				.mask = 0xFF,
				.val_ofs = 12,
			},
			.rdata_r = {
				.addr_ofs = 0x18,
				.val_ofs = 31,
				.mask = 0xFFF,
			},
			.rdata_gb = {
				.addr_ofs = 0x1C,
				.val_ofs = 16,
				.mask = 0xFFF,
			},
		};

		_dump_gamma_table(addr, &rgb_gamma, &pos);

		vi_pr(VI_DBG, "RGB_GAMMA\n");
	}

	//LDCI map
	{
		uint32_t *dci_map = NULL;

		length = 256;
		dci_map = osal_vmalloc(sizeof(uint32_t) * length);

		if (dci_map) {
			reg_base = m_block[ISP_BLK_ID_LDCI_MAP_CORE].reg_base;

			SET_REGISTER_COMMON(0x0, 16, 1); // reg_prog_en

			SET_REGISTER_COMMON(0x8, 16, 1); // rsel

			for (i = 0 ; i < length; i++) {
				reg_addr = reg_base + 0x8;
				data = (ISP_RD_REG_BA(reg_addr) & ~(0xFF00)) | (i << 8); // reg_lut_dbg_raddr[0,9]
				data = (data | 0x1); // reg_lut_dbg_read_en_1t
				ISP_WR_REG_BA(reg_addr, data);

				reg_addr = reg_base + 0x8; // reg_lut_dbg_rdata
				data = ISP_RD_REG_BA(reg_addr);
				dci_map[i] = (data >> 24) & 0xFF;
			}

			SET_REGISTER_COMMON(0x8, 16, 0); // rsel
			SET_REGISTER_COMMON(0x0, 16, 0); // reg_prog_en

			snprintf(name, sizeof(name), "dci_map");
			FPRINTF_TBL(dci_map);

			osal_vfree(dci_map);

			vi_pr(VI_DBG, "LDCI map\n");
		}
	}

	//cacp
	{
		uint32_t *data_cacp_y = NULL;
		uint32_t *data_cacp_u = NULL;
		uint32_t *data_cacp_v = NULL;
		uint8_t enable = 0;
		uint8_t shdw_sel = 0;
		uint8_t ca_cp_mode = 0;

		length = 256;
		reg_base = m_block[ISP_BLK_ID_CA].reg_base;

		data_cacp_y = osal_vmalloc(sizeof(uint32_t) * length);
		data_cacp_u = osal_vmalloc(sizeof(uint32_t) * length);
		data_cacp_v = osal_vmalloc(sizeof(uint32_t) * length);

		if (!data_cacp_y || !data_cacp_u || !data_cacp_v)
			goto cleanup_cacp;

		GET_REGISTER_COMMON(0x0, 0, enable);
		GET_REGISTER_COMMON(0x0, 4, shdw_sel);
		GET_REGISTER_COMMON(0x0, 1, ca_cp_mode);

		SET_REGISTER_COMMON(0x0, 0, 0); // reg_cacp_enable
		SET_REGISTER_COMMON(0x0, 4, 0); // reg_cacp_shdw_read_sel
		// WAIT_IP_DISABLE(0x0, 0);
		SET_REGISTER_COMMON(0x0, 3, 1); // reg_cacp_mem_sw_mode

		for (i = 0 ; i < length; i++) {
			reg_addr = reg_base + 0x0C;
			data = (ISP_RD_REG_BA(reg_addr) & ~0xFF) | i;
			ISP_WR_REG_BA(reg_addr, data);

			reg_addr = reg_base + 0x0C;
			data = (ISP_RD_REG_BA(reg_addr) | (0x1 << 31));
			ISP_WR_REG_BA(reg_addr, data);

			reg_addr = reg_base + 0x10;
			data = ISP_RD_REG_BA(reg_addr);

			if (ca_cp_mode) {
				data_cacp_y[i] = ((data >> 16) & 0xFF);
				data_cacp_u[i] = ((data >> 8) & 0xFF);
				data_cacp_v[i] = (data & 0xFF);
			} else {
				data_cacp_y[i] = (data & 0x7FF);
			}
		}

		if (ca_cp_mode) {
			snprintf(name, sizeof(name), "ca_cp_y");
			FPRINTF_TBL(data_cacp_y);
			snprintf(name, sizeof(name), "ca_cp_u");
			FPRINTF_TBL(data_cacp_u);
			snprintf(name, sizeof(name), "ca_cp_v");
			FPRINTF_TBL(data_cacp_v);
		} else {
			snprintf(name, sizeof(name), "ca_y_ratio");
			FPRINTF_TBL(data_cacp_y);
		}

		SET_REGISTER_COMMON(0x0, 3, 0);  // reg_cacp_mem_sw_mode
		SET_REGISTER_COMMON(0x0, 4, shdw_sel); // reg_cacp_shdw_read_sel
		SET_REGISTER_COMMON(0x0, 0, enable); // reg_cacp_enable

cleanup_cacp:
		osal_vfree(data_cacp_y);
		osal_vfree(data_cacp_u);
		osal_vfree(data_cacp_v);

		vi_pr(VI_DBG, "cacp\n");
	}

	//YCURVE
	{
		uint8_t r_sel = 0;
		uint32_t *data_ycurve = NULL;

		length = 64;
		data_ycurve = osal_vmalloc(sizeof(uint32_t) * length);

		if (data_ycurve) {
			reg_base = m_block[ISP_BLK_ID_YCURVE].reg_base;

			SET_REGISTER_COMMON(0x4, 8, 1); // reg_ycur_prog_en

			GET_REGISTER_COMMON(0x4, 4, r_sel);
			vi_pr(VI_DBG, "mem[%d] work, mem[%d] IDLE\n", r_sel, r_sel ^ 0x1);
			//SET_REGISTER_COMMON(0x14, 12, r_sel ^ 0x1);
			SET_REGISTER_COMMON(0x14, 12, r_sel);

			for (i = 0 ; i < length; i++) {
				reg_addr = reg_base + 0x14;
				data = (ISP_RD_REG_BA(reg_addr) & ~(0x3F)) | i;
				ISP_WR_REG_BA(reg_addr, data);

				reg_addr = reg_base + 0x18;
				data = (ISP_RD_REG_BA(reg_addr) | (0x1 << 31));
				ISP_WR_REG_BA(reg_addr, data);

				reg_addr = reg_base + 0x18;
				data = ISP_RD_REG_BA(reg_addr);
				data_ycurve[i] = (data & 0xFF);
			}

			SET_REGISTER_COMMON(0x4, 8, 0); // reg_ycur_prog_en

			snprintf(name, sizeof(name), "ycurve");
			FPRINTF_TBL(data_ycurve);

			osal_vfree(data_ycurve);

			vi_pr(VI_DBG, "ycurve\n");
		}
	}

	pos += sprintf(addr + pos, "\t\"end\": {}\n");
	pos += sprintf(addr + pos, "}");

	// Store size in first 4 bytes (little-endian)
	*size = pos;
	((uint8_t *)addr)[0] = (*size) & 0xFF;
	((uint8_t *)addr)[1] = ((*size) >> 8) & 0xFF;
	((uint8_t *)addr)[2] = ((*size) >> 16) & 0xFF;
	((uint8_t *)addr)[3] = ((*size) >> 24) & 0xFF;

	return ret;
}

static void pre_fe_init_cv190x(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	ispblk_preraw_fe_config(ctx, raw_num);

	if (ctx->csi[raw_num].cfg.is_yuv_sensor) {
		ispblk_csibdg_yuv_bypass_config(ctx, raw_num);
		ispblk_isptop_fe_config(ctx, raw_num, false);
		ispblk_csibdg_crop_update(ctx, raw_num, true);
	} else {
		ispblk_isptop_fe_config(ctx, raw_num, ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_ISP);
		ispblk_csibdg_config(ctx, raw_num);
		ispblk_csibdg_crop_update(ctx, raw_num, !ctx->csi[raw_num].cfg.is_mux_dev);
		ispblk_csibdg_wdma_crop_config(ctx, raw_num, ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0],
						ctx->csi[raw_num].cfg.is_mux_dev);
	}
}

static const struct vi_chip_ops cv190x_ops = {
	.preraw_max = ISP_PRERAW_MAX,
	.fe_chn_max = ISP_FE_CHN_MAX,
	.max_pipe_num = VI_MAX_PIPE_NUM,
	.max_chn_num = VI_MAX_CHN_NUM,

	.rawtop_init = rawtop_init_cv190x,
	.rgbtop_init = rgbtop_init_cv190x,
	.yuvtop_init = yuvtop_init_cv190x,

	.csi_dma_set_sw_mode = csi_dma_set_sw_mode_cv190x,
	.isp_dma_set_sw_mode = isp_dma_set_sw_mode_cv190x,

	.post_dma_update = post_dma_update_cv190x,
	.post_sts_buf_swap = post_sts_buf_swap_cv190x,
	.post_update_setting = cv190x_post_update_setting,
	.pre_fe_sts_buf_swap = NULL, /* pre_fe_sts_buf_swap_cv190x, */
	.pre_fe_init = pre_fe_init_cv190x,
	/* fe_raw_dump_suspend/resume 不填(NULL)：cv190x CLSC 在 raw_top，不在 FE dump 路径 */

	.tile_ops = &cv190x_tile_ops,
	.dump_register = dump_register_cv190x,
	.isr_decode = cv190x_isr_decode,
};

const struct vi_chip_ops *vi_get_chip_ops(void)
{
	return &cv190x_ops;
}
