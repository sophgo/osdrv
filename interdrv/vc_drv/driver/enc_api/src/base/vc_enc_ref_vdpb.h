/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VC_ENC_REF_VDPB_H__
#define __VC_ENC_REF_VDPB_H__
#include "osal_types.h"
#include "vc_rc_cfg.h"
#include "vc_enc_ref_preset.h"
#include "vc_enc_ref.h"

#define ENC_FORCE_IDR           (0x00000001)
#define ENC_FORCE_PSKIP         (0x00000002)
#define ENC_FORCE_NONREF        (0x00000004)
#define ENC_FORCE_LT_REF_IDX    (0x00000008)
#define ENC_FORCE_TEMPORAL_ID   (0x00000010)
#define ENC_FORCE_REF_MODE      (0x00000020)

struct EncRefFrmUsrCfg {
	unsigned int force_flag;
	int force_idr;
	int force_pskip;
	int force_nonref;
	int force_lt_idx;
	int force_temporal_id;
	enum enc_ref_mode_e force_ref_mode;
	int force_ref_arg;
};

struct enc_ref_vdpb_impl_s;

enum vc_ret_e enc_ref_vdpb_init(struct enc_ref_vdpb_impl_s **refs);
enum vc_ret_e enc_ref_vdpb_deinit(struct enc_ref_vdpb_impl_s *refs);

enum vc_ret_e enc_ref_vdpb_set_cfg(struct enc_ref_vdpb_impl_s *refs, struct enc_ref_cfg_s *ref_cfg);
enum vc_ret_e enc_ref_vdpb_set_usr_cfg(struct enc_ref_vdpb_impl_s *refs,
	struct EncRefFrmUsrCfg *force);
enum vc_ret_e enc_ref_vdpb_set_rc_igop(struct enc_ref_vdpb_impl_s *refs, int igop);

int enc_ref_vdpb_update_hdr(struct enc_ref_vdpb_impl_s *refs);

enum vc_ret_e enc_ref_vdpb_get_dpb_info(struct enc_ref_vdpb_impl_s *refs, struct EncRefInfo *info);
enum vc_ret_e enc_ref_vdpb_get_next(struct enc_ref_vdpb_impl_s *refs, struct enc_vdpb_stat_s *status);
enum vc_ret_e enc_ref_vdpb_cfg_check(struct enc_ref_vdpb_impl_s *refs);
enum vc_ret_e enc_ref_vdpb_stash(struct enc_ref_vdpb_impl_s *refs);
enum vc_ret_e enc_ref_vdpb_rollback(struct enc_ref_vdpb_impl_s *refs);

#define dump_frm(frm)   _dump_frm(frm, __func__, __LINE__)
void _dump_frm(union enc_frm_status_s *frm, const char *func, int line);

#endif /*__VC_ENC_REF_VDPB_H__*/
