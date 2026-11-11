/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2021. All rights reserved.
 *
 * File Name:vi_reg_fields.h
 * Description:HW register description
 */

#ifndef _VI_REG_FIELDS_H_
#define _VI_REG_FIELDS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "osal_types.h"

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_ae_hist_sts_ae0_hist_enable {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_hist_enable             : 1;
		uint32_t ae_algo_enable                  : 1;
	} bits;
};

union reg_isp_ae_hist_ae_enable_le {
	uint32_t raw;
	struct {
		uint32_t ae_enable_le                    : 1;
		uint32_t force_bayer_type_en             : 1;
		uint32_t force_bayer_type                : 2;
	} bits;
};

union reg_isp_ae_hist_sts_ae_offsetx {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_offsetx                 : 13;
	} bits;
};

union reg_isp_ae_hist_sts_ae_offsety {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_offsety                 : 13;
	} bits;
};

union reg_isp_ae_hist_sts_ae_numxm1 {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_numxm1                  : 6;
	} bits;
};

union reg_isp_ae_hist_sts_ae_numym1 {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_numym1                  : 5;
	} bits;
};

union reg_isp_ae_hist_sts_ae_width {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_width                   : 8;
	} bits;
};

union reg_isp_ae_hist_sts_ae_height {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_height                  : 8;
	} bits;
};

union reg_isp_ae_hist_ae_overexp_thr {
	uint32_t raw;
	struct {
		uint32_t ae_overexp_thr                  : 10;
	} bits;
};

union reg_isp_ae_hist_ae_num_gapline {
	uint32_t raw;
	struct {
		uint32_t ae_num_gapline                  : 1;
	} bits;
};

union reg_isp_ae_hist_ae_choose_gr_en {
	uint32_t raw;
	struct {
		uint32_t ae_choose_gr_en                 : 1;
	} bits;
};

union reg_isp_ae_hist_sts_ae_sts_div {
	uint32_t raw;
	struct {
		uint32_t sts_ae0_sts_div                 : 13;
	} bits;
};

union reg_isp_ae_hist_shdw_read_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_isp_ae_hist_hw_auto_cg_en {
	uint32_t raw;
	struct {
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

union reg_isp_ae_hist_blc_offset_r {
	uint32_t raw;
	struct {
		uint32_t blc_offset_r                    : 12;
	} bits;
};

union reg_isp_ae_hist_blc_offset_gr {
	uint32_t raw;
	struct {
		uint32_t blc_offset_gr                   : 12;
	} bits;
};

union reg_isp_ae_hist_blc_offset_gb {
	uint32_t raw;
	struct {
		uint32_t blc_offset_gb                   : 12;
	} bits;
};

union reg_isp_ae_hist_blc_offset_b {
	uint32_t raw;
	struct {
		uint32_t blc_offset_b                    : 12;
	} bits;
};

union reg_isp_ae_hist_blc_offset_ir {
	uint32_t raw;
	struct {
		uint32_t blc_offset_ir                   : 12;
	} bits;
};

union reg_isp_ae_hist_blc_gain_r {
	uint32_t raw;
	struct {
		uint32_t blc_gain_r                      : 16;
	} bits;
};

union reg_isp_ae_hist_blc_gain_gr {
	uint32_t raw;
	struct {
		uint32_t blc_gain_gr                     : 16;
	} bits;
};

union reg_isp_ae_hist_blc_gain_gb {
	uint32_t raw;
	struct {
		uint32_t blc_gain_gb                     : 16;
	} bits;
};

union reg_isp_ae_hist_blc_gain_b {
	uint32_t raw;
	struct {
		uint32_t blc_gain_b                      : 16;
	} bits;
};

union reg_isp_ae_hist_blc_gain_ir {
	uint32_t raw;
	struct {
		uint32_t blc_gain_ir                     : 16;
	} bits;
};

union reg_isp_ae_hist_blc_enable {
	uint32_t raw;
	struct {
		uint32_t blc_enable                      : 1;
	} bits;
};

union reg_isp_ae_hist_pipe_ctrl {
	uint32_t raw;
	struct {
		uint32_t pipe_ctrl_en                    : 1;
		uint32_t pipe_dst_rdy                    : 1;
		uint32_t dma_slice_bypass                : 2;
		uint32_t input_slice_bypass              : 1;
	} bits;
};

union reg_isp_ae_hist_tile_mode {
	uint32_t raw;
	struct {
		uint32_t tile_mode                       : 4;
	} bits;
};

union reg_isp_ae_hist_fcnt_clean_1p {
	uint32_t raw;
	struct {
		uint32_t fcnt_clean_1p                   : 1;
	} bits;
};

union reg_isp_ae_hist_blk_dma_base_addr_h {
	uint32_t raw;
	struct {
		uint32_t blk_dma_base_addr_h             : 32;
	} bits;
};

union reg_isp_ae_hist_blk_dma_base_addr_l {
	uint32_t raw;
	struct {
		uint32_t blk_dma_base_addr_l             : 32;
	} bits;
};

union reg_isp_ae_hist_wgt_dma_base_addr_h {
	uint32_t raw;
	struct {
		uint32_t wgt_dma_base_addr_h             : 32;
	} bits;
};

union reg_isp_ae_hist_wgt_dma_base_addr_l {
	uint32_t raw;
	struct {
		uint32_t wgt_dma_base_addr_l             : 32;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_af_af_status {
	uint32_t raw;
	struct {
		uint32_t af_status                       : 32;
	} bits;
};

union reg_isp_af_af_grace_reset {
	uint32_t raw;
	struct {
		uint32_t af_grace_reset                  : 1;
	} bits;
};

union reg_isp_af_af_monitor {
	uint32_t raw;
	struct {
		uint32_t af_monitor                      : 32;
	} bits;
};

union reg_isp_af_af_bypass {
	uint32_t raw;
	struct {
		uint32_t af_bypass                       : 1;
	} bits;
};

union reg_isp_af_af_kickoff {
	uint32_t raw;
	struct {
		uint32_t af_enable                       : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t af_wbgain_apply                 : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t af_revert_exposure              : 1;
		uint32_t _rsv_9                          : 7;
		uint32_t af_gain_enable                  : 1;
	} bits;
};

union reg_isp_af_enables {
	uint32_t raw;
	struct {
		uint32_t af_horizon_0_enable             : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t af_horizon_1_enable             : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t af_vertical_0_enable            : 1;
		uint32_t _rsv_9                          : 3;
		uint32_t af_gamma_enable                 : 1;
		uint32_t _rsv_13                         : 3;
		uint32_t af_dpc_enable                   : 1;
		uint32_t _rsv_17                         : 3;
		uint32_t af_hlc_enable                   : 1;
		uint32_t _rsv_21                         : 3;
		uint32_t af_shadow_select                : 1;
		uint32_t _rsv_25                         : 3;
		uint32_t force_clk_enable                : 1;
	} bits;
};

union reg_isp_af_af_offset_x {
	uint32_t raw;
	struct {
		uint32_t af_offset_x                     : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t af_offset_y                     : 13;
	} bits;
};

union reg_isp_af_af_mxn_image_width_m1 {
	uint32_t raw;
	struct {
		uint32_t af_mxn_image_width              : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t af_mxn_image_height             : 13;
	} bits;
};

union reg_isp_af_af_block_width {
	uint32_t raw;
	struct {
		uint32_t af_block_width                  : 9;
	} bits;
};

union reg_isp_af_af_block_height {
	uint32_t raw;
	struct {
		uint32_t af_block_height                 : 9;
	} bits;
};

union reg_isp_af_af_block_num_x {
	uint32_t raw;
	struct {
		uint32_t af_block_num_x                  : 5;
	} bits;
};

union reg_isp_af_af_block_num_y {
	uint32_t raw;
	struct {
		uint32_t af_block_num_y                  : 5;
	} bits;
};

union reg_isp_af_af_hor_low_pass_value_shift {
	uint32_t raw;
	struct {
		uint32_t af_hor_low_pass_value_shift     : 4;
	} bits;
};

union reg_isp_af_af_corning_offset_horizontal_0 {
	uint32_t raw;
	struct {
		uint32_t af_corning_offset_horizontal_0  : 8;
	} bits;
};

union reg_isp_af_af_corning_offset_horizontal_1 {
	uint32_t raw;
	struct {
		uint32_t af_corning_offset_horizontal_1  : 8;
	} bits;
};

union reg_isp_af_af_corning_offset_vertical {
	uint32_t raw;
	struct {
		uint32_t af_corning_offset_vertical      : 8;
	} bits;
};

union reg_isp_af_af_high_y_thre {
	uint32_t raw;
	struct {
		uint32_t af_high_y_thre                  : 8;
	} bits;
};

union reg_isp_af_af_low_pass_horizon {
	uint32_t raw;
	struct {
		uint32_t af_low_pass_horizon_0           : 6;
		uint32_t af_low_pass_horizon_1           : 6;
		uint32_t af_low_pass_horizon_2           : 6;
		uint32_t af_low_pass_horizon_3           : 6;
		uint32_t af_low_pass_horizon_4           : 6;
	} bits;
};

union reg_isp_af_af_location {
	uint32_t raw;
	struct {
		uint32_t af_location                     : 32;
	} bits;
};

union reg_isp_af_af_high_pass_horizon_0 {
	uint32_t raw;
	struct {
		uint32_t af_high_pass_horizon_0_0        : 6;
		uint32_t af_high_pass_horizon_0_1        : 6;
		uint32_t af_high_pass_horizon_0_2        : 6;
		uint32_t af_high_pass_horizon_0_3        : 6;
		uint32_t af_high_pass_horizon_0_4        : 6;
	} bits;
};

union reg_isp_af_af_high_pass_horizon_1 {
	uint32_t raw;
	struct {
		uint32_t af_high_pass_horizon_1_0        : 6;
		uint32_t af_high_pass_horizon_1_1        : 6;
		uint32_t af_high_pass_horizon_1_2        : 6;
		uint32_t af_high_pass_horizon_1_3        : 6;
		uint32_t af_high_pass_horizon_1_4        : 6;
	} bits;
};

union reg_isp_af_af_high_pass_vertical_0 {
	uint32_t raw;
	struct {
		uint32_t af_high_pass_vertical_0_0       : 6;
		uint32_t af_high_pass_vertical_0_1       : 6;
		uint32_t af_high_pass_vertical_0_2       : 6;
	} bits;
};

union reg_isp_af_af_mem_sw_mode {
	uint32_t raw;
	struct {
		uint32_t af_mem_sw_mode                  : 1;
		uint32_t af_r_mem_sel                    : 1;
		uint32_t af_g_mem_sel                    : 1;
		uint32_t af_b_mem_sel                    : 1;
		uint32_t af_blk_div_mem_sel              : 1;
		uint32_t af_gamma_g_mem_sel              : 1;
		uint32_t af_magfactor_mem_sel            : 1;
		uint32_t af_blk_div_dff_sel              : 1;
		uint32_t af_gamma_g_dff_sel              : 1;
		uint32_t af_magfactor_dff_sel            : 1;
	} bits;
};

union reg_isp_af_af_monitor_select {
	uint32_t raw;
	struct {
		uint32_t af_monitor_select               : 32;
	} bits;
};

union reg_isp_af_af_bayer_starting {
	uint32_t raw;
	struct {
		uint32_t af_bayer_starting               : 4;
		uint32_t _rsv_4                          : 12;
		uint32_t force_bayer_enable              : 1;
	} bits;
};

union reg_isp_af_af_image_width {
	uint32_t raw;
	struct {
		uint32_t af_image_width                  : 16;
	} bits;
};

union reg_isp_af_af_dummy {
	uint32_t raw;
	struct {
		uint32_t af_dummy                        : 16;
	} bits;
};

union reg_isp_af_af_mem_sw_raddr {
	uint32_t raw;
	struct {
		uint32_t af_sw_raddr                     : 7;
	} bits;
};

union reg_isp_af_af_mem_sw_rdata {
	uint32_t raw;
	struct {
		uint32_t af_rdata                        : 31;
		uint32_t af_sw_read                      : 1;
	} bits;
};

union reg_isp_af_af_mxn_border {
	uint32_t raw;
	struct {
		uint32_t af_mxn_border                   : 2;
	} bits;
};

union reg_isp_af_af_th_low    {
	uint32_t raw;
	struct {
		uint32_t af_th_low                       : 8;
		uint32_t _rsv_8                          : 8;
		uint32_t af_th_high                      : 8;
	} bits;
};

union reg_isp_af_af_gain_low  {
	uint32_t raw;
	struct {
		uint32_t af_gain_low                     : 8;
		uint32_t _rsv_8                          : 8;
		uint32_t af_gain_high                    : 8;
	} bits;
};

union reg_isp_af_af_slop_low {
	uint32_t raw;
	struct {
		uint32_t af_slop_low                     : 4;
		uint32_t af_slop_high                    : 4;
	} bits;
};

union reg_isp_af_dmi_enable {
	uint32_t raw;
	struct {
		uint32_t dmi_enable                      : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t dmi_qos                         : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t force_dma_disable               : 1;
	} bits;
};

union reg_isp_af_af_square_enable {
	uint32_t raw;
	struct {
		uint32_t af_square_enable                : 1;
	} bits;
};

union reg_isp_af_af_outshift {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 4;
		uint32_t af_outshift                     : 3;
	} bits;
};

union reg_isp_af_af_num_gapline {
	uint32_t raw;
	struct {
		uint32_t af_num_gapline                  : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_blc_dg_wb_base_config {
	uint32_t raw;
	struct {
		uint32_t shift_mode                      : 1;
		uint32_t blc_le_enable                   : 1;
		uint32_t _rsv_2                          : 1;
		uint32_t wbg_le_enable                   : 1;
		uint32_t _rsv_4                          : 1;
		uint32_t cg_enable                       : 1;
	} bits;
};

union reg_blc_dg_wb_wbg_le_gain0 {
	uint32_t raw;
	struct {
		uint32_t wbg_le_rgain                    : 14;
		uint32_t wbg_le_ggain                    : 14;
	} bits;
};

union reg_blc_dg_wb_wbg_le_gain1 {
	uint32_t raw;
	struct {
		uint32_t wbg_le_bgain                    : 14;
	} bits;
};

union reg_blc_dg_wb_blc_le_offset0 {
	uint32_t raw;
	struct {
		uint32_t blc_le_offset_r                 : 12;
		uint32_t blc_le_offset_gr                : 12;
	} bits;
};

union reg_blc_dg_wb_blc_le_offset1 {
	uint32_t raw;
	struct {
		uint32_t blc_le_offset_gb                : 12;
		uint32_t blc_le_offset_b                 : 12;
	} bits;
};

union reg_blc_dg_wb_blc_le_offset_2nd0 {
	uint32_t raw;
	struct {
		uint32_t blc_le_2ndoffset_r              : 12;
		uint32_t blc_le_2ndoffset_gr             : 12;
	} bits;
};

union reg_blc_dg_wb_blc_le_offset_2nd1 {
	uint32_t raw;
	struct {
		uint32_t blc_le_2ndoffset_gb             : 12;
		uint32_t blc_le_2ndoffset_b              : 12;
	} bits;
};

union reg_blc_dg_wb_blc_le_gain0 {
	uint32_t raw;
	struct {
		uint32_t blc_le_gain_r                   : 16;
		uint32_t blc_le_gain_gr                  : 16;
	} bits;
};

union reg_blc_dg_wb_blc_le_gain1 {
	uint32_t raw;
	struct {
		uint32_t blc_le_gain_gb                  : 16;
		uint32_t blc_le_gain_b                   : 16;
	} bits;
};

union reg_blc_dg_wb_blc_le_normgain0 {
	uint32_t raw;
	struct {
		uint32_t blc_le_normgain_r               : 16;
		uint32_t blc_le_normgain_gr              : 16;
	} bits;
};

union reg_blc_dg_wb_blc_le_normgain1 {
	uint32_t raw;
	struct {
		uint32_t blc_le_normgain_gb              : 16;
		uint32_t blc_le_normgain_b               : 16;
	} bits;
};

union reg_blc_dg_wb_shdw_read_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_blc_dg_wb_auto_cg_en {
	uint32_t raw;
	struct {
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_bnr_bnr_00 {
	uint32_t raw;
	struct {
		uint32_t u1_bnr_enable                   : 1;
		uint32_t shd_rd                          : 1;
		uint32_t bypass                          : 1;
		uint32_t soft_clr                        : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t u2_bnr_debugmode                : 2;
		uint32_t _rsv_10                         : 14;
		uint32_t dummy                           : 8;
	} bits;
};

union reg_bnr_bnr_04 {
	uint32_t raw;
	struct {
		uint32_t out_enable                      : 2;
	} bits;
};

union reg_bnr_bnr_10 {
	uint32_t raw;
	struct {
		uint32_t u1_bnr_filtmode                 : 1;
		uint32_t u1_bnr_bilat_th_en              : 1;
		uint32_t u1_bnr_bilat_center_sel         : 1;
		uint32_t _rsv_3                          : 5;
		uint32_t u5_bnr_bilat_blend_w            : 5;
	} bits;
};

union reg_bnr_bnr_14 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_bilat_th1               : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_bilat_th2               : 10;
	} bits;
};

union reg_bnr_bnr_18 {
	uint32_t raw;
	struct {
		uint32_t u5_bnr_sweight_0                : 5;
		uint32_t _rsv_5                          : 1;
		uint32_t u5_bnr_sweight_1                : 5;
		uint32_t _rsv_11                         : 1;
		uint32_t u5_bnr_sweight_2                : 5;
		uint32_t _rsv_17                         : 1;
		uint32_t u5_bnr_sweight_3                : 5;
		uint32_t _rsv_23                         : 1;
		uint32_t u5_bnr_sweight_4                : 5;
	} bits;
};

union reg_bnr_bnr_1c {
	uint32_t raw;
	struct {
		uint32_t u5_bnr_sweight_5                : 5;
		uint32_t _rsv_5                          : 1;
		uint32_t u5_bnr_sweight_6                : 5;
		uint32_t _rsv_11                         : 1;
		uint32_t u5_bnr_sweight_7                : 5;
		uint32_t _rsv_17                         : 1;
		uint32_t u5_bnr_sweight_8                : 5;
		uint32_t _rsv_23                         : 1;
		uint32_t u5_bnr_sweight_9                : 5;
	} bits;
};

union reg_bnr_bnr_20 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_base_0     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_base_1     : 10;
	} bits;
};

union reg_bnr_bnr_24 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_base_2     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_base_3     : 10;
	} bits;
};

union reg_bnr_bnr_28 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_base_4     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_base_5     : 10;
	} bits;
};

union reg_bnr_bnr_50 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_0     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_1     : 10;
	} bits;
};

union reg_bnr_bnr_54 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_2     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_3     : 10;
	} bits;
};

union reg_bnr_bnr_58 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_4     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_5     : 10;
	} bits;
};

union reg_bnr_bnr_5c {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_6     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_7     : 10;
	} bits;
};

union reg_bnr_bnr_60 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_8     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_9     : 10;
	} bits;
};

union reg_bnr_bnr_64 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_10    : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_11    : 10;
	} bits;
};

union reg_bnr_bnr_68 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_12    : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_13    : 10;
	} bits;
};

union reg_bnr_bnr_6c {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_14    : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthnlm_r_lut_luma_15    : 10;
	} bits;
};

union reg_bnr_bnr_70 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthnlm_r_lut_luma_16    : 10;
	} bits;
};

union reg_bnr_bnr_e0 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_base_0      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_base_1      : 10;
	} bits;
};

union reg_bnr_bnr_e4 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_base_2      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_base_3      : 10;
	} bits;
};

union reg_bnr_bnr_e8 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_base_4      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_base_5      : 10;
	} bits;
};

union reg_bnr_bnr_110 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_0      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_1      : 10;
	} bits;
};

union reg_bnr_bnr_114 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_2      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_3      : 10;
	} bits;
};

union reg_bnr_bnr_118 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_4      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_5      : 10;
	} bits;
};

union reg_bnr_bnr_11c {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_6      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_7      : 10;
	} bits;
};

union reg_bnr_bnr_120 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_8      : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_9      : 10;
	} bits;
};

union reg_bnr_bnr_124 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_10     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_11     : 10;
	} bits;
};

union reg_bnr_bnr_128 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_12     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_13     : 10;
	} bits;
};

union reg_bnr_bnr_12c {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_14     : 10;
		uint32_t _rsv_10                         : 6;
		uint32_t u10_bnr_rthbf_r_lut_luma_15     : 10;
	} bits;
};

union reg_bnr_bnr_130 {
	uint32_t raw;
	struct {
		uint32_t u10_bnr_rthbf_r_lut_luma_16     : 10;
	} bits;
};

union reg_bnr_bnr_1a0 {
	uint32_t raw;
	struct {
		uint32_t dummy_shd                       : 32;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ca_00 {
	uint32_t raw;
	struct {
		uint32_t cacp_enable                     : 1;
		uint32_t cacp_mode                       : 1;
		uint32_t cacp_dbg_mode                   : 1;
		uint32_t cacp_mem_sw_mode                : 1;
		uint32_t cacp_shdw_read_sel              : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t prog_hdk_dis                    : 1;
		uint32_t _rsv_9                          : 7;
		uint32_t cacp_iso_ratio                  : 11;
	} bits;
};

union reg_ca_04 {
	uint32_t raw;
	struct {
		uint32_t cacp_mem_d                      : 24;
		uint32_t _rsv_24                         : 7;
		uint32_t cacp_mem_w                      : 1;
	} bits;
};

union reg_ca_08 {
	uint32_t raw;
	struct {
		uint32_t cacp_mem_st_addr                : 8;
		uint32_t _rsv_8                          : 23;
		uint32_t cacp_mem_st_addr_w              : 1;
	} bits;
};

union reg_ca_0c {
	uint32_t raw;
	struct {
		uint32_t cacp_mem_sw_raddr               : 8;
		uint32_t _rsv_8                          : 23;
		uint32_t cacp_mem_sw_r                   : 1;
	} bits;
};

union reg_ca_10 {
	uint32_t raw;
	struct {
		uint32_t cacp_mem_sw_rdata_r             : 24;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ca_lite_00 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_enable                  : 1;
		uint32_t ca_lite_shdw_read_sel           : 1;
	} bits;
};

union reg_ca_lite_04 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_in_0                : 9;
		uint32_t _rsv_9                          : 7;
		uint32_t ca_lite_lut_in_1                : 9;
	} bits;
};

union reg_ca_lite_08 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_in_2                : 9;
		uint32_t _rsv_9                          : 7;
		uint32_t ca_lite_lut_in_3                : 9;
	} bits;
};

union reg_ca_lite_0c {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_in_4                : 9;
		uint32_t _rsv_9                          : 7;
		uint32_t ca_lite_lut_in_5                : 9;
	} bits;
};

union reg_ca_lite_10 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_out_0               : 11;
		uint32_t _rsv_11                         : 5;
		uint32_t ca_lite_lut_out_1               : 11;
	} bits;
};

union reg_ca_lite_14 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_out_2               : 11;
		uint32_t _rsv_11                         : 5;
		uint32_t ca_lite_lut_out_3               : 11;
	} bits;
};

union reg_ca_lite_18 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_out_4               : 11;
		uint32_t _rsv_11                         : 5;
		uint32_t ca_lite_lut_out_5               : 11;
	} bits;
};

union reg_ca_lite_1c {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_slp_0               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t ca_lite_lut_slp_1               : 12;
	} bits;
};

union reg_ca_lite_20 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_slp_2               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t ca_lite_lut_slp_3               : 12;
	} bits;
};

union reg_ca_lite_24 {
	uint32_t raw;
	struct {
		uint32_t ca_lite_lut_slp_4               : 12;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_cadj_0 {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 8;
		uint32_t u1_enable                       : 1;
		uint32_t u1_yee_enable                   : 1;
		uint32_t u10_yee_pos_gain                : 10;
		uint32_t u10_yee_neg_gain                : 10;
		uint32_t u1_yee_pos_invert               : 1;
		uint32_t u1_yee_neg_invert               : 1;
	} bits;
};

union reg_cadj_1 {
	uint32_t raw;
	struct {
		uint32_t u1_ybrt_enable                  : 1;
		uint32_t u8_ybrt_gain                    : 8;
		uint32_t u1_hue_rotate_enable            : 1;
		uint32_t u2_hue_quadrant                 : 2;
		uint32_t u1_sat2sat_enable               : 1;
		uint32_t u8_sat2sat_gain                 : 8;
		uint32_t u1_color_protect_enable         : 1;
		uint32_t u5_color_protect_blend          : 5;
		uint32_t u1_luma2sat_enable              : 1;
	} bits;
};

union reg_cadj_2 {
	uint32_t raw;
	struct {
		uint32_t u8_sat2sat_lut_0                : 8;
		uint32_t u8_sat2sat_lut_1                : 8;
		uint32_t u8_sat2sat_lut_2                : 8;
		uint32_t u8_sat2sat_lut_3                : 8;
	} bits;
};

union reg_cadj_3 {
	uint32_t raw;
	struct {
		uint32_t u8_sat2sat_lut_4                : 8;
		uint32_t u8_sat2sat_lut_5                : 8;
		uint32_t u8_sat2sat_lut_6                : 8;
		uint32_t u8_sat2sat_lut_7                : 8;
	} bits;
};

union reg_cadj_4 {
	uint32_t raw;
	struct {
		uint32_t u8_sat2sat_lut_8                : 8;
		uint32_t u8_sat2sat_lut_9                : 8;
		uint32_t u8_sat2sat_lut_10               : 8;
		uint32_t u8_sat2sat_lut_11               : 8;
	} bits;
};

union reg_cadj_5 {
	uint32_t raw;
	struct {
		uint32_t u8_sat2sat_lut_12               : 8;
		uint32_t u8_sat2sat_lut_13               : 8;
		uint32_t u8_sat2sat_lut_14               : 8;
		uint32_t u8_sat2sat_lut_15               : 8;
	} bits;
};

union reg_cadj_6 {
	uint32_t raw;
	struct {
		uint32_t u8_sat2sat_lut_16               : 8;
		uint32_t u8_luma2sat_lut_0               : 8;
		uint32_t u8_luma2sat_lut_1               : 8;
		uint32_t u8_luma2sat_lut_2               : 8;
	} bits;
};

union reg_cadj_7 {
	uint32_t raw;
	struct {
		uint32_t u8_luma2sat_lut_3               : 8;
		uint32_t u8_luma2sat_lut_4               : 8;
		uint32_t u8_luma2sat_lut_5               : 8;
		uint32_t u8_luma2sat_lut_6               : 8;
	} bits;
};

union reg_cadj_8 {
	uint32_t raw;
	struct {
		uint32_t u8_luma2sat_lut_7               : 8;
		uint32_t u8_luma2sat_lut_8               : 8;
		uint32_t u8_luma2sat_lut_9               : 8;
		uint32_t u8_luma2sat_lut_10              : 8;
	} bits;
};

union reg_cadj_9 {
	uint32_t raw;
	struct {
		uint32_t u8_luma2sat_lut_11              : 8;
		uint32_t u8_luma2sat_lut_12              : 8;
		uint32_t u8_luma2sat_lut_13              : 8;
		uint32_t u8_luma2sat_lut_14              : 8;
	} bits;
};

union reg_cadj_10 {
	uint32_t raw;
	struct {
		uint32_t u8_luma2sat_lut_15              : 8;
		uint32_t u8_luma2sat_lut_16              : 8;
	} bits;
};

union reg_cadj_11 {
	uint32_t raw;
	struct {
		uint32_t bypass                          : 1;
		uint32_t shdw_read_sel                   : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t guard_cnt                       : 8;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_cfa_cfa_reg0 {
	uint32_t raw;
	struct {
		uint32_t cfa_enable                      : 1;
		uint32_t cfa_denoise_enable              : 1;
		uint32_t u1_cfa_drcnr_rawgf_enable       : 1;
		uint32_t u1_cfa_drcnr_enable             : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t u2_cfa_drcnr_luma_mode          : 2;
	} bits;
};

union reg_cfa_cfa_eth_0 {
	uint32_t raw;
	struct {
		uint32_t cfa_edge_dth                    : 12;
		uint32_t cfa_edge_dth2                   : 12;
	} bits;
};

union reg_cfa_cfa_freq_0 {
	uint32_t raw;
	struct {
		uint32_t cfa_freq_th                     : 12;
		uint32_t cfa_freq_blend                  : 8;
	} bits;
};

union reg_cfa_cfa_kf_0 {
	uint32_t raw;
	struct {
		uint32_t cfa_kfmax                       : 8;
		uint32_t cfa_kfmin                       : 8;
	} bits;
};

union reg_cfa_cfa_eth_1 {
	uint32_t raw;
	struct {
		uint32_t cfa_eth0                        : 8;
		uint32_t cfa_eth1                        : 8;
		uint32_t cfa_eth2                        : 8;
		uint32_t cfa_dth                         : 8;
	} bits;
};

union reg_cfa_shadow_rd_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_cnr_cnr_ctrl_hw_only {
	uint32_t raw;
	struct {
		uint32_t cnr_enable                      : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t tile_mode                       : 4;
		uint32_t _rsv_6                          : 2;
		uint32_t first_frame_reset               : 1;
	} bits;
};

union reg_cnr_mmp_scl_in_size {
	uint32_t raw;
	struct {
		uint32_t mmp_scl_in_imgw                 : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t mmp_scl_in_imgh                 : 14;
	} bits;
};

union reg_cnr_scl_down_ctrl {
	uint32_t raw;
	struct {
		uint32_t scl_down_ctrl_en                : 1;
		uint32_t scl_down_mode                   : 2;
	} bits;
};

union reg_cnr_cnr_ctrl_sw_hw {
	uint32_t raw;
	struct {
		uint32_t cnr_cmf_en                      : 1;
		uint32_t cnr_lca_enable                  : 1;
		uint32_t cnr_ife2_filter_en              : 1;
		uint32_t cnr_chra_en                     : 1;
		uint32_t cnr_m_chra_bypass               : 1;
		uint32_t cnr_chra_dbgmode                : 3;
		uint32_t cnr_chra_sat_outbld_en          : 1;
	} bits;
};

union reg_cnr_cnr_subim_outsel {
	uint32_t raw;
	struct {
		uint32_t cnr_subim_outsel                : 1;
	} bits;
};

union reg_cnr_cnr_cmf_ksize {
	uint32_t raw;
	struct {
		uint32_t cnr_cmf_ksize                   : 2;
	} bits;
};

union reg_cnr_cnr_ife2_fsize_sel {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_fsize_sel              : 2;
	} bits;
};

union reg_cnr_cnr_ife2_eksize_sel {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_eksize_sel             : 2;
	} bits;
};

union reg_cnr_cnr_ife2_y_rcth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_rcth_0               : 8;
		uint32_t cnr_ife2_y_rcth_1               : 8;
		uint32_t cnr_ife2_y_rcth_2               : 8;
	} bits;
};

union reg_cnr_cnr_ife2_y_cwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_cwt                  : 5;
	} bits;
};

union reg_cnr_cnr_ife2_y_rcwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_rcwt_0               : 4;
		uint32_t cnr_ife2_y_rcwt_1               : 4;
		uint32_t cnr_ife2_y_rcwt_2               : 4;
		uint32_t cnr_ife2_y_rcwt_3               : 4;
	} bits;
};

union reg_cnr_cnr_ife2_y_outl_th {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_outl_th              : 3;
	} bits;
};

union reg_cnr_cnr_ife2_uv_rcth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_uv_rcth_0              : 8;
		uint32_t cnr_ife2_uv_rcth_1              : 8;
		uint32_t cnr_ife2_uv_rcth_2              : 8;
	} bits;
};

union reg_cnr_cnr_ife2_uv_cwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_uv_cwt                 : 5;
	} bits;
};

union reg_cnr_cnr_ife2_uv_rcwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_uv_rcwt_0              : 4;
		uint32_t cnr_ife2_uv_rcwt_1              : 4;
		uint32_t cnr_ife2_uv_rcwt_2              : 4;
		uint32_t cnr_ife2_uv_rcwt_3              : 4;
	} bits;
};

union reg_cnr_cnr_ife2_uv_outl_th {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_uv_outl_th             : 3;
	} bits;
};

union reg_cnr_cnr_ife2_y_outl_dth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_outl_dth             : 8;
	} bits;
};

union reg_cnr_cnr_ife2_u_outl_dth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_u_outl_dth             : 8;
	} bits;
};

union reg_cnr_cnr_ife2_v_outl_dth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_v_outl_dth             : 8;
	} bits;
};

union reg_cnr_cnr_ife2_ed_pn_th {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_ed_pn_th               : 8;
	} bits;
};

union reg_cnr_cnr_ife2_ed_hv_th {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_ed_hv_th               : 8;
	} bits;
};

union reg_cnr_cnr_ife2_y_fth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_fth_0                : 8;
		uint32_t cnr_ife2_y_fth_1                : 8;
		uint32_t cnr_ife2_y_fth_2                : 8;
		uint32_t cnr_ife2_y_fth_3                : 8;
	} bits;
};

union reg_cnr_cnr_ife2_y_fth_4 {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_fth_4                : 8;
	} bits;
};

union reg_cnr_cnr_ife2_y_fwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_y_fwt_0                : 5;
		uint32_t cnr_ife2_y_fwt_1                : 5;
		uint32_t cnr_ife2_y_fwt_2                : 5;
		uint32_t cnr_ife2_y_fwt_3                : 5;
		uint32_t cnr_ife2_y_fwt_4                : 5;
		uint32_t cnr_ife2_y_fwt_5                : 5;
	} bits;
};

union reg_cnr_cnr_ife2_u_fth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_u_fth_0                : 8;
		uint32_t cnr_ife2_u_fth_1                : 8;
		uint32_t cnr_ife2_u_fth_2                : 8;
		uint32_t cnr_ife2_u_fth_3                : 8;
	} bits;
};

union reg_cnr_cnr_ife2_u_fth_4 {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_u_fth_4                : 8;
	} bits;
};

union reg_cnr_cnr_ife2_u_fwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_u_fwt_0                : 5;
		uint32_t cnr_ife2_u_fwt_1                : 5;
		uint32_t cnr_ife2_u_fwt_2                : 5;
		uint32_t cnr_ife2_u_fwt_3                : 5;
		uint32_t cnr_ife2_u_fwt_4                : 5;
		uint32_t cnr_ife2_u_fwt_5                : 5;
	} bits;
};

union reg_cnr_cnr_ife2_v_fth {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_v_fth_0                : 8;
		uint32_t cnr_ife2_v_fth_1                : 8;
		uint32_t cnr_ife2_v_fth_2                : 8;
		uint32_t cnr_ife2_v_fth_3                : 8;
	} bits;
};

union reg_cnr_cnr_ife2_v_fth_4 {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_v_fth_4                : 8;
	} bits;
};

union reg_cnr_cnr_ife2_v_fwt {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_v_fwt_0                : 5;
		uint32_t cnr_ife2_v_fwt_1                : 5;
		uint32_t cnr_ife2_v_fwt_2                : 5;
		uint32_t cnr_ife2_v_fwt_3                : 5;
		uint32_t cnr_ife2_v_fwt_4                : 5;
		uint32_t cnr_ife2_v_fwt_5                : 5;
	} bits;
};

union reg_cnr_cnr_ife2_yftr_en {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_yftr_en                : 1;
	} bits;
};

union reg_cnr_cnr_ife2_egd_en {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_egd_en                 : 1;
	} bits;
};

union reg_cnr_cnr_ife2_rc_en {
	uint32_t raw;
	struct {
		uint32_t cnr_ife2_rc_en                  : 1;
	} bits;
};

union reg_cnr_cnr_chra_refy_wt {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_refy_wt                : 5;
	} bits;
};

union reg_cnr_cnr_chra_refc_wt {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_refc_wt                : 5;
	} bits;
};

union reg_cnr_cnr_chra_out_wt_lut {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_out_wt_lut_0           : 5;
		uint32_t _rsv_5                          : 3;
		uint32_t cnr_chra_out_wt_lut_1           : 5;
		uint32_t _rsv_13                         : 3;
		uint32_t cnr_chra_out_wt_lut_2           : 5;
	} bits;
};

union reg_cnr_cnr_chra_y_rng {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_y_rng                  : 2;
	} bits;
};

union reg_cnr_cnr_chra_y_wtprc {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_y_wtprc                : 2;
	} bits;
};

union reg_cnr_cnr_chra_y_th {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_y_th                   : 5;
	} bits;
};

union reg_cnr_cnr_chra_y_wts {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_y_wts                  : 6;
	} bits;
};

union reg_cnr_cnr_chra_y_wte {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_y_wte                  : 6;
	} bits;
};

union reg_cnr_cnr_chra_uv_rng {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_uv_rng                 : 3;
	} bits;
};

union reg_cnr_cnr_chra_uv_wtprc {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_uv_wtprc               : 2;
	} bits;
};

union reg_cnr_cnr_chra_uv_th {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_uv_th                  : 6;
	} bits;
};

union reg_cnr_cnr_chra_uv_wts {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_uv_wts                 : 7;
	} bits;
};

union reg_cnr_cnr_chra_uv_wte {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_uv_wte                 : 7;
	} bits;
};

union reg_cnr_cnr_chra_sat_rng {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_sat_rng                : 3;
	} bits;
};

union reg_cnr_cnr_chra_sat_wtprc {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_sat_wtprc              : 2;
	} bits;
};

union reg_cnr_cnr_chra_sat_th {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_sat_th                 : 5;
	} bits;
};

union reg_cnr_cnr_chra_sat_wts {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_sat_wts                : 6;
	} bits;
};

union reg_cnr_cnr_chra_sat_wte {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_sat_wte                : 6;
	} bits;
};

union reg_cnr_cnr_chra_sat_outbld_coring {
	uint32_t raw;
	struct {
		uint32_t cnr_chra_sat_outbld_coring      : 6;
	} bits;
};

union reg_cnr_cnr_lca_h_sfact {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_h_sfact                 : 16;
	} bits;
};

union reg_cnr_cnr_lca_v_sfact {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_v_sfact                 : 16;
	} bits;
};

union reg_cnr_cnr_lca_h_sfact_init_ofs {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_h_sfact_init_ofs        : 17;
	} bits;
};

union reg_cnr_cnr_lca_v_sfact_init_ofs {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_v_sfact_init_ofs        : 17;
	} bits;
};

union reg_cnr_cnr_lca_src_img_size_h {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_src_img_size_h          : 14;
	} bits;
};

union reg_cnr_cnr_lca_src_img_size_v {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_src_img_size_v          : 14;
	} bits;
};

union reg_cnr_cnr_lca_sub_img_size_h {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_sub_img_size_h          : 14;
	} bits;
};

union reg_cnr_cnr_lca_sub_img_size_v {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_sub_img_size_v          : 14;
	} bits;
};

union reg_cnr_cnr_lca_hv_filtmode {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_hv_filtmode             : 1;
	} bits;
};

union reg_cnr_cnr_lca_hv_coef {
	uint32_t raw;
	struct {
		uint32_t cnr_lca_hv_coef                 : 6;
	} bits;
};

union reg_cnr_upscl_h_sfact {
	uint32_t raw;
	struct {
		uint32_t upscl_h_sfact                   : 16;
	} bits;
};

union reg_cnr_upscl_v_sfact {
	uint32_t raw;
	struct {
		uint32_t upscl_v_sfact                   : 16;
	} bits;
};

union reg_cnr_upscl_h_sfact_init_ofs {
	uint32_t raw;
	struct {
		uint32_t upscl_h_sfact_init_ofs          : 17;
	} bits;
};

union reg_cnr_upscl_v_sfact_init_ofs {
	uint32_t raw;
	struct {
		uint32_t upscl_v_sfact_init_ofs          : 17;
	} bits;
};

union reg_cnr_upscl_hv_filtmode {
	uint32_t raw;
	struct {
		uint32_t upscl_hv_filtmode               : 1;
	} bits;
};

union reg_cnr_upscl_hv_coef {
	uint32_t raw;
	struct {
		uint32_t upscl_hv_coef                   : 6;
	} bits;
};

union reg_cnr_shdw_read_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_cnr_mmap_scl_down_in_crop_en {
	uint32_t raw;
	struct {
		uint32_t mmap_scl_down_in_crop_en        : 1;
	} bits;
};

union reg_cnr_mmap_scl_down_in_crop_start_x {
	uint32_t raw;
	struct {
		uint32_t mmap_scl_down_in_crop_start_x   : 14;
	} bits;
};

union reg_cnr_mmap_scl_down_in_crop_end_x {
	uint32_t raw;
	struct {
		uint32_t mmap_scl_down_in_crop_end_x     : 14;
	} bits;
};

union reg_cnr_subimg2dma_crop_en {
	uint32_t raw;
	struct {
		uint32_t subimg2dma_crop_en              : 1;
	} bits;
};

union reg_cnr_subimg2dma_crop_start_x {
	uint32_t raw;
	struct {
		uint32_t subimg2dma_crop_start_x         : 14;
	} bits;
};

union reg_cnr_subimg2dma_crop_end_x {
	uint32_t raw;
	struct {
		uint32_t subimg2dma_crop_end_x           : 14;
	} bits;
};

union reg_cnr_subimg_w_under_notile_mode {
	uint32_t raw;
	struct {
		uint32_t subimg_w_under_notile_mode      : 14;
	} bits;
};

union reg_cnr_cnr_scl_down_in_crop_en {
	uint32_t raw;
	struct {
		uint32_t cnr_scl_down_in_crop_en         : 1;
	} bits;
};

union reg_cnr_cnr_scl_down_in_crop_start_x {
	uint32_t raw;
	struct {
		uint32_t cnr_scl_down_in_crop_start_x    : 14;
	} bits;
};

union reg_cnr_cnr_scl_down_in_crop_end_x {
	uint32_t raw;
	struct {
		uint32_t cnr_scl_down_in_crop_end_x      : 14;
	} bits;
};

union reg_cnr_cnr_scl_down_in_crop_start_y {
	uint32_t raw;
	struct {
		uint32_t cnr_scl_down_in_crop_start_y    : 14;
	} bits;
};

union reg_cnr_cnr_scl_down_in_crop_end_y {
	uint32_t raw;
	struct {
		uint32_t cnr_scl_down_in_crop_end_y      : 14;
	} bits;
};

union reg_cnr_tile_mode_rdma_img_width {
	uint32_t raw;
	struct {
		uint32_t tile_mode_rdma_img_width        : 14;
	} bits;
};

union reg_cnr_tile_mode_ife2_out_crop_en  {
	uint32_t raw;
	struct {
		uint32_t tile_mode_ife2_out_crop_en      : 1;
	} bits;
};

union reg_cnr_tile_mode_ife2_out_crop_start_x {
	uint32_t raw;
	struct {
		uint32_t tile_mode_ife2_out_crop_start_x : 14;
	} bits;
};

union reg_cnr_tile_mode_ife2_out_crop_end_x {
	uint32_t raw;
	struct {
		uint32_t tile_mode_ife2_out_crop_end_x   : 14;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_crop_crop_0 {
	uint32_t raw;
	struct {
		uint32_t crop_enable                     : 1;
		uint32_t dma_enable                      : 1;
		uint32_t shaw_read_sel                   : 1;
		uint32_t dmi_qos                         : 1;
		uint32_t _rsv_4                          : 4;
		uint32_t dpcm_mode                       : 3;
		uint32_t _rsv_11                         : 5;
		uint32_t dpcm_xstr                       : 13;
		uint32_t _rsv_29                         : 2;
		uint32_t dmi16b_en                       : 1;
	} bits;
};

union reg_crop_crop_1 {
	uint32_t raw;
	struct {
		uint32_t crop_start_y                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t crop_end_y                      : 14;
	} bits;
};

union reg_crop_crop_2 {
	uint32_t raw;
	struct {
		uint32_t crop_start_x                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t crop_end_x                      : 14;
	} bits;
};

union reg_crop_crop_3 {
	uint32_t raw;
	struct {
		uint32_t in_widthm1                      : 16;
		uint32_t in_heightm1                     : 16;
	} bits;
};

union reg_crop_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy                           : 32;
	} bits;
};

union reg_crop_crop_debug {
	uint32_t raw;
	struct {
		uint32_t force_clk_enable                : 1;
		uint32_t force_dma_disable               : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_csc_0 {
	uint32_t raw;
	struct {
		uint32_t csc_enable                      : 1;
		uint32_t r2y4_shdw_sel                   : 1;
	} bits;
};

union reg_isp_csc_1 {
	uint32_t raw;
	struct {
		uint32_t op_start                        : 1;
		uint32_t cont_en                         : 1;
		uint32_t r2y4_bypass                     : 1;
		uint32_t softrst                         : 1;
		uint32_t auto_update_en                  : 1;
		uint32_t dbg_en                          : 1;
		uint32_t _rsv_6                          : 10;
		uint32_t check_sum                       : 16;
	} bits;
};

union reg_isp_csc_2 {
	uint32_t raw;
	struct {
		uint32_t shdw_update_req                 : 1;
	} bits;
};

union reg_isp_csc_3 {
	uint32_t raw;
	struct {
		uint32_t dmy0                            : 32;
	} bits;
};

union reg_isp_csc_4 {
	uint32_t raw;
	struct {
		uint32_t coeff_00                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t coeff_01                        : 14;
	} bits;
};

union reg_isp_csc_5 {
	uint32_t raw;
	struct {
		uint32_t coeff_02                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t coeff_10                        : 14;
	} bits;
};

union reg_isp_csc_6 {
	uint32_t raw;
	struct {
		uint32_t coeff_11                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t coeff_12                        : 14;
	} bits;
};

union reg_isp_csc_7 {
	uint32_t raw;
	struct {
		uint32_t coeff_20                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t coeff_21                        : 14;
	} bits;
};

union reg_isp_csc_8 {
	uint32_t raw;
	struct {
		uint32_t coeff_22                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t offset_0                        : 11;
	} bits;
};

union reg_isp_csc_9 {
	uint32_t raw;
	struct {
		uint32_t offset_1                        : 11;
		uint32_t _rsv_11                         : 5;
		uint32_t offset_2                        : 11;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_drc_drc_ctrl {
	uint32_t raw;
	struct {
		uint32_t drc_en                          : 1;
		uint32_t crop_en                         : 1;
		uint32_t insert_en                       : 1;
		uint32_t scale_dn_crop_en                : 1;
		uint32_t scale_up_crop_en                : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t bayer_type                      : 2;
		uint32_t simg_lpf                        : 2;
		uint32_t intensity                       : 1;
		uint32_t _rsv_13                         : 3;
		uint32_t tc_en                           : 1;
		uint32_t _rsv_17                         : 7;
		uint32_t strength                        : 8;
	} bits;
};

union reg_drc_fimg_size {
	uint32_t raw;
	struct {
		uint32_t fimg_w_m1                       : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t fimg_h_m1                       : 14;
	} bits;
};

union reg_drc_simg_num {
	uint32_t raw;
	struct {
		uint32_t simg_x_num_m1                   : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t simg_y_num_m1                   : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t tm_simg_x_num_m1                : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t tm_simg_y_num_m1                : 6;
	} bits;
};

union reg_drc_simg_size {
	uint32_t raw;
	struct {
		uint32_t ratio_h                         : 16;
		uint32_t ratio_v                         : 16;
	} bits;
};

union reg_drc_simg_size_rcp {
	uint32_t raw;
	struct {
		uint32_t ratio_h_rcp                     : 16;
		uint32_t ratio_v_rcp                     : 16;
	} bits;
};

union reg_drc_hori_lpf_th12 {
	uint32_t raw;
	struct {
		uint32_t lpf_th1                         : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lpf_th2                         : 12;
	} bits;
};

union reg_drc_hori_lpf_th34 {
	uint32_t raw;
	struct {
		uint32_t lpf_th3                         : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lpf_th4                         : 12;
	} bits;
};

union reg_drc_hori_lpf_th56 {
	uint32_t raw;
	struct {
		uint32_t lpf_th5                         : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lpf_th6                         : 12;
	} bits;
};

union reg_drc_addr_ofst_h_up {
	uint32_t raw;
	struct {
		uint32_t addr_ofst_h_up                  : 32;
	} bits;
};

union reg_drc_addr_ofst_h_down {
	uint32_t raw;
	struct {
		uint32_t addr_ofst_h_down                : 32;
	} bits;
};

union reg_drc_rdma_poly_crop {
	uint32_t raw;
	struct {
		uint32_t rdma_poly_crop_w_start          : 6;
		uint32_t rdma_poly_crop_w_end            : 6;
		uint32_t _rsv_12                         : 4;
		uint32_t rdma_poly_crop_h_start          : 6;
		uint32_t rdma_poly_crop_h_end            : 6;
		uint32_t _rsv_28                         : 3;
		uint32_t rdma_poly_crop_en               : 1;
	} bits;
};

union reg_drc_fbc_mode {
	uint32_t raw;
	struct {
		uint32_t fbc_en                          : 1;
		uint32_t _rsv_1                          : 15;
		uint32_t fbc_raito                       : 8;
	} bits;
};

union reg_drc_anti_halo {
	uint32_t raw;
	struct {
		uint32_t anti_halo                       : 2;
		uint32_t _rsv_2                          : 6;
		uint32_t anti_halo_ratio                 : 8;
		uint32_t anti_halo_slope                 : 8;
	} bits;
};

union reg_drc_ltm_en {
	uint32_t raw;
	struct {
		uint32_t oc_en                           : 1;
		uint32_t _rsv_1                          : 15;
		uint32_t gain_ctrl_en                    : 1;
	} bits;
};

union reg_drc_gain_ctrl {
	uint32_t raw;
	struct {
		uint32_t max_gain                        : 8;
		uint32_t _rsv_8                          : 8;
		uint32_t min_gain                        : 8;
	} bits;
};

union reg_drc_sat_threshold {
	uint32_t raw;
	struct {
		uint32_t sat_th                          : 12;
	} bits;
};

union reg_drc_sat_reduction_delta {
	uint32_t raw;
	struct {
		uint32_t sat_delta                       : 8;
		uint32_t _rsv_8                          : 8;
		uint32_t sat_wt_low                      : 8;
	} bits;
};

union reg_drc_yv_bld_lut_0_4 {
	uint32_t raw;
	struct {
		uint32_t yvbld_lut_0                     : 4;
		uint32_t _rsv_4                          : 2;
		uint32_t yvbld_lut_1                     : 4;
		uint32_t _rsv_10                         : 2;
		uint32_t yvbld_lut_2                     : 4;
		uint32_t _rsv_16                         : 2;
		uint32_t yvbld_lut_3                     : 4;
		uint32_t _rsv_22                         : 2;
		uint32_t yvbld_lut_4                     : 4;
	} bits;
};

union reg_drc_yv_bld_lut_5_8 {
	uint32_t raw;
	struct {
		uint32_t yvbld_lut_5                     : 4;
		uint32_t _rsv_4                          : 2;
		uint32_t yvbld_lut_6                     : 4;
		uint32_t _rsv_10                         : 2;
		uint32_t yvbld_lut_7                     : 4;
		uint32_t _rsv_16                         : 2;
		uint32_t yvbld_lut_8                     : 4;
	} bits;
};

union reg_drc_input_bld_lut_0_3 {
	uint32_t raw;
	struct {
		uint32_t inbld_lut_0                     : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t inbld_lut_1                     : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t inbld_lut_2                     : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t inbld_lut_3                     : 6;
	} bits;
};

union reg_drc_input_bld_lut_4_7 {
	uint32_t raw;
	struct {
		uint32_t inbld_lut_4                     : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t inbld_lut_5                     : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t inbld_lut_6                     : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t inbld_lut_7                     : 6;
	} bits;
};

union reg_drc_input_bld_lut_8 {
	uint32_t raw;
	struct {
		uint32_t inbld_lut_8                     : 6;
	} bits;
};

union reg_drc_tone_curve_l_lut_0_2 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_0                      : 10;
		uint32_t tc_l_lut_1                      : 10;
		uint32_t tc_l_lut_2                      : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_3_5 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_3                      : 10;
		uint32_t tc_l_lut_4                      : 10;
		uint32_t tc_l_lut_5                      : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_6_8 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_6                      : 10;
		uint32_t tc_l_lut_7                      : 10;
		uint32_t tc_l_lut_8                      : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_9_11 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_9                      : 10;
		uint32_t tc_l_lut_10                     : 10;
		uint32_t tc_l_lut_11                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_12_14 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_12                     : 10;
		uint32_t tc_l_lut_13                     : 10;
		uint32_t tc_l_lut_14                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_15_17 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_15                     : 10;
		uint32_t tc_l_lut_16                     : 10;
		uint32_t tc_l_lut_17                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_18_20 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_18                     : 10;
		uint32_t tc_l_lut_19                     : 10;
		uint32_t tc_l_lut_20                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_21_23 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_21                     : 10;
		uint32_t tc_l_lut_22                     : 10;
		uint32_t tc_l_lut_23                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_24_26 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_24                     : 10;
		uint32_t tc_l_lut_25                     : 10;
		uint32_t tc_l_lut_26                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_27_29 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_27                     : 10;
		uint32_t tc_l_lut_28                     : 10;
		uint32_t tc_l_lut_29                     : 10;
	} bits;
};

union reg_drc_tone_curve_l_lut_30_32 {
	uint32_t raw;
	struct {
		uint32_t tc_l_lut_30                     : 10;
		uint32_t tc_l_lut_31                     : 10;
		uint32_t tc_l_lut_32                     : 10;
	} bits;
};

union reg_drc_tone_curve_r_lut_0_2 {
	uint32_t raw;
	struct {
		uint32_t tc_r_lut_0                      : 10;
		uint32_t tc_r_lut_1                      : 10;
		uint32_t tc_r_lut_2                      : 10;
	} bits;
};

union reg_drc_tone_curve_r_lut_3_5 {
	uint32_t raw;
	struct {
		uint32_t tc_r_lut_3                      : 10;
		uint32_t tc_r_lut_4                      : 10;
		uint32_t tc_r_lut_5                      : 10;
	} bits;
};

union reg_drc_tone_curve_r_lut_6_8 {
	uint32_t raw;
	struct {
		uint32_t tc_r_lut_6                      : 10;
		uint32_t tc_r_lut_7                      : 10;
		uint32_t tc_r_lut_8                      : 10;
	} bits;
};

union reg_drc_outbld_curve_l_lut_0_3 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_0                      : 8;
		uint32_t oc_l_lut_1                      : 8;
		uint32_t oc_l_lut_2                      : 8;
		uint32_t oc_l_lut_3                      : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_4_7 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_4                      : 8;
		uint32_t oc_l_lut_5                      : 8;
		uint32_t oc_l_lut_6                      : 8;
		uint32_t oc_l_lut_7                      : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_8_11 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_8                      : 8;
		uint32_t oc_l_lut_9                      : 8;
		uint32_t oc_l_lut_10                     : 8;
		uint32_t oc_l_lut_11                     : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_12_15 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_12                     : 8;
		uint32_t oc_l_lut_13                     : 8;
		uint32_t oc_l_lut_14                     : 8;
		uint32_t oc_l_lut_15                     : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_16_19 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_16                     : 8;
		uint32_t oc_l_lut_17                     : 8;
		uint32_t oc_l_lut_18                     : 8;
		uint32_t oc_l_lut_19                     : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_20_23 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_20                     : 8;
		uint32_t oc_l_lut_21                     : 8;
		uint32_t oc_l_lut_22                     : 8;
		uint32_t oc_l_lut_23                     : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_24_27 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_24                     : 8;
		uint32_t oc_l_lut_25                     : 8;
		uint32_t oc_l_lut_26                     : 8;
		uint32_t oc_l_lut_27                     : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_28_31 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_28                     : 8;
		uint32_t oc_l_lut_29                     : 8;
		uint32_t oc_l_lut_30                     : 8;
		uint32_t oc_l_lut_31                     : 8;
	} bits;
};

union reg_drc_outbld_curve_l_lut_32 {
	uint32_t raw;
	struct {
		uint32_t oc_l_lut_32                     : 8;
	} bits;
};

union reg_drc_outbld_curve_r_lut_0_3 {
	uint32_t raw;
	struct {
		uint32_t oc_r_lut_0                      : 8;
		uint32_t oc_r_lut_1                      : 8;
		uint32_t oc_r_lut_2                      : 8;
		uint32_t oc_r_lut_3                      : 8;
	} bits;
};

union reg_drc_outbld_curve_r_lut_4_7 {
	uint32_t raw;
	struct {
		uint32_t oc_r_lut_4                      : 8;
		uint32_t oc_r_lut_5                      : 8;
		uint32_t oc_r_lut_6                      : 8;
		uint32_t oc_r_lut_7                      : 8;
	} bits;
};

union reg_drc_outbld_curve_r_lut_8 {
	uint32_t raw;
	struct {
		uint32_t oc_r_lut_8                      : 8;
	} bits;
};

union reg_drc_simg_pxl_num_rcp_00 {
	uint32_t raw;
	struct {
		uint32_t simg_pxl_num_rcp_yn_xn          : 20;
	} bits;
};

union reg_drc_bcnt {
	uint32_t raw;
	struct {
		uint32_t bnum                            : 16;
	} bits;
};

union reg_drc_tile_mode {
	uint32_t raw;
	struct {
		uint32_t tm                              : 4;
	} bits;
};

union reg_drc_poly_crop_w {
	uint32_t raw;
	struct {
		uint32_t poly_crop_w_start               : 6;
		uint32_t poly_crop_w_end                 : 6;
		uint32_t _rsv_12                         : 4;
		uint32_t poly_crop_h_start               : 6;
		uint32_t poly_crop_h_end                 : 6;
		uint32_t _rsv_28                         : 3;
		uint32_t poly_crop_en                    : 1;
	} bits;
};

union reg_drc_tile_full_image {
	uint32_t raw;
	struct {
		uint32_t tm_fimg_w                       : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t tm_fimg_h                       : 14;
	} bits;
};

union reg_drc_out_crop_w {
	uint32_t raw;
	struct {
		uint32_t crop_w_start                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t crop_w_end                      : 14;
	} bits;
};

union reg_drc_out_crop_h {
	uint32_t raw;
	struct {
		uint32_t crop_h_start                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t crop_h_end                      : 14;
	} bits;
};

union reg_drc_src_insert_w {
	uint32_t raw;
	struct {
		uint32_t insert_w_start                  : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t insert_w_end                    : 14;
	} bits;
};

union reg_drc_src_insert_h {
	uint32_t raw;
	struct {
		uint32_t insert_h_start                  : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t insert_h_end                    : 14;
	} bits;
};

union reg_drc_addr_ofst_v_up {
	uint32_t raw;
	struct {
		uint32_t addr_ofst_v_up                  : 32;
	} bits;
};

union reg_drc_addr_ofst_v_down {
	uint32_t raw;
	struct {
		uint32_t addr_ofst_v_down                : 32;
	} bits;
};

union reg_drc_scale_down_crop_w {
	uint32_t raw;
	struct {
		uint32_t scale_dn_crop_w_start           : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t scale_dn_crop_w_end             : 14;
	} bits;
};

union reg_drc_scale_down_crop_h {
	uint32_t raw;
	struct {
		uint32_t scale_dn_crop_h_start           : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t scale_dn_crop_h_end             : 14;
	} bits;
};

union reg_drc_scale_up_crop_w {
	uint32_t raw;
	struct {
		uint32_t scale_up_crop_w_start           : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t scale_up_crop_w_end             : 14;
	} bits;
};

union reg_drc_scale_up_crop_h {
	uint32_t raw;
	struct {
		uint32_t scale_up_crop_h_start           : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t scale_up_crop_h_end             : 14;
	} bits;
};

union reg_drc_scale_up_step_keep {
	uint32_t raw;
	struct {
		uint32_t scale_up_step_x                 : 16;
		uint32_t scale_up_step_y                 : 16;
	} bits;
};

union reg_drc_scale_down_step_keep {
	uint32_t raw;
	struct {
		uint32_t scale_dn_step_x                 : 16;
		uint32_t scale_dn_step_y                 : 16;
	} bits;
};

union reg_drc_simg_pxl_num_rcp_01 {
	uint32_t raw;
	struct {
		uint32_t simg_pxl_num_rcp_yn_xe          : 20;
	} bits;
};

union reg_drc_simg_pxl_num_rcp_10 {
	uint32_t raw;
	struct {
		uint32_t simg_pxl_num_rcp_ye_xn          : 20;
	} bits;
};

union reg_drc_simg_pxl_num_rcp_11 {
	uint32_t raw;
	struct {
		uint32_t simg_pxl_num_rcp_ye_xe          : 20;
	} bits;
};

union reg_drc_scale_up_offset {
	uint32_t raw;
	struct {
		uint32_t scale_up_ofst_x                 : 16;
		uint32_t scale_up_ofst_y                 : 16;
	} bits;
};

union reg_drc_debug_poly_lpf_data {
	uint32_t raw;
	struct {
		uint32_t dbg_poly_lpf_r_data             : 32;
	} bits;
};

union reg_drc_img_y_start_end {
	uint32_t raw;
	struct {
		uint32_t fimg_y_start                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t fimg_y_end                      : 14;
	} bits;
};

union reg_drc_simg_y_start_end {
	uint32_t raw;
	struct {
		uint32_t simg_y_start                    : 6;
		uint32_t simg_y_end                      : 6;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ee_ext_ee_ext_reg0 {
	uint32_t raw;
	struct {
		uint32_t ee_enable                       : 1;
		uint32_t ee_debug_mode                   : 4;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t ee_ch_selection                 : 1;
		uint32_t ee_gamma_selection              : 1;
		uint32_t ee_gamma_lut_u10_0              : 10;
		uint32_t ee_gamma_lut_u10_1              : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_0 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_2              : 10;
		uint32_t ee_gamma_lut_u10_3              : 10;
		uint32_t ee_gamma_lut_u10_4              : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_1 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_5              : 10;
		uint32_t ee_gamma_lut_u10_6              : 10;
		uint32_t ee_gamma_lut_u10_7              : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_2 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_8              : 10;
		uint32_t ee_gamma_lut_u10_9              : 10;
		uint32_t ee_gamma_lut_u10_10             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_3 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_11             : 10;
		uint32_t ee_gamma_lut_u10_12             : 10;
		uint32_t ee_gamma_lut_u10_13             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_4 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_14             : 10;
		uint32_t ee_gamma_lut_u10_15             : 10;
		uint32_t ee_gamma_lut_u10_16             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_5 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_17             : 10;
		uint32_t ee_gamma_lut_u10_18             : 10;
		uint32_t ee_gamma_lut_u10_19             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_6 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_20             : 10;
		uint32_t ee_gamma_lut_u10_21             : 10;
		uint32_t ee_gamma_lut_u10_22             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_7 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_23             : 10;
		uint32_t ee_gamma_lut_u10_24             : 10;
		uint32_t ee_gamma_lut_u10_25             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_8 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_26             : 10;
		uint32_t ee_gamma_lut_u10_27             : 10;
		uint32_t ee_gamma_lut_u10_28             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_9 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_29             : 10;
		uint32_t ee_gamma_lut_u10_30             : 10;
		uint32_t ee_gamma_lut_u10_31             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_10 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_32             : 10;
		uint32_t ee_gamma_lut_u10_33             : 10;
		uint32_t ee_gamma_lut_u10_34             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_11 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_35             : 10;
		uint32_t ee_gamma_lut_u10_36             : 10;
		uint32_t ee_gamma_lut_u10_37             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_12 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_38             : 10;
		uint32_t ee_gamma_lut_u10_39             : 10;
		uint32_t ee_gamma_lut_u10_40             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_13 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_41             : 10;
		uint32_t ee_gamma_lut_u10_42             : 10;
		uint32_t ee_gamma_lut_u10_43             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_14 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_44             : 10;
		uint32_t ee_gamma_lut_u10_45             : 10;
		uint32_t ee_gamma_lut_u10_46             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_15 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_47             : 10;
		uint32_t ee_gamma_lut_u10_48             : 10;
		uint32_t ee_gamma_lut_u10_49             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_16 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_50             : 10;
		uint32_t ee_gamma_lut_u10_51             : 10;
		uint32_t ee_gamma_lut_u10_52             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_17 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_53             : 10;
		uint32_t ee_gamma_lut_u10_54             : 10;
		uint32_t ee_gamma_lut_u10_55             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_18 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_56             : 10;
		uint32_t ee_gamma_lut_u10_57             : 10;
		uint32_t ee_gamma_lut_u10_58             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_19 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_59             : 10;
		uint32_t ee_gamma_lut_u10_60             : 10;
		uint32_t ee_gamma_lut_u10_61             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_gamma_20 {
	uint32_t raw;
	struct {
		uint32_t ee_gamma_lut_u10_62             : 10;
		uint32_t ee_gamma_lut_u10_63             : 10;
		uint32_t ee_gamma_lut_u10_64             : 10;
	} bits;
};

union reg_ee_ext_ee_ext_e5c_2 {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 22;
		uint32_t ee_e5c_enh                      : 10;
	} bits;
};

union reg_ee_ext_ee_ext_e5a_2 {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 22;
		uint32_t ee_e5a_enh                      : 10;
	} bits;
};

union reg_ee_ext_ee_ext_e5b_2 {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 22;
		uint32_t ee_e5b_enh                      : 10;
	} bits;
};

union reg_ee_ext_ee_ext_e7_0 {
	uint32_t raw;
	struct {
		uint32_t ee_e5b2_coef_s11_0              : 11;
		uint32_t ee_e5b2_coef_s11_1              : 11;
	} bits;
};

union reg_ee_ext_ee_ext_e7_1 {
	uint32_t raw;
	struct {
		uint32_t ee_e5b2_coef_s11_2              : 11;
		uint32_t ee_e5b2_coef_s11_3              : 11;
	} bits;
};

union reg_ee_ext_ee_ext_e7_2 {
	uint32_t raw;
	struct {
		uint32_t ee_e5b2_coef_s11_4              : 11;
		uint32_t ee_e5b2_coef_s11_5              : 11;
		uint32_t ee_e5b2_enh                     : 10;
	} bits;
};

union reg_ee_ext_ee_ext_norm {
	uint32_t raw;
	struct {
		uint32_t ee_e5c_norm                     : 4;
		uint32_t ee_e5a_norm                     : 4;
		uint32_t ee_e5b_norm                     : 4;
		uint32_t ee_e5b2_norm                    : 4;
		uint32_t ee_eng_norm                     : 5;
		uint32_t ee_con_norm                     : 5;
		uint32_t ee_con_eng_wt                   : 4;
	} bits;
};

union reg_ee_ext_ee_ext_luma_blend {
	uint32_t raw;
	struct {
		uint32_t ee_blend_th                     : 8;
		uint32_t ee_blend_slope                  : 6;
		uint32_t ee_blend_w1                     : 8;
		uint32_t ee_blend_w2                     : 8;
	} bits;
};

union reg_ee_ext_ee_ext_region_0 {
	uint32_t raw;
	struct {
		uint32_t ee_th_flat                      : 10;
		uint32_t ee_th_edge                      : 10;
		uint32_t ee_th_flat_hld                  : 10;
	} bits;
};

union reg_ee_ext_ee_ext_region_1 {
	uint32_t raw;
	struct {
		uint32_t ee_th_edge_hld                  : 10;
		uint32_t ee_th_lum_hld                   : 10;
	} bits;
};

union reg_ee_ext_ee_ext_region_2 {
	uint32_t raw;
	struct {
		uint32_t ee_thin_wt_for_flat             : 5;
		uint32_t ee_thin_wt_for_edge             : 5;
		uint32_t ee_thin_wt_hld_flat             : 5;
		uint32_t ee_thin_wt_hld_edge             : 5;
		uint32_t ee_region_str_enable            : 1;
	} bits;
};

union reg_ee_ext_ee_ext_region_3 {
	uint32_t raw;
	struct {
		uint32_t ee_str_flat_region              : 8;
		uint32_t ee_str_edge_region              : 8;
		uint32_t ee_thin_enh                     : 8;
		uint32_t ee_robust_enh                   : 8;
	} bits;
};

union reg_ee_ext_ee_ext_region_4 {
	uint32_t raw;
	struct {
		uint32_t ee_slope_con_eng_hld            : 16;
		uint32_t ee_slope_con_eng                : 16;
	} bits;
};

union reg_ee_ext_ee_ext_region_5 {
	uint32_t raw;
	struct {
		uint32_t ee_slope_flat_region            : 16;
		uint32_t ee_slope_edge_region            : 16;
	} bits;
};

union reg_ee_ext_ee_ext_region_6 {
	uint32_t raw;
	struct {
		uint32_t ee_thin_wt_uhf_hf               : 4;
		uint32_t ee_robust_wt_hf_shf             : 4;
		uint32_t ee_thin_wt_against_shf          : 4;
		uint32_t ee_robust_wt_against_mf         : 4;
		uint32_t ee_thin_hld_wt_uhf_hf           : 4;
		uint32_t ee_robust_hld_wt_hf_shf         : 4;
		uint32_t ee_thin_hld_wt_against_shf      : 4;
		uint32_t ee_robust_hld_wt_against_mf     : 4;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_ee_00 {
	uint32_t raw;
	struct {
		uint32_t ee_enable                       : 1;
		uint32_t ee_shadow_sel                   : 1;
		uint32_t _rsv_2                          : 2;
		uint32_t ee_debug_mode                   : 4;
		uint32_t ee_coring_th                    : 8;
		uint32_t ee_chroma_adptctrl_en           : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t cbcr_swap_en                    : 1;
	} bits;
};

union reg_isp_ee_04 {
	uint32_t raw;
	struct {
		uint32_t ee_overshoot_clip_ratio         : 8;
		uint32_t ee_undershoot_clip_ratio        : 8;
	} bits;
};

union reg_isp_ee_0c {
	uint32_t raw;
	struct {
		uint32_t ee_delta_wt_src_opt             : 1;
		uint32_t ee_delta_wt_coring_th           : 8;
		uint32_t ee_delta_wt_gain                : 8;
		uint32_t ee_noise_level                  : 8;
	} bits;
};

union reg_isp_ee_10 {
	uint32_t raw;
	struct {
		uint32_t ee_blend_degamma                : 8;
		uint32_t ee_sharp_str                    : 8;
	} bits;
};

union reg_isp_ee_a4 {
	uint32_t raw;
	struct {
		uint32_t ee_noise_lut_u8_0               : 8;
		uint32_t ee_noise_lut_u8_1               : 8;
		uint32_t ee_noise_lut_u8_2               : 8;
		uint32_t ee_noise_lut_u8_3               : 8;
	} bits;
};

union reg_isp_ee_a8 {
	uint32_t raw;
	struct {
		uint32_t ee_noise_lut_u8_4               : 8;
		uint32_t ee_noise_lut_u8_5               : 8;
		uint32_t ee_noise_lut_u8_6               : 8;
		uint32_t ee_noise_lut_u8_7               : 8;
	} bits;
};

union reg_isp_ee_ac {
	uint32_t raw;
	struct {
		uint32_t ee_noise_lut_u8_8               : 8;
		uint32_t ee_noise_lut_u8_9               : 8;
		uint32_t ee_noise_lut_u8_10              : 8;
		uint32_t ee_noise_lut_u8_11              : 8;
	} bits;
};

union reg_isp_ee_b0 {
	uint32_t raw;
	struct {
		uint32_t ee_noise_lut_u8_12              : 8;
		uint32_t ee_noise_lut_u8_13              : 8;
		uint32_t ee_noise_lut_u8_14              : 8;
		uint32_t ee_noise_lut_u8_15              : 8;
	} bits;
};

union reg_isp_ee_b4 {
	uint32_t raw;
	struct {
		uint32_t ee_noise_lut_u8_16              : 8;
	} bits;
};

union reg_isp_ee_b8 {
	uint32_t raw;
	struct {
		uint32_t ee_con_eng_wt                   : 4;
		uint32_t ee_flat_th                      : 11;
		uint32_t ee_edge_th                      : 11;
	} bits;
};

union reg_isp_ee_bc {
	uint32_t raw;
	struct {
		uint32_t ee_con_eng_slope                : 12;
		uint32_t ee_flat_region_str              : 8;
		uint32_t ee_edge_region_str              : 8;
	} bits;
};

union reg_isp_ee_c0 {
	uint32_t raw;
	struct {
		uint32_t ee_motion_enable                : 1;
		uint32_t ee_motion_delta_wt_str          : 8;
	} bits;
};

union reg_isp_ee_c4 {
	uint32_t raw;
	struct {
		uint32_t ee_static_delta_wt_str          : 8;
		uint32_t ee_trans_delta_wt_str           : 8;
		uint32_t ee_filter_size_opt              : 1;
	} bits;
};

union reg_isp_ee_c8 {
	uint32_t raw;
	struct {
		uint32_t ee_delta_wt_gain_lut_u11_0      : 11;
		uint32_t ee_delta_wt_gain_lut_u11_1      : 11;
	} bits;
};

union reg_isp_ee_hcc {
	uint32_t raw;
	struct {
		uint32_t ee_delta_wt_gain_lut_u11_2      : 11;
		uint32_t ee_delta_wt_gain_lut_u11_3      : 11;
	} bits;
};

union reg_isp_ee_hd0 {
	uint32_t raw;
	struct {
		uint32_t ee_delta_wt_gain_lut_u11_4      : 11;
		uint32_t ee_delta_wt_gain_lut_u11_5      : 11;
	} bits;
};

union reg_isp_ee_hd4 {
	uint32_t raw;
	struct {
		uint32_t ee_delta_wt_gain_lut_u11_6      : 11;
		uint32_t ee_delta_wt_gain_lut_u11_7      : 11;
	} bits;
};

union reg_isp_ee_hd8 {
	uint32_t raw;
	struct {
		uint32_t ee_delta_wt_gain_lut_u11_8      : 11;
	} bits;
};

union reg_isp_ee_178 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_00       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_01       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_02       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_03       : 6;
	} bits;
};

union reg_isp_ee_17c {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_04       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_05       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_06       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_07       : 6;
	} bits;
};

union reg_isp_ee_180 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_08       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_09       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_10       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_11       : 6;
	} bits;
};

union reg_isp_ee_184 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_12       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_13       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_14       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_15       : 6;
	} bits;
};

union reg_isp_ee_188 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_16       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_17       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_18       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_19       : 6;
	} bits;
};

union reg_isp_ee_18c {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_20       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_21       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_22       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_23       : 6;
	} bits;
};

union reg_isp_ee_190 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_24       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_25       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_26       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_27       : 6;
	} bits;
};

union reg_isp_ee_194 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_28       : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ee_chroma_adptctrl_lut_29       : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ee_chroma_adptctrl_lut_30       : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ee_chroma_adptctrl_lut_31       : 6;
	} bits;
};

union reg_isp_ee_198 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_32       : 6;
	} bits;
};

union reg_isp_ee_19c {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_in_0          : 8;
		uint32_t ee_chroma_amp_lut_in_1          : 8;
		uint32_t ee_chroma_amp_lut_in_2          : 8;
		uint32_t ee_chroma_amp_lut_in_3          : 8;
	} bits;
};

union reg_isp_ee_1a0 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_out_0         : 8;
		uint32_t ee_chroma_amp_lut_out_1         : 8;
		uint32_t ee_chroma_amp_lut_out_2         : 8;
		uint32_t ee_chroma_amp_lut_out_3         : 8;
	} bits;
};

union reg_isp_ee_1a4 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_slope_0       : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t ee_chroma_amp_lut_slope_1       : 12;
	} bits;
};

union reg_isp_ee_1a8 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_slope_2       : 12;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ee_add_back_ee_add_b_reg0 {
	uint32_t raw;
	struct {
		uint32_t ee_enable                       : 1;
		uint32_t ee_debug_mode                   : 4;
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ee_add_ee_add_reg0 {
	uint32_t raw;
	struct {
		uint32_t ee_enable                       : 1;
		uint32_t ee_debug_mode                   : 4;
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

union reg_ee_add_ee_add_overshoot_0 {
	uint32_t raw;
	struct {
		uint32_t ee_th_overshoot                 : 8;
		uint32_t ee_th_undershoot_lum            : 8;
		uint32_t ee_th_undershoot_eng            : 8;
		uint32_t ee_th_undershoot                : 8;
	} bits;
};

union reg_ee_add_ee_add_overshoot_1 {
	uint32_t raw;
	struct {
		uint32_t ee_over_under_shoot_enable      : 1;
		uint32_t ee_wt_overshoot                 : 9;
		uint32_t ee_wt_undershoot                : 9;
	} bits;
};

union reg_ee_add_ee_add_overshoot_2 {
	uint32_t raw;
	struct {
		uint32_t ee_slope_overshoot              : 15;
		uint32_t ee_slope_undershoot             : 15;
	} bits;
};

union reg_ee_add_ee_add_overshoot_3 {
	uint32_t raw;
	struct {
		uint32_t ee_slope_undershoot_lum         : 15;
		uint32_t ee_slope_undershoot_eng         : 15;
	} bits;
};

union reg_ee_add_ee_add_overshoot_4 {
	uint32_t raw;
	struct {
		uint32_t ee_ushoot_clampwt_lum           : 8;
		uint32_t ee_ushoot_clampwt_eng           : 8;
		uint32_t ee_ushoot_str_lum_eng           : 8;
		uint32_t ee_ushoot_norm_lum_eng          : 5;
	} bits;
};

union reg_ee_add_ee_add_refine_0 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_lum_th_low         : 10;
		uint32_t ee_refine_by_lum_th_high        : 10;
		uint32_t ee_refine_by_lum_step_low       : 3;
		uint32_t ee_refine_by_lum_step_high      : 3;
	} bits;
};

union reg_ee_add_ee_add_refine_1 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_edge_type_sel         : 2;
		uint32_t ee_refine_by_edge_th_low        : 10;
		uint32_t ee_refine_by_edge_th_high       : 10;
		uint32_t ee_refine_by_edge_step_low      : 3;
		uint32_t ee_refine_by_edge_step_high     : 3;
	} bits;
};

union reg_ee_add_ee_add_refine_2 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_lum_lut_low_u8_0   : 8;
		uint32_t ee_refine_by_lum_lut_low_u8_1   : 8;
		uint32_t ee_refine_by_lum_lut_low_u8_2   : 8;
		uint32_t ee_refine_by_lum_lut_low_u8_3   : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_3 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_lum_lut_low_u8_4   : 8;
		uint32_t ee_refine_by_lum_lut_low_u8_5   : 8;
		uint32_t ee_refine_by_lum_lut_low_u8_6   : 8;
		uint32_t ee_refine_by_lum_lut_low_u8_7   : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_4 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_lum_lut_high_u8_0  : 8;
		uint32_t ee_refine_by_lum_lut_high_u8_1  : 8;
		uint32_t ee_refine_by_lum_lut_high_u8_2  : 8;
		uint32_t ee_refine_by_lum_lut_high_u8_3  : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_5 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_lum_lut_high_u8_4  : 8;
		uint32_t ee_refine_by_lum_lut_high_u8_5  : 8;
		uint32_t ee_refine_by_lum_lut_high_u8_6  : 8;
		uint32_t ee_refine_by_lum_lut_high_u8_7  : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_6 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_edge_lut_low_u8_0  : 8;
		uint32_t ee_refine_by_edge_lut_low_u8_1  : 8;
		uint32_t ee_refine_by_edge_lut_low_u8_2  : 8;
		uint32_t ee_refine_by_edge_lut_low_u8_3  : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_7 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_edge_lut_low_u8_4  : 8;
		uint32_t ee_refine_by_edge_lut_low_u8_5  : 8;
		uint32_t ee_refine_by_edge_lut_low_u8_6  : 8;
		uint32_t ee_refine_by_edge_lut_low_u8_7  : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_8 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_edge_lut_high_u8_0 : 8;
		uint32_t ee_refine_by_edge_lut_high_u8_1 : 8;
		uint32_t ee_refine_by_edge_lut_high_u8_2 : 8;
		uint32_t ee_refine_by_edge_lut_high_u8_3 : 8;
	} bits;
};

union reg_ee_add_ee_add_refine_9 {
	uint32_t raw;
	struct {
		uint32_t ee_refine_by_edge_lut_high_u8_4 : 8;
		uint32_t ee_refine_by_edge_lut_high_u8_5 : 8;
		uint32_t ee_refine_by_edge_lut_high_u8_6 : 8;
		uint32_t ee_refine_by_edge_lut_high_u8_7 : 8;
	} bits;
};

union reg_ee_add_ee_add_chroma_0 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_00       : 6;
		uint32_t ee_chroma_adptctrl_lut_01       : 6;
		uint32_t ee_chroma_adptctrl_lut_02       : 6;
		uint32_t ee_chroma_adptctrl_lut_03       : 6;
		uint32_t ee_chroma_adptctrl_lut_04       : 6;
	} bits;
};

union reg_ee_add_ee_add_chroma_1 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_05       : 6;
		uint32_t ee_chroma_adptctrl_lut_06       : 6;
		uint32_t ee_chroma_adptctrl_lut_07       : 6;
		uint32_t ee_chroma_adptctrl_lut_08       : 6;
		uint32_t ee_chroma_adptctrl_lut_09       : 6;
	} bits;
};

union reg_ee_add_ee_add_chroma_2 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_10       : 6;
		uint32_t ee_chroma_adptctrl_lut_11       : 6;
		uint32_t ee_chroma_adptctrl_lut_12       : 6;
		uint32_t ee_chroma_adptctrl_lut_13       : 6;
		uint32_t ee_chroma_adptctrl_lut_14       : 6;
	} bits;
};

union reg_ee_add_ee_add_chroma_3 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_15       : 6;
		uint32_t ee_chroma_adptctrl_lut_16       : 6;
		uint32_t ee_chroma_adptctrl_lut_17       : 6;
		uint32_t ee_chroma_adptctrl_lut_18       : 6;
		uint32_t ee_chroma_adptctrl_lut_19       : 6;
	} bits;
};

union reg_ee_add_ee_add_chroma_4 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_20       : 6;
		uint32_t ee_chroma_adptctrl_lut_21       : 6;
		uint32_t ee_chroma_adptctrl_lut_22       : 6;
		uint32_t ee_chroma_adptctrl_lut_23       : 6;
		uint32_t ee_chroma_adptctrl_lut_24       : 6;
	} bits;
};

union reg_ee_add_ee_add_chroma_5 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_25       : 6;
		uint32_t ee_chroma_adptctrl_lut_26       : 6;
		uint32_t ee_chroma_adptctrl_lut_27       : 6;
		uint32_t ee_chroma_adptctrl_lut_28       : 6;
		uint32_t ee_chroma_adptctrl_lut_29       : 6;
	} bits;
};

union reg_ee_add_ee_add_chroma_6 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_adptctrl_lut_30       : 6;
		uint32_t ee_chroma_adptctrl_lut_31       : 6;
		uint32_t ee_chroma_adptctrl_en           : 1;
		uint32_t ee_chroma_amp_lut_slope_0       : 12;
	} bits;
};

union reg_ee_add_ee_add_chroma_7 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_slope_1       : 12;
		uint32_t ee_chroma_amp_lut_slope_2       : 12;
	} bits;
};

union reg_ee_add_ee_add_chroma_8 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_in_0          : 8;
		uint32_t ee_chroma_amp_lut_in_1          : 8;
		uint32_t ee_chroma_amp_lut_in_2          : 8;
		uint32_t ee_chroma_amp_lut_in_3          : 8;
	} bits;
};

union reg_ee_add_ee_add_chroma_9 {
	uint32_t raw;
	struct {
		uint32_t ee_chroma_amp_lut_out_0         : 8;
		uint32_t ee_chroma_amp_lut_out_1         : 8;
		uint32_t ee_chroma_amp_lut_out_2         : 8;
		uint32_t ee_chroma_amp_lut_out_3         : 8;
	} bits;
};

union reg_ee_add_ee_add_ov_un_ctrl {
	uint32_t raw;
	struct {
		uint32_t ee_ovsht_ctrl                   : 8;
		uint32_t ee_udsht_ctrl                   : 8;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_hsv_cctrl_reg0 {
	uint32_t raw;
	struct {
		uint32_t u1_enable                       : 1;
		uint32_t u1_huerot_enable                : 1;
		uint32_t u1_false_color_suppression_enable: 1;
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

union reg_hsv_cctrl_reg1 {
	uint32_t raw;
	struct {
		uint32_t u8_edge_gain                    : 8;
		uint32_t u10_edge_thr                    : 10;
	} bits;
};

union reg_hsv_cctrl_hue2hue_lut_0 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2hue_0                    : 8;
		uint32_t u8_hue2hue_1                    : 8;
		uint32_t u8_hue2hue_2                    : 8;
		uint32_t u8_hue2hue_3                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2hue_lut_1 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2hue_4                    : 8;
		uint32_t u8_hue2hue_5                    : 8;
		uint32_t u8_hue2hue_6                    : 8;
		uint32_t u8_hue2hue_7                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2hue_lut_2 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2hue_8                    : 8;
		uint32_t u8_hue2hue_9                    : 8;
		uint32_t u8_hue2hue_10                   : 8;
		uint32_t u8_hue2hue_11                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2hue_lut_3 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2hue_12                   : 8;
		uint32_t u8_hue2hue_13                   : 8;
		uint32_t u8_hue2hue_14                   : 8;
		uint32_t u8_hue2hue_15                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2hue_lut_4 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2hue_16                   : 8;
		uint32_t u8_hue2hue_17                   : 8;
		uint32_t u8_hue2hue_18                   : 8;
		uint32_t u8_hue2hue_19                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2hue_lut_5 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2hue_20                   : 8;
		uint32_t u8_hue2hue_21                   : 8;
		uint32_t u8_hue2hue_22                   : 8;
		uint32_t u8_hue2hue_23                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2sat_lut_0 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2sat_0                    : 8;
		uint32_t u8_hue2sat_1                    : 8;
		uint32_t u8_hue2sat_2                    : 8;
		uint32_t u8_hue2sat_3                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2sat_lut_1 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2sat_4                    : 8;
		uint32_t u8_hue2sat_5                    : 8;
		uint32_t u8_hue2sat_6                    : 8;
		uint32_t u8_hue2sat_7                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2sat_lut_2 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2sat_8                    : 8;
		uint32_t u8_hue2sat_9                    : 8;
		uint32_t u8_hue2sat_10                   : 8;
		uint32_t u8_hue2sat_11                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2sat_lut_3 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2sat_12                   : 8;
		uint32_t u8_hue2sat_13                   : 8;
		uint32_t u8_hue2sat_14                   : 8;
		uint32_t u8_hue2sat_15                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2sat_lut_4 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2sat_16                   : 8;
		uint32_t u8_hue2sat_17                   : 8;
		uint32_t u8_hue2sat_18                   : 8;
		uint32_t u8_hue2sat_19                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2sat_lut_5 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2sat_20                   : 8;
		uint32_t u8_hue2sat_21                   : 8;
		uint32_t u8_hue2sat_22                   : 8;
		uint32_t u8_hue2sat_23                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2int_lut_0 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2int_0                    : 8;
		uint32_t u8_hue2int_1                    : 8;
		uint32_t u8_hue2int_2                    : 8;
		uint32_t u8_hue2int_3                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2int_lut_1 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2int_4                    : 8;
		uint32_t u8_hue2int_5                    : 8;
		uint32_t u8_hue2int_6                    : 8;
		uint32_t u8_hue2int_7                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2int_lut_2 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2int_8                    : 8;
		uint32_t u8_hue2int_9                    : 8;
		uint32_t u8_hue2int_10                   : 8;
		uint32_t u8_hue2int_11                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2int_lut_3 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2int_12                   : 8;
		uint32_t u8_hue2int_13                   : 8;
		uint32_t u8_hue2int_14                   : 8;
		uint32_t u8_hue2int_15                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2int_lut_4 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2int_16                   : 8;
		uint32_t u8_hue2int_17                   : 8;
		uint32_t u8_hue2int_18                   : 8;
		uint32_t u8_hue2int_19                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2int_lut_5 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2int_20                   : 8;
		uint32_t u8_hue2int_21                   : 8;
		uint32_t u8_hue2int_22                   : 8;
		uint32_t u8_hue2int_23                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2edg_lut_0 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2edg_0                    : 8;
		uint32_t u8_hue2edg_1                    : 8;
		uint32_t u8_hue2edg_2                    : 8;
		uint32_t u8_hue2edg_3                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2edg_lut_1 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2edg_4                    : 8;
		uint32_t u8_hue2edg_5                    : 8;
		uint32_t u8_hue2edg_6                    : 8;
		uint32_t u8_hue2edg_7                    : 8;
	} bits;
};

union reg_hsv_cctrl_hue2edg_lut_2 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2edg_8                    : 8;
		uint32_t u8_hue2edg_9                    : 8;
		uint32_t u8_hue2edg_10                   : 8;
		uint32_t u8_hue2edg_11                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2edg_lut_3 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2edg_12                   : 8;
		uint32_t u8_hue2edg_13                   : 8;
		uint32_t u8_hue2edg_14                   : 8;
		uint32_t u8_hue2edg_15                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2edg_lut_4 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2edg_16                   : 8;
		uint32_t u8_hue2edg_17                   : 8;
		uint32_t u8_hue2edg_18                   : 8;
		uint32_t u8_hue2edg_19                   : 8;
	} bits;
};

union reg_hsv_cctrl_hue2edg_lut_5 {
	uint32_t raw;
	struct {
		uint32_t u8_hue2edg_20                   : 8;
		uint32_t u8_hue2edg_21                   : 8;
		uint32_t u8_hue2edg_22                   : 8;
		uint32_t u8_hue2edg_23                   : 8;
	} bits;
};

union reg_hsv_cctrl_chroma_lut_0 {
	uint32_t raw;
	struct {
		uint32_t u8_chroma_0                     : 8;
		uint32_t u8_chroma_1                     : 8;
		uint32_t u8_chroma_2                     : 8;
		uint32_t u8_chroma_3                     : 8;
	} bits;
};

union reg_hsv_cctrl_chroma_lut_1 {
	uint32_t raw;
	struct {
		uint32_t u8_chroma_4                     : 8;
		uint32_t u8_chroma_5                     : 8;
		uint32_t u8_chroma_6                     : 8;
		uint32_t u8_chroma_7                     : 8;
	} bits;
};

union reg_hsv_shadow_rd_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_hsv_cctrl_fcs2hue_lut_0 {
	uint32_t raw;
	struct {
		uint32_t u8_fcs_hue_0                    : 8;
		uint32_t u8_fcs_hue_1                    : 8;
		uint32_t u8_fcs_hue_2                    : 8;
		uint32_t u8_fcs_hue_3                    : 8;
	} bits;
};

union reg_hsv_cctrl_fcs2hue_lut_1 {
	uint32_t raw;
	struct {
		uint32_t u8_fcs_hue_4                    : 8;
		uint32_t u8_fcs_hue_5                    : 8;
		uint32_t u8_fcs_hue_6                    : 8;
		uint32_t u8_fcs_hue_7                    : 8;
	} bits;
};

union reg_hsv_cctrl_fcs2hue_lut_2 {
	uint32_t raw;
	struct {
		uint32_t u8_fcs_hue_8                    : 8;
		uint32_t u8_fcs_hue_9                    : 8;
		uint32_t u8_fcs_hue_10                   : 8;
		uint32_t u8_fcs_hue_11                   : 8;
	} bits;
};

union reg_hsv_cctrl_fcs2hue_lut_3 {
	uint32_t raw;
	struct {
		uint32_t u8_fcs_hue_12                   : 8;
		uint32_t u8_fcs_hue_13                   : 8;
		uint32_t u8_fcs_hue_14                   : 8;
		uint32_t u8_fcs_hue_15                   : 8;
	} bits;
};

union reg_hsv_cctrl_fcs2hue_lut_4 {
	uint32_t raw;
	struct {
		uint32_t u8_fcs_hue_16                   : 8;
		uint32_t u8_fcs_hue_17                   : 8;
		uint32_t u8_fcs_hue_18                   : 8;
		uint32_t u8_fcs_hue_19                   : 8;
	} bits;
};

union reg_hsv_cctrl_fcs2hue_lut_5 {
	uint32_t raw;
	struct {
		uint32_t u8_fcs_hue_20                   : 8;
		uint32_t u8_fcs_hue_21                   : 8;
		uint32_t u8_fcs_hue_22                   : 8;
		uint32_t u8_fcs_hue_23                   : 8;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_ccm_ccm_00 {
	uint32_t raw;
	struct {
		uint32_t ccm_00                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_01 {
	uint32_t raw;
	struct {
		uint32_t ccm_01                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_02 {
	uint32_t raw;
	struct {
		uint32_t ccm_02                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_10 {
	uint32_t raw;
	struct {
		uint32_t ccm_10                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_11 {
	uint32_t raw;
	struct {
		uint32_t ccm_11                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_12 {
	uint32_t raw;
	struct {
		uint32_t ccm_12                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_20 {
	uint32_t raw;
	struct {
		uint32_t ccm_20                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_21 {
	uint32_t raw;
	struct {
		uint32_t ccm_21                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_22 {
	uint32_t raw;
	struct {
		uint32_t ccm_22                          : 14;
	} bits;
};

union reg_isp_ccm_ccm_ctrl {
	uint32_t raw;
	struct {
		uint32_t ccm_shdw_sel                    : 1;
		uint32_t _rsv_1                          : 1;
		uint32_t ccm_enable                      : 1;
	} bits;
};

union reg_isp_ccm_ccm_dbg {
	uint32_t raw;
	struct {
		uint32_t force_clk_enable                : 1;
		uint32_t softrst                         : 1;
	} bits;
};

union reg_isp_ccm_dmy0 {
	uint32_t raw;
	struct {
		uint32_t dmy_def0                        : 32;
	} bits;
};

union reg_isp_ccm_dmy1 {
	uint32_t raw;
	struct {
		uint32_t dmy_def1                        : 32;
	} bits;
};

union reg_isp_ccm_dmy_r {
	uint32_t raw;
	struct {
		uint32_t dmy_ro                          : 32;
	} bits;
};

union reg_isp_ccm_ccm_overexp_str {
	uint32_t raw;
	struct {
		uint32_t ccm_overexp_str                 : 8;
	} bits;
};

union reg_isp_ccm_ccm_overexp_thr {
	uint32_t raw;
	struct {
		uint32_t ccm_overexp_thr                 : 8;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_csi_bdg_bdg_top_ctrl {
	uint32_t raw;
	struct {
		uint32_t csi_mode                        : 2;
		uint32_t csi_in_format                   : 1;
		uint32_t csi_in_yuv_format               : 1;
		uint32_t ch_num                          : 2;
		uint32_t ch0_dma_wr_enable               : 1;
		uint32_t ch1_dma_wr_enable               : 1;
		uint32_t ch2_dma_wr_enable               : 1;
		uint32_t y_only                          : 1;
		uint32_t pxl_data_sel                    : 1;
		uint32_t vs_pol                          : 1;
		uint32_t hs_pol                          : 1;
		uint32_t reset_mode                      : 1;
		uint32_t vs_mode                         : 1;
		uint32_t abort_mode                      : 1;
		uint32_t reset                           : 1;
		uint32_t abort                           : 1;
		uint32_t ch3_dma_wr_enable               : 1;
		uint32_t ch3_dma_420_wr_enable           : 1;
		uint32_t yuv_pack_mode                   : 1;
		uint32_t multi_ch_frame_sync_en          : 1;
		uint32_t ch0_dma_420_wr_enable           : 1;
		uint32_t ch1_dma_420_wr_enable           : 1;
		uint32_t csi_enable                      : 1;
		uint32_t tgen_enable                     : 1;
		uint32_t yuv2bay_enable                  : 1;
		uint32_t ch2_dma_420_wr_enable           : 1;
		uint32_t shdw_read_sel                   : 1;
		uint32_t _rsv_29                         : 2;
		uint32_t csi_up_reg                      : 1;
	} bits;
};

union reg_isp_csi_bdg_bdg_interrupt_ctrl {
	uint32_t raw;
	struct {
		uint32_t ch0_vs_int_en                   : 1;
		uint32_t ch0_trig_int_en                 : 1;
		uint32_t ch0_drop_int_en                 : 1;
		uint32_t ch0_size_error_int_en           : 1;
		uint32_t ch1_vs_int_en                   : 1;
		uint32_t ch1_trig_int_en                 : 1;
		uint32_t ch1_drop_int_en                 : 1;
		uint32_t ch1_size_error_int_en           : 1;
		uint32_t ch2_vs_int_en                   : 1;
		uint32_t ch2_trig_int_en                 : 1;
		uint32_t ch2_drop_int_en                 : 1;
		uint32_t ch2_size_error_int_en           : 1;
		uint32_t ch3_vs_int_en                   : 1;
		uint32_t ch3_trig_int_en                 : 1;
		uint32_t ch3_drop_int_en                 : 1;
		uint32_t ch3_size_error_int_en           : 1;
		uint32_t _rsv_16                         : 12;
		uint32_t slice_line_intp_en              : 1;
		uint32_t dma_error_intp_en               : 1;
		uint32_t line_intp_en                    : 1;
		uint32_t fifo_overflow_int_en            : 1;
	} bits;
};

union reg_isp_csi_bdg_bdg_dma_dpcm_mode {
	uint32_t raw;
	struct {
		uint32_t dma_st_dpcm_mode                : 3;
		uint32_t _rsv_3                          : 1;
		uint32_t dpcm_mipi_opt                   : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t drop_mode                       : 4;
		uint32_t avg_mode                        : 4;
		uint32_t dpcm_xstr                       : 13;
	} bits;
};

union reg_isp_csi_bdg_bdg_dma_ld_dpcm_mode {
	uint32_t raw;
	struct {
		uint32_t dma_ld_dpcm_mode                : 3;
		uint32_t _rsv_3                          : 13;
		uint32_t dpcm_rx_xstr                    : 13;
	} bits;
};

union reg_isp_csi_bdg_ch0_size {
	uint32_t raw;
	struct {
		uint32_t ch0_frame_widthm1               : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch0_frame_heightm1              : 14;
	} bits;
};

union reg_isp_csi_bdg_ch1_size {
	uint32_t raw;
	struct {
		uint32_t ch1_frame_widthm1               : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch1_frame_heightm1              : 14;
	} bits;
};

union reg_isp_csi_bdg_ch2_size {
	uint32_t raw;
	struct {
		uint32_t ch2_frame_widthm1               : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch2_frame_heightm1              : 14;
	} bits;
};

union reg_isp_csi_bdg_ch3_size {
	uint32_t raw;
	struct {
		uint32_t ch3_frame_widthm1               : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch3_frame_heightm1              : 14;
	} bits;
};

union reg_isp_csi_bdg_ch0_crop_en {
	uint32_t raw;
	struct {
		uint32_t ch0_crop_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_ch0_horz_crop {
	uint32_t raw;
	struct {
		uint32_t ch0_horz_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch0_horz_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch0_vert_crop {
	uint32_t raw;
	struct {
		uint32_t ch0_vert_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch0_vert_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch0_blc_sum {
	uint32_t raw;
	struct {
		uint32_t ch0_blc_sum                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch1_crop_en {
	uint32_t raw;
	struct {
		uint32_t ch1_crop_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_ch1_horz_crop {
	uint32_t raw;
	struct {
		uint32_t ch1_horz_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch1_horz_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch1_vert_crop {
	uint32_t raw;
	struct {
		uint32_t ch1_vert_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch1_vert_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch1_blc_sum {
	uint32_t raw;
	struct {
		uint32_t ch1_blc_sum                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch2_crop_en {
	uint32_t raw;
	struct {
		uint32_t ch2_crop_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_ch2_horz_crop {
	uint32_t raw;
	struct {
		uint32_t ch2_horz_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch2_horz_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch2_vert_crop {
	uint32_t raw;
	struct {
		uint32_t ch2_vert_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch2_vert_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch2_blc_sum {
	uint32_t raw;
	struct {
		uint32_t ch2_blc_sum                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch3_crop_en {
	uint32_t raw;
	struct {
		uint32_t ch3_crop_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_ch3_horz_crop {
	uint32_t raw;
	struct {
		uint32_t ch3_horz_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch3_horz_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch3_vert_crop {
	uint32_t raw;
	struct {
		uint32_t ch3_vert_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch3_vert_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_ch3_blc_sum {
	uint32_t raw;
	struct {
		uint32_t ch3_blc_sum                     : 32;
	} bits;
};

union reg_isp_csi_bdg_pat_gen_ctrl {
	uint32_t raw;
	struct {
		uint32_t pat_en                          : 1;
		uint32_t gra_inv                         : 1;
		uint32_t auto_en                         : 1;
		uint32_t dith_en                         : 1;
		uint32_t snow_en                         : 1;
		uint32_t fix_mc                          : 1;
		uint32_t _rsv_6                          : 2;
		uint32_t dith_md                         : 3;
		uint32_t _rsv_11                         : 1;
		uint32_t bayer_id                        : 2;
	} bits;
};

union reg_isp_csi_bdg_pat_idx_ctrl {
	uint32_t raw;
	struct {
		uint32_t pat_prd                         : 8;
		uint32_t pat_idx                         : 5;
	} bits;
};

union reg_isp_csi_bdg_pat_color_0 {
	uint32_t raw;
	struct {
		uint32_t pat_r                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t pat_g                           : 12;
	} bits;
};

union reg_isp_csi_bdg_pat_color_1 {
	uint32_t raw;
	struct {
		uint32_t pat_b                           : 12;
	} bits;
};

union reg_isp_csi_bdg_background_color_0 {
	uint32_t raw;
	struct {
		uint32_t fde_r                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t fde_g                           : 12;
	} bits;
};

union reg_isp_csi_bdg_background_color_1 {
	uint32_t raw;
	struct {
		uint32_t fde_b                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fix_color_0 {
	uint32_t raw;
	struct {
		uint32_t mde_r                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t mde_g                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fix_color_1 {
	uint32_t raw;
	struct {
		uint32_t mde_b                           : 12;
	} bits;
};

union reg_isp_csi_bdg_mde_v_size {
	uint32_t raw;
	struct {
		uint32_t vmde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vmde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_mde_h_size {
	uint32_t raw;
	struct {
		uint32_t hmde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t hmde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_fde_v_size {
	uint32_t raw;
	struct {
		uint32_t vfde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vfde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_fde_h_size {
	uint32_t raw;
	struct {
		uint32_t hfde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t hfde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_hsync_ctrl {
	uint32_t raw;
	struct {
		uint32_t hs_str                          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t hs_stp                          : 14;
	} bits;
};

union reg_isp_csi_bdg_vsync_ctrl {
	uint32_t raw;
	struct {
		uint32_t vs_str                          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vs_stp                          : 14;
	} bits;
};

union reg_isp_csi_bdg_tgen_tt_size {
	uint32_t raw;
	struct {
		uint32_t htt                             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vtt                             : 14;
	} bits;
};

union reg_isp_csi_bdg_line_intp_height_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_line_intp_heightm1          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch1_line_intp_heightm1          : 14;
	} bits;
};

union reg_isp_csi_bdg_ch0_debug_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_pxl_cnt                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch0_debug_1 {
	uint32_t raw;
	struct {
		uint32_t ch0_line_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch0_debug_2 {
	uint32_t raw;
	struct {
		uint32_t ch0_vs_cnt                      : 16;
		uint32_t ch0_trig_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch0_debug_3 {
	uint32_t raw;
	struct {
		uint32_t ch0_tot_blk_idle                : 1;
		uint32_t ch0_tot_dma_idle                : 1;
		uint32_t ch0_bdg_dma_idle                : 1;
	} bits;
};

union reg_isp_csi_bdg_ch1_debug_0 {
	uint32_t raw;
	struct {
		uint32_t ch1_pxl_cnt                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch1_debug_1 {
	uint32_t raw;
	struct {
		uint32_t ch1_line_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch1_debug_2 {
	uint32_t raw;
	struct {
		uint32_t ch1_vs_cnt                      : 16;
		uint32_t ch1_trig_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch1_debug_3 {
	uint32_t raw;
	struct {
		uint32_t ch1_tot_blk_idle                : 1;
		uint32_t ch1_tot_dma_idle                : 1;
		uint32_t ch1_bdg_dma_idle                : 1;
	} bits;
};

union reg_isp_csi_bdg_ch2_debug_0 {
	uint32_t raw;
	struct {
		uint32_t ch2_pxl_cnt                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch2_debug_1 {
	uint32_t raw;
	struct {
		uint32_t ch2_line_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch2_debug_2 {
	uint32_t raw;
	struct {
		uint32_t ch2_vs_cnt                      : 16;
		uint32_t ch2_trig_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch2_debug_3 {
	uint32_t raw;
	struct {
		uint32_t ch2_tot_blk_idle                : 1;
		uint32_t ch2_tot_dma_idle                : 1;
		uint32_t ch2_bdg_dma_idle                : 1;
	} bits;
};

union reg_isp_csi_bdg_ch3_debug_0 {
	uint32_t raw;
	struct {
		uint32_t ch3_pxl_cnt                     : 32;
	} bits;
};

union reg_isp_csi_bdg_ch3_debug_1 {
	uint32_t raw;
	struct {
		uint32_t ch3_line_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch3_debug_2 {
	uint32_t raw;
	struct {
		uint32_t ch3_vs_cnt                      : 16;
		uint32_t ch3_trig_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_ch3_debug_3 {
	uint32_t raw;
	struct {
		uint32_t ch3_tot_blk_idle                : 1;
		uint32_t ch3_tot_dma_idle                : 1;
		uint32_t ch3_bdg_dma_idle                : 1;
	} bits;
};

union reg_isp_csi_bdg_interrupt_status_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_frame_drop_int              : 1;
		uint32_t ch0_vs_int                      : 1;
		uint32_t ch0_trig_int                    : 1;
		uint32_t _rsv_3                          : 1;
		uint32_t ch0_frame_width_gt_int          : 1;
		uint32_t ch0_frame_width_ls_int          : 1;
		uint32_t ch0_frame_height_gt_int         : 1;
		uint32_t ch0_frame_height_ls_int         : 1;
		uint32_t ch1_frame_drop_int              : 1;
		uint32_t ch1_vs_int                      : 1;
		uint32_t ch1_trig_int                    : 1;
		uint32_t _rsv_11                         : 1;
		uint32_t ch1_frame_width_gt_int          : 1;
		uint32_t ch1_frame_width_ls_int          : 1;
		uint32_t ch1_frame_height_gt_int         : 1;
		uint32_t ch1_frame_height_ls_int         : 1;
		uint32_t ch2_frame_drop_int              : 1;
		uint32_t ch2_vs_int                      : 1;
		uint32_t ch2_trig_int                    : 1;
		uint32_t _rsv_19                         : 1;
		uint32_t ch2_frame_width_gt_int          : 1;
		uint32_t ch2_frame_width_ls_int          : 1;
		uint32_t ch2_frame_height_gt_int         : 1;
		uint32_t ch2_frame_height_ls_int         : 1;
		uint32_t ch3_frame_drop_int              : 1;
		uint32_t ch3_vs_int                      : 1;
		uint32_t ch3_trig_int                    : 1;
		uint32_t _rsv_27                         : 1;
		uint32_t ch3_frame_width_gt_int          : 1;
		uint32_t ch3_frame_width_ls_int          : 1;
		uint32_t ch3_frame_height_gt_int         : 1;
		uint32_t ch3_frame_height_ls_int         : 1;
	} bits;
};

union reg_isp_csi_bdg_interrupt_status_1 {
	uint32_t raw;
	struct {
		uint32_t fifo_overflow_int               : 1;
		uint32_t frame_resolution_over_max_int   : 1;
		uint32_t _rsv_2                          : 2;
		uint32_t dma_error_int                   : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t ch0_line_intp_int               : 1;
		uint32_t ch1_line_intp_int               : 1;
		uint32_t ch2_line_intp_int               : 1;
		uint32_t ch3_line_intp_int               : 1;
		uint32_t ch0_slice_line_intp_int         : 1;
		uint32_t ch1_slice_line_intp_int         : 1;
		uint32_t ch2_slice_line_intp_int         : 1;
		uint32_t ch3_slice_line_intp_int         : 1;
		uint32_t ch3_precrop_line_intp_int       : 1;
		uint32_t ch2_precrop_line_intp_int       : 1;
		uint32_t ch1_precrop_line_intp_int       : 1;
		uint32_t ch0_precrop_line_intp_int       : 1;
		uint32_t clsc_se_fetch_done_intp_int     : 1;
		uint32_t clsc_le_fetch_done_intp_int     : 1;
		uint32_t gain_dma_mode_en                : 1;
		uint32_t clsc_rdma_done_intp_int         : 1;
		uint32_t clsc_rdma_done_intp_en          : 1;
		uint32_t sw_clsc_up_reg_1t               : 1;
	} bits;
};

union reg_isp_csi_bdg_bdg_debug {
	uint32_t raw;
	struct {
		uint32_t ring_buff_idle                  : 1;
	} bits;
};

union reg_isp_csi_bdg_out_vsync_line_delay {
	uint32_t raw;
	struct {
		uint32_t out_vsync_line_delay            : 12;
	} bits;
};

union reg_isp_csi_bdg_wr_urgent_ctrl {
	uint32_t raw;
	struct {
		uint32_t wr_near_overflow_threshold      : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t wr_safe_threshold               : 13;
	} bits;
};

union reg_isp_csi_bdg_rd_urgent_ctrl {
	uint32_t raw;
	struct {
		uint32_t rd_near_overflow_threshold      : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t rd_safe_threshold               : 13;
	} bits;
};

union reg_isp_csi_bdg_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy_in                        : 16;
		uint32_t dummy_out                       : 16;
	} bits;
};

union reg_isp_csi_bdg_line_intp_height_1 {
	uint32_t raw;
	struct {
		uint32_t ch2_line_intp_heightm1          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch3_line_intp_heightm1          : 14;
	} bits;
};

union reg_isp_csi_bdg_slice_line_intp_height_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_slice_line_intp_heightm1    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch1_slice_line_intp_heightm1    : 14;
	} bits;
};

union reg_isp_csi_bdg_slice_line_intp_height_1 {
	uint32_t raw;
	struct {
		uint32_t ch2_slice_line_intp_heightm1    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch3_slice_line_intp_heightm1    : 14;
	} bits;
};

union reg_isp_csi_bdg_bayer_type_clk_gate_yuv_swap {
	uint32_t raw;
	struct {
		uint32_t bayer_type_post_crop_multich    : 2;
		uint32_t clk_gating_en                   : 1;
		uint32_t yuv_ch_swap_en                  : 1;
		uint32_t hdr_mode_en                     : 1;
		uint32_t clsc_bypass_le                  : 1;
		uint32_t clsc_bypass_se                  : 1;
		uint32_t pre_crop_line_intp_en           : 1;
		uint32_t clsc_fetch_done_intp_en         : 1;
		uint32_t sw_dma_trig_str_1t              : 1;
		uint32_t hw_ff_threshold                 : 10;
		uint32_t ring_fifo_usage                 : 10;
		uint32_t clsc_hw_en_status               : 2;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch0_crop_en {
	uint32_t raw;
	struct {
		uint32_t st_ch0_crop_en                  : 1;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch0_horz_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch0_horz_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch0_horz_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch0_vert_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch0_vert_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch0_vert_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch1_crop_en {
	uint32_t raw;
	struct {
		uint32_t st_ch1_crop_en                  : 1;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch1_horz_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch1_horz_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch1_horz_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch1_vert_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch1_vert_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch1_vert_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch2_crop_en {
	uint32_t raw;
	struct {
		uint32_t st_ch2_crop_en                  : 1;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch2_horz_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch2_horz_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch2_horz_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch2_vert_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch2_vert_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch2_vert_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch3_crop_en {
	uint32_t raw;
	struct {
		uint32_t st_ch3_crop_en                  : 1;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch3_horz_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch3_horz_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch3_horz_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_wdma_ch3_vert_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch3_vert_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch3_vert_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_trig_dly_control_0 {
	uint32_t raw;
	struct {
		uint32_t trig_dly_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_trig_dly_control_1 {
	uint32_t raw;
	struct {
		uint32_t trig_dly_value                  : 32;
	} bits;
};

union reg_isp_csi_bdg_bayer_type {
	uint32_t raw;
	struct {
		uint32_t bayer_type                      : 2;
	} bits;
};

union reg_isp_csi_bdg_ch0_ai_isp_control {
	uint32_t raw;
	struct {
		uint32_t bypass_ch0                      : 1;
		uint32_t _rsv_1                          : 1;
		uint32_t hw_auto_cg_en_ch0               : 1;
		uint32_t guard_cnt_ch0                   : 8;
	} bits;
};

union reg_isp_csi_bdg_ch0_ai_isp_transform {
	uint32_t raw;
	struct {
		uint32_t ai_isp_transform_en_ch0         : 1;
		uint32_t in_format_ch0                   : 1;
		uint32_t out_format_ch0                  : 2;
		uint32_t round_mode_ch0                  : 3;
	} bits;
};

union reg_isp_csi_bdg_ai_isp_debug_status_ch0 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_ch0         : 32;
	} bits;
};

union reg_isp_csi_bdg_ch1_ai_isp_control {
	uint32_t raw;
	struct {
		uint32_t bypass_ch1                      : 1;
		uint32_t _rsv_1                          : 1;
		uint32_t hw_auto_cg_en_ch1               : 1;
		uint32_t guard_cnt_ch1                   : 8;
	} bits;
};

union reg_isp_csi_bdg_ch1_ai_isp_transform {
	uint32_t raw;
	struct {
		uint32_t ai_isp_transform_en_ch1         : 1;
		uint32_t in_format_ch1                   : 1;
		uint32_t out_format_ch1                  : 2;
		uint32_t round_mode_ch1                  : 3;
	} bits;
};

union reg_isp_csi_bdg_ai_isp_debug_status_ch1 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_ch1         : 32;
	} bits;
};

union reg_isp_csi_bdg_ch2_ai_isp_control {
	uint32_t raw;
	struct {
		uint32_t bypass_ch2                      : 1;
		uint32_t _rsv_1                          : 1;
		uint32_t hw_auto_cg_en_ch2               : 1;
		uint32_t guard_cnt_ch2                   : 8;
	} bits;
};

union reg_isp_csi_bdg_ch2_ai_isp_transform {
	uint32_t raw;
	struct {
		uint32_t ai_isp_transform_en_ch2         : 1;
		uint32_t in_format_ch2                   : 1;
		uint32_t out_format_ch2                  : 2;
		uint32_t round_mode_ch2                  : 3;
	} bits;
};

union reg_isp_csi_bdg_ai_isp_debug_status_ch2 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_ch2         : 32;
	} bits;
};

union reg_isp_csi_bdg_ch3_ai_isp_control {
	uint32_t raw;
	struct {
		uint32_t bypass_ch3                      : 1;
		uint32_t _rsv_1                          : 1;
		uint32_t hw_auto_cg_en_ch3               : 1;
		uint32_t guard_cnt_ch3                   : 8;
	} bits;
};

union reg_isp_csi_bdg_ch3_ai_isp_transform {
	uint32_t raw;
	struct {
		uint32_t ai_isp_transform_en_ch3         : 1;
		uint32_t in_format_ch3                   : 1;
		uint32_t out_format_ch3                  : 2;
		uint32_t round_mode_ch3                  : 3;
	} bits;
};

union reg_isp_csi_bdg_ai_isp_debug_status_ch3 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_ch3         : 32;
	} bits;
};

union reg_isp_csi_bdg_ch_dma_420_cfg {
	uint32_t raw;
	struct {
		uint32_t ch0_dma_420_cfg                 : 1;
		uint32_t ch1_dma_420_cfg                 : 1;
		uint32_t ch2_dma_420_cfg                 : 1;
		uint32_t ch3_dma_420_cfg                 : 1;
	} bits;
};

union reg_isp_csi_bdg_bdg_dma_dpcm_ctrl {
	uint32_t raw;
	struct {
		uint32_t tx_tile1_str                    : 13;
		uint32_t dpcm_bypass                     : 1;
		uint32_t fake_pix_bypass                 : 1;
		uint32_t tile_mode                       : 2;
		uint32_t tx_tile2_str                    : 13;
	} bits;
};

union reg_isp_csi_bdg_bdg_dma_dpcm_ctrl_2 {
	uint32_t raw;
	struct {
		uint32_t tx_tile3_str                    : 13;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_csi_bdg_fe1_bdg_top_ctrl {
	uint32_t raw;
	struct {
		uint32_t csi_mode                        : 2;
		uint32_t csi_in_format                   : 1;
		uint32_t csi_in_yuv_format               : 1;
		uint32_t ch_num                          : 2;
		uint32_t ch0_dma_wr_enable               : 1;
		uint32_t ch1_dma_wr_enable               : 1;
		uint32_t ch2_dma_wr_enable               : 1;
		uint32_t y_only                          : 1;
		uint32_t pxl_data_sel                    : 1;
		uint32_t vs_pol                          : 1;
		uint32_t hs_pol                          : 1;
		uint32_t reset_mode                      : 1;
		uint32_t vs_mode                         : 1;
		uint32_t abort_mode                      : 1;
		uint32_t reset                           : 1;
		uint32_t abort                           : 1;
		uint32_t ch3_dma_wr_enable               : 1;
		uint32_t ch3_dma_420_wr_enable           : 1;
		uint32_t yuv_pack_mode                   : 1;
		uint32_t multi_ch_frame_sync_en          : 1;
		uint32_t ch0_dma_420_wr_enable           : 1;
		uint32_t ch1_dma_420_wr_enable           : 1;
		uint32_t csi_enable                      : 1;
		uint32_t tgen_enable                     : 1;
		uint32_t yuv2bay_enable                  : 1;
		uint32_t ch2_dma_420_wr_enable           : 1;
		uint32_t shdw_read_sel                   : 1;
		uint32_t _rsv_29                         : 2;
		uint32_t csi_up_reg                      : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_bdg_interrupt_ctrl {
	uint32_t raw;
	struct {
		uint32_t ch0_vs_int_en                   : 1;
		uint32_t ch0_trig_int_en                 : 1;
		uint32_t ch0_drop_int_en                 : 1;
		uint32_t ch0_size_error_int_en           : 1;
		uint32_t _rsv_4                          : 24;
		uint32_t slice_line_intp_en              : 1;
		uint32_t dma_error_intp_en               : 1;
		uint32_t line_intp_en                    : 1;
		uint32_t fifo_overflow_int_en            : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_mode {
	uint32_t raw;
	struct {
		uint32_t dma_st_dpcm_mode                : 3;
		uint32_t _rsv_3                          : 1;
		uint32_t dpcm_mipi_opt                   : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t drop_mode                       : 4;
		uint32_t avg_mode                        : 4;
		uint32_t dpcm_xstr                       : 13;
	} bits;
};

union reg_isp_csi_bdg_fe1_bdg_dma_ld_dpcm_mode {
	uint32_t raw;
	struct {
		uint32_t dma_ld_dpcm_mode                : 3;
		uint32_t _rsv_3                          : 13;
		uint32_t dpcm_rx_xstr                    : 13;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_size {
	uint32_t raw;
	struct {
		uint32_t ch0_frame_widthm1               : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch0_frame_heightm1              : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_crop_en {
	uint32_t raw;
	struct {
		uint32_t ch0_crop_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_horz_crop {
	uint32_t raw;
	struct {
		uint32_t ch0_horz_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch0_horz_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_vert_crop {
	uint32_t raw;
	struct {
		uint32_t ch0_vert_crop_start             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ch0_vert_crop_end               : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_blc_sum {
	uint32_t raw;
	struct {
		uint32_t ch0_blc_sum                     : 32;
	} bits;
};

union reg_isp_csi_bdg_fe1_pat_gen_ctrl {
	uint32_t raw;
	struct {
		uint32_t pat_en                          : 1;
		uint32_t gra_inv                         : 1;
		uint32_t auto_en                         : 1;
		uint32_t dith_en                         : 1;
		uint32_t snow_en                         : 1;
		uint32_t fix_mc                          : 1;
		uint32_t _rsv_6                          : 2;
		uint32_t dith_md                         : 3;
		uint32_t _rsv_11                         : 1;
		uint32_t bayer_id                        : 2;
	} bits;
};

union reg_isp_csi_bdg_fe1_pat_idx_ctrl {
	uint32_t raw;
	struct {
		uint32_t pat_prd                         : 8;
		uint32_t pat_idx                         : 5;
	} bits;
};

union reg_isp_csi_bdg_fe1_pat_color_0 {
	uint32_t raw;
	struct {
		uint32_t pat_r                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t pat_g                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_pat_color_1 {
	uint32_t raw;
	struct {
		uint32_t pat_b                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_background_color_0 {
	uint32_t raw;
	struct {
		uint32_t fde_r                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t fde_g                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_background_color_1 {
	uint32_t raw;
	struct {
		uint32_t fde_b                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_fix_color_0 {
	uint32_t raw;
	struct {
		uint32_t mde_r                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t mde_g                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_fix_color_1 {
	uint32_t raw;
	struct {
		uint32_t mde_b                           : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_mde_v_size {
	uint32_t raw;
	struct {
		uint32_t vmde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vmde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_mde_h_size {
	uint32_t raw;
	struct {
		uint32_t hmde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t hmde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_fde_v_size {
	uint32_t raw;
	struct {
		uint32_t vfde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vfde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_fde_h_size {
	uint32_t raw;
	struct {
		uint32_t hfde_str                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t hfde_stp                        : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_hsync_ctrl {
	uint32_t raw;
	struct {
		uint32_t hs_str                          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t hs_stp                          : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_vsync_ctrl {
	uint32_t raw;
	struct {
		uint32_t vs_str                          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vs_stp                          : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_tgen_tt_size {
	uint32_t raw;
	struct {
		uint32_t htt                             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t vtt                             : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_line_intp_height_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_line_intp_heightm1          : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_debug_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_pxl_cnt                     : 32;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_debug_1 {
	uint32_t raw;
	struct {
		uint32_t ch0_line_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_debug_2 {
	uint32_t raw;
	struct {
		uint32_t ch0_vs_cnt                      : 16;
		uint32_t ch0_trig_cnt                    : 16;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_debug_3 {
	uint32_t raw;
	struct {
		uint32_t ch0_tot_blk_idle                : 1;
		uint32_t ch0_tot_dma_idle                : 1;
		uint32_t ch0_bdg_dma_idle                : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_interrupt_status_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_frame_drop_int              : 1;
		uint32_t ch0_vs_int                      : 1;
		uint32_t ch0_trig_int                    : 1;
		uint32_t _rsv_3                          : 1;
		uint32_t ch0_frame_width_gt_int          : 1;
		uint32_t ch0_frame_width_ls_int          : 1;
		uint32_t ch0_frame_height_gt_int         : 1;
		uint32_t ch0_frame_height_ls_int         : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_interrupt_status_1 {
	uint32_t raw;
	struct {
		uint32_t fifo_overflow_int               : 1;
		uint32_t frame_resolution_over_max_int   : 1;
		uint32_t _rsv_2                          : 2;
		uint32_t dma_error_int                   : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t ch0_line_intp_int               : 1;
		uint32_t ch1_line_intp_int               : 1;
		uint32_t ch2_line_intp_int               : 1;
		uint32_t ch3_line_intp_int               : 1;
		uint32_t ch0_slice_line_intp_int         : 1;
		uint32_t ch1_slice_line_intp_int         : 1;
		uint32_t ch2_slice_line_intp_int         : 1;
		uint32_t ch3_slice_line_intp_int         : 1;
		uint32_t ch3_precrop_line_intp_int       : 1;
		uint32_t ch2_precrop_line_intp_int       : 1;
		uint32_t ch1_precrop_line_intp_int       : 1;
		uint32_t ch0_precrop_line_intp_int       : 1;
		uint32_t clsc_se_fetch_done_intp_int     : 1;
		uint32_t clsc_le_fetch_done_intp_int     : 1;
		uint32_t gain_dma_mode_en                : 1;
		uint32_t clsc_rdma_done_intp_int         : 1;
		uint32_t clsc_rdma_done_intp_en          : 1;
		uint32_t sw_clsc_up_reg_1t               : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_bdg_debug {
	uint32_t raw;
	struct {
		uint32_t ring_buff_idle                  : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_out_vsync_line_delay {
	uint32_t raw;
	struct {
		uint32_t out_vsync_line_delay            : 12;
	} bits;
};

union reg_isp_csi_bdg_fe1_wr_urgent_ctrl {
	uint32_t raw;
	struct {
		uint32_t wr_near_overflow_threshold      : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t wr_safe_threshold               : 13;
	} bits;
};

union reg_isp_csi_bdg_fe1_rd_urgent_ctrl {
	uint32_t raw;
	struct {
		uint32_t rd_near_overflow_threshold      : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t rd_safe_threshold               : 13;
	} bits;
};

union reg_isp_csi_bdg_fe1_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy_in                        : 16;
		uint32_t dummy_out                       : 16;
	} bits;
};

union reg_isp_csi_bdg_fe1_slice_line_intp_height_0 {
	uint32_t raw;
	struct {
		uint32_t ch0_slice_line_intp_heightm1    : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_bayer_type_clk_gate_yuv_swap {
	uint32_t raw;
	struct {
		uint32_t bayer_type_post_crop_multich    : 2;
		uint32_t clk_gating_en                   : 1;
		uint32_t yuv_ch_swap_en                  : 1;
		uint32_t hdr_mode_en                     : 1;
		uint32_t clsc_bypass_le                  : 1;
		uint32_t clsc_bypass_se                  : 1;
		uint32_t pre_crop_line_intp_en           : 1;
		uint32_t clsc_fetch_done_intp_en         : 1;
		uint32_t sw_dma_trig_str_1t              : 1;
		uint32_t hw_ff_threshold                 : 10;
		uint32_t ring_fifo_usage                 : 10;
		uint32_t clsc_hw_en_status               : 2;
	} bits;
};

union reg_isp_csi_bdg_fe1_wdma_ch0_crop_en {
	uint32_t raw;
	struct {
		uint32_t st_ch0_crop_en                  : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_wdma_ch0_horz_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch0_horz_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch0_horz_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_wdma_ch0_vert_crop {
	uint32_t raw;
	struct {
		uint32_t st_ch0_vert_crop_start          : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t st_ch0_vert_crop_end            : 14;
	} bits;
};

union reg_isp_csi_bdg_fe1_trig_dly_control_0 {
	uint32_t raw;
	struct {
		uint32_t trig_dly_en                     : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_trig_dly_control_1 {
	uint32_t raw;
	struct {
		uint32_t trig_dly_value                  : 32;
	} bits;
};

union reg_isp_csi_bdg_fe1_bayer_type {
	uint32_t raw;
	struct {
		uint32_t bayer_type                      : 2;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_ai_isp_control {
	uint32_t raw;
	struct {
		uint32_t bypass_ch0                      : 1;
		uint32_t _rsv_1                          : 1;
		uint32_t hw_auto_cg_en_ch0               : 1;
		uint32_t guard_cnt_ch0                   : 8;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch0_ai_isp_transform {
	uint32_t raw;
	struct {
		uint32_t ai_isp_transform_en_ch0         : 1;
		uint32_t in_format_ch0                   : 1;
		uint32_t out_format_ch0                  : 2;
		uint32_t round_mode_ch0                  : 3;
	} bits;
};

union reg_isp_csi_bdg_fe1_ai_isp_debug_status_ch0 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_ch0         : 32;
	} bits;
};

union reg_isp_csi_bdg_fe1_ch_dma_420_cfg {
	uint32_t raw;
	struct {
		uint32_t ch0_dma_420_cfg                 : 1;
		uint32_t ch1_dma_420_cfg                 : 1;
		uint32_t ch2_dma_420_cfg                 : 1;
		uint32_t ch3_dma_420_cfg                 : 1;
	} bits;
};

union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_ctrl {
	uint32_t raw;
	struct {
		uint32_t tx_tile1_str                    : 13;
		uint32_t dpcm_bypass                     : 1;
		uint32_t fake_pix_bypass                 : 1;
		uint32_t tile_mode                       : 2;
		uint32_t tx_tile2_str                    : 13;
	} bits;
};

union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_ctrl_2 {
	uint32_t raw;
	struct {
		uint32_t tx_tile3_str                    : 13;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_dma_ctl_sys_control {
	uint32_t raw;
	struct {
		uint32_t qos_sel                         : 1;
		uint32_t sw_qos                          : 1;
		uint32_t enable_inv                      : 1;
		uint32_t _rsv_3                          : 1;
		uint32_t baseh                           : 16;
		uint32_t base_sel                        : 1;
		uint32_t stride_sel                      : 1;
		uint32_t seglen_sel                      : 1;
		uint32_t segnum_sel                      : 1;
		uint32_t slice_enable                    : 1;
		uint32_t update_base_addr                : 1;
		uint32_t inv_sel                         : 1;
		uint32_t _rsv_27                         : 1;
		uint32_t dbg_sel                         : 3;
	} bits;
};

union reg_isp_dma_ctl_base_addr {
	uint32_t raw;
	struct {
		uint32_t basel                           : 32;
	} bits;
};

union reg_isp_dma_ctl_dma_seglen {
	uint32_t raw;
	struct {
		uint32_t seglen                          : 28;
	} bits;
};

union reg_isp_dma_ctl_dma_stride {
	uint32_t raw;
	struct {
		uint32_t stride                          : 28;
	} bits;
};

union reg_isp_dma_ctl_dma_segnum {
	uint32_t raw;
	struct {
		uint32_t segnum                          : 14;
	} bits;
};

union reg_isp_dma_ctl_dma_status {
	uint32_t raw;
	struct {
		uint32_t status                          : 32;
	} bits;
};

union reg_isp_dma_ctl_dma_slicesize {
	uint32_t raw;
	struct {
		uint32_t slice_size                      : 6;
	} bits;
};

union reg_isp_dma_ctl_dma_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy                           : 16;
		uint32_t perf_patch_enable               : 1;
		uint32_t seglen_less16_enable            : 1;
		uint32_t sync_patch_enable               : 1;
		uint32_t trig_patch_enable               : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_dpc_base_config {
	uint32_t raw;
	struct {
		uint32_t dpc_enable                      : 1;
		uint32_t spc_enable                      : 1;
		uint32_t ge_enable                       : 1;
		uint32_t cg_enable                       : 1;
	} bits;
};

union reg_isp_dpc_dark_threshold0 {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_dark_th0            : 12;
		uint32_t dpc_outlier_dark_th1            : 12;
	} bits;
};

union reg_isp_dpc_dark_threshold1 {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_dark_th2            : 12;
		uint32_t dpc_outlier_dark_th3            : 12;
	} bits;
};

union reg_isp_dpc_dark_threshold2 {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_dark_th4            : 12;
	} bits;
};

union reg_isp_dpc_bright_threshold0 {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_brit_th0            : 12;
		uint32_t dpc_outlier_brit_th1            : 12;
	} bits;
};

union reg_isp_dpc_bright_threshold1 {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_brit_th2            : 12;
		uint32_t dpc_outlier_brit_th3            : 12;
	} bits;
};

union reg_isp_dpc_bright_threshold2 {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_brit_th4            : 12;
	} bits;
};

union reg_isp_dpc_threshold_offset {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_dark_th_ofs         : 12;
		uint32_t dpc_outlier_brit_th_ofs         : 12;
	} bits;
};

union reg_isp_dpc_outlier_cnt {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_cnt1                : 5;
		uint32_t dpc_outlier_cnt2                : 5;
	} bits;
};

union reg_isp_dpc_outlier_config {
	uint32_t raw;
	struct {
		uint32_t dpc_outlier_adv_mode            : 1;
		uint32_t dpc_outlier_avg_mode            : 1;
		uint32_t dpc_outlier_weight              : 8;
	} bits;
};

union reg_isp_dpc_ge_config {
	uint32_t raw;
	struct {
		uint32_t ge_strength                     : 9;
		uint32_t ge_combineweight                : 4;
	} bits;
};

union reg_isp_dpc_ge_threshold0 {
	uint32_t raw;
	struct {
		uint32_t ge_thre1                        : 12;
		uint32_t ge_thre2                        : 12;
	} bits;
};

union reg_isp_dpc_ge_threshold1 {
	uint32_t raw;
	struct {
		uint32_t ge_thre3                        : 12;
		uint32_t ge_thre4                        : 12;
	} bits;
};

union reg_isp_dpc_ge_threshold1_0 {
	uint32_t raw;
	struct {
		uint32_t ge_thre11                       : 12;
		uint32_t ge_thre21                       : 12;
	} bits;
};

union reg_isp_dpc_ge_threshold1_1 {
	uint32_t raw;
	struct {
		uint32_t ge_thre31                       : 12;
		uint32_t ge_thre41                       : 12;
	} bits;
};

union reg_isp_dpc_ge_threshold2_0 {
	uint32_t raw;
	struct {
		uint32_t ge_thre12                       : 12;
		uint32_t ge_thre22                       : 12;
	} bits;
};

union reg_isp_dpc_ge_threshold2_1 {
	uint32_t raw;
	struct {
		uint32_t ge_thre32                       : 12;
		uint32_t ge_thre42                       : 12;
	} bits;
};

union reg_isp_dpc_shdw_read_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_isp_dpc_spc_config {
	uint32_t raw;
	struct {
		uint32_t dpc_mem0_addr                   : 10;
		uint32_t _rsv_10                         : 21;
		uint32_t dpc_mem_sw_mode                 : 1;
	} bits;
};

union reg_isp_dpc_sw_read_0 {
	uint32_t raw;
	struct {
		uint32_t dpc_rdata_r                     : 26;
		uint32_t _rsv_26                         : 5;
		uint32_t dpc_sw_r                        : 1;
	} bits;
};

union reg_isp_dpc_write_mem {
	uint32_t raw;
	struct {
		uint32_t dpc_bp_mem_d                    : 26;
		uint32_t _rsv_26                         : 5;
		uint32_t dpc_bp_mem_w                    : 1;
	} bits;
};

union reg_isp_dpc_write_mem_st_addr {
	uint32_t raw;
	struct {
		uint32_t dpc_bp_mem_st_addr              : 10;
		uint32_t _rsv_10                         : 2;
		uint32_t dpc_bp_mem_st_addr_w            : 1;
		uint32_t bp_num                          : 13;
	} bits;
};

union reg_isp_dpc_auto_cg_en {
	uint32_t raw;
	struct {
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

union reg_isp_dpc_sw_read_1 {
	uint32_t raw;
	struct {
		uint32_t dpc_sw_raddr                    : 10;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_lsc_sc_wrap_0 {
	uint32_t raw;
	struct {
		uint32_t bypass                          : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t lsc_bayer_starting              : 2;
		uint32_t trig_str_1t                     : 1;
		uint32_t lsc_enable                      : 1;
		uint32_t _rsv_6                          : 10;
		uint32_t lsc_debug                       : 16;
	} bits;
};

union reg_isp_lsc_sc_wrap_1 {
	uint32_t raw;
	struct {
		uint32_t sw_rst                          : 1;
		uint32_t shdw_update_1t                  : 1;
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_isp_lsc_sc_wrap_3 {
	uint32_t raw;
	struct {
		uint32_t lsc_boundary_interpolation_lf_range: 6;
		uint32_t _rsv_6                          : 2;
		uint32_t lsc_boundary_interpolation_rt_range: 6;
		uint32_t _rsv_14                         : 2;
		uint32_t lsc_boundary_interpolation_up_range: 6;
		uint32_t _rsv_22                         : 2;
		uint32_t lsc_boundary_interpolation_dn_range: 6;
	} bits;
};

union reg_isp_lsc_sc_wrap_4 {
	uint32_t raw;
	struct {
		uint32_t lsc_boundary_interpolation_mode : 1;
		uint32_t lsc_gain_bicubic_0_bilinear_1   : 1;
		uint32_t lsc_gain_3p9_0_4p8_1            : 1;
		uint32_t lsc_overflow_rst                : 1;
		uint32_t _rsv_4                          : 12;
		uint32_t lsc_strength                    : 12;
	} bits;
};

union reg_isp_lsc_sc_wrap_5 {
	uint32_t raw;
	struct {
		uint32_t lsc_imgx0                       : 22;
	} bits;
};

union reg_isp_lsc_sc_wrap_6 {
	uint32_t raw;
	struct {
		uint32_t lsc_imgy0                       : 22;
	} bits;
};

union reg_isp_lsc_sc_wrap_7 {
	uint32_t raw;
	struct {
		uint32_t lsc_xstep                       : 15;
		uint32_t _rsv_15                         : 1;
		uint32_t lsc_ystep                       : 15;
	} bits;
};

union reg_isp_lsc_sc_wrap_8 {
	uint32_t raw;
	struct {
		uint32_t lsc_intp_gain_min               : 26;
	} bits;
};

union reg_isp_lsc_sc_wrap_9 {
	uint32_t raw;
	struct {
		uint32_t lsc_intp_gain_max               : 26;
	} bits;
};

union reg_isp_lsc_sc_wrap_10 {
	uint32_t raw;
	struct {
		uint32_t lsc_src_width                   : 1;
	} bits;
};

union reg_isp_lsc_sc_wrap_11 {
	uint32_t raw;
	struct {
		uint32_t lsc_launch_addr                 : 11;
		uint32_t dma_enable_lsc                  : 1;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_dma_addr_high8              : 8;
	} bits;
};

union reg_isp_lsc_sc_wrap_12 {
	uint32_t raw;
	struct {
		uint32_t lsc_dma_addr_low32              : 32;
	} bits;
};

union reg_isp_lsc_sc_wrap_13 {
	uint32_t raw;
	struct {
		uint32_t blc_offset_r                    : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t blc_offset_gr                   : 12;
	} bits;
};

union reg_isp_lsc_sc_wrap_14 {
	uint32_t raw;
	struct {
		uint32_t blc_offset_gb                   : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t blc_offset_b                    : 12;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_lscr_sc_wrap_0 {
	uint32_t raw;
	struct {
		uint32_t bypass                          : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t lsc_bayer_starting              : 2;
		uint32_t trig_str_1t                     : 1;
	} bits;
};

union reg_isp_lscr_sc_wrap_1 {
	uint32_t raw;
	struct {
		uint32_t sw_rst                          : 1;
		uint32_t shdw_update_1t                  : 1;
		uint32_t lscr_enable                     : 1;
		uint32_t shdw_read_sel                   : 1;
		uint32_t _rsv_4                          : 4;
		uint32_t lscr_dy_gain                    : 8;
		uint32_t blc_enable                      : 1;
	} bits;
};

union reg_isp_lscr_sc_wrap_3 {
	uint32_t raw;
	struct {
		uint32_t lscr_centerx                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t lscr_centery                    : 14;
	} bits;
};

union reg_isp_lscr_sc_wrap_4 {
	uint32_t raw;
	struct {
		uint32_t lscr_norm                       : 15;
		uint32_t _rsv_15                         : 1;
		uint32_t lscr_strnth                     : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_5 {
	uint32_t raw;
	struct {
		uint32_t lscr_nd_thr                     : 8;
		uint32_t lscr_nd_str                     : 8;
	} bits;
};

union reg_isp_lscr_sc_wrap_6 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain0               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain1               : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_7 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain2               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain3               : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_8 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain4               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain5               : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_9 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain6               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain7               : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_10 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain8               : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain9               : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_11 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain10              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain11              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_12 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain12              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain13              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_13 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain14              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain15              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_14 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain16              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain17              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_15 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain18              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain19              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_16 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain20              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain21              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_17 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain22              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain23              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_18 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain24              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain25              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_19 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain26              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain27              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_20 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain28              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain29              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_21 {
	uint32_t raw;
	struct {
		uint32_t lsc_radius_ggain30              : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t lsc_radius_ggain31              : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_22 {
	uint32_t raw;
	struct {
		uint32_t blc_offset_r                    : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t blc_offset_gr                   : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_23 {
	uint32_t raw;
	struct {
		uint32_t blc_offset_gb                   : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t blc_offset_b                    : 12;
	} bits;
};

union reg_isp_lscr_sc_wrap_24 {
	uint32_t raw;
	struct {
		uint32_t lscr_debug                      : 32;
	} bits;
};

union reg_isp_lscr_sc_wrap_25 {
	uint32_t raw;
	struct {
		uint32_t lscr_dma_enable                 : 1;
		uint32_t _rsv_1                          : 7;
		uint32_t lscr_dma_idle                   : 1;
		uint32_t _rsv_9                          : 7;
		uint32_t lscr_dma_addr_high8             : 8;
		uint32_t llsc_tile_num                   : 4;
	} bits;
};

union reg_isp_lscr_sc_wrap_26 {
	uint32_t raw;
	struct {
		uint32_t lscr_dma_addr_low32             : 32;
	} bits;
};

union reg_isp_lscr_sc_wrap_27 {
	uint32_t raw;
	struct {
		uint32_t llsc_tile_left_guard_band       : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t llsc_tile_right_guard_band      : 13;
	} bits;
};

union reg_isp_lscr_sc_wrap_28 {
	uint32_t raw;
	struct {
		uint32_t llsc_tile_up_guard_band         : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t llsc_tile_down_guard_band       : 13;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_rdma_core_shadow_rd_sel   {
	uint32_t raw;
	struct {
		uint32_t shadow_rd_sel                   : 1;
		uint32_t abort_mode                      : 1;
		uint32_t _rsv_2                          : 6;
		uint32_t max_ostd                        : 8;
		uint32_t ostd_sw_en                      : 1;
	} bits;
};

union reg_rdma_core_ip_disable {
	uint32_t raw;
	struct {
		uint32_t ip_disable                      : 32;
	} bits;
};

union reg_rdma_core_up_ring_base {
	uint32_t raw;
	struct {
		uint32_t up_ring_base                    : 32;
	} bits;
};

union reg_rdma_core_norm_status0 {
	uint32_t raw;
	struct {
		uint32_t abort_done                      : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t error_axi                       : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t error_id                        : 5;
		uint32_t _rsv_13                         : 3;
		uint32_t dma_version                     : 16;
	} bits;
};

union reg_rdma_core_norm_status1 {
	uint32_t raw;
	struct {
		uint32_t id_idle                         : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_en {
	uint32_t raw;
	struct {
		uint32_t ring_enable                     : 32;
	} bits;
};

union reg_rdma_core_norm_perf  {
	uint32_t raw;
	struct {
		uint32_t bwlwin                          : 10;
		uint32_t bwltxn                          : 6;
	} bits;
};

union reg_rdma_core_ar_priority_sel {
	uint32_t raw;
	struct {
		uint32_t ar_priority_sel                 : 1;
		uint32_t qos_priority_sel                : 1;
		uint32_t arb_hist_disable                : 1;
		uint32_t _rsv_3                          : 1;
		uint32_t arb_usage_th                    : 4;
	} bits;
};

union reg_rdma_core_ring_patch_enable {
	uint32_t raw;
	struct {
		uint32_t ring_patch_enable               : 32;
	} bits;
};

union reg_rdma_core_set_ring_base {
	uint32_t raw;
	struct {
		uint32_t set_ring_base                   : 32;
	} bits;
};

union reg_rdma_core_ring_base_addr_l {
	uint32_t raw;
	struct {
		uint32_t ring_base_l                     : 32;
	} bits;
};

union reg_rdma_core_ring_base_addr_h {
	uint32_t raw;
	struct {
		uint32_t ring_base_h                     : 16;
	} bits;
};

union reg_rdma_core_ring_buffer_size0 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size0                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size1 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size1                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size2 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size2                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size3 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size3                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size4 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size4                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size5 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size5                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size6 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size6                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size7 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size7                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size8 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size8                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size9 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size9                      : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size10 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size10                     : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size11 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size11                     : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size12 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size12                     : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size13 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size13                     : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size14 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size14                     : 32;
	} bits;
};

union reg_rdma_core_ring_buffer_size15 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size15                     : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts0 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr0                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts1 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr1                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts2 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr2                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts3 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr3                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts4 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr4                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts5 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr5                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts6 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr6                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts7 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr7                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts8 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr8                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts9 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr9                  : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts10 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr10                 : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts11 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr11                 : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts12 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr12                 : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts13 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr13                 : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts14 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr14                 : 32;
	} bits;
};

union reg_rdma_core_next_dma_addr_sts15 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr15                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low0 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low0                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low1 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low1                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low2 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low2                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low3 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low3                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low4 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low4                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low5 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low5                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low6 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low6                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low7 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low7                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low8 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low8                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low9 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low9                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low10 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low10                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low11 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low11                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low12 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low12                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low13 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low13                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low14 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low14                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_low15 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low15                 : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up0 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up0                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up1 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up1                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up2 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up2                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up3 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up3                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up4 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up4                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up5 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up5                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up6 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up6                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up7 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up7                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up8 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up8                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up9 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up9                   : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up10 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up10                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up11 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up11                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up12 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up12                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up13 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up13                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up14 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up14                  : 32;
	} bits;
};

union reg_rdma_core_ring_addr_up15 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up15                  : 32;
	} bits;
};

union reg_rdma_core_ring_bdr_lmt_en {
	uint32_t raw;
	struct {
		uint32_t ring_bound_limit_en             : 16;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_top_int_event0 {
	uint32_t raw;
	struct {
		uint32_t frame_done_fe0                  : 4;
		uint32_t frame_done_fe1                  : 4;
		uint32_t frame_done_fe2                  : 2;
		uint32_t frame_done_be                   : 2;
		uint32_t frame_done_raw                  : 1;
		uint32_t frame_done_rgb                  : 1;
		uint32_t frame_done_yuv                  : 1;
		uint32_t frame_done_post                 : 1;
		uint32_t shaw_done_fe0                   : 4;
		uint32_t shaw_done_fe1                   : 4;
		uint32_t shaw_done_fe2                   : 2;
		uint32_t shaw_done_be                    : 2;
		uint32_t shaw_done_raw                   : 1;
		uint32_t shaw_done_rgb                   : 1;
		uint32_t shaw_done_yuv                   : 1;
		uint32_t shaw_done_post                  : 1;
	} bits;
};

union reg_isp_top_int_event1 {
	uint32_t raw;
	struct {
		uint32_t pq_done_fe0                     : 4;
		uint32_t pq_done_fe1                     : 4;
		uint32_t pq_done_fe2                     : 2;
		uint32_t pq_done_be                      : 2;
		uint32_t pq_done_raw                     : 1;
		uint32_t pq_done_rgb                     : 1;
		uint32_t pq_done_yuv                     : 1;
		uint32_t pq_done_post                    : 1;
	} bits;
};

union reg_isp_top_int_event2 {
	uint32_t raw;
	struct {
		uint32_t frame_start_fe0                 : 4;
		uint32_t frame_start_fe1                 : 4;
		uint32_t frame_start_fe2                 : 2;
		uint32_t frame_err                       : 1;
		uint32_t pchk_err                        : 1;
		uint32_t cmdq_int                        : 1;
		uint32_t line_intp_fe0                   : 1;
		uint32_t line_intp_fe1                   : 1;
		uint32_t line_intp_fe2                   : 1;
		uint32_t line_intp_post                  : 1;
		uint32_t int_bdg0_lite                   : 1;
		uint32_t _rsv_18                         : 1;
		uint32_t int_dma_err                     : 1;
		uint32_t frame_err_line_spliter_fe0      : 1;
		uint32_t frame_err_line_spliter_fe1      : 1;
	} bits;
};

union reg_isp_top_error_sts {
	uint32_t raw;
	struct {
		uint32_t pchk0_err_fe0                   : 1;
		uint32_t pchk0_err_fe1                   : 1;
		uint32_t pchk0_err_fe2                   : 1;
		uint32_t pchk0_err_be                    : 1;
		uint32_t pchk0_err_raw                   : 1;
		uint32_t pchk0_err_rgb                   : 1;
		uint32_t pchk0_err_yuv                   : 1;
		uint32_t pchk1_err_fe0                   : 1;
		uint32_t pchk1_err_fe1                   : 1;
		uint32_t pchk1_err_fe2                   : 1;
		uint32_t pchk1_err_be                    : 1;
		uint32_t pchk1_err_raw                   : 1;
		uint32_t pchk1_err_rgb                   : 1;
		uint32_t pchk1_err_yuv                   : 1;
	} bits;
};

union reg_isp_top_int_event0_en {
	uint32_t raw;
	struct {
		uint32_t frame_done_enable_fe0           : 4;
		uint32_t frame_done_enable_fe1           : 4;
		uint32_t frame_done_enable_fe2           : 2;
		uint32_t frame_done_enable_be            : 2;
		uint32_t frame_done_enable_raw           : 1;
		uint32_t frame_done_enable_rgb           : 1;
		uint32_t frame_done_enable_yuv           : 1;
		uint32_t frame_done_enable_post          : 1;
		uint32_t shaw_done_enable_fe0            : 4;
		uint32_t shaw_done_enable_fe1            : 4;
		uint32_t shaw_done_enable_fe2            : 2;
		uint32_t shaw_done_enable_be             : 2;
		uint32_t shaw_done_enable_raw            : 1;
		uint32_t shaw_done_enable_rgb            : 1;
		uint32_t shaw_done_enable_yuv            : 1;
		uint32_t shaw_done_enable_post           : 1;
	} bits;
};

union reg_isp_top_int_event1_en {
	uint32_t raw;
	struct {
		uint32_t pq_done_enable_fe0              : 4;
		uint32_t pq_done_enable_fe1              : 4;
		uint32_t pq_done_enable_fe2              : 2;
		uint32_t pq_done_enable_be               : 2;
		uint32_t pq_done_enable_raw              : 1;
		uint32_t pq_done_enable_rgb              : 1;
		uint32_t pq_done_enable_yuv              : 1;
		uint32_t pq_done_enable_post             : 1;
	} bits;
};

union reg_isp_top_int_event2_en {
	uint32_t raw;
	struct {
		uint32_t frame_start_enable_fe0          : 4;
		uint32_t frame_start_enable_fe1          : 4;
		uint32_t frame_start_enable_fe2          : 2;
		uint32_t frame_err_enable                : 1;
		uint32_t pchk_err_enable                 : 1;
		uint32_t cmdq_int_enable                 : 1;
		uint32_t line_intp_enable_fe0            : 1;
		uint32_t line_intp_enable_fe1            : 1;
		uint32_t line_intp_enable_fe2            : 1;
		uint32_t line_intp_enable_post           : 1;
		uint32_t int_bdg0_lite_enable            : 1;
		uint32_t _rsv_18                         : 1;
		uint32_t int_dma_err_enable              : 1;
		uint32_t frame_err_line_spliter_enable_fe0: 1;
		uint32_t frame_err_line_spliter_enable_fe1: 1;
	} bits;
};

union reg_isp_top_sw_ctrl_0 {
	uint32_t raw;
	struct {
		uint32_t trig_str_fe0                    : 4;
		uint32_t trig_str_fe1                    : 4;
		uint32_t trig_str_fe2                    : 2;
		uint32_t trig_str_be                     : 2;
		uint32_t trig_str_raw                    : 1;
		uint32_t trig_str_post                   : 1;
		uint32_t _rsv_14                         : 2;
		uint32_t shaw_up_fe0                     : 4;
		uint32_t shaw_up_fe1                     : 4;
		uint32_t shaw_up_fe2                     : 2;
		uint32_t shaw_up_be                      : 2;
		uint32_t shaw_up_raw                     : 1;
		uint32_t shaw_up_post                    : 1;
	} bits;
};

union reg_isp_top_sw_ctrl_1 {
	uint32_t raw;
	struct {
		uint32_t pq_up_fe0                       : 4;
		uint32_t pq_up_fe1                       : 4;
		uint32_t pq_up_fe2                       : 2;
		uint32_t pq_up_be                        : 2;
		uint32_t pq_up_raw                       : 1;
		uint32_t pq_up_post                      : 1;
	} bits;
};

union reg_isp_top_ctrl_mode_sel0 {
	uint32_t raw;
	struct {
		uint32_t trig_str_sel_fe0                : 4;
		uint32_t trig_str_sel_fe1                : 4;
		uint32_t trig_str_sel_fe2                : 2;
		uint32_t trig_str_sel_be                 : 2;
		uint32_t trig_str_sel_raw                : 1;
		uint32_t trig_str_sel_post               : 1;
		uint32_t _rsv_14                         : 2;
		uint32_t shaw_up_sel_fe0                 : 4;
		uint32_t shaw_up_sel_fe1                 : 4;
		uint32_t shaw_up_sel_fe2                 : 2;
		uint32_t shaw_up_sel_be                  : 2;
		uint32_t shaw_up_sel_raw                 : 1;
		uint32_t shaw_up_sel_post                : 1;
	} bits;
};

union reg_isp_top_ctrl_mode_sel1 {
	uint32_t raw;
	struct {
		uint32_t pq_up_sel_fe0                   : 4;
		uint32_t pq_up_sel_fe1                   : 4;
		uint32_t pq_up_sel_fe2                   : 2;
		uint32_t pq_up_sel_be                    : 2;
		uint32_t pq_up_sel_raw                   : 1;
		uint32_t pq_up_sel_post                  : 1;
	} bits;
};

union reg_isp_top_scenarios_ctrl {
	uint32_t raw;
	struct {
		uint32_t dst2sc                          : 1;
		uint32_t dst2dma                         : 1;
		uint32_t pre2be_l_enable                 : 1;
		uint32_t pre2be_s_enable                 : 1;
		uint32_t pre2yuv_422_enable              : 1;
		uint32_t be2raw_l_enable                 : 1;
		uint32_t be2raw_s_enable                 : 1;
		uint32_t be_rdma_l_enable                : 1;
		uint32_t be_rdma_s_enable                : 1;
		uint32_t pre2dram2yuv_422_enable         : 1;
		uint32_t pre2dram2yuv_420_enable         : 1;
		uint32_t multi_sensor_enable             : 1;
		uint32_t ai_isp_enable                   : 1;
		uint32_t bt_lite_enable                  : 1;
		uint32_t _rsv_14                         : 3;
		uint32_t hdr_enable                      : 1;
		uint32_t hw_auto_enable                  : 1;
		uint32_t hw_auto_iso                     : 2;
		uint32_t _rsv_21                         : 1;
		uint32_t fe_dma_share_enable             : 1;
		uint32_t fe2_dma_share_enable            : 1;
		uint32_t be_src_sel                      : 3;
		uint32_t yuv_edge_en                     : 1;
		uint32_t yuv_in_sel_mode                 : 2;
		uint32_t yuv_format                      : 1;
		uint32_t yuv420_replay_enable            : 1;
	} bits;
};

union reg_isp_top_sw_rst {
	uint32_t raw;
	struct {
		uint32_t isp_rst                         : 1;
		uint32_t csi0_rst                        : 1;
		uint32_t csi1_rst                        : 1;
		uint32_t csi_be_rst                      : 1;
		uint32_t csi2_rst                        : 1;
		uint32_t bdg0_lite_rst                   : 1;
		uint32_t _rsv_6                          : 1;
		uint32_t axi_rst                         : 1;
		uint32_t cmdq_rst                        : 1;
		uint32_t apb_rst                         : 1;
		uint32_t raw_rst                         : 1;
	} bits;
};

union reg_isp_top_blk_idle {
	uint32_t raw;
	struct {
		uint32_t fe0_blk_idle                    : 1;
		uint32_t fe1_blk_idle                    : 1;
		uint32_t fe2_blk_idle                    : 1;
		uint32_t be_blk_idle                     : 1;
		uint32_t raw_blk_idle                    : 1;
		uint32_t rgb_blk_idle                    : 1;
		uint32_t yuv_blk_idle                    : 1;
		uint32_t rdma0_idle                      : 1;
		uint32_t wdma0_idle                      : 1;
		uint32_t wdma1_idle                      : 1;
	} bits;
};

union reg_isp_top_blk_idle_enable {
	uint32_t raw;
	struct {
		uint32_t blk_idle_csi0_en                : 1;
		uint32_t blk_idle_csi1_en                : 1;
		uint32_t blk_idle_csi2_en                : 1;
		uint32_t blk_idle_bdg0_lite_en           : 1;
		uint32_t _rsv_4                          : 1;
		uint32_t blk_idle_be_en                  : 1;
		uint32_t blk_idle_post_en                : 1;
		uint32_t blk_idle_apb_en                 : 1;
		uint32_t blk_idle_axi_en                 : 1;
		uint32_t blk_idle_cmdq_en                : 1;
		uint32_t blk_idle_raw_en                 : 1;
		uint32_t blk_idle_rgb_en                 : 1;
		uint32_t blk_idle_yuv_en                 : 1;
	} bits;
};

union reg_isp_top_dbus0 {
	uint32_t raw;
	struct {
		uint32_t dbus0                           : 32;
	} bits;
};

union reg_isp_top_dbus1 {
	uint32_t raw;
	struct {
		uint32_t dbus1                           : 32;
	} bits;
};

union reg_isp_top_dbus2 {
	uint32_t raw;
	struct {
		uint32_t dbus2                           : 32;
	} bits;
};

union reg_isp_top_dbus3 {
	uint32_t raw;
	struct {
		uint32_t dbus3                           : 32;
	} bits;
};

union reg_isp_top_force_int {
	uint32_t raw;
	struct {
		uint32_t force_isp_int                   : 1;
		uint32_t force_isp_int_en                : 1;
	} bits;
};

union reg_isp_top_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy                           : 28;
		uint32_t dbus_sel                        : 4;
	} bits;
};

union reg_isp_top_dbus4 {
	uint32_t raw;
	struct {
		uint32_t dbus4                           : 32;
	} bits;
};

union reg_isp_top_ip_enable1 {
	uint32_t raw;
	struct {
		uint32_t raw_crop_l_enable               : 1;
		uint32_t raw_crop_s_enable               : 1;
		uint32_t raw_bnr_enable                  : 1;
		uint32_t raw_bnr_lite_enable             : 1;
		uint32_t raw_cfa_enable                  : 1;
		uint32_t raw_llsc_enable                 : 1;
		uint32_t raw_clsc_enable                 : 1;
		uint32_t raw_blc_0_enable                : 1;
		uint32_t raw_blc_1_enable                : 1;
		uint32_t raw_fusion_enable               : 1;
		uint32_t raw_map_curve_enable            : 1;
		uint32_t raw_ae_1_enable                 : 1;
		uint32_t raw_af_enable                   : 1;
		uint32_t raw_gms_enable                  : 1;
		uint32_t raw_dpc_enable                  : 1;
		uint32_t raw_drc_enable                  : 1;
		uint32_t local_blc_enable                : 1;
		uint32_t _rsv_17                         : 3;
		uint32_t pfr_enable                      : 1;
		uint32_t rgb_ccm_enable                  : 1;
		uint32_t rgb_gamma_enable                : 1;
		uint32_t rgb_dhz_enable                  : 1;
		uint32_t rgb_rgbdither_enable            : 1;
		uint32_t rgb_clut_enable                 : 1;
		uint32_t rgb_r2y4_enable                 : 1;
		uint32_t sram_ee_ext_enable              : 1;
		uint32_t sram_pfr_enable                 : 1;
		uint32_t ee_ext_enable                   : 1;
		uint32_t raw_ae_0_enable                 : 2;
	} bits;
};

union reg_isp_top_ip_enable2 {
	uint32_t raw;
	struct {
		uint32_t yuv_ee_f_enable                 : 1;
		uint32_t yuv_ee_b_enable                 : 1;
		uint32_t yuv_3dnr_enable                 : 1;
		uint32_t yuv_cnr_enable                  : 1;
		uint32_t yuv_postee_enable               : 1;
		uint32_t yuv_ycrop_enable                : 1;
		uint32_t yuv_uvcrop_enable               : 1;
		uint32_t yuv_ycurve_enable               : 1;
		uint32_t yuv_ca_lite_enable              : 1;
		uint32_t yuv_ca_enable                   : 1;
		uint32_t yuv_ldci_enable                 : 1;
		uint32_t resize_enable                   : 1;
		uint32_t hsv_cctrl_enable                : 1;
		uint32_t hsv_cadj_enable                 : 1;
	} bits;
};

union reg_isp_top_ip_enable3 {
	uint32_t raw;
	struct {
		uint32_t csi0_ae_l_enable                : 1;
		uint32_t csi0_ae_s_enable                : 1;
		uint32_t csi0_clsc_l_enable              : 1;
		uint32_t csi0_clsc_s_enable              : 1;
		uint32_t csi1_ae_l_enable                : 1;
		uint32_t csi1_ae_s_enable                : 1;
		uint32_t csi1_clsc_l_enable              : 1;
		uint32_t csi1_clsc_s_enable              : 1;
		uint32_t csi2_ae_l_enable                : 1;
		uint32_t csi2_ae_s_enable                : 1;
		uint32_t csi2_clsc_l_enable              : 1;
		uint32_t csi2_clsc_s_enable              : 1;
	} bits;
};

union reg_isp_top_cmdq_ctrl {
	uint32_t raw;
	struct {
		uint32_t cmdq_tsk_en                     : 8;
		uint32_t cmdq_flag_sel                   : 2;
		uint32_t cmdq_task_sel                   : 2;
	} bits;
};

union reg_isp_top_cmdq_trig {
	uint32_t raw;
	struct {
		uint32_t cmdq_tsk_trig                   : 8;
	} bits;
};

union reg_isp_top_trig_cnt {
	uint32_t raw;
	struct {
		uint32_t trig_str_cnt                    : 4;
		uint32_t vsync_delay                     : 7;
	} bits;
};

union reg_isp_top_svn_version {
	uint32_t raw;
	struct {
		uint32_t svn_revision                    : 32;
	} bits;
};

union reg_isp_top_timestamp {
	uint32_t raw;
	struct {
		uint32_t unix_timestamp                  : 32;
	} bits;
};

union reg_isp_top_sclie_enable {
	uint32_t raw;
	struct {
		uint32_t slice_enable_main_lexp          : 1;
		uint32_t slice_enable_main_sexp          : 1;
	} bits;
};

union reg_isp_top_w_slice_thresh_main {
	uint32_t raw;
	struct {
		uint32_t w_slice_thr_main_lexp           : 16;
		uint32_t w_slice_thr_main_sexp           : 16;
	} bits;
};

union reg_isp_top_r_slice_thresh_main {
	uint32_t raw;
	struct {
		uint32_t r_slice_thr_main_lexp           : 16;
		uint32_t r_slice_thr_main_sexp           : 16;
	} bits;
};

union reg_isp_top_vi_sel_frame_valid {
	uint32_t raw;
	struct {
		uint32_t vi_sel_frame_vld_le             : 1;
		uint32_t vi_sel_pq_vld_le                : 1;
		uint32_t vi_sel_frame_vld_se             : 1;
		uint32_t vi_sel_pq_vld_se                : 1;
	} bits;
};

union reg_isp_top_first_frame {
	uint32_t raw;
	struct {
		uint32_t first_frame_sw                  : 4;
		uint32_t first_frame_top                 : 4;
	} bits;
};

union reg_isp_top_int_event0_line_spliter {
	uint32_t raw;
	struct {
		uint32_t line_spliter_dma_done_fe0       : 4;
		uint32_t line_spliter_dma_done_fe1       : 4;
	} bits;
};

union reg_isp_top_int_event0_en_line_spliter {
	uint32_t raw;
	struct {
		uint32_t line_spliter_dma_done_enable_fe0: 4;
		uint32_t line_spliter_dma_done_enable_fe1: 4;
	} bits;
};

union reg_isp_top_blk_idle_1 {
	uint32_t raw;
	struct {
		uint32_t rdma1_idle                      : 1;
		uint32_t wdma2_idle                      : 1;
		uint32_t rdma2_idle                      : 1;
		uint32_t line_spliter_fe0_dma_idle       : 4;
		uint32_t line_spliter_fe1_dma_idle       : 4;
		uint32_t line_spliter_fe0_fifo_overflow_status: 1;
		uint32_t line_spliter_fe1_fifo_overflow_status: 1;
	} bits;
};

union reg_isp_top_apb_gating_en {
	uint32_t raw;
	struct {
		uint32_t fe0_pclk_gating_en              : 1;
		uint32_t fe1_pclk_gating_en              : 1;
		uint32_t fe2_pclk_gating_en              : 1;
		uint32_t wdma1_pclk_gating_en            : 1;
		uint32_t wdma2_pclk_gating_en            : 1;
		uint32_t wdma3_pclk_gating_en            : 1;
		uint32_t raw_pclk_gating_en              : 1;
		uint32_t raw_ext_pclk_gating_en          : 1;
		uint32_t rgb_pclk_gating_en              : 1;
		uint32_t yuv_pclk_gating_en              : 1;
		uint32_t rdma1_pclk_gating_en            : 1;
		uint32_t rdma2_pclk_gating_en            : 1;
		uint32_t rdma3_pclk_gating_en            : 1;
		uint32_t bt0_pclk_gating_en              : 1;
		uint32_t vi_sel_pclk_gating_en           : 1;
	} bits;
};

union reg_isp_top_dma_share_en {
	uint32_t raw;
	struct {
		uint32_t fe1_wdma_enable                 : 1;
		uint32_t fe2_wdma_enable                 : 1;
		uint32_t fe0_4channel_wdma_en            : 1;
	} bits;
};

union reg_isp_top_tile_mode_ctrl {
	uint32_t raw;
	struct {
		uint32_t tile_num                        : 3;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_wdma_core_shadow_rd_sel   {
	uint32_t raw;
	struct {
		uint32_t shadow_rd_sel                   : 1;
		uint32_t abort_mode                      : 1;
	} bits;
};

union reg_wdma_core_ip_disable {
	uint32_t raw;
	struct {
		uint32_t ip_disable                      : 32;
	} bits;
};

union reg_wdma_core_disable_seglen {
	uint32_t raw;
	struct {
		uint32_t seglen_disable                  : 32;
	} bits;
};

union reg_wdma_core_up_ring_base {
	uint32_t raw;
	struct {
		uint32_t up_ring_base                    : 32;
	} bits;
};

union reg_wdma_core_norm_status0 {
	uint32_t raw;
	struct {
		uint32_t abort_done                      : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t error_axi                       : 1;
		uint32_t error_dmi                       : 1;
		uint32_t slot_full                       : 1;
		uint32_t _rsv_7                          : 1;
		uint32_t error_id                        : 5;
		uint32_t _rsv_13                         : 3;
		uint32_t dma_version                     : 16;
	} bits;
};

union reg_wdma_core_norm_status1 {
	uint32_t raw;
	struct {
		uint32_t id_idle                         : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_en {
	uint32_t raw;
	struct {
		uint32_t ring_enable                     : 32;
	} bits;
};

union reg_wdma_core_norm_perf  {
	uint32_t raw;
	struct {
		uint32_t bwlwin                          : 10;
		uint32_t bwltxn                          : 6;
		uint32_t qoso_th                         : 4;
		uint32_t qoso_en                         : 1;
	} bits;
};

union reg_wdma_core_ring_patch_enable {
	uint32_t raw;
	struct {
		uint32_t ring_patch_enable               : 32;
	} bits;
};

union reg_wdma_core_set_ring_base {
	uint32_t raw;
	struct {
		uint32_t set_ring_base                   : 32;
	} bits;
};

union reg_wdma_core_ring_base_addr_l {
	uint32_t raw;
	struct {
		uint32_t ring_base_l                     : 32;
	} bits;
};

union reg_wdma_core_ring_base_addr_h {
	uint32_t raw;
	struct {
		uint32_t ring_base_h                     : 16;
	} bits;
};

union reg_wdma_core_ring_buffer_size0 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size0                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size1 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size1                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size2 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size2                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size3 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size3                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size4 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size4                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size5 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size5                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size6 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size6                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size7 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size7                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size8 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size8                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size9 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size9                      : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size10 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size10                     : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size11 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size11                     : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size12 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size12                     : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size13 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size13                     : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size14 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size14                     : 32;
	} bits;
};

union reg_wdma_core_ring_buffer_size15 {
	uint32_t raw;
	struct {
		uint32_t rbuf_size15                     : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts0 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr0                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts1 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr1                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts2 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr2                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts3 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr3                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts4 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr4                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts5 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr5                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts6 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr6                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts7 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr7                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts8 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr8                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts9 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr9                  : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts10 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr10                 : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts11 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr11                 : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts12 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr12                 : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts13 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr13                 : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts14 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr14                 : 32;
	} bits;
};

union reg_wdma_core_next_dma_addr_sts15 {
	uint32_t raw;
	struct {
		uint32_t next_dma_addr15                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low0 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low0                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low1 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low1                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low2 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low2                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low3 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low3                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low4 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low4                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low5 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low5                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low6 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low6                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low7 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low7                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low8 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low8                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low9 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low9                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low10 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low10                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low11 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low11                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low12 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low12                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low13 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low13                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low14 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low14                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_low15 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_low15                 : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up0 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up0                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up1 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up1                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up2 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up2                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up3 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up3                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up4 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up4                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up5 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up5                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up6 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up6                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up7 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up7                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up8 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up8                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up9 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up9                   : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up10 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up10                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up11 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up11                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up12 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up12                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up13 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up13                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up14 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up14                  : 32;
	} bits;
};

union reg_wdma_core_ring_addr_up15 {
	uint32_t raw;
	struct {
		uint32_t ring_addr_up15                  : 32;
	} bits;
};

union reg_wdma_core_ring_bdr_lmt_en {
	uint32_t raw;
	struct {
		uint32_t ring_bound_limit_en             : 16;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ldci_ldci_ctl {
	uint32_t raw;
	struct {
		uint32_t ldci_enable                     : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t dci_enable                      : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t ldci_luma_prot_en               : 1;
		uint32_t _rsv_9                          : 7;
		uint32_t bypass_pipectrl                 : 1;
		uint32_t _rsv_17                         : 7;
		uint32_t ldci_pipe_rst                   : 1;
		uint32_t _rsv_25                         : 3;
		uint32_t ldci_pipe_gclk_en               : 1;
	} bits;
};

union reg_ldci_ldci_reciprocal_0 {
	uint32_t raw;
	struct {
		uint32_t ldci_reciprocal_v               : 16;
		uint32_t ldci_reciprocal_h               : 16;
	} bits;
};

union reg_ldci_ldci_luma_prot_lut0 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_prot_lut_0            : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ldci_luma_prot_lut_1            : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_luma_prot_lut_2            : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ldci_luma_prot_lut_3            : 6;
	} bits;
};

union reg_ldci_ldci_luma_prot_lut1 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_prot_lut_4            : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ldci_luma_prot_lut_5            : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_luma_prot_lut_6            : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ldci_luma_prot_lut_7            : 6;
	} bits;
};

union reg_ldci_ldci_luma_prot_lut2 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_prot_lut_8            : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ldci_luma_prot_lut_9            : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_luma_prot_lut_10           : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ldci_luma_prot_lut_11           : 6;
	} bits;
};

union reg_ldci_ldci_luma_prot_lut3 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_prot_lut_12           : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ldci_luma_prot_lut_13           : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_luma_prot_lut_14           : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ldci_luma_prot_lut_15           : 6;
	} bits;
};

union reg_ldci_ldci_luma_prot_lut4 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_prot_lut_16           : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ldci_luma_prot_cw               : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_luma_prot_bw               : 4;
		uint32_t ldci_blk_num_v_blkmean          : 6;
		uint32_t ldci_blk_num_v_fullimage        : 6;
	} bits;
};

union reg_ldci_ldci_blk_num {
	uint32_t raw;
	struct {
		uint32_t ldci_blk_num_h                  : 6;
		uint32_t _rsv_6                          : 2;
		uint32_t ldci_blk_num_v                  : 6;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_blk_num_h_blkmean          : 6;
		uint32_t _rsv_22                         : 2;
		uint32_t ldci_blk_num_h_fullimage        : 8;
	} bits;
};

union reg_ldci_ldci_blk_size {
	uint32_t raw;
	struct {
		uint32_t ldci_blk_width                  : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t ldci_blk_height                 : 12;
	} bits;
};

union reg_ldci_ldci_reciprocal_1 {
	uint32_t raw;
	struct {
		uint32_t ldci_reciprocal                 : 27;
	} bits;
};

union reg_ldci_ldci_tile_mode_downward_restrict {
	uint32_t raw;
	struct {
		uint32_t ldci_up_no_padding_blk          : 2;
		uint32_t _rsv_2                          : 14;
		uint32_t ldci_starting_axis_y            : 14;
	} bits;
};

union reg_ldci_ldci_luma_gain_lut0 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_gain_lut_0            : 8;
		uint32_t ldci_luma_gain_lut_1            : 8;
		uint32_t ldci_luma_gain_lut_2            : 8;
		uint32_t ldci_luma_gain_lut_3            : 8;
	} bits;
};

union reg_ldci_ldci_luma_gain_lut1 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_gain_lut_4            : 8;
		uint32_t ldci_luma_gain_lut_5            : 8;
		uint32_t ldci_luma_gain_lut_6            : 8;
		uint32_t ldci_luma_gain_lut_7            : 8;
	} bits;
};

union reg_ldci_ldci_luma_gain_lut2 {
	uint32_t raw;
	struct {
		uint32_t ldci_luma_gain_lut_8            : 8;
	} bits;
};

union reg_ldci_ldci_thr {
	uint32_t raw;
	struct {
		uint32_t ldci_threshold1                 : 8;
	} bits;
};

union reg_ldci_ldci_diff_gain_lut_l0 {
	uint32_t raw;
	struct {
		uint32_t ldci_diff_gain_lut_l_0          : 8;
		uint32_t ldci_diff_gain_lut_l_1          : 8;
		uint32_t ldci_diff_gain_lut_l_2          : 8;
		uint32_t ldci_diff_gain_lut_l_3          : 8;
	} bits;
};

union reg_ldci_ldci_diff_gain_lut_l1 {
	uint32_t raw;
	struct {
		uint32_t ldci_diff_gain_lut_l_4          : 8;
	} bits;
};

union reg_ldci_ldci_diff_gain_lut_r0 {
	uint32_t raw;
	struct {
		uint32_t ldci_diff_gain_lut_r_0          : 8;
		uint32_t ldci_diff_gain_lut_r_1          : 8;
		uint32_t ldci_diff_gain_lut_r_2          : 8;
		uint32_t ldci_diff_gain_lut_r_3          : 8;
	} bits;
};

union reg_ldci_ldci_diff_gain_lut_r1 {
	uint32_t raw;
	struct {
		uint32_t ldci_diff_gain_lut_r_4          : 8;
	} bits;
};

union reg_ldci_ldci_roi_ctl {
	uint32_t raw;
	struct {
		uint32_t dci_histsample_step             : 5;
		uint32_t _rsv_5                          : 3;
		uint32_t dci_roi_enable                  : 1;
		uint32_t _rsv_9                          : 7;
		uint32_t dci_roi_en_one_tile_off         : 1;
	} bits;
};

union reg_ldci_ldci_roi_axis_0 {
	uint32_t raw;
	struct {
		uint32_t dci_roi_start_x                 : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t dci_roi_start_y                 : 13;
	} bits;
};

union reg_ldci_ldci_roi_axis_1 {
	uint32_t raw;
	struct {
		uint32_t dci_roi_width                   : 13;
		uint32_t _rsv_13                         : 3;
		uint32_t dci_roi_height                  : 13;
	} bits;
};

union reg_ldci_ldci_hw_ctl {
	uint32_t raw;
	struct {
		uint32_t ldci_force_ck_en                : 1;
		uint32_t _rsv_1                          : 7;
		uint32_t ldci_shdw_sel                   : 1;
		uint32_t _rsv_9                          : 7;
		uint32_t dci_1st_pix_step                : 5;
	} bits;
};

union reg_ldci_ldci_dma_stat {
	uint32_t raw;
	struct {
		uint32_t ldci_lmap_rdma_idle             : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t ldci_lmap_wdma_idle             : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t ldci_hist_wdma_idle             : 1;
	} bits;
};

union reg_ldci_ldci_crop_width {
	uint32_t raw;
	struct {
		uint32_t ldci_crop_w_str                 : 16;
		uint32_t ldci_crop_w_end                 : 16;
	} bits;
};

union reg_ldci_ldci_crop_height {
	uint32_t raw;
	struct {
		uint32_t ldci_crop_h_str                 : 16;
		uint32_t ldci_crop_h_end                 : 16;
	} bits;
};

union reg_ldci_ldci_crop_enable {
	uint32_t raw;
	struct {
		uint32_t ldci_crop_enable                : 1;
	} bits;
};

union reg_ldci_ldci_lmap_wdma_base_h {
	uint32_t raw;
	struct {
		uint32_t ldci_lmap_wdma_baseh            : 32;
	} bits;
};

union reg_ldci_ldci_lmap_wdma_base_l {
	uint32_t raw;
	struct {
		uint32_t ldci_lmap_wdma_basel            : 32;
	} bits;
};

union reg_ldci_ldci_hist_wdma_base_h {
	uint32_t raw;
	struct {
		uint32_t ldci_hist_wdma_baseh            : 32;
	} bits;
};

union reg_ldci_ldci_hist_wdma_base_l {
	uint32_t raw;
	struct {
		uint32_t ldci_hist_wdma_basel            : 32;
	} bits;
};

union reg_ldci_ldci_lmap_seglen {
	uint32_t raw;
	struct {
		uint32_t ldci_lmap_wdma_seglen           : 24;
	} bits;
};

union reg_ldci_ldci_lmap_stride {
	uint32_t raw;
	struct {
		uint32_t ldci_lmap_wdma_stride           : 24;
	} bits;
};

union reg_ldci_ldci_lmap_segnum {
	uint32_t raw;
	struct {
		uint32_t ldci_lmap_wdma_segnum           : 14;
	} bits;
};

union reg_ldci_ldci_tile_mode_padding {
	uint32_t raw;
	struct {
		uint32_t ldci_tile_vir_width_lft         : 13;
		uint32_t ldci_tile_vir_width_rgt         : 13;
		uint32_t ldci_left_padding_blk           : 2;
		uint32_t ldci_right_padding_blk          : 2;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_ldci_map_lut_ldci_map_ctl {
	uint32_t raw;
	struct {
		uint32_t shdw_sel                        : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t map_en                          : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t map_prog_hdk_dis                : 1;
		uint32_t _rsv_9                          : 3;
		uint32_t ck_enable                       : 1;
		uint32_t _rsv_13                         : 3;
		uint32_t lut_prog_en                     : 1;
	} bits;
};

union reg_ldci_map_lut_ldci_rw_ctl {
	uint32_t raw;
	struct {
		uint32_t lut_wsel                        : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t lut_rsel                        : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t lut_w1t                         : 1;
		uint32_t _rsv_9                          : 3;
		uint32_t lut_st_w1t                      : 1;
		uint32_t _rsv_13                         : 3;
		uint32_t lut_wdata                       : 8;
		uint32_t lut_waddr                       : 8;
	} bits;
};

union reg_ldci_map_lut_ldci_map_sw_ctl {
	uint32_t raw;
	struct {
		uint32_t sw_lut_r_w1t                    : 1;
		uint32_t _rsv_1                          : 7;
		uint32_t sw_lut_raddr                    : 8;
		uint32_t sw_lut_rsel                     : 1;
		uint32_t _rsv_17                         : 7;
		uint32_t sw_lut_rdata                    : 8;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_matf_0 {
	uint32_t raw;
	struct {
		uint32_t first_frame_reset               : 1;
		uint32_t dma_crop_enable                 : 1;
		uint32_t force_mono_enable               : 1;
		uint32_t debug_status_en                 : 1;
		uint32_t dma_enable                      : 6;
		uint32_t bypass                          : 1;
		uint32_t shdw_read_sel                   : 1;
		uint32_t hw_auto_cg_en                   : 1;
		uint32_t guard_cnt                       : 8;
		uint32_t tile_num                        : 4;
		uint32_t tile_cnt_reset                  : 1;
	} bits;
};

union reg_matf_1 {
	uint32_t raw;
	struct {
		uint32_t tnr_enable                      : 1;
		uint32_t tnr_ynr_enable                  : 1;
		uint32_t tnr_cnr_enable                  : 1;
		uint32_t tnr_motion_downsample_threshold_y_low: 4;
		uint32_t tnr_motion_downsample_threshold_y_high: 4;
		uint32_t tnr_diff_blur_strength_y        : 2;
		uint32_t tnr_ynr_2d_center_weight_zero_enable: 1;
		uint32_t tnr_ynr_3d_center_weight_zero_enable: 1;
		uint32_t tnr_ynr_small_vibration_suppression_enable: 1;
		uint32_t tnr_ynr_residual_threshold      : 4;
		uint32_t tnr_cnr_residual_threshold      : 4;
		uint32_t tnr_debug_mode                  : 2;
	} bits;
};

union reg_matf_2 {
	uint32_t raw;
	struct {
		uint32_t tnr_ynr_strength_2d             : 8;
		uint32_t tnr_ynr_strength_3d             : 8;
		uint32_t tnr_cnr_strength_2d             : 8;
		uint32_t tnr_cnr_strength_3d             : 8;
	} bits;
};

union reg_matf_3 {
	uint32_t raw;
	struct {
		uint32_t tnr_motion_threshold_y_low      : 6;
		uint32_t tnr_motion_threshold_y_high     : 6;
		uint32_t tnr_motion_threshold_c_low      : 6;
		uint32_t tnr_motion_threshold_c_high     : 6;
		uint32_t mono_value                      : 8;
	} bits;
};

union reg_matf_4 {
	uint32_t raw;
	struct {
		uint32_t tnr_ynr_thr_2d_lut_0            : 7;
		uint32_t _rsv_7                          : 1;
		uint32_t tnr_ynr_thr_2d_lut_1            : 7;
		uint32_t _rsv_15                         : 1;
		uint32_t tnr_ynr_thr_2d_lut_2            : 7;
		uint32_t _rsv_23                         : 1;
		uint32_t tnr_ynr_thr_2d_lut_3            : 7;
	} bits;
};

union reg_matf_5 {
	uint32_t raw;
	struct {
		uint32_t tnr_ynr_thr_3d_lut0_0           : 7;
		uint32_t _rsv_7                          : 1;
		uint32_t tnr_ynr_thr_3d_lut0_1           : 7;
		uint32_t _rsv_15                         : 1;
		uint32_t tnr_ynr_thr_3d_lut0_2           : 7;
		uint32_t _rsv_23                         : 1;
		uint32_t tnr_ynr_thr_3d_lut0_3           : 7;
	} bits;
};

union reg_matf_6 {
	uint32_t raw;
	struct {
		uint32_t tnr_ynr_thr_3d_lut1_0           : 7;
		uint32_t tnr_ynr_thr_3d_lut1_1           : 7;
		uint32_t tnr_ynr_thr_3d_lut1_2           : 7;
		uint32_t tnr_ynr_thr_3d_lut1_3           : 7;
	} bits;
};

union reg_matf_7 {
	uint32_t raw;
	struct {
		uint32_t tnr_cnr_thr_2d_lut_0            : 7;
		uint32_t tnr_cnr_thr_2d_lut_1            : 7;
		uint32_t tnr_cnr_thr_2d_lut_2            : 7;
		uint32_t tnr_cnr_thr_2d_lut_3            : 7;
	} bits;
};

union reg_matf_8 {
	uint32_t raw;
	struct {
		uint32_t tnr_cnr_thr_3d_lut_0            : 7;
		uint32_t tnr_cnr_thr_3d_lut_1            : 7;
		uint32_t tnr_cnr_thr_3d_lut_2            : 7;
		uint32_t tnr_cnr_thr_3d_lut_3            : 7;
	} bits;
};

union reg_matf_9 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_base_0        : 14;
		uint32_t tnr_noise_model_y_base_1        : 14;
	} bits;
};

union reg_matf_10 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_base_2        : 14;
		uint32_t tnr_noise_model_y_base_3        : 14;
	} bits;
};

union reg_matf_11 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_base_4        : 14;
		uint32_t tnr_noise_model_y_base_5        : 14;
	} bits;
};

union reg_matf_12 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_base_6        : 14;
		uint32_t tnr_noise_model_y_base_7        : 14;
	} bits;
};

union reg_matf_13 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_a_0           : 14;
		uint32_t tnr_noise_model_y_a_1           : 14;
	} bits;
};

union reg_matf_14 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_a_2           : 14;
		uint32_t tnr_noise_model_y_a_3           : 14;
	} bits;
};

union reg_matf_15 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_a_4           : 14;
		uint32_t tnr_noise_model_y_a_5           : 14;
	} bits;
};

union reg_matf_16 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_a_6           : 14;
		uint32_t tnr_noise_model_y_a_7           : 14;
	} bits;
};

union reg_matf_17 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_b_0           : 14;
		uint32_t tnr_noise_model_y_b_1           : 14;
	} bits;
};

union reg_matf_18 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_b_2           : 14;
		uint32_t tnr_noise_model_y_b_3           : 14;
	} bits;
};

union reg_matf_19 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_b_4           : 14;
		uint32_t tnr_noise_model_y_b_5           : 14;
	} bits;
};

union reg_matf_20 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_b_6           : 14;
		uint32_t tnr_noise_model_y_b_7           : 14;
	} bits;
};

union reg_matf_21 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_std_0         : 14;
		uint32_t tnr_noise_model_y_std_1         : 14;
	} bits;
};

union reg_matf_22 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_std_2         : 14;
		uint32_t tnr_noise_model_y_std_3         : 14;
	} bits;
};

union reg_matf_23 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_std_4         : 14;
		uint32_t tnr_noise_model_y_std_5         : 14;
	} bits;
};

union reg_matf_24 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_y_std_6         : 14;
		uint32_t tnr_noise_model_y_std_7         : 14;
	} bits;
};

union reg_matf_25 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_mean_0        : 13;
		uint32_t tnr_noise_model_u_mean_1        : 13;
	} bits;
};

union reg_matf_26 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_mean_2        : 13;
		uint32_t tnr_noise_model_u_mean_3        : 13;
	} bits;
};

union reg_matf_27 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_mean_4        : 13;
		uint32_t tnr_noise_model_u_mean_5        : 13;
	} bits;
};

union reg_matf_28 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_mean_6        : 13;
		uint32_t tnr_noise_model_u_mean_7        : 13;
	} bits;
};

union reg_matf_29 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_std_0         : 13;
		uint32_t tnr_noise_model_u_std_1         : 13;
	} bits;
};

union reg_matf_30 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_std_2         : 13;
		uint32_t tnr_noise_model_u_std_3         : 13;
	} bits;
};

union reg_matf_31 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_std_4         : 13;
		uint32_t tnr_noise_model_u_std_5         : 13;
	} bits;
};

union reg_matf_32 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_u_std_6         : 13;
		uint32_t tnr_noise_model_u_std_7         : 13;
	} bits;
};

union reg_matf_33 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_mean_0        : 13;
		uint32_t tnr_noise_model_v_mean_1        : 13;
	} bits;
};

union reg_matf_34 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_mean_2        : 13;
		uint32_t tnr_noise_model_v_mean_3        : 13;
	} bits;
};

union reg_matf_35 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_mean_4        : 13;
		uint32_t tnr_noise_model_v_mean_5        : 13;
	} bits;
};

union reg_matf_36 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_mean_6        : 13;
		uint32_t tnr_noise_model_v_mean_7        : 13;
	} bits;
};

union reg_matf_37 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_std_0         : 13;
		uint32_t tnr_noise_model_v_std_1         : 13;
	} bits;
};

union reg_matf_38 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_std_2         : 13;
		uint32_t tnr_noise_model_v_std_3         : 13;
	} bits;
};

union reg_matf_39 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_std_4         : 13;
		uint32_t tnr_noise_model_v_std_5         : 13;
	} bits;
};

union reg_matf_40 {
	uint32_t raw;
	struct {
		uint32_t tnr_noise_model_v_std_6         : 13;
		uint32_t tnr_noise_model_v_std_7         : 13;
		uint32_t tnr_td_weight                   : 5;
	} bits;
};

union reg_matf_41 {
	uint32_t raw;
	struct {
		uint32_t tnr_ynr_merge_enable            : 1;
		uint32_t tnr_cnr_merge_enable            : 1;
		uint32_t tnr_ynr_prev_w                  : 5;
		uint32_t tnr_cnr_prev_w                  : 5;
		uint32_t tnr_ynr_merge_edge_str1         : 3;
		uint32_t tnr_cnr_merge_edge_str1         : 3;
		uint32_t tnr_ynr_merge_edge_str2         : 3;
		uint32_t tnr_cnr_merge_edge_str2         : 3;
		uint32_t tnr_ynr_merge_edge_t1           : 4;
		uint32_t tnr_ynr_merge_edge_t2           : 4;
	} bits;
};

union reg_matf_42 {
	uint32_t raw;
	struct {
		uint32_t tnr_cnr_merge_edge_t1           : 4;
		uint32_t tnr_cnr_merge_edge_t2           : 4;
		uint32_t tnr_ynr_static_2d_t1            : 4;
		uint32_t tnr_cnr_static_2d_t1            : 4;
		uint32_t tnr_ynr_static_2d_t2            : 4;
		uint32_t tnr_cnr_static_2d_t2            : 4;
		uint32_t tnr_ynr_static_3d_w1            : 6;
	} bits;
};

union reg_matf_43 {
	uint32_t raw;
	struct {
		uint32_t tnr_cnr_static_3d_w1            : 6;
		uint32_t tnr_ynr_static_3d_w2            : 6;
		uint32_t tnr_cnr_static_3d_w2            : 6;
		uint32_t tnr_ynr_static_3d_w3            : 6;
		uint32_t tnr_cnr_static_3d_w3            : 6;
		uint32_t tnr_ynr_static_2d_enable        : 1;
		uint32_t tnr_cnr_static_2d_enable        : 1;
	} bits;
};

union reg_matf_44 {
	uint32_t raw;
	struct {
		uint32_t tnr_ynr_hedge_2d_th1            : 8;
		uint32_t tnr_ynr_hedge_2d_th2            : 8;
		uint32_t tnr_ynr_hedge_2d_penalty1       : 8;
		uint32_t tnr_ynr_hedge_2d_penalty2       : 8;
	} bits;
};

union reg_matf_45 {
	uint32_t raw;
	struct {
		uint32_t drop_mode_write                 : 1;
		uint32_t chroma_off_for_fbcd             : 1;
		uint32_t guard_width                     : 14;
		uint32_t guard_height                    : 14;
	} bits;
};

union reg_matf_46 {
	uint32_t raw;
	struct {
		uint32_t tile_cfg_sw                     : 1;
		uint32_t sw_tile_height                  : 14;
	} bits;
};

union reg_matf_47 {
	uint32_t raw;
	struct {
		uint32_t sw_y_wdma_crop_w_str            : 14;
		uint32_t sw_y_wdma_crop_w_end            : 14;
	} bits;
};

union reg_matf_48 {
	uint32_t raw;
	struct {
		uint32_t sw_y_wdma_crop_h_str            : 14;
		uint32_t sw_y_wdma_crop_h_end            : 14;
	} bits;
};

union reg_matf_49 {
	uint32_t raw;
	struct {
		uint32_t sw_uv_wdma_crop_w_str           : 14;
		uint32_t sw_uv_wdma_crop_w_end           : 14;
	} bits;
};

union reg_matf_50 {
	uint32_t raw;
	struct {
		uint32_t sw_uv_wdma_crop_h_str           : 14;
		uint32_t sw_uv_wdma_crop_h_end           : 14;
	} bits;
};

union reg_matf_51 {
	uint32_t raw;
	struct {
		uint32_t sw_mo_wdma_crop_w_str           : 14;
		uint32_t sw_mo_wdma_crop_w_end           : 14;
	} bits;
};

union reg_matf_52 {
	uint32_t raw;
	struct {
		uint32_t sw_mo_wdma_crop_h_str           : 14;
		uint32_t sw_mo_wdma_crop_h_end           : 14;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_pre_raw_fe_pre_raw_ctrl {
	uint32_t raw;
	struct {
		uint32_t bayer_type_le                   : 4;
		uint32_t bayer_type_se                   : 4;
		uint32_t _rsv_8                          : 10;
		uint32_t up_pq_en                        : 1;
		uint32_t _rsv_19                         : 12;
		uint32_t shdw_read_sel                   : 1;
	} bits;
};

union reg_pre_raw_fe_pre_raw_frame_size {
	uint32_t raw;
	struct {
		uint32_t frame_widthm1                   : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t frame_heightm1                  : 14;
	} bits;
};

union reg_pre_raw_fe_pre_raw_post_no_rspd_cyc {
	uint32_t raw;
	struct {
		uint32_t post_no_rspd_cyc                : 32;
	} bits;
};

union reg_pre_raw_fe_pre_raw_frame_vld {
	uint32_t raw;
	struct {
		uint32_t fe_frame_vld_ch0                : 1;
		uint32_t fe_frame_vld_ch1                : 1;
		uint32_t fe_frame_vld_ch2                : 1;
		uint32_t fe_frame_vld_ch3                : 1;
		uint32_t fe_pq_vld_ch0                   : 1;
		uint32_t fe_pq_vld_ch1                   : 1;
		uint32_t fe_pq_vld_ch2                   : 1;
		uint32_t fe_pq_vld_ch3                   : 1;
		uint32_t _rsv_8                          : 8;
		uint32_t post_raw_idle                   : 1;
	} bits;
};

union reg_pre_raw_fe_pre_raw_debug_state {
	uint32_t raw;
	struct {
		uint32_t pre_raw_fe_idle                 : 32;
	} bits;
};

union reg_pre_raw_fe_pre_raw_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy_rw                        : 16;
		uint32_t dummy_ro                        : 16;
	} bits;
};

union reg_pre_raw_fe_pre_raw_debug_info {
	uint32_t raw;
	struct {
		uint32_t ip_frame_done_sts               : 32;
	} bits;
};

union reg_pre_raw_fe_fe_idle_info {
	uint32_t raw;
	struct {
		uint32_t ip_dma_idle                     : 32;
	} bits;
};

union reg_pre_raw_fe_fe_check_sum {
	uint32_t raw;
	struct {
		uint32_t lexp_chksum_enable              : 1;
		uint32_t sexp_chksum_enable              : 1;
	} bits;
};

union reg_pre_raw_fe_fe_check_sum_value {
	uint32_t raw;
	struct {
		uint32_t lexp_chksum_value               : 8;
		uint32_t _rsv_8                          : 8;
		uint32_t sexp_chksum_value               : 8;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_pre_raw_vi_sel_pre_raw_vi_sel_0 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_reset                 : 1;
		uint32_t ring_buff_monitor_en            : 1;
		uint32_t dma_ld_dpcm_mode                : 3;
		uint32_t csi_in_format                   : 1;
		uint32_t yuv_swap_en                     : 1;
		uint32_t dpcm_tile_mode_en               : 1;
		uint32_t _rsv_8                          : 8;
		uint32_t dpcm_rx_xstr                    : 13;
		uint32_t dpcm_bypass                     : 1;
		uint32_t fake_pix_bypass                 : 1;
		uint32_t tile_number                     : 1;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_1 {
	uint32_t raw;
	struct {
		uint32_t frame_widthm1                   : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t frame_heightm1                  : 14;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_2 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_threshold_0           : 16;
		uint32_t ring_buff_threshold_1           : 16;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_3 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_threshold_2           : 16;
		uint32_t ring_buff_threshold_3           : 16;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_4 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_above_th_0            : 32;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_5 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_above_th_1            : 32;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_6 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_above_th_2            : 32;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_7 {
	uint32_t raw;
	struct {
		uint32_t ring_buff_above_th_3            : 32;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_8 {
	uint32_t raw;
	struct {
		uint32_t ip_dma_idle                     : 32;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_9 {
	uint32_t raw;
	struct {
		uint32_t crop_enable_le                  : 1;
		uint32_t crop_enable_se                  : 1;
		uint32_t crop_enable_yuv                 : 1;
		uint32_t _rsv_3                          : 13;
		uint32_t frame_widthm1_dpcm              : 14;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_10 {
	uint32_t raw;
	struct {
		uint32_t vi_sel_shadow_sel               : 1;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_11 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_transform_en             : 1;
		uint32_t bayer_type                      : 2;
		uint32_t bypass_le                       : 1;
		uint32_t bypass_se                       : 1;
		uint32_t hw_auto_cg_en_le                : 1;
		uint32_t hw_auto_cg_en_se                : 1;
		uint32_t in_format_le                    : 2;
		uint32_t in_format_se                    : 2;
		uint32_t round_mode_le                   : 3;
		uint32_t round_mode_se                   : 3;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_12 {
	uint32_t raw;
	struct {
		uint32_t guard_cnt_le                    : 8;
		uint32_t guard_cnt_se                    : 8;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_13 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_le          : 32;
	} bits;
};

union reg_pre_raw_vi_sel_pre_raw_vi_sel_14 {
	uint32_t raw;
	struct {
		uint32_t ai_isp_debug_status_se          : 32;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_raw_top0_raw_top_read_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel_2x                : 1;
	} bits;
};

union reg_raw_top0_chk_sum_en {
	uint32_t raw;
	struct {
		uint32_t up_pq_en_2x                     : 1;
	} bits;
};

union reg_raw_top0_raw_2 {
	uint32_t raw;
	struct {
		uint32_t img_widthm_1_2x                 : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t img_heightm_1_2x                : 14;
	} bits;
};

union reg_raw_top0_raw_3 {
	uint32_t raw;
	struct {
		uint32_t img_widthm_0                    : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t img_heightm_0                   : 14;
	} bits;
};

union reg_raw_top0_raw_bayer_type_topleft {
	uint32_t raw;
	struct {
		uint32_t bayer_type_precrop              : 2;
		uint32_t bayer_type_2x                   : 2;
	} bits;
};

union reg_raw_top0_pass_sel {
	uint32_t raw;
	struct {
		uint32_t fifo_reverse_2x                 : 1;
		uint32_t pass_sel                        : 1;
		uint32_t pass_cnt_m1                     : 8;
		uint32_t pass_sel_bnr                    : 1;
		uint32_t pass_cnt_m1_bnr                 : 8;
	} bits;
};

union reg_raw_top0_ip_cfg_gclk_en {
	uint32_t raw;
	struct {
		uint32_t cfg_gclk_en_clsc                : 1;
	} bits;
};

union reg_raw_top0_ip_bypass {
	uint32_t raw;
	struct {
		uint32_t bypass_se_bnr                   : 1;
		uint32_t _rsv_1                          : 2;
		uint32_t bypass_clsc_le                  : 1;
		uint32_t bypass_clsc_se                  : 1;
	} bits;
};

union reg_raw_top0_pg_cfg0 {
	uint32_t raw;
	struct {
		uint32_t pg_enable                       : 1;
		uint32_t curser_en                       : 1;
		uint32_t x_curser                        : 14;
		uint32_t y_curser                        : 14;
	} bits;
};

union reg_raw_top0_pg_cfg1 {
	uint32_t raw;
	struct {
		uint32_t curser_value                    : 16;
	} bits;
};

union reg_raw_top0_clsc_ctrl {
	uint32_t raw;
	struct {
		uint32_t lsc_starting_blk                : 7;
		uint32_t _rsv_7                          : 9;
		uint32_t lsc_ending_blk                  : 7;
		uint32_t sw_clsc_up_reg_1t               : 1;
		uint32_t gain_dma_mode_en                : 1;
		uint32_t sw_dma_trig_str_1t              : 1;
	} bits;
};

union reg_raw_top0_clsc_status {
	uint32_t raw;
	struct {
		uint32_t raw_top_clsc_rdma_prefetch_status: 1;
	} bits;
};

union reg_raw_top0_ip_debug_ctrl {
	uint32_t raw;
	struct {
		uint32_t debug_bus_sel_2x                : 5;
		uint32_t max_handshake_num_2x            : 16;
		uint32_t valid_int_en_2x                 : 1;
		uint32_t ready_int_en_2x                 : 1;
		uint32_t latency_cnt_clr_2x              : 1;
		uint32_t valid_int_clr_2x                : 1;
		uint32_t ready_int_clr_2x                : 1;
	} bits;
};

union reg_raw_top0_ip_debug_status1 {
	uint32_t raw;
	struct {
		uint32_t valid_latency_cnt_2x            : 16;
		uint32_t ready_latency_cnt_2x            : 16;
	} bits;
};

union reg_raw_top0_ip_debug_status2 {
	uint32_t raw;
	struct {
		uint32_t valid_int_out_2x                : 1;
		uint32_t ready_int_out_2x                : 1;
	} bits;
};

union reg_raw_top0_blc_v2_ctrl0 {
	uint32_t raw;
	struct {
		uint32_t ob_enable                       : 1;
		uint32_t lbc_enable                      : 1;
		uint32_t comp_level                      : 8;
		uint32_t blc_hw_auto_cg_en               : 1;
	} bits;
};

union reg_raw_top0_blc_v2_ctrl1 {
	uint32_t raw;
	struct {
		uint32_t ob_r                            : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t ob_gb                           : 12;
	} bits;
};

union reg_raw_top0_blc_v2_ctrl2 {
	uint32_t raw;
	struct {
		uint32_t ob_gr                           : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t ob_b                            : 12;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_raw_top1_raw_top_read_sel {
	uint32_t raw;
	struct {
		uint32_t shdw_read_sel_1x                : 1;
	} bits;
};

union reg_raw_top1_chk_sum_en {
	uint32_t raw;
	struct {
		uint32_t up_pq_en_1x                     : 1;
		uint32_t _rsv_1                          : 15;
		uint32_t chk_sum_en                      : 1;
	} bits;
};

union reg_raw_top1_raw_2 {
	uint32_t raw;
	struct {
		uint32_t img_widthm_1_1x                 : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t img_heightm_1_1x                : 14;
	} bits;
};

union reg_raw_top1_raw_4 {
	uint32_t raw;
	struct {
		uint32_t yuv_path                        : 1;
		uint32_t frame_done_sel_tail0_all1       : 1;
	} bits;
};

union reg_raw_top1_raw_top_status {
	uint32_t raw;
	struct {
		uint32_t raw_top_status                  : 32;
	} bits;
};

union reg_raw_top1_raw_top_debug {
	uint32_t raw;
	struct {
		uint32_t raw_top_debug                   : 32;
	} bits;
};

union reg_raw_top1_raw_bayer_type {
	uint32_t raw;
	struct {
		uint32_t bayer_type_1x                   : 2;
	} bits;
};

union reg_raw_top1_fifo_reverse {
	uint32_t raw;
	struct {
		uint32_t fifo_reverse_1x                 : 1;
	} bits;
};

union reg_raw_top1_tile_crop {
	uint32_t raw;
	struct {
		uint32_t tile_crop_enable                : 1;
	} bits;
};

union reg_raw_top1_raw_top_dma_idle {
	uint32_t raw;
	struct {
		uint32_t raw_top_dma_idle                : 32;
	} bits;
};

union reg_raw_top1_raw_top_checksum {
	uint32_t raw;
	struct {
		uint32_t raw_top_checksum                : 32;
	} bits;
};

union reg_raw_top1_ip_cfg_gclk_en {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 1;
		uint32_t cfg_gclk_en_llsc                : 1;
		uint32_t cfg_gclk_en_drc                 : 1;
	} bits;
};

union reg_raw_top1_ip_bypass {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 1;
		uint32_t bypass_map_curve                : 1;
		uint32_t bypass_llsc                     : 1;
	} bits;
};

union reg_raw_top1_af_blc_cfg0 {
	uint32_t raw;
	struct {
		uint32_t blc_offset_b                    : 12;
		uint32_t blc_offset_gb                   : 12;
	} bits;
};

union reg_raw_top1_af_blc_cfg1 {
	uint32_t raw;
	struct {
		uint32_t blc_offset_gr                   : 12;
		uint32_t blc_offset_r                    : 12;
	} bits;
};

union reg_raw_top1_af_blc_cfg2 {
	uint32_t raw;
	struct {
		uint32_t blc_gain_b                      : 16;
		uint32_t blc_gain_gb                     : 16;
	} bits;
};

union reg_raw_top1_af_blc_cfg3 {
	uint32_t raw;
	struct {
		uint32_t blc_gain_gr                     : 16;
		uint32_t blc_gain_r                      : 16;
	} bits;
};

union reg_raw_top1_af_blc_cfg4 {
	uint32_t raw;
	struct {
		uint32_t blc_enable                      : 1;
	} bits;
};

union reg_raw_top1_raw_crop {
	uint32_t raw;
	struct {
		uint32_t img_widthm_1_1x_crop            : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t img_heightm_1_1x_crop           : 14;
	} bits;
};

union reg_raw_top1_full_img_size {
	uint32_t raw;
	struct {
		uint32_t full_img_widthm_1_1x            : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t full_img_heightm_1_1x           : 14;
	} bits;
};

union reg_raw_top1_raw_top_lsc_tile_mode_ctrl {
	uint32_t raw;
	struct {
		uint32_t llsc_tile_mode_en_top           : 1;
		uint32_t llsc_tile_num                   : 2;
		uint32_t llsc_tile_img_str               : 13;
		uint32_t llsc_tile_img_end               : 13;
	} bits;
};

union reg_raw_top1_ip_debug_ctrl {
	uint32_t raw;
	struct {
		uint32_t debug_bus_sel_1x                : 5;
		uint32_t max_handshake_num_1x            : 16;
		uint32_t valid_int_en_1x                 : 1;
		uint32_t ready_int_en_1x                 : 1;
		uint32_t latency_cnt_clr_1x              : 1;
		uint32_t valid_int_clr_1x                : 1;
		uint32_t ready_int_clr_1x                : 1;
	} bits;
};

union reg_raw_top1_ip_debug_status1 {
	uint32_t raw;
	struct {
		uint32_t valid_latency_cnt_1x            : 16;
		uint32_t ready_latency_cnt_1x            : 16;
	} bits;
};

union reg_raw_top1_ip_debug_status2 {
	uint32_t raw;
	struct {
		uint32_t valid_int_out_1x                : 1;
		uint32_t ready_int_out_1x                : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_rgb_dither_rgb_dither {
	uint32_t raw;
	struct {
		uint32_t rgb_dither_enable               : 1;
		uint32_t rgb_dither_mod_en               : 1;
		uint32_t rgb_dither_histidx_en           : 1;
		uint32_t rgb_dither_fmnum_en             : 1;
		uint32_t rgb_dither_shdw_sel             : 1;
		uint32_t rgb_dither_softrst              : 1;
		uint32_t _rsv_6                          : 2;
		uint32_t crop_widthm1                    : 12;
		uint32_t crop_heightm1                   : 12;
	} bits;
};

union reg_isp_rgb_dither_rgb_dither_debug0 {
	uint32_t raw;
	struct {
		uint32_t rgb_dither_debug0               : 32;
	} bits;
};

union reg_isp_rgb_dither_debug_prob {
	uint32_t raw;
	struct {
		uint32_t prob_x                          : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t prob_y                          : 12;
		uint32_t prob_ch_sel                     : 2;
		uint32_t prob_en                         : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_rgb_top_patgen_01 {
	uint32_t raw;
	struct {
		uint32_t pg_enable                       : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t curser_en                       : 1;
		uint32_t _rsv_5                          : 11;
		uint32_t curser_value                    : 16;
	} bits;
};

union reg_rgb_top_patgen_02 {
	uint32_t raw;
	struct {
		uint32_t x_curser                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t y_curser                        : 14;
	} bits;
};

union reg_rgb_top_patgen_03 {
	uint32_t raw;
	struct {
		uint32_t value_report                    : 32;
	} bits;
};

union reg_rgb_top_patgen_04 {
	uint32_t raw;
	struct {
		uint32_t xcnt_rpt                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ycnt_rpt                        : 14;
	} bits;
};

union reg_rgb_top_dummy {
	uint32_t raw;
	struct {
		uint32_t dummy                           : 32;
	} bits;
};

union reg_rgb_top_patgen_05 {
	uint32_t raw;
	struct {
		uint32_t rgbtop_imgh                     : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t rgbtop_imgw                     : 14;
		uint32_t _rsv_30                         : 1;
		uint32_t pfr_bypass_rgbtop               : 1;
	} bits;
};

union reg_rgb_top_slice_soft_reset {
	uint32_t raw;
	struct {
		uint32_t rgb_top_slice_softrst           : 1;
	} bits;
};

union reg_rgb_top_tile_mode_ctrl {
	uint32_t raw;
	struct {
		uint32_t tile_mode_en                    : 1;
		uint32_t tile_num                        : 3;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_gamma_gamma_ctrl {
	uint32_t raw;
	struct {
		uint32_t gamma_enable                    : 1;
		uint32_t gamma_shdw_sel                  : 1;
		uint32_t force_clk_enable                : 1;
	} bits;
};

union reg_isp_gamma_gamma_prog_ctrl {
	uint32_t raw;
	struct {
		uint32_t gamma_wsel                      : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t gamma_rsel                      : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t gamma_prog_en                   : 1;
		uint32_t _rsv_9                          : 3;
		uint32_t gamma_prog_1to3_en              : 1;
		uint32_t _rsv_13                         : 3;
		uint32_t gamma_prog_mode                 : 2;
	} bits;
};

union reg_isp_gamma_gamma_prog_st_addr {
	uint32_t raw;
	struct {
		uint32_t gamma_st_addr                   : 8;
		uint32_t _rsv_8                          : 23;
		uint32_t gamma_st_w                      : 1;
	} bits;
};

union reg_isp_gamma_gamma_prog_data {
	uint32_t raw;
	struct {
		uint32_t gamma_data_e                    : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t gamma_data_o                    : 12;
		uint32_t _rsv_28                         : 3;
		uint32_t gamma_w                         : 1;
	} bits;
};

union reg_isp_gamma_gamma_prog_max {
	uint32_t raw;
	struct {
		uint32_t gamma_max                       : 13;
	} bits;
};

union reg_isp_gamma_gamma_mem_sw_raddr {
	uint32_t raw;
	struct {
		uint32_t gamma_sw_raddr                  : 8;
		uint32_t _rsv_8                          : 4;
		uint32_t gamma_sw_r_mem_sel              : 1;
	} bits;
};

union reg_isp_gamma_gamma_mem_sw_rdata {
	uint32_t raw;
	struct {
		uint32_t gamma_rdata_r                   : 12;
		uint32_t _rsv_12                         : 19;
		uint32_t gamma_sw_r                      : 1;
	} bits;
};

union reg_isp_gamma_gamma_mem_sw_rdata_bg {
	uint32_t raw;
	struct {
		uint32_t gamma_rdata_g                   : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t gamma_rdata_b                   : 12;
	} bits;
};

union reg_isp_gamma_gamma_dbg {
	uint32_t raw;
	struct {
		uint32_t prog_hdk_dis                    : 1;
		uint32_t softrst                         : 1;
	} bits;
};

union reg_isp_gamma_gamma_dmy0 {
	uint32_t raw;
	struct {
		uint32_t dmy_def0                        : 32;
	} bits;
};

union reg_isp_gamma_gamma_dmy1 {
	uint32_t raw;
	struct {
		uint32_t dmy_def1                        : 32;
	} bits;
};

union reg_isp_gamma_gamma_dmy_r {
	uint32_t raw;
	struct {
		uint32_t dmy_ro                          : 32;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_ycurv_ycur_ctrl {
	uint32_t raw;
	struct {
		uint32_t ycur_enable                     : 1;
		uint32_t ycur_shdw_sel                   : 1;
		uint32_t force_clk_enable                : 1;
	} bits;
};

union reg_isp_ycurv_ycur_prog_ctrl {
	uint32_t raw;
	struct {
		uint32_t ycur_wsel                       : 1;
		uint32_t _rsv_1                          : 3;
		uint32_t ycur_rsel                       : 1;
		uint32_t _rsv_5                          : 3;
		uint32_t ycur_prog_en                    : 1;
	} bits;
};

union reg_isp_ycurv_ycur_prog_st_addr {
	uint32_t raw;
	struct {
		uint32_t ycur_st_addr                    : 6;
		uint32_t _rsv_6                          : 25;
		uint32_t ycur_st_w                       : 1;
	} bits;
};

union reg_isp_ycurv_ycur_prog_data {
	uint32_t raw;
	struct {
		uint32_t ycur_data_e                     : 8;
		uint32_t _rsv_8                          : 8;
		uint32_t ycur_data_o                     : 8;
		uint32_t _rsv_24                         : 7;
		uint32_t ycur_w                          : 1;
	} bits;
};

union reg_isp_ycurv_ycur_prog_max {
	uint32_t raw;
	struct {
		uint32_t ycur_max                        : 9;
	} bits;
};

union reg_isp_ycurv_ycur_mem_sw_mode {
	uint32_t raw;
	struct {
		uint32_t ycur_sw_raddr                   : 6;
		uint32_t _rsv_6                          : 6;
		uint32_t ycur_sw_r_mem_sel               : 1;
	} bits;
};

union reg_isp_ycurv_ycur_mem_sw_rdata {
	uint32_t raw;
	struct {
		uint32_t ycur_rdata_r                    : 8;
		uint32_t _rsv_8                          : 23;
		uint32_t ycur_sw_r                       : 1;
	} bits;
};

union reg_isp_ycurv_ycur_dbg {
	uint32_t raw;
	struct {
		uint32_t prog_hdk_dis                    : 1;
		uint32_t softrst                         : 1;
	} bits;
};

union reg_isp_ycurv_ycur_dmy0 {
	uint32_t raw;
	struct {
		uint32_t dmy_def0                        : 32;
	} bits;
};

union reg_isp_ycurv_ycur_dmy1 {
	uint32_t raw;
	struct {
		uint32_t dmy_def1                        : 32;
	} bits;
};

union reg_isp_ycurv_ycur_dmy_r {
	uint32_t raw;
	struct {
		uint32_t dmy_ro                          : 32;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_isp_yuv_dither_y_dither {
	uint32_t raw;
	struct {
		uint32_t y_dither_enable                 : 1;
		uint32_t y_dither_mod_enable             : 1;
		uint32_t y_dither_histidx_enable         : 1;
		uint32_t y_dither_fmnum_enable           : 1;
		uint32_t y_dither_shdw_sel               : 1;
		uint32_t y_dither_softrst                : 1;
		uint32_t _rsv_6                          : 2;
		uint32_t y_dither_heightm1               : 12;
		uint32_t y_dither_widthm1                : 12;
	} bits;
};

union reg_isp_yuv_dither_uv_dither {
	uint32_t raw;
	struct {
		uint32_t uv_dither_enable                : 1;
		uint32_t uv_dither_mod_enable            : 1;
		uint32_t uv_dither_histidx_enable        : 1;
		uint32_t uv_dither_fmnum_enable          : 1;
		uint32_t _rsv_4                          : 4;
		uint32_t uv_dither_heightm1              : 12;
		uint32_t uv_dither_widthm1               : 12;
	} bits;
};

union reg_isp_yuv_dither_debug_00 {
	uint32_t raw;
	struct {
		uint32_t uv_dither_debug0                : 32;
	} bits;
};

union reg_isp_yuv_dither_debug_01 {
	uint32_t raw;
	struct {
		uint32_t y_dither_debug0                 : 32;
	} bits;
};

union reg_isp_yuv_dither_debug_prob {
	uint32_t raw;
	struct {
		uint32_t prob_x                          : 12;
		uint32_t _rsv_12                         : 4;
		uint32_t prob_y                          : 12;
		uint32_t prob_ch_sel                     : 2;
		uint32_t prob_en                         : 1;
	} bits;
};

/******************************************/
/*           Module Definition            */
/******************************************/
union reg_yuv_top_yuv_0 {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 8;
		uint32_t yuv_top_sel                     : 1;
	} bits;
};

union reg_yuv_top_yuv_2 {
	uint32_t raw;
	struct {
		uint32_t fd_int                          : 1;
		uint32_t dma_int                         : 1;
		uint32_t frame_overflow                  : 1;
	} bits;
};

union reg_yuv_top_yuv_3 {
	uint32_t raw;
	struct {
		uint32_t _rsv_0                          : 2;
		uint32_t yonly_en                        : 1;
	} bits;
};

union reg_yuv_top_yuv_debug_0 {
	uint32_t raw;
	struct {
		uint32_t debug_bus                       : 32;
	} bits;
};

union reg_yuv_top_yuv_4 {
	uint32_t raw;
	struct {
		uint32_t dummy                           : 32;
	} bits;
};

union reg_yuv_top_yuv_debug_state {
	uint32_t raw;
	struct {
		uint32_t ip_dma_idle                     : 24;
		uint32_t _rsv_24                         : 7;
		uint32_t blk_idle                        : 1;
	} bits;
};

union reg_yuv_top_yuv_5 {
	uint32_t raw;
	struct {
		uint32_t dis_uv2dram                     : 1;
		uint32_t line_thres_en                   : 1;
		uint32_t _rsv_2                          : 6;
		uint32_t line_thres                      : 14;
		uint32_t _rsv_22                         : 2;
		uint32_t pg2_enable                      : 1;
	} bits;
};

union reg_yuv_top_yuv_ctrl {
	uint32_t raw;
	struct {
		uint32_t checksum_enable                 : 1;
		uint32_t sc_dma_switch                   : 1;
		uint32_t _rsv_2                          : 5;
		uint32_t curser2_en                      : 1;
		uint32_t guard_cnt                       : 8;
		uint32_t img_width_full                  : 14;
	} bits;
};

union reg_yuv_top_yuv_top_imgw_m1 {
	uint32_t raw;
	struct {
		uint32_t yuv_top_imgw_m1                 : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t yuv_top_imgh_m1                 : 14;
	} bits;
};

union reg_yuv_top_stvalid_status {
	uint32_t raw;
	struct {
		uint32_t stvalid_status                  : 32;
	} bits;
};

union reg_yuv_top_stready_status {
	uint32_t raw;
	struct {
		uint32_t stready_status                  : 32;
	} bits;
};

union reg_yuv_top_patgen1 {
	uint32_t raw;
	struct {
		uint32_t x_curser                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t y_curser                        : 14;
		uint32_t curser_en                       : 1;
		uint32_t pg_enable                       : 1;
	} bits;
};

union reg_yuv_top_patgen2 {
	uint32_t raw;
	struct {
		uint32_t curser_value                    : 16;
	} bits;
};

union reg_yuv_top_patgen3 {
	uint32_t raw;
	struct {
		uint32_t value_report                    : 32;
	} bits;
};

union reg_yuv_top_patgen4 {
	uint32_t raw;
	struct {
		uint32_t xcnt_rpt                        : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ycnt_rpt                        : 14;
	} bits;
};

union reg_yuv_top_check_sum {
	uint32_t raw;
	struct {
		uint32_t check_sum                       : 32;
	} bits;
};

union reg_yuv_top_ai_isp_rdma_ctrl {
	uint32_t raw;
	struct {
		uint32_t ai_isp_rdma_enable              : 3;
		uint32_t ai_isp_crop_enable              : 1;
		uint32_t ai_isp_enable                   : 1;
		uint32_t ai_isp_mask                     : 1;
	} bits;
};

union reg_yuv_top_ai_isp_img_size_y {
	uint32_t raw;
	struct {
		uint32_t ai_isp_img_width_crop_0         : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ai_isp_img_height_crop_0        : 14;
	} bits;
};

union reg_yuv_top_ai_isp_w_crop_y {
	uint32_t raw;
	struct {
		uint32_t ai_isp_crop_w_str_0             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ai_isp_crop_w_end_0             : 14;
	} bits;
};

union reg_yuv_top_ai_isp_h_crop_y {
	uint32_t raw;
	struct {
		uint32_t ai_isp_crop_h_str_0             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ai_isp_crop_h_end_0             : 14;
	} bits;
};

union reg_yuv_top_ai_isp_img_size_uv {
	uint32_t raw;
	struct {
		uint32_t ai_isp_img_width_crop_1         : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ai_isp_img_height_crop_1        : 14;
	} bits;
};

union reg_yuv_top_ai_isp_w_crop_uv {
	uint32_t raw;
	struct {
		uint32_t ai_isp_crop_w_str_1             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ai_isp_crop_w_end_1             : 14;
	} bits;
};

union reg_yuv_top_ai_isp_h_crop_uv {
	uint32_t raw;
	struct {
		uint32_t ai_isp_crop_h_str_1             : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ai_isp_crop_h_end_1             : 14;
	} bits;
};

union reg_yuv_top_yuv_ctrl_mars3 {
	uint32_t raw;
	struct {
		uint32_t bypass_h_0                      : 1;
		uint32_t avg_mode_0                      : 1;
		uint32_t nodelay_duplicate_mode_0        : 1;
		uint32_t scale_disable_0                 : 1;
		uint32_t fmt_422_444_en_0                : 1;
		uint32_t swap_en_0                       : 2;
		uint32_t avg_mode_5                      : 1;
		uint32_t bypass_h_3                      : 1;
		uint32_t nodelay_duplicate_mode_4        : 1;
		uint32_t scale_disable_4                 : 1;
		uint32_t bypass_h_1                      : 1;
		uint32_t avg_mode_2                      : 1;
		uint32_t nodelay_duplicate_mode_2        : 1;
		uint32_t scale_disable_2                 : 1;
		uint32_t bypass_v_1                      : 1;
		uint32_t avg_mode_3                      : 1;
		uint32_t drop_mode                       : 1;
		uint32_t bypass_h_2                      : 1;
		uint32_t bypass_v_2                      : 1;
		uint32_t avg_mode_4                      : 1;
		uint32_t nodelay_duplicate_mode_3        : 1;
		uint32_t scale_disable_3                 : 1;
		uint32_t fmt_422_444_dither              : 1;
		uint32_t yv_swap_en                      : 1;
		uint32_t uv_swap_en                      : 1;
		uint32_t yu_swap_en                      : 1;
		uint32_t matf_uv_swap_en                 : 1;
		uint32_t hw_auto_cg_en                   : 1;
	} bits;
};

union reg_yuv_top_yuv_tile_mode_ctrl {
	uint32_t raw;
	struct {
		uint32_t tile_mode_en                    : 1;
		uint32_t tile_num                        : 3;
		uint32_t tile_crop_enable                : 1;
	} bits;
};

union reg_yuv_top_yuv_crop_ctrl {
	uint32_t raw;
	struct {
		uint32_t yuv_top_imgw_crop_m1            : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t yuv_top_imgh_crop_m1            : 14;
	} bits;
};

union reg_yuv_top_ldci_tile_mode_ctrl_1 {
	uint32_t raw;
	struct {
		uint32_t ldci_tile_vir_width_lft         : 14;
		uint32_t _rsv_14                         : 2;
		uint32_t ldci_tile_vir_width_rgt         : 14;
	} bits;
};

union reg_yuv_top_ldci_tile_mode_ctrl_2 {
	uint32_t raw;
	struct {
		uint32_t ldci_left_guard_band            : 9;
		uint32_t _rsv_9                          : 7;
		uint32_t ldci_right_guard_band           : 9;
		uint32_t ldci_left_padding_blk           : 2;
		uint32_t ldci_right_padding_blk          : 2;
	} bits;
};

union reg_yuv_top_guard_band_ctrl {
	uint32_t raw;
	struct {
		uint32_t guard_width                     : 14;
		uint32_t ldci_up_guard_band              : 9;
		uint32_t ldci_down_guard_band            : 9;
	} bits;
};

#ifdef __cplusplus
}
#endif

#endif /* _VI_REG_FIELDS_H_ */
