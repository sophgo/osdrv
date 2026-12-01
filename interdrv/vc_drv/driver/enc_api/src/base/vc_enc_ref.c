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

enum vc_ret_e enc_ref_cfg_init(struct enc_ref_cfg_s **ref)
{
	struct enc_ref_cfg_s *p = NULL;

	if (ref == NULL) {
		vc_err_f("invalid NULL input ref_cfg\n");
		return VC_ERR_NULL_PTR;
	}

	p = vc_calloc(struct enc_ref_cfg_s, 1);
	*ref = p;
	if (p == NULL) {
		vc_err_f("malloc failed\n");
		return VC_ERR_NULL_PTR;
	}
	return VC_OK;
}

enum vc_ret_e enc_ref_cfg_deinit(struct enc_ref_cfg_s *ref)
{
	struct enc_ref_cfg_s *p = NULL;

	if (!ref) {
		vc_err_f("input %p check failed\n", ref);
		return VC_ERR_VALUE;
	}

	p = ref;
	VC_FREE(p->lt_cfg);
	VC_FREE(p->st_cfg);
	VC_FREE(p);

	return VC_OK;
}

enum vc_ret_e enc_ref_cfg_reset(struct enc_ref_cfg_s *ref)
{
	if (!ref)
		return VC_ERR_VALUE;

	ref = (struct enc_ref_cfg_s *) ref;
	VC_FREE(ref->lt_cfg);
	VC_FREE(ref->st_cfg);
	osal_memset(ref, 0, sizeof(*ref));

	return VC_OK;
}

enum vc_ret_e enc_ref_cfg_set_cfg_cnt(struct enc_ref_cfg_s *ref, int lt_cnt,
				    int st_cnt)
{
	struct enc_ref_cfg_s *p = ref;
	struct EncRefLtFrmCfg *lt_cfg = NULL;
	struct EncRefStFrmCfg *st_cfg = NULL;

	if (!ref)
		return VC_ERR_NULL_PTR;

	lt_cfg = p->lt_cfg;
	st_cfg = p->st_cfg;

	if (lt_cfg || st_cfg) {
		vc_err_f("do call reset before setup new cnout\n");
		VC_FREE(lt_cfg);
		VC_FREE(st_cfg);
	}

	if (lt_cnt) {
		lt_cfg = vc_calloc(struct EncRefLtFrmCfg, lt_cnt);
		if (lt_cfg == NULL)
			vc_log_f("failed to create %d lt ref cfg\n", lt_cnt);
	}

	if (st_cnt) {
		st_cfg = vc_calloc(struct EncRefStFrmCfg, st_cnt);
		if (st_cfg == NULL)
			vc_log_f("failed to create %d st ref cfg\n", lt_cnt);
	}

	p->max_lt_cfg = lt_cnt;
	p->max_st_cfg = st_cnt;
	p->lt_cfg_cnt = 0;
	p->st_cfg_cnt = 0;
	p->lt_cfg = lt_cfg;
	p->st_cfg = st_cfg;

	return VC_OK;
}

enum vc_ret_e enc_ref_cfg_add_lt_cfg(struct enc_ref_cfg_s *ref, int cnt,
				   struct EncRefLtFrmCfg *frm)
{
	struct enc_ref_cfg_s *p = ref;

	if (!ref)
		return VC_ERR_VALUE;

	if (p->debug)
		vc_log
		("ref %p add lt %d cfg idx %d tid %d gap %d delay %d ref mode %x\n",
		 ref, p->lt_cfg_cnt, frm->lt_idx, frm->temporal_id,
		 frm->lt_gap, frm->lt_delay, frm->ref_mode);

	osal_memcpy(&p->lt_cfg[p->lt_cfg_cnt], frm, sizeof(*frm) * cnt);
	p->lt_cfg_cnt += cnt;

	return VC_OK;
}

enum vc_ret_e enc_ref_cfg_add_st_cfg(struct enc_ref_cfg_s *ref, int cnt,
				   struct EncRefStFrmCfg *frm)
{
	struct enc_ref_cfg_s *p = ref;

	if (!ref) {
		vc_err_f("input %p check failed\n", ref);
		return VC_ERR_VALUE;
	}

	if (p->debug)
		vc_log
		("ref %p add lt %d cfg non %d tid %d gap repeat %d ref mode %x arg %d\n",
		 ref, p->st_cfg_cnt, frm->is_non_ref, frm->temporal_id,
		 frm->repeat, frm->ref_mode, frm->ref_arg);

	osal_memcpy(&p->st_cfg[p->st_cfg_cnt], frm, sizeof(*frm) * cnt);
	p->st_cfg_cnt += cnt;

	return VC_OK;
}

static int _validate_lt_config(struct enc_ref_cfg_s *p,
                               int *max_lt_ref_cnt, int *max_lt_ref_idx,
                               int *lt_max_length)
{
	int pos;
	unsigned int lt_idx_mask = 0;
	struct EncRefLtFrmCfg *cfg;

	if (!p->lt_cfg_cnt)
		return 1;

	cfg = p->lt_cfg;
	*max_lt_ref_cnt = 0;
	*max_lt_ref_idx = 0;
	*lt_max_length = 0;

	for (pos = 0; pos < p->lt_cfg_cnt; pos++, cfg++) {
		enum enc_ref_mode_e ref_mode = cfg->ref_mode;
		int lt_idx = cfg->lt_idx;
		unsigned int lt_idx_bit = 1 << lt_idx;

		if (lt_idx >= ENC_MAX_LT_REF_NUM) {
			vc_err_f("lt cfg[%d] lt_idx %d exceeds max %d\n",
				 pos, lt_idx, ENC_MAX_LT_REF_NUM - 1);
			return 0;
		}

		if (lt_idx_mask & lt_idx_bit) {
			vc_err_f("lt cfg[%d] lt_idx %d already defined\n", pos, lt_idx);
			return 0;
		}
		lt_idx_mask |= lt_idx_bit;
		(*max_lt_ref_cnt)++;
		if (lt_idx > *max_lt_ref_idx)
			*max_lt_ref_idx = lt_idx;

		if (cfg->temporal_id != 0) {
			vc_err_f("lt cfg[%d] temporal_id must be 0, got %d\n",
				 pos, cfg->temporal_id);
			return 0;
		}

		if (!REF_MODE_IS_GLOBAL(ref_mode) && !REF_MODE_IS_LT_MODE(ref_mode)) {
			vc_err_f("lt cfg[%d] invalid ref_mode 0x%x\n", pos, ref_mode);
			return 0;
		}

		if (cfg->lt_gap && (cfg->lt_gap + cfg->lt_delay > *lt_max_length))
			*lt_max_length = cfg->lt_gap + cfg->lt_delay;
	}

	return 1; 
}

static int _validate_st_config(struct enc_ref_cfg_s *p,
                               int *max_st_ref_cnt, int *max_st_tid,
                               int *st_max_length)
{
	int pos;
	unsigned int st_tid_mask = 0;
	struct EncRefStFrmCfg *cfg;

	if (!p->st_cfg_cnt)
		return 1;

	cfg = p->st_cfg;
	*max_st_ref_cnt = 0;
	*max_st_tid = 0;
	*st_max_length = 0;

	for (pos = 0; pos < p->st_cfg_cnt; pos++, cfg++) {
		enum enc_ref_mode_e ref_mode = cfg->ref_mode;
		int temporal_id = cfg->temporal_id;
		unsigned int tid_bit = 1 << temporal_id;

		if (temporal_id > ENC_MAX_TEMPORAL_LAYER_NUM - 1) {
			vc_err_f("st cfg[%d] temporal_id %d exceeds max %d\n",
				 pos, temporal_id, ENC_MAX_TEMPORAL_LAYER_NUM - 1);
			return 0;
		}

		if (!REF_MODE_IS_GLOBAL(ref_mode) && !REF_MODE_IS_ST_MODE(ref_mode)) {
			vc_err_f("st cfg[%d] invalid ref_mode 0x%x\n", pos, ref_mode);
			return 0;
		}


		if (cfg->repeat < 0) {
			vc_log("st cfg[%d] negative repeat %d, reset to 0\n", pos, cfg->repeat);
			cfg->repeat = 0;
		}

		if ((pos == 0) || (pos == p->st_cfg_cnt - 1)) {
			if (cfg->is_non_ref) {
				vc_err_f("st cfg[%d] head/tail frame cannot be non-ref\n", pos);
				return 0;
			}
			if (temporal_id > 0) {
				vc_err_f("st cfg[%d] head/tail frame temporal_id must be 0\n", pos);
				return 0;
			}
		}

		if (!cfg->is_non_ref && !(st_tid_mask & tid_bit)) {
			(*max_st_ref_cnt)++;
			st_tid_mask |= tid_bit;
		}
		if (temporal_id > *max_st_tid)
			*max_st_tid = temporal_id;

		*st_max_length += 1 + cfg->repeat;
	}

	return 1;
}

static int _setup_dpb_info(struct enc_ref_cfg_s *p,
                           int max_lt_cnt, int max_st_cnt,
                           int max_lt_idx, int max_st_tid,
                           int lt_gop, int st_gop)
{
	struct EncRefInfo *ref_info = &p->ref_info;
	struct enc_ref_vdpb_impl_s *vdpb_refs = NULL;
	enum vc_ret_e ret;

	ref_info->dpb_size = 0;
	ref_info->max_lt_cnt = max_lt_cnt;
	ref_info->max_st_cnt = max_st_cnt;
	ref_info->max_lt_idx = max_lt_idx;
	ref_info->max_st_tid = max_st_tid;
	ref_info->lt_gop = lt_gop;
	ref_info->st_gop = st_gop;

	ret = enc_ref_vdpb_init(&vdpb_refs);
	if (ret != VC_OK)
		return 0;

	ret = enc_ref_vdpb_set_cfg(vdpb_refs, p);
	if (ret != VC_OK)
		goto fail;

	ret = enc_ref_vdpb_cfg_check(vdpb_refs);
	if (ret != VC_OK)
		goto fail;

	ret = enc_ref_vdpb_get_dpb_info(vdpb_refs, ref_info);
	enc_ref_vdpb_deinit(vdpb_refs);

	return (ret == VC_OK);

fail:
	enc_ref_vdpb_deinit(vdpb_refs);
	return 0;
}

enum vc_ret_e enc_ref_cfg_validate(struct enc_ref_cfg_s *ref)
{
	struct enc_ref_cfg_s *p;
	int max_lt_cnt = 0, max_lt_idx = 0, lt_gop = 0;
	int max_st_cnt = 0, max_st_tid = 0, st_gop = 0;

	if (!ref) {
		vc_err_f("enc_gop_ref_cfg_check: null ref\n");
		return VC_ERR_VALUE;
	}

	p = ref;

	if (!_validate_lt_config(p, &max_lt_cnt, &max_lt_idx, &lt_gop)) {
		vc_err_f("enc_gop_ref_cfg_check: LT config validation failed\n");
		p->ready = 0;
		return VC_NOK;
	}

	if (!_validate_st_config(p, &max_st_cnt, &max_st_tid, &st_gop)) {
		vc_err_f("enc_gop_ref_cfg_check: ST config validation failed\n");
		p->ready = 0;
		return VC_NOK;
	}

	if (!_setup_dpb_info(p, max_lt_cnt, max_st_cnt, max_lt_idx, max_st_tid, lt_gop, st_gop)) {
		vc_err_f("enc_gop_ref_cfg_check: DPB setup failed\n");
		p->ready = 0;
		return VC_NOK;
	}

	p->ready = 1;
	return VC_OK;
}

enum vc_ret_e enc_ref_cfg_copy(struct enc_ref_cfg_s *dst, struct enc_ref_cfg_s *src)
{
	enum vc_ret_e ret = VC_OK;
	struct enc_ref_cfg_s *d = NULL;
	struct enc_ref_cfg_s *s = NULL;
	int max_lt_cfg;
	int max_st_cfg;

	if (!dst || !src)
		return VC_ERR_VALUE;

	d = (struct enc_ref_cfg_s *) dst;
	s = (struct enc_ref_cfg_s *) src;
	max_lt_cfg = s->max_lt_cfg;
	max_st_cfg = s->max_st_cfg;


	VC_FREE(d->lt_cfg);
	VC_FREE(d->st_cfg);
	osal_memcpy(d, s, sizeof(*d));

	if (max_lt_cfg) {
		struct EncRefLtFrmCfg *lt_cfg =
			vc_calloc(struct EncRefLtFrmCfg, max_lt_cfg);

		if (lt_cfg == NULL) {
			vc_log_f("failed to create %d lt ref cfg\n",
				  max_lt_cfg);
			ret = VC_NOK;
		} else
			osal_memcpy(lt_cfg, s->lt_cfg,
			       sizeof(lt_cfg[0]) * s->max_lt_cfg);

		d->lt_cfg = lt_cfg;
	}

	if (max_st_cfg) {
		struct EncRefStFrmCfg *st_cfg =
			vc_calloc(struct EncRefStFrmCfg, max_st_cfg);

		if (st_cfg == NULL) {
			vc_log_f("failed to create %d st ref cfg\n",
				  max_st_cfg);
			ret = VC_NOK;
		} else
			osal_memcpy(st_cfg, s->st_cfg,
			       sizeof(st_cfg[0]) * s->max_st_cfg);

		d->st_cfg = st_cfg;
	}

	if (ret)
		enc_ref_cfg_reset(dst);

	return ret;
}

struct EncRefInfo *enc_ref_cfg_get_dpb_info(struct enc_ref_cfg_s *ref)
{
	if (!ref)
		return NULL;

	return &ref->ref_info;
}

static struct EncRefStFrmCfg default_st_ref_cfg = {
	.is_non_ref = 0,
	.temporal_id = 0,
	.ref_mode = REF_TO_PREV_REF_FRM,
	.ref_arg = 0,
	.repeat = 0,
};

static const struct enc_ref_cfg_s default_ref_cfg = {
	.ready = 1,
	.debug = 0,
	.max_lt_cfg = 0,
	.max_st_cfg = 1,
	.lt_cfg_cnt = 0,
	.st_cfg_cnt = 1,
	.lt_cfg = NULL,
	.st_cfg = &default_st_ref_cfg,
	.ref_info = {1, 0, 1, 0, 0, 0, 0},
};

struct enc_ref_cfg_s *enc_ref_default(void)
{
	return (struct enc_ref_cfg_s *) &default_ref_cfg;
}
