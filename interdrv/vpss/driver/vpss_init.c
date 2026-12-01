#include "osal.h"
#include "vpss_debug.h"
#include "vpss_driver.h"
#include "vpss_device.h"
#include "vpss_task.h"
#include "vpss_sdk_layer.h"
#include "vpss_proc.h"
#include "vpss_rgn_ctrl.h"
#include "base_cb.h"
#include "vpss_cb.h"
#include "vi_cb.h"
#include "rgn_cb.h"
#include "venc_cb.h"
#include "ldc_cb.h"
#include "bind.h"
#include "base_common.h"

#define VPSS_TIMEOUT_US (3000000)
#define VPSS_SUSPEND_TIMEOUT_MS (40)	/* match the drain window of vpss_device_remove_job */


/* ---- ISR upward callback: core → device ISR notify ---- */

static void _vpss_frame_done_notify(void *data)
{
	struct vpss_device *device = (struct vpss_device *)data;

	vpss_device_isr_notify(device);
}

static int _vpss_online_err_cb(u8 snr_num, struct vpss_drv_dev *drv_dev)
{
	int i, j;
	struct vpss_device *device = NULL;

	for (i = 0; i < VPSS_DEVICE_NUM; i++)
		if (drv_dev->device[i].is_online)
			device = &drv_dev->device[i];

	if (device == NULL) {
		TRACE_VPSS(DBG_ERR, "Not device online.\n");
		return -1;
	}
	TRACE_VPSS(DBG_WARN, "grp(%d) online error.\n", snr_num);

	for (i = 0; i < device->core_num; i++) {
		if (device->core_list[i]->support_sbm) {
			mmf_bind_dest_s bind_dest;
			mmf_chn_s chn = {.mod_id = ID_VPSS, .dev_id = snr_num, .chn_id = i};
			struct base_exe_m_cb exe_cb;
			struct venc_skip_frm_info info;

			info.venc_chn = -1;
			if (bind_get_dst(&chn, &bind_dest) == 0) {
				for (j = 0; j < bind_dest.num; ++j) {
					if (bind_dest.mmf_chn[j].mod_id == ID_VENC)
						info.venc_chn = bind_dest.mmf_chn[j].chn_id;
				}
			}

			exe_cb.callee = E_MODULE_VCODEC;
			exe_cb.caller = E_MODULE_VPSS;
			exe_cb.cmd_id = VENC_CB_SKIP_FRM;
			exe_cb.data = &info;
			base_exe_module_cb(&exe_cb);

			TRACE_VPSS(DBG_WARN, "venc skip frame.\n");
		}
	}

	if (device->job && (osal_atomic_read(&device->state) == VPSS_RUNNING)) {
		vpss_device_reset_job(device, device->job);
	}

	return 0;
}

int _vpss_call_vi_reset(void)
{
	struct base_exe_m_cb exe_cb;

	exe_cb.callee = E_MODULE_VI;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VI_CB_RESET_ISP;
	exe_cb.data   = NULL;

	return base_exe_module_cb(&exe_cb);
}

static int _vpss_set_vc_sbm_done(int venc_chn, struct vpss_drv_dev *drv_dev)
{
	int i;
	unsigned int diff_us;
	osal_timeval now;
	struct vpss_device *device = NULL;;

	TRACE_VPSS(DBG_INFO, "vc frame done.\n");

	for (i = 0; i < VPSS_DEVICE_NUM; i++)
		if (drv_dev->device[i].is_sbm) {
			device = &drv_dev->device[i];
			break;
		}

	if (!device)
		return -1;

	if (sbm_wait_vc_done) {
		device->vc_sbm_done = true;
		vpss_device_isr_notify(device);
	}

	//timeout
	osal_gettimeofday(&now);
	diff_us = get_diff_in_us(device->ts_start, now);
	if ((diff_us > VPSS_TIMEOUT_US) &&
		(osal_atomic_read(&device->state) == VPSS_RUNNING)) {
		TRACE_VPSS(DBG_INFO, "sbm timeout.\n");
		vpss_device_reset_job(device, device->job);
		if (device->is_online)
			_vpss_call_vi_reset();
		else
			vpss_device_try_schedule(device);
	}

	return 0;
}


/* ---- module callback handler (inter-module RPC) ---- */

static int _vpss_core_cb(void *dev, cb_modules_id caller, u32 cmd, void *arg)
{
	struct vpss_drv_dev *drv_dev = (struct vpss_drv_dev *)dev;
	struct vpss_ctx *ctx = &drv_dev->ctx;
	int rc = -1;

	switch (cmd) {
	case VPSS_CB_VI_ONLINE_TRIGGER: {
		/* ISP triggers online VPSS: find the online device and dispatch */
		int i;
		for (i = 0; i < VPSS_DEVICE_NUM; i++) {
			if (drv_dev->device[i].is_online) {
				rc = vpss_device_online_run(&drv_dev->device[i],
					(struct vpss_online_cb_info *)arg);
				break;
			}
		}
		break;
	}

	case VPSS_CB_SET_VIVPSSMODE: {
		const vi_vpss_mode_s *vi_vpss_mode = (const vi_vpss_mode_s *)arg;
		osal_memcpy(&ctx->vi_vpss_mode, vi_vpss_mode, sizeof(vi_vpss_mode_s));
		rc = 0;
		break;
	}

	case VPSS_CB_GET_RGN_HDLS: {
		struct _rgn_hdls_cb_param *attr = (struct _rgn_hdls_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		rgn_handle *handle = attr->hdls;
		rgn_type_e type = attr->type;
		u32 layer = attr->layer;

		rc = vpss_get_rgn_hdls(grp, chn, layer, type, handle, ctx);
		break;
	}

	case VPSS_CB_SET_RGN_HDLS: {
		struct _rgn_hdls_cb_param *attr = (struct _rgn_hdls_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		rgn_handle *handle = attr->hdls;
		rgn_type_e type = attr->type;
		u32 layer = attr->layer;

		rc = vpss_set_rgn_hdls(grp, chn, layer, type, handle, ctx);
		break;
	}

	case VPSS_CB_SET_RGN_CFG: {
		struct _rgn_cfg_cb_param *attr = (struct _rgn_cfg_cb_param *)arg;
		struct rgn_cfg *rgn_cfg = &attr->rgn_cfg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		u32 layer = attr->layer;

		rc = vpss_set_rgn_cfg(grp, chn, layer, rgn_cfg, ctx);
		break;
	}

	case VPSS_CB_SET_RGNEX_CFG: {
		TRACE_VPSS(DBG_ERR, "Not support rgn_ex\n");
		rc = -1;
		break;
	}

	case VPSS_CB_SET_COVEREX_CFG: {
		struct _rgn_coverex_cfg_cb_param *attr = (struct _rgn_coverex_cfg_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;

		rc = vpss_set_rgn_coverex_cfg(grp, chn, &attr->rgn_coverex_cfg, ctx);
		break;
	}

	case VPSS_CB_SET_MOSAIC_CFG: {
		struct _rgn_mosaic_cfg_cb_param *attr = (struct _rgn_mosaic_cfg_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;

		rc = vpss_set_rgn_mosaic_cfg(grp, chn, &attr->rgn_mosaic_cfg, ctx);
		break;
	}

	case VPSS_CB_SET_RGN_LUT_CFG: {
		struct _rgn_lut_cb_param *attr = (struct _rgn_lut_cb_param *)arg;
		struct rgn_lut_cfg *lut_cfg = &attr->lut_cfg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;

		rc = vpss_set_rgn_lut_cfg(grp, chn, lut_cfg, ctx);
		break;
	}

	case VPSS_CB_GET_RGN_OW_ADDR: {
		struct _rgn_get_ow_addr_cb_param *attr = (struct _rgn_get_ow_addr_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		u32 layer = attr->layer;

		rc = vpss_get_rgn_ow_addr(grp, chn, layer, attr->handle, &attr->addr, ctx);
		break;
	}

	case VPSS_CB_CLR_RGN_OW_ADDR: {
		struct _rgn_clr_ow_addr_cb_param *attr = (struct _rgn_clr_ow_addr_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		u32 layer = attr->layer;

		rc = vpss_clr_rgn_ow_addr(grp, chn, layer, attr->ow_inst, ctx);
		break;
	}

	case VPSS_CB_GET_RGN_OW_INST: {
		struct _rgn_clr_ow_addr_cb_param *attr = (struct _rgn_clr_ow_addr_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		u32 layer = attr->layer;

		rc = vpss_get_rgn_ow_inst(grp, chn, layer, attr->handle, ctx, &attr->ow_inst);
		break;
	}

	case VPSS_CB_IS_RGN_ADDR_IN_USE: {
		struct _rgn_is_addr_in_use_cb_param *attr = (struct _rgn_is_addr_in_use_cb_param *)arg;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;
		u32 layer = attr->layer;

		rc = vpss_is_rgn_addr_in_use(grp, chn, layer, attr->handle,
			attr->addr, &attr->in_use, ctx);
		break;
	}

	case VPSS_CB_GET_CHN_SIZE: {
		struct _rgn_chn_size_cb_param *attr = (struct _rgn_chn_size_cb_param *)arg;
		vpss_chn_attr_s chn_attr;
		vpss_grp grp = attr->chn.dev_id;
		vpss_chn chn = attr->chn.chn_id;

		rc = vpss_get_chn_attr(grp, chn, &chn_attr, ctx);
		attr->rect.width = chn_attr.width;
		attr->rect.height = chn_attr.height;
		break;
	}

	case VPSS_CB_ONLINE_ERR_HANDLE: {
		struct vpss_online_err_handle_info *err_info = (struct vpss_online_err_handle_info *)arg;

		rc = _vpss_online_err_cb(err_info->snr_num, drv_dev);
		break;
	}

	case VPSS_CB_OVERFLOW_CHECK: {
		/* TODO: full overflow check with vcodec notification */
		rc = 0;
		break;
	}

	case VPSS_CB_GET_SBM_INFO: {
		struct vpss_sbm_cfg *info = (struct vpss_sbm_cfg *)arg;
		vpss_grp grp_id = info->grp_id;
		vpss_chn chn_id = info->chn_id;
		struct vpss_grp_ctx *grp_ctx;
		struct vpss_chn_ctx *chn_ctx;
		struct sbm_cfg *pst_sbm_cfg = &info->st_sbm_cfg;
		int i;

		rc = check_vpss_grp_valid(grp_id);
		if (rc != 0)
			break;

		rc = check_vpss_grp_created(grp_id, ctx);
		if (rc != 0)
			break;

		grp_ctx = ctx->grp_ctx[grp_id];
		rc = check_vpss_chn_valid(grp_id, chn_id, grp_ctx->chn_max_num);
		if (rc != 0)
			break;

		chn_ctx = &grp_ctx->chn_ctxs[chn_id];

		pst_sbm_cfg->is_online = grp_ctx->online_from_isp;
		pst_sbm_cfg->slice_num = chn_ctx->buf_wrap.wrap_buffer_size;
		pst_sbm_cfg->line_num = chn_ctx->buf_wrap.buf_line;
		pst_sbm_cfg->slice_mode = chn_ctx->sbm_ctx.sb_mode;
		pst_sbm_cfg->width = chn_ctx->chn_attr.width;
		pst_sbm_cfg->height = chn_ctx->chn_attr.height;
		pst_sbm_cfg->pixel_format = chn_ctx->chn_attr.pixel_format;
		for (i = 0; i < 3; i++) {
			pst_sbm_cfg->phy_addr[i] = chn_ctx->sbm_ctx.phy_addr[i];
			pst_sbm_cfg->stride[i] = chn_ctx->sbm_ctx.stride[i];
		}
		rc = 0;
		break;
	}

	case VPSS_CB_RESET_SBM: {
		int i;

		for (i = 0; i < VPSS_CORE_NUM; i++) {
			struct vpss_core *core = &drv_dev->core[i];
			int y_before = 0;
			int uv_before = 0;
			int y_after = 0;
			int uv_after = 0;

			if (!core->support_sbm)
				continue;

			vpss_core_get_sbm_pos(core, &y_before, &uv_before);
			vpss_core_clear_sbm(core);
			vpss_core_get_sbm_pos(core, &y_after, &uv_after);
			TRACE_VPSS(DBG_INFO,
				   "reset sbm core(%d) before y=%d uv=%d after y=%d uv=%d.\n",
				   i, y_before, uv_before, y_after, uv_after);
		}
		rc = 0;
		break;
	}

	case VPSS_CB_GET_MLV_INFO: {
		struct vpss_grp_mlv_info *mlv_info = (struct vpss_grp_mlv_info *)arg;
		/* TODO: fill mlv info from grp_ctx */
		osal_memset(&mlv_info->m_lv_i, 0, sizeof(mlv_info->m_lv_i));
		rc = 0;
		break;
	}

	case VPSS_CB_STITCH: {
		/* TODO: stitch schedule */
		TRACE_VPSS(DBG_DEBUG, "VPSS_CB_STITCH not yet implemented.\n");
		rc = -1;
		break;
	}

	case VPSS_CB_GDC_GET_CHN_ATTR: {
		struct ldc_op_done_cfg *ldc_cfg = (struct ldc_op_done_cfg *)arg;
		struct vpss_ldc_internal_chn_attr *attr = (struct vpss_ldc_internal_chn_attr *)ldc_cfg->param;
		vpss_chn_attr_s chn_attr;

		rc = vpss_get_chn_attr(attr->vpss_chn_attr.vpss_grp, attr->vpss_chn_attr.vpss_chn,
					&chn_attr, ctx);
		attr->vpss_chn_attr.size.width = chn_attr.width;
		attr->vpss_chn_attr.size.height = chn_attr.height;
		break;
	}

	case VPSS_CB_GDC_SET_CHN_CFG: {
		struct ldc_op_done_cfg *ldc_cfg = (struct ldc_op_done_cfg *)arg;
		struct vpss_ldc_internal_chn_ldc_cfg *cfg = (struct vpss_ldc_internal_chn_ldc_cfg *)ldc_cfg->param;

		rc = vpss_set_chn_ldc_attr(cfg->vpss_cfg.vpss_grp, cfg->vpss_cfg.vpss_chn,
				&cfg->vpss_cfg.ldc_attr, cfg->vpss_cfg.mesh_handle, ctx);
		break;
	}

	case VPSS_CB_PIPELINE_STOP: {
		struct vpss_pipeline_stop_info *info = arg;

		rc = vpss_stop_grp(info->vpss_grp, ctx);
		break;
	}

	case VPSS_CB_SBM_FRM_DONE: {
		int *venc_chn = (int *)arg;

		rc = _vpss_set_vc_sbm_done(*venc_chn, drv_dev);
		break;
	}

	case VPSS_CB_DRAW_RECT: {
		struct vpss_cb_draw_rect_cfg *cfg = (struct vpss_cb_draw_rect_cfg *)arg;

		rc = vpss_set_chn_draw_rect(cfg->vpss_grp, cfg->vpss_chn, &cfg->draw_rect, ctx);
		break;
	}

	case VPSS_CB_GDC_OP_DONE: {
		struct ldc_op_done_cfg *cfg = (struct ldc_op_done_cfg *)arg;
		struct _vpss_gdc_cb_param *gdc_param = (struct _vpss_gdc_cb_param *)cfg->param;
		vpss_grp grp_id = gdc_param->chn.dev_id;
		vpss_chn chn_id = gdc_param->chn.chn_id;

		if (!ctx->grp_ctx[grp_id]) {
			TRACE_VPSS(DBG_NOTICE, "Grp(%d) isn't created yet.\n", grp_id);
			osal_vfree(cfg->param);
			rc = 0;
			break;
		}

		osal_atomic_set(&ctx->grp_ctx[grp_id]->chn_ctxs[chn_id].mesh.gdc_flag, 0);
		if (cfg->blk != VB_INVALID_HANDLE) {
			vb_done_handler(gdc_param->chn, CHN_TYPE_OUT,
				&ctx->grp_ctx[grp_id]->vb_jobs.outs[chn_id], cfg->blk);
		}
		osal_vfree(cfg->param);
		rc = 0;
		break;
	}

	default:
		TRACE_VPSS(DBG_DEBUG, "vpss_cb cmd(%d) unhandled.\n", cmd);
		break;
	}

	return rc;
}

static int _vpss_register_cb(struct vpss_drv_dev *dev)
{
	struct base_m_cb_info reg_cb;

	reg_cb.module_id	= E_MODULE_VPSS;
	reg_cb.dev		= (void *)dev;
	reg_cb.cb		= _vpss_core_cb;

	return base_reg_module_cb(&reg_cb);
}

static int _vpss_rm_cb(void)
{
	return base_rm_module_cb(E_MODULE_VPSS);
}

/* ---- ctx lifecycle ---- */

static void _vpss_ctx_init(struct vpss_ctx *ctx)
{
	int i;

	osal_mutex_init(&ctx->lock);
	osal_mutex_lock(&ctx->lock);
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i)
		ctx->grp_used[i] = false;

	/* default: single mode, offline input */
	ctx->vpss_mode.mode = VPSS_MODE_SINGLE;
	ctx->vpss_mode.input[0] = VPSS_INPUT_MEM;
	osal_mutex_unlock(&ctx->lock);
}

static void _vpss_ctx_deinit(struct vpss_ctx *ctx)
{
	osal_mutex_destroy(&ctx->lock);
}

/* ---- timer callback (frame-rate stats, timeout reset) ---- */

static void _update_vpss_chn_real_frame_rate(struct vpss_ctx *ctx, unsigned int duration_us)
{
	int i, j;
	struct vpss_chn_ctx *chn_ctx;

	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];

				if (chn_ctx->is_enabled) {
					chn_ctx->chn_work_status.real_frame_rate
						= ((chn_ctx->chn_work_status.frame_num * 1000000)
						+ (duration_us / 2)) / duration_us;
					chn_ctx->chn_work_status.frame_num = 0;
				}
			}
		}
	}
}

static void _update_vpss_duty_ratio(struct vpss_drv_dev *dev, unsigned int duration_us)
{
	u8 i;

	for (i = 0; i < VPSS_DEVICE_NUM; ++i) {
		dev->device[i].duty_ratio = 100 * dev->device[i].hw_duration_total / duration_us;
		dev->device[i].hw_duration_total = 0;
	}
}

static void _vpss_timer_callback(unsigned long data)
{
	unsigned int diff_us;
	osal_timeval now;
	static osal_timeval prev_time = {0, 0};
	struct vpss_drv_dev *dev = (struct vpss_drv_dev *)
		osal_timer_get_private_data((void *)data);

	osal_gettimeofday(&now);
	diff_us = get_diff_in_us(prev_time, now);
	_update_vpss_chn_real_frame_rate(&dev->ctx, diff_us);
	_update_vpss_duty_ratio(dev, diff_us);

	/* re-arm timer for next tick */
	prev_time = now;
	osal_timer_mod(&dev->timer, 1000);
}

/* ---- driver init/deinit ---- */

int vpss_drv_init(struct vpss_drv_dev *dev, osal_platform_device *pdev)
{
	int i;
	int ret;

	/* global lock */
	osal_spin_lock_init(&dev->lock);

	dev->is_open = false;

	/* initialize each vpss core */
	for (i = 0; i < VPSS_CORE_NUM; i++) {
		dev->core[i].id = i;
		ret = vpss_core_init(&dev->core[i], pdev, &vpss_core_hw_ops);
		if (ret) {
			TRACE_VPSS(DBG_ERR, "vpss core(%d) init failed, ret=%d.\n", i, ret);
			goto err_core_init;
		}
	}

	/* initialize each device (with cv190x device_ops) */
	for (i = 0; i < VPSS_DEVICE_NUM; ++i) {
		ret = vpss_device_init(&dev->device[i], i, &vpss_device_ops);
		if (ret) {
			TRACE_VPSS(DBG_ERR, "vpss device(%d) init failed, ret=%d.\n", i, ret);
			goto err_device_init;
		}
	}

	/* ctx init */
	_vpss_ctx_init(&dev->ctx);

	/* apply mode: assign cores to devices */
	vpss_device_mode_apply(dev);

	/* wire frame_done_notify: each core's ISR callback points to its owning device */
	for (i = 0; i < VPSS_CORE_NUM; i++) {
		dev->core[i].frame_done_notify = _vpss_frame_done_notify;
		/* core->data already set by vpss_device_mode_apply to point at owning device */
	}

	/* create task handler kthread */
	ret = vpss_create_task(&dev->ctx);
	if (ret) {
		TRACE_VPSS(DBG_ERR, "vpss_create_task failed, ret=%d.\n", ret);
		goto err_ctx;
	}

	/* register module callback (for ISP online trigger, region, etc.) */
	if (_vpss_register_cb(dev)) {
		TRACE_VPSS(DBG_ERR, "Failed to register vpss cb.\n");
		goto err_task;
	}

	/* initialize timer */
	dev->timer.handler = _vpss_timer_callback;
	dev->timer.data = (unsigned long)dev;
	dev->timer.interval = 1000;
	ret = osal_timer_init(&dev->timer);
	if (ret) {
		TRACE_VPSS(DBG_ERR, "osal_timer_init failed, ret=%d.\n", ret);
		goto err_task;
	}

	/* procfs */
	vpss_proc_create(dev);

	TRACE_VPSS(DBG_WARN, "vpss driver init done (%d cores).\n", VPSS_CORE_NUM);
	return 0;

err_task:
	vpss_destroy_task(&dev->ctx);
err_ctx:
	_vpss_ctx_deinit(&dev->ctx);
err_device_init:
	for (--i; i >= 0; --i)
		vpss_device_deinit(&dev->device[i]);
	i = VPSS_CORE_NUM;
err_core_init:
	for (--i; i >= 0; --i)
		vpss_core_deinit(&dev->core[i]);
	osal_spin_lock_destroy(&dev->lock);
	return ret;
}

int vpss_drv_deinit(struct vpss_drv_dev *dev)
{
	int i;

	vpss_proc_remove(dev);
	osal_timer_destroy_sync(&dev->timer);
	_vpss_rm_cb();
	vpss_destroy_task(&dev->ctx);
	_vpss_ctx_deinit(&dev->ctx);

	for (i = 0; i < VPSS_DEVICE_NUM; i++)
		vpss_device_deinit(&dev->device[i]);
	for (i = 0; i < VPSS_CORE_NUM; i++)
		vpss_core_deinit(&dev->core[i]);

	osal_spin_lock_destroy(&dev->lock);

	TRACE_VPSS(DBG_WARN, "vpss driver deinit done.\n");
	return 0;
}

int vpss_drv_open(struct vpss_drv_dev *dev)
{
	int ret;

	//default single mode
	dev->ctx.vpss_mode.mode = VPSS_MODE_SINGLE;
	dev->ctx.vpss_mode.input[0] = VPSS_INPUT_MEM;
	vpss_device_mode_apply(dev);

	ret = osal_timer_start(&dev->timer);
	if (ret)
		TRACE_VPSS(DBG_WARN, "osal_timer_start failed, ret=%d.\n", ret);

	dev->is_open = true;
	return 0;
}

int vpss_drv_release(struct vpss_drv_dev *dev)
{
	osal_timer_stop(&dev->timer);
	vpss_release_all_grp(&dev->ctx);
	dev->is_open = false;
	return 0;
}

int vpss_drv_suspend(struct vpss_drv_dev *dev)
{
	int i, count;
	struct vpss_ctx *ctx = &dev->ctx;
	struct vpss_device *device;

	if (!dev)
		return OSAL_EINVAL;

	TRACE_VPSS(DBG_WARN, "vpss suspend +++\n");

	/* 1. stop the stats timer */
	if (dev->is_open)
		osal_timer_stop(&dev->timer);

	/* 2. handler thread skips scheduling from now on */
	ctx->hdl_ctx.is_suspend = 1;

	/* 3. wait for hardware to finish the running job.
	 * Frame completion (incl. the last tile of a tile job) runs through
	 * job_finish_complete, which clears device->job and sets the device
	 * back to VPSS_DEVICE_IDLE. */
	for (i = 0; i < VPSS_DEVICE_NUM; i++) {
		device = &dev->device[i];
		device->is_suspend = true;
		count = VPSS_SUSPEND_TIMEOUT_MS;

		while (count-- > 0) {
			if (osal_atomic_read(&device->state) == VPSS_DEVICE_IDLE)
				break;
			osal_msleep(1);
		}

		if (osal_atomic_read(&device->state) != VPSS_DEVICE_IDLE)
			TRACE_VPSS(DBG_WARN, "dev(%d) busy, force suspend.\n", device->id);
	}

	/* 4. quiesce each core */
	for (i = 0; i < VPSS_CORE_NUM; i++)
		vpss_core_suspend(&dev->core[i]);

	TRACE_VPSS(DBG_WARN, "vpss suspend ---\n");
	return 0;
}

int vpss_drv_resume(struct vpss_drv_dev *dev)
{
	int i;
	struct vpss_ctx *ctx = &dev->ctx;
	struct vpss_grp_ctx *grp_ctx;

	if (!dev)
		return OSAL_EINVAL;

	TRACE_VPSS(DBG_WARN, "vpss resume +++\n");

	/* restore each core */
	for (i = 0; i < VPSS_CORE_NUM; i++)
		vpss_core_resume(&dev->core[i]);

	for (i = 0; i < VPSS_DEVICE_NUM; i++)
		dev->device[i].is_suspend = false;

	/* let the handler thread schedule again */
	ctx->hdl_ctx.is_suspend = 0;

	/* restart the stats timer */
	if (dev->is_open)
		osal_timer_start(&dev->timer);

	for (i = 0; i < VPSS_MAX_GRP_NUM; i++) {
		grp_ctx = dev->ctx.grp_ctx[i];
		if (!grp_ctx || !grp_ctx->is_started)
			continue;
		osal_spin_lock(&grp_ctx->jobq_lock);
		if (FIFO_EMPTY(&grp_ctx->done_jobq)) {
			osal_spin_unlock(&grp_ctx->jobq_lock);
			continue;
		}
		osal_spin_unlock(&grp_ctx->jobq_lock);
		TRACE_VPSS(DBG_INFO, "vpss grp(%d) workqueue schedule.\n", i);
		osal_workqueue_schedule_highpri(&grp_ctx->work);
	}

	TRACE_VPSS(DBG_WARN, "vpss resume ---\n");
	return 0;
}
