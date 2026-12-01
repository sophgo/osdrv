// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#define  MODULE_TAG "enc_hal_api"
#include "osal_types.h"
#include "vc_mem.h"
#include "vc_log.h"
#include "vc_common.h"
#include "enc_hal_api.h"
#include "hal_jpege_api.h"

/* h264e/h265e HAL backends are not compiled on this Coda9 product; only the
 * JPEG HAL backend is registered. Define ENABLE_BKE_H264X_ENC to bring the
 * legacy h264/h265 HAL entries back (their .c files must also be compiled). */
#ifdef ENABLE_BKE_H264X_ENC
#include "hal_h265e_api.h"
#include "hal_h264e_api.h"
#endif

static const struct vc_enc_hal_api_s *hw_enc_apis[] = {
#ifdef ENABLE_BKE_H264X_ENC
	&hal_h265e_api,
	&hal_h264e_api,
#endif
	&hal_jpege_api,
};

struct vc_enc_hal_impl_s {
	enum CODEC_TYPE coding;
	void *ctx;
	const struct vc_enc_hal_api_s *api;
};

enum vc_ret_e vc_enc_hal_init(struct vc_enc_hal_impl_s **ctx, struct vc_enc_hal_cfg_s *cfg)
{
	struct vc_enc_hal_impl_s *p = NULL;
	unsigned int i = 0;

	if (NULL == ctx || NULL == cfg) {
		vc_err_f("found NULL input ctx %p cfg %p\n", ctx, cfg);
		return VC_ERR_NULL_PTR;
	}
	*ctx = NULL;

	p = vc_calloc(struct vc_enc_hal_impl_s, 1);
	if (p == NULL) {
		vc_err_f("malloc failed\n");
		return VC_ERR_MALLOC;
	}

	for (i = 0; i < VC_ARRAY_SIZE(hw_enc_apis); i++) {
		if (cfg->coding == hw_enc_apis[i]->coding) {
			enum vc_ret_e ret = VC_OK;

			p->coding = cfg->coding;
			p->api = hw_enc_apis[i];
			p->ctx = vc_calloc_size(void, p->api->ctx_size);

			ret = p->api->init(p->ctx, cfg);
			if (ret) {
				vc_err_f("hal %s init failed ret %d\n",
					  hw_enc_apis[i]->name, ret);
				break;
			}
			*ctx = p;
			return VC_OK;
		}
	}

	vc_err_f("could not found coding type %d\n", cfg->coding);
	vc_free(p->ctx);
	vc_free(p);

	return VC_NOK;
}

enum vc_ret_e vc_enc_hal_deinit(struct vc_enc_hal_impl_s *ctx)
{
	struct vc_enc_hal_impl_s *p = NULL;

	if (ctx == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct vc_enc_hal_impl_s *) ctx;
	p->api->deinit(p->ctx);
	vc_free(p->ctx);
	vc_free(p);
	return VC_OK;
}

enum vc_ret_e vc_enc_hal_prepare(struct vc_enc_hal_impl_s *hal)
{
	struct vc_enc_hal_impl_s *p = NULL;

	if (hal == NULL) {
		vc_err_f("found NULL input ctx %p\n", hal);
		return VC_ERR_NULL_PTR;
	}

	p = (struct vc_enc_hal_impl_s *) hal;
	if (!p->api || !p->api->prepare)
		return VC_OK;

	return p->api->prepare(p->ctx);
}

enum vc_ret_e vc_enc_hal_set_isr_cb(struct vc_enc_hal_impl_s *hal, void *func, int chan_id)
{
	struct vc_enc_hal_impl_s *p = NULL;

	if (hal == NULL) {
		vc_err_f("found NULL input ctx %p\n", hal);
		return VC_ERR_NULL_PTR;
	}

	p = (struct vc_enc_hal_impl_s *) hal;
	if (!p->api || !p->api->set_isr_cb)
		return VC_OK;

	return p->api->set_isr_cb(p->ctx, func, chan_id);
}

#define VC_ENC_HAL_TASK_FUNC(func) \
	enum vc_ret_e vc_enc_hal_##func(struct vc_enc_hal_impl_s *hal, struct hal_enc_task_s *task) \
	{                                                                   \
		struct vc_enc_hal_impl_s *p = NULL;                                        \
		if (NULL == hal || NULL == task) {                              \
			vc_err_f("found NULL input ctx %p task %p\n", hal, task);  \
			return VC_ERR_NULL_PTR;                                    \
		}                                                               \
		p = (struct vc_enc_hal_impl_s *)hal;                                  \
		if (!p->api || !p->api->func)                                   \
			return VC_OK;                                              \
		return p->api->func(p->ctx, task);                              \
	}

VC_ENC_HAL_TASK_FUNC(gen_regs)
VC_ENC_HAL_TASK_FUNC(start)
VC_ENC_HAL_TASK_FUNC(wait)
VC_ENC_HAL_TASK_FUNC(ret_task)
VC_ENC_HAL_TASK_FUNC(sw_pskip_update)
