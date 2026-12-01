// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#define MODULE_TAG "enc_ref"
#include "vc_enc_ref_preset.h"
#include "vc_enc_ref.h"
#include "vc_log.h"


static  enum vc_ret_e gen_default_gop_ref_cfg(struct enc_ref_cfg_s *ref)
{
	enc_ref_cfg_copy(ref, enc_ref_default());
	return VC_OK;
}

static enum vc_ret_e gen_tsvc_gop_ref_cfg(struct enc_ref_cfg_s *ref, enum UserEncRefCfgMode mode)
{
	struct EncRefLtFrmCfg lt_ref[4];
	struct EncRefStFrmCfg st_ref[16];

	int lt_cnt = 0;
	int st_cnt = 0;
	enum vc_ret_e ret = VC_OK;

	osal_memset(&lt_ref, 0, sizeof(lt_ref));
	osal_memset(&st_ref, 0, sizeof(st_ref));
	if (ref == NULL)
		return VC_NOK;

	switch (mode) {
	case TSVC2: {
		// tsvc2
		//   /-> P1
		//  /
		// P0--------> P2
		lt_cnt = 0;

		st_cnt = 3;
		/* set  st 0 layer 0*/
		st_ref[0].is_non_ref    = 0;
		st_ref[0].temporal_id   = 0;
		st_ref[0].ref_mode      = REF_TO_TEMPORAL_LAYER;
		st_ref[0].ref_arg       = 0;
		st_ref[0].repeat        = 0;
		/* set st 1 layer 2*/
		st_ref[1].is_non_ref    = 1;
		st_ref[1].temporal_id   = 1;
		st_ref[1].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[1].ref_arg       = 0;
		st_ref[1].repeat        = 0;
		/* set st 2 layer 1*/
		st_ref[2].is_non_ref    = 0;
		st_ref[2].temporal_id   = 0;
		st_ref[2].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[2].ref_arg       = 0;
		st_ref[2].repeat        = 0;
	} break;
	case TSVC3:{
		// tsvc3
		//     /-> P1      /-> P3
		//    /           /
		//   //--------> P2
		//  //
		// P0/---------------------> P4
		lt_cnt = 0;

		st_cnt = 5;
		/* st 0 layer 0 - ref */
		st_ref[0].is_non_ref    = 0;
		st_ref[0].temporal_id   = 0;
		st_ref[0].ref_mode      = REF_TO_TEMPORAL_LAYER;
		st_ref[0].ref_arg       = 0;
		st_ref[0].repeat        = 0;
		/* set st 1 layer 2 */
		st_ref[1].is_non_ref    = 1;
		st_ref[1].temporal_id   = 2;
		st_ref[1].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[1].ref_arg       = 0;
		st_ref[1].repeat        = 0;
		/* set st 2 layer 1*/
		st_ref[2].is_non_ref    = 0;
		st_ref[2].temporal_id   = 1;
		st_ref[2].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[2].ref_arg       = 0;
		st_ref[2].repeat        = 0;
		/* set st 3 layer 2*/
		st_ref[3].is_non_ref    = 1;
		st_ref[3].temporal_id   = 2;
		st_ref[3].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[3].ref_arg       = 0;
		st_ref[3].repeat        = 0;
		/* set st 4 layer 0*/
		st_ref[4].is_non_ref    = 0;
		st_ref[4].temporal_id   = 0;
		st_ref[4].ref_mode      = REF_TO_TEMPORAL_LAYER;
		st_ref[4].ref_arg       = 0;
		st_ref[4].repeat        = 0;
	} break;

	case TSVC4: {
		// tsvc4
		//      /-> P1      /-> P3        /-> P5      /-> P7
		//     /           /             /           /
		//    //--------> P2            //--------> P6
		//   //                        //
		//  ///---------------------> P4
		// ///
		// P0 ------------------------------------------------> P8
		lt_cnt = 1;

		/* set lt-ref gap */
		lt_ref[0].lt_idx        = 0;
		lt_ref[0].temporal_id   = 0;
		lt_ref[0].ref_mode      = REF_TO_PREV_LT_REF;
		lt_ref[0].lt_gap        = 8;
		lt_ref[0].lt_delay      = 0;

		st_cnt = 9;
		/* set st 0 layer 0*/
		st_ref[0].is_non_ref    = 0;
		st_ref[0].temporal_id   = 0;
		st_ref[0].ref_mode      = REF_TO_TEMPORAL_LAYER;
		st_ref[0].ref_arg       = 0;
		st_ref[0].repeat        = 0;
		/* set st 1 layer 3*/
		st_ref[1].is_non_ref    = 1;
		st_ref[1].temporal_id   = 3;
		st_ref[1].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[1].ref_arg       = 0;
		st_ref[1].repeat        = 0;
		/* set st 2 layer 2*/
		st_ref[2].is_non_ref    = 0;
		st_ref[2].temporal_id   = 2;
		st_ref[2].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[2].ref_arg       = 0;
		st_ref[2].repeat        = 0;
		/* set st 3 layer 3*/
		st_ref[3].is_non_ref    = 1;
		st_ref[3].temporal_id   = 3;
		st_ref[3].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[3].ref_arg       = 0;
		st_ref[3].repeat        = 0;
		/* set st 4 layer 1*/
		st_ref[4].is_non_ref    = 0;
		st_ref[4].temporal_id   = 1;
		st_ref[4].ref_mode      = REF_TO_PREV_LT_REF;
		st_ref[4].ref_arg       = 0;
		st_ref[4].repeat        = 0;
		/* set st 5 layer 3 */
		st_ref[5].is_non_ref    = 1;
		st_ref[5].temporal_id   = 3;
		st_ref[5].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[5].ref_arg       = 0;
		st_ref[5].repeat        = 0;
		/* set st 6 layer 2 - ref */
		st_ref[6].is_non_ref    = 0;
		st_ref[6].temporal_id   = 2;
		st_ref[6].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[6].ref_arg       = 0;
		st_ref[6].repeat        = 0;
		/* set st 7 layer 3 */
		st_ref[7].is_non_ref    = 1;
		st_ref[7].temporal_id   = 3;
		st_ref[7].ref_mode      = REF_TO_PREV_REF_FRM;
		st_ref[7].ref_arg       = 0;
		st_ref[7].repeat        = 0;
		/* set st 8 layer 0*/
		st_ref[8].is_non_ref    = 0;
		st_ref[8].temporal_id   = 0;
		st_ref[8].ref_mode      = REF_TO_TEMPORAL_LAYER;
		st_ref[8].ref_arg       = 0;
		st_ref[8].repeat        = 0;
	} break;
	default:
		vc_err_f("unsupport gop mode %d\n", mode);
		break;
	}

	if (lt_cnt || st_cnt) {
		ret = enc_ref_cfg_set_cfg_cnt(ref, lt_cnt, st_cnt);

		if (lt_cnt)
			ret = enc_ref_cfg_add_lt_cfg(ref, lt_cnt, lt_ref);

		if (st_cnt)
			ret = enc_ref_cfg_add_st_cfg(ref, st_cnt, st_ref);

		ret = enc_ref_cfg_validate(ref);
	}
	return ret;
}

static  enum vc_ret_e gen_smart_gop_ref_cfg(struct enc_ref_cfg_s *ref, struct EncRefParam *para)
{
	struct EncRefLtFrmCfg lt_ref[4];
	struct EncRefStFrmCfg st_ref[16];
	int lt_cnt = 1;
	int st_cnt = 8;
	int pos = 0;

	int gop_len = para->gop_len;
	int vi_len = para->vi_len;
	enum vc_ret_e ret = VC_OK;

	vc_log("gop_len = %d vi_len = %d\n", gop_len, vi_len);

	osal_memset(&lt_ref, 0, sizeof(lt_ref));
	osal_memset(&st_ref, 0, sizeof(st_ref));

	ret = enc_ref_cfg_set_cfg_cnt(ref, lt_cnt, st_cnt);

	/* set lt-ref gap */
	lt_ref[0].lt_idx        = 0;
	lt_ref[0].temporal_id   = 0;
	lt_ref[0].ref_mode      = REF_TO_PREV_LT_REF;
	lt_ref[0].lt_gap        = gop_len;
	lt_ref[0].lt_delay      = 0;

	ret = enc_ref_cfg_add_lt_cfg(ref, 1, lt_ref);

	/* set st 0 layer 0*/
	st_ref[pos].is_non_ref  = 0;
	st_ref[pos].temporal_id = 0;
	st_ref[pos].ref_mode    = REF_TO_PREV_INTRA;
	st_ref[pos].ref_arg     = 0;
	st_ref[pos].repeat      = 0;
	pos++;

	/* st 1 layer 1*/
	if (vi_len > 1) {
		st_ref[pos].is_non_ref  = 0;
		st_ref[pos].temporal_id = 1;
		st_ref[pos].ref_mode    = REF_TO_PREV_REF_FRM;
		st_ref[pos].ref_arg     = 0;
		st_ref[pos].repeat      = vi_len - 2;
		pos++;
	}

	st_ref[pos].is_non_ref  = 0;
	st_ref[pos].temporal_id = 0;
	st_ref[pos].ref_mode    = REF_TO_PREV_INTRA;
	st_ref[pos].ref_arg     = 0;
	st_ref[pos].repeat      = 0;
	pos++;

	ret = enc_ref_cfg_add_st_cfg(ref, pos, st_ref);

	ret = enc_ref_cfg_validate(ref);

	return ret;
}

enum vc_ret_e enc_ref_cfg_apply_preset(struct enc_ref_cfg_s *ref,
	enum UserEncRefCfgMode mode, struct EncRefParam *para)
{
if (!ref) {
		vc_err_f("enc_ref_cfg_apply_preset: null ref\n");
		return VC_NOK;
	}

	vc_log("applying preset mode %d to ref config\n", mode);

	switch (mode) {
	case IPPP:
		return gen_default_gop_ref_cfg(ref);

	case TSVC2:
	case TSVC3:
	case TSVC4:
		return gen_tsvc_gop_ref_cfg(ref, mode);

	case VI:
		if (!para) {
			vc_err_f("enc_ref_cfg_apply_preset: VI mode requires EncRefParam\n");
			return VC_NOK;
		}
		return gen_smart_gop_ref_cfg(ref, (struct EncRefParam *)para);

	default:
		vc_err_f("enc_ref_cfg_apply_preset: unsupported mode %d\n", mode);
		return VC_NOK;
	}

}
