#include "vi_tun_ip_ctrl.h"
#include "vi_fe_ip_ctrl.h"
#include "vi_rgb_ip_ctrl.h"
#include "vi_yuv_ip_ctrl.h"
#include "vi_drv.h"
#include "vi_tile_ops.h"
#include "comm_errno.h"
#include "comm_math.h"
#include "vi_reg.h"

#define POST_RUNTIME_TUN(_name) \
	{\
		struct sop_vip_isp_##_name##_config *cfg;\
		cfg = &post_tun->_name##_cfg;\
		ispblk_##_name##_tun_cfg(ctx, cfg);\
	}

/****************************************************************************
 * Global parameters
 ****************************************************************************/
extern int tuning_dis[3];

struct isp_tuning_cfg tuning_buf_addr;
static void *vi_tuning_ptr[VI_MAX_PIPE_NUM];

#define TUNING_IP_ENABLED(_raw, _reg_type, _field) \
	(!!((union _reg_type){ .raw = (_raw) } .bits._field))
#define TUNING_IP_ENABLE1(_field) \
	TUNING_IP_ENABLED(tuning_path_dis[0], reg_isp_top_ip_enable1, _field)
#define TUNING_IP_ENABLE2(_field) \
	TUNING_IP_ENABLED(tuning_path_dis[1], reg_isp_top_ip_enable2, _field)

#define DRC_SUBIMG_ALIGN	4U
#define DRC_SUBIMG_MIN		20U
#define DRC_SUBIMG_MAX		64U

static u32 drc_subimg_force_align(u32 val)
{
	u32 aligned = (val + DRC_SUBIMG_ALIGN - 1U) & ~(DRC_SUBIMG_ALIGN - 1U);

	if (aligned < DRC_SUBIMG_MIN)
		aligned = DRC_SUBIMG_MIN;
	else if (aligned > DRC_SUBIMG_MAX)
		aligned = DRC_SUBIMG_MAX;
	return aligned;
}

/*******************************************************
 *  Internal APIs
 ******************************************************/

/*******************************************************************************
 *	Tuning modules update
 ******************************************************************************/

void ispblk_gamma_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_gamma_config *cfg)
{
	uintptr_t gamma = ctx->phys_regs[ISP_BLK_ID_RGBGAMMA];
	int16_t i;

	union reg_isp_gamma_gamma_prog_data reg_data;
	union reg_isp_gamma_gamma_prog_ctrl prog_ctrl;

	if (!TUNING_IP_ENABLE1(rgb_gamma_enable))
		return;

	if (!cfg->update)
		return;

	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_ctrl, gamma_enable, cfg->enable);

	if (!cfg->enable)
		return;

	prog_ctrl.raw = ISP_RD_REG(gamma, reg_isp_gamma_t, gamma_prog_ctrl);
	prog_ctrl.bits.gamma_wsel		= 0;

	prog_ctrl.bits.gamma_prog_en		= 1;
	prog_ctrl.bits.gamma_prog_1to3_en	= 1;
	ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_ctrl, prog_ctrl.raw);

	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_st_addr, gamma_st_addr, 0);
	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_st_addr, gamma_st_w, 1);
	ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_max, cfg->max);

	for (i = 0; i < 82; i += 2) {
		reg_data.raw = 0;
		reg_data.bits.gamma_data_e = cfg->lut[i];
		reg_data.bits.gamma_data_o = cfg->lut[i + 1];
		reg_data.bits.gamma_w = 1;
		ISP_WR_REG(gamma, reg_isp_gamma_t, gamma_prog_data, reg_data.raw);
	}

	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_ctrl, gamma_rsel, prog_ctrl.bits.gamma_wsel);
	ISP_WR_BITS(gamma, reg_isp_gamma_t, gamma_prog_ctrl, gamma_prog_en, 0);
}

void vi_tuning_gamma_ips_update(struct isp_ctx *ctx, const u8 pipe)
{
	u8 tun_idx = 0;
	static int stop_update_gamma_ip = -1;
	struct sop_vip_isp_post_cfg     *post_cfg;
	struct sop_vip_isp_post_tun_cfg *post_tun;

	if (!tuning_buf_addr.post_vir[pipe])
		return;
	post_cfg = (struct sop_vip_isp_post_cfg *)tuning_buf_addr.post_vir[pipe];
	tun_idx  = post_cfg->tun_idx;

	if ((tun_idx >= TUNING_NODE_NUM) || (post_cfg->tun_update[tun_idx] == 0))
		return;

	post_tun = &post_cfg->tun_cfg[tun_idx];

	if (tuning_dis[2]) {
		if (stop_update_gamma_ip > 0)
			return;
		else if (tuning_dis[0] == 0) {
			stop_update_gamma_ip = 1;
			return;
		} else if ((tuning_dis[0] - 1) == pipe)
			stop_update_gamma_ip = 1; // stop on next
	} else
		stop_update_gamma_ip = 0;

	ispblk_gamma_tun_cfg(ctx, &post_tun->gamma_cfg);
	ispblk_ycur_tun_cfg(ctx, &post_tun->ycur_cfg);
}

void vi_tuning_dci_update(struct isp_ctx *ctx, const u8 pipe)
{
	u8 tun_idx = 0;
	static int stop_update_dci = -1;
	struct sop_vip_isp_post_cfg     *post_cfg;
	struct sop_vip_isp_post_tun_cfg *post_tun;

	if (!tuning_buf_addr.post_vir[pipe])
		return;
	post_cfg = (struct sop_vip_isp_post_cfg *)tuning_buf_addr.post_vir[pipe];
	tun_idx  = post_cfg->tun_idx;

	if ((tun_idx >= TUNING_NODE_NUM) || (post_cfg->tun_update[tun_idx] == 0))
		return;

	post_tun = &post_cfg->tun_cfg[tun_idx];

	if (tuning_dis[2]) {
		if (stop_update_dci > 0)
			return;
		else if (tuning_dis[0] == 0) {
			stop_update_dci = 1;
			return;
		} else if ((tuning_dis[0] - 1) == pipe)
			stop_update_dci = 1; // stop on next
	} else
		stop_update_dci = 0;

	ispblk_dci_tun_cfg(ctx, &post_tun->dci_cfg, pipe);
}

void vi_tuning_drc_update(struct isp_ctx *ctx, const u8 pipe)
{
	u8 tun_idx = 0;
	static int stop_update_drc = -1;
	struct sop_vip_isp_post_cfg     *post_cfg;
	struct sop_vip_isp_post_tun_cfg *post_tun;

	if (!tuning_buf_addr.post_vir[pipe])
		return;
	post_cfg = (struct sop_vip_isp_post_cfg *)tuning_buf_addr.post_vir[pipe];
	tun_idx  = post_cfg->tun_idx;

	if ((tun_idx >= TUNING_NODE_NUM) || (post_cfg->tun_update[tun_idx] == 0))
		return;

	post_tun = &post_cfg->tun_cfg[tun_idx];

	if (tuning_dis[2]) {
		if (stop_update_drc > 0)
			return;
		else if (tuning_dis[0] == 0) {
			stop_update_drc = 1;
			return;
		} else if ((tuning_dis[0] - 1) == pipe)
			stop_update_drc = 1; // stop on next
	} else
		stop_update_drc = 0;

	ispblk_drc_tun_cfg(ctx, &post_tun->drc_cfg, pipe);
}

void ispblk_clut_tun_cfg(
	struct isp_ctx *ctx,
	const u8 pipe)
{
	if (!TUNING_IP_ENABLE1(rgb_clut_enable))
		return;

	/* ADR 8: cv190x vi_tun_cfg.h 重排移除 sop_vip_isp_clut_config 与
	 * post_tun->clut_cfg。CLUT tuning 暂为 no-op，待 CLUT 驱动落地后恢复。 */
	(void)ctx;
	(void)pipe;
}

void vi_tuning_clut_update(struct isp_ctx *ctx, const u8 pipe)
{
	/* ADR 8: clut_cfg 已从 post_tun 移除，tuning update 暂为 no-op。
	 * 保留签名以满足 driver 调用点 (vi.c:1997)。 */
	ispblk_clut_tun_cfg(ctx, pipe);
}

int vi_tuning_buf_setup(struct isp_ctx *ctx, uint8_t pipe)
{
	u64 post_paddr = 0;
	u64 phyAddr = 0;
	u32 size = 0;

	size = VI_ALIGN(sizeof(struct sop_vip_isp_post_cfg));

	if (!ctx->pipe[pipe].cfg.is_enable) {
		vi_pr(VI_ERR, "pipe_%d is not enable\n", pipe);
		return 0;
	}

	if (vi_tuning_ptr[pipe] != NULL) {
		vi_pr(VI_INFO, "tuning_buf ptr[%d] already exist\n", pipe);
		return ERR_VI_FAILED_NOTCONFIG;
	}

	vi_tuning_ptr[pipe] = osal_kzalloc(size, OSAL_GFP_KERNEL);
	if (vi_tuning_ptr[pipe] == NULL) {
		vi_pr(VI_ERR, "tuning_buf ptr[%d] kmalloc size(%u) fail\n", pipe, size);
		return ERR_VI_NOMEM;
	}

	phyAddr = osal_virt_to_phys(vi_tuning_ptr[pipe]);

	post_paddr = phyAddr;
	tuning_buf_addr.post_addr[pipe] = post_paddr;
	tuning_buf_addr.post_vir[pipe] = osal_phys_to_virt(post_paddr);

	vi_pr(VI_INFO, "pipe_%d tuning post_addr[%d]=0x%llx\n",
				pipe, pipe, (unsigned long long)tuning_buf_addr.post_addr[pipe]);

	return 0;
}

void vi_tuning_buf_release(struct isp_ctx *ctx, uint8_t pipe)
{
	if (!ctx->pipe[pipe].cfg.is_enable)
		return;

	osal_kfree(vi_tuning_ptr[pipe]);
	vi_tuning_ptr[pipe] = NULL;
}

void vi_tuning_buf_clear(uint8_t pipe)
{
	struct sop_vip_isp_post_cfg *post_cfg;
	u8 tun_idx = 0;

	post_cfg = (struct sop_vip_isp_post_cfg *)tuning_buf_addr.post_vir[pipe];

	if (tuning_buf_addr.post_vir[pipe] != NULL) {
		osal_memset((void *)tuning_buf_addr.post_vir[pipe], 0x0, sizeof(struct sop_vip_isp_post_cfg));
		tun_idx = post_cfg->tun_idx;
		vi_pr(VI_INFO, "Clear post tuning tun_update(%d), tun_idx(%d)\n",
				post_cfg->tun_update[tun_idx], tun_idx);
	}
}

void *vi_get_tuning_buf_addr(u32 *size)
{
	*size = sizeof(struct isp_tuning_cfg);

	return (void *)&tuning_buf_addr;
}

void ispblk_ae_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ae_config *cfg,
	const u8 pipe)
{
	uintptr_t ba = 0;

	if (!TUNING_IP_ENABLE1(raw_ae_1_enable) || !cfg->update)
		return;

	/* cache AE normal-mode tunable into pipe cfg.ae (per-frame 共享输入,
	 * calc/非tile update_setting 从 ctx->pipe[pipe].cfg.ae 读) */
	ctx->pipe[pipe].cfg.ae.nm_offsetx = cfg->ae_offsetx;
	ctx->pipe[pipe].cfg.ae.nm_offsety = cfg->ae_offsety;
	ctx->pipe[pipe].cfg.ae.nm_numx_m1 = cfg->ae_numx ? (cfg->ae_numx - 1) : 0;
	ctx->pipe[pipe].cfg.ae.nm_numy_m1 = cfg->ae_numy ? (cfg->ae_numy - 1) : 0;

	ba = ctx->phys_regs[ISP_BLK_ID_AE];

	ISP_WR_BITS(ba, reg_isp_ae_hist_t, sts_ae0_hist_enable, sts_ae0_hist_enable, cfg->ae_enable);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, sts_ae0_hist_enable,
		    ae_algo_enable, cfg->ae_cfg.ae_algo_enable);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, ae_enable_le, ae_enable_le, cfg->ae_enable);

	if (!cfg->ae_enable)
		return;

	/* ADR 8: 几何寄存器（offsetx/y/numxm1/ym1/width/height）由 update_setting
	 * 统一从 cfg.ae.nm_*（此处 cache，见 ispblk_post_rawtop_tun_cfg）+ img.w/h 算出,
	 * tun_cfg 只管 enable/算法。无 tuning 时 update_setting 用 cv190x_tile_calc 兜底默认算。 */
	ISP_WR_REG(ba, reg_isp_ae_hist_t, ae_overexp_thr, cfg->ae_cfg.ae_overexp_thr.raw);
	ISP_WR_REG(ba, reg_isp_ae_hist_t, ae_num_gapline, cfg->ae_cfg.ae_num_gapline.raw);
	ISP_WR_REG(ba, reg_isp_ae_hist_t, ae_choose_gr_en, cfg->ae_cfg.ae_choose_gr_en.raw);
	ISP_WR_REG(ba, reg_isp_ae_hist_t, sts_ae_sts_div, cfg->ae_sts_div);

	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_offset_r, blc_offset_r, cfg->ae_blc_offset_r);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_offset_gr, blc_offset_gr, cfg->ae_blc_offset_gr);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_offset_gb, blc_offset_gb, cfg->ae_blc_offset_gb);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_offset_b, blc_offset_b, cfg->ae_blc_offset_b);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_gain_r, blc_gain_r, cfg->ae_blc_gain_r);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_gain_gr, blc_gain_gr, cfg->ae_blc_gain_gr);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_gain_gb, blc_gain_gb, cfg->ae_blc_gain_gb);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_gain_b, blc_gain_b, cfg->ae_blc_gain_b);
	ISP_WR_BITS(ba, reg_isp_ae_hist_t, blc_enable, blc_enable, cfg->ae_blc_enable);
}

void ispblk_lsc_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_lsc_config *cfg)
{
	uintptr_t lsc = ctx->phys_regs[ISP_BLK_ID_LSC];

	if (!TUNING_IP_ENABLE1(raw_llsc_enable) || !cfg->update)
		return;

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, hw_auto_cg_en, 1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, lsc_enable, cfg->lsc_enable);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_11, dma_enable_lsc, cfg->lsc_enable);

	if (!cfg->lsc_enable)
		return;

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, lsc_debug, cfg->lsc_debug);

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_3,
		    lsc_boundary_interpolation_lf_range,
		    cfg->lsc_boundary_interpolation_lf_range);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_3,
		    lsc_boundary_interpolation_rt_range,
		    cfg->lsc_boundary_interpolation_rt_range);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_3,
		    lsc_boundary_interpolation_up_range,
		    cfg->lsc_boundary_interpolation_up_range);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_3,
		    lsc_boundary_interpolation_dn_range,
		    cfg->lsc_boundary_interpolation_dn_range);

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_4,
		    lsc_gain_bicubic_0_bilinear_1,
		    cfg->lsc_gain_bicubic_0_bilinear_1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_4,
		    lsc_gain_3p9_0_4p8_1, cfg->lsc_gain_3p9_0_4p8_1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_4,
		    lsc_strength, cfg->lsc_strength);

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_5, lsc_imgx0, cfg->lsc_imgx0);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_6, lsc_imgy0, cfg->lsc_imgy0);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_7, lsc_xstep, cfg->lsc_xstep);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_7, lsc_ystep, cfg->lsc_ystep);

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_8,
		    lsc_intp_gain_min, cfg->lsc_intp_gain_min);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_9,
		    lsc_intp_gain_max, cfg->lsc_intp_gain_max);

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_13,
		    blc_offset_r, cfg->blc_offset_r);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_13,
		    blc_offset_gr, cfg->blc_offset_gr);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_14,
		    blc_offset_gb, cfg->blc_offset_gb);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_14,
		    blc_offset_b, cfg->blc_offset_b);

	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_1, shdw_update_1t, 1);
	ISP_WR_BITS(lsc, reg_isp_lsc_t, sc_wrap_0, trig_str_1t, 1);
}

void ispblk_lblc_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_lblc_config *cfg)
{
	/* LBLC (line-based BLC) 配置在 RAWTOP0 (reg_raw_top0_t.blc_v2_ctrl0/1/2)。
	 * 参考已有 tun_cfg 风格：update 门控 + RMW/直写寄存器。 */
	uintptr_t rawtop0 = ctx->phys_regs[ISP_BLK_ID_RAWTOP0];
	union reg_raw_top0_blc_v2_ctrl0 ctrl0;
	union reg_raw_top0_blc_v2_ctrl1 ctrl1;
	union reg_raw_top0_blc_v2_ctrl2 ctrl2;

	if (!TUNING_IP_ENABLE1(local_blc_enable) || !cfg->update)
		return;

	ctrl0.raw = 0;
	ctrl0.bits.ob_enable   = cfg->ob_enable;
	ctrl0.bits.lbc_enable  = cfg->lbc_enable;
	ctrl0.bits.comp_level  = cfg->comp_level;
	ISP_WR_REG(rawtop0, reg_raw_top0_t, blc_v2_ctrl0, ctrl0.raw);

	ctrl1.raw = 0;
	ctrl1.bits.ob_r  = cfg->ob_r;
	ctrl1.bits.ob_gb = cfg->ob_gb;
	ISP_WR_REG(rawtop0, reg_raw_top0_t, blc_v2_ctrl1, ctrl1.raw);

	ctrl2.raw = 0;
	ctrl2.bits.ob_gr = cfg->ob_gr;
	ctrl2.bits.ob_b  = cfg->ob_b;
	ISP_WR_REG(rawtop0, reg_raw_top0_t, blc_v2_ctrl2, ctrl2.raw);
}

void pre_fe_tuning_update(
	struct isp_ctx *ctx,
	enum sop_isp_raw raw_num)
{
	/* ADR 8: pre_fe 收敛到 postraw。ae/lsc tuning 已移入
	 * ispblk_post_rawtop_tun_cfg，由 postraw_tuning_update 统一驱动。
	 * 保留签名以满足 driver 调用点 (vi.c:2957/4625)，函数体为空。 */
	(void)ctx;
	(void)raw_num;
}

void ispblk_blc_dg_wb_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_wbg_config *cfg)
{
	uintptr_t blc_db_wb_cur;
	union reg_blc_dg_wb_base_config base_config;

	if (!TUNING_IP_ENABLE1(raw_blc_0_enable) || !cfg->update)
		return;

	blc_db_wb_cur = ctx->phys_regs[ISP_BLK_ID_BLC_DG_WB];

	base_config.raw = 0;
	base_config.bits.shift_mode = 1;
	base_config.bits.cg_enable = 1;
	base_config.bits.blc_le_enable = cfg->blc_le_enable;
	base_config.bits.wbg_le_enable = cfg->wbg_le_enable;
	ISP_WR_REG(blc_db_wb_cur, reg_blc_dg_wb_t, base_config, base_config.raw);

	ISP_WR_REGS_BURST(blc_db_wb_cur, reg_blc_dg_wb_t, wbg_le_gain0, cfg->burst_cfg, cfg->burst_cfg.wbg_le_gain0);
}

void ispblk_dpc_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_dpc_config *cfg)
{
	uintptr_t dpc = ctx->phys_regs[ISP_BLK_ID_DPC];
	union reg_isp_dpc_base_config base_config;
	u16 i;

	if (!TUNING_IP_ENABLE1(raw_dpc_enable) || !cfg->update)
		return;

	base_config.raw = ISP_RD_REG(dpc, reg_isp_dpc_t, base_config);
	base_config.bits.dpc_enable = cfg->dpc_enable;
	base_config.bits.spc_enable = cfg->spc_enable;
	ISP_WR_REG(dpc, reg_isp_dpc_t, base_config, base_config.raw);

	if (cfg->spc_enable && (cfg->bp_cnt > 0) && (cfg->bp_cnt < 4096)) {
		ISP_WR_BITS(dpc, reg_isp_dpc_t, spc_config, dpc_mem_sw_mode, 1);
		ISP_WR_BITS(dpc, reg_isp_dpc_t, write_mem_st_addr, dpc_bp_mem_st_addr_w, 0x1);

		for (i = 0; i < cfg->bp_cnt; i++)
			ISP_WR_REG(dpc, reg_isp_dpc_t, write_mem,
				0x80000000 | cfg->spc_defect_lut[i]);

		// write 1 fff-fff to end
		ISP_WR_REG(dpc, reg_isp_dpc_t, write_mem, 0x83ffffff);
		ISP_WR_BITS(dpc, reg_isp_dpc_t, spc_config, dpc_mem_sw_mode, 0);
	}

	ISP_WR_REGS_BURST(dpc, reg_isp_dpc_t, dark_threshold0, cfg->burst_cfg, cfg->burst_cfg.dark_threshold0);
}

void ispblk_ge_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ge_config *cfg)
{
	uintptr_t dpc = ctx->phys_regs[ISP_BLK_ID_DPC];
	union reg_isp_dpc_base_config base_config;

	if (!TUNING_IP_ENABLE1(raw_dpc_enable) || !cfg->update)
		return;

	base_config.raw = ISP_RD_REG(dpc, reg_isp_dpc_t, base_config);
	base_config.bits.ge_enable = cfg->ge_enable;
	ISP_WR_REG(dpc, reg_isp_dpc_t, base_config, base_config.raw);

	ISP_WR_REGS_BURST(dpc, reg_isp_dpc_t, ge_config, cfg->burst_cfg, cfg->burst_cfg.ge_config);
}

void ispblk_af_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_af_config *cfg)
{
	uintptr_t ba = ctx->phys_regs[ISP_BLK_ID_AF];
	uintptr_t rawtop1 = ctx->phys_regs[ISP_BLK_ID_RAWTOP1];
	u8 pipe = ctx->cfg_info.slot.pipe;
	bool tile_mode = ctx->pipe[pipe].hw_param.tile_num > 1;
	u32 block_num_x = cfg->block_numx;
	u32 tile_block_num_x;

	union reg_isp_af_enables af_enables;
	union reg_isp_af_af_low_pass_horizon low_pass_horizon;
	union reg_isp_af_af_high_pass_horizon_0 high_pass_horizon_0;
	union reg_isp_af_af_high_pass_horizon_1 high_pass_horizon_1;
	union reg_isp_af_af_high_pass_vertical_0 high_pass_vertical_0;

	if (!TUNING_IP_ENABLE1(raw_af_enable) || !cfg->update)
		return;

	/* Middleware sends the per-image zone count (AF_ZONE_COLUMN = 17, odd).
	 * Tile mode splits the image in two halves and needs an even total, so an
	 * odd value is promoted to the two-tile total before validation; the per
	 * tile count then stays 17 and matches the user space zone layout.
	 * An even value is already taken as the full-image total (34 = 2 * 17).
	 */
	if (tile_mode && (block_num_x & 1))
		block_num_x <<= 1;

	tile_block_num_x = tile_mode ? block_num_x / 2 : 0;

	if (tile_mode && cfg->enable &&
	    !isp_af_cfg_valid(ctx->cfg_info.img.w,
			      ctx->cfg_info.img.h,
			      cfg->offsetx, cfg->offsety,
			      block_num_x,
			      cfg->block_numy,
			      true)) {
		vi_pr(VI_WARN,
		       "invalid AF geometry: img=%ux%u ox=%u oy=%u nx=%u ny=%u\n",
		       ctx->cfg_info.img.w, ctx->cfg_info.img.h,
		       cfg->offsetx, cfg->offsety,
		       block_num_x, cfg->block_numy);
		return;
	}

	ISP_WR_BITS(ba, reg_isp_af_t, kickoff, af_enable, cfg->enable);
	ISP_WR_REG(ba, reg_isp_af_t, bypass, !cfg->enable);

	ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg4, blc_enable, cfg->af_blc_enable);

	if (cfg->af_blc_enable) {
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg0, blc_offset_b, cfg->af_blc_offset_b);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg0, blc_offset_gb, cfg->af_blc_offset_gb);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg1, blc_offset_gr, cfg->af_blc_offset_gr);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg1, blc_offset_r, cfg->af_blc_offset_r);

		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg2, blc_gain_b, cfg->af_blc_gain_b);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg2, blc_gain_gb, cfg->af_blc_gain_gb);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg3, blc_gain_gr, cfg->af_blc_gain_gr);
		ISP_WR_BITS(rawtop1, reg_raw_top1_t, blc_cfg3, blc_gain_r, cfg->af_blc_gain_r);
	}

	if (!cfg->enable)
		return;

	if (tile_mode) {
		/* Cache the AF geometry inputs used by the tile calculator. */
		ctx->pipe[pipe].cfg.af.offset_x = cfg->offsetx;
		ctx->pipe[pipe].cfg.af.offset_y = cfg->offsety;
		ctx->pipe[pipe].cfg.af.block_num_x = block_num_x;
		ctx->pipe[pipe].cfg.af.block_num_y = cfg->block_numy;
	}

	af_enables.raw = ISP_RD_REG(ba, reg_isp_af_t, enables);
	af_enables.bits.af_dpc_enable = cfg->dpc_enable;
	af_enables.bits.af_hlc_enable = cfg->hlc_enable;
	ISP_WR_REG(ba, reg_isp_af_t, enables, af_enables.raw);

	ISP_WR_BITS(ba, reg_isp_af_t, square_enable, af_square_enable, cfg->square_enable);
	ISP_WR_BITS(ba, reg_isp_af_t, outshift, af_outshift, cfg->outshift);
	ISP_WR_BITS(ba, reg_isp_af_t, num_gapline, af_num_gapline, cfg->num_gapline);

	// 8 <= offset_x <= img_width - 8
	ISP_WR_BITS(ba, reg_isp_af_t, offset_x, af_offset_x, cfg->offsetx);
	// 2 <= offset_y <= img_height - 2
	ISP_WR_BITS(ba, reg_isp_af_t, offset_x, af_offset_y, cfg->offsety);

	if (tile_mode) {
		ISP_WR_REG(ba, reg_isp_af_t, block_width,
			   (ctx->cfg_info.img.w / 2 - cfg->offsetx) /
			   tile_block_num_x);
		ISP_WR_REG(ba, reg_isp_af_t, block_height,
			   (ctx->cfg_info.img.h - cfg->offsety) /
			   cfg->block_numy);
		ISP_WR_REG(ba, reg_isp_af_t, block_num_x, tile_block_num_x);
		ISP_WR_REG(ba, reg_isp_af_t, block_num_y, cfg->block_numy);
	} else {
		ISP_WR_REG(ba, reg_isp_af_t, block_width,
			   cfg->block_width);
		ISP_WR_REG(ba, reg_isp_af_t, block_height,
			   cfg->block_height);
		ISP_WR_REG(ba, reg_isp_af_t, block_num_x,
			   cfg->block_numx);
		ISP_WR_REG(ba, reg_isp_af_t, block_num_y,
			   cfg->block_numy);
	}

	ISP_WR_REG(ba, reg_isp_af_t, hor_low_pass_value_shift, cfg->h_low_pass_value_shift);
	ISP_WR_REG(ba, reg_isp_af_t, offset_horizontal_0, cfg->h_corning_offset_0);
	ISP_WR_REG(ba, reg_isp_af_t, offset_horizontal_1, cfg->h_corning_offset_1);
	ISP_WR_REG(ba, reg_isp_af_t, offset_vertical, cfg->v_corning_offset);
	ISP_WR_REG(ba, reg_isp_af_t, high_y_thre, cfg->high_luma_threshold);

	low_pass_horizon.raw = 0;
	low_pass_horizon.bits.af_low_pass_horizon_0 = cfg->h_low_pass_coef[0];
	low_pass_horizon.bits.af_low_pass_horizon_1 = cfg->h_low_pass_coef[1];
	low_pass_horizon.bits.af_low_pass_horizon_2 = cfg->h_low_pass_coef[2];
	low_pass_horizon.bits.af_low_pass_horizon_3 = cfg->h_low_pass_coef[3];
	low_pass_horizon.bits.af_low_pass_horizon_4 = cfg->h_low_pass_coef[4];
	ISP_WR_REG(ba, reg_isp_af_t, low_pass_horizon, low_pass_horizon.raw);

	high_pass_horizon_0.raw = 0;
	high_pass_horizon_0.bits.af_high_pass_horizon_0_0 = cfg->h_high_pass_coef_0[0];
	high_pass_horizon_0.bits.af_high_pass_horizon_0_1 = cfg->h_high_pass_coef_0[1];
	high_pass_horizon_0.bits.af_high_pass_horizon_0_2 = cfg->h_high_pass_coef_0[2];
	high_pass_horizon_0.bits.af_high_pass_horizon_0_3 = cfg->h_high_pass_coef_0[3];
	high_pass_horizon_0.bits.af_high_pass_horizon_0_4 = cfg->h_high_pass_coef_0[4];
	ISP_WR_REG(ba, reg_isp_af_t, high_pass_horizon_0, high_pass_horizon_0.raw);

	high_pass_horizon_1.raw = 0;
	high_pass_horizon_1.bits.af_high_pass_horizon_1_0 = cfg->h_high_pass_coef_1[0];
	high_pass_horizon_1.bits.af_high_pass_horizon_1_1 = cfg->h_high_pass_coef_1[1];
	high_pass_horizon_1.bits.af_high_pass_horizon_1_2 = cfg->h_high_pass_coef_1[2];
	high_pass_horizon_1.bits.af_high_pass_horizon_1_3 = cfg->h_high_pass_coef_1[3];
	high_pass_horizon_1.bits.af_high_pass_horizon_1_4 = cfg->h_high_pass_coef_1[4];
	ISP_WR_REG(ba, reg_isp_af_t, high_pass_horizon_1, high_pass_horizon_1.raw);

	high_pass_vertical_0.raw = 0;
	high_pass_vertical_0.bits.af_high_pass_vertical_0_0 = cfg->v_high_pass_coef[0];
	high_pass_vertical_0.bits.af_high_pass_vertical_0_1 = cfg->v_high_pass_coef[1];
	high_pass_vertical_0.bits.af_high_pass_vertical_0_2 = cfg->v_high_pass_coef[2];
	ISP_WR_REG(ba, reg_isp_af_t, high_pass_vertical_0, high_pass_vertical_0.raw);

	ISP_WR_BITS(ba, reg_isp_af_t, th_low, af_th_low, cfg->th_low);
	ISP_WR_BITS(ba, reg_isp_af_t, th_low, af_th_high, cfg->th_high);
	ISP_WR_BITS(ba, reg_isp_af_t, gain_low, af_gain_low, cfg->gain_low);
	ISP_WR_BITS(ba, reg_isp_af_t, gain_low, af_gain_high, cfg->gain_high);
	ISP_WR_BITS(ba, reg_isp_af_t, slop_low, af_slop_low, cfg->slop_low);
	ISP_WR_BITS(ba, reg_isp_af_t, slop_low, af_slop_high, cfg->slop_high);
}

void ispblk_bnr_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_bnr_config *cfg)
{
	uintptr_t bnr = ctx->phys_regs[ISP_BLK_ID_BNR];
	union reg_bnr_bnr_10 bnr_10;
	union reg_bnr_bnr_14 bnr_14;
	union reg_bnr_bnr_18 bnr_18;
	union reg_bnr_bnr_1c bnr_1c;

	if (!TUNING_IP_ENABLE1(raw_bnr_enable) || !cfg->update)
		return;

	ISP_WR_BITS(bnr, reg_bnr_t, bnr_00, u1_bnr_enable, cfg->u1_bnr_enable);
	ISP_WR_BITS(bnr, reg_bnr_t, bnr_00, u2_bnr_debugmode, cfg->u2_bnr_debugmode);
	ISP_WR_BITS(bnr, reg_bnr_t, bnr_04, out_enable, cfg->u1_bnr_out_enable);

	if (cfg->u1_bnr_enable) {
		bnr_10.raw = 0;
		bnr_10.bits.u1_bnr_filtmode = cfg->u1_bnr_filtmode;
		bnr_10.bits.u1_bnr_bilat_th_en = cfg->u1_bnr_bilat_th_en;
		bnr_10.bits.u1_bnr_bilat_center_sel = cfg->u1_bnr_bilat_center_sel;
		bnr_10.bits.u5_bnr_bilat_blend_w = cfg->u5_bnr_bilat_blend_w;
		ISP_WR_REG(bnr, reg_bnr_t, bnr_10, bnr_10.raw);

		bnr_14.raw = 0;
		bnr_14.bits.u10_bnr_bilat_th1 = cfg->u10_bnr_bilat_th1;
		bnr_14.bits.u10_bnr_bilat_th2 = cfg->u10_bnr_bilat_th2;
		ISP_WR_REG(bnr, reg_bnr_t, bnr_14, bnr_14.raw);

		bnr_18.raw = 0;
		bnr_18.bits.u5_bnr_sweight_0 = cfg->u5_bnr_sweight[0];
		bnr_18.bits.u5_bnr_sweight_1 = cfg->u5_bnr_sweight[1];
		bnr_18.bits.u5_bnr_sweight_2 = cfg->u5_bnr_sweight[2];
		bnr_18.bits.u5_bnr_sweight_3 = cfg->u5_bnr_sweight[3];
		bnr_18.bits.u5_bnr_sweight_4 = cfg->u5_bnr_sweight[4];
		ISP_WR_REG(bnr, reg_bnr_t, bnr_18, bnr_18.raw);

		bnr_1c.raw = 0;
		bnr_1c.bits.u5_bnr_sweight_5 = cfg->u5_bnr_sweight[5];
		bnr_1c.bits.u5_bnr_sweight_6 = cfg->u5_bnr_sweight[6];
		bnr_1c.bits.u5_bnr_sweight_7 = cfg->u5_bnr_sweight[7];
		bnr_1c.bits.u5_bnr_sweight_8 = cfg->u5_bnr_sweight[8];
		bnr_1c.bits.u5_bnr_sweight_9 = cfg->u5_bnr_sweight[9];
		ISP_WR_REG(bnr, reg_bnr_t, bnr_1c, bnr_1c.raw);

		/* bnr_20..bnr_28 are 3 contiguous words, followed by
		 * _resv_0x2c[9]; bnr_50..bnr_70 are 9 contiguous words.
		 */
		ISP_WR_REGS_BURST_N(bnr, reg_bnr_t, bnr_20, 3, cfg->nlm_burst_cfg.bnr_20);
		ISP_WR_REGS_BURST_N(bnr, reg_bnr_t, bnr_50, 9, cfg->nlm_burst_cfg.bnr_50);

		/* bnr_e0..bnr_e8 are 3 contiguous words, followed by
		 * _resv_0xec[9]; bnr_110..bnr_130 are 9 contiguous words,
		 * then _resv_0x134[27] and the lone bnr_1a0 at 0x1a0.
		 */
		ISP_WR_REGS_BURST_N(bnr, reg_bnr_t, bnr_e0, 3, cfg->bf_burst_cfg.bnr_e0);
		ISP_WR_REGS_BURST_N(bnr, reg_bnr_t, bnr_110, 9, cfg->bf_burst_cfg.bnr_110);
		ISP_WR_REG(bnr, reg_bnr_t, bnr_1a0, cfg->bf_burst_cfg.bnr_1a0.raw);
	}
}

void ispblk_lscr_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_lscr_config *cfg)
{
	uintptr_t lscr = ctx->phys_regs[ISP_BLK_ID_LSCR];
	union reg_isp_lscr_sc_wrap_3 sc_wrap_3;
	union reg_isp_lscr_sc_wrap_4 sc_wrap_4;
	union reg_isp_lscr_sc_wrap_5 sc_wrap_5;
	union reg_isp_lscr_sc_wrap_22 sc_wrap_22;
	union reg_isp_lscr_sc_wrap_23 sc_wrap_23;

	if (!TUNING_IP_ENABLE1(raw_clsc_enable) || !cfg->update)
		return;

	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, lscr_enable, cfg->lscr_enable);
	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_25, lscr_dma_enable, cfg->lscr_enable);
	ISP_WR_BITS(lscr, reg_isp_lscr_t, sc_wrap_1, blc_enable, cfg->blc_enable);

	sc_wrap_22.raw = 0;
	sc_wrap_22.bits.blc_offset_r = cfg->blc_offset_r;
	sc_wrap_22.bits.blc_offset_gr = cfg->blc_offset_gr;
	ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_22, sc_wrap_22.raw);

	sc_wrap_23.raw = 0;
	sc_wrap_23.bits.blc_offset_gb = cfg->blc_offset_gb;
	sc_wrap_23.bits.blc_offset_b = cfg->blc_offset_b;
	ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_23, sc_wrap_23.raw);

	sc_wrap_3.raw = 0;
	sc_wrap_3.bits.lscr_centerx = cfg->centerx;
	sc_wrap_3.bits.lscr_centery = cfg->centery;
	ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_3, sc_wrap_3.raw);

	sc_wrap_4.raw = 0;
	sc_wrap_4.bits.lscr_norm = cfg->norm;
	sc_wrap_4.bits.lscr_strnth = cfg->strength;
	ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_4, sc_wrap_4.raw);

	sc_wrap_5.raw = 0;
	sc_wrap_5.bits.lscr_nd_thr = cfg->lscr_nd_thr;
	sc_wrap_5.bits.lscr_nd_str = cfg->lscr_nd_str;
	ISP_WR_REG(lscr, reg_isp_lscr_t, sc_wrap_5, sc_wrap_5.raw);

	ISP_WR_REGS_BURST(lscr, reg_isp_lscr_t, sc_wrap_6, cfg->burst_cfg, cfg->burst_cfg.lscr_sc_wrap_6);

}

void ispblk_drc_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_drc_config *cfg,
	const u8 pipe)
{
	uintptr_t drc = ctx->phys_regs[ISP_BLK_ID_DRC];
	bool tile_mode = ctx->pipe[pipe].hw_param.tile_num > 1;
	u32 subimg_w;
	u32 subimg_h;

	if (!TUNING_IP_ENABLE1(raw_drc_enable) || !cfg->update)
		return;

	subimg_w = cfg->drc_subimg_width;
	subimg_h = cfg->drc_subimg_height;
	if (tile_mode) {
		subimg_w = drc_subimg_force_align(subimg_w);
		subimg_h = drc_subimg_force_align(subimg_h);
	}

	/* cache DRC subimg tunable into pipe cfg (per-frame 输入，tile/非tile 共享，
	 * update_setting 从 ctx->pipe[pipe].cfg.drc 读) */
	ctx->pipe[pipe].cfg.drc.sw_m1 = subimg_w - 1;
	ctx->pipe[pipe].cfg.drc.sh_m1 = subimg_h - 1;

	/* ADR 8: 几何寄存器（simg_num/size/size_rcp 等）由 update_setting 统一从
	 * ctx->pipe[pipe].cfg.drc.sw_m1/sh_m1（上方 cache）+ img.w/h 算出，tun_cfg 只管
	 * enable/算法/LUT。无 tuning 时 update_setting 用 cv190x_tile_calc 兜底默认算。 */
	ISP_WR_BITS(drc, reg_drc_t, drc_ctrl, drc_en, cfg->drc_enable);

	ISP_WR_BITS(drc, reg_drc_t, drc_ctrl, simg_lpf, cfg->drc_subimg_lpf_mode);

	ISP_WR_BITS(drc, reg_drc_t, drc_ctrl, intensity, cfg->drc_intensity_mode);
	ISP_WR_BITS(drc, reg_drc_t, drc_ctrl, tc_en, cfg->drc_tone_curve_enable);
	ISP_WR_BITS(drc, reg_drc_t, drc_ctrl, strength, cfg->drc_strength);

	ISP_WR_REGS_BURST(drc, reg_drc_t, hori_lpf_th12,
				cfg->burst_cfg_0, cfg->burst_cfg_0.hori_lpf_th12);
	ISP_WR_REGS_BURST(drc, reg_drc_t, fbc_mode,
			  cfg->burst_cfg_1, cfg->burst_cfg_1.fbc_mode);
}

void ispblk_demosiac_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_demosiac_config *cfg)
{
	uintptr_t cfa = ctx->phys_regs[ISP_BLK_ID_CFA];
	union reg_cfa_cfa_reg0 reg_0;

	if (!TUNING_IP_ENABLE1(raw_cfa_enable) || !cfg->update)
		return;

	reg_0.raw = ISP_RD_REG(cfa, reg_cfa_t, cfa_reg0);
	reg_0.bits.cfa_enable = cfg->cfa_enable;
	reg_0.bits.cfa_denoise_enable = cfg->cfa_denoise_enable;
	ISP_WR_REG(cfa, reg_cfa_t, cfa_reg0, reg_0.raw);

	if (!cfg->cfa_enable)
		return;

	ISP_WR_REGS_BURST(cfa, reg_cfa_t, cfa_eth_0,
			  cfg->burst_cfg, cfg->burst_cfg.cfa_eth_0);
}

void ispblk_cctrl_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_cctrl_config *cfg)
{
	uintptr_t hsv = ctx->phys_regs[ISP_BLK_ID_HSV_CCTRL];
	union reg_hsv_cctrl_reg0 reg0;

	if (!TUNING_IP_ENABLE2(hsv_cctrl_enable) || !cfg->update)
		return;

	reg0.raw = 0;
	reg0.bits.u1_enable = cfg->enable;
	reg0.bits.u1_false_color_suppression_enable = cfg->false_color_suppression_enable;
	reg0.bits.hw_auto_cg_en = cfg->enable;
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_reg0, reg0.raw);

	if (!cfg->enable)
		return;

	/* cctrl_reg1..cctrl_chroma_lut_1 are 27 contiguous words
	 * (0x04..0x6C); shadow_rd_sel at 0x70 must not be overwritten.
	 */
	ISP_WR_REGS_BURST_N(hsv, reg_hsv_t, cctrl_reg1, 27, cfg->burst_cfg.cctrl_reg1);

	/* fcs2hue_lut sits across the shadow_rd_sel hole: real offsets are
	 * 0x74/0x78/0x7C/0x80/0x84/0x88, write them one by one.
	 */
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_fcs2hue_lut_0,
		   cfg->burst_cfg.cctrl_fcs2hue_lut_0.raw);
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_fcs2hue_lut_1,
		   cfg->burst_cfg.cctrl_fcs2hue_lut_1.raw);
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_fcs2hue_lut_2,
		   cfg->burst_cfg.cctrl_fcs2hue_lut_2.raw);
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_fcs2hue_lut_3,
		   cfg->burst_cfg.cctrl_fcs2hue_lut_3.raw);
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_fcs2hue_lut_4,
		   cfg->burst_cfg.cctrl_fcs2hue_lut_4.raw);
	ISP_WR_REG(hsv, reg_hsv_t, cctrl_fcs2hue_lut_5,
		   cfg->burst_cfg.cctrl_fcs2hue_lut_5.raw);
}

void ispblk_cadj_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_cadj_config *cfg)
{
	uintptr_t cadj = ctx->phys_regs[ISP_BLK_ID_CADJ];
	union reg_cadj_0 reg_0;
	union reg_cadj_1 reg_1;

	if (!TUNING_IP_ENABLE2(hsv_cadj_enable) || !cfg->update)
		return;

	reg_0.raw = 0;
	reg_0.bits.u1_enable = cfg->enable;
	reg_0.bits.u1_yee_enable = cfg->yee_enable;
	reg_0.bits.u10_yee_pos_gain = cfg->yee_pos_gain;
	reg_0.bits.u10_yee_neg_gain = cfg->yee_neg_gain;
	reg_0.bits.u1_yee_pos_invert = cfg->yee_pos_invert;
	reg_0.bits.u1_yee_neg_invert = cfg->yee_neg_invert;
	ISP_WR_REG(cadj, reg_cadj_t, reg_0, reg_0.raw);

	if (!cfg->enable)
		return;

	reg_1.raw = 0;
	reg_1.bits.u1_ybrt_enable = cfg->ybrt_enable;
	reg_1.bits.u8_ybrt_gain = cfg->ybrt_gain;
	reg_1.bits.u1_hue_rotate_enable = cfg->hue_rotate_enable;
	reg_1.bits.u2_hue_quadrant = cfg->hue_quadrant;
	reg_1.bits.u1_sat2sat_enable = cfg->sat2sat_enable;
	reg_1.bits.u8_sat2sat_gain = cfg->sat2sat_gain;
	reg_1.bits.u1_color_protect_enable = cfg->color_protect_enable;
	reg_1.bits.u5_color_protect_blend = cfg->color_protect_blend;
	reg_1.bits.u1_luma2sat_enable = cfg->luma2sat_enable;
	ISP_WR_REG(cadj, reg_cadj_t, reg_1, reg_1.raw);

	ISP_WR_REGS_BURST(cadj, reg_cadj_t, reg_2,
			cfg->burst_cfg, cfg->burst_cfg.cadj_2);
}

//rgb_top
void ispblk_ee_ext_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ee_ext_config *cfg)
{
	uintptr_t ee_ext = ctx->phys_regs[ISP_BLK_ID_PRE_EE_EXT];

	if (!TUNING_IP_ENABLE1(ee_ext_enable) || !cfg->update)
		return;

	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_enable, cfg->enable);
	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, hw_auto_cg_en, cfg->enable);

	if (!cfg->enable)
		return;

	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_ch_selection, cfg->ee_ch_selection);
	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_gamma_selection, cfg->ee_gamma_selection);
	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_debug_mode, cfg->ee_debug_mode);

	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_gamma_lut_u10_0, cfg->gamma_lut[0]);
	ISP_WR_BITS(ee_ext, reg_ee_ext_t, ee_ext_reg0, ee_gamma_lut_u10_1, cfg->gamma_lut[1]);

	ISP_WR_REGS_BURST(ee_ext, reg_ee_ext_t, ee_ext_gamma_0,
				cfg->gamma_burst_cfg, cfg->gamma_burst_cfg.ee_ext_gamma_0);

	/* PreSharpen coefficients sit across _resv holes; the real offsets
	 * are e5c_2=0x60, e5a_2=0x6C, e5b_2=0x78, e7_0=0x7C, e7_1=0x80,
	 * e7_2=0x84, so write them one by one.
	 */
	ISP_WR_REG(ee_ext, reg_ee_ext_t, ee_ext_e5c_2,
		   cfg->cpef_burst_cfg.ee_ext_e5c_2.raw);
	ISP_WR_REG(ee_ext, reg_ee_ext_t, ee_ext_e5a_2,
		   cfg->cpef_burst_cfg.ee_ext_e5a_2.raw);
	ISP_WR_REG(ee_ext, reg_ee_ext_t, ee_ext_e5b_2,
		   cfg->cpef_burst_cfg.ee_ext_e5b_2.raw);
	ISP_WR_REG(ee_ext, reg_ee_ext_t, ee_ext_e7_0,
		   cfg->cpef_burst_cfg.ee_ext_e7_0.raw);
	ISP_WR_REG(ee_ext, reg_ee_ext_t, ee_ext_e7_1,
		   cfg->cpef_burst_cfg.ee_ext_e7_1.raw);
	ISP_WR_REG(ee_ext, reg_ee_ext_t, ee_ext_e7_2,
		   cfg->cpef_burst_cfg.ee_ext_e7_2.raw);

	ISP_WR_REGS_BURST(ee_ext, reg_ee_ext_t, ee_ext_norm,
			cfg->reg0_burst_cfg, cfg->reg0_burst_cfg.ee_ext_norm);

	ISP_WR_REGS_BURST(ee_ext, reg_ee_ext_t, ee_ext_region_2,
			cfg->reg1_burst_cfg, cfg->reg1_burst_cfg.ee_ext_region_2);
}

void ispblk_ccm_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ccm_config *cfg)
{
	uintptr_t ccm = ctx->phys_regs[ISP_BLK_ID_CCM];

	if (!TUNING_IP_ENABLE1(rgb_ccm_enable) || !cfg->update)
		return;

	ISP_WR_BITS(ccm, reg_isp_ccm_t, ccm_ctrl, ccm_enable, cfg->enable);

	if (!cfg->enable)
		return;

	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_00, cfg->coef[0][0]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_01, cfg->coef[0][1]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_02, cfg->coef[0][2]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_10, cfg->coef[1][0]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_11, cfg->coef[1][1]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_12, cfg->coef[1][2]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_20, cfg->coef[2][0]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_21, cfg->coef[2][1]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_22, cfg->coef[2][2]);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_overexp_str, cfg->over_str);
	ISP_WR_REG(ccm, reg_isp_ccm_t, ccm_overexp_thr, cfg->over_thr);
}

void ispblk_csc_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_csc_config *cfg)
{
	uintptr_t csc = ctx->phys_regs[ISP_BLK_ID_CSC];
	union reg_isp_csc_4 csc_4;
	union reg_isp_csc_5 csc_5;
	union reg_isp_csc_6 csc_6;
	union reg_isp_csc_7 csc_7;
	union reg_isp_csc_8 csc_8;
	union reg_isp_csc_9 csc_9;

	if (!TUNING_IP_ENABLE1(rgb_r2y4_enable) || !cfg->update)
		return;

	ISP_WR_BITS(csc, reg_isp_csc_t, reg_0, csc_enable, cfg->enable);

	if (!cfg->enable)
		return;

	csc_4.raw = 0;
	csc_4.bits.coeff_00 = cfg->coeff[0] & 0x3fff;
	csc_4.bits.coeff_01 = cfg->coeff[1] & 0x3fff;
	ISP_WR_REG(csc, reg_isp_csc_t, reg_4, csc_4.raw);

	csc_5.raw = 0;
	csc_5.bits.coeff_02 = cfg->coeff[2] & 0x3fff;
	csc_5.bits.coeff_10 = cfg->coeff[3] & 0x3fff;
	ISP_WR_REG(csc, reg_isp_csc_t, reg_5, csc_5.raw);

	csc_6.raw = 0;
	csc_6.bits.coeff_11 = cfg->coeff[4] & 0x3fff;
	csc_6.bits.coeff_12 = cfg->coeff[5] & 0x3fff;
	ISP_WR_REG(csc, reg_isp_csc_t, reg_6, csc_6.raw);

	csc_7.raw = 0;
	csc_7.bits.coeff_20 = cfg->coeff[6] & 0x3fff;
	csc_7.bits.coeff_21 = cfg->coeff[7] & 0x3fff;
	ISP_WR_REG(csc, reg_isp_csc_t, reg_7, csc_7.raw);

	csc_8.raw = 0;
	csc_8.bits.coeff_22 = cfg->coeff[8] & 0x3fff;
	csc_8.bits.offset_0 = cfg->offset[0] & 0x7ff;
	ISP_WR_REG(csc, reg_isp_csc_t, reg_8, csc_8.raw);

	csc_9.raw = 0;
	csc_9.bits.offset_1 = cfg->offset[1] & 0x7ff;
	csc_9.bits.offset_2 = cfg->offset[2] & 0x7ff;
	ISP_WR_REG(csc, reg_isp_csc_t, reg_9, csc_9.raw);
}

void ispblk_ldci_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ldci_config *cfg,
	const u8 pipe)
{
	uintptr_t ldci = ctx->phys_regs[ISP_BLK_ID_LDCI];
	uintptr_t isptop = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	bool is_tile = ctx->pipe[pipe].hw_param.tile_num > 1;
	// union reg_ldci_ldci_crop_width ldci_crop_width;
	// union reg_ldci_ldci_crop_height ldci_crop_height;
	union reg_ldci_ldci_ctl ldci_ctl;
	bool dci_on;
	bool gate_on;

	if (!TUNING_IP_ENABLE2(yuv_ldci_enable) || !cfg->update)
		return;

	/* yuv_ldci_enable is the LDCI/DCI shared block gate: keep it on while
	 * either of them is enabled. ldci_ctl is read through the shadow bank
	 * (ldci_shdw_sel = 1, never written by the driver), so bit4 is the value
	 * software last published for DCI.
	 */
	ldci_ctl.raw = ISP_RD_REG(ldci, reg_ldci_t, ldci_ctl);
	dci_on = ldci_ctl.bits.dci_enable;
	ldci_ctl.bits.ldci_enable = cfg->ldci_enable;
	ldci_ctl.bits.ldci_luma_prot_en = cfg->ldci_enable ? cfg->ldci_luma_prot_en : 0;
	ISP_WR_REG(ldci, reg_ldci_t, ldci_ctl, ldci_ctl.raw);

	gate_on = cfg->ldci_enable || dci_on;
	ISP_WR_BITS(isptop, reg_isp_top_t, ip_enable2, yuv_ldci_enable, gate_on);

	/* The DCI tile path derives its ROI from this geometry, so cache it even
	 * when LDCI itself is disabled.
	 */
	if (cfg->burst_0_cfg.ldci_blk_num.bits.ldci_blk_num_h_fullimage)
		ctx->pipe[pipe].cfg.ldci.blk_num_h_fullimage =
			cfg->burst_0_cfg.ldci_blk_num.bits.ldci_blk_num_h_fullimage;
	if (cfg->burst_0_cfg.ldci_luma_prot_lut4.bits.ldci_blk_num_v_fullimage)
		ctx->pipe[pipe].cfg.ldci.blk_num_v_fullimage =
			cfg->burst_0_cfg.ldci_luma_prot_lut4.bits.ldci_blk_num_v_fullimage;

	if (!cfg->ldci_enable)
		return;

	/* cache LDCI 几何 tunable into pipe cfg.ldci (per-frame 共享输入,
	 * update_calc/update_setting 从 ctx->pipe[pipe].cfg.ldci 读) */
	ctx->pipe[pipe].cfg.ldci.pixel_align = 4;	/* Excel 定值, 无寄存器 */

	/* ADR 8 方案 A: tile 模式下 burst_0 拆分，跳过 ldci_blk_num/ldci_blk_size
	* (由 ispblk_ldci_update per-tile 路径下发, vi_yuv_ip_ctrl.c:238/255-257)。
	* reciprocal_0/luma_prot_lut0..4 显式逐寄存器写 (6 个 32bit)，
	* reciprocal_1 单独写；非 tile 模式保持原整块 burst 写。 */
	if (is_tile) {
		ISP_WR_REG(ldci, reg_ldci_t, ldci_reciprocal_0,
				cfg->burst_0_cfg.ldci_reciprocal_0.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut0,
				cfg->burst_0_cfg.ldci_luma_prot_lut0.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut1,
				cfg->burst_0_cfg.ldci_luma_prot_lut1.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut2,
				cfg->burst_0_cfg.ldci_luma_prot_lut2.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut3,
				cfg->burst_0_cfg.ldci_luma_prot_lut3.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_luma_prot_lut4,
				cfg->burst_0_cfg.ldci_luma_prot_lut4.raw);
		ISP_WR_REG(ldci, reg_ldci_t, ldci_reciprocal_1,
				cfg->burst_0_cfg.ldci_reciprocal_1.raw);
	} else {
		ISP_WR_REGS_BURST(ldci, reg_ldci_t, ldci_reciprocal_0,
				cfg->burst_0_cfg, cfg->burst_0_cfg.ldci_reciprocal_0);
	}
	ISP_WR_REGS_BURST(ldci, reg_ldci_t, ldci_luma_gain_lut0,
			cfg->burst_1_cfg, cfg->burst_1_cfg.ldci_luma_gain_lut0);

	// ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_enable, cfg->ldci_crop_enable);
	// ldci_crop_width.bits.ldci_crop_w_str = cfg->drc_crop_w_str;
	// ldci_crop_width.bits.ldci_crop_w_end = cfg->drc_crop_w_end;
	// ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_width, ldci_crop_width.raw);

	// ldci_crop_height.bits.ldci_crop_h_str = cfg->drc_crop_h_str;
	// ldci_crop_height.bits.ldci_crop_h_end = cfg->drc_crop_h_end;
	// ISP_WR_REG(ldci, reg_ldci_t, ldci_crop_height, ldci_crop_height.raw);
}

void ispblk_dci_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_dci_config *cfg,
	const u8 pipe)
{
	uintptr_t dci = ctx->phys_regs[ISP_BLK_ID_LDCI];
	uintptr_t isptop = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	bool is_tile = ctx->pipe[pipe].hw_param.tile_num > 1;
	bool ldci_on;
	bool gate_on;
	union reg_ldci_ldci_ctl ldci_ctl;
	union reg_ldci_ldci_roi_axis_0 ldci_roi_axis_0;
	union reg_ldci_ldci_roi_axis_1 ldci_roi_axis_1;

	if (!TUNING_IP_ENABLE2(yuv_ldci_enable) || !cfg->update)
		return;

	/* cache DCI tunable into pipe cfg.ldci (per-frame 共享输入,
	 * update_calc/update_setting 从 ctx->pipe[pipe].cfg.ldci 读) */
	ctx->pipe[pipe].cfg.ldci.histsample_step = cfg->dci_histsample_step;
	ctx->pipe[pipe].cfg.ldci.roi_x = cfg->dci_roi_start_x;
	ctx->pipe[pipe].cfg.ldci.roi_y = cfg->dci_roi_start_y;
	ctx->pipe[pipe].cfg.ldci.roi_w = cfg->dci_roi_width;
	ctx->pipe[pipe].cfg.ldci.roi_h = cfg->dci_roi_height;

	/* Same shared block gate as ispblk_ldci_tun_cfg(); bit0 is read through
	 * the shadow bank and holds the LDCI value just published above.
	 */
	ldci_ctl.raw = ISP_RD_REG(dci, reg_ldci_t, ldci_ctl);
	ldci_on = ldci_ctl.bits.ldci_enable;
	ldci_ctl.bits.dci_enable = cfg->dci_enable;
	ISP_WR_REG(dci, reg_ldci_t, ldci_ctl, ldci_ctl.raw);

	gate_on = ldci_on || cfg->dci_enable;
	ISP_WR_BITS(isptop, reg_isp_top_t, ip_enable2, yuv_ldci_enable, gate_on);

	/* ADR 8: tile 模式下 histsample_step + roi_* 由 update_calc 统一下发,
	 * 此处已 cache 到 cfg.ldci，寄存器仅非 tile 直写 */
	if (!is_tile) {
		ISP_WR_BITS(dci, reg_ldci_t, ldci_roi_ctl, dci_histsample_step, cfg->dci_histsample_step);
		ISP_WR_BITS(dci, reg_ldci_t, ldci_roi_ctl, dci_roi_enable, cfg->dci_roi_enable);

		ldci_roi_axis_0.raw = 0;
		ldci_roi_axis_0.bits.dci_roi_start_x = cfg->dci_roi_start_x;
		ldci_roi_axis_0.bits.dci_roi_start_y = cfg->dci_roi_start_y;
		ISP_WR_REG(dci, reg_ldci_t, ldci_roi_axis_0, ldci_roi_axis_0.raw);

		ldci_roi_axis_1.raw = 0;
		ldci_roi_axis_1.bits.dci_roi_width = cfg->dci_roi_width;
		ldci_roi_axis_1.bits.dci_roi_height = cfg->dci_roi_height;
		ISP_WR_REG(dci, reg_ldci_t, ldci_roi_axis_1, ldci_roi_axis_1.raw);
	}

	ispblk_dci_map_config(ctx, 1, cfg->dci_ygamma_curve);
}

void ispblk_pre_ee_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_pre_ee_config *cfg)
{
	uintptr_t ee_front = ctx->phys_regs[ISP_BLK_ID_PRE_EE_FRONT];
	uintptr_t ee_back = ctx->phys_regs[ISP_BLK_ID_PRE_EE_BACK];
	bool front_enabled = TUNING_IP_ENABLE2(yuv_ee_f_enable);
	bool back_enabled = TUNING_IP_ENABLE2(yuv_ee_b_enable);

	if (!cfg->update || (!front_enabled && !back_enabled))
		return;

	if (front_enabled) {
		ISP_WR_BITS(ee_front, reg_ee_add_t, ee_add_reg0, ee_enable, cfg->ee_enable);
		ISP_WR_BITS(ee_front, reg_ee_add_t, ee_add_reg0, hw_auto_cg_en, cfg->ee_enable);
		ISP_WR_BITS(ee_front, reg_ee_add_t, ee_add_reg0, ee_debug_mode, cfg->ee_debug_mode);
	}
	if (back_enabled) {
		ISP_WR_BITS(ee_back, reg_ee_add_back_t, ee_add_b_reg0, ee_enable, cfg->ee_enable);
		ISP_WR_BITS(ee_back, reg_ee_add_back_t, ee_add_b_reg0, hw_auto_cg_en, cfg->ee_enable);
		ISP_WR_BITS(ee_back, reg_ee_add_back_t, ee_add_b_reg0, ee_debug_mode, cfg->ee_debug_mode);
	}

	if (front_enabled && cfg->ee_enable) {
		ISP_WR_REGS_BURST(ee_front, reg_ee_add_t, ee_add_overshoot_0,
				cfg->burst_cfg, cfg->burst_cfg.ee_add_overshoot_0);
	}
}

void ispblk_tnr_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_tnr_config *cfg,
	const u8 pipe)
{
	uintptr_t matf = ctx->phys_regs[ISP_BLK_ID_TNR];
	uintptr_t isptop = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	union reg_matf_0 reg_0;
	union reg_matf_1 reg_1;
	union reg_matf_41 reg_41;
	union reg_matf_42 reg_42;
	union reg_matf_43 reg_43;
	u32 k;

	if (!TUNING_IP_ENABLE2(yuv_3dnr_enable) || !ctx->is_3dnr_on || !cfg->update)
		return;

	/* reg_1: tnr/ynr/cnr enable + motion threshold + residual/debug 等 tuning 参数.
	 * read-modify-write 保留保留位 (同 ispblk_cnr_tun_cfg cnr_ctrl_sw_hw 模式) */
	reg_1.raw = ISP_RD_REG(matf, reg_matf_t, reg_1);
	reg_1.bits.tnr_enable = cfg->tnr_enable;
	reg_1.bits.tnr_ynr_enable = cfg->tnr_ynr_enable;
	reg_1.bits.tnr_cnr_enable = cfg->tnr_cnr_enable;
	reg_1.bits.tnr_motion_downsample_threshold_y_low =
		cfg->tnr_motion_downsample_threshold_y_low;
	reg_1.bits.tnr_motion_downsample_threshold_y_high =
		cfg->tnr_motion_downsample_threshold_y_high;
	reg_1.bits.tnr_diff_blur_strength_y = cfg->tnr_diff_blur_strength_y;
	reg_1.bits.tnr_ynr_2d_center_weight_zero_enable =
		cfg->tnr_ynr_2d_center_weight_zero_enable;
	reg_1.bits.tnr_ynr_3d_center_weight_zero_enable =
		cfg->tnr_ynr_3d_center_weight_zero_enable;
	reg_1.bits.tnr_ynr_small_vibration_suppression_enable =
		cfg->tnr_ynr_small_vibration_suppression_enable;
	reg_1.bits.tnr_ynr_residual_threshold = cfg->tnr_ynr_residual_threshold;
	reg_1.bits.tnr_cnr_residual_threshold = cfg->tnr_cnr_residual_threshold;
	reg_1.bits.tnr_debug_mode = cfg->tnr_debug_mode;
	ISP_WR_REG(matf, reg_matf_t, reg_1, reg_1.raw);

	reg_0.raw = ISP_RD_REG(matf, reg_matf_t, reg_0);
	reg_0.bits.dma_enable = cfg->tnr_enable ? 0x3F : 0x0;
	reg_0.bits.force_mono_enable = cfg->force_mono_enable;
	ISP_WR_REG(matf, reg_matf_t, reg_0, reg_0.raw);

	ISP_WR_BITS(isptop, reg_isp_top_t, ip_enable2, yuv_3dnr_enable, cfg->tnr_enable);

	if (!cfg->tnr_enable)
		return;

	/* burst: reg_2..reg_40 (39 consecutive registers), reg_41..reg_44 written
	 * separately. burst_cfg deliberately skips reg_41/42/43: they are fixed
	 * non-tuning merge/static constants, so they are not part of burst_cfg and a
	 * single ISP_WR_REGS_BURST cannot be used (matf_44 would land on reg_41).
	 * The loop below therefore keeps skipping them and the constants are
	 * programmed explicitly afterwards, so a soft reset cannot leave them at 0
	 * (static_3d_w3 = 0 would drop the temporal denoise floor).
	 * The 190x ISP_WR_REGS_BURST is a plain osal_io_write loop as well.
	 */
	{
		uintptr_t ofst = _OFST(reg_matf_t, reg_2);

		for (k = 0; k < 39; k++) {
			u32 val = (&cfg->burst_cfg.matf_2 + k)->raw;
			osal_io_write(matf + ofst + (k * 4), val);
		}
	}
	/* reg_41/42/43: fixed merge/static constants, identical to cmodel
	 * isp_tnr_ctrl.c and to the measured board values (see the note above).
	 * reg_41 and reg_43 use all 32 bits; reg_42 only uses the low 30 bits and
	 * bit31:30 are undefined reserved bits reading back as 0, so raw = 0 is safe
	 * for all three and no read-modify-write is needed.
	 */
	reg_41.raw = 0;
	reg_41.bits.tnr_ynr_merge_enable = 1;
	reg_41.bits.tnr_cnr_merge_enable = 1;
	reg_41.bits.tnr_ynr_prev_w = 0;
	reg_41.bits.tnr_cnr_prev_w = 0;
	reg_41.bits.tnr_ynr_merge_edge_str1 = 2;
	reg_41.bits.tnr_cnr_merge_edge_str1 = 2;
	reg_41.bits.tnr_ynr_merge_edge_str2 = 3;
	reg_41.bits.tnr_cnr_merge_edge_str2 = 3;
	reg_41.bits.tnr_ynr_merge_edge_t1 = 3;
	reg_41.bits.tnr_ynr_merge_edge_t2 = 5;
	ISP_WR_REG(matf, reg_matf_t, reg_41, reg_41.raw);

	reg_42.raw = 0;
	reg_42.bits.tnr_cnr_merge_edge_t1 = 3;
	reg_42.bits.tnr_cnr_merge_edge_t2 = 5;
	reg_42.bits.tnr_ynr_static_2d_t1 = 3;
	reg_42.bits.tnr_cnr_static_2d_t1 = 3;
	reg_42.bits.tnr_ynr_static_2d_t2 = 5;
	reg_42.bits.tnr_cnr_static_2d_t2 = 5;
	reg_42.bits.tnr_ynr_static_3d_w1 = 16;
	ISP_WR_REG(matf, reg_matf_t, reg_42, reg_42.raw);

	reg_43.raw = 0;
	reg_43.bits.tnr_cnr_static_3d_w1 = 16;
	reg_43.bits.tnr_ynr_static_3d_w2 = 24;
	reg_43.bits.tnr_cnr_static_3d_w2 = 24;
	reg_43.bits.tnr_ynr_static_3d_w3 = 30;
	reg_43.bits.tnr_cnr_static_3d_w3 = 30;
	reg_43.bits.tnr_ynr_static_2d_enable = 1;
	reg_43.bits.tnr_cnr_static_2d_enable = 1;
	ISP_WR_REG(matf, reg_matf_t, reg_43, reg_43.raw);

	ISP_WR_REG(matf, reg_matf_t, reg_44, cfg->burst_cfg.matf_44.raw);
}

void ispblk_cnr_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_cnr_config *cfg,
	const u8 pipe)
{
	uintptr_t cnr = ctx->phys_regs[ISP_BLK_ID_CNR];
	uintptr_t isptop = ctx->phys_regs[ISP_BLK_ID_ISPTOP];
	union reg_cnr_cnr_ctrl_sw_hw cnr_ctrl_sw_hw;

	if (!TUNING_IP_ENABLE2(yuv_cnr_enable) || !cfg->update)
		return;

	ISP_WR_BITS(isptop, reg_isp_top_t, ip_enable2, yuv_cnr_enable, cfg->cnr_enable);

	if (!cfg->cnr_enable)
		return;

	ISP_WR_BITS(cnr, reg_cnr_t, cnr_ctrl_hw_only, cnr_enable, cfg->cnr_enable);
	ISP_WR_BITS(cnr, reg_cnr_t, cnr_ctrl_hw_only, hw_auto_cg_en, cfg->cnr_enable);

	cnr_ctrl_sw_hw.raw = ISP_RD_REG(cnr, reg_cnr_t, cnr_ctrl_sw_hw);
	cnr_ctrl_sw_hw.bits.cnr_cmf_en = cfg->cnr_cmf_en;
	cnr_ctrl_sw_hw.bits.cnr_lca_enable = cfg->cnr_lca_enable;
	cnr_ctrl_sw_hw.bits.cnr_ife2_filter_en = cfg->cnr_ife2_filter_en;
	cnr_ctrl_sw_hw.bits.cnr_chra_en = cfg->cnr_chra_en;
	cnr_ctrl_sw_hw.bits.cnr_m_chra_bypass = cfg->cnr_m_chra_bypass;
	cnr_ctrl_sw_hw.bits.cnr_chra_dbgmode = cfg->cnr_chra_dbgmode;
	cnr_ctrl_sw_hw.bits.cnr_chra_sat_outbld_en = cfg->cnr_chra_sat_outbld_en;

	ISP_WR_REG(cnr, reg_cnr_t, cnr_ctrl_sw_hw, cnr_ctrl_sw_hw.raw);

	if (ctx->pipe[pipe].cfg.cnr_scale_shift != cfg->cnr_scale_shift) {
		if (ctx->pipe[pipe].cfg.cnr_scale_shift == ctx->pipe[pipe].cfg.cnr_cur_scale_shift) {
			vi_pr(VI_DBG, "cnr_scale_shift %d -> %d\n",
				ctx->pipe[pipe].cfg.cnr_scale_shift,
				cfg->cnr_scale_shift);
			ctx->pipe[pipe].cfg.cnr_scale_shift = cfg->cnr_scale_shift;
		} else {
			vi_pr(VI_WARN, "cnr change not idle, please wait next frame\n");
		}
	}


	ISP_WR_REG(cnr, reg_cnr_t, cnr_subim_outsel, cfg->cnr_subim_outsel);

	ISP_WR_REGS_BURST(cnr, reg_cnr_t, cnr_cmf_ksize,
				cfg->burst0_cfg, cfg->burst0_cfg.cnr_cmf_ksize);
}

void ispblk_ee_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ee_config *cfg)
{
	uintptr_t post_ee = ctx->phys_regs[ISP_BLK_ID_POST_EE];
	union reg_isp_ee_00 reg_00;
	union reg_isp_ee_04 reg_04;
	union reg_isp_ee_0c reg_0c;
	union reg_isp_ee_10 reg_10;

	if (!TUNING_IP_ENABLE2(yuv_postee_enable) || !cfg->update)
		return;

	reg_00.raw = ISP_RD_REG(post_ee, reg_isp_ee_t, reg_00);
	reg_00.bits.ee_enable = cfg->ee_enable;
	reg_00.bits.ee_debug_mode = cfg->ee_debug_mode;
	reg_00.bits.ee_coring_th = cfg->ee_coring_th;
	reg_00.bits.ee_chroma_adptctrl_en = cfg->ee_chroma_adptctrl_en;
	reg_00.bits.hw_auto_cg_en = cfg->ee_enable;
	ISP_WR_REG(post_ee, reg_isp_ee_t, reg_00, reg_00.raw);

	reg_04.raw = 0;
	reg_04.bits.ee_overshoot_clip_ratio = cfg->ee_overshoot_clip_ratio;
	reg_04.bits.ee_undershoot_clip_ratio = cfg->ee_undershoot_clip_ratio;
	ISP_WR_REG(post_ee, reg_isp_ee_t, reg_04, reg_04.raw);

	reg_0c.raw = 0;
	reg_0c.bits.ee_delta_wt_src_opt = cfg->ee_delta_wt_src_opt;
	reg_0c.bits.ee_delta_wt_coring_th = cfg->ee_delta_wt_coring_th;
	reg_0c.bits.ee_delta_wt_gain = cfg->ee_delta_wt_gain;
	reg_0c.bits.ee_noise_level = cfg->ee_noise_level;
	ISP_WR_REG(post_ee, reg_isp_ee_t, reg_0c, reg_0c.raw);

	reg_10.raw = 0;
	reg_10.bits.ee_blend_degamma = cfg->ee_blend_degamma;
	reg_10.bits.ee_sharp_str = cfg->ee_sharp_str;
	ISP_WR_REG(post_ee, reg_isp_ee_t, reg_10, reg_10.raw);

	ISP_WR_REGS_BURST(post_ee, reg_isp_ee_t, reg_a4,
			cfg->nlut_burst_cfg, cfg->nlut_burst_cfg.reg_a4);
	ISP_WR_REGS_BURST(post_ee, reg_isp_ee_t, reg_178,
			cfg->chra_burst_cfg, cfg->chra_burst_cfg.reg_178);
}

void ispblk_cacp_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_cacp_config *cfg)
{
	uintptr_t cacp = ctx->phys_regs[ISP_BLK_ID_CA];
	u16 i;
	union reg_ca_00 ca_00;
	union reg_ca_04 wdata;
	int pipe = ctx->cfg_info.slot.pipe;

	if (!TUNING_IP_ENABLE2(yuv_ca_enable) || !cfg->update)
		return;

	/*
	 * Disabling only closes the block gate. mode, iso ratio and the 256
	 * entry LUT are not touched: the block does not read them while it is
	 * off, and the next enable reprograms them in the same update.
	 */
	if (!cfg->enable) {
		ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_enable, 0);
		return;
	}

	ca_00.raw = ISP_RD_REG(cacp, reg_ca_t, reg_00);
	ca_00.bits.cacp_enable		= cfg->enable;
	ca_00.bits.cacp_mode		= cfg->mode; // 0 CA mode, 1 CP mode
	ca_00.bits.cacp_iso_ratio	= cfg->iso_ratio;
	ISP_WR_REG(cacp, reg_ca_t, reg_00, ca_00.raw);

	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_mem_sw_mode, 1);
	if (cfg->mode == 0) {
		for (i = 0; i < 256; i++) {
			wdata.raw = 0;
			wdata.bits.cacp_mem_d = cfg->ca_y_ratio_lut[i];
			wdata.bits.cacp_mem_w = 1;
			ISP_WR_REG(cacp, reg_ca_t, reg_04, wdata.raw);
		}
	} else { //cp mode workaround for uv swap in offline scaler
		if (ctx->pipe[pipe].cfg.is_uv_swap && ctx->pipe[pipe].cfg.is_offline_scaler) {
			for (i = 0; i < 256; i++) {
				wdata.raw = 0;
				wdata.bits.cacp_mem_d = ((cfg->cp_y_lut[i] << 16) |
						(cfg->cp_v_lut[i] << 8) | (cfg->cp_u_lut[i]));
				wdata.bits.cacp_mem_w = 1;
				ISP_WR_REG(cacp, reg_ca_t, reg_04, wdata.raw);
			}
		} else {
			for (i = 0; i < 256; i++) {
				wdata.raw = 0;
				wdata.bits.cacp_mem_d = ((cfg->cp_y_lut[i] << 16) |
						(cfg->cp_u_lut[i] << 8) | (cfg->cp_v_lut[i]));
				wdata.bits.cacp_mem_w = 1;
				ISP_WR_REG(cacp, reg_ca_t, reg_04, wdata.raw);
			}
		}
	}

	ISP_WR_BITS(cacp, reg_ca_t, reg_00, cacp_mem_sw_mode, 0);
}

void ispblk_ca2_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ca2_config *cfg)
{
	uintptr_t ca_lite = ctx->phys_regs[ISP_BLK_ID_CA_LITE];

	if (!TUNING_IP_ENABLE2(yuv_ca_lite_enable) || !cfg->update)
		return;

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_00, ca_lite_enable, cfg->enable);

	if (!cfg->enable)
		return;

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_04, ca_lite_lut_in_0, cfg->lut_in[0]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_04, ca_lite_lut_in_1, cfg->lut_in[1]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_08, ca_lite_lut_in_2, cfg->lut_in[2]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_08, ca_lite_lut_in_3, cfg->lut_in[3]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_0c, ca_lite_lut_in_4, cfg->lut_in[4]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_0c, ca_lite_lut_in_5, cfg->lut_in[5]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_10, ca_lite_lut_out_0, cfg->lut_out[0]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_10, ca_lite_lut_out_1, cfg->lut_out[1]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_14, ca_lite_lut_out_2, cfg->lut_out[2]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_14, ca_lite_lut_out_3, cfg->lut_out[3]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_18, ca_lite_lut_out_4, cfg->lut_out[4]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_18, ca_lite_lut_out_5, cfg->lut_out[5]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_1c, ca_lite_lut_slp_0, cfg->lut_slp[0]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_1c, ca_lite_lut_slp_1, cfg->lut_slp[1]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_20, ca_lite_lut_slp_2, cfg->lut_slp[2]);
	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_20, ca_lite_lut_slp_3, cfg->lut_slp[3]);

	ISP_WR_BITS(ca_lite, reg_ca_lite_t, reg_24, ca_lite_lut_slp_4, cfg->lut_slp[4]);
}

void ispblk_ycur_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_ycur_config *cfg)
{
	uintptr_t ycur = ctx->phys_regs[ISP_BLK_ID_YCURVE];
	u16 i = 0;

	union reg_isp_ycurv_ycur_prog_data reg_data;
	union reg_isp_ycurv_ycur_prog_ctrl prog_ctrl;

	if (!TUNING_IP_ENABLE2(yuv_ycurve_enable) || !cfg->update)
		return;

	ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_ctrl, ycur_enable, cfg->enable);

	if (cfg->enable) {
		prog_ctrl.raw = ISP_RD_REG(ycur, reg_isp_ycurv_t, ycur_prog_ctrl);
		prog_ctrl.bits.ycur_wsel = prog_ctrl.bits.ycur_wsel ^ 1;
		prog_ctrl.bits.ycur_prog_en = 1;
		ISP_WR_REG(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, prog_ctrl.raw);

		ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_st_addr, ycur_st_addr, 0);
		ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_st_addr, ycur_st_w, 1);
		ISP_WR_REG(ycur, reg_isp_ycurv_t, ycur_prog_max, cfg->lut_256);

		for (i = 0; i < 64; i += 2) {
			reg_data.raw = 0;
			reg_data.bits.ycur_data_e = cfg->lut[i];
			reg_data.bits.ycur_data_o = cfg->lut[i + 1];
			reg_data.bits.ycur_w = 1;
			ISP_WR_REG(ycur, reg_isp_ycurv_t, ycur_prog_data, reg_data.raw);
		}

		ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_rsel, prog_ctrl.bits.ycur_wsel);
		ISP_WR_BITS(ycur, reg_isp_ycurv_t, ycur_prog_ctrl, ycur_prog_en, 0);
	}
}

void ispblk_post_rawtop_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_post_tun_cfg *post_tun,
	const u8 pipe)
{
	//rawtop
	struct sop_vip_isp_lblc_config *lblc_cfg;
	struct sop_vip_isp_ae_config *ae_cfg;
	struct sop_vip_isp_lsc_config *lsc_cfg;
	struct sop_vip_isp_wbg_config *wbg_cfg;
	struct sop_vip_isp_dpc_config *dpc_cfg;
	struct sop_vip_isp_ge_config *ge_cfg;
	struct sop_vip_isp_af_config *af_cfg;
	struct sop_vip_isp_bnr_config *bnr_cfg;
	struct sop_vip_isp_lscr_config *lscr_cfg;
	struct sop_vip_isp_drc_config *drc_cfg;
	struct sop_vip_isp_demosiac_config *demosiac_cfg;

	/* ADR 8: ae/lsc 从 pre_fe 收敛至 postraw rawtop 编排起始 */
	lblc_cfg = &post_tun->lblc_cfg;
	ispblk_lblc_tun_cfg(ctx, lblc_cfg);

	ae_cfg = &post_tun->ae_cfg;
	ispblk_ae_tun_cfg(ctx, ae_cfg, pipe);

	lsc_cfg = &post_tun->lsc_cfg;
	ispblk_lsc_tun_cfg(ctx, lsc_cfg);

	wbg_cfg = &post_tun->wbg_cfg;
	ispblk_blc_dg_wb_tun_cfg(ctx, wbg_cfg);

	dpc_cfg = &post_tun->dpc_cfg;
	ispblk_dpc_tun_cfg(ctx, dpc_cfg);

	ge_cfg = &post_tun->ge_cfg;
	ispblk_ge_tun_cfg(ctx, ge_cfg);

	af_cfg = &post_tun->af_cfg;
	ispblk_af_tun_cfg(ctx, af_cfg);

	bnr_cfg = &post_tun->bnr_cfg;
	ispblk_bnr_tun_cfg(ctx, bnr_cfg);

	lscr_cfg = &post_tun->lscr_cfg;
	ispblk_lscr_tun_cfg(ctx, lscr_cfg);

	drc_cfg = &post_tun->drc_cfg;
	ispblk_drc_tun_cfg(ctx, drc_cfg, pipe);

	demosiac_cfg = &post_tun->demosiac_cfg;
	ispblk_demosiac_tun_cfg(ctx, demosiac_cfg);
}

void ispblk_post_rgbtop_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_post_tun_cfg *post_tun,
	const u8 pipe)
{
	//rgb_top
	struct sop_vip_isp_ee_ext_config *ee_ext_cfg; // New
	struct sop_vip_isp_ccm_config *ccm_cfg; // A2 change
	struct sop_vip_isp_gamma_config *gamma_cfg; // A2 change
	struct sop_vip_isp_cctrl_config *cctrl_cfg; // A2 change
	struct sop_vip_isp_csc_config *csc_cfg; // A2

	ee_ext_cfg = &post_tun->ee_ext_cfg;
	ispblk_ee_ext_tun_cfg(ctx, ee_ext_cfg);

	ccm_cfg = &post_tun->ccm_cfg;
	ispblk_ccm_tun_cfg(ctx, ccm_cfg);

	gamma_cfg = &post_tun->gamma_cfg;
	ispblk_gamma_tun_cfg(ctx, gamma_cfg);

	/* ADR 8: clut_cfg 已从 post_tun 移除，CLUT tuning no-op */
	ispblk_clut_tun_cfg(ctx, pipe);

	cctrl_cfg = &post_tun->cctrl_cfg;
	ispblk_cctrl_tun_cfg(ctx, cctrl_cfg);

	csc_cfg = &post_tun->csc_cfg;
	ispblk_csc_tun_cfg(ctx, csc_cfg);
}

void ispblk_post_yuvtop_tun_cfg(
	struct isp_ctx *ctx,
	struct sop_vip_isp_post_tun_cfg *post_tun,
	const u8 pipe)
{
	//yuvtop
	struct sop_vip_isp_pre_ee_config *pre_ee_cfg; // New
	struct sop_vip_isp_cadj_config *cadj_cfg; // New
	struct sop_vip_isp_ldci_config *ldci_cfg; // New
	struct sop_vip_isp_dci_config *dci_cfg; // New
	struct sop_vip_isp_tnr_config *tnr_cfg; // New
	struct sop_vip_isp_cnr_config *cnr_cfg; // New
	struct sop_vip_isp_ee_config *ee_cfg; // New
	struct sop_vip_isp_cacp_config *cacp_cfg; // A2
	struct sop_vip_isp_ca2_config *ca2_cfg; // A2
	struct sop_vip_isp_ycur_config *ycur_cfg; // A2

	pre_ee_cfg = &post_tun->pre_ee_cfg;
	ispblk_pre_ee_tun_cfg(ctx, pre_ee_cfg);

	cadj_cfg = &post_tun->cadj_cfg;
	ispblk_cadj_tun_cfg(ctx, cadj_cfg);

	ldci_cfg = &post_tun->ldci_cfg;
	ispblk_ldci_tun_cfg(ctx, ldci_cfg, pipe);

	dci_cfg = &post_tun->dci_cfg;
	ispblk_dci_tun_cfg(ctx, dci_cfg, pipe);

	tnr_cfg = &post_tun->tnr_cfg;
	ispblk_tnr_tun_cfg(ctx, tnr_cfg, pipe);

	cnr_cfg = &post_tun->cnr_cfg;
	ispblk_cnr_tun_cfg(ctx, cnr_cfg, pipe);

	ee_cfg = &post_tun->ee_cfg;
	ispblk_ee_tun_cfg(ctx, ee_cfg);

	cacp_cfg = &post_tun->cacp_cfg;
	ispblk_cacp_tun_cfg(ctx, cacp_cfg);

	ca2_cfg = &post_tun->ca2_cfg;
	ispblk_ca2_tun_cfg(ctx, ca2_cfg);

	ycur_cfg = &post_tun->ycur_cfg;
	ispblk_ycur_tun_cfg(ctx, ycur_cfg);
}

void postraw_tuning_update(
	struct isp_ctx *ctx,
	const u8 pipe)
{
	u8 tun_idx = 0;
	static int stop_update = -1;
	struct sop_vip_isp_post_cfg     *post_cfg;
	struct sop_vip_isp_post_tun_cfg *post_tun;

	if (!tuning_buf_addr.post_vir[pipe])
		return;

	post_cfg = (struct sop_vip_isp_post_cfg *)tuning_buf_addr.post_vir[pipe];
	tun_idx  = post_cfg->tun_idx;

	vi_pr(VI_DBG, "Postraw_(%d->%d) tuning update(%d):idx(%d)\n", ctx->pipe[pipe].cfg.bind_raw,
			pipe, post_cfg->tun_update[tun_idx], tun_idx);

	if ((tun_idx >= TUNING_NODE_NUM) || (post_cfg->tun_update[tun_idx] == 0))
		return;

	if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP) {
		vi_pr(VI_DBG, "Postraw_%d stop tuning_update for bypass sensor\n", pipe);
		return;
	}

	post_tun = &post_cfg->tun_cfg[tun_idx];

	if (tuning_dis[2]) {
		if (tuning_dis[0] == 0) {
			vi_pr(VI_DBG, "raw_%d stop tuning_update immediately\n", pipe);
			return;
		} else if ((tuning_dis[0] - 1) == pipe) {//stop on next
			if (stop_update > 0) {
				vi_pr(VI_DBG, "raw_%d stop tuning_update\n", pipe);
				return;
			}
			stop_update = 1;
		} else {//must update tuning buf for sensor, it's will be not trrigered
			stop_update = 0;
		}
	} else
		stop_update = 0;


	if (!ctx->pipe[pipe].cfg.is_yuv_sensor) {
		ispblk_post_rawtop_tun_cfg(ctx, post_tun, pipe);
		ispblk_post_rgbtop_tun_cfg(ctx, post_tun, pipe);
	}

	ispblk_post_yuvtop_tun_cfg(ctx, post_tun, pipe);
}
