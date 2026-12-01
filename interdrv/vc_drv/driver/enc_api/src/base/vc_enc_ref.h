/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_ENC_REF_H__
#define __VC_ENC_REF_H__

#include "vc_enc_ref_preset.h"

/* Reference mode type checking macros */
#define REF_MODE_IS_GLOBAL(mode)    ((mode >= REF_MODE_GLOBAL) && (mode < REF_MODE_GLOBAL_BUTT))
#define REF_MODE_IS_LT_MODE(mode)   ((mode > REF_MODE_LT) && (mode < REF_MODE_LT_BUTT))
#define REF_MODE_IS_ST_MODE(mode)   ((mode > REF_MODE_ST) && (mode < REF_MODE_ST_BUTT))

struct EncRefInfo {
	int dpb_size;        /* decoded picture buffer size */
	int max_lt_cnt;      /* max long-term reference count */
	int max_st_cnt;      /* max short-term reference count */
	int max_lt_idx;      /* max long-term reference index */
	int max_st_tid;      /* max short-term temporal ID */
	int lt_gop;          /* LT config loop length */
	int st_gop;          /* ST config loop length */
};

struct enc_ref_cfg_s {
	const char *name;       /* configuration name */
	int ready;              /* whether configuration is valid (1=yes, 0=no) */
	unsigned int debug;     /* debug flags */

	int max_lt_cfg;         /* max LT config capacity */
	int max_st_cfg;         /* max ST config capacity */
	int lt_cfg_cnt;         /* current LT config count */
	int st_cfg_cnt;         /* current ST config count */

	struct EncRefLtFrmCfg *lt_cfg;  /* LT frame configurations */
	struct EncRefStFrmCfg *st_cfg;  /* ST frame configurations */

	struct EncRefInfo ref_info;     /* computed DPB parameters */
};

/* Lifecycle management */
enum vc_ret_e enc_ref_cfg_init(struct enc_ref_cfg_s **ref);      /* allocate & initialize */
enum vc_ret_e enc_ref_cfg_deinit(struct enc_ref_cfg_s *ref);     /* cleanup & deallocate */
enum vc_ret_e enc_ref_cfg_reset(struct enc_ref_cfg_s *ref);      /* reset to initial state */

/* Configuration setup */
enum vc_ret_e enc_ref_cfg_set_cfg_cnt(struct enc_ref_cfg_s *ref, int lt_cnt, int st_cnt);
enum vc_ret_e enc_ref_cfg_add_lt_cfg(struct enc_ref_cfg_s *ref, int cnt, struct EncRefLtFrmCfg *frm);
enum vc_ret_e enc_ref_cfg_add_st_cfg(struct enc_ref_cfg_s *ref, int cnt, struct EncRefStFrmCfg *frm);
enum vc_ret_e enc_ref_cfg_copy(struct enc_ref_cfg_s *dst, struct enc_ref_cfg_s *src);

/* Query & validation */
struct EncRefInfo *enc_ref_cfg_get_dpb_info(struct enc_ref_cfg_s *ref);
struct enc_ref_cfg_s *enc_ref_default(void);                     /* get default config */
enum vc_ret_e enc_ref_cfg_validate(struct enc_ref_cfg_s *ref);   /* validate configuration */

#endif /*__VC_ENC_REF__*/
