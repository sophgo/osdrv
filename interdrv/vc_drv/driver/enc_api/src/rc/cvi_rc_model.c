// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "cvi_rc_model.h"
#include "h2645_type.h"
#include "vc_common.h"
#include "rc_kernel/float_point/float_point.h"
#include "vc_log.h"
#include "rc_debug.h"

#define RC_MDL_UPDATE_TYPE	1
#define RC_MB_UNIT_LOG2         2
#define RC_MB_UNIT              (1 << RC_MB_UNIT_LOG2)
#define RC_MB_ROW_LOG2          2
#define RC_MB_ROW               (1 << RC_MB_ROW_LOG2)
#define RC_CTU_PIXEL_NUMBER     (16 * 16 * RC_MB_UNIT)
#define HEVC_CTU_PIXEL_NUMBER  (64 * 64)
#define LAMBDA_FRAC_BIT 2
#define LC_LAMBDA_FRAC_BIT 7

static void fill_hw_qp_lut(struct rc_model_ctx_s *p, struct enc_rc_task_info_s *rc_info,
			int slice_type, int qp_offset, struct rc_kernel_pic_out_s *pic_out);

static const int qp_to_lambda_table_hevc_default_fix[2][QP_NUM] = {
	// I
	{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 4, 5, 7, 9, 11, 14, 18, 22, 28,
	36, 45, 57, 72, 91, 115, 145, 183, 231, 291, 367, 463, 583, 735, 926, 1167, 1470,
	1853, 2334, 2941, 3706, 4669, 5883, 7412, 9338, 11766, 14824, 18677
	},
	// P
	{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 4, 5, 6, 8, 10, 13, 17, 21, 27, 34,
	43, 55, 69, 87, 110, 138, 174, 220, 277, 349, 440, 554, 698, 880, 1108, 1397, 1760,
	2217, 2794, 3520, 4435, 5588, 7041, 8871, 11177, 14083, 17743
	}
};

static const int qp_to_lambda_table_avc_default_fix[2][QP_NUM] = {
	// I
	{ 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 25, 32,
	41, 51, 65, 82, 103, 130, 164, 206, 260, 328, 413, 520, 656, 826, 1041, 1312,
	1653, 2083, 2625, 3307, 4167, 5250, 6615, 8334, 10500, 13230, 16668, 21001, 26460
	},
	// P
	{ 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 25, 32, 41, 51,
	65, 82, 103, 130, 164, 206, 260, 328, 413, 520, 656, 826, 1041, 1312, 1653, 2083, 2625,
	3307, 4167, 5250, 6615, 8334, 10500, 13230, 16668, 21001, 26460
	}
};

static const int qp_to_sqrt_lambda_table_hevc_default_fix[2][QP_NUM] = {
	// I
	{ 24, 27, 30, 34, 38, 43, 48, 54, 60, 68, 76, 86, 96, 108, 121, 136, 153, 172, 193,
	216, 243, 273, 306, 344, 386, 433, 487, 546, 613, 688, 773, 867, 974, 1093, 1227, 1377,
	1546, 1735, 1948, 2186, 2454, 2755, 3092, 3471, 3896, 4373, 4908, 5510, 6184, 6942,
	7792, 8746
	},
	// P
	{ 23, 26, 29, 33, 37, 41, 47, 52, 59, 66, 74, 83, 94, 105, 118, 133, 149, 167, 188, 211,
	237, 266, 299, 335, 376, 422, 474, 532, 598, 671, 753, 845, 949, 1065, 1196, 1342, 1507,
	1691, 1898, 2131, 2392, 2685, 3014, 3383, 3797, 4262, 4784, 5370, 6028, 6766, 7595, 8525
	}
};

static const int qp_to_sqrt_lambda_table_avc_default_fix[2][QP_NUM] = {
	// I
	{ 28, 32, 36, 40, 45, 51, 57, 64, 72, 81, 91, 102, 115, 129, 144, 162, 182, 204, 230, 258,
	289, 325, 365, 409, 460, 516, 579, 650, 730, 819, 920, 1032, 1159, 1301, 1460, 1639, 1840,
	2065, 2318, 2602, 2921, 3279, 3680, 4131, 4637, 5205, 5842, 6558, 7361, 8262, 9274, 10410
	},
	// P
	{ 28, 32, 36, 40, 45, 51, 57, 64, 72, 81, 91, 102, 115, 129, 144, 162, 182, 204, 230, 258,
	289, 325, 365, 409, 460, 516, 579, 650, 730, 819, 920, 1032, 1159, 1301, 1460, 1639, 1840,
	2065, 2318, 2602, 2921, 3279, 3680, 4131, 4637, 5205, 5842, 6558, 7361, 8262, 9274, 10410
	}
};

static unsigned int qp_to_lambda(unsigned int qp)
{
	return FLOAT_EXP((FLOAT_DIV(FLOAT_SUB(qp, FLOAT_VAL_13p7122), FLOAT_VAL_4p2005)));
}

static void rc_set_bitrate_param(void *ctx)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	struct rc_cfg_s *p_rc_cfg = &p->cfg;
	struct rc_kernel_cfg_s *p_rc_ker_cfg = &p->rc_kernel_cfg;
	struct rc_kernel_info_s *p_rc_ker_info = &p->rc_kernel_info;
	int frame_rate_div, frame_rate_res;

	// VBR
	if (p_rc_cfg->rc_mode == RC_MODE_VBR) {
		p_rc_ker_cfg->target_bitrate =
			(p_rc_cfg->bitrate * p_rc_cfg->change_pos) / 100;
	} else if (p_rc_cfg->rc_mode == RC_MODE_AVBR) {
		int min_percent = p_rc_cfg->min_still_percent;
		int mot_lv = p->period_motion_lv;
		int mot_bit_ratio = 0, bitrate_by_mot_lv = 0;

		if (p_rc_cfg->svc_enable && p_rc_cfg->smart_rc_cfg.complex_scene_detect_en) {
			min_percent = p->period_dci_lv <=
						 p_rc_cfg->smart_rc_cfg.complex_scene_low_th ?
						 min_percent : p_rc_cfg->smart_rc_cfg.middle_min_percent;
			min_percent = p->period_dci_lv >=
						 p_rc_cfg->smart_rc_cfg.complex_scene_hight_th ?
						 p_rc_cfg->smart_rc_cfg.complex_min_percent : min_percent;
		}

		mot_bit_ratio =
			(((100 - min_percent) * (mot_lv)) / 255) + min_percent;
		bitrate_by_mot_lv = (p_rc_cfg->bitrate * mot_bit_ratio) / 100;
		p_rc_ker_cfg->target_bitrate =
			(bitrate_by_mot_lv * p_rc_cfg->change_pos) / 100;
		p_rc_cfg->last_min_percent = min_percent;
		rc_dbg_avbr("min_percent %d new bitrate = %d period_dci_lv %d mot_ratio %d bitrate %d\n",
			   min_percent, p_rc_ker_cfg->target_bitrate,
			   p->period_dci_lv, mot_bit_ratio, p_rc_cfg->bitrate);
	} else {
		p_rc_ker_cfg->target_bitrate = p_rc_cfg->bitrate;
	}

	frame_rate_div = (p_rc_cfg->frame_rate >> 16) + 1;
	frame_rate_res = p_rc_cfg->frame_rate & 0xFFFF;

	p_rc_ker_info->pic_avg_bit = (int)(p_rc_ker_cfg->target_bitrate * 1000 *
		frame_rate_div / frame_rate_res);

	rc_dbg_avbr("gop_size = %d\n", p_rc_cfg->gop);
	{
		unsigned int frame_rate = FLOAT_DIV(INT_TO_FLOAT(frame_rate_res),
				INT_TO_FLOAT(frame_rate_div));

		rc_kernel_set_bitrate_and_framerate(&p->rc_kernel_info, p_rc_ker_cfg->target_bitrate * 1000, frame_rate);
	}
}

static int rc_avbr_calc_avg_motion_lv(void *ctx)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int win_size = p->cfg.bitrate_chg_period;
	int accum = 0, idx = 0;

	rc_dbg_avbr("win_size = %d\n", win_size);
	for (idx = 0; idx < win_size; idx++) {
		accum += p->pic_motion_lv_window[idx % win_size];
	}

	return CLIP3(0, 255, (accum / win_size));
}

static int rc_avbr_calc_avg_dcilv(void *ctx)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int win_size = p->cfg.bitrate_chg_period;
	int accum = 0, idx = 0;

	for (idx = 0; idx < win_size; idx++)
		accum += p->pic_dci_lv_window[idx % win_size];

	return accum / win_size;
}

static int rc_calc_avg_window(int *val, int win_size)
{
	int accum = 0, idx = 0;

	for (idx = 0; idx < win_size; idx++)
		accum += val[idx];

	return accum / win_size;
}

static int rc_avbr_pic_ctrl(void *ctx, int frm_idx, int pic_motion_level, int pic_dci_lv)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int change_br_en = 0;
	int win_size, coring_offset, coring_in, coring_out, coring_gain;
	int framerate = 0, frame_rate_div = 0, frame_rate_res = 0;
	int i = 0;
	int is_motion_state = 1;

	rc_dbg_avbr("frm_idx = %d, pic_motion_level = %d, pic_dci_lv = %d\n",
		   frm_idx, pic_motion_level, pic_dci_lv);
	if (p->cfg.rc_mode != RC_MODE_AVBR) {
		return 0;
	}
	win_size = p->cfg.bitrate_chg_period;
	coring_offset = p->cfg.pure_still_thr;
	coring_in = pic_motion_level;
	coring_out = CLIP3(0, 255, (coring_in - coring_offset));
	rc_dbg_avbr("pic mot in = %d, mot lv = %d\n", coring_in, coring_out);

	for (i = 0; i < 4; i++) {
		p->last_motion_levels[i] = p->last_motion_levels[i + 1];
	}
	p->last_motion_levels[4] = coring_out;
	if (coring_out == 0) {
		is_motion_state = 0;
	} else {
		for (i = 0; i < 4; i++) {
			if (p->last_motion_levels[i] >= p->last_motion_levels[i+ 1] ||
				p->last_motion_levels[i] == 0) {
					is_motion_state = 0;
				break;
			}
		}
	}
	p->pic_motion_lv_window[frm_idx % win_size] = coring_out;
	p->pic_dci_lv_window[frm_idx % win_size] = pic_dci_lv;
	p->avbr_change_br_en = 0;
	coring_gain = p->cfg.motion_sensitivity;
	p->last_period_dci_lv = p->period_dci_lv;
	p->period_dci_lv = rc_avbr_calc_avg_dcilv(ctx);
	p->period_motion_lv_raw = rc_avbr_calc_avg_motion_lv(ctx);
	p->period_motion_lv =
		CLIP3(0, 255, (p->period_motion_lv_raw * coring_gain) / 10);
	rc_dbg_avbr("period_motion_lv_raw = %d period_motion_lv = %d\n",
		    p->period_motion_lv_raw, p->period_motion_lv);
	p->avbr_chg_valid_cnt =
		(p->avbr_chg_valid_cnt > 0) ?
			      (p->avbr_chg_valid_cnt - 1) :
			      0;
	if (is_motion_state) {
		p->period_motion_lv_raw = coring_out;
		p->period_motion_lv =
			CLIP3(0, 255, (p->period_motion_lv_raw * coring_gain) / 10);
		p->avbr_chg_valid_cnt = 0;
	}
	rc_dbg_avbr("avbr_chg_valid_cnt = %d\n", p->avbr_chg_valid_cnt);
	if (p->avbr_chg_valid_cnt == 0) {
		int motion_lv_lower;
		// quantize motion diff to avoid too frequently bitrate change
		int diff_mot_lv = (p->last_period_motion_lv >
				 p->period_motion_lv) ?
					      (p->last_period_motion_lv -
					 p->period_motion_lv) >>
						4 :
					      (p->period_motion_lv -
					 p->last_period_motion_lv) >>
						4;
		int diff_dci_lv = osal_abs(p->last_period_dci_lv - p->period_dci_lv);

		change_br_en =
			(diff_mot_lv >= 1) || (p->period_motion_lv == 0 &&
					     p->last_period_motion_lv > 0 &&
					     p->last_period_motion_lv <= 16) ||
						 (diff_dci_lv >= 80);
		motion_lv_lower = CLIP3(
			0, 255, p->last_period_motion_lv - AVBR_MOT_LOWER_THR);
		p->period_motion_lv =
			osal_max(motion_lv_lower, p->period_motion_lv);

		if (change_br_en || is_motion_state) {
			frame_rate_div = (p->cfg.frame_rate >> 16) + 1;
			frame_rate_res = p->cfg.frame_rate & 0xFFFF;
			framerate = (frame_rate_res / frame_rate_div);
			if (framerate == 0) {
				framerate = p->cfg.gop;
			}

			p->last_period_motion_lv = p->period_motion_lv;
			p->avbr_change_br_en = 1;
			p->avbr_chg_valid_cnt = osal_max(
				20, framerate); //AVBR_MAX_BITRATE_WIN;
		}
	}

	return (change_br_en || is_motion_state) ? 1 : 0;

}

int rc_avbr_get_qp_delta(void *ctx)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int q_delta = 0;

	do {
		int q_diff = 0;
		int still_qp = p->cfg.max_still_qp;
		int max_qp = (p->cfg.max_i_qp + p->cfg.max_qp) >> 1;
		int ratio = CLIP3(0, 64, 64 - p->period_motion_lv_raw);

		q_diff= MIN(0, still_qp - max_qp);
		q_delta = (ratio * q_diff) >> 6;
		p->q_delta = q_delta;
	} while (0);

	return p->cfg.svc_enable ? 0 : q_delta;
}

/******************** main flow *************************/
enum vc_ret_e rc_model_init(void *ctx, struct rc_cfg_s *cfg)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int div, res;
	int bit_rate_chg = 0;

	div = (cfg->frame_rate >> 16) + 1;
	res = cfg->frame_rate & 0xFFFF;
	p->frame_rate = res / div;
	if (!p->rc_kernel_init) {
		p->rc_kernel_cfg.stat_time = cfg->stat_time;
		p->rc_kernel_cfg.max_iqp = cfg->max_i_qp;
		p->rc_kernel_cfg.min_iqp = cfg->min_i_qp;
		p->rc_kernel_cfg.max_qp = cfg->max_qp;
		p->rc_kernel_cfg.min_qp = cfg->min_qp;
		p->rc_kernel_cfg.rc_gop_pic_weight = (cfg->rc_mode == RC_MODE_AVBR) ? 3 : 1;
		p->rc_kernel_cfg.first_frm_start_qp = cfg->first_frmstart_qp;
		p->rc_kernel_cfg.max_iprop = cfg->max_i_prop;
		p->rc_kernel_cfg.min_iprop = cfg->min_i_prop;
		p->rc_kernel_cfg.intra_period = cfg->gop;
		if (cfg->codec == CODEC_H264) {
			p->rc_kernel_cfg.num_pixel = VC_ALIGN(cfg->width, 16) *
							VC_ALIGN(cfg->height, 16);
		} else {
			p->rc_kernel_cfg.num_pixel = cfg->width * cfg->height;
		}
		p->rc_kernel_cfg.ip_qp_delta = -cfg->ip_qp_delta;
		p->rc_kernel_cfg.rc_mdl_updat_type = RC_MDL_UPDATE_TYPE;
		p->rc_kernel_cfg.target_bitrate = cfg->bitrate;
		p->rc_kernel_cfg.framerate = FLOAT_DIV(INT_TO_FLOAT(res),
										 INT_TO_FLOAT(div));
		rc_kernel_init(&p->rc_kernel_info, &p->rc_kernel_cfg);
		p->row_qp_lut.entry_num = ROW_Q_LUT_SIZE;
		p->row_qp_lut.mode = NEAREST;
		p->row_qp_lut.center_idx = (ROW_Q_LUT_SIZE >> 1);
		p->rc_kernel_init = 1;
		p->bps_buffer = p->rc_kernel_cfg.target_bitrate * 400;

	}
	if (p->cfg.frame_rate != cfg->frame_rate ||
		p->cfg.bitrate != cfg->bitrate) {
		bit_rate_chg = 1;
	}

	if (p->cfg.max_i_qp != cfg->max_i_qp ||
		p->cfg.min_i_qp != cfg->min_i_qp) {
		rc_kernel_set_min_max_qp(&p->rc_kernel_info, cfg->min_i_qp,  cfg->max_i_qp, 1);
	}

	if (p->cfg.max_qp != cfg->max_qp ||
		p->cfg.min_qp != cfg->min_qp) {
		rc_kernel_set_min_max_qp(&p->rc_kernel_info, cfg->min_qp, cfg->max_qp, 0);
	}
	osal_memcpy(&p->cfg, cfg, sizeof(struct rc_cfg_s));

	if (bit_rate_chg)
		rc_set_bitrate_param(p);

	if (p->cfg.rc_mode == RC_MODE_AVBR) {
		int base_period, idx;
		for (base_period = AVBR_MAX_BITRATE_WIN; base_period  > 0; base_period--) {
			if (p->cfg.gop % base_period == 0) {
				p->cfg.bitrate_chg_period = base_period;
				break;
			}
		}
		for (idx = 0; idx < AVBR_MAX_BITRATE_WIN; idx++) {
			p->pic_motion_lv_window[idx] = AVBR_MOT_LV_DEFAULT;
		}
		p->period_motion_lv = AVBR_MOT_LV_DEFAULT;
		p->last_period_motion_lv = AVBR_MOT_LV_DEFAULT;
	}
	return VC_OK;
}

enum vc_ret_e check_super_frame(struct rc_model_ctx_s *ctx, struct enc_rc_task_s *task)
{
	enum vc_ret_e ret = VC_OK;
	int bits_thr = 0;
	struct super_frame_s *p_super_frame = &ctx->cfg.supr_frm;

	if (p_super_frame->super_frm_mode_en) {
		bits_thr = p_super_frame->super_pfrm_bits_thr;
		if (task->status.is_intra)
			bits_thr = p_super_frame->super_ifrm_bits_thr;

		if ((unsigned int) task->info.bit_real >= bits_thr) {
			task->status.reencode_times++;
			task->status.reencode = 1;
			if (p_super_frame->super_frm_mode_en == DRV_SUPERFRM_REENCODE_IDR &&
				task->status.slice_type != I_SLICE)
				task->status.super_frame_reenc_idr = 1;
			ret = VC_NOK;
		}
		rc_dbg_reenc("reencode = %d super_frame_reenc_idr = %d, reencode_times %d\n",
			task->status.reencode,
			task->status.super_frame_reenc_idr,
			task->status.reencode_times);
	}
	return ret;
}


enum vc_ret_e rc_model_deinit(void *ctx)
{
	return VC_OK;
}

enum vc_ret_e rc_model_check_reenc(void *ctx, struct enc_rc_task_s *task)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	struct rc_kernel_pic_out_s *pic_out = &p->pic_out;
	unsigned int madi = 0;
	int pre_qp = 0;
	int bits_thr = 0;
	int qp_delta = 0;
	int ratio_x4 = 0;

	task->status.reencode = 0;
	if (task->status.reencode_times >= p->cfg.max_re_encode_times)
		return VC_OK;

	madi = FLOAT_DIV(
					FLOAT_MUL(
						FLOAT_MUL(INT_TO_FLOAT(task->info.madi_sum),
							FLOAT_VAL_1p6), FLOAT_VAL_256),
						INT_TO_FLOAT(task->info.number_pixel_align32));
	if (FLOAT_LT(madi, FLOAT_VAL_1))
		madi = FLOAT_VAL_1;

	if (!check_super_frame(ctx, task))
		return VC_OK;

	/*
	 * Proportional QP adjustment based on bit overshoot ratio.
	 * H.264/H.265 codec model: every +6 QP approximately halves the bitrate.
	 * Therefore: delta_qp ≈ 6 * log2(bit_real / bits_thr)
	 * Use integer ratio_x4 = (bit_real * 4) / bits_thr to avoid division loss:
	 *   ratio_x4 <= 5 → ratio ~1.0~1.25x → delta_qp 3
	 *   ratio_x4 <= 6 → ratio ~1.25~1.5x → delta_qp 4
	 *   ratio_x4  > 6 → ratio  > 1.5x    → delta_qp 6 (max)
	 */
	bits_thr = (int)(task->status.is_intra ?
		p->cfg.supr_frm.super_ifrm_bits_thr :
		p->cfg.supr_frm.super_pfrm_bits_thr);

	if (bits_thr > 0 && task->info.bit_real > 0) {
		ratio_x4 = (task->info.bit_real * 4) / bits_thr;
		if (ratio_x4 <= 5)
			qp_delta = 3;
		else if (ratio_x4 <= 6)
			qp_delta = 4;
		else
			qp_delta = 6;
	} else {
		qp_delta = 3;
	}

	/* capture QP before modification so fill_hw_qp_lut gets the correct offset */
	pre_qp = pic_out->qp;
	pic_out->qp = pic_out->qp + qp_delta;

	rc_kernel_set_text_cplx(&p->rc_kernel_info, madi);
	rc_dbg_reenc("before task->info.qp_target = %d encode_qp %d bit_real %d bits_thr %d ratio_x4 %d qp_delta %d\n",
		task->info.qp_target,
		task->info.qp_sum / task->info.qp_cnt, task->info.bit_real,
		bits_thr, ratio_x4, qp_delta);
	pic_out->qp = VC_CLIP3(task->info.qp_min, task->info.qp_max, pic_out->qp);
	task->info.qp_target = pic_out->qp;
	if (task->status.super_frame_reenc_idr)
		rc_kernel_reenc_reset(&p->rc_kernel_info, task->info.qp_target);
	else
		fill_hw_qp_lut(p, &task->info, task->status.slice_type, pre_qp - pic_out->qp, pic_out);
	rc_dbg_reenc("after task->info.qp_target = %d\n", task->info.qp_target);
	return VC_OK;
}

void rc_hier_calc_dealt_qp(struct rc_model_ctx_s *p, int slice_type)
{
	struct hierarchical_qp_s *p_hier_qp = &p->cfg.hierarchical_qp;

	if (!p_hier_qp->hiercal_qp_en)
		return;

	if (slice_type ==  I_SLICE) {
		p->hier_frm_cnt[3] = 0;
		p->hier_frm_cnt[2] = 0;
		p->hier_frm_cnt[1] = 0;
		p->hier_frm_cnt[0] = 0;
		p->qp_temporal_id = 0;
	} else {
		if (p->hier_frm_cnt[3] < p_hier_qp->hiercal_qp_frm_num[3]) {
			p->hier_frm_cnt[3]++;
			p->qp_temporal_id = 4;
		} else if (p->hier_frm_cnt[2] < p_hier_qp->hiercal_qp_frm_num[2]) {
			p->hier_frm_cnt[2]++;
			p->hier_frm_cnt[3] = 0;
			p->qp_temporal_id = 3;
		} else if (p->hier_frm_cnt[1] < p_hier_qp->hiercal_qp_frm_num[1]) {
			p->hier_frm_cnt[1]++;
			p->hier_frm_cnt[3] = 0;
			p->hier_frm_cnt[2] = 0;
			p->qp_temporal_id = 2;
		} else if (p->hier_frm_cnt[0] < p_hier_qp->hiercal_qp_frm_num[0]) {
			p->hier_frm_cnt[0]++;
			p->hier_frm_cnt[3] = 0;
			p->hier_frm_cnt[2] = 0;
			p->hier_frm_cnt[1] = 0;
			p->qp_temporal_id = 1;
		} else {
			p->hier_frm_cnt[3] = 0;
			p->hier_frm_cnt[2] = 0;
			p->hier_frm_cnt[1] = 0;
			p->hier_frm_cnt[0] = 0;
			p->qp_temporal_id = 0;
		}
	}
}

static unsigned int intra_lambda_to_bpp(unsigned int lambda,
	unsigned int alpha, unsigned int beta, unsigned int tc)
{
	//unsigned int MADPerPixel = getPicTextCplx(p_rc);
	unsigned int MADPerPixel = tc;
	unsigned int bpp_div_tc =
		FLOAT_POW(
				FLOAT_DIV(
					FLOAT_MUL(FLOAT_VAL_256, lambda),
					alpha),
				FLOAT_DIV(FLOAT_VAL_minus_1, beta));
	unsigned int bpp = FLOAT_MUL(MADPerPixel, bpp_div_tc);
	return bpp;
}

static unsigned int lambda_to_bpp(unsigned int lambda, unsigned int alpha, unsigned int beta)
{
	return FLOAT_POW(FLOAT_DIV(lambda, alpha), FLOAT_DIV(FLOAT_VAL_1, beta));
}

static int lambda_to_qp(unsigned int lambda)
{
	//unsigned int bias = FLOAT_ADD(FLOAT_VAL_13p7122, FLOAT_VAL_p05);
#if SOFT_FLOAT
	return FLOAT_TO_INT(FLOAT_ADD(FLOAT_MUL(FLOAT_VAL_4p2005,
		FLOAT_LOG(lambda)), FLOAT_VAL_13p7122));
#else
	return (int)(4.2005 * FLOAT_LOG(lambda) + 13.7122 + 0.5);
#endif
}

static void lut_set_input_entry(struct hw_lut *p_lut, int idx, int val)
{
	p_lut->input[idx] = val;
};
static void lut_set_output_entry(struct hw_lut *p_lut, int idx, int val)
{
	p_lut->output[idx] = val;
};

void fixed_qp_to_lambda_init(struct enc_rc_task_info_s *rc_info,
	enum CODEC_TYPE codec_type, enum slice_type_e slice_type, int qp)
{
	int slice_idx = slice_type == I_SLICE ? 0 : 1;

	if (codec_type == CODEC_H265) {
		rc_info->lambda_table[qp] =
			qp_to_lambda_table_hevc_default_fix[slice_idx][qp];
		rc_info->sqrt_lambda_table[qp] =
			qp_to_sqrt_lambda_table_hevc_default_fix[slice_idx][qp];
	} else {
		rc_info->lambda_table[qp] =
				qp_to_lambda_table_avc_default_fix[slice_idx][qp];
		rc_info->sqrt_lambda_table[qp] =
				qp_to_sqrt_lambda_table_avc_default_fix[slice_idx][qp];
	}

}

static void fill_hw_qp_lut(struct rc_model_ctx_s *p, struct enc_rc_task_info_s *rc_info,
			int slice_type, int qp_offset, struct rc_kernel_pic_out_s *pic_out)
{

	struct rc_kernel_info_s *info = &p->rc_kernel_info;
	struct rc_kernel_cfg_s *cfg = &p->rc_kernel_cfg;
	int frame_level = (slice_type == I_SLICE) ? 0 : 1;
	unsigned int est_pic_lambda = pic_out->lambda;
	int num_pel_in_ctu = (p->cfg.codec == CODEC_H265) ?
			HEVC_CTU_PIXEL_NUMBER : RC_CTU_PIXEL_NUMBER;
	unsigned int alpha = info->rq_model[frame_level].alpha;
	unsigned int beta = info->rq_model[frame_level].beta;
	unsigned int bpp = (slice_type == I_SLICE)
					? intra_lambda_to_bpp(est_pic_lambda,
					alpha, beta, info->pic_text_cplx)
					: lambda_to_bpp(est_pic_lambda, alpha, beta);

	int center_qp = lambda_to_qp(est_pic_lambda);
	int center_entry = p->row_qp_lut.center_idx;
	int iter_num = p->row_qp_lut.entry_num >> 1;
	int qp, blk_min_qp, blk_max_qp;
	unsigned int lambda_scale;
	unsigned int upper_lambda = est_pic_lambda;
	unsigned int lower_lambda = est_pic_lambda;
	unsigned int lambda_step_scale = FLOAT_VAL_LAMBDA_STEP_SCALE;
	int center_bits;
	int iter;

	p->row_qp_lut.input = rc_info->bit_per_ctu; //direct to rc_info
	p->row_qp_lut.output = rc_info->row_base_qp; //direct to rc_info
	osal_memset(p->row_qp_lut.input, 0x0, sizeof(int) * ROW_Q_LUT_SIZE);
	osal_memset(p->row_qp_lut.output, 0x0, sizeof(int) * ROW_Q_LUT_SIZE);


	for (iter = 0; iter < iter_num; iter++) {
		unsigned int upper_bpp, lower_bpp;
		int upperEntry = center_entry + iter + 1;
		int lowerEntry = center_entry - iter - 1;
		int upper_bits, lower_bits;

		upper_lambda = FLOAT_MUL(upper_lambda, lambda_step_scale);
		lower_lambda = FLOAT_DIV(lower_lambda, lambda_step_scale);
		upper_bpp = (slice_type == I_SLICE)
						? intra_lambda_to_bpp(upper_lambda, alpha,
						beta, info->pic_text_cplx)
						: lambda_to_bpp(upper_lambda, alpha, beta);
		lower_bpp = (slice_type == I_SLICE)
						? intra_lambda_to_bpp(lower_lambda, alpha,
						beta, info->pic_text_cplx)
						: lambda_to_bpp(lower_lambda, alpha, beta);
		upper_bits = FLOAT_TO_INT_MODE(FLOAT_MUL(upper_bpp,
				INT_TO_FLOAT(num_pel_in_ctu)), 2);
		lower_bits = FLOAT_TO_INT_MODE(FLOAT_MUL(lower_bpp,
				INT_TO_FLOAT(num_pel_in_ctu)), 2);
		lut_set_input_entry(&p->row_qp_lut, upperEntry,
			VC_CLIP3(lowerEntry, (1 << ROW_Q_LUT_IN_BD) - 1, upper_bits));
		lut_set_input_entry(&p->row_qp_lut, lowerEntry,
			VC_CLIP3(upperEntry, (1 << ROW_Q_LUT_IN_BD) - 1, lower_bits));

		lut_set_output_entry(&p->row_qp_lut, upperEntry,
					VC_CLIP3(0, 51, lambda_to_qp(upper_lambda) - qp_offset));
		lut_set_output_entry(&p->row_qp_lut, lowerEntry,
					VC_CLIP3(0, 51, lambda_to_qp(lower_lambda) - qp_offset));
	}
	center_bits = FLOAT_TO_INT_MODE(FLOAT_MUL(bpp, INT_TO_FLOAT(num_pel_in_ctu)), 2);
	lut_set_input_entry(&p->row_qp_lut, center_entry
			, VC_CLIP3(center_entry, (1 << ROW_Q_LUT_IN_BD) - 1, center_bits));


	lut_set_output_entry(&p->row_qp_lut, center_entry,
			VC_CLIP3(MIN_QP, MAX_QP, center_qp - qp_offset));

	// qp to lambda table
	blk_min_qp = (slice_type == I_SLICE) ? cfg->min_iqp : cfg->min_qp;
	blk_max_qp = (slice_type == I_SLICE) ? cfg->max_iqp : cfg->max_qp;
	lambda_scale = FLOAT_DIV(est_pic_lambda, qp_to_lambda(INT_TO_FLOAT(center_qp)));
	for (qp = MIN_QP; qp <= MAX_QP; qp++) {
		if (qp >= blk_min_qp && qp <= blk_max_qp) {
			unsigned int lambda =
				FLOAT_MUL(lambda_scale, qp_to_lambda(INT_TO_FLOAT(qp)));
			unsigned int sqrtLambda = FLOAT_POW(lambda, FLOAT_VAL_p5);

			rc_info->lambda_table[qp] = FLOAT_TO_INT_MODE(FLOAT_MUL(lambda,
						INT_TO_FLOAT((1 << LAMBDA_FRAC_BIT))), 2);
			rc_info->sqrt_lambda_table[qp] = FLOAT_TO_INT_MODE(FLOAT_MUL(sqrtLambda,
						INT_TO_FLOAT(1 << LC_LAMBDA_FRAC_BIT)), 2);

		} else {
			rc_info->lambda_table[qp] = 0;
			rc_info->sqrt_lambda_table[qp] = 0;
		}
	}
}

int check_framelost(struct rc_model_ctx_s *p, int is_iframe)
{
	struct frame_lost_s *frame_lost = &p->cfg.frame_lost;
	int need_drop = 0;

	if (!frame_lost->frm_lost_open)
		return 0;

	if (p->bps_buffer > frame_lost->frm_lost_bps_thr &&
	    p->frame_skip_cnt < frame_lost->enc_frm_gaps && !is_iframe) {
		need_drop = 1;
		p->frame_skip_cnt++;
	} else {
		need_drop = 0;
		p->frame_skip_cnt = 0;
	}
	rc_dbg_drop("frame drop: %d  %d / %d\n", need_drop,
		    p->bps_buffer, frame_lost->frm_lost_bps_thr);
	return need_drop;
}

static int bit_per_mb[7] = {
	2,  4,  5,  7,  10,  15,  24,
};

static int bit2mse[7] = {
	275, 220, 190, 170, 150, 80, 50
};

int debreath_get_mse_thrd(int bit_mb)
{
	int idx = 0;

	for (idx = 0; idx < 7; idx++) {
		if (bit_mb <= bit_per_mb[idx])
			break;
	}
	idx = VC_CLIP3(0, 7, idx);
	return bit2mse[idx];
}

void debreath_calc_qp(struct rc_model_ctx_s *p, struct enc_rc_task_s *task, struct rc_kernel_pic_out_s *pic_out)
{
	int avg_mse = rc_calc_avg_window(p->last_mse_window, DBT_WIN_SIZE);
	int avg_mv  = rc_calc_avg_window(p->last_mv_window, DBT_WIN_SIZE);
	int debr_qp_delta = 0;

	int frame_rate = p->frame_rate;
	int target_bitrate = p->cfg.bitrate * 1000;

	task->info.debreath_en = 0;
	if (p->cfg.debreath_effect.enable && task->status.is_intra && p->last_i_mse) {
		int gop_size = p->cfg.gop;
		int intra_left_bits = 0;

		intra_left_bits = target_bitrate * gop_size / frame_rate - p->pbits_used;
		rc_dbg_impl("p->last_i_real_bits %d pic_out->target_bit = %d, pic_out->qp = %d, p->last_intra_qp %d pic_motion_level %d\n",
			p->last_i_real_bits, pic_out->target_bit, pic_out->qp, p->last_intra_qp, avg_mv);
		if (!p->mse_thrd) {
			int mb_num = ((p->cfg.width + 15) / 16) * ((p->cfg.height + 15) / 16);
			int bit_per_mb = (target_bitrate + p->frame_rate * mb_num - 1) / (p->frame_rate * mb_num);

			p->mse_thrd = debreath_get_mse_thrd(bit_per_mb);
		}
		if (avg_mv <= 50) {
			task->info.debreath_en = 1;
			if (p->last_i_real_bits > intra_left_bits * 105 / 100) {
				pic_out->qp = p->last_intra_qp + 1;
				return;
			}
			if (((p->last_i_real_bits - pic_out->target_bit < p->last_i_real_bits * 2 / 10) ||
				(p->last_i_real_bits - pic_out->target_bit < -p->last_i_real_bits * 2 / 10)) &&  pic_out->qp > p->last_intra_qp) {
				pic_out->qp = p->last_intra_qp;
			}
			rc_dbg_impl("pic_out->qp %d avg_mse = %d, last_i_mse = %d mse_thrd %d max_intra_bits %d\n", pic_out->qp, avg_mse, p->last_i_mse, p->mse_thrd, intra_left_bits);
			if ((avg_mse - p->last_i_mse < (int)(p->last_i_mse * 2 / 10) ||
				avg_mse - p->last_i_mse > -(int)(p->last_i_mse * 2 / 10)) && p->last_i_mse > 0) {
				debr_qp_delta = 0;
				if ( p->last_i_mse > p->mse_thrd && avg_mv < 20) {
					if (p->last_i_real_bits <= intra_left_bits * 97 / 100)
						debr_qp_delta -= 1;
					else if (p->last_i_real_bits < intra_left_bits * 85 / 100)
						debr_qp_delta -= 2;
				}
			} else if (avg_mse > p->last_i_mse && p->last_i_mse > 0) {
				debr_qp_delta = (avg_mse / p->last_i_mse) * p->cfg.debreath_effect.s32_strength0 / 10;
				debr_qp_delta = CLIP3(0, 6, debr_qp_delta);
			} else if(avg_mse < p->last_i_mse && p->last_i_mse > 0) {
				debr_qp_delta = (p->last_i_mse / avg_mse) * p->cfg.debreath_effect.s32_strength0 / 10;
				debr_qp_delta = -CLIP3(0, 6, debr_qp_delta);
			}
		}
		pic_out->qp += debr_qp_delta;
		pic_out->qp = VC_CLIP3(task->info.qp_min, p->last_intra_qp + 2, pic_out->qp);
	}
}

enum vc_ret_e rc_model_start(void *ctx, struct enc_rc_task_s *task)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int ret = 0;
	int qp_offset = 0;

	if (task->status.slice_type == I_SLICE) {
		task->info.qp_min = p->cfg.min_i_qp;
		task->info.qp_max = p->cfg.max_i_qp;
	} else {
		task->info.qp_min = p->cfg.min_qp;
		task->info.qp_max = p->cfg.max_qp;
	}
	p->frm_lv_max_qp = task->info.qp_max;
	p->frm_lv_min_qp = task->info.qp_min;
	if (p->cfg.rc_mode == RC_MODE_FIXQP) {
		if (task->status.slice_type == I_SLICE) {
			task->info.qp_target = p->cfg.i_qp;
			task->info.qp_min = 0;
			task->info.qp_max = 51;
		} else {
			task->info.qp_target = p->cfg.p_qp;
			task->info.qp_min = 0;
			task->info.qp_max = 51;
		}
		fixed_qp_to_lambda_init(&task->info, p->cfg.codec,
			task->status.slice_type, task->info.qp_target);
	} else {
		struct rc_kernel_pic_out_s *pic_out = &p->pic_out;

		if (check_framelost(p, task->status.is_intra)) {
			if (p->cfg.frame_lost.frame_lost_mode)
				task->status.force_pskip = 1;
			else
				task->status.drop = 1;
			return 0;
		}

		if (p->cfg.rc_mode == RC_MODE_AVBR) {
			int min_qp_delta = 4;

			ret = rc_avbr_pic_ctrl(ctx, task->info.frm_idx,
				task->info.pic_motion_level, task->info.pic_dci_level);
			if (ret) {
				rc_set_bitrate_param(ctx);
				rc_avbr_get_qp_delta(ctx);
			};
			p->frm_lv_max_qp = task->info.qp_max + p->q_delta;
			p->frm_lv_max_qp = VC_MIN(p->frm_lv_max_qp, task->info.qp_max);
			p->frm_lv_min_qp = task->info.qp_min + min_qp_delta;
			rc_dbg_cfg("frm_lv_max_qp = %d, frm_lv_min_qp = %d\n",
				p->frm_lv_max_qp, p->frm_lv_min_qp);
		}

		rc_kernel_estimate_pic(&p->rc_kernel_info, pic_out,
				task->status.slice_type == I_SLICE, task->info.frm_idx);

		if (p->cfg.hierarchical_qp.hiercal_qp_en) {
			rc_hier_calc_dealt_qp(p, task->status.slice_type);
			if (p->qp_temporal_id) {
				int hier_qp_delta =
					p->cfg.hierarchical_qp.hiercal_qp_delta[p->qp_temporal_id - 1];
				pic_out->qp -= hier_qp_delta;
			}
		}

		if (p->cfg.virtual_i_period) {
			if (task->status.slice_type == I_SLICE)
				pic_out->qp -= p->cfg.bg_qp_delta;
			if (task->status.ref_mode == REF_TO_PREV_LT_REF)
				pic_out->qp -= p->cfg.vi_qp_delta;
		}

		if (p->recheck_qp && !task->status.is_intra) {
			if (p->last_encode_qp < 30) {
				pic_out->qp += 9;
			} else if (p->last_encode_qp < 40) {
				pic_out->qp += 6;
			} else {
				pic_out->qp += 2;
			}
			p->recheck_qp = 0;
		}
		debreath_calc_qp(p, task, pic_out);
		pic_out->qp = VC_CLIP3(p->frm_lv_min_qp, p->frm_lv_max_qp, pic_out->qp);
		task->info.qp_target = pic_out->qp;
		qp_offset = lambda_to_qp(pic_out->lambda) - pic_out->qp;
		fill_hw_qp_lut(p, &task->info, task->status.slice_type, qp_offset, pic_out);
		task->info.bit_target = pic_out->target_bit;
		rc_dbg_impl("task->info.qp_target = %d, pic_out->qp = %d, pic_out->target_bit = %d\n",
			task->info.qp_target, pic_out->qp, pic_out->target_bit);
		if (task->status.slice_type == I_SLICE) {
			p->last_intra_qp = pic_out->qp;
		}
	}
	return VC_OK;
}


enum vc_ret_e rc_model_end(void *ctx, struct enc_rc_task_s *task)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	struct rc_kernel_info_s *rc_ker_info = &p->rc_kernel_info;
	struct rc_kernel_pic_in_s *pic_in = &p->pic_in;
	union enc_frm_status_s *status = &task->status;

	pic_in->encoded_bit = task->info.bit_real;
	pic_in->encoded_qp = FLOAT_DIV(INT_TO_FLOAT(task->info.qp_sum),
			INT_TO_FLOAT(task->info.qp_cnt));
	pic_in->encoded_lambda = 0;
	p->blk_delta_qp_accum = task->info.blk_delta_qp_accum;
	pic_in->skip_ratio = FLOAT_DIV(INT_TO_FLOAT(task->info.num_skip),
			INT_TO_FLOAT(task->info.num_pixel));

	pic_in->madi = FLOAT_DIV(
					FLOAT_MUL(
						FLOAT_MUL(INT_TO_FLOAT(task->info.madi_sum),
							FLOAT_VAL_1p6), FLOAT_VAL_256),
						INT_TO_FLOAT(task->info.number_pixel_align32));
	if (FLOAT_LT(pic_in->madi, FLOAT_VAL_1))
		pic_in->madi = FLOAT_VAL_1;

	pic_in->mse = FLOAT_DIV(INT_TO_FLOAT(task->info.mse_sum),
			INT_TO_FLOAT(task->info.num_pixel));
	rc_kernel_update_pic(rc_ker_info, pic_in, status->is_intra);

	if (task->info.bit_real >= 5 * task->info.bit_target && !status->is_intra) {
		p->recheck_qp = 1;
		p->last_encode_qp = FLOAT_TO_INT(pic_in->encoded_qp);
	}

	if (status->is_intra) {
		p->last_i_mse = (unsigned int)task->info.mse_sum / (unsigned int)task->info.num_pixel;
		p->last_i_real_bits = task->info.bit_real;
		p->pbits_used = 0;
	} else {
		p->pbits_used += task->info.bit_real;
	}
	p->last_mse_window[task->info.frm_idx % DBT_WIN_SIZE] = (unsigned int)task->info.mse_sum /  (unsigned int)task->info.num_pixel;
	p->last_mv_window[task->info.frm_idx % DBT_WIN_SIZE] = task->info.pic_motion_level;
	p->bps_buffer = VC_MAX(p->bps_buffer + pic_in->encoded_bit - rc_ker_info->pic_avg_bit, 0);

	return VC_OK;

}

extern void vc_seq_puts(void *file, const char *s);
extern void vc_seq_printf (void *file, const char *fmt, ...);

void rc_model_proc_show(void *seq_file, void *ctx,
			   int chl_id)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	struct rc_cfg_s *rc_info = &p->cfg;
	struct rc_kernel_cfg_s *p_rc_ker_cfg = &p->rc_kernel_cfg;

	vc_seq_printf(seq_file,
		"realBitrate: %d\t minPercent: %d\t MotionLv: %d\t senecCplx: %d\n",
		p_rc_ker_cfg->target_bitrate, rc_info->last_min_percent,
		p->last_period_motion_lv, p->period_dci_lv);

	vc_seq_printf(seq_file,
		"rcMinIqp: %d\t rcMaxIqp: %d\t rcMinqp: %d\t rcMaxqp: %d\t cur_qp: %d\n",
		p_rc_ker_cfg->min_iqp, p_rc_ker_cfg->max_iqp,
		p_rc_ker_cfg->min_qp, p_rc_ker_cfg->max_qp,
		p->pic_out.qp);
}

