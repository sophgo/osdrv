#ifndef __VPSS_TASK_H__
#define __VPSS_TASK_H__

#include "osal.h"
#include "vpss_ctx.h"
#include "vpss_device.h"

int vpss_create_task(struct vpss_ctx *ctx);
int vpss_destroy_task(struct vpss_ctx *ctx);

void vpss_handle_frame_done(osal_workqueue *work);
void vpss_wkup_frame_done_handle(struct vpss_job *job);

int vpss_grp_qbuf(mmf_chn_s chn, vb_blk blk, void *data);
void vpss_chn_cancel_block(struct vpss_grp_ctx *grp_ctx, vpss_chn chn_id);
int vpss_online_prepare(int working_grp, struct vpss_ctx *ctx);
void release_buffers(struct vpss_grp_ctx *grp_ctx);

#endif /* __VPSS_TASK_H__ */
