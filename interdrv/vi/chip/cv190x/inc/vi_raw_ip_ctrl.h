#ifndef _VI_RAW_IP_CTRL_H_
#define _VI_RAW_IP_CTRL_H_

#include "vi_ctx_comm.h"

void ispblk_blc_dg_wb_config(struct isp_ctx *ctx, enum isp_blk_id_t blk_id, bool enable);
void ispblk_fusion_config(struct isp_ctx *ctx, bool enable, enum isp_fs_out_e out_sel);
void ispblk_map_curve_config(struct isp_ctx *ctx, bool enable);
void ispblk_dpc_config(struct isp_ctx *ctx, bool enable, u8 test_case);
void ispblk_dpc_set_static(struct isp_ctx *ctx, enum isp_raw_path_e path,
			   u16 offset, u32 *bps, u16 count);
void ispblk_af_config(struct isp_ctx *ctx, bool enable);
void ispblk_af_enable(struct isp_ctx *ctx, bool enable);
void ispblk_af_update(struct isp_ctx *ctx);
void ispblk_aehist_update(struct isp_ctx *ctx);
void ispblk_bnr_config(struct isp_ctx *ctx, bool enable);
void ispblk_lscr_config(struct isp_ctx *ctx, bool enable, const u16 *data, u32 size);
void ispblk_lscr_enable(struct isp_ctx *ctx, bool enable);
void ispblk_lscr_update(struct isp_ctx *ctx);
void ispblk_clsc_update(struct isp_ctx *ctx);
/* CLSC 配置（cv190x 集中式 LSC block）：config 置 enable + 调 update；dma_config 写地址。 */
void ispblk_clsc_config(struct isp_ctx *ctx, bool en);
void ispblk_clsc_dma_config(struct isp_ctx *ctx, enum sop_isp_raw raw_num, uint64_t buf_addr);
void ispblk_drc_config(struct isp_ctx *ctx, bool en);
void ispblk_drc_enable(struct isp_ctx *ctx, bool enable);
void ispblk_drc_update(struct isp_ctx *ctx);
void ispblk_cfa_config(struct isp_ctx *ctx, enum isp_blk_id_t blk_id);
void ispblk_rawtop_config(struct isp_ctx *ctx);
void ispblk_rawtop_cfg_update(struct isp_ctx *ctx, const u8 pipe);
#endif