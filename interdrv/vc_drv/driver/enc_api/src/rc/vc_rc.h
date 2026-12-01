/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VC_RC_H__
#define __VC_RC_H__

#include "vc_err.h"
#include "vc_rc_cfg.h"

#ifdef __cplusplus
extern "C" {
#endif

enum vc_ret_e vc_rc_init(struct vc_rc_impl_s **ctx, enum CODEC_TYPE type, const char **request_name);
enum vc_ret_e vc_rc_deinit(struct vc_rc_impl_s *ctx);

/* update rc control  */
enum vc_ret_e vc_rc_update_usr_cfg(struct vc_rc_impl_s *ctx, struct rc_cfg_s *cfg);

/* Frame rate conversion */
enum vc_ret_e vc_rc_frm_check_drop(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task);
/* Frame reenc check */
enum vc_ret_e vc_rc_frm_check_reenc(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task);

/* Frame level rate and quality control */
enum vc_ret_e vc_rc_frm_start(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task);
enum vc_ret_e vc_rc_frm_end(struct vc_rc_impl_s *ctx, struct enc_rc_task_s *task);

enum vc_ret_e vc_rc_proc_show(void *seq_file, struct vc_rc_impl_s *ctx, int chl_id);
#ifdef __cplusplus
}
#endif

#endif
