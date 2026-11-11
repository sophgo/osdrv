#ifndef __VI_DEFINES_H__
#define __VI_DEFINES_H__

#ifdef __cplusplus
	extern "C" {
#endif

#include "osal_types.h"
#include "module/osal_clk.h"
#include "module/osal_workqueue.h"
#include "defines.h"
#include "vbq.h"
#include "vi_uapi.h"
#include "vi_snsr.h"
#include "vi_drv.h"
#include "vi_isp_buf_ctrl.h"
#include "base_ctx.h"

enum E_VI_TH {
	E_VI_TH_PRERAW,
	E_VI_TH_ERR_HANDLER,
	E_VI_TH_EVENT_HANDLER,
	E_VI_TH_VBLANK_HANDLER,
	E_VI_TH_POSTRAW,
	E_VI_TH_AI_ISP,
	E_VI_TH_MAX
};

enum E_AI_WAKE_TYPE {
	E_AI_WAKE_TYPE_NONE,
	E_AI_WAKE_TYPE_MW,
	E_AI_WAKE_TYPE_AI_ISP_TH,
};

enum E_STATE_S {
	E_STATE_DEFAULT,
	E_STATE_SUSPEND,
	E_STATE_RESUME,
	E_STATE_MAX
};
struct vi_thread_attr {
	char			th_name[32];
	osal_task		*w_thread;
	osal_atomic		thread_exit;
	osal_wait		wq;
	osal_atomic		flag;
	osal_atomic		exit_flag;
	osal_tasklet 	tasklet;
	int			(*th_handler)(void *arg);
};

struct vi_event_k {
	struct vi_event		ev;
	struct osal_list_head	list;
};

struct isp_event_q {
	struct osal_list_head	list;
	osal_spinlock		lock;
	u8			count;
};

struct isp_mbus_framefmt {
	__u32	width;
	__u32	height;
	__u32	code;
};

struct isp_rect {
	__s32	left;
	__s32	top;
	__u32	width;
	__u32	height;
};

/*
 * V4L2 layout-compatibility note (prep for future media-device bridge):
 *
 * struct isp_mbus_framefmt has the same field names and types as
 * v4l2_mbus_framefmt {width, height, code, ...} — a cast/copy helper
 * can be added here once CONFIG_VIDEO_V4L2 support is wired in.
 *
 * struct isp_rect has the same layout as v4l2_rect {left, top, width,
 * height} allowing direct memcpy transfer between the two types.
 *
 * When adding V4L2 support, include <media/v4l2-subdev.h> under an
 * #if IS_ENABLED(CONFIG_VIDEO_V4L2) guard and verify with:
 *   static_assert(sizeof(struct isp_mbus_framefmt) <=
 *                 sizeof(struct v4l2_mbus_framefmt));
 *   static_assert(sizeof(struct isp_rect) == sizeof(struct v4l2_rect));
 */

struct raw_dump_work {
	osal_workqueue worker;
	struct isp_queue raw_dump_vb_q;
};

struct raw_dump_s {
	struct isp_buffer		*isp_byr[ISP_FE_CHN_MAX];
	struct isp_queue		buf_q[ISP_FE_CHN_MAX];
	struct isp_queue		buf_dq[ISP_FE_CHN_MAX];

	osal_atomic			raw_dump_en[ISP_FE_CHN_MAX];
	osal_atomic			isp_smooth_raw_dump_en;
};

struct stream_state_s {
	osal_atomic			csi_streamon[ISP_PRERAW_MAX];
	osal_atomic			isp_streamon[VI_MAX_PIPE_NUM];
	osal_atomic			isp_init;
};

struct _isp_raw_num_n {
	enum sop_isp_raw raw_num;
	struct osal_list_head list;
};

struct isp_sof_raw_num_q {
	struct osal_list_head	list;
	osal_spinlock		lock;
	u8			count;
};

struct _isp_dqbuf_n {
	u8		pipe_id; // vi raw_num
	u8		chn_id; // vi_out buf_chn
	u32		frm_num;
	osal_timeval	tv;
	struct osal_list_head list;
};
struct _isp_snr_i2c_node {
	struct snsr_regs_s n;
	struct osal_list_head list;
};

struct _isp_crop_node {
	struct snsr_isp_s n;
	struct osal_list_head list;
};

struct isp_snr_queue {
	struct osal_list_head	list;
	u32			num_rdy;
};

struct isp_snr_cfg {
	struct isp_snr_queue i2c_queue;
	struct isp_snr_queue crop_queue;
	osal_spinlock lock;
};

struct hw_status_s {
	u32 cost_time;
	u32 max_cost_time;
	u32 hw_cost_time;
	u32 hw_max_cost_time;
	u32 hw_post_trig_cnt;
};

/*
 * struct vi_hw_res - VI hardware resource abstraction
 * Encapsulates platform-specific hardware resources: register base,
 * interrupt line, clocks, shared memory, and overflow diagnostics.
 */
struct vi_hw_res {
	void			*reg_base;
	int			irq_num;
	osal_clk		*clk_isp[1];
	osal_clk		*clk_mac[3];
	void			*shared_mem;
	struct overflow_info	*overflow_info;
};

/*
 * struct vi_usr_pic - User picture (test pattern) source context
 * Groups all state related to the software-driven user picture timer
 * and its associated format, crop, and source configuration.
 */
struct vi_usr_pic {
	osal_timer		timer;
	struct isp_mbus_framefmt	fmt;
	struct isp_rect		crop;
	u64			phy_addr[ISP_RAW_PATH_MAX];
	unsigned long		delay;
	enum sop_isp_source	source;
};

/*
 * struct vi_buffer_ops - Buffer operation vtable (OOP-style interface)
 * Abstracts dequeue/queue callbacks so the buffer management layer
 * can be substituted independently of the core ISP logic.
 */
struct vi_buffer_ops {
	vb_blk	(*dqbuf)(mmf_chn_s mmf_chn, void *data);
	int	(*qbuf)(mmf_chn_s mmf_chn, void *data);
};

/*
 * struct vi_buf_mgr - VI-level cross-boundary buffer coordinator
 *
 * Manages queues that cross the CSI→ISP pipeline boundary:
 * pre-FE output, AI-ISP hand-off, and post-raw input queues.
 * The global dequeue result queue (dqbuf_q) is also kept here.
 *
 * NOTE: per-pipe output buffer jobs (vi_jobs, qbuf_q) have moved into
 * isp_dev.vi_jobs / isp_dev.qbuf_q to keep ISP pipe state co-located.
 */
struct vi_buf_mgr {
	struct vi_buffer_ops	ops;

	/* CSI→ISP pre-raw output queues */
	struct isp_queue	pre_fe_out_q[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];
	struct isp_queue	pre_ai_isp_in_q[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];
	struct isp_queue	pre_ai_isp_out_q[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];

	/* Post-raw pipeline queues */
	struct isp_queue	postraw_wdr_in_q[ISP_RAW_PATH_MAX];
	struct isp_queue	postraw_in_q;

	/* Global dequeue result queue (all pipes share one drain path) */
	struct isp_buf_q	dqbuf_q;
};

/* =========================================================================
 * V4L2-INSPIRED SUB-DEVICE INSTANCES
 *
 * csi2_dev  — one per physical CSI/sensor input  (wraps csi_input chip ctx)
 * isp_dev  — one per ISP post-raw pipe          (wraps isp_pipe chip ctx)
 *
 * Each sub-device holds a pointer (*ctx) to its chip-layer configuration
 * struct embedded in vi_dev.ctx, plus all driver-layer per-unit state.
 * ========================================================================= */


/**
 * struct csi2_dev - CSI bridge sub-device instance
 *
 * Encapsulates the chip-layer context pointer for one physical CSI
 * input plus all driver-layer state that is private to that input:
 * streaming synchronisation, sensor I²C queues, raw-dump state, and
 * per-input frame statistics.
 *
 * @ctx:  chip-layer config/mem context → &vi_dev.ctx.csi[n]  (set at probe)
 */
struct csi2_dev {
	/* ─── Chip-layer context pointer ─── */
	struct csi_input		*ctx; /* initialised to &vdev->ctx.csi[n] */

	/* ─── Streaming synchronisation ─── */
	osal_atomic			pre_fe_state[ISP_FE_CHN_MAX];
	osal_atomic			int_flag;      /* raw-dump / interrupt progress flag */
	osal_atomic			ai_int_flag;   /* AI-ISP interrupt flag */
	osal_wait			int_wait_q;
	osal_wait			ai_wait_q;
	osal_atomic			err_times;

	/* ─── Sensor I²C / crop configuration queue ─── */
	struct isp_snr_cfg		snr_cfg;

	/* ─── Per-input raw dump state ─── */
	struct raw_dump_s		raw_dump;

	/* ─── Per-input frame statistics ─── */
	osal_atomic			sof_cnt[ISP_FE_CHN_MAX];  /* SOF counter per FE channel */
	osal_atomic			frm_num[ISP_FE_CHN_MAX];  /* frame counter per FE channel */
	osal_atomic			drop_frm_num;
	osal_atomic			dump_frm_num;

};

/**
 * struct isp_pipe_state - driver-layer state for one logical ISP output pipe
 *
 * The single ISP hardware block exposes VI_MAX_PIPE_NUM logical output
 * "pipes" (one active at a time in normal mode; both active in WDR/HDR).
 * This struct holds ALL per-pipe driver state: the chip-layer config back-
 * pointer, AI/GDC processing state, output buffer management, and per-pipe
 * frame statistics.  It is NOT a device; it is a slot within isp_dev.
 *
 * @cfg: chip-layer pipe config → &vi_dev.ctx.pipe[n]  (wired at probe)
 */
struct isp_pipe_state {
	/* ─── Chip-layer config back-pointer ─── */
	struct isp_pipe			*cfg; /* → &vdev->ctx.pipe[n], wired by vi_subdev_init */

	/* ─── AI/ISP inference and geometric correction state ─── */
	struct vi_ai_isp_info		ai_isp_info;
	struct gdc_mesh			mesh[VI_MAX_CHN_NUM];
	struct mlv_i_s			mlv_i[MSP_BUF_MAX];

	/* ─── Per-pipe output buffer management ─── */
	struct vb_jobs_t		vi_jobs[VI_MAX_CHN_NUM];
	struct isp_buf_q		qbuf_q[VI_MAX_CHN_NUM];

	/* ─── Per-pipe frame statistics ─── */
	osal_atomic			frm_num;   /* post-raw frame counter for this pipe */
	struct hw_status_s		hw_status;
};

/**
 * struct isp_dev - ISP post-raw hardware sub-device (single instance)
 *
 * Represents the ONE physical ISP post-raw processing block.  Multiple CSI
 * inputs can feed into it (multi-sensor, WDR/HDR), and it produces output
 * via VI_MAX_PIPE_NUM logical pipes.  The pipe[] array holds per-pipe
 * driver state; all pipes share this single hardware resource.
 *
 * Contrast with csi2_dev[]: each CSI bridge IS a separate hardware block,
 * so that array correctly models N independent sub-devices.  Here a single
 * struct correctly models the one ISP block.
 *
 */
struct isp_dev {
	/* ─── Logical output pipe slots (one HW block, N logical outputs) ─── */
	struct isp_pipe_state		pipe[VI_MAX_PIPE_NUM];

};

/**
 * struct vi_dev - VI top-level device aggregate root (V4L2-inspired)
 *
 * vi_dev acts as the v4l2_device equivalent: the top-level owner that
 * holds the hardware resources, coordinates the CSI and ISP sub-devices,
 * and manages VI-level threading, event, and stream state.
 *
 * Sub-device instances (csi[], isp[]) follow the V4L2 pattern:
 *   - Each owns its own private state.
 *   - Each holds a *ctx pointer into the chip-layer isp_ctx.
 *   - Each has a *ctx pointer into the chip-layer isp_ctx.
 */
struct vi_dev {
	/* ─── V4L2-like sub-device instances ─── */
	struct csi2_dev			csi[ISP_PRERAW_MAX];  /* one per physical CSI input */
	struct isp_dev			isp;  /* single ISP HW block; per-pipe state in isp.pipe[] */

	/* ─── Chip-layer shared routing context ─── */
	struct isp_ctx			ctx;
	const struct vi_chip_ops	*chip_ops;  /* probe-time assigned, read-only after */

	/* ─── Hardware resources ─── */
	struct vi_hw_res		hw;

	/* ─── User picture (test pattern / offline source) ─── */
	struct vi_usr_pic		usr_pic;

	/* ─── VI-level buffer management (cross-CSI/ISP coordination) ─── */
	struct vi_buf_mgr		buf_mgr;

	/* ─── Global device state ─── */
	u8				gamma_tbl_idx;
	u8				timeout_cnt;

	/* ─── Raw dump shared work queue ─── */
	struct raw_dump_work		raw_dump_work;

	/* ─── Sensor SOF routing queue ─── */
	struct isp_sof_raw_num_q	pre_raw_num_q;

	/* ─── VI event system ─── */
	struct isp_event_q		event_q;
	osal_wait			isp_event_wait_q;
	osal_wait			isp_dbg_wait_q;
	osal_atomic			isp_dbg_flag;
	osal_atomic			isp_err_handle_flag;
	osal_atomic			isp_err_handler_busy;
	osal_atomic			isp_err_quiesce_flag;
	osal_spinlock			isp_err_lock;

	/* ─── VI-level stream state ─── */
	struct stream_state_s		stream;
	osal_atomic			postraw_state;
	osal_atomic			state;  /* E_STATE_* (default / suspend / resume) */
	osal_atomic			is_drop;

	/* ─── VI-level threading ─── */
	struct vi_thread_attr		vi_th[E_VI_TH_MAX];
};

/**
 * vi_subdev_init() - wire sub-device ctx pointers to chip-layer contexts
 * @vdev: the vi_dev instance (must be zeroed / kzalloc'd before calling)
 *
 * Call once at probe time.  Establishes the two-way linkages between
 * the driver-layer sub-devices and the chip-layer contexts so that:
 *   vdev->csi[n].ctx  == &vdev->ctx.csi[n]
 *   vdev->isp.pipe[n].cfg  == &vdev->ctx.pipe[n]
 * These pointers are stable for the lifetime of the device and must
 * not be re-zeroed by vi_sw_reset().
 */
static inline void vi_subdev_init(struct vi_dev *vdev)
{
	int n;

	/* Wire each CSI sub-device to its chip-layer context */
	for (n = 0; n < ISP_PRERAW_MAX; n++) {
		vdev->csi[n].ctx = &vdev->ctx.csi[n];
	}

	/* Single ISP device: wire per-pipe cfg pointers */
	for (n = 0; n < VI_MAX_PIPE_NUM; n++)
		vdev->isp.pipe[n].cfg = &vdev->ctx.pipe[n];
}

#ifdef __cplusplus
}
#endif

#endif /* __VI_DEFINES_H__ */
