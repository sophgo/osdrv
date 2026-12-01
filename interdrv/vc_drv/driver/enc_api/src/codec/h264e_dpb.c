// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "h264e_codec.h"
#include "vc_mem.h"
#include "vc_log.h"
#include "vc_common.h"

/*
 * Dump all DPB frame buffer information for debugging
 * Lists frame usage status, sequence ID, frame type, temporal ID, reference type
 */
void h264e_dpb_dump_frm(struct h264e_dpb_s *dpb, const char *caller, int line)
{
	int i = 0;

	vc_log_f("dump dpb frame info in %s line %d\n", caller, line);

	vc_log_f("dpb %p total count %d size %d\n", dpb, dpb->total_cnt, dpb->dpb_size);
	vc_log_f("dpb slot use seq type tid ref idx mode arg\n");

	for (i = 0; i < dpb->total_cnt; i++) {
		struct frm_buf_s *frm = &dpb->frm_mgr.frm_bufs[i];
		union enc_frm_status_s *status = &frm->status;

		vc_log_f("frm  %2d   %d  %-3d %s    %-3d %-3s %-3d %-4x %-3d\n",
			  i, frm->use_flag, status->seq_idx,
			  (status->is_intra) ? (status->is_idr ? "I" : "i") :
			  status->is_non_ref ? "p" : "P",
			  status->temporal_id,
			  status->is_non_ref ? "non" : status->is_lt_ref ? "lt" : "st",
			  status->lt_idx,
			  status->ref_mode,
			  status->ref_arg);
	}
}

/*
 * Dump statistics for a reference frame list
 * Displays status of each frame in the list with type, temporal layer, reference class
 */
void h264e_dpb_dump_list_stat(struct frm_buf_s **list, int count)
{
	int i;

	for (i = 0; i < count; i++) {
		struct frm_buf_s *frm = list[i];
		union enc_frm_status_s *status = &frm->status;

		vc_log_f("frm  %2d   %d  %-3d %s    %-3d %-3s %-3d %-4x %-3d\n",
				i, frm->use_flag, status->seq_idx,
				(status->is_intra) ? (status->is_idr ? "I" : "i") :
				status->is_non_ref ? "p" : "P",
				status->temporal_id,
				status->is_non_ref ? "non" : status->is_lt_ref ? "lt" : "st",
				status->lt_idx,
				status->ref_mode,
				status->ref_arg);
	}
}

/*
 * Dump current DPB list information
 * Shows DPB size, usage count, short-term and long-term reference frame counts
 */
void h264e_dpb_dump_list(struct h264e_dpb_s *dpb)
{
	vc_log_f("dump dpb list info\n");

	vc_log_f("dpb  size %d used %d st %d lt %d\n",
		  dpb->dpb_size, dpb->used_size, dpb->st_size, dpb->lt_size);

	if (dpb->st_size + dpb->lt_size) {
		vc_log_f("list slot use seq type tid ref idx mode arg\n");
		h264e_dpb_dump_list_stat(dpb->list, dpb->st_size + dpb->lt_size);
	}
}

/*
 * Initialize DPB (Decoded Picture Buffer) with frame manager and marking structures
 * Allocates frame buffer slots for reference picture management
 */
enum vc_ret_e h264e_dpb_init(struct h264e_dpb_s *dpb, struct h264e_reorder_info_s *reorder,
	struct h264e_marking_info_s *marking, int dpb_size)
{
	enum vc_ret_e ret = VC_OK;

	h264e_dbg_dpb("enter %p\n", dpb);

	osal_memset(dpb, 0, sizeof(*dpb));
	/* Attach reordering and marking operation handlers */
	dpb->reorder    = reorder;
	dpb->marking    = marking;

	/* Check if existing buffer size matches requested size */
	if (dpb->init_done && dpb->frm_mgr.max_frm_num != dpb_size) {
		dpb_buf_mgr_deinit(&dpb->frm_mgr);
		dpb->init_done = 0;
	}
	/* Allocate frame buffer if not initialized */
	if (!dpb->init_done) {
		ret = dpb_buf_mgr_init(&dpb->frm_mgr, dpb_size);
		if (ret)
			return ret;
		dpb->init_done = 1;
	}
	h264e_dbg_dpb("leave %p\n", dpb);

	return VC_OK;
}

/*
 * Deinitialize DPB and release all allocated frame buffers
 */
enum vc_ret_e h264e_dpb_deinit(struct h264e_dpb_s *dpb)
{
	h264e_dbg_dpb("enter %p\n", dpb);
	dpb_buf_mgr_deinit(&dpb->frm_mgr);
	h264e_dbg_dpb("leave %p\n", dpb);

	return VC_OK;
}

/*
 * Set up DPB parameters from SPS configuration
 * Calculates and stores frame numbering range, POC limits, and maximum long-term index
 */
enum vc_ret_e h264e_dpb_setup(struct h264e_dpb_s *dpb, struct vc_enc_set_cfg_s *cfg, struct h264e_sps_s *sps)
{
	enum vc_ret_e ret = VC_OK;
	struct EncRefInfo *info = enc_ref_cfg_get_dpb_info(cfg->ref_cfg);

	int ref_frm_num = sps->num_ref_frames;
	int log2_max_frm_num = sps->log2_max_frame_num_minus4 + 4;
	int log2_max_poc_lsb = sps->log2_max_poc_lsb_minus4 + 4;

	h264e_dbg_dpb("enter %p\n", dpb);

	h264e_dpb_init(dpb, dpb->reorder, dpb->marking, info->dpb_size + 1);
	/* Configure DPB size and slot count */
	dpb->dpb_size = info->dpb_size;
	dpb->total_cnt = info->dpb_size + 1;
	dpb->max_lt_idx = info->max_lt_idx;
	/* Calculate frame number range from log2 value (2^log2_max_frm_num) */
	dpb->max_frm_num = 1 << log2_max_frm_num;
	/* Calculate POC LSB maximum value from log2 value (2^log2_max_poc_lsb) */
	dpb->max_poc_lsb = (1 << log2_max_poc_lsb);
	dpb->poc_type = sps->pic_order_cnt_type;


	h264e_dbg_dpb("max  ref frm num %d total slot %d\n",
		ref_frm_num, dpb->total_cnt);
	h264e_dbg_dpb("log2 max frm num %d -> %d\n",
		log2_max_frm_num, dpb->max_frm_num);
	h264e_dbg_dpb("log2 max poc lsb %d -> %d\n",
		log2_max_poc_lsb, dpb->max_poc_lsb);

	h264e_dbg_dpb("leave %p\n", dpb);

	return ret;
}

/*
 * Find matching frame buffer slot in DPB from virtual DPB status
 * Maps user-provided frame information to internal buffer slot by sequence ID matching
 */
struct frm_buf_s *find_vdpb_frame(struct frm_buf_s *frms, int cnt, union enc_frm_status_s *frm)
{
	int seq_idx = frm->seq_idx;
	int i;

	if (!frm->valid)
		return NULL;

	h264e_dbg_dpb("frm %d start finding slot\n", frm->seq_idx);

	/* Search for matching frame by sequence ID */
	for (i = 0; i < cnt; i++) {
		union enc_frm_status_s *p = &frms[i].status;

		if (p->valid && p->seq_idx == seq_idx) {
			h264e_dbg_dpb("frm %d match slot %d valid %d\n",
				      p->seq_idx, i, p->valid);

			/* Verify frame properties consistency */
			vc_assert(p->is_non_ref == frm->is_non_ref);
			vc_assert(p->is_lt_ref == frm->is_lt_ref);
			vc_assert(p->lt_idx == frm->lt_idx);
			vc_assert(p->temporal_id == frm->temporal_id);
			return &frms[i];
		}
	}

	vc_err_f("can not find match frm %d\n", seq_idx);

	return NULL;
}

/* ========================================== */
/* Reference list sorting and quicksort algorithms */
/* ========================================== */

/*
 * Compare function for short-term reference list sorting
 * Sorts by frame number in descending order (most recent first)
 * Returns: 1 if first > second, -1 if first < second, 0 if equal
 */
static int cmp_st_list(const void *p0, const void *p1)
{
	struct frm_buf_s *frm0 = *(struct frm_buf_s **)p0;
	struct frm_buf_s *frm1 = *(struct frm_buf_s **)p1;

	if (frm0->frm_num == frm1->frm_num)
		return 0;
	if (frm0->frm_num < frm1->frm_num)
		return 1;
	else
		return -1;
}

/*
 * Compare function for long-term reference list sorting
 * Sorts by long-term index in descending order (highest index first)
 * Returns: 1 if first > second, -1 if first < second, 0 if equal
 */
static int cmp_lt_list(const void *p0, const void *p1)
{
	struct frm_buf_s *frm0 = *(struct frm_buf_s **)p0;
	struct frm_buf_s *frm1 = *(struct frm_buf_s **)p1;

	if (frm0->lt_idx == frm1->lt_idx)
		return 0;
	if (frm0->lt_idx > frm1->lt_idx)
		return 1;
	else
		return -1;
}

typedef int (*compare_func)(const void *, const void *);

/*
 * Swap two memory blocks using temporary allocation
 * Exchanges contents of two buffers with specified size
 */
static void vc_swap(void *a, void *b, int size)
{
	char *temp = vc_malloc(char, size);

	if (temp == NULL) {
        vc_err("swap allocation failed\n");
    }
	osal_memcpy(temp, a, size);
	osal_memcpy(a, b, size);
	osal_memcpy(b, temp, size);
	vc_free(temp);
}

/*
 * Partition step of quicksort algorithm using last element as pivot
 * Rearranges elements so smaller elements are before larger ones
 * Sets pivot_index to final position of pivot element
 */
static void partition(void *base, int num, int size, compare_func cmp, int *pivot_index)
{
	char *arr = (char *)base;
	char *pivot = arr + (num - 1) * size;
	int i = 0, j;

	for (j = 0; j < num - 1; j++) {
		if (cmp(arr + j * size, pivot) < 0) {
			vc_swap(arr + i * size, arr + j * size, size);
			i++;
		}
	}
	vc_swap(arr + i * size, pivot, size);
	*pivot_index = i;
}

/*
 * Quicksort implementation for generic arrays
 * Recursively partitions array until sorted
 * Parameters: base=array start, num=element count, size=element size, cmp=compare function
 */
static void quicksort(void *base, int num, int size, compare_func cmp) {
	int pivot_index;

	if (num < 2) return;

	partition(base, num, size, cmp, &pivot_index);

	quicksort(base, pivot_index, size, cmp);
	quicksort((char *)base + (pivot_index + 1) * size, num - pivot_index - 1, size, cmp);
}

/*
 * Build reference picture lists from virtual DPB (VDPB) input
 * Separates short-term and long-term references, sorts them, and sets up reordering operations
 * For intra frames, returns immediately (no reference frames needed)
 */
void h264e_dpb_build_list(struct h264e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb)
{
	int i, j;
	int st_size = 0;
	int lt_size = 0;

	h264e_dbg_dpb("enter %p\n", dpb);

	/* Clear reference list before building */
	osal_memset(dpb->list, 0, sizeof(dpb->list));

	/* Intra frames don't need reference frames */
	if (vdpb->curr.is_intra) {
		h264e_dbg_dpb("leave %p\n", dpb);
		return;
	}

	h264e_dbg_list("vdpb init scanning start\n");

	/* Step 1: Extract short-term and long-term references from VDPB initial list */
	for (i = 0; i < MAX_DPB_REFS; i++) {
		union enc_frm_status_s *frm = &vdpb->init[i];
		struct frm_buf_s *p = NULL;

		if (!frm->valid)
			continue;

		vc_assert(!frm->is_non_ref);

		h264e_dbg_list("idx %d frm %d valid %d is_non_ref %d lt_ref %d\n",
			       i, frm->seq_idx, frm->valid, frm->is_non_ref, frm->is_lt_ref);

		p = find_vdpb_frame(dpb->frm_mgr.frm_bufs, dpb->total_cnt, frm);
		if (!frm->is_lt_ref) {
			/* Short-term reference: store in st_ref array */
			dpb->stref[st_size++] = p;
			p->status.val = frm->val;
			h264e_dbg_list("found st %d st_size %d %p\n", i, st_size, frm);
		} else {
			/* Long-term reference: store in lt_ref array */
			dpb->ltref[lt_size++] = p;
			p->status.val = frm->val;
			h264e_dbg_list("found lt %d lt_size %d %p\n", i, lt_size, frm);
		}
	}

	h264e_dbg_list("vdpb init scanning done\n");
	h264e_dbg_dpb("dpb_size %d st_size %d lt_size %d\n", dpb->dpb_size, st_size, lt_size);

	/* Step 2: Sort short-term references by frame number (descending) */
	if (st_size > 1) {
		if (h264e_debug & H264E_DBG_LIST) {
			vc_log_f("dpb st list before sort\n");
			h264e_dpb_dump_list_stat(dpb->stref, st_size);
		}

		quicksort(dpb->stref, st_size, sizeof(dpb->stref[0]), cmp_st_list);

		if (h264e_debug & H264E_DBG_LIST) {
			vc_log_f("dpb st list after  sort\n");
			h264e_dpb_dump_list_stat(dpb->stref, st_size);
		}
	}

	/* Step 3: Sort long-term references by long-term index (descending) */
	if (lt_size > 1) {
		if (h264e_debug & H264E_DBG_LIST) {
			vc_log_f("dpb lt list before sort\n");
			h264e_dpb_dump_list_stat(dpb->ltref, lt_size);
		}

		quicksort(dpb->ltref, lt_size, sizeof(dpb->ltref[0]), cmp_lt_list);

		if (h264e_debug & H264E_DBG_LIST) {
			vc_log_f("dpb lt list after  sort\n");
			h264e_dpb_dump_list_stat(dpb->ltref, lt_size);
		}
	}

	/* Step 4: Merge into unified reference list (ST refs first, then LT refs) */
	osal_memset(dpb->list, 0, sizeof(dpb->list));
	j = 0;
	for (i = 0; i < st_size; i++)
		dpb->list[j++] = dpb->stref[i];

	for (i = 0; i < lt_size; i++)
		dpb->list[j++] = dpb->ltref[i];

	dpb->st_size = st_size;
	dpb->lt_size = lt_size;

	vc_assert(dpb->dpb_size >= st_size + lt_size);

	if (h264e_debug & H264E_DBG_LIST)
		h264e_dpb_dump_list(dpb);

	h264e_reorder_reset(dpb->reorder);

	/* Step 5: Check if reference reordering is needed */
	if (dpb->st_size + dpb->lt_size) {
		struct frm_buf_s *curr = dpb->curr;
		struct frm_buf_s *refr = dpb->refr;
		struct frm_buf_s *def_ref = dpb->list[0];

		int curr_frm_cnt = curr->status.seq_idx;
		int set_ref_frm_cnt = refr->status.seq_idx;
		int def_ref_frm_cnt = def_ref->status.seq_idx;

		h264e_dbg_list("refer curr %d def %d set %d reorder %d\n",
			       curr_frm_cnt, def_ref_frm_cnt, set_ref_frm_cnt,
			       (def_ref_frm_cnt != set_ref_frm_cnt));

		/* If primary reference differs from default first in list, add reordering operation */
		if (def_ref_frm_cnt != set_ref_frm_cnt) {
			struct H264eRplmo op;

			h264e_dbg_list("reorder to frm %d\n", refr->status.seq_idx);

			vc_assert(!refr->status.is_non_ref);

			op.modification_of_pic_nums_idc = (refr->status.is_lt_ref) ? (2) : (0);
			if (refr->status.is_lt_ref) {
				/* Long-term reference reordering: use RPLM type 2 */
				op.modification_of_pic_nums_idc = 2;
				op.long_term_pic_idx = refr->status.lt_idx;

				h264e_dbg_list("reorder lt idx %d\n", op.long_term_pic_idx);
			} else {
				/* Short-term reference reordering: use RPLM type 0 (pic_num difference) */
				/* Only support refr pic num less than current pic num case */
				op.modification_of_pic_nums_idc = 0;
				op.abs_diff_pic_num_minus1 =
					VC_ABS(curr->frm_num - refr->frm_num) - 1;

				h264e_dbg_list("reorder st cur %d refr %d diff - 1 %d\n",
					curr->frm_num, refr->frm_num,
					op.abs_diff_pic_num_minus1);
			}

			h264e_reorder_wr_op(dpb->reorder, &op);
		}
	} else
		h264e_dbg_list("refer NULL\n");

	h264e_dbg_dpb("leave %p\n", dpb);
}

/*
 * Build decoded reference picture marking (DRPM) information for current frame
 * For IDR frames: sets output and long-term reference flags
 * For non-IDR frames: generates MMCO operations for reference frame management
 */
void h264e_dpb_build_marking(struct h264e_dpb_s *dpb)
{
	struct frm_buf_s *frm = dpb->curr;
	struct h264e_marking_info_s *marking = dpb->marking;

	h264e_dbg_dpb("enter %p\n", dpb);

	h264e_marking_wr_rewind(marking);

	/* IDR frames have special marking: output prior pictures and set long-term reference */
	if (frm->status.is_idr) {
		marking->idr_flag = 1;
		marking->no_output_of_prior_pics = 0;
		marking->long_term_reference_flag = frm->status.is_lt_ref;
		goto DONE;
	}

	/* Non-IDR frames: initialize marking with no special handling by default */
	marking->idr_flag = 0;
	marking->long_term_reference_flag = 0;
	marking->adaptive_ref_pic_buffering = 0;

	h264e_dbg_dpb("frm %d ref %d lt %d T%d\n",
		      frm->status.seq_idx, !frm->status.is_non_ref,
		      frm->status.is_lt_ref, frm->status.temporal_id);

	/* Non-reference frames don't need MMCO operations */
	if (frm->status.is_non_ref)
		goto DONE;

	/* Long-term reference frames require MMCO operations for reference management */
	if (frm->status.is_lt_ref) {
		struct H264eMmco op;

		dpb->next_max_lt_idx = dpb->max_lt_idx;

		/* MMCO Type 4: Set maximum long-term frame index (if changed) */
		if (dpb->next_max_lt_idx != dpb->curr_max_lt_idx) {
			int max_lt_idx_p1 = dpb->next_max_lt_idx + 1;

			op.mmco = 4;
			op.max_long_term_frame_idx_plus1 = max_lt_idx_p1;

			h264e_marking_wr_op(marking, &op);
			h264e_dbg_mmco("add mmco 4 %d\n", max_lt_idx_p1);

			dpb->curr_max_lt_idx = dpb->next_max_lt_idx;
		}

		/* MMCO Type 6: Assign long-term frame index to current frame */
		op.mmco = 6;
		op.long_term_frame_idx = frm->lt_idx;

		h264e_marking_wr_op(marking, &op);
		h264e_dbg_mmco("add mmco 6 %d\n", frm->lt_idx);
	}
DONE:
	h264e_dbg_dpb("dpb size %d used %d\n", dpb->dpb_size, dpb->used_size);
	h264e_dbg_dpb("leave %p\n", dpb);
}

/*
 * Process DPB for current frame encoding
 * Maps virtual DPB to internal buffers, allocates current frame slot, builds reference lists
 * Main DPB processing pipeline: clear IDR → map init refs → allocate curr → find refr → build lists
 */
enum vc_ret_e h264e_dpb_proc(struct h264e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb)
{
	union enc_frm_status_s *curr = &vdpb->curr;
	union enc_frm_status_s *refr = &vdpb->refr;
	union enc_frm_status_s *init = vdpb->init;
	struct frm_buf_s *frames = dpb->frm_mgr.frm_bufs;
	struct H264eDpbRt *rt = &dpb->rt;
	int used_size = 0;
	int seq_idx = curr->seq_idx;
	int i;

	h264e_dbg_dpb("enter %p total %d\n", dpb, dpb->total_cnt);

	/* ========== Step 1: Handle IDR (Instantaneous Decoding Refresh) frames ========== */
	if (curr->is_idr) {
		/* IDR frame: reset all frame buffers and reference counts */
		for (i = 0; i < dpb->frm_mgr.max_frm_num; i++)
			dbp_buf_mgr_reset_frm(&frames[i]);

		dpb->used_size = 0;
		dpb->st_size   = 0;
		dpb->curr_max_lt_idx = 0;
		dpb->next_max_lt_idx = 0;
	} else {
		/* Non-IDR frame: check for re-encoding scenario */
		if (curr->seq_idx == rt->last_seq_idx) {
			h264e_dbg_dpb("NOTE: reenc found at %d\n", curr->seq_idx);
			osal_memcpy(rt, &dpb->rt_bak, sizeof(*rt));
		//	osal_memcpy(frames, dpb->frm_bak, sizeof(dpb->frm_bak));
		}
	}

	if (h264e_debug & H264E_DBG_DPB)
		h264e_dpb_dump_frms(dpb);

	/* ========== Step 2: Map initial reference frames from VDPB to internal buffers ========== */
	/*
	 * Scan VDPB initial references and map them to DPB frame slots
	 * Bridge from user-defined VDPB to HAL slot indices
	 * Mark all referenced frames as ENCODED status
	 */
	for (i = 0; i < MAX_DPB_REFS; i++) {
		struct frm_buf_s *frm = find_vdpb_frame(frames, dpb->total_cnt, &init[i]);

		dpb->map[i] = frm;
		if (frm) {
			if (!frm->use_flag)
				vc_err_f("warning frm %d is used by vdpb but on not used status\n",
					  frm->seq_idx);
			frm->use_flag = ENCODED;
			used_size++;
		}
	}

	vc_assert(dpb->used_size == used_size);
	h264e_dbg_dpb("frm %d init vdpb used size %d vs %d\n", seq_idx,
		      used_size, dpb->used_size);

	/* Backup current runtime status for potential re-encoding */
	osal_memcpy(&dpb->rt_bak, rt, sizeof(dpb->rt_bak));
	//osal_memcpy(dpb->frm_bak, frames, sizeof(dpb->frm_bak));

	/* ========== Step 3: Find available slot for current frame and allocate it ========== */
	dpb->curr = NULL;

	h264e_dbg_dpb("frm %d start finding slot for storage\n", seq_idx);
	/* Scan all slots to find those not used by current reference set */
	for (i = 0; i < dpb->frm_mgr.max_frm_num; i++) {
		struct frm_buf_s *p = &frames[i];
		int valid = 0;
		int j;

		/* Check if this slot is used by any reference in initial list */
		for (j = 0; j < MAX_DPB_REFS; j++) {
			if (p == dpb->map[j]) {
				valid = 1;
				break;
			}
		}

		h264e_dbg_dpb("slot %2d check in vdpb init valid %d\n", i, valid);

		if (valid) {
			if (!p->use_flag || !p->status.valid) {
				vc_assert(p->use_flag);
				vc_assert(p->status.valid);
				h264e_dpb_dump_frms(dpb);
			}
			continue;
		}
		if (p->use_flag)
			dbp_buf_mgr_reset_frm(p); /* Release frame not used by current reference set */
	}

	/* ========== Step 4: Allocate current frame slot and set frame parameters ========== */
	{
		struct frm_buf_s *p = NULL;
		int curr_frm_num = rt->last_frm_num + rt->last_is_ref;
		int curr_poc_lsb = rt->last_poc_lsb;
		int curr_poc_msb = rt->last_poc_msb;

		p = dpb_mgr_get(&dpb->frm_mgr, 0, 0);
		if (p == NULL) {
			vc_err("h264 get unused slot fail\n");
			return VC_NOK;
		}

		dpb->curr = p;
		p->status.val = curr->val;
		p->seq_idx = curr->seq_idx;

		/* Set frame number and POC based on IDR or non-IDR */
		if (curr->is_idr) {
			/* IDR frame: reset frame number and POC to 0 */
			p->frm_num = 0;
			p->poc = 0;
			curr_frm_num = 0;
			curr_poc_lsb = 0;
			curr_poc_msb = 0;
		} else {
			/* Non-IDR: increment frame number and POC from previous */
			if (curr_frm_num >= dpb->max_frm_num)
				curr_frm_num = 0;

			p->frm_num = curr_frm_num;

			/* Calculate POC (Picture Order Count) based on POC type */
			if (dpb->poc_type == 0) {
				/* POC Type 0: lsb increments by 2 for each frame */
				curr_poc_lsb += 2;
			} else if (dpb->poc_type == 2) {
				/* POC Type 2: lsb increments by 1 or 2 based on reference flag */
				curr_poc_lsb += 1 + rt->last_is_ref;
			} else
				vc_err_f("do not support poc type 1\n");

			/* Handle POC LSB overflow to MSB */
			if (curr_poc_lsb >= dpb->max_poc_lsb) {
				curr_poc_lsb = 0;
				curr_poc_msb++;
			}

			p->poc = curr_poc_lsb + curr_poc_msb * dpb->max_poc_lsb;
		}

		p->lt_idx = curr->lt_idx;

		/* Update runtime state for next frame processing */
		rt->last_seq_idx = curr->seq_idx;
		rt->last_is_ref  = !curr->is_non_ref;
		rt->last_frm_num = curr_frm_num;
		rt->last_poc_lsb = curr_poc_lsb;
		rt->last_poc_msb = curr_poc_msb;
		h264e_dbg_dpb("frm %d update slot %d with frame_num %d poc %d\n",
			      seq_idx, i, p->frm_num, p->poc);
	}

	vc_assert(dpb->curr);

	if (dpb->curr == NULL)
		vc_err_f("frm %d failed to find a slot for curr\n", seq_idx);

	/* ========== Step 5: Find primary reference frame ========== */
	h264e_dbg_dpb("frm %d start finding slot for refr %d\n", seq_idx, refr->seq_idx);
	dpb->refr = find_vdpb_frame(frames, dpb->total_cnt, refr);
	if (dpb->refr == NULL)
		dpb->refr = dpb->curr; /* Fallback to current if reference not found */

	h264e_dbg_dpb("frm %d curr %d refr %d start building list\n",
		      seq_idx, dpb->curr->slot_index, dpb->refr->slot_index);

	/* ========== Step 6: Build reference picture lists and reordering operations ========== */
	h264e_dpb_build_list(dpb, vdpb);

	if (h264e_debug & H264E_DBG_DPB)
		h264e_dpb_dump_frms(dpb);

	/* ========== Step 7: Build DRPM (Decoded Reference Picture Marking) information ========== */
	h264e_dpb_build_marking(dpb);

	if (h264e_debug & H264E_DBG_DPB)
		h264e_dpb_dump_frms(dpb);

	h264e_dbg_dpb("leave %p\n", dpb);

	return VC_OK;
}

/*
 * Check and update DPB status after encoding current frame
 * Manages reference frame lifecycle: non-ref frames are freed, ref frames are added
 * Implements sliding window for short-term references when DPB full
 */
void h264e_dpb_check(struct h264e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb)
{
	struct frm_buf_s *curr = dpb->curr;
	struct frm_buf_s *refr = dpb->refr;
	int used_size = 0;
	int i;

	h264e_dbg_dpb("enter %p\n", dpb);

	h264e_dbg_dpb("frm %d refr -> frm %d ready\n",
		      curr->seq_idx, refr->seq_idx);

	/* ========== Step 1: Handle non-reference frames ========== */
	if (curr->status.is_non_ref) {
		/* Non-reference frames are discarded immediately after encoding */
		dbp_buf_mgr_reset_frm(curr);
	} else {
		/* ========== Step 2: Insert reference frame into DPB ========== */
		/* Implement sliding window: manage reference frame buffers */
		int used_size = dpb->used_size;
		int dpb_size = dpb->dpb_size;

		h264e_dbg_dpb("frm %d %s insert dpb used %d max %d\n",
			      curr->seq_idx, curr->status.is_lt_ref ? "lt" : "st",
			      used_size, dpb_size);

		used_size++;

		/* ========== Step 3: Handle long-term reference replacement ========== */
		/* Long-term references with same index replace existing long-term ref */
		if (curr->status.is_lt_ref) {
			int lt_idx = curr->lt_idx;

			dpb->lt_size++;

			/* Find and replace existing long-term reference with same index */
			for (i = 0; i < dpb->total_cnt; i++) {
				struct frm_buf_s *tmp = &dpb->frm_mgr.frm_bufs[i];

				if (tmp == curr)
					continue;

				if (!tmp->use_flag)
					continue;

				if (!tmp->status.valid)
					continue;

				vc_assert(!tmp->status.is_non_ref);

				if (!tmp->status.is_lt_ref)
					continue;

				if (tmp->lt_idx == lt_idx) {
					dbp_buf_mgr_reset_frm(tmp);
					h264e_dbg_dpb("frm %d lt_idx %d replace %d\n",
						      curr->seq_idx, curr->lt_idx, tmp->slot_index);
					dpb->lt_size--;
					used_size--;
				}
			}
		} else
			dpb->st_size++;

		/* ========== Step 4: Apply sliding window when DPB exceeds capacity ========== */
		/* Remove short-term references with smallest POC until within capacity */
		if (used_size > dpb_size) {
			vc_assert(dpb->lt_size <= dpb_size);

			while (used_size > dpb_size) {
				int small_poc = 0x7fffffff;
				struct frm_buf_s *unref = NULL;

				h264e_dbg_dpb("sliding window vdpb proc: st %d lt %d max %d\n",
					      dpb->st_size, dpb->lt_size, dpb_size);

				/* Find short-term reference with smallest POC */
				for (i = 0; i < dpb->total_cnt; i++) {
					struct frm_buf_s *tmp = &dpb->frm_mgr.frm_bufs[i];

					h264e_dbg_dpb("frm %d num %d poc %d\n",
						      tmp->seq_idx, tmp->frm_num, tmp->poc);

					if (!tmp->use_flag)
						continue;

					if (!tmp->status.valid)
						continue;

					vc_assert(!tmp->status.is_non_ref);

					/* Skip long-term references (must be explicitly removed via MMCO) */
					if (tmp->status.is_lt_ref)
						continue;

					if (tmp->poc < small_poc) {
						unref = tmp;
						small_poc = tmp->poc;

						h264e_dbg_dpb("frm %d update smallest poc to %d\n",
							      tmp->seq_idx, tmp->poc);
					}
				}

				/* Remove the short-term reference with smallest POC */
				if (unref) {
					h264e_dbg_dpb("removing frm %d poc %d\n",
						      unref->seq_idx, unref->poc);

					dbp_buf_mgr_reset_frm(unref);
					dpb->st_size--;
					vc_assert(dpb->st_size >= 0);
					used_size--;
				} else
					break;
			}
		}

		/* Update DPB usage counter and verify it doesn't exceed capacity */
		dpb->used_size = used_size;
		if (used_size > dpb_size) {
			vc_err_f("error found used_size %d > dpb_size %d\n", used_size, dpb_size);
			vc_assert(used_size <= dpb_size);
		}
	}

	h264e_dbg_dpb("curr %d done used_size %d\n", curr->seq_idx, dpb->used_size);

	/* ========== Step 5: Verify final DPB state matches VDPB final list ========== */
	for (i = 0; i < MAX_DPB_REFS; i++) {
		dpb->map[i] = find_vdpb_frame(dpb->frm_mgr.frm_bufs,
			dpb->total_cnt, &vdpb->final[i]);
		if (dpb->map[i])
			used_size++;
	}

	h264e_dbg_dpb("curr %d vdpb final used_size %d vs %d\n",
		      curr->seq_idx, used_size, dpb->used_size);
	vc_assert(dpb->used_size == used_size);

	h264e_dbg_dpb("leave %p\n", dpb);
}
