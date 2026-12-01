/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __REG_VC_HDR_H__
#define __REG_VC_HDR_H__

union VC_HDR_SPS_REG_H00_C {
	struct {
		/*Min CU size,
		 *0: 4, 1: 8, 2: 16, 3: 32. 4: 64, 5: 128;
		 */
		uint32_t reg_min_cu_sz:3;
		uint32_t rsv_3_3:1;
		/*CTU size,
		 *0: 4, 1: 8, 2: 16, 3: 32. 4: 64, 5: 128;
		 */
		uint32_t reg_ctu_sz:3;
		uint32_t rsv_7_7:1;
		/*Min TU size,
		 *0: 4, 1: 8, 2: 16, 3: 32. 4: 64, 5: 128;
		 */
		uint32_t reg_min_tu_sz:3;
		uint32_t rsv_11_11:1;
		/*Max TU size,
		 *0: 4, 1: 8, 2: 16, 3: 32. 4: 64, 5: 128;
		 */
		uint32_t reg_max_tu_sz:3;
		uint32_t rsv_15_15:1;
		/*Max Inter TU depth;*/
		uint32_t reg_max_tu_dep_inter_m1:2;
		uint32_t rsv_18_19:2;
		/*Max Intra TU depth;*/
		uint32_t reg_max_tu_dep_intra_m1:2;
		uint32_t rsv_22_30:9;
		/*AVC transform8x8 flag;*/
		uint32_t reg_avc_txm8_flag:1;
	};
	uint32_t val;
};
union VC_HDR_SPS_REG_H04_C {
	struct {
		/*Luma Color Depth,
		 *1: 8bits, 2: 9bits, 4: 10bits;
		 */
		uint32_t reg_luma_bitdepth:3;
		uint32_t rsv_3_3:1;
		/*Chroma Color Depth,
		 *1: 8bits, 2: 9bits, 4: 10bits;
		 */
		uint32_t reg_chroma_bitdepth:3;
	};
	uint32_t val;
};
union VC_HDR_SPS_REG_H08_C {
	struct {
		/*PCM Luma Color Depth,
		 *1: 8bits, 2: 9bits, 4: 10bits;
		 */
		uint32_t reg_pcm_luma_bitdepth:3;
		uint32_t rsv_3_3:1;
		/*PCM Chroma Color Depth,
		 *1: 8bits, 2: 9bits, 4: 10bits;
		 */
		uint32_t reg_pcm_chroma_bitdepth:3;
		uint32_t rsv_7_7:1;
		/*PCM Min CU size,
		 *0: 4, 1: 8, 2: 16, 3: 32. 4: 64, 5: 128;
		 */
		uint32_t reg_pcm_min_cu_sz:3;
		uint32_t rsv_11_11:1;
		/*PCM CTU size,
		 *0: 4, 1: 8, 2: 16, 3: 32. 4: 64, 5: 128;
		 */
		uint32_t reg_pcm_ctu_sz:3;
	};
	uint32_t val;
};
union VC_HDR_SPS_REG_H10_C {
	struct {
		/*Asymmetric Part Mode flag;*/
		uint32_t reg_amp_flag:1;
		/*SAO flag;*/
		uint32_t reg_sao_flag:1;
		/*PCM flag;*/
		uint32_t reg_pcm_flag:1;
		/*Strong Intra Smooth flag;*/
		uint32_t reg_sis_flag:1;
	};
	uint32_t val;
};
union VC_HDR_SPS_REG_H14_C {
	struct {
		/*Picture width in CU minus 1;*/
		uint32_t reg_pic_width_cu_m1:9;
		uint32_t rsv_9_15:7;
		/*Picture height in CU minus 1;*/
		uint32_t reg_pic_height_cu_m1:9;
	};
	uint32_t val;
};
union VC_HDR_SPS_REG_H18_C {
	struct {
		/*Picture width in CTU minus 1;*/
		uint32_t reg_pic_width_ctu_m1:9;
		uint32_t rsv_9_15:7;
		/*Picture height in CTU minus 1;*/
		uint32_t reg_pic_height_ctu_m1:9;
	};
	uint32_t val;
};
union VC_HDR_PPS_REG_H80_C {
	struct {
		/*Dependent Slice flag;*/
		uint32_t reg_dependent_slice_flag:1;
		/*CABAC Sign Hiding flag;*/
		uint32_t reg_signed_hiding_flag:1;
		/*Tile flag;*/
		uint32_t reg_tile_flag:1;
		/*Temporal MVP flag;*/
		uint32_t reg_tmp_mvp_flag:1;
		uint32_t rsv_4_5:2;
		/*Weight Prediction flag;*/
		uint32_t reg_weight_pred_flag:1;
		/*Weight BiPrediction flag;*/
		uint32_t reg_weight_bipred_flag:1;
		/*Use integer MV only, SCC extension;*/
		uint32_t reg_use_integer_mv:1;
		/*Transformation Bypass flag;*/
		uint32_t reg_trans_bypass_flag:1;
		/*Entropy coding sync flag;*/
		uint32_t reg_entropy_sync_flag:1;
		/*Constrained Intra Prediction;*/
		uint32_t reg_cons_intra_pred:1;
		/*Parallel merge level minus 2;*/
		uint32_t reg_parallel_mgr_lvl_m2:4;
		uint32_t rsv_16_30:15;
		/* AVC Entropy Coding mode, 0: CAVLC, 1: CABAC */
		uint32_t reg_avc_entropy_coding:1;
	};
	uint32_t val;
};
union VC_HDR_PPS_REG_H84_C {
	struct {
		/*Current POC;*/
		uint32_t reg_cur_poc:32;
	};
	uint32_t val;
};
union VC_HDR_PPS_REG_H88_C {
	struct {
		/*Column number of tile minus 1;*/
		uint32_t reg_tile_col_m1:8;
		uint32_t rsv_8_15:8;
		/*Row number of tile minus 1;*/
		uint32_t reg_tile_row_m1:8;
	};
	uint32_t val;
};
union VC_HDR_PPS_REG_H8C_C {
	struct {
		/*Program tileID index X;*/
		uint32_t reg_prg_tileid_x:8;
		uint32_t rsv_8_15:8;
		/*Program tileID index Y;*/
		uint32_t reg_prg_tileid_y:8;
		uint32_t rsv_24_28:5;
		/*Program tileID read data sel,
		 *0: current write data, 1: tileID coordinates;
		 */
		uint32_t reg_prg_tileid_rd_sel:1;
		/*Program tileID read/write, 0: R, 1: W;*/
		uint32_t reg_prg_tileid_rw:1;
		/*Program tileID go, 1T pulse;*/
		uint32_t reg_prg_tileid_go:1;
	};
	uint32_t val;
};
union VC_HDR_PPS_REG_H90_C {
	struct {
		/*Program tileID coordinate X start;*/
		uint32_t reg_prg_tileid_xst:8;
		uint32_t rsv_8_15:8;
		/*Program tileID coordinate X end;*/
		uint32_t reg_prg_tileid_xend:8;
	};
	uint32_t val;
};
union VC_HDR_PPS_REG_H94_C {
	struct {
		/*Program tileID coordinate Y start;*/
		uint32_t reg_prg_tileid_yst:8;
		uint32_t rsv_8_15:8;
		/*Program tileID coordinate Y end;*/
		uint32_t reg_prg_tileid_yend:8;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H100_C {
	struct {
		/*Slice go;*/
		uint32_t reg_slice_go:1;
		/*CABAC initialization go;*/
		uint32_t reg_cabac_init_go:1;
		uint32_t rsv_2_7:6;
		/*Slice Done;*/
		uint32_t reg_slice_done:1;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H104_C {
	struct {
		/*I slice;*/
		uint32_t reg_i_slice:1;
		/*P slice;*/
		uint32_t reg_p_slice:1;
		/*B slice;*/
		uint32_t reg_b_slice:1;
		uint32_t rsv_3_3:1;
		/*CABAC Initialization Type;*/
		uint32_t reg_cabac_init_type:2;
		/*Col-located from L0 flag;*/
		uint32_t reg_col_l0_flag:1;
		/*Write Back MV flag;*/
		uint32_t reg_wb_mv_flag:1;
		/*MVD of L1 is zero flag;*/
		uint32_t reg_mvd_l1_zero_flag:1;
		uint32_t rsv_9_15:7;
		/*Col-located Buffer Read index;*/
		uint32_t reg_col_buf_ridx:4;
		/*Col-located Buffer Write index;*/
		uint32_t reg_col_buf_widx:4;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H108_C {
	struct {
		/*Number of reference L0 minus 1;*/
		uint32_t reg_num_ref_l0_act_m1:4;
		/*Number of reference L1 minus 1;*/
		uint32_t reg_num_ref_l1_act_m1:4;
		/*Col-located reference index;*/
		uint32_t reg_col_ref_idx:4;
		/*Max. merge candidates;*/
		uint32_t reg_max_merge_cand_m1:3;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H10C_C {
	struct {
		/*Program Reference List;*/
		uint32_t reg_prg_ref_list_go:1;
		/*Program Reference List, 0: L0, 1: L1;*/
		uint32_t reg_prg_ref_list_idx:1;
		/*Program Reference List, 0: Read, 1: Write;*/
		uint32_t reg_prg_ref_list_rw:1;
		uint32_t rsv_3_15:13;
		/*Program Reference List Address;*/
		uint32_t reg_prg_ref_list_addr:8;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H110_C {
	struct {
		/*Program Reference List Write Data;*/
		uint32_t reg_prg_ref_list_wd:32;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H114_C {
	struct {
		/*Program Reference List Read Data;*/
		uint32_t reg_prg_ref_list_rd:32;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H140_C {
	struct {
		/*Slice QP, 0 ~ 51;*/
		uint32_t reg_slice_qp:6;
		uint32_t rsv_6_7:2;
		/*Slice CB QP offset, -12 ~ 12;*/
		uint32_t reg_slice_cb_qp_ofs:5;
		uint32_t rsv_13_15:3;
		/*Slice CR QP offset, -12 ~ 12;*/
		uint32_t reg_slice_cr_qp_ofs:5;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H144_C {
	struct {
		/*Program Scaling List;*/
		uint32_t reg_prg_scl_list_go:1;
		uint32_t rsv_1_1:1;
		/*Program Scaling List, 0: Read, 1: Write;*/
		uint32_t reg_prg_scl_list_rw:1;
		uint32_t rsv_3_15:13;
		/*Program Scaling List Address;*/
		uint32_t reg_prg_scl_list_addr:8;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H148_C {
	struct {
		/*Program Scaling List Write Data;*/
		uint32_t reg_prg_scl_list_wd:32;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H14C_C {
	struct {
		/*Program Scaling List Read Data;*/
		uint32_t reg_prg_scl_list_rd:32;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H150_C {
	struct {
		/*Slice ILF disable;*/
		uint32_t reg_slice_ilf_dis:1;
		/*Slice ILF cross tile/slice disable;*/
		uint32_t reg_slice_ilf_cross_dis:1;
		uint32_t rsv_2_3:2;
		/*Slice Beta offset div 2, -6 ~ 6;*/
		uint32_t reg_slice_beta_ofs_div2:4;
		/*Slice TC offset div 2, -6 ~ 6;*/
		uint32_t reg_slice_tc_ofs_div2:4;
		uint32_t rsv_12_15:4;
		/*SAO Luma flag;*/
		uint32_t reg_sao_luma_flag:1;
		/*SAO Chroma flag;*/
		uint32_t reg_sao_chroma_flag:1;
	};
	uint32_t val;
};
union VC_HDR_SLICE_REG_H160_C {
	struct {
		/*Slice CTU start X;*/
		uint32_t reg_ctu_st_x:8;
		uint32_t rsv_8_11:4;
		uint32_t reg_cu_st_x16:2;
		uint32_t rsv_14_15:2;
		/*Slice CTU start Y;*/
		uint32_t reg_ctu_st_y:8;
		uint32_t rsv_24_27:4;
		uint32_t reg_cu_st_y16:2;
		uint32_t rsv_30_31:2;
	};
	uint32_t val;
};

union VC_HDR_SLICE_REG_H164_C {
	struct {
		/*Slice CTU end X;*/
		uint32_t reg_ctu_end_x:8;
		uint32_t rsv_8_11:4;
		uint32_t reg_cu_end_x16:2;
		uint32_t rsv_14_15:2;
		/*Slice CTU end Y;*/
		uint32_t reg_ctu_end_y:8;
		uint32_t rsv_24_27:4;
		uint32_t reg_cu_end_y16:2;
		uint32_t rsv_30_31:2;
	};
	uint32_t val;
};
struct VC_HDR_C {
	union VC_HDR_SPS_REG_H00_C sps_reg_h00;
	union VC_HDR_SPS_REG_H04_C sps_reg_h04;
	union VC_HDR_SPS_REG_H08_C sps_reg_h08;
	uint32_t             h0c;
	union VC_HDR_SPS_REG_H10_C sps_reg_h10;
	union VC_HDR_SPS_REG_H14_C sps_reg_h14;
	union VC_HDR_SPS_REG_H18_C sps_reg_h18;
	uint32_t             h1c_h7c[25];
	union VC_HDR_PPS_REG_H80_C pps_reg_h80;
	union VC_HDR_PPS_REG_H84_C pps_reg_h84;
	union VC_HDR_PPS_REG_H88_C pps_reg_h88;
	union VC_HDR_PPS_REG_H8C_C pps_reg_h8c;
	union VC_HDR_PPS_REG_H90_C pps_reg_h90;
	union VC_HDR_PPS_REG_H94_C pps_reg_h94;
	uint32_t             h98_hfc[26];
	union VC_HDR_SLICE_REG_H100_C slice_reg_h100;
	union VC_HDR_SLICE_REG_H104_C slice_reg_h104;
	union VC_HDR_SLICE_REG_H108_C slice_reg_h108;
	union VC_HDR_SLICE_REG_H10C_C slice_reg_h10c;
	union VC_HDR_SLICE_REG_H110_C slice_reg_h110;
	union VC_HDR_SLICE_REG_H114_C slice_reg_h114;
	uint32_t                h118_h13c[10];
	union VC_HDR_SLICE_REG_H140_C slice_reg_h140;
	union VC_HDR_SLICE_REG_H144_C slice_reg_h144;
	union VC_HDR_SLICE_REG_H148_C slice_reg_h148;
	union VC_HDR_SLICE_REG_H14C_C slice_reg_h14c;
	union VC_HDR_SLICE_REG_H150_C slice_reg_h150;
	uint32_t                h154_h15c[3];
	union VC_HDR_SLICE_REG_H160_C slice_reg_h160;
	union VC_HDR_SLICE_REG_H164_C slice_reg_h164;
};
#endif //__REG_VC_HDR_H__

