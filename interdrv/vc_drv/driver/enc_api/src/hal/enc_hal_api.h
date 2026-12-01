/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __ENC_HAL_API_H__
#define __ENC_HAL_API_H__

#include "vc_enc_cmd.h"
#include "hal_enc_task.h"
#include "vc_err.h"
#include "vc_cfg.h"

struct vc_enc_hal_cfg_s {
	enum CODEC_TYPE coding;         /* Codec type */
	struct vc_enc_set_cfg_s *cfg;   /* Encoder configuration */
};

struct vc_enc_hal_api_s {
	char *name;                     /* API name */
	enum CODEC_TYPE coding;         /* Codec type */
	unsigned int ctx_size;          /* Context size */
	unsigned int flag;              /* Flags */

	enum vc_ret_e (*init)(void *ctx, struct vc_enc_hal_cfg_s *cfg);
	enum vc_ret_e (*deinit)(void *ctx);

	/* Prepare encoder after configuration */
	enum vc_ret_e (*prepare)(void *ctx);
	/* Generate hardware registers */
	enum vc_ret_e (*gen_regs)(void *ctx, struct hal_enc_task_s *task);
	/* Start hardware encoding */
	enum vc_ret_e (*start)(void *ctx, struct hal_enc_task_s *task);
	/* Wait for hardware completion */
	enum vc_ret_e (*wait)(void *ctx, struct hal_enc_task_s *task);
	/* Retrieve results from hardware */
	enum vc_ret_e (*ret_task)(void *ctx, struct hal_enc_task_s *task);
	enum vc_ret_e (*sw_pskip_update)(void *ctx, struct hal_enc_task_s *task);
	enum vc_ret_e (*set_isr_cb)(void *ctx, void *func, int chan_id);
};

struct vc_enc_hal_impl_s;

#ifdef __cplusplus
extern "C" {
#endif

enum vc_ret_e vc_enc_hal_init(struct vc_enc_hal_impl_s **ctx, struct vc_enc_hal_cfg_s *cfg);
enum vc_ret_e vc_enc_hal_deinit(struct vc_enc_hal_impl_s *ctx);

/* Prepare encoder after configuration */
enum vc_ret_e vc_enc_hal_prepare(struct vc_enc_hal_impl_s *ctx);
/* Generate hardware registers */
enum vc_ret_e vc_enc_hal_gen_regs(struct vc_enc_hal_impl_s *ctx, struct hal_enc_task_s *task);

/* Start encoding and wait for completion */
enum vc_ret_e vc_enc_hal_start(struct vc_enc_hal_impl_s *ctx, struct hal_enc_task_s *task);
enum vc_ret_e vc_enc_hal_wait(struct vc_enc_hal_impl_s *ctx, struct hal_enc_task_s *task);
/* Retrieve hardware results */
enum vc_ret_e vc_enc_hal_ret_task(struct vc_enc_hal_impl_s *ctx, struct hal_enc_task_s *task);
enum vc_ret_e vc_enc_hal_sw_pskip_update(struct vc_enc_hal_impl_s *ctx, struct hal_enc_task_s *task);
enum vc_ret_e vc_enc_hal_set_isr_cb(struct vc_enc_hal_impl_s *ctx, void *func, int chan_id);
#ifdef __cplusplus
}
#endif
#endif /*__ENC_HAL_API_H__*/
