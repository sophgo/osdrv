// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_JPEG_BBC_STRUCT_H__
#define __REG_JPEG_BBC_STRUCT_H__

typedef unsigned int uint32_t;
/*----------------------------------BBC CONTROL REGISTER----------------------------------*/

// MJPEG_BBC_ENDADDR_REG (0x208)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_ext_stream_buf_end_addr:32;
	};
	uint32_t val;
} VC_JPEG_BBC_208_C;
// MJPEG_BBC_WR_PTR_REG (0x20C)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_ext_stream_buf_wr_ptr:32;
	};
	uint32_t val;
} VC_JPEG_BBC_20C_C;
// MJPEG_BBC_RD_PTR_REG (0x210)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_ext_stream_buf_rd_ptr:32;
	};
	uint32_t val;
} VC_JPEG_BBC_210_C;
// MJPEG_BBC_EXT_ADDR_REG (0x214)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_ext_stream_buf_start_addr:32;
	};
	uint32_t val;
} VC_JPEG_BBC_214_C;
// MJPEG_BBC_INT_ADDR_REG (0x218)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_int_stream_buf_start_addr:7;
	};
	uint32_t val;
} VC_JPEG_BBC_218_C;
// MJPEG_BBC_DATA_CNT_REG (0x21C)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_data_cnt:32;
	};
	uint32_t val;
} VC_JPEG_BBC_21C_C;
// MJPEG_BBC_COMMAND_REG (0x220)
// [2:1] - endianness  [0] - load/save
typedef union {
	struct {
		uint32_t reg_jpg_bbc_mem_endianness:2;
		uint32_t reg_jpg_bbc_mem_op:1;
	};
	uint32_t val;
} VC_JPEG_BBC_220_C;
// MJPEG_BBC_BUSY_REG (0x224)
typedef union {
	struct {
		uint32_t reserved_0_31:32;
	};
	uint32_t val;
} VC_JPEG_BBC_224_C;
// MJPEG_BBC_CTRL_REG (0x228)
// [2:1] - endianness  [0] - BBC auto run
typedef union {
	struct {
		uint32_t reg_jpg_bbc_auto_run:1;
		uint32_t reg_jpg_bbc_endianness:2;
	};
	uint32_t val;
} VC_JPEG_BBC_228_C;
// MJPEG_BBC_CUR_POS_REG (0x22C)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_ext_stream_buf_cur_page_pos:32;
	};
	uint32_t val;
} VC_JPEG_BBC_22C_C;
// MJPEG_BBC_BAS_ADDR_REG (0x230)
typedef union {
	struct {
		uint32_t reg_jpg_bbc_ext_stream_buf_base_addr:32;
	};
	uint32_t val;
} VC_JPEG_BBC_230_C;
// MJPEG_BBC_STRM_CTRL_REG (0x234)
// [31] - end of bitstream file  [23:0] - stream counter
typedef union {
	struct {
		uint32_t reg_jpg_bbc_stream_cnt:24;
		uint32_t reserved_24_30:7;
		uint32_t reg_jpg_bbc_end_of_stream:1;
	};
	uint32_t val;
} VC_JPEG_BBC_234_C;
// MJPEG_BBC_FLUSH_CMD_REG(0x238)
typedef union {
	struct {
		uint32_t reserved_0_31:32;
	};
	uint32_t val;
} VC_JPEG_BBC_238_C;

typedef struct {
	VC_JPEG_BBC_208_C h208;
	VC_JPEG_BBC_20C_C h20C;
	VC_JPEG_BBC_210_C h210;
	VC_JPEG_BBC_214_C h214;
	VC_JPEG_BBC_218_C h218;
	VC_JPEG_BBC_21C_C h21C;
	VC_JPEG_BBC_220_C h220;
	VC_JPEG_BBC_224_C h224;
	VC_JPEG_BBC_228_C h228;
	VC_JPEG_BBC_22C_C h22C;
	VC_JPEG_BBC_230_C h230;
	VC_JPEG_BBC_234_C h234;
	VC_JPEG_BBC_238_C h238;
} VC_JPEG_BBC_C;

#endif