/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_ENC_REF_PREST_H__
#define __VC_ENC_REF_PREST_H__
#include "osal_types.h"
#include "vc_err.h"

#ifndef NULL
#define NULL 0
#endif
/*
 * reference management system follows the model of H.264/H.265 reference
 * frame management.
 *
 * The reference frame is defined into two type: long-term reference frame and
 * short-refernce frame (lt_ref and st_ref).
 *
 * The lt_ref can be only indexed by long-term reference frame index (lt_idx).
 * The st_ref can be indexed by its temporal id (tid) and previous count.
 *
 * By combining frames with these modes user can define many kinds of reference hierarchy
 * structure. But normally user should use simplified preset hierarchy pattern.
 *
 * The rules for virtual vdpb management is similar to H.264/H.265
 * 1. When one frame is marked as long-term reference frame it will be kept in vdpb until
 *    it is replaced by other frame with the same lt_idx or IDR frame.
 * 2. When one frame is marked as short-term reference frame it will be inert into vdpb when
 *    there is enough storage space. When the number of total sum of long-term and short-term
 *    reference frame excess the vdpb size limit the oldest short-term frame will be removed.
 *    This is call sliding window in H.264.
 */

/* max 4 temporal layer */
#define ENC_MAX_TEMPORAL_LAYER_NUM      4
/* max 4 long-term reference frame */
#define ENC_MAX_LT_REF_NUM              8
#define ENC_MAX_ST_REF_NUM              16
#define ENC_MAX_REF_FRAMES              16
/*
 * Group Of Picture (GOP) config is separated into three parts:
 *
 * 1. Intra / IDR frame config
 *    igop  - the interval of two intra / IDR frames
 *
 * 2. Long-term reference config (struct EncRefLtFrmCfg)
 *
 *    Setup long-term reference index max lt_idx, loop interval and reference
 *    mode for auto long-term reference frame generation. The encoder will
 *    mark frame to be long-term reference frame with given interval.
 *
 *    2.1 lt_idx
 *    The long-term reference frame index is unique identifier for a long-term
 *    reference frame.
 *    The max long-term reference frame index should NOT larger than
 *    max_num_ref_frames in sps.
 *
 *    2.2 lt_gap
 *    When lt_gap is zero the long-term reference frame generation is disabled.
 *    When lt_gap is non-zero (usually 2~3 second interval) then the long-term
 *    reference frame will be generated for error recovery or smart hierarchy.
 *
 *    2.2 lt_delay
 *    The lt_delay is the delay time for generation of long-term reference frame.
 *    The start point of lt_delay is the IDR/intra frame genertaed by igop.
 *
 *    2.4 ref_mode: Long-term refernce frame reference mode
 *    NOTE: temporal id of longterm reference frame is always zero.
 *
 * 3. Short-term reference config (struct EncRefStFrmCfg)
 *
 *    3.1 is_non_ref
 *    The is_non_ref indicated the current frame is reference frame or not.
 *
 *    3.2 temporal_id
 *    The temporal id of the current frame configure.
 *
 *    3.3 ref_mode: cur frm ref kept and is use by cur
 *
 *    Examples:
 *
 */

struct enc_pic_rps_s {
	/* Delta_poc(Picture Order Count)
	 * of this short reference picture relative to
	 * the poc of current picture or index of LTR
	 */
	int ref_poc;
	unsigned int used_by_cur;   /* reference picture used by current picture (1) or not (0).*/
};

#define REF_MODE_MODE_MASK              (0x1F)
#define REF_MODE_ARG_MASK               (0xFFFF0000)

enum enc_ref_mode_e {
	/* max 32 mode in 32-bit */
	/* for default ref global config */
	REF_MODE_GLOBAL,
	REF_TO_PREV_REF_FRM                 = REF_MODE_GLOBAL,
	REF_TO_PREV_ST_REF,
	REF_TO_PREV_LT_REF,
	REF_TO_PREV_INTRA,

	/* for global config with args */
	REF_MODE_GLOBAL_WITH_ARG            = 0x4,
	/* with ref arg as temporal layer id */
	REF_TO_TEMPORAL_LAYER               = REF_MODE_GLOBAL_WITH_ARG,
	/* with ref arg as long-term reference picture index */
	REF_TO_LT_REF_IDX,
	/* with ref arg as short-term reference picture difference frame_num */
	REF_TO_ST_PREV_N_REF,
	REF_MODE_GLOBAL_BUTT,

	/* for lt-ref */
	REF_MODE_LT                         = 0x18,
	REF_TO_ST_REF_SETUP,
	REF_MODE_LT_BUTT,

	/* for st-ref */
	REF_MODE_ST                         = 0x1C,
	REF_TO_LT_REF_SETUP,
	REF_MODE_ST_BUTT,
};

struct EncRefLtFrmCfg {
	int              lt_idx;         /* lt_idx of the reference frame */
	int              temporal_id;    /* temporal_id of the reference frame */
	int              lt_gap;         /* gap between two lt-ref with same lt_idx */
	int              lt_delay;       /* delay offset to igop start frame */
	enum enc_ref_mode_e     ref_mode;
	int              ref_arg;
};

struct EncRefStFrmCfg {
	int              is_non_ref;
	int              temporal_id;
	enum enc_ref_mode_e  ref_mode;
	int              ref_arg;
	int              repeat;
};

struct enc_ref_cfg_s;

enum UserEncRefCfgMode {
	IPPP,
	TSVC2,
	TSVC3,
	TSVC4,
	VI,
	HIR_SKIP,
	BUTT,
};

struct EncRefParam {
	int       gop_len;
	/*used for smartp ref*/
	int      vi_len;

	/*used for skip reg*/
	unsigned int      base_N;
	unsigned int      enh_M;
	unsigned int      pre_en;
};

enum vc_ret_e enc_ref_cfg_apply_preset(struct enc_ref_cfg_s *ref,
	enum UserEncRefCfgMode mode, struct EncRefParam *para);

#endif /*__VC_ENC_REF_CFG_H__*/
