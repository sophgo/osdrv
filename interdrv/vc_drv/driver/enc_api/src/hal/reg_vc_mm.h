/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __REG_VC_MM_H__
#define __REG_VC_MM_H__

union VC_MM_H0_C {
	struct {
		/*HW Encoder information
		 *b0: Support AVC Encoder
		 *b1: Support HEVC Encoder
		 *b2: Support VVC Encoder;
		 */
		uint32_t reg_hw_enc_info:32;
	};
	uint32_t val;
};
union VC_MM_H4_C {
	struct {
		/*HW Decoder information
		 *b0: Support AVC Decoder
		 *b1: Support HEVC Decoder
		 *b2: Support VVC Decoder;
		 */
		uint32_t reg_hw_dec_info:32;
	};
	uint32_t val;
};
union VC_MM_H8_C {
	struct {
		/*HW Peripheral information
		 *b0: Support internal Line Buffer
		 *b1: Support Frame Buffer Codec;
		 */
		uint32_t reg_hw_peri_info:32;
	};
	uint32_t val;
};
union VC_MM_H10_C {
	struct {
		/*AVC Mode*/
		uint32_t reg_avc_mode : 1;
		uint32_t rsv_1_15 : 15;
		uint32_t reg_vbc_ena : 1;
		uint32_t reg_src_vbc_ena : 1;
		uint32_t rsv_17_31 : 14;

	};
	uint32_t val;
};

union VC_MM_H40_C {
	struct {
		/*Bounding Information;*/
		uint32_t reg_bonding_info:32;
	};
	uint32_t val;
};
union VC_MM_H44_C {
	struct {
		/*Timestamp Low word;*/
		uint32_t reg_timestamp_lsb:32;
	};
	uint32_t val;
};
union VC_MM_H48_C {
	struct {
		/*Timestamp high word;*/
		uint32_t reg_timestamp_msb:32;
	};
	uint32_t val;
};

union VC_MM_H80_C {
	struct {
		/*Source Format
		 *0: I420
		 *1: NV12
		 *2: NV21
		 *3: Reserved
		 *4: Reserved
		 *5: Tile32x32
		 *6: Tile32x16
		 *7: Tile16x32;
		 */
		uint32_t reg_src_fmt:3;
		uint32_t rsv_3_7:5;
		/*Source Image PADDING enable;*/
		uint32_t reg_src_padding_en:1;
		uint32_t rsv_9_15:7;
		/*Write Back Slice Data Header enable;*/
		uint32_t reg_bs_slice_hdr_en:1;
		uint32_t rsv_17_19:3;
		/*"NV12 source rotation setting
		 *0: rotate 0
		 *1: rotate 180
		 *2: rotate 270
		 *3: rotate 90"
		 */
		uint32_t reg_src_rotate:2;
		/*NV12 source 1: horizontal mirror
		 *2:vertical flip (reg_src_rotate must be 0)
		 */
		uint32_t reg_src_mirror:2;
		uint32_t reg_src_rgb_ena:1;//Source format is RGB
		/*"RGB format
		 *0: XRGB8888
		 *1: XBGR8888
		 *2: RGBX8888
		 *3: BGRX8888"
		 */
		uint32_t reg_src_rgb_mode:2;
		uint32_t reg_src_rgb_big_endian:1;
		/*"RGB2YUV formula selection
		 *0: BT601  (rgb=[0,255]) -> (y=[16,235], uv=[16,240])
		 *1: BT601  (rgb=[0,255]) -> (y=[0,255], uv=[0,255])
		 *2: BT601  (rgb=[0,219]) -> (y=[16,235], uv=[16,240])
		 *3: BT601  (rgb=[16,235]) -> (y=[16,235], uv=[18.5,237.5])
		 *4: BT709  (rgb=[0,255]) -> (y=[16,235], uv=[16,240])
		 *5. BT709  (rgb=[0,255]) -> (y=[0,255], uv=[0,255])
		 *6. BT709  (rgb=[16,235]) -> (y=[16,235], uv=[18.5,237.5])"
		 */
		uint32_t reg_src_rgb2yuv_sel:3;
		uint32_t rsv_31:1;
	};
	uint32_t val;
};

union VC_MM_H84_C {
	struct {
		/*Source Image LUMA PADDING;*/
		uint32_t reg_src_luma_pad_val:8;
		uint32_t rsv_8_15:8;
		/*Source Image CHROMA PADDING;*/
		uint32_t reg_src_chroma_pad_val:8;
	};
	uint32_t val;
};
union VC_MM_H88_C {
	struct {
		uint32_t rsv_0_3:4;
		/*Source Luma Base address (16byte);*/
		uint32_t reg_src_luma_base_lsb:28;
		uint32_t reg_src_luma_base_msb:32;
	};
	uint64_t val;
};
union VC_MM_H90_C {
	struct {
		uint32_t rsv_0_3:4;
		/*Source Chroma/CB Base address (16byte);*/
		uint32_t reg_src_cb_base_lsb:28;
		uint32_t reg_src_cb_base_msb:32;
	};
	uint64_t val;
};
union VC_MM_H98_C {
	struct {
		uint32_t rsv_0_3:4;
		/*Source Cr Base address (16byte);*/
		uint32_t reg_src_cr_base_lsb:28;
		uint32_t reg_src_cr_base_msb:32;
	};
	uint64_t val;
};
union VC_MM_HA0_C {
	struct {
		/*Source Width minus 1, 1 pixel alignment;*/
		uint32_t reg_src_width_m1:14;
		uint32_t rsv_14_15:2;
		/*Source Height minus 1, 1 pixel alignment;*/
		uint32_t reg_src_height_m1:14;
	};
	uint32_t val;
};
union VC_MM_HA4_C {
	struct {
		uint32_t rsv_0_3:4;
		/*Source Luma Pitch (16byte);*/
		uint32_t reg_src_luma_pit:10;
		uint32_t rsv_14_19:6;
		/*Source Chroma Pitch (16byte);*/
		uint32_t reg_src_chroma_pit:10;
	};
	uint32_t val;
};
union VC_MM_HA8_C {
	struct {
		uint32_t rsv_0_2:3;
		/*Source Slice Start X align 8pixels;*/
		uint32_t reg_src_st_x8:11;
		uint32_t rsv_14_18:5;
		/*Source Slice Start Y align 8pixels;*/
		uint32_t reg_src_st_y8:11;
	};
	uint32_t val;
};
union VC_MM_HAC_C {
	struct {
		uint32_t rsv_0_2:3;
		/*Source Slice End X align 8pixels;*/
		uint32_t reg_src_end_x8:11;
		uint32_t rsv_14_18:5;
		/*Source Slice End X align 8pixels;*/
		uint32_t reg_src_end_y8:11;
	};
	uint32_t val;
};
union VC_MM_HB0_C {
	struct {
		/*Start to read SRC data for encode;*/
		uint32_t reg_read_src_go:1;
		uint32_t rsv_1_29:29;
		/*Read SRC slice done;*/
		uint32_t reg_read_src_done:1;
		/*Read SRC frame idle;*/
		uint32_t reg_read_src_idle:1;
	};
	uint32_t val;
};
union VC_MM_HC0_C {
	struct {
		/*NAL Base address (byte) for decoder;*/
		uint32_t reg_bs_in_base:32;
	};
	uint32_t val;
};
union VC_MM_HC8_C {
	struct {
		/*NAL size (byte), max. 1GB for decoder;*/
		uint32_t reg_bs_in_sz:30;
		uint32_t rsv_30_30:1;
		/*Start to read NAL data;*/
		uint32_t reg_bs_in_go:1;
	};
	uint32_t val;
};
union VC_MM_HD0_C {
	struct {
		/*Bistream Buffer Base low address (byte) for encoder;*/
		uint32_t reg_bs_out_llbase:32;
		uint32_t reg_bs_out_lmbase:32;
	};
	uint64_t val;
};
union VC_MM_HD8_C {
	struct {
		uint32_t rsv_0_3:4;
		/*Bistream Buffer Base upper address (16byte) for encoder;*/
		uint32_t reg_bs_out_ulbase:28;
		uint32_t reg_bs_out_umbase:32;
	};
	uint64_t val;
};

union VC_MM_H50_C {
	struct {
		/* Slice Data 1st byte for CAVLC;*/
		uint32_t reg_bs_cavlc_1st_byte:8;
		uint32_t rsv_8_15:8;
		/*"Valid bit number for CAVLC first byte
		 *0: no valid bits
		 *1: 1 valid bits
		 *7: 7 valid bits";
		 */
		uint32_t reg_bs_cavlc_valid_bit_nb:3;
		uint32_t rsv_19_31:13;
	};
	uint32_t val;
};

union VC_MM_HE0_C {
	struct {
		/*Slice Data Header, max 16bytes;*/
		uint32_t reg_bs_slice_hdr_dat[4];
	};
	uint32_t val[4];
};

union VC_MM_HF0_C {
	struct {
		/*Bitstream output buffer overflow mechanism
		 *0: wrap around and overwrite from beginning.
		 *1: discard and no-more write to output buffer.
		 *2: Continue to write back bitstream and address is still counting.
		 *3: Stall Encoder and interrupt to wait SW trigger
		 *4. Encoder early termination.;
		 */
		uint32_t reg_bs_out_ovf_mode:3;
		uint32_t rsv_3_7:5;
		/*SW trigger when HW Stall;*/
		uint32_t reg_bs_ovf_sw_trig:1;
		uint32_t rsv_9_30:22;
		uint32_t reg_bs_ovf_flag:1;
	};
	uint32_t val;
};

struct VC_MM_HF4_C {
	/*Bistream space low base low address (byte) for encoder;*/
	uint32_t reg_bs_space_lbase_lsb:32;
	uint32_t reg_bs_space_lbase_msb:32;

};

struct VC_MM_HFC_C {
	/*Bistream space high base low address (byte) for encoder;*/
	uint32_t reg_bs_space_ubase_lsb:32;
	uint32_t reg_bs_space_ubase_msb:32;
};

struct VC_MM_C {
	union VC_MM_H0_C  h0;
	union VC_MM_H4_C  h4;
	union VC_MM_H8_C  h8;
	uint32_t    VC_MM_HC;
	union VC_MM_H10_C h10;
	uint32_t    VC_MM_H14_h3C[11];
	union VC_MM_H40_C h40;
	union VC_MM_H44_C h44;
	union VC_MM_H48_C h48;
	uint32_t    h4c;
	union VC_MM_H50_C h50;
	uint32_t    h54_h7c[11];
	union VC_MM_H80_C h80;
	union VC_MM_H84_C h84;
	union VC_MM_H88_C h88;
	union VC_MM_H90_C h90;
	union VC_MM_H98_C h98;
	union VC_MM_HA0_C hA0;
	union VC_MM_HA4_C hA4;
	union VC_MM_HA8_C hA8;
	union VC_MM_HAC_C hAC;
	union VC_MM_HB0_C hB0;
	uint32_t    hB4_bBC[3];
	union VC_MM_HC0_C hC0;
	uint32_t    hC4;
	union VC_MM_HC8_C hC8;
	uint32_t    hCC;
	union VC_MM_HD0_C hD0;
	union VC_MM_HD8_C hD8;
	uint32_t    hE0_hEC[4];
	union VC_MM_HF0_C hF0;
	struct VC_MM_HF4_C hF4;
	struct VC_MM_HFC_C hFC;
};
#endif //__REG_VC_MM_H__
