#ifndef __VPSS_DEVICE_H__
#define __VPSS_DEVICE_H__

#include "vpss_core.h"
#include "vpss_cb.h"

/*
 * vpss_device is the scheduling unit of the VPSS driver.
 * Each device owns a group of cores (single/dual mode topology),
 * its own job queues, and a chip-specific ops vtable.
 *
 * Layer interaction:
 *   task layer  → vpss_device_push_job / vpss_device_try_schedule
 *   ISR path    → core->frame_done_notify → vpss_device_isr_notify → job_finish
 *   ISP path    → vpss_device_online_run (finds matching job in online_queue)
 *
 * The device never touches registers directly — it calls vpss_core_* API
 * and device->ops for chip-specific scheduling concerns (tile, SBM).
 */

/* ---- device state machine ---- */
enum vpss_device_state {
	VPSS_DEVICE_IDLE,
	VPSS_DEVICE_RUNNING,
	VPSS_DEVICE_END,
};

/* ---- job state machine ---- */
enum vpss_job_state {
	VPSS_JOB_WAIT,		/* queued, awaiting device dispatch */
	VPSS_JOB_WORKING,	/* dispatched, HW running */
	VPSS_JOB_HALF,		/* tile: partial completion */
	VPSS_JOB_END,		/* all cores END, tile complete or no tile */
	VPSS_JOB_INVALID,	/* removed / cancelled */
};

/* ---- hw cfg (chip-agnostic, carried by each job) ---- */
struct vpss_hw_cfg {
	u8  chn_enable[VPSS_MAX_CHN_NUM];
	struct vpss_img_in_cfg grp_cfg;
	struct vpss_sc_cfg     chn_cfg[VPSS_MAX_CHN_NUM];
};

/* ---- job completion info ---- */
struct vpss_job_info {
	u32 hw_duration;
	u32 checksum[VPSS_MAX_CHN_NUM];
};

/* ---- tile context (chip-specific contents, common scheduler reads h/v/index) ---- */
struct vpss_tile_ctx {
	u8  h_tile_num;
	u8  v_tile_num;
	u8  index;
	struct vpss_tile_cfg tiles[VPSS_MAX_CHN_NUM];
};

/* ---- job callback ---- */
struct vpss_job;	/* forward declaration for callback typedef */
struct vpss_drv_dev;	/* forward declaration for mode_apply */
typedef void (*vpss_job_cb_t)(struct vpss_job *job);

/* ---- job object ---- */
struct vpss_job {
	u8                  grp_id;
	u8                  dev_id;
	u8                  cmdq_en;    /* draw rect after frame done */
	struct vpss_hw_cfg  cfg;		/* staged hw config (img_in + per-chn sc) */
	struct vpss_job_info info;		/* filled on completion */
	struct vpss_online_cb_info online_param;
	struct vpss_tile_ctx tile_ctx;
	vpss_job_cb_t       job_cb;		/* completion callback */
	void               *data;		/* back-pointer to vpss_grp_ctx */
	osal_spinlock       lock;
	osal_atomic         job_state;
	struct osal_list_head list;		/* linkage in device job_wait_queue / job_online_queue */
	osal_workqueue      work;		/* bottom-half: vpss_handle_frame_done */
};

/* ---- device scheduling ops (chip-specific vtable) ---- */
struct vpss_device;

struct vpss_device_ops {
	/* tile management (cv190x: full impl, cv184x: stubs) */

	/* check_tile: determine whether this job needs tile mode.
	 * Fills job->tile_ctx with h/v tile num and initial index.
	 * Returns true if tile mode is required. */
	bool (*check_tile)(struct vpss_device *device, struct vpss_job *job);

	/* tile_offline_split: compute tile node coordinates for offline path. */
	void (*tile_offline_split)(struct vpss_device *device, struct vpss_job *job);

	/* tile_online_split: compute tile node coordinates for online path. */
	void (*tile_online_split)(struct vpss_device *device, struct vpss_job *job);

	/* tile_offline_update: advance to next tile index and write tile regs.
	 * Returns 0 on success, -1 if all tiles done. */
	int  (*tile_offline_update)(struct vpss_device *device, struct vpss_job *job);

	/* tile_online_update: advance online tile index (ISP-triggered next tile).
	 * Returns 0 on success, -1 on param error. */
	int  (*tile_online_update)(struct vpss_device *device, struct vpss_job *job);

	/* SBM / vcodec coordination */

	/* check_sb_mode: before pushing offline job, notify vcodec for SBM channels.
	 * Returns 0 if all SBM channels are vcodec-ready, -1 if not. */
	int  (*sbm_notify_vc)(struct vpss_device *device, struct vpss_job *job);

	/* sbm_notify: called inside job_try_schedule when a core has SBM enabled. */
	void (*sbm_check_pos)(struct vpss_device *device, struct vpss_core *core);

	/* device reset */

	/* device_reset: reset all cores in a device after timeout or error. */
	void (*device_reset)(struct vpss_device *device);
};

/* ---- device object ---- */

struct vpss_device {
	u8  id;
	u8  core_num;
	struct vpss_core *core_list[VPSS_CORE_NUM];

	/* scheduling: job queues (per-device, job->dev_id is the routing key) */
	osal_spinlock          sched_lock;	/* protects job_wait_queue + job_online_queue */
	struct osal_list_head  job_wait_queue;	/* offline jobs awaiting HW */
	struct osal_list_head  job_online_queue; /* online jobs (ISP pre-posted, ping-pong) */

	/* scheduling: chip ops */
	const struct vpss_device_ops *ops;

	/* runtime state */
	osal_spinlock    lock;
	osal_timeval     ts_start;
	osal_timeval     ts_end;
	osal_atomic      state;			/* VPSS_DEVICE_IDLE / RUNNING / END */
	u32 start_cnt;
	u32 int_cnt;
	u32 hw_duration;
	u32 hw_duration_total;
	u32 duty_ratio;

	/* mode flags */
	bool is_online;
	bool is_tile;		/* set by scheduler during dispatch */
	bool is_sbm;		/* set by scheduler during dispatch */
	bool frame_done_cmdq;	/* set if draw-rect cmdq follows frame completion */
	bool isp_triggered;	/* ISP tried to trigger but device busy */
    bool is_suspend;
	bool ext_task; /* Additional tasks, Use CMDQ */
	bool vc_sbm_done;

	/* current job */
	struct vpss_job *job;

	/* tasklet */
	osal_tasklet tasklet;
};

/* ---- device public API ---- */

/* lifecycle */
int  vpss_device_init(struct vpss_device *device, u8 id,
		      const struct vpss_device_ops *ops);
void vpss_device_deinit(struct vpss_device *device);

/* mode configuration */
void vpss_device_mode_apply(struct vpss_drv_dev *dev);

/* job enqueue (called by task layer) */
int  vpss_device_push_job(struct vpss_device *device, struct vpss_job *job);
int  vpss_device_push_online_job(struct vpss_device *device, struct vpss_job *job);

/* dispatch (called by task layer / completion callback) */
int  vpss_device_try_schedule(struct vpss_device *device);

/* online ISP trigger (called by VI callback) */
int vpss_device_online_run(struct vpss_device *device, struct vpss_online_cb_info *isp_param);
int vpss_device_notify_isp_retrigger(void);


/* completion handling (ISR → device notify path) */
void vpss_device_isr_notify(struct vpss_device *device);

/* job removal (grp stop/reset) */
int  vpss_device_remove_job(struct vpss_device *device, struct vpss_job *job);

/* HW reset */
int  vpss_device_reset_job(struct vpss_device *device, struct vpss_job *job);


/* chip backend export (defined in chip/<arch>/vpss_device_ops.c) */
extern const struct vpss_device_ops vpss_device_ops;

#endif /* __VPSS_DEVICE_H__ */
