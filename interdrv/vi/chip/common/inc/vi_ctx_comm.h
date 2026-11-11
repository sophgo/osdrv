/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _VI_CTX_COMM_H_
#define _VI_CTX_COMM_H_

/*
 * vi_ctx_comm.h — common-layer adaptation layer for chip-specific types
 *
 * vi_ip_comm.h (resolved via ccflags to the current chip) provides _membuf /
 * isp_buf_addrs / isp_buf_sync and other chip-specific hardware types whose
 * layout varies per generation.  This header builds on top of them to define
 * the shared logical context structs that mirror the driver-layer vi_ctx.h
 * hierarchy:
 *
 *   vi_ctx.h (driver)          vi_ctx_comm.h (chip)
 *   ──────────────────         ────────────────────────────────────────────
 *   vi_dev_ctx                 struct csi_input  (per-CSI-device context)
 *   vi_pipe_ctx                struct isp_pipe   (per-ISP-pipe context)
 *   vi_ctx                     struct isp_ctx    (top-level chip context)
 *
 * The #include "vi_ip_comm.h" below is a known and reasonable layering
 * exception: _membuf is directly embedded in isp_ctx, and its buffer layout
 * differs per chip, so this dependency cannot be broken.  This header is
 * by design the adaptation layer where common-layer logic meets chip-specific
 * hardware types.
 *
 * Consumers should include THIS file instead of vi_ip_comm.h directly.
 */
#include "vi_ip_comm.h"
#include "isp_queue.h"

/* =========================================================================
 * CSI BRIDGE LAYER
 * Types that belong to the CSI / sensor-input side of the VI subsystem.
 * ========================================================================= */

/*
 * struct csi_geometry - CSI bridge geometry configuration
 * Groups all width/height and crop parameters for a single
 * CSI raw input path to improve cohesion within _csi_cfg.
 */
struct csi_geometry {
	u32			csibdg_width;
	u32			csibdg_height;
	u32			max_width;
	u32			max_height;
	struct vi_rect		crop[ISP_FE_CHN_MAX];
	struct vi_rect		rawdump_crop[ISP_FE_CHN_MAX];
};

/*
 * struct csi_frame_ctrl - CSI frame drop / receive control
 * Separates frame-rate throttling and frame-count tracking from
 * the geometry description in _csi_cfg.
 */
struct csi_frame_ctrl {
	u32			drop_ref_frm_num;
	u32			drop_frm_cnt;
	u32			rx_frm_cnt;
	u32			rx_ref_frm_num;
	u32			reset_frm;
	u8			patgen_fps;
};

struct csi_gpio {
	bool enable;
	void *handle; /* gpio handle just for alios, linux no use*/
	s32 port;
	s32 pin;
	s32 pol;
};

struct csi_snr_array {
	enum sop_isp_raw cur_raw;
	struct csi_gpio gpio[VI_MAX_DEV_SWITCH_DEPTH];
};

struct _csi_switch_info {
	u8 pre_idx;
	u8 cur_idx;
	u8 cur_nums;

	struct csi_snr_array snr_arr[VI_MAX_DEV_SWITCH_NUM];
};

struct _csi_cfg {
	struct csi_geometry	geom;
	struct csi_frame_ctrl	frm;

	enum sop_isp_raw	phy_raw;
	struct _csi_switch_info	switch_info;
	enum isp_bayer_type_e	rgb_color_mode_pre_crop;
	enum isp_bayer_type_e	rgb_color_mode;
	enum isp_scene_e	scene_mode;
	enum _vi_intf_mode_e	inf_mode;
	enum _vi_work_mode_e	mux_mode;
	enum _vi_yuv_data_seq_e data_seq;
	struct _ai_cfg		ai_cfg;

	osal_atomic		clsc_en[ISP_FE_CHN_MAX];

	u8			chn_num;
	u8			bind_dev;
	u8			bind_pipe[ISP_FE_CHN_MAX];
	bool			is_pre_fe_buf_single;

	u32			is_mux_dev		: 1;
	u32			is_patgen_en		: 1;
	u32			is_yuv_sensor		: 1;
	u32			is_422_to_420		: 1;
	u32			is_bt_demux		: 1;
	u32			is_stagger_vsync	: 1;
	u32			is_hdr_on		: 1;
	u32			is_ctrl_inited		: 1;
	u32			is_enable		: 1;
	u32			is_drop_next_frame	: 1;
	u32			is_bind			: 1;
	u32			is_ai_isp		: 1;
	u32			is_dpcm_on		: 1;
	u32			is_tile_en		: 1;
};

struct isp_cmdq_buf {
	u64 phy_addr;
	void *vir_addr;
	u32 buf_size;
	u16 cmd_idx;
};

/* =========================================================================
 * ISP PIPELINE LAYER
 * Types that belong to the post-raw ISP processing side of the VI subsystem.
 * ========================================================================= */

/* DRC per-frame 输入（tuning cache，所有 tile 同值；非 tile 也读此）。
 * 原塞在 per-tile 的 isp_drc_tile_cfg.sw_m1/sh_m1，靠对所有 tile 复制同值 hack；
 * 现上提至 pipe cfg，语义为 per-frame。 */
struct isp_drc_frame_cfg {
	u32	sw_m1;	/* drc_subimg_width  */
	u32	sh_m1;	/* drc_subimg_height */
};

/* AE per-frame 输入（tuning cache，所有 tile 同值；非 tile 也读此）。
 * 对应 Excel AE sheet normal-mode (D 列)。 */
struct isp_ae_frame_cfg {
	u32	nm_offsetx;	/* normal offsetx (Excel D20=1) */
	u32	nm_offsety;	/* normal offsety (Excel D21=5) */
	u32	nm_numx_m1;	/* normal numx_m1 (Excel D22=33) */
	u32	nm_numy_m1;	/* normal numy_m1 (Excel D23=29) */
};

/* AF per-frame input. In tile mode the block counts are full-image values:
 * block_num_x is split across the left/right tiles and block_num_y is split
 * across tile rows. Block width/height are derived from these inputs.
 */
struct isp_af_frame_cfg {
	u32	offset_x;
	u32	offset_y;
	u32	block_num_x;
	u32	block_num_y;
};

/* LDCI per-frame 输入（tuning cache，所有 tile 同值；非 tile/tile 都读此）。
 * 对应 Excel LDCI sheet normal-mode。 */
struct isp_ldci_frame_cfg {
	u32	blk_num_h_fullimage;
	u32	blk_num_v_fullimage;
	u32	histsample_step;
	u32	pixel_align;	/* Excel 定值 4 */
	u32	roi_x, roi_y, roi_w, roi_h;
};

struct _isp_cfg {
	enum isp_bayer_type_e	rgb_color_mode;
	enum isp_scene_e	scene_mode;

	/*isp info*/
	u8			bind_raw;
	/*bit[chn]*/
	u8			chn_enable;
	u32			post_img_w;
	u32			post_img_h;
	u32			cnr_pre_scale_shift;
	u32			cnr_cur_scale_shift;
	u32			cnr_scale_shift;

	u32			bypass_num;
	u32			isp_reset_frm;
	u32			first_frm_cnt;

	u32			resize_w;
	u32			resize_h;
	osal_atomic		resize_en;
	osal_atomic		ai_isp_en;

	struct vi_rect		crop;
	struct vi_rect		crop_se;

	struct vi_rect		postout_crop;

	struct isp_cmdq_buf	cmdq_buf;
	osal_timeval		tv;

	bool			first_frm_rst;

	/*csi info*/
	u32			is_yuv_sensor		: 1;
	u32			is_hdr_on		: 1;
	u32			is_bind			: 1;
	u32			is_uv_swap		: 1;

	u32			is_fbc_on		: 1;
	u32			is_3dnr_on		: 1;
	u32			is_offline_scaler	: 1;
	u32			is_postout_crop		: 1;
	u32			is_enable		: 1;
	u32			is_dpcm_on		: 1;

	/* per-frame 输入（tuning cache，所有 tile 同值；非 tile 也读此）。
	 * 仿 cnr_*_scale_shift 范式：per-frame tunable 上提至 pipe cfg，
	 * 不再塞进 per-tile 的 isp_drc_tile_cfg 靠复制同值 hack。 */
	struct isp_drc_frame_cfg	drc;
	struct isp_ae_frame_cfg		ae;
	struct isp_af_frame_cfg		af;
	struct isp_ldci_frame_cfg	ldci;
};

/*
 * struct _mempool - linear bump allocator for chip DMA memory
 * @base:     physical base address of the pool
 * @size:     total capacity in bytes
 * @byteused: bytes consumed so far (bump pointer offset)
 */
struct _mempool {
	u64 base;
	u32 size;
	u32 byteused;
	u8 err;
};

/* =========================================================================
 * CONTAINER LAYER — isp_ctx aggregates csi_input[] and isp_pipe[]
 * ========================================================================= */

/**
 * struct isp_hw_slot - hardware routing key for the current dispatched frame
 * Groups the three indices that always move together when a buffer is handed
 * off to the post-raw pipeline: which CSI input, which FE channel, and which
 * ISP pipe are active for that frame.
 */
struct isp_hw_slot {
	enum sop_isp_raw		raw_num;
	enum sop_isp_fe_chn_num		chn_num;
	u8				pipe;
};

/**
 * struct isp_img_size - image width/height pair
 * A tiny helper that keeps width and height together to reduce the number of
 * individual assignments and make call-sites that pass both dimensions cleaner.
 */
struct isp_img_size {
	u32 w;
	u32 h;
};

/**
 * struct isp_dispatch_ctx - per-frame ISP dispatch context
 * Snapshot of all routing metadata written at buffer hand-off time and
 * consumed throughout the post-raw processing of that frame.  Replaces the
 * flat _isp_cfg_info.  Uses isp_hw_slot for the three routing indices and
 * isp_img_size for the image dimensions so related fields travel together.
 */
struct isp_dispatch_ctx {
	struct isp_hw_slot	slot;
	struct isp_img_size	img;
	struct _ai_cfg		ai_cfg;
	u64			pts;

	u32			is_ai_isp	: 1;
	u32			is_hdr_on	: 1;
	u32			is_yuv		: 1;
};

/**
 * struct csi_input - per-CSI-device input context
 * Encapsulates everything belonging to one physical CSI/sensor input path:
 * bridge geometry & frame-drop control (cfg), the raw-buffer memory pool
 * (mempool), the DMA buffer pool (bufpool), and the channel-stream number.
 * Stored as ctx->csi[ISP_PRERAW_MAX], one entry per physical sensor input.
 */
struct csi_input {
	struct _csi_cfg		cfg;
	struct _mempool		mempool;
	struct _membuf		bufpool;
	struct isp_queue	*out_q;		 /* driver-layer FE output queue array */
	struct isp_queue	*ai_isp_out_q;	 /* driver-layer AI-ISP output queue array */
	u8			chn_str_num;
};

#include "vi_tile_ops.h"

/**
 * struct isp_pipe - per-ISP-pipe processing context
 * Encapsulates the post-raw ISP pipeline configuration (cfg), memory pool
 * (mempool), and DMA buffer pool (bufpool) for a single ISP processing pipe.
 * Multiple CSI inputs can be multiplexed onto the same pipe (e.g. WDR mode).
 * Stored as ctx->pipe[VI_MAX_PIPE_NUM], one entry per ISP pipe instance.
 */
struct isp_pipe {
	struct _isp_cfg		cfg;
	struct _mempool		mempool;
	struct _membuf		bufpool;
	struct tile_hw_param	hw_param;
	u8			tile_idx;	/* 当前 tile 索引 (0..tile_num-1), tile mode 用 */
};

struct isp_ctx {
	uintptr_t		*phys_regs;

	struct csi_input	csi[ISP_PRERAW_MAX];  /* one per physical sensor input */
	struct isp_pipe		pipe[VI_MAX_PIPE_NUM]; /* one per ISP processing pipe  */

	u8			virt_raw_offset;
	u8			bind_raw[VI_MAX_DEV_NUM];
	u8			csi_patgen_en[VI_MAX_DEV_NUM];
	osal_atomic		is_post_done;

	struct _isp_dg_info	dg_info;
	struct isp_dispatch_ctx	cfg_info;  /* active-frame routing snapshot */

	u32			is_multi_sensor     : 1;
	u32			is_hdr_on           : 1;
	u32			is_3dnr_on          : 1;
	u32			is_offline_postraw  : 1;
	u32			is_sublvds_path     : 1;
	u32			is_fbc_on           : 1;
	u32			is_ctrl_inited      : 1;
	u32			is_slice_buf_on     : 1;
	u32			is_rawreplay        : 1;
	u32			is_ai_isp           : 1;
};

/**********************************************************
 *	SW scenario path check APIs
 **********************************************************/
u32 _is_fe_post_offline(struct isp_ctx *ctx);
u32 _is_fe_post_slice(struct isp_ctx *ctx);
u32 _is_all_online(struct isp_ctx *ctx);
u32 _is_post_sc_online(struct isp_ctx *ctx, uint8_t pipe);

/* map virtual raw_num to physical raw_num (chip-agnostic, reads ctx->csi[].cfg) */
static inline enum sop_isp_raw find_phy_raw_num(struct isp_ctx *ctx,
						enum sop_isp_raw raw_num)
{
	if (raw_num < ISP_PRERAW_VIRT0)
		return raw_num;
	return ctx->csi[raw_num].cfg.phy_raw;
}

/* =========================================================================
 * ISR DECODED TYPES — hardware-independent interrupt status representations
 * ========================================================================= */

#define CHN_ERR_WIDTH_GT	BIT(0)
#define CHN_ERR_WIDTH_LS	BIT(1)
#define CHN_ERR_HEIGHT_GT	BIT(2)
#define CHN_ERR_HEIGHT_LS	BIT(3)

/*
 * struct isr_decoded - unified ISR status decoded by chip ops
 * The chip-layer isr_decode() reads all registers in one pass and fills
 * every field. The driver-layer ISR handler then processes these generic
 * structs without touching any chip-specific union types.
 */
struct isr_decoded {
	/* Top-level interrupt events */
	u8	frame_start[ISP_PRERAW_MAX];
	u8	frame_done[ISP_PRERAW_MAX];
	u8	shaw_done_post;
	u8	frame_done_post;
	u32	cmdq_int;

	/* Per-preraw CSIBDG error state */
	bool	fifo_overflow[ISP_PRERAW_MAX];
	bool	frm_size_over_max[ISP_PRERAW_MAX];
	bool	dma_error[ISP_PRERAW_MAX];
	u8	chn_err_flags[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];

	/* Per-preraw lite frame start/done per channel */
	u8	lite_frame_start[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];
	u8	lite_frame_done[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];

	/* Per-preraw line_cnt done per channel */
	u8	line_cnt_done[ISP_PRERAW_MAX][ISP_FE_CHN_MAX];

	/* DMA error interpretation */
	bool	axi_err;
	bool	axi_mismatch;
	bool	wdma_buf_full;
	u32	wdma_err[4];
	u32	wdma_idle[4];
	u32	rdma_err[3];
	u32	rdma_idle[3];
	u8	wdma_cnt;
	u8	rdma_cnt;
};

/* =========================================================================
 * CHIP OPS TABLE — bridge between driver layer and chip-specific logic
 * ========================================================================= */


struct isp_dump_info {
	u64 phy_base;
	u64 reg_base;
	u32 blk_size;
};

struct vi_chip_ops {
	u8 preraw_max;
	u8 fe_chn_max;
	u8 max_pipe_num;
	u8 max_chn_num;

	int (*rawtop_init)(struct isp_ctx *ctx);
	int (*rgbtop_init)(struct isp_ctx *ctx);
	int (*yuvtop_init)(struct isp_ctx *ctx);

	void (*csi_dma_set_sw_mode)(struct isp_ctx *ctx, enum sop_isp_raw raw_num);
	void (*isp_dma_set_sw_mode)(struct isp_ctx *ctx, enum sop_isp_raw raw_num);

	void (*post_dma_update)(struct isp_ctx *ctx, u8 pipe, u32 frm_num);
	void (*post_sts_buf_swap)(struct isp_ctx *ctx, u8 pipe);
	/* post 寄存器更新：tile 写 per-tile shadow，非 tile 写 full-frame */
	void (*post_update_setting)(struct isp_ctx *ctx, struct tile_hw_param *p);
	void (*pre_fe_sts_buf_swap)(struct isp_ctx *ctx,
				    enum sop_isp_raw raw_num,
				    enum sop_isp_fe_chn_num chn_num);
	void (*pre_fe_init)(struct isp_ctx *ctx, enum sop_isp_raw raw_num);

	/* raw_dump 期间对 FE 侧 IP 的挂起/恢复（芯片差异）。当前处理 FE-CLSC：
	 * cv184x CLSC 在 FE、位于 dump 数据路径，suspend 存 enable+临时关、resume 按存值恢复；
	 * cv190x CLSC 在 raw_top、不在 FE dump 路径，置 NULL。命名不绑定 CLSC，
	 * 后续可扩展其它 FE IP 的 dump 期间处理。 */
	void (*fe_raw_dump_suspend)(struct isp_ctx *ctx, enum sop_isp_raw raw_num,
				    enum sop_isp_fe_chn_num chn);
	void (*fe_raw_dump_resume)(struct isp_ctx *ctx, enum sop_isp_raw raw_num,
				   enum sop_isp_fe_chn_num chn);

	const struct tile_ops *tile_ops;

	int (*dump_register)(struct isp_ctx *ctx, int pipe, void *addr, int *size);

	/* ISR decode — chip reads all registers and fills isr_decoded in one call */
	void (*isr_decode)(struct isp_ctx *ctx, struct isr_decoded *decoded);
};

const struct vi_chip_ops *vi_get_chip_ops(void);

#endif /* _VI_CTX_COMM_H_ */
