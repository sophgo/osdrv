// SPDX-License-Identifier: GPL-2.0+
/*
* Copyright (c) 2023 * Technologies Inc.
*
* author:
*   <*@*.com>
*
*/

#include "dec_impl.h"
#include "vc_common.h"
#include "vc_mem.h"
#include "osal.h"
#include "vc_log.h"
#include "vc_err.h"

#define DEC_MAX_FRAME_BUF 16

struct dec_task {
    unsigned int seq_idx;
    struct hal_dec_task_s hal_task;
};

#define JPEG_DEC_STREAM_BUF_SIZE (512 * 1024)
enum vc_ret_e vc_dec_init(struct vc_dec_inst_s **dec_impl, struct init_dec_cfg_s *cfg)
{
    enum vc_ret_e ret = VC_OK;
    enum CODEC_TYPE coding = cfg->codec;
    struct vc_dec_inst_s *p = NULL;
    struct vc_dec_hal_impl_s *dec_hal = NULL;
    struct vc_dec_hal_cfg_s dec_hal_cfg;

    if (dec_impl == NULL || cfg == NULL) {
        vc_err("Invalid input to vc_dec_init\n");
        return VC_ERR_NULL_PTR;
    }

    *dec_impl = NULL;
    p = vc_calloc(struct vc_dec_inst_s, 1);
    if (p == NULL) {
        vc_err("Failed to allocate memory for decoder instance\n");
        return VC_ERR_MALLOC;
    }

    osal_mutex_init(&p->vdec_lock);
    osal_wait_init(&p->frame_wait);

    dec_hal_cfg.cfg = &p->impl_cfg;
    dec_hal_cfg.coding = coding;
    // ROI param
    dec_hal_cfg.cfg->roi_enable = cfg->roi_enable;
    dec_hal_cfg.cfg->roi_width = cfg->roi_width;
    dec_hal_cfg.cfg->roi_height = cfg->roi_height;
    dec_hal_cfg.cfg->roi_offset_x = cfg->roi_offset_x;
    dec_hal_cfg.cfg->roi_offset_y = cfg->roi_offset_y;

    // Rotation Angle (0, 90, 180, 270)
    dec_hal_cfg.cfg->rot_angle = cfg->rot_angle;
    // mirror direction (0-no mirror, 1-vertical, 2-horizontal,
    // 3-both)

    dec_hal_cfg.cfg->mir_dir = cfg->mir_dir;
    dec_hal_cfg.cfg->i_hor_scale_mode = cfg->i_hor_scale_mode;
    dec_hal_cfg.cfg->i_ver_scale_mode = cfg->i_ver_scale_mode;
    // dec_hal_cfg.cfg->i_data_len = cfg->i_data_len;
    dec_hal_cfg.cfg->dec_info.chroma_interleave = cfg->dec_buf.chroma_interleave;

    p->dec_task = vc_calloc(struct dec_task, 1);
    if (p->dec_task == NULL) {
        vc_err("Failed to allocate memory for dec_task\n");
        ret = VC_ERR_MALLOC;
        goto ERR_RET;
    }
    p->codec = coding;

    *dec_impl = p;
    ret = vc_dec_hal_init(&dec_hal, &dec_hal_cfg);
    if (ret) {
        vc_err("Failed to initialize decoder HAL\n");
        goto ERR_RET;
    }
    p->dec_hal = dec_hal;
    p->hal_cfg = dec_hal_cfg;

    if (!cfg->bitstream_buf_size) {
        p->stream_buf_size = JPEG_DEC_STREAM_BUF_SIZE;
        vc_log("cfg bs size 0 Use default stream buffer size: %d\n",
            JPEG_DEC_STREAM_BUF_SIZE);
    } else {
        p->stream_buf_size = cfg->bitstream_buf_size;
    }
    if (vc_buffer_alloc(NULL, &p->stream_buf, p->stream_buf_size, "stream_buf")) {
        vc_err("Failed to allocate stream buffer\n");
        ret = VC_ERR_MALLOC;
        goto ERR_RET;
    }

    return ret;

ERR_RET:
    vc_dec_deinit(p);
    return ret;
}

enum vc_ret_e vc_dec_deinit(struct vc_dec_inst_s *dec_impl)
{
    if (dec_impl == NULL) {
        vc_err("Invalid decoder instance\n");
        return VC_ERR_NULL_PTR;
    }
    if (dec_impl->dec_task) {
        vc_free(dec_impl->dec_task);
    }
    if (dec_impl->dec_hal) {
        vc_dec_hal_deinit(dec_impl->dec_hal);
        dec_impl->dec_hal = NULL;
    }
    // osal_mutex_destroy(&dec_impl->vdec_lock);
    // osal_wait_destroy(&dec_impl->frame_wait);
    vc_buffer_free(&dec_impl->stream_buf);
    vc_free(dec_impl);
    return VC_OK;
}



enum vc_ret_e vc_dec_oneframe(struct vc_dec_inst_s *dec_impl, struct dec_one_pic_cfg_s *stream_cfg, struct disp_frame_cfg_s *frame_cfg)
{
    struct dec_task *task = (struct dec_task *)dec_impl->dec_task;
    struct vc_dec_hal_impl_s *hal = dec_impl->dec_hal;
    struct hal_dec_task_s *hal_task = (struct hal_dec_task_s *)&task->hal_task;
    enum vc_ret_e ret = VC_OK;

    if (!dec_impl || !stream_cfg) {
        vc_err("Invalid input to vc_dec_oneframe\n");
        return VC_ERR_NULL_PTR;
    }
    osal_mutex_lock(&dec_impl->vdec_lock);
    if (stream_cfg->bs_len > dec_impl->stream_buf_size) {
        vc_buffer_free(&dec_impl->stream_buf);
        if (vc_buffer_alloc(NULL, &dec_impl->stream_buf, 2 * stream_cfg->bs_len, "stream_buf")) {
            vc_err("Failed to allocate stream buffer\n");
            osal_mutex_unlock(&dec_impl->vdec_lock);
            return VC_ERR_NULL_PTR;
        }
        dec_impl->stream_buf_size = 2 * stream_cfg->bs_len;
    }
    osal_memcpy((void *)dec_impl->stream_buf.ptr, stream_cfg->bs_addr, stream_cfg->bs_len);
    vc_buffer_flush_cache(&dec_impl->stream_buf);

    hal_task->stream_cfg = stream_cfg;
    hal_task->stream_buf = &dec_impl->stream_buf;
    hal_task->bs_len  = stream_cfg->bs_len;
    hal_task->frame_cfg = frame_cfg;
    ret = vc_dec_hal_gen_regs(hal, hal_task);
    if (ret) {
        vc_err("vc_dec_hal_gen_regs :%-4d failed return %d", __LINE__, ret);
        goto TASK_DONE;
    }
    ret = vc_dec_hal_start(hal, hal_task);
    if (ret) {
        vc_err("vc_dec_hal_start :%-4d failed return %d", __LINE__, ret);
        goto TASK_DONE;
    }

    ret = vc_dec_hal_wait(hal, hal_task);
    if (ret) {
        vc_err("vc_dec_hal_wait :%-4d failed return %d", __LINE__, ret);
        goto TASK_DONE;
    }
TASK_DONE:
    osal_mutex_unlock(&dec_impl->vdec_lock);
    return ret;
}

enum vc_ret_e vc_dec_release_frame(struct vc_dec_inst_s *dec_impl, struct disp_frame_cfg_s *frame_cfg)
{
    if (!dec_impl || !frame_cfg) {
        vc_err("Invalid input to vc_dec_release_frame\n");
        return VC_ERR_NULL_PTR;
    }
    return VC_OK;
}
