/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H265E_SLICE__H__
#define __H265E_SLICE__H__
#include "h265e_ps.h"
#include "h2645_dpb.h"
#include "h265e_dpb.h"

/*
 * H.265 slice structure
 * Represents a single slice within a picture; contains header info and reference management
 */
struct h265e_slice_s {
	/* NAL unit and parameter set pointers */
	enum NalUnitType nal_type;                  /* NAL unit type (IDR, CRA, RASL, etc.) */
	struct h265e_vps_s *vps;                    /* Video Parameter Set (sequence-level) */
	struct h265e_sps_s *sps;                    /* Sequence Parameter Set (sequence-level) */
	struct h265e_pps_s *pps;                    /* Picture Parameter Set (picture-level) */
	struct h265e_dpb_s *dpb;                    /* Decoded Picture Buffer (reference frames) */

	/* Slice-level flags and configuration */
	int no_output_prior_pics_flag;              /* No output of prior pics flag (for random access) */
	enum slice_type_e slice_type;               /* Slice type: I/P/B */
	enum slice_type_e pre_slice_type;           /* Previous slice type (for context) */
	enum slice_type_e cabac_table_idx;          /* CABAC context table index */
	int slice_qp;                               /* Slice QP value (quantization parameter) */
	int sao_enabled_flag[2];                    /* SAO (Sample Adaptive Offset) enable: [luma, chroma] */
	int slice_deblocking_filter_disable;        /* Disable deblocking filter flag */
	int loop_filter_across_slices_enabled_flag; /* Enable loop filter across slices */
	int slice_deblocking_filter_override_flag;  /* Override deblocking parameters flag */

	/* Picture and reference tracking */
	int poc;                                    /* Picture Order Count (frame ordering) */
	int gop_idx;                                /* Group Of Pictures index (GOP position) */
	int rps_idx;                                /* Reference Picture Set index */
	int enable_tmvp_flag;                       /* Enable TMVP (Temporal Motion Vector Prediction) */

	/* Reference picture list configuration */
	int num_ref_idx[NUM_REF_PIC_LIST_01];       /* Number of reference indices for L0 and L1 lists */

	/* Reference picture list data arrays */
	int ref_poc_list[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1]; /* POC values for L0/L1 references */
	int ref_fb_list[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1];  /* Frame buffer IDs for L0/L1 references */
	unsigned int is_used_long_term[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1]; /* Long-term flag for L0/L1 */
	int st_fb_list0[MAX_NUM_REF_PICS + 1];                       /* Short-term frame buffer list for L0 */
	int st_fb_num;                                               /* Number of short-term frame buffers */

	/* Merge and collocated reference configuration */
	unsigned int max_num_merge_cand;                             /* Maximum merge candidates (AMVP, merge) */
	int col_from_l0_flag;                                        /* Collocated reference from L0 (1) or L1 (0) */
	unsigned int col_ref_idx;                                    /* Collocated reference picture index */

	/* CTU (Coding Tree Unit) addressing and boundaries */
	unsigned int slice_cur_start_ctu_ts_addr;                    /* Start CTU tile scan address */
	unsigned int slice_cur_end_ctu_ts_addr;                      /* End CTU tile scan address */

	/* Deblocking filter parameters */
	int slice_deblocking_filter_beta_offset_div2;                /* Deblocking beta offset / 2 */
	int slice_deblocking_filter_tc_offset_div2;                  /* Deblocking tc offset / 2 */

	/* Chroma processing */
	unsigned char chroma_weight;                                 /* Chroma weighting factor */
	int slice_chroma_qp_delta[MAX_NUM_COMPONENT];                /* Chroma QP delta offset */

	/* Reference Picture Set (RPS) and Reference Picture List (RPL) management */
	struct ref_picture_set_s *rps;                              /* Pointer to external RPS structure */
	struct ref_picture_set_s local_rps;                         /* Local RPS (for this slice) */
	struct rpl_modification_s  rpl_modification;                /* RPL modification operations */
};

/*
 * H.265 slice API functions
 */
enum vc_ret_e h265e_dpb_build_list(struct h265e_dpb_s *dpb,
	struct h265e_slice_s *slice, struct enc_vdpb_stat_s *vdpb);
  /* Build reference picture lists (L0/L1) based on DPB and RPS */

#endif /*__H265E_SLICE__H__*/
