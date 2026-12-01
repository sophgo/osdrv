#ifndef __VPSS_CORE_H__
#define __VPSS_CORE_H__

#include "osal.h"
#include "vpss_define.h"
#include "base_ctx.h"

/*
 * vpss_core is the hardware layer abstraction.
 * Each struct vpss_core represents one VPSS hardware IP instance.
 * The device layer combines multiple cores (single/dual mode).
 * Both register-direct and cmdq modes are supported.
 */

/* ---- state machine ---- */
enum vpss_state {
	VPSS_IDLE,
	VPSS_RUNNING,
	VPSS_END,
};

/* ---- flip mode ---- */
enum sc_flip_mode {
	SC_FLIP_NO,
	SC_FLIP_HFLIP,
	SC_FLIP_VFLIP,
	SC_FLIP_HVFLIP,
	SC_FLIP_MAX
};

/* ---- quantization rounding ---- */
enum sc_quant_rounding {
	SC_QUANT_ROUNDING_TO_EVEN = 0,
	SC_QUANT_ROUNDING_AWAY_FROM_ZERO,
	SC_QUANT_ROUNDING_TRUNCATE,
	SC_QUANT_ROUNDING_MAX,
};

/* ---- scaling coefficient ---- */
enum sc_scaling_coef {
	SC_SCALING_COEF_BICUBIC = 0,
	SC_SCALING_COEF_BILINEAR,
	SC_SCALING_COEF_NEAREST,
	SC_SCALING_COEF_BICUBIC_OPENCV,
	SC_SCALING_COEF_MAX,
};

/* ---- CSC type ---- */
enum vpss_csc {
	VPSS_CSC_NONE,
	VPSS_CSC_601_LIMIT_YUV2RGB,
	VPSS_CSC_601_FULL_YUV2RGB,
	VPSS_CSC_709_LIMIT_YUV2RGB,
	VPSS_CSC_709_FULL_YUV2RGB,
	VPSS_CSC_601_LIMIT_RGB2YUV,
	VPSS_CSC_601_FULL_RGB2YUV,
	VPSS_CSC_709_LIMIT_RGB2YUV,
	VPSS_CSC_709_FULL_RGB2YUV,
	VPSS_CSC_DATATYPE,
	VPSS_CSC_MAX,
};

/* ---- Y ratio scale ---- */
#define YRATIO_SCALE  100

/* ---- hw cfg structures (from old ip_ctrl.h, now chip-agnostic) ---- */

struct sc_quant_param {
	__u16 sc_frac[3];
	__u8  sub[3];
	__u16 sub_frac[3];
	enum sc_quant_rounding rounding;
	bool enable;
};

struct convertto_param {
	bool enable;
	__u32 a_frac[3];
	__u32 b_frac[3];
};

struct sc_border_param {
	__u32 bg_color[3];
	__u16 offset_x;
	__u16 offset_y;
	bool enable;
};

struct sc_border_vpp_param {
	bool enable;
	__u8 bg_color[3];
	struct vip_range inside;
	struct vip_range outside;
};

struct sc_cover_param {
	struct vip_rect rect;
	__u32 color;
	__u8 enable;
};

struct sc_mosaic_cfg {
	__u8 enable;
	__u8 blk_size;	//0: 8x8   1:16x16
	__u16 start_x;
	__u16 start_y;
	__u16 end_x;
	__u16 end_y;
	__u64 phy_addr;
};

struct sc_mute {
	__u8 color[3];
	bool enable;
};

struct sc_gop_odec {
	__u8 enable;
	__u8 attached_ow;
	__u32 bso_sz;
};

struct sc_gop_lut_cfg {
	__u16 lut_length;
	__u16 lut_addr[256];
	__u8 is_updated;
};

struct sc_gop_param {
	__u8 fmt;
	struct vip_rect rect;
	__u32 stride;
	__u64 phy_addr;
};

struct sc_gop_invert_color {
	struct vip_frmsize inv_col_area;
	__u8 chg_mod;
	__u8 lum_thresh;
	__u8 inv_col_en;  /* The switch of inverting color. */
};

struct sc_gop_invert_param {
	__u8 ow_idx;
	struct sc_gop_invert_color invert_color;
};

struct sc_gop_cfg {
	struct sc_gop_param param[8];
	struct sc_gop_invert_param invert_param[2];
	struct sc_gop_lut_cfg lut_cfg;
	struct sc_gop_odec odec;
	__u8 num_of_gop;
	__u8 hscale_x2;
	__u8 vscale_x2;
	__u8 colorkey_en;
	__u32 colorkey;
};

enum vpss_sb_mode {
	SB_DISABLE,
	SB_FREE_RUN,
	SB_FRAME_BASE,
};

struct odma_sb_cfg {
	__u8 sb_mode;		/* 0: disable, 1: free-run, 2: frame-base */
	__u8 sb_size;		/* 0: 64-line, 1: 128-line */
	__u8 sb_nb;
	__u8 sb_full_nb;
	__u8 sb_wr_ctrl_idx;	/* 0: sb_wr_ctrl0, 1: sb_wr_ctrl1 */
};

struct vpss_sc_cfg {
	__u32 pixelformat;
	__u32 bytesperline[2];
	__u64 addr[3];
	__u32 y_ratio;
	struct vip_frmsize src_size;
	struct vip_rect crop;
	struct vip_rect dst_rect;
	struct vip_frmsize dst_size;
	struct sc_gop_cfg gop_cfg[VPSS_GOP_NUM];
	struct sc_cover_param cover_cfg[VPSS_COVER_NUM];
	struct sc_mosaic_cfg mosaic_cfg;
	struct sc_quant_param quant_cfg;
	struct convertto_param convert_to_cfg;
	struct sc_border_param border_cfg;
	struct sc_border_vpp_param border_vpp_cfg[VPSS_RECT_NUM];
	struct sc_mute mute_cfg;
	struct csc_cfg csc_cfg;
	struct odma_sb_cfg sb_cfg;
	enum sc_flip_mode flip;
	enum sc_scaling_coef sc_coef;
};

struct vpss_img_in_cfg {
	bool online_from_isp;
	bool upsample;
	__u32 pixelformat;
	__u32 bytesperline[2];
	__u64 addr[4];
	struct vip_frmsize src_size;
	struct vip_rect crop;
	struct csc_cfg csc_cfg;
};

/* per-core cfg: one img_in + one sc (a core drives exactly one scaler instance) */
struct vpss_core_cfg {
	struct vpss_img_in_cfg grp_cfg;
	struct vpss_sc_cfg chn_cfg;
};

struct vpss_interrupter_status {
	bool sc_end;
	bool img_end;
	bool cmdq_end;
};

struct vpss_frame_done_info {
	u32 checksum;
};

struct vpss_csc_matrix {
	__u16 coef[3][3];
	__u8 sub[3];
	__u8 add[3];
};

struct vpss_cmdq_buf {
	__u64 cmdq_phy_addr;
	void *cmdq_vir_addr;
	__u32 cmdq_buf_size;
};

/* ---- tile structures ---- */

struct vpss_tile_node_info {
	struct vip_line in;
	struct vip_line dst;
	struct vip_line out;
};

/* Cached per-tile scaler geometry produced by tile cal_size.
 * Chip-agnostic mirror of the chip backend's tile node — pure data,
 * no register state. Cached in the job's tile_ctx so the computation
 * runs once per job instead of once per tile. */
struct vpss_tile_calc_node {
	__u16 src_offset;
	__u16 src_value;
	__u16 out_offset;	/* odma offset */
	__u16 out_value;
	__u32 ini_phase;
};

struct vpss_tile_cfg {
	__u8 is_sbm;
	__u8 calc_valid;	/* h/v_tile_calc hold valid cal_size results */
	struct vpss_tile_calc_node h_tile_calc[VPSS_H_TILE_MAX_NUM];
	struct vpss_tile_calc_node v_tile_calc[VPSS_V_TILE_MAX_NUM];
	struct vpss_tile_node_info h_tile_node[VPSS_H_TILE_MAX_NUM];
	struct vpss_tile_node_info v_tile_node[VPSS_V_TILE_MAX_NUM];
};

/* ---- chip backend ops interface ---- */
struct vpss_core;

struct vpss_core_hw_ops {
	/* lifecycle */
	void (*init)(struct vpss_core *core);
	void (*reset)(struct vpss_core *core, bool is_sbm, bool toggle);
	void (*clear_sbm)(struct vpss_core *core);

	/* register-direct: cfg commit to registers */
	void (*img_update)(struct vpss_core *core);
	void (*sc_update)(struct vpss_core *core);
	void (*top_update)(struct vpss_core *core, bool is_share, bool sc_enable);

	/* chain start primitives (device layer orchestrates per-core) */
	void (*arm)(struct vpss_core *core);		/* slave_ready + img_reset */
	void (*trigger)(struct vpss_core *core);	/* img_start (master only) */

	/* cmdq mode */
	int  (*cmdq_add_task)(struct vpss_core *core, const struct vpss_core_cfg *cfg);
	void (*cmdq_kick)(struct vpss_core *core);
	void (*cmdq_clear)(struct vpss_core *core);

	/* tile (chip-specific: cv190x uses tile_update, cv184x uses left/right cfg) */
	int  (*tile_update)(struct vpss_core *core,
			   u8 h_num, u8 v_num, u8 index,
			   struct vpss_tile_cfg *cfg);

	/* interrupt / status / debug */
	void (*intr_clear)(struct vpss_core *core,
			   struct vpss_interrupter_status *st);
	u32  (*get_checksum)(struct vpss_core *core);
	void (*dump_status)(struct vpss_core *core);
	void (*dump_error_status)(struct vpss_core *core);
	void (*get_sbm_pos)(struct vpss_core *core, int *y_pos, int *uv_pos);

	/* region (gop) */
	void (*get_gop_addr)(struct vpss_core *core, u8 layer, u8 ow_inst, u64 *addr);
	void (*clr_gop_addr)(struct vpss_core *core, u8 layer, u8 ow_inst);

	/* CSC utility */
	void (*get_csc_mtrx)(enum vpss_csc csc, struct vpss_csc_matrix *mtrx);
};

/* ---- core object ---- */

struct vpss_core {
	u8  id;				/* index [0, VPSS_CORE_NUM) */
	u8  support_rdma;
	u8  support_sbm;
	u8  vgop_num;
	u16 hw_limit_w;
	char name[32];
	char clk_name[32];
	int irq_num;
	uintptr_t reg_base;		/* per-core ioremap, filled by common init */
	uintptr_t reg_phys_base;	/* per-core physical base (for cmdq apb_para) */
	osal_clk *clk;
	osal_platform_device *pdev;
	const struct vpss_core_hw_ops *ops;	/* chip backend */
	void (*frame_done_notify)(void *data);

	/* cfg (staged; commit writes to hw or packs into cmdq buf) */
	struct vpss_core_cfg cfg;

	/* cmdq (per-core) */
	struct vpss_cmdq_buf cmdq_buf;
	u32 cmd_cnt;
	bool cmdq_mode;			/* true=cmdq, false=direct MMIO */

	/* Additional tasks, Use CMDQ */
	bool ext_task;

	/* runtime state */
	u8  is_master;			/* set by device layer */
	u32 checksum;
	u32 start_cnt;
	u32 int_cnt;
	u32 cmdq_start_cnt;
	u32 cmdq_int_cnt;
	osal_spinlock lock;
	osal_atomic state;		/* VPSS_IDLE / VPSS_RUNNING / VPSS_END */
	struct vpss_interrupter_status intr_status;
	void *data;			/* back-pointer to owning vpss_device */
};

/* ---- public API (called by device / driver layer) ---- */

int  vpss_core_init(struct vpss_core *core, osal_platform_device *pdev,
		    const struct vpss_core_hw_ops *ops);
int  vpss_core_deinit(struct vpss_core *core);
void vpss_core_reset(struct vpss_core *core, bool is_sbm, bool toggle);
void vpss_core_clear_sbm(struct vpss_core *core);
void vpss_core_suspend(struct vpss_core *core);
void vpss_core_resume(struct vpss_core *core);

void vpss_core_set_cfg(struct vpss_core *core, const struct vpss_img_in_cfg *grp_cfg,
	const struct vpss_sc_cfg *chn_cfg);
void vpss_core_set_mode(struct vpss_core *core, bool cmdq_mode);

int  vpss_core_commit(struct vpss_core *core, bool sc_enable, bool is_share);
void vpss_core_arm(struct vpss_core *core);
void vpss_core_trigger(struct vpss_core *core);
void vpss_core_done(struct vpss_core *core);
void vpss_core_get_info(struct vpss_core *core, struct vpss_frame_done_info *info);


/* cmdq mode (for device layer orchestrating special tasks, e.g. draw-rect) */
int  vpss_core_cmdq_add_task(struct vpss_core *core, const struct vpss_core_cfg *cfg);
void vpss_core_cmdq_kick(struct vpss_core *core);

/* tile */
int  vpss_core_tile_update(struct vpss_core *core, u8 h_num, u8 v_num,
			   u8 index, struct vpss_tile_cfg *cfg);


/* status / debug */
void vpss_core_dump_status(struct vpss_core *core);
void vpss_core_get_sbm_pos(struct vpss_core *core, int *y_pos, int *uv_pos);

/* region (gop) */
void vpss_core_get_gop_addr(struct vpss_core *core, u8 layer, u8 ow_inst, u64 *addr);
void vpss_core_clr_gop_addr(struct vpss_core *core, u8 layer, u8 ow_inst);

/* CSC utility (standalone, chip backend provides the table) */
void vpss_get_csc_mtrx(enum vpss_csc csc, struct vpss_csc_matrix *mtrx);

/* exported by chip/<arch>/vpss_core_hw.c */
extern const struct vpss_core_hw_ops vpss_core_hw_ops;

#endif /* __VPSS_CORE_H__ */
