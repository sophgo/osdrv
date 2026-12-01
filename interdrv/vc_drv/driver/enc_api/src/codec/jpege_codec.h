// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __JPEGE_CODEC__H__
#define __JPEGE_CODEC__H__
#include "vc_enc_cmd.h"
#include "vc_err.h"
#include "vc_log.h"
#include "vc_bitwrite.h"
#include "vc_rc_cfg.h"
#include "vc_packet.h"

#include "vc_cfg.h"

struct jpege_ctx_s {
	struct vc_enc_set_cfg_s *cfg;
	unsigned int init_cfg_done;
	// protocol handle,to be used
};
#endif