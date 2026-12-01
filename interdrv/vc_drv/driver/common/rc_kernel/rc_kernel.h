/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __RC_KERNEL_H__
#define __RC_KERNEL_H__
#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#include "float_point/float_point.h"

struct rc_kernel_cfg_s {
	int target_bitrate;
	int codec;
	unsigned int framerate;
	int intra_period;
	int stat_time;
	int ip_qp_delta;
	int num_pixel;
	int max_iprop;
	int min_iprop;
	int max_qp;
	int min_qp;
	int max_iqp;
	int min_iqp;
	int first_frm_start_qp;
	int rc_mdl_updat_type;
	int rc_gop_pic_weight;
};

struct rc_kernel_pic_out_s {
	int target_bit;
	int qp;
	unsigned int lambda;
};

struct rc_kernel_pic_in_s {
	int encoded_bit;
	unsigned int encoded_qp;
	unsigned int encoded_lambda;
	unsigned int madi;
	unsigned int mse;
	unsigned int skip_ratio;
};

struct rl_model_s {
	unsigned int alpha;
	unsigned int beta;
};

struct rc_kernel_info_s {
	int target_bitrate;
	int codec;
	int framerate;
	int intra_period;
	int stat_time;
	int pic_avg_bit;
	int num_pixel;
	int rc_gop_size;
	int stat_frame_num;
	int stat_bitrate;
	int max_ipic_bit;
	int max_pic_bit;
	int min_pic_bit;
	int min_ipic_bit;
	int ip_qp_delta;
	int max_iprop;
	int min_iprop;
	int rc_mdl_updat_type;
	int level_pic_qp_clip;
	int last_pic_qp_clip;
	int pic_qp_normal_clip;
	struct rl_model_s rq_model[MAX_T_LAYER];
	// 0: I frame, 1: temporal base layer
	// 2: temporal sencond layer, 2: temporal third layer
	unsigned int alpha_step;
	unsigned int beta_step;
	unsigned int pic_text_cplx;
	unsigned int last_level_lambda[MAX_T_LAYER];
	unsigned int last_pic_lambda;
	unsigned int max_lambda;
	unsigned int min_lambda;
	unsigned int max_ilambda;
	unsigned int min_ilambda;
	unsigned int last_level_lambda_scale_l;
	unsigned int last_level_lambda_scale_h;
	unsigned int last_pic_lambda_scale_l;
	unsigned int last_pic_lambda_scale_h;
	unsigned int last_normal_lambda_scale_l;
	unsigned int last_normal_lambda_scale_h;
	int last_level_qp[MAX_T_LAYER];
	int last_pic_qp;
	int last_est_qp;
	int neiI_bit_margin;
	int gop_pic_avg_bit;
	int gop_bit_left;
	int gop_pic_left;
	int pic_target_bit;
	int bit_error;
	int last_bit_error;
	int last_ipic_bit;
	int max_qp;
	int min_qp;
	int max_iqp;
	int min_iqp;
	int first_frm_start_qp;
	int is_first_pic;
	int is_cur_pici;
	int is_last_pici;
	unsigned int p_pic_qp_accum;
	int p_pic_cnt;
	unsigned int avg_gop_lambda;
	int predict_pic_avg_bit;
	int bitrate_change;
	int rc_gop_pic_weight;
	int mismatch_count;
};

void rc_kernel_init(struct rc_kernel_info_s *info, struct rc_kernel_cfg_s *cfg);
void rc_kernel_estimate_pic(struct rc_kernel_info_s *info, struct rc_kernel_pic_out_s *out,
		int is_ipic, int pic_idx);
void rc_kernel_update_pic(struct rc_kernel_info_s *info, struct rc_kernel_pic_in_s *stats, int is_ipic);
void rc_kernel_set_text_cplx(struct rc_kernel_info_s *info, unsigned int madi);
void rc_kernel_set_bitrate_and_framerate(struct rc_kernel_info_s *info,
		int target_bitrate, unsigned int frame_rate);
void rc_kernel_set_min_max_qp(struct rc_kernel_info_s *info, int min_qp, int max_qp, int is_intra);
void rc_kernel_set_level_last_pic_qp_clip(struct rc_kernel_info_s *info, int last_pic_qp_clip);
void rc_kernel_set_level_pic_qp_clip(struct rc_kernel_info_s *info, int level_pic_qp_clip);
void rc_kernel_set_ppic_qp_clip(struct rc_kernel_info_s *info, int pic_qp_normal_clip);
void rc_kernel_set_rcmodel_param(struct rc_kernel_info_s *info, unsigned int alpha,
			unsigned int beta, int model_idx);
void rc_kernel_rcmodel_update_step(struct rc_kernel_info_s *info,
			unsigned int alpha_step, unsigned int beta_step);
void rc_kernel_reenc_reset(struct rc_kernel_info_s *info, int re_enc_qp);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif



