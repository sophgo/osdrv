/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 *
 * File Name: vi_tun_cfg.h
 * Description:
 */

#ifndef _U_VI_TUN_CFG_H_
#define _U_VI_TUN_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif
#include "defines.h"
#include "vi_reg_fields.h"
#define TUNING_NODE_NUM  2

/* === lblc_cfg === */
struct sop_vip_isp_lblc_config {
	__u8 update;
	__u8 ob_enable;
	__u8 lbc_enable;
	__u8 comp_level;
	__u16 ob_r;
	__u16 ob_gb;
	__u16 ob_gr;
	__u16 ob_b;
};

/* === lsc_cfg === */
struct sop_vip_isp_lsc_config {
	__u8 update;
	__u8 lsc_enable;
	__u8 lsc_gain_3p9_0_4p8_1;
	__u8 lsc_gain_bicubic_0_bilinear_1;
	__u16 lsc_strength;
	__u16 lsc_xstep;
	__u16 lsc_ystep;
	__u32 lsc_imgx0;
	__u32 lsc_imgy0;
	__u16 lsc_debug;
	__u8 lsc_boundary_interpolation_lf_range;
	__u8 lsc_boundary_interpolation_up_range;
	__u8 lsc_boundary_interpolation_rt_range;
	__u8 lsc_boundary_interpolation_dn_range;
	__u32 lsc_intp_gain_max;
	__u32 lsc_intp_gain_min;
	__u16 blc_offset_r;
	__u16 blc_offset_gr;
	__u16 blc_offset_gb;
	__u16 blc_offset_b;
};

/* === ae_cfg === */
struct sop_isp_ae_tun_cfg {
	uint32_t    ae_algo_enable;
	union reg_isp_ae_hist_ae_overexp_thr    ae_overexp_thr;
	union reg_isp_ae_hist_ae_num_gapline    ae_num_gapline;
	union reg_isp_ae_hist_ae_choose_gr_en   ae_choose_gr_en;
};

struct sop_vip_isp_ae_config {
	__u8  update;
	__u8  ae_enable;
	__u16 ae_offsetx;
	__u16 ae_offsety;
	__u8  ae_numx;
	__u8  ae_numy;
	__u16 ae_width;
	__u16 ae_height;
	__u16 ae_sts_div;
	__u8  ae_blc_enable;
	__u16 ae_blc_offset_r;
	__u16 ae_blc_offset_gr;
	__u16 ae_blc_offset_gb;
	__u16 ae_blc_offset_b;
	__u16 ae_blc_gain_r;
	__u16 ae_blc_gain_gr;
	__u16 ae_blc_gain_gb;
	__u16 ae_blc_gain_b;
	struct sop_isp_ae_tun_cfg ae_cfg;
};

/* === wbg_cfg === */
struct sop_vip_blc_dg_wb_tun_cfg {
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
};

struct sop_vip_isp_wbg_config {
	__u8  update;
	__u8  blc_le_enable;
	__u8  wbg_le_enable;
	struct sop_vip_blc_dg_wb_tun_cfg burst_cfg;
};

/* === af_cfg === */
struct sop_vip_isp_af_config {
	__u8  update;
	__u8  enable;
	__u8  dpc_enable;
	__u8  hlc_enable;
	__u8  af_blc_enable;
	__u8  square_enable;
	__u8  outshift;
	__u8  num_gapline;
	__u16 offsetx;
	__u16 offsety;
	__u16 block_width;
	__u16 block_height;
	__u8  block_numx;
	__u8  block_numy;
	__u8  h_low_pass_value_shift;
	__u32 h_corning_offset_0;
	__u32 h_corning_offset_1;
	__u16 v_corning_offset;
	__u16 high_luma_threshold;
	__u8  h_low_pass_coef[5];
	__u8  h_high_pass_coef_0[5];
	__u8  h_high_pass_coef_1[5];
	__u8  v_high_pass_coef[3];
	__u8  th_low;
	__u8  th_high;
	__u8  gain_low;
	__u8  gain_high;
	__u8  slop_low;
	__u8  slop_high;
	__u16 af_blc_offset_r;
	__u16 af_blc_offset_gr;
	__u16 af_blc_offset_gb;
	__u16 af_blc_offset_b;
	__u16 af_blc_gain_r;
	__u16 af_blc_gain_gr;
	__u16 af_blc_gain_gb;
	__u16 af_blc_gain_b;
};

/* === dpc_cfg === */
struct sop_vip_isp_dpc_tun_cfg {
	union reg_isp_dpc_dark_threshold0           dark_threshold0;
	union reg_isp_dpc_dark_threshold1           dark_threshold1;
	union reg_isp_dpc_dark_threshold2           dark_threshold2;
	union reg_isp_dpc_bright_threshold0         bright_threshold0;
	union reg_isp_dpc_bright_threshold1         bright_threshold1;
	union reg_isp_dpc_bright_threshold2         bright_threshold2;
	union reg_isp_dpc_threshold_offset          threshold_offset;
	union reg_isp_dpc_outlier_cnt               outlier_cnt;
	union reg_isp_dpc_outlier_config            outlier_config;
};

struct sop_vip_isp_dpc_config {
	__u8  update;
	__u8  dpc_enable;
	__u8  spc_enable;
	__u32  spc_defect_lut[4096];
	__u32  bp_cnt;
	struct sop_vip_isp_dpc_tun_cfg burst_cfg;
};

/* === ge_cfg === */
struct sop_vip_isp_ge_tun_cfg {
	union reg_isp_dpc_ge_config                 ge_config;
	union reg_isp_dpc_ge_threshold0             ge_threshold0;
	union reg_isp_dpc_ge_threshold1             ge_threshold1;
	union reg_isp_dpc_ge_threshold1_0           ge_threshold1_0;
	union reg_isp_dpc_ge_threshold1_1           ge_threshold1_1;
	union reg_isp_dpc_ge_threshold2_0           ge_threshold2_0;
	union reg_isp_dpc_ge_threshold2_1           ge_threshold2_1;
};

struct sop_vip_isp_ge_config {
	__u8  update;
	__u8  ge_enable;
	struct sop_vip_isp_ge_tun_cfg burst_cfg;
};

/* === bnr_cfg === */
struct sop_vip_isp_bnr_nlm_tun_cfg {
	union reg_bnr_bnr_20                    bnr_20;
	union reg_bnr_bnr_24                    bnr_24;
	union reg_bnr_bnr_28                    bnr_28;
	union reg_bnr_bnr_50                    bnr_50;
	union reg_bnr_bnr_54                    bnr_54;
	union reg_bnr_bnr_58                    bnr_58;
	union reg_bnr_bnr_5c                    bnr_5c;
	union reg_bnr_bnr_60                    bnr_60;
	union reg_bnr_bnr_64                    bnr_64;
	union reg_bnr_bnr_68                    bnr_68;
	union reg_bnr_bnr_6c                    bnr_6c;
	union reg_bnr_bnr_70                    bnr_70;
};

struct sop_vip_isp_bnr_bf_tun_cfg {
	union reg_bnr_bnr_e0                    bnr_e0;
	union reg_bnr_bnr_e4                    bnr_e4;
	union reg_bnr_bnr_e8                    bnr_e8;
	union reg_bnr_bnr_110                   bnr_110;
	union reg_bnr_bnr_114                   bnr_114;
	union reg_bnr_bnr_118                   bnr_118;
	union reg_bnr_bnr_11c                   bnr_11c;
	union reg_bnr_bnr_120                   bnr_120;
	union reg_bnr_bnr_124                   bnr_124;
	union reg_bnr_bnr_128                   bnr_128;
	union reg_bnr_bnr_12c                   bnr_12c;
	union reg_bnr_bnr_130                   bnr_130;
	union reg_bnr_bnr_1a0                   bnr_1a0;
};

struct sop_vip_isp_bnr_config {
	__u8  update;
	__u8  u1_bnr_enable;
	__u8  u2_bnr_debugmode;
	__u8  u1_bnr_out_enable;
	__u8  u1_bnr_filtmode;
	__u8  u1_bnr_bilat_th_en;
	__u8  u1_bnr_bilat_center_sel;
	__u8  u5_bnr_bilat_blend_w;
	__u16 u10_bnr_bilat_th1;
	__u16 u10_bnr_bilat_th2;
	__u8 u5_bnr_sweight[10];
	struct sop_vip_isp_bnr_nlm_tun_cfg nlm_burst_cfg;
	struct sop_vip_isp_bnr_bf_tun_cfg bf_burst_cfg;
};

/* === lscr_cfg === */
struct sop_vip_isp_lscr_tun_cfg {
	union reg_isp_lscr_sc_wrap_6            lscr_sc_wrap_6;
	union reg_isp_lscr_sc_wrap_7            lscr_sc_wrap_7;
	union reg_isp_lscr_sc_wrap_8            lscr_sc_wrap_8;
	union reg_isp_lscr_sc_wrap_9            lscr_sc_wrap_9;
	union reg_isp_lscr_sc_wrap_10           lscr_sc_wrap_10;
	union reg_isp_lscr_sc_wrap_11           lscr_sc_wrap_11;
	union reg_isp_lscr_sc_wrap_12           lscr_sc_wrap_12;
	union reg_isp_lscr_sc_wrap_13           lscr_sc_wrap_13;
	union reg_isp_lscr_sc_wrap_14           lscr_sc_wrap_14;
	union reg_isp_lscr_sc_wrap_15           lscr_sc_wrap_15;
	union reg_isp_lscr_sc_wrap_16           lscr_sc_wrap_16;
	union reg_isp_lscr_sc_wrap_17           lscr_sc_wrap_17;
	union reg_isp_lscr_sc_wrap_18           lscr_sc_wrap_18;
	union reg_isp_lscr_sc_wrap_19           lscr_sc_wrap_19;
	union reg_isp_lscr_sc_wrap_20           lscr_sc_wrap_20;
	union reg_isp_lscr_sc_wrap_21           lscr_sc_wrap_21;
};

struct sop_vip_isp_lscr_config {
	__u8  update;
	__u8  lscr_enable;
	__u8  blc_enable;
	__u16 centerx;
	__u16 centery;
	__u16 norm;
	__u16 strength;
	__u16 lscr_nd_thr;
	__u16 lscr_nd_str;
	__u16 blc_offset_r;
	__u16 blc_offset_gr;
	__u16 blc_offset_gb;
	__u16 blc_offset_b;
	struct sop_vip_isp_lscr_tun_cfg burst_cfg;
};

/* === drc_cfg === */
struct sop_vip_isp_drc_tun_0_cfg {
	union reg_drc_hori_lpf_th12         hori_lpf_th12;
	union reg_drc_hori_lpf_th34         hori_lpf_th34;
	union reg_drc_hori_lpf_th56         hori_lpf_th56;
};

struct sop_vip_isp_drc_tun_1_cfg {
	union reg_drc_fbc_mode              fbc_mode;
	union reg_drc_anti_halo             anti_halo;
	union reg_drc_ltm_en                ltm_en;
	union reg_drc_gain_ctrl             gain_ctrl;
	union reg_drc_sat_threshold         sat_threshold;
	union reg_drc_sat_reduction_delta   sat_reduction_delta;
	union reg_drc_yv_bld_lut_0_4        yv_bld_lut_0_4;
	union reg_drc_yv_bld_lut_5_8        yv_bld_lut_5_8;
	union reg_drc_input_bld_lut_0_3     input_bld_lut_0_3;
	union reg_drc_input_bld_lut_4_7     input_bld_lut_4_7;
	union reg_drc_input_bld_lut_8       input_bld_lut_8;
	union reg_drc_tone_curve_l_lut_0_2  tone_curve_l_lut_0_2;
	union reg_drc_tone_curve_l_lut_3_5  tone_curve_l_lut_3_5;
	union reg_drc_tone_curve_l_lut_6_8  tone_curve_l_lut_6_8;
	union reg_drc_tone_curve_l_lut_9_11 tone_curve_l_lut_9_11;
	union reg_drc_tone_curve_l_lut_12_14 tone_curve_l_lut_12_14;
	union reg_drc_tone_curve_l_lut_15_17 tone_curve_l_lut_15_17;
	union reg_drc_tone_curve_l_lut_18_20 tone_curve_l_lut_18_20;
	union reg_drc_tone_curve_l_lut_21_23 tone_curve_l_lut_21_23;
	union reg_drc_tone_curve_l_lut_24_26 tone_curve_l_lut_24_26;
	union reg_drc_tone_curve_l_lut_27_29 tone_curve_l_lut_27_29;
	union reg_drc_tone_curve_l_lut_30_32 tone_curve_l_lut_30_32;
	union reg_drc_tone_curve_r_lut_0_2  tone_curve_r_lut_0_2;
	union reg_drc_tone_curve_r_lut_3_5  tone_curve_r_lut_3_5;
	union reg_drc_tone_curve_r_lut_6_8  tone_curve_r_lut_6_8;
	union reg_drc_outbld_curve_l_lut_0_3 outbld_curve_l_lut_0_3;
	union reg_drc_outbld_curve_l_lut_4_7 outbld_curve_l_lut_4_7;
	union reg_drc_outbld_curve_l_lut_8_11 outbld_curve_l_lut_8_11;
	union reg_drc_outbld_curve_l_lut_12_15 outbld_curve_l_lut_12_15;
	union reg_drc_outbld_curve_l_lut_16_19 outbld_curve_l_lut_16_19;
	union reg_drc_outbld_curve_l_lut_20_23 outbld_curve_l_lut_20_23;
	union reg_drc_outbld_curve_l_lut_24_27 outbld_curve_l_lut_24_27;
	union reg_drc_outbld_curve_l_lut_28_31 outbld_curve_l_lut_28_31;
	union reg_drc_outbld_curve_l_lut_32    outbld_curve_l_lut_32;
	union reg_drc_outbld_curve_r_lut_0_3 outbld_curve_r_lut_0_3;
	union reg_drc_outbld_curve_r_lut_4_7 outbld_curve_r_lut_4_7;
	union reg_drc_outbld_curve_r_lut_8    outbld_curve_r_lut_8;
};

struct sop_vip_isp_drc_config {
	__u8  update;
	__u8 drc_enable;
	__u8 drc_subimg_width;
	__u8 drc_subimg_height;
	__u16 drc_subimg_ratio_hori;
	__u16 drc_subimg_ratio_vert;
	__u16 drc_subimg_ratio_hori_div;
	__u16 drc_subimg_ratio_vert_div;
	__u8 drc_subimg_lpf_mode;
	__u8 drc_intensity_mode;
	__u8 drc_tone_curve_enable;
	__u8 drc_strength;
	struct sop_vip_isp_drc_tun_0_cfg burst_cfg_0;
	struct sop_vip_isp_drc_tun_1_cfg burst_cfg_1;
};

/* === demosiac_cfg === */
struct sop_vip_isp_demosiac_tun_cfg {
	union reg_cfa_cfa_eth_0                  cfa_eth_0;
	union reg_cfa_cfa_freq_0                 cfa_freq_0;
	union reg_cfa_cfa_kf_0                   cfa_kf_0;
	union reg_cfa_cfa_eth_1                  cfa_eth_1;
};

struct sop_vip_isp_demosiac_config {
	__u8  update;
	__u8  cfa_enable;
	__u8  cfa_denoise_enable;
	struct sop_vip_isp_demosiac_tun_cfg burst_cfg;
};

/* === ee_ext_cfg === */
struct sop_vip_isp_ee_ext_gamma_tun_cfg {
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
};

struct sop_vip_isp_ee_ext_coef_tun_cfg {
	union reg_ee_ext_ee_ext_e5c_2           ee_ext_e5c_2;
	union reg_ee_ext_ee_ext_e5a_2           ee_ext_e5a_2;
	union reg_ee_ext_ee_ext_e5b_2           ee_ext_e5b_2;
	union reg_ee_ext_ee_ext_e7_0            ee_ext_e7_0;
	union reg_ee_ext_ee_ext_e7_1            ee_ext_e7_1;
	union reg_ee_ext_ee_ext_e7_2            ee_ext_e7_2;
};

struct sop_vip_isp_ee_ext_region_0_tun_cfg {
	union reg_ee_ext_ee_ext_norm            ee_ext_norm;
	union reg_ee_ext_ee_ext_luma_blend      ee_ext_luma_blend;
	union reg_ee_ext_ee_ext_region_0        ee_ext_region_0;
	union reg_ee_ext_ee_ext_region_1        ee_ext_region_1;
};

struct sop_vip_isp_ee_ext_region_1_tun_cfg {
	union reg_ee_ext_ee_ext_region_2        ee_ext_region_2;
	union reg_ee_ext_ee_ext_region_3        ee_ext_region_3;
	union reg_ee_ext_ee_ext_region_4        ee_ext_region_4;
	union reg_ee_ext_ee_ext_region_5        ee_ext_region_5;
	union reg_ee_ext_ee_ext_region_6        ee_ext_region_6;
};

struct sop_vip_isp_ee_ext_config {
	__u8 update;
	__u8 enable;
	__u8 ee_debug_mode;
	__u8 ee_ch_selection;
	__u8 ee_gamma_selection;
	__u16 gamma_lut[2];
	struct sop_vip_isp_ee_ext_gamma_tun_cfg gamma_burst_cfg;
	struct sop_vip_isp_ee_ext_coef_tun_cfg cpef_burst_cfg;
	struct sop_vip_isp_ee_ext_region_0_tun_cfg reg0_burst_cfg;
	struct sop_vip_isp_ee_ext_region_1_tun_cfg reg1_burst_cfg;
};

/* === ccm_cfg === */
struct sop_vip_isp_ccm_config {
	__u8  update;
	__u8  enable;
	__u8  over_str;
	__u8  over_thr;
	__u16 coef[3][3];
};

/* === gamma_cfg === */
struct sop_vip_isp_gamma_config {
	__u8  update;
	__u8  enable;
	__u16 max;
	__u16 lut[82];
};

/* === cctrl_cfg === */
struct sop_vip_isp_cctrl_tun_cfg {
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
	union reg_hsv_cctrl_fcs2hue_lut_0       cctrl_fcs2hue_lut_0;
	union reg_hsv_cctrl_fcs2hue_lut_1       cctrl_fcs2hue_lut_1;
	union reg_hsv_cctrl_fcs2hue_lut_2       cctrl_fcs2hue_lut_2;
	union reg_hsv_cctrl_fcs2hue_lut_3       cctrl_fcs2hue_lut_3;
	union reg_hsv_cctrl_fcs2hue_lut_4       cctrl_fcs2hue_lut_4;
	union reg_hsv_cctrl_fcs2hue_lut_5       cctrl_fcs2hue_lut_5;
};

struct sop_vip_isp_cctrl_config {
	__u8  update;
	__u8  enable;
	__u8  false_color_suppression_enable;
	struct sop_vip_isp_cctrl_tun_cfg burst_cfg;
};

/* === csc_cfg === */
struct sop_vip_isp_csc_config {
	__u8  update;
	__u8  enable;
	__s16 coeff[9];
	__s16 offset[3];
};

/* === pre_ee_cfg === */
struct sop_vip_isp_pre_ee_tun_cfg {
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
};

struct sop_vip_isp_pre_ee_config {
	__u8  update;
	__u8 ee_enable;
	__u8 ee_debug_mode;
	struct sop_vip_isp_pre_ee_tun_cfg burst_cfg;
};

/* === cadj_cfg === */
struct sop_vip_isp_cadj_tun_cfg {
	union reg_cadj_2                        cadj_2;
	union reg_cadj_3                        cadj_3;
	union reg_cadj_4                        cadj_4;
	union reg_cadj_5                        cadj_5;
	union reg_cadj_6                        cadj_6;
	union reg_cadj_7                        cadj_7;
	union reg_cadj_8                        cadj_8;
	union reg_cadj_9                        cadj_9;
	union reg_cadj_10                       cadj_10;
};

struct sop_vip_isp_cadj_config {
	__u8  update;
	__u8  enable;
	__u8  yee_enable;
	__u16 yee_pos_gain;
	__u16 yee_neg_gain;
	__u8  yee_pos_invert;
	__u8  yee_neg_invert;
	__u8  ybrt_enable;
	__u8  ybrt_gain;
	__u8  hue_rotate_enable;
	__u8  hue_quadrant;
	__u8  sat2sat_enable;
	__u8  sat2sat_gain;
	__u8  color_protect_enable;
	__u8  color_protect_blend;
	__u8  luma2sat_enable;
	struct sop_vip_isp_cadj_tun_cfg burst_cfg;
};

/* === ldci_cfg === */
struct sop_vip_isp_ldci_tun_0_cfg {
	union reg_ldci_ldci_reciprocal_0        ldci_reciprocal_0;
	union reg_ldci_ldci_luma_prot_lut0      ldci_luma_prot_lut0;
	union reg_ldci_ldci_luma_prot_lut1      ldci_luma_prot_lut1;
	union reg_ldci_ldci_luma_prot_lut2      ldci_luma_prot_lut2;
	union reg_ldci_ldci_luma_prot_lut3      ldci_luma_prot_lut3;
	union reg_ldci_ldci_luma_prot_lut4      ldci_luma_prot_lut4;
	union reg_ldci_ldci_blk_num             ldci_blk_num;
	union reg_ldci_ldci_blk_size            ldci_blk_size;
	union reg_ldci_ldci_reciprocal_1        ldci_reciprocal_1;
};

struct sop_vip_isp_ldci_tun_1_cfg {
	union reg_ldci_ldci_luma_gain_lut0      ldci_luma_gain_lut0;
	union reg_ldci_ldci_luma_gain_lut1      ldci_luma_gain_lut1;
	union reg_ldci_ldci_luma_gain_lut2      ldci_luma_gain_lut2;
	union reg_ldci_ldci_thr                 ldci_thr;
	union reg_ldci_ldci_diff_gain_lut_l0    ldci_diff_gain_lut_l0;
	union reg_ldci_ldci_diff_gain_lut_l1    ldci_diff_gain_lut_l1;
	union reg_ldci_ldci_diff_gain_lut_r0    ldci_diff_gain_lut_r0;
	union reg_ldci_ldci_diff_gain_lut_r1    ldci_diff_gain_lut_r1;
};

struct sop_vip_isp_ldci_config {
	__u8 update;
	__u8 ldci_enable;
	__u8 ldci_luma_prot_en;
	struct sop_vip_isp_ldci_tun_0_cfg burst_0_cfg;
	struct sop_vip_isp_ldci_tun_1_cfg burst_1_cfg;
};

/* === dci_cfg === */
struct sop_vip_isp_dci_config {
	__u8  update;
	__u8  dci_enable;
	__u8  dci_histsample_step;
	__u8  dci_roi_enable;
	__u16  dci_roi_start_x;
	__u16  dci_roi_start_y;
	__u16  dci_roi_width;
	__u16  dci_roi_height;
	__u16  dci_ygamma_curve[256];
};

/* === tnr_cfg === */
struct sop_vip_isp_tnr_tun_cfg {
	union reg_matf_2                         matf_2;
	union reg_matf_3                         matf_3;
	union reg_matf_4                         matf_4;
	union reg_matf_5                         matf_5;
	union reg_matf_6                         matf_6;
	union reg_matf_7                         matf_7;
	union reg_matf_8                         matf_8;
	union reg_matf_9                         matf_9;
	union reg_matf_10                        matf_10;
	union reg_matf_11                        matf_11;
	union reg_matf_12                        matf_12;
	union reg_matf_13                        matf_13;
	union reg_matf_14                        matf_14;
	union reg_matf_15                        matf_15;
	union reg_matf_16                        matf_16;
	union reg_matf_17                        matf_17;
	union reg_matf_18                        matf_18;
	union reg_matf_19                        matf_19;
	union reg_matf_20                        matf_20;
	union reg_matf_21                        matf_21;
	union reg_matf_22                        matf_22;
	union reg_matf_23                        matf_23;
	union reg_matf_24                        matf_24;
	union reg_matf_25                        matf_25;
	union reg_matf_26                        matf_26;
	union reg_matf_27                        matf_27;
	union reg_matf_28                        matf_28;
	union reg_matf_29                        matf_29;
	union reg_matf_30                        matf_30;
	union reg_matf_31                        matf_31;
	union reg_matf_32                        matf_32;
	union reg_matf_33                        matf_33;
	union reg_matf_34                        matf_34;
	union reg_matf_35                        matf_35;
	union reg_matf_36                        matf_36;
	union reg_matf_37                        matf_37;
	union reg_matf_38                        matf_38;
	union reg_matf_39                        matf_39;
	union reg_matf_40                        matf_40;
	union reg_matf_44                        matf_44;
};

struct sop_vip_isp_tnr_config {
	__u8  update;
	__u8  tnr_enable;
	__u8  tnr_ynr_enable;
	__u8  tnr_cnr_enable;
	__u8  tnr_motion_downsample_threshold_y_low;
	__u8  tnr_motion_downsample_threshold_y_high;
	__u8  tnr_diff_blur_strength_y;
	__u8  tnr_ynr_2d_center_weight_zero_enable;
	__u8  tnr_ynr_3d_center_weight_zero_enable;
	__u8  tnr_ynr_small_vibration_suppression_enable;
	__u8  tnr_ynr_residual_threshold;
	__u8  tnr_cnr_residual_threshold;
	__u8  tnr_debug_mode;
	__u8  force_mono_enable;
	struct sop_vip_isp_tnr_tun_cfg burst_cfg;
};

/* === cnr_cfg === */
struct sop_vip_isp_cnr_tun_cfg_0 {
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
};

struct sop_vip_isp_cnr_config {
	__u8 update;
	__u8 cnr_enable;
	__u8 cnr_scale_shift;
	__u8 cnr_cmf_en;
	__u8 cnr_lca_enable;
	__u8 cnr_ife2_filter_en;
	__u8 cnr_chra_en;
	__u8 cnr_m_chra_bypass;
	__u8 cnr_chra_dbgmode;
	__u8 cnr_chra_sat_outbld_en;
	__u8 cnr_subim_outsel;
	struct sop_vip_isp_cnr_tun_cfg_0 burst0_cfg;
};

/* === ee_cfg === */
struct sop_vip_isp_ee_nlut_tun_cfg {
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
};

struct sop_vip_isp_chroma_lut_tun_cfg {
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

struct sop_vip_isp_ee_config {
	__u8  update;
	__u8  ee_enable;
	__u8  ee_debug_mode;
	__u8  ee_coring_th;
	__u8  ee_chroma_adptctrl_en;
	__u8  ee_overshoot_clip_ratio;
	__u8  ee_undershoot_clip_ratio;
	__u8  ee_delta_wt_src_opt;
	__u8  ee_delta_wt_coring_th;
	__u8  ee_delta_wt_gain;
	__u8  ee_noise_level;
	__u8  ee_blend_degamma;
	__u8  ee_sharp_str;
	struct sop_vip_isp_ee_nlut_tun_cfg nlut_burst_cfg;
	struct sop_vip_isp_chroma_lut_tun_cfg chra_burst_cfg;
};

/* === cacp_cfg === */
struct sop_vip_isp_cacp_config {
	__u8  update;
	__u8  enable;
	__u8  mode;
	__u16 iso_ratio;
	__u16 ca_y_ratio_lut[256];
	__u8  cp_y_lut[256];
	__u8  cp_u_lut[256];
	__u8  cp_v_lut[256];
};

/* === ca2_cfg === */
struct sop_vip_isp_ca2_config {
	__u8  update;
	__u8  enable;
	__u16 lut_in[6];
	__u16 lut_out[6];
	__u16 lut_slp[5];
};

/* === ycur_cfg === */
struct sop_vip_isp_ycur_config {
	__u8  update;
	__u8  enable;
	__u8  lut[64];
	__u16 lut_256;
};

/* === post_tun_cfg / post_cfg / isp_tuning_cfg === */
struct sop_vip_isp_post_tun_cfg {
	struct sop_vip_isp_lblc_config		lblc_cfg;
	struct sop_vip_isp_lsc_config		lsc_cfg;
	struct sop_vip_isp_ae_config		ae_cfg;
	struct sop_vip_isp_wbg_config		wbg_cfg;
	struct sop_vip_isp_af_config		af_cfg;
	struct sop_vip_isp_dpc_config		dpc_cfg;
	struct sop_vip_isp_ge_config		ge_cfg;
	struct sop_vip_isp_bnr_config		bnr_cfg;
	struct sop_vip_isp_lscr_config		lscr_cfg;
	struct sop_vip_isp_drc_config		drc_cfg;
	struct sop_vip_isp_demosiac_config	demosiac_cfg;
	struct sop_vip_isp_ee_ext_config	ee_ext_cfg;
	struct sop_vip_isp_ccm_config		ccm_cfg;
	struct sop_vip_isp_gamma_config		gamma_cfg;
	struct sop_vip_isp_cctrl_config		cctrl_cfg;
	struct sop_vip_isp_csc_config		csc_cfg;
	struct sop_vip_isp_pre_ee_config	pre_ee_cfg;
	struct sop_vip_isp_cadj_config		cadj_cfg;
	struct sop_vip_isp_ldci_config		ldci_cfg;
	struct sop_vip_isp_dci_config		dci_cfg;
	struct sop_vip_isp_tnr_config		tnr_cfg;
	struct sop_vip_isp_cnr_config		cnr_cfg;
	struct sop_vip_isp_ee_config		ee_cfg;
	struct sop_vip_isp_cacp_config		cacp_cfg;
	struct sop_vip_isp_ca2_config		ca2_cfg;
	struct sop_vip_isp_ycur_config		ycur_cfg;
};

struct sop_vip_isp_post_cfg {
	uint8_t tun_update[TUNING_NODE_NUM];
	uint8_t tun_idx;
	struct sop_vip_isp_post_tun_cfg tun_cfg[TUNING_NODE_NUM];
};

struct isp_tuning_cfg {
	uint64_t  fe_addr[VI_MAX_PIPE_NUM];
	void	  *fe_vir[VI_MAX_PIPE_NUM];
#ifdef __arm__
	__u32	  fe_padding[VI_MAX_PIPE_NUM];
#endif
	uint64_t  be_addr[VI_MAX_PIPE_NUM];
	void	  *be_vir[VI_MAX_PIPE_NUM];
#ifdef __arm__
	__u32	  be_padding[VI_MAX_PIPE_NUM];
#endif
	uint64_t  post_addr[VI_MAX_PIPE_NUM];
	void      *post_vir[VI_MAX_PIPE_NUM];
#ifdef __arm__
	__u32	  post_padding[VI_MAX_PIPE_NUM];
#endif
};

#ifdef __cplusplus
}
#endif

#endif /* _U_VI_TUN_CFG_H_ */
