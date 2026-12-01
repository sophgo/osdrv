// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Ltd
 *
 * author:
 *   <*@.com>
 *
 *
 */

#include "enc_codec_api.h"
#include "vc_cfg.h"
#include "h264e_codec.h"
#include "vc_mem.h"
#include "vc_common.h"

unsigned int h264e_debug;

enum vc_ret_e h264e_init(void *ctx, struct enc_codec_cfg_s *ctrl_cfg)
{
	struct vc_enc_codec_cfg_s *codec = NULL;
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;
	struct vc_enc_rc_cfg_s *rc_cfg = &ctrl_cfg->cfg->rc;
	struct vc_enc_prep_cfg_s *prep = &ctrl_cfg->cfg->prep;
	struct vc_enc_h264_cfg_s *h264 = NULL;

	p->cfg = ctrl_cfg->cfg;
	if (ctx == NULL) {
		vc_err_f("invalid NULL ctx\n");
		return VC_ERR_NULL_PTR;
	}

	h264e_dbg_func("enter ctx %p\n", ctx);
	codec = &p->cfg->codec;
	h264 = &codec->h264;
	h264->profile = BASELINE;
	h264->level = H264_LEVEL_3_1;
	h264->dbp_size = 3;
	p->cfg->hw.rc_lcu_Level_rc = 1;

	prep->change = 0;
	prep->rotation = 0;

	rc_cfg->change = 0;
	rc_cfg->bitrate = 2000 * 1000;
	rc_cfg->frame_rate = 30;
	rc_cfg->gop = 60;
	rc_cfg->max_re_encode_times = 1;

	p->hdr_buf = vc_malloc(unsigned char, 1024);
	p->hdr_buf_len = 1024;

	h264e_reorder_init(&p->reorder);
	h264e_marking_init(&p->marking);

	p->dpb.reorder    = &p->reorder;
	p->dpb.marking    = &p->marking;

	p->slice.reorder  = &p->reorder;
	p->slice.marking  = &p->marking;

	return VC_OK;
}

enum vc_ret_e h264e_deinit(void *ctx)
{
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;

	h264e_dbg_func("enter ctx %p\n", ctx);
	if (p->hdr_buf) {
		vc_free(p->hdr_buf);
		p->hdr_buf = NULL;
		p->hdr_buf_len = 0;
	}
	h264e_dpb_deinit(&p->dpb);

	return VC_OK;
}

static enum vc_ret_e h264e_proc_codec_cfg(struct vc_enc_h264_cfg_s *dst, struct vc_enc_h264_cfg_s *src)
{
	unsigned int change = src->change;

	if (change & VC_ENC_H264_CFG_CHANGE_VUI)
		osal_memcpy(&dst->h264_vui, &src->h264_vui, sizeof(src->h264_vui));

	if (change & VC_ENC_H264_CFG_CHANGE_ENTROPY)
		osal_memcpy(&dst->h264_entropy, &src->h264_entropy, sizeof(src->h264_entropy));

	if (change & VC_ENC_H264_CFG_CHANGE_DBLK) {
		if (VC_ABS(src->h264_dblk.slice_alpha_c0_offset_div2) > 6 ||
			VC_ABS(src->h264_dblk.slice_beta_offset_div2) > 6)
			vc_err_f("dblk set issue alpha_c0_offset_div2 %d beta_offset_div2 %d\n",
				src->h264_dblk.slice_alpha_c0_offset_div2,
				src->h264_dblk.slice_beta_offset_div2);
		else
			osal_memcpy(&dst->h264_dblk, &src->h264_dblk, sizeof(src->h264_dblk));

	}

	if (change & VC_ENC_H264_CFG_CHANGE_SPLIT)
		osal_memcpy(&dst->h264_split, &src->h264_split, sizeof(src->h264_split));

	if (change & VC_ENC_H264_CFG_CHANGE_TRANS_8x8)
		osal_memcpy(&dst->h264_trans, &src->h264_trans, sizeof(src->h264_trans));
	if (change & VC_ENC_H264_CFG_CHANGE_CONST_INTRA) {
		if (src->constrained_intra_pred_mode)
			vc_err_f("hw no constrained_intra_pred_mode support\n");
		else
			dst->constrained_intra_pred_mode = src->constrained_intra_pred_mode;
	}

	dst->change |= change;
	src->change = 0;
	return VC_OK;
}

enum vc_ret_e h264e_proc_cfg(void *ctx, enum enc_cmd_e cmd, void *param)
{
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;
	struct vc_enc_set_cfg_s *cfg = p->cfg;
	enum vc_ret_e ret = VC_OK;

	switch (cmd) {
	case ENC_SET_CODEC_CFG: {
		struct vc_enc_codec_cfg_s *codec = (struct vc_enc_codec_cfg_s *) param;

		ret = h264e_proc_codec_cfg(&cfg->codec.h264, &codec->h264);
	} break;
	default:
		vc_err("no cmd %08x found can't config\n", cmd);
		break;
	}
	return ret;
}

enum vc_ret_e h264e_gen_hdr(void *ctx, struct vc_packet_s *pkt)
{
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;

	h264e_dbg_func("enter ctx %p\n", ctx);
	h264e_gen_ps_info(p, pkt->hdr_pack);

	if (!p->dpb_init_done) {
		h264e_dpb_setup(&p->dpb, p->cfg, &p->sps);
		p->dpb_init_done = 1;
	}

	if (pkt->data)
		osal_memcpy(pkt->data, p->hdr_buf, p->hdr_buf_len);
	pkt->nal_type = NAL_SPS;
	pkt->length = p->hdr_size;
	pkt->hdr_size = p->hdr_size;
	pkt->hdr_cnt = 2;
	return VC_OK;
}

enum vc_ret_e h264e_start(void *ctx, struct hal_enc_task_s *task)
{
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;

	h264e_dbg_func("enter ctx %p\n", ctx);
	if (!task->rc_task) {
		vc_err("rc_task is null\n");
		return VC_NOK;
	}
	h264e_dpb_proc(&p->dpb, &task->rc_task->vdpb);
	h264e_update_slice(p, task->rc_task);
	h264e_write_slice_header(p, &p->slice, task->output);
	h264e_dpb_check(&p->dpb, &task->rc_task->vdpb);
	task->syntax.data = (void *)&p->slice;
	task->syntax.number = 1;
	return VC_OK;
}

enum vc_ret_e h264e_sw_encode_pskip(void *ctx, struct hal_enc_task_s *task)
{
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;
	struct enc_rc_task_info_s *ret_info = &task->rc_task->info;
	int len = 0;
	int mb_w = VC_ALIGN(p->cfg->prep.width, 16) / 16;
	int mb_h = VC_ALIGN(p->cfg->prep.height, 16) / 16;

	h264e_dbg_func("enter ctx %p\n", ctx);
	if (!task->rc_task) {
		vc_err("rc_task is null\n");
		return VC_NOK;
	}

	h264e_dpb_proc(&p->dpb, &task->rc_task->vdpb);
	h264e_update_slice(p, task->rc_task);
	len = h264e_slice_write_pskip(p, &p->slice, task->output);
	h264e_dpb_check(&p->dpb, &task->rc_task->vdpb);

	task->length += len;
	task->output->length = len;
	ret_info->bit_real = task->length * 8;
	ret_info->qp_sum = ret_info->qp_target;
	ret_info->qp_cnt = 1;
	ret_info->num_skip = mb_w * mb_h;
	return VC_OK;
}

enum vc_ret_e h264e_reenc_slice_hdr(void *ctx, struct hal_enc_task_s *task)
{
	struct h264e_ctx_s *p = (struct h264e_ctx_s *)ctx;
	struct h264e_slice_s *slice = &p->slice;

	h264e_dbg_func("enter ctx %p\n", ctx);
	if (!task->rc_task) {
		vc_err("rc_task is null\n");
		return VC_NOK;
	}
	slice->slice_qp = task->rc_task->info.qp_target;
	h264e_write_slice_header(p, &p->slice, task->output);
	return VC_OK;
}

enum vc_ret_e h264e_add_sei(void *ctx, struct vc_packet_s *pkt, int *length, unsigned char uuid[16],
					const void *data, int size)
{

	unsigned char *ptr = NULL;
	unsigned int len = 0;

	(void)ctx;
	if (pkt == NULL) {
		vc_err_f("pkt ptr NULL");
		return VC_NOK;
	}
	ptr = pkt->data + pkt->length;
	len = h264e_insert_sei(ptr, uuid, data,
			      H264_SEI_USER_DATA_UNREGISTERED, size, pkt->size - pkt->length);
	pkt->length += len;
	pkt->nal_type = NAL_SEI;
	*length = len;
	return VC_OK;
}

const struct enc_codec_api_s api_h264e = {
	.name = "h264e_syntax",
	.coding = CODEC_H264,
	.ctx_size = sizeof(struct h264e_ctx_s),
	.flag = 0,
	.init = h264e_init,
	.deinit = h264e_deinit,
	.proc_cfg = h264e_proc_cfg,
	.code_hdr = h264e_gen_hdr,
	.start_one_frame = h264e_start,
	.sw_enc_pskip = h264e_sw_encode_pskip,
	.add_prefix = h264e_add_sei,
	.reenc_slice_hdr = h264e_reenc_slice_hdr,
};

