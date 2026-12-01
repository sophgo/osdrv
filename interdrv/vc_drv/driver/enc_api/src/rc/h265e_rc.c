// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#define MODULE_TAG "h265e_rc"

#include "cvi_rc_model.h"
#include "vc_cfg.h"
#include "vc_rc_api.h"

const struct rc_impl_api_s default_h265e = {
	"default",
	CODEC_H265,
	sizeof(struct rc_model_ctx_s),
	rc_model_init,
	rc_model_deinit,
	rc_model_check_reenc,
	rc_model_start,
	rc_model_end,
	rc_model_proc_show,
};

