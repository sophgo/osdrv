// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * , Ltd
 *
 * author:
 *   <*@.com>
 *
 */

#include "enc_codec_api.h"
#include "vc_cfg.h"
#include "h265e_codec.h"
#include "vc_mem.h"

unsigned int h265e_debug;

enum vc_ret_e h265e_init(void *ctx, struct enc_codec_cfg_s *ctrl_cfg)
{
	struct h265e_ctx_s *p = (struct h265e_ctx_s *)ctx;
	struct vc_enc_codec_cfg_s *codec = NULL;
	struct vc_enc_rc_cfg_s *rc_cfg = &ctrl_cfg->cfg->rc;
	struct vc_enc_prep_cfg_s *prep = &ctrl_cfg->cfg->prep;
	struct vc_enc_h265_cfg_s *h265 = NULL;

	vc_log_f("set 265e_debug = %d\n", h265e_debug);
	p->cfg = ctrl_cfg->cfg;
	if (ctx == NULL) {
		vc_err_f("invalid NULL ctx\n");
		return VC_ERR_NULL_PTR;
	}

	h265e_dbg_func("enter ctx %p\n", ctx);
	codec = &p->cfg->codec;
	h265 = &codec->h265;
	h265->tier = LEVEL_TIER_MAIN;
	h265->profile = PROFILE_NAME_MAIN;
	h265->level = LEVEL_NAME_LEVEL5;

	h265->ctu_size = 64;
	h265->max_cu_size = 64;

	h265->tmvp_enable = 1;
	h265->amp_enable = 0;
	h265->num_ref = 1;
	h265->bit_depth_chroma = 8;
	h265->bit_depth_luma = 8;
	h265->max_cu_depths = 4;
	h265->dbp_size = 3;
	h265->igop_size = 1;
	p->cfg->hw.rc_lcu_Level_rc = 1;
	prep->change = 0;
	prep->mirroring = 0;
	prep->height = 1920;
	prep->width = 1080;
	rc_cfg->change = 0;
	rc_cfg->bitrate = 2000 * 1000;
	rc_cfg->frame_rate = 30;
	rc_cfg->gop = 60;
	rc_cfg->max_re_encode_times = 1;

	p->hdr_buf = vc_malloc(unsigned char, 1024);
	p->hdr_buf_len = 1024;
	return VC_OK;
}

enum vc_ret_e h265e_deinit(void *ctx)
{
	struct h265e_ctx_s *p = (struct h265e_ctx_s *)ctx;

	h265e_dbg_func("enter ctx %p\n", ctx);
	if (p->hdr_buf) {
		vc_free(p->hdr_buf);
		p->hdr_buf = NULL;
		p->hdr_buf_len = 0;
	}
	h265e_dpb_deinit(&p->dpb);
	return VC_OK;
}

static enum vc_ret_e h265e_proc_codec_cfg(struct vc_enc_h265_cfg_s *dst, struct vc_enc_h265_cfg_s *src)
{
	unsigned int change = src->change;

	// TODO: do codec check first
	if (change & VC_ENC_H265_CFG_CHANGE_VUI)
		osal_memcpy(&dst->h265_vui, &src->h265_vui, sizeof(src->h265_vui));

	if (change & VC_ENC_H265_CFG_CHANGE_TRANS)
		osal_memcpy(&dst->h265_trans, &src->h265_trans, sizeof(src->h265_trans));

	if (change & VC_ENC_H265_CFG_CHANGE_SAO)  {
		if (src->h265_sao.slice_sao_chroma_flag ||
			src->h265_sao.slice_sao_luma_flag)
			vc_log_f("hw no support sao set\n");
		else
			osal_memcpy(&dst->h265_sao, &src->h265_sao, sizeof(src->h265_sao));
	}

	if (change & VC_ENC_H265_CFG_CHANGE_DBLK)
		osal_memcpy(&dst->h265_dblk, &src->h265_dblk, sizeof(src->h265_dblk));

	if (change & VC_ENC_H265_CFG_CHANGE_PU)
		osal_memcpy(&dst->h265_pu, &src->h265_pu, sizeof(src->h265_pu));

	if (change & VC_ENC_H265_CFG_CHANGE_SPLIT) {
		if (src->h265_split.b_split_enable)
			vc_log_f("hw no support split set\n");
		else
			osal_memcpy(&dst->h265_split, &src->h265_split, sizeof(src->h265_split));
	}

	dst->change |= change;
	src->change = 0;
	return VC_OK;
}

enum vc_ret_e h265e_proc_cfg(void *ctx, enum enc_cmd_e cmd, void *param)
{
	struct h265e_ctx_s *p = (struct h265e_ctx_s *)ctx;
	struct vc_enc_set_cfg_s *cfg = p->cfg;
	enum vc_ret_e ret = VC_OK;

	switch (cmd) {
	case ENC_SET_CODEC_CFG: {
		struct vc_enc_codec_cfg_s *codec = (struct vc_enc_codec_cfg_s *) param;

		ret = h265e_proc_codec_cfg(&cfg->codec.h265, &codec->h265);
	} break;
	default:
		vc_err("no cmd %08x found can't config\n", cmd);
	break;
	}
	return ret;
}

enum vc_ret_e h265e_gen_hdr(void *ctx, struct vc_packet_s *pkt)
{
	struct h265e_ctx_s *p = (struct h265e_ctx_s *)ctx;

	h265e_dbg_func("enter ctx %p\n", ctx);
	if (!p->dpb_init_done) {
		h265e_dpb_setup(&p->dpb, p->cfg);
		p->dpb_init_done = 1;
	}
	h265e_gen_ps_info(p, pkt->hdr_pack);
	if (pkt->data)
		osal_memcpy(pkt->data, p->hdr_buf, p->hdr_buf_len);
	pkt->nal_type = NAL_SPS;
	pkt->length = p->hdr_size;
	pkt->hdr_size = p->hdr_size;
	pkt->hdr_cnt = 3;
	return VC_OK;
}

enum vc_ret_e h265e_start(void *ctx, struct hal_enc_task_s *task)
{
	struct h265e_ctx_s *p = (struct h265e_ctx_s *)ctx;

	h265e_dbg_func("enter ctx %p\n", ctx);
	if (!task->rc_task) {
		vc_err("rc_task is null\n");
		return VC_NOK;
	}
	h265e_dpb_check_roll_back(&p->dpb, &task->rc_task->vdpb);
	h265e_slice_init(p, task->rc_task);
	if (h265e_dpb_get_new(&p->dpb, task->rc_task->vdpb.frm_idx, p->slice.poc)) {
		vc_err_f("get new dpb buf fail\n");
		return VC_NOK;
	}
	h265e_dpb_build_list(&p->dpb, &p->slice, &task->rc_task->vdpb);
	h265e_write_slice_header(p, &p->slice, task->output);
	task->syntax.data = (void *)&p->slice;
	task->syntax.number = 1;
	return VC_OK;
}

enum vc_ret_e h265e_reenc_slice_hdr(void *ctx, struct hal_enc_task_s *task)
{
	struct h265e_ctx_s *p = (struct h265e_ctx_s *)ctx;
	struct h265e_slice_s *slice = &p->slice;

	h265e_dbg_func("enter ctx %p\n", ctx);
	if (!task->rc_task) {
		vc_err("rc_task is null\n");
		return VC_NOK;
	}
	slice->slice_qp = task->rc_task->info.qp_target;
	h265e_write_slice_header(p, &p->slice, task->output);
	task->syntax.data = (void *)&p->slice;
	task->syntax.number = 1;
	return VC_OK;
}

enum vc_ret_e h265e_add_sei(void *ctx, struct vc_packet_s *pkt, int *length, unsigned char uuid[16],
		      const void *data, int size)
{
	unsigned char *ptr = NULL;
	unsigned int len = 0;

	(void)ctx;
	if (pkt == NULL) {
		vc_err_f("pkt ptr NULL\n");
		return VC_NOK;
	}
	ptr = pkt->data + pkt->length;
	len = h265e_insert_sei(ptr, uuid, data, size, pkt->size - pkt->length);
	pkt->length += len;
	pkt->nal_type = NAL_SEI;
	*length = len;
	return VC_OK;
}

const struct enc_codec_api_s api_h265e = {
	.name = "h265e_syntax",
	.coding = CODEC_H265,
	.ctx_size = sizeof(struct h265e_ctx_s),
	.flag = 0,
	.init = h265e_init,
	.deinit = h265e_deinit,
	.proc_cfg = h265e_proc_cfg,
	.code_hdr = h265e_gen_hdr,
	.start_one_frame = h265e_start,
	.add_prefix = h265e_add_sei,
	.reenc_slice_hdr = h265e_reenc_slice_hdr,
};


