/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VC_RC_API_H__
#define __VC_RC_API_H__
#include "vc_cfg.h"
#include "vc_rc_cfg.h"
#include "vc_err.h"
/*
 * Different rate control strategy will be implemented by different API config
 */
struct rc_impl_api_s {
	char            *name;
	enum CODEC_TYPE       type;
	unsigned int          ctx_size;

	enum vc_ret_e         (*init)(void *ctx, struct rc_cfg_s *cfg);
	enum vc_ret_e         (*deinit)(void *ctx);

	enum vc_ret_e         (*check_reenc)(void *ctx, struct enc_rc_task_s *task);

	/*
	 * frm_start -  frame level rate control frm_start.
	 *              The struct enc_rc_task_info_s will be output to hal for hardware to implement.
	 * frm_end   -  frame level rate control frm_end.
	 *              The struct enc_rc_task_info_s is returned for real quality and bitrate.
	 */
	enum vc_ret_e         (*frm_start)(void *ctx, struct enc_rc_task_s *task);
	enum vc_ret_e         (*frm_end)(void *ctx, struct enc_rc_task_s *task);

	/*
	 * proc_show - rc debug info show
	 *
	 */
	void            (*proc_show)(void *seq_file, void *ctx, int chl_id);
};
#endif
