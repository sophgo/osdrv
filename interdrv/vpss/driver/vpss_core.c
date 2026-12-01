#include "osal.h"
#include "vpss_debug.h"
#include "vpss_core.h"

/* ---- per-core property macros (indexed by core->id) ---- */

#define GET_VPSS_NAME(ID)            VPSS##ID##_NAME
#define GET_VPSS_CLK_NAME(ID)        VPSS##ID##_CLK_NAME
#define GET_VPSS_SUPPORT_RDMA(ID)    VPSS##ID##_SUPPORT_RDMA
#define GET_VPSS_SUPPORT_SBM(ID)     VPSS##ID##_SUPPORT_SBM
#define GET_VPSS_VGOP_NUM(ID)        VPSS##ID##_VGOP_NUM
#define GET_VPSS_HW_LIMIT_W(ID)      VPSS##ID##_HW_LIMIT_WIDTH

/* ---- per-core property fill (from vpss_define.h macros) ---- */

static int fill_param_from_cfg(u8 id, struct vpss_core *core)
{
	char *vpss_name;
	char *vpss_clk_name;

	switch (id) {
	case 0:
		vpss_name = GET_VPSS_NAME(0);
		vpss_clk_name = GET_VPSS_CLK_NAME(0);
		core->support_rdma = GET_VPSS_SUPPORT_RDMA(0);
		core->support_sbm = GET_VPSS_SUPPORT_SBM(0);
		core->vgop_num = GET_VPSS_VGOP_NUM(0);
		core->hw_limit_w = GET_VPSS_HW_LIMIT_W(0);
		break;
	case 1:
		vpss_name = GET_VPSS_NAME(1);
		vpss_clk_name = GET_VPSS_CLK_NAME(1);
		core->support_rdma = GET_VPSS_SUPPORT_RDMA(1);
		core->support_sbm = GET_VPSS_SUPPORT_SBM(1);
		core->vgop_num = GET_VPSS_VGOP_NUM(1);
		core->hw_limit_w = GET_VPSS_HW_LIMIT_W(1);
		break;
	case 2:
		vpss_name = GET_VPSS_NAME(2);
		vpss_clk_name = GET_VPSS_CLK_NAME(2);
		core->support_rdma = GET_VPSS_SUPPORT_RDMA(2);
		core->support_sbm = GET_VPSS_SUPPORT_SBM(2);
		core->vgop_num = GET_VPSS_VGOP_NUM(2);
		core->hw_limit_w = GET_VPSS_HW_LIMIT_W(2);
		break;
#if VPSS_CORE_NUM > 3
	case 3:
		vpss_name = GET_VPSS_NAME(3);
		vpss_clk_name = GET_VPSS_CLK_NAME(3);
		core->support_rdma = GET_VPSS_SUPPORT_RDMA(3);
		core->support_sbm = GET_VPSS_SUPPORT_SBM(3);
		core->vgop_num = GET_VPSS_VGOP_NUM(3);
		core->hw_limit_w = GET_VPSS_HW_LIMIT_W(3);
		break;
#endif
	default:
		TRACE_VPSS(DBG_ERR, "core id(%d) out of range.\n", id);
		return OSAL_EINVAL;
	}

	osal_strncpy(core->name, vpss_name, sizeof(core->name) - 1);
	core->name[sizeof(core->name) - 1] = '\0';
	osal_strncpy(core->clk_name, vpss_clk_name, sizeof(core->clk_name) - 1);
	core->clk_name[sizeof(core->clk_name) - 1] = '\0';

	return 0;
}

/* ---- internal ISR (registered via osal_irq_request) ---- */

static int _vpss_core_isr_handler(int irq, void *data)
{
	struct vpss_core *core = (struct vpss_core *)data;
	unsigned long flags;
	bool frame_done = false;

	if (core->irq_num != (u32)irq) {
		TRACE_VPSS(DBG_ERR, "core(%d) irq(%d) mismatch, expected(%d).\n",
			   core->id, irq, core->irq_num);
		return OSAL_IRQ_NONE;
	}

	osal_spin_lock_irqsave(&core->lock, &flags);
	core->ops->intr_clear(core, &core->intr_status);

	if (core->intr_status.cmdq_end) {
		core->intr_status.cmdq_end = false;
		core->ops->cmdq_clear(core);
		core->cmdq_int_cnt++;
		osal_atomic_cmpxchg(&core->state, VPSS_RUNNING, VPSS_END);
		frame_done = true;
		TRACE_VPSS(DBG_DEBUG, "core(%d) cmdq_end, state->END.\n", core->id);
	} else if (core->intr_status.sc_end && core->intr_status.img_end) {
		core->intr_status.sc_end = false;
		core->intr_status.img_end = false;
		core->checksum = core->ops->get_checksum(core);
		core->int_cnt++;
		osal_atomic_cmpxchg(&core->state, VPSS_RUNNING, VPSS_END);
		frame_done = true;
		TRACE_VPSS(DBG_DEBUG, "core(%d) sc_end, state->END.\n", core->id);
	}
	osal_spin_unlock_irqrestore(&core->lock, &flags);

	/* device layer callback handled via device->job_done */
	if (frame_done)
		core->frame_done_notify(core->data);

	return OSAL_IRQ_HANDLED;
}


/* ---- public API ---- */

int vpss_core_init(struct vpss_core *core, osal_platform_device *pdev,
		   const struct vpss_core_hw_ops *ops)
{
	osal_resource *res = NULL;
	int ret;

	if (!core || !pdev || !ops)
		return OSAL_EINVAL;

	core->pdev = pdev;
	core->ops = ops;

	/* fill per-core properties from vpss_define.h macros */
	ret = fill_param_from_cfg(core->id, core);
	if (ret)
		return ret;

	/* map register base (per-core, eliminates set_base_addr chip difference) */
	res = (osal_resource *)osal_platform_get_resource_byname(pdev, OSAL_IORESOURCE_MEM, core->name);
	if (!res) {
		TRACE_VPSS(DBG_ERR, "No MEM resource for %s.\n", core->name);
		return OSAL_ENODEV;
	}
	core->reg_phys_base = res ? (uintptr_t)res->start : 0;
	core->reg_base = (uintptr_t)osal_devm_ioremap(pdev, res->start, osal_resource_size(res));
	TRACE_VPSS(DBG_WARN, "%s, phy_addr:%lx, vir_addr:%lx.\n", core->name, core->reg_phys_base, core->reg_base);

	/* get IRQ */
	core->irq_num = osal_platform_get_irq_byname(pdev, core->name);
	if (core->irq_num < 0) {
		TRACE_VPSS(DBG_ERR, "No IRQ resource for %s.\n", core->name);
		return OSAL_ENODEV;
	}
	TRACE_VPSS(DBG_WARN, "%s, irq_num:%d.\n", core->name, core->irq_num);

	/* get clock */
	core->clk = osal_platform_get_clk_byname(pdev, core->clk_name);
	if (!core->clk)
		TRACE_VPSS(DBG_ERR, "Cannot get source clk for %s.\n", core->clk_name);

	/* request IRQ */
	ret = osal_irq_request(core->irq_num, _vpss_core_isr_handler,
			       0, core->name, core);
	if (ret) {
		TRACE_VPSS(DBG_ERR, "Unable to request vpss IRQ(%d) for %s.\n",
			   core->irq_num, core->name);
		return ret;
	}

	/* initialize locks and state */
	osal_spin_lock_init(&core->lock);
	osal_atomic_set(&core->state, VPSS_IDLE);

	/* default: register-direct mode */
	core->cmdq_mode = false;

	/* runtime defaults */
	core->is_master = 0;
	core->checksum = 0;
	core->start_cnt = 0;
	core->int_cnt = 0;
	core->data = NULL;
	osal_memset(&core->intr_status, 0, sizeof(core->intr_status));
	osal_memset(&core->cfg, 0, sizeof(core->cfg));
	core->ext_task = (core->id == EXT_TASK_VPSS_INDEX);
	/* cmdq buffer allocated at driver load for vpss2 (the cmdq executor) */
	if (core->support_rdma && core->ext_task) {
		core->cmdq_buf.cmdq_buf_size = VPSS_CMDQ_BUF_SIZE;
		osal_ion_alloc((unsigned long *)&core->cmdq_buf.cmdq_phy_addr,
					&core->cmdq_buf.cmdq_vir_addr,
					(unsigned char *)"cmdq_buffer",
					core->cmdq_buf.cmdq_buf_size,
					true);
		if (!core->cmdq_buf.cmdq_vir_addr) {
			TRACE_VPSS(DBG_ERR, "core(%d) failed to alloc cmdq buf.\n", core->id);
			return OSAL_ENOMEM;
		}
	} else {
		core->ext_task = false;
		core->cmdq_buf.cmdq_phy_addr = 0;
		core->cmdq_buf.cmdq_vir_addr = NULL;
		core->cmdq_buf.cmdq_buf_size = 0;
	}

	/* initialize hardware: enable clk → ip_init → disable clk */
	osal_clk_prepare_enable(core->clk);
	core->ops->init(core);
	osal_clk_disable(core->clk);

	TRACE_VPSS(DBG_INFO, "vpss core(%d) [%s] init done, irq=%d.\n",
		   core->id, core->name, core->irq_num);

	return 0;
}

int vpss_core_deinit(struct vpss_core *core)
{
	if (!core)
		return OSAL_EINVAL;

	/* free IRQ */
	osal_irq_free(core->irq_num, core);

	osal_platform_put_clk(core->pdev, core->clk);
	core->clk = NULL;

	/* free cmdq buffer if allocated */
	if (core->cmdq_buf.cmdq_phy_addr) {
		osal_ion_free(core->cmdq_buf.cmdq_phy_addr);
		core->cmdq_buf.cmdq_phy_addr = 0;
		core->cmdq_buf.cmdq_vir_addr = NULL;
		core->cmdq_buf.cmdq_buf_size = 0;
	}

	osal_spin_lock_destroy(&core->lock);

	TRACE_VPSS(DBG_INFO, "vpss core(%d) deinit done.\n", core->id);
	return 0;
}

void vpss_core_reset(struct vpss_core *core, bool is_sbm, bool toggle)
{
	if (!core || !core->ops)
		return;

	if (!osal_clk_is_enabled(core->clk))
		osal_clk_enable(core->clk);
	core->ops->reset(core, is_sbm, toggle);
	osal_atomic_set(&core->state, VPSS_IDLE);
	osal_clk_disable(core->clk);
	TRACE_VPSS(DBG_INFO, "vpss core(%d) reset (sbm=%d, toggle=%d).\n",
		   core->id, is_sbm, toggle);
}

void vpss_core_set_cfg(struct vpss_core *core, const struct vpss_img_in_cfg *grp_cfg,
	const struct vpss_sc_cfg *chn_cfg)
{
	if (!core || !grp_cfg || !chn_cfg)
		return;

	osal_memcpy(&core->cfg.grp_cfg, grp_cfg, sizeof(*grp_cfg));
	osal_memcpy(&core->cfg.chn_cfg, chn_cfg, sizeof(*chn_cfg));
}

void vpss_core_set_mode(struct vpss_core *core, bool cmdq_mode)
{
	if (!core)
		return;

	core->cmdq_mode = cmdq_mode;

	/* allocate cmdq buffer on first switch to cmdq mode */
	if (cmdq_mode && core->support_rdma && !core->cmdq_buf.cmdq_vir_addr) {
		core->cmdq_buf.cmdq_buf_size = VPSS_CMDQ_BUF_SIZE;
		 osal_ion_alloc((unsigned long *)&core->cmdq_buf.cmdq_phy_addr,
						&core->cmdq_buf.cmdq_vir_addr,
						(unsigned char *)"cmdq_buffer",
						core->cmdq_buf.cmdq_buf_size,
					    true);
		if (!core->cmdq_buf.cmdq_vir_addr) {
			TRACE_VPSS(DBG_ERR, "core(%d) failed to alloc cmdq buf.\n", core->id);
			core->cmdq_mode = false;
		}
	}

	TRACE_VPSS(DBG_INFO, "vpss core(%d) mode: %s.\n",
		   core->id, cmdq_mode ? "cmdq" : "direct");
}

int vpss_core_commit(struct vpss_core *core, bool sc_enable, bool is_share)
{
	if (!core || !core->ops)
		return OSAL_EINVAL;

	if (core->cmdq_mode) {
		/* cmdq: pack cfg into command buffer */
		return core->ops->cmdq_add_task(core, &core->cfg);
	}

	/* register-direct: write img (+sc) + top to registers */
	osal_clk_enable(core->clk);
	core->ops->img_update(core);
	if (sc_enable) {
		core->ops->sc_update(core);
		osal_atomic_set(&core->state, VPSS_RUNNING);
	} else {
		/* disabled channel: mark END so job_finish can proceed */
		osal_atomic_set(&core->state, VPSS_END);
	}
	core->ops->top_update(core, is_share, sc_enable);
	osal_clk_disable(core->clk);

	return 0;
}

void vpss_core_arm(struct vpss_core *core)
{
	if (!core || !core->ops)
		return;

	osal_clk_enable(core->clk);
	core->intr_status.sc_end = false;
	core->intr_status.img_end = false;
	core->ops->arm(core);
	if (osal_atomic_read(&core->state) == VPSS_RUNNING)
		core->start_cnt++;
}

void vpss_core_trigger(struct vpss_core *core)
{
	unsigned long flags;

	if (!core || !core->ops)
		return;

	osal_spin_lock_irqsave(&core->lock, &flags);

	if (core->cmdq_mode) {
		core->ops->cmdq_kick(core);
	} else {
		core->ops->trigger(core);
	}

	osal_spin_unlock_irqrestore(&core->lock, &flags);

	TRACE_VPSS(DBG_INFO, "vpss core(%d) triggered (%s mode).\n",
		   core->id, core->cmdq_mode ? "cmdq" : "direct");
}

void vpss_core_done(struct vpss_core *core)
{
	if (!core)
		return;

	osal_atomic_set(&core->state, VPSS_IDLE);
	osal_clk_disable(core->clk);
}

void vpss_core_get_info(struct vpss_core *core, struct vpss_frame_done_info *info)
{
	if (!core)
		return;

	info->checksum = core->checksum;
}

int vpss_core_cmdq_add_task(struct vpss_core *core, const struct vpss_core_cfg *cfg)
{
	if (!core || !core->ops || !cfg)
		return OSAL_EINVAL;

	return core->ops->cmdq_add_task(core, cfg);
}

void vpss_core_cmdq_kick(struct vpss_core *core)
{
	if (!core || !core->ops)
		return;

	osal_clk_enable(core->clk);
	osal_atomic_set(&core->state, VPSS_RUNNING);
	core->cmdq_start_cnt++;
	core->ops->cmdq_kick(core);
}

int vpss_core_tile_update(struct vpss_core *core, u8 h_num, u8 v_num,
			  u8 index, struct vpss_tile_cfg *cfg)
{
	int ret;

	if (!core || !core->ops || !cfg)
		return OSAL_EINVAL;

	osal_clk_enable(core->clk);
	ret = core->ops->tile_update(core, h_num, v_num, index, cfg);
	if (ret) {
		osal_atomic_set(&core->state, VPSS_END);
	} else {
		osal_atomic_set(&core->state, VPSS_RUNNING);
	}
	osal_clk_disable(core->clk);

	return  ret;
}

void vpss_core_dump_status(struct vpss_core *core)
{
	if (!core || !core->ops || !core->ops->dump_status)
		return;

	core->ops->dump_status(core);
}

void vpss_core_get_sbm_pos(struct vpss_core *core, int *y_pos, int *uv_pos)
{
	if (!core || !core->ops || !core->ops->get_sbm_pos)
		return;

	core->ops->get_sbm_pos(core, y_pos, uv_pos);
}

void vpss_core_clear_sbm(struct vpss_core *core)
{
	if (!core || !core->ops || !core->ops->clear_sbm)
		return;

	osal_clk_enable(core->clk);
	core->ops->clear_sbm(core);
	osal_clk_disable(core->clk);
}

void vpss_core_suspend(struct vpss_core *core)
{
	if (!core)
		return;
}

void vpss_core_resume(struct vpss_core *core)
{
	if (!core || !core->ops)
		return;

	/* re-init the IP: enable clk → ip_init → disable clk (as at probe) */
	osal_clk_enable(core->clk);
	core->ops->init(core);
	osal_clk_disable(core->clk);
}

void vpss_core_get_gop_addr(struct vpss_core *core, u8 layer, u8 ow_inst, u64 *addr)
{
	if (!core || !core->ops || !core->ops->get_gop_addr)
		return;

	core->ops->get_gop_addr(core, layer, ow_inst, addr);
}

void vpss_core_clr_gop_addr(struct vpss_core *core, u8 layer, u8 ow_inst)
{
	if (!core || !core->ops || !core->ops->clr_gop_addr)
		return;

	core->ops->clr_gop_addr(core, layer, ow_inst);
}
