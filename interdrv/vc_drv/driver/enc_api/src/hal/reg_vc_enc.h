/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_VC_ENC_H__
#define __REG_VC_ENC_H__

union VC_ENC_H00_C {
	struct {
		/*ENC force P/B all INTRA CU;*/
		uint32_t reg_enc_force_all_intra:1;
		/*ENC force P/B all INTER CU
		 *priority, force inter > force intra;
		 */
		uint32_t reg_enc_force_all_inter:1;
		/*ENC force P/B all zero MV;*/
		uint32_t reg_enc_force_zero_mv:1;
		/*ENC force P/B skip enable
		 *priority force skip > force zero MV;
		 */
		uint32_t reg_enc_force_skip:1;
		/*ENC support two reference frames;*/
		uint32_t reg_enc_multi_ref_en:1;
		/*ENC constrained MV enable for IME/FME;*/
		uint32_t reg_enc_cons_mv_en:1;
		/*ENC constrained MVD enable for IME to reduce candidates;*/
		uint32_t reg_enc_cons_mvd_en:1;
		/*ENC MV Clip enable for IME_AMVP;*/
		uint32_t reg_enc_mv_clip_en:1;
		/*ENC constrained frational part of MV
		 *0: disable (no constraint)
		 *1: only support 0.5 (half) for any size of blocks.
		 *2, 3: Reserved
		 *4: only support 0.5 (half) for 16x16 blocks.
		 *5: only support integer for 8x8 blocks.;
		 */
		uint32_t reg_enc_cons_fme:4;
		/*ENC constrained Merge candidates enable;*/
		uint32_t reg_enc_cons_mrg:1;
		uint32_t rsv_13_29:17;
		/*ENC foreground cost enable;*/
		uint32_t reg_enc_fg_cost_en:1;
		/*ENC Disable I4 in P frame;*/
		uint32_t reg_enc_dis_inter_i4:1;
	};
	uint32_t val;
};
union VC_ENC_H04_C {
	struct {
		/*ENC constrained PUX low bound, pixel integer part from 0
		 *Note: 2's complement S14;
		 */
		uint32_t reg_enc_cons_pux_lbnd:15;
		uint32_t rsv_15_15:1;
		/*ENC constrained PUX upper bound, pixel integer part from 0;*/
		uint32_t reg_enc_cons_pux_ubnd:15;
	};
	uint32_t val;
};
union VC_ENC_H08_C {
	struct {
		/*ENC constrained PUY low bound, pixel integer part from 0;*/
		uint32_t reg_enc_cons_puy_lbnd:15;
		uint32_t rsv_15_15:1;
		/*ENC constrained PUY upper bound, pixel integer part from 0;*/
		uint32_t reg_enc_cons_puy_ubnd:15;
	};
	uint32_t val;
};
union VC_ENC_H0C_C {
	struct {
		/*ENC IME X search range,
		 *0: -8, 7
		 *1: -16, 15
		 *2: -32, 31
		 *3: -64, 63;
		 */
		uint32_t reg_enc_ime_xsr:2;
		uint32_t rsv_2_3:2;
		/*ENC IME Y search range,
		 *0: -8, 7
		 *1: -16, 15
		 *2: -32, 31
		 *3: -64, 63;
		 */
		uint32_t reg_enc_ime_ysr:2;
		uint32_t rsv_6:1;
		/*ENC AVC IME TMP enable*/
		uint32_t reg_avc_ime_tmp_en:1;
		/*ENC constrained Merge MVX to reduce candidates;*/
		uint32_t reg_enc_mrg_mvx_thr:4;
		/*ENC constrained Merge MVY to reduce candidates;*/
		uint32_t reg_enc_mrg_mvy_thr:4;
		/*ENC constrained integer MVDX for IME to reduce candidates
		 *if abs(mvdx) < mvdx_thr and abs(mvdy) < mvdy_thr
		 *then reduce candidates to Single;
		 */
		uint32_t reg_enc_ime_mvdx_thr:8;
		/*ENC constrained integer MVDY for IME to reduce candidates
		 *if abs(mvdx) < mvdx_thr and abs(mvdy) < mvdy_thr
		 *then reduce candidates to Single;
		 */
		uint32_t reg_enc_ime_mvdy_thr:8;
	};
	uint32_t val;
};
union VC_ENC_H14_C {
	struct {
		/*ENC fixed QP flag;*/
		uint32_t reg_enc_fixed_qp:1;
		/*ENC QPMap enable
		 *0: Disable
		 *1: QPMAP in DRAM
		 *2: 8 Windows
		 *3: Reserved;
		 */
		uint32_t reg_enc_qpmap_mode:2;
		uint32_t rsv_3_3:1;
		/*ENC QP mode if CU size is great than 16
		 *0: max
		 *1: min
		 *2: average
		 *3: reserved;
		 */
		uint32_t reg_enc_qp_mode:2;
		uint32_t rsv_6_7:2;
		/*ENC QP offset fuse
		 *0: MADI_QP_OFS
		 *1: 0.75 * MADI_QP_OFS + 0.25 AVG_QP_OFS
		 *2: 0.5 * MADI_QP_OFS + 0.5 AVG_QP_OFS
		 *3: 0.25 * MADI_QP_OFS + 0.75 AVG_QP_OFS
		 *4: AVG_QP_OFS;
		 */
		uint32_t reg_enc_qp_ofs_fuse:3;
		uint32_t rsv_11_15:5;
		/*ENC enable QP for 8 windows;*/
		uint32_t reg_enc_qp_win_en:8;
	};
	uint32_t val;
};
union VC_ENC_H18_C {
	struct {
		/*ENC QP Update, 0: CTU, 1: CU;*/
		uint32_t reg_enc_qp_upd:1;
		/*ENC constrain QP clip(QP_MAX, QP_MIN, CurQP);*/
		uint32_t reg_enc_cons_qp:1;
		/*ENC constrain DQP clip(DQP_MAX, DQP_MIN, CurDQP);*/
		uint32_t reg_enc_cons_delta_qp:1;
		/*ENC enable to output MAD information;*/
		uint32_t reg_enc_mad_out_en:1;
		/*ENC enable to read CU depth information;*/
		uint32_t reg_enc_cudep_en:1;
	};
	uint32_t val;
};
union VC_ENC_H1C_C {
	struct {
		/*ENC Max QP, 63;*/
		uint32_t reg_enc_max_qp:6;
		uint32_t rsv_6_7:2;
		/*ENC Min QP, 0;*/
		uint32_t reg_enc_min_qp:6;
		uint32_t rsv_14_15:2;
		/*ENC Max delta QP, S5, 31;*/
		uint32_t reg_enc_max_delta_qp:6;
		uint32_t rsv_22_23:2;
		/*ENC Min delta QP, S5, -32;*/
		uint32_t reg_enc_min_delta_qp:6;
	};
	uint32_t val;
};
union VC_ENC_H20_C {
	struct {
		uint32_t reg_enc_mv_range_lbnd:16;
		uint32_t reg_enc_mv_range_ubnd:16;
	};
	uint32_t val;
};

union VC_ENC_H24_C {
	struct {
		uint32_t reg_enc_mvd_range_lbnd:16;
		uint32_t reg_enc_mvd_range_ubnd:16;
	};
	uint32_t val;
};
union VC_ENC_H40_C {
	struct {
		/*Row average bit bumber;*/
		uint32_t reg_row_avg_bit:20;
	};
	uint32_t val;
};
union VC_ENC_H44_C {
	struct {
		/*Error Compensation scale;*/
		uint32_t reg_err_comp_scl:10;
		uint32_t rsv_10_15:6;
		/*Division normalized scale;*/
		uint32_t reg_ctu_num_norm_scl:10;
	};
	uint32_t val;
};
union VC_ENC_H48_C {
	struct {
		/*Row QP delta;*/
		uint32_t reg_row_qp_delta:4;
		uint32_t rsv_4_7:4;
		/*Row overflow QP delta;*/
		uint32_t reg_row_ovf_qp_delta:2;
	};
	uint32_t val;
};
union VC_ENC_H4C_C {
	struct {
		/*I4 MADI early terminated threshold;*/
		uint32_t reg_i4_madi_thr:8;
		uint32_t rsv_8_30:23;
		/*I4 MADI early terminated enable;*/
		uint32_t reg_i4_early_term_en:1;
	};
	uint32_t val;
};
union VC_ENC_H50_C {
	struct {
		/*I4 MADI early terminated target;*/
		uint32_t reg_pic_i4_term_target:22;
	};
	uint32_t val;
};
union VC_ENC_H54_C {
	struct {
		/*LMS LR M, (Q.16) << 6, left fraction part;*/
		uint32_t reg_lms_lrm:10;
		uint32_t rsv_10_15:6;
		/*LMS LR C, (Q.16) << 6, left fraction part;*/
		uint32_t reg_lms_lrc:10;
	};
	uint32_t val;
};
union VC_ENC_H58_C {
	struct {
		/*LMS M max, Q3.15;*/
		uint32_t reg_lms_m_max:18;
	};
	uint32_t val;
};
union VC_ENC_H5C_C {
	struct {
		/*LMS M max, Q3.15;*/
		uint32_t reg_lms_m_min:18;
	};
	uint32_t val;
};
union VC_ENC_H60_C {
	struct {
		/*LMS C max, Q3.15;*/
		uint32_t reg_lms_c_max:18;
	};
	uint32_t val;
};
union VC_ENC_H64_C {
	struct {
		/*LMS C min, Q3.15;*/
		uint32_t reg_lms_c_min:18;
	};
	uint32_t val;
};
union VC_ENC_H70_C {
	struct {
		/*ENC Distortion Chroma Weight Q3.5;*/
		uint32_t reg_dist_chroma_weight:8;
		/*ENC Motion level MV gain Q2.4;*/
		uint32_t reg_ml_mv_gain:6;
		uint32_t rsv_14_15:2;
		/*ENC Motion level SATD gain Q2.4;*/
		uint32_t reg_ml_satd_gain:6;
	};
	uint32_t val;
};
union VC_ENC_H74_C {
	struct {
		/*ENC foreground threshold gain;*/
		uint32_t reg_fg_th_gain:6;
		uint32_t rsv_6_7:2;
		/*ENC foreground threshold offset;*/
		uint32_t reg_fg_th_ofs:7;
		uint32_t rsv_15_15:1;
		/*ENC foreground threshold bias;*/
		uint32_t reg_fg_th_bias:8;
	};
	uint32_t val;
};
union VC_ENC_H80_C {
	struct {
		/*ENC Program Table go;*/
		uint32_t reg_enc_prg_tab_go:1;
		/*ENC Program Table read/write;*/
		uint32_t reg_enc_prg_tab_rw:1;
		uint32_t rsv_2_3:2;
		/*ENC Program Table index
		 *0: ROI WIN START POS, ROI WIN QP, ROI WIN END POS
		 *4: TCL/LumaLUT
		 *5: QLLUT
		 *8: SI_TAB (Self-Information Table)
		 *9: Ratio (Bit estimation for LastPosXY)
		 *10: M/C table (Bit estimation for SIG and GT1)
		 *12: Row QP
		 *13: BG/FG;
		 */
		uint32_t reg_enc_prg_tab_idx:4;
		uint32_t rsv_8_15:8;
		/*ENC Program Table read/write address
		 *4: TC/LumaLUT
		 *total 12 entry
		 *8: 16 entry.
		 *9: Ratio
		 *a0: {inter_L_TU8, inter_L_TU4},
		 *a1: {inter_L_TU32, inter_L_TU16}
		 *a2: {inter_C_TU8, inter_C_TU4},
		 *a3: {N/A, N/A}
		 *a4: {intra_L_TU8, intra_L_TU4},
		 *a5: {intra_L_TU32, intra_L_TU16}
		 *a6: {intra_C_TU8, intra_C_TU4},
		 *a7: {N/A, N/A}
		 *10: M/C
		 *a0~a3, luma inter m_sig0/1, c_sig0/1, tu4
		 *a4~a15,  luma inter m_sig0/1, c_sig0/1, tu8/16/32
		 *a16~a31,  luma intra m_sig0/1, c_sig0/1, tu4/8/16/32
		 *a32 ~ a63, chroma inter/intra m/c sig0/1
		 *13: BG/FG
		 *a0: intra32/16/8/4 BG_weight
		 *a1: inter32/16/8/4 BG_weight
		 *a2: skip32/16/8 BG_weight
		 *a3, 4: intra32/16/8 BG_Bias
		 *a5, 6: inter32/16/8 BG_Bias
		 *a7, 8: inter32/16/8 BG_Bias
		 *a9: intra32/16/8/4 FG_weight
		 *a10: inter32/16/8/4 FG_weight
		 *a11: skip32/16/8 FG_weight
		 *a12, 13: intra32/16/8 FG_Bias
		 *a14, 15: inter32/16/8 FG_Bias
		 *a16: skip32/16/8 FG_Bias;
		 */
		uint32_t reg_enc_prg_tab_addr:8;
	};
	uint32_t val;
};
union VC_ENC_H84_C {
	struct {
		/*ENC Program Table write data
		 *0: ROI WIN POS,
		 *  bit31~16, Y Start align 16pixels
		 *  bit15~0,   X Start align 16pixels
		 *1: ROI WIN QP
		 *  bit0: ABS QP,
		 *  bit15~bit8, QP
		 *2: ROI WIN W/H
		 *  bit31~bit16, Y end align 16pixels
		 *  bit15~bit0, X end align 16pixels
		 *4: TCLUT
		 *    {Check FW programming guide}
		 *5: QLLUT
		 *   {SQRT_LAMBDA(15bits), LAMBAD(16bits)}
		 *8: {MPS (16bits), LPS (16bits)}
		 *9: {High WORD(16bits), Low WORD(16bits)}
		 *10: 18bits;
		 */
		uint32_t reg_enc_prg_tab_wd:32;
	};
	uint32_t val;
};
union VC_ENC_H88_C {
	struct {
		/*ENC Program Table read data;*/
		uint32_t reg_enc_prg_tab_rd:32;
	};
	uint32_t val;
};

union VC_ENC_H8C_C {
	struct {
		/*smt enc ai dqp enable;*/
		uint32_t reg_ai_map_en:1;
		/*smt enc ai dqp smooth enable;*/
		uint32_t reg_ai_smooth_qp_en:1;
		/*smt enc ai confidence scale (default = 41);*/
		uint32_t reg_conf_scale:6;
		/*smt enc ai clip3 min (default = 0);*/
		uint32_t reg_tclip_min:4;
		/*smt enc ai clip3 max (default = 15);*/
		uint32_t reg_tclip_max:4;
		/*smt enc isp dqp enable;*/
		uint32_t reg_isp_map_en:1;
		/*smt enc isp skip map enable;*/
		uint32_t reg_skip_map_en:1;
		/*smt enc isp trans value (default = -7);*/
		uint32_t reg_trans_qp:7;
		/*smt enc isp trans value (default = -3);*/
		uint32_t reg_motion_qp:7;
	};
	uint32_t val;
};

union VC_ENC_H90_C {
	struct {
		/*smt enc ai/isp dqp clip min (default = -10);*/
		uint32_t reg_clip_delta_qp_min:7;
		uint32_t rsv_5_7:1;
		/*smt enc ai/isp dqp clip min (default = 10);*/
		uint32_t reg_clip_delta_qp_max:7;
	};
	uint32_t val;
};
struct VC_ENC_C {
	union VC_ENC_H00_C h00;
	union VC_ENC_H04_C h04;
	union VC_ENC_H08_C h08;
	union VC_ENC_H0C_C h0C;
	uint32_t     h10;
	union VC_ENC_H14_C h14;
	union VC_ENC_H18_C h18;
	union VC_ENC_H1C_C h1C;
	union VC_ENC_H20_C h20;
	union VC_ENC_H24_C h24;
	uint32_t     h28_H3C[6];
	union VC_ENC_H40_C h40;
	union VC_ENC_H44_C h44;
	union VC_ENC_H48_C h48;
	union VC_ENC_H4C_C h4C;
	union VC_ENC_H50_C h50;
	union VC_ENC_H54_C h54;
	union VC_ENC_H58_C h58;
	union VC_ENC_H5C_C h5C;
	union VC_ENC_H60_C h60;
	union VC_ENC_H64_C h64;
	uint32_t     h68_h6C[2];
	union VC_ENC_H70_C h70;
	union VC_ENC_H74_C h74;
	uint32_t     h78_h88[5];
	union VC_ENC_H8C_C h8C;
	union VC_ENC_H90_C h90;
};
#endif //__REG_VC_ENC_H__


