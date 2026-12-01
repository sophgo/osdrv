/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_VC_STAT_H__
#define __REG_VC_STAT_H__

union VC_STAT_H00_C {
	struct {
		/*Report MSE SUM of current frame;*/
		uint32_t reg_stat_frm_mse_sum:32;
	};
	uint32_t val;
};
union VC_STAT_H10_C {
	struct {
		/*Report MAX QP of current frame;*/
		uint32_t reg_stat_frm_max_qp:6;
		uint32_t rsv_6_7:2;
		/*Report MIN QP of current frame;*/
		uint32_t reg_stat_frm_min_qp:6;
	};
	uint32_t val;
};
union VC_STAT_H14_C {
	struct {
		/*Report QP SUM of current frame;*/
		uint32_t reg_stat_frm_qp_sum:25;
	};
	uint32_t val;
};
union VC_STAT_H18_C {
	struct {
		/*Report QP histogram of current frame go;*/
		uint32_t reg_stat_frm_qp_hist_go:1;
		uint32_t rsv_1_7:7;
		/*Report QP histogram index of current frame;*/
		uint32_t reg_stat_frm_qp_hist_idx:6;
	};
	uint32_t val;
};
union VC_STAT_H1C_C {
	struct {
		/*Report MADP SUM of current frame (unit CTU);*/
		uint32_t reg_stat_frm_qp_hist_rd:20;
	};
	uint32_t val;
};
union VC_STAT_H30_C {
	struct {
		/*Report MADI SUM of current frame (unit CTU);*/
		uint32_t reg_stat_frm_madi_sum:32;
	};
	uint32_t val;
};
union VC_STAT_H34_C {
	struct {
		/*Report MADP SUM of current frame (unit CTU);*/
		uint32_t reg_stat_frm_madp_sum:32;
	};
	uint32_t val;
};
union VC_STAT_H38_C {
	struct {
		/*Report MADI histogram of current frame go;*/
		uint32_t reg_stat_frm_madi_hist_go:1;
		/*Report MADI histogram index of current frame;*/
		uint32_t reg_stat_frm_madi_hist_idx:7;
		/*Report MADI histogram of current frame;*/
		uint32_t reg_stat_frm_madi_hist_rd:24;
	};
	uint32_t val;
};
union VC_STAT_H3C_C {
	struct {
		/*Report I4 early terminated count;*/
		uint32_t reg_stat_frm_early_term:32;
	};
	uint32_t val;
};
union VC_STAT_H40_C {
	struct {
		/*Report foreground CU16 count;*/
		uint32_t reg_stat_frm_fg_cu16_cnt:32;
	};
	uint32_t val;
};
union VC_STAT_H4C_C {
	struct {
		/*Report bitstream output byte length;*/
		uint32_t reg_stat_frm_bso_blen:25;
	};
	uint32_t val;
};
union VC_STAT_H50_C {
	struct {
		/*Report Header bits SUM of current frame;*/
		uint32_t reg_stat_frm_hdr_sum:20;
	};
	uint32_t val;
};
union VC_STAT_H54_C {
	struct {
		/*Report Residual bits SUM of current frame;*/
		uint32_t reg_stat_frm_res_sum:24;
	};
	uint32_t val;
};
union VC_STAT_H58_C {
	struct {
		/*Bit Error accumulator;*/
		uint32_t reg_bit_err_accum:32;
	};
	uint32_t val;
};
union VC_STAT_H5C_C {
	struct {
		/*Block QP accumulator;*/
		uint32_t reg_blk_qp_accum:32;
	};
	uint32_t val;
};

union VC_STAT_H70_C {
	struct {
		/*IMV 2Cand Original Count;*/
		uint32_t reg_ime_2cand_org_cnt : 32;
	};
	uint32_t val;
};

union VC_STAT_H74_C {
	struct {
		/*IMV 2Cand Count;*/
		uint32_t reg_ime_2cand_cnt : 32;
	};
	uint32_t val;
};

union VC_STAT_H78_C {
	struct {
		/*IMV 2Cand sum of ABS MVDX;*/
		uint32_t reg_ime_2cand_abs_mvdx : 32;
	};
	uint32_t val;
};

union VC_STAT_H7C_C {
	struct {
		/*IMV 2Cand sum of ABS MVDY;*/
		uint32_t reg_ime_2cand_abs_mvdy : 32;
	};
	uint32_t val;
};

union VC_STAT_H80_C {
	struct {
		/*Set/Get SSE information of specified regions;*/
		uint32_t reg_stat_frm_sse_go:1;
		/*Set/Get SSE information of specified regions
		 *0: read SSE windows settings
		 *1: set SSE windows corrdinates;
		 */
		uint32_t reg_stat_frm_sse_rw:1;
		uint32_t rsv_2_3:2;
		/*Set/Get SSE index of regions;*/
		uint32_t reg_stat_frm_sse_idx:3;
		uint32_t rsv_7_15:9;
		/*Set/Get SSE Read type
		 *0: read SSE
		 *1: read X start/end
		 *2: read Y start/end;
		 */
		uint32_t reg_stat_frm_sse_rtype:3;
		uint32_t rsv_19_23:5;
		/*Set/Get SSE Region enable
		 *8 bits for 8 regions;
		 */
		uint32_t reg_stat_frm_sse_ena:8;
	};
	uint32_t val;
};
union VC_STAT_H84_C {
	struct {
		uint32_t rsv_0_3:4;
		/*XST of SSE regions, unit 16pixels;*/
		uint32_t reg_stat_frm_sse_xst:12;
		uint32_t rsv_16_19:4;
		/*XEND of SSE regions, unit 16pixels;*/
		uint32_t reg_stat_frm_sse_xend:12;
	};
	uint32_t val;
};
union VC_STAT_H88_C {
	struct {
		uint32_t rsv_0_3:4;
		/*YST of SSE regions, unit 16pixels;*/
		uint32_t reg_stat_frm_sse_yst:12;
		uint32_t rsv_16_19:4;
		/*YEND of SSE regions, unit 16pixels;*/
		uint32_t reg_stat_frm_sse_yend:12;
	};
	uint32_t val;
};
union VC_STAT_H8C_C {
	struct {
		/*SSE information of sepcified region;*/
		uint32_t reg_stat_frm_sse_info:32;
	};
	uint32_t val;
};

union VC_STAT_HA0_C {
	struct {
		/*Get frame level M/C information;*/
		uint32_t reg_stat_frm_mc_go:1;
		uint32_t rsv_1_7:7;
		/*M/C index;*/
		uint32_t reg_stat_frm_mc_idx:8;
	};
	uint32_t val;
};
union VC_STAT_HA4_C {
	struct {
		/*frame level M/C information;*/
		uint32_t reg_stat_frm_mc_info:32;
	};
	uint32_t val;
};
union VC_STAT_H100_C {
	struct {
		/*Get coding unit information go;*/
		uint32_t reg_stat_frm_cu_go:1;
		uint32_t rsv_1_7:7;
		/*Get coding unit information index
		 *0: count of I4
		 *1: count of I8
		 *2: count of I16
		 *3: count of I32
		 *4: count of I64
		 *5: count of I128
		 *8: count of P/B4
		 *9: count of P/B8
		 *10: count of P/B16
		 *11: count of P/B32
		 *12: count of P/B64
		 *13: count of P/B128
		 *16: count of P/SKIP8
		 *17: count of P/SKIP16
		 *18: count of P/SKIP32;
		 */
		uint32_t reg_stat_frm_cu_idx:8;
	};
	uint32_t val;
};
union VC_STAT_H104_C {
	struct {
		/*Coding unit information of current frame;*/
		uint32_t reg_stat_frm_cu_info:32;
	};
	uint32_t val;
};
union VC_STAT_H110_C {
	struct {
		/*Get Performance information go;*/
		uint32_t reg_stat_frm_perf_go:1;
		uint32_t rsv_1_7:7;
		/*Get Performance information index
		 *0: frame encoding/decoding ticks
		 *1: frame encoding/decoding bandwidth
		 *2: decoding frame bit rate
		 *7~3: Reserved
		 *8: encoding/decoding bin rate
		 *9: ME/MC luma bandwidth
		 *10: ME/MC chroma bandwidth
		 *Others: Reserved;
		 */
		uint32_t reg_stat_frm_perf_idx:8;
	};
	uint32_t val;
};
union VC_STAT_H114_C {
	struct {
		/*Performance information of current frame;*/
		uint32_t reg_stat_frm_perf_info:32;
	};
	uint32_t val;
};
union VC_STAT_H120_C {
	struct {
		/*Current HW CTU X;*/
		uint32_t reg_stat_ctu_x:7;
		uint32_t rsv_7_15:9;
		/*Current HW CTU Y;*/
		uint32_t reg_stat_ctu_y:7;
	};
	uint32_t val;
};
union VC_STAT_H124_C {
	struct {
		/*Current HW CU X;*/
		uint32_t reg_stat_cu_x:4;
		/*Current HW CU Y;*/
		uint32_t reg_stat_cu_y:4;
	};
	uint32_t val;
};

union VC_STAT_H128_C {
	struct {
		/*Compression CTU X;*/
		uint32_t reg_cpx_ctu_x : 7;
		uint32_t rsv_7_15 : 9;
		/*Compression CTU Y;*/
		uint32_t reg_cpx_ctu_y : 7;
	};
	uint32_t val;
};

union VC_STAT_H12C_C {
	struct {
		/*Compression CU X;*/
		uint32_t reg_cpx_cu_x : 4;
		/*Compression CU Y;*/
		uint32_t reg_cpx_cu_y : 4;
	};
	uint32_t val;
};

union VC_STAT_H130_C {
	struct {
		/*Encode CTU X;*/
		uint32_t reg_enc_ctu_x : 7;
		uint32_t rsv_7_15 : 9;
		/*Encode CTU Y;*/
		uint32_t reg_enc_ctu_y : 7;
	};
	uint32_t val;
};

union VC_STAT_H134_C {
	struct {
		/*Encode CU X;*/
		uint32_t reg_enc_cu_x : 4;
		/*Encode CU Y;*/
		uint32_t reg_enc_cu_y : 4;
	};
	uint32_t val;
};

struct VC_STAT_C {
	union VC_STAT_H00_C h00;
	uint32_t      h04_ovfw; /*define by user no hw*/
	uint32_t      h08_h0c[2];
	union VC_STAT_H10_C h10;
	union VC_STAT_H14_C h14;
	union VC_STAT_H18_C h18;
	union VC_STAT_H1C_C h1C;
	uint32_t      h20_h2c[4];
	union VC_STAT_H30_C h30;
	union VC_STAT_H34_C h34;
	union VC_STAT_H38_C h38;
	union VC_STAT_H3C_C h3C;
	union VC_STAT_H40_C h40;
	uint32_t      h44_h48[2];
	union VC_STAT_H4C_C h4C;
	union VC_STAT_H50_C h50;
	union VC_STAT_H54_C h54;
	union VC_STAT_H58_C h58;
	union VC_STAT_H5C_C h5C;
	uint32_t      h60_h6c[4];
	union VC_STAT_H70_C h70;
	union VC_STAT_H74_C h74;
	union VC_STAT_H78_C h78;
	union VC_STAT_H7C_C h7C;
	union VC_STAT_H80_C h80;
	union VC_STAT_H84_C h84;
	union VC_STAT_H88_C h88;
	union VC_STAT_H8C_C h8C;
	uint32_t      h90_h9c[4];
	union VC_STAT_HA0_C hA0;
	union VC_STAT_HA4_C hA4;
	uint32_t      hA8_hFC[22];
	union VC_STAT_H100_C h100;
	union VC_STAT_H104_C h104;
	uint32_t       h108_h10c[2];
	union VC_STAT_H110_C h110;
	union VC_STAT_H114_C h114;
	uint32_t       h118_h11c[2];
	union VC_STAT_H120_C h120;
	union VC_STAT_H124_C h124;
	union VC_STAT_H128_C h128;
	union VC_STAT_H12C_C h12C;
	union VC_STAT_H130_C h130;
	union VC_STAT_H134_C h134;
	uint32_t       rdo_param[64]; // read from STAT reg by A0 A4
	uint32_t       qp_hist[52]; // read from STAT reg by 0x18 0x1c
	uint32_t       frm_madi_hist[32]; // read from STAT reg by 0x38 to be check
	uint32_t       cu_info[19]; // read from STAT reg
	uint32_t       enc_cycle;
	uint32_t       enc_bw;
	uint32_t       bs_over_flow;
};

#endif //__REG_VC_STAT_H__

