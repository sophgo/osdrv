#ifndef _VI_SUB_IP_CTRL_H_
#define _VI_SUB_IP_CTRL_H_

#include "vi_ctx_comm.h"

void ispblk_isptop_fe_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num, bool en);
void ispblk_isptop_config(struct isp_ctx *ctx);
void isp_intr_set_mask(struct isp_ctx *ctx);
void isp_reset(struct isp_ctx *ctx);
void ispblk_preraw_vi_sel_config(struct isp_ctx *ctx);
struct _post_dbg_i ispblk_post_dbg_info(struct isp_ctx *ctx);
struct _dma_dbg_i ispblk_dma_dbg_info(struct isp_ctx *ctx);

#endif
