/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H264E_SLICE__H__
#define __H264E_SLICE__H__

#include "h264e_ps.h"
#include "h264e_dpb.h"

/*
 * H.264 slice structure containing all slice-level parameters
 */
struct h264e_slice_s {
	struct h264e_sps_s     *sps;                           /* Reference to SPS */
	struct h264e_pps_s     *pps;                           /* Reference to PPS */
	struct h264e_dpb_s     *dpb;                           /* Reference to DPB */
	enum h264_nalu_type_e  nal_type;                       /* NAL unit type */
	enum slice_type_e      slice_type;                     /* P/I/B slice type */
	int      slice_qp;                                     /* Slice QP value */
	int      poc;                                          /* Picture order count */
	unsigned int      slice_cur_start_ctu_ts_addr;        /* Slice start CTU address */
	unsigned int      slice_cur_end_ctu_ts_addr;          /* Slice end CTU address */
	unsigned int      col_ref_idx;                         /* Collocated reference index */

	int      num_ref_idx[NUM_REF_PIC_LIST_01];             /* Num refs in L0/L1 */

	int     ref_poc_list[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1];  /* Reference POC list */
	int     ref_fb_list[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1];   /* Reference frame buffer list */
	unsigned int     is_used_long_term[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1]; /* Long-term flag */
	int st_fb_list0[MAX_NUM_REF_PICS + 1];                 /* Short-term frame buffer L0 */
	int st_fb_num;                                         /* Short-term reference count */

	int      cabac_init_idc;                               /* CABAC initialization IDC (0-2) */
	enum symbol_mode_e entropy;                            /* Entropy coding mode (CAVLC/CABAC) */
	int      chroma_weight;                                /* Chroma weighting factor */
	unsigned int      idr_pic_id;                          /* IDR picture ID */
	unsigned int      next_idr_pic_id;                     /* Next IDR picture ID */
	unsigned int      idr_flag;                            /* IDR picture flag */
	unsigned int      pic_order_cnt_lsb;                   /* POC least significant bits */
	int      no_output_of_prior_pics;                      /* No output flag for prior pictures (IDR) */
	int      long_term_reference_flag;                     /* Long-term reference flag (IDR) */
	int      nal_reference_idc;                            /* NAL reference IDC */

	unsigned char       disable_deblocking_filter_idc;     /* Deblock filter disable (0-2) */
	int       slice_alpha_c0_offset_div2;                  /* Alpha offset for deblocking */
	int       slice_beta_offset_div2;                      /* Beta offset for deblocking */

	int      slice_header_bit_sz;                          /* Slice header size in bits */
	unsigned int      slice_header_cavlc_last_byte;        /* Last byte info for CAVLC */

	int             ref_pic_list_modification_flag;        /* Reference list modification flag */
	struct h264e_reorder_info_s    *reorder;               /* Reference list reorder operations */
	struct h264e_marking_info_s    *marking;               /* DPB marking (MMCO) operations */
};

/*
 * Reference Picture List Reorder operations API
 */
enum vc_ret_e h264e_reorder_init(struct h264e_reorder_info_s *reorder);   /* Initialize reorder buffer */
enum vc_ret_e h264e_reorder_reset(struct h264e_reorder_info_s *info);     /* Reset reorder buffer */
enum vc_ret_e h264e_reorder_wr_op(struct h264e_reorder_info_s *info, struct H264eRplmo *op);  /* Write RPLMO operation */
enum vc_ret_e h264e_reorder_rd_op(struct h264e_reorder_info_s *info, struct H264eRplmo *op);  /* Read RPLMO operation */

/*
 * DPB Marking (MMCO) operations API
 */
enum vc_ret_e h264e_marking_init(struct h264e_marking_info_s *marking);   /* Initialize marking buffer */
int h264e_marking_is_empty(struct h264e_marking_info_s *info);            /* Check if marking empty */
enum vc_ret_e h264e_marking_wr_rewind(struct h264e_marking_info_s *marking); /* Rewind write pointer */
enum vc_ret_e h264e_marking_rd_rewind(struct h264e_marking_info_s *marking); /* Rewind read pointer */
enum vc_ret_e h264e_marking_wr_op(struct h264e_marking_info_s *info, struct H264eMmco *op);   /* Write MMCO operation */
enum vc_ret_e h264e_marking_rd_op(struct h264e_marking_info_s *info, struct H264eMmco *op);   /* Read MMCO operation */
#endif /*__H264E_SLICE__H__*/
