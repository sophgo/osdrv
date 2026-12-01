#ifndef __ENC_CTX_H__
#define __ENC_CTX_H__

#include "comm_venc.h"
#include "vc_cfg.h"

typedef struct _venc_jpeg_ctx {
	void *handle;
	struct venc_strm_info_s stream_info;
} venc_jpeg_ctx;

typedef struct _venc_vid_ctx {
	void *p_handle;
	struct venc_strm_info_s stream_info;
	void (*set_Init_cfg_fix_qp)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	void (*set_Init_cfg_cbr)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	void (*set_Init_cfg_vbr)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	void (*set_Init_cfg_avbr)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	void (*set_init_cfg_qp_map)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	void (*set_Init_cfg_ubr)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	void (*set_init_cfg_rc)
	(struct init_enc_cfg_s *p_init_enc_cfg, void *pchnctx);
	int (*map_nalu_type)(venc_pack_s *ppack, int nalu_type);
} venc_vid_ctx;

typedef struct _venc_h264_ctx {
} venc_h264_ctx;

typedef struct _venc_h265_ctx {
} venc_h265_ctx;

typedef struct _venc_enc_ctx_base {
	int x;
	int y;
	int width;
	int height;
	int u32_profile;
	int rc_mode;
	unsigned char b_vari_fps_en;
	uint64_t u64_pts;
	uint64_t u64_enc_hw_time;
	int ps_cnt;
	payload_type_e en_type;
	int (*init)(void *ctx);
	int (*open)(void *handle, void *pchnctx);
	int (*close)(void *ctx);
	int (*enc_one_pic)(void *ctx, const video_frame_info_s *pst_frame,
		int s32_milli_sec);
	int (*get_stream)(void *ctx, venc_stream_s *pst_stream, int s32_milli_sec);
	int (*release_stream)(void *ctx, venc_stream_s *pst_stream);
	int (*ioctl)(void *ctx, int op, void *arg);
} venc_enc_ctx_base;

typedef struct _venc_enc_ctx {
	venc_enc_ctx_base base;
	union {
		venc_jpeg_ctx jpeg;
		struct {
			venc_vid_ctx vid;
			union {
				venc_h264_ctx h264;
				venc_h265_ctx h265;
			};
		};
	} ext;
	const struct venc_dev_api *api;
} venc_enc_ctx;


#define H265_NALU_TYPE_W_RADL 19
#define H265_NALU_TYPE_N_LP 20
#define H264_NALU_TYPE_IDR 5

#ifndef UNREFERENCED_PARAM
#define UNREFERENCED_PARAM(x) ((void)(x))
#endif

#define DEF_IQP 32
#define DEF_PQP 32
#define ENC_TIMEOUT (-2)
#define DEAULT_QP_MAP_BITRATE 6000

#define MAX_VENC_QUEUE_DEPTH 4



int venc_create_enc_ctx(venc_enc_ctx *p_enc_ctx, void *pchnctx);
#if 0
int jpege_init(void);
int jpege_open(void *handle, void *pchnctx);
int jpege_close(void *ctx);
int jpege_enc_one_pic(void *ctx,
				 const video_frame_info_s *pst_frame,
				 int s32_milli_sec);
void setSrcInfo(drv_frame_buf_s *psi, venc_enc_ctx *p_enc_ctx,
			   const video_frame_info_s *pst_frame);
int jpege_get_stream(void *ctx, venc_stream_s *pst_stream,
				int s32_milli_sec);
int jpege_release_stream(void *ctx, venc_stream_s *pst_stream);
int jpege_ioctl(void *ctx, int op, void *arg);

int vidEnc_init(void);
int vidEnc_open(void *handle, void *pchnctx);
int vidEnc_close(void *ctx);
int vidEnc_enc_one_pic(void *ctx,
				  const video_frame_info_s *pst_frame,
				  int s32_milli_sec);
int vidEnc_get_stream(void *ctx, venc_stream_s *pst_stream,
				 int s32_milli_sec);
int vidEnc_release_stream(void *ctx, venc_stream_s *pst_stream);
int vidEnc_ioctl(void *ctx, int op, void *arg);

void h265e_set_Init_cfg_fix_qp(struct init_enc_cfg_s *p_init_enc_cfg,
					  void *pchnctx);
void h265e_set_Init_cfg_cbr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx);
void h265e_set_Init_cfg_vbr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx);
void h265e_set_Init_cfg_avbr(struct init_enc_cfg_s *p_init_enc_cfg,
					 void *pchnctx);
void h265e_set_init_cfg_qp_map(struct init_enc_cfg_s *p_init_enc_cfg,
					  void *pchnctx);
void h265e_set_Init_cfg_ubr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx);
int h265e_map_nalu_type(venc_pack_s *ppack, int nalu_type);


void set_init_cfg_gop(struct init_enc_cfg_s *p_init_enc_cfg,
				 venc_chn_context *p_chn_handle);
void h264e_set_Init_cfg_fix_qp(struct init_enc_cfg_s *p_init_enc_cfg,
					  void *pchnctx);
void h264e_set_Init_cfg_cbr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx);
void h264e_set_Init_cfg_vbr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx);
void h264e_set_Init_cfg_avbr(struct init_enc_cfg_s *p_init_enc_cfg,
					 void *pchnctx);
void h264e_set_Init_cfg_ubr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx);
int h264e_map_nalu_type(venc_pack_s *ppack, int nalu_type);
#endif

#endif
