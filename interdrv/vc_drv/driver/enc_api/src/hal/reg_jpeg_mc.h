// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_JPEG_MC_STRUCT_H__
#define __REG_JPEG_MC_STRUCT_H__

typedef unsigned int uint32_t;
/*----------------------------------MAIN CONTROL REGISTER----------------------------------*/

// MJPEG_PIC_START_REG (0x000)
// [3] - start partial encoding  [2] - pic stop en/decoding[1] - pic init
// en/decoding [0] - pic start en/decoding
typedef union {
	struct {
		uint32_t reg_jpg_start_pic:1;
		uint32_t reg_jpg_start_init:1;
		uint32_t reg_jpg_start_stop:1;
		uint32_t reg_jpg_start_partial:1;
	};
	uint32_t val;
} VC_JPEG_MC_h0_C;
// MJPEG_PIC_STATUS_REG (0x004)
// [8] - stop [7:4] - partial buffer interrupt [3] - overflow, [2] - bbc
// interrupt, [1] - error, [0] - done
typedef union {
	struct {
		uint32_t reg_jpg_int_jpu_done:1;
		uint32_t reg_jpg_int_jpu_error:1;
		uint32_t reg_jpg_int_jpu_bit_buf_status:1;
		uint32_t reg_jpg_int_jpu_partial_overflow:1;
		uint32_t reg_jpg_int_jpu_partial_buf0_empty:1;
		uint32_t reg_jpg_int_jpu_partial_buf1_empty:1;
		uint32_t reg_jpg_int_jpu_partial_buf2_empty:1;
		uint32_t reg_jpg_int_jpu_partial_buf3_empty:1;
		uint32_t reg_jpg_int_jpu_bit_buf_stop:1;
	};
	uint32_t val;
} VC_JPEG_MC_h4_C;
// MJPEG_PIC_ERRMB_REG (0x008)
// [27:24] - error restart idx, [23:12] - error MCU pos X, [11:0] - error MCU
// pos Y
typedef union {
	struct {
		uint32_t reg_jpg_err_mb:32;
	};
	uint32_t val;
} VC_JPEG_MC_h8_C;
// MJPEG_PIC_SETMB_REG (0x00C)
// [27:16] - MCU pos X, [11:0] - MCU pos Y
typedef union {
	struct {
		uint32_t reg_jpg_set_mb:32;
	};
	uint32_t val;
} VC_JPEG_MC_h0C_C;
// MJPEG_PIC_CTRL_REG (0x010)
// [12:7] huffman table index [6] - user huffman en,
// [4] - TC direction, [3] - encoder enable, [1:0] -
// operation mode
typedef union {
	struct {
		uint32_t reg_jpg_ctrl_mode:2;
		uint32_t reg_jpg_ctrl_write_check_en:1;
		uint32_t reg_jpg_ctrl_enc_en:1;
		uint32_t reg_jpg_ctrl_tc_dir:1;
		uint32_t rsv_5:1;
		uint32_t reg_jpg_ctrl_user_huff_en:1;
		uint32_t reg_jpg_ctrl_dc_huff_idx:3;
		uint32_t reg_jpg_ctrl_ac_huff_idx:3;
	};
	uint32_t val;
} VC_JPEG_MC_h10_C;
// MJPEG_PIC_SIZE_REG (0x014)
typedef union {
	struct {
		uint32_t reg_jpg_pic_height:16;
		uint32_t reg_jpg_pic_width:16;
	};
	uint32_t val;
} VC_JPEG_MC_h14_C;
// MJPEG_MCU_INFO_REG (0x018)
typedef union {
	struct {
		uint32_t reg_jpg_mcu_comp2_info:4;
		uint32_t reg_jpg_mcu_comp1_info:4;
		uint32_t reg_jpg_mcu_comp0_info:4;
		uint32_t reg_jpg_mcu_comp_num:3;
		uint32_t rsv_15:1;
		uint32_t reg_jpg_mcu_block_num:4;
	};
	uint32_t val;
} VC_JPEG_MC_h18_C;
// MJPEG_ROT_INFO_REG (0x01C)
// [4] - rot-mir enable, [3:0] - rot-mir mode
typedef union {
	struct {
		uint32_t reg_jpg_rot_mir_mode:4;
		uint32_t reg_jpg_rot_mir_en:1;
	};
	uint32_t val;
} VC_JPEG_MC_h1C_C;
// MJPEG_SCL_INFO_REG (0x020)
typedef union {
	struct {
		uint32_t reg_jpg_scl_h_mode:2;
		uint32_t reg_jpg_scl_v_mode:2;
		uint32_t reg_jpg_scl_down_sampling_en:1;
	};
	uint32_t val;
} VC_JPEG_MC_h20_C;
// MJPEG_IF_INFO_REG (0x024)
// [1] - sensor interface clear, [0] - display interface clear
typedef union {
	struct {
		uint32_t reg_jpg_sensor_if_clear:1;
		uint32_t reg_jpg_display_if_clear:1;
	};
	uint32_t val;
} VC_JPEG_MC_h24_C;
// MJPEG_CLP_INFO_REG (0x028)
typedef union {
	struct {
		uint32_t reg_jpg_clp_mode:1;
	};
	uint32_t val;
} VC_JPEG_MC_h28_C;
// MJPEG_OP_INFO_REG (0x02C)
// [31:16] - # of line in 1 partial buffer, [5:3] - # of partial buffers [2:0] -
// # of request
typedef union {
	struct {
		uint32_t reg_jpg_op_bus_req_num:3;
		uint32_t reg_jpg_op_partial_buf_num:3;
		uint32_t rsv_6_15:10;
		uint32_t reg_jpg_op_partial_line_num:16;
	};
	uint32_t val;
} VC_JPEG_MC_h2C_C;
// MJPEG_DPB_CONFIG_REG (0x030)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_uv_interleave_mode:2;
		uint32_t reg_jpg_dpb_pack_mode:4;
		uint32_t reg_jpg_dpb_frame_endian:2;
	};
	uint32_t val;
} VC_JPEG_MC_h30_C;
// MJPEG_DPB_BASE00_REG (0x034)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base0_buf_y_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h34_C;
// MJPEG_DPB_BASE01_REG (0x038)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base0_buf_cb_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h38_C;
// MJPEG_DPB_BASE02_REG (0x03C)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base0_buf_cr_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h3C_C;
// MJPEG_DPB_BASE10_REG (0x040)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base1_buf_y_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h40_C;
// MJPEG_DPB_BASE11_REG (0x044)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base1_buf_cb_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h44_C;
// MJPEG_DPB_BASE12_REG (0x048)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base1_buf_cr_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h48_C;
// MJPEG_DPB_BASE20_REG (0x04C)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base2_buf_y_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h4C_C;
// MJPEG_DPB_BASE21_REG (0x050)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base2_buf_cb_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h50_C;
// MJPEG_DPB_BASE22_REG (0x054)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base2_buf_cr_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h54_C;
// MJPEG_DPB_BASE30_REG (0x058)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base3_buf_y_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h58_C;
// MJPEG_DPB_BASE31_REG (0x05C)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base3_buf_cb_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h5C_C;
// MJPEG_DPB_BASE32_REG (0x060)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_base3_buf_cr_addr:32;
	};
	uint32_t val;
} VC_JPEG_MC_h60_C;
// MJPEG_DPB_YSTRIDE_REG (0x064)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_stride_y:16;
	};
	uint32_t val;
} VC_JPEG_MC_h64_C;
// MJPEG_DPB_CSTRIDE_REG (0x068)
typedef union {
	struct {
		uint32_t reg_jpg_dpb_stride_c:16;
	};
	uint32_t val;
} VC_JPEG_MC_h68_C;
// MJPEG_WRESP_CHECK_REG (0x06C)
typedef union {
	struct {
		uint32_t rsv_0_31:32;
	};
	uint32_t val;
} VC_JPEG_MC_h6C_C;
// MJPEG_CLP_BASE_REG (0x070)
typedef union {
	struct {
		uint32_t reg_jpg_clp_roi_offset_y:16;
		uint32_t reg_jpg_clp_roi_offset_x:16;
	};
	uint32_t val;
} VC_JPEG_MC_h70_C;
// MJPEG_CLP_SIZE_REG (0x074)
typedef union {
	struct {
		uint32_t reg_jpg_clp_roi_size_y:16;
		uint32_t reg_jpg_clp_roi_size_x:16;
	};
	uint32_t val;
} VC_JPEG_MC_h74_C;
//  MJPEG_HUFF_CTRL_REG (0x080)
typedef union {
	struct {
		uint32_t reg_jpg_huff_ctrl_mode:1;
		uint32_t reg_jpg_huff_ctrl_auto:1;
		uint32_t rsv_2_9:8;
		uint32_t reg_jpg_huff_ctrl_tb_dest:2;
	};
	uint32_t val;
} VC_JPEG_MC_h80_C;
// MJPEG_HUFF_ADDR_REG (0x084)
typedef union {
	struct {
		uint32_t reg_jpg_huff_addr:10;
		uint32_t reg_jpg_huff_tb_dest:2;
	};
	uint32_t val;
} VC_JPEG_MC_h84_C;
// MJPEG_HUFF_DATA_REG (0x088)
typedef union {
	struct {
		uint32_t reg_jpg_huff_data:32;
	};
	uint32_t val;
} VC_JPEG_MC_h88_C;
// MJPEG_QMAT_CTRL_REG (0x090)
typedef union {
	struct {
		uint32_t reg_jpg_qmat_ctrl_mode:1;
		uint32_t reg_jpg_qmat_ctrl_auto:1;
		uint32_t rsv_2_5:4;
		uint32_t reg_jpg_qmat_ctrl_tb_dest:2;
	};
	uint32_t val;
} VC_JPEG_MC_h90_C;
// MJPEG_QMAT_ADDR_REG (0x094)
typedef union {
	struct {
		uint32_t reg_jpg_qmat_base_addr:6;
		uint32_t reg_jpg_qmat_dest:2;
	};
	uint32_t val;
} VC_JPEG_MC_h94_C;
// MJPEG_QMAT_DATA_REG (0x098)
typedef union {
	struct {
		uint32_t reg_jpg_qmat_data:20;
	};
	uint32_t val;
} VC_JPEG_MC_h98_C;
// MJPEG_COEF_CTRL_REG (0x0A0)
typedef union {
	struct {
		uint32_t reg_jpg_coef_ctrl_mode:1;
		uint32_t reg_jpg_coef_ctrl_auto:1;
		uint32_t rsv_2_5:4;
		uint32_t reg_jpg_coef_ctrl_tb_dest:3;
	};
	uint32_t val;
} VC_JPEG_MC_hA0_C;
// MJPEG_COEF_ADDR_REG (0x0A4)
typedef union {
	struct {
		uint32_t reg_jpg_coef_base_addr:6;
		uint32_t reg_jpg_coef_dest:3;
	};
	uint32_t val;
} VC_JPEG_MC_hA4_C;
// MJPEG_COEF_DATA_REG (0x0A8)
typedef union {
	struct {
		uint32_t reg_jpg_coef_data:32;
	};
	uint32_t val;
} VC_JPEG_MC_hA8_C;
// MJPEG_RST_INTERVAL_REG (0x0B0)
typedef union {
	struct {
		uint32_t reg_jpg_rst_interval:32;
	};
	uint32_t val;
} VC_JPEG_MC_hB0_C;
// MJPEG_RST_INDEX_REG (0x0B4)
typedef union {
	struct {
		uint32_t reg_jpg_rst_index:26;
	};
	uint32_t val;
} VC_JPEG_MC_hB4_C;
// MJPEG_RST_COUNT_REG (0x0B8)
typedef union {
	struct {
		uint32_t reg_jpg_rst_count:26;
	};
	uint32_t val;
} VC_JPEG_MC_hB8_C;
// MJPEG_INTR_MASK_REG (0x0C0)
typedef union {
	struct {
		uint32_t reg_jpg_intr_mask_done:1;
		uint32_t reg_jpg_intr_mask_error:1;
		uint32_t reg_jpg_intr_mask_bit_buf_status:1;
		uint32_t reg_jpg_intr_mask_partial_overflow:1;
		uint32_t reg_jpg_intr_mask_partial_buf0_empty:1;
		uint32_t reg_jpg_intr_mask_partial_buf1_empty:1;
		uint32_t reg_jpg_intr_mask_partial_buf2_empty:1;
		uint32_t reg_jpg_intr_mask_partial_buf3_empty:1;
		uint32_t reg_jpg_intr_mask_bit_buf_stop:1;
	};
	uint32_t val;
} VC_JPEG_MC_hC0_C;
// MJPEG_CYCLE_INFO_REG (0x0C8)
typedef union {
	struct {
		uint32_t reg_jpg_cycle_info:32;
	};
	uint32_t val;
} VC_JPEG_MC_hC8_C;
// MJPEG_DPCM_DIFF_Y_REG (0x0F0)
typedef union {
	struct {
		uint32_t reg_jpg_dpcm_diff_y:12;
	};
	uint32_t val;
} VC_JPEG_MC_hF0_C;
// MJPEG_DPCM_DIFF_CB_REG (0x0F4)
typedef union {
	struct {
		uint32_t reg_jpg_dpcm_diff_cb:12;
	};
	uint32_t val;
} VC_JPEG_MC_hF4_C;
// MJPEG_DPCM_DIFF_CR_REG (0x0F8)
typedef union {
	struct {
		uint32_t reg_jpg_dpcm_diff_cr:12;
	};
	uint32_t val;
} VC_JPEG_MC_hF8_C;

typedef struct {
	VC_JPEG_MC_h80_C h80;
	VC_JPEG_MC_h84_C h84;
	VC_JPEG_MC_h88_C h88[4 * 256];
} VC_JPEG_HUFF_C;

typedef struct {
	VC_JPEG_MC_h90_C h90[3 * 2];
	VC_JPEG_MC_h94_C h94;
	VC_JPEG_MC_h98_C h98[3 * 64];
} VC_JPEG_QMAT_C;

typedef struct {
	VC_JPEG_MC_h0_C h0;
	VC_JPEG_MC_h4_C h4;
	// VC_JPEG_MC_h8_C h8;
	uint32_t h8;
	VC_JPEG_MC_h0C_C h0C;
	VC_JPEG_MC_h10_C h10;
	VC_JPEG_MC_h14_C h14;
	VC_JPEG_MC_h18_C h18;
	VC_JPEG_MC_h1C_C h1C;
	VC_JPEG_MC_h20_C h20;
	VC_JPEG_MC_h24_C h24;
	VC_JPEG_MC_h28_C h28;
	VC_JPEG_MC_h2C_C h2C;
	VC_JPEG_MC_h30_C h30;
	VC_JPEG_MC_h34_C h34;
	VC_JPEG_MC_h38_C h38;
	VC_JPEG_MC_h3C_C h3C;
	VC_JPEG_MC_h40_C h40;
	VC_JPEG_MC_h44_C h44;
	VC_JPEG_MC_h48_C h48;
	VC_JPEG_MC_h4C_C h4C;
	VC_JPEG_MC_h50_C h50;
	VC_JPEG_MC_h54_C h54;
	VC_JPEG_MC_h58_C h58;
	VC_JPEG_MC_h5C_C h5C;
	VC_JPEG_MC_h60_C h60;
	VC_JPEG_MC_h64_C h64;
	VC_JPEG_MC_h68_C h68;
	uint32_t h6C;
	// VC_JPEG_MC_h6C_C h6C;
	VC_JPEG_MC_h70_C h70;
	VC_JPEG_MC_h74_C h74;
	uint32_t h78_9C[10];
	VC_JPEG_MC_hA0_C hA0;
	VC_JPEG_MC_hA4_C hA4;
	VC_JPEG_MC_hA8_C hA8;
	uint32_t hAC;
	VC_JPEG_MC_hB0_C hB0;
	VC_JPEG_MC_hB4_C hB4;
	VC_JPEG_MC_hB8_C hB8;
	uint32_t hBC;
	VC_JPEG_MC_hC0_C hC0;
	uint32_t hC4_CC[3];
	VC_JPEG_MC_hF0_C hF0;
	VC_JPEG_MC_hF4_C hF4;
	VC_JPEG_MC_hF8_C hF8;
} VC_JPEG_MC_C;



#endif
