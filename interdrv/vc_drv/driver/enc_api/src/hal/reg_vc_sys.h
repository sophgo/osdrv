/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_VC_SYS_H__
#define __REG_VC_SYS_H__

union VC_SYS_H00_C {
	struct {
		uint32_t reg_vc_sw_rst_core:1;
		uint32_t reg_vc_sw_rst_fab:1;
		uint32_t reg_vc_sw_rst_sys:1;
	};
	uint32_t val;
};
union VC_SYS_H04_C {
	struct {
		uint32_t reg_vc_sw_rst_core_done:1;
		uint32_t reg_vc_sw_rst_fab_done:1;
		uint32_t reg_vc_sw_rst_sys_done:1;
		uint32_t rsv_3_29:27;
		uint32_t reg_vc_slice_done:1;
		uint32_t reg_vc_pic_done:1;
	};
	uint32_t val;
};

union VC_SYS_H08_C {
	struct {
		uint32_t reg_vc_CPX_slice_end : 1;
		uint32_t reg_vc_CPX_pic_done : 1;
		uint32_t reg_vc_ENC_slice_end : 1;
		uint32_t reg_vc_ENC_PIC_done : 1;
		uint32_t reg_vc_PPU_slice_end : 1;
		uint32_t reg_vc_PPU_pic_done : 1;
		uint32_t reg_vc_SRC_slice_end : 1;
		uint32_t reg_vc_SRC_pic_done : 1;
		uint32_t reg_vc_BS_output_slice_end : 1;
		uint32_t reg_vc_BS_output_picture_end : 1;
		uint32_t rsv_10_31 : 22;
	};
	uint32_t val;
};

union VC_SYS_H10_C {
	struct {
		uint32_t reg_vc_int_en:16;
		uint32_t rsv_16_30:15;
		uint32_t reg_vc_int_clr:1;
	};
	uint32_t val;
};
union VC_SYS_H14_C {
	struct {
		uint32_t reg_vc_int_vec:32;
	};
	uint32_t val;
};
union VC_SYS_H20_C {
	struct {
		uint32_t reg_vc_cac_en:1;
		uint32_t reg_vc_cg_en:1;
		uint32_t reg_vc_cg_larb_en:1;
		uint32_t rsv_3_15:13;
		uint32_t reg_vc_cg_inter_en:1;
		uint32_t reg_vc_cg_intra_en:1;
		uint32_t reg_vc_cg_cavlc_en:1;
		uint32_t reg_vc_cg_cabac_en:1;
	};
	uint32_t val;
};
union VC_SYS_H24_C {
	struct {
		uint32_t reg_vc_cg_sip_en[2];
	};
	uint32_t val[2];
};
union VC_SYS_H2C_C {
	struct {
		uint32_t reg_vc_cg_sip_status:32;
	};
	uint32_t val;
};
union VC_SYS_H40_C {
	struct {
		uint32_t reg_vc_ck_wakeup:1;
		uint32_t rsv_1_7:7;
		uint32_t reg_vc_ck_status:24;
	};
	uint32_t val;
};
union VC_SYS_H80_C {
	struct {
		uint32_t reg_vc_cac_mode:1;
		uint32_t reg_vc_cac_sw_mode:3;
		uint32_t reg_vc_cac_sw_upd:1;
		uint32_t rsv_5_15:11;
		uint32_t reg_vc_cac_sw_div:4;
	};
	uint32_t val;
};
union VC_SYS_H84_C {
	struct {
		uint32_t reg_vc_cac_hw_gear0:20;
	};
	uint32_t val;
};
union VC_SYS_H88_C {
	struct {
		uint32_t reg_vc_cac_hw_gear1:20;
	};
	uint32_t val;
};
union VC_SYS_H8C_C {
	struct {
		uint32_t reg_vc_cac_hw_gear2:20;
	};
	uint32_t val;
};
union VC_SYS_H90_C {
	struct {
		uint32_t reg_vc_cac_hw_gear3:20;
	};
	uint32_t val;
};
union VC_SYS_H94_C {
	struct {
		uint32_t reg_vc_cac_hw_gear4:20;
	};
	uint32_t val;
};
union VC_SYS_HA0_C {
	struct {
		uint32_t reg_vc_cc_inval_go:1;
		uint32_t reg_vc_cc_sw_rst:1;
		uint32_t rsv_2_3:2;
		uint32_t reg_vc_cc_status_clr:1;
		uint32_t rsv_5_15:11;
		uint32_t reg_vc_cc_inv_done:16;
	};
	uint32_t val;
};
union VC_SYS_HC0_C {
	struct {
		uint32_t reg_vc_ccu_dbg_sel:8;
		uint32_t reg_vc_irpu_dbg_sel:8;
		uint32_t reg_vc_iapu_dbg_sel:8;
		uint32_t reg_vc_rru_dbg_sel:8;
	};
	uint32_t val;
};
union VC_SYS_HC4_C {
	struct {
		uint32_t reg_vc_ppu_dbg_sel:8;
		uint32_t reg_vc_pru_dbg_sel:8;
		uint32_t rsv_16_23:8;
		uint32_t reg_vc_top_dbg_sel:8;
	};
	uint32_t val;
};
union VC_SYS_HD0_C {
	struct {
		uint32_t reg_vc_dbg_out_sel:8;
	};
	uint32_t val;
};
union VC_SYS_HD4_C {
	struct {
		uint32_t reg_vc_dbg_out:32;
	};
	uint32_t val;
};
union VC_SYS_H100_C {
	struct {
		uint32_t reg_vc_axi_rid0:4;
		uint32_t reg_vc_axi_wid0:4;
		uint32_t reg_vc_axi_rid1:4;
		uint32_t reg_vc_axi_wid1:4;
		uint32_t reg_vc_axi_rid2:4;
		uint32_t reg_vc_axi_wid2:4;
		uint32_t reg_vc_axi_rid3:4;
		uint32_t reg_vc_axi_wid3:4;
	};
	uint32_t val;
};
union VC_SYS_H104_C {
	struct {
		uint32_t reg_vc_axi_wc0_map:4;
		uint32_t reg_vc_axi_wc1_map:4;
		uint32_t reg_vc_axi_wc2_map:4;
		uint32_t reg_vc_axi_wc3_map:4;
		uint32_t reg_vc_axi_wc4_map:4;
		uint32_t reg_vc_axi_wc5_map:4;
		uint32_t reg_vc_axi_wc6_map:4;
		uint32_t reg_vc_axi_wc7_map:4;
	};
	uint32_t val;
};
union VC_SYS_H110_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc0_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H118_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc1_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H120_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc2_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H128_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc3_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H130_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc4_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H138_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc5_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H140_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc6_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H148_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc7_lbnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1A0_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc0_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1A8_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc1_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1B0_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc2_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1B8_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc3_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1C0_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc4_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1C8_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc5_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1D0_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc6_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H1D8_C {
	struct {
		uint32_t rsv_0_3:4;
		uint32_t reg_vc_axi_wc7_ubnd:28;
	};
	uint32_t val;
};
union VC_SYS_H240_C {
	struct {
		uint32_t reg_vc_axi_rc0_map:4;
		uint32_t reg_vc_axi_rc1_map:4;
		uint32_t reg_vc_axi_rc2_map:4;
		uint32_t reg_vc_axi_rc3_map:4;
		uint32_t reg_vc_axi_rc4_map:4;
		uint32_t reg_vc_axi_rc5_map:4;
		uint32_t reg_vc_axi_rc6_map:4;
		uint32_t reg_vc_axi_rc7_map:4;
	};
	uint32_t val;
};
struct VC_SYS_C {
	union VC_SYS_H00_C h00;
	union VC_SYS_H04_C h04;
	union VC_SYS_H08_C h08;
	union VC_SYS_H10_C h10;
	union VC_SYS_H14_C h14;
	union VC_SYS_H20_C h20;
	union VC_SYS_H24_C h24;
	union VC_SYS_H2C_C h2C;
	union VC_SYS_H40_C h40;
	union VC_SYS_H80_C h80;
	union VC_SYS_H84_C h84;
	union VC_SYS_H88_C h88;
	union VC_SYS_H8C_C h8C;
	union VC_SYS_H90_C h90;
	union VC_SYS_H94_C h94;
	union VC_SYS_HA0_C hA0;
	union VC_SYS_HC0_C hC0;
	union VC_SYS_HC4_C hC4;
	union VC_SYS_HD0_C hD0;
	union VC_SYS_HD4_C hD4;
	union VC_SYS_H100_C h100;
	union VC_SYS_H104_C h104;
	union VC_SYS_H110_C h110;
	union VC_SYS_H118_C h118;
	union VC_SYS_H120_C h120;
	union VC_SYS_H128_C h128;
	union VC_SYS_H130_C h130;
	union VC_SYS_H138_C h138;
	union VC_SYS_H140_C h140;
	union VC_SYS_H148_C h148;
	union VC_SYS_H1A0_C h1A0;
	union VC_SYS_H1A8_C h1A8;
	union VC_SYS_H1B0_C h1B0;
	union VC_SYS_H1B8_C h1B8;
	union VC_SYS_H1C0_C h1C0;
	union VC_SYS_H1C8_C h1C8;
	union VC_SYS_H1D0_C h1D0;
	union VC_SYS_H1D8_C h1D8;
	union VC_SYS_H240_C h240;
};

#endif //__REG_VC_SYS_H__

