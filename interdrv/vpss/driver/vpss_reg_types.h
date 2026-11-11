#ifndef __VPSS_SCLR_TYPES_H__
#define __VPSS_SCLR_TYPES_H__

#include "osal.h"
#include "vpss_define.h"

/*
 * cv190x VPSS scaler type definitions.
 *
 * This header contains only type definitions (enums, structs, unions) and
 * related constants. Function declarations remain in vpss_reg.h.
 */

/* ---- constants (mapped from vpss_define.h) ---- */
#define SCL_MAX_INST          VPSS_CORE_NUM
#define SCL_MAX_GOP_INST      VPSS_GOP_NUM
#define SCL_MAX_GOP_OW_INST   VPSS_GOP_OW_NUM
#define SCL_MAX_GOP_FB_INST   1
#define SCL_MAX_BORDER_VPP    VPSS_BORDER_VPP_NUM
#define SCL_MAX_COVER         VPSS_COVER_NUM
#define SCL_H_TILE_MAX_NUM    VPSS_H_TILE_MAX_NUM
#define SCL_V_TILE_MAX_NUM    VPSS_V_TILE_MAX_NUM

#define GOP_ALIGNMENT 0x10

#define IS_YUV_FMT(x) \
	((x == SCL_FMT_YUV420) || (x == SCL_FMT_YUV422) || \
	 (x == SCL_FMT_Y_ONLY) || (x >= SCL_FMT_NV12))

#define IS_PACKED_FMT(x) \
	((x == SCL_FMT_RGB_PACKED) || (x == SCL_FMT_BGR_PACKED) || \
	 (x == SCL_FMT_YVYU) || (x == SCL_FMT_YUYV) || \
	 (x == SCL_FMT_VYUY) || (x == SCL_FMT_UYVY))

/* instance enumeration */
enum vpss_dev {
	VPSS_V0 = 0,
	VPSS_V1,
	VPSS_V2,
	VPSS_MAX,
};

/* ---- geometry ---- */
struct sclr_size {
	u16 w;
	u16 h;
};

struct sclr_point {
	u16 x;
	u16 y;
};

struct sclr_line {
	u16 start;
	u16 end;
};

struct sclr_rect {
	u16 x;
	u16 y;
	u16 w;
	u16 h;
};

struct sclr_status {
	u8 crop_idle : 1;
	u8 hscale_idle : 1;
	u8 vscale_idle : 1;
	u8 gop_idle : 1;
	u8 wdma_idle : 1;
	u8 rsv : 2;
};

/* ---- enums ---- */
enum sclr_input {
	SCL_INPUT_ISP,
	SCL_INPUT_DWA,
	SCL_INPUT_SHARE, //dma 1ton
	SCL_INPUT_MEM,
	SCL_INPUT_MAX,
};

enum sclr_cir_mode {
	SCL_CIR_EMPTY,
	SCL_CIR_SHAPE = 2,
	SCL_CIR_LINE,
	SCL_CIR_DISABLE,
	SCL_CIR_MAX,
};

struct sclr_csc_matrix {
	u16 coef[3][3];
	u8 sub[3];
	u8 add[3];
};

struct sclr_quant_formula {
	u16 sc_frac[3];
	u8 sub[3];
	u16 sub_frac[3];
};

struct sclr_convertto_formula {
	u32 a_frac[3];
	u32 b_frac[3];
};

union sclr_intr {
	struct {
		u32 reserve1                   : 4;
		//bit4-7
		u32 img_in_frame_start         : 1;
		u32 img_in_frame_end           : 1;
		u32 reserve2                   : 1;
		u32 scl_frame_end              : 1;
		//bit8-11
		u32 reserve3                   : 2;
		u32 prog_too_late              : 1;
		u32 reserve4                   : 1;
		//bit12-15
		u32 scl_line_target_hit        : 1;
		u32 reserve5                   : 3;
		//bit16-27
		u32 scl_cycle_line_target_hit  : 1;
		u32 reserve6                   : 10;
		u32 cmdq                       : 1;
		//bit28-31
		u32 cmdq_start                 : 1;
		u32 cmdq_end                   : 1;
		u32 cmdq_lint_hit              : 1;
		u32 cmdq_cycle_line_hit        : 1;
	} b;
	u32 raw;
};

enum sclr_format {
	SCL_FMT_YUV420,
	SCL_FMT_YUV422,
	SCL_FMT_RGB_PLANAR,
	SCL_FMT_BGR_PACKED, // B lsb
	SCL_FMT_RGB_PACKED, // R lsb
	SCL_FMT_Y_ONLY,
	SCL_FMT_BF16, // odma only
	SCL_FMT_FBC,
	SCL_FMT_NV12 = 8,
	SCL_FMT_NV21,
	SCL_FMT_YUV422SP1,
	SCL_FMT_YUV422SP2,
	SCL_FMT_YVYU,
	SCL_FMT_YUYV,
	SCL_FMT_VYUY,
	SCL_FMT_UYVY,
	SCL_FMT_MAX
};

enum sclr_out_mode {
	SCL_OUT_CSC,
	SCL_OUT_QUANT,
	SCL_OUT_HSV,
	SCL_OUT_CONVERT_TO,
	SCL_OUT_DISABLE
};

enum sclr_csc {
	SCL_CSC_NONE,
	SCL_CSC_601_LIMIT_YUV2RGB,
	SCL_CSC_601_FULL_YUV2RGB,
	SCL_CSC_709_LIMIT_YUV2RGB,
	SCL_CSC_709_FULL_YUV2RGB,
	SCL_CSC_601_LIMIT_RGB2YUV,
	SCL_CSC_601_FULL_RGB2YUV,
	SCL_CSC_709_LIMIT_RGB2YUV,
	SCL_CSC_709_FULL_RGB2YUV,
	SCL_CSC_DATATYPE,
	SCL_CSC_MAX,
};

enum sclr_algorithm {
	SCL_COEF_BICUBIC = 0,
	SCL_COEF_BILINEAR,
	SCL_COEF_NEAREST,
	SCL_COEF_BICUBIC_OPENCV,
	SCL_COEF_MAX
};

enum sclr_hsv_rounding {
	SCL_HSV_ROUNDING_AWAY_FROM_ZERO = 0,
	SCL_HSV_ROUNDING_TOWARD_ZERO,
	SCL_HSV_ROUNDING_MAX,
};

enum sclr_quant_rounding {
	SCL_QUANT_ROUNDING_TO_EVEN = 0,
	SCL_QUANT_ROUNDING_AWAY_FROM_ZERO = 1,
	SCL_QUANT_ROUNDING_TRUNCATE = 2,
	SCL_QUANT_ROUNDING_MAX,
};

enum sclr_odma_datatype {
	SCL_DATATYPE_DISABLE,
	SCL_DATATYPE_U8,
	SCL_DATATYPE_INT8,
	SCL_DATATYPE_FP16,
	SCL_DATATYPE_FP32,
	SCL_DATATYPE_BF16,
};

struct sclr_csc_cfg {
	enum sclr_out_mode mode;
	enum sclr_odma_datatype datatype;
	bool work_on_border;
	union {
		enum sclr_csc csc_type;
		struct sclr_quant_formula quant_form;
	};
	struct sclr_convertto_formula convert_to_cfg;
	union {
		enum sclr_hsv_rounding hsv_round;
		enum sclr_quant_rounding quant_round;
	};
	enum sclr_quant_border_type {
		SCL_QUANT_BORDER_TYPE_255 = 0, // 0 ~ 255
		SCL_QUANT_BORDER_TYPE_127, // -128 ~ 127
		SCL_QUANT_BORDER_TYPE_MAX,
	} quant_border_type;
	enum sclr_quant_gain_mode {
		SCL_QUANT_GAIN_MODE_1 = 0, // max 8191/8192
		SCL_QUANT_GAIN_MODE_2, // max 1 + 4095/4096
		SCL_QUANT_GAIN_MAX,
	} quant_gain_mode;
};

enum sclr_flip_mode {
	SCL_FLIP_NO,
	SCL_FLIP_HFLIP,
	SCL_FLIP_VFLIP,
	SCL_FLIP_HVFLIP,
	SCL_FLIP_MAX
};

enum sclr_gop_format {
	SCL_GOP_FMT_ARGB8888,
	SCL_GOP_FMT_ARGB4444,
	SCL_GOP_FMT_ARGB1555,
	SCL_GOP_FMT_256LUT,
	SCL_GOP_FMT_16LUT,
	SCL_GOP_FMT_FONT,
	SCL_GOP_FMT_MAX
};

enum sclr_img_trig_src {
	SCL_IMG_TRIG_SRC_SW = 0,
	SCL_IMG_TRIG_SRC_DISP,
	SCL_IMG_TRIG_SRC_ISP,
	SCL_IMG_TRIG_SRC_MAX,
};

union sclr_top_cfg_01 {
	struct {
		u32 reserve1      : 1;    // 0
		u32 sc_enable     : 1;
		u32 reserve2      : 3;
		u32 fbd_enable	  : 1;    // 5
		u32 reserve3      : 6;
		u32 sc_debug_en   : 1;    // 12
		u32 reserve4      : 3;
		u32 qos_en        : 8;    // 16
	} b;
	u32 raw;
};

struct sclr_top_sb_cfg {
	union {
		struct {
			u32 sb_wr_ctrl0 : 2;
			u32 sb_wr_ctrl1 : 2;
			u32 sb_rd_ctrl : 1;
			u32 reserve : 27;
		} b;
		u32 raw;
	} ctrl;
};

struct sclr_bld_cfg {
	union {
		struct {
			u32 enable	 : 1;
			u32 fix_alpha	 : 1;
			u32 blend_y	 : 1;
			u32 y2r_enable	 : 1;
			u32 resv_b4	 : 4;
			u32 alpha_factor : 9;
		} b;
		u32 raw;
	} ctrl;
};

union sclr_rt_cfg {
	struct {
		u32 sc_d_rt	: 1;
		u32 sc_v_rt	: 1;
		u32 sc_rot_rt	: 1;
		u32 img_d_rt	: 1;
		u32 img_v_rt	: 1;
		u32 img_d_sel	: 1;
	} b;
	u32 raw;
};

union sclr_resize_cfg {
	struct {
		u32 h_mir	            : 1;
		u32 v_mir	            : 1;
		u32 resv_b2             : 2;
		u32 cb_mode_en	        : 1;
		u32 cb_mode_patch_en	: 1;
		u32 opencv_h_en     	: 1;
		u32 opencv_v_en	        : 1;
		u32 lut_h_round_en      : 1;
		u32 lut_v_round_en      : 1;
		u32 h_extend_en         : 1;
		u32 v_extend_en         : 1;
	} b;
	u32 raw;
};

struct sclr_mem {
	u64 addr0;
	u64 addr1;
	u64 addr2;
	u32 pitch_y;
	u32 pitch_c;
	u16 start_x;
	u16 start_y;
	u16 width;
	u16 height;
};

struct sclr_img_cfg {
	u8 src;      // 0(ISP), 1(dwa), 2(share), 3(DRAM)
	bool dup2fancy_enable;
	enum sclr_csc csc;
	u8 burst;       // 0~15
	u8 outstanding;
	u8 fifo_y;
	u8 fifo_c;
	enum sclr_format fmt;
	struct sclr_mem mem;
};

union sclr_img_dbg_status {
	struct {
		u32 err_fwr_y   : 1;
		u32 err_fwr_u   : 1;
		u32 err_fwr_v   : 1;
		u32 err_fwr_clr : 1;
		u32 err_erd_y   : 1;
		u32 err_erd_u   : 1;
		u32 err_erd_v   : 1;
		u32 err_erd_clr : 1;
		u32 lb_full_y   : 1;
		u32 lb_full_u   : 1;
		u32 lb_full_v   : 1;
		u32 resv1       : 1;
		u32 lb_empty_y  : 1;
		u32 lb_empty_u  : 1;
		u32 lb_empty_v  : 1;
		u32 resv2       : 1;
		u32 ip_idle     : 1;
		u32 ip_int      : 1;
		u32 ip_clr      : 1;
		u32 ip_int_clr  : 1;
		u32 resv        : 13;
	} b;
	u32 raw;
};

struct sclr_img_checksum_status {
	union{
		struct {
			u32 output_data : 8;
			u32 reserv      : 23;
			u32 enable      : 1;
		} b;
		u32 raw;
	} checksum_base;
	u32 axi_read_data;
};

struct sclr_cir_cfg {
	enum sclr_cir_mode mode;
	u8 line_width;
	struct sclr_point center;
	u16 radius;
	struct sclr_rect rect;
	u8 color_r;
	u8 color_g;
	u8 color_b;
};

struct sclr_border_cfg {
	union {
		struct {
			u32 bd_color_r	: 8;
			u32 bd_color_g	: 8;
			u32 bd_color_b	: 8;
			u32 resv	: 7;
			u32 enable	: 1;
		} b;
		u32 raw;
	} cfg;
	struct sclr_point start;
};

struct sclr_border_vpp_cfg {
	union {
		struct {
			u32 bd_color_r	: 8;
			u32 bd_color_g	: 8;
			u32 bd_color_b	: 8;
			u32 resv	: 7;
			u32 enable	: 1;
		} b;
		u32 raw;
	} cfg;
	struct sclr_point inside_start;
	struct sclr_point inside_end;
	struct sclr_point outside_start;
	struct sclr_point outside_end;
};

struct sclr_oenc_int {
	union {
		struct {
			u32 go      : 1;
			u32 resv7   : 7;
			u32 done    : 1;
			u32 resv6   : 6;
			u32 intr_clr: 1;
			u32 intr_vec: 16;
		} b;
		u32 raw;
	} go_intr;
};

struct sclr_oenc_cfg {
	enum sclr_gop_format fmt: 4;
	union {
		struct {
			u32 fmt         : 4;
			u32 resv4       : 4;
			u32 alpha_zero  : 1;
			u32 resv3       : 3;
			u32 rgb_trunc   : 2;
			u32 alpha_trunc : 2;
			u32 limit_bsz_en: 1;
			u32 limit_bsz_bypass: 1;
			u32 wprot_en    : 1;
			u32 resv11      : 11;
			u32 wdog_en     : 1;
			u32 intr_en     : 1;
		} b;
		u32 raw;
	} cfg;
	struct sclr_size src_picture_size;
	struct sclr_size src_mem_size;
	u16 src_pitch;
	u64 src_adr;
	u32 wprot_laddr;
	u32 wprot_uaddr;
	u64 bso_adr;
	u32 limit_bsz;
	u32 bso_sz;
	struct sclr_size bso_mem_size;
};

struct sclr_gop_ow_cfg {
	enum sclr_gop_format fmt;
	struct sclr_point start;
	struct sclr_point end;
	u64 addr;
	u16 crop_pixels;
	u16 pitch;
	struct sclr_size mem_size;
	struct sclr_size img_size;
};

struct sclr_gop_fb_cfg {
	union {
		struct {
			u32 width	: 7;
			u32 resv_b7	: 1;
			u32 pix_thr	: 5;
			u32 sample_rate	: 2;
			u32 resv_b15	: 1;
			u32 fb_num	: 5;
			u32 resv_b21	: 3;
			u32 attach_ow	: 3;
			u32 resv_b27	: 1;
			u32 enable	: 1;
		} b;
		u32 raw;
	} fb_ctrl;
	u32 init_st;
};

struct sclr_gop_odec_cfg {
	union {
		struct {
			u32 odec_en: 1;
			u32 odec_int_en: 1;
			u32 odec_int_clr: 1;
			u32 odec_dbg_ridx: 4;
			u32 odec_done: 1;
			u32 resev: 4;
			u32 odec_attached_idx: 3;
			u32 odec_int_vec: 8;
		} b;
		u32 raw;
	} odec_ctrl;
	u32 odec_debug;
};

struct sclr_cover_cfg {
	union {
		struct {
			u32 x		: 16;
			u32 y		: 15;
			u32 enable	: 1;
		} b;
		u32 raw;
	} start;
	struct sclr_size img_size;
	union {
		struct {
			u32 cover_color_r	: 8;
			u32 cover_color_g	: 8;
			u32 cover_color_b	: 8;
			u32 resv			: 8;
		} b;
		u32 raw;
	} color;
};

struct sclr_gop_cfg {
	union {
		struct {
			u32 ow0_en : 1;
			u32 ow1_en : 1;
			u32 ow2_en : 1;
			u32 ow3_en : 1;
			u32 ow4_en : 1;
			u32 ow5_en : 1;
			u32 ow6_en : 1;
			u32 ow7_en : 1;
			u32 hscl_en: 1;
			u32 vscl_en: 1;
			u32 colorkey_en : 1;
			u32 resv   : 1;
			u32 burst  : 4;
			u32 resv_b16 : 15;
			u32 sw_rst : 1;
		} b;
		u32 raw;
	} gop_ctrl;
	u32 colorkey;       // RGB888
	u16 font_fg_color;  // ARGB4444
	u16 font_bg_color;  // ARGB4444
	u16 font_fg_inv_color;  // ARGB4444
	u16 font_bg_inv_color;  // ARGB4444
	struct sclr_gop_ow_cfg ow_cfg[SCL_MAX_GOP_OW_INST];
	union {
		struct {
			u32 hi_thr	: 6;
			u32 resv_b6	: 2;
			u32 lo_thr	: 6;
			u32 resv_b14	: 2;
			u32 fb_init	: 1;
			u32 lo_thr_inv	: 1;
			u32 resv_b18	: 2;
			u32 detect_fnum	: 6;
		} b;
		u32 raw;
	} fb_ctrl;
	struct sclr_gop_fb_cfg fb_cfg[SCL_MAX_GOP_FB_INST];
	struct sclr_gop_odec_cfg odec_cfg;
};

struct sclr_odma_sb_cfg {
	union {
		struct {
			u32 sb_mode : 2; //0:disable 1:free-run 2:frame base
			u32 sb_size : 1; //0: 64line  1:128line
			u32 sb_tile_en : 1;
			u32 sb_left_tile : 1; //4
			u32 sb_first_tile : 1;
			u32 sb_last_tile : 1;
			u32 reserve1 : 1;
			u32 sb_nb : 5;
			u32 reserve2 : 3;
			u32 sb_full_nb : 5;
			u32 sb_tile_rewind_en : 1;
			u32 reserve3 : 2;
			u32 sb_sw_wptr : 5;
			u32 reserve4: 1;
			u32 sb_set_str: 1;
			u32 sb_sw_clr : 1;
		} b;
		u32 raw;
	} sb_cfg;
};

struct sclr_odma_cfg {
	enum sclr_flip_mode flip;
	bool burst;     // burst(0: 8, 1:16)
	enum sclr_format fmt;
	struct sclr_mem mem;
	struct sclr_csc_cfg csc_cfg;
	struct sclr_size frame_size;
	struct sclr_odma_sb_cfg sb_cfg;
};

union sclr_odma_dbg_status {
	struct {
		u32 axi_status  : 4;
		u32 v_buf_empty : 1;
		u32 v_buf_full  : 1;
		u32 u_buf_empty : 1;
		u32 u_buf_full  : 1;
		u32 y_buf_empty : 1;
		u32 y_buf_full  : 1;
		u32 v_axi_active: 1;
		u32 u_axi_active: 1;
		u32 y_axi_active: 1;
		u32 axi_active  : 1;
		u32 resv        : 18;
	} b;
	u32 raw;
};

struct sclr_tile_node {
	u16 src_offset;
	u16 src_value;
	u16 out_offset; //odma offset
	u16 out_value;
	u32 ini_phase;
};

struct sclr_h_tile_cfg {
	u8 tile_num;
	struct sclr_tile_node tiles[SCL_H_TILE_MAX_NUM];
};

struct sclr_v_tile_cfg {
	u8 tile_num;
	struct sclr_tile_node tiles[SCL_V_TILE_MAX_NUM];
};

struct sclr_fac_cfg {
	u32 h_fac;
	u32 v_fac;
	u32 h_pos;
	u32 v_pos;
};

struct sclr_scale_cfg {
	struct sclr_size src;
	struct sclr_rect crop;
	struct sclr_size dst;
	struct sclr_h_tile_cfg h_tile;
	struct sclr_v_tile_cfg v_tile;
	enum sclr_algorithm algorithm;
	struct sclr_fac_cfg fac;
	bool mir_enable  : 1;
	bool h_tile_enable : 1;
	bool v_tile_enable : 1;
};

struct sclr_scale_2tap_cfg {
	u32 src_wd;
	u32 src_ht;
	u32 dst_wd;
	u32 dst_ht;

	u32 area_fast;
	u32 scale_x;
	u32 scale_y;
	u32 h_nor;
	u32 v_nor;
	u32 h_ph;
	u32 v_ph;
};

union sclr_wrap_reg0 {
	struct {
		u32 resv_b0	: 1;
		u32 sc_bypass	: 1;
		u32 gop_bypass	: 1;
		u32 resv_b3	: 1;
		u32 dbg_en	: 1;
		u32 cir_bypass	: 1;
		u32 odma_bypass	: 1;
		u32 resv_b7	    : 23;
		u32 pwr_test	: 1;
		u32 force_clk_enale	: 1;
	};
	u32 raw;
};

struct sclr_core_cfg {
	union sclr_wrap_reg0 wrap_reg0;
	struct sclr_scale_cfg sc;
	enum sclr_algorithm coef;
	struct sclr_cover_cfg cover_cfg[SCL_MAX_COVER];
};

struct sclr_core_checksum_status {
	union{
		struct {
			u32 data_in_from_img_in : 8;
			u32 data_out            : 8;
			u32 reserv              : 15;
			u32 enable              : 1;
		} b;
		u32 raw;
	} checksum_base;
	u32 axi_read_gop0_data;
	u32 axi_read_gop1_data;
	u32 axi_write_data;
};

struct sclr_privacy_map_cfg {
	u64 base;
	u16 axi_burst;
	u8 no_mask_idx;
	u16 alpha_factor;
};

struct sclr_privacy_cfg {
	union {
		struct {
			u32 enable	: 1;
			u32 mode	: 1; // 0 : grid mode, 1 : pixel mode
			u32 force_alpha	: 1;
			u32 mask_rgb332	: 1;
			u32 blend_y	: 1;
			u32 y2r_enable	: 1;
			u32 grid_size	: 1;
			u32 fit_picture	: 1;
		} b;
		u32 raw;
	} cfg;
	struct sclr_point start;
	struct sclr_point end;
	struct sclr_privacy_map_cfg map_cfg;
};


#endif /* __VPSS_SCLR_TYPES_H__ */
