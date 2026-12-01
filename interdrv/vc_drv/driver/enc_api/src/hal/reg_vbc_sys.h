/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_VBC_SYS_H__
#define __REG_VBC_SYS_H__

union VBC_SYS_H00 {
	struct {
		/*VBC SW Reset Core engine;*/
		uint32_t reg_vbc_sw_rst_core:1;
		uint32_t rsv_1_3:3;
		/*VBC frame start*/
		uint32_t reg_frame_start:1;
		uint32_t rsv_5_15:11;
		/*VBC SW Reset Core engine done*/
		uint32_t reg_vbc_sw_rst_core_done:1;
		uint32_t rsv_17_30:14;
		/*VBC Picture Done*/
		uint32_t reg_vbc_pic_done:1;
	};
	uint32_t val;
};
union VBC_SYS_H04 {
	struct {
		/*
		 * "VBC HW status
		 * 0 : vbd exception event
		 * 1 : vbe exceptioin event
		 * 2: vbe pic done
		 * 3: Clock is disable"
		 */
		uint32_t reg_vbc_hw_status:32;
	};
	uint32_t val;
};
union VBC_SYS_H08 {
	struct {
		/*VBC interrupt enable*/
		uint32_t reg_vbc_int_en:8;
		uint32_t rsv_8_14:7;
		/*VBC interrupt clear*/
		uint32_t reg_vbc_int_clr:1;
		/*
		 * "VBC interrupt vector
		 * 0: vbd exception event
		 * 1: vbe exception event
		 * 2: vbe pic done
		 * 3: Disable Clock"
		 */
		uint32_t reg_vbc_int_vec:16;
	};
	uint32_t val;
};
union VBC_SYS_H0C {
	struct {
		/* VBC clock gating enable for core engine */
		uint32_t reg_vbc_cg_en:1;
		/*VBC clock gating enable for local arbiter*/
		uint32_t reg_vbc_cg_larb_en:1;
		/*VBC clock  enable for VBD*/
		uint32_t reg_vbc_cg_vbd_en:1;
		uint32_t rsv_3_15:13;
		/*VBC clock wakeup*/
		uint32_t reg_vbc_ck_wakeup:1;
		uint32_t rsv_17_23:7;
		/*VBC clock status*/
		uint32_t reg_vbc_ck_status:8;
	};
	uint32_t val;
};
union VBC_SYS_H10 {
	struct {
		/* Cache invalidate go */
		uint32_t reg_vbc_cc_inval_go:1;
		/*Cache SW reset*/
		uint32_t reg_vbc_cc_sw_rst:1;
		uint32_t rsv_2_3:2;
		/*Cache status clear*/
		uint32_t reg_vbc_cc_status_clr:1;
		uint32_t rsv_5_15:11;
		/*Cache invalidate done*/
		uint32_t reg_vbc_cc_inv_done:16;
	};
	uint32_t val;
};
union VBC_SYS_H14 {
	struct {
		/* VBE debug select */
		uint32_t reg_vbc_vbe_dbg_sel:8;
		/*VBD debug select */
		uint32_t reg_vbc_vbd_dbg_sel:8;
		/*
		 * "VBC AXI BW monitor status select
		 * 0: wr counts of AXI WCH0
		 * 1: wr latency of AXI WCH0
		 * 2: rd counts of AXI RCH0
		 * 3: rd latency of AXI RCH0
		 * 4: wr counts of AXI WCH1
		 * 5: wr latency of AXI WCH1
		 * 6: rd counts of AXI RCH1
		 * 7: rd latency of AXI RCH1"
		 */
		uint32_t reg_vbc_axi_mon_dgb_sel:8;
		/*TOP debug select*/
		uint32_t reg_vbc_top_dbg_sel:8;
	};
	uint32_t val;
};
union VBC_SYS_H18 {
	struct {
		/*
		 * "VBC debug output select
		 * 0: VBE
		 * 1: VBD
		 * 2: AXI BW monitor
		 * 255: TOP"
		 */
		uint32_t reg_vbc_dbg_out_sel:8;
		uint32_t rsv_8_30:23;
		/*VBC debug output go*/
		uint32_t reg_vbc_dbg_out_go:1;
	};
	uint32_t val;
};
union VBC_SYS_H1C {
	struct {
		/*VBC debug output*/
		uint32_t reg_vbc_dbg_out:32;
	};
	uint32_t val;
};
union VBC_SYS_H20 {
	struct {
		/*VBC spare Registers*/
		uint32_t reg_vbc_spare:32;
	};
	uint32_t val;
};
union VBC_SYS_H24 {
	struct {
		/*VBC spare outputs*/
		uint32_t reg_vbc_spare_out:32;
	};
	uint32_t val;
};
union VBC_SYS_H28 {
	struct {
		/*VBC AXI0 Read ID*/
		uint32_t reg_vbc_axi_rid0:4;
		/*VBC AXI0 Write ID*/
		uint32_t reg_vbc_axi_wid0:4;
		/*VBC AXI1 Read ID*/
		uint32_t reg_vbc_axi_rid1:4;
		/*VBC AXI1 Write ID*/
		uint32_t reg_vbc_axi_wid1:4;
		uint32_t rsv_16_31:16;
	};
	uint32_t val;
};
union VBC_SYS_H2C {
	struct {
		/*
		 * "VBC AXI WR Client0 MAP
		 * b0: AXI master 0
		 * b1: AXI master 1
		 * b2: AXI master 2
		 * b3: AXI master 3"
		 */
		uint32_t reg_vbc_axi_wc0_map:4;
		/*VBC AXI WR Client1 MAP*/
		uint32_t reg_vbc_axi_wc1_map:4;
		/*VBC AXI WR Client2 MAP*/
		uint32_t reg_vbc_axi_wc2_map:4;
		uint32_t rsv_12_15:4;
		/*
		 * "VBC AXI RD Client0 MAP
		 * b0: AXI master 0
		 * b1: AXI master 1
		 * b2: AXI master 2
		 * b3: AXI master 3"
		 */
		uint32_t reg_vbc_axi_rc0_map:4;
		/*VBC AXI RD Client1 MAP*/
		uint32_t reg_vbc_axi_rc1_map:4;
		/*VBC AXI RD Client2 MAP*/
		uint32_t reg_vbc_axi_rc2_map:4;
		uint32_t rsv_28_31:4;
	};
	uint32_t val;
};
union VBC_SYS_H30 {
	struct {
		uint32_t rsv_0_3:4;
		/*VBC AXI WR Client0 low bound address*/
		uint32_t reg_vbc_axi_wc0_lbnd_lsb:28;
	};
	uint32_t val;
};
union VBC_SYS_H34 {
	struct {
		/*VBC AXI WR Client0 low bound address*/
		uint32_t reg_vbc_axi_wc0_lbnd_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H38 {
	struct {
		uint32_t rsv_0_3:4;
		/*VBC AXI WR Client1 low bound address*/
		uint32_t reg_vbc_axi_wc1_lbnd_lsb:28;
	};
	uint32_t val;
};
union VBC_SYS_H3C {
	struct {
		/*VBC AXI WR Client1 low bound address*/
		uint32_t reg_vbc_axi_wc1_lbnd_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H40 {
	struct {
		uint32_t rsv_0_3:4;
		/*VBC AXI WR Client2 low bound address*/
		uint32_t reg_vbc_axi_wc2_lbnd_lsb:28;
	};
	uint32_t val;
};
union VBC_SYS_H44 {
	struct {
		/*VBC AXI WR Client2 low bound address*/
		uint32_t reg_vbc_axi_wc2_lbnd_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H48 {
	struct {
		uint32_t rsv_0_3:4;
		/*VBC AXI WR Client0 upper bound address*/
		uint32_t reg_vbc_axi_wc0_ubnd_lsb:28;
	};
	uint32_t val;
};
union VBC_SYS_H4C {
	struct {
		/*VBC AXI WR Client0 upper bound address*/
		uint32_t reg_vbc_axi_wc0_ubnd_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H50 {
	struct {
		uint32_t rsv_0_3:4;
		/*VBC AXI WR Client1 upper bound address*/
		uint32_t reg_vbc_axi_wc1_ubnd_lsb:28;
	};
	uint32_t val;
};
union VBC_SYS_H54 {
	struct {
		/*VBC AXI WR Client1 upper bound address*/
		uint32_t reg_vbc_axi_wc1_ubnd_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H58 {
	struct {
		uint32_t rsv_0_3:4;
		/*VBC AXI WR Client2 upper bound address*/
		uint32_t reg_vbc_axi_wc2_ubnd_lsb:28;
	};
	uint32_t val;
};
union VBC_SYS_H5C {
	struct {
		/*VBC AXI WR Client2 upper bound address*/
		uint32_t reg_vbc_axi_wc2_ubnd_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H60 {
	struct {
		uint32_t rsv_0_9:10;
		/*VBC Encoder Meta base address (1KB)*/
		uint32_t reg_vbc_meta_base_lsb:22;
	};
	uint32_t val;
};
union VBC_SYS_H64 {
	struct {
		/*VBC Encoder Meta base address (1KB)*/
		uint32_t reg_vbc_meta_base_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H68 {
	struct {
		uint32_t rsv_0_4:5;
		/*VBC Encoder Meta pitch (32B)*/
		uint32_t reg_vbc_meta_pit:10;
		uint32_t rsv_15_31:17;
	};
	uint32_t val;
};
union VBC_SYS_H70 {
	struct {
		uint32_t rsv_0_9:10;
		/*VBC Encoder Luma base address (1KB)*/
		uint32_t reg_vbc_luma_base_lsb:22;
	};
	uint32_t val;
};
union VBC_SYS_H74 {
	struct {
		/*VBC Encoder Luma base address (1KB)*/
		uint32_t reg_vbc_luma_base_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H78 {
	struct {
		uint32_t rsv_0_9:10;
		/*VBC Encoder Chroma base address (1KB)*/
		uint32_t reg_vbc_chroma_base_lsb:22;
	};
	uint32_t val;
};
union VBC_SYS_H7C {
	struct {
		/*VBC Encoder Chroma base address (1KB)*/
		uint32_t reg_vbc_chroma_base_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H80 {
	struct {
		uint32_t rsv_0_9:10;
		/*VBC Decoder Meta base address (1KB)*/
		uint32_t reg_vbd_meta_base_lsb:22;
	};
	uint32_t val;
};
union VBC_SYS_H84 {
	struct {
		/*VBC Decoder Meta base address (1KB)*/
		uint32_t reg_vbd_meta_base_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H88 {
	struct {
		uint32_t rsv_0_4:5;
		/*VBC Decoder Meta pitch (32B)*/
		uint32_t reg_vbd_meta_pit:10;
		uint32_t rsv_15_31:17;
	};
	uint32_t val;
};
union VBC_SYS_H90 {
	struct {
		uint32_t rsv_0_9:10;
		/*VBC Decoder Luma base address (1KB)*/
		uint32_t reg_vbd_luma_base_lsb:22;
	};
	uint32_t val;
};
union VBC_SYS_H94 {
	struct {
		/*VBC Decoder Luma base address (1KB)*/
		uint32_t reg_vbd_luma_base_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_H98 {
	struct {
		uint32_t rsv_0_9:10;
		/*VBC Decoder Chroma base address (1KB)*/
		uint32_t reg_vbd_chroma_base_lsb:22;
	};
	uint32_t val;
};
union VBC_SYS_H9C {
	struct {
		/*VBC Decoder Chroma base address (1KB)*/
		uint32_t reg_vbd_chroma_base_msb:32;
	};
	uint32_t val;
};
union VBC_SYS_HA0 {
	struct {
		/*VBC lossy mode enable*/
		uint32_t reg_vbc_lossy_en:1;
		uint32_t rsv_1_3:3;
		/*
		 * "VBC lossy mode truncate bits
		 * 0: 1bit
		 * 1: 2bits
		 * 2: 3bits
		 * 3: 4bits"
		 */
		uint32_t reg_vbc_lossy_tb:2;
		uint32_t rsv_6_7:2;
		/*VBC lossy EU(32x4) target bits*/
		uint32_t reg_vbc_lossy_rc_tb:8;
		uint32_t rsv_16_24:8;
		/*Clear lossy counter*/
		uint32_t reg_vbc_lossy_cnt_clr:8;
	};
	uint32_t val;
};
union VBC_SYS_HA4 {
	struct {
		uint32_t rsv_0_1:2;
		/*VBC RC goto lossy mode threshold*/
		uint32_t reg_vbc_rc_goto_thr:5;
		uint32_t rsv_7:1;
		/*VBC RC exit lossy mode threshold*/
		uint32_t reg_vbc_rc_exit_thr:6;
		uint32_t rsv_14_29:16;
		/*
		 * "VBC RC mode chane delay in EU unit
		 * 0: 1
		 * 1: 2
		 * 2: 3
		 * 3: 4"
		 */
		uint32_t reg_vbc_lossy_delay:2;
	};
	uint32_t val;
};
union VBC_SYS_HA8 {
	struct {
		/*VBC lossy cu counts*/
		uint32_t reg_vbc_lossy_cu_cnt:32;
	};
	uint32_t val;
};
union VBC_SYS_HAC {
	struct {
		/*VBC lossy accumulated error*/
		uint32_t reg_vbc_lossy_acc_err:32;
	};
	uint32_t val;
};
union VBC_SYS_HB0 {
	struct {
		/*Picture width in pixel minus 1*/
		uint32_t reg_pic_width_m1:13;
		uint32_t rsv_13_15:3;
		/*Picture height in pixel minus 1*/
		uint32_t reg_pic_height_m1:13;
		uint32_t rsv_29_31:3;
	};
	uint32_t val;
};

union VBC_SYS_HB4 {
	struct {
		/* 0: HEVC mode: VBE 64 lines stream packing
		 * 1: AVC mode: VBE 16 lines stream packing
		 */
		uint32_t reg_avc_mode:1;
		/* VENC deblocking is disable */
		uint32_t reg_vbe_ve_db_dis:1;
		uint32_t reg_vbd_ve_db_dis:1;
		uint32_t rsv_3_3:1;
		/* VBC luma plane y coordinate offset line setting
		 * 0: 0 line
		 * 1: 4 lines
		 * 2: 8 lines
		 * 3: 12 lines
		 */
		uint32_t reg_wbc_luma_y_offset:2;
		/* VBC chroma plane y coordinate offset line setting
		 * 0: 0 line
		 * 1: 4 lines
		 * 2: 8 lines
		 * 3: 12 lines
		 */
		uint32_t reg_wbc_chroma_y_offset:2;
		uint32_t rsv_8_31:24;
	};
	uint32_t val;
};

union VBC_SYS_HC0 {
	struct {
		/*Luma compressed buffer size, in byte unit*/
		uint32_t reg_luma_cpx_sz:32;
	};
	uint32_t val;
};

union VBC_SYS_HC4 {
	struct {
		/*Chroma compressed buffer size, in byte unit*/
		uint32_t reg_chroma_cpx_sz:32;
	};
	uint32_t val;
};

struct VBC_SYS_C {
	union VBC_SYS_H00 h00;
	union VBC_SYS_H04 h04;
	union VBC_SYS_H08 h08;
	union VBC_SYS_H0C h0C;
	union VBC_SYS_H10 h10;
	union VBC_SYS_H14 h14;
	union VBC_SYS_H18 h18;
	union VBC_SYS_H1C h1C;
	union VBC_SYS_H20 h20;
	union VBC_SYS_H24 h24;
	union VBC_SYS_H28 h28;
	union VBC_SYS_H2C h2C;
	union VBC_SYS_H30 h30;
	union VBC_SYS_H34 h34;
	union VBC_SYS_H38 h38;
	union VBC_SYS_H3C h3C;
	union VBC_SYS_H40 h40;
	union VBC_SYS_H44 h44;
	union VBC_SYS_H48 h48;
	union VBC_SYS_H4C h4C;
	union VBC_SYS_H50 h50;
	union VBC_SYS_H54 h54;
	union VBC_SYS_H58 h58;
	union VBC_SYS_H5C h5C;
	union VBC_SYS_H60 h60;
	union VBC_SYS_H64 h64;
	union VBC_SYS_H68 h68;
	uint32_t    h6C;
	union VBC_SYS_H70 h70;
	union VBC_SYS_H74 h74;
	union VBC_SYS_H78 h78;
	union VBC_SYS_H7C h7C;
	union VBC_SYS_H80 h80;
	union VBC_SYS_H84 h84;
	union VBC_SYS_H88 h88;
	uint32_t    h8C;
	union VBC_SYS_H90 h90;
	union VBC_SYS_H94 h94;
	union VBC_SYS_H98 h98;
	union VBC_SYS_H9C h9C;
	union VBC_SYS_HA0 hA0;
	union VBC_SYS_HA4 hA4;
	union VBC_SYS_HA8 hA8;
	union VBC_SYS_HAC hAC;
	union VBC_SYS_HB0 hB0;
	union VBC_SYS_HB4 hB4;
	uint32_t    hB8;
	uint32_t    hBC;
	union VBC_SYS_HC0 hC0;
	union VBC_SYS_HC4 hC4;
};

#endif //__REG_VBC_SYS_H__

