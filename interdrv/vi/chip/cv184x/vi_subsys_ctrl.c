#include "vi_reg.h"
#include "vi_subsys_ctrl.h"
#include "vi_fe_ip_ctrl.h"
#include "vi_drv.h"
#include "base_ctx.h"
#include "vi_dump_common.h"

#ifdef __KERNEL__
#include <linux/kernel.h>
#else
#include <stdio.h>
#endif

/*******************************************************************************
 *	Subsys config
 ******************************************************************************/
void ispblk_isptop_fe_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num, bool en)
{
	uintptr_t isptopb = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	union reg_isp_top_ctrl_mode_sel0 trig_sel0;
	union reg_isp_top_ctrl_mode_sel1 trig_sel1;
	union reg_isp_top_ip_enable3 ip_enable3;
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
	switch (raw_num) {
	case ISP_PRERAW0:
		ip_enable3.bits.csi0_ae_l_enable = en;
		ip_enable3.bits.csi0_ae_s_enable = en;
		ip_enable3.bits.csi0_clsc_l_enable = en;
		ip_enable3.bits.csi0_clsc_s_enable = en;
		trig_sel0.bits.trig_str_sel_fe0 = pre_fe_trig_by_hw;
		trig_sel0.bits.shaw_up_sel_fe0 = pre_fe_trig_by_hw;
		trig_sel1.bits.pq_up_sel_fe0 = pre_fe_trig_by_hw;
		break;
	case ISP_PRERAW1:
		ip_enable3.bits.csi1_ae_l_enable = en;
		ip_enable3.bits.csi1_ae_s_enable = en;
		ip_enable3.bits.csi1_clsc_l_enable = en;
		ip_enable3.bits.csi1_clsc_s_enable = en;
		trig_sel0.bits.trig_str_sel_fe1 = pre_fe_trig_by_hw;
		trig_sel0.bits.shaw_up_sel_fe1 = pre_fe_trig_by_hw;
		trig_sel1.bits.pq_up_sel_fe1 = pre_fe_trig_by_hw;
		break;
	case ISP_PRERAW2:
		ip_enable3.bits.csi2_ae_l_enable = en;
		ip_enable3.bits.csi2_ae_s_enable = en;
		ip_enable3.bits.csi2_clsc_l_enable = en;
		ip_enable3.bits.csi2_clsc_s_enable = en;
		trig_sel0.bits.trig_str_sel_fe2 = pre_fe_trig_by_hw;
		trig_sel0.bits.shaw_up_sel_fe2 = pre_fe_trig_by_hw;
		trig_sel1.bits.pq_up_sel_fe2 = pre_fe_trig_by_hw;
		break;
	default:
		// No action is required for the default case as it handles unsupported raw_num values.
		break;
	}

	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel0, trig_sel0.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, ctrl_mode_sel1, trig_sel1.raw);
	ISP_WR_REG(isptopb, reg_isp_top_t, ip_enable3, ip_enable3.raw);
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

	//pre_fe2
	ev0_en.bits.frame_done_enable_fe2	= 0x3;
	ev2_en.bits.frame_start_enable_fe2	= 0x3;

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
	scene_ctrl.bits.multi_sensor_enable	= ctx->is_multi_sensor;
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
	mode_sel0.bits.trig_str_sel_fe2  = 0x3;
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
	uintptr_t wdma_com_2 = ctx->phys_regs[ISP_BLK_ID_WDMA_CORE2];
	uintptr_t wdma_com_3 = ctx->phys_regs[ISP_BLK_ID_WDMA_CORE3];
	uintptr_t rdma_com_1 = ctx->phys_regs[ISP_BLK_ID_RDMA_CORE1];
	uintptr_t rdma_com_2 = ctx->phys_regs[ISP_BLK_ID_RDMA_CORE2];
	uintptr_t rdma_com_3 = ctx->phys_regs[ISP_BLK_ID_RDMA_CORE3];
	struct _dma_dbg_i data = {0};

	data.wdma_err[0]  = ISP_RD_REG(wdma_com_1, reg_wdma_core_t, norm_status0);
	data.wdma_idle[0] = ISP_RD_REG(wdma_com_1, reg_wdma_core_t, norm_status1);

	data.wdma_err[1]  = ISP_RD_REG(wdma_com_2, reg_wdma_core_t, norm_status0);
	data.wdma_idle[1] = ISP_RD_REG(wdma_com_2, reg_wdma_core_t, norm_status1);

	data.wdma_err[2]  = ISP_RD_REG(wdma_com_3, reg_wdma_core_t, norm_status0);
	data.wdma_idle[2] = ISP_RD_REG(wdma_com_3, reg_wdma_core_t, norm_status1);

	data.rdma_err[0]  = ISP_RD_REG(rdma_com_1, reg_rdma_core_t, norm_status0);
	data.rdma_idle[0] = ISP_RD_REG(rdma_com_1, reg_rdma_core_t, norm_status1);

	data.rdma_err[1]  = ISP_RD_REG(rdma_com_2, reg_rdma_core_t, norm_status0);
	data.rdma_idle[1] = ISP_RD_REG(rdma_com_2, reg_rdma_core_t, norm_status1);

	data.rdma_err[2]  = ISP_RD_REG(rdma_com_3, reg_rdma_core_t, norm_status0);
	data.rdma_idle[2] = ISP_RD_REG(rdma_com_3, reg_rdma_core_t, norm_status1);

	data.wdma_cnt = 3;
	data.rdma_cnt = 3;
	return data;
}

/*******************************************************************************
 *	DMA SW Mode — CSI side
 ******************************************************************************/
void csi_dma_set_sw_mode_cv184x(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);

	switch (phy_raw) {
	case ISP_PRERAW0:
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG0, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG1, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG2, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG3, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE0_CLSC_LE, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE0_AE_HIST_LE, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE0_AE_HIST_SE, false);
		if (ctx->is_ai_isp) {
			ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG0_GB, false);
			ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG0_GR, false);
			ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI0_BDG0_R, false);
		}
		break;
	case ISP_PRERAW1:
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI1_BDG0, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI1_BDG1, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE1_CLSC_LE, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE1_AE_HIST_LE, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE1_AE_HIST_SE, false);
		break;
	case ISP_PRERAW2:
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CSI2_BDG0, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE2_CLSC_LE, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_FE2_AE_HIST_LE, false);
		break;
	case ISP_PRERAW_LITE0:
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_BT0_LITE0, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_BT0_LITE1, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_BT0_LITE2, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_BT0_LITE3, false);
		break;
	default:
		vi_pr(VI_ERR, "raw_num(%d) is wrong\n", raw_num);
		break;
	}
}

/*******************************************************************************
 *	DMA SW Mode — ISP side
 ******************************************************************************/
void isp_dma_set_sw_mode_cv184x(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE,
			_is_fe_post_slice(ctx) || ctx->is_ai_isp ? false : true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE,
			_is_fe_post_slice(ctx) || ctx->is_ai_isp ? false : true);

	if (ctx->is_ai_isp) {
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE_GB, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE_GR, false);
		ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE_R, false);
	}

	/* RAWTOP */
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_AF_W, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LSCR_HIST, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_DRC_POLY_R, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_DRC_POLY_W, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_DRC_HIST, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CLUT_R, false);

	/* YUVTOP */
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LDCI_HIST, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LDCI_W, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_LDCI_R, false);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_C, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_MV, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_MO, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_FCB, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_ST_MSP, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_RESIZE, false);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CNR_Y_W, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CNR_Y_R, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CNR_C_W, true);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_CNR_C_R, true);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_Y, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_C, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_MV, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_MO, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_TNR_LD_FCB, false);

	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_Y, false);
	ispblk_dma_set_sw_mode(ctx, ISP_BLK_ID_DMA_CTL_YUV_CROP_C, false);
}

/*******************************************************************************
 *	Chip Ops Instance
 ******************************************************************************/
int rawtop_init_cv184x(struct isp_ctx *ctx);
int rgbtop_init_cv184x(struct isp_ctx *ctx);
int yuvtop_init_cv184x(struct isp_ctx *ctx);

/*******************************************************************************
 *	Post DMA Update — consolidated post-frame DMA config
 ******************************************************************************/
void post_dma_update_cv184x(struct isp_ctx *ctx, u8 pipe, u32 frm_num)
{
	u64 drc_poly, ldci_lmap_cur, ldci_lmap_pre, clut;
	u64 cnr_y, cnr_c;
	u64 r_y_addr, r_uv_addr, w_y_addr, w_uv_addr;
	u64 w_mv_addr, r_mv_addr, w_mo_addr, r_mo_addr;
	u64 w_fcb_addr, r_fcb_addr;
	u8 cur_idx, pre_idx, msp_idx;

	if (!ctx->pipe[pipe].cfg.is_yuv_sensor) {
		// DRC poly
		drc_poly = ctx->pipe[pipe].bufpool.addrs.drc_poly[BUF_IDX0];
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_DRC_POLY_W, drc_poly);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_DRC_POLY_R, drc_poly);

		// LDCI lmap
		cur_idx = frm_num % BUF_MAX;
		pre_idx = (frm_num + 1) % BUF_MAX;
		ldci_lmap_cur = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[cur_idx];
		ldci_lmap_pre = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[pre_idx];
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_W, ldci_lmap_cur);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_R, ldci_lmap_pre);

		// CLUT
		clut = ctx->pipe[pipe].bufpool.addrs.clut;
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CLUT_R, clut);

		// 3DNR
		if (ctx->is_3dnr_on) {
			r_y_addr = w_y_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_Y][BUF_IDX0];
			r_uv_addr = w_uv_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_C][BUF_IDX0];
			r_mv_addr = w_mv_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MV][BUF_IDX0];
			r_mo_addr = w_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][BUF_IDX0];
			r_fcb_addr = w_fcb_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_FCB][BUF_IDX0];

			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, w_y_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_Y, r_y_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C, w_uv_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_C, r_uv_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MV, w_mv_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_MV, r_mv_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MO, w_mo_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_MO, r_mo_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_FCB, w_fcb_addr);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_FCB, r_fcb_addr);
		}

		// MSP
		msp_idx = osal_div_u64_rem(frm_num, MSP_BUF_MAX);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MSP,
				  ctx->pipe[pipe].bufpool.addrs.msp[MOTION_MASTER_CHN][msp_idx]);
		ispblk_mctf_resize_config(ctx, pipe,
					  ctx->pipe[pipe].bufpool.addrs.msp[MOTION_SLAVE_CHN][msp_idx],
					  osal_atomic_read(&ctx->pipe[pipe].cfg.resize_en));

		// CNR
		cnr_y = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y];
		cnr_c = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_C];
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_W, cnr_y);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_R, cnr_y);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_C_W, cnr_c);
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_C_R, cnr_c);

		// YUV crop output
		ispblk_yuvcrop_output_config(ctx, pipe);
	} else {
		if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_ISP) {
			if (ctx->is_3dnr_on) {
				r_y_addr = w_y_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_Y][BUF_IDX0];
				r_uv_addr = w_uv_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_C][BUF_IDX0];
				r_mv_addr = w_mv_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MV][BUF_IDX0];
				r_mo_addr = w_mo_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_MO][BUF_IDX0];
				r_fcb_addr = w_fcb_addr = ctx->pipe[pipe].bufpool.addrs.tdnr[TNR_ST_FCB][BUF_IDX0];

				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y, w_y_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_Y, r_y_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C, w_uv_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_C, r_uv_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MV, w_mv_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_MV, r_mv_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MO, w_mo_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_MO, r_mo_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_FCB, w_fcb_addr);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_LD_FCB, r_fcb_addr);

				msp_idx = osal_div_u64_rem(frm_num, MSP_BUF_MAX);
				ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MSP,
						  ctx->pipe[pipe].bufpool.addrs.msp[MOTION_MASTER_CHN][msp_idx]);
				ispblk_mctf_resize_config(ctx, pipe,
							  ctx->pipe[pipe].bufpool.addrs.msp[MOTION_SLAVE_CHN][msp_idx],
							  osal_atomic_read(&ctx->pipe[pipe].cfg.resize_en));
			}

			cur_idx = frm_num % BUF_MAX;
			pre_idx = (frm_num + 1) % BUF_MAX;
			ldci_lmap_cur = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[cur_idx];
			ldci_lmap_pre = ctx->pipe[pipe].bufpool.addrs.ldci_lmap[pre_idx];
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_W, ldci_lmap_cur);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_R, ldci_lmap_pre);

			cnr_y = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_Y];
			cnr_c = ctx->pipe[pipe].bufpool.addrs.cnr[ISP_CNR_C];
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_W, cnr_y);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_R, cnr_y);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_C_W, cnr_c);
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_C_R, cnr_c);

			ispblk_yuvcrop_output_config(ctx, pipe);
		}
	}
}

/*******************************************************************************
 *	Post Stats Buffer Swap
 ******************************************************************************/
void post_sts_buf_swap_cv184x(struct isp_ctx *ctx, u8 pipe)
{
	struct _membuf *pool;
	unsigned long flags;
	u8 idx;

	pool = &ctx->pipe[pipe].bufpool;

	osal_spin_lock_irqsave(&pool->sync.post_sts_lock, &flags);
	if (pool->sync.post_sts_in_use == 1) {
		osal_spin_unlock_irqrestore(&pool->sync.post_sts_lock, &flags);
		vi_pr(VI_DBG, "post sts is in use\n");
		return;
	}
	pool->sync.post_sts_busy_idx ^= 1;
	osal_spin_unlock_irqrestore(&pool->sync.post_sts_lock, &flags);

	idx = pool->sync.post_sts_busy_idx ^ 1;

	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_AF_W, pool->sync.sts_mem[idx].af.phy_addr);
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LSCR_HIST, pool->sync.sts_mem[idx].lsc_hist.phy_addr);
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_DRC_HIST, pool->sync.sts_mem[idx].drc_hist.phy_addr);
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_HIST, pool->sync.sts_mem[idx].ldci_hist.phy_addr);
}

void pre_fe_sts_buf_swap_cv184x(struct isp_ctx *ctx,
				enum sop_isp_raw raw_num,
				enum sop_isp_fe_chn_num chn_num)
{
	struct _membuf *pool;
	unsigned long flags;
	u8 idx;
	enum sop_isp_raw phy_raw;
	u32 ae_dmaid;
	u64 ae_phy_addr;

	pool = &ctx->csi[raw_num].bufpool;

	osal_spin_lock_irqsave(&pool->sync.pre_fe_sts_lock, &flags);
	if (pool->sync.pre_fe_sts_in_use == 1) {
		osal_spin_unlock_irqrestore(&pool->sync.pre_fe_sts_lock, &flags);
		vi_pr(VI_DBG, "pre fe sts is in use\n");
		return;
	}

	if (chn_num == ISP_FE_CH0) {
		pool->sync.pre_fe_sts_busy_idx ^= 1;
	}

	osal_spin_unlock_irqrestore(&pool->sync.pre_fe_sts_lock, &flags);

	idx = pool->sync.pre_fe_sts_busy_idx;

	phy_raw = find_phy_raw_num(ctx, raw_num);
	ae_dmaid = ae_dma_find_hwid(phy_raw, chn_num);
	if (chn_num == ISP_FE_CH0) {
		ae_phy_addr = pool->sync.sts_mem[idx].ae_le.phy_addr;
	} else if (chn_num == ISP_FE_CH1) {
		ae_phy_addr = pool->sync.sts_mem[idx].ae_se.phy_addr;
	} else {
		vi_pr(VI_ERR, "invalid chn_num %d\n", chn_num);
		return;
	}

	ispblk_dma_setaddr(ctx, ae_dmaid, ae_phy_addr);
}

/*******************************************************************************
 *	YUV Crop DMA helpers
 ******************************************************************************/

int ispblk_clsc_dma_get_size(struct isp_ctx *ctx, u8 pipe)
{
	return ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_FE0_CLSC_LE);
}

int ispblk_clut_dma_get_size(struct isp_ctx *ctx, u8 pipe)
{
	return ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_CLUT_R);
}

/*******************************************************************************
 *	Pre VI Sel DMA helpers
 ******************************************************************************/
void ispblk_pre_vi_sel_buf_config(struct isp_ctx *ctx, u8 pipe,
				  u64 le_addr, u32 le_size, bool is_raw_planar,
				  u64 se_addr, u32 se_size)
{
	if (is_raw_planar) {
		// AI ISP planar: split buffer into 4 planes
		ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE + 3, le_addr);
		ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE + 2, le_addr + le_size / 4);
		ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE + 0, le_addr + (le_size * 2) / 4);
		ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE + 1, le_addr + (le_size * 3) / 4);
		if (se_addr) {
			ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE + 3, se_addr);
			ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE + 2, se_addr + le_size / 4);
			ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE + 0, se_addr + le_size / 2);
			ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE + 1, se_addr + (le_size * 3) / 4);
		}
	} else {
		ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE, le_addr);
		if (se_addr)
			ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE, se_addr);
	}
}

void ispblk_pre_vi_sel_dma_config(struct isp_ctx *ctx, u8 pipe, u64 le_addr, u64 se_addr)
{
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE, le_addr);
	ispblk_dma_config(ctx, pipe, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE, se_addr);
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
	ispblk_dma_yuv_bypass_config(ctx, ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE,
				     buf_addr, raw_num);
}

/*******************************************************************************
 *	Dump blocks init (cv184x)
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
	BLK_INFO(_blocks, PRE_RAW_FE0_LSC0, reg_isp_lsc_t);
	BLK_INFO(_blocks, PRE_RAW_FE0_LSC1, reg_isp_lsc_t);
	BLK_INFO(_blocks, DMA_CTL_FE0_CLSC_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, AE_HIST_FE0, reg_isp_ae_hist_t);
	BLK_INFO(_blocks, DMA_CTL_FE0_AE_HIST_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_FE0_AE_HIST_SE, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, PRE_RAW_FE1, reg_pre_raw_fe_t);
	BLK_INFO(_blocks, CSIBDG1, reg_isp_csi_bdg_t);
	BLK_INFO(_blocks, DMA_CTL_CSI1_BDG0, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CSI1_BDG1, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, PRE_RAW_FE1_LSC0, reg_isp_lsc_t);
	BLK_INFO(_blocks, PRE_RAW_FE1_LSC1, reg_isp_lsc_t);
	BLK_INFO(_blocks, DMA_CTL_FE1_CLSC_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, AE_HIST_FE1, reg_isp_ae_hist_t);
	BLK_INFO(_blocks, DMA_CTL_FE1_AE_HIST_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_FE1_AE_HIST_SE, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, PRE_RAW_FE2, reg_pre_raw_fe_t);
	BLK_INFO(_blocks, CSIBDG2, reg_isp_csi_bdg_t);
	BLK_INFO(_blocks, DMA_CTL_CSI2_BDG0, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, PRE_RAW_FE2_LSC0, reg_isp_lsc_t);
	BLK_INFO(_blocks, DMA_CTL_FE2_CLSC_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, AE_HIST_FE2, reg_isp_ae_hist_t);
	BLK_INFO(_blocks, DMA_CTL_FE2_AE_HIST_LE, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, WDMA_CORE1, reg_wdma_core_t);
	BLK_INFO(_blocks, WDMA_CORE2, reg_wdma_core_t);
	BLK_INFO(_blocks, WDMA_CORE3, reg_wdma_core_t);
	BLK_INFO(_blocks, WDMA_CORE4, reg_wdma_core_t);

	BLK_INFO(_blocks, RAWTOP0, reg_raw_top0_t);
	BLK_INFO(_blocks, RAWTOP1, reg_raw_top1_t);
	BLK_INFO(_blocks, BNR, reg_isp_bnr_t);
	BLK_INFO(_blocks, FUSION, reg_fusion_t);
	BLK_INFO(_blocks, MAPCURVE, reg_map_curve_t);
	BLK_INFO(_blocks, BLC_DG_WB0, reg_blc_dg_wb_t);
	BLK_INFO(_blocks, BLC_DG_WB1, reg_blc_dg_wb_t);
	BLK_INFO(_blocks, DPC, reg_isp_dpc_t);
	BLK_INFO(_blocks, AF, reg_isp_af_t);
	BLK_INFO(_blocks, DMA_CTL_AF_W, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, LSCR, reg_isp_lscr_t);
	BLK_INFO(_blocks, DMA_CTL_LSCR_HIST, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DRC, reg_isp_drc_t);
	BLK_INFO(_blocks, DMA_CTL_DRC_POLY_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_DRC_POLY_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_DRC_HIST, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, CFA, reg_isp_cfa_t);

	BLK_INFO(_blocks, RGBTOP, reg_rgb_top_t);
	BLK_INFO(_blocks, PRE_EE_EXT, reg_ee_ext_t);
	BLK_INFO(_blocks, PFR, reg_pfr_t);
	BLK_INFO(_blocks, CCM, reg_isp_ccm_t);
	BLK_INFO(_blocks, RGBGAMMA, reg_isp_gamma_t);
	BLK_INFO(_blocks, RGB_DITHER, reg_isp_rgb_dither_t);
	BLK_INFO(_blocks, CLUT, reg_isp_clut_t);
	BLK_INFO(_blocks, CSC, reg_isp_csc_t);

	BLK_INFO(_blocks, YUVTOP, reg_yuv_top_t);
	BLK_INFO(_blocks, YUV_DITHER, reg_isp_yuv_dither_t);
	BLK_INFO(_blocks, PRE_EE_FRONT, reg_ee_add_t);
	BLK_INFO(_blocks, PRE_EE_BACK, reg_ee_add_back_t);
	BLK_INFO(_blocks, LDCI, reg_ldci_t);
	BLK_INFO(_blocks, DMA_CTL_LDCI_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_LDCI_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_LDCI_HIST, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, LDCI_MAP_CORE, reg_ldci_map_lut_t);
	BLK_INFO(_blocks, TNR, reg_isp_444_422_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_C, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_MO, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_MV, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_LD_FCB, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_C, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_MO, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_MV, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_FCB, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_TNR_ST_MSP, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, FBCE, reg_fbce_t);
	BLK_INFO(_blocks, FBCD, reg_fbcd_t);
	BLK_INFO(_blocks, CNR, reg_cnr_t);
	BLK_INFO(_blocks, DMA_CTL_CNR_Y_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CNR_C_W, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CNR_Y_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_CNR_C_R, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, CA, reg_ca_t);
	BLK_INFO(_blocks, CA_LITE, reg_ca_lite_t);
	BLK_INFO(_blocks, POST_EE, reg_isp_ee_t);
	BLK_INFO(_blocks, YCURVE, reg_isp_ycurv_t);
	BLK_INFO(_blocks, YUV_CROP_Y, reg_crop_t);
	BLK_INFO(_blocks, DMA_CTL_YUV_CROP_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, YUV_CROP_C, reg_crop_t);
	BLK_INFO(_blocks, DMA_CTL_YUV_CROP_C, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_YUV_RDMA_Y, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_YUV_RDMA_C, reg_isp_dma_ctl_t);

	BLK_INFO(_blocks, ISPTOP, reg_isp_top_t);
	BLK_INFO(_blocks, RDMA_CORE1, reg_rdma_core_t);
	BLK_INFO(_blocks, RDMA_CORE2, reg_rdma_core_t);
	BLK_INFO(_blocks, RDMA_CORE3, reg_rdma_core_t);
	BLK_INFO(_blocks, CSIBDG0_LITE, reg_isp_csi_bdg_lite_t);
	BLK_INFO(_blocks, DMA_CTL_BT0_LITE0, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_BT0_LITE1, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_BT0_LITE2, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_BT0_LITE3, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, PRE_RAW_VI_SEL, reg_pre_raw_vi_sel_t);
	BLK_INFO(_blocks, DMA_CTL_PRE_VI_SEL_LE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, DMA_CTL_PRE_VI_SEL_SE, reg_isp_dma_ctl_t);
	BLK_INFO(_blocks, PRE_RAW_VI_SEL_CROP_LE, reg_crop_t);
	BLK_INFO(_blocks, PRE_RAW_VI_SEL_CROP_SE, reg_crop_t);
#undef BLK_INFO
}

/*******************************************************************************
 *	Dump register (cv184x) — chip op
 ******************************************************************************/
static int dump_register_cv184x(struct isp_ctx *ctx, int pipe, void *addr, int *size)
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
			.length = 256,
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

	//clut
	{
		_dump_clut_table(ctx->pipe[pipe].bufpool.addrs.clut, addr, &pos);
		vi_pr(VI_DBG, "CLUT\n");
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

static void pre_fe_init_cv184x(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	if (ctx->csi[raw_num].cfg.is_yuv_sensor) {
		if (ctx->csi[raw_num].cfg.is_bt_demux)
			ispblk_csibdg_lite_config(ctx, raw_num);
		else
			ispblk_csibdg_yuv_bypass_config(ctx, raw_num);

		ispblk_isptop_fe_config(ctx, raw_num, false);
		ispblk_preraw_fe_config(ctx, raw_num);
		ispblk_csibdg_crop_update(ctx, raw_num, true);
		ispblk_clsc_config(ctx, raw_num, ISP_FE_CH0, false);
		ispblk_clsc_config(ctx, raw_num, ISP_FE_CH1, false);
		ispblk_aehist_config(ctx, raw_num, false);
	} else {
		ispblk_isptop_fe_config(ctx, raw_num, ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_ISP);
		ispblk_preraw_fe_config(ctx, raw_num);
		ispblk_csibdg_config(ctx, raw_num);
		ispblk_csibdg_crop_update(ctx, raw_num, !ctx->csi[raw_num].cfg.is_mux_dev);
		ispblk_csibdg_wdma_crop_config(ctx, raw_num, ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0],
						ctx->csi[raw_num].cfg.is_mux_dev);
		ispblk_clsc_config(ctx, raw_num, ISP_FE_CH0, false);
		if (ctx->csi[raw_num].cfg.is_hdr_on)
			ispblk_clsc_config(ctx, raw_num, ISP_FE_CH1, false);
		ispblk_aehist_config(ctx, raw_num, true);
	}
}

/* raw_dump 期间 FE-CLSC 挂起/恢复（cv184x：CLSC 在 FE、位于 dump 数据路径）。
 * 抽象为 vi_chip_ops.fe_raw_dump_suspend/resume，共用 driver 层按芯片调用。 */
static void fe_raw_dump_suspend_cv184x(struct isp_ctx *ctx, enum sop_isp_raw raw_num,
				       enum sop_isp_fe_chn_num chn)
{
	osal_atomic_set(&ctx->csi[raw_num].cfg.clsc_en[chn],
			ispblk_clsc_is_enable(ctx, raw_num, chn));
	ispblk_clsc_config(ctx, raw_num, chn, false);
}

static void fe_raw_dump_resume_cv184x(struct isp_ctx *ctx, enum sop_isp_raw raw_num,
				      enum sop_isp_fe_chn_num chn)
{
	ispblk_clsc_config(ctx, raw_num, chn,
			   osal_atomic_read(&ctx->csi[raw_num].cfg.clsc_en[chn]));
}

static const struct vi_chip_ops cv184x_ops = {
	.preraw_max = ISP_PRERAW_MAX,
	.fe_chn_max = ISP_FE_CHN_MAX,
	.max_pipe_num = VI_MAX_PIPE_NUM,
	.max_chn_num = VI_MAX_CHN_NUM,

	.rawtop_init = rawtop_init_cv184x,
	.rgbtop_init = rgbtop_init_cv184x,
	.yuvtop_init = yuvtop_init_cv184x,

	.csi_dma_set_sw_mode = csi_dma_set_sw_mode_cv184x,
	.isp_dma_set_sw_mode = isp_dma_set_sw_mode_cv184x,

	.post_dma_update = post_dma_update_cv184x,
	.post_sts_buf_swap = post_sts_buf_swap_cv184x,
	.post_update_setting = cv184x_post_update_setting,
	.pre_fe_sts_buf_swap = pre_fe_sts_buf_swap_cv184x,
	.pre_fe_init = pre_fe_init_cv184x,
	.fe_raw_dump_suspend = fe_raw_dump_suspend_cv184x,
	.fe_raw_dump_resume = fe_raw_dump_resume_cv184x,

	.tile_ops = NULL,
	.dump_register = dump_register_cv184x,
		.isr_decode = cv184x_isr_decode,
};

const struct vi_chip_ops *vi_get_chip_ops(void)
{
	return &cv184x_ops;
}
