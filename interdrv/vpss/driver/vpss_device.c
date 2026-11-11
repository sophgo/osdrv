#include "vpss_driver.h"
#include "vpss_device.h"
#include "vpss_debug.h"
#include "base_common.h"
#include "base_cb.h"
#include "vi_cb.h"
#include "venc_cb.h"
#include "comm_math.h"



/* ---- inter-module notification helpers ---- */

int vpss_device_notify_isp_retrigger(void)
{
	struct base_exe_m_cb exe_cb;

	exe_cb.callee = E_MODULE_VI;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VI_CB_QBUF_TRIGGER;
	exe_cb.data = NULL;

	return base_exe_module_cb(&exe_cb);
}

/* ---- internal prepare helpers ---- */

/* check whether any enabled channel of the job has draw-rect (border) work.
 * SBM channels draw their rects in-line via the HW border_vpp engine (SBM
 * output is consumed by the vcodec, so the post-frame cmdq paint can't reach
 * it); only non-SBM channels need the deferred cmdq draw-rect pass. */
static bool job_has_draw_rect(struct vpss_job *job)
{
	int i, j;

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!job->cfg.chn_enable[i])
			continue;
		if (job->cfg.chn_cfg[i].sb_cfg.sb_mode)
			return false;
		for (j = 0; j < VPSS_RECT_NUM; j++) {
			if (job->cfg.chn_cfg[i].border_vpp_cfg[j].enable)
				return true;
		}
	}
	return false;
}

/* pack all draw-rect cmdq tasks into vpss2's cmdq buffer.
 * The buffer is pre-allocated at driver load; cmdq_kick is deferred
 * to the point where the cmdq engine is triggered. */
static bool prepare_draw_rect(struct vpss_core *m_core, struct vpss_job *job)
{
	int i, j, k;
	bool cmdq_en = false;
	struct sc_border_vpp_param *rect_param;
	struct vpss_sc_cfg *chn_cfg;
	struct vpss_core_cfg cfg;
	struct vip_range *inside;
	struct vip_range *outside;
	struct vip_rect line[4];

	if (!m_core->cmdq_buf.cmdq_phy_addr) {
		TRACE_VPSS(DBG_ERR, "core(%d) cmdq buf not allocated.\n", m_core->id);
		return false;
	}

	for (k = 0; k < VPSS_MAX_CHN_NUM; k++) {
		if (!job->cfg.chn_enable[k])
			continue;
		/* SBM channels draw rects in-line (HW border_vpp); skip them here.
		 * The sb buffer is streamed to the vcodec, not kept as a linear
		 * frame the cmdq core could paint into, so this path must never
		 * touch an sbm channel's output. */
		if (job->cfg.chn_cfg[k].sb_cfg.sb_mode)
			continue;
		chn_cfg = &job->cfg.chn_cfg[k];

		osal_memset(&cfg, 0, sizeof(cfg));
		cfg.grp_cfg.online_from_isp = false;
		cfg.grp_cfg.upsample = false;
		cfg.grp_cfg.pixelformat = chn_cfg->pixelformat;
		cfg.grp_cfg.bytesperline[0] = chn_cfg->bytesperline[0];
		cfg.grp_cfg.bytesperline[1] = chn_cfg->bytesperline[1];
		cfg.grp_cfg.addr[0] = chn_cfg->addr[0];
		cfg.grp_cfg.addr[1] = chn_cfg->addr[1];
		cfg.grp_cfg.addr[2] = chn_cfg->addr[2];
		cfg.grp_cfg.src_size = chn_cfg->dst_size;

		cfg.chn_cfg.pixelformat = chn_cfg->pixelformat;
		cfg.chn_cfg.sc_coef = SC_SCALING_COEF_BICUBIC;
		cfg.chn_cfg.bytesperline[0] = chn_cfg->bytesperline[0];
		cfg.chn_cfg.bytesperline[1] = chn_cfg->bytesperline[1];
		cfg.chn_cfg.addr[0] = chn_cfg->addr[0];
		cfg.chn_cfg.addr[1] = chn_cfg->addr[1];
		cfg.chn_cfg.addr[2] = chn_cfg->addr[2];
		cfg.chn_cfg.crop.left = 0;
		cfg.chn_cfg.crop.top = 0;
		cfg.chn_cfg.dst_size = chn_cfg->dst_size;
		cfg.chn_cfg.cover_cfg[0].enable = 1;
		cfg.chn_cfg.cover_cfg[0].rect.left = 0;
		cfg.chn_cfg.cover_cfg[0].rect.top = 0;

		for (i = 0; i < VPSS_RECT_NUM; i++) {
			if (!chn_cfg->border_vpp_cfg[i].enable)
				continue;
			rect_param = &chn_cfg->border_vpp_cfg[i];
			inside = &rect_param->inside;
			outside = &rect_param->outside;

			//top
			line[0].left = outside->start_x;
			line[0].top = outside->start_y;
			line[0].width = (outside->end_x - outside->start_x) & ~1;
			line[0].height = (inside->start_y - outside->start_y) & ~1;

			//down
			line[1].left = outside->start_x;
			line[1].top = inside->end_y;
			line[1].width = (outside->end_x - outside->start_x) & ~1;
			line[1].height = (outside->end_y - inside->end_y) & ~1;

			//left
			line[2].left = outside->start_x;
			line[2].top = outside->start_y;
			line[2].width = (inside->start_x - outside->start_x) & ~1;
			line[2].height = (outside->end_y - outside->start_y) & ~1;

			//right
			line[3].left = inside->end_x;
			line[3].top = outside->start_y;
			line[3].width = (outside->end_x - inside->end_x) & ~1;
			line[3].height = (outside->end_y - outside->start_y) & ~1;


			cfg.chn_cfg.cover_cfg[0].color =
				(rect_param->bg_color[0] << 16) |
				(rect_param->bg_color[1] << 8) |
				rect_param->bg_color[2];

			for (j = 0; j < 4; j++) {
				cfg.grp_cfg.crop = line[j];
				cfg.chn_cfg.src_size.width = line[j].width;
				cfg.chn_cfg.src_size.height = line[j].height;
				cfg.chn_cfg.crop.width = line[j].width;
				cfg.chn_cfg.crop.height = line[j].height;
				cfg.chn_cfg.dst_rect = line[j];
				cfg.chn_cfg.cover_cfg[0].rect.width = line[j].width;
				cfg.chn_cfg.cover_cfg[0].rect.height = line[j].height;

				if (vpss_core_cmdq_add_task(m_core, &cfg)) {
					TRACE_VPSS(DBG_ERR, "core(%d) failed to add cmdq task.\n", m_core->id);
					return false;
				}
				cmdq_en = true;
			}
		}
	}

	return cmdq_en;
}

/* pack draw-rect cmdq tasks into vpss2 and kick the cmdq engine */
static void vpss_cmdq_run(struct vpss_device *device, struct vpss_job *job)
{
	int i;
	struct vpss_core *m_core = NULL;

	for (i = 0; i < device->core_num; i++)
		if (device->core_list[i]->ext_task)
			m_core = device->core_list[i];

	if (!m_core) {
		TRACE_VPSS(DBG_ERR, "cmdq core not find.\n");
		return;
	}

	if (!prepare_draw_rect(m_core, job)) {
		TRACE_VPSS(DBG_ERR, "grp(%d) draw rect cmdq pack failed.\n", job->grp_id);
		return;
	}

	osal_atomic_set(&device->state, VPSS_DEVICE_RUNNING);
	vpss_core_cmdq_kick(m_core);

	TRACE_VPSS(DBG_INFO, "grp(%d) cmdq draw rect kicked on core(%d).\n",
		   job->grp_id, m_core->id);
}

static void push_cmdq_job_to_device(struct vpss_drv_dev *drv_dev, struct vpss_job *job)
{
	unsigned long flags;
	int i;
	struct vpss_device *device;

	for (i = 0; i < VPSS_CORE_NUM; i++) {
		if (drv_dev->core[i].ext_task) {
			device = (struct vpss_device *)drv_dev->core[i].data;
			if (device->is_online || !drv_dev->core[i].support_rdma) {
				TRACE_VPSS(DBG_INFO, "EXT_TASK_VPSS_INDEX error.\n");
				return;
			}
			TRACE_VPSS(DBG_INFO, "grp(%d) cmdq job push to dev(%d).\n",
				 job->grp_id, device->id);
			job->cmdq_en = 1;
			osal_spin_lock_irqsave(&device->sched_lock, &flags);
			osal_list_add(&job->list, &device->job_wait_queue);
			osal_spin_unlock_irqrestore(&device->sched_lock, &flags);
			vpss_device_try_schedule(device);
			return;
		}
	}
}

/* ---- internal scheduling helpers ---- */

static int job_check_hw_ready(struct vpss_device *device)
{
	int i, state;

	for (i = 0; i < device->core_num; i++) {
		state = osal_atomic_read(&device->core_list[i]->state);
		if (state != VPSS_IDLE) {
			TRACE_VPSS(DBG_DEBUG, "dev(%d) core(%d) state(%d) not IDLE.\n",
				   device->id, i, state);
			return -1;
		}
	}
	return 0;
}

static void device_start(struct vpss_device *device)
{
    int i;

	osal_atomic_set(&device->state, VPSS_DEVICE_RUNNING);

    for (i = 0; i < device->core_num; i++)
        vpss_core_arm(device->core_list[i]);
    vpss_core_trigger(device->core_list[0]);
}

static int job_try_schedule(struct vpss_job *job, struct vpss_device *device)
{
	unsigned long flags;
	unsigned int chn_en_mask = 0;
	int i, last_index, ret;
	struct vpss_hw_cfg *cfg = &job->cfg;
	struct vpss_core *core;

	osal_spin_lock_irqsave(&device->lock, &flags);

	/* 1. check HW ready: all cores must be IDLE */
	ret = job_check_hw_ready(device);
	if (ret) {
		TRACE_VPSS(DBG_DEBUG, "dev(%d) not ready, skip schedule.\n", device->id);
		osal_spin_unlock_irqrestore(&device->lock, &flags);
		return -1;
	}

	/* cmdq-marked job (delegated draw rect): vpss2 packs and kicks cmdq */
	if (job->cmdq_en) {
		device->job = job;
		osal_atomic_set(&job->job_state, VPSS_JOB_WORKING);
		osal_gettimeofday(&device->ts_start);
		osal_spin_unlock_irqrestore(&device->lock, &flags);

		TRACE_VPSS(DBG_INFO, "grp(%d) cmdq job scheduled on dev(%d).\n",
			   job->grp_id, device->id);
		vpss_cmdq_run(device, job);
		return 0;
	}

	/* 2. bind job to device */
	device->job = job;
	device->is_tile = false;
	device->is_sbm = false;
	/* draw-rect tasks run after this frame completes (via vpss2 cmdq) */
	device->frame_done_cmdq = job_has_draw_rect(job);

	/* 3. per-core configuration */
	/* find the last enabled channel: only cores before it share their
	 * output stream forward. Sharing into a disabled downstream core
	 * breaks sc_end of the working core and hangs the job.
	 */
	last_index = 0;
	for (i = 0; i < device->core_num; i++) {
		if (cfg->chn_enable[i])
			last_index = i;
	}

	for (i = 0; i < device->core_num; i++) {
		core = device->core_list[i];

		/* SBM check + notify */
		if (core->support_sbm && cfg->chn_cfg[i].sb_cfg.sb_mode) {
			device->is_sbm = true;
			device->ops->sbm_check_pos(device, core);
		}

		vpss_core_set_cfg(core, &cfg->grp_cfg, &cfg->chn_cfg[i]);
		vpss_core_commit(core, cfg->chn_enable[i], (i < last_index));
		if (cfg->chn_enable[i])
			chn_en_mask |= BIT(i);
	}

	/* 4. tile check & split (chip-specific via ops) */
	if (device->ops->check_tile(device, job)) {
		device->is_tile = true;
		if (device->is_online) {
			device->ops->tile_online_split(device, job);
			if (device->ops->tile_online_update(device, job))
				TRACE_VPSS(DBG_INFO, "grp(%d) online tile param error.\n", job->grp_id);
		} else {
			device->ops->tile_offline_split(device, job);
			if (device->ops->tile_offline_update(device, job))
				TRACE_VPSS(DBG_INFO, "grp(%d) offline tile param error.\n", job->grp_id);
		}
	}

	/* 6. mark device & job running, record start timestamp */
	device->start_cnt++;
	osal_atomic_set(&job->job_state, VPSS_JOB_WORKING);
	osal_gettimeofday(&device->ts_start);
	osal_spin_unlock_irqrestore(&device->lock, &flags);

	TRACE_VPSS(DBG_INFO, "grp(%d) job working, chn enable mask(0x%x), dev(%d).\n",
		   job->grp_id, chn_en_mask, device->id);

	/* 7. start hardware:*/
    device_start(device);

	return 0;
}

/* ---- device job finish ---- */
static void device_finish_complete(struct vpss_device *device)
{
	int i;
	unsigned long flags;

	osal_spin_lock_irqsave(&device->lock, &flags);
	device->hw_duration = get_diff_in_us(device->ts_start, device->ts_end);
	device->hw_duration_total += device->hw_duration;
	device->is_sbm = false;
	device->vc_sbm_done = false;
	device->int_cnt++;
	device->job = NULL;
	osal_atomic_set(&device->state, VPSS_DEVICE_IDLE);

	for (i = 0; i < device->core_num; ++i)
		vpss_core_done(device->core_list[i]);

	osal_spin_unlock_irqrestore(&device->lock, &flags);

	TRACE_VPSS(DBG_INFO, "*** device(%d) HW duration (%d us) ***.\n",
		   device->id, device->hw_duration);

	/* re-schedule: offline device drains its own queue, online device notifies ISP */
	if (device->is_online) {
		if (device->isp_triggered) {
			device->isp_triggered = false;
			vpss_device_notify_isp_retrigger();
		}
	} else {
		vpss_device_try_schedule(device);
	}
}

static void job_finish_complete(struct vpss_device *device, struct vpss_job *job)
{
	int i;
	unsigned long flags;
	enum vpss_job_state old_job_state;
	struct vpss_frame_done_info done_info;

	TRACE_VPSS(DBG_INFO, "### grp(%d) %s mode finish, frm_num(%lld) ###.\n", job->grp_id,
		job->cmdq_en ? "cmdq" : "normal", job->online_param.frm_num);

	osal_spin_lock_irqsave(&job->lock, &flags);
	for (i = 0; i < device->core_num; ++i) {
		vpss_core_get_info(device->core_list[i], &done_info);
		job->info.checksum[i] = done_info.checksum;
	}
	job->info.hw_duration = get_diff_in_us(device->ts_start, device->ts_end);
	job->cmdq_en = false;
	old_job_state = osal_atomic_read(&job->job_state);
	osal_atomic_set(&job->job_state, VPSS_JOB_END);
	osal_spin_unlock_irqrestore(&job->lock, &flags);

	/* invoke completion callback (outside device lock to avoid deadlock) */
	if (old_job_state != VPSS_JOB_INVALID)
		job->job_cb(job);

}

static void vpss_device_job_finish(unsigned long data)
{
	struct vpss_device *device = (struct vpss_device *)data;
	struct vpss_job *job;
	unsigned long flags;

	job = device->job;
	if (!job) {
		TRACE_VPSS(DBG_INFO, "dev(%d) job canceled.\n", device->id);
		return;
	}

	osal_spin_lock_irqsave(&device->lock, &flags);

	/* tile progression */
	if (device->is_tile) {
		TRACE_VPSS(DBG_INFO, "grp(%d) tile[%d] done.\n",
			   job->grp_id, job->tile_ctx.index - 1);

		if (device->is_online) {
			/* online tile: more tiles → set END, notify ISP for retrigger */
			u8 total = job->tile_ctx.h_tile_num * job->tile_ctx.v_tile_num;
			if (job->tile_ctx.index < total) {
				osal_atomic_set(&device->state, VPSS_DEVICE_END);
				osal_spin_unlock_irqrestore(&device->lock, &flags);
				vpss_device_notify_isp_retrigger();
				return;
			}
		} else {
			/* offline tile: advance to next tile */
			if (!device->ops->tile_offline_update(device, job)) {
				osal_spin_unlock_irqrestore(&device->lock, &flags);
				device_start(device);
				return;
			}
		}
		device->is_tile = false;
		TRACE_VPSS(DBG_INFO, "grp(%d) tile finish.\n", job->grp_id);
	}

	TRACE_VPSS(DBG_INFO, "device(%d) grp(%d) frame done.\n", device->id, job->grp_id);

	if (osal_atomic_read(&job->job_state) == VPSS_JOB_INVALID) {
		device->frame_done_cmdq = false;
	}

	/* draw rect: frame done, but draw-rect tasks still pending */
	if (device->frame_done_cmdq) {
		device->frame_done_cmdq = false;
		osal_atomic_set(&job->job_state, VPSS_JOB_HALF);
		osal_spin_unlock_irqrestore(&device->lock, &flags);

		if (device->ext_task) {
			vpss_cmdq_run(device, job);
			return;
		} else {
			struct vpss_drv_dev *drv_dev =
				osal_container_of(device, struct vpss_drv_dev, device[device->id]);

			device_finish_complete(device);
			push_cmdq_job_to_device(drv_dev, job);
			return;
		}
	}
	osal_gettimeofday(&device->ts_end);
	osal_spin_unlock_irqrestore(&device->lock, &flags);

	if (sbm_wait_vc_done && device->is_sbm && !device->vc_sbm_done)
		return;

	/* job complete */
	job_finish_complete(device, job);
	device_finish_complete(device);
}

/* ---- device ISR notification ---- */

void vpss_device_isr_notify(struct vpss_device *device)
{
	int i;

	if (osal_atomic_read(&device->state) == VPSS_DEVICE_IDLE)
		return;

	/* check if all cores in device have reached VPSS_END */
	for (i = 0; i < device->core_num; i++) {
		if (osal_atomic_read(&device->core_list[i]->state) != VPSS_END)
			return;	/* still running, wait for next ISR */
	}

	/* all cores END → proceed to job finish */
	if (vpss_tasklet_en) {
		osal_tasklet_schedule(&device->tasklet);
	} else {
		vpss_device_job_finish((unsigned long)device);
	}
}


/* ---- device lifecycle ---- */

int vpss_device_init(struct vpss_device *device, u8 id,
		      const struct vpss_device_ops *ops)
{
	if (!device || !ops)
		return OSAL_EINVAL;

	device->id = id;
	device->core_num = 0;
	device->ops = ops;
	device->is_online = false;
	device->is_tile = false;
	device->is_sbm = false;
	device->frame_done_cmdq = false;
	device->isp_triggered = false;
	device->job = NULL;

	osal_spin_lock_init(&device->sched_lock);
	OSAL_INIT_LIST_HEAD(&device->job_wait_queue);
	OSAL_INIT_LIST_HEAD(&device->job_online_queue);

	device->tasklet.handler = vpss_device_job_finish;
	device->tasklet.data = (unsigned long)device;
	osal_tasklet_init(&device->tasklet);

	osal_spin_lock_init(&device->lock);
	osal_atomic_set(&device->state, VPSS_DEVICE_IDLE);
	device->start_cnt = 0;
	device->int_cnt = 0;
	device->hw_duration = 0;
	device->hw_duration_total = 0;
	device->duty_ratio = 0;

	TRACE_VPSS(DBG_INFO, "vpss device(%d) init done.\n", id);
	return 0;
}

void vpss_device_deinit(struct vpss_device *device)
{
	struct vpss_job *job;
	unsigned long flags;

	if (!device)
		return;

	/* drain job queues */
	osal_spin_lock_irqsave(&device->sched_lock, &flags);
	while (!osal_list_empty(&device->job_wait_queue)) {
		job = osal_list_first_entry(&device->job_wait_queue, struct vpss_job, list);
		osal_list_del_init(&job->list);
	}
	while (!osal_list_empty(&device->job_online_queue)) {
		job = osal_list_first_entry(&device->job_online_queue, struct vpss_job, list);
		osal_list_del_init(&job->list);
	}
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);

	osal_tasklet_kill(&device->tasklet);
	osal_spin_lock_destroy(&device->sched_lock);
	osal_spin_lock_destroy(&device->lock);

	TRACE_VPSS(DBG_INFO, "vpss device(%d) deinit done.\n", device->id);
}

/* ---- device mode configuration ---- */

void vpss_device_mode_apply(struct vpss_drv_dev *dev)
{
	vpss_mode_s *vpss_mode = &dev->ctx.vpss_mode;
	struct vpss_device *device;
	int i;

	if (vpss_mode->mode == VPSS_MODE_SINGLE) {
		/* single mode: device[0] empty, device[1] owns all cores */
		dev->device[0].core_num = 0;
		dev->device[0].is_online = false;

		dev->device[1].core_num = VPSS_CORE_NUM;
		dev->device[1].is_online = (vpss_mode->input[0] == VPSS_INPUT_ISP) ? true : false;
		for (i = 0; i < VPSS_CORE_NUM; i++) {
			dev->device[1].core_list[i] = &dev->core[i];
			dev->core[i].data = &dev->device[1];
            dev->core[i].is_master = i ? false : true;
		}
	} else {
		/* dual mode: device[0] = 1 core (online-capable), device[1] = remaining cores */
		dev->device[0].core_num = 1;
		dev->device[0].is_online = (vpss_mode->input[0] == VPSS_INPUT_ISP) ? true : false;
		dev->device[0].core_list[0] = &dev->core[VPSS_CORE_NUM - 1];
		dev->core[VPSS_CORE_NUM - 1].data = &dev->device[0];
        dev->core[VPSS_CORE_NUM - 1].is_master = true;

		dev->device[1].core_num = VPSS_CORE_NUM - 1;
		dev->device[1].is_online = (vpss_mode->input[1] == VPSS_INPUT_ISP) ? true : false;
		for (i = 0; i < VPSS_CORE_NUM - 1; i++) {
			dev->device[1].core_list[i] = &dev->core[i];
			dev->core[i].data = &dev->device[1];
            dev->core[i].is_master = i ? false : true;
		}
	}

	//reset ext_task flag
	dev->device[0].ext_task = false;
	dev->device[1].ext_task = false;
	for (i = 0; i < VPSS_CORE_NUM; i++) {
		if (dev->core[i].ext_task) {
			device = (struct vpss_device *)dev->core[i].data;
			device->ext_task = true;
		}
	}

	if (dev->device[0].is_online && dev->device[1].is_online) {
		TRACE_VPSS(DBG_ERR, "Error: two devices online.\n");
		return;
	}

	TRACE_VPSS(DBG_INFO, "vpss mode: %s, dev0 online=%d core_num=%d, dev1 online=%d core_num=%d.\n",
		   vpss_mode->mode == VPSS_MODE_SINGLE ? "single" : "dual",
		   dev->device[0].is_online, dev->device[0].core_num,
		   dev->device[1].is_online, dev->device[1].core_num);
}

/* ---- job enqueue ---- */

int vpss_device_push_job(struct vpss_device *device, struct vpss_job *job)
{
	unsigned long flags;

	if (!device || !job)
		return OSAL_EINVAL;

	/* SBM check: notify vcodec before pushing */
	if (device->ops->sbm_notify_vc(device, job))
		return -1;

	osal_spin_lock_irqsave(&device->sched_lock, &flags);
	osal_list_add_tail(&job->list, &device->job_wait_queue);
	osal_atomic_set(&job->job_state, VPSS_JOB_WAIT);
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);

	return 0;
}

int vpss_device_push_online_job(struct vpss_device *device, struct vpss_job *job)
{
	unsigned long flags;

	if (!device || !job)
		return OSAL_EINVAL;

	osal_spin_lock_irqsave(&device->sched_lock, &flags);
	osal_list_add_tail(&job->list, &device->job_online_queue);
	osal_atomic_set(&job->job_state, VPSS_JOB_WAIT);
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);

	return 0;
}

/* ---- offline dispatch ---- */

int vpss_device_try_schedule(struct vpss_device *device)
{
	struct vpss_job *job;
	unsigned long flags, flags_job;
	int ret = -1;

	if (!device)
		return OSAL_EINVAL;

	osal_spin_lock_irqsave(&device->sched_lock, &flags);
	while (!osal_list_empty(&device->job_wait_queue)) {
		job = osal_list_first_entry(&device->job_wait_queue, struct vpss_job, list);

		osal_spin_lock_irqsave(&job->lock, &flags_job);
		if (job_try_schedule(job, device)) {
			/* HW busy, leave job queued, wait for next opportunity */
			osal_spin_unlock_irqrestore(&job->lock, &flags_job);
			break;
		}
		osal_list_del_init(&job->list);
		osal_spin_unlock_irqrestore(&job->lock, &flags_job);
		ret = 0;
	}
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);

	return ret;
}

/* ---- online ISP trigger ---- */

int vpss_device_online_run(struct vpss_device *device, struct vpss_online_cb_info *isp_param)
{
	struct vpss_job *work_job = NULL, *job_item;
	unsigned long flags, flags_job;
	int i, ret;
	u8 snr_num = isp_param->snr_num;

	if (!device || !isp_param)
		return OSAL_EINVAL;

	TRACE_VPSS(DBG_INFO, "online trigger vpss, snr_num(%d).\n", snr_num);

	osal_spin_lock_irqsave(&device->sched_lock, &flags);

	if (device->is_suspend) {
		TRACE_VPSS(DBG_NOTICE, "dev(%d) suspend.\n", device->id);
		goto err0;
	}

	/* tile next: device is mid-tile and waiting for ISP retrigger */
	if (device->is_tile &&
	    osal_atomic_read(&device->state) == VPSS_DEVICE_END) {
		struct vpss_job *cur_job = device->job;

		cur_job->online_param = *isp_param;
		if (device->ops->tile_online_update(device, cur_job)) {
			TRACE_VPSS(DBG_INFO, "grp(%d) online tile param error.\n", cur_job->grp_id);
			goto err0;
		}
		osal_spin_unlock_irqrestore(&device->sched_lock, &flags);
		/* start hardware */
        device_start(device);
		return 0;
	}

	/* new job: device must be IDLE */
	if (osal_atomic_read(&device->state) != VPSS_DEVICE_IDLE) {
		device->isp_triggered = true;
		goto err0;
	}

	/* find matching job in online_queue by snr_num */
	osal_list_for_each_entry(job_item, &device->job_online_queue, list) {
		if (job_item->grp_id == snr_num) {
			work_job = job_item;
			break;
		}
	}

	if (!work_job) {
		TRACE_VPSS(DBG_WARN, "dev(%d) online grp(%d) empty job, defer ISP retrigger.\n",
			   device->id, snr_num);
		device->isp_triggered = true;
		goto err0;
	}

	osal_spin_lock_irqsave(&work_job->lock, &flags_job);

	/* validate: all enabled channels must have buffers */
	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!work_job->cfg.chn_enable[i])
			continue;
		if (work_job->cfg.chn_cfg[i].addr[0] == 0) {
			TRACE_VPSS(DBG_WARN, "grp(%d) chn(%d) no buffer.\n", snr_num, i);
			goto err1;
		}
	}

	/* fill online param from ISP callback */
	work_job->online_param = *isp_param;
	/* SBM check for online */
	if (device->ops->sbm_notify_vc(device, work_job))
		goto err1;

	ret = job_try_schedule(work_job, device);
	if (ret)
		goto err1;

	osal_list_del_init(&work_job->list);
	osal_spin_unlock_irqrestore(&work_job->lock, &flags_job);
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);
	return 0;

err1:
	osal_spin_unlock_irqrestore(&work_job->lock, &flags_job);
	device->isp_triggered = true;
err0:
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);
	return -1;
}

/* ---- job removal (grp stop/reset) ---- */

int vpss_device_remove_job(struct vpss_device *device, struct vpss_job *job)
{
	int count = 40;
	unsigned long flags, flags_job, flags_dev;
	struct vpss_job *job_item;
	enum vpss_job_state job_state;

	if (!device || !job)
		return OSAL_EINVAL;

	osal_spin_lock_irqsave(&job->lock, &flags_job);
	job_state = osal_atomic_read(&job->job_state);

	/* if job is currently running, wait for HW completion with timeout */
	if ((job_state == VPSS_JOB_WORKING) || (job_state == VPSS_JOB_HALF)) {
		osal_atomic_set(&job->job_state, VPSS_JOB_INVALID);
		osal_spin_unlock_irqrestore(&job->lock, &flags_job);

		while (--count > 0) {
			if (osal_atomic_read(&job->job_state) == VPSS_JOB_END)
				break;
			TRACE_VPSS(DBG_NOTICE, "wait count(%d)\n", count);
			osal_msleep(1);
		}

		/* timeout: HW hang, force reset */
		if (count == 0) {
			TRACE_VPSS(DBG_ERR, "grp(%d) dev(%d) wait timeout, HW hang.\n",
				   job->grp_id, job->dev_id);

			osal_spin_lock_irqsave(&device->lock, &flags_dev);
			device->ops->device_reset(device);
			device->job = NULL;
			osal_atomic_set(&device->state, VPSS_DEVICE_IDLE);
			osal_spin_unlock_irqrestore(&device->lock, &flags_dev);
		}
	} if (job_state == VPSS_JOB_WAIT) {
		struct osal_list_head *job_queue;

		osal_spin_unlock_irqrestore(&job->lock, &flags_job);
		job_queue = device->is_online ? &device->job_online_queue :
			&device->job_wait_queue;

		osal_spin_lock_irqsave(&device->sched_lock, &flags);
		osal_list_for_each_entry(job_item, job_queue, list) {
			if (job_item == job) {
				osal_list_del_init(&job->list);
				break;
			}
		}
		osal_spin_unlock_irqrestore(&device->sched_lock, &flags);
	} else {
		osal_spin_unlock_irqrestore(&job->lock, &flags_job);
	}

	return 0;
}

/* ---- HW reset ---- */

int vpss_device_reset_job(struct vpss_device *device, struct vpss_job *job)
{
	unsigned long flags;

	if (!device || !job)
		return OSAL_EINVAL;

	TRACE_VPSS(DBG_NOTICE, "dev(%d) reset...\n", device->id);

	osal_spin_lock_irqsave(&device->lock, &flags);
	/* reset all cores in device */
	device->ops->device_reset(device);
	/* clear device state */
	osal_atomic_set(&device->state, VPSS_DEVICE_IDLE);
	device->job = NULL;
	osal_spin_unlock_irqrestore(&device->lock, &flags);

	/* re-queue the job */
	osal_spin_lock_irqsave(&device->sched_lock, &flags);
	if (device->is_online)
		osal_list_add(&job->list, &device->job_online_queue);
	else
		osal_list_add(&job->list, &device->job_wait_queue);
	osal_atomic_set(&job->job_state, VPSS_JOB_WAIT);
	osal_spin_unlock_irqrestore(&device->sched_lock, &flags);

	return 0;
}
