// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_JPEG_GBU_STRUCT_H__
#define __REG_JPEG_GBU_STRUCT_H__

typedef unsigned int uint32_t;
/*----------------------------------GBU CONTROL REGISTER----------------------------------*/

// MJPEG_GBU_CTRL_REG (BASE+0x100)
// [3] - GBU flush for encoding  [2] - init GBU for decoding [1]
// - init GBU ff emulation for decoding [0] - reserved
typedef union {
	struct {
		uint32_t reserved_0:1;
		uint32_t reg_jpg_gbu_init_ff_dec:1;
		uint32_t reg_jpg_gbu_init_dec:1;
		uint32_t reg_jpg_gbu_flush_enc:1;
	};
	uint32_t val;
} VC_JPEG_GBU_h100_C;
// MJPEG_GBU_PBIT_BUSY_REG (BASE+0x104)
typedef union {
	struct {
		uint32_t reserved_0_31:32;
	};
	uint32_t val;
} VC_JPEG_GBU_h104_C;
// MJPEG_GBU_BT_PTR_REG (BASE+0x110)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_bit_ptr:32;
	};
	uint32_t val;
} VC_JPEG_GBU_h110_C;
// MJPEG_GBU_WD_PTR_REG (BASE+0x114)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_word_ptr:8;
	};
	uint32_t val;
} VC_JPEG_GBU_h114_C;
// MJPEG_GBU_TT_CNT_REG (BASE+0x118)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_tt_cnt_low:32;
	};
	uint32_t val;
} VC_JPEG_GBU_h118_C;
// MJPEG_GBU_TT_CNT_REG (BASE+0x11C)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_tt_cnt_high:32;
	};
	uint32_t val;
} VC_JPEG_GBU_h11C_C;
// MJPEG_GBU_PBIT_08_REG (BASE+0x120)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_put_bit_08_enc:8;
	};
	uint32_t val;
} VC_JPEG_GBU_h120_C;
// MJPEG_GBU_PBIT_16_REG (BASE+0x124)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_put_bit_16_enc:16;
	};
	uint32_t val;
} VC_JPEG_GBU_h124_C;
// MJPEG_GBU_PBIT_24_REG (BASE+0x128)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_put_bit_24_enc:24;
	};
	uint32_t val;
} VC_JPEG_GBU_h128_C;
// MJPEG_GBU_PBIT_32_REG (BASE+0x12C)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_put_bit_32_enc:32;
	};
	uint32_t val;
} VC_JPEG_GBU_h12C_C;
// MJPEG_GBU_BBSR_REG (BASE+0x140)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_stream_start_ptr:8;
	};
	uint32_t val;
} VC_JPEG_GBU_h140_C;
//MJPEG_GBU_BBER_REG (BASE+0x144)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_stream_end_ptr:8;
	};
	uint32_t val;
} VC_JPEG_GBU_h144_C;
//  MJPEG_GBU_BBIR_REG (BASE+0x148)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_int_ptr:8;
	};
	uint32_t val;
} VC_JPEG_GBU_h148_C;
// MJPEG_GBU_BBHR_REG (BASE+0x14C)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_halt_ptr:8;
	};
	uint32_t val;
} VC_JPEG_GBU_h14C_C;
// MJPEG_GBU_BCNT_REG (BASE+0x158)
typedef union {
	struct {
		uint32_t reserved_0_31:32;
	};
	uint32_t val;
} VC_JPEG_GBU_h158_C;
//  MJPEG_GBU_FF_RPTR_REG (BASE+0x160)
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_ff_rptr:7;
	};
	uint32_t val;
} VC_JPEG_GBU_h160_C;
// MJPEG_GBU_FF_WPTR_REG (BASE+0x164
typedef union {
	struct {
		uint32_t reg_jpg_gbu_gram_ff_wptr:7;
	};
	uint32_t val;
} VC_JPEG_GBU_h164_C;

typedef struct {
	VC_JPEG_GBU_h100_C h100;
	VC_JPEG_GBU_h104_C h104;
	uint32_t reserved_108_10C[2];
	VC_JPEG_GBU_h110_C h110;
	VC_JPEG_GBU_h114_C h114;
	VC_JPEG_GBU_h118_C h118;
	VC_JPEG_GBU_h11C_C h11C;
	VC_JPEG_GBU_h120_C h120;
	VC_JPEG_GBU_h124_C h124;
	VC_JPEG_GBU_h128_C h128;
	VC_JPEG_GBU_h12C_C h12C;
	uint32_t reserved_130_13C[4];
	VC_JPEG_GBU_h140_C h140;
	VC_JPEG_GBU_h144_C h144;
	VC_JPEG_GBU_h148_C h148;
	VC_JPEG_GBU_h14C_C h14C;
	VC_JPEG_GBU_h158_C h158;
	uint32_t reserved_15C;
	VC_JPEG_GBU_h160_C h160;
	VC_JPEG_GBU_h164_C h164;
} VC_JPEG_GBU_C;

#endif