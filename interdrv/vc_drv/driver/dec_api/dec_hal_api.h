/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@*.com>
 *
 */

#ifndef __DEC_HAL_API_H__
#define __DEC_HAL_API_H__


#include "hal_dec_task.h"
#include "vc_err.h"
#include "vc_cfg.h"


struct vc_dec_hal_cfg_s {
	enum CODEC_TYPE coding;         /* Codec type */
	struct vc_dec_set_cfg_s *cfg;   /* Decoder configuration */
};


struct vc_dec_hal_api_s {
	char *name;                     /* API name */
	enum CODEC_TYPE coding;         /* Codec type */
	unsigned int ctx_size;          /* Context size */
	unsigned int flag;              /* Flags */

	enum vc_ret_e (*init)(void *ctx, struct vc_dec_hal_cfg_s *cfg);
	enum vc_ret_e (*deinit)(void *ctx);

	/* Prepare decoder after configuration */
	enum vc_ret_e (*prepare)(void *ctx);
	/* Generate hardware registers */
	enum vc_ret_e (*gen_regs)(void *ctx, struct hal_dec_task_s *task);
	/* Start hardware decoding */
	enum vc_ret_e (*start)(void *ctx, struct hal_dec_task_s *task);
	/* Wait for hardware completion */
	enum vc_ret_e (*wait)(void *ctx, struct hal_dec_task_s *task);
	/* Retrieve results from hardware */
	enum vc_ret_e (*ret_task)(void *ctx, struct hal_dec_task_s *task);
};


struct vc_dec_hal_impl_s;

#ifdef __cplusplus
extern "C" {
#endif


/* Decoder HAL APIs */
enum vc_ret_e vc_dec_hal_init(struct vc_dec_hal_impl_s **ctx, struct vc_dec_hal_cfg_s *cfg);
enum vc_ret_e vc_dec_hal_deinit(struct vc_dec_hal_impl_s *ctx);

/* Prepare decoder after configuration */
enum vc_ret_e vc_dec_hal_prepare(struct vc_dec_hal_impl_s *ctx);
/* Generate hardware registers */
enum vc_ret_e vc_dec_hal_gen_regs(struct vc_dec_hal_impl_s *ctx, struct hal_dec_task_s *task);

/* Start decoding and wait for completion */
enum vc_ret_e vc_dec_hal_start(struct vc_dec_hal_impl_s *ctx, struct hal_dec_task_s *task);
enum vc_ret_e vc_dec_hal_wait(struct vc_dec_hal_impl_s *ctx, struct hal_dec_task_s *task);
/* Retrieve hardware results */
enum vc_ret_e vc_dec_hal_ret_task(struct vc_dec_hal_impl_s *ctx, struct hal_dec_task_s *task);


#ifdef __cplusplus
}
#endif


#endif
