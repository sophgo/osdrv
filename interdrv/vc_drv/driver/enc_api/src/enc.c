// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "enc_interface.h"
#include "vc_log.h"
#include "enc_impl.h"
#include "vc_enc_debug.h"
#include "osal.h"
#include "hal_lite_mmu.h"
#include "vc_enc_ref.h"
#include "vc_common.h"
#include "vc_rc.h"

unsigned int vc_enc_debug;
/* venc_codec_debug is owned by venc.c (always compiled); reference it here. */
extern unsigned int venc_codec_debug;
#ifndef UNREFERENCED_PARAM
#define UNREFERENCED_PARAM(x) ((void)(x))
#endif
#define CODEC_DBUEG_MASK_VENC     0x0001
#define CODEC_DBUEG_MASK_RC       0x0002
#define CODEC_DBUEG_MASK_MMU      0x0004
#define CODEC_DBUEG_MASK_H264     0x0008
#define CODEC_DBUEG_MASK_H265     0x00010
#define CODEC_DBUEG_MASK_HAL_H264 0x0020
#define CODEC_DBUEG_MASK_HAL_H265 0x0040
#define CODEC_DBUEG_MASK_RING     0x0080

extern unsigned int lite_mmu_debug;
extern unsigned int rc_debug;
/* h264e/h265e debug symbols are provided by the BKE h264/h265 video codec
 * units, which are excluded from the codec dispatch (see ENABLE_BKE_H264X_ENC).
 * Guard them so a JPEG-only link does not pick up undefined references. */
#ifdef ENABLE_BKE_H264X_ENC
extern unsigned int hal_h265e_debug;
extern unsigned int hal_h264e_debug;
extern unsigned int h265e_debug;
extern unsigned int h264e_debug;
#endif
extern unsigned int ring_buf_debug;
extern unsigned int vc_enc_debug;

static void get_venc_codec_debug(void) {
	int val = venc_codec_debug >> 16;

	if (venc_codec_debug & CODEC_DBUEG_MASK_VENC)
		vc_enc_debug = val;
	if (venc_codec_debug & CODEC_DBUEG_MASK_RC)
		rc_debug = val;
	if (venc_codec_debug & CODEC_DBUEG_MASK_MMU)
		lite_mmu_debug = val;
#ifdef ENABLE_BKE_H264X_ENC
	if (venc_codec_debug & CODEC_DBUEG_MASK_H264)
		h264e_debug = val;
	if (venc_codec_debug & CODEC_DBUEG_MASK_H265)
		h265e_debug = val;
	if (venc_codec_debug & CODEC_DBUEG_MASK_HAL_H264)
		hal_h264e_debug = val;
	if (venc_codec_debug & CODEC_DBUEG_MASK_HAL_H265)
		hal_h265e_debug = val;
#endif
	if (venc_codec_debug & CODEC_DBUEG_MASK_RING)
		ring_buf_debug = val;
}

static void *venc_open(struct init_enc_cfg_s *init_enc_cfg)
{
	struct vc_enc_inst_s *enc_inst = NULL;
	enum vc_ret_e ret = VC_OK;

	enc_dbg_func("\n");
	get_venc_codec_debug();
	ret = vc_enc_init(&enc_inst, init_enc_cfg);
	if (ret) {
		vc_err("open venc fail\n");
		return NULL;
	}
	return enc_inst;
}

static int venc_close(void *handle)
{
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)handle;

	enc_dbg_func("\n");
	vc_enc_deinit(enc_inst);
	return VC_OK;
}
#define ES_BUF_WAIT_TIMEOUT_DELAY 2000
int es_buf_wait_condition(const void *param)
{
	int condition;
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)param;

	condition = osal_atomic_read(&enc_inst->es_buf_invalid);
	return (!condition);
}
static int venc_enc_one_pic(void *handle, struct enc_one_pic_cfg_s *pic_cfg, int milli_sec)
{
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)handle;
	int ret = 1;

	enc_dbg_func("\n");
	if (!enc_inst) {
		vc_err("enc_one_pic with NULL handle\n");
		return VC_ERROR_DROP_FRAME;
	}
	enc_inst->send_frame_count++;

	if (enc_inst->single_es_buf)
		ret = osal_wait_timeout_interruptible(&enc_inst->es_buf_wait,
				 es_buf_wait_condition,
				 enc_inst,
				 ES_BUF_WAIT_TIMEOUT_DELAY);
	if (ret)
		ret = vc_enc_oneframe(enc_inst, pic_cfg, NULL);
	else
		vc_err("single_es_buf wait usr release timeout\n");

	if (ret == VC_DROP_FRAM) {
		enc_inst->drop_yuv_cnt++;
		ret = VC_ERROR_DROP_FRAME;
	}

	return ret;
}
#define STREAM_WAIT_TIMEOUT_DELAY 2000
int strm_wait_condition(const void *param)
{
	int condition;
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)param;

	condition = queue_get_cnt(enc_inst->internal_que) || enc_inst->strm_end;
	return (condition > 0);
}

static int venc_get_stream(void *handle, struct venc_strm_info_s *stream_info, int milli_sec)
{
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)handle;
	int ret = 0;
	int i = 0;
	struct stream_pack_s *pk;

	if (!stream_info->psp)
		stream_info->psp = enc_inst->stream_que;

	if (!milli_sec)
		milli_sec = STREAM_WAIT_TIMEOUT_DELAY;

	if (milli_sec < 0) {
		ret = osal_wait_interruptible(&enc_inst->stream_wait,
				 strm_wait_condition,
				 enc_inst);
		if (!ret)
			ret = 1;
	} else
		ret = osal_wait_timeout_interruptible(&enc_inst->stream_wait,
				 strm_wait_condition,
				 enc_inst, milli_sec);

	if (ret > 0)
		stream_info->psp = enc_inst->stream_que;
	else {
		stream_info->psp = NULL;
		ret = OSAL_ETIME;
		goto fail;
	}
	ret = osal_mutex_lock(&enc_inst->stream_lock);
	if (ret)
		vc_err("Failed to acquire mutex\n");
	pk = (struct stream_pack_s *)queue_dequeue(enc_inst->internal_que);
	if (!pk) {
		vc_err("get NULL stream pack\n");
		ret = OSAL_ETIME;
		osal_mutex_unlock(&enc_inst->stream_lock);
		return ret;
	}
	for (i = 0; i < pk->total_packs; i++) {
		queue_enqueue((struct queue_s *)stream_info->psp, &pk->pack[i]);
	}
	osal_mutex_unlock(&enc_inst->stream_lock);
fail:
	return ret;
}

static int venc_release_stream(void *handle, struct st_pack_s *pst_pack, unsigned int packCnt)
{
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)handle;
	int ret = 0;
	struct st_pack_s *pack;
	int idx;

	if (enc_inst->single_es_buf) {
		osal_atomic_dec_return(&enc_inst->es_buf_invalid);
		osal_wait_wakeup(&enc_inst->es_buf_wait);
	}
	enc_dbg_func("\n");
	ret = osal_mutex_lock(&enc_inst->stream_lock);
	if (ret)
		vc_err("Failed to acquire mutex\n");

	for (idx = 0; idx < packCnt; idx++) {
		pack = &pst_pack[idx];

		if (enc_inst->ring_buf_en && pack->nal_type < NAL_SPS) {
			vc_enc_release_pack(enc_inst, pack->u64_phy_addr);
			pack->u64_phy_addr = 0;
		}
	}
	osal_mutex_unlock(&enc_inst->stream_lock);
	return VC_OK;
}

static int venc_start(struct vc_enc_inst_s *enc_inst, void *arg)
{
	enum vc_ret_e ret = VC_OK;

	enc_dbg_func("\n");
	ret = vc_enc_start(enc_inst);
	return ret;
}

static int venc_request_idr(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;

	//UNREFERENCED_PARAMETER(arg);

	enc_dbg_func("\n");

	//ctx->idr_request = 1;
	vc_enc_cmd(enc_inst, ENC_SET_IDR_FRAME, NULL);
	return ret;
}

static int venc_encode_user_data(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct user_data_s *src = (struct user_data_s *)arg;

	enc_dbg_func("\n");

	if (src == NULL || src->user_data == NULL || src->len == 0) {
		vc_err("no user data\n");
		return VC_ERR_ENC_USER_DATA;
	}
	return vc_enc_cmd(enc_inst, ENC_INSRT_USERDATA, (void *)src);
}

static int venc_set_h264_entropy(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct h264_entropy_s *entropy = &enc_inst->cfg.codec.h264.h264_entropy;
	struct h264_entropy_s *src = (struct h264_entropy_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;

	enc_dbg_func("\n");
	if (src == NULL) {
		vc_err("no h264 entropy data\n");
		return VC_ERR_ENC_H264_ENTROPY;
	}

	osal_memcpy(entropy, src, sizeof(struct h264_entropy_s));
	enc_inst->cfg.codec.change |=  VC_ENC_H264_CFG_CHANGE_ENTROPY;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h264_trans(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct h264_trans_s *trans = &enc_inst->cfg.codec.h264.h264_trans;
	struct h264_trans_s *src = (struct h264_trans_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;

	enc_dbg_func("\n");
	if (src == NULL) {
		vc_err("no h264 trans data\n");
		return VC_ERR_ENC_H264_TRANS;
	}
	osal_memcpy(trans, src, sizeof(struct h264_trans_s));
	enc_inst->cfg.codec.change |= VC_ENC_H264_CFG_CHANGE_TRANS_8x8 |
								VC_ENC_H264_CFG_CHANGE_CHROMA_QP |
								VC_ENC_H264_CFG_CHANGE_SCALING_LIST;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h265_trans(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct h265_trans_s *trans = &enc_inst->cfg.codec.h265.h265_trans;
	struct h265_trans_s *src = (struct h265_trans_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;

	enc_dbg_func("\n");
	if (src == NULL) {
		vc_err("no h265 trans data\n");
		return VC_ERR_ENC_H265_TRANS;
	}

	osal_memcpy(trans, src, sizeof(struct h265_trans_s));
	enc_inst->cfg.codec.change |= VC_ENC_H265_CFG_CHANGE_TRANS;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h264_vui(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct h264_vui_s *vui = &enc_inst->cfg.codec.h264.h264_vui;
	struct h264_vui_s *src = (struct h264_vui_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;

	enc_dbg_func("\n");
	if (src == NULL) {
		vc_err("no h264 vui data\n");
		return VC_ERR_ENC_H264_VUI;
	}

	osal_memcpy(vui, src, sizeof(struct h264_vui_s));
	enc_inst->cfg.codec.change |= VC_ENC_H264_CFG_CHANGE_VUI;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h265_vui(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct h265_vui_s *vui = &enc_inst->cfg.codec.h265.h265_vui;
	struct h265_vui_s *src = (struct h265_vui_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;

	enc_dbg_func("\n");

	if (src == NULL) {
		vc_err("no h265 vui data\n");
		return VC_ERR_ENC_H265_VUI;
	}

	osal_memcpy(vui, src, sizeof(struct h265_vui_s));
	enc_inst->cfg.codec.change |= VC_ENC_H265_CFG_CHANGE_VUI;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_rc(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct rc_param_s *rc_param = (struct rc_param_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct vc_enc_rc_cfg_s *rc = &cfg->rc;
	struct vc_enc_hw_cfg_s *hw_cfg = &enc_inst->cfg.hw;
	int ret = 0;

	enc_dbg_func("\n");

	rc->row_qp_delta = rc_param->u32_row_qp_delta;
	rc->first_frmstart_qp = rc_param->first_frm_start_qp;
	//pRc->initial_delay = prcp->s32_initial_delay;
	//pRc->u32_thrd_lv = prcp->u32_thrd_lv;
	enc_dbg_cfg("first_frm_start_qp = %d\n", rc->first_frmstart_qp);

	rc->change_pos = rc_param->s32_change_pos;
	rc->bg_enhance_en = rc_param->b_bg_enhance_en;
	rc->bg_delta_qp = rc_param->s32_bg_delta_qp;
	enc_dbg_cfg("s32_change_pos = %d, b_bg_enhance_en = %d, s32_bg_delta_qp = %d\n",
		   rc_param->s32_change_pos, rc->bg_enhance_en, rc->bg_delta_qp);

	rc->max_i_prop = rc_param->u32_max_iprop;
	rc->min_i_prop = rc_param->u32_min_iprop;
	rc->max_re_encode_times = rc_param->s32_max_re_encode_times;
	enc_dbg_cfg("u32_max_iprop = %d, u32_min_iprop = %d, s32_max_re_encode_times = %d\n",
		rc->max_i_prop, rc->max_i_prop, rc->max_re_encode_times);

	rc->max_qp = rc_param->u32_max_qp;
	rc->max_i_qp = rc_param->u32_max_iqp;
	rc->min_qp = rc_param->u32_min_qp;
	rc->min_i_qp = rc_param->u32_min_iqp;
	enc_dbg_cfg("u32_max_qp = %d, u32_max_iqp = %d, u32_min_qp = %d, u32_min_iqp = %d\n",
		rc->max_qp, rc->max_i_qp, rc->min_qp, rc->min_i_qp);

	rc->min_still_percent = rc_param->s32_min_still_percent;
	rc->max_still_qp = rc_param->u32_max_still_qp;
	rc->motion_sensitivity = rc_param->u32_motion_sensitivity;
	enc_dbg_cfg("StillPercent = %d, StillQP = %d, MotionSensitivity = %d\n",
		   rc_param->s32_min_still_percent, rc_param->u32_max_still_qp,
		   rc_param->u32_motion_sensitivity);

	rc->avbr_frm_lost_open = rc_param->s32_avbr_frm_lost_open;
	rc->avbr_frm_gap = rc_param->s32_avbr_frm_gap;
	rc->avbr_pure_still_thr = rc_param->s32_avbr_pure_still_thr;
	enc_dbg_cfg("FrmLostOpen = %d, FrmGap = %d, PureStillThr = %d\n",
		   rc->avbr_frm_lost_open, rc->avbr_frm_gap, rc->avbr_pure_still_thr);

	rc->min_qfactor = rc_param->u32_min_qfactor;
	rc->max_qfactor = rc_param->u32_max_qfactor;
	rc->change |= VC_ENC_RC_CFG_CHANGE_ALL;
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);

	osal_memcpy(hw_cfg->tc_thrd_i, rc_param->tc_thrd_i, TC_LUT_SIZE * sizeof(int32_t));
	osal_memcpy(hw_cfg->tc_thrd_p, rc_param->tc_thrd_p, TC_LUT_SIZE * sizeof(int32_t));

	if (rc_param->u32_thrd_lv == 1) {
		hw_cfg->tcqp_tune_en = 1;
		hw_cfg->lum_qp_tune_en = 0;
	} else if (rc_param->u32_thrd_lv == 2) {
		hw_cfg->tcqp_tune_en = 1;
		hw_cfg->lum_qp_tune_en = 1;
	} else {
		hw_cfg->tcqp_tune_en = 0;
		hw_cfg->lum_qp_tune_en = 0;
	}
	if (rc_param->u32_row_qp_delta) {
		hw_cfg->qp_delta_row = rc_param->u32_row_qp_delta;
		hw_cfg->change |= VC_ENC_HW_CFG_CHANGE_QP_ROW;
	}
	vc_log("u32_thrd_lv = %d, tcqp_tune_en = %d, lum_qp_tune_en = %d\n",
			 rc_param->u32_thrd_lv, hw_cfg->tcqp_tune_en, hw_cfg->lum_qp_tune_en);
	hw_cfg->change |= VC_ENC_HW_CFG_CHANGE_TC_QP_EN;
	hw_cfg->change |= VC_ENC_HW_CFG_CHANGE_LUMA_QP_EN;
	hw_cfg->change |= VC_ENC_HW_CFG_CHANGE_AQ_THRD_I;
	hw_cfg->change |= VC_ENC_HW_CFG_CHANGE_AQ_THRD_P;
	vc_enc_cmd(enc_inst, ENC_SET_HW_PARAM_CFG, &enc_inst->cfg.hw);
	return ret;
}

static int venc_set_ref(struct vc_enc_inst_s *enc_inst, void *arg)
{
	//unsigned int *tempLayer = (unsigned int *)arg;
	int ret = 0;

	enc_dbg_func("\n");
	//enc_inst->cfg.tempLayer = *tempLayer;
	ret = vc_enc_cmd(enc_inst, ENC_SET_REF_CFG, arg);
	return ret;
}

static int venc_set_pred(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct cu_prediction_s  *cu_pred = (struct cu_prediction_s *)arg;

	enc_dbg_func("\n");
	vc_log("pred_mode_en = %d\n", cu_pred->pred_mode_en);
	cfg->hw.cu_ctrl.cu_ctrl_vaild = cu_pred->pred_mode_en;
	cfg->hw.cu_ctrl.intra32_cost = cu_pred->u32_intra32_cost;
	cfg->hw.cu_ctrl.intra16_cost = cu_pred->u32_intra16_cost;
	cfg->hw.cu_ctrl.intra8_cost = cu_pred->u32_intra8_cost;

	cfg->hw.cu_ctrl.inter32_cost = cu_pred->u32_inter32_cost;
	cfg->hw.cu_ctrl.inter16_cost = cu_pred->u32_inter16_cost;
	cfg->hw.cu_ctrl.inter8_cost = cu_pred->u32_inter8_cost;
	cfg->hw.change |= VC_ENC_HW_CFG_CHANGE_CU_CTRL;
	vc_enc_cmd(enc_inst, ENC_SET_HW_PARAM_CFG, &enc_inst->cfg.hw);
	return 0;
}

static int venc_set_roi(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct roi_param_s *roi_param = (struct roi_param_s *)arg;
	int ret = 0;
	int index = roi_param->roi_index;

	if (index >= 8 || index < 0) {
		vc_err("Set ROI index = %d\n", index);
		return -1;
	}
	enc_dbg_func("\n");

	enc_dbg_cfg("VEncSetRoi [%d]enable %d, qp mode %d, qp %d\n", index,
			 roi_param->roi_enable_flag, roi_param->is_absolute_qp, roi_param->roi_qp);
	enc_dbg_cfg("VEncSetRoi [%d]X:%d,Y:%d,W:%d,H:%d\n", index,
			 roi_param->roi_rect_x, roi_param->roi_rect_y,
			 roi_param->roi_rect_width, roi_param->roi_rect_height);
	vc_enc_cmd(enc_inst, ENC_SET_ROI_CFG, roi_param);
	return ret;
}

static int venc_get_roi(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct roi_param_s *roi_param = (struct roi_param_s *)arg;
	int ret = 0;
	int index = roi_param->roi_index;
	const struct enc_roi_cfg_s *roi_cfg = NULL;

	if (index >= 8 || index < 0) {
		vc_err("Get ROI index = %d\n", index);
		return -1;
	}

	enc_dbg_func("\n");

	roi_cfg = &enc_inst->impl_cfg.cvi_roi[index];
	roi_param->roi_enable_flag = roi_cfg->roi_enable;
	roi_param->is_absolute_qp = roi_cfg->roi_qp_mode;
	roi_param->roi_qp = roi_cfg->roi_qp;
	roi_param->roi_rect_x = roi_cfg->roi_rect_x;
	roi_param->roi_rect_y = roi_cfg->roi_rect_y;
	roi_param->roi_rect_width = roi_cfg->roi_rect_width;
	roi_param->roi_rect_height = roi_cfg->roi_rect_height;
	return ret;
}

static int venc_set_chn_attr(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vid_chn_attr_s *chn_attr = (struct vid_chn_attr_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	int ret = 0;
	unsigned int sec = 0;
	unsigned int frm = 0;

	enc_dbg_func("\n");

	cfg->rc.bitrate = chn_attr->u32_bit_rate;
	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_BPS;
	sec = chn_attr->fr32_dst_frame_rate >> 16;
	frm = chn_attr->fr32_dst_frame_rate & 0xFFFF;

	if (sec == 0)
		cfg->rc.frame_rate = frm;
	else
		cfg->rc.frame_rate = ((sec - 1) << 16) + frm;

	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_FPS_OUT;
	enc_dbg_func("\n");
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);

	return ret;
}

static int venc_set_frame_lost(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct frame_lost_s *p_lost_param = (struct frame_lost_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	int ret = 0;


	enc_dbg_func("\n");
	osal_memcpy(&cfg->rc.frame_lost, p_lost_param, sizeof(struct frame_lost_s));
	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_DROP_FRM;

	enc_dbg_cfg("frmLostOpen = %d\n", cfg->rc.frame_lost.frm_lost_open);
	enc_dbg_cfg("frameSkipBufThr = %d\n", cfg->rc.frame_lost.frm_lost_bps_thr);
	enc_dbg_cfg("encFrmGaps = %d\n", cfg->rc.frame_lost.enc_frm_gaps);
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);
	return ret;
}

static int venc_set_super_frame(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct super_frame_s *p_super_param = (struct super_frame_s *)arg;
	int ret = 0;

	enc_dbg_func("\n");

	osal_memcpy(&cfg->rc.supr_frm, p_super_param, sizeof(struct super_frame_s));
	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_SUPER_FRM;

	enc_dbg_cfg("super_frm_mode_en = %d, IFrmBitsThr = %d, PFrmBitsThr = %d\n",
		   cfg->rc.supr_frm.super_frm_mode_en,
		   cfg->rc.supr_frm.super_ifrm_bits_thr,
		   cfg->rc.supr_frm.super_pfrm_bits_thr);
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);
	return ret;
}

static int venc_set_hierarchical_qp(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct hierarchical_qp_s *p_hierarchical_param = (struct hierarchical_qp_s *)arg;
	int ret = 0;

	enc_dbg_func("\n");

	osal_memcpy(&cfg->rc.hierarchical_qp, p_hierarchical_param,
		sizeof(struct hierarchical_qp_s));
	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_HIER_QP;
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);
	return ret;
}

static int venc_get_vb_info(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;
	int total_size = 0, y_size = 0, uv_size = 0;
	int dpb_size = 0;
	struct vb_venc_buf_cfg_s *vb_buf_cfg = (struct vb_venc_buf_cfg_s *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct EncRefInfo *ref_info = enc_ref_cfg_get_dpb_info(enc_inst->impl_cfg.ref_cfg);

	dpb_size = ref_info->dpb_size + 1;
	y_size = VC_ALIGN(cfg->prep.width, 64) * VC_ALIGN(cfg->prep.height, 64);
	y_size = VC_ALIGN(y_size, 1024);
	uv_size =  VC_ALIGN(cfg->prep.width, 64) * VC_ALIGN(cfg->prep.height / 2, 64);
	uv_size = VC_ALIGN(uv_size, 1024);
	total_size = y_size + uv_size;

	if (cfg->hw.rec_ref_shared_en) {
		total_size += AR_DEFAULT_EXTRA_LINE * VC_ALIGN(cfg->prep.width, 64);
		dpb_size -= 1;
	}
	vb_buf_cfg->vb_get_frm_buf_size = total_size;
	vb_buf_cfg->vb_get_frm_buf_cnt = dpb_size;

	enc_dbg_func("\n");
	return ret;
}
static int venc_set_vb_buffer(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;
	struct vb_venc_buf_cfg_s *vb_buf_cfg = (struct vb_venc_buf_cfg_s *)arg;

	osal_memcpy(&enc_inst->vb_venc_buf, vb_buf_cfg, sizeof(struct vb_venc_buf_cfg_s));
	enc_inst->cfg.hw.p_vb_venc_buf = &enc_inst->vb_venc_buf;
	enc_inst->cfg.hw.change |= VC_ENC_HW_CFG_CHANGE_ATTACH_VB_BUF;
	vc_enc_cmd(enc_inst, ENC_SET_HW_PARAM_CFG, &enc_inst->cfg.hw);
	enc_dbg_func("\n");
	return ret;
}
static int venc_reg_recon_buf(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;

	enc_dbg_func("\n");
	return ret;
}
static int venc_set_in_pixel_format(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct in_pixel_format_s *in_format = (struct in_pixel_format_s *)arg;

	enc_dbg_func("\n");
	if (in_format->format == PIXEL_FORMAT_ARGB_8888) {
		cfg->prep.format.h26x_format = VC_FORMAT_XRGB_8888;
		cfg->prep.change |= VC_ENC_PREP_CFG_CHANGE_FORMAT;
		vc_enc_cmd(enc_inst, ENC_SET_PREP_CFG, &cfg->prep);
	}
	return ret;
}

extern void vc_seq_printf (void *file, const char *fmt, ...);
static int venc_show_chn_info(struct vc_enc_inst_s *enc_inst, void *arg)
{
	void *seq_file = arg;

	enc_dbg_func("\n");

	if (enc_inst) {
		vc_seq_printf(seq_file, "chn num:%d sendYuvCnt:%d dropYuvCnt:%u dropPktCnt:%u \n",
			enc_inst->chn_id, enc_inst->send_frame_count, enc_inst->drop_yuv_cnt, enc_inst->drop_pkt_cnt);
		vc_seq_printf(seq_file, "bSbmEn:%d\n", enc_inst->impl_cfg.sbm_on);
	} else {
		vc_seq_printf(seq_file, "enc_inst %p is NULL\n", enc_inst);
	}

	return 0;
}

static int venc_set_user_rc_info(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;
	vc_enc_cmd(enc_inst, ENC_SET_QMAP_CFG, arg);
	return ret;
}
static int venc_set_frame_param(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;
	vc_enc_cmd(enc_inst, ENC_SET_FRAME_LEVEL_RC_CFG, arg);
	enc_dbg_func("\n");
	return ret;
}
static int venc_calc_frame_param(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;

	enc_dbg_func("\n");
	return ret;
}

static int venc_set_sbm_enable(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = 0;

	enc_dbg_func("\n");
	// enc_inst->sbm_on = *(unsigned int*)arg;
	vc_enc_cmd(enc_inst, ENC_SET_SBM_CFG, arg);
	return ret;
}

static int venc_wait_encode_done(struct vc_enc_inst_s *enc_inst, void *arg)
{
	int ret = VC_OK;

	ret = osal_wait_timeout_interruptible(&enc_inst->stream_wait,
				 strm_wait_condition,
				 enc_inst,
				 20000);
	if (ret == 0) {
		vc_log("get stream timeout!\n");
		return VC_ERR_TIMEOUT;
	}

	return 0;
}
static int venc_set_h264_split(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h264_split_s *dst = &cfg->codec.h264.h264_split;
	struct h264_split_s *src = (struct h264_split_s *)arg;

	vc_log_f("\n");

	if (src == NULL) {
		vc_err("no h264 split data\n");
		return VC_ERR_ENC_H264_SPLIT;
	}

	osal_memcpy(dst, src, sizeof(struct h264_split_s));
	enc_inst->cfg.codec.change |= VC_ENC_H264_CFG_CHANGE_SPLIT;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h265_split(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h265_split_s *dst = &cfg->codec.h265.h265_split;
	struct h265_split_s *src = (struct h265_split_s *)arg;

	vc_log_f("\n");

	if (src == NULL) {
		vc_err("no h265 split data\n");
		return VC_ERR_ENC_H265_SPLIT;
	}

	osal_memcpy(dst, src, sizeof(struct h265_split_s));
	enc_inst->cfg.codec.change |= VC_ENC_H265_CFG_CHANGE_SPLIT;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h264_intra_pred(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h264_intra_pred_s *src = (struct h264_intra_pred_s *)arg;
	if (src == NULL) {
		vc_err("no h264 intra pred data\n");
		return VC_ERR_ENC_H264_INTRA_PRED;
	}
	cfg->codec.h264.constrained_intra_pred_mode = src->constrained_intra_pred_flag;
	enc_inst->cfg.codec.change |= VC_ENC_H264_CFG_CHANGE_CONST_INTRA;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

#if 0
static int venc_set_backhoe_hwcfg(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct BackhoeHwCf *src = (struct BackhoeHwCf *)arg;

	vc_log_f("\n");

	if (src == NULL) {
		vc_err("no backhoe hw data\n");
		return VC_ERR_ENC_HW_CFG;
	}
	if (cfg->prep.formula != src->rgb2yuv_formula) {
		cfg->prep.formula = (enum rgb2_yuv_formula_sel_e)src->rgb2yuv_formula;
		cfg->prep.change |= VC_ENC_PREP_CFG_CHANGE_RGB_FORMULA;
		vc_enc_cmd(enc_inst, ENC_SET_PREP_CFG, &cfg->codec);
	}

	if (cfg->hw.vbc_en != src->vbc_en) {
		cfg->hw.vbc_en = src->vbc_en;
		enc_inst->cfg.hw.change |= VC_ENC_HW_CFG_CHANGE_VBC_EN;
		vc_enc_cmd(enc_inst, ENC_SET_HW_PARAM_CFG, &cfg->hw);
	}

	return 0;
}
#endif
static int venc_set_h264_dblk(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h264_dblk_s *dst = &cfg->codec.h264.h264_dblk;
	struct h264_dblk_s *src = (struct h264_dblk_s *)arg;

	if (src == NULL) {
		vc_err("no h264 dblk data\n");
		return VC_ERR_ENC_H264_DBLK;
	}
	osal_memcpy(dst, src, sizeof(struct h264_dblk_s));
	enc_inst->cfg.codec.change |= VC_ENC_H264_CFG_CHANGE_DBLK;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h265_dblk(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h265_dblk_s *dst = &cfg->codec.h265.h265_dblk;
	struct h265_dblk_s *src = (struct h265_dblk_s *)arg;

	if (src == NULL) {
		vc_err("no h265 dblk data\n");
		return VC_ERR_ENC_H265_DBLK;
	}

	osal_memcpy(dst, src, sizeof(struct h265_dblk_s));
	enc_inst->cfg.codec.change |= VC_ENC_H265_CFG_CHANGE_DBLK;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

int venc_sbm_setting(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct venc_sbm_setting_s *sb_setting = (struct venc_sbm_setting_s *)arg;

	osal_memcpy(&enc_inst->impl_cfg.sb_setting, sb_setting, sizeof(struct venc_sbm_setting_s));
	return 0;
}

int venc_set_sbm_overflow(struct vc_enc_inst_s *enc_inst, void *arg)
{
	enc_inst->cur_frm_overflow = 1;
	vc_enc_cmd(enc_inst, ENC_SET_IDR_FRAME, NULL);
	return 0;
}

static int venc_set_h265_sao(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h265_sao_s *dst = &cfg->codec.h265.h265_sao;
	struct h265_sao_s *src = (struct h265_sao_s *)arg;

	vc_log_f("\n");

	if (src == NULL) {
		vc_err("no h265 sao data\n");
		return VC_ERR_ENC_H265_SAO;
	}

	osal_memcpy(dst, src, sizeof(struct h265_sao_s));
	enc_inst->cfg.codec.change |= VC_ENC_H265_CFG_CHANGE_SAO;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_set_h265_pred_unit(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h265_pu_s *src = (struct h265_pu_s *)arg;

	if (src == NULL) {
		vc_err("no h265 pred unit\n");
		return VC_ERR_ENC_H265_PU;
	}
	cfg->codec.h265.h265_pu.constrained_intra_pred_flag =
		src->constrained_intra_pred_flag;
	cfg->codec.h265.h265_pu.strong_intra_smoothing_enabled_flag =
		src->strong_intra_smoothing_enabled_flag;
	enc_inst->cfg.codec.change |= VC_ENC_H265_CFG_CHANGE_PU;
	vc_enc_cmd(enc_inst, ENC_SET_CODEC_CFG, &cfg->codec);
	return 0;
}

static int venc_get_h265_pred_unit(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct h265_pu_s *dst = (struct h265_pu_s *)arg;

	if (dst == NULL) {
		vc_err("no h265 pred unit\n");
		return VC_ERR_ENC_H265_PU;
	}
	dst->constrained_intra_pred_flag =
		cfg->codec.h265.h265_pu.constrained_intra_pred_flag;
	dst->strong_intra_smoothing_enabled_flag =
		cfg->codec.h265.h265_pu.strong_intra_smoothing_enabled_flag;
	return 0;
}

static int venc_op_get_fd(struct vc_enc_inst_s *enc_inst, void *arg)
{
	return 0;
}

int venc_set_enable_idr(struct vc_enc_inst_s *enc_inst, void *arg)
{
	return 0;
}

int venc_get_sbm_enable(struct vc_enc_inst_s *enc_inst, void *arg)
{
	*(unsigned int *)arg = enc_inst->impl_cfg.sbm_on;
	return 0;
}

int venc_set_svc_enable(struct vc_enc_inst_s *enc_inst, void *arg)
{
	enc_inst->svc_enable = *(unsigned int *)arg;
	return 0;
}

int venc_get_svc_enable(struct vc_enc_inst_s *enc_inst, void *arg)
{
	*(unsigned int *)arg = enc_inst->svc_enable;
	return 0;
}

int venc_set_svc_param(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct svc_param_s *pst_svc_param = (struct svc_param_s *)arg;
	struct smart_rc_param_s *smt_rc = &enc_inst->cfg.rc.smart_rc_cfg;
	struct ai_map_cfg_s *ai_map_cfg = &enc_inst->cfg.hw.ai_cfg;

	if (enc_inst->svc_enable) {
		osal_memcpy(smt_rc, pst_svc_param, sizeof(struct smart_rc_param_s));
		enc_inst->cfg.rc.change |= VC_ENC_RC_CFG_CHANGE_SMAT_CFG;

		if (pst_svc_param->fg_dealt_qp) {
			enc_inst->cfg.hw.change |= VC_ENC_HW_CFG_CHANGE_MOTION_QP_OFFSET;
			enc_inst->cfg.hw.motion_qp_offset = pst_svc_param->fg_dealt_qp;
		}
		if (pst_svc_param->smart_ai_en) {
			ai_map_cfg->smart_ai_en = 1;
			ai_map_cfg->obj_size = pst_svc_param->obj_tab_size;
			if (pst_svc_param->dqp_vaild) {
				osal_memcpy(ai_map_cfg->dqp_tab, pst_svc_param->dqp_table,
					sizeof(pst_svc_param->dqp_table));
				enc_inst->cfg.hw.change |= VC_ENC_HW_CFG_CHANGE_AI_DQP;
			}
			enc_inst->cfg.hw.change |= VC_ENC_HW_CFG_CHANGE_AI_OBJ;
			osal_memcpy(ai_map_cfg->obj_idx, pst_svc_param->obj_tab,
				sizeof(pst_svc_param->obj_tab));
		}
		vc_enc_cmd(enc_inst, ENC_SET_HW_PARAM_CFG, &enc_inst->cfg.hw);
		vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &enc_inst->cfg.rc);
	}
	return 0;
}

static int venc_show_packet_info(struct vc_enc_inst_s *enc_inst, void *arg)
{
	void *seq_file = arg;

	vc_seq_printf(seq_file,
		"ID:%d\t drop_frame: %u\t No.num_packet_in_fifo: %d\t fifo_len: %d\n\n",
	enc_inst->chn_id, enc_inst->drop_yuv_cnt, queue_get_cnt(enc_inst->pkt_queue),
	enc_inst->pkt_que_depth);

	return 0;
}

static int venc_show_real_rc_info(struct vc_enc_inst_s *enc_inst, void *arg)
{
	vc_rc_proc_show(arg, enc_inst->rc_ctx, enc_inst->chn_id);
	return 0;
}

static int venc_jpeg_set_quality(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct jpeg_enc_info_s *enc_info = cfg->rc.enc_info;
	int *quality = arg;

	if (quality == NULL) {
		vc_err("no jpeg quality data\n");
		return VC_ERR_ENC_JPEG_QUALITY;
	}

	enc_info->open_param.quality = *quality;
	cfg->rc.change |=  VC_ENC_RC_CFG_CHANGE_JPEG_QFCAT_CFG;
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &enc_inst->cfg.rc);
	return 0;
}

static int venc_jpeg_get_quality(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->impl_cfg;
	struct jpeg_enc_info_s *enc_info = &cfg->codec.jpeg.enc_info;
	int *quality = arg;

	if (quality == NULL) {
		vc_err("invalid input quality data\n");
		return VC_ERR_ENC_JPEG_QUALITY;
	}

	*quality = enc_info->open_param.quality;
	return 0;
}

static int venc_jpeg_set_chn_attr(struct vc_enc_inst_s *enc_inst, void *arg)
{
	jpeg_chn_attr *chn_attr = (jpeg_chn_attr *)arg;
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct jpeg_enc_info_s *enc_info = &cfg->codec.jpeg.enc_info;
	unsigned int sec = 0;
	unsigned int frm = 0;

	cfg->rc.bitrate = chn_attr->u32_bit_rate;
	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_BPS;
	sec = chn_attr->fr32_dst_frame_rate >> 16;
	frm = chn_attr->fr32_dst_frame_rate & 0xFFFF;

	if (sec == 0)
		cfg->rc.frame_rate = frm;
	else
		cfg->rc.frame_rate = ((sec - 1) << 16) + frm;

	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_FPS_OUT;
	enc_dbg_func("\n");
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);

	enc_info->open_param.pic_width = chn_attr->pic_width;
	enc_info->open_param.pic_height = chn_attr->pic_height;
	if(cfg->prep.width !=  chn_attr->pic_width ||
	   cfg->prep.height != chn_attr->pic_height) {
		cfg->prep.width = chn_attr->pic_width;
		cfg->prep.height = chn_attr->pic_height;
		cfg->prep.hor_stride =  chn_attr->pic_width;
		cfg->prep.ver_stride =  chn_attr->pic_height;
		cfg->prep.change |= VC_ENC_PREP_CFG_CHANGE_INPUT;
		enc_dbg_cfg("width = %d, height = %d\n", cfg->prep.width, cfg->prep.height);
		vc_enc_cmd(enc_inst, ENC_SET_PREP_CFG, &cfg->prep);
	}
	return 0;
}

static int venc_jpeg_set_mcu_per_ecs(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->impl_cfg;
	struct jpeg_enc_info_s *enc_info = &cfg->codec.jpeg.enc_info;
	int *mcu_per_ecs = arg;

	if (mcu_per_ecs == NULL) {
		vc_err("no jpeg mcu_per_ecs data\n");
		return VC_ERR_ENC_JPEG_MCU_PER_ECS;
	}

	enc_info->open_param.restart_interval = *mcu_per_ecs;
	enc_info->rst_intval = enc_info->open_param.restart_interval;
	return 0;
}

static int venc_jpeg_reset_chn(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->impl_cfg;
	struct jpeg_enc_info_s *enc_info = &cfg->codec.jpeg.enc_info;

	UNREFERENCED_PARAM(arg);

	enc_info->frame_idx = 0;
	enc_info->source_format = JPEG_FORMAT_420;
	//vc_enc_cmd(enc_inst, ENC_RESET_CHN, &cfg->codec);
	return 0;
}

static int venc_jpeg_show_chnInfo(struct vc_enc_inst_s *enc_inst, void *arg)
{
	UNREFERENCED_PARAM(enc_inst);
	UNREFERENCED_PARAM(arg);

	return 0;
}

static int venc_jpeg_set_sbm_enable(struct vc_enc_inst_s *enc_inst, void *arg)
{
	if (arg == NULL) {
		vc_err("no jpeg sbm enable data\n");
		return VC_ERR_ENC_JPEG_SBM_ENABLE;
	}
	vc_enc_cmd(enc_inst, ENC_SET_SBM_CFG, arg);
	return 0;
}

static int venc_set_debreath_effect(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_inst->cfg;
	struct debreatheffect_s *debreath_effect = arg;

	if (debreath_effect == NULL) {
		vc_err("no  debreath effect data\n");
		return VC_ERR_ENC_DEBREATH_EFFECT;
	}
	osal_memcpy(&cfg->rc.debreath_effect, debreath_effect,
		sizeof(struct debreatheffect_s));
	cfg->rc.change |= VC_ENC_RC_CFG_CHANGE_DEBREATH;
	vc_enc_cmd(enc_inst, ENC_SET_RC_CFG, &cfg->rc);
	return 0;
}

static int venc_set_isr_cb(struct vc_enc_inst_s *enc_inst, void *arg)
{
	struct venc_isr_cb_info_s *cb_info = (struct venc_isr_cb_info_s *)arg;
	vc_enc_set_isr_cb(enc_inst, cb_info->isr_cb, cb_info->chn_id);
	return 0;
}

static int venc_isr_process(struct vc_enc_inst_s *enc_inst, void *arg)
{
	UNREFERENCED_PARAM(arg);
	return vc_enc_isr_process(enc_inst);
}

struct venc_ioctl_op {
	int op_num;
	int (*ioctl_func)(struct vc_enc_inst_s *enc_inst, void *arg);
};

struct venc_ioctl_op ioctl_op[] = {
	{ DRV_H26X_OP_NONE, NULL },
	{ DRV_H26X_OP_SET_RC_PARAM, venc_set_rc },
	{ DRV_H26X_OP_START, venc_start },
	{ DRV_H26X_OP_GET_FD, venc_op_get_fd },
	{ DRV_H26X_OP_SET_REQUEST_IDR, venc_request_idr },
	{ DRV_H26X_OP_SET_ENABLE_IDR, venc_set_enable_idr },
	{ DRV_H26X_OP_SET_CHN_ATTR, venc_set_chn_attr },
	{ DRV_H26X_OP_SET_REF_PARAM, venc_set_ref },
	{ DRV_H26X_OP_SET_ROI_PARAM, venc_set_roi },
	{ DRV_H26X_OP_GET_ROI_PARAM, venc_get_roi },
	{ DRV_H26X_OP_SET_FRAME_LOST_STRATEGY, venc_set_frame_lost },
	{ DRV_H26X_OP_GET_VB_INFO, venc_get_vb_info },
	{ DRV_H26X_OP_SET_VB_BUFFER, venc_set_vb_buffer },
	{ DRV_H26X_OP_SET_USER_DATA, venc_encode_user_data },
	{ DRV_H26X_OP_SET_PREDICT, venc_set_pred },
	{ DRV_H26X_OP_SET_H264_ENTROPY, venc_set_h264_entropy },
	{ DRV_H26X_OP_SET_H264_TRANS, venc_set_h264_trans },
	{ DRV_H26X_OP_SET_H265_TRANS, venc_set_h265_trans },
	{ DRV_H26X_OP_REG_VB_BUFFER, venc_reg_recon_buf },
	{ DRV_H26X_OP_SET_IN_PIXEL_FORMAT, venc_set_in_pixel_format },
	{ DRV_H26X_OP_GET_CHN_INFO, venc_show_chn_info },
	{ DRV_H26X_OP_SET_USER_RC_INFO, venc_set_user_rc_info },
	{ DRV_H26X_OP_SET_SUPER_FRAME, venc_set_super_frame },
	{ DRV_H26X_OP_SET_H264_VUI, venc_set_h264_vui },
	{ DRV_H26X_OP_SET_H265_VUI, venc_set_h265_vui },
	{ DRV_H26X_OP_SET_FRAME_PARAM, venc_set_frame_param },
	{ DRV_H26X_OP_CALC_FRAME_PARAM, venc_calc_frame_param },
	{ DRV_H26X_OP_SET_SBM_ENABLE, venc_set_sbm_enable },
	{ DRV_H26X_OP_GET_SBM_ENABLE, venc_get_sbm_enable },
	{ DRV_H26X_OP_WAIT_FRAME_DONE, venc_wait_encode_done },
	{ DRV_H26X_OP_SET_H264_SPLIT, venc_set_h264_split },
	{ DRV_H26X_OP_SET_H265_SPLIT, venc_set_h265_split },
	{ DRV_H26X_OP_SET_H264_DBLK, venc_set_h264_dblk },
	{ DRV_H26X_OP_SET_H265_DBLK, venc_set_h265_dblk },
	{ DRV_H26X_OP_SET_H264_INTRA_PRED, venc_set_h264_intra_pred },
	{ DRV_H26X_OP_SET_CUSTOM_MAP, NULL },
	{ DRV_H26X_OP_GET_INITIAL_INFO, NULL},
	{ DRV_H26X_OP_SET_H265_SAO, venc_set_h265_sao },
	{ DRV_H26X_OP_GET_ENCODE_HEADER, NULL},
	{ DRV_H26X_OP_SET_BIND_MODE, NULL},
	{ DRV_H26X_OP_SET_H265_PRED_UNIT, venc_set_h265_pred_unit },
	{ DRV_H26X_OP_GET_H265_PRED_UNIT, venc_get_h265_pred_unit },
	{ DRV_H26X_OP_SET_SBM_SETTING, venc_sbm_setting},
	{ DRV_H26X_OP_SET_FRAME_OVERFLOW, venc_set_sbm_overflow},
	{ DRV_H26X_SET_HIER_QP, venc_set_hierarchical_qp},
	{ DRV_H26X_OP_SET_ENABLE_SVC, venc_set_svc_enable},
	{ DRV_H26X_OP_GET_ENABLE_SVC, venc_get_svc_enable},
	{ DRV_H26X_OP_SET_SVC_PARAM, venc_set_svc_param},
	{ DRV_H26X_OP_SHOW_REAL_RC_INFO, venc_show_real_rc_info},
	{ DRV_H26X_OP_SET_BH_HW_CFG, NULL},
	{ DRV_H26X_OP_SHOW_PKT_INFO, venc_show_packet_info},
	{ DRV_H26X_OP_SET_DEBREATH_EFFECT, venc_set_debreath_effect},
	{ DRV_H26X_OP_SET_ISR_CB, venc_set_isr_cb},
	{ DRV_H26X_OP_ISR_CB, venc_isr_process},

	{ DRV_JPEG_OP_NONE, NULL },
	{ DRV_JPEG_OP_SET_QUALITY, venc_jpeg_set_quality },
	{ DRV_JPEG_OP_GET_QUALITY, venc_jpeg_get_quality },
	{ DRV_JPEG_OP_SET_CHN_ATTR, venc_jpeg_set_chn_attr },
	{ DRV_JPEG_OP_SET_MCUPER_ECS, venc_jpeg_set_mcu_per_ecs },
	{ DRV_JPEG_OP_RESET_CHN, venc_jpeg_reset_chn },
	{ DRV_JPEG_OP_SET_USER_DATA, venc_encode_user_data },
	{ DRV_JPEG_OP_SHOW_CHN_INFO, venc_jpeg_show_chnInfo },
	{ DRV_JPEG_OP_START, venc_start },
	{ DRV_JPEG_OP_SET_SBM_ENABLE, venc_jpeg_set_sbm_enable },
	{ DRV_JPEG_OP_WAIT_FRAME_DONE, NULL },
	{ DRV_JPEG_OP_SET_RC_PARAM, venc_set_rc },
	{ DRV_JPEG_OP_SET_ISR_CB, venc_set_isr_cb },
	{ DRV_JPEG_OP_ISR_CB, venc_isr_process },
};

static int venc_ctl(void *handle, int op, void *arg)
{
	struct vc_enc_inst_s *enc_inst = (struct vc_enc_inst_s *)handle;
	int ret = 0;
	int curr_op;
	if (op <= 0) {
		int h26x_op_num;
		if (op == 0) {
			vc_err("op = %d\n", op);
			return -1;
		}
		h26x_op_num = DRV_H26X_OP_MAX >> DRV_H26X_OP_SHIFT;
		op = h26x_op_num - op;
		curr_op = (ioctl_op[op].op_num & DRV_JPEG_OP_MASK) >> DRV_JPEG_OP_SHIFT;
		if (op != curr_op + h26x_op_num) {
			vc_err("op = %d, curr_op = %d\n", op, curr_op);
			return -1;
		}
	} else {
		if (op >= DRV_H26X_OP_MAX) {
			vc_err("op = %d\n", op);
			return -1;
		}

		curr_op = (ioctl_op[op].op_num & DRV_H26X_OP_MASK) >> DRV_H26X_OP_SHIFT;
		if (op != curr_op) {
			vc_err("op = %d\n", op);
			return -1;
		}
	}

	if (ioctl_op[op].ioctl_func)
		ret = ioctl_op[op].ioctl_func(enc_inst, arg);
	return ret;
}

const struct venc_dev_api enc_api = {
	.dev_type = ENC_BKE_DEV,
	.dev_open = venc_open,
	.dev_close = venc_close,
	.dev_enc_one_pic = venc_enc_one_pic,
	.dev_get_stream = venc_get_stream,
	.dev_release_stream = venc_release_stream,
	.dev_ioctl = venc_ctl,
	//.dev_copy_motion = NULL,
};


