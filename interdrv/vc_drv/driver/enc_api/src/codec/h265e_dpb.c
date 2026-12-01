//SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "vc_enc_ref.h"
#include "vc_rc_cfg.h"
#include "h265e_codec.h"
#include "vc_log.h"
#include "vc_mem.h"
#include "vc_common.h"

/* Set Reference Picture List (RPL) modification for reordering reference pictures
 * RPL modification enables decoder to reorder reference pictures in the reference list
 * Used to place the most important reference (specified by delta_poc) at first position
 */
static void h265e_dpb_set_rpl_modification(struct H265eRpsList *rps_list,
			    struct ref_picture_set_s *rps, unsigned int delta_poc)
{
	unsigned int i;
	unsigned int ref_idx = -1;
	struct rpl_modification_s *rpl_modification = rps_list->rpl_modification;

	h265e_dbg_func("enter\n");
	rpl_modification->rpl_modification_flag_l0 = 0;  /* L0 (uni-directional) list modification: disabled */
	rpl_modification->rpl_modification_flag_l1 = 0;  /* L1 (bi-directional) list modification: disabled */

	/* Initialize reference indices for both lists */
	for (i = 0; i < REF_PIC_LIST_NUM_IDX; i++) {
		rpl_modification->ref_pic_set_idx_l0[i] = 0;
		rpl_modification->ref_pic_set_idx_l0[i] = 0;
	}

	rpl_modification->rpl_modification_flag_l0 = 0;

	/* Find matching reference picture with specified delta_poc and reorder if needed */
	if (rps->num_of_pictures > 1) {
		for (i = 0; i < rps->num_of_pictures; i++) {
			h265e_dbg_dpb("rps->delta_poc[%d] = %d", i,
				      rps->delta_poc[i]);
			if (rps->delta_poc[i] == delta_poc) {
				ref_idx = i;
				h265e_dbg_dpb("get ref ref_idx %d", ref_idx);
				break;
			}
		}
		if (-1 == ref_idx) {
			vc_err("Did not find the right reference picture");
			return;
		} else if (ref_idx != 0) {
			/* Move matched reference to first position in reordered list */
			rpl_modification->rpl_modification_flag_l0 = 1;
			rpl_modification->ref_pic_set_idx_l0[0] = ref_idx;
			for (i = 1; i < rps->num_of_pictures - 1; i++) {
				if (i != ref_idx)
					rpl_modification->ref_pic_set_idx_l0[i] = i;
			}
			rpl_modification->ref_pic_set_idx_l0[ref_idx] = 0;
		}
	}
	rpl_modification->rpl_modification_flag_l1 = 0;
	h265e_dbg_func("leave\n");
}

/* Get a new frame buffer from DPB for current encoding frame
 * Allocates a frame slot and initializes sequence/GOP indices for tracking
 */
enum vc_ret_e h265e_dpb_get_new(struct h265e_dpb_s *dpb, int frm_cnt, int poc)
{
	struct dpb_buf_mgr_s *frm_mgr = &dpb->frm_mgr;

	h265e_dbg_func("enter\n");
	if (dpb == NULL)
		return VC_NOK;

	dpb->cur_frm = dpb_mgr_get(frm_mgr, frm_cnt, poc);  /* Allocate frame buffer */
	if (!dpb->cur_frm) {
		vc_err("get new frm buf fail\n");
		return VC_NOK;
	}

	vc_assert(dpb->cur_frm->slot_index >= 0);
	vc_assert(dpb->cur_frm->slot_index < frm_mgr->max_frm_num);

	dpb->cur_frm->seq_idx = dpb->seq_idx++;  /* Global sequence index */
	dpb->cur_frm->gop_idx = dpb->gop_idx++;  /* GOP order index */

	h265e_dbg_func("leave\n");

	return VC_OK;
}

/* Initialize DPB (Decoded Picture Buffer) with specified size
 * DPB manages all reference frames used for inter-frame prediction
 * Stores reference picture set info and frame buffer manager for tracking active pictures
 */
enum vc_ret_e h265e_dpb_init(struct h265e_dpb_s *dpb, int dpb_size)
{
	enum vc_ret_e ret = VC_OK;
	struct h265e_dpb_s *p = dpb;
	struct H265eRpsList *rps_list = NULL;

	h265e_dbg_func("enter\n");
	if (dpb == NULL) {
		vc_err_f("invalid parameter %p\n", dpb);
		return VC_ERR_VALUE;
	}
	p->last_idr_poc = 0;      /* Last IDR (Instantaneous Decoder Refresh) POC */
	p->poc_cra = 0;           /* CRA (Clean Random Access) picture POC */
	p->max_ref_l0 = 1;        /* Max L0 reference pictures (uni-directional) */
	p->max_ref_l1 = 0;        /* Max L1 reference pictures (bi-directional) */

	rps_list = &p->rps_list;
	rps_list->lt_num = 0;     /* Long-term reference count */
	rps_list->st_num = 0;     /* Short-term reference count */

	osal_memset(rps_list->poc, 0, sizeof(rps_list->poc));
	if (!rps_list->rpl_modification)
		rps_list->rpl_modification = vc_calloc(struct rpl_modification_s, 1);

	if (rps_list->rpl_modification == NULL)
		return VC_ERR_MALLOC;

	if (p->init_done && p->frm_mgr.max_frm_num != dpb_size) {
		dpb_buf_mgr_deinit(&p->frm_mgr);
		p->init_done = 0;
	}
	if (!p->init_done) {
		ret = dpb_buf_mgr_init(&p->frm_mgr, dpb_size);
		if (ret)
			return ret;
		p->init_done = 1;
	}

	h265e_dbg_func("leave\n");
	return ret;
}

/* Setup DPB with configuration parameters from encoding config
 * Initializes DPB size based on reference configuration (DPB size + 1 for current)
 */
enum vc_ret_e h265e_dpb_setup(struct h265e_dpb_s *dpb, struct vc_enc_set_cfg_s *cfg)
{
	enum vc_ret_e ret = VC_OK;
	struct EncRefInfo *info = enc_ref_cfg_get_dpb_info(cfg->ref_cfg);

	h265e_dbg_func("enter\n");
	/* NOTE: new configuration requires clearing DPB first */
	h265e_dpb_init(dpb, info->dpb_size + 1);
	h265e_dbg_func("leave\n");

	return ret;
}

/* Deinitialize and cleanup DPB resources
 * Frees frame buffer manager and RPL modification allocation
 */
enum vc_ret_e h265e_dpb_deinit(struct h265e_dpb_s *dpb)
{
	if (dpb == NULL)
		return VC_OK;

	h265e_dbg_func("enter\n");
	dpb_buf_mgr_deinit(&dpb->frm_mgr);
	VC_FREE(dpb->rps_list.rpl_modification);
	h265e_dbg_func("leave\n");
	return VC_OK;
}

/* Get the least significant bits (LSB) of POC within a wrap-around range
 * POC wraps around at maxLSB, this extracts the LSB portion (handles negative POC)
 */
static inline int getLSB(int poc, int maxLSB)
{
	if (poc >= 0)
		return poc % maxLSB;
	else
		return (maxLSB - ((-poc) % maxLSB)) % maxLSB;
}

/* Sort RPS delta POC values: negative POCs ascending, then positive POCs ascending
 * Negative POCs first (references before current), then positive (after current)
 * Negative values are flipped so largest magnitude comes first (closest to current)
 */
static void sort_delta_poc(struct ref_picture_set_s *rps)
{
	/* First pass: sort all by increasing delta_poc (smallest first) */
	unsigned int j;
	int k;
	unsigned int numNegPics = 0;

	for (j = 1; j < rps->num_of_pictures; j++) {
		unsigned int deltaPOC = rps->delta_poc[j];
		unsigned int used = rps->used[j];
		unsigned int refed = rps->refed[j];

		for (k = j - 1; k >= 0; k--) {
			int temp = rps->delta_poc[k];

			if (deltaPOC < temp) {
				rps->delta_poc[k + 1] = temp;
				rps->used[k + 1] = rps->used[k];
				rps->refed[k + 1] = rps->refed[k];
				rps->delta_poc[k] = deltaPOC;
				rps->used[k] = used;
				rps->refed[k] = refed;
			}
		}
	}

	/* Second pass: reverse negative POC order (put most recent ref first among negatives) */
	numNegPics = rps->num_negative_pics;
	for (j = 0, k = numNegPics - 1; j < numNegPics >> 1; j++, k--) {
		unsigned int deltaPOC = rps->delta_poc[j];
		unsigned int used = rps->used[j];
		unsigned int refed = rps->refed[j];

		rps->delta_poc[j] = rps->delta_poc[k];
		rps->used[j] = rps->used[k];
		rps->refed[j] = rps->refed[k];
		rps->delta_poc[k] = deltaPOC;
		rps->used[k] = used;
		rps->refed[k] = refed;
	}
}

/* Apply Reference Picture Set (RPS) to mark which frames are used by current picture
 * Marks each frame in DPB as used (for prediction) or unused based on RPS delta_poc matches
 * Handles both short-term (POC delta) and long-term (absolute POC) reference pictures
 */
static void h265e_dpb_apply_rps(struct h265e_dpb_s *dpb, struct ref_picture_set_s *rps,
			 int curPoc)
{
	struct frm_buf_s *frm = NULL;
	unsigned int i;
	unsigned int index = 0;
	struct frm_buf_s *frm_lists = dpb->frm_mgr.frm_bufs;

	h265e_dbg_func("enter\n");
	for (index = 0; index < dpb->frm_mgr.max_frm_num; index++) {
		frm = &frm_lists[index];
		if (!frm->use_flag)
			continue;

		for (i = 0; i < rps->num_positive_pics + rps->num_negative_pics; i++) {
			h265e_dbg_dpb("frm->poc %d,curPoc %d dealt %d",
			 frm->poc, curPoc, rps->delta_poc[i]);
			if (!frm->is_long_term && frm->poc ==
			    curPoc + rps->delta_poc[i]) {
				frm->used_by_cur = (rps->used[i] == 1);
				frm->is_long_term = 0;
			}
		}

		for (; i < rps->num_of_pictures; i++) {
			h265e_dbg_dpb("rps->check_lt_msb[i] = %d frm->poc %d rps->real_poc[i] %d\n",
					 rps->check_lt_msb[i], frm->poc, rps->real_poc[i]);
			if (rps->check_lt_msb[i] == 0) {
				if (frm->is_long_term
				    && (frm->poc ==
					rps->real_poc[i])) {
					frm->used_by_cur =
						(rps->used[i] == 1);
				}
			} else {
				h265e_dbg_dpb("frm->is_long_term = %d frm->poc %d rps->real_poc[i] %d\n",
					 frm->is_long_term, frm->poc, rps->real_poc[i]);
				if (frm->is_long_term
				    && (frm->poc ==
					rps->real_poc[i])) {
					frm->used_by_cur =
						(rps->used[i] == 1);
				}
			}
		}
	}
	h265e_dbg_func("leave\n");
}

/* Manage decoded picture buffer refresh: clear or mark pictures as reference
 * IDR/BLA pictures clear all previous references (new access point)
 * CRA pictures trigger delayed clearing after rendering current frame
 */
static void h265e_dpb_dec_refresh_marking(struct h265e_dpb_s *dpb, unsigned int poc_cur,
				   enum NalUnitType nal_type)
{
	unsigned int index = 0;

	h265e_dbg_func("enter\n");

	if (nal_type == NAL_UNIT_CODED_SLICE_BLA_W_LP ||
		nal_type == NAL_UNIT_CODED_SLICE_BLA_W_RADL ||
		nal_type == NAL_UNIT_CODED_SLICE_BLA_N_LP ||
	    nal_type == NAL_UNIT_CODED_SLICE_IDR_W_RADL ||
		nal_type == NAL_UNIT_CODED_SLICE_IDR_N_LP) {
		struct frm_buf_s *frm_lists = dpb->frm_mgr.frm_bufs;

		for (index = 0; index < dpb->frm_mgr.max_frm_num; index++) {
			struct frm_buf_s *frm = &frm_lists[index];

			if (frm->use_flag && (frm->poc != poc_cur)) {
				if (frm->poc < poc_cur)
					dbp_buf_mgr_reset_frm(frm);
			}
		}

		if (nal_type == NAL_UNIT_CODED_SLICE_BLA_W_LP
		    || nal_type == NAL_UNIT_CODED_SLICE_BLA_W_RADL
		    || nal_type == NAL_UNIT_CODED_SLICE_BLA_N_LP)
			dpb->poc_cra = poc_cur;
	} else {
		if (dpb->refresh_pending == 1 && poc_cur > dpb->poc_cra) {
			struct frm_buf_s *frm_lists = &dpb->frm_mgr.frm_bufs[0];

			for (index = 0; index < dpb->frm_mgr.max_frm_num; index++) {
				struct frm_buf_s *frm = &frm_lists[index];

				if (frm->use_flag && frm->poc != poc_cur
				    && frm->poc != dpb->poc_cra) {
					dbp_buf_mgr_reset_frm(frm);
				}
			}
			dpb->refresh_pending = 0;
		}
		if (nal_type == NAL_UNIT_CODED_SLICE_CRA) {
			dpb->refresh_pending = 1;
			dpb->poc_cra = poc_cur;
		}
	}
	h265e_dbg_func("leave\n");
}

/* Arrange long-term reference pictures (LTRP) in RPS with proper POC/MSB handling
 * Long-term references use POC LSB (least significant bits) + MSB (most significant bits)
 * for identifying pictures across multiple coded picture buffer wraparounds
 */
static void h265e_dpb_arrange_lt_rps(struct h265e_dpb_s *dpb, struct h265e_slice_s *slice)
{
	struct ref_picture_set_s *rps = slice->rps;
	unsigned int temp_array[MAX_NUM_REF_PICS];
	int offset = rps->num_negative_pics + rps->num_positive_pics;
	int i, j, ctr = 0;
	unsigned int max_pic_order_cnt_lsb = 1 << slice->sps->bits_for_poc;  /* POC wraparound range */
	unsigned int num_long_pics;
	unsigned int curr_msb = 0, curr_lsb = 0;
	/* Arrays for long-term picture info: POC, LSB, MSB, and indices */
	unsigned int long_term_pics_poc[MAX_NUM_REF_PICS], long_term_pics_lsb[MAX_NUM_REF_PICS],
	       indices[MAX_NUM_REF_PICS];
	unsigned int long_term_pics_real_poc[MAX_NUM_REF_PICS];
	unsigned int long_term_pics_msb[MAX_NUM_REF_PICS];
	unsigned int msb_present_flag[MAX_NUM_REF_PICS];
	(void)dpb;

	h265e_dbg_func("enter\n");
	if (!rps->num_long_term_pics)
		return;

	osal_memset(long_term_pics_poc, 0, sizeof(long_term_pics_poc));
	osal_memset(long_term_pics_lsb, 0, sizeof(long_term_pics_lsb));
	osal_memset(long_term_pics_msb, 0, sizeof(long_term_pics_msb));
	osal_memset(long_term_pics_real_poc, 0, sizeof(long_term_pics_real_poc));
	osal_memset(indices, 0, sizeof(indices));
	osal_memset(msb_present_flag, 0, sizeof(msb_present_flag));

	for (i = rps->num_of_pictures - 1; i >= offset; i--, ctr++) {
		long_term_pics_poc[ctr] = rps->poc[i];	/* LTRP POC */
		long_term_pics_real_poc[ctr] = rps->real_poc[i];
		long_term_pics_lsb[ctr] = getLSB(long_term_pics_poc[ctr], max_pic_order_cnt_lsb);
		indices[ctr] = i;
		long_term_pics_msb[ctr] =
			long_term_pics_poc[ctr] - long_term_pics_lsb[ctr];
	}

	num_long_pics = rps->num_long_term_pics;
	vc_assert(ctr == num_long_pics);

	for (i = 0; i < num_long_pics; i++) {
		for (j = 0; j < num_long_pics - 1; j++) {
			if (long_term_pics_msb[j] < long_term_pics_msb[j + 1]) {
				VC_SWAP(unsigned int, long_term_pics_poc[j],
					 long_term_pics_poc[j + 1]);
				VC_SWAP(unsigned int, long_term_pics_real_poc[j],
					 long_term_pics_real_poc[j + 1]);
				VC_SWAP(unsigned int, long_term_pics_lsb[j],
					 long_term_pics_lsb[j + 1]);
				VC_SWAP(unsigned int, long_term_pics_msb[j],
					 long_term_pics_msb[j + 1]);
				VC_SWAP(unsigned int, indices[j], indices[j + 1]);
			}
		}
	}
	for (i = 0; i < num_long_pics; i++) {
		if (slice->gop_idx / max_pic_order_cnt_lsb > 0)
			msb_present_flag[i] = 1;
	}
	osal_memset(temp_array, 0, sizeof(temp_array));
	for (i = 0; i < num_long_pics; i++)
		temp_array[i] = rps->used[indices[i]] ? 1 : 0;

	ctr = 0;
	curr_lsb = getLSB(slice->gop_idx, max_pic_order_cnt_lsb);
	curr_msb = slice->gop_idx - curr_lsb;

	for (i = rps->num_of_pictures - 1; i >= offset; i--, ctr++) {
		rps->poc[i] = long_term_pics_poc[ctr];
		rps->delta_poc[i] = -slice->poc + long_term_pics_real_poc[ctr];

		rps->used[i] = temp_array[ctr];
		rps->poc_lsblt[i] = long_term_pics_lsb[ctr];
		rps->delta_poc_msb_cycle_lt[i] =
			(curr_msb -
			 (long_term_pics_poc[ctr] -
			  long_term_pics_lsb[ctr])) / max_pic_order_cnt_lsb;
		rps->delta_poc_msb_present_flag[i] = msb_present_flag[ctr];

		vc_assert(rps->delta_poc_msb_cycle_lt[i] >= 0);	/* Non-negative value */
	}

	for (i = rps->num_of_pictures - 1, ctr = 1; i >= offset; i--, ctr++) {
		for (j = rps->num_of_pictures - 1 - ctr; j >= offset; j--) {
			vc_assert(rps->real_poc[i] != rps->real_poc[j]);
		}
	}
	h265e_dbg_func("leave\n");
}

static struct frm_buf_s *h265e_find_frm_in_dpb(struct frm_buf_s *frms, unsigned int cnt,
					   union enc_frm_status_s *frm)
{
	unsigned int seq_idx = frm->seq_idx;
	unsigned int i;

	if (!frm->valid)
		return NULL;

	h265e_dbg_dpb("frm %d start finding slot\n", frm->seq_idx);
	for (i = 0; i < cnt; i++) {
		union enc_frm_status_s *p = NULL;

		if (!frms[i].use_flag)
			continue;

		p = &frms[i].status;
		if (p->valid && p->seq_idx == seq_idx) {
			h265e_dbg_dpb("frm %d match slot %d valid %d\n",
				      p->seq_idx, i, p->valid);
			return &frms[i];
		}
	}
	vc_err_f("can not find match frm %d\n", seq_idx);
	return NULL;
}

static struct frm_buf_s *h265e_find_vdpb_frame(struct frm_buf_s *frms, unsigned int cnt,
					  union enc_frm_status_s *frm_st)
{
	unsigned int seq_idx = frm_st->seq_idx;
	unsigned int i;

	if (!frm_st->valid)
		return NULL;

	h265e_dbg_dpb("frm %d start finding slot\n", frm_st->seq_idx);
	for (i = 0; i < cnt; i++) {
		union enc_frm_status_s *p = NULL;

		if (!frms[i].use_flag)
			continue;

		p = &frms[i].status;

		if (p->valid && p->seq_idx == seq_idx) {
			h265e_dbg_dpb("frm %d match slot %d valid %d\n",
				      p->seq_idx, i, p->valid);
			vc_assert(p->is_non_ref == frm_st->is_non_ref);
			vc_assert(p->is_lt_ref == frm_st->is_lt_ref);
			vc_assert(p->lt_idx == frm_st->lt_idx);
			vc_assert(p->temporal_id == frm_st->temporal_id);
			return &frms[i];
		}
	}
	vc_err_f("can not find match frm %d\n", seq_idx);
	return NULL;
}

static enum vc_ret_e h265e_dpb_check_frm(struct frm_buf_s *frm, unsigned int cnt,
				     union enc_frm_status_s *frm_st)
{
	union enc_frm_status_s *p = &frm->status;
	unsigned int seq_idx, i;
	enum vc_ret_e ret = VC_NOK;

	h265e_dbg_func("enter\n");
	seq_idx = p->seq_idx;
	/* Check if frame's sequence index matches any in final reference list */
	for (i = 0; i < cnt; i++) {
		if (!frm_st[i].valid)
			continue;

		if (frm_st[i].seq_idx == seq_idx)
			ret = VC_OK;
	}

	h265e_dbg_func("leave\n");
	return ret;
}

/* Convert Virtual DPB (VDPB) status to Reference Picture Set (RPS)
 * Maps frame reference information from encoder state to bitstream representation
 * Separates short-term and long-term references, sorts by POC, and applies RPS rules
 */
static enum vc_ret_e h265e_dpb_vdpb2rps(struct h265e_dpb_s *dpb,
	unsigned int curPoc, struct h265e_slice_s *slice,
	struct enc_vdpb_stat_s *vdpb)
{
	unsigned int i;
	unsigned int st_size = 0;
	unsigned int lt_size = 0;
	unsigned int long_term_ref_pic_poc[ENC_MAX_LT_REF_NUM];
	unsigned int long_term_ref_pic_real_poc[ENC_MAX_LT_REF_NUM];
	unsigned int long_term_dealt_poc[ENC_MAX_LT_REF_NUM];
	unsigned int is_msb_valid[ENC_MAX_LT_REF_NUM];
	unsigned int is_short_term_valid[MAX_NUM_REF_PICS];
	struct H265eRpsList *rps_list = &dpb->rps_list;
	struct ref_picture_set_s *rps = (struct ref_picture_set_s *) &slice->local_rps;
	unsigned int idx_rps;
	struct frm_buf_s *p = NULL;
	unsigned int ref_dealt_poc = 0;

	h265e_dbg_func("enter\n");

	osal_memset(is_short_term_valid, 1, sizeof(unsigned int) * MAX_NUM_REF_PICS);
	osal_memset(rps, 0, sizeof(struct ref_picture_set_s));
	for (idx_rps = 0; idx_rps < 16; idx_rps++) {
		rps->delta_poc[idx_rps] = 0;
		rps->used[idx_rps] = 0;
		rps->refed[idx_rps] = 0;
	}

	osal_memset(rps->delta_poc, 0, MAX_NUM_REF_PICS * sizeof(int));

	if (vdpb->curr.is_lt_ref)
		vc_assert(slice->sps->long_term_ref_pics_present_flag);

	idx_rps = 0;
	for (i = 0; i < MAX_DPB_REFS; i++) {
		union enc_frm_status_s *frm_st = &vdpb->init[i];

		if (!frm_st->valid)
			continue;

		vc_assert(!frm_st->is_non_ref);

		h265e_dbg_dpb("idx %d frm %d valid %d is_non_ref %d lt_ref %d\n", i,
			frm_st->seq_idx, frm_st->valid,
			frm_st->is_non_ref, frm_st->is_lt_ref);

		p = h265e_find_vdpb_frame(dpb->frm_mgr.frm_bufs, dpb->frm_mgr.max_frm_num, frm_st);
		if (p) {
			if (!frm_st->is_lt_ref) {
				p->status.val = frm_st->val;
				rps->delta_poc[idx_rps] = p->poc - curPoc;
				rps->used[idx_rps] = 1;
				idx_rps++;
				st_size++;
				h265e_dbg_dpb
				("found st %d st_size %d %p deat_poc %d\n",
				 i, st_size, frm_st,
				 rps->delta_poc[idx_rps - 1]);
			} else {
				p->status.val = frm_st->val;
				long_term_ref_pic_poc[lt_size] = p->gop_idx;
				long_term_ref_pic_real_poc[lt_size] = p->poc;
				long_term_dealt_poc[lt_size] = p->poc - curPoc;
				is_msb_valid[lt_size] =
					p->gop_idx >=
					(unsigned int) (1 << slice->sps->bits_for_poc);
				h265e_dbg_dpb
				("found lt %d lt_size %d %p dealt poc %d\n",
				 i, lt_size, frm_st,
				 long_term_dealt_poc[lt_size]);
				lt_size++;
			}
		}
	}
	sort_delta_poc(rps);
	p = NULL;
	if (slice->slice_type == I_SLICE) {
		rps->inter_rps_prediction = 0;
		rps->num_long_term_pics = 0;
		rps->num_negative_pics = 0;
		rps->num_positive_pics = 0;
		rps->num_of_pictures = 0;
	} else {
		p = h265e_find_vdpb_frame(dpb->frm_mgr.frm_bufs,
			dpb->frm_mgr.max_frm_num, &vdpb->refr);
		if (p == NULL) {
			vc_err("ref frame no found in refer index %d",
				vdpb->refr.seq_idx);
			return VC_NOK;
		}

		if (vdpb->refr.is_intra) /* ref is i frame disable tmvp */
			slice->enable_tmvp_flag = 0;

		ref_dealt_poc = p->poc - curPoc;
		for (i = 0; i < st_size; i++)
			rps->refed[i] = (rps->delta_poc[i] == ref_dealt_poc);
	}

	if (lt_size > 0) {
		for (i = 0; i < lt_size; i++) {
			h265e_dbg_dpb("numLongTermref_pic %d nShortTerm %d", lt_size, st_size);

			rps->poc[i + st_size] = long_term_ref_pic_poc[i];
			rps->real_poc[i + st_size] = long_term_ref_pic_real_poc[i];
			rps->used[i + st_size] = 1;
			if (p && ref_dealt_poc == long_term_dealt_poc[i]) {//todo may be check
				rps->refed[i + st_size] = 1;
			}

			rps->delta_poc[i + st_size] = long_term_dealt_poc[i];
			rps->check_lt_msb[i + st_size] = is_msb_valid[i];
		}
	}

	rps->num_negative_pics = st_size;
	rps->num_positive_pics = 0;
	rps->num_long_term_pics = lt_size;
	rps->num_of_pictures = st_size + lt_size;
	slice->rps = rps;
	h265e_dpb_apply_rps(dpb, slice->rps, curPoc);
	h265e_dpb_arrange_lt_rps(dpb, slice);
	h265e_dpb_set_rpl_modification(rps_list, rps, ref_dealt_poc);
	osal_memcpy(&slice->rpl_modification, rps_list->rpl_modification,
	       sizeof(struct rpl_modification_s));
	h265e_dbg_func("leave\n");
	return VC_OK;
}

/* Check DPB state for rollback: rebuild if codec has reset internal state
 * Handles CPS (Coded Picture Buffer) recovery when encoder state changes occur
 * Updates DPB indices and ref flags if rollback is detected
 */
void h265e_dpb_check_roll_back(struct h265e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb)
{
	union enc_frm_status_s *curr = &vdpb->curr;
	unsigned int index = 0, i = 0;
	struct frm_buf_s *p = NULL;
	unsigned int need_rebuild = 0;
	unsigned int max_gop_id = 0, max_poc = 0;
	struct frm_buf_s *frm = NULL;

	if (!dpb || !vdpb)
		return;

	if (curr->is_idr) {
		for (index = 0; index < dpb->frm_mgr.max_frm_num; index++) {
			frm = &dpb->frm_mgr.frm_bufs[index];
			dbp_buf_mgr_reset_frm(frm);
		}
		return;
	}

	for (i = 0; i < MAX_DPB_REFS; i++) {
		union enc_frm_status_s *frm_st = &vdpb->init[i];

		if (!frm_st->valid)
			continue;

		vc_assert(!frm_st->is_non_ref);

		h265e_dbg_dpb("idx %d frm %d valid %d is_non_ref %d lt_ref %d\n", i,
			frm_st->seq_idx, frm_st->valid,
			frm_st->is_non_ref, frm_st->is_lt_ref);

		p = h265e_find_frm_in_dpb(dpb->frm_mgr.frm_bufs, dpb->frm_mgr.max_frm_num, frm_st);
		if (!p->use_flag) {
			p->use_flag = ENCODED;
			p->status.val = frm_st->val;
			p->is_ref = 1;
			need_rebuild = 1;
		}
	}

	if (need_rebuild) {
		vc_log("cpb roll back found\n");
		for (index = 0; index < dpb->frm_mgr.max_frm_num; index++) {
			frm = &dpb->frm_mgr.frm_bufs[index];
			if (frm->use_flag) {
				if (max_poc < frm->poc)
					max_poc = frm->poc;
				if (max_gop_id < frm->gop_idx)
					max_gop_id = frm->gop_idx;

			}
		}

		if (dpb->cur_frm->use_flag)
			dbp_buf_mgr_reset_frm(dpb->cur_frm);

		dpb->seq_idx = max_poc;
		dpb->gop_idx = max_gop_id;
	}
}

/* Free unused pictures from DPB based on VDPB reference status
 * Removes non-reference frames and frames not needed for future predictions
 * Keeps only pictures that are in the final reference list for current/future slices
 */
static void h265e_dpb_free_unsed(struct h265e_dpb_s *dpb, struct enc_vdpb_stat_s *vdpb)
{
	int i = 0;
	struct dpb_buf_mgr_s *frm_mgr = &dpb->frm_mgr;

	h265e_dbg_func("enter\n");

	/* Free current frame if marked as non-reference (B frame without reference use) */
	if (vdpb->curr.is_non_ref) {
		struct frm_buf_s *frm = h265e_find_vdpb_frame(frm_mgr->frm_bufs,
			frm_mgr->max_frm_num, &vdpb->curr);

		if (frm) {
			h265e_dbg_dpb("free curr unreference buf poc %d", frm->poc);
			dbp_buf_mgr_reset_frm(frm);
		}
	}

	for (i = 0; i < frm_mgr->max_frm_num; i++) {
		struct frm_buf_s *frm = &dpb->frm_mgr.frm_bufs[i];

		if (!frm->use_flag)
			continue;
		if (h265e_dpb_check_frm(frm, MAX_DPB_REFS, &vdpb->final[0])) {
			h265e_dbg_dpb("dpb final unreference buf poc %d",
				      frm->poc);
			dbp_buf_mgr_reset_frm(frm);
		}
	}

	h265e_dbg_func("leave\n");
}

static struct frm_buf_s *get_ref_pic(struct frm_buf_s *frame_list, int poc, int max_cnt)
{
	int index = 0;
	struct frm_buf_s *frame = NULL;

	h265e_dbg_func("enter\n");
	for (index = 0; index < max_cnt; index++) {
		frame = &frame_list[index];
		if (frame->use_flag && frame->poc == poc)
			break;
	}
	h265e_dbg_func("leave\n");
	return frame;
}

static struct frm_buf_s *get_lt_ref_pic(struct frm_buf_s *frame_list, struct h265e_slice_s *slice,
			      int poc, unsigned int pocHasMsb)
{
	int index = 0;
	struct frm_buf_s *frame = NULL;
	struct frm_buf_s *stPic = &frame_list[slice->dpb->frm_mgr.max_frm_num - 1];
	int pocCycle = 1 << slice->sps->bits_for_poc;

	h265e_dbg_func("enter\n");
	if (!pocHasMsb)
		poc = poc % pocCycle;
	for (index = slice->dpb->frm_mgr.max_frm_num - 1; index >= 0; index--) {
		frame = &frame_list[index];
		if (frame->use_flag && frame->poc != slice->poc
		    && frame->is_ref) {
			int picPoc = frame->poc;

			if (!pocHasMsb)
				picPoc = picPoc % pocCycle;
			if (poc == picPoc) {
				if (frame->is_long_term)
					return frame;

				stPic = frame;
			}
		}
	}
	h265e_dbg_func("leave\n");
	return stPic;
}

/* Set reference lists (L0 and L1) for inter prediction in slice
 * Builds ordered reference picture lists from RPS: short-term current (STCURR0/1) and long-term (LTCURR)
 * L0 list: STCURR0 + STCURR1 + LTCURR; L1 list: STCURR1 + STCURR0 + LTCURR (for B slices)
 * Applies optional RPL modification to reorder references for better prediction
 */
static void h265e_dpb_set_ref_list(struct frm_buf_s *frame_list, struct h265e_slice_s *slice)
{
	struct ref_picture_set_s *rps = slice->rps;
	struct frm_buf_s *ref_pic = NULL;
	/* Reference picture sets: short-term current 0/1 (before/after POC), long-term current */
	struct frm_buf_s *ref_pic_set_st_curr0[MAX_DPB_REFS];
	struct frm_buf_s *ref_pic_set_st_curr1[MAX_DPB_REFS];
	struct frm_buf_s *ref_pic_set_lt_curr[MAX_DPB_REFS];
	/* Ordered reference lists for prediction */
	struct frm_buf_s *rps_curr_list0[MAX_DPB_REFS + 1];
	struct frm_buf_s *rps_curr_list1[MAX_DPB_REFS + 1];
	int num_poc_total_curr = 0;    /* Total number of reference pictures */
	int num_poc_st_curr0 = 0;      /* Short-term before current POC count */
	int num_poc_st_curr1 = 0;      /* Short-term after current POC count */
	int num_poc_lt_curr = 0;       /* Long-term reference count */
	int i, cIdx = 0, rIdx = 0;
	int max_dpb_size = slice->dpb->frm_mgr.max_frm_num;

	h265e_dbg_func("enter\n");
	if (slice->slice_type == I_SLICE) {
		/* I slice: no references, clear all lists */
		osal_memset(slice->ref_poc_list, 0, sizeof(slice->ref_poc_list));
		osal_memset(slice->num_ref_idx, 0, sizeof(slice->num_ref_idx));
		osal_memset(slice->ref_fb_list, -1, sizeof(slice->ref_fb_list));
		return;
	}
	slice->st_fb_num = 0;
	for (i = 0; i < rps->num_negative_pics; i++) {
		if (rps->used[i]) {
			ref_pic =
				get_ref_pic(frame_list,
					    slice->poc + rps->delta_poc[i], max_dpb_size);
			ref_pic->is_long_term = 0;
			ref_pic_set_st_curr0[num_poc_st_curr0] = ref_pic;
			num_poc_st_curr0++;
			if (slice->dpb->cur_frm->status.temporal_id > ref_pic->status.temporal_id) {
				slice->st_fb_list0[slice->st_fb_num] = ref_pic->slot_index;
				slice->st_fb_num++;
			}
			ref_pic->check_lt_msb = 0;
		}
	}
	for (; i < rps->num_negative_pics + rps->num_positive_pics; i++) {
		if (rps->used[i]) {
			ref_pic =
				get_ref_pic(frame_list,
					    slice->poc + rps->delta_poc[i], max_dpb_size);
			ref_pic->is_long_term = 0;
			ref_pic_set_st_curr1[num_poc_st_curr1] = ref_pic;
			num_poc_st_curr1++;
			ref_pic->check_lt_msb = 0;
		}
	}
	for (i =
		     rps->num_negative_pics + rps->num_positive_pics +
		     rps->num_long_term_pics - 1;
	     i > rps->num_negative_pics + rps->num_positive_pics - 1; i--) {
		if (rps->used[i]) {
			ref_pic =
				get_lt_ref_pic(frame_list, slice, rps->real_poc[i],
					       rps->check_lt_msb[i]);
			ref_pic->is_long_term = 1;
			ref_pic_set_lt_curr[num_poc_lt_curr] = ref_pic;
			num_poc_lt_curr++;
		}
		if (ref_pic == NULL) {
			ref_pic =
				get_lt_ref_pic(frame_list, slice, rps->real_poc[i],
					       rps->check_lt_msb[i]);
		}
		ref_pic->check_lt_msb = rps->check_lt_msb[i];
	}

	num_poc_total_curr = num_poc_st_curr0 + num_poc_st_curr1 + num_poc_lt_curr;
	for (i = 0; i < num_poc_st_curr0; i++, cIdx++)
		rps_curr_list0[cIdx] = ref_pic_set_st_curr0[i];

	for (i = 0; i < num_poc_st_curr1; i++, cIdx++)
		rps_curr_list0[cIdx] = ref_pic_set_st_curr1[i];

	for (i = 0; i < num_poc_lt_curr; i++, cIdx++)
		rps_curr_list0[cIdx] = ref_pic_set_lt_curr[i];

	vc_assert(cIdx == num_poc_total_curr);

	if (slice->slice_type == B_SLICE) {
		cIdx = 0;
		for (i = 0; i < num_poc_st_curr1; i++, cIdx++)
			rps_curr_list1[cIdx] = ref_pic_set_st_curr1[i];

		for (i = 0; i < num_poc_st_curr0; i++, cIdx++)
			rps_curr_list1[cIdx] = ref_pic_set_st_curr0[i];

		for (i = 0; i < num_poc_lt_curr; i++, cIdx++)
			rps_curr_list1[cIdx] = ref_pic_set_lt_curr[i];

		vc_assert(cIdx == num_poc_total_curr);
	}

	osal_memset(slice->is_used_long_term, 0, sizeof(slice->is_used_long_term));

	for (rIdx = 0; rIdx < slice->num_ref_idx[0]; rIdx++) {
		cIdx =
			slice->rpl_modification.rpl_modification_flag_l0 ?
			slice->rpl_modification.ref_pic_set_idx_l0[rIdx] : (unsigned int) rIdx %
			num_poc_total_curr;
		vc_assert(cIdx >= 0 && cIdx < num_poc_total_curr);
		slice->ref_poc_list[0][rIdx] = rps_curr_list0[cIdx]->poc;
		slice->ref_fb_list[0][rIdx] = rps_curr_list0[cIdx]->slot_index;
		slice->is_used_long_term[0][rIdx] = (cIdx >= num_poc_st_curr0 + num_poc_st_curr1);
	}

	if (slice->slice_type != B_SLICE) {
		slice->num_ref_idx[1] = 0;
	} else {
		for (rIdx = 0; rIdx < slice->num_ref_idx[1]; rIdx++) {
			cIdx =
				slice->rpl_modification.rpl_modification_flag_l1 ?
				slice->rpl_modification.ref_pic_set_idx_l1[rIdx] :
				(unsigned int) rIdx % num_poc_total_curr;
			vc_assert(cIdx >= 0 && cIdx < num_poc_total_curr);
			slice->ref_poc_list[1][rIdx] = rps_curr_list1[cIdx]->poc;
			slice->ref_fb_list[1][rIdx] = rps_curr_list1[cIdx]->slot_index;
			slice->is_used_long_term[1][rIdx] =
				(cIdx >= num_poc_st_curr0 + num_poc_st_curr1);
		}
	}
	h265e_dbg_func("leave\n");
}

/* Build reference lists for slice: converts RPS to reference picture lists and frame buffers
 * Core DPB management: marks reference status, handles IDR/CRA refresh, applies RPS to DPB
 * Generates final L0/L1 reference lists for encoder motion search (both POC and frame buffer indices)
 */
enum vc_ret_e h265e_dpb_build_list(struct h265e_dpb_s *dpb,
	struct h265e_slice_s *slice, struct enc_vdpb_stat_s *vdpb)
{
	unsigned int poc_cur = slice->poc;
	unsigned int i;

	h265e_dbg_func("enter\n");

	dpb->cur_frm->status = vdpb->curr;
	if (!vdpb->curr.is_non_ref)
		dpb->cur_frm->is_ref = 1;

	if (vdpb->curr.is_lt_ref)
		dpb->cur_frm->is_long_term = 1;

	if (slice->nal_type == NAL_UNIT_CODED_SLICE_IDR_W_RADL ||
	    slice->nal_type == NAL_UNIT_CODED_SLICE_IDR_N_LP)
		dpb->last_idr_poc = poc_cur;

	h265e_dpb_dec_refresh_marking(dpb, poc_cur, slice->nal_type);

	if (h265e_dpb_vdpb2rps(dpb, poc_cur, slice, vdpb))
		return VC_NOK;

	slice->num_ref_idx[0] = VC_MIN(dpb->max_ref_l0,
					 slice->rps->num_of_pictures);
	slice->num_ref_idx[1] =
		VC_MIN(dpb->max_ref_l1, slice->rps->num_of_pictures);

	h265e_dpb_set_ref_list(dpb->frm_mgr.frm_bufs, slice);
	if ((slice->slice_type == B_SLICE) && (slice->num_ref_idx[0] == 0))
		slice->slice_type = P_SLICE;

	if (slice->slice_type == B_SLICE) {

		unsigned int bLowDelay = 1;
		unsigned int curPOC = slice->poc;
		unsigned int refIdx = 0;

		slice->col_from_l0_flag = 0;
		for (refIdx = 0; refIdx < slice->num_ref_idx[0] && bLowDelay;
		     refIdx++) {
			if (slice->ref_poc_list[0][refIdx] > curPOC)
				bLowDelay = 0;
		}

		for (refIdx = 0; refIdx < slice->num_ref_idx[1] && bLowDelay;
		     refIdx++) {
			if (slice->ref_poc_list[1][refIdx] > curPOC)
				bLowDelay = 0;
		}

	}
	if (slice->slice_type == B_SLICE) {
		if (slice->num_ref_idx[0] == slice->num_ref_idx[1]) {
			for (i = 0; i < slice->num_ref_idx[1]; i++) {
				if (slice->ref_poc_list[1][i] != slice->ref_poc_list[0][i])
					break;
			}
		}
	}
	h265e_dpb_free_unsed(dpb, vdpb);
	h265e_dbg_func("leave\n");
	return VC_OK;
}
