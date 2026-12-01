#ifndef __CODA9_ENC_ADAPTER_H__
#define __CODA9_ENC_ADAPTER_H__

#include "vc_cfg.h"
#include "enc_interface.h"
#ifndef PLATFORM_ALIOS
#include <linux/mutex.h>
#endif

#ifdef ENABLE_CODA988_ENC
/* struct mutex / mutex_lock / mutex_unlock are provided for AliOS by
 * platform/alios/vc_drv_compat.h (force-included via cflag -include), so we
 * no longer pull in <linux/mutex.h> here. */

/* cviInitEncConfig: coda988 encoder init config. Originated from
 * cvi_h265_interface.h but duplicated here because that header conflicts
 * with vc_cfg.h (redefines RC_MODE, CODEC_TYPE, NAL_TYPE enums).
 * Guarded against double-inclusion from cvi_h265_interface.h. */
#ifndef _cviInitEncConfig_
#define _cviInitEncConfig_
typedef struct _cviInitEncConfig_ {
	int codec;
	int width;
	int height;
	unsigned int u32Profile;
	unsigned int h264EntropyEncModeI;
	unsigned int h264EntropyEncModeP;
	unsigned int h264EntropyEncModeB;
	unsigned int h264CabacInitIdc;
	int rcMode;
	int s32IPQpDelta;
	int s32BgQpDelta;
	int s32ViQpDelta;
	int iqp;
	int pqp;
	int gop;
	int virtualIPeriod;
	int bitrate;
	int framerate;
	int bVariFpsEn;
	int maxbitrate;
	int s32ChangePos;
	int s32MinStillPercent;
	int u32MaxStillQP;
	int u32MotionSensitivity;
	int s32AvbrFrmLostOpen;
	int s32AvbrFrmGap;
	int s32AvbrPureStillThr;
	int bBgEnhanceEn;
	int s32BgDeltaQp;
	int statTime;
	unsigned int bitstreamBufferSize;
	int singleLumaBuf;
	int bSingleEsBuf;
	int userDataMaxLength;
	int decodingRefreshType;
	int initialDelay;
	int s32ChnNum;
	int bEsBufQueueEn;
	int bIsoSendFrmEn;
	int svc_enable;
	int fg_protect_en;
	int fg_dealt_qp;
	int complex_scene_detect_en;
	int complex_scene_low_th;
	int complex_scene_hight_th;
	int middle_min_percent;
	int complex_min_percent;
	int smart_ai_en;
	int cbcrInterleave;
	int addrRemapEn;
	struct jpeg_enc_config_param_s *init_jpeg_cfg;
} cviInitEncConfig;
#endif

/* cviVEncStreamInfo uses coda988-specific types (stStreamPack, CVI_U64,
 * CVI_U32) that cannot be defined here without dragging in the conflicting
 * cvi_h265_interface.h. Stored as a pointer; the .c file includes the full
 * definition via cvi_enc_internal.h and allocates with osal_calloc. */
typedef struct _cviVEncStreamInfo_ cviVEncStreamInfo;
struct coda9_ready_stream;

/* Adapter context: persists coda988 state between get_stream/release_stream.
 * cviVEncReleaseStream() needs the same cviVEncStreamInfo that was filled
 * by cviVEncGetStream(), because the psp pointer refers to internal
 * stStreamPack buffers that the encoder tracks for pack release.
 *
 * cvi_stream_info is heap-allocated because cviVEncStreamInfo's full
 * definition (from cvi_h265_interface.h) conflicts with vc_cfg.h.
 *
 * rotation/mirror are not in cviInitEncConfig but are in TestEncConfig,
 * which is part of stTestEncoder (coda988 internal struct). We store them
 * in the adapter context and inject into TestEncConfig before START ioctl. */
typedef struct coda9_adapter_ctx_s {
	void *cvi_handle;            /* Handle returned by cviVEncOpen() */
	cviInitEncConfig cvi_init_cfg; /* Saved init config for ioctl operations */
	cviVEncStreamInfo *cvi_stream_info; /* Persists stream data for release */
	struct queue_s *vc_stream_queue; /* Translated packs as vc_drv queue_s */
	struct queue_s *ready_stream_queue; /* Completed copied frames */
	struct coda9_ready_stream *delivered_stream; /* Awaiting userspace release */
	unsigned int next_stream_seq; /* Adapter-owned async stream sequence */
	unsigned int sbm_enable;     /* Tracked SBM state for GET_SBM_ENABLE query */
	unsigned int svc_enable;     /* Tracked SVC state for GET_ENABLE_SVC query */
	int rotation_angle;          /* 0/90/180/270 - applied before START */
	int mirror_direction;        /* 0=none, 1=ver, 2=hor, 3=both */
	struct mutex stream_lock;    /* serialize VDI completion and stream ownership */
	struct mutex wait_frame_done_lock; /* reject nested same-channel waits */
	bool bind_mode;              /* vc_drv bind worker owns frame completion */
	bool serial_frame_mode;      /* vc_drv unbind worker owns frame completion */
	bool frame_done_pending;     /* WAIT_FRAME_DONE completed, capture pending */
	bool stream_pending;         /* delivered copied stream awaits ReleaseStream */
	bool delivered_stream_valid;
	bool pld_dump_started;       /* This context owns the current PLD ES dump */
} coda9_adapter_ctx_s;

void coda9_enc_dev_init(void);
void coda9_enc_dev_deinit(void);
void *coda9_enc_dev_open(struct init_enc_cfg_s *init_enc_cfg);
int coda9_enc_dev_close(void *handle);
int coda9_enc_dev_enc_one_pic(void *handle, struct enc_one_pic_cfg_s *pic_cfg, int milli_sec);
int coda9_enc_dev_get_stream(void *handle, struct venc_strm_info_s *stream_info, int milli_sec);
int coda9_enc_dev_release_stream(void *handle, struct st_pack_s *pst_pack, unsigned int packCnt);
int coda9_enc_dev_ioctl(void *handle, int op, void *arg);
int coda9_enc_dev_set_serial_frame_mode(void *handle, bool enable);
bool coda9_enc_dev_has_delivered_stream(void *handle);
int coda9_enc_adapter_capture_ready_stream(void *handle);
int coda9_enc_adapter_suspend(void);
int coda9_enc_adapter_resume(void);
bool coda9_enc_adapter_bitcode_ready(void);

extern const struct venc_dev_api coda9_enc_api;

#endif /* ENABLE_CODA988_ENC */

#endif /* __CODA9_ENC_ADAPTER_H__ */
