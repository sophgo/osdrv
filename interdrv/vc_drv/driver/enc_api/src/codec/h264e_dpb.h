/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H264E_DPB__H__
#define __H264E_DPB__H__

#include "h264_type.h"
#include "h2645_dpb.h"
#include "h264e_ps.h"
#include "vc_enc_ref.h"
#include "vc_err.h"

/*
 * DPB runtime status record
 * Tracks state of previously processed frames
 */
struct H264eDpbRt {
	int              last_seq_idx;   /* Last sequence index */
	int              last_is_ref;    /* Last frame is reference */
	int              last_frm_num;   /* Last frame number */
	int              last_poc_lsb;   /* Last POC LSB */
	int              last_poc_msb;   /* Last POC MSB */
};

/*
 * H.264 DPB (Decoded Picture Buffer) structure
 * Manages reference frame lists and memory
 */
struct h264e_dpb_s {
	struct h264e_reorder_info_s    *reorder;      /* Reference list reorder operations */
	struct h264e_marking_info_s    *marking;      /* DPB marking (MMCO) operations */

	/* Long-term reference index management */
	int              next_max_lt_idx;             /* Next max long-term index */
	int              curr_max_lt_idx;             /* Current max long-term index */
	
	/* Reference buffer sizes */
	int              st_size;                     /* Short-term reference count */
	int              lt_size;                     /* Long-term reference count */
	int              used_size;                   /* Used buffer count */

	/* DPB configuration */
	int              dpb_size;                    /* DPB size (max frames) */
	int              max_lt_idx;                  /* Maximum long-term index */
	int              total_cnt;                   /* Total reference count */

	/* State for DPB rebuild */
	int              max_frm_num;                 /* Maximum frame number */
	int              max_poc_lsb;                 /* Maximum POC LSB */
	int              poc_type;                    /* POC type (0/1/2) */

	/* Previous frame info */
	int              last_frm_num;                /* Previous frame number */
	int              last_poc_lsb;                /* Previous POC LSB */
	int              last_poc_msb;                /* Previous POC MSB */

	/* Frame buffer pointers */
	struct frm_buf_s              *curr;          /* Current frame being encoded */
	struct frm_buf_s              *refr;          /* Reference frame pointer */
	struct frm_buf_s              *list[H264E_MAX_REFS_CNT];    /* Reference list */
	struct frm_buf_s              *stref[H264E_MAX_REFS_CNT];   /* Short-term references */
	struct frm_buf_s              *ltref[H264E_MAX_REFS_CNT];   /* Long-term references */
	struct frm_buf_s              *map[H264E_MAX_REFS_CNT + 1]; /* Frame index mapping */

	/* Frame storage and state */
	struct H264eDpbRt          rt;                /* Current runtime status */
	struct H264eDpbRt          rt_bak;           /* Backup runtime status */
	struct dpb_buf_mgr_s       frm_mgr;          /* Frame buffer manager */
	int                        init_done;        /* Initialization complete flag */
};


/*
 * DPB lifecycle management API
 */
enum vc_ret_e h264e_dpb_init(struct h264e_dpb_s *dpb, struct h264e_reorder_info_s *reorder,
	struct h264e_marking_info_s *marking, int dpb_size);  /* Initialize DPB */
enum vc_ret_e h264e_dpb_deinit(struct h264e_dpb_s *dpb);  /* Deinitialize DPB */
enum vc_ret_e h264e_dpb_setup(struct h264e_dpb_s *dpb, struct vc_enc_set_cfg_s *cfg, struct h264e_sps_s *sps);  /* Setup with config */
enum vc_ret_e h264e_dpb_proc(struct h264e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb);  /* Process VPU status */
void h264e_dpb_check(struct h264e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb);  /* Check DPB state */

/*
 * Debug and dump utilities
 */
#define h264e_dpb_dump_frms(dpb) h264e_dpb_dump_frm(dpb, __func__, __LINE__)  /* Dump frame info */
void h264e_dpb_dump_frm(struct h264e_dpb_s *dpb, const char *caller, int line);  /* Dump helper */

#endif /*__H264E_DPB__H__*/
