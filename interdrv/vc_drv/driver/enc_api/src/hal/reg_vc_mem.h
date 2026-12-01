/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_VC_MEM_H__
#define __REG_VC_MEM_H__

union REG64_C {
	struct {
		uint32_t reg_lsb:32;
		uint32_t reg_msb:32;
	};
	uint64_t val;
};
union VC_MEM_H00_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Neighbor Management B base address (1KB);*/
		uint32_t reg_nm_b_base:22;
	};
	uint64_t val;
};
union VC_MEM_H08_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Neighbor Management A base address (1KB);*/
		uint32_t reg_nm_a_base:22;
	};
	uint64_t val;
};
union VC_MEM_H10_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Neighbor Management Col-located base address (1KB);*/
		uint32_t reg_nm_col_base:22;
	};
	uint64_t val;
};
union VC_MEM_H18_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Neighbor Management write back MV base address (1KB);*/
		uint32_t reg_nm_mv_base:22;
	};
	uint64_t val;
};
union VC_MEM_H20_C {
	struct {
		uint32_t rsv_0_4:5;
		/*Neighbor Management Col-located pitch (32B);*/
		uint32_t reg_nm_col_pit:10;
	};
	uint64_t val;
};
union VC_MEM_H30_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Intra Prediction Base address (1KB);*/
		uint32_t reg_iapu_base:22;
	};
	uint64_t val;
};
union VC_MEM_H40_C {
	struct {
		uint32_t rsv_0_9:10;
		/*In-loop filter B Luma base address (1KB);*/
		uint32_t reg_ilf_b_base:22;
	};
	uint64_t val;
};
union VC_MEM_H48_C {
	struct {
		uint32_t rsv_0_9:10;
		/*In-loop filter  A Luma base address (1KB);*/
		uint32_t reg_ilf_a_base:22;
	};
	uint64_t val;
};
union VC_MEM_H60_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Current decoded frame buffer base address (1KB);*/
		uint32_t reg_cur_fb_luma_lbase:22;
		uint32_t reg_cur_fb_luma_mbase:32;
	};
	uint64_t val;
};
union VC_MEM_H68_C {
	struct {
		uint32_t rsv_0_9:10;
		/*Current decoded frame buffer base address (1KB);*/
		uint32_t reg_cur_fb_chroma_lbase:22;
		uint32_t reg_cur_fb_chroma_mbase:32;
	};
	uint64_t val;
};
union VC_MEM_H70_C {
	struct {
		uint32_t rsv_0_4:5;
		/*Current decoded frame buffer pitch (32B);*/
		uint32_t reg_cur_fb_pit:10;
	};
	uint32_t val;
};
union VC_MEM_H80_C {
	struct {
		/*Program DPB Base;*/
		uint32_t reg_prg_dpb_base_go:1;
		/*Program DPB Base index, 0: Luma, 1: Chroma;*/
		uint32_t reg_prg_dpb_base_idx:1;
		/*Program DPB Base, 0: Read, 1: Write;*/
		uint32_t reg_prg_dpb_base_rw:1;
		/*Program DPB Base type, 0: org size, 1: subsample size;*/
		uint32_t reg_prg_dpb_base_type:1;
		uint32_t rsv_4_15:12;
		/*Program DPB Base Address;*/
		uint32_t reg_prg_dpb_base_addr:4;
	};
	uint32_t val;
};
union VC_MEM_H88_C {
	struct {
		/*Program DPB Base Write Data;*/
		uint32_t reg_prg_dpb_lbase_wd:32;
		uint32_t reg_prg_dpb_mbase_wd:32;
	};
	uint64_t val;
};
union VC_MEM_H90_C {
	struct {
		/*Program DPB Base Read Data;*/
		uint32_t reg_prg_dpb_lbase_rd:32;
		uint32_t reg_prg_dpb_mbase_rd:32;
	};
	uint64_t val;
};
union VC_MEM_HA0_C {
	struct {
		uint32_t rsv_0_9:10;
		/*QP/SKIP Map base address (1KB);*/
		uint32_t reg_qpmap_base:22;
	};
	uint64_t val;
};
union VC_MEM_HA8_C {
	struct {
		uint32_t rsv_0_4:5;
		/*QP/SKIP Map pitch (32B);*/
		uint32_t reg_qpmap_pit:10;
	};
	uint64_t val;
};
union VC_MEM_HB0_C {
	struct {
		uint32_t rsv_0_9:10;
		/*CU Depth Map base address (1KB);*/
		uint32_t reg_cudep_base:22;
	};
	uint64_t val;
};
union VC_MEM_HB8_C {
	struct {
		uint32_t rsv_0_4:5;
		/*CU Depth Map pitch (32B);*/
		uint32_t reg_cudep_pit:10;
	};
	uint64_t val;
};
union VC_MEM_HC0_C {
	struct {
		uint32_t rsv_0_9:10;
		/*AI dqp base address*/
		uint32_t reg_ai_dqp_src_base_lsb:22;
		uint32_t reg_ai_dqp_src_base_msb:32;
	};
	uint64_t val;
};

union VC_MEM_HC8_C {
	struct {
		uint32_t rsv_0_4:5;
		/*AI dqp pitch*/
		uint32_t reg_qpmap_pit:10;
	};
	uint64_t val;
};

union VC_MEM_HD0_C {
	struct {
		uint32_t rsv_0_9:10;
		/*ISP dqp base address*/
		uint32_t reg_isp_dqp_src_base_lsb:22;
		uint32_t reg_isp_dqp_src_base_msb:32;
	};
	uint64_t val;
};

union VC_MEM_HD8_C {
	struct {
		/*ISP dqp pitch*/
		uint32_t reg_qpmap_pit:14;
	};
	uint32_t val;
};
struct VC_MEM_C {
	union VC_MEM_H00_C h00;
	union VC_MEM_H08_C h08;
	union VC_MEM_H10_C h10;
	union VC_MEM_H18_C h18;
	union VC_MEM_H20_C h20;
	uint32_t     h28_H2c[2];
	union VC_MEM_H30_C h30;
	uint32_t     h38_H3c[2];
	union VC_MEM_H40_C h40;
	union VC_MEM_H48_C h48;
	uint32_t     h50_H5c[4];
	union VC_MEM_H60_C h60;
	union VC_MEM_H68_C h68;
	union VC_MEM_H70_C h70;
	uint32_t     h74_H7c[3];
	union VC_MEM_H80_C h80;
	uint32_t     h84;
	union VC_MEM_H88_C h88;
	union VC_MEM_H90_C h90;
	uint32_t     h98_H9c[2];
	union VC_MEM_HA0_C hA0;
	union VC_MEM_HA8_C hA8;
	union VC_MEM_HB0_C hB0;
	union VC_MEM_HB8_C hB8;
	union VC_MEM_HC0_C hC0;
	union VC_MEM_HC8_C hC8;
	union VC_MEM_HD0_C hD0;
	union VC_MEM_HD8_C hD8;
};
#endif //__REG_VC_MEM_H__

