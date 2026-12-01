// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "vc_rc_api.h"
#include "vc_rc.h"
#include "vc_err.h"
#include "rc_debug.h"
#include "vc_mem.h"
#include "vc_common.h"
#include "jpege_rc.h"

/* h264e/h265e RC backends are not compiled on this Coda9 product; only the
 * JPEG RC backend is registered. Define ENABLE_BKE_H264X_ENC to bring the
 * legacy h264/h265 RC entries back (their .c files must also be compiled). */
#ifdef ENABLE_BKE_H264X_ENC
#include "h264e_rc.h"
#include "h265e_rc.h"
#endif

const struct rc_impl_api_s *rc_api_ops[] = {
#ifdef ENABLE_BKE_H264X_ENC
	&default_h264e,
	&default_h265e,
#endif
	&default_jpege,
};

struct vc_rc_impl_s {
	void *ctx;
	const struct rc_impl_api_s *api;
	struct rc_cfg_s cfg;
};

/* rc_debug is owned by common/rc_kernel/rc_kernel.c (always compiled); this
 * TU only references it via the extern in rc_debug.h. */

static const char default_rc_api[] = "default";

enum vc_ret_e vc_rc_init(struct vc_rc_impl_s **ctx, enum CODEC_TYPE type, const char **request_name)
{
	enum vc_ret_e ret = VC_NOK;
	struct vc_rc_impl_s *p = NULL;
	const char *name = NULL;
	struct rc_impl_api_s *api = NULL;
	unsigned int i = 0;

	if (request_name == NULL || *request_name == NULL)
		name = default_rc_api;
	else
		name = *request_name;

	rc_dbg_func("enter type %x name %s\n", type, name);

	for (i = 0; i < VC_ARRAY_SIZE(rc_api_ops); i++) {
		if (rc_api_ops[i]->type == type)
			api = (struct rc_impl_api_s *) rc_api_ops[i];
	}

	vc_assert(api);

	if (api) {
		void *rc_ctx = vc_calloc_size(void, api->ctx_size);

		p = vc_calloc(struct vc_rc_impl_s, 1);

		if (NULL == p || NULL == rc_ctx) {
			vc_err_f("failed to create context size %d\n",
				  api->ctx_size);
			VC_FREE(p);
			VC_FREE(rc_ctx);
			ret = VC_ERR_MALLOC;
		} else {
			p->ctx = rc_ctx;
			p->api = api;
			if (request_name && *request_name)
				vc_log("using rc impl %s\n", api->name);
			ret = VC_OK;
		}
	}

	*ctx = p;
	if (request_name)
		*request_name = name;

	rc_dbg_func("leave %p\n", p);

	return ret;
}

enum vc_ret_e vc_rc_deinit(struct vc_rc_impl_s *ctx)
{
	struct vc_rc_impl_s *p = (struct vc_rc_impl_s *) ctx;
	const struct rc_impl_api_s *api = p->api;
	enum vc_ret_e ret = VC_OK;

	rc_dbg_func("enter %p\n", ctx);

	if (api && api->deinit && p->ctx) {
		ret = api->deinit(p->ctx);
		VC_FREE(p->ctx);
	}

	VC_FREE(p);

	rc_dbg_func("leave %p\n", ctx);

	return ret;
}

enum vc_ret_e vc_rc_update_usr_cfg(struct vc_rc_impl_s *ctx, struct rc_cfg_s *cfg)
{
	struct vc_rc_impl_s *p = (struct vc_rc_impl_s *) ctx;
	const struct rc_impl_api_s *api = p->api;
	enum vc_ret_e ret = VC_OK;

	rc_dbg_func("enter %p\n", ctx);

	p->cfg = *cfg;

	if (api && api->init && p->ctx)
		api->init(p->ctx, &p->cfg);

	rc_dbg_func("leave %p\n", ctx);

	return ret;
}

enum vc_ret_e vc_rc_frm_check_reenc(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task)
{
	struct vc_rc_impl_s *p = (struct vc_rc_impl_s *) ctx;
	const struct rc_impl_api_s *api = p->api;

	if (!api || !api->check_reenc || !p->ctx || !task)
		return VC_OK;

	return api->check_reenc(p->ctx, task);
}

enum vc_ret_e vc_rc_frm_start(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task)
{
	struct vc_rc_impl_s *p = (struct vc_rc_impl_s *) ctx;
	const struct rc_impl_api_s *api = p->api;

	if (!api || !api->frm_start || !p->ctx || !task)
		return VC_OK;

	return api->frm_start(p->ctx, task);
}

enum vc_ret_e vc_rc_frm_end(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task)
{
	struct vc_rc_impl_s *p = (struct vc_rc_impl_s *) ctx;
	const struct rc_impl_api_s *api = p->api;

	if (!api || !api->frm_end || !p->ctx || !task)
		return VC_OK;

	return api->frm_end(p->ctx, task);
}


enum vc_ret_e vc_rc_proc_show(void *seq_file, struct vc_rc_impl_s *ctx, int chl_id)
{
	struct vc_rc_impl_s *p = (struct vc_rc_impl_s *) ctx;
	const struct rc_impl_api_s *api = p->api;

	if (!api || !api->proc_show || !p->ctx)
		return VC_OK;

	api->proc_show(seq_file, p->ctx, chl_id);
	return 0;
}

