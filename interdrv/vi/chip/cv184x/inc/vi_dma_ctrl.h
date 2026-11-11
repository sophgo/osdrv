#ifndef VI_DMA_CTRL_H
#define VI_DMA_CTRL_H

#include "vi_ctx_comm.h"
#include "isp_queue.h"

/* mempool utilities */
void _vi_mempool_reset(struct _mempool *isp_mempool);

void _vi_pre_fe_get_dma_size(struct isp_ctx *ctx, enum sop_isp_raw raw_num);
void _vi_pre_ai_isp_get_dma_size(struct isp_ctx *ctx, enum sop_isp_raw raw_num);
void _vi_get_pipe_dma_buf_size(struct isp_ctx *ctx, const uint8_t pipe);

/* chip-specific DMA setup — chip-layer compliant (no vi_dev dependency) */
void _vi_yuv_dma_setup(struct isp_ctx *ctx, const enum sop_isp_raw raw_num);
void _isp_pre_fe_dma_setup(struct isp_ctx *ctx, enum sop_isp_raw raw_num);
void _isp_pre_ai_isp_dma_setup(struct isp_ctx *ctx, enum sop_isp_raw raw_num);
void _vi_dma_setup(struct isp_ctx *ctx, uint8_t pipe);

#endif /* VI_DMA_CTRL_H */
