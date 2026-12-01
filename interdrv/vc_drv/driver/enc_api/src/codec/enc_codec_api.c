// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#define  MODULE_TAG "enc_codec"

#include "osal_types.h"
#include "vc_mem.h"
#include "vc_log.h"
#include "vc_common.h"
#include "jpege_codec_api.h"
#include "enc_codec_api.h"

/* The h264e/h265e BKE video encoders are kept out of the codec dispatch on
 * this Coda9 product: video encode goes through coda9_enc_api in enc_ctx.c,
 * and the BKE backend here is only used for JPEG. Define ENABLE_BKE_H264X_ENC
 * to re-introduce the legacy h264/h265 BKE dispatch entries. */
#ifdef ENABLE_BKE_H264X_ENC
#include "h264e_codec_api.h"
#include "h265e_codec_api.h"
#endif

/*
 * all encoder controller static register here
 */
static const struct enc_codec_api_s *enc_apis[] = {
#ifdef ENABLE_BKE_H264X_ENC
	&api_h264e,
	&api_h265e,
#endif
	&api_jpege,
};

struct enc_codec_ctx_s {
	struct enc_codec_cfg_s cfg;
	const struct enc_codec_api_s *api;
	void *ctx;
};

enum vc_ret_e enc_codec_init(struct enc_codec_ctx_s **impl, struct enc_codec_cfg_s *cfg)
{
	unsigned int i;
	const struct enc_codec_api_s **apis = enc_apis;
	unsigned int api_cnt = VC_ARRAY_SIZE(enc_apis);

	if (NULL == impl || NULL == cfg) {
		vc_err_f("found NULL input controller %p config %p\n", impl,
			  cfg);
		return VC_ERR_NULL_PTR;
	}

	*impl = NULL;

	for (i = 0; i < api_cnt; i++) {
		const struct enc_codec_api_s *api = apis[i];

		if (cfg->coding == api->coding) {
			struct enc_codec_ctx_s *p = vc_calloc(struct enc_codec_ctx_s, 1);
			void *ctx = vc_calloc_size(void, api->ctx_size);
			enum vc_ret_e ret = VC_OK;

			if (ctx == NULL || p == NULL) {
				vc_err_f("failed to alloc encoder context\n");
				vc_free(p);
				vc_free(ctx);
				return VC_ERR_MALLOC;
			}

			ret = api->init(ctx, cfg);
			if (ret != VC_OK) {
				vc_err_f("failed to init codec\n");
				vc_free(p);
				vc_free(ctx);
				return ret;
			}

			p->api = api;
			p->ctx = ctx;
			osal_memcpy(&p->cfg, cfg, sizeof(p->cfg));
			*impl = p;
			return VC_OK;
		}
	}
	return VC_NOK;
}

enum vc_ret_e enc_codec_deinit(struct enc_codec_ctx_s *impl)
{
	struct enc_codec_ctx_s *p = NULL;

	if (impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct enc_codec_ctx_s *)impl;
	if (p->api->deinit)
		p->api->deinit(p->ctx);

	vc_free(p->ctx);
	vc_free(p);
	return VC_OK;
}

enum vc_ret_e enc_codec_proc_cfg(struct enc_codec_ctx_s *impl, enum enc_cmd_e cmd, void *para)
{
	struct enc_codec_ctx_s *p = NULL;
	enum vc_ret_e ret = VC_OK;

	if (impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct enc_codec_ctx_s *)impl;
	if (p->api->proc_cfg)
		ret = p->api->proc_cfg(p->ctx, cmd, para);

	return ret;
}

enum vc_ret_e enc_codec_gen_hdr(struct enc_codec_ctx_s *impl, struct vc_packet_s *pkt)
{
	struct enc_codec_ctx_s *p = NULL;
	enum vc_ret_e ret = VC_OK;

	if (impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}
	p = (struct enc_codec_ctx_s *)impl;
	if (p->api->code_hdr)
		ret = p->api->code_hdr(p->ctx, pkt);

	return ret;
}

enum vc_ret_e enc_codec_oneframe(struct enc_codec_ctx_s *impl, struct hal_enc_task_s *task)
{
	struct enc_codec_ctx_s *p = NULL;
	enum vc_ret_e ret = VC_OK;

	if (impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct enc_codec_ctx_s *)impl;
	if (p->api->start_one_frame)
		ret = p->api->start_one_frame(p->ctx, task);

	return ret;
}

enum vc_ret_e enc_codec_sw_enc_pskip(struct enc_codec_ctx_s *impl, struct hal_enc_task_s *task)
{
	struct enc_codec_ctx_s *p = NULL;
	enum vc_ret_e ret = VC_OK;

	if (impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}
	
	p = (struct enc_codec_ctx_s *)impl;
	if (p->api->sw_enc_pskip)
		ret = p->api->sw_enc_pskip(p->ctx, task);

	return ret;
}

enum vc_ret_e enc_codec_add_prefix(struct enc_codec_ctx_s *impl, struct vc_packet_s *pkt, int *length,
			    unsigned char uuid[16], const void *data, int size)
{
	struct enc_codec_ctx_s *p = NULL;
	enum vc_ret_e ret = VC_OK;

	if (pkt == NULL || data == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct enc_codec_ctx_s *)impl;

	if (p->api->add_prefix == NULL)
		return ret;

	if (p->api->add_prefix)
		ret = p->api->add_prefix(p->ctx, pkt, length, uuid, data, size);

	return ret;
}

enum vc_ret_e enc_codec_reenc_slice_hdr(struct enc_codec_ctx_s *impl, struct hal_enc_task_s *task)
{
	struct enc_codec_ctx_s *p = NULL;
	enum vc_ret_e ret = VC_OK;

	if (impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct enc_codec_ctx_s *)impl;
	if (p->api->reenc_slice_hdr)
		ret = p->api->reenc_slice_hdr(p->ctx, task);

	return ret;
}

