#include "vc_cfg.h"

#ifdef ENABLE_CODA988_ENC

#ifndef PLATFORM_ALIOS
#include <linux/io.h>
#endif
#include "coda9_type_map.h"
#include "cvi_h265_interface.h"
#include "osal.h"
#include "vc_log.h"

/* MO_TBL_SIZE: motion/QP map table size for Coda9 IP */
#define CODA9_MO_TBL_SIZE 256

void coda9_map_init_enc_cfg(const struct init_enc_cfg_s *vc_cfg, cviInitEncConfig *cvi_cfg)
{
	if (!vc_cfg || !cvi_cfg)
		return;

	osal_memset(cvi_cfg, 0, sizeof(cviInitEncConfig));

	cvi_cfg->codec = vc_cfg->codec;
	cvi_cfg->width = vc_cfg->width;
	cvi_cfg->height = vc_cfg->height;
	cvi_cfg->u32Profile = vc_cfg->u32_profile;
	cvi_cfg->h264EntropyEncModeI = vc_cfg->h264_entropy_enc_mode_i;
	cvi_cfg->h264EntropyEncModeP = vc_cfg->h264_entropy_enc_mode_p;
	cvi_cfg->h264EntropyEncModeB = vc_cfg->h264_entropy_enc_mode_b;
	cvi_cfg->h264CabacInitIdc = vc_cfg->h264_cabac_init_idc;
	cvi_cfg->rcMode = vc_cfg->rc_mode;
	cvi_cfg->s32IPQpDelta = vc_cfg->s32_ip_qp_delta;
	cvi_cfg->s32BgQpDelta = vc_cfg->s32_bg_qp_delta;
	cvi_cfg->s32ViQpDelta = vc_cfg->s32_vi_qp_delta;
	cvi_cfg->iqp = vc_cfg->iqp;
	cvi_cfg->pqp = vc_cfg->pqp;
	cvi_cfg->gop = vc_cfg->gop;
	cvi_cfg->virtualIPeriod = vc_cfg->virtual_i_period;
	cvi_cfg->bitrate = vc_cfg->bitrate;
	cvi_cfg->framerate = vc_cfg->framerate;
	cvi_cfg->bVariFpsEn = vc_cfg->b_vari_fps_en;
	cvi_cfg->s32ChangePos = vc_cfg->s32_change_pos;
	cvi_cfg->s32MinStillPercent = vc_cfg->s32_min_still_percent;
	cvi_cfg->u32MaxStillQP = vc_cfg->u32_max_still_qp;
	cvi_cfg->u32MotionSensitivity = vc_cfg->u32_motion_sensitivity;
	cvi_cfg->s32AvbrFrmLostOpen = vc_cfg->s32_avbr_frm_lost_open;
	cvi_cfg->s32AvbrFrmGap = vc_cfg->s32_avbr_frm_gap;
	cvi_cfg->s32AvbrPureStillThr = vc_cfg->s32_avbr_pure_still_thr;
	cvi_cfg->bBgEnhanceEn = vc_cfg->b_bg_enhance_en;
	cvi_cfg->s32BgDeltaQp = vc_cfg->s32_bg_delta_qp;
	cvi_cfg->statTime = vc_cfg->stat_time;
	cvi_cfg->bitstreamBufferSize = vc_cfg->bitstream_buffer_size;
	cvi_cfg->singleLumaBuf = vc_cfg->single_luma_buf;
	cvi_cfg->bSingleEsBuf = vc_cfg->b_single_es_buf;
	cvi_cfg->userDataMaxLength = vc_cfg->user_data_max_len;
	cvi_cfg->decodingRefreshType = vc_cfg->decoding_refresh_type;
	cvi_cfg->initialDelay = vc_cfg->initial_delay;
	cvi_cfg->s32ChnNum = vc_cfg->s32_chn_num;
	cvi_cfg->bEsBufQueueEn = vc_cfg->b_es_buf_queue_en;
	cvi_cfg->maxbitrate = vc_cfg->bitrate; /* vc_cfg lacks separate maxbitrate field */
	cvi_cfg->cbcrInterleave = 1;
	/* vc_drv's shared recon/ref buffer is the common address-remap switch. */
	cvi_cfg->addrRemapEn = !!vc_cfg->rec_ref_shared;
	/* u32_min_qp_delta has no direct coda988 init field - applied via OP_SET_RC_PARAM ioctl */
}

void coda9_map_enc_one_pic_cfg(const struct enc_one_pic_cfg_s *vc_cfg, cviEncOnePicCfg *cvi_cfg)
{
	if (!vc_cfg || !cvi_cfg)
		return;

	osal_memset(cvi_cfg, 0, sizeof(cviEncOnePicCfg));

	cvi_cfg->addrY = vc_cfg->addr_y;
	cvi_cfg->addrCb = vc_cfg->addr_cb;
	cvi_cfg->addrCr = vc_cfg->addr_cr;
	cvi_cfg->phyAddrY = vc_cfg->phy_addr_y;
	cvi_cfg->phyAddrCb = vc_cfg->phy_addr_cb;
	cvi_cfg->phyAddrCr = vc_cfg->phy_addr_cr;
	cvi_cfg->stride = vc_cfg->stride;
	cvi_cfg->cbcrInterleave = vc_cfg->cbcr_interleave;
	cvi_cfg->nv21 = vc_cfg->nv21;
	cvi_cfg->picMotionLevel = vc_cfg->pic_motion_level;
	cvi_cfg->picDciLv = vc_cfg->pic_dci_level;
	cvi_cfg->u64Pts = vc_cfg->u64_pts;
	/* phy_qpmap maps to coda988's picMotionMap (motion/QP map buffer).
	 * coda988 uses a virtual pointer while vc_drv stores the physical address.
	 * map_mode is not directly mapped - coda988 doesn't have an equivalent,
	 * it uses picMotionMap for all map types.
	 * picMotionMapSize is a fixed Coda9 IP constant (MO_TBL_SIZE = 256),
	 * vc_cfg has no explicit size field since the size is always fixed. */
	if (vc_cfg->phy_qpmap) {
		cvi_cfg->picMotionMap = phys_to_virt(vc_cfg->phy_qpmap);
		cvi_cfg->picMotionMapSize = CODA9_MO_TBL_SIZE;
	}
}

void coda9_map_stream_info_to_vc(const cviVEncStreamInfo *cvi_info, struct venc_strm_info_s *vc_info)
{
	if (!cvi_info || !vc_info)
		return;

	osal_memset(vc_info, 0, sizeof(struct venc_strm_info_s));

	/* psp is NOT set here - it's handled in the adapter by creating
	 * a vc_drv queue_s from coda988's stStreamPack entries, since
	 * vid_enc_get_stream() uses queue_get_cnt/dequeue on psp. */
	vc_info->enc_hw_time = cvi_info->encHwTime;
	vc_info->u32_mean_qp = cvi_info->u32MeanQp;
}


int coda9_map_ioctl_op(int raw_op)
{
	switch (raw_op) {
	case H26X_OP_NONE:
		return CVI_H26X_OP_NONE;
	case H26X_OP_SET_RC_PARAM:
		return CVI_H26X_OP_SET_RC_PARAM;
	case H26X_OP_START:
		return CVI_H26X_OP_START;
	case H26X_OP_SET_REQUEST_IDR:
		return CVI_H26X_OP_SET_REQUEST_IDR;
	case H26X_OP_SET_CHN_ATTR:
		return CVI_H26X_OP_SET_CHN_ATTR;
	case H26X_OP_SET_REF_PARAM:
		return CVI_H26X_OP_SET_REF_PARAM;
	case H26X_OP_SET_ROI_PARAM:
		return CVI_H26X_OP_SET_ROI_PARAM;
	case H26X_OP_GET_ROI_PARAM:
		return CVI_H26X_OP_GET_ROI_PARAM;
	case H26X_OP_SET_FRAME_LOST_STRATEGY:
		return CVI_H26X_OP_SET_FRAME_LOST_STRATEGY;
	case H26X_OP_GET_VB_INFO:
		return CVI_H26X_OP_GET_VB_INFO;
	case H26X_OP_SET_VB_BUFFER:
		return CVI_H26X_OP_SET_VB_BUFFER;
	case H26X_OP_SET_USER_DATA:
		return CVI_H26X_OP_SET_USER_DATA;
	case H26X_OP_SET_PREDICT:
		return CVI_H26X_OP_SET_PREDICT;
	case H26X_OP_SET_H264_ENTROPY:
		return CVI_H26X_OP_SET_H264_ENTROPY;
	case H26X_OP_SET_H264_TRANS:
		return CVI_H26X_OP_SET_H264_TRANS;
	case H26X_OP_SET_H265_TRANS:
		return CVI_H26X_OP_SET_H265_TRANS;
	case H26X_OP_REG_VB_BUFFER:
		return CVI_H26X_OP_REG_VB_BUFFER;
	case H26X_OP_SET_IN_PIXEL_FORMAT:
		return CVI_H26X_OP_SET_IN_PIXEL_FORMAT;
	case H26X_OP_GET_CHN_INFO:
		return CVI_H26X_OP_GET_CHN_INFO;
	case H26X_OP_SET_USER_RC_INFO:
		return CVI_H26X_OP_SET_USER_RC_INFO;
	case H26X_OP_SET_SUPER_FRAME:
		return CVI_H26X_OP_SET_SUPER_FRAME;
	case H26X_OP_SET_H264_VUI:
		return CVI_H26X_OP_SET_H264_VUI;
	case H26X_OP_SET_H265_VUI:
		return CVI_H26X_OP_SET_H265_VUI;
	case H26X_OP_SET_FRAME_PARAM:
		return CVI_H26X_OP_SET_FRAME_PARAM;
	case H26X_OP_CALC_FRAME_PARAM:
		return CVI_H26X_OP_CALC_FRAME_PARAM;
	case H26X_OP_SET_SBM_ENABLE:
		return CVI_H26X_OP_SET_SBM_ENABLE;
	case H26X_OP_WAIT_FRAME_DONE:
		return CVI_H26X_OP_WAIT_FRAME_DONE;
	case H26X_OP_SET_H264_SPLIT:
		return CVI_H26X_OP_SET_H264_SPLIT;
	case H26X_OP_SET_H265_SPLIT:
		return CVI_H26X_OP_SET_H265_SPLIT;
	case H26X_OP_SET_H264_DBLK:
		return CVI_H26X_OP_SET_H264_DBLK;
	case H26X_OP_SET_H265_DBLK:
		return CVI_H26X_OP_SET_H265_DBLK;
	case H26X_OP_SET_H264_INTRA_PRED:
		return CVI_H26X_OP_SET_H264_INTRA_PRED;
	case H26X_OP_SET_SBM_SETTING:
		return CVI_H26X_OP_SET_SBM_SETTING;
	case H26X_OP_SET_ENABLE_SVC:
		return CVI_H26X_OP_SET_ENABLE_SVC;
	case H26X_OP_SET_SVC_PARAM:
		return CVI_H26X_OP_SET_SVC_PARAM;
	case H26X_OP_SHOW_REAL_RC_INFO:
		return CVI_H26X_OP_GET_RC_REAL_INFO;
	default:
		return 0;
	}
}

#endif /* ENABLE_CODA988_ENC */
