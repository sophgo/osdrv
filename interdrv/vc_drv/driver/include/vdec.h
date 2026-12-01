#ifndef __VDEC_H__
#define __VDEC_H__

#include "defines.h"
#include "osal.h"
#include "vc_cfg.h"

#define DISPLAY_QUEUE_SIZE 32
#define MAX_VDEC_FRM_NUM 32

#define MAX_DEC_PIC_WIDTH               4096
#define MAX_DEC_PIC_HEIGHT              2304


typedef struct _vdec_dbg_ {
	int start_fn;
	int end_fn;
	int dbg_mask;
	int curr_mask;
	char dbg_dir[DRV_VDEC_STR_LEN];
} vdec_dbg_s;

extern uint32_t vdec_log_lv;

#define DRV_VDEC_FUNC_COND(FLAG, FUNC)			\
	do {                                    \
		if (vdec_log_lv & (FLAG)) {    \
			FUNC;                            \
		}                                    \
	} while (0)

#if CONFIG_LOG
#define vdec_printk(fmt, args...)				\
	do {							\
		osal_printk_auto("%s:%d: " fmt, \
			 __func__, __LINE__, ##args);	\
	} while (0)
#else
#define vdec_printk(fmt, args...) do {} while (0)
#endif

#define DRV_VDEC_PRNT(msg, ...)	\
			pr_info(msg, ##__VA_ARGS__)

#define DRV_VDEC_ERR(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_ERR) \
		vdec_printk("[ERR] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_WARN(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_WARN) \
		vdec_printk("[WARN] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_DISP(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_DISP) \
		vdec_printk("[DISP] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_INFO(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_INFO) \
		vdec_printk("[INFO] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_MEM(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_MEM) \
		vdec_printk("[MEM] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_API(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_API) \
		vdec_printk("[API] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_TRACE(msg, ...)	\
	do {    \
		if (vdec_log_lv & DRV_VDEC_MASK_TRACE) \
		vdec_printk("[TRACE] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define DRV_VDEC_PERF(msg, ...)		\
	do { \
		if (vdec_log_lv & DRV_VDEC_MASK_PERF) \
		vdec_printk("[PERF] %s = %d, "msg, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)

#define DRV_TRACE_VDEC(level, fmt, ...)                                           \
	DRV_TRACE(level, ID_VDEC, "%s:%d:%s(): " fmt, __FILENAME__, __LINE__, __func__, ##__VA_ARGS__)


typedef struct _vdec_chn_context {
	vdec_chn vd_chn;
	uint64_t total_dec_time;
	vdec_chn_attr_s chn_attr;
	vdec_chn_param_s chn_param;
	vdec_chn_status_s st_status;
	video_frame_info_s *video_frame_array;
	unsigned int video_frame_array_num;
	signed char display_queue[DISPLAY_QUEUE_SIZE];
	unsigned int w_idx;
	unsigned int r_idx;
	unsigned int seq_num;
	osal_mutex display_queue_lock;
	osal_mutex status_lock;
	osal_mutex chn_shm_mutex;
	void *p_handle;
	unsigned char b_has_vb_pool;
	vdec_chn_pool_s vb_pool;
	vb_blk vb_blk[MAX_VDEC_FRM_NUM];
	struct buf_info_s frm_array[MAX_VDEC_FRM_NUM];
	unsigned int frm_num;
	unsigned char b_start_recv;
	struct drv_vdec_vb_ctx *p_vb_enc_ctx;

	uint64_t u64_last_send_stream_time_stamp;
	uint64_t u64_last_get_frame_time_stamp;
	unsigned int u32_send_stream_cnt;
	unsigned int u32_get_frame_cnt;
	video_frame_info_s st_video_frame_info;
	vcodec_perf_fps_s st_fps;
	osal_mutex jpd_lock;
} vdec_chn_context;

typedef struct _vdec_context {
	vdec_chn_context * chn_handle[VDEC_MAX_CHN_NUM];
	vdec_mod_param_s g_st_mod_param;
} vdec_context;

#define DRV_VDEC_NO_INPUT -10
#define DRV_VDEC_INPUT_ERR -11

#define VDEC_TIME_BLOCK_MODE (-1)
#define VDEC_RET_TIMEOUT (-2)
#define VDEC_TIME_TRY_MODE (0)
#define VDEC_DEFAULT_MUTEX_MODE VDEC_TIME_BLOCK_MODE

// below should align to cv183x_vcodec.h
#define VPU_MISCDEV_NAME "/dev/vcodec"
#define VCODEC_VENC_SHARE_MEM_SIZE (0x30000) // 192k
#define VCODEC_VDEC_SHARE_MEM_SIZE (0x8000) // 32k
#define VCODEC_SHARE_MEM_SIZE                                                  \
	(VCODEC_VENC_SHARE_MEM_SIZE + VCODEC_VDEC_SHARE_MEM_SIZE)
#ifndef SEC_TO_MS
#define SEC_TO_MS (1000)
#endif
#ifndef ALIGN
#define ALIGN(x, a) (((x) + ((a)-1)) & ~((a)-1))
#endif
#define UNUSED(x) ((void)(x))

#define IF_WANNA_DISABLE_BIND_MODE()                                           \
	((p_vb_enc_ctx->curr_bind_mode == 1) &&                                 \
	 (p_vb_enc_ctx->enable_bind_mode == 0))
#define IF_WANNA_ENABLE_BIND_MODE()                                            \
	((p_vb_enc_ctx->curr_bind_mode == 0) &&                                \
	 (p_vb_enc_ctx->enable_bind_mode == 1))


#endif
