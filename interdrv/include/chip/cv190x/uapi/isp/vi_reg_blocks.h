/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2021. All rights reserved.
 *
 * File Name:vi_reg_blocks.h
 * Description:HW register description
 */

#ifndef _VI_REG_BLOCKS_H_
#define _VI_REG_BLOCKS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "vi_reg_fields.h"

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_ae_hist_t {
	union reg_isp_ae_hist_sts_ae0_hist_enable  sts_ae0_hist_enable;
	union reg_isp_ae_hist_ae_enable_le      ae_enable_le;
	union reg_isp_ae_hist_sts_ae_offsetx    sts_ae_offsetx;
	union reg_isp_ae_hist_sts_ae_offsety    sts_ae_offsety;
	union reg_isp_ae_hist_sts_ae_numxm1     sts_ae_numxm1;
	union reg_isp_ae_hist_sts_ae_numym1     sts_ae_numym1;
	union reg_isp_ae_hist_sts_ae_width      sts_ae_width;
	union reg_isp_ae_hist_sts_ae_height     sts_ae_height;
	union reg_isp_ae_hist_ae_overexp_thr    ae_overexp_thr;
	union reg_isp_ae_hist_ae_num_gapline    ae_num_gapline;
	union reg_isp_ae_hist_ae_choose_gr_en   ae_choose_gr_en;
	union reg_isp_ae_hist_sts_ae_sts_div    sts_ae_sts_div;
	union reg_isp_ae_hist_shdw_read_sel     shdw_read_sel;
	union reg_isp_ae_hist_hw_auto_cg_en     hw_auto_cg_en;
	union reg_isp_ae_hist_blc_offset_r      blc_offset_r;
	union reg_isp_ae_hist_blc_offset_gr     blc_offset_gr;
	union reg_isp_ae_hist_blc_offset_gb     blc_offset_gb;
	union reg_isp_ae_hist_blc_offset_b      blc_offset_b;
	union reg_isp_ae_hist_blc_offset_ir     blc_offset_ir;
	union reg_isp_ae_hist_blc_gain_r        blc_gain_r;
	union reg_isp_ae_hist_blc_gain_gr       blc_gain_gr;
	union reg_isp_ae_hist_blc_gain_gb       blc_gain_gb;
	union reg_isp_ae_hist_blc_gain_b        blc_gain_b;
	union reg_isp_ae_hist_blc_gain_ir       blc_gain_ir;
	union reg_isp_ae_hist_blc_enable        blc_enable;
	union reg_isp_ae_hist_pipe_ctrl         pipe_ctrl;
	union reg_isp_ae_hist_tile_mode         tile_mode;
	union reg_isp_ae_hist_fcnt_clean_1p     fcnt_clean_1p;
	union reg_isp_ae_hist_blk_dma_base_addr_h  blk_dma_base_addr_h;
	union reg_isp_ae_hist_blk_dma_base_addr_l  blk_dma_base_addr_l;
	union reg_isp_ae_hist_wgt_dma_base_addr_h  wgt_dma_base_addr_h;
	union reg_isp_ae_hist_wgt_dma_base_addr_l  wgt_dma_base_addr_l;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_af_t {
	union reg_isp_af_af_status              status;
	union reg_isp_af_af_grace_reset         grace_reset;
	union reg_isp_af_af_monitor             monitor;
	union reg_isp_af_af_bypass              bypass;
	union reg_isp_af_af_kickoff             kickoff;
	union reg_isp_af_enables                enables;
	union reg_isp_af_af_offset_x            offset_x;
	union reg_isp_af_af_mxn_image_width_m1  mxn_image_width_m1;
	union reg_isp_af_af_block_width         block_width;
	union reg_isp_af_af_block_height        block_height;
	union reg_isp_af_af_block_num_x         block_num_x;
	union reg_isp_af_af_block_num_y         block_num_y;
	uint32_t                                _resv_0x30[1];
	union reg_isp_af_af_hor_low_pass_value_shift  hor_low_pass_value_shift;
	union reg_isp_af_af_corning_offset_horizontal_0  offset_horizontal_0;
	union reg_isp_af_af_corning_offset_horizontal_1  offset_horizontal_1;
	union reg_isp_af_af_corning_offset_vertical  offset_vertical;
	union reg_isp_af_af_high_y_thre         high_y_thre;
	union reg_isp_af_af_low_pass_horizon    low_pass_horizon;
	union reg_isp_af_af_location            location;
	union reg_isp_af_af_high_pass_horizon_0  high_pass_horizon_0;
	union reg_isp_af_af_high_pass_horizon_1  high_pass_horizon_1;
	union reg_isp_af_af_high_pass_vertical_0  high_pass_vertical_0;
	union reg_isp_af_af_mem_sw_mode         sw_mode;
	union reg_isp_af_af_monitor_select      monitor_select;
	uint32_t                                _resv_0x64[1];
	union reg_isp_af_af_bayer_starting      bayer_starting;
	union reg_isp_af_af_image_width         image_width;
	union reg_isp_af_af_dummy               dummy;
	union reg_isp_af_af_mem_sw_raddr        sw_raddr;
	union reg_isp_af_af_mem_sw_rdata        sw_rdata;
	union reg_isp_af_af_mxn_border          mxn_border;
	union reg_isp_af_af_th_low              th_low;
	union reg_isp_af_af_gain_low            gain_low;
	union reg_isp_af_af_slop_low            slop_low;
	uint32_t                                _resv_0x8c[5];
	union reg_isp_af_dmi_enable             dmi_enable;
	uint32_t                                _resv_0xa4[45];
	union reg_isp_af_af_square_enable       square_enable;
	uint32_t                                _resv_0x15c[2];
	union reg_isp_af_af_outshift            outshift;
	uint32_t                                _resv_0x168[1];
	union reg_isp_af_af_num_gapline         num_gapline;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_blc_dg_wb_t {
	union reg_blc_dg_wb_base_config         base_config;
	union reg_blc_dg_wb_wbg_le_gain0        wbg_le_gain0;
	union reg_blc_dg_wb_wbg_le_gain1        wbg_le_gain1;
	union reg_blc_dg_wb_blc_le_offset0      blc_le_offset0;
	union reg_blc_dg_wb_blc_le_offset1      blc_le_offset1;
	union reg_blc_dg_wb_blc_le_offset_2nd0  blc_le_offset_2nd0;
	union reg_blc_dg_wb_blc_le_offset_2nd1  blc_le_offset_2nd1;
	union reg_blc_dg_wb_blc_le_gain0        blc_le_gain0;
	union reg_blc_dg_wb_blc_le_gain1        blc_le_gain1;
	union reg_blc_dg_wb_blc_le_normgain0    blc_le_normgain0;
	union reg_blc_dg_wb_blc_le_normgain1    blc_le_normgain1;
	uint32_t                                _resv_0x2c[10];
	union reg_blc_dg_wb_shdw_read_sel       shdw_read_sel;
	union reg_blc_dg_wb_auto_cg_en          auto_cg_en;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_bnr_t {
	union reg_bnr_bnr_00                    bnr_00;
	union reg_bnr_bnr_04                    bnr_04;
	uint32_t                                _resv_0x8[2];
	union reg_bnr_bnr_10                    bnr_10;
	union reg_bnr_bnr_14                    bnr_14;
	union reg_bnr_bnr_18                    bnr_18;
	union reg_bnr_bnr_1c                    bnr_1c;
	union reg_bnr_bnr_20                    bnr_20;
	union reg_bnr_bnr_24                    bnr_24;
	union reg_bnr_bnr_28                    bnr_28;
	uint32_t                                _resv_0x2c[9];
	union reg_bnr_bnr_50                    bnr_50;
	union reg_bnr_bnr_54                    bnr_54;
	union reg_bnr_bnr_58                    bnr_58;
	union reg_bnr_bnr_5c                    bnr_5c;
	union reg_bnr_bnr_60                    bnr_60;
	union reg_bnr_bnr_64                    bnr_64;
	union reg_bnr_bnr_68                    bnr_68;
	union reg_bnr_bnr_6c                    bnr_6c;
	union reg_bnr_bnr_70                    bnr_70;
	uint32_t                                _resv_0x74[27];
	union reg_bnr_bnr_e0                    bnr_e0;
	union reg_bnr_bnr_e4                    bnr_e4;
	union reg_bnr_bnr_e8                    bnr_e8;
	uint32_t                                _resv_0xec[9];
	union reg_bnr_bnr_110                   bnr_110;
	union reg_bnr_bnr_114                   bnr_114;
	union reg_bnr_bnr_118                   bnr_118;
	union reg_bnr_bnr_11c                   bnr_11c;
	union reg_bnr_bnr_120                   bnr_120;
	union reg_bnr_bnr_124                   bnr_124;
	union reg_bnr_bnr_128                   bnr_128;
	union reg_bnr_bnr_12c                   bnr_12c;
	union reg_bnr_bnr_130                   bnr_130;
	uint32_t                                _resv_0x134[27];
	union reg_bnr_bnr_1a0                   bnr_1a0;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ca_t {
	union reg_ca_00                         reg_00;
	union reg_ca_04                         reg_04;
	union reg_ca_08                         reg_08;
	union reg_ca_0c                         reg_0c;
	union reg_ca_10                         reg_10;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ca_lite_t {
	union reg_ca_lite_00                    reg_00;
	union reg_ca_lite_04                    reg_04;
	union reg_ca_lite_08                    reg_08;
	union reg_ca_lite_0c                    reg_0c;
	union reg_ca_lite_10                    reg_10;
	union reg_ca_lite_14                    reg_14;
	union reg_ca_lite_18                    reg_18;
	union reg_ca_lite_1c                    reg_1c;
	union reg_ca_lite_20                    reg_20;
	union reg_ca_lite_24                    reg_24;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_cadj_t {
	union reg_cadj_0                        reg_0;
	union reg_cadj_1                        reg_1;
	union reg_cadj_2                        reg_2;
	union reg_cadj_3                        reg_3;
	union reg_cadj_4                        reg_4;
	union reg_cadj_5                        reg_5;
	union reg_cadj_6                        reg_6;
	union reg_cadj_7                        reg_7;
	union reg_cadj_8                        reg_8;
	union reg_cadj_9                        reg_9;
	union reg_cadj_10                       reg_10;
	union reg_cadj_11                       reg_11;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_cfa_t {
	union reg_cfa_cfa_reg0                  cfa_reg0;
	union reg_cfa_cfa_eth_0                 cfa_eth_0;
	union reg_cfa_cfa_freq_0                cfa_freq_0;
	union reg_cfa_cfa_kf_0                  cfa_kf_0;
	union reg_cfa_cfa_eth_1                 cfa_eth_1;
	uint32_t                                _resv_0x14[71];
	union reg_cfa_shadow_rd_sel             shadow_rd_sel;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_cnr_t {
	union reg_cnr_cnr_ctrl_hw_only          cnr_ctrl_hw_only;
	union reg_cnr_mmp_scl_in_size           mmp_scl_in_size;
	union reg_cnr_scl_down_ctrl             scl_down_ctrl;
	union reg_cnr_cnr_ctrl_sw_hw            cnr_ctrl_sw_hw;
	union reg_cnr_cnr_subim_outsel          cnr_subim_outsel;
	union reg_cnr_cnr_cmf_ksize             cnr_cmf_ksize;
	union reg_cnr_cnr_ife2_fsize_sel        cnr_ife2_fsize_sel;
	union reg_cnr_cnr_ife2_eksize_sel       cnr_ife2_eksize_sel;
	union reg_cnr_cnr_ife2_y_rcth           cnr_ife2_y_rcth;
	union reg_cnr_cnr_ife2_y_cwt            cnr_ife2_y_cwt;
	union reg_cnr_cnr_ife2_y_rcwt           cnr_ife2_y_rcwt;
	union reg_cnr_cnr_ife2_y_outl_th        cnr_ife2_y_outl_th;
	union reg_cnr_cnr_ife2_uv_rcth          cnr_ife2_uv_rcth;
	union reg_cnr_cnr_ife2_uv_cwt           cnr_ife2_uv_cwt;
	union reg_cnr_cnr_ife2_uv_rcwt          cnr_ife2_uv_rcwt;
	union reg_cnr_cnr_ife2_uv_outl_th       cnr_ife2_uv_outl_th;
	union reg_cnr_cnr_ife2_y_outl_dth       cnr_ife2_y_outl_dth;
	union reg_cnr_cnr_ife2_u_outl_dth       cnr_ife2_u_outl_dth;
	union reg_cnr_cnr_ife2_v_outl_dth       cnr_ife2_v_outl_dth;
	union reg_cnr_cnr_ife2_ed_pn_th         cnr_ife2_ed_pn_th;
	union reg_cnr_cnr_ife2_ed_hv_th         cnr_ife2_ed_hv_th;
	union reg_cnr_cnr_ife2_y_fth            cnr_ife2_y_fth;
	union reg_cnr_cnr_ife2_y_fth_4          cnr_ife2_y_fth_4;
	union reg_cnr_cnr_ife2_y_fwt            cnr_ife2_y_fwt;
	union reg_cnr_cnr_ife2_u_fth            cnr_ife2_u_fth;
	union reg_cnr_cnr_ife2_u_fth_4          cnr_ife2_u_fth_4;
	union reg_cnr_cnr_ife2_u_fwt            cnr_ife2_u_fwt;
	union reg_cnr_cnr_ife2_v_fth            cnr_ife2_v_fth;
	union reg_cnr_cnr_ife2_v_fth_4          cnr_ife2_v_fth_4;
	union reg_cnr_cnr_ife2_v_fwt            cnr_ife2_v_fwt;
	union reg_cnr_cnr_ife2_yftr_en          cnr_ife2_yftr_en;
	union reg_cnr_cnr_ife2_egd_en           cnr_ife2_egd_en;
	union reg_cnr_cnr_ife2_rc_en            cnr_ife2_rc_en;
	union reg_cnr_cnr_chra_refy_wt          cnr_chra_refy_wt;
	union reg_cnr_cnr_chra_refc_wt          cnr_chra_refc_wt;
	union reg_cnr_cnr_chra_out_wt_lut       cnr_chra_out_wt_lut;
	union reg_cnr_cnr_chra_y_rng            cnr_chra_y_rng;
	union reg_cnr_cnr_chra_y_wtprc          cnr_chra_y_wtprc;
	union reg_cnr_cnr_chra_y_th             cnr_chra_y_th;
	union reg_cnr_cnr_chra_y_wts            cnr_chra_y_wts;
	union reg_cnr_cnr_chra_y_wte            cnr_chra_y_wte;
	union reg_cnr_cnr_chra_uv_rng           cnr_chra_uv_rng;
	union reg_cnr_cnr_chra_uv_wtprc         cnr_chra_uv_wtprc;
	union reg_cnr_cnr_chra_uv_th            cnr_chra_uv_th;
	union reg_cnr_cnr_chra_uv_wts           cnr_chra_uv_wts;
	union reg_cnr_cnr_chra_uv_wte           cnr_chra_uv_wte;
	union reg_cnr_cnr_chra_sat_rng          cnr_chra_sat_rng;
	union reg_cnr_cnr_chra_sat_wtprc        cnr_chra_sat_wtprc;
	union reg_cnr_cnr_chra_sat_th           cnr_chra_sat_th;
	union reg_cnr_cnr_chra_sat_wts          cnr_chra_sat_wts;
	union reg_cnr_cnr_chra_sat_wte          cnr_chra_sat_wte;
	union reg_cnr_cnr_chra_sat_outbld_coring  cnr_chra_sat_outbld_coring;
	uint32_t                                _resv_0xd0[12];
	union reg_cnr_cnr_lca_h_sfact           cnr_lca_h_sfact;
	union reg_cnr_cnr_lca_v_sfact           cnr_lca_v_sfact;
	union reg_cnr_cnr_lca_h_sfact_init_ofs  cnr_lca_h_sfact_init_ofs;
	union reg_cnr_cnr_lca_v_sfact_init_ofs  cnr_lca_v_sfact_init_ofs;
	union reg_cnr_cnr_lca_src_img_size_h    cnr_lca_src_img_size_h;
	union reg_cnr_cnr_lca_src_img_size_v    cnr_lca_src_img_size_v;
	union reg_cnr_cnr_lca_sub_img_size_h    cnr_lca_sub_img_size_h;
	union reg_cnr_cnr_lca_sub_img_size_v    cnr_lca_sub_img_size_v;
	union reg_cnr_cnr_lca_hv_filtmode       cnr_lca_hv_filtmode;
	union reg_cnr_cnr_lca_hv_coef           cnr_lca_hv_coef;
	union reg_cnr_upscl_h_sfact             upscl_h_sfact;
	union reg_cnr_upscl_v_sfact             upscl_v_sfact;
	union reg_cnr_upscl_h_sfact_init_ofs    upscl_h_sfact_init_ofs;
	union reg_cnr_upscl_v_sfact_init_ofs    upscl_v_sfact_init_ofs;
	union reg_cnr_upscl_hv_filtmode         upscl_hv_filtmode;
	union reg_cnr_upscl_hv_coef             upscl_hv_coef;
	union reg_cnr_shdw_read_sel             shdw_read_sel;
	union reg_cnr_mmap_scl_down_in_crop_en  mmap_scl_down_in_crop_en;
	union reg_cnr_mmap_scl_down_in_crop_start_x  mmap_scl_down_in_crop_start_x;
	union reg_cnr_mmap_scl_down_in_crop_end_x  mmap_scl_down_in_crop_end_x;
	uint32_t                                _resv_0x150[1];
	union reg_cnr_subimg2dma_crop_en        subimg2dma_crop_en;
	union reg_cnr_subimg2dma_crop_start_x   subimg2dma_crop_start_x;
	union reg_cnr_subimg2dma_crop_end_x     subimg2dma_crop_end_x;
	union reg_cnr_subimg_w_under_notile_mode  subimg_w_under_notile_mode;
	union reg_cnr_cnr_scl_down_in_crop_en   cnr_scl_down_in_crop_en;
	union reg_cnr_cnr_scl_down_in_crop_start_x  cnr_scl_down_in_crop_start_x;
	union reg_cnr_cnr_scl_down_in_crop_end_x  cnr_scl_down_in_crop_end_x;
	union reg_cnr_cnr_scl_down_in_crop_start_y  cnr_scl_down_in_crop_start_y;
	union reg_cnr_cnr_scl_down_in_crop_end_y  cnr_scl_down_in_crop_end_y;
	union reg_cnr_tile_mode_rdma_img_width  tile_mode_rdma_img_width;
	union reg_cnr_tile_mode_ife2_out_crop_en   tile_mode_ife2_out_crop_en;
	union reg_cnr_tile_mode_ife2_out_crop_start_x  tile_mode_ife2_out_crop_start_x;
	union reg_cnr_tile_mode_ife2_out_crop_end_x  tile_mode_ife2_out_crop_end_x;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_crop_t {
	union reg_crop_crop_0                   crop_0;
	union reg_crop_crop_1                   crop_1;
	union reg_crop_crop_2                   crop_2;
	union reg_crop_crop_3                   crop_3;
	union reg_crop_dummy                    dummy;
	union reg_crop_crop_debug               crop_debug;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_csc_t {
	union reg_isp_csc_0                     reg_0;
	union reg_isp_csc_1                     reg_1;
	union reg_isp_csc_2                     reg_2;
	union reg_isp_csc_3                     reg_3;
	union reg_isp_csc_4                     reg_4;
	union reg_isp_csc_5                     reg_5;
	union reg_isp_csc_6                     reg_6;
	union reg_isp_csc_7                     reg_7;
	union reg_isp_csc_8                     reg_8;
	union reg_isp_csc_9                     reg_9;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_drc_t {
	union reg_drc_drc_ctrl                  drc_ctrl;
	union reg_drc_fimg_size                 fimg_size;
	union reg_drc_simg_num                  simg_num;
	union reg_drc_simg_size                 simg_size;
	union reg_drc_simg_size_rcp             simg_size_rcp;
	union reg_drc_hori_lpf_th12             hori_lpf_th12;
	union reg_drc_hori_lpf_th34             hori_lpf_th34;
	union reg_drc_hori_lpf_th56             hori_lpf_th56;
	union reg_drc_addr_ofst_h_up            addr_ofst_h_up;
	union reg_drc_addr_ofst_h_down          addr_ofst_h_down;
	union reg_drc_rdma_poly_crop            rdma_poly_crop;
	union reg_drc_fbc_mode                  fbc_mode;
	union reg_drc_anti_halo                 anti_halo;
	union reg_drc_ltm_en                    ltm_en;
	union reg_drc_gain_ctrl                 gain_ctrl;
	union reg_drc_sat_threshold             sat_threshold;
	union reg_drc_sat_reduction_delta       sat_reduction_delta;
	union reg_drc_yv_bld_lut_0_4            yv_bld_lut_0_4;
	union reg_drc_yv_bld_lut_5_8            yv_bld_lut_5_8;
	union reg_drc_input_bld_lut_0_3         input_bld_lut_0_3;
	union reg_drc_input_bld_lut_4_7         input_bld_lut_4_7;
	union reg_drc_input_bld_lut_8           input_bld_lut_8;
	union reg_drc_tone_curve_l_lut_0_2      tone_curve_l_lut_0_2;
	union reg_drc_tone_curve_l_lut_3_5      tone_curve_l_lut_3_5;
	union reg_drc_tone_curve_l_lut_6_8      tone_curve_l_lut_6_8;
	union reg_drc_tone_curve_l_lut_9_11     tone_curve_l_lut_9_11;
	union reg_drc_tone_curve_l_lut_12_14    tone_curve_l_lut_12_14;
	union reg_drc_tone_curve_l_lut_15_17    tone_curve_l_lut_15_17;
	union reg_drc_tone_curve_l_lut_18_20    tone_curve_l_lut_18_20;
	union reg_drc_tone_curve_l_lut_21_23    tone_curve_l_lut_21_23;
	union reg_drc_tone_curve_l_lut_24_26    tone_curve_l_lut_24_26;
	union reg_drc_tone_curve_l_lut_27_29    tone_curve_l_lut_27_29;
	union reg_drc_tone_curve_l_lut_30_32    tone_curve_l_lut_30_32;
	union reg_drc_tone_curve_r_lut_0_2      tone_curve_r_lut_0_2;
	union reg_drc_tone_curve_r_lut_3_5      tone_curve_r_lut_3_5;
	union reg_drc_tone_curve_r_lut_6_8      tone_curve_r_lut_6_8;
	union reg_drc_outbld_curve_l_lut_0_3    outbld_curve_l_lut_0_3;
	union reg_drc_outbld_curve_l_lut_4_7    outbld_curve_l_lut_4_7;
	union reg_drc_outbld_curve_l_lut_8_11   outbld_curve_l_lut_8_11;
	union reg_drc_outbld_curve_l_lut_12_15  outbld_curve_l_lut_12_15;
	union reg_drc_outbld_curve_l_lut_16_19  outbld_curve_l_lut_16_19;
	union reg_drc_outbld_curve_l_lut_20_23  outbld_curve_l_lut_20_23;
	union reg_drc_outbld_curve_l_lut_24_27  outbld_curve_l_lut_24_27;
	union reg_drc_outbld_curve_l_lut_28_31  outbld_curve_l_lut_28_31;
	union reg_drc_outbld_curve_l_lut_32     outbld_curve_l_lut_32;
	union reg_drc_outbld_curve_r_lut_0_3    outbld_curve_r_lut_0_3;
	union reg_drc_outbld_curve_r_lut_4_7    outbld_curve_r_lut_4_7;
	union reg_drc_outbld_curve_r_lut_8      outbld_curve_r_lut_8;
	union reg_drc_simg_pxl_num_rcp_00       simg_pxl_num_rcp_00;
	union reg_drc_bcnt                      bcnt;
	union reg_drc_tile_mode                 tile_mode;
	union reg_drc_poly_crop_w               poly_crop_w;
	union reg_drc_tile_full_image           tile_full_image;
	union reg_drc_out_crop_w                out_crop_w;
	union reg_drc_out_crop_h                out_crop_h;
	union reg_drc_src_insert_w              src_insert_w;
	union reg_drc_src_insert_h              src_insert_h;
	union reg_drc_addr_ofst_v_up            addr_ofst_v_up;
	union reg_drc_addr_ofst_v_down          addr_ofst_v_down;
	union reg_drc_scale_down_crop_w         scale_down_crop_w;
	union reg_drc_scale_down_crop_h         scale_down_crop_h;
	union reg_drc_scale_up_crop_w           scale_up_crop_w;
	union reg_drc_scale_up_crop_h           scale_up_crop_h;
	union reg_drc_scale_up_step_keep        scale_up_step_keep;
	union reg_drc_scale_down_step_keep      scale_down_step_keep;
	union reg_drc_simg_pxl_num_rcp_01       simg_pxl_num_rcp_01;
	union reg_drc_simg_pxl_num_rcp_10       simg_pxl_num_rcp_10;
	union reg_drc_simg_pxl_num_rcp_11       simg_pxl_num_rcp_11;
	union reg_drc_scale_up_offset           scale_up_offset;
	union reg_drc_debug_poly_lpf_data       debug_poly_lpf_data;
	union reg_drc_img_y_start_end           img_y_start_end;
	union reg_drc_simg_y_start_end          simg_y_start_end;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ee_ext_t {
	union reg_ee_ext_ee_ext_reg0            ee_ext_reg0;
	union reg_ee_ext_ee_ext_gamma_0         ee_ext_gamma_0;
	union reg_ee_ext_ee_ext_gamma_1         ee_ext_gamma_1;
	union reg_ee_ext_ee_ext_gamma_2         ee_ext_gamma_2;
	union reg_ee_ext_ee_ext_gamma_3         ee_ext_gamma_3;
	union reg_ee_ext_ee_ext_gamma_4         ee_ext_gamma_4;
	union reg_ee_ext_ee_ext_gamma_5         ee_ext_gamma_5;
	union reg_ee_ext_ee_ext_gamma_6         ee_ext_gamma_6;
	union reg_ee_ext_ee_ext_gamma_7         ee_ext_gamma_7;
	union reg_ee_ext_ee_ext_gamma_8         ee_ext_gamma_8;
	union reg_ee_ext_ee_ext_gamma_9         ee_ext_gamma_9;
	union reg_ee_ext_ee_ext_gamma_10        ee_ext_gamma_10;
	union reg_ee_ext_ee_ext_gamma_11        ee_ext_gamma_11;
	union reg_ee_ext_ee_ext_gamma_12        ee_ext_gamma_12;
	union reg_ee_ext_ee_ext_gamma_13        ee_ext_gamma_13;
	union reg_ee_ext_ee_ext_gamma_14        ee_ext_gamma_14;
	union reg_ee_ext_ee_ext_gamma_15        ee_ext_gamma_15;
	union reg_ee_ext_ee_ext_gamma_16        ee_ext_gamma_16;
	union reg_ee_ext_ee_ext_gamma_17        ee_ext_gamma_17;
	union reg_ee_ext_ee_ext_gamma_18        ee_ext_gamma_18;
	union reg_ee_ext_ee_ext_gamma_19        ee_ext_gamma_19;
	union reg_ee_ext_ee_ext_gamma_20        ee_ext_gamma_20;
	uint32_t                                _resv_0x58[2];
	union reg_ee_ext_ee_ext_e5c_2           ee_ext_e5c_2;
	uint32_t                                _resv_0x64[2];
	union reg_ee_ext_ee_ext_e5a_2           ee_ext_e5a_2;
	uint32_t                                _resv_0x70[2];
	union reg_ee_ext_ee_ext_e5b_2           ee_ext_e5b_2;
	union reg_ee_ext_ee_ext_e7_0            ee_ext_e7_0;
	union reg_ee_ext_ee_ext_e7_1            ee_ext_e7_1;
	union reg_ee_ext_ee_ext_e7_2            ee_ext_e7_2;
	uint32_t                                _resv_0x88[2];
	union reg_ee_ext_ee_ext_norm            ee_ext_norm;
	union reg_ee_ext_ee_ext_luma_blend      ee_ext_luma_blend;
	union reg_ee_ext_ee_ext_region_0        ee_ext_region_0;
	union reg_ee_ext_ee_ext_region_1        ee_ext_region_1;
	uint32_t                                _resv_0xa0[24];
	union reg_ee_ext_ee_ext_region_2        ee_ext_region_2;
	union reg_ee_ext_ee_ext_region_3        ee_ext_region_3;
	union reg_ee_ext_ee_ext_region_4        ee_ext_region_4;
	union reg_ee_ext_ee_ext_region_5        ee_ext_region_5;
	union reg_ee_ext_ee_ext_region_6        ee_ext_region_6;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_ee_t {
	union reg_isp_ee_00                     reg_00;
	union reg_isp_ee_04                     reg_04;
	uint32_t                                _resv_0x8[1];
	union reg_isp_ee_0c                     reg_0c;
	union reg_isp_ee_10                     reg_10;
	uint32_t                                _resv_0x14[36];
	union reg_isp_ee_a4                     reg_a4;
	union reg_isp_ee_a8                     reg_a8;
	union reg_isp_ee_ac                     reg_ac;
	union reg_isp_ee_b0                     reg_b0;
	union reg_isp_ee_b4                     reg_b4;
	union reg_isp_ee_b8                     reg_b8;
	union reg_isp_ee_bc                     reg_bc;
	union reg_isp_ee_c0                     reg_c0;
	union reg_isp_ee_c4                     reg_c4;
	union reg_isp_ee_c8                     reg_c8;
	union reg_isp_ee_hcc                    reg_hcc;
	union reg_isp_ee_hd0                    reg_hd0;
	union reg_isp_ee_hd4                    reg_hd4;
	union reg_isp_ee_hd8                    reg_hd8;
	uint32_t                                _resv_0xdc[39];
	union reg_isp_ee_178                    reg_178;
	union reg_isp_ee_17c                    reg_17c;
	union reg_isp_ee_180                    reg_180;
	union reg_isp_ee_184                    reg_184;
	union reg_isp_ee_188                    reg_188;
	union reg_isp_ee_18c                    reg_18c;
	union reg_isp_ee_190                    reg_190;
	union reg_isp_ee_194                    reg_194;
	union reg_isp_ee_198                    reg_198;
	union reg_isp_ee_19c                    reg_19c;
	union reg_isp_ee_1a0                    reg_1a0;
	union reg_isp_ee_1a4                    reg_1a4;
	union reg_isp_ee_1a8                    reg_1a8;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ee_add_back_t {
	union reg_ee_add_back_ee_add_b_reg0     ee_add_b_reg0;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ee_add_t {
	union reg_ee_add_ee_add_reg0            ee_add_reg0;
	union reg_ee_add_ee_add_overshoot_0     ee_add_overshoot_0;
	union reg_ee_add_ee_add_overshoot_1     ee_add_overshoot_1;
	union reg_ee_add_ee_add_overshoot_2     ee_add_overshoot_2;
	union reg_ee_add_ee_add_overshoot_3     ee_add_overshoot_3;
	union reg_ee_add_ee_add_overshoot_4     ee_add_overshoot_4;
	union reg_ee_add_ee_add_refine_0        ee_add_refine_0;
	union reg_ee_add_ee_add_refine_1        ee_add_refine_1;
	union reg_ee_add_ee_add_refine_2        ee_add_refine_2;
	union reg_ee_add_ee_add_refine_3        ee_add_refine_3;
	union reg_ee_add_ee_add_refine_4        ee_add_refine_4;
	union reg_ee_add_ee_add_refine_5        ee_add_refine_5;
	union reg_ee_add_ee_add_refine_6        ee_add_refine_6;
	union reg_ee_add_ee_add_refine_7        ee_add_refine_7;
	union reg_ee_add_ee_add_refine_8        ee_add_refine_8;
	union reg_ee_add_ee_add_refine_9        ee_add_refine_9;
	union reg_ee_add_ee_add_chroma_0        ee_add_chroma_0;
	union reg_ee_add_ee_add_chroma_1        ee_add_chroma_1;
	union reg_ee_add_ee_add_chroma_2        ee_add_chroma_2;
	union reg_ee_add_ee_add_chroma_3        ee_add_chroma_3;
	union reg_ee_add_ee_add_chroma_4        ee_add_chroma_4;
	union reg_ee_add_ee_add_chroma_5        ee_add_chroma_5;
	union reg_ee_add_ee_add_chroma_6        ee_add_chroma_6;
	union reg_ee_add_ee_add_chroma_7        ee_add_chroma_7;
	union reg_ee_add_ee_add_chroma_8        ee_add_chroma_8;
	union reg_ee_add_ee_add_chroma_9        ee_add_chroma_9;
	uint32_t                                _resv_0x68[1];
	union reg_ee_add_ee_add_ov_un_ctrl      ee_add_ov_un_ctrl;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_hsv_t {
	union reg_hsv_cctrl_reg0                cctrl_reg0;
	union reg_hsv_cctrl_reg1                cctrl_reg1;
	union reg_hsv_cctrl_hue2hue_lut_0       cctrl_hue2hue_lut_0;
	union reg_hsv_cctrl_hue2hue_lut_1       cctrl_hue2hue_lut_1;
	union reg_hsv_cctrl_hue2hue_lut_2       cctrl_hue2hue_lut_2;
	union reg_hsv_cctrl_hue2hue_lut_3       cctrl_hue2hue_lut_3;
	union reg_hsv_cctrl_hue2hue_lut_4       cctrl_hue2hue_lut_4;
	union reg_hsv_cctrl_hue2hue_lut_5       cctrl_hue2hue_lut_5;
	union reg_hsv_cctrl_hue2sat_lut_0       cctrl_hue2sat_lut_0;
	union reg_hsv_cctrl_hue2sat_lut_1       cctrl_hue2sat_lut_1;
	union reg_hsv_cctrl_hue2sat_lut_2       cctrl_hue2sat_lut_2;
	union reg_hsv_cctrl_hue2sat_lut_3       cctrl_hue2sat_lut_3;
	union reg_hsv_cctrl_hue2sat_lut_4       cctrl_hue2sat_lut_4;
	union reg_hsv_cctrl_hue2sat_lut_5       cctrl_hue2sat_lut_5;
	union reg_hsv_cctrl_hue2int_lut_0       cctrl_hue2int_lut_0;
	union reg_hsv_cctrl_hue2int_lut_1       cctrl_hue2int_lut_1;
	union reg_hsv_cctrl_hue2int_lut_2       cctrl_hue2int_lut_2;
	union reg_hsv_cctrl_hue2int_lut_3       cctrl_hue2int_lut_3;
	union reg_hsv_cctrl_hue2int_lut_4       cctrl_hue2int_lut_4;
	union reg_hsv_cctrl_hue2int_lut_5       cctrl_hue2int_lut_5;
	union reg_hsv_cctrl_hue2edg_lut_0       cctrl_hue2edg_lut_0;
	union reg_hsv_cctrl_hue2edg_lut_1       cctrl_hue2edg_lut_1;
	union reg_hsv_cctrl_hue2edg_lut_2       cctrl_hue2edg_lut_2;
	union reg_hsv_cctrl_hue2edg_lut_3       cctrl_hue2edg_lut_3;
	union reg_hsv_cctrl_hue2edg_lut_4       cctrl_hue2edg_lut_4;
	union reg_hsv_cctrl_hue2edg_lut_5       cctrl_hue2edg_lut_5;
	union reg_hsv_cctrl_chroma_lut_0        cctrl_chroma_lut_0;
	union reg_hsv_cctrl_chroma_lut_1        cctrl_chroma_lut_1;
	union reg_hsv_shadow_rd_sel             shadow_rd_sel;
	union reg_hsv_cctrl_fcs2hue_lut_0       cctrl_fcs2hue_lut_0;
	union reg_hsv_cctrl_fcs2hue_lut_1       cctrl_fcs2hue_lut_1;
	union reg_hsv_cctrl_fcs2hue_lut_2       cctrl_fcs2hue_lut_2;
	union reg_hsv_cctrl_fcs2hue_lut_3       cctrl_fcs2hue_lut_3;
	union reg_hsv_cctrl_fcs2hue_lut_4       cctrl_fcs2hue_lut_4;
	union reg_hsv_cctrl_fcs2hue_lut_5       cctrl_fcs2hue_lut_5;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_ccm_t {
	union reg_isp_ccm_ccm_00                ccm_00;
	union reg_isp_ccm_ccm_01                ccm_01;
	union reg_isp_ccm_ccm_02                ccm_02;
	union reg_isp_ccm_ccm_10                ccm_10;
	union reg_isp_ccm_ccm_11                ccm_11;
	union reg_isp_ccm_ccm_12                ccm_12;
	union reg_isp_ccm_ccm_20                ccm_20;
	union reg_isp_ccm_ccm_21                ccm_21;
	union reg_isp_ccm_ccm_22                ccm_22;
	union reg_isp_ccm_ccm_ctrl              ccm_ctrl;
	union reg_isp_ccm_ccm_dbg               ccm_dbg;
	uint32_t                                _resv_0x2c[1];
	union reg_isp_ccm_dmy0                  dmy0;
	union reg_isp_ccm_dmy1                  dmy1;
	union reg_isp_ccm_dmy_r                 dmy_r;
	union reg_isp_ccm_ccm_overexp_str       ccm_overexp_str;
	union reg_isp_ccm_ccm_overexp_thr       ccm_overexp_thr;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_csi_bdg_t {
	union reg_isp_csi_bdg_bdg_top_ctrl      csi_bdg_top_ctrl;
	union reg_isp_csi_bdg_bdg_interrupt_ctrl  csi_bdg_interrupt_ctrl;
	union reg_isp_csi_bdg_bdg_dma_dpcm_mode  csi_bdg_dma_dpcm_mode;
	union reg_isp_csi_bdg_bdg_dma_ld_dpcm_mode  csi_bdg_dma_ld_dpcm_mode;
	union reg_isp_csi_bdg_ch0_size          ch0_size;
	union reg_isp_csi_bdg_ch1_size          ch1_size;
	union reg_isp_csi_bdg_ch2_size          ch2_size;
	union reg_isp_csi_bdg_ch3_size          ch3_size;
	union reg_isp_csi_bdg_ch0_crop_en       ch0_crop_en;
	union reg_isp_csi_bdg_ch0_horz_crop     ch0_horz_crop;
	union reg_isp_csi_bdg_ch0_vert_crop     ch0_vert_crop;
	union reg_isp_csi_bdg_ch0_blc_sum       ch0_blc_sum;
	union reg_isp_csi_bdg_ch1_crop_en       ch1_crop_en;
	union reg_isp_csi_bdg_ch1_horz_crop     ch1_horz_crop;
	union reg_isp_csi_bdg_ch1_vert_crop     ch1_vert_crop;
	union reg_isp_csi_bdg_ch1_blc_sum       ch1_blc_sum;
	union reg_isp_csi_bdg_ch2_crop_en       ch2_crop_en;
	union reg_isp_csi_bdg_ch2_horz_crop     ch2_horz_crop;
	union reg_isp_csi_bdg_ch2_vert_crop     ch2_vert_crop;
	union reg_isp_csi_bdg_ch2_blc_sum       ch2_blc_sum;
	union reg_isp_csi_bdg_ch3_crop_en       ch3_crop_en;
	union reg_isp_csi_bdg_ch3_horz_crop     ch3_horz_crop;
	union reg_isp_csi_bdg_ch3_vert_crop     ch3_vert_crop;
	union reg_isp_csi_bdg_ch3_blc_sum       ch3_blc_sum;
	union reg_isp_csi_bdg_pat_gen_ctrl      csi_pat_gen_ctrl;
	union reg_isp_csi_bdg_pat_idx_ctrl      csi_pat_idx_ctrl;
	union reg_isp_csi_bdg_pat_color_0       csi_pat_color_0;
	union reg_isp_csi_bdg_pat_color_1       csi_pat_color_1;
	union reg_isp_csi_bdg_background_color_0  csi_background_color_0;
	union reg_isp_csi_bdg_background_color_1  csi_background_color_1;
	union reg_isp_csi_bdg_fix_color_0       csi_fix_color_0;
	union reg_isp_csi_bdg_fix_color_1       csi_fix_color_1;
	union reg_isp_csi_bdg_mde_v_size        csi_mde_v_size;
	union reg_isp_csi_bdg_mde_h_size        csi_mde_h_size;
	union reg_isp_csi_bdg_fde_v_size        csi_fde_v_size;
	union reg_isp_csi_bdg_fde_h_size        csi_fde_h_size;
	union reg_isp_csi_bdg_hsync_ctrl        csi_hsync_ctrl;
	union reg_isp_csi_bdg_vsync_ctrl        csi_vsync_ctrl;
	union reg_isp_csi_bdg_tgen_tt_size      csi_tgen_tt_size;
	union reg_isp_csi_bdg_line_intp_height_0  line_intp_height_0;
	union reg_isp_csi_bdg_ch0_debug_0       ch0_debug_0;
	union reg_isp_csi_bdg_ch0_debug_1       ch0_debug_1;
	union reg_isp_csi_bdg_ch0_debug_2       ch0_debug_2;
	union reg_isp_csi_bdg_ch0_debug_3       ch0_debug_3;
	union reg_isp_csi_bdg_ch1_debug_0       ch1_debug_0;
	union reg_isp_csi_bdg_ch1_debug_1       ch1_debug_1;
	union reg_isp_csi_bdg_ch1_debug_2       ch1_debug_2;
	union reg_isp_csi_bdg_ch1_debug_3       ch1_debug_3;
	union reg_isp_csi_bdg_ch2_debug_0       ch2_debug_0;
	union reg_isp_csi_bdg_ch2_debug_1       ch2_debug_1;
	union reg_isp_csi_bdg_ch2_debug_2       ch2_debug_2;
	union reg_isp_csi_bdg_ch2_debug_3       ch2_debug_3;
	union reg_isp_csi_bdg_ch3_debug_0       ch3_debug_0;
	union reg_isp_csi_bdg_ch3_debug_1       ch3_debug_1;
	union reg_isp_csi_bdg_ch3_debug_2       ch3_debug_2;
	union reg_isp_csi_bdg_ch3_debug_3       ch3_debug_3;
	union reg_isp_csi_bdg_interrupt_status_0  interrupt_status_0;
	union reg_isp_csi_bdg_interrupt_status_1  interrupt_status_1;
	union reg_isp_csi_bdg_bdg_debug         bdg_debug;
	union reg_isp_csi_bdg_out_vsync_line_delay  csi_out_vsync_line_delay;
	union reg_isp_csi_bdg_wr_urgent_ctrl    csi_wr_urgent_ctrl;
	union reg_isp_csi_bdg_rd_urgent_ctrl    csi_rd_urgent_ctrl;
	union reg_isp_csi_bdg_dummy             csi_dummy;
	union reg_isp_csi_bdg_line_intp_height_1  line_intp_height_1;
	union reg_isp_csi_bdg_slice_line_intp_height_0  slice_line_intp_height_0;
	union reg_isp_csi_bdg_slice_line_intp_height_1  slice_line_intp_height_1;
	union reg_isp_csi_bdg_bayer_type_clk_gate_yuv_swap  bayer_type_clk_gate_yuv_swap;
	uint32_t                                _resv_0x10c[1];
	union reg_isp_csi_bdg_wdma_ch0_crop_en  wdma_ch0_crop_en;
	union reg_isp_csi_bdg_wdma_ch0_horz_crop  wdma_ch0_horz_crop;
	union reg_isp_csi_bdg_wdma_ch0_vert_crop  wdma_ch0_vert_crop;
	uint32_t                                _resv_0x11c[1];
	union reg_isp_csi_bdg_wdma_ch1_crop_en  wdma_ch1_crop_en;
	union reg_isp_csi_bdg_wdma_ch1_horz_crop  wdma_ch1_horz_crop;
	union reg_isp_csi_bdg_wdma_ch1_vert_crop  wdma_ch1_vert_crop;
	uint32_t                                _resv_0x12c[1];
	union reg_isp_csi_bdg_wdma_ch2_crop_en  wdma_ch2_crop_en;
	union reg_isp_csi_bdg_wdma_ch2_horz_crop  wdma_ch2_horz_crop;
	union reg_isp_csi_bdg_wdma_ch2_vert_crop  wdma_ch2_vert_crop;
	uint32_t                                _resv_0x13c[1];
	union reg_isp_csi_bdg_wdma_ch3_crop_en  wdma_ch3_crop_en;
	union reg_isp_csi_bdg_wdma_ch3_horz_crop  wdma_ch3_horz_crop;
	union reg_isp_csi_bdg_wdma_ch3_vert_crop  wdma_ch3_vert_crop;
	uint32_t                                _resv_0x14c[1];
	union reg_isp_csi_bdg_trig_dly_control_0  trig_dly_control_0;
	union reg_isp_csi_bdg_trig_dly_control_1  trig_dly_control_1;
	union reg_isp_csi_bdg_bayer_type        bayer_type;
	uint32_t                                _resv_0x15c[1];
	union reg_isp_csi_bdg_ch0_ai_isp_control  ch0_ai_isp_control;
	union reg_isp_csi_bdg_ch0_ai_isp_transform  ch0_ai_isp_transform;
	union reg_isp_csi_bdg_ai_isp_debug_status_ch0  ai_isp_debug_status_ch0;
	uint32_t                                _resv_0x16c[1];
	union reg_isp_csi_bdg_ch1_ai_isp_control  ch1_ai_isp_control;
	union reg_isp_csi_bdg_ch1_ai_isp_transform  ch1_ai_isp_transform;
	union reg_isp_csi_bdg_ai_isp_debug_status_ch1  ai_isp_debug_status_ch1;
	uint32_t                                _resv_0x17c[1];
	union reg_isp_csi_bdg_ch2_ai_isp_control  ch2_ai_isp_control;
	union reg_isp_csi_bdg_ch2_ai_isp_transform  ch2_ai_isp_transform;
	union reg_isp_csi_bdg_ai_isp_debug_status_ch2  ai_isp_debug_status_ch2;
	uint32_t                                _resv_0x18c[1];
	union reg_isp_csi_bdg_ch3_ai_isp_control  ch3_ai_isp_control;
	union reg_isp_csi_bdg_ch3_ai_isp_transform  ch3_ai_isp_transform;
	union reg_isp_csi_bdg_ai_isp_debug_status_ch3  ai_isp_debug_status_ch3;
	union reg_isp_csi_bdg_ch_dma_420_cfg    ch_dma_420_cfg;
	union reg_isp_csi_bdg_bdg_dma_dpcm_ctrl  csi_bdg_dma_dpcm_ctrl;
	union reg_isp_csi_bdg_bdg_dma_dpcm_ctrl_2  csi_bdg_dma_dpcm_ctrl_2;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_csi_bdg_fe1_t {
	union reg_isp_csi_bdg_fe1_bdg_top_ctrl  csi_bdg_top_ctrl;
	union reg_isp_csi_bdg_fe1_bdg_interrupt_ctrl  csi_bdg_interrupt_ctrl;
	union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_mode  csi_bdg_dma_dpcm_mode;
	union reg_isp_csi_bdg_fe1_bdg_dma_ld_dpcm_mode  csi_bdg_dma_ld_dpcm_mode;
	union reg_isp_csi_bdg_fe1_ch0_size      ch0_size;
	uint32_t                                _resv_0x14[3];
	union reg_isp_csi_bdg_fe1_ch0_crop_en   ch0_crop_en;
	union reg_isp_csi_bdg_fe1_ch0_horz_crop  ch0_horz_crop;
	union reg_isp_csi_bdg_fe1_ch0_vert_crop  ch0_vert_crop;
	union reg_isp_csi_bdg_fe1_ch0_blc_sum   ch0_blc_sum;
	uint32_t                                _resv_0x30[12];
	union reg_isp_csi_bdg_fe1_pat_gen_ctrl  csi_pat_gen_ctrl;
	union reg_isp_csi_bdg_fe1_pat_idx_ctrl  csi_pat_idx_ctrl;
	union reg_isp_csi_bdg_fe1_pat_color_0   csi_pat_color_0;
	union reg_isp_csi_bdg_fe1_pat_color_1   csi_pat_color_1;
	union reg_isp_csi_bdg_fe1_background_color_0  csi_background_color_0;
	union reg_isp_csi_bdg_fe1_background_color_1  csi_background_color_1;
	union reg_isp_csi_bdg_fe1_fix_color_0   csi_fix_color_0;
	union reg_isp_csi_bdg_fe1_fix_color_1   csi_fix_color_1;
	union reg_isp_csi_bdg_fe1_mde_v_size    csi_mde_v_size;
	union reg_isp_csi_bdg_fe1_mde_h_size    csi_mde_h_size;
	union reg_isp_csi_bdg_fe1_fde_v_size    csi_fde_v_size;
	union reg_isp_csi_bdg_fe1_fde_h_size    csi_fde_h_size;
	union reg_isp_csi_bdg_fe1_hsync_ctrl    csi_hsync_ctrl;
	union reg_isp_csi_bdg_fe1_vsync_ctrl    csi_vsync_ctrl;
	union reg_isp_csi_bdg_fe1_tgen_tt_size  csi_tgen_tt_size;
	union reg_isp_csi_bdg_fe1_line_intp_height_0  line_intp_height_0;
	union reg_isp_csi_bdg_fe1_ch0_debug_0   ch0_debug_0;
	union reg_isp_csi_bdg_fe1_ch0_debug_1   ch0_debug_1;
	union reg_isp_csi_bdg_fe1_ch0_debug_2   ch0_debug_2;
	union reg_isp_csi_bdg_fe1_ch0_debug_3   ch0_debug_3;
	uint32_t                                _resv_0xb0[12];
	union reg_isp_csi_bdg_fe1_interrupt_status_0  interrupt_status_0;
	union reg_isp_csi_bdg_fe1_interrupt_status_1  interrupt_status_1;
	union reg_isp_csi_bdg_fe1_bdg_debug     bdg_debug;
	union reg_isp_csi_bdg_fe1_out_vsync_line_delay  csi_out_vsync_line_delay;
	union reg_isp_csi_bdg_fe1_wr_urgent_ctrl  csi_wr_urgent_ctrl;
	union reg_isp_csi_bdg_fe1_rd_urgent_ctrl  csi_rd_urgent_ctrl;
	union reg_isp_csi_bdg_fe1_dummy         csi_dummy;
	uint32_t                                _resv_0xfc[1];
	union reg_isp_csi_bdg_fe1_slice_line_intp_height_0  slice_line_intp_height_0;
	uint32_t                                _resv_0x104[1];
	union reg_isp_csi_bdg_fe1_bayer_type_clk_gate_yuv_swap  bayer_type_clk_gate_yuv_swap;
	uint32_t                                _resv_0x10c[1];
	union reg_isp_csi_bdg_fe1_wdma_ch0_crop_en  wdma_ch0_crop_en;
	union reg_isp_csi_bdg_fe1_wdma_ch0_horz_crop  wdma_ch0_horz_crop;
	union reg_isp_csi_bdg_fe1_wdma_ch0_vert_crop  wdma_ch0_vert_crop;
	uint32_t                                _resv_0x11c[13];
	union reg_isp_csi_bdg_fe1_trig_dly_control_0  trig_dly_control_0;
	union reg_isp_csi_bdg_fe1_trig_dly_control_1  trig_dly_control_1;
	union reg_isp_csi_bdg_fe1_bayer_type    bayer_type;
	uint32_t                                _resv_0x15c[1];
	union reg_isp_csi_bdg_fe1_ch0_ai_isp_control  ch0_ai_isp_control;
	union reg_isp_csi_bdg_fe1_ch0_ai_isp_transform  ch0_ai_isp_transform;
	union reg_isp_csi_bdg_fe1_ai_isp_debug_status_ch0  ai_isp_debug_status_ch0;
	uint32_t                                _resv_0x16c[12];
	union reg_isp_csi_bdg_fe1_ch_dma_420_cfg  ch_dma_420_cfg;
	union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_ctrl  csi_bdg_dma_dpcm_ctrl;
	union reg_isp_csi_bdg_fe1_bdg_dma_dpcm_ctrl_2  csi_bdg_dma_dpcm_ctrl_2;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_dma_ctl_t {
	union reg_isp_dma_ctl_sys_control       sys_control;
	union reg_isp_dma_ctl_base_addr         base_addr;
	union reg_isp_dma_ctl_dma_seglen        dma_seglen;
	union reg_isp_dma_ctl_dma_stride        dma_stride;
	union reg_isp_dma_ctl_dma_segnum        dma_segnum;
	union reg_isp_dma_ctl_dma_status        dma_status;
	union reg_isp_dma_ctl_dma_slicesize     dma_slicesize;
	union reg_isp_dma_ctl_dma_dummy         dma_dummy;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_dpc_t {
	union reg_isp_dpc_base_config           base_config;
	union reg_isp_dpc_dark_threshold0       dark_threshold0;
	union reg_isp_dpc_dark_threshold1       dark_threshold1;
	union reg_isp_dpc_dark_threshold2       dark_threshold2;
	union reg_isp_dpc_bright_threshold0     bright_threshold0;
	union reg_isp_dpc_bright_threshold1     bright_threshold1;
	union reg_isp_dpc_bright_threshold2     bright_threshold2;
	union reg_isp_dpc_threshold_offset      threshold_offset;
	union reg_isp_dpc_outlier_cnt           outlier_cnt;
	union reg_isp_dpc_outlier_config        outlier_config;
	union reg_isp_dpc_ge_config             ge_config;
	union reg_isp_dpc_ge_threshold0         ge_threshold0;
	union reg_isp_dpc_ge_threshold1         ge_threshold1;
	union reg_isp_dpc_ge_threshold1_0       ge_threshold1_0;
	union reg_isp_dpc_ge_threshold1_1       ge_threshold1_1;
	union reg_isp_dpc_ge_threshold2_0       ge_threshold2_0;
	union reg_isp_dpc_ge_threshold2_1       ge_threshold2_1;
	union reg_isp_dpc_shdw_read_sel         shdw_read_sel;
	union reg_isp_dpc_spc_config            spc_config;
	union reg_isp_dpc_sw_read_0             sw_read_0;
	union reg_isp_dpc_write_mem             write_mem;
	union reg_isp_dpc_write_mem_st_addr     write_mem_st_addr;
	union reg_isp_dpc_auto_cg_en            auto_cg_en;
	union reg_isp_dpc_sw_read_1             sw_read_1;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_lsc_t {
	union reg_isp_lsc_sc_wrap_0             sc_wrap_0;
	union reg_isp_lsc_sc_wrap_1             sc_wrap_1;
	uint32_t                                _resv_0x8[1];
	union reg_isp_lsc_sc_wrap_3             sc_wrap_3;
	union reg_isp_lsc_sc_wrap_4             sc_wrap_4;
	union reg_isp_lsc_sc_wrap_5             sc_wrap_5;
	union reg_isp_lsc_sc_wrap_6             sc_wrap_6;
	union reg_isp_lsc_sc_wrap_7             sc_wrap_7;
	union reg_isp_lsc_sc_wrap_8             sc_wrap_8;
	union reg_isp_lsc_sc_wrap_9             sc_wrap_9;
	union reg_isp_lsc_sc_wrap_10            sc_wrap_10;
	union reg_isp_lsc_sc_wrap_11            sc_wrap_11;
	union reg_isp_lsc_sc_wrap_12            sc_wrap_12;
	union reg_isp_lsc_sc_wrap_13            sc_wrap_13;
	union reg_isp_lsc_sc_wrap_14            sc_wrap_14;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_lscr_t {
	union reg_isp_lscr_sc_wrap_0            sc_wrap_0;
	union reg_isp_lscr_sc_wrap_1            sc_wrap_1;
	uint32_t                                _resv_0x8[1];
	union reg_isp_lscr_sc_wrap_3            sc_wrap_3;
	union reg_isp_lscr_sc_wrap_4            sc_wrap_4;
	union reg_isp_lscr_sc_wrap_5            sc_wrap_5;
	union reg_isp_lscr_sc_wrap_6            sc_wrap_6;
	union reg_isp_lscr_sc_wrap_7            sc_wrap_7;
	union reg_isp_lscr_sc_wrap_8            sc_wrap_8;
	union reg_isp_lscr_sc_wrap_9            sc_wrap_9;
	union reg_isp_lscr_sc_wrap_10           sc_wrap_10;
	union reg_isp_lscr_sc_wrap_11           sc_wrap_11;
	union reg_isp_lscr_sc_wrap_12           sc_wrap_12;
	union reg_isp_lscr_sc_wrap_13           sc_wrap_13;
	union reg_isp_lscr_sc_wrap_14           sc_wrap_14;
	union reg_isp_lscr_sc_wrap_15           sc_wrap_15;
	union reg_isp_lscr_sc_wrap_16           sc_wrap_16;
	union reg_isp_lscr_sc_wrap_17           sc_wrap_17;
	union reg_isp_lscr_sc_wrap_18           sc_wrap_18;
	union reg_isp_lscr_sc_wrap_19           sc_wrap_19;
	union reg_isp_lscr_sc_wrap_20           sc_wrap_20;
	union reg_isp_lscr_sc_wrap_21           sc_wrap_21;
	union reg_isp_lscr_sc_wrap_22           sc_wrap_22;
	union reg_isp_lscr_sc_wrap_23           sc_wrap_23;
	union reg_isp_lscr_sc_wrap_24           sc_wrap_24;
	union reg_isp_lscr_sc_wrap_25           sc_wrap_25;
	union reg_isp_lscr_sc_wrap_26           sc_wrap_26;
	union reg_isp_lscr_sc_wrap_27           sc_wrap_27;
	union reg_isp_lscr_sc_wrap_28           sc_wrap_28;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_rdma_core_t {
	union reg_rdma_core_shadow_rd_sel       shadow_rd_sel;
	union reg_rdma_core_ip_disable          ip_disable;
	uint32_t                                _resv_0x8[1];
	union reg_rdma_core_up_ring_base        up_ring_base;
	union reg_rdma_core_norm_status0        norm_status0;
	union reg_rdma_core_norm_status1        norm_status1;
	union reg_rdma_core_ring_buffer_en      ring_buffer_en;
	uint32_t                                _resv_0x1c[1];
	union reg_rdma_core_norm_perf           norm_perf;
	union reg_rdma_core_ar_priority_sel     ar_priority_sel;
	union reg_rdma_core_ring_patch_enable   ring_patch_enable;
	union reg_rdma_core_set_ring_base       set_ring_base;
	union reg_rdma_core_ring_base_addr_l    ring_base_addr_l;
	union reg_rdma_core_ring_base_addr_h    ring_base_addr_h;
	uint32_t                                _resv_0x38[18];
	union reg_rdma_core_ring_buffer_size0   ring_buffer_size0;
	union reg_rdma_core_ring_buffer_size1   ring_buffer_size1;
	union reg_rdma_core_ring_buffer_size2   ring_buffer_size2;
	union reg_rdma_core_ring_buffer_size3   ring_buffer_size3;
	union reg_rdma_core_ring_buffer_size4   ring_buffer_size4;
	union reg_rdma_core_ring_buffer_size5   ring_buffer_size5;
	union reg_rdma_core_ring_buffer_size6   ring_buffer_size6;
	union reg_rdma_core_ring_buffer_size7   ring_buffer_size7;
	union reg_rdma_core_ring_buffer_size8   ring_buffer_size8;
	union reg_rdma_core_ring_buffer_size9   ring_buffer_size9;
	union reg_rdma_core_ring_buffer_size10  ring_buffer_size10;
	union reg_rdma_core_ring_buffer_size11  ring_buffer_size11;
	union reg_rdma_core_ring_buffer_size12  ring_buffer_size12;
	union reg_rdma_core_ring_buffer_size13  ring_buffer_size13;
	union reg_rdma_core_ring_buffer_size14  ring_buffer_size14;
	union reg_rdma_core_ring_buffer_size15  ring_buffer_size15;
	uint32_t                                _resv_0xc0[16];
	union reg_rdma_core_next_dma_addr_sts0  next_dma_addr_sts0;
	union reg_rdma_core_next_dma_addr_sts1  next_dma_addr_sts1;
	union reg_rdma_core_next_dma_addr_sts2  next_dma_addr_sts2;
	union reg_rdma_core_next_dma_addr_sts3  next_dma_addr_sts3;
	union reg_rdma_core_next_dma_addr_sts4  next_dma_addr_sts4;
	union reg_rdma_core_next_dma_addr_sts5  next_dma_addr_sts5;
	union reg_rdma_core_next_dma_addr_sts6  next_dma_addr_sts6;
	union reg_rdma_core_next_dma_addr_sts7  next_dma_addr_sts7;
	union reg_rdma_core_next_dma_addr_sts8  next_dma_addr_sts8;
	union reg_rdma_core_next_dma_addr_sts9  next_dma_addr_sts9;
	union reg_rdma_core_next_dma_addr_sts10  next_dma_addr_sts10;
	union reg_rdma_core_next_dma_addr_sts11  next_dma_addr_sts11;
	union reg_rdma_core_next_dma_addr_sts12  next_dma_addr_sts12;
	union reg_rdma_core_next_dma_addr_sts13  next_dma_addr_sts13;
	union reg_rdma_core_next_dma_addr_sts14  next_dma_addr_sts14;
	union reg_rdma_core_next_dma_addr_sts15  next_dma_addr_sts15;
	union reg_rdma_core_ring_addr_low0      ring_addr_low0;
	union reg_rdma_core_ring_addr_low1      ring_addr_low1;
	union reg_rdma_core_ring_addr_low2      ring_addr_low2;
	union reg_rdma_core_ring_addr_low3      ring_addr_low3;
	union reg_rdma_core_ring_addr_low4      ring_addr_low4;
	union reg_rdma_core_ring_addr_low5      ring_addr_low5;
	union reg_rdma_core_ring_addr_low6      ring_addr_low6;
	union reg_rdma_core_ring_addr_low7      ring_addr_low7;
	union reg_rdma_core_ring_addr_low8      ring_addr_low8;
	union reg_rdma_core_ring_addr_low9      ring_addr_low9;
	union reg_rdma_core_ring_addr_low10     ring_addr_low10;
	union reg_rdma_core_ring_addr_low11     ring_addr_low11;
	union reg_rdma_core_ring_addr_low12     ring_addr_low12;
	union reg_rdma_core_ring_addr_low13     ring_addr_low13;
	union reg_rdma_core_ring_addr_low14     ring_addr_low14;
	union reg_rdma_core_ring_addr_low15     ring_addr_low15;
	union reg_rdma_core_ring_addr_up0       ring_addr_up0;
	union reg_rdma_core_ring_addr_up1       ring_addr_up1;
	union reg_rdma_core_ring_addr_up2       ring_addr_up2;
	union reg_rdma_core_ring_addr_up3       ring_addr_up3;
	union reg_rdma_core_ring_addr_up4       ring_addr_up4;
	union reg_rdma_core_ring_addr_up5       ring_addr_up5;
	union reg_rdma_core_ring_addr_up6       ring_addr_up6;
	union reg_rdma_core_ring_addr_up7       ring_addr_up7;
	union reg_rdma_core_ring_addr_up8       ring_addr_up8;
	union reg_rdma_core_ring_addr_up9       ring_addr_up9;
	union reg_rdma_core_ring_addr_up10      ring_addr_up10;
	union reg_rdma_core_ring_addr_up11      ring_addr_up11;
	union reg_rdma_core_ring_addr_up12      ring_addr_up12;
	union reg_rdma_core_ring_addr_up13      ring_addr_up13;
	union reg_rdma_core_ring_addr_up14      ring_addr_up14;
	union reg_rdma_core_ring_addr_up15      ring_addr_up15;
	union reg_rdma_core_ring_bdr_lmt_en     ring_bdr_lmt_en;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_top_t {
	union reg_isp_top_int_event0            int_event0;
	union reg_isp_top_int_event1            int_event1;
	union reg_isp_top_int_event2            int_event2;
	union reg_isp_top_error_sts             error_sts;
	union reg_isp_top_int_event0_en         int_event0_en;
	union reg_isp_top_int_event1_en         int_event1_en;
	union reg_isp_top_int_event2_en         int_event2_en;
	uint32_t                                _resv_0x1c[1];
	union reg_isp_top_sw_ctrl_0             sw_ctrl_0;
	union reg_isp_top_sw_ctrl_1             sw_ctrl_1;
	union reg_isp_top_ctrl_mode_sel0        ctrl_mode_sel0;
	union reg_isp_top_ctrl_mode_sel1        ctrl_mode_sel1;
	union reg_isp_top_scenarios_ctrl        scenarios_ctrl;
	union reg_isp_top_sw_rst                sw_rst;
	union reg_isp_top_blk_idle              blk_idle;
	union reg_isp_top_blk_idle_enable       blk_idle_enable;
	union reg_isp_top_dbus0                 dbus0;
	union reg_isp_top_dbus1                 dbus1;
	union reg_isp_top_dbus2                 dbus2;
	union reg_isp_top_dbus3                 dbus3;
	union reg_isp_top_force_int             force_int;
	union reg_isp_top_dummy                 dummy;
	union reg_isp_top_dbus4                 dbus4;
	union reg_isp_top_ip_enable1            ip_enable1;
	union reg_isp_top_ip_enable2            ip_enable2;
	union reg_isp_top_ip_enable3            ip_enable3;
	union reg_isp_top_cmdq_ctrl             cmdq_ctrl;
	union reg_isp_top_cmdq_trig             cmdq_trig;
	union reg_isp_top_trig_cnt              trig_cnt;
	union reg_isp_top_svn_version           svn_version;
	union reg_isp_top_timestamp             timestamp;
	uint32_t                                _resv_0x7c[1];
	union reg_isp_top_sclie_enable          sclie_enable;
	union reg_isp_top_w_slice_thresh_main   w_slice_thresh_main;
	uint32_t                                _resv_0x88[2];
	union reg_isp_top_r_slice_thresh_main   r_slice_thresh_main;
	uint32_t                                _resv_0x94[2];
	union reg_isp_top_vi_sel_frame_valid    vi_sel_frame_valid;
	union reg_isp_top_first_frame           first_frame;
	union reg_isp_top_int_event0_line_spliter  int_event0_line_spliter;
	uint32_t                                _resv_0xa8[3];
	union reg_isp_top_int_event0_en_line_spliter  int_event0_en_line_spliter;
	uint32_t                                _resv_0xb8[7];
	union reg_isp_top_blk_idle_1            blk_idle_1;
	uint32_t                                _resv_0xd8[2];
	union reg_isp_top_apb_gating_en         apb_gating_en;
	union reg_isp_top_dma_share_en          dma_share_en;
	union reg_isp_top_tile_mode_ctrl        tile_mode_ctrl;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_wdma_core_t {
	union reg_wdma_core_shadow_rd_sel       shadow_rd_sel;
	union reg_wdma_core_ip_disable          ip_disable;
	union reg_wdma_core_disable_seglen      disable_seglen;
	union reg_wdma_core_up_ring_base        up_ring_base;
	union reg_wdma_core_norm_status0        norm_status0;
	union reg_wdma_core_norm_status1        norm_status1;
	union reg_wdma_core_ring_buffer_en      ring_buffer_en;
	uint32_t                                _resv_0x1c[1];
	union reg_wdma_core_norm_perf           norm_perf;
	uint32_t                                _resv_0x24[1];
	union reg_wdma_core_ring_patch_enable   ring_patch_enable;
	union reg_wdma_core_set_ring_base       set_ring_base;
	union reg_wdma_core_ring_base_addr_l    ring_base_addr_l;
	union reg_wdma_core_ring_base_addr_h    ring_base_addr_h;
	uint32_t                                _resv_0x38[18];
	union reg_wdma_core_ring_buffer_size0   ring_buffer_size0;
	union reg_wdma_core_ring_buffer_size1   ring_buffer_size1;
	union reg_wdma_core_ring_buffer_size2   ring_buffer_size2;
	union reg_wdma_core_ring_buffer_size3   ring_buffer_size3;
	union reg_wdma_core_ring_buffer_size4   ring_buffer_size4;
	union reg_wdma_core_ring_buffer_size5   ring_buffer_size5;
	union reg_wdma_core_ring_buffer_size6   ring_buffer_size6;
	union reg_wdma_core_ring_buffer_size7   ring_buffer_size7;
	union reg_wdma_core_ring_buffer_size8   ring_buffer_size8;
	union reg_wdma_core_ring_buffer_size9   ring_buffer_size9;
	union reg_wdma_core_ring_buffer_size10  ring_buffer_size10;
	union reg_wdma_core_ring_buffer_size11  ring_buffer_size11;
	union reg_wdma_core_ring_buffer_size12  ring_buffer_size12;
	union reg_wdma_core_ring_buffer_size13  ring_buffer_size13;
	union reg_wdma_core_ring_buffer_size14  ring_buffer_size14;
	union reg_wdma_core_ring_buffer_size15  ring_buffer_size15;
	uint32_t                                _resv_0xc0[16];
	union reg_wdma_core_next_dma_addr_sts0  next_dma_addr_sts0;
	union reg_wdma_core_next_dma_addr_sts1  next_dma_addr_sts1;
	union reg_wdma_core_next_dma_addr_sts2  next_dma_addr_sts2;
	union reg_wdma_core_next_dma_addr_sts3  next_dma_addr_sts3;
	union reg_wdma_core_next_dma_addr_sts4  next_dma_addr_sts4;
	union reg_wdma_core_next_dma_addr_sts5  next_dma_addr_sts5;
	union reg_wdma_core_next_dma_addr_sts6  next_dma_addr_sts6;
	union reg_wdma_core_next_dma_addr_sts7  next_dma_addr_sts7;
	union reg_wdma_core_next_dma_addr_sts8  next_dma_addr_sts8;
	union reg_wdma_core_next_dma_addr_sts9  next_dma_addr_sts9;
	union reg_wdma_core_next_dma_addr_sts10  next_dma_addr_sts10;
	union reg_wdma_core_next_dma_addr_sts11  next_dma_addr_sts11;
	union reg_wdma_core_next_dma_addr_sts12  next_dma_addr_sts12;
	union reg_wdma_core_next_dma_addr_sts13  next_dma_addr_sts13;
	union reg_wdma_core_next_dma_addr_sts14  next_dma_addr_sts14;
	union reg_wdma_core_next_dma_addr_sts15  next_dma_addr_sts15;
	union reg_wdma_core_ring_addr_low0      ring_addr_low0;
	union reg_wdma_core_ring_addr_low1      ring_addr_low1;
	union reg_wdma_core_ring_addr_low2      ring_addr_low2;
	union reg_wdma_core_ring_addr_low3      ring_addr_low3;
	union reg_wdma_core_ring_addr_low4      ring_addr_low4;
	union reg_wdma_core_ring_addr_low5      ring_addr_low5;
	union reg_wdma_core_ring_addr_low6      ring_addr_low6;
	union reg_wdma_core_ring_addr_low7      ring_addr_low7;
	union reg_wdma_core_ring_addr_low8      ring_addr_low8;
	union reg_wdma_core_ring_addr_low9      ring_addr_low9;
	union reg_wdma_core_ring_addr_low10     ring_addr_low10;
	union reg_wdma_core_ring_addr_low11     ring_addr_low11;
	union reg_wdma_core_ring_addr_low12     ring_addr_low12;
	union reg_wdma_core_ring_addr_low13     ring_addr_low13;
	union reg_wdma_core_ring_addr_low14     ring_addr_low14;
	union reg_wdma_core_ring_addr_low15     ring_addr_low15;
	union reg_wdma_core_ring_addr_up0       ring_addr_up0;
	union reg_wdma_core_ring_addr_up1       ring_addr_up1;
	union reg_wdma_core_ring_addr_up2       ring_addr_up2;
	union reg_wdma_core_ring_addr_up3       ring_addr_up3;
	union reg_wdma_core_ring_addr_up4       ring_addr_up4;
	union reg_wdma_core_ring_addr_up5       ring_addr_up5;
	union reg_wdma_core_ring_addr_up6       ring_addr_up6;
	union reg_wdma_core_ring_addr_up7       ring_addr_up7;
	union reg_wdma_core_ring_addr_up8       ring_addr_up8;
	union reg_wdma_core_ring_addr_up9       ring_addr_up9;
	union reg_wdma_core_ring_addr_up10      ring_addr_up10;
	union reg_wdma_core_ring_addr_up11      ring_addr_up11;
	union reg_wdma_core_ring_addr_up12      ring_addr_up12;
	union reg_wdma_core_ring_addr_up13      ring_addr_up13;
	union reg_wdma_core_ring_addr_up14      ring_addr_up14;
	union reg_wdma_core_ring_addr_up15      ring_addr_up15;
	union reg_wdma_core_ring_bdr_lmt_en     ring_bdr_lmt_en;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ldci_t {
	union reg_ldci_ldci_ctl                 ldci_ctl;
	union reg_ldci_ldci_reciprocal_0        ldci_reciprocal_0;
	union reg_ldci_ldci_luma_prot_lut0      ldci_luma_prot_lut0;
	union reg_ldci_ldci_luma_prot_lut1      ldci_luma_prot_lut1;
	union reg_ldci_ldci_luma_prot_lut2      ldci_luma_prot_lut2;
	union reg_ldci_ldci_luma_prot_lut3      ldci_luma_prot_lut3;
	union reg_ldci_ldci_luma_prot_lut4      ldci_luma_prot_lut4;
	union reg_ldci_ldci_blk_num             ldci_blk_num;
	union reg_ldci_ldci_blk_size            ldci_blk_size;
	union reg_ldci_ldci_reciprocal_1        ldci_reciprocal_1;
	union reg_ldci_ldci_tile_mode_downward_restrict  ldci_tile_mode_downward_restrict;
	union reg_ldci_ldci_luma_gain_lut0      ldci_luma_gain_lut0;
	union reg_ldci_ldci_luma_gain_lut1      ldci_luma_gain_lut1;
	union reg_ldci_ldci_luma_gain_lut2      ldci_luma_gain_lut2;
	union reg_ldci_ldci_thr                 ldci_thr;
	union reg_ldci_ldci_diff_gain_lut_l0    ldci_diff_gain_lut_l0;
	union reg_ldci_ldci_diff_gain_lut_l1    ldci_diff_gain_lut_l1;
	union reg_ldci_ldci_diff_gain_lut_r0    ldci_diff_gain_lut_r0;
	union reg_ldci_ldci_diff_gain_lut_r1    ldci_diff_gain_lut_r1;
	union reg_ldci_ldci_roi_ctl             ldci_roi_ctl;
	union reg_ldci_ldci_roi_axis_0          ldci_roi_axis_0;
	union reg_ldci_ldci_roi_axis_1          ldci_roi_axis_1;
	union reg_ldci_ldci_hw_ctl              ldci_hw_ctl;
	union reg_ldci_ldci_dma_stat            ldci_dma_stat;
	union reg_ldci_ldci_crop_width          ldci_crop_width;
	union reg_ldci_ldci_crop_height         ldci_crop_height;
	union reg_ldci_ldci_crop_enable         ldci_crop_enable;
	union reg_ldci_ldci_lmap_wdma_base_h    ldci_lmap_wdma_base_h;
	union reg_ldci_ldci_lmap_wdma_base_l    ldci_lmap_wdma_base_l;
	union reg_ldci_ldci_hist_wdma_base_h    ldci_hist_wdma_base_h;
	union reg_ldci_ldci_hist_wdma_base_l    ldci_hist_wdma_base_l;
	union reg_ldci_ldci_lmap_seglen         ldci_lmap_seglen;
	union reg_ldci_ldci_lmap_stride         ldci_lmap_stride;
	union reg_ldci_ldci_lmap_segnum         ldci_lmap_segnum;
	union reg_ldci_ldci_tile_mode_padding   ldci_tile_mode_padding;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_ldci_map_lut_t {
	union reg_ldci_map_lut_ldci_map_ctl     ldci_map_ctl;
	union reg_ldci_map_lut_ldci_rw_ctl      ldci_rw_ctl;
	union reg_ldci_map_lut_ldci_map_sw_ctl  ldci_map_sw_ctl;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_matf_t {
	union reg_matf_0                        reg_0;
	union reg_matf_1                        reg_1;
	union reg_matf_2                        reg_2;
	union reg_matf_3                        reg_3;
	union reg_matf_4                        reg_4;
	union reg_matf_5                        reg_5;
	union reg_matf_6                        reg_6;
	union reg_matf_7                        reg_7;
	union reg_matf_8                        reg_8;
	union reg_matf_9                        reg_9;
	union reg_matf_10                       reg_10;
	union reg_matf_11                       reg_11;
	union reg_matf_12                       reg_12;
	union reg_matf_13                       reg_13;
	union reg_matf_14                       reg_14;
	union reg_matf_15                       reg_15;
	union reg_matf_16                       reg_16;
	union reg_matf_17                       reg_17;
	union reg_matf_18                       reg_18;
	union reg_matf_19                       reg_19;
	union reg_matf_20                       reg_20;
	union reg_matf_21                       reg_21;
	union reg_matf_22                       reg_22;
	union reg_matf_23                       reg_23;
	union reg_matf_24                       reg_24;
	union reg_matf_25                       reg_25;
	union reg_matf_26                       reg_26;
	union reg_matf_27                       reg_27;
	union reg_matf_28                       reg_28;
	union reg_matf_29                       reg_29;
	union reg_matf_30                       reg_30;
	union reg_matf_31                       reg_31;
	union reg_matf_32                       reg_32;
	union reg_matf_33                       reg_33;
	union reg_matf_34                       reg_34;
	union reg_matf_35                       reg_35;
	union reg_matf_36                       reg_36;
	union reg_matf_37                       reg_37;
	union reg_matf_38                       reg_38;
	union reg_matf_39                       reg_39;
	union reg_matf_40                       reg_40;
	union reg_matf_41                       reg_41;
	union reg_matf_42                       reg_42;
	union reg_matf_43                       reg_43;
	union reg_matf_44                       reg_44;
	union reg_matf_45                       reg_45;
	union reg_matf_46                       reg_46;
	union reg_matf_47                       reg_47;
	union reg_matf_48                       reg_48;
	union reg_matf_49                       reg_49;
	union reg_matf_50                       reg_50;
	union reg_matf_51                       reg_51;
	union reg_matf_52                       reg_52;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_pre_raw_fe_t {
	union reg_pre_raw_fe_pre_raw_ctrl       pre_raw_ctrl;
	union reg_pre_raw_fe_pre_raw_frame_size  pre_raw_frame_size;
	uint32_t                                _resv_0x8[6];
	union reg_pre_raw_fe_pre_raw_post_no_rspd_cyc  pre_raw_post_no_rspd_cyc;
	uint32_t                                _resv_0x24[1];
	union reg_pre_raw_fe_pre_raw_frame_vld  pre_raw_frame_vld;
	union reg_pre_raw_fe_pre_raw_debug_state  pre_raw_debug_state;
	union reg_pre_raw_fe_pre_raw_dummy      pre_raw_dummy;
	union reg_pre_raw_fe_pre_raw_debug_info  pre_raw_info;
	uint32_t                                _resv_0x38[6];
	union reg_pre_raw_fe_fe_idle_info       fe_idle_info;
	uint32_t                                _resv_0x54[3];
	union reg_pre_raw_fe_fe_check_sum       fe_check_sum;
	union reg_pre_raw_fe_fe_check_sum_value  fe_check_sum_value;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_pre_raw_vi_sel_t {
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_0  pre_raw_vi_sel_0;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_1  pre_raw_vi_sel_1;
	uint32_t                                _resv_0x8[2];
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_2  pre_raw_vi_sel_2;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_3  pre_raw_vi_sel_3;
	uint32_t                                _resv_0x18[2];
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_4  pre_raw_vi_sel_4;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_5  pre_raw_vi_sel_5;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_6  pre_raw_vi_sel_6;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_7  pre_raw_vi_sel_7;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_8  pre_raw_vi_sel_8;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_9  pre_raw_vi_sel_9;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_10  pre_raw_vi_sel_10;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_11  pre_raw_vi_sel_11;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_12  pre_raw_vi_sel_12;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_13  pre_raw_vi_sel_13;
	union reg_pre_raw_vi_sel_pre_raw_vi_sel_14  pre_raw_vi_sel_14;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_raw_top0_t {
	union reg_raw_top0_raw_top_read_sel     raw_top_read_sel;
	union reg_raw_top0_chk_sum_en           chk_sum_en;
	union reg_raw_top0_raw_2                raw_2;
	union reg_raw_top0_raw_3                raw_3;
	union reg_raw_top0_raw_bayer_type_topleft  raw_bayer_type_topleft;
	union reg_raw_top0_pass_sel             pass_sel;
	union reg_raw_top0_ip_cfg_gclk_en       ip_cfg_gclk_en;
	union reg_raw_top0_ip_bypass            ip_bypass;
	union reg_raw_top0_pg_cfg0              pg_cfg0;
	union reg_raw_top0_pg_cfg1              pg_cfg1;
	union reg_raw_top0_clsc_ctrl            clsc_ctrl;
	union reg_raw_top0_clsc_status          clsc_status;
	union reg_raw_top0_ip_debug_ctrl        ip_debug_ctrl;
	union reg_raw_top0_ip_debug_status1     ip_debug_status1;
	union reg_raw_top0_ip_debug_status2     ip_debug_status2;
	union reg_raw_top0_blc_v2_ctrl0         blc_v2_ctrl0;
	union reg_raw_top0_blc_v2_ctrl1         blc_v2_ctrl1;
	union reg_raw_top0_blc_v2_ctrl2         blc_v2_ctrl2;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_raw_top1_t {
	union reg_raw_top1_raw_top_read_sel     raw_top_read_sel;
	union reg_raw_top1_chk_sum_en           chk_sum_en;
	union reg_raw_top1_raw_2                raw_2;
	union reg_raw_top1_raw_4                raw_4;
	union reg_raw_top1_raw_top_status       raw_top_status;
	union reg_raw_top1_raw_top_debug        raw_top_debug;
	union reg_raw_top1_raw_bayer_type       raw_bayer_type;
	union reg_raw_top1_fifo_reverse         fifo_reverse;
	union reg_raw_top1_tile_crop            tile_crop;
	union reg_raw_top1_raw_top_dma_idle     raw_top_dma_idle;
	union reg_raw_top1_raw_top_checksum     raw_top_checksum;
	union reg_raw_top1_ip_cfg_gclk_en       ip_cfg_gclk_en;
	union reg_raw_top1_ip_bypass            ip_bypass;
	union reg_raw_top1_af_blc_cfg0          blc_cfg0;
	union reg_raw_top1_af_blc_cfg1          blc_cfg1;
	union reg_raw_top1_af_blc_cfg2          blc_cfg2;
	union reg_raw_top1_af_blc_cfg3          blc_cfg3;
	union reg_raw_top1_af_blc_cfg4          blc_cfg4;
	union reg_raw_top1_raw_crop             raw_crop;
	union reg_raw_top1_full_img_size        full_img_size;
	union reg_raw_top1_raw_top_lsc_tile_mode_ctrl  raw_top_lsc_tile_mode_ctrl;
	union reg_raw_top1_ip_debug_ctrl        ip_debug_ctrl;
	union reg_raw_top1_ip_debug_status1     ip_debug_status1;
	union reg_raw_top1_ip_debug_status2     ip_debug_status2;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_rgb_dither_t {
	union reg_isp_rgb_dither_rgb_dither     rgb_dither;
	union reg_isp_rgb_dither_rgb_dither_debug0  rgb_dither_debug0;
	union reg_isp_rgb_dither_debug_prob     debug_prob;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_rgb_top_t {
	union reg_rgb_top_patgen_01             patgen_01;
	union reg_rgb_top_patgen_02             patgen_02;
	union reg_rgb_top_patgen_03             patgen_03;
	union reg_rgb_top_patgen_04             patgen_04;
	union reg_rgb_top_dummy                 dummy;
	union reg_rgb_top_patgen_05             patgen_05;
	union reg_rgb_top_slice_soft_reset      slice_soft_reset;
	union reg_rgb_top_tile_mode_ctrl        tile_mode_ctrl;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_gamma_t {
	union reg_isp_gamma_gamma_ctrl          gamma_ctrl;
	union reg_isp_gamma_gamma_prog_ctrl     gamma_prog_ctrl;
	union reg_isp_gamma_gamma_prog_st_addr  gamma_prog_st_addr;
	union reg_isp_gamma_gamma_prog_data     gamma_prog_data;
	union reg_isp_gamma_gamma_prog_max      gamma_prog_max;
	union reg_isp_gamma_gamma_mem_sw_raddr  gamma_sw_raddr;
	union reg_isp_gamma_gamma_mem_sw_rdata  gamma_sw_rdata;
	union reg_isp_gamma_gamma_mem_sw_rdata_bg  gamma_sw_rdata_bg;
	union reg_isp_gamma_gamma_dbg           gamma_dbg;
	union reg_isp_gamma_gamma_dmy0          gamma_dmy0;
	union reg_isp_gamma_gamma_dmy1          gamma_dmy1;
	union reg_isp_gamma_gamma_dmy_r         gamma_dmy_r;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_ycurv_t {
	union reg_isp_ycurv_ycur_ctrl           ycur_ctrl;
	union reg_isp_ycurv_ycur_prog_ctrl      ycur_prog_ctrl;
	union reg_isp_ycurv_ycur_prog_st_addr   ycur_prog_st_addr;
	union reg_isp_ycurv_ycur_prog_data      ycur_prog_data;
	union reg_isp_ycurv_ycur_prog_max       ycur_prog_max;
	union reg_isp_ycurv_ycur_mem_sw_mode    ycur_sw_mode;
	union reg_isp_ycurv_ycur_mem_sw_rdata   ycur_sw_rdata;
	uint32_t                                _resv_0x1c[1];
	union reg_isp_ycurv_ycur_dbg            ycur_dbg;
	union reg_isp_ycurv_ycur_dmy0           ycur_dmy0;
	union reg_isp_ycurv_ycur_dmy1           ycur_dmy1;
	union reg_isp_ycurv_ycur_dmy_r          ycur_dmy_r;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_isp_yuv_dither_t {
	union reg_isp_yuv_dither_y_dither       y_dither;
	union reg_isp_yuv_dither_uv_dither      uv_dither;
	union reg_isp_yuv_dither_debug_00       debug_00;
	union reg_isp_yuv_dither_debug_01       debug_01;
	union reg_isp_yuv_dither_debug_prob     debug_prob;
};

/******************************************/
/*           Module Definition            */
/******************************************/
struct reg_yuv_top_t {
	union reg_yuv_top_yuv_0                 yuv_0;
	uint32_t                                _resv_0x4[1];
	union reg_yuv_top_yuv_2                 yuv_2;
	union reg_yuv_top_yuv_3                 yuv_3;
	union reg_yuv_top_yuv_debug_0           yuv_debug_0;
	union reg_yuv_top_yuv_4                 yuv_4;
	union reg_yuv_top_yuv_debug_state       yuv_debug_state;
	uint32_t                                _resv_0x1c[1];
	union reg_yuv_top_yuv_5                 yuv_5;
	uint32_t                                _resv_0x24[15];
	union reg_yuv_top_yuv_ctrl              yuv_ctrl;
	union reg_yuv_top_yuv_top_imgw_m1       yuv_top_imgw_m1;
	uint32_t                                _resv_0x68[1];
	union reg_yuv_top_stvalid_status        stvalid_status;
	union reg_yuv_top_stready_status        stready_status;
	union reg_yuv_top_patgen1               patgen1;
	union reg_yuv_top_patgen2               patgen2;
	union reg_yuv_top_patgen3               patgen3;
	union reg_yuv_top_patgen4               patgen4;
	union reg_yuv_top_check_sum             check_sum;
	union reg_yuv_top_ai_isp_rdma_ctrl      ai_isp_rdma_ctrl;
	union reg_yuv_top_ai_isp_img_size_y     ai_isp_img_size_y;
	union reg_yuv_top_ai_isp_w_crop_y       ai_isp_w_crop_y;
	union reg_yuv_top_ai_isp_h_crop_y       ai_isp_h_crop_y;
	union reg_yuv_top_ai_isp_img_size_uv    ai_isp_img_size_uv;
	union reg_yuv_top_ai_isp_w_crop_uv      ai_isp_w_crop_uv;
	union reg_yuv_top_ai_isp_h_crop_uv      ai_isp_h_crop_uv;
	union reg_yuv_top_yuv_ctrl_mars3        yuv_ctrl_mars3;
	union reg_yuv_top_yuv_tile_mode_ctrl    yuv_tile_mode_ctrl;
	union reg_yuv_top_yuv_crop_ctrl         yuv_crop_ctrl;
	union reg_yuv_top_ldci_tile_mode_ctrl_1  ldci_tile_mode_ctrl_1;
	union reg_yuv_top_ldci_tile_mode_ctrl_2  ldci_tile_mode_ctrl_2;
	union reg_yuv_top_guard_band_ctrl       guard_band_ctrl;
};

#ifdef __cplusplus
}
#endif

#endif /* _VI_REG_BLOCKS_H_ */
