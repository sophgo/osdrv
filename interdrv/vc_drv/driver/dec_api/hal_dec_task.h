/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@*.com>
 *
 */

#ifndef __HAL_DEC_TASK___
#define __HAL_DEC_TASK___
#include "vc_cfg.h"
#include "vc_packet.h"

struct hal_dec_task_s {
    unsigned int valid;

    struct vc_packet_s *input;
    unsigned int input_length;

    struct disp_frame_cfg_s *frame_cfg;

    unsigned int status;
    unsigned int error_code;

    struct dec_one_pic_cfg_s *stream_cfg;
	struct vc_buffer_s *stream_buf;
	int bs_len;
    unsigned int pts;
    unsigned int dts;

    struct venc_strm_info_s *dec_ret_info;
};



#endif