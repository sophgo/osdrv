/* SPDX-License-Identifier: (GPL-2.0+ OR MIT) */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#define MODULE_TAG "jpege_rc"

#include "cvi_rc_model.h"
#include "vc_cfg.h"
#include "vc_rc_api.h"
#include "vc_log.h"

#define DCTSIZE2 64
#define Q_CLIP_RANGE			12
#define CVI_RC_DEF_ALPHA		18
#define CVI_RC_DEF_BETA			2

static const unsigned int std_luminance_quant_tbl[DCTSIZE2] = {
	16,  11, 12, 14,  12,  10,  16,	 14,  13, 14,  18,  17,	 16,
	19,  24, 40, 26,  24,  22,  22,	 24,  49, 35,  37,  29,	 40,
	58,  51, 61, 60,  57,  51,  56,	 55,  64, 72,  92,  78,	 64,
	68,  87, 69, 55,  56,  80,  109, 81,  87, 95,  98,  103, 104,
	103, 62, 77, 113, 121, 112, 100, 120, 92, 101, 103, 99,
};

static const unsigned int std_chrominance_quant_tbl[DCTSIZE2] = {
	17, 18, 18, 24, 21, 24, 47, 26, 26, 47, 99, 66, 56, 66, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
};

void jpege_add_quant_table(unsigned char *q_table,
				  const unsigned int base_table[DCTSIZE2],
				  int scale_factor, unsigned int force_baseline)
{
	int i = 0;

	for (i = 0; i < DCTSIZE2; i++) {
		unsigned int temp =
			((long)base_table[i] * scale_factor + 50L) / 100L;
		/* limit the values to the valid range */
		if (temp <= 0L)
			temp = 1L;
		if (temp > 32767L)
			temp = 32767L; /* max quantizer needed for 12 bits */
		if (force_baseline && temp > 255L)
			temp = 255L; /* limit to baseline range if requested */
		q_table[i] = (unsigned char)temp;
	}
}

void jpege_get_qmat(int scale_factor, unsigned char *qmat_tab0,
			   unsigned char *qmat_tab1)
{
	unsigned int force_baseline = 1;

	jpege_add_quant_table(qmat_tab0, std_luminance_quant_tbl,
				 scale_factor, force_baseline);
	jpege_add_quant_table(qmat_tab1, std_chrominance_quant_tbl,
				 scale_factor, force_baseline);
}

static int jpege_quality_scaling(int quality)
/* Convert a user-specified quality rating to a percentage scaling factor
 * for an underlying quantization table, using our recommended scaling curve.
 * The input 'quality' factor should be 0 (terrible) to 100 (very good).
 */
{
	/* Safety limit on quality factor.  Convert 0 to 1 to avoid zero divide. */
	if (quality <= 0)
		quality = 1;
	if (quality > 100)
		quality = 100;

	/* The basic table is used as-is (scaling 100) for a quality of 50.
	 * Qualities 50..100 are converted to scaling percentage 200 - 2*Q;
	 * note that at Q=100 the scaling is 0, which will cause jpege_add_quant_table
	 * to make all the table entries 1 (hence, minimum quantization loss).
	 * Qualities 1..50 are converted to scaling percentage 5000/Q.
	 */
	if (quality < 50)
		quality = 5000 / quality;
	else
		quality = 200 - quality * 2;

	return quality;
}

enum vc_ret_e  rc_jpeg_start(void *ctx, struct enc_rc_task_s *task)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	struct jpeg_enc_info_s *enc_info = p->cfg.enc_info;

	if (p->cfg.bitrate != 0 || enc_info->open_param.quality) {
		if (enc_info->open_param.quality == 0) {
			struct rc_kernel_pic_out_s *pic_out = &p->pic_out;
			int qs;

			rc_kernel_estimate_pic(&p->rc_kernel_info, pic_out,
										1, task->info.frm_idx);
			qs = FLOAT_TO_INT(pic_out->lambda);
			if (qs < p->min_qs) {
				qs = p->min_qs;
				pic_out->lambda = INT_TO_FLOAT(qs);
			} else if (qs > p->max_qs) {
				qs =  p->max_qs;
				pic_out->lambda = INT_TO_FLOAT(qs);
			}

			if (task->info.frm_idx > 0) {
				qs = (qs + p->last_intra_qp) / 2;
				pic_out->lambda = INT_TO_FLOAT(qs);
			}
			p->last_intra_qp = qs;
			jpege_get_qmat(
				qs,
				enc_info->open_param.qmat_tab[DC_TABLE_INDEX0],
				enc_info->open_param.qmat_tab[AC_TABLE_INDEX0]);
		} else {
			jpege_get_qmat(
				jpege_quality_scaling(
					enc_info->open_param.quality),
				enc_info->open_param.qmat_tab[DC_TABLE_INDEX0],
				enc_info->open_param.qmat_tab[AC_TABLE_INDEX0]);
		}
		osal_memcpy(enc_info->open_param.qmat_tab[DC_TABLE_INDEX1],
			enc_info->open_param.qmat_tab[DC_TABLE_INDEX0], 64);
		osal_memcpy(enc_info->open_param.qmat_tab[AC_TABLE_INDEX1],
			enc_info->open_param.qmat_tab[AC_TABLE_INDEX0], 64);
	}

	return VC_OK;
}

enum vc_ret_e rc_jpeg_end(void *ctx, struct enc_rc_task_s *task)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	struct rc_kernel_pic_in_s *pic_in = &p->pic_in;

	pic_in->encoded_qp = INT_TO_FLOAT(-1);
	pic_in->encoded_lambda = p->pic_out.lambda;
	pic_in->madi = INT_TO_FLOAT(-1);
	pic_in->encoded_bit = task->info.bit_real;
	pic_in->mse = INT_TO_FLOAT(-1);
	pic_in->skip_ratio = INT_TO_FLOAT(-1);
	rc_kernel_update_pic(&p->rc_kernel_info, pic_in, 1);
	return VC_OK;
}

static int calc_jpeg_start_qp(int target_bit, int total_mb)
{
	static int mb_num[9] = {
		0,     200,   700,   1200,
		2000,  4000,  8000,  16000,
		20000
	};

	static int tab_bit[9] = {
		3780,  3570,  3150,  2940,
		2730,  3780,  2100,  1680,
		2100
	};

	static unsigned char qscale2qp[96] = {
		15,  15,  15,  15,  15,  16,  18,  20,  21,  22,  23,  24,
		25,  25,  26,  27,  28,  28,  29,  29,  30,  30,  30,  31,
		31,  32,  32,  33,  33,  33,  34,  34,  34,  34,  35,  35,
		35,  36,  36,  36,  36,  36,  37,  37,  37,  37,  38,  38,
		38,  38,  38,  39,  39,  39,  39,  39,  39,  40,  40,  40,
		40,  41,  41,  41,  41,  41,  41,  41,  42,  42,  42,  42,
		42,  42,  42,  42,  43,  43,  43,  43,  43,  43,  43,  43,
		44,  44,  44,  44,  44,  44,  44,  44,  45,  45,  45,  45,
	};

	int cnt = 0;
	int index;
	int i;

	for (i = 0; i < 8; i++) {
		if (mb_num[i] > total_mb)
			break;
		cnt++;
	}

	index = (total_mb * tab_bit[cnt] - 350) / target_bit;
	index = CLIP3(4, 95, index);

	return qscale2qp[index];
}

enum vc_ret_e rc_jpg_init(void *ctx, struct rc_cfg_s *cfg)
{
	struct rc_model_ctx_s *p = (struct rc_model_ctx_s *)ctx;
	int div, res;
	int mb_width = (((cfg->width + 15) >> 4) << 4) / 16;
	int mb_height = (((cfg->height + 15) >> 4) << 4) / 16;
	div = (cfg->frame_rate >> 16) + 1;
	res = cfg->frame_rate & 0xFFFF;

	if (!p->rc_kernel_init) {
		p->rc_kernel_cfg.stat_time = 2;
		p->rc_kernel_cfg.rc_mdl_updat_type = 0;
		p->rc_kernel_cfg.max_iqp = 51;
		p->rc_kernel_cfg.min_iqp = 1;
		p->rc_kernel_cfg.max_qp = p->rc_kernel_cfg.max_iqp;
		p->rc_kernel_cfg.min_qp = p->rc_kernel_cfg.min_iqp;
		p->rc_kernel_cfg.max_iprop = 100;
		p->rc_kernel_cfg.min_iprop = 1;
		p->max_qs = (cfg->min_qs >= 0) ? jpege_quality_scaling(cfg->min_qs) : 1;
		p->min_qs = (cfg->max_qs >= 0) ? jpege_quality_scaling(cfg->max_qs) : 100;
		p->rc_kernel_cfg.intra_period = 1;
		p->rc_kernel_cfg.num_pixel = cfg->width * cfg->height;
		p->rc_kernel_cfg.ip_qp_delta = cfg->ip_qp_delta;
		p->rc_kernel_cfg.target_bitrate = cfg->bitrate;
		p->rc_kernel_cfg.rc_gop_pic_weight = 1;
		p->rc_kernel_cfg.framerate = FLOAT_DIV(INT_TO_FLOAT(res),
										 INT_TO_FLOAT(div));
		p->rc_kernel_cfg.first_frm_start_qp = calc_jpeg_start_qp(cfg->bitrate, mb_width * mb_height);
		rc_kernel_init(&p->rc_kernel_info, &p->rc_kernel_cfg);
		rc_kernel_set_level_last_pic_qp_clip(&p->rc_kernel_info, Q_CLIP_RANGE);
		rc_kernel_set_level_pic_qp_clip(&p->rc_kernel_info, Q_CLIP_RANGE);
		rc_kernel_set_ppic_qp_clip(&p->rc_kernel_info, Q_CLIP_RANGE);
		rc_kernel_set_rcmodel_param(&p->rc_kernel_info,
				INT_TO_FLOAT(CVI_RC_DEF_ALPHA),
				INT_TO_FLOAT(CVI_RC_DEF_BETA),
				0);
	}
	osal_memcpy(&p->cfg, cfg, sizeof(struct rc_cfg_s));
	return VC_OK;
}

enum vc_ret_e rc_jpg_check_reenc(void *ctx, struct enc_rc_task_s *task) {
	return VC_OK;
}
enum vc_ret_e rc_jpg_deinit(void *ctx)
{
	return VC_OK;
}
const struct rc_impl_api_s default_jpege = {
	"default",
	CODEC_JPEG,
	sizeof(struct rc_model_ctx_s),
	rc_jpg_init,
	rc_jpg_deinit,
	rc_jpg_check_reenc,
	rc_jpeg_start,
	rc_jpeg_end,
	rc_model_proc_show,
};

