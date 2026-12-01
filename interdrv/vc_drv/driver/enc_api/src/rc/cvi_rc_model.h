/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __CVI_RC_MODEL_H__
#define __CVI_RC_MODEL_H__

#include "osal_types.h"
#include "vc_rc_cfg.h"
#include "rc_kernel/rc_kernel.h"
#include "vc_err.h"

#define QP_NUM           52
#define ROW_Q_LUT_SIZE   9
#define MAX_QP           51
#define MIN_QP           0
#define ROW_Q_LUT_IN_BD  15
#define DBT_WIN_SIZE   5

enum lut_mode {
	NEAREST = 1,
	INTERVAL = 2,
	LUT_MODE_NUM = 3
};

struct hw_lut {
	int entry_num;
	enum lut_mode mode;
	int *input;
	int *output;
	int center_idx;
};

struct rc_model_ctx_s {
	struct rc_kernel_cfg_s rc_kernel_cfg;
	struct rc_kernel_info_s rc_kernel_info;
	struct rc_kernel_pic_in_s pic_in;
	struct rc_kernel_pic_out_s pic_out;
	struct rc_cfg_s cfg;
	struct hw_lut row_qp_lut;
	unsigned int qp_to_lambda_table[QP_NUM];
	unsigned int qp_to_sqrt_lambda_table[QP_NUM];
	unsigned int est_pic_lambda;
	int blk_delta_qp_accum;
	int hier_frm_cnt[4];
	int qp_temporal_id;
	int bps_buffer;
	int frame_skip_cnt;
	int min_qs;
	int max_qs;
	int frm_lv_max_qp;
	int frm_lv_min_qp;
	int recheck_qp;
	int last_encode_qp;
	int avbr_change_br_en;
	int avbr_chg_valid_cnt;
	int q_delta;
    // avbr motion level
	int period_motion_lv_raw;
	int period_motion_lv;
	int last_period_motion_lv;
	int pic_motion_lv_window[AVBR_MAX_BITRATE_WIN];
	int last_motion_levels[5];

	// avbr dciLv
	int period_dci_lv;
	int last_period_dci_lv;
	int pic_dci_lv_window[AVBR_MAX_BITRATE_WIN];

	int last_mse_window[DBT_WIN_SIZE];
	int last_mv_window[DBT_WIN_SIZE];
	int last_i_mse;
	int last_i_real_bits;
	int last_intra_qp;
	int mse_thrd;
	int frame_rate;
	int pbits_used;

	unsigned int rc_kernel_init;
};

#ifdef __cplusplus
extern "C" {
#endif

enum vc_ret_e rc_model_init(void *ctx, struct rc_cfg_s *cfg);
enum vc_ret_e rc_model_deinit(void *ctx);
enum vc_ret_e rc_model_check_reenc(void *ctx, struct enc_rc_task_s *task);

enum vc_ret_e rc_model_start(void *ctx, struct enc_rc_task_s *task);
enum vc_ret_e rc_model_end(void *ctx, struct enc_rc_task_s *task);

void rc_model_proc_show(void *seq_file, void *ctx, int chl_id);

#ifdef __cplusplus
}
#endif
#endif
