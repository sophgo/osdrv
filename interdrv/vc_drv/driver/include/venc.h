#ifndef __VENC_H__
#define __VENC_H__

#include "defines.h"
#include "comm_venc.h"
#include "vbq.h"
#include "enc_ctx.h"
//#include "jpeg_api.h"
#include "float_point.h"
#include "osal.h"
#include "base_ctx.h"
#include "hal_lite_mmu.h"

#define VENC_MEMSET osal_memset

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a)          (sizeof(a) / sizeof((a)[0]))
#endif

#ifndef BIT
#define BIT(n) (1UL << (n))
#endif

typedef enum _VENC_CHN_STATE_ {
	VENC_CHN_STATE_NONE = 0,
	VENC_CHN_STATE_INIT,
	VENC_CHN_STATE_START_ENC,
	VENC_CHN_STATE_SUSPEND,
	VENC_CHN_STATE_ERR_EXIT,
	VENC_CHN_STATE_STOP_ENC,
} VENC_CHN_STATE;

enum VENC_SBM_STATE_E {
	VENC_SBM_STATE_IDLE = 0,
	VENC_SBM_STATE_FRM_RUN,
	VENC_SBM_STATE_FRM_SKIP,
	VENC_SBM_STATE_CHN_CLOSED,
	VENC_SBM_MAX_STATE
};

typedef struct _venc_frc {
	unsigned char b_frc_enable;
	int src_frame_dur;
	int dst_frame_dur;
	int src_ts;
	int dst_ts;
} venc_frc;

typedef struct _venc_vfps {
	unsigned char vfps_enable;
	int num_frms_in_one_sec;
	uint64_t u64_prev_sec;
	uint64_t u64_stat_time;
} venc_vfps;

typedef struct _venc_vb_ctx_s {
	unsigned char enable_bind_mode;
	unsigned char curr_bind_mode;
	osal_task  *thread;
	struct vb_jobs_t vb_jobs;
	unsigned char pause;
} venc_vb_ctx_s;

enum venc_bound_input_mode {
	VENC_BOUND_NONE = 0,
	VENC_BOUND_SBM,
	VENC_BOUND_FRAME,
};

struct venc_source_route {
	unsigned char running;
	u8 vpss_grp;
	u8 vpss_chn;
	enum venc_bound_input_mode mode;
	s32 venc_chn;
	u32 generation;
};

struct venc_sbm_legacy_owner {
	s32 venc_chn;
	u8 snr_num;
	u64 frm_num;
	u32 generation;
	s32 send_ret;
	u8 active;
	u8 pushed;
	u8 hw_active;
	u8 hw_done;
	u8 vpss_done;
	u8 pos_valid;
	s32 y_pos;
	s32 uv_pos;
};

#define DRV_DEF_VFPFS_STAT_TIME 2
#define MAX_VENC_FRM_NUM 32

typedef struct _venc_chn_vars {
	uint64_t u64_time_send_frame;
	uint64_t u64_time_send_frame_us;
	uint64_t u64_last_get_strm_ts;
	uint64_t u64_last_send_frm_ts;
	uint64_t curr_pts;
	uint64_t total_time;
	int frame_idx;
	int s32_recv_pic_num;
	int bind_event_fd;
	venc_frc frc;
	venc_vfps vfps;
	venc_stream_s st_stream;
	venc_jpeg_param_s st_jpeg_param;
	venc_mjpeg_param_s st_mjpeg_param;
	venc_chn_param_s st_chn_param;
	venc_chn_status_s chn_status;
	venc_cu_prediction_s cu_prediction;
	venc_frame_param_s frame_param;
	VENC_CHN_STATE chn_state;
	user_rc_info_s st_user_rc_info;
	venc_superframe_cfg_s st_super_frm_param;
	unsigned char b_attr_change;
	venc_framelost_s frame_lost;
	unsigned char b_has_vb_pool;
	venc_chn_pool_s vbpool;
	vb_blk vb_blk[VB_COMM_POOL_MAX_CNT];
	struct buf_info_s frm_array[MAX_VENC_FRM_NUM];
	unsigned int frm_num;
	unsigned int send_frm_cnt;
	uint64_t total_frm_send;
	unsigned long get_strm_cnt;
	uint64_t total_strm_get;
	int bind_mode_get_strm_ret;
	unsigned int first_pixel_format;
	unsigned char b_send_first_frm;
	unsigned int stride[3];
	video_frame_info_s st_frm_info;
	venc_roi_attr_s st_roi_attr[8];
	vcodec_perf_fps_s st_fps;
} venc_chn_vars;

typedef struct _venc_chn_context {
	venc_chn ve_chn;
	venc_chn_attr_s *p_chn_attr;
	venc_rc_param_s rc_param;
	venc_ref_param_s ref_param;
	venc_framelost_s frame_lost;
	venc_h264_entropy_s h264_entropy;
	venc_h264_trans_s h264_trans;
	venc_h265_trans_s h265_trans;
	venc_h265_pu_s    h265_pred_unit;
	venc_h264_slice_split_s h264_split;
	venc_h265_slice_split_s h265_split;
	union {
		venc_h264_vui_s h264_vui;
		venc_h265_vui_s h265_vui;
	};
	venc_h264_intra_pred_s h264_intra_pred;
	venc_enc_ctx enc_ctx;
	venc_chn_vars *p_chn_vars;
	venc_vb_ctx_s *p_vb_enc_ctx;
	osal_mutex chn_mutex;
	osal_mutex chn_shm_mutex;
	enum VENC_SBM_STATE_E sbm_state;
	unsigned char b_sb_skip_frm;
	unsigned int jpg_frm_skip_cnt;
	struct venc_sbm_setting_s st_sbm_setting;
	video_frame_info_s st_video_frame_info;
	unsigned char chn_enable;
	union {
		venc_h264_dblk_s h264_dblk;
		venc_h265_dblk_s h265_dblk;
	};
	venc_h265_sao_s h265_sao;
	venc_svc_param_s svc_param;
	venc_hierarchical_qp_s st_hierarchical_qp;
	venc_debreatheffect_s st_debreath_effect;
	unsigned int svc_enable;
	osal_wait wait_queue;
	osal_wait wait_frm_done;
	unsigned int is_encoding;
	/* Deferred backends keep one completed stream until ReleaseStream. */
	unsigned int bind_stream_pending;
	vb_blk cur_blk;
	unsigned int isr_cb_mode;
	unsigned int unbind_hw_locked;
} venc_chn_context;

typedef struct _venc_sbm_context {
	unsigned int sbm_num;
	venc_chn curr_sbm_chn;
	struct cb_sbm_chn_info_s st_sbm_info;
	venc_chn pending_sbm_chn;
	u8 pending_snr_num;
	u64 pending_frm_num;
	u32 pending_generation;
	u8 sbm_start_pending;
	u8 sbm_start_ready;
	osal_mutex sbm_mutex;
	osal_spinlock sbm_spin;
	osal_task *p_sbm_enc_thread;
	unsigned int sbm_exit;
	void *sbm_info;
	struct venc_sbm_setting_s *cur_sbm_seting;
	int jpeg_en;
	uint8_t y_pos;
	uint8_t uv_pos;
	uint8_t need_reset;
	uint8_t sbm_clk_en;
	/* PM suspend handshake: suspend asks the worker to pause
	 * (sbm_pause_atomic=1); the worker acks once it is out of the hardware
	 * path (sbm_paused_atomic=1). resume clears both and wakes the worker.
	 * Atomics so the worker can poll them without holding the SBM mutex. */
	osal_atomic sbm_pause_atomic;
	osal_atomic sbm_paused_atomic;
	osal_wait sbm_pause_wait;
} venc_sbm_context;

typedef struct _chan_info {
	struct osal_list_head list;
	u32 chan_id;
	u32 priority;
} chan_info_s;

typedef struct _venc_fbm_context {
	osal_mutex fbm_mutex;
	osal_task *p_fbm_thread;
	struct osal_list_head chn_list;
	osal_wait  vb_wait;
	unsigned int fbm_exit;
} venc_fbm_context;

typedef struct _DRV_VENC_MODPARAM_S {
	venc_mod_venc_s st_venc_mod_param;
	venc_mod_h264e_s st_h264e_mod_param;
	venc_mod_h265e_s st_h265e_mod_param;
	venc_mod_jpege_s st_jpege_mod_param;
	venc_mod_rc_s st_rc_mod_param;
} drv_venc_param_mod_s;

typedef struct _venc_context {
	venc_chn_context *chn_handle[VENC_MAX_CHN_NUM];
	unsigned int chn_status[VENC_MAX_CHN_NUM];
	drv_venc_param_mod_s mod_param;
	venc_sbm_context sbm_context;
	venc_fbm_context fbm_context;
	osal_mutex route_mutex;
	osal_mutex stop_mutex;
	struct venc_source_route route_table[VENC_MAX_CHN_NUM];
	struct venc_sbm_legacy_owner sbm_owner;
	struct venc_sbm_legacy_owner sbm_last_submit;
	u8 sbm_last_submit_valid;
	s32 active_sbm_chn;
	u32 route_generation;
} venc_context;

venc_chn_context *get_chn_handle(venc_chn ve_chn);
drv_venc_param_mod_s *get_param_mod_ctx(void);
void *get_chns_ctx(void);

#define Q_TABLE_MAX 99
#define Q_TABLE_CUSTOM 50
#define Q_TABLE_MIN 1
#define Q_TABLE_DEFAULT 1 // 0 = backward compatible
#define SRC_FRAMERATE_DEF 30
#define SRC_FRAMERATE_MAX 240
#define SRC_FRAMERATE_MIN 1
#define DEST_FRAMERATE_DEF 30
#define DEST_FRAMERATE_MAX 60
#define DEST_FRAMERATE_MIN 1
#define DRV_VENC_NO_INPUT -10
#define DRV_VENC_INPUT_ERR -11
#define DUMP_YUV "dump_src.yuv"
#define DUMP_BS "dump_bs.bin"
#ifndef SEC_TO_MS
#define SEC_TO_MS 1000
#endif
#define USERDATA_MAX_DEFAULT 1024
#define USERDATA_MAX_LIMIT 65536
#define DEFAULT_NO_INPUTDATA_TIMEOUT_SEC (5)
#define BYPASS_SB_MODE (0)
#define ONLY_SEC_JPG (0)
#define CLK_ENABLE_REG_2_BASE (0x03002008)
#define VC_FAB_REG_9_BASE (0xb030024)

// below should align to cv183x_vcodec.h
#define VPU_MISCDEV_NAME "/dev/vcodec"
#define VCODEC_VENC_SHARE_MEM_SIZE (0x30000) // 192k
#define VCODEC_VDEC_SHARE_MEM_SIZE (0x8000) // 32k
#define VCODEC_SHARE_MEM_SIZE                                                  \
	(VCODEC_VENC_SHARE_MEM_SIZE + VCODEC_VDEC_SHARE_MEM_SIZE)

#define MIN(a, b) (((a) < (b)) ? (a) : (b))

#define FRC_TIME_SCALE 0xFFF0
#if SOFT_FLOAT
#define FLOAT_VAL_FRC_TIME_SCALE (0x477ff000)
#else
#define FLOAT_VAL_FRC_TIME_SCALE (FRC_TIME_SCALE)
#endif
#define FRC_TIME_OVERFLOW_OFFSET 0x40000000


#define SET_DEFAULT_RC_PARAM(RC)                                        \
	do {                                                                \
		(RC)->u32_max_iprop = DRV_H26X_MAX_I_PROP_DEFAULT;               \
		(RC)->u32_min_iprop = DRV_H26X_MIN_I_PROP_DEFAULT;               \
		(RC)->u32_max_iqp = DEF_264_MAXIQP;                              \
		(RC)->u32_min_iqp = DEF_264_MINIQP;                              \
		(RC)->u32_max_qp = DEF_264_MAXQP;                                \
		(RC)->u32_min_qp = DEF_264_MINQP;                                \
	} while (0)

#define SET_COMMON_RC_PARAM(DEST, SRC)                                 \
	do {                                                               \
		(DEST)->u32_max_iprop = (SRC)->u32_max_iprop;                      \
		(DEST)->u32_min_iprop = (SRC)->u32_min_iprop;                      \
		(DEST)->u32_max_iqp = (SRC)->u32_max_iqp;                          \
		(DEST)->u32_min_iqp = (SRC)->u32_min_iqp;                          \
		(DEST)->u32_max_qp = (SRC)->u32_max_qp;                            \
		(DEST)->u32_min_qp = (SRC)->u32_min_qp;                            \
		(DEST)->s32_max_re_encode_times = (SRC)->s32_max_re_encode_times;      \
	} while (0)

#if 0
#define IF_WANNA_DISABLE_BIND_MODE()                                           \
	((p_vb_enc_ctx->curr_bind_mode == 1) &&                                 \
	 (p_vb_enc_ctx->enable_bind_mode == 0))
#define IF_WANNA_ENABLE_BIND_MODE()                                            \
	((p_vb_enc_ctx->curr_bind_mode == 0) &&                                \
	 (p_vb_enc_ctx->enable_bind_mode == 1))
#endif

#define SENCE_SIMPLE_TH 256
#define SENCE_CPLX_TH 318

#define SENCE_MIDDLE_MIN_PERCENT 50
#define SENCE_CPLX_MIN_PERCENT 80
#endif
