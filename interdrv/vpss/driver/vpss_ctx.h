#ifndef __U_VPSS_CTX_H__
#define __U_VPSS_CTX_H__

#ifdef __cplusplus
	extern "C" {
#endif

#include "vpss_debug.h"
#include "defines.h"
#include "osal.h"
#include "comm_vpss.h"
#include "comm_region.h"
#include "base_ctx.h"
#include "vbq.h"
#include "ldc_cb.h"
#include "vpss_device.h"

#define VPSS_ONLINE_JOB_NUM 2

#define PROC_AMP_MIN_VALUE 0
#define PROC_AMP_MAX_VALUE 100
#define PROC_AMP_DEFAULT_VALUE 50
#define PROC_AMP_STEP 1


#ifndef FPGA_PORTING
#define IDLE_TIMEOUT_MS      1000
#define EOF_WAIT_TIMEOUT_MS  1000
#else
#define IDLE_TIMEOUT_MS      60000
#define EOF_WAIT_TIMEOUT_MS  60000
#endif


//Check GRP and CHN VALID, CREATED and FMT
#define VPSS_GRP_SUPPORT_FMT(fmt) \
	((fmt == PIXEL_FORMAT_RGB_888_PLANAR) || (fmt == PIXEL_FORMAT_BGR_888_PLANAR) ||	\
	 (fmt == PIXEL_FORMAT_RGB_888) || (fmt == PIXEL_FORMAT_BGR_888) ||			\
	 (fmt == PIXEL_FORMAT_YUV_PLANAR_420) || (fmt == PIXEL_FORMAT_YUV_PLANAR_422) ||	\
	 (fmt == PIXEL_FORMAT_YUV_PLANAR_444) || (fmt == PIXEL_FORMAT_YUV_400) ||		\
	 (fmt == PIXEL_FORMAT_NV12) || (fmt == PIXEL_FORMAT_NV21) ||				\
	 (fmt == PIXEL_FORMAT_NV16) || (fmt == PIXEL_FORMAT_NV61) ||				\
	 (fmt == PIXEL_FORMAT_YUYV) || (fmt == PIXEL_FORMAT_UYVY) ||				\
	 (fmt == PIXEL_FORMAT_YVYU) || (fmt == PIXEL_FORMAT_VYUY) ||				\
	 (fmt == PIXEL_FORMAT_YUV_444))

#define VPSS_CHN_SUPPORT_FMT(fmt) \
	((fmt == PIXEL_FORMAT_RGB_888_PLANAR) || (fmt == PIXEL_FORMAT_BGR_888_PLANAR) ||	\
	 (fmt == PIXEL_FORMAT_RGB_888) || (fmt == PIXEL_FORMAT_BGR_888) ||			\
	 (fmt == PIXEL_FORMAT_YUV_PLANAR_420) || (fmt == PIXEL_FORMAT_YUV_PLANAR_422) ||	\
	 (fmt == PIXEL_FORMAT_YUV_PLANAR_444) || (fmt == PIXEL_FORMAT_YUV_400) ||		\
	 (fmt == PIXEL_FORMAT_HSV_888) || (fmt == PIXEL_FORMAT_HSV_888_PLANAR) ||		\
	 (fmt == PIXEL_FORMAT_NV12) || (fmt == PIXEL_FORMAT_NV21) ||				\
	 (fmt == PIXEL_FORMAT_NV16) || (fmt == PIXEL_FORMAT_NV61) ||				\
	 (fmt == PIXEL_FORMAT_YUYV) || (fmt == PIXEL_FORMAT_UYVY) ||				\
	 (fmt == PIXEL_FORMAT_YVYU) || (fmt == PIXEL_FORMAT_VYUY) ||				\
	 (fmt == PIXEL_FORMAT_YUV_444) ||							\
	 (fmt == PIXEL_FORMAT_FP32_C3_PLANAR) || (fmt == PIXEL_FORMAT_FP16_C3_PLANAR) ||	\
	 (fmt == PIXEL_FORMAT_BF16_C3_PLANAR) || (fmt == PIXEL_FORMAT_INT8_C3_PLANAR) ||	\
	 (fmt == PIXEL_FORMAT_UINT8_C3_PLANAR))

#define VPSS_UPSAMPLE(fmt_grp, fmt_chn) \
	((IS_FMT_YUV420(fmt_grp) \
	&& (IS_FMT_YUV422(fmt_chn) || IS_FMT_RGB(fmt_chn) || \
	(fmt_chn == PIXEL_FORMAT_YUV_PLANAR_444) || (fmt_chn == PIXEL_FORMAT_YUV_444))) \
	|| (IS_FMT_YUV422(fmt_grp) && (IS_FMT_RGB(fmt_chn) || \
	(fmt_chn == PIXEL_FORMAT_YUV_PLANAR_444) || (fmt_chn == PIXEL_FORMAT_YUV_444))))

#define FRC_INVALID(frame_rate)	\
	(frame_rate.dst_frame_rate <= 0 || frame_rate.src_frame_rate <= 0 ||	\
		frame_rate.dst_frame_rate >= frame_rate.src_frame_rate)


struct vpss_jobs_ctx {
	struct vb_jobs_t ins;
	struct vb_jobs_t outs[VPSS_MAX_CHN_NUM];
};

struct vpss_handler_ctx {
	osal_wait wait;
	osal_task *thread;
	osal_spinlock hdl_lock;
	osal_atomic active_cnt;
	osal_atomic wakeup_flag;
	u32 stop_flag;
	u8 is_suspend;
};

struct _vpss_gdc_cb_param {
	mmf_chn_s chn;
	enum gdc_usage usage;
};

enum vpss_sb_line {
	SB_LINE_64 = 64,
	SB_LINE_128 = 128,
	SB_LINE_MAX,
};

struct vpss_sbm_ctx {
	u32 sb_mode;
	u64 phy_addr[3];
	u32 stride[3];
};

struct vpss_stitch_data {
	osal_wait wait;
	unsigned char flag;
};

enum handler_state {
	HANDLER_STATE_STOP = 0,
	HANDLER_STATE_RUN,
	HANDLER_STATE_SUSPEND,
	HANDLER_STATE_RESUME,
	HANDLER_STATE_MAX,
};

struct vpss_grp_work_status_s {
	u32 recv_cnt;
	u32 frc_recv_cnt;
	u32 lost_cnt;
	u32 start_fail_cnt; //start job fail cnt
	u32 cost_time; // current job cost time in us
	u32 max_cost_time;
	u32 hw_cost_time; // current job Hw cost time in us
	u32 hw_max_cost_time;
};

struct vpss_chn_work_status_s {
	u32 send_ok; // send OK cnt after latest chn enable
	u64 prev_time; // latest time (us)
	u32 frame_num;  //The number of Frame in one second
	u32 real_frame_rate; // chn real time frame rate
};

struct vpss_chn_ctx {
	u8 is_enabled;
	u8 is_muted;
	u8 is_drop;
	u8 is_cfg_changed;
	u32 blk_size;
	u32 align;
	u32 y_ratio;
	u32 vb_pool;
	vpss_chn_attr_s chn_attr;
	vpss_crop_info_s crop_info;
	rotation_e rotation;
	vpss_scale_coef_e coef;
	vpss_draw_rect_s draw_rect;
	vpss_convert_s convert;
	vpss_ldc_attr_s ldc_attr;
	vpss_chn_buf_wrap_s buf_wrap;
	struct vpss_sbm_ctx sbm_ctx;
	struct csc_cfg csc;
	struct gdc_mesh mesh;

	//ext
	struct vpss_chn_work_status_s chn_work_status;
	struct mlv_i_s mlv;

	//rgn cfg
	rgn_handle rgn_handle[RGN_MAX_LAYER_VPSS][RGN_MAX_NUM_VPSS]; //only overlay
	rgn_handle cover_ex_handle[RGN_COVEREX_MAX_NUM];
	rgn_handle mosaic_handle[RGN_MOSAIC_MAX_NUM];
	struct rgn_cfg rgn_cfg[RGN_MAX_LAYER_VPSS];
	struct rgn_coverex_cfg rgn_coverex_cfg;
	struct rgn_mosaic_cfg rgn_mosaic_cfg;
};

FIFO_HEAD(vpssjobq, vpss_job*);

struct vpss_grp_ctx {
	vpss_grp grp_id;
	u8 dev_id;
	u8 chn_max_num;
	u8 is_created;
	u8 is_started;
	u8 online_from_isp;
	u8 is_cfg_changed;
	u8 is_copy_upsample;

	osal_mutex lock;
	//status
	osal_timeval time;
	osal_atomic hdl_state;
	struct vpss_grp_work_status_s grp_work_status;
	//attr
	vpss_grp_attr_s grp_attr;
	struct vpss_chn_ctx chn_ctxs[VPSS_MAX_CHN_NUM];
	//csc
	struct csc_cfg csc;
	int proc_amp[PROC_AMP_MAX];
	//crop
	vpss_crop_info_s grp_crop_info;
	struct crop_size frame_crop;
	s16 offset_top;
	s16 offset_bottom;
	s16 offset_left;
	s16 offset_right;
	//job
	void *job_buffer;
	struct vpssjobq free_jobq;	/* idle jobs ready for dispatch */
	struct vpssjobq done_jobq;	/* HW-finished jobs queued by job_cb,
					 * drained by the grp frame-done work */
	osal_spinlock jobq_lock;	/* guards free_jobq + done_jobq */
	osal_workqueue work;		/* grp-level frame-done bottom half */
	//handle
	struct vpss_device *device_ptr;	/* back-pointer to owning vpss_device */
	//hdl_ctx
	void *hdl_ctx_ptr;
	//vbq
	struct vpss_jobs_ctx vb_jobs;
	//hw cfg
	struct vpss_hw_cfg hw_cfg;
};

struct vpss_ctx {
	vpss_mode_s vpss_mode;
	vi_vpss_mode_s vi_vpss_mode;
	struct vpss_grp_ctx *grp_ctx[VPSS_MAX_GRP_NUM];
	struct vpss_handler_ctx hdl_ctx;
	bool grp_used[VPSS_MAX_GRP_NUM];
	vpss_mod_param_s mod_param;
	osal_mutex lock;
};


static inline int check_vpss_grp_valid(vpss_grp grp)
{
	if ((grp >= VPSS_MAX_GRP_NUM) || (grp < 0)) {
		TRACE_VPSS(DBG_ERR, "vpss_grp(%d) exceeds Max(%d)\n", grp, VPSS_MAX_GRP_NUM);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	return 0;
}

static inline int check_vpss_chn_valid(vpss_grp grp_id, vpss_chn chn_id, u8 chn_max_num)
{
	if ((chn_id >= chn_max_num) || (chn_id < 0)) {
		TRACE_VPSS(DBG_ERR, "Grp(%d) Chn(%d) invalid channel ID, range[0, %d].\n",
					grp_id, chn_id, chn_max_num - 1);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	return 0;
}

static inline int check_vpss_grp_created(vpss_grp grp, struct vpss_ctx *ctx)
{
	if (!ctx->grp_ctx[grp] || !ctx->grp_ctx[grp]->is_created) {
		TRACE_VPSS(DBG_ERR, "Grp(%d) isn't created yet.\n", grp);
		return ERR_VPSS_UNEXIST;
	}
	return 0;
}

static inline int check_yuv_param(pixel_format_e fmt, u32 w, u32 h)
{
	if (fmt == PIXEL_FORMAT_YUV_PLANAR_422) {
		if (w & 0x01) {
			TRACE_VPSS(DBG_ERR, "YUV_422 width(%d) should be even.\n", w);
			return ERR_VPSS_ILLEGAL_PARAM;
		}
	} else if ((fmt == PIXEL_FORMAT_YUV_PLANAR_420)
		   || (fmt == PIXEL_FORMAT_NV12)
		   || (fmt == PIXEL_FORMAT_NV21)) {
		if (w & 0x01) {
			TRACE_VPSS(DBG_ERR, "YUV_420 width(%d) should be even.\n", w);
			return ERR_VPSS_ILLEGAL_PARAM;
		}
		if (h & 0x01) {
			TRACE_VPSS(DBG_ERR, "YUV_420 height(%d) should be even.\n", h);
			return ERR_VPSS_ILLEGAL_PARAM;
		}
	}

	return 0;
}

static inline int check_vpss_grp_size(u32 w, u32 h)
{
	if ((w < VPSS_MIN_IMAGE_WIDTH) || (w > VPSS_MAX_IMAGE_WIDTH)) {
		TRACE_VPSS(DBG_ERR, "group width(%d) out of range[%d, %d]\n",
			w, VPSS_MIN_IMAGE_WIDTH, VPSS_MAX_IMAGE_WIDTH);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	if ((h < VPSS_MIN_IMAGE_HEIGHT) || (h > VPSS_MAX_IMAGE_HEIGHT)) {
		TRACE_VPSS(DBG_ERR, "group height(%d) out of range[%d, %d]\n",
			h, VPSS_MIN_IMAGE_HEIGHT, VPSS_MAX_IMAGE_HEIGHT);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	return 0;
}

static inline int check_vpss_grp_fmt(vpss_grp grp, pixel_format_e fmt)
{
	if (!VPSS_GRP_SUPPORT_FMT(fmt)) {
		TRACE_VPSS(DBG_ERR, "Grp(%d) enPixelFormat(%d) unsupported\n"
		, grp, fmt);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	return 0;
}

static inline int check_vpss_chn_size(vpss_chn chn, u8 dev_id, u32 w, u32 h)
{
	if ((w < VPSS_MIN_IMAGE_WIDTH) || (w > VPSS_MAX_IMAGE_WIDTH)) {
		TRACE_VPSS(DBG_ERR, "chn width(%d) out of range[%d, %d]\n",
			w, VPSS_MIN_IMAGE_WIDTH, VPSS_MAX_IMAGE_WIDTH);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	if ((h < VPSS_MIN_IMAGE_HEIGHT) || (h > VPSS_MAX_IMAGE_HEIGHT)) {
		TRACE_VPSS(DBG_ERR, "chn height(%d) out of range[%d, %d]\n",
			h, VPSS_MIN_IMAGE_HEIGHT, VPSS_MAX_IMAGE_HEIGHT);
		return ERR_VPSS_ILLEGAL_PARAM;
	}

	return 0;
}

static inline int check_vpss_chn_fmt(vpss_grp grp, vpss_chn chn, pixel_format_e fmt)
{
	if (!VPSS_CHN_SUPPORT_FMT(fmt)) {
		TRACE_VPSS(DBG_ERR, "Grp(%d) Chn(%d) enPixelFormat(%d) unsupported\n"
		, grp, chn, fmt);
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	return 0;
}

static inline int check_vpss_gdc_fmt(vpss_grp grp, vpss_chn chn, pixel_format_e fmt)
{
	if (!GDC_SUPPORT_FMT(fmt)) {
		TRACE_VPSS(DBG_ERR, "Grp(%d) Chn(%d) invalid PixFormat(%d) for GDC.\n"
		, grp, chn, (fmt));
		return ERR_VPSS_ILLEGAL_PARAM;
	}
	return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* __U_VPSS_CTX_H__ */
