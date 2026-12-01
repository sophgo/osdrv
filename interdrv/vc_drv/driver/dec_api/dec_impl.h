/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@*.com>
 *
 */
#ifndef __DEC_IMPL_H__
#define __DEC_IMPL_H__

#include "vc_common.h"
#include "jpeg_dec_api.h"
#include "osal.h"
#include "vc_mem.h"
#include "vc_ring_buf.h"
#include "vc_dec_cmd.h"
#include "dec_hal_api.h"
#include "hal_dec_task.h"

struct vc_dec_inst_s {
    enum CODEC_TYPE codec;              /* Codec type */
    struct vc_dec_hal_impl_s *dec_hal;  /* Hardware HAL context */
    struct vc_dec_hal_cfg_s hal_cfg;    /* HAL configuration */
    struct vc_dec_set_cfg_s impl_cfg;   /* Implementation configuration */
    struct disp_frame_cfg_s frame_cfg;  /* Display frame configuration */
    struct dec_task *dec_task;          /* Decoder task */

    unsigned int start_flag;            /* Start flag */
    unsigned int frame_count;           /* Frame count */
    unsigned int stream_buf_size;       /* Stream buffer size */
    struct vc_buffer_s stream_buf;      /* Stream buffer */

    osal_mutex vdec_lock;               /* VDEC lock */
    osal_wait frame_wait;               /* Frame wait event */
};

#ifdef __cplusplus
extern "C" {
#endif

/* Decoder APIs */
enum vc_ret_e vc_dec_init(struct vc_dec_inst_s **dec_impl, struct init_dec_cfg_s *cfg);
enum vc_ret_e vc_dec_deinit(struct vc_dec_inst_s *dec_impl);
enum vc_ret_e vc_dec_oneframe(struct vc_dec_inst_s *dec_impl, struct dec_one_pic_cfg_s *stream_cfg, struct disp_frame_cfg_s *frame_cfg);
enum vc_ret_e vc_dec_release_frame(struct vc_dec_inst_s *dec_impl, struct disp_frame_cfg_s *frame_cfg);

#ifdef __cplusplus
}
#endif

#endif /* __DEC_IMPL_H__ */
