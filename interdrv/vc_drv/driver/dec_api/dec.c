// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@*.com>
 *
 */

#include "vc_log.h"
#include "vc_common.h"
#include "osal.h"
#include "vc_cfg.h"
#include "vc_err.h"
#include "vc_dec_debug.h"
#include "dec_impl.h"

unsigned int vc_dec_debug;

#ifndef UNREFERENCED_PARAM
#define UNREFERENCED_PARAM(x) ((void)(x))
#endif

static void *jpg_dec_open(struct init_dec_cfg_s *init_dec_cfg)
{
    struct vc_dec_inst_s *dec_inst = NULL;
    enum vc_ret_e ret = VC_OK;

    dec_dbg_func("\n");
    ret = vc_dec_init(&dec_inst, init_dec_cfg);
    if (ret) {
        vc_err("Failed to initialize JPEG decoder\n");
        return NULL;
    }
    return dec_inst;
}

static int jpg_dec_close(void *handle)
{
    struct vc_dec_inst_s *dec_inst = (struct vc_dec_inst_s *)handle;

    dec_dbg_func("\n");
    vc_dec_deinit(dec_inst);
    return VC_OK;
}

static int jpg_dec_one_pic(void *handle, struct dec_one_pic_cfg_s *stream_cfg, int milli_sec)
{
    struct vc_dec_inst_s *dec_inst = (struct vc_dec_inst_s *)handle;
    struct disp_frame_cfg_s frame_cfg;
    int ret = 1;

    dec_dbg_func("\n");
    if (!stream_cfg) {
        vc_err("Invalid picture configuration\n");
        return VC_ERR_VALUE;
    }
    ret = vc_dec_oneframe(dec_inst, stream_cfg, &frame_cfg);
    // vc_buffer_invalid_cache(&dec_inst->frame_buf_y);
    // vc_buffer_invalid_cache(&dec_inst->frame_buf_cb);
    // vc_buffer_invalid_cache(&dec_inst->frame_buf_cr);

    // to do?
    // after parse header, you get width and height, so parse header and dec_oneframe should be split
    // first, pasre header, get width and height, then malloc frame_buf
    // second, vc_dec_frame
    frame_cfg.width = dec_inst->impl_cfg.dec_info.width;
    frame_cfg.height = dec_inst->impl_cfg.dec_info.height;
    frame_cfg.stride_y = dec_inst->impl_cfg.dec_info.stride_y;
    frame_cfg.format   = dec_inst->impl_cfg.dec_info.format;
    frame_cfg.packed_format = dec_inst->impl_cfg.dec_info.packed_format;
    frame_cfg.cbcr_interleave = dec_inst->impl_cfg.dec_info.chroma_interleave;

    dec_inst->frame_cfg = frame_cfg;
    if (ret == VC_DROP_FRAM) {
        vc_log("Frame dropped\n");
        ret = VC_ERROR_DROP_FRAME;
    }
    return ret;
}

static int jpg_get_frame(void *handle, struct disp_frame_cfg_s *frame_cfg, int milli_sec)
{
    struct vc_dec_inst_s *dec_inst = (struct vc_dec_inst_s *)handle;

    dec_dbg_func("\n");
    if (!frame_cfg) {
        vc_err("Invalid frame configuration\n");
        return VC_ERR_VALUE;
    }

    osal_memcpy(frame_cfg, &dec_inst->frame_cfg, sizeof(struct disp_frame_cfg_s));


    return VC_OK;
}

static int jpg_release_frame(void *handle, struct disp_frame_cfg_s *frame_cfg)
{
    struct vc_dec_inst_s *dec_inst = (struct vc_dec_inst_s *)handle;

    dec_dbg_func("\n");
    if (!frame_cfg) {
        vc_err("Invalid frame configuration\n");
        return VC_ERR_VALUE;
    }
    vc_dec_release_frame(dec_inst, frame_cfg);
    return VC_OK;
}

static int jpg_dec_ioctl(void *handle, int op, void *arg)
{
    // struct vc_dec_inst_s *dec_inst = (struct vc_dec_inst_s *)handle;
    int ret = 0;

    dec_dbg_func("\n");
    switch (op) {

    default:
        vc_err("Unsupported IOCTL operation: %d\n", op);
        break;
    }
    return ret;
}

const struct vdec_dev_api dec_api = {
    .dev_type = ENC_BKE_DEV,
    .dev_open = jpg_dec_open,
    .dev_close = jpg_dec_close,
    .dev_dec_one_pic = jpg_dec_one_pic,
    .dev_get_frame = jpg_get_frame,
    .dev_release_frame = jpg_release_frame,
    .dev_ioctl = jpg_dec_ioctl,
};
