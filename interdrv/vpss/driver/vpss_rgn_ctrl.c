#include "vpss_debug.h"
#include "vpss_ctx.h"
#include "vpss_driver.h"
#include "vpss_device.h"
#include "vpss_rgn_ctrl.h"


/* ---- helper: get dev_idx for rgn layer adjustment ---- */

static int vpss_get_dev_idx(vpss_grp grp, vpss_chn chn, struct vpss_ctx *ctx)
{
	u8 dev_id;

	if (check_vpss_grp_valid(grp))
		return -1;

	if (check_vpss_grp_created(grp, ctx))
		return -1;

	dev_id = ctx->grp_ctx[grp]->dev_id;

	if (ctx->vpss_mode.mode == VPSS_MODE_SINGLE) {
		return chn;
	} else {
		if (dev_id == 1)
			return chn;
		else
			return 3;
	}

	return -1;
}

static inline int check_vpss_id(vpss_grp grp, vpss_chn chn, struct vpss_ctx *ctx)
{
	if (check_vpss_grp_valid(grp))
		return ERR_VPSS_ILLEGAL_PARAM;

	if (check_vpss_grp_created(grp, ctx)) {
		TRACE_VPSS(DBG_ERR, "Grp(%d) isn't created yet.\n", grp);
		return ERR_VPSS_UNEXIST;
	}

	if (check_vpss_chn_valid(grp, chn, ctx->grp_ctx[grp]->chn_max_num))
		return ERR_VPSS_ILLEGAL_PARAM;
	return 0;
}

s32 vpss_get_rgn_hdls(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
		       rgn_type_e type, rgn_handle hdls[], struct vpss_ctx *ctx)
{
	s32 ret, i;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;

	if (hdls == NULL) {
		TRACE_VPSS(DBG_ERR, "hdls is null.\n");
		return ERR_VPSS_NULL_PTR;
	}

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	if (layer >= RGN_MAX_LAYER_VPSS) {
		TRACE_VPSS(DBG_ERR, "invalid layer(%d)\n", layer);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	if (type == OVERLAY_RGN || type == COVER_RGN) {
		for (i = 0; i < RGN_MAX_NUM_VPSS; ++i)
			hdls[i] = chn_ctx->rgn_handle[layer][i];
	} else if (type == COVEREX_RGN) {
		for (i = 0; i < RGN_COVEREX_MAX_NUM; ++i)
			hdls[i] = chn_ctx->cover_ex_handle[i];
	} else if (type == MOSAIC_RGN) {
		for (i = 0; i < RGN_MOSAIC_MAX_NUM; ++i)
			hdls[i] = chn_ctx->mosaic_handle[i];
	} else {
		ret = ERR_VPSS_NOT_SUPPORT;
	}

	osal_mutex_unlock(&grp_ctx->lock);

	return ret;
}

s32 vpss_set_rgn_hdls(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
		       rgn_type_e type, rgn_handle hdls[], struct vpss_ctx *ctx)
{
	s32 ret, i;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;

	if (hdls == NULL) {
		TRACE_VPSS(DBG_ERR, "hdls is null.\n");
		return ERR_VPSS_NULL_PTR;
	}

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	if (layer >= RGN_MAX_LAYER_VPSS) {
		TRACE_VPSS(DBG_ERR, "invalid layer(%d)\n", layer);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	if (type == OVERLAY_RGN || type == COVER_RGN) {
		for (i = 0; i < RGN_MAX_NUM_VPSS; ++i)
			chn_ctx->rgn_handle[layer][i] = hdls[i];
	} else if (type == COVEREX_RGN) {
		for (i = 0; i < RGN_COVEREX_MAX_NUM; ++i)
			chn_ctx->cover_ex_handle[i] = hdls[i];
	} else if (type == MOSAIC_RGN) {
		for (i = 0; i < RGN_MOSAIC_MAX_NUM; ++i)
			chn_ctx->mosaic_handle[i] = hdls[i];
	} else {
		ret = ERR_VPSS_NOT_SUPPORT;
	}
	osal_mutex_unlock(&grp_ctx->lock);

	return ret;
}

s32 vpss_set_rgn_cfg(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
		     struct rgn_cfg *cfg, struct vpss_ctx *ctx)
{
	s32 ret;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;

	if (cfg == NULL) {
		TRACE_VPSS(DBG_ERR, "cfg is null.\n");
		return ERR_VPSS_NULL_PTR;
	}

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	if (layer >= RGN_MAX_LAYER_VPSS) {
		TRACE_VPSS(DBG_ERR, "invalid layer(%d)\n", layer);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	osal_memcpy(&chn_ctx->rgn_cfg[layer], cfg, sizeof(*cfg));
	chn_ctx->is_cfg_changed = true;
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

s32 vpss_set_rgn_coverex_cfg(vpss_grp grp_id, vpss_chn chn_id,
			      struct rgn_coverex_cfg *cfg, struct vpss_ctx *ctx)
{
	s32 ret;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;

	if (cfg == NULL) {
		TRACE_VPSS(DBG_ERR, "cfg is null.\n");
		return ERR_VPSS_NULL_PTR;
	}

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	osal_memcpy(&chn_ctx->rgn_coverex_cfg, cfg, sizeof(*cfg));
	chn_ctx->is_cfg_changed = true;
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

s32 vpss_set_rgn_mosaic_cfg(vpss_grp grp_id, vpss_chn chn_id,
			     struct rgn_mosaic_cfg *cfg, struct vpss_ctx *ctx)
{
	s32 ret;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;

	if (cfg == NULL) {
		TRACE_VPSS(DBG_ERR, "cfg is null.\n");
		return ERR_VPSS_NULL_PTR;
	}

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	osal_memcpy(&chn_ctx->rgn_mosaic_cfg, cfg, sizeof(*cfg));
	chn_ctx->is_cfg_changed = true;
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

/* helper: get drv_dev from ctx */
static inline struct vpss_drv_dev *drv_dev_from_ctx(struct vpss_ctx *ctx)
{
	return osal_container_of(ctx, struct vpss_drv_dev, ctx);
}

s32 vpss_set_rgn_lut_cfg(vpss_grp grp_id, vpss_chn chn_id,
			  struct rgn_lut_cfg *cfg, struct vpss_ctx *ctx)
{
	s32 ret;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;
	u8 layer = cfg->lut_layer;

	if (cfg == NULL) {
		TRACE_VPSS(DBG_ERR, "cfg is null.\n");
		return ERR_VPSS_NULL_PTR;
	}

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	osal_memcpy(&chn_ctx->rgn_cfg[layer].rgn_lut_cfg, cfg, sizeof(*cfg));
	chn_ctx->is_cfg_changed = true;
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

s32 vpss_get_rgn_ow_addr(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
			  rgn_handle handle, u64 *addr, struct vpss_ctx *ctx)
{
	s32 ret, i;
	u8 ow_inst;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;
	int dev_idx;

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	dev_idx = vpss_get_dev_idx(grp_id, chn_id, ctx);
	if (dev_idx < 0)
		return -1;

	if (layer >= RGN_MAX_LAYER_VPSS) {
		TRACE_VPSS(DBG_ERR, "invalid layer(%d)\n", layer);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	for (i = 0; i < RGN_MAX_NUM_VPSS; ++i) {
		if (chn_ctx->rgn_handle[layer][i] == handle) {
			ow_inst = i;
			break;
		}
	}
	if (i == RGN_MAX_NUM_VPSS) {
		osal_mutex_unlock(&grp_ctx->lock);
		return -1;
	}
	/* get GOP address through core api */
	vpss_core_get_gop_addr(&drv_dev_from_ctx(ctx)->core[dev_idx], layer, ow_inst, addr);
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

s32 vpss_clr_rgn_ow_addr(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
			  u8 ow_inst, struct vpss_ctx *ctx)
{
	s32 ret;
	int dev_idx;
	struct vpss_grp_ctx *grp_ctx;

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	dev_idx = vpss_get_dev_idx(grp_id, chn_id, ctx);
	if (dev_idx < 0)
		return -1;

	if (layer >= RGN_MAX_LAYER_VPSS) {
		TRACE_VPSS(DBG_ERR, "invalid layer(%d)\n", layer);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	grp_ctx = ctx->grp_ctx[grp_id];

	osal_mutex_lock(&grp_ctx->lock);
	/* clear GOP address through core api */
	vpss_core_clr_gop_addr(&drv_dev_from_ctx(ctx)->core[dev_idx], layer, ow_inst);
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

s32 vpss_get_rgn_ow_inst(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
			  rgn_handle handle, struct vpss_ctx *ctx, u8 *ow_inst)
{
	s32 ret, i;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	if (layer >= RGN_MAX_LAYER_VPSS) {
		TRACE_VPSS(DBG_ERR, "invalid layer(%d)\n", layer);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	osal_mutex_lock(&grp_ctx->lock);
	for (i = 0; i < RGN_MAX_NUM_VPSS; ++i) {
		if (chn_ctx->rgn_handle[layer][i] == handle) {
			*ow_inst = i;
			break;
		}
	}
	if (i == RGN_MAX_NUM_VPSS) {
		osal_mutex_unlock(&grp_ctx->lock);
		return -1;
	}
	osal_mutex_unlock(&grp_ctx->lock);

	return 0;
}

s32 vpss_is_rgn_addr_in_use(vpss_grp grp_id, vpss_chn chn_id, u32 layer,
			     rgn_handle handle, u64 addr, u8 *in_use, struct vpss_ctx *ctx)
{
	s32 ret, i, j;
	u8 ow_inst;
	int dev_idx;
	u64 hw_addr = 0;
	unsigned long flags;
	struct vpss_grp_ctx *grp_ctx;
	struct vpss_chn_ctx *chn_ctx;
	struct vpss_device *device;
	struct vpss_job *job_item;

	*in_use = 0;

	grp_ctx = ctx->grp_ctx[grp_id];
	chn_ctx = &grp_ctx->chn_ctxs[chn_id];

	ret = check_vpss_id(grp_id, chn_id, ctx);
	if (ret != 0)
		return ret;

	dev_idx = vpss_get_dev_idx(grp_id, chn_id, ctx);
	if (dev_idx < 0)
		return -1;

	osal_mutex_lock(&grp_ctx->lock);

	for (i = 0; i < RGN_MAX_NUM_VPSS; ++i) {
		if (chn_ctx->rgn_handle[layer][i] == handle) {
			ow_inst = i;
			break;
		}
	}
	if (i == RGN_MAX_NUM_VPSS) {
		osal_mutex_unlock(&grp_ctx->lock);
		return -1;
	}

	/* check hardware register */
	vpss_core_get_gop_addr(&drv_dev_from_ctx(ctx)->core[dev_idx], layer, ow_inst, &hw_addr);
	if (hw_addr == addr) {
		*in_use = 1;
		osal_mutex_unlock(&grp_ctx->lock);
		return 0;
	}


	if (chn_ctx->rgn_cfg[layer].param[chn_ctx->rgn_cfg[layer].odec.attached_ow].phy_addr == addr) {
		*in_use = 1;
		osal_mutex_unlock(&grp_ctx->lock);
		return 0;
	}

	// check all jobs in job_online_queue
	device = (struct vpss_device *)grp_ctx->device_ptr;
	osal_spin_lock_irqsave(&device->sched_lock, &flags);
	osal_list_for_each_entry(job_item, &device->job_online_queue, list) {
		if (job_item->grp_id != grp_id)
			continue;
		for (j = 0; j < RGN_MAX_NUM_VPSS; j++) {
			if (job_item->cfg.chn_cfg[chn_id].gop_cfg[layer].param[j].phy_addr == addr) {
				*in_use = 1;
				osal_spin_unlock_irqrestore(&device->sched_lock, &flags);
				osal_mutex_unlock(&grp_ctx->lock);
				return 0;
			}
		}
	}
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);


	osal_mutex_unlock(&grp_ctx->lock);
	return 0;
}
