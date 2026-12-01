/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H265E_DPB__H__
#define __H265E_DPB__H__
#include "h2645_dpb.h"
#include "vc_enc_ref.h"
#include "vc_err.h"

/*
 * DPB macro definitions for H.265 encoding
 */
#define H265E_MAX_BUF_CNT   8                 /* Maximum buffer count in DPB */
#define H265_MAX_GOP        64                /* Maximum GOP (Group of Pictures) size */
#define H265_MAX_GOP_CNT    (H265_MAX_GOP + 1) /* Maximum GOP count (GOP + IDR) */

#define RPSLIST_MAX         (H265_MAX_GOP * 3) /* Maximum RPS list size (3x GOP size) */

/*
 * H.265 reference picture set list
 * Maintains POC, reference status, and reference list modification info
 */
struct H265eRpsList {
	/* Reference statistics */
	int lt_num;                                 /* Long-term reference picture count */
	int st_num;                                 /* Short-term reference picture count */
	int poc_cur_list;                           /* Current reference list POC */

	/* Picture order count array */
	int poc[RPSLIST_MAX];                       /* POC values for all reference pictures */

	/* Reference status and modification */
	unsigned int used_by_cur[ENC_MAX_REF_FRAMES]; /* Used by current picture flags */
	struct rpl_modification_s *rpl_modification;  /* Reference list modification operations */
};

/*
 * H.265 Decoded Picture Buffer (DPB) structure
 * Manages reference frames, temporal layer information, and frame buffers
 */
struct h265e_dpb_s {
	/* Sequence and GOP tracking */
	int seq_idx;                                /* Current sequence index */
	int gop_idx;                                /* Current GOP (Group of Pictures) index */

	/* Picture reference tracking */
	int last_idr_poc;                           /* POC of last IDR (Instantaneous Decoder Refresh) frame */
	int poc_cra;                                /* POC of CRA (Clean Random Access) frame */
	unsigned int refresh_pending;               /* Frame buffer refresh pending flag */

	/* Reference list sizes (for temporal layers) */
	int max_ref_l0;                             /* Maximum L0 (forward) reference count */
	int max_ref_l1;                             /* Maximum L1 (backward) reference count */

	/* Current frame and reference management */
	struct frm_buf_s *cur_frm;                  /* Current frame being encoded */

	/* Reference picture information and buffer management */
	struct H265eRpsList rps_list;               /* Reference picture set list */
	struct dpb_buf_mgr_s frm_mgr;               /* Frame buffer manager */

	/* Initialization status */
	int init_done;                              /* DPB initialization complete flag (1=yes, 0=no) */
};

/*
 * DPB API functions
 */
enum vc_ret_e h265e_dpb_init(struct h265e_dpb_s *dpb, int dpb_size);
  /* Initialize DPB with specified size */

enum vc_ret_e h265e_dpb_deinit(struct h265e_dpb_s *dpb);
  /* Deinitialize DPB and release resources */

enum vc_ret_e h265e_dpb_setup(struct h265e_dpb_s *dpb, struct vc_enc_set_cfg_s *cfg);
  /* Setup DPB with encoding configuration */

enum vc_ret_e h265e_dpb_get_new(struct h265e_dpb_s *dpb, int frm_cnt, int poc);
  /* Get new frame from DPB for encoding */

void h265e_dpb_check_roll_back(struct h265e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb);
  /* Check and rollback DPB state if needed */
#endif /*__H265E_DPB__H__*/
