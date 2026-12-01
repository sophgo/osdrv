// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@*.com>
 *
 */


#define  MODULE_TAG "dec_hal_api"
#include "dec_hal_api.h"
#include "osal_types.h"
#include "vc_mem.h"
#include "vc_log.h"
#include "vc_common.h"
#include "hal_jpegd_api.h"


static const struct vc_dec_hal_api_s *hw_dec_apis[] = {
	&hal_jpegd_api,
};

struct vc_dec_hal_impl_s {
	enum CODEC_TYPE coding;
	void *ctx;
	const struct vc_dec_hal_api_s *api;
};

enum vc_ret_e vc_dec_hal_init(struct vc_dec_hal_impl_s **ctx, struct vc_dec_hal_cfg_s *cfg)
{
	struct vc_dec_hal_impl_s *p = NULL;
	unsigned int i = 0;

	if (NULL == ctx || NULL == cfg) {
		vc_err_f("found NULL input ctx %p cfg %p\n", ctx, cfg);
		return VC_ERR_NULL_PTR;
	}
	*ctx = NULL;

	p = vc_calloc(struct vc_dec_hal_impl_s, 1);
	if (p == NULL) {
		vc_err_f("malloc failed\n");
		return VC_ERR_MALLOC;
	}
	for (i = 0; i < VC_ARRAY_SIZE(hw_dec_apis); i++) {
		if (cfg->coding == hw_dec_apis[i]->coding) {
			enum vc_ret_e ret = VC_OK;
			p->coding = cfg->coding;
			p->api = hw_dec_apis[i];
			p->ctx = vc_calloc_size(void, p->api->ctx_size);

			ret = p->api->init(p->ctx, cfg);
			if (ret) {
				vc_err_f("hal %s init failed ret %d\n",
					  hw_dec_apis[i]->name, ret);
				break;
			}
			*ctx = p;
			return VC_OK;
		}
	}

	vc_free(p->ctx);
	vc_free(p);

	return VC_NOK;
}

enum vc_ret_e vc_dec_hal_deinit(struct vc_dec_hal_impl_s *ctx)
{
	struct vc_dec_hal_impl_s *p = NULL;

	if (ctx == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	p = (struct vc_dec_hal_impl_s *) ctx;
	p->api->deinit(p->ctx);
	vc_free(p->ctx);
	vc_free(p);
	return VC_OK;
}

enum vc_ret_e vc_dec_hal_prepare(struct vc_dec_hal_impl_s *hal)
{
	struct vc_dec_hal_impl_s *p = NULL;

	if (hal == NULL) {
		vc_err_f("found NULL input ctx %p\n", hal);
		return VC_ERR_NULL_PTR;
	}

	p = (struct vc_dec_hal_impl_s *) hal;
	if (!p->api || !p->api->prepare)
		return VC_OK;

	return p->api->prepare(p->ctx);
}

#define VC_DEC_HAL_TASK_FUNC(func) \
	enum vc_ret_e vc_dec_hal_##func(struct vc_dec_hal_impl_s *hal, struct hal_dec_task_s *task) \
	{                                                                   \
		struct vc_dec_hal_impl_s *p = NULL;                                        \
		if (NULL == hal || NULL == task) {                              \
			vc_err_f("found NULL input ctx %p task %p\n", hal, task);  \
			return VC_ERR_NULL_PTR;                                    \
		}                                                               \
		p = (struct vc_dec_hal_impl_s *)hal;                                  \
		if (!p->api || !p->api->func)                                   \
			return VC_OK;                                              \
		return p->api->func(p->ctx, task);                              \
	}

VC_DEC_HAL_TASK_FUNC(gen_regs)
VC_DEC_HAL_TASK_FUNC(start)
VC_DEC_HAL_TASK_FUNC(wait)
VC_DEC_HAL_TASK_FUNC(ret_task)