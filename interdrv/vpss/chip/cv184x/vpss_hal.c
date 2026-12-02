#include "vpss_debug.h"
#include "vpss_core.h"
#include "vpss_hal.h"
#include "ion.h"
#include "base_common.h"
#include "base_cb.h"
#include "vi_cb.h"
#include "venc_cb.h"
#include "bind.h"

#define HAL_WAIT_TIMEOUT_MS  1000

static int job_check_hw_ready(struct vpss_device *device)
{
	int i, state;

	for (i = 0; i < device->core_num; i++) {
		state = osal_atomic_read(&device->core_list[i]->state);
		if (state != VPSS_IDLE) {
			TRACE_VPSS(DBG_DEBUG, "vpss%d state(%d).\n", device->core_list[i]->vpss_type, state);
			return -1;
		}
	}

	return 0;
}

static int vpss_cb_vc_get_sbm_pos(int y_pos, int uv_pos)
{
	struct venc_vpss_sbm_pos info;
	struct base_exe_m_cb exe_cb;

	info.y_pos = y_pos;
	info.uv_pos = uv_pos;
	exe_cb.callee = E_MODULE_VCODEC;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VENC_CB_GET_VPSS_SBM_POS;
	exe_cb.data = &info;

	return base_exe_module_cb(&exe_cb);

}

static int job_try_schedule(struct vpss_job *job, struct vpss_device *device)
{
	int ret;
	u8 i, last_index = 0;
	struct vpss_hw_cfg *cfg = &job->cfg;
	unsigned long flags;
	struct vpss_core *core;

	osal_spin_lock_irqsave(&device->dev_lock, &flags);

	ret = job_check_hw_ready(device);
	if (ret) {
		TRACE_VPSS(DBG_DEBUG, "dev(%d) not ready.\n", device->id);
		osal_spin_unlock_irqrestore(&device->dev_lock, &flags);
		return -1;
	}

	for (i = 0; i < device->core_num; i++) {
		if (job->cfg.chn_enable[i])
			last_index = i;
	}

	device->job = (void *)job;

	for (i = 0; i < device->core_num; i++) {
		core = device->core_list[i];

		core->chn_idx = i;
		core->vc_sbm_done = 0;
		core->is_sbm = cfg->chn_cfg[i].sb_cfg.sb_mode ? 1 : 0;
		if (core->reset_sbm) {
			vpss_ip_reset(core->vpss_type, core->reset_sbm, false);
			core->reset_sbm = 0;
		}

		if (core->is_sbm) {
			int y_pos = 0, uv_pos = 0;

			vpss_get_sbm_pos(0, &y_pos, &uv_pos);
			vpss_cb_vc_get_sbm_pos(y_pos, uv_pos);
		}

		img_update(core->vpss_type, i == 0, &cfg->grp_cfg);

		if (job->cfg.chn_enable[i]) {
			sc_update(core->vpss_type, &cfg->chn_cfg[i]);
			osal_atomic_set(&core->state, VPSS_RUNNING);
			core->start_cnt++;
		} else {
			osal_atomic_set(&core->state, VPSS_END);
		}

		top_update(core->vpss_type, i < last_index, job->cfg.chn_enable[i]);
	}

	device->start_cnt++;
	osal_atomic_set(&device->state, VPSS_RUNNING);
	osal_atomic_set(&job->job_state, JOB_WORKING);
	osal_gettimeofday(&device->ts_start);
	osal_spin_unlock_irqrestore(&device->dev_lock, &flags);

	TRACE_VPSS(DBG_INFO, "Grp(%d) job working, chn enable(%d %d %d %d), dev(%d).\n",
		job->grp_id, cfg->chn_enable[0], cfg->chn_enable[1],
		cfg->chn_enable[2], cfg->chn_enable[3], device->id);

	img_start(device->core_list[0]->vpss_type, device->core_num);

	return 0;
}

static int notify_isp_retrigger(void)
{
	struct base_exe_m_cb exe_cb;

	exe_cb.callee = E_MODULE_VI;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VI_CB_QBUF_TRIGGER;
	exe_cb.data = NULL;

	return base_exe_module_cb(&exe_cb);

}

static int notify_vc_switch_chn(u8 grp_id, u8 chn_id, u64 frm_num, bool wait_vc_done)
{
	int i;
	struct venc_switch_chn info;
	struct base_exe_m_cb exe_cb;
	mmf_bind_dest_s bind_dest;
	mmf_chn_s chn = {.mod_id = ID_VPSS, .dev_id = grp_id, .chn_id = chn_id};

	info.venc_chn = -1;
	if (bind_get_dst(&chn, &bind_dest) == 0) {
		for (i = 0; i < bind_dest.num; ++i) {
			if (bind_dest.mmf_chn[i].mod_id == ID_VENC)
				info.venc_chn = bind_dest.mmf_chn[i].chn_id;
		}
	}

	if (info.venc_chn == -1)
		return -1;

	info.snr_num = grp_id;
	info.frm_num = frm_num;
	info.reset = wait_vc_done;
	exe_cb.callee = E_MODULE_VCODEC;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VENC_CB_SWITCH_CHN;
	exe_cb.data = &info;

	return base_exe_module_cb(&exe_cb);

}

static int check_sb_mode(struct vpss_job *job, bool wait_vc_done)
{
	int i;
	int ret = 0;

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!job->cfg.chn_enable[i])
			continue;
		if (job->cfg.chn_cfg[i].sb_cfg.sb_mode &&
			notify_vc_switch_chn(job->grp_id, i, 0, wait_vc_done)) {
			TRACE_VPSS(DBG_WARN, "offline grp(%d) chn(%d), vc sbm not ready.\n",
				job->grp_id, i);
			ret = -1;
		}
	}

	return ret;
}

int vpss_hal_init(struct vpss_hal_ctx *hal_ctx)
{
	osal_spin_lock_init(&hal_ctx->task_lock);
	OSAL_INIT_LIST_HEAD(&hal_ctx->job_wait_queue);
	OSAL_INIT_LIST_HEAD(&hal_ctx->job_online_queue);
	hal_ctx->cmdq_buf.cmdq_phy_addr = 0;
	hal_ctx->cmdq_buf.cmdq_vir_addr = NULL;
	hal_ctx->cmdq_buf.cmdq_buf_size = 0;
	hal_ctx->online_dev = NULL;
	hal_ctx->is_suspend = 0;

	return 0;
}

void vpss_hal_deinit(struct vpss_hal_ctx *hal_ctx)
{
	struct vpss_job *job;
	unsigned long flags;

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	while (!osal_list_empty(&hal_ctx->job_wait_queue)) {
		job = osal_list_first_entry(&hal_ctx->job_wait_queue,
				struct vpss_job, list);
		osal_list_del_init(&job->list);
	}
	while (!osal_list_empty(&hal_ctx->job_online_queue)) {
		job = osal_list_first_entry(&hal_ctx->job_online_queue,
				struct vpss_job, list);
		osal_list_del_init(&job->list);
	}
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);
	osal_spin_lock_destroy(&hal_ctx->task_lock);

	if (hal_ctx->cmdq_buf.cmdq_phy_addr) {
		base_ion_free(hal_ctx->cmdq_buf.cmdq_phy_addr);
		hal_ctx->cmdq_buf.cmdq_phy_addr = 0;
		hal_ctx->cmdq_buf.cmdq_vir_addr = NULL;
		hal_ctx->cmdq_buf.cmdq_buf_size = 0;
	}
}

int vpss_hal_push_job(struct vpss_job *job, struct vpss_hal_ctx *hal_ctx)
{
	unsigned long flags;
	struct vpss_cores *cores = osal_container_of(hal_ctx, struct vpss_cores, hal_ctx);

	if (check_sb_mode(job, cores->sbm_wait_vc_done))
		return -1;

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	osal_list_add_tail(&job->list, &hal_ctx->job_wait_queue);
	osal_atomic_set(&job->job_state, JOB_WAIT);
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

	return 0;
}

int vpss_hal_push_online_job(struct vpss_job *job, struct vpss_hal_ctx *hal_ctx)
{
	unsigned long flags;

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	osal_list_add_tail(&job->list, &hal_ctx->job_online_queue);
	osal_atomic_set(&job->job_state, JOB_WAIT);
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

	return 0;
}

int vpss_hal_remove_job(struct vpss_job *job, struct vpss_hal_ctx *hal_ctx)
{
	int i, count = 40;
	unsigned long flags, flags_job, flags_dev;
	struct vpss_job *job_item;
	enum job_state job_state;
	struct vpss_cores *cores = osal_container_of(hal_ctx, struct vpss_cores, hal_ctx);
	struct vpss_device *device = &cores->device[job->dev_id];

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	osal_spin_lock_irqsave(&job->lock, &flags_job);

	job_state = osal_atomic_read(&job->job_state);

	if ((job_state == JOB_WORKING) || (job_state == JOB_HALF)) {
		osal_spin_unlock_irqrestore(&job->lock, &flags_job);
		osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

		//wait hw done
		while (--count > 0) {
			if ((osal_atomic_read(&job->job_state) == JOB_END) ||
				(osal_atomic_read(&job->job_state) == JOB_WAIT))
				break;
			TRACE_VPSS(DBG_NOTICE, "wait count(%d)\n", count);
			osal_msleep(1);
		}
		osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
		osal_spin_lock_irqsave(&job->lock, &flags_job);

		//hw hang
		if (count == 0) {
			TRACE_VPSS(DBG_ERR, "Grp(%d) device(%d) Wait timeout, HW hang.\n", job->grp_id, job->dev_id);

			osal_spin_lock_irqsave(&device->dev_lock, &flags_dev);
			for (i = 0; i < device->core_num; i++) {
				vpss_stauts(device->core_list[i]->vpss_type);
				vpss_ip_reset(device->core_list[i]->vpss_type, device->core_list[i]->is_sbm, true);
				osal_atomic_set(&device->core_list[i]->state, VPSS_IDLE);
			}
			device->job = NULL;
			osal_atomic_set(&device->state, VPSS_IDLE);
			osal_spin_unlock_irqrestore(&device->dev_lock, &flags_dev);
		}
	}

	if (osal_atomic_read(&job->job_state) == JOB_WAIT) {
		osal_list_for_each_entry(job_item, &hal_ctx->job_wait_queue, list) {
			if (job_item == job) {
				osal_atomic_set(&job->job_state, JOB_INVALID);
				osal_list_del_init(&job->list);
				goto unlock;
			}
		}
		osal_list_for_each_entry(job_item, &hal_ctx->job_online_queue, list) {
			if (job_item == job) {
				osal_atomic_set(&job->job_state, JOB_INVALID);
				osal_list_del_init(&job->list);
				goto unlock;
			}
		}
	}

unlock:
	osal_spin_unlock_irqrestore(&job->lock, &flags_job);
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

	return 0;
}

int vpss_hal_try_schedule(struct vpss_hal_ctx *hal_ctx)
{
	struct vpss_job *job = NULL;
	unsigned long flags, flags_job;
	int ret = -1;
	struct vpss_cores *cores = osal_container_of(hal_ctx, struct vpss_cores, hal_ctx);

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	while (!osal_list_empty(&hal_ctx->job_wait_queue)) {
		job = osal_list_first_entry(&hal_ctx->job_wait_queue,
			struct vpss_job, list);

		if (job->dev_id >= VPSS_DEVICE_NUM) {
			TRACE_VPSS(DBG_ERR, "Grp(%d), dev_id error.\n", job->grp_id);
			break;
		}
		if (cores->device[job->dev_id].is_online) {
			TRACE_VPSS(DBG_ERR, "device(%d) online, Please use the correct device number.\n", job->dev_id);
			break;
		}

		osal_spin_lock_irqsave(&job->lock, &flags_job);
		if (job_try_schedule(job, &cores->device[job->dev_id])) {
			osal_spin_unlock_irqrestore(&job->lock, &flags_job);
			break;
		}
		osal_list_del_init(&job->list);
		osal_spin_unlock_irqrestore(&job->lock, &flags_job);
		ret = 0;
	}
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

	return ret;
}

int vpss_hal_stitch_schedule(struct vpss_stitch_cfg *cfg, struct vpss_hal_ctx *hal_ctx)
{
	return 0;
}

int vpss_hal_online_run(struct vpss_online_cb *param, struct vpss_hal_ctx *hal_ctx)
{
	int i, ret;
	unsigned long flags, flags_job;
	struct vpss_job *work_job = NULL;
	struct vpss_job *job_item;
	struct vpss_device *device;
	struct vpss_cores *cores = osal_container_of(hal_ctx, struct vpss_cores, hal_ctx);

	if (param->snr_num >= VPSS_ONLINE_NUM) {
		TRACE_VPSS(DBG_WARN, "param->snr_num(%d) err.\n", param->snr_num);
		return -1;
	}

	TRACE_VPSS(DBG_INFO, "online trigger vpss, snr_num(%d).\n", param->snr_num);

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	if (hal_ctx->is_suspend) {
		goto err0;
	}
	if (!hal_ctx->online_dev) {
		TRACE_VPSS(DBG_ERR, "No online vpss device.\n");
		goto err0;
	}
	device = hal_ctx->online_dev;
	if (osal_atomic_read(&device->state) != VPSS_IDLE) {
		device->isp_triggered = true;
		goto err0;
	}

	osal_list_for_each_entry(job_item, &hal_ctx->job_online_queue, list) {
		if (job_item->grp_id == param->snr_num) {
			work_job = job_item;
			break;
		}
	}

	if (!work_job) {
		TRACE_VPSS(DBG_WARN, "online grp(%d), Empty job.\n", param->snr_num);
		goto err0;
	}

	osal_spin_lock_irqsave(&work_job->lock, &flags_job);
	if (work_job->dev_id >= VPSS_DEVICE_NUM) {
		TRACE_VPSS(DBG_ERR, "Grp(%d), dev_id error.\n", work_job->grp_id);
		goto err1;
	}

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!work_job->cfg.chn_enable[i])
			continue;
		if (work_job->cfg.chn_cfg[i].addr[0] == 0) {
			TRACE_VPSS(DBG_WARN, "online grp(%d) chn(%d), Not buffer.\n", param->snr_num, i);
			goto err1;
		}
		//sbm
		if (work_job->cfg.chn_cfg[i].sb_cfg.sb_mode &&
			notify_vc_switch_chn(param->snr_num, i, param->frm_num, cores->sbm_wait_vc_done)) {
			TRACE_VPSS(DBG_WARN, "online grp(%d) chn(%d), vc sbm not ready.\n",
				param->snr_num, i);
			goto err1;
		}
	}
	osal_memcpy(&work_job->online_param, param, sizeof(struct vpss_online_cb));

	ret = job_try_schedule(work_job, device);
	if (ret) {
		device->isp_triggered = true;
		goto err1;
	}

	osal_list_del_init(&work_job->list);
	osal_spin_unlock_irqrestore(&work_job->lock, &flags_job);
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

	return 0;

err1:
	osal_spin_unlock_irqrestore(&work_job->lock, &flags_job);
err0:
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);
	return -1;
}

void vpss_hal_job_finish(struct vpss_device *device)
{
	u8 i;
	unsigned long flags;
	struct vpss_job *job = (struct vpss_job *)device->job;
	struct vpss_cores *cores = osal_container_of(device, struct vpss_cores, device[device->id]);

	if (!job) {
		TRACE_VPSS(DBG_INFO, "dev(%d), job canceled.\n", device->id);
		return;
	}

	osal_spin_lock_irqsave(&device->dev_lock, &flags);

	for (i = 0; i < device->core_num; i++) {
		if (osal_atomic_read(&device->core_list[i]->state) != VPSS_END) {
			osal_spin_unlock_irqrestore(&device->dev_lock, &flags);
			return;
		}

		if (cores->sbm_wait_vc_done && job->cfg.chn_enable[i]
			&& device->core_list[i]->is_sbm &&
			!device->core_list[i]->vc_sbm_done) {
			osal_spin_unlock_irqrestore(&device->dev_lock, &flags);
			return;
		}
	}

	//job finish
	osal_gettimeofday(&device->ts_end);
	device->hw_duration = get_diff_in_us(device->ts_start, device->ts_end);
	device->hw_duration_total += device->hw_duration;
	device->int_cnt++;
	device->job = NULL;
	osal_atomic_set(&device->state, VPSS_IDLE);

	job->info.hw_duration = device->hw_duration;
	for (i = 0; i < device->core_num; ++i) {
		job->info.checksum[i] = device->core_list[i]->checksum;
		osal_atomic_set(&device->core_list[i]->state, VPSS_IDLE);
	}

	TRACE_VPSS(DBG_INFO, "***vpss grp(%d) Hw Duration (%d)***.\n", job->grp_id, device->hw_duration);
	osal_atomic_set(&job->job_state, JOB_END);
	job->job_cb(job);

	osal_spin_unlock_irqrestore(&device->dev_lock, &flags);

	if (device->is_online) {
		if (device->isp_triggered) {
			device->isp_triggered = false;
			notify_isp_retrigger();
		}
	} else {
		vpss_hal_try_schedule(&cores->hal_ctx);
	}
}

int vpss_hal_reset(struct vpss_job *job, struct vpss_hal_ctx *hal_ctx)
{
	int i;
	struct vpss_cores *cores = osal_container_of(hal_ctx, struct vpss_cores, hal_ctx);
	struct vpss_device *device;
	unsigned long flags;

	device = &cores->device[job->dev_id];
	TRACE_VPSS(DBG_NOTICE, "device-%d reset...\n", device->id);

	for (i = 0; i < device->core_num; i++) {
		TRACE_VPSS(DBG_NOTICE, "vpss-%d reset...\n", device->core_list[i]->vpss_type);
		vpss_stauts(device->core_list[i]->vpss_type);
		vpss_ip_reset(device->core_list[i]->vpss_type, device->core_list[i]->is_sbm, true);
		osal_atomic_set(&device->core_list[i]->state, VPSS_IDLE);
	}

	osal_atomic_set(&device->state, VPSS_IDLE);
	device->job = NULL;

	osal_spin_lock_irqsave(&hal_ctx->task_lock, &flags);
	if (device->is_online)
		osal_list_add(&job->list, &hal_ctx->job_online_queue);
	else
		osal_list_add(&job->list, &hal_ctx->job_wait_queue);
	osal_atomic_set(&job->job_state, JOB_WAIT);
	osal_spin_unlock_irqrestore(&hal_ctx->task_lock, &flags);

	return 0;
}

