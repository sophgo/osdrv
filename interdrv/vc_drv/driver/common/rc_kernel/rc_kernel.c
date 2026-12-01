// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "rc_kernel.h"
#include "osal.h"
#include "rc_debug.h"

unsigned int rc_debug;

const int g_rc_gop_remain_bit_weight = 25;
const int g_rc_last_pic_qp_clip = 3;
const int g_rc_level_pic_qp_clip = 3;
const int g_rc_pic_qp_normal_clip = 10;

const unsigned int g_rc_ialpha_min_value = FLOAT_VAL_1p8;
const unsigned int g_rc_ibeta_min_value = FLOAT_VAL_p6;
const unsigned int g_rc_ibeta_max_value = FLOAT_VAL_5;
const unsigned int g_rc_alpha_min_value = FLOAT_VAL_p05;
const unsigned int g_rc_alpha_max_value = FLOAT_VAL_1000;
const unsigned int g_rc_beta_min_value = FLOAT_VAL_minus_3;
const unsigned int g_rc_beta_max_value = FLOAT_VAL_minus_1;
const unsigned int g_rc_min_ppic_bpp = FLOAT_VAL_p00024;
const unsigned int g_rc_alpha_i = FLOAT_VAL_6p7542;
const unsigned int g_rc_beta_i = FLOAT_VAL_1p786;
const unsigned int g_rc_alpha_p = FLOAT_VAL_3p2003;
const unsigned int g_rc_beta_p = FLOAT_VAL_minus_1p367;
const unsigned int g_rc_tc_beta = FLOAT_VAL_1p2517;
const unsigned int g_pic_avg_tc = FLOAT_VAL_12;

const unsigned int g_lambda_qp_scale = FLOAT_VAL_4p2005;
const unsigned int g_lambda_qp_bias = FLOAT_VAL_13p7122;

// ----------------------------------------------------------------

static int lambda_to_qp(unsigned int lambda)
{
	return FLOAT_TO_INT(FLOAT_ADD(FLOAT_MUL(g_lambda_qp_scale,
		FLOAT_LOG(lambda)), g_lambda_qp_bias));
}

static unsigned int qp_to_lambda(unsigned int qp)
{
	return FLOAT_EXP(FLOAT_DIV(FLOAT_SUB(qp, g_lambda_qp_bias), g_lambda_qp_scale));
}

static unsigned int intra_lambda_to_bpp(unsigned int lambda,
	unsigned int alpha, unsigned int beta, unsigned int tc)
{
	unsigned int bpp_div_tc = FLOAT_POW(FLOAT_DIV(FLOAT_MUL(FLOAT_VAL_256, lambda),
						alpha), FLOAT_DIV(FLOAT_VAL_minus_1, beta));
	unsigned int bpp = FLOAT_MUL(tc, bpp_div_tc);

	return bpp;
}

static unsigned int lambda_to_bpp(unsigned int lambda, unsigned int alpha, unsigned int beta)
{
	return FLOAT_POW(FLOAT_DIV(lambda, alpha), FLOAT_DIV(FLOAT_VAL_1, beta));
}

// ----------------------------------------------------------------

void rc_model_update_param_init(struct rc_kernel_info_s *info, unsigned int target_bpp)
{
	if (target_bpp < FLOAT_VAL_p03)
		rc_kernel_rcmodel_update_step(info, FLOAT_VAL_p01, FLOAT_VAL_p005);
	else if (target_bpp < FLOAT_VAL_p08)
		rc_kernel_rcmodel_update_step(info, FLOAT_VAL_p05, FLOAT_VAL_p025);
	else if (target_bpp < FLOAT_VAL_p2)
		rc_kernel_rcmodel_update_step(info, FLOAT_VAL_p1, FLOAT_VAL_p05);
	else if (target_bpp < FLOAT_VAL_p5)
		rc_kernel_rcmodel_update_step(info, FLOAT_VAL_p2, FLOAT_VAL_p1);
	else
		rc_kernel_rcmodel_update_step(info, FLOAT_VAL_p4, FLOAT_VAL_p2);
}

// ----------------------------------------------------------------

void update_alpha_beta_intra(unsigned int *alpha, unsigned int *beta,
			unsigned int tc, int target_bits, int encoded_bits)
{
	unsigned int lnbpp = FLOAT_MAX(FLOAT_VAL_1, FLOAT_LOG(tc));
	unsigned int diff_lambda = FLOAT_MUL(*beta,
				FLOAT_SUB(FLOAT_LOG(INT_TO_FLOAT(encoded_bits)),
				FLOAT_LOG(INT_TO_FLOAT(target_bits))));

	diff_lambda = FLOAT_CLIP(FLOAT_VAL_minus_p125, FLOAT_VAL_p25,
			FLOAT_MUL(FLOAT_VAL_p25, diff_lambda));
	*alpha = FLOAT_CLIP(g_rc_ialpha_min_value, g_rc_alpha_max_value,
		FLOAT_MUL(*alpha, FLOAT_EXP(diff_lambda)));
	*beta = FLOAT_CLIP(g_rc_ibeta_min_value, g_rc_ibeta_max_value,
		FLOAT_ADD(*beta, FLOAT_DIV(diff_lambda, lnbpp)));
}

void rc_gop_bit_alloc(struct rc_kernel_info_s *info, int pic_idx)
{
	int gop_size;
	int pic_idx_iperiod = pic_idx % info->intra_period;
	int smooth_win_size = MAX(info->stat_frame_num - pic_idx_iperiod + 1, info->framerate);
	int pic_target_bit = MAX(info->min_pic_bit, info->predict_pic_avg_bit + (info->bit_error / smooth_win_size));
	// smooth consecutive rc-gop allocated bit

	rc_dbg_kernel("info->min_pic_bit %d info->pic_avg_bit %d info->bit_error %d smooth_win_size %d pic_target_bit %d\n",
		info->min_pic_bit, info->predict_pic_avg_bit, info->bit_error, smooth_win_size, pic_target_bit);

	if (pic_target_bit >= (info->predict_pic_avg_bit * 3 / 2)) {
		rc_dbg_kernel("reset bitError is too large, limit pic size increase 50%%, ptarget:%d, predict:%d\n",
			pic_target_bit, info->predict_pic_avg_bit);
		pic_target_bit = (info->predict_pic_avg_bit * 3 / 2);
	}

	// bitError reset
	if (info->bit_error >= info->target_bitrate || info->bit_error <= -info->target_bitrate) {
		rc_dbg_kernel("reset bitError errBit:%d, targetBit:%d\n",
			info->bit_error, info->target_bitrate);
		pic_target_bit = MAX(info->min_pic_bit, info->predict_pic_avg_bit);
	}

	if (info->is_last_pici == 0)
		pic_target_bit = (info->gop_pic_avg_bit * 25 + pic_target_bit * 75) / 100;

	info->gop_pic_avg_bit = pic_target_bit;
	gop_size = ((pic_idx / info->rc_gop_size) + ((pic_idx % info->rc_gop_size) != 0)) *
			info->rc_gop_size + 1 - pic_idx;
	info->gop_pic_left = info->is_last_pici ? (gop_size - 1) : gop_size;
	info->gop_bit_left = pic_target_bit * gop_size;
	info->bitrate_change = 0;
}

int get_avg_pframe_qp(struct rc_kernel_info_s *info)
{
	if (info->p_pic_cnt > 0)
#if SOFT_FLOAT
		return (((FLOAT_TO_INT(info->p_pic_qp_accum) + (info->p_pic_cnt >> 1)) /
			info->p_pic_cnt)) + info->ip_qp_delta;
#else
		return (int)(info->p_pic_qp_accum / (float32)info->p_pic_cnt +
			FLOAT_VAL_p5) + info->ip_qp_delta;
#endif
	else
		return info->last_level_qp[0];
}

int est_pic_bit_by_model(struct rc_kernel_info_s *info, unsigned int lambda, int is_ipic)
{
	unsigned int alpha = info->rq_model[is_ipic == 0].alpha;
	unsigned int beta = info->rq_model[is_ipic == 0].beta;
	unsigned int bpp;

	if (is_ipic)
		bpp = intra_lambda_to_bpp(lambda, alpha, beta, info->pic_text_cplx);
	else
		bpp = lambda_to_bpp(lambda, alpha, beta);
#if (!SOFT_FLOAT)
	return bpp * info->num_pixel;
#else
	return FLOAT_TO_INT_MODE(FLOAT_MUL(bpp, INT_TO_FLOAT(info->num_pixel)), 2);

#endif
}

int rc_ipic_bit_alloc(struct rc_kernel_info_s *info, int qp)
{
	unsigned int lambda = qp_to_lambda(INT_TO_FLOAT(qp));
	int intra_org_bits = est_pic_bit_by_model(info, lambda, 1);
	int intra_bits = CLIP(info->min_ipic_bit, info->max_ipic_bit, intra_org_bits);

	if (info->last_ipic_bit > 0) {
		int upperBitLimit = info->last_ipic_bit + info->neiI_bit_margin;
		int lowerBitLimit = info->last_ipic_bit - info->neiI_bit_margin;

		if (intra_bits > upperBitLimit)
			intra_bits = (2 * intra_bits + 8 * upperBitLimit) / 10;
		else if (intra_bits < lowerBitLimit)
			intra_bits = (2 * intra_bits + 8 * lowerBitLimit) / 10;
	}
	return intra_bits;
}

int est_pic_target_bits(struct rc_kernel_info_s *info, int rc_gop_first_frame)
{
	int gop_reman_avgBit = MAX(MAX(0, info->gop_bit_left) /
				MAX(1, info->gop_pic_left), info->min_pic_bit);
	int target_bits = (g_rc_gop_remain_bit_weight * gop_reman_avgBit +
				((100 - g_rc_gop_remain_bit_weight) * info->gop_pic_avg_bit)) / 100;

	target_bits = MAX(info->min_pic_bit, target_bits);

	if (0 == rc_gop_first_frame)
		target_bits *= info->rc_gop_pic_weight;

	return target_bits;
}

unsigned int calculate_lambda_intra(unsigned int alpha, unsigned int beta,
			unsigned int pic_text_cplx, unsigned int bitsPerPixel)
{
	#if (!SOFT_FLOAT)
	return ((alpha/256.0) * FLOAT_POW(pic_text_cplx/bitsPerPixel, beta));
	#else
	return FLOAT_MUL(FLOAT_DIV(alpha, INT_TO_FLOAT(256)),
		FLOAT_POW(FLOAT_DIV(pic_text_cplx, bitsPerPixel), beta));
	#endif
}

unsigned int est_pic_lambda(struct rc_kernel_info_s *info, int target_bits,
	int is_ipic, int pic_idx)
{
	int pic_lv = is_ipic == 0;
	unsigned int alpha = info->rq_model[pic_lv].alpha;
	unsigned int beta = info->rq_model[pic_lv].beta;
#if (!SOFT_FLOAT)
	unsigned int bpp = target_bits  / (float32)info->num_pixel;
#else
	unsigned int bpp = FLOAT_DIV(INT_TO_FLOAT(target_bits), INT_TO_FLOAT(info->num_pixel));
#endif
	unsigned int est_lambda;
	unsigned int last_level_lambda;
	unsigned int last_pic_lambda;
	unsigned int max_lambda, min_lambda;
	int is_first_ppic;
	int level_clip;

	if (is_ipic)
		est_lambda = calculate_lambda_intra(alpha, beta, info->pic_text_cplx, bpp);
	else
		est_lambda = FLOAT_MUL(alpha, FLOAT_POW(bpp, beta));

	last_level_lambda = info->last_level_lambda[pic_lv];
	last_pic_lambda = info->last_pic_lambda;
	is_first_ppic = (info->is_cur_pici == 0) && (info->is_last_pici == 1) &&
			(pic_idx > info->intra_period);
	level_clip = (info->is_cur_pici == 1) ? (pic_idx > info->intra_period) :
			(info->is_last_pici == 0);
	if (FLOAT_GT(last_level_lambda, FLOAT_VAL_0) && level_clip == 1) {
		unsigned int low = FLOAT_MUL(last_level_lambda, info->last_level_lambda_scale_l);
		unsigned int high = FLOAT_MUL(last_level_lambda, info->last_level_lambda_scale_h);

		est_lambda = FLOAT_CLIP(low, high, est_lambda);
	}
	if (FLOAT_GT(last_pic_lambda, FLOAT_VAL_0) && is_first_ppic == 1) {
		unsigned int low = FLOAT_MUL(last_pic_lambda, info->last_pic_lambda_scale_l);
		unsigned int high = FLOAT_MUL(last_pic_lambda, info->last_normal_lambda_scale_h);

		est_lambda = FLOAT_CLIP(low, high, est_lambda);
	} else if (FLOAT_GT(last_pic_lambda, FLOAT_VAL_0) && is_ipic == 0) {
		unsigned int low = FLOAT_MUL(last_pic_lambda, info->last_pic_lambda_scale_l);
		unsigned int high = FLOAT_MUL(last_pic_lambda, info->last_pic_lambda_scale_h);

		est_lambda = FLOAT_CLIP(low, high, est_lambda);
	} else if (FLOAT_GT(last_pic_lambda, FLOAT_VAL_0)) {
		unsigned int low = FLOAT_MUL(last_pic_lambda, info->last_normal_lambda_scale_l);
		unsigned int high = FLOAT_MUL(last_pic_lambda, info->last_normal_lambda_scale_h);

		est_lambda = FLOAT_CLIP(low, high, est_lambda);
	}
	max_lambda = (info->is_cur_pici) ? info->max_ilambda : info->max_lambda;
	min_lambda = (info->is_cur_pici) ? info->min_ilambda : info->min_lambda;
	est_lambda = FLOAT_CLIP(min_lambda, max_lambda, est_lambda);
	return est_lambda;
}

int est_pic_qp(struct rc_kernel_info_s *info, unsigned int lambda, int is_ipic, int pic_idx)
{
	int qp = lambda_to_qp(lambda);
	int pic_lv = is_ipic == 0;
	int last_level_qp = info->last_level_qp[pic_lv];
	int last_pic_qp = info->last_pic_qp;
	int is_first_ppic = (info->is_cur_pici == 0) &&
				(info->is_last_pici == 1) && (pic_idx > info->intra_period);
	int level_clip = (info->is_cur_pici == 1) ? (pic_idx > info->intra_period) :
				(info->is_last_pici == 0);
	int max_qp, min_qp;

	if (last_level_qp > 0 && level_clip == 1)
		qp = CLIP(last_level_qp - info->level_pic_qp_clip,
			last_level_qp + info->level_pic_qp_clip, qp);
	if (last_pic_qp > 0 && is_first_ppic == 1)
		qp = CLIP(last_pic_qp - info->last_pic_qp_clip, last_pic_qp + g_rc_pic_qp_normal_clip, qp);
	else if (last_pic_qp > 0 && is_ipic == 0)
		qp = CLIP(last_pic_qp - info->last_pic_qp_clip, last_pic_qp + info->last_pic_qp_clip, qp);
	else if (last_pic_qp > 0)
		qp = CLIP(last_pic_qp - info->pic_qp_normal_clip, last_pic_qp + info->pic_qp_normal_clip, qp);

	max_qp = (info->is_cur_pici) ? info->max_iqp : info->max_qp;
	min_qp = (info->is_cur_pici) ? info->min_iqp : info->min_qp;
	return CLIP(min_qp, max_qp, qp);
}

// --------------------- CVI RC kernel Set property ---------------------

void rc_kernel_set_text_cplx(struct rc_kernel_info_s *info, unsigned int madi)
{
	if (FLOAT_GT(madi, FLOAT_VAL_0))
		info->pic_text_cplx = FLOAT_POW(FLOAT_MAX(madi, FLOAT_VAL_1), g_rc_tc_beta);
}

void rc_kernel_set_min_max_qp(struct rc_kernel_info_s *info, int min_qp, int max_qp, int is_intra)
{
	if (is_intra == 1) {
		info->max_iqp = max_qp;
		info->min_iqp = min_qp;
		info->max_ilambda = qp_to_lambda(INT_TO_FLOAT(info->max_iqp));
		info->min_ilambda = qp_to_lambda(INT_TO_FLOAT(info->min_iqp));
	} else {
		info->max_qp = max_qp;
		info->min_qp = min_qp;
		info->max_lambda = qp_to_lambda(INT_TO_FLOAT(info->max_qp));
		info->min_lambda = qp_to_lambda(INT_TO_FLOAT(info->min_qp));
	}
}

void rc_kernel_set_bitrate_and_framerate(struct rc_kernel_info_s *info,
			int target_bitrate, unsigned int frame_rate)
{
	int max_ipic_bit_by_ipratio, max_ipic_bit_by_min_p_budget;
	int pic_avg_bit, target_bpp;
	unsigned int scale;

	if (target_bitrate > 0)
		info->target_bitrate = target_bitrate;

	if (FLOAT_GT(frame_rate, FLOAT_VAL_0)) {
		info->framerate = FLOAT_TO_INT(frame_rate);
		info->stat_frame_num = MAX(info->stat_time * info->framerate, info->framerate);

		if (info->intra_period > 0 && info->framerate > info->intra_period) {
			info->stat_frame_num = MIN(info->stat_time * info->framerate, info->intra_period);
			info->stat_bitrate = target_bitrate * info->stat_frame_num / info->framerate;
		} else {
			info->stat_bitrate = info->target_bitrate * info->stat_time;
		}
	} else
		rc_dbg_kernel("error! framerate < 0 !\n");
	// picture bit allocation param init
	if (info->framerate == 0) {
		info->framerate = 30;
	}

	pic_avg_bit = target_bitrate / info->framerate;
	info->pic_avg_bit = pic_avg_bit;
	info->neiI_bit_margin = info->target_bitrate / 10;
	max_ipic_bit_by_ipratio = (int)osal_div_s64(((long long)info->max_iprop *
				info->intra_period * target_bitrate),
				(info->framerate *
				(info->max_iprop + info->intra_period - 1)));

	max_ipic_bit_by_min_p_budget = (int)osal_div_s64((long long)info->intra_period *
						target_bitrate, info->framerate) -
						(info->min_pic_bit * (info->intra_period - 1));

	info->max_ipic_bit  = MIN(max_ipic_bit_by_ipratio, max_ipic_bit_by_min_p_budget);
	info->min_ipic_bit = (int)osal_div_s64((info->min_iprop * info->intra_period *
		(long long)target_bitrate),
		(info->framerate * (info->min_iprop + info->intra_period - 1)));

	// qpoffset
	scale = FLOAT_POW(INT_TO_FLOAT(2),
			FLOAT_DIV(INT_TO_FLOAT(-info->ip_qp_delta), INT_TO_FLOAT(6)));
	info->max_ipic_bit = FLOAT_TO_INT_MODE(FLOAT_MUL(scale,
				INT_TO_FLOAT(info->max_ipic_bit)), 2);

	if (info->last_ipic_bit > 0) {
		int num_of_ipics = info->stat_frame_num > info->intra_period ? info->stat_frame_num / info->intra_period : 1;

		info->predict_pic_avg_bit = MAX(
			FLOAT_TO_INT(
				FLOAT_DIV(
					INT_TO_FLOAT(
					MAX(0, info->stat_bitrate - num_of_ipics * info->last_ipic_bit))
					, INT_TO_FLOAT(info->stat_frame_num - num_of_ipics))), info->min_pic_bit);
	} else {
		info->predict_pic_avg_bit = info->pic_avg_bit;
	}
	info->avg_gop_lambda = FLOAT_VAL_minus_1;
	info->bitrate_change = 1;

	if (info->rc_mdl_updat_type == 0) {
		target_bpp = FLOAT_DIV(INT_TO_FLOAT(info->target_bitrate),
					FLOAT_MUL(frame_rate, INT_TO_FLOAT(info->num_pixel)));
		rc_model_update_param_init(info, target_bpp);
	}
	info->bit_error = 0;
	info->last_bit_error = 0;
}

void rc_kernel_set_level_pic_qp_clip(struct rc_kernel_info_s *info, int level_pic_qp_clip)
{
	info->level_pic_qp_clip = level_pic_qp_clip;
	info->last_level_lambda_scale_l = FLOAT_POW(FLOAT_VAL_2,
			FLOAT_DIV(INT_TO_FLOAT(-level_pic_qp_clip), FLOAT_VAL_3)
			);
	info->last_level_lambda_scale_h = FLOAT_POW(FLOAT_VAL_2,
			FLOAT_DIV(INT_TO_FLOAT(level_pic_qp_clip), FLOAT_VAL_3)
			);
}

void rc_kernel_set_level_last_pic_qp_clip(struct rc_kernel_info_s *info, int last_pic_qp_clip)
{
	info->last_pic_qp_clip = last_pic_qp_clip;
	info->last_pic_lambda_scale_l = FLOAT_POW(FLOAT_VAL_2,
					FLOAT_DIV(INT_TO_FLOAT(-last_pic_qp_clip), FLOAT_VAL_3)
					);
	info->last_pic_lambda_scale_h = FLOAT_POW(FLOAT_VAL_2,
					FLOAT_DIV(INT_TO_FLOAT(last_pic_qp_clip), FLOAT_VAL_3)
					);
}
void rc_kernel_set_ppic_qp_clip(struct rc_kernel_info_s *info, int pic_qp_normal_clip)
{
	info->pic_qp_normal_clip = pic_qp_normal_clip;
	info->last_normal_lambda_scale_l = FLOAT_POW(FLOAT_VAL_2,
					FLOAT_DIV(INT_TO_FLOAT(-pic_qp_normal_clip), FLOAT_VAL_3)
					);
	info->last_normal_lambda_scale_h = FLOAT_POW(FLOAT_VAL_2,
					FLOAT_DIV(INT_TO_FLOAT(pic_qp_normal_clip), FLOAT_VAL_3)
					);
}

void rc_kernel_set_rcmodel_param(struct rc_kernel_info_s *info,
		unsigned int alpha, unsigned int beta, int model_idx)
{
	struct rl_model_s *rq_model = info->rq_model;
	int mdl_i = CLIP(0, MAX_T_LAYER, model_idx);

	rq_model[mdl_i].alpha = alpha;
	rq_model[mdl_i].beta = beta;
}

void rc_kernel_rcmodel_update_step(struct rc_kernel_info_s *info,
		unsigned int alpha_step, unsigned int beta_step)
{
	info->alpha_step = alpha_step;
	info->beta_step = beta_step;
}
// --------------------- CVI RC kernel main flow control ---------------------

void rc_kernel_init(struct rc_kernel_info_s *info, struct rc_kernel_cfg_s *cfg)
{
	int rc_iter_num, base_rc_gop_size, size;

	info->intra_period = cfg->intra_period;
	info->num_pixel = cfg->num_pixel;
	info->ip_qp_delta = cfg->ip_qp_delta;
	info->first_frm_start_qp = cfg->first_frm_start_qp + info->ip_qp_delta;
	info->rc_mdl_updat_type = cfg->rc_mdl_updat_type;
	info->stat_time = cfg->stat_time;
	info->max_iprop = cfg->max_iprop;
	info->min_iprop = cfg->min_iprop;
	info->min_pic_bit = FLOAT_TO_INT_MODE(
			FLOAT_MUL(INT_TO_FLOAT(info->num_pixel), g_rc_min_ppic_bpp),
			2);

	rc_kernel_set_min_max_qp(info, cfg->min_iqp, cfg->max_iqp, 1);
	rc_kernel_set_min_max_qp(info, cfg->min_qp, cfg->max_qp, 0);
	// should be called after above params. are assigned
	rc_kernel_set_bitrate_and_framerate(info, cfg->target_bitrate * 1000, cfg->framerate);
	rc_kernel_set_text_cplx(info, g_pic_avg_tc);

	// find a proper smooth bitrate-constraint unit size
	rc_iter_num = 6;
	base_rc_gop_size = MAX(MIN(info->intra_period, info->stat_frame_num) / rc_iter_num, 1);
	info->rc_gop_size = 1;
	for (size = base_rc_gop_size; size <= info->intra_period; size++) {
		if (info->intra_period % size == 0) {
			info->rc_gop_size = size;
			break;
		}
	}
	//info->rc_gop_size = MAX(info->rc_gop_size, 4);
	// pre-calculate common floating point constant
	rc_kernel_set_level_last_pic_qp_clip(info, g_rc_last_pic_qp_clip);
	rc_kernel_set_level_pic_qp_clip(info, g_rc_level_pic_qp_clip);
	rc_kernel_set_ppic_qp_clip(info, g_rc_pic_qp_normal_clip);

	// RC model param init
	rc_kernel_set_rcmodel_param(info, g_rc_alpha_i, g_rc_beta_i, 0);
	rc_kernel_set_rcmodel_param(info, g_rc_alpha_p, g_rc_beta_p, 1);

	// variable reset
	info->bit_error = 0;
	info->last_bit_error = 0;
	info->last_ipic_bit = -1;
	info->is_cur_pici = 1;
	info->is_last_pici = 0;
	info->p_pic_qp_accum = FLOAT_VAL_0;
	info->p_pic_cnt = 0;
	info->is_first_pic = 1;
	info->last_level_lambda[0] = info->last_level_lambda[1] = FLOAT_VAL_minus_1;
	info->last_pic_lambda = FLOAT_VAL_minus_1;
	info->last_level_qp[0] = info->last_level_qp[1] = -1;
	info->last_pic_qp = -1;
	info->rc_gop_pic_weight = cfg->rc_gop_pic_weight;	// cbr:1, avbr:3
}

void rc_kernel_reenc_reset(struct rc_kernel_info_s *info, int re_enc_qp)
{
	rc_kernel_set_rcmodel_param(info, g_rc_alpha_i, g_rc_beta_i, 0);
	rc_kernel_set_rcmodel_param(info, g_rc_alpha_p, g_rc_beta_p, 1);
	info->is_first_pic = 1;
	info->first_frm_start_qp = re_enc_qp;
	info->last_level_lambda[0] = FLOAT_VAL_minus_1;
	info->last_level_qp[0] = -1;
	info->last_level_lambda[1] = FLOAT_VAL_minus_1;
	info->last_level_qp[1] = -1;
	info->last_pic_qp = -1;
}

static void rc_gop_bit_realloc(struct rc_kernel_info_s *info, int pic_idx)
{
	int pic_idx_in_iperiod = pic_idx % info->intra_period;
	int smooth_win_size = MAX(info->stat_frame_num - pic_idx_in_iperiod + 1, info->framerate);
	int pic_target_bit = MAX(info->min_pic_bit, info->predict_pic_avg_bit +
		(info->bit_error / smooth_win_size));

	// bitError reset
	if (info->bit_error >= info->target_bitrate || info->bit_error <= -info->target_bitrate) {
		rc_dbg_kernel("reset bitError errBit:%d, targetBit:%d\n",
			info->bit_error, info->target_bitrate);
		info->bit_error = 0;
		info->last_bit_error = 0;
		pic_target_bit = MAX(info->min_pic_bit, info->predict_pic_avg_bit);
	}

	// smooth consecutive rc-gop allocated bit
	if (info->is_last_pici == 0) {
		pic_target_bit = (info->gop_pic_avg_bit * 25 + pic_target_bit * 75) / 100;
	}

	info->gop_pic_avg_bit = pic_target_bit;
	info->gop_bit_left = pic_target_bit * info->gop_pic_left;
	info->bitrate_change = 0;
}
void rc_kernel_estimate_pic(struct rc_kernel_info_s *info,
		struct rc_kernel_pic_out_s *out, int is_ipic, int pic_idx)
{
	int qp = info->first_frm_start_qp;
	int pic_target_bit;
	unsigned int lambda;
	int target_bitByModel;
	int rc_gop_frame_idx = 0;

	info->is_cur_pici = is_ipic;

	if ((is_ipic && info->intra_period != 1) || info->is_first_pic == 1) {
		if(info->mismatch_count >= info->intra_period / 2) {
			rc_kernel_reenc_reset(info, info->first_frm_start_qp);
			info->mismatch_count = 0;
		}
		if (info->is_first_pic == 0)
			qp = get_avg_pframe_qp(info);

		pic_target_bit = rc_ipic_bit_alloc(info, qp);
	} else {
		if ((info->is_last_pici == 1) || (pic_idx % info->rc_gop_size == 1)
			|| (info->rc_gop_size == 1))
			rc_gop_bit_alloc(info, pic_idx);

		if (info->bitrate_change == 1) {
			rc_gop_bit_realloc(info, pic_idx);
		}
		rc_gop_frame_idx = ((pic_idx % info->stat_frame_num) % info->rc_gop_size);
		pic_target_bit = est_pic_target_bits(info, rc_gop_frame_idx);
	}

	lambda = est_pic_lambda(info, pic_target_bit, is_ipic, pic_idx);

	if (info->is_first_pic != 1 || info->intra_period == 1)
		qp = est_pic_qp(info, lambda, is_ipic, pic_idx);

	// re-allocate picture target bitrate
	if(!is_ipic && !info->is_last_pici) {
		rc_dbg_kernel("qp %d, bit_error %d, last_bit_error %d, last_est_qp %d\n",
			qp, info->bit_error, info->last_bit_error, info->last_est_qp);

		if (info->last_bit_error > 0 && (info->bit_error > info->last_bit_error) && qp > info->last_est_qp) {
			info->mismatch_count++;
		} else if (info->last_bit_error < 0 && (info->bit_error < info->last_bit_error) && qp < info->last_est_qp) {
			info->mismatch_count--;
		} else {
			if (info->mismatch_count)
				info->mismatch_count --;
		}
		rc_dbg_kernel("after adjust, qp %d\n", qp);
	}
	target_bitByModel = est_pic_bit_by_model(info, lambda, is_ipic);
	info->pic_target_bit = MAX((pic_target_bit + target_bitByModel) / 2, 0);
	// output parameters
	rc_dbg_kernel("picIdx:%d, isI:%d, tgtBit:%d, modelBit:%d, lambda:%d, qp:%d\n",
		pic_idx, is_ipic, pic_target_bit, target_bitByModel,
		FLOAT_TO_INT(lambda), qp);
	out->target_bit = info->pic_target_bit;
	out->qp = qp;
	info->last_est_qp = qp;
	out->lambda = lambda;
}

void rc_kernel_update_pic(struct rc_kernel_info_s *info,
	struct rc_kernel_pic_in_s *stats, int is_ipic)
{
	int pic_lv;
	unsigned int alpha, beta;
	int skip_update_coeff = 0;

	if (FLOAT_LE(stats->encoded_lambda, FLOAT_VAL_0))
		info->last_pic_lambda = qp_to_lambda(stats->encoded_qp);
	else
		info->last_pic_lambda = stats->encoded_lambda;

	info->last_pic_qp = FLOAT_TO_INT(stats->encoded_qp);

	pic_lv = is_ipic == 0;
	// update bitrate status
	info->last_bit_error = info->bit_error;
	if (is_ipic == 1) {
		info->avg_gop_lambda = FLOAT_VAL_minus_1;
		if (info->intra_period != 1) {
			int num_of_ipics = info->stat_frame_num > info->intra_period ? info->stat_frame_num / info->intra_period : 1;

			info->predict_pic_avg_bit = FLOAT_TO_INT(
				FLOAT_DIV(
					INT_TO_FLOAT(info->stat_bitrate - num_of_ipics * stats->encoded_bit),
					INT_TO_FLOAT(info->stat_frame_num - num_of_ipics)));
			rc_dbg_kernel("stat_bitrate:%d, ipic_num:%d, ipic_bit:%d, predict:%d\n",
				info->stat_bitrate, num_of_ipics, stats->encoded_bit,
				info->predict_pic_avg_bit);
		} else {
			info->predict_pic_avg_bit = info->stat_bitrate;
		}

		// bitError self-correction
		if (info->bit_error >= (info->stat_bitrate - stats->encoded_bit))
			info->bit_error = info->bit_error / 2;
	} else if (is_ipic == 0) {
		info->bit_error = CLIP(-MAX_BIT_ERROR, MAX_BIT_ERROR,
			info->bit_error + info->predict_pic_avg_bit - stats->encoded_bit);
		rc_dbg_kernel("p frame bitError:%d, predict:%d, actual:%d\n",
			info->bit_error, info->predict_pic_avg_bit, stats->encoded_bit);
	}

	info->gop_bit_left -= stats->encoded_bit;
	info->gop_pic_left -= 1;

	if (is_ipic == 0 && stats->skip_ratio == FLOAT_VAL_minus_1)
		goto MDL_PARAM_UPDATE_END;

	// update model parameters
	alpha = info->rq_model[pic_lv].alpha;
	beta = info->rq_model[pic_lv].beta;

	if (is_ipic == 1) {
		update_alpha_beta_intra(&alpha, &beta, info->pic_text_cplx,
							info->pic_target_bit, stats->encoded_bit);
	} else if (info->rc_mdl_updat_type == 0) {
		// LMS algorithm
		unsigned int cal_lambda;
		unsigned int input_lambda;
		unsigned int log_lambda_diff;
		unsigned int alpha_incr;
		unsigned int lnbpp;
		unsigned int beta_incr;
#if (!SOFT_FLOAT)
		unsigned int pic_actual_bpp = stats->encoded_bit / (float32)(info->num_pixel);
#else
		unsigned int pic_actual_bpp =  FLOAT_DIV(stats->encoded_bit, info->num_pixel);
#endif

		cal_lambda = FLOAT_MUL(alpha, FLOAT_POW(pic_actual_bpp, beta));
		input_lambda = info->last_pic_lambda;
		cal_lambda = FLOAT_CLIP(FLOAT_DIV(input_lambda, FLOAT_VAL_10),
				FLOAT_MUL(input_lambda, FLOAT_VAL_10), cal_lambda);
		log_lambda_diff = FLOAT_SUB(FLOAT_LOG(input_lambda), FLOAT_LOG(cal_lambda));
		alpha_incr = FLOAT_MUL(FLOAT_MUL(info->alpha_step, log_lambda_diff), alpha);
		alpha = FLOAT_ADD(alpha, alpha_incr);
		lnbpp = FLOAT_LOG(pic_actual_bpp);
		lnbpp = FLOAT_CLIP(FLOAT_VAL_minus_5, FLOAT_VAL_minus_p01, lnbpp);
		beta_incr = FLOAT_MUL(FLOAT_MUL(info->beta_step, log_lambda_diff), lnbpp);
		beta = FLOAT_ADD(beta, beta_incr);
		if (!skip_update_coeff) {
			alpha = FLOAT_CLIP(g_rc_alpha_min_value, g_rc_alpha_max_value, alpha);
			beta = FLOAT_CLIP(g_rc_beta_min_value, g_rc_beta_max_value, beta);
		}
	} else { // RD function analytics
#if (!SOFT_FLOAT)
		unsigned int pic_actual_bpp = stats->encoded_bit / (float32)(info->num_pixel);
#else
		unsigned int pic_actual_bpp =  FLOAT_DIV(stats->encoded_bit, info->num_pixel);
#endif
		unsigned int updated_k = FLOAT_DIV(FLOAT_MUL(pic_actual_bpp,
							info->last_pic_lambda), stats->mse);
		unsigned int negative_update_k = FLOAT_MUL(FLOAT_VAL_minus_1, updated_k);
		unsigned int updated_c = FLOAT_DIV(stats->mse,
						FLOAT_POW(pic_actual_bpp, negative_update_k));
		unsigned int update_scale = FLOAT_CLIP(FLOAT_VAL_p1, FLOAT_VAL_p9,
							FLOAT_SUB(FLOAT_VAL_1, stats->skip_ratio));
		unsigned int new_alpha = FLOAT_MUL(updated_c, updated_k);
		unsigned int new_beta = FLOAT_SUB(FLOAT_VAL_0, FLOAT_ADD(updated_k, FLOAT_VAL_1));
		unsigned int one_minus_update_scale = FLOAT_SUB(FLOAT_VAL_1, update_scale);
		unsigned int update_alpha = FLOAT_ADD(FLOAT_MUL(update_scale, new_alpha),
							FLOAT_MUL(one_minus_update_scale, alpha));
		unsigned int update_beta = FLOAT_ADD(FLOAT_MUL(update_scale, new_beta),
							FLOAT_MUL(one_minus_update_scale, beta));
		if (!skip_update_coeff) {
			alpha = FLOAT_CLIP(g_rc_alpha_min_value, g_rc_alpha_max_value, update_alpha);
			beta = FLOAT_CLIP(g_rc_beta_min_value, g_rc_beta_max_value, update_beta);
		}
	}

	info->rq_model[pic_lv].alpha = alpha;
	info->rq_model[pic_lv].beta = beta;
	info->last_level_lambda[pic_lv] = info->last_pic_lambda;
	info->last_level_qp[pic_lv] = info->last_pic_qp;
	if (is_ipic == 0) {
		info->p_pic_qp_accum = FLOAT_ADD(info->p_pic_qp_accum, stats->encoded_qp);
		info->p_pic_cnt += 1;
	}

MDL_PARAM_UPDATE_END:
	if (is_ipic == 1) {
		info->last_ipic_bit = stats->encoded_bit;
		info->p_pic_qp_accum = 0;
		info->p_pic_cnt = 0;
	}
	info->is_last_pici = info->is_cur_pici;
	info->is_first_pic = 0;
	// texture complexity for I frame model
	rc_kernel_set_text_cplx(info, stats->madi);
}
