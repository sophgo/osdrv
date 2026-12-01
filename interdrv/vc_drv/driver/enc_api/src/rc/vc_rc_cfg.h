/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VC_RC_CFG_H__
#define __VC_RC_CFG_H__
#include "vc_cfg.h"
#include "vc_enc_ref_preset.h"

#define MAX_DPB_REFS                    (8)
#define AVBR_MAX_BITRATE_WIN 			(20)
#define AVBR_MOT_LV_DEFAULT 			(32)
#define AVBR_MOT_LOWER_THR 				(64)

struct vc_rc_impl_s;
struct rc_cfg_s {
	/* encode image size */
	int      width;
	int      height;
	enum CODEC_TYPE   codec;

	int rc_mode;
	int ip_qp_delta;
	int bg_qp_delta;
	int vi_qp_delta;
	int i_qp;
	int p_qp;
	int gop;

	int bitrate;
	int change_pos;
	int first_frmstart_qp;

	unsigned int bg_enhance_en;
	int bg_delta_qp;
	int virtual_i_period;

	int frame_rate;
	unsigned int max_i_prop;
	unsigned int min_i_prop;
	unsigned int max_qp;
	unsigned int min_qp;
	unsigned int max_i_qp;
	unsigned int min_i_qp;
	unsigned int row_qp_delta;
	int min_qs;
	int max_qs;

	// AVBR
	int bitrate_chg_period;
	int pure_still_thr;
	int min_still_percent;
	int max_still_qp;
	int motion_sensitivity;
	int avbr_frm_lost_open;
	int avbr_frm_gap;
	int avbr_pure_still_thr;

	struct frame_lost_s frame_lost;
	struct super_frame_s supr_frm;
	struct hierarchical_qp_s hierarchical_qp;
	struct smart_rc_param_s smart_rc_cfg;
	struct debreatheffect_s debreath_effect;
	unsigned int svc_enable;

	int max_re_encode_times;
	int stat_time;
	struct jpeg_enc_info_s *enc_info;
	int last_min_percent;
};

union enc_frm_status_s {
	struct {
		/* status flag */
		unsigned int          valid           : 1;
		unsigned int          is_intra        : 1;

		/*
		 * Valid when is_intra is true
		 * 0 - normal intra frame
		 * 1 - IDR frame
		 */
		unsigned int          is_idr          : 1;

		/*
		 * Valid when is_non_ref is false
		 * 0 - mark as short-term reference frame
		 * 1 - mark as long-term refernce frame
		 */
		unsigned int          is_non_ref      : 1;
		unsigned int          is_lt_ref       : 1;
		unsigned int          lt_idx          : 4;

		unsigned int          temporal_id     : 4;
		enum enc_ref_mode_e      ref_mode        : 6;

		int           ref_arg        : 8; //bit 27

		/*
		 * 0 - normal frame encoding
		 * 1 - current frame will be dropped
		 */
		unsigned int          drop            : 1;

		/*
		 * 0 - current frame encoding is in normal flow
		 * 1 - current frame encoding is in reencode flow
		 */
		unsigned int          reencode        : 1;

		/*
		 * supper frame reenc as idr flag
		 */
		unsigned int          super_frame_reenc_idr     : 1;

		/*
		 * When true currnet frame is force to encoded as skip frame
		 */
		unsigned int          force_pskip     : 1;


		unsigned int          slice_type : 2;   //bit 31

		/* reencode times */
		unsigned int          reencode_times  : 8;


		/* sequential index for each frame */
		unsigned int          seq_idx         : 16;
		unsigned int          reserve         : 7;
	};
	uint64_t val;
};

struct enc_vdpb_stat_s {
	int             frm_idx;

	union enc_frm_status_s        curr;
	union enc_frm_status_s        refr;
	/* initial vdpb status for current frame encoding */
	union enc_frm_status_s        init[MAX_DPB_REFS];
	/* final vdpb status after current frame encoding */
	union enc_frm_status_s        final[MAX_DPB_REFS];

};

struct enc_rc_task_info_s {
	/* rc to hal */
	int          bit_target;
	int          bit_max;
	int          bit_min;

	int          qp_target;
	int          qp_max;
	int          qp_min;
	unsigned int          frm_idx;

	int bit_per_ctu[9]; // input: bit per ctu, output: row base qp
	int row_base_qp[9];

	int lambda_table[52];
	int sqrt_lambda_table[52];
	int pic_motion_level;
	int pic_dci_level;
	int debreath_en;

	/* rc from hardware */
	int          bit_real;
	int          qp_sum;
	int          qp_cnt;
	int          madi_sum;
	int          madp_sum;
	int          num_skip;
	int          num_pixel;
	int          number_pixel_align32;
	int          mse_sum;
	unsigned int          blk_delta_qp_accum;
	int          reserve[20];
};

struct enc_rc_task_s {
	union enc_frm_status_s status;
	struct enc_vdpb_stat_s vdpb;
	struct enc_rc_task_info_s info;
};

#endif

