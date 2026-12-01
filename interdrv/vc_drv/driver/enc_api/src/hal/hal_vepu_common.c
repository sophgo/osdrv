// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "hal_vepu_common.h"
#include "vc_common.h"
#include "vc_enc_cmd.h"
#include "h2645_type.h"
#include "vc_log.h"
#include "reg_vc_sys.h"
#include "hal_hw_bufs.h"

#define MV_SAD_GAIN_FRAC_BIT    4
#define MV_SAD_GAIN_MAX         0x3f

#define MADI_GAIN_FRAC_BIT    4
#define SUB_SPL_SHT 2
//const unsigned int g_ctxSubSplShift = 2;
static int32_t h264_tc_thrd[TC_LUT_SIZE] = {0, 0, 0, 0, 3, 3, 5, 5, 8, 8, 8, 15, 15, 20, 25, 25};
static int32_t h264_tcqp_thrd[TC_LUT_SIZE + 1] = {-8, -7, -6, -5, -4, -3, -2, -1,
			0, 1, 2, 3, 4, 5, 6, 7, 8};
static int32_t h264_lum_thrd[LUM_LUT_SIZE] = {30, 100, 150, 175, 200};
static int32_t h264_lumqp_delta[LUM_LUT_SIZE] = {0, -1, 0, 1, 1};

static int32_t h265_tc_thrd[TC_LUT_SIZE] = {0, 0, 0, 0, 3, 3, 5, 5, 8, 8, 8, 15, 15, 20, 25, 25};
static int32_t h265_tcqp_thrd[TC_LUT_SIZE + 1] = {-8, -7, -6, -5, -4, -3, -2, -1,
			0, 1, 2, 3, 4, 5, 6, 7, 8};
static int32_t h265_lum_thrd[LUM_LUT_SIZE] = {30, 100, 150, 175, 200};
static int32_t h265_lumqp_delta[LUM_LUT_SIZE] = {0, -1, 0, 1, 1};

static int32_t debreath_tc_thrd[TC_LUT_SIZE] = {0, 0, 0, 0, 3, 5, 5, 8, 12, 12, 15, 15, 20, 25, 35, 35};

const unsigned int g_state_entropy[128] = {
	0x08000, 0x08000, 0x076da, 0x089a0, 0x06e92, 0x09340, 0x0670a, 0x09cdf, 0x06029, 0x0a67f,
	0x059dd, 0x0b01f, 0x05413, 0x0b9bf, 0x04ebf, 0x0c35f, 0x049d3, 0x0ccff, 0x04546, 0x0d69e,
	0x0410d, 0x0e03e, 0x03d22, 0x0e9de, 0x0397d, 0x0f37e, 0x03619, 0x0fd1e, 0x032ee, 0x106be,
	0x02ffa, 0x1105d, 0x02d37, 0x119fd, 0x02aa2, 0x1239d, 0x02836, 0x12d3d, 0x025f2, 0x136dd,
	0x023d1, 0x1407c, 0x021d2, 0x14a1c, 0x01ff2, 0x153bc, 0x01e2f, 0x15d5c, 0x01c87, 0x166fc,
	0x01af7, 0x1709b, 0x0197f, 0x17a3b, 0x0181d, 0x183db, 0x016d0, 0x18d7b, 0x01595, 0x1971b,
	0x0146c, 0x1a0bb, 0x01354, 0x1aa5a, 0x0124c, 0x1b3fa, 0x01153, 0x1bd9a, 0x01067, 0x1c73a,
	0x00f89, 0x1d0da, 0x00eb7, 0x1da79, 0x00df0, 0x1e419, 0x00d34, 0x1edb9, 0x00c82, 0x1f759,
	0x00bda, 0x200f9, 0x00b3c, 0x20a99, 0x00aa5, 0x21438, 0x00a17, 0x21dd8, 0x00990, 0x22778,
	0x00911, 0x23118, 0x00898, 0x23ab8, 0x00826, 0x24458, 0x007ba, 0x24df7, 0x00753, 0x25797,
	0x006f2, 0x26137, 0x00696, 0x26ad7, 0x0063f, 0x27477, 0x005ed, 0x27e17, 0x0059f, 0x287b6,
	0x00554, 0x29156, 0x0050e, 0x29af6, 0x004cc, 0x2a497, 0x0048d, 0x2ae35, 0x00451, 0x2b7d6,
	0x00418, 0x2c176, 0x003e2, 0x2cb15, 0x003af, 0x2d4b5, 0x0037f, 0x2de55
};

static const int hevc_sigfic_scale_init_fix[2][2][4][2] = {
	{
		//[luma][INTER]
		{ {-32768, -32768}, {8397, 81920}, {5301, 92995}, {-32768, -32768} },
		// [luma][INTRA]
		{ {23547, 54394}, {15708, 60293}, {16118, 61276}, {-32768, -32768} }
	},
	{
		// [chroma][INTER]
		{ {8457, 53903}, {6782, 76349}, {-32768, -32768}, {-32768, -32768} },
		// [chroma][INTRA]
		{ {12779, 52592}, {11141, 75431}, {-32768, -32768}, {-32768, -32768} }
	}
};

static const int avc_sigfic_scale_init_fix[2][2][2][2] = {
	{
		{ { 18350, 69468 }, { 10485, 104857 } }, // [luma][INTER]
		{ { 26214, 76021 }, { 11796, 98304 } }, // [luma][INTRA]
	},
	{
		{ { 19660, 58982 }, { -32768, -32768 } }, // [chroma][INTER]
		{ { 24576, 81920 }, { -32768, -32768 } }, // [chroma][INTRA]
	}
};

static const int avc_sigfic_scale_bs_init_fix[2][2][2][2] = {
	// [luma/chma][inter/intra][4x4/8x8][0/1]
	{
		{ { 18350, 69468 }, { -32768, -32768 } }, // [luma][INTER]
		{ { 23592, 58982 }, { -32768, -32768 } }, // [luma][INTRA]
	},
	{
		{ { 28180, 65536 }, { -32768, -32768 } }, // [chroma][INTER]
		{ { 31129, 65536 }, { -32768, -32768 } }, // [chroma][INTRA]
	}
};

static int smart_enc_ai_table[AI_SI_TAB_COUNT][AI_SI_TAB_BIN] = {
	{  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,   0,   0,   0,   0 },
	{  0,  0,  1,  1,  1,  1,  1,  2,  2,  2,  2,  2,   2,   3,   3,   3 },
	{  0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,  1,   1,   1,   1,   1 },
	{  0,  0,  0,  0,  0,  0,  0, -1, -1, -1, -1, -1,  -1,  -1,  -1,  -1 },
	{  0,  0, -1, -1, -1, -1, -1, -2, -2, -2, -2, -2,  -2,  -3,  -3,  -3 },
	{  0, -1, -1, -1, -2, -2, -2, -3, -3, -3, -3, -4,  -4,  -4,  -5,  -5 },
	{  0, -1, -1, -2, -2, -3, -3, -4, -4, -4, -5, -5,  -6,  -6,  -7,  -7 },
	{ -1, -1, -2, -3, -3, -4, -4, -5, -6, -6, -7, -8,  -8,  -9,  -9, -10 }
};

static void setup_bit_est_env(enum VC_CODEC_TYPE codec_type, struct rdo_est_cfg_s *cfg)
{
	int s, idx = 0;
	int hw_entry_num = 64 >> SUB_SPL_SHT;
	int avg_num = 1 << SUB_SPL_SHT;
	int frac_shift = 0;

	cfg->est_bit_frac_bd = 11;
	frac_shift =  15 - cfg->est_bit_frac_bd;
	cfg->est_bit_prec = 1 << cfg->est_bit_frac_bd;
	cfg->sigfic_scale_lr[0] = FLOAT_VAL_p00005;
	cfg->sigfic_scale_lr[1] = FLOAT_VAL_p0001;
	cfg->last_pos_scale_init[0][0][0] = FLOAT_VAL_minus_1;
	cfg->last_pos_scale_init[0][0][1] = FLOAT_VAL_12p2256;
	cfg->last_pos_scale_init[0][0][2] = FLOAT_VAL_11p85;
	cfg->last_pos_scale_init[0][0][3] = FLOAT_VAL_minus_1;

	cfg->last_pos_scale_init[0][1][0] = FLOAT_VAL_13p7167;
	cfg->last_pos_scale_init[0][1][1] = FLOAT_VAL_12p1383;
	cfg->last_pos_scale_init[0][1][2] = FLOAT_VAL_9p502;
	cfg->last_pos_scale_init[0][1][3] = FLOAT_VAL_minus_1;

	cfg->last_pos_scale_init[1][0][0] = FLOAT_VAL_15p1;
	cfg->last_pos_scale_init[1][0][1] = FLOAT_VAL_16;
	cfg->last_pos_scale_init[1][0][2] = FLOAT_VAL_minus_1;
	cfg->last_pos_scale_init[1][0][3] = FLOAT_VAL_minus_1;

	cfg->last_pos_scale_init[1][1][0] = FLOAT_VAL_13p2;
	cfg->last_pos_scale_init[1][1][1] = FLOAT_VAL_15p6;
	cfg->last_pos_scale_init[1][1][2] = FLOAT_VAL_minus_1;
	cfg->last_pos_scale_init[1][1][3] = FLOAT_VAL_minus_1;

	cfg->sigfic_scale_min = FLOAT_VAL_p2731;
	if (codec_type == eHEVC)
		cfg->sigfic_scale_max = FLOAT_VAL_3p97;
	else
		cfg->sigfic_scale_max = FLOAT_VAL_7p97;
	cfg->sigfic_bias_clip = FLOAT_VAL_2;

	// setup bit entropy LUT

	osal_memset(cfg->hw_entropy_bits, 0, sizeof(cfg->hw_entropy_bits));
	for (s = 0; s  < hw_entry_num; s++) {
		for (idx = 0; idx < avg_num; idx++) {
			int state_idx = ((s << SUB_SPL_SHT) + idx) << 1;

			cfg->hw_entropy_bits[s][0] += g_state_entropy[state_idx];
			cfg->hw_entropy_bits[s][1] += g_state_entropy[state_idx + 1];
		}
		cfg->hw_entropy_bits[s][0] >>= (SUB_SPL_SHT + frac_shift);
		cfg->hw_entropy_bits[s][1] >>= (SUB_SPL_SHT + frac_shift);
	}
}

void setup_resi_model(enum VC_CODEC_TYPE codec_type,
	int symbol_mode, int poc, struct rdo_est_cfg_s *cfg)
{
	int ch, md, ti_i;

	if (poc)
		return;
	osal_memset(cfg->sigfic_bias, 0, sizeof(cfg->sigfic_bias));
	for (ch = 0; ch < 2; ch++) {
		for (md = 0; md < 2; md++) {
			for (ti_i = 0; ti_i < (codec_type == eHEVC ? 4 : 2); ti_i++) {
				if (codec_type == eHEVC) {
					cfg->sigfic_scale[ch][md][ti_i][0]  =
						hevc_sigfic_scale_init_fix[ch][md][ti_i][0];
					cfg->sigfic_scale[ch][md][ti_i][1]  =
						hevc_sigfic_scale_init_fix[ch][md][ti_i][1];
				} else {
					cfg->sigfic_scale[ch][md][ti_i][0] =
						symbol_mode == CAVLC ?
						avc_sigfic_scale_bs_init_fix[ch][md][ti_i][0] :
						avc_sigfic_scale_init_fix[ch][md][ti_i][0];

					cfg->sigfic_scale[ch][md][ti_i][1] =
						symbol_mode == CAVLC ?
						avc_sigfic_scale_bs_init_fix[ch][md][ti_i][1] :
						avc_sigfic_scale_init_fix[ch][md][ti_i][1];
				}
			}
		}
	}
}

int get_fix_point_mv_gain(struct motion_cfg_s *cfg)
{
	return VC_CLIP3(0, MV_SAD_GAIN_MAX, FLOAT_TO_INT(
					FLOAT_MUL(cfg->mv_gain,
					INT_TO_FLOAT(1 << MV_SAD_GAIN_FRAC_BIT))));
}

int get_fix_point_sad_gain(struct motion_cfg_s *cfg)
{
	return VC_CLIP3(0, MV_SAD_GAIN_MAX, FLOAT_TO_INT(
					FLOAT_MUL(cfg->sad_gain,
					INT_TO_FLOAT(1 << MV_SAD_GAIN_FRAC_BIT))));
}

int get_fix_point_fg_thr_gain(struct algo_cfg_s *cfg)
{
	return VC_CLIP3(0, MV_SAD_GAIN_MAX, FLOAT_TO_INT(
					FLOAT_MUL(cfg->cost_penalty_cfg.ForegroundThGain,
					INT_TO_FLOAT(1 << MADI_GAIN_FRAC_BIT))));
}

int get_fix_point_fg_thr_bias(struct algo_cfg_s *cfg)
{
	return cfg->cost_penalty_cfg.ForegroundThBias;
}

static void init_hw_mv(struct motion_cfg_s *cfg)
{
	cfg->mv_gain = FLOAT_VAL_2;
	cfg->sad_gain = FLOAT_VAL_1;
}

static void init_cfg(struct algo_cfg_s *cfg)
{
	cfg->DisablePfrmIntra = 0;
	cfg->DisablePfrmIntra4 = 0;
	cfg->cost_penalty_cfg.EnableForeground = 0;
	cfg->cost_penalty_cfg.ForegroundThGain = FLOAT_VAL_p5;
	// for avc
	cfg->set_mvdx_limit = 256;
	cfg->set_mvdy_limit = 256;
	cfg->ai_smooth_map = 1;
	cfg->enable_smart_enc_isp_skipmap = 0;
}
static void hw_stat_init(struct hw_statistic_s *hw_stat, struct cu_ctrl_cfg_s *p_cu_ctrl)
{
	hw_stat->frm_madi_hist_count = (1 << MADI_HIST_PREC);
	//hw_stat->frm_madi_hist = p_cu_ctrl->g_madi8_hist;
}

static void set_hw_cost_wt_default(struct cu_ctrl_cfg_s *cfg)
{
	int mode, cu, pred;

	for (mode = 0; mode < 3; mode++) {
		for (cu = 0; cu < 3; cu++) {
			for (pred = 0; pred < 3; pred++) {
				cfg->init_cost_wt[mode][cu][pred] = CVI_HW_COST_WT_DEFAULT;
				cfg->init_cost_bi[mode][cu][pred] = 0;
			}
		}
	}
}
// TODO: need to read from config file
void vepu_init_hw_cfg(struct vc_enc_hw_cfg_s *cfg, enum CODEC_TYPE type)
{
	if (type == CODEC_H264) {
		cfg->bit_err_smooth_factor = 12;
		cfg->row_qp_clip = 0;
		cfg->in_row_overflow_qp_delta = 0;

		osal_memcpy(cfg->tc_thrd_i, h264_tc_thrd, TC_LUT_SIZE * sizeof(int32_t));
		osal_memcpy(cfg->tc_thrd_p, h264_tc_thrd, TC_LUT_SIZE * sizeof(int32_t));
		osal_memcpy(cfg->tcqp_thrd, h264_tcqp_thrd,  (TC_LUT_SIZE + 1) * sizeof(int32_t));
		osal_memcpy(cfg->lum_thrd, h264_lum_thrd, LUM_LUT_SIZE * sizeof(int32_t));
		osal_memcpy(cfg->lumqp_delta, h264_lumqp_delta, LUM_LUT_SIZE * sizeof(int32_t));
	} else if (type == CODEC_H265) {
		cfg->bit_err_smooth_factor = 12;
		cfg->row_qp_clip = 0;
		cfg->in_row_overflow_qp_delta = 0;

		osal_memcpy(cfg->tc_thrd_i, h265_tc_thrd, TC_LUT_SIZE * sizeof(int32_t));
		osal_memcpy(cfg->tc_thrd_p, h265_tc_thrd, TC_LUT_SIZE * (sizeof(int32_t)));
		osal_memcpy(cfg->tcqp_thrd, h265_tcqp_thrd, (TC_LUT_SIZE + 1) * (sizeof(int32_t)));

		osal_memcpy(cfg->lum_thrd, h265_lum_thrd, LUM_LUT_SIZE * sizeof(int32_t));
		osal_memcpy(cfg->lumqp_delta, h265_lumqp_delta, LUM_LUT_SIZE * sizeof(int32_t));
	}
	cfg->motion_qp_offset = -4;
	osal_memcpy(cfg->ai_cfg.dqp_tab, smart_enc_ai_table, sizeof(smart_enc_ai_table));
	cfg->cmdq_en = 1;
}
void vepu_update_hw_cfg(struct vc_enc_hw_cfg_s *usr_cfg,
	struct hw_param_cfg_s *cfg, int sbm_en)
{
	struct algo_cfg_s *algo_cfg = &cfg->algo_cfg;

	algo_cfg->cost_penalty_cfg.EnableForeground = usr_cfg->enable_foreground;
	algo_cfg->cost_penalty_cfg.ForegroundThBias = usr_cfg->foreground_th_bias;
//	algo_cfg->cost_penalty_cfg.ForegroundThGain = INT_TO_FLOAT(usr_cfg->foreground_th_gain);
	algo_cfg->I4TermRatio = FLOAT_DIV(INT_TO_FLOAT(usr_cfg->i4_term_ratio), INT_TO_FLOAT(256));
	if (usr_cfg->cu_ctrl.cu_ctrl_vaild) {
		cfg->cu_ctrl_cfg.init_cost_wt[2][0][0] = usr_cfg->cu_ctrl.intra32_cost;
		cfg->cu_ctrl_cfg.init_cost_wt[2][1][0] = usr_cfg->cu_ctrl.intra16_cost;
		cfg->cu_ctrl_cfg.init_cost_wt[2][2][0] = usr_cfg->cu_ctrl.intra8_cost;

		cfg->cu_ctrl_cfg.init_cost_wt[2][0][1] = usr_cfg->cu_ctrl.inter32_cost;
		cfg->cu_ctrl_cfg.init_cost_wt[2][1][1] = usr_cfg->cu_ctrl.inter16_cost;
		cfg->cu_ctrl_cfg.init_cost_wt[2][2][1] = usr_cfg->cu_ctrl.inter8_cost;
	}
	if (!usr_cfg->tcqp_tune_en) {
		osal_memset(usr_cfg->tc_thrd_i, 0, TC_LUT_SIZE * sizeof(int32_t));
		osal_memset(usr_cfg->tc_thrd_p, 0, TC_LUT_SIZE * sizeof(int32_t));
		osal_memset(usr_cfg->tcqp_thrd, 0,  (TC_LUT_SIZE + 1) * sizeof(int32_t));
	}

	if (!usr_cfg->lum_qp_tune_en) {
		osal_memset(usr_cfg->lum_thrd, 0, LUM_LUT_SIZE * sizeof(int32_t));
		osal_memset(usr_cfg->lumqp_delta, 0, LUM_LUT_SIZE * sizeof(int32_t));
	}

	if (usr_cfg->qp_delta_row) {
		usr_cfg->row_qp_clip = usr_cfg->qp_delta_row;
		usr_cfg->in_row_overflow_qp_delta = 2;
	}
	if (sbm_en)
		algo_cfg->enable_smart_enc_isp_skipmap = 0;
}
void vepu_setup_hw_base_cfg(struct hw_param_cfg_s *hw_cfg, enum VC_CODEC_TYPE codec_type,
	int width, int height)
{
	setup_bit_est_env(codec_type, &hw_cfg->rdo_cfg);
	init_cfg(&hw_cfg->algo_cfg);
	hw_cfg->enc_setting_cfg.enable_constrained_mv = 1;
	hw_cfg->enc_setting_cfg.enable_constrained_mvd = 1;
	hw_cfg->enc_setting_cfg.mv_x_lbnd = -15;
	hw_cfg->enc_setting_cfg.mv_x_ubnd = width + 15;
	hw_cfg->enc_setting_cfg.mv_y_lbnd = -15;
	hw_cfg->enc_setting_cfg.mv_y_ubnd = height + 15;

	hw_cfg->enc_setting_cfg.enable_constrained_merge_cand = 0;
	hw_cfg->enc_setting_cfg.merge_mv_thr_x = 0;

	hw_cfg->enc_setting_cfg.mvd_thr_x = 0x13;
	hw_cfg->enc_setting_cfg.merge_mv_thr_y = 0;

	hw_cfg->enc_setting_cfg.mvd_thr_y = 0x13;

	hw_stat_init(&hw_cfg->hw_stat, &hw_cfg->cu_ctrl_cfg);
	set_hw_cost_wt_default(&hw_cfg->cu_ctrl_cfg);
	init_hw_mv(&hw_cfg->motion_cfg);
}

static void vepu_enc_prg_tab_write(struct tab_offset_s *ctx, int idx, int table_addr, uint32_t value)
{
	union VC_ENC_H80_C h80;
	union VC_ENC_H84_C h84;

	h80.val = 0;
	h84.val = 0;
	h80.reg_enc_prg_tab_go = 1;
	h80.reg_enc_prg_tab_rw = 1;
	h80.reg_enc_prg_tab_idx = idx;
	h80.reg_enc_prg_tab_addr = table_addr;
	h84.reg_enc_prg_tab_wd = value;

	if (ctx->size < ctx->offset + 2) {
		vc_err_f("tab reg size is no enough");
		return;
	}
	ctx->base[ctx->offset++] = h84.val;
	ctx->base[ctx->offset++] = h80.val;
}

static int prg_tab_write_pack(struct tab_offset_s *ctx, int table_idx,
					int entry_num, int entry_byte, int *p_lut, int start_addr)
{
	int pack_num = (4 / entry_byte);
	int addr = start_addr;
	int shift = (entry_byte << 3);
	int mask = (entry_byte == 1) ? 0xff : 0xffff;
	int i, j;

	if (entry_byte == 0)
		return 0;

	for (i = 0; i < entry_num; i += pack_num) {
		uint32_t reg_value = 0;

		for (j = 0; j < pack_num; j++) {
			if (i + j == entry_num)
				break;
			reg_value |= ((p_lut[i + j] & mask) << (j * shift));
		}
		vepu_enc_prg_tab_write(ctx, table_idx, addr, reg_value);
		addr++;
	}
	return addr;
}
static uint32_t vepu_enc_pack_ratio(uint32_t high, uint32_t low)
{
	return (((high & 0xfff) << 16) + (low & 0xfff));
}

static int rru_get_last_pos_scale(unsigned int input, int g_estBitPrec)
{
	return FLOAT_TO_INT_MODE(
						FLOAT_MUL(FLOAT_DIV(input, FLOAT_VAL_16),
						INT_TO_FLOAT(g_estBitPrec)), 2);
}

static void vepu_enc_prg_tab_write_ratio(struct tab_offset_s *tab_ofst,
	struct rdo_est_cfg_s *cfg)
{
	// a0: {inter_L_TU8, inter_L_TU4},
	// a1: {inter_L_TU32, inter_L_TU16}
	// a2: {inter_C_TU8, inter_C_TU4},
	// a3: {N/A, N/A}
	// a4: {intra_L_TU8, intra_L_TU4},
	// a5: {intra_L_TU32, intra_L_TU16}
	// a6: {intra_C_TU8, intra_C_TU4},
	// a7: {N/A, N/A}
	// {High WORD(12bits), Low WORD(12bits)}
	int addr = 0, is_intra;

	for (is_intra = 0; is_intra < 2; is_intra++) {
		uint32_t high =
			(uint32_t)(rru_get_last_pos_scale(cfg->last_pos_scale_init[0][is_intra][1],
			cfg->est_bit_prec));
		uint32_t low  =
			(uint32_t)(rru_get_last_pos_scale(cfg->last_pos_scale_init[0][is_intra][0],
			cfg->est_bit_prec));
		uint32_t reg_value = vepu_enc_pack_ratio(high, low);

		vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_RATIO, addr, reg_value);
		addr++;

		high = (uint32_t)(rru_get_last_pos_scale(cfg->last_pos_scale_init[0][is_intra][3],
			cfg->est_bit_prec));
		low  = (uint32_t)(rru_get_last_pos_scale(cfg->last_pos_scale_init[0][is_intra][2],
			cfg->est_bit_prec));
		reg_value = vepu_enc_pack_ratio(high, low);
		vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_RATIO, addr, reg_value);
		addr++;

		high = (uint32_t)(rru_get_last_pos_scale(cfg->last_pos_scale_init[1][is_intra][1],
			cfg->est_bit_prec));
		low  = (uint32_t)(rru_get_last_pos_scale(cfg->last_pos_scale_init[1][is_intra][0],
			cfg->est_bit_prec));
		reg_value = vepu_enc_pack_ratio(high, low);
		vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_RATIO, addr, reg_value);
		addr = 4;
	}
}

void vepu_enc_roi_write(struct tab_offset_s *tab_ofst,
	struct enc_roi_cfg_s *cvi_roi, struct VC_ENC_C *enc_reg, uint32_t qp_mode)
{
	unsigned int reg_value = 0;
	unsigned int qp_win_en = 0;
	int i = 0;

	if (!cvi_roi)
		return;

	for (i = 0; i < QP_ROI_LIST_SIZE; i++) {
		int x = cvi_roi[i].roi_rect_x;
		int y = cvi_roi[i].roi_rect_y;
		int w = cvi_roi[i].roi_rect_width;
		int h = cvi_roi[i].roi_rect_height;

		int start_x = (x >> 4) << 4;
		int start_y = (y >> 4) << 4;
		int end_x = ((x + w) >> 4) << 4;
		int end_y = ((y + h) >> 4) << 4;
		int addr = (i * 3);

		if (!cvi_roi[i].roi_enable)
			continue;

		reg_value = ((start_y & 0xffff) << 16) | (start_x & 0xffff);
		vepu_enc_prg_tab_write(tab_ofst,
			PRG_TAB_IDX_QP_MAP_ROI, addr, reg_value);

		reg_value = ((cvi_roi[i].roi_qp & 0xff) << 8) |
			((int)(cvi_roi[i].roi_qp_mode) & 0x1);
		vepu_enc_prg_tab_write(tab_ofst,
			PRG_TAB_IDX_QP_MAP_ROI, addr + 1, reg_value);

		reg_value = ((end_y & 0xffff) << 16) | (end_x & 0xffff);
		vepu_enc_prg_tab_write(tab_ofst,
			PRG_TAB_IDX_QP_MAP_ROI, addr + 2, reg_value);
		qp_win_en |= (1 << i);
	}
	if (qp_win_en) {
		enc_reg->h14.reg_enc_qpmap_mode    = qp_win_en ? 2 : 0;
		enc_reg->h14.reg_enc_qp_mode       = qp_mode;
		enc_reg->h14.reg_enc_qp_win_en     = qp_win_en;
		enc_reg->h18.reg_enc_cons_qp       = 1;
		enc_reg->h18.reg_enc_cons_delta_qp = 1;
	}
}

void vepu_enc_tab_write(struct tab_offset_s *tab_ofst,
		struct vc_enc_hw_cfg_s *enc_hw_cfg, struct hw_param_cfg_s *cfg,
		struct enc_rc_task_s *rc_task, uint32_t rc_en, uint32_t is_avc)
{
	uint32_t reg_value = 0;
	struct rdo_est_cfg_s *rdo_cfg = &cfg->rdo_cfg;
	struct cu_ctrl_cfg_s *cu_ctrl = &cfg->cu_ctrl_cfg;
	int addr = 0;
	int entry_number;
	int fg, mode;
	int ch, pred, size, bin;
	int qp;
	int i;

	if (rc_en) {
		// 4. TCL/LumaLUT
		entry_number = TC_LUT_SIZE;

		if (rc_task->status.is_intra) {
			if (rc_task->info.debreath_en)
				addr = prg_tab_write_pack(tab_ofst,
							PRG_TAB_IDX_TCL_LLUT, entry_number,
							1, debreath_tc_thrd, addr);
			else
				addr = prg_tab_write_pack(tab_ofst,
						PRG_TAB_IDX_TCL_LLUT, entry_number,
						1, enc_hw_cfg->tc_thrd_i, addr);
		} else {
			addr = prg_tab_write_pack(tab_ofst,
						PRG_TAB_IDX_TCL_LLUT, entry_number,
						1, enc_hw_cfg->tc_thrd_p, addr);
		}

		addr = prg_tab_write_pack(tab_ofst,
					PRG_TAB_IDX_TCL_LLUT, (entry_number + 1),
					1, enc_hw_cfg->tcqp_thrd, addr);

		entry_number = LUM_LUT_SIZE;
		addr = prg_tab_write_pack(tab_ofst,
					PRG_TAB_IDX_TCL_LLUT, entry_number,
					1, enc_hw_cfg->lum_thrd, addr);
		addr = prg_tab_write_pack(tab_ofst,
					PRG_TAB_IDX_TCL_LLUT, entry_number,
					1, enc_hw_cfg->lumqp_delta, addr);
	}
	// 5. QLLUT
	for (qp = 0; qp < 52; qp++) {
		uint32_t lambda, sqrt_lambda;

		reg_value = 0;
		lambda = rc_task->info.lambda_table[qp];
		sqrt_lambda = rc_task->info.sqrt_lambda_table[qp];
		reg_value = ((sqrt_lambda & 0x7fff) << 16) + (lambda & 0xffff);
		vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_QLLUT, qp, reg_value);
	}

	// 8. SI_TAB
	for (i = 0; i < 16; i++) {
		uint32_t mps = rdo_cfg->hw_entropy_bits[i][0];
		uint32_t lps = rdo_cfg->hw_entropy_bits[i][1];

		reg_value = ((mps & 0xfff) << 16) + (lps & 0x3fff);
		vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_SI_TAB, i, reg_value);
	}

	// 9. RATIO
	if (!is_avc)
		vepu_enc_prg_tab_write_ratio(tab_ofst, rdo_cfg);
	// 10. M/C
	addr = 0;

	for (ch = 0; ch < 2; ch++) {
		for (pred = 0; pred < 2; pred++) {
			for (size = 0; size < 4; size++) {
				reg_value = 0x38000;
				// M
				for (bin = 0; bin < 2; bin++) {
					if (size < 2 || !is_avc)
						reg_value =
							(rdo_cfg->sigfic_scale[ch][pred][size][bin]
								& 0x3ffff);
					vepu_enc_prg_tab_write(tab_ofst,
						PRG_TAB_IDX_MC_TAB, addr, reg_value);
					addr++;
				}
				// C
				for (bin = 0; bin < 2; bin++) {
					if (size < 2 || !is_avc)
						reg_value =
							(rdo_cfg->sigfic_bias[ch][pred][size][bin]
								& 0x3ffff);
					vepu_enc_prg_tab_write(tab_ofst,
						PRG_TAB_IDX_MC_TAB, addr, reg_value);
					addr++;
				}
			}
		}
	}

	// 12 ROW QP
	if (rc_en) {
		// ROWQ_IN table
		entry_number = ROW_Q_LUT_SIZE;
		for (i = 0; i < entry_number; i++) {
			reg_value =  rc_task->info.bit_per_ctu[i];
			vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_ROW_QP, i, reg_value);
		}
		// ROWQ_OUT table
		addr = entry_number;
		prg_tab_write_pack(tab_ofst, PRG_TAB_IDX_ROW_QP, entry_number,
				1, rc_task->info.row_base_qp, addr);
	}

	// 13 BG/FG
	addr = 0;
	for (fg = 0; fg < 2; fg++) {
		// Weight
		for (mode = 0; mode < 3; mode++) {
			if (rc_task->status.force_pskip && mode == 2)
				reg_value = ((cu_ctrl->hw_cost[fg][2][mode] & 0x3f) << 8) +
							(0 << 16) +  //set weight 0 for force cu16 skip
							((cu_ctrl->hw_cost[fg][0][mode] & 0x3f) << 24);
			else
				reg_value = ((cu_ctrl->hw_cost[fg][2][mode] & 0x3f) << 8) +
							((cu_ctrl->hw_cost[fg][1][mode] & 0x3f) << 16) +
							((cu_ctrl->hw_cost[fg][0][mode] & 0x3f) << 24);
			vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_BG_FG, addr, reg_value);
			addr++;
		}

		// Bias
		for (mode = 0; mode < 3; mode++) {
			// CU8
			reg_value = ((cu_ctrl->hw_bias[fg][2][mode] & 0xffff) << 16);
			vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_BG_FG, addr, reg_value);
			addr++;

			// CU16, CU32
			if (rc_task->status.force_pskip && mode == 2)
				reg_value = 0 +                      //set bias 0 for cu16skip
							((cu_ctrl->hw_bias[fg][0][mode] & 0xffff) << 16);
			else
				reg_value = (cu_ctrl->hw_bias[fg][1][mode] & 0xffff) +
							((cu_ctrl->hw_bias[fg][0][mode] & 0xffff) << 16);
			vepu_enc_prg_tab_write(tab_ofst, PRG_TAB_IDX_BG_FG, addr, reg_value);
			addr++;
		}
	}

	if (enc_hw_cfg->ai_cfg.smart_ai_en) {
		int entry_number = AI_SI_TAB_COUNT * AI_SI_TAB_BIN;
		int size = enc_hw_cfg->ai_cfg.obj_size;
		int enable = 0;
		char obj_idx = 0;
		int obj_pack[4];
		int j = 0;

		addr = 0;
		prg_tab_write_pack(tab_ofst, PRG_TAB_IDX_DQP_TAB, entry_number,
			1, enc_hw_cfg->ai_cfg.dqp_tab, addr);

			addr = 0;
		for (i = 0; i < 64; i += 4) {
			osal_memset(obj_pack, 0, sizeof(obj_pack));
			for (j = i; j < i + 4; j++) {
				if (j < size) {
					obj_idx = enc_hw_cfg->ai_cfg.obj_idx[j];
				} else {
					obj_idx = (char)AI_INVALID_IDX;
				}
				enable = (obj_idx != (char)AI_INVALID_IDX) ? 1 : 0;
				obj_pack[(j % 4)] = enable ? (((obj_idx & 0x7) << 1) | enable) : 0;
			}
			addr = prg_tab_write_pack(tab_ofst, PRG_TAB_IDX_OBJ_TAB,
				4, 1, obj_pack, addr);
		}
	}
}

void update_resi_model(struct rdo_est_cfg_s *rdo_cfg, struct VC_STAT_C *stat_reg, int is_avc)
{
	int addr = 0, ch, pred, size, bin;

	for (ch = 0; ch < 2; ch++) {
		for (pred = 0; pred < 2; pred++) {
			for (size = 0; size < 4; size++) {
				if ((addr == 12 || addr == 28 || addr == 44 || addr == 60) ||
					(addr == 0 && !is_avc) ||
					(addr == 40 || addr == 56)) {
					addr += 4;
					continue;
				}
				// M
				for (bin = 0; bin < 2; bin++) {
					rdo_cfg->sigfic_scale[ch][pred][size][bin] =
						stat_reg->rdo_param[addr];
					addr++;
				}
				// C
				for (bin = 0; bin < 2; bin++) {
					rdo_cfg->sigfic_bias[ch][pred][size][bin] =
						stat_reg->rdo_param[addr];
					addr++;
				}
			}
		}
	}
}

void update_madi(struct cu_ctrl_cfg_s *cu_ctrl, struct hw_statistic_s *hw_stat, struct VC_STAT_C *stat_reg)
{
	int i;

	for (i = 0; i < hw_stat->frm_madi_hist_count; i++)
		cu_ctrl->madi8_hist[i] = stat_reg->frm_madi_hist[i];
}

static int calc_thr_by_hist(int targetCnt, int *hist, int bin_num, int bin_shift)
{
	int bin_i = 0;
	int accumCnt = 0, last_accumCnt = 0;

	for (bin_i = 0; bin_i < bin_num; bin_i++) {
		accumCnt += hist[bin_i];
		if (accumCnt >= targetCnt) {
			int bin_incr = accumCnt - last_accumCnt;
			int thr_offset = (((targetCnt-last_accumCnt) << bin_shift) +
				(bin_incr >> 1)) / bin_incr;

			return (bin_i << bin_shift) + thr_offset;
		}
		last_accumCnt = accumCnt;
	}
	return 255;
}

void calc_i4_term_madi_thr(struct cu_ctrl_cfg_s *cu_ctrl,
	unsigned int termRatio, int total_cnt, int is_first_frame)
{
	cu_ctrl->i4_madi_thr = 8;
	cu_ctrl->pic_target_i4_term = FLOAT_TO_INT(FLOAT_MUL(termRatio, INT_TO_FLOAT(total_cnt)));

	if (is_first_frame || cu_ctrl->pic_target_i4_term == 0)
		return;

	cu_ctrl->i4_madi_thr = calc_thr_by_hist(cu_ctrl->pic_target_i4_term,
					cu_ctrl->madi8_hist, 1 << MADI_BIN_PREC, 8 - MADI_BIN_PREC);
}

void vepu_set_pic_cost_weight(struct cu_ctrl_cfg_s *cu_ctrl, uint32_t is_i_slice, uint32_t is_fg_en)
{
	int i, bg_idx = 0;

	if (is_i_slice || (!is_i_slice && !is_fg_en))
		bg_idx = 2;

	for (i = 0; i < 3; i++) {
		cu_ctrl->hw_cost[0][i] = &cu_ctrl->init_cost_wt[bg_idx][i][0];
		cu_ctrl->hw_bias[0][i] = &cu_ctrl->init_cost_bi[bg_idx][i][0];

		cu_ctrl->hw_cost[1][i] = &cu_ctrl->init_cost_wt[1][i][0];
		cu_ctrl->hw_bias[1][i] = &cu_ctrl->init_cost_bi[1][i][0];
	}


}

void update_stat(struct VC_STAT_C *stat_reg, struct hw_statistic_s *hw_stat)
{
	hw_stat->frm_mse_sum = stat_reg->h00.reg_stat_frm_mse_sum;
	hw_stat->frm_max_qp =  stat_reg->h10.reg_stat_frm_max_qp;
	hw_stat->frm_min_qp =  stat_reg->h10.reg_stat_frm_min_qp;
	hw_stat->frm_qp_sum =  stat_reg->h14.reg_stat_frm_qp_sum;
	stat_reg->enc_cycle =  stat_reg->h08_h0c[0];
	stat_reg->enc_bw = stat_reg->h08_h0c[1];
	hw_stat->frm_madi_sum = stat_reg->h30.reg_stat_frm_madi_sum;
	hw_stat->frm_madp_sum = stat_reg->h34.reg_stat_frm_madp_sum;

	hw_stat->frm_early_term  = stat_reg->h3C.reg_stat_frm_early_term;
	hw_stat->frm_fg_cu16_cnt = stat_reg->h40.reg_stat_frm_fg_cu16_cnt;
	hw_stat->frm_bso_blen    = stat_reg->h4C.reg_stat_frm_bso_blen;
	hw_stat->frm_hdr_sum     = stat_reg->h50.reg_stat_frm_hdr_sum;
	hw_stat->frm_res_sum	 = stat_reg->h54.reg_stat_frm_res_sum;
	hw_stat->bit_err_accum   = stat_reg->h58.reg_bit_err_accum;
	hw_stat->blk_qp_accum    = stat_reg->h5C.reg_blk_qp_accum;

	hw_stat->cu_16x16_2_cand_count = stat_reg->h70.reg_ime_2cand_org_cnt;
	hw_stat->cu_16x16_2_cand_count_mod = stat_reg->h74.reg_ime_2cand_cnt;
	hw_stat->abs_hor = stat_reg->h78.reg_ime_2cand_abs_mvdx << 2;
	hw_stat->abs_ver = stat_reg->h7C.reg_ime_2cand_abs_mvdy << 2;
}

static void init_vc_stat_reg(struct VC_STAT_C *stat)
{
	stat->h00.reg_stat_frm_mse_sum = 0x0;
	stat->h10.reg_stat_frm_max_qp = 0x0;
	stat->h10.reg_stat_frm_min_qp = 0x0;
	stat->h14.reg_stat_frm_qp_sum = 0x0;
	stat->h18.reg_stat_frm_qp_hist_go = 0x0;
	stat->h18.reg_stat_frm_qp_hist_idx = 0x0;
	stat->h1C.reg_stat_frm_qp_hist_rd = 0x0;
	stat->h30.reg_stat_frm_madi_sum = 0x0;
	stat->h34.reg_stat_frm_madp_sum = 0x0;
	stat->h38.reg_stat_frm_madi_hist_go = 0x0;
	stat->h38.reg_stat_frm_madi_hist_idx = 0x0;
	stat->h38.reg_stat_frm_madi_hist_rd = 0x0;
	stat->h3C.reg_stat_frm_early_term = 0x0;
	stat->h40.reg_stat_frm_fg_cu16_cnt = 0x0;
	stat->h4C.reg_stat_frm_bso_blen = 0x0;
	stat->h50.reg_stat_frm_hdr_sum = 0x0;
	stat->h54.reg_stat_frm_res_sum = 0x0;
	stat->h58.reg_bit_err_accum = 0x0;
	stat->h5C.reg_blk_qp_accum = 0x0;
	stat->h80.reg_stat_frm_sse_go = 0x0;
	stat->h80.reg_stat_frm_sse_rw = 0x0;
	stat->h80.reg_stat_frm_sse_idx = 0x0;
	stat->h80.reg_stat_frm_sse_rtype = 0x0;
	stat->h80.reg_stat_frm_sse_ena = 0x0;
	stat->h84.reg_stat_frm_sse_xst = 0x0;
	stat->h84.reg_stat_frm_sse_xend = 0x0;
	stat->h88.reg_stat_frm_sse_yst = 0x0;
	stat->h88.reg_stat_frm_sse_yend = 0x0;
	stat->h8C.reg_stat_frm_sse_info = 0x0;
	stat->hA0.reg_stat_frm_mc_go = 0x0;
	stat->hA0.reg_stat_frm_mc_idx = 0x0;
	stat->hA4.reg_stat_frm_mc_info = 0x0;
	stat->h100.reg_stat_frm_cu_go = 0x0;
	stat->h100.reg_stat_frm_cu_idx = 0x0;
	stat->h104.reg_stat_frm_cu_info = 0x0;
	stat->h110.reg_stat_frm_perf_go = 0x0;
	stat->h110.reg_stat_frm_perf_idx = 0x0;
	stat->h114.reg_stat_frm_perf_info = 0x0;
	stat->h120.reg_stat_ctu_x = 0x0;
	stat->h120.reg_stat_ctu_y = 0x0;
	stat->h124.reg_stat_cu_x = 0x0;
	stat->h124.reg_stat_cu_y = 0x0;
}

static void init_vc_enc_reg(struct VC_ENC_C *enc)
{
	enc->h00.reg_enc_force_all_intra = 0x0;
	enc->h00.reg_enc_force_all_inter = 0x0;
	enc->h00.reg_enc_force_zero_mv = 0x0;
	enc->h00.reg_enc_force_skip = 0x0;
	enc->h00.reg_enc_multi_ref_en = 0x0;
	enc->h00.reg_enc_cons_mv_en = 0x0;
	enc->h00.reg_enc_cons_mvd_en = 0x0;
	enc->h00.reg_enc_cons_fme = 0x0;
	enc->h00.reg_enc_cons_mrg = 0x0;
	enc->h00.reg_enc_fg_cost_en = 0x0;
	enc->h00.reg_enc_dis_inter_i4 = 0x0;
	enc->h04.reg_enc_cons_pux_lbnd = 0x0;
	enc->h04.reg_enc_cons_pux_ubnd = 0x3FFF;
	enc->h08.reg_enc_cons_puy_lbnd = 0x0;
	enc->h08.reg_enc_cons_puy_ubnd = 0x3FFF;
	enc->h0C.reg_enc_ime_xsr = 0x2;
	enc->h0C.reg_enc_ime_ysr = 0x2;
	enc->h0C.reg_enc_mrg_mvx_thr = 0x4;
	enc->h0C.reg_enc_mrg_mvy_thr = 0x4;
	enc->h0C.reg_enc_ime_mvdx_thr = 0x15;
	enc->h0C.reg_enc_ime_mvdy_thr = 0x15;
	enc->h14.reg_enc_fixed_qp = 0x0;
	enc->h14.reg_enc_qpmap_mode = 0x0;
	enc->h14.reg_enc_qp_mode = 0x0;
	enc->h14.reg_enc_qp_ofs_fuse = 0x0;
	enc->h14.reg_enc_qp_win_en = 0x0;
	enc->h18.reg_enc_qp_upd = 0x0;
	enc->h18.reg_enc_cons_qp = 0x1;
	enc->h18.reg_enc_cons_delta_qp = 0x1;
	enc->h18.reg_enc_mad_out_en = 0x0;
	enc->h18.reg_enc_cudep_en = 0x0;
	enc->h1C.reg_enc_max_qp = 0x3F;
	enc->h1C.reg_enc_min_qp = 0x0;
	enc->h1C.reg_enc_max_delta_qp = 0x1F;
	enc->h1C.reg_enc_min_delta_qp = 0x20;
	enc->h40.reg_row_avg_bit = 0x0;
	enc->h44.reg_err_comp_scl = 0x0;
	enc->h44.reg_ctu_num_norm_scl = 0x0;
	enc->h48.reg_row_qp_delta = 0x0;
	enc->h48.reg_row_ovf_qp_delta = 0x0;
	enc->h4C.reg_i4_madi_thr = 0x0;
	enc->h4C.reg_i4_early_term_en = 0x0;
	enc->h50.reg_pic_i4_term_target = 0x1;
	enc->h54.reg_lms_lrm = 0x0;
	enc->h54.reg_lms_lrc = 0x0;
	enc->h58.reg_lms_m_max = 0x0;
	enc->h5C.reg_lms_m_min = 0x0;
	enc->h60.reg_lms_c_max = 0x0;
	enc->h64.reg_lms_c_min = 0x0;
	enc->h70.reg_dist_chroma_weight = 0x20;
	enc->h70.reg_ml_mv_gain = 0x10;
	enc->h70.reg_ml_satd_gain = 0x10;
	enc->h74.reg_fg_th_gain = 0x10;
	enc->h74.reg_fg_th_ofs = 0x00;
	enc->h74.reg_fg_th_bias = 0x10;
	enc->h8C.reg_ai_map_en = 0x0;
	enc->h8C.reg_ai_smooth_qp_en = 0x1;
	enc->h8C.reg_conf_scale = 0x29;
	enc->h8C.reg_tclip_min = 0x0;
	enc->h8C.reg_tclip_max = 0xf;
	enc->h8C.reg_isp_map_en = 0x0;
	enc->h8C.reg_skip_map_en = 0x0;
	enc->h8C.reg_trans_qp = 0x19;
	enc->h8C.reg_motion_qp = 0x1d;
	enc->h90.reg_clip_delta_qp_min = 0x16;
	enc->h90.reg_clip_delta_qp_max = 0xa;
}

static void init_vc_hdr_reg(struct VC_HDR_C *hdr)
{
	hdr->sps_reg_h00.reg_min_cu_sz = 0x0;
	hdr->sps_reg_h00.reg_ctu_sz = 0x0;
	hdr->sps_reg_h00.reg_min_tu_sz = 0x0;
	hdr->sps_reg_h00.reg_max_tu_sz = 0x0;
	hdr->sps_reg_h00.reg_max_tu_dep_inter_m1 = 0x0;
	hdr->sps_reg_h00.reg_max_tu_dep_intra_m1 = 0x0;
	hdr->sps_reg_h04.reg_luma_bitdepth = 0x1;
	hdr->sps_reg_h04.reg_chroma_bitdepth = 0x1;
	hdr->sps_reg_h08.reg_pcm_luma_bitdepth = 0x1;
	hdr->sps_reg_h08.reg_pcm_chroma_bitdepth = 0x1;
	hdr->sps_reg_h08.reg_pcm_min_cu_sz = 0x0;
	hdr->sps_reg_h08.reg_pcm_ctu_sz = 0x0;
	hdr->sps_reg_h10.reg_amp_flag = 0x0;
	hdr->sps_reg_h10.reg_sao_flag = 0x0;
	hdr->sps_reg_h10.reg_pcm_flag = 0x0;
	hdr->sps_reg_h10.reg_sis_flag = 0x0;
	hdr->sps_reg_h14.reg_pic_width_cu_m1 = 0x1;
	hdr->sps_reg_h14.reg_pic_height_cu_m1 = 0x1;
	hdr->sps_reg_h18.reg_pic_width_ctu_m1 = 0x1;
	hdr->sps_reg_h18.reg_pic_height_ctu_m1 = 0x1;
	hdr->pps_reg_h80.reg_dependent_slice_flag = 0x0;
	hdr->pps_reg_h80.reg_signed_hiding_flag = 0x0;
	hdr->pps_reg_h80.reg_tile_flag = 0x0;
	hdr->pps_reg_h80.reg_tmp_mvp_flag = 0x0;
	hdr->pps_reg_h80.reg_weight_pred_flag = 0x0;
	hdr->pps_reg_h80.reg_weight_bipred_flag = 0x0;
	hdr->pps_reg_h80.reg_use_integer_mv = 0x0;
	hdr->pps_reg_h80.reg_trans_bypass_flag = 0x0;
	hdr->pps_reg_h80.reg_entropy_sync_flag = 0x0;
	hdr->pps_reg_h80.reg_cons_intra_pred = 0x0;
	hdr->pps_reg_h80.reg_parallel_mgr_lvl_m2 = 0x0;
	hdr->pps_reg_h84.reg_cur_poc = 0x0;
	hdr->pps_reg_h88.reg_tile_col_m1 = 0x0;
	hdr->pps_reg_h88.reg_tile_row_m1 = 0x0;
	hdr->pps_reg_h8c.reg_prg_tileid_x = 0x0;
	hdr->pps_reg_h8c.reg_prg_tileid_y = 0x0;
	hdr->pps_reg_h8c.reg_prg_tileid_rd_sel = 0x0;
	hdr->pps_reg_h8c.reg_prg_tileid_rw = 0x0;
	hdr->pps_reg_h8c.reg_prg_tileid_go = 0x0;
	hdr->pps_reg_h90.reg_prg_tileid_xst = 0x0;
	hdr->pps_reg_h90.reg_prg_tileid_xend = 0x0;
	hdr->pps_reg_h94.reg_prg_tileid_yst = 0x0;
	hdr->pps_reg_h94.reg_prg_tileid_yend = 0x0;
	hdr->slice_reg_h100.reg_slice_go = 0x0;
	hdr->slice_reg_h100.reg_cabac_init_go = 0x0;
	hdr->slice_reg_h100.reg_slice_done = 0x0;
	hdr->slice_reg_h104.reg_i_slice = 0x0;
	hdr->slice_reg_h104.reg_p_slice = 0x0;
	hdr->slice_reg_h104.reg_b_slice = 0x0;
	hdr->slice_reg_h104.reg_cabac_init_type = 0x0;
	hdr->slice_reg_h104.reg_col_l0_flag = 0x0;
	hdr->slice_reg_h104.reg_wb_mv_flag = 0x1;
	hdr->slice_reg_h104.reg_mvd_l1_zero_flag = 0x0;
	hdr->slice_reg_h104.reg_col_buf_ridx = 0x0;
	hdr->slice_reg_h104.reg_col_buf_widx = 0x0;
	hdr->slice_reg_h108.reg_num_ref_l0_act_m1 = 0x0;
	hdr->slice_reg_h108.reg_num_ref_l1_act_m1 = 0x0;
	hdr->slice_reg_h108.reg_col_ref_idx = 0x0;
	hdr->slice_reg_h108.reg_max_merge_cand_m1 = 0x0;
	hdr->slice_reg_h10c.reg_prg_ref_list_go = 0x0;
	hdr->slice_reg_h10c.reg_prg_ref_list_idx = 0x0;
	hdr->slice_reg_h10c.reg_prg_ref_list_rw = 0x0;
	hdr->slice_reg_h10c.reg_prg_ref_list_addr = 0x0;
	hdr->slice_reg_h110.reg_prg_ref_list_wd = 0x0;
	hdr->slice_reg_h114.reg_prg_ref_list_rd = 0x0;
	hdr->slice_reg_h140.reg_slice_qp = 0x0;
	hdr->slice_reg_h140.reg_slice_cb_qp_ofs = 0x0;
	hdr->slice_reg_h140.reg_slice_cr_qp_ofs = 0x0;
	hdr->slice_reg_h144.reg_prg_scl_list_go = 0x0;
	hdr->slice_reg_h144.reg_prg_scl_list_rw = 0x0;
	hdr->slice_reg_h144.reg_prg_scl_list_addr = 0x0;
	hdr->slice_reg_h148.reg_prg_scl_list_wd = 0x0;
	hdr->slice_reg_h14c.reg_prg_scl_list_rd = 0x0;
	hdr->slice_reg_h150.reg_slice_ilf_dis = 0x0;
	hdr->slice_reg_h150.reg_slice_ilf_cross_dis = 0x0;
	hdr->slice_reg_h150.reg_slice_beta_ofs_div2 = 0x0;
	hdr->slice_reg_h150.reg_slice_tc_ofs_div2 = 0x0;
	hdr->slice_reg_h150.reg_sao_luma_flag = 0x0;
	hdr->slice_reg_h150.reg_sao_chroma_flag = 0x0;
	hdr->slice_reg_h160.reg_ctu_st_x = 0x0;
	hdr->slice_reg_h160.reg_ctu_st_y = 0x0;
	hdr->slice_reg_h164.reg_ctu_end_x = 0x0;
	hdr->slice_reg_h164.reg_ctu_end_y = 0x0;
}

static void init_vc_mm_reg(struct VC_MM_C *mm)
{
	mm->h0.reg_hw_enc_info = 0x0;
	mm->h4.reg_hw_dec_info = 0x0;
	mm->h8.reg_hw_peri_info = 0x0;
	mm->h10.reg_avc_mode = 0x0;
	mm->h40.reg_bonding_info = 0x0;
	mm->h44.reg_timestamp_lsb = 0x0;
	mm->h48.reg_timestamp_msb = 0x0;
	mm->h80.reg_src_fmt = 0x0;
	mm->h80.reg_src_padding_en = 0x1;
	mm->h80.reg_bs_slice_hdr_en = 0x1;
	mm->h84.reg_src_luma_pad_val = 0x0;
	mm->h84.reg_src_chroma_pad_val = 0x0;
	mm->h88.reg_src_luma_base_lsb = 0x0;
	mm->h88.reg_src_luma_base_msb = 0x0;
	mm->h90.reg_src_cb_base_lsb = 0x0;
	mm->h90.reg_src_cb_base_msb  = 0x0;
	mm->h98.reg_src_cr_base_lsb = 0x0;
	mm->h98.reg_src_cr_base_msb = 0x0;
	mm->hA0.reg_src_width_m1 = 0x0;
	mm->hA0.reg_src_height_m1 = 0x0;
	mm->hA4.reg_src_luma_pit = 0x0;
	mm->hA4.reg_src_chroma_pit = 0x0;
	mm->hA8.reg_src_st_x8 = 0x0;
	mm->hA8.reg_src_st_y8 = 0x0;
	mm->hAC.reg_src_end_x8 = 0x0;
	mm->hAC.reg_src_end_y8 = 0x0;
	mm->hB0.reg_read_src_go = 0x0;
	mm->hB0.reg_read_src_done = 0x0;
	mm->hB0.reg_read_src_idle = 0x0;
	mm->hC0.reg_bs_in_base = 0x0;
	mm->hC8.reg_bs_in_sz = 0x0;
	mm->hC8.reg_bs_in_go = 0x0;
	mm->hD0.val = 0x0;
	mm->hD8.val = 0x0;
	//mm->hDC.reg_bs_cavlc_1st_byte = 0x0;
	//mm->hDC.reg_bs_cavlc_valid_bit_nb = 0x0;
	mm->hE0_hEC[0] = 0x0;
	mm->hE0_hEC[1] = 0x0;
	mm->hE0_hEC[2] = 0x0;
	mm->hE0_hEC[3] = 0x0;
	mm->hF0.reg_bs_out_ovf_mode = 0x0;
	mm->hF0.reg_bs_ovf_sw_trig = 0x0;
}

static void init_vc_mem_reg(struct VC_MEM_C *mem)
{
	mem->h00.reg_nm_b_base = 0x0;
	mem->h08.reg_nm_a_base = 0x0;
	mem->h10.reg_nm_col_base = 0x0;
	mem->h18.reg_nm_mv_base = 0x0;
	mem->h20.reg_nm_col_pit = 0x0;
	mem->h30.reg_iapu_base = 0x0;
	mem->h40.reg_ilf_b_base = 0x0;
	mem->h48.reg_ilf_a_base = 0x0;
	mem->h60.val = 0x0;
	mem->h68.val = 0x0;
	mem->h70.reg_cur_fb_pit = 0x0;
	mem->h80.reg_prg_dpb_base_go = 0x0;
	mem->h80.reg_prg_dpb_base_idx = 0x0;
	mem->h80.reg_prg_dpb_base_rw = 0x0;
	mem->h80.reg_prg_dpb_base_type = 0x0;
	mem->h80.reg_prg_dpb_base_addr = 0x0;
	mem->h88.val = 0x0;
	mem->h90.val = 0x0;
	mem->hA0.reg_qpmap_base = 0x0;
	mem->hA8.reg_qpmap_pit = 0x0;
	mem->hB0.reg_cudep_base = 0x0;
	mem->hB8.reg_cudep_pit = 0x0;
}

static void init_vbc_sys_reg(struct VBC_SYS_C *vbc)
{
	osal_memset(vbc, 0, sizeof(struct VBC_SYS_C));

	vbc->h0C.reg_vbc_cg_en = 0x1;
	vbc->h0C.reg_vbc_cg_larb_en = 0x1;

	vbc->h20.reg_vbc_spare = 0xFFFF0000;
	vbc->h2C.reg_vbc_axi_rc0_map = 1;
	vbc->h2C.reg_vbc_axi_rc1_map = 1;
	vbc->h2C.reg_vbc_axi_rc2_map = 1;
	vbc->h2C.reg_vbc_axi_wc0_map = 1;
	vbc->h2C.reg_vbc_axi_wc1_map = 1;
	vbc->h2C.reg_vbc_axi_wc2_map = 1;
};


void vepu_top_reg_init(struct vc_vepu_reg_s *reg)
{
	if (!reg) {
		vc_err_f("reg mem no alloc\n");
		return;
	}
	init_vc_hdr_reg(&reg->vc_hdr_reg);
	init_vc_mm_reg(&reg->vc_mm_reg);
	init_vc_enc_reg(&reg->vc_enc_reg);
	init_vc_stat_reg(&reg->vc_stat_reg);
	init_vc_mem_reg(&reg->vc_mem_reg);
	init_vbc_sys_reg(&reg->vbc_sys_reg);
}

void vepu_dump_reg(struct vc_vepu_reg_s *reg)
{
	uint32_t *hdr_reg = (uint32_t *)&reg->vc_hdr_reg;
	uint32_t *mem_reg = (uint32_t *)&reg->vc_mem_reg;
	uint32_t *enc_reg = (uint32_t *)&reg->vc_enc_reg;
	uint32_t *mm_reg = (uint32_t *)&reg->vc_mm_reg;
	int i = 0;

	for (i = 0; i < sizeof(struct VC_MM_C) / 4; i++)
		vc_log("0x%x 0x%08x\n", i * 4 + CALFDOZER_REG_BASE_MM, mm_reg[i]);

	for (i = 0; i < sizeof(struct VC_MEM_C) / 4; i++)
		vc_log("0x%x 0x%08x\n", i * 4 + CALFDOZER_REG_BASE_MEM, mem_reg[i]);

	for (i = 0; i < sizeof(struct VC_HDR_C) / 4; i++)
		vc_log("0x%x 0x%08x\n", i * 4 + CALFDOZER_REG_BASE_HDR, hdr_reg[i]);

	for (i = 0; i < sizeof(struct VC_ENC_C) / 4; i++)
		vc_log("0x%x 0x%08x\n", i * 4 + CALFDOZER_REG_BASE_ENC, enc_reg[i]);
}

void vepu_dump_tab_data(struct vc_table_reg_s *reg, int enc_cnt, int dpb_cnt, int ref_cnt)
{
	int i = 0;

	for (i = 0; i < enc_cnt; i++)
		vc_log("enc_prg_tab[0x%04x] = 0x%08x\n", i, reg->enc_prg_tab[i]);


	for (i = 0; i < ref_cnt; i++)
		vc_log("list_info[0x%04x] = 0x%08x\n", i, reg->ref_list_info[i]);


	for (i = 0; i < dpb_cnt ; i++)
		vc_log("dpb_addr[0x%04x] = 0x%08x\n", i, reg->dpb_addr[i]);
}

void hal_set_stream_bs_reg(struct VC_MM_C *mm_reg, struct vc_packet_s *output)
{
	uint32_t *ptr = NULL;
	int i = 0;

	if (!output->is_ring) {
		uint64_t lbase = output->buffer.phy_addr + output->length;
		uint64_t ubase = output->buffer.phy_addr + output->size;

		mm_reg->hD0.val = lbase; //wd
		mm_reg->hD8.val = ubase; //rd
		mm_reg->hF4.reg_bs_space_lbase_lsb = (lbase & 0xfffffff0); //low
		mm_reg->hF4.reg_bs_space_lbase_msb = ((lbase >> 32) & 0xffffffff); //low
		mm_reg->hFC.reg_bs_space_ubase_lsb = (ubase & 0xffffffff); //uper
		mm_reg->hFC.reg_bs_space_ubase_msb = ((ubase >> 32) & 0xffffffff); //uper
		ptr = (uint32_t *)(output->buffer.ptr + (output->length & 0xfffffff0));
	} else {
		struct ring_buf_s *r_buf =  &output->rbuffer;
		uint64_t lbase = r_buf->buf->phy_addr;
		uint64_t ubase = r_buf->buf->phy_addr + r_buf->buf->size;

		ptr = (uint32_t *)(r_buf->buf_start + (output->length & 0xfffffff0));
		mm_reg->hD0.val =  r_buf->buf->phy_addr + r_buf->start_offset + output->length; //
		mm_reg->hD8.val = r_buf->buf->phy_addr + r_buf->r_pos;
		mm_reg->hF4.reg_bs_space_lbase_lsb = (lbase & 0xffffffff); //low
		mm_reg->hF4.reg_bs_space_lbase_msb = ((lbase >> 32) & 0xffffffff); //low
		mm_reg->hFC.reg_bs_space_ubase_lsb = (ubase & 0xffffffff); //uper
		mm_reg->hFC.reg_bs_space_ubase_msb = ((ubase >> 32) & 0xffffffff); //uper
	}
	for (i = 0; i < 4; i++) {
		mm_reg->hE0_hEC[i] = ptr[i];
	};
	/*bit stream start must 16Byte align if
	 *bit stream start no 16Byte aglin, and reg_bs_slice_hdr_en is 1
	 *before the start will fill hE0_hEC value
	 */
	mm_reg->h80.reg_bs_slice_hdr_en = 1;
}

void cmdq_write_cfg(struct cmdq_s *cmdq, uint32_t value, uint32_t reg_addr, uint8_t end)
{
	uint32_t addr_val = 0;

	if ((cmdq->pos + 2) * 4 < cmdq->cmdq_buf_size) {
		cmdq->buf_ptr[cmdq->pos++] = value;

		addr_val = ((reg_addr >> 2) & 0xffffff) | 0xf00000;
		if (end)
			addr_val = (addr_val) | (end << 24);

		cmdq->buf_ptr[cmdq->pos++] = addr_val;
	} else {
		vc_err("cmdq size no enough\n");
	}
}

void trans_reg_to_cmdq_format(struct cmdq_s *cmdq_ctx, struct vc_vepu_reg_s *reg,
	struct vc_table_reg_s *tbl, int dpb_cnt, int ref_cnt)
{

	uint32_t *hdr_reg = (uint32_t *)&reg->vc_hdr_reg;
	uint32_t *mem_reg = (uint32_t *)&reg->vc_mem_reg;
	uint32_t *enc_reg = (uint32_t *)&reg->vc_enc_reg;
	uint32_t *mm_reg = (uint32_t *)&reg->vc_mm_reg;
	union VC_SYS_H40_C  sys_h40c;
	union VC_HDR_SLICE_REG_H100_C hdr_h100;
	union VC_MM_HB0_C mm_hB0;
	uint32_t reg_base = CALFDOZER_REG_BASE;
	union VC_SYS_H104_C sys_h104;
	union VC_SYS_H240_C sys_h240;
	int i = 0;

	cmdq_ctx->pos = 0;

	cmdq_write_cfg(cmdq_ctx, 0x2001, reg_base + CALFDOZER_REG_BASE_SYS + 0x10, 0);
	sys_h40c.val = 0;
	sys_h40c.reg_vc_ck_wakeup = 1;
	cmdq_write_cfg(cmdq_ctx, sys_h40c.val, reg_base + CALFDOZER_REG_BASE_SYS + 0x40, 0);

	sys_h104.val = 0x11111111;
	sys_h240.val = 0x11111111;

	cmdq_write_cfg(cmdq_ctx, sys_h104.val, reg_base + CALFDOZER_REG_BASE_SYS + 0x104, 0);
	cmdq_write_cfg(cmdq_ctx, sys_h240.val, reg_base + CALFDOZER_REG_BASE_SYS + 0x240, 0);
	cmdq_write_cfg(cmdq_ctx, 0x4ffff, reg_base + CALFDOZER_REG_BASE_SYS + 0x18, 0);

	for (i = 0; i < sizeof(struct VC_MM_C) / 4; i++) {
		if (i != 0xB0 / 4)
			cmdq_write_cfg(cmdq_ctx, mm_reg[i], reg_base + CALFDOZER_REG_BASE_MM + i * 4, 0);
	}

	for (i = 0; i < sizeof(struct VC_MEM_C) / 4; i++)
		cmdq_write_cfg(cmdq_ctx, mem_reg[i], reg_base + CALFDOZER_REG_BASE_MEM + i * 4, 0);

	for (i = 0; i < sizeof(struct  VC_HDR_C) / 4; i++) {
		if (i != 0x100 / 4)
			cmdq_write_cfg(cmdq_ctx, hdr_reg[i], reg_base + CALFDOZER_REG_BASE_HDR + i * 4, 0);
	}

	for (i = 0; i < dpb_cnt; i += 3) {
		cmdq_write_cfg(cmdq_ctx, tbl->dpb_addr[i], reg_base + CALFDOZER_REG_BASE_MEM + 0x88, 0);
		cmdq_write_cfg(cmdq_ctx, tbl->dpb_addr[i + 1], reg_base + CALFDOZER_REG_BASE_MEM + 0x8, 0);
		cmdq_write_cfg(cmdq_ctx, tbl->dpb_addr[i + 2], reg_base + CALFDOZER_REG_BASE_MEM + 0x80, 0);
	}

	for (i = 0; i < ref_cnt; i += 2) {
		cmdq_write_cfg(cmdq_ctx, tbl->ref_list_info[i], reg_base + CALFDOZER_REG_BASE_HDR + 0x110, 0);
		cmdq_write_cfg(cmdq_ctx, tbl->ref_list_info[i + 1], reg_base + CALFDOZER_REG_BASE_HDR + 0x10c, 0);
	}

	for (i = 0; i < sizeof(struct VC_ENC_C) / 4; i++) {
		cmdq_write_cfg(cmdq_ctx, enc_reg[i], reg_base + CALFDOZER_REG_BASE_ENC + i * 4, 0);
	}

	for (i = 0; i < ENC_PRG_TAB ; i += 2) {
		if (tbl->enc_prg_tab[i + 1]) {
			cmdq_write_cfg(cmdq_ctx, tbl->enc_prg_tab[i],
				reg_base + CALFDOZER_REG_BASE_ENC + 0x84, 0);
			cmdq_write_cfg(cmdq_ctx, tbl->enc_prg_tab[i + 1],
				reg_base + CALFDOZER_REG_BASE_ENC + 0x80, 0);
		}
	}

	{
		mm_hB0.val = 0;
		mm_hB0.reg_read_src_go = 1;
		cmdq_write_cfg(cmdq_ctx, mm_hB0.val,
			reg_base + CALFDOZER_REG_BASE_MM + 0xB0, 0);
	}

	{
		hdr_h100.val = 0;
		hdr_h100.reg_cabac_init_go = 1;
		cmdq_write_cfg(cmdq_ctx, hdr_h100.val,
			reg_base + CALFDOZER_REG_BASE_HDR + 0x100, 0);
	}

	hdr_h100.val = 0;
	hdr_h100.reg_slice_go = 1;
	cmdq_write_cfg(cmdq_ctx, hdr_h100.val, reg_base + CALFDOZER_REG_BASE_HDR + 0x100, 1);
	reg->vc_cmdq_reg.h80_ddr_tsk0 = cmdq_ctx->cmdq_buf.phy_addr;
	reg->vc_cmdq_reg.h88_tsk0_len = cmdq_ctx->pos * 4;
	vc_buffer_flush_cache(&cmdq_ctx->cmdq_buf);
	/*for(i = 0; i < cmdq_ctx->pos; i += 2) {
		vc_log("dump cmdq %08x, %08x", cmdq_ctx->buf_ptr[i], cmdq_ctx->buf_ptr[i + 1]);
	}*/
}

int hal_proc_overflow_bs(struct stream_overflow_s *bs_ovf_ctx, int bs_len,
	struct hal_enc_task_s *task, struct VC_MM_C *mm_reg)
{
	if (bs_ovf_ctx->size > 0) {
		struct vc_packet_s pkt;
		unsigned int realloc_buf_len;
		int len;
		int hdr_len_over_16byte = (task->output->length & 0xfffffff0);

		if (bs_len < bs_ovf_ctx->size) {
			/*last bit stream may small 128byte hw will send 128byte
			 *cause overflow, hw len will smaller then overfow size calc
			 */
			bs_ovf_ctx->size = bs_len;
		}

		len = bs_len - bs_ovf_ctx->size;
		osal_memset(&pkt, 0, sizeof(struct vc_packet_s));
		realloc_buf_len = VC_ALIGN(bs_len, 4096);
		if (bs_ovf_ctx->size > realloc_buf_len) {
			vc_log("overflow return val err\n");
			return VC_ERR_VALUE;
		}
		//vc_log("realloc_buf_len = %d bs_ovf_ctx->size %d\n", realloc_buf_len, bs_ovf_ctx->size);
		if (vc_buffer_alloc(NULL, &pkt.buffer, realloc_buf_len, "reserve buf")) {
			vc_err("alloc reserve buffer fail\n");
			return VC_ERR_PERM;
		}
		if (hdr_len_over_16byte) {
			vc_log("copy hdr len %d\n", hdr_len_over_16byte);
			osal_memcpy(pkt.buffer.ptr, task->output->buffer.ptr, (task->output->length & 0xfffffff0));
		}
		osal_memcpy(pkt.buffer.ptr + hdr_len_over_16byte, bs_ovf_ctx->stream, bs_ovf_ctx->size);
		pkt.length = task->output->length; //only set hdr part
		pkt.enc_hw_time = task->output->enc_hw_time;
		pkt.data = pkt.buffer.ptr;
		pkt.size = pkt.buffer.size;
		pkt.pts = task->output->pts;
		pkt.dts = task->output->dts;
		if (task->output->is_ring) {
			struct ring_buf_s *rbuffer = &task->output->rbuffer;

			if (len > 0) {
				vc_buffer_invalid_cache(task->output->rbuffer.buf);
				if (!rbuffer->impl->map_ring) {
					/*alios can't map ring for copy, should check tail*/
					if (rbuffer->start_offset + len > rbuffer->impl->len) {
						int tail_size = rbuffer->impl->len - rbuffer->start_offset;
						int top_size = len - tail_size;

						osal_memcpy(pkt.buffer.ptr + bs_ovf_ctx->size,
							rbuffer->buf_start, tail_size);
						osal_memcpy(pkt.buffer.ptr + bs_ovf_ctx->size + tail_size,
							rbuffer->impl->buf_base, top_size);
					} else
						osal_memcpy(pkt.buffer.ptr + bs_ovf_ctx->size, rbuffer->buf_start, len);
				} else
					osal_memcpy(pkt.buffer.ptr + bs_ovf_ctx->size, rbuffer->buf_start, len);
			}
			rbuffer->use_len = 0;
			ring_buf_put_use(task->output->rbuffer.impl, rbuffer);
		} else {
			if (len > 0) {
				vc_buffer_invalid_cache(&task->output->buffer);
				osal_memcpy(pkt.buffer.ptr + bs_ovf_ctx->size,
					task->output->buffer.ptr, bs_len - bs_ovf_ctx->size);
			}
			vc_buffer_free(&task->output->buffer);
		}
		vc_buffer_flush_cache(&pkt.buffer);
		osal_memcpy(task->output, &pkt, sizeof(struct vc_packet_s));
	} else {
		if (task->output->is_ring) {
			struct ring_buf_s *rbuffer = &task->output->rbuffer;
			if (bs_len > rbuffer->buf->size) {
				vc_log("bs_len is big then real buffer size %d hw lenght %d, befor hw len %ld\n",
					rbuffer->buf->size, task->hw_length, (unsigned long)task->output->length);
				if (mm_reg)
					vc_log("hD0.val %lx hD8.val %lx hF4 %x hFC %x\n", (unsigned long)mm_reg->hD0.val, (unsigned long)mm_reg->hD8.val,
						mm_reg->hF4.reg_bs_space_lbase_lsb, mm_reg->hFC.reg_bs_space_ubase_lsb);
			}
		}
	}
	return 0;
}

