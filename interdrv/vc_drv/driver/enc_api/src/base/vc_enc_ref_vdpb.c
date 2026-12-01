// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "vc_enc_ref_vdpb.h"
#include "vc_enc_ref.h"
#include "vc_mem.h"
#include "vc_log.h"
#include "osal.h"
#include "vc_common.h"

/* DPB storage size limits */
#define MAX_ST_FRM          16   /* max short-term frames */
#define MAX_LT_FRM          16   /* max long-term frames */
#define MAX_TID_FRM         16   /* max temporal layers */
#define MAX_LT_IDX          16   /* max LT indices */
#define MAX_DPB_FRM         ((MAX_ST_FRM) + (MAX_LT_FRM))  /* total DPB size */

/* Debug flags */
#define ENC_REFS_DBG_FUNC       (0x00000001)  /* function entry/exit */
#define ENC_REFS_DBG_FLOW       (0x00000002)  /* control flow */
#define ENC_REFS_DBG_FRM        (0x00000004)  /* frame details */
#define ENC_REFS_DBG_SIZE       (0x00000008)  /* size calculations */

/* Debug logging macros */
#define enc_refs_dbg_func(fmt, ...) \
	_vc_dbg_f(enc_ref_vdpb_debug, ENC_REFS_DBG_FUNC, fmt, ## __VA_ARGS__)
#define enc_refs_dbg_flow(fmt, ...) \
	_vc_dbg_f(enc_ref_vdpb_debug, ENC_REFS_DBG_FLOW, fmt, ## __VA_ARGS__)
#define enc_refs_dbg_frm(fmt, ...) \
	_vc_dbg_f(enc_ref_vdpb_debug, ENC_REFS_DBG_FRM, fmt, ## __VA_ARGS__)
#define enc_refs_dbg_size(fmt, ...) \
	_vc_dbg_f(enc_ref_vdpb_debug, ENC_REFS_DBG_SIZE, fmt, ## __VA_ARGS__)

/* State change flags */
#define ENC_REFS_REF_CFG_CHANGED    (0x00000001)  /* reference config changed */
#define ENC_REFS_IGOP_CHANGED       (0x00000002)  /* GOP interval changed */

struct RefsCnt {
	int delay;          /* initial delay offset */
	int delay_cnt;      /* current delay countdown */
	int len;            /* generation interval */
	int cnt;            /* current generation counter */
	int idx;            /* generation index */

	int lt_idx;         /* long-term reference index */
	int tid;            /* temporal layer ID */
	enum enc_ref_mode_e ref_mode;  /* reference mode */
	int ref_arg;        /* reference mode argument */
};

struct EncVirtualDpb {
	struct EncRefInfo info;

	/* DPB reference storage: st_slot[0-15], lt_slot[16-31] */
	union enc_frm_status_s dpb_refs[MAX_DPB_FRM];

	/* Reference mode cache (max 32 modes) */
	union enc_frm_status_s mode_refs[MAX_DPB_FRM];

	/* Reference by temporal ID (ST) and LT index (LT) */
	union enc_frm_status_s st_tid_refs[MAX_TID_FRM];
	union enc_frm_status_s lt_idx_refs[MAX_LT_IDX];

	/* Long-term reference generation counters */
	struct RefsCnt lt_cnter[MAX_LT_IDX];

	/* Reference lists for current frame */
	union enc_frm_status_s list0[2];    /* List 0 references */
	union enc_frm_status_s list1[2];    /* List 1 references */
	union enc_frm_status_s dpb_st[2];   /* ST frame buffer */

	/* Runtime tracking */
	int frm_idx;                /* overall frame count */
	int seq_idx;                /* current position in GOP */
	int seq_cnt;                /* GOP counter */
	int st_cfg_pos;             /* current ST config index */
	int st_cfg_repeat_pos;      /* repeat position within config */
};

struct enc_ref_vdpb_impl_s {
	unsigned int changed;               /* state change flags */
	struct enc_ref_cfg_s *ref_cfg;      /* reference configuration */
	struct EncRefFrmUsrCfg usr_cfg;     /* user frame control */
	int igop;                           /* intra GOP interval */

	int hdr_need_update;                /* header update needed flag */

	struct EncVirtualDpb dpb;           /* current DPB state */
	struct EncVirtualDpb dpb_stash;     /* saved DPB state */
};

unsigned int enc_ref_vdpb_debug;

void _dump_frm(union enc_frm_status_s *frm, const char *func, int line)
{
	const char *type;

	if (!frm->valid)
		return;

	type = frm->is_intra ? "intra" : "inter";

	if (frm->is_non_ref) {
		vc_log("%s:%d valid %d frm %d %s tid %d non-ref -> [%x:%d]\n",
			func, line, frm->valid, frm->seq_idx, type,
			frm->temporal_id, frm->ref_mode, frm->ref_arg);
	} else if (frm->is_lt_ref) {
		vc_log("%s:%d valid %d frm %d %s tid %d lt-ref  -> [%x:%d] lt_idx %d\n",
			func, line, frm->valid, frm->seq_idx, type, frm->temporal_id,
			frm->ref_mode, frm->ref_arg, frm->lt_idx);
	} else {
		vc_log("%s:%d valid %d frm %d %s tid %d st-ref  -> [%x:%d]\n",
			func, line, frm->valid, frm->seq_idx, type,
			frm->temporal_id, frm->ref_mode, frm->ref_arg);
	}
}

#define dump_vdpb(vdpb) _dump_vdpb(vdpb, __func__, __LINE__)

void _dump_vdpb(struct EncVirtualDpb *vdpb, const char *func, int line)
{
	struct EncRefInfo *info = &vdpb->info;
	int i;

	vc_log("%s:%d vdpb %p status:\n", func, line, vdpb);
	vc_log("  info: dpb_size=%d max_lt/st=[%d:%d] max_lt_idx=%d max_st_tid=%d\n",
		info->dpb_size, info->max_lt_cnt, info->max_st_cnt,
		info->max_lt_idx, info->max_st_tid);
	vc_log("  gop: lt_gop=%d st_gop=%d\n", info->lt_gop, info->st_gop);
	vc_log("  runtime: frm_idx=%d seq_idx=%d seq_cnt=%d st_cfg=[%d:%d]\n",
		vdpb->frm_idx, vdpb->seq_idx, vdpb->seq_cnt,
		vdpb->st_cfg_pos, vdpb->st_cfg_repeat_pos);

	vc_log("  dpb_refs:\n");
	for (i = 0; i < MAX_DPB_FRM; i++)
		if (vdpb->dpb_refs[i].valid)
			dump_frm(&vdpb->dpb_refs[i]);

	vc_log("  mode_refs:\n");
	for (i = 0; i < MAX_DPB_FRM; i++)
		if (vdpb->mode_refs[i].valid)
			dump_frm(&vdpb->mode_refs[i]);

	vc_log("  st_tid_refs:\n");
	for (i = 0; i < MAX_TID_FRM; i++)
		if (vdpb->st_tid_refs[i].valid)
			dump_frm(&vdpb->st_tid_refs[i]);

	vc_log("  lt_idx_refs:\n");
	for (i = 0; i < MAX_LT_IDX; i++)
		if (vdpb->lt_idx_refs[i].valid)
			dump_frm(&vdpb->lt_idx_refs[i]);
}

enum vc_ret_e enc_ref_vdpb_init(struct enc_ref_vdpb_impl_s **refs)
{
	struct enc_ref_vdpb_impl_s *p = NULL;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_NULL_PTR;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = vc_calloc(struct enc_ref_vdpb_impl_s, 1);
	*refs = p;
	if (p == NULL) {
		vc_err_f("create refs_impl failed\n");
		return VC_ERR_NULL_PTR;
	}

	enc_refs_dbg_func("leave %p\n", p);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_deinit(struct enc_ref_vdpb_impl_s *refs)
{
	struct enc_ref_vdpb_impl_s *p = NULL;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *)refs;
	VC_FREE(p);

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_set_cfg(struct enc_ref_vdpb_impl_s *refs, struct enc_ref_cfg_s *ref_cfg)
{
	struct enc_ref_vdpb_impl_s *p = NULL;
	struct EncVirtualDpb *vdpb = NULL;
	struct enc_ref_cfg_s  *cfg = NULL;
	struct EncRefInfo *info = NULL;

	if (refs == NULL) {
		vc_err_f("invalid input refs %p ref_cfg %p\n", refs, ref_cfg);
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p cfg %p\n", refs, ref_cfg);
	p = (struct enc_ref_vdpb_impl_s *) refs;
	vdpb = &p->dpb;
	cfg = NULL;

	if (ref_cfg == NULL)
		ref_cfg = enc_ref_default();

	cfg = ref_cfg;

	p->ref_cfg = cfg;
	p->changed |= ENC_REFS_REF_CFG_CHANGED;
	p->hdr_need_update = 0;

	/* clear vdpb on setup new cfg */
	osal_memset(vdpb, 0, sizeof(*vdpb));
	p->hdr_need_update = 1;

	if (cfg->lt_cfg_cnt) {
		int i;

		vc_assert(cfg->lt_cfg_cnt < MAX_LT_FRM);

		for (i = 0; i < cfg->lt_cfg_cnt; i++) {
			struct RefsCnt *lt_cnt = &vdpb->lt_cnter[i];
			struct EncRefLtFrmCfg *lt_cfg = &cfg->lt_cfg[i];

			lt_cnt->delay = lt_cfg->lt_delay;
			lt_cnt->delay_cnt = lt_cfg->lt_delay;
			lt_cnt->len = lt_cfg->lt_gap;
			lt_cnt->lt_idx = lt_cfg->lt_idx;
			lt_cnt->tid = lt_cfg->temporal_id;
			lt_cnt->ref_mode = lt_cfg->ref_mode;
			lt_cnt->ref_arg = lt_cfg->ref_arg;
		}
	}

	info = &vdpb->info;

	if (info->dpb_size && info->dpb_size < cfg->ref_info.dpb_size)
		p->hdr_need_update = 1;

	osal_memcpy(info, &cfg->ref_info, sizeof(cfg->ref_info));

	enc_refs_dbg_flow("ref_cfg vdpb size: lt %d st %d max lt_idx %d tid %d\n",
					info->max_lt_cnt, info->max_st_cnt, info->max_lt_idx,
					info->max_st_tid);

	enc_refs_dbg_func("leave %p cfg %p\n", refs, ref_cfg);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_get_dpb_info(struct enc_ref_vdpb_impl_s *refs, struct EncRefInfo *info)
{
	struct enc_ref_vdpb_impl_s *p = refs;

	if (NULL == refs || NULL == info) {
		vc_err_f("invalid input refs %p info %p\n", refs, info);
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	osal_memcpy(info, &p->dpb.info, sizeof(*info));

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

static void reset_dpb_refs(struct EncVirtualDpb *vdpb)
{
	unsigned int i;

	/* Clear all reference arrays */
	osal_memset(vdpb->dpb_refs, 0, sizeof(vdpb->dpb_refs));
	osal_memset(vdpb->mode_refs, 0, sizeof(vdpb->mode_refs));
	osal_memset(vdpb->st_tid_refs, 0, sizeof(vdpb->st_tid_refs));
	osal_memset(vdpb->lt_idx_refs, 0, sizeof(vdpb->lt_idx_refs));
	osal_memset(vdpb->list0, 0, sizeof(vdpb->list0));
	osal_memset(vdpb->list1, 0, sizeof(vdpb->list1));
	osal_memset(vdpb->dpb_st, 0, sizeof(vdpb->dpb_st));

	/* Reset runtime state */
	vdpb->seq_idx = 0;
	vdpb->seq_cnt++;
	vdpb->st_cfg_pos = 0;
	vdpb->st_cfg_repeat_pos = 0;

	/* Reset LT counters */
	for (i = 0; i < VC_ARRAY_SIZE(vdpb->lt_cnter); i++) {
		struct RefsCnt *lt_cnt = &vdpb->lt_cnter[i];
		lt_cnt->delay_cnt = lt_cnt->delay;
		lt_cnt->cnt = 0;
		lt_cnt->idx = 0;
	}
}

static void set_st_cfg_to_frm(union enc_frm_status_s *frm, int seq_idx,
			      struct EncRefStFrmCfg *st_cfg)
{
	osal_memset(frm, 0, sizeof(*frm));

	frm->seq_idx = seq_idx;
	frm->valid = 1;
	frm->is_idr = (seq_idx == 0);
	frm->is_intra = frm->is_idr;
	frm->is_non_ref = st_cfg->is_non_ref;
	frm->is_lt_ref = 0;
	frm->temporal_id = st_cfg->temporal_id;
	frm->ref_mode = st_cfg->ref_mode;
	frm->ref_arg = st_cfg->ref_arg;

	if (enc_ref_vdpb_debug & ENC_REFS_DBG_FUNC)
		dump_frm(frm);
}

static void set_lt_cfg_to_frm(union enc_frm_status_s *frm, struct RefsCnt *lt_cfg)
{
	frm->is_non_ref = 0;
	frm->is_lt_ref = 1;
	frm->temporal_id = lt_cfg->tid;
	frm->lt_idx = lt_cfg->lt_idx;

	if (lt_cfg->ref_mode != REF_TO_ST_REF_SETUP) {
		frm->ref_mode = lt_cfg->ref_mode;
		frm->ref_arg = lt_cfg->ref_arg;
	}

	if (enc_ref_vdpb_debug & ENC_REFS_DBG_FRM)
		dump_frm(frm);
}

static union enc_frm_status_s *get_ref_from_vdpb(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm)
{
	enum enc_ref_mode_e ref_mode = frm->ref_mode;
	int ref_arg = frm->ref_arg;
	union enc_frm_status_s *ref = NULL;

	if (frm->is_intra)
		return NULL;

	/* Locate reference by mode and argument */
	switch (ref_mode) {
	case REF_TO_PREV_REF_FRM:
	case REF_TO_PREV_ST_REF:
	case REF_TO_PREV_LT_REF:
	case REF_TO_PREV_INTRA:
		ref = &vdpb->mode_refs[ref_mode];
		break;
	case REF_TO_TEMPORAL_LAYER:
		ref = &vdpb->st_tid_refs[ref_arg];
		break;
	case REF_TO_LT_REF_IDX:
		ref = &vdpb->lt_idx_refs[ref_arg];
		break;
	case REF_TO_ST_PREV_N_REF:
		ref = &vdpb->dpb_refs[ref_arg];
		break;
	case REF_TO_ST_REF_SETUP:
	default:
		vc_err_f("frm %d unsupported ref mode 0x%x\n", frm->seq_idx, ref_mode);
		return NULL;
	}

	if (!ref || !ref->valid) {
		if (ref)
			vc_err_f("frm %d mode %d arg %d -> invalid ref at seq %d\n",
				 frm->seq_idx, ref_mode, ref_arg, ref->seq_idx);
		return NULL;
	}

	enc_refs_dbg_flow("frm %d mode %d arg %d -> seq %d %s\n",
		frm->seq_idx, ref_mode, ref_arg, ref->seq_idx,
		ref->is_lt_ref ? "lt" : "st");

	return ref;
}

static int check_ref_vdpb_pos(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm)
{
	int seq_idx = frm->seq_idx;
	int pos = -1;
	int i;

	if (!frm->valid || frm->is_non_ref) {
		enc_refs_dbg_flow("frm %d not valid ref\n", seq_idx);
		return pos;
	}

	if (frm->is_lt_ref) {
		/* Find existing LT reference with same index */
		for (i = 0; i < MAX_LT_FRM; i++) {
			union enc_frm_status_s *ref = &vdpb->dpb_refs[i + MAX_ST_FRM];
			if (ref->valid && ref->lt_idx == frm->lt_idx) {
				pos = i + MAX_ST_FRM;
				break;
			}
		}
	} else {
		/* Find ST reference by sequence index */
		for (i = 0; i < MAX_ST_FRM; i++) {
			union enc_frm_status_s *ref = &vdpb->dpb_refs[i];
			if (ref->valid && ref->seq_idx == seq_idx) {
				pos = i;
				enc_refs_dbg_flow("found st ref %d at pos %d\n", seq_idx, pos);
				break;
			}
		}
	}

	if (pos < 0) {
		vc_err_f("frm %d NOT found in DPB\n", seq_idx);
		dump_vdpb(vdpb);
	}

	return pos;
}

static void save_vdpb_status(struct EncVirtualDpb *vdpb, union enc_frm_status_s *refs)
{
	struct EncRefInfo *info = &vdpb->info;
	int dpb_size = info->dpb_size;
	int ref_cnt = 0;
	int i;

	/* Save LT references */
	for (i = 0; i < info->max_lt_cnt; i++) {
		union enc_frm_status_s *ref = &vdpb->dpb_refs[MAX_ST_FRM + i];

		if (!ref->valid || ref->is_non_ref)
			continue;

		enc_refs_dbg_flow("save lt ref %d to slot %d\n", ref->seq_idx, ref_cnt);
		refs[ref_cnt++].val = ref->val;
	}

	/* Save ST references (remaining DPB capacity) */
	if (ref_cnt < dpb_size) {
		int max_st = info->max_st_cnt;

		if (max_st < dpb_size - ref_cnt)
			max_st = dpb_size - ref_cnt;

		for (i = 0; i < max_st; i++) {
			union enc_frm_status_s *ref = &vdpb->dpb_refs[i];

			if (!ref->valid || ref->is_non_ref)
				continue;

			enc_refs_dbg_flow("save st ref %d to slot %d\n", ref->seq_idx, ref_cnt);
			refs[ref_cnt++].val = ref->val;
		}
	}

	enc_refs_dbg_flow("saved total %d refs\n", ref_cnt);
}

static void store_ref_to_vdpb(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm)
{
	int seq_idx = frm->seq_idx;
	int lt_idx = frm->lt_idx;
	int tid = frm->temporal_id;
	int i;

	vc_assert(frm->valid && lt_idx < MAX_LT_IDX && tid < MAX_TID_FRM);

	if (frm->is_non_ref)
		return;

	/* Update mode references */
	if (frm->is_intra)
		vdpb->mode_refs[REF_TO_PREV_INTRA].val = frm->val;

	if (frm->is_lt_ref) {
		/* Update LT references */
		vdpb->lt_idx_refs[lt_idx].val = frm->val;
		vdpb->st_tid_refs[tid].val = frm->val;
		vdpb->mode_refs[REF_TO_PREV_REF_FRM].val = frm->val;
		vdpb->mode_refs[REF_TO_PREV_LT_REF].val = frm->val;

		/* Find empty slot or replace existing LT ref */
		for (i = 0; i < MAX_LT_FRM; i++) {
			union enc_frm_status_s *ref = &vdpb->dpb_refs[i + MAX_ST_FRM];

			if (!ref->valid || ref->lt_idx == lt_idx) {
				ref->val = frm->val;
				enc_refs_dbg_flow("frm %d lt_idx %d %s to pos %d\n",
					seq_idx, lt_idx, ref->valid ? "replace" : "add", i);
				break;
			}
		}
	} else {
		/* Update ST references (sliding window) */
		vdpb->st_tid_refs[tid].val = frm->val;
		vdpb->mode_refs[REF_TO_PREV_REF_FRM].val = frm->val;
		vdpb->mode_refs[REF_TO_PREV_ST_REF].val = frm->val;

		/* Shift ST window: dpb_refs[1..15] = dpb_refs[0..14] */
		for (i = MAX_ST_FRM - 1; i > 0; i--)
			vdpb->dpb_refs[i].val = vdpb->dpb_refs[i - 1].val;

		/* Insert at front */
		vdpb->dpb_refs[0].val = frm->val;
	}

	if (enc_ref_vdpb_debug & ENC_REFS_DBG_FLOW) {
		vc_log_f("vdpb refs after store:\n");
		for (i = 0; i < MAX_DPB_FRM; i++)
			if (vdpb->dpb_refs[i].valid)
				dump_frm(&vdpb->dpb_refs[i]);
	}
}
/* Forward declarations for helper functions */
static void _process_st_frame(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm,
			       int lt_cfg_cnt, int *vdpb_st_used_size);

enum vc_ret_e enc_ref_vdpb_cfg_check(struct enc_ref_vdpb_impl_s *refs)
{
	struct enc_ref_vdpb_impl_s *p = NULL;
	struct enc_ref_cfg_s *cfg = NULL;
	struct EncRefStFrmCfg *st_cfg = NULL;
	struct EncVirtualDpb *vdpb = NULL;
	struct EncRefInfo *info = NULL;
	int vdpb_st_used_size = 0;
	int seq_idx = 0;
	int st_idx;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;
	cfg = p->ref_cfg;
	vdpb = &p->dpb;
	info = &vdpb->info;

	if (cfg->ready)
		goto DONE;

	reset_dpb_refs(vdpb);

	enc_refs_dbg_flow("cfg_check: lt_cfg %d st_cfg %d\n",
		cfg->lt_cfg_cnt, cfg->st_cfg_cnt);

	/* Process each ST config and its repetitions */
	st_cfg = cfg->st_cfg;
	for (st_idx = 0; st_idx < cfg->st_cfg_cnt; st_idx++, st_cfg++) {
		int repeat = (st_cfg->repeat) ? st_cfg->repeat : 1;

		while (repeat-- > 0) {
			union enc_frm_status_s frm;
			set_st_cfg_to_frm(&frm, seq_idx++, st_cfg);
			_process_st_frame(vdpb, &frm, cfg->lt_cfg_cnt, &vdpb_st_used_size);
		}
	}

	reset_dpb_refs(vdpb);
	info->max_st_cnt = vdpb_st_used_size ? vdpb_st_used_size : 1;

DONE:
	info->dpb_size = info->max_lt_cnt + info->max_st_cnt;
	enc_refs_dbg_size("cfg_check done: dpb_size %d\n", info->dpb_size);
	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_set_usr_cfg(struct enc_ref_vdpb_impl_s *refs, struct EncRefFrmUsrCfg *cfg)
{
	struct enc_ref_vdpb_impl_s *p = NULL;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;
	osal_memcpy(&p->usr_cfg, cfg, sizeof(p->usr_cfg));

	if (cfg->force_idr)
		p->changed |= ENC_FORCE_IDR;

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_set_rc_igop(struct enc_ref_vdpb_impl_s *refs, int igop)
{
	struct enc_ref_vdpb_impl_s *p = NULL;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;

	if (p->igop != igop) {
		p->igop = igop;
		p->changed |= ENC_REFS_IGOP_CHANGED;
	}

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

int enc_ref_vdpb_update_hdr(struct enc_ref_vdpb_impl_s *refs)
{
	struct enc_ref_vdpb_impl_s *p = NULL;
	int hdr_need_update = 0;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return 0;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;
	hdr_need_update = p->hdr_need_update;

	enc_refs_dbg_func("leave %p\n", refs);
	return hdr_need_update;
}

/* Apply LT counter updates for frame */
static void _update_lt_counter(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm,
			       int lt_cfg_cnt, int *set_to_lt)
{
	int i;
	struct RefsCnt *lt_cfg = &vdpb->lt_cnter[0];

	for (i = 0; i < lt_cfg_cnt; i++, lt_cfg++) {
		if (lt_cfg->delay_cnt) {
			lt_cfg->delay_cnt--;
			continue;
		}

		if (!*set_to_lt && !lt_cfg->cnt) {
			set_lt_cfg_to_frm(frm, lt_cfg);
			*set_to_lt = 1;
		}

		lt_cfg->cnt++;
		if (lt_cfg->cnt >= lt_cfg->len) {
			if (lt_cfg->len) {
				lt_cfg->cnt = 0;
				lt_cfg->idx++;
			} else {
				lt_cfg->cnt = 1;
				lt_cfg->idx = 1;
			}
		}
	}
}

/* Process single ST config frame */
static void _process_st_frame(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm,
			       int lt_cfg_cnt, int *vdpb_st_used_size)
{
	union enc_frm_status_s *ref;
	int set_to_lt = 0;

	_update_lt_counter(vdpb, frm, lt_cfg_cnt, &set_to_lt);

	ref = get_ref_from_vdpb(vdpb, frm);
	if (ref) {
		int vdpb_pos = check_ref_vdpb_pos(vdpb, ref);
		if (vdpb_pos < MAX_ST_FRM && *vdpb_st_used_size < vdpb_pos + 1) {
			*vdpb_st_used_size = vdpb_pos + 1;
			enc_refs_dbg_flow("st_used_size -> %d\n", *vdpb_st_used_size);
		}
	}

	store_ref_to_vdpb(vdpb, frm);
}
static int get_vdpb_st_cfg_pos(struct EncVirtualDpb *vdpb, struct enc_ref_cfg_s *cfg)
{
	int st_cfg_pos = vdpb->st_cfg_pos;
	int st_cfg_cnt = cfg->st_cfg_cnt;

	if (st_cfg_pos >= st_cfg_cnt)
		st_cfg_pos = (st_cfg_cnt > 1) ? (1) : (0);

	return st_cfg_pos;
}

/* Update ST config position for next frame */
static void _update_st_cfg_pos(struct EncVirtualDpb *vdpb, struct EncRefStFrmCfg *st_cfg)
{
	vdpb->st_cfg_repeat_pos++;
	if (vdpb->st_cfg_repeat_pos > st_cfg->repeat) {
		vdpb->st_cfg_repeat_pos = 0;
		vdpb->st_cfg_pos++;
	}

}

/* Apply user frame control flags */
static void _apply_usr_frame_flags(union enc_frm_status_s *frm, struct EncVirtualDpb *vdpb,
				   struct EncRefFrmUsrCfg *usr_cfg)
{
	if (usr_cfg->force_flag & ENC_FORCE_LT_REF_IDX) {
		frm->is_non_ref = 0;
		frm->is_lt_ref = 1;
		frm->lt_idx = usr_cfg->force_lt_idx;
		if (frm->is_idr && frm->lt_idx) {
			frm->lt_idx = 0;
			vc_err_f("cannot set IDR to LT ref with non-zero index\n");
		}
		frm->temporal_id = 0;
		vdpb->st_cfg_repeat_pos = 0;
		vdpb->st_cfg_pos = 0;
		usr_cfg->force_flag &= ~ENC_FORCE_LT_REF_IDX;
	}

	if (usr_cfg->force_flag & ENC_FORCE_REF_MODE) {
		frm->ref_mode = usr_cfg->force_ref_mode;
		frm->ref_arg = usr_cfg->force_ref_arg;
		usr_cfg->force_flag &= ~ENC_FORCE_REF_MODE;
	}

	if (usr_cfg->force_flag & ENC_FORCE_PSKIP) {
		frm->is_non_ref = 1;
		usr_cfg->force_flag &= ~ENC_FORCE_PSKIP;
	}
}

/* Find reference and finalize frame output */
static void _finalize_frame_ref(struct EncVirtualDpb *vdpb, union enc_frm_status_s *frm,
				 union enc_frm_status_s *ref)
{
	union enc_frm_status_s *ref_found = get_ref_from_vdpb(vdpb, frm);

	if (ref_found) {
		int idx = check_ref_vdpb_pos(vdpb, ref_found);
		vc_assert(idx >= 0);
		vdpb->list0[0].val = ref->val;
		ref->val = ref_found->val;
	} else {
		ref->val = 0;
	}
}
/* Save initial/final DPB states */
static void _save_dpb_states(struct EncVirtualDpb *vdpb, struct enc_vdpb_stat_s *status)
{
	osal_memset(status->init, 0, sizeof(status->init));
	save_vdpb_status(vdpb, status->init);

	store_ref_to_vdpb(vdpb, &status->curr);

	osal_memset(status->final, 0, sizeof(status->final));
	save_vdpb_status(vdpb, status->final);
}
enum vc_ret_e enc_ref_vdpb_get_next(struct enc_ref_vdpb_impl_s *refs, struct enc_vdpb_stat_s *status)
{
	struct enc_ref_vdpb_impl_s *p = NULL;
	struct enc_ref_cfg_s *cfg = NULL;
	struct EncVirtualDpb *vdpb = NULL;
	struct EncRefStFrmCfg *st_cfg = NULL;
	struct EncRefFrmUsrCfg *usr_cfg = NULL;
	union enc_frm_status_s *frm = NULL;
	union enc_frm_status_s *ref = NULL;
	struct RefsCnt *lt_cfg = NULL;
	int set_to_lt = 0;
	int i;
	int reset_vdpb = 0;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;
	cfg = p->ref_cfg;
	vdpb = &p->dpb;
	usr_cfg = &p->usr_cfg;
	frm = &status->curr;
	ref = &status->refr;
	lt_cfg = vdpb->lt_cnter;

	enc_ref_vdpb_stash(refs);
	/* step 1. check igop from cfg_set and force idr for usr_cfg */
	if (p->changed & ENC_REFS_IGOP_CHANGED)
		reset_vdpb = 1;

	if (p->igop && vdpb->seq_idx >= p->igop)
		reset_vdpb = 1;

	if (usr_cfg->force_flag & ENC_FORCE_IDR) {
		usr_cfg->force_flag &= (~ENC_FORCE_IDR);
		reset_vdpb = 1;
	}

	if (reset_vdpb) {
		reset_dpb_refs(vdpb);
	} else if (p->changed & ENC_REFS_REF_CFG_CHANGED) {
		vdpb->st_cfg_pos = 0;
		vdpb->st_cfg_repeat_pos = 0;
	}

	p->changed = 0;

	status->frm_idx = vdpb->frm_idx;

	vdpb->frm_idx++;
	vdpb->st_cfg_pos = get_vdpb_st_cfg_pos(vdpb, cfg);
	st_cfg = &cfg->st_cfg[vdpb->st_cfg_pos];
	set_st_cfg_to_frm(frm, vdpb->seq_idx++, st_cfg);

	lt_cfg = p->dpb.lt_cnter;

	for (i = 0; i < cfg->lt_cfg_cnt; i++, lt_cfg++) {
		if (lt_cfg->delay_cnt) {
			lt_cfg->delay_cnt--;
			continue;
		}

		if (!set_to_lt) {
			if (!lt_cfg->cnt) {
				set_lt_cfg_to_frm(frm, lt_cfg);
				set_to_lt = 1;
			}
		}

		lt_cfg->cnt++;
		if (lt_cfg->cnt >= lt_cfg->len) {
			if (lt_cfg->len) {
				lt_cfg->cnt = 0;
				lt_cfg->idx++;
			} else {
				lt_cfg->cnt = 1;
				lt_cfg->idx = 1;
			}
		}
	}
	
	_apply_usr_frame_flags(frm, vdpb, usr_cfg);

	_update_st_cfg_pos(vdpb, st_cfg);

	_finalize_frame_ref(vdpb, frm, ref);

	if (enc_ref_vdpb_debug & ENC_REFS_DBG_FRM) {
		vc_log_f("frm status:\n");
		dump_frm(frm);
		vc_log_f("ref status:\n");
		dump_frm(ref);
	}

	_save_dpb_states(&p->dpb, status);

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_stash(struct enc_ref_vdpb_impl_s *refs)
{
	struct enc_ref_vdpb_impl_s *p = NULL;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;
	osal_memcpy(&p->dpb_stash, &p->dpb, sizeof(p->dpb_stash));

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}

enum vc_ret_e enc_ref_vdpb_rollback(struct enc_ref_vdpb_impl_s *refs)
{
	struct enc_ref_vdpb_impl_s *p = NULL;

	if (refs == NULL) {
		vc_err_f("invalid NULL input refs\n");
		return VC_ERR_VALUE;
	}

	enc_refs_dbg_func("enter %p\n", refs);

	p = (struct enc_ref_vdpb_impl_s *) refs;
	osal_memcpy(&p->dpb, &p->dpb_stash, sizeof(p->dpb));

	enc_refs_dbg_func("leave %p\n", refs);
	return VC_OK;
}
