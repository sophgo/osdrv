// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "h264e_codec.h"
#include "vc_bitwrite.h"
#include "vc_common.h"
#include "vc_err.h"

/*
 * H.264 level limitation information
 * Defines maximum performance constraints for each H.264 profile level
 */
struct h264e_level_info {
	enum H264Level       level;        /* Level enumeration */
	int32_t          max_mbps;         /* Maximum macroblock processing speed */
	int32_t          max_mbs;          /* Maximum macroblock count */
	int32_t          max_dpb_mbs;      /* Maximum DPB macroblock count */
	int32_t          max_b;            /* Maximum frame buffer count */
	const char      *name;             /* Level name string (e.g., "1", "4.0") */
};

/*
 * H.264 level constraints table
 * Specifies limits for different H.264 levels (1.0 to 6.2)
 */
struct h264e_level_info level_infos[] = {
	/*  level             max_mbps  max_mbs  max_dpb_mbs  max_b  name  */
	{   H264_LEVEL_1_0,     1485,       99,        396,      64, "1"   },
	{   H264_LEVEL_1_b,     1485,       99,        396,     128, "1.b" },
	{   H264_LEVEL_1_1,     3000,      396,        900,     192, "1.1" },
	{   H264_LEVEL_1_2,     6000,      396,       2376,     384, "1.2" },
	{   H264_LEVEL_1_3,    11880,      396,       2376,     768, "1.3" },
	{   H264_LEVEL_2_0,    11880,      396,       2376,    2000, "2"   },
	{   H264_LEVEL_2_1,    19800,      792,       4752,    4000, "2.1" },
	{   H264_LEVEL_2_2,    20250,     1620,       8100,    4000, "2.2" },
	{   H264_LEVEL_3_0,    40500,     1620,       8100,   10000, "3"   },
	{   H264_LEVEL_3_1,   108000,     3600,      18000,   14000, "3.1" },
	{   H264_LEVEL_3_2,   216000,     5120,      20480,   20000, "3.2" },
	{   H264_LEVEL_4_0,   245760,     8192,      32768,   20000, "4"   },
	{   H264_LEVEL_4_1,   245760,     8192,      32768,   50000, "4.1" },
	{   H264_LEVEL_4_2,   522240,     8704,      34816,   50000, "4.2" },
	{   H264_LEVEL_5_0,   589824,    22080,     110400,  135000, "5"   },
	{   H264_LEVEL_5_1,   983040,    36864,     184320,  240000, "5.1" },
	{   H264_LEVEL_5_2,  2073600,    36864,     184320,  240000, "5.2" },
	{   H264_LEVEL_6_0,  4177920,   139264,     696320,  240000, "6"   },
	{   H264_LEVEL_6_1,  8355840,   139264,     696320,  480000, "6.1" },
	{   H264_LEVEL_6_2, 16711680,   139264,     696320,  800000, "6.2" },
};

/*
 * Check if profile is Fidelity Range Extensions (FRExt) profile
 * FRExt profiles support advanced features like higher bit-depth, 4:2:2 chroma, etc.
 */
static inline int is_FREXT_profile(unsigned int profile_idc)
{
	/* Allow all FRExt tools when no profile is active */
	return (profile_idc == NO_PROFILE ||
			profile_idc == FREXT_HP ||
			profile_idc == FREXT_Hi10P ||
			profile_idc == FREXT_Hi422 ||
			profile_idc == FREXT_Hi444 ||
			profile_idc == FREXT_CAVLC444);
	}

/*
 * Set VUI (Video Usability Information) parameters from config to SPS
 * VUI contains timing, display, and color information
 */
static inline void set_vui_parameters(struct h264e_sps_s *sps, struct h264_vui_s *vui)
{
	struct H264eVui    *h264_vui = &sps->vui;

	/* Determine if VUI parameters are present */
	h264_vui->vui_present = vui->aspect_ratio_info.aspect_ratio_info_present_flag ||
		vui->bitstream_restriction.bitstream_restriction_flag ||
		vui->timing_info.timing_info_present_flag ||
		vui->video_signal_type.video_signal_type_present_flag;

	/* Set aspect ratio information if present */
	if (vui->aspect_ratio_info.aspect_ratio_info_present_flag) {
		h264_vui->aspect_ratio_info_present =
			vui->aspect_ratio_info.aspect_ratio_info_present_flag;
		h264_vui->aspect_ratio_idc = vui->aspect_ratio_info.aspect_ratio_idc;
		h264_vui->overscan_appropriate_flag =
			vui->aspect_ratio_info.overscan_appropriate_flag;
		h264_vui->overscan_info_present = vui->aspect_ratio_info.overscan_info_present_flag;
		h264_vui->sar_width = vui->aspect_ratio_info.sar_width;
		h264_vui->sar_height = vui->aspect_ratio_info.sar_height;
	}

	/* Set bitstream restriction flag */
	if (vui->bitstream_restriction.bitstream_restriction_flag)
		h264_vui->bitstream_restriction =
			vui->bitstream_restriction.bitstream_restriction_flag;

	/* Set timing information if present */
	if (vui->timing_info.timing_info_present_flag) {
		h264_vui->timing_info_present = vui->timing_info.timing_info_present_flag;
		h264_vui->num_units_in_tick = vui->timing_info.num_units_in_tick;
		h264_vui->time_scale = 2 * vui->timing_info.time_scale;
		h264_vui->fixed_frame_rate = vui->timing_info.fixed_frame_rate_flag;
	}

	/* Set video signal type information if present */
	if (vui->video_signal_type.video_signal_type_present_flag) {
		h264_vui->signal_type_present =
			vui->video_signal_type.video_signal_type_present_flag;
		h264_vui->vidformat = vui->video_signal_type.video_format;
		h264_vui->fullrange = vui->video_signal_type.video_full_range_flag;
		h264_vui->color_description_present =
			vui->video_signal_type.colour_description_present_flag;
		h264_vui->colorprim = vui->video_signal_type.colour_primaries;
		h264_vui->colortrc = vui->video_signal_type.transfer_characteristics;
		h264_vui->colmatrix = vui->video_signal_type.matrix_coefficients;
	}
}

/*
 * Identify the minimum H.264 level required for given resolution
 * Compares macroblock count against level constraints and adjusts level if needed
 */
static enum H264Level identify_level(struct vc_enc_set_cfg_s *enc_cfg, enum H264Level level_idc)
{
	int32_t aligned_w = VC_ALIGN(enc_cfg->prep.width, 16);
	int32_t aligned_h = VC_ALIGN(enc_cfg->prep.height, 16);
	int32_t mbs = (aligned_w * aligned_h) >> 8;  /* Calculate macroblock count */
	int32_t i;
	int32_t min_level = 10;

	/* Find minimum level that supports the macroblock count */
	for (i = 0; i < (int32_t)VC_ARRAY_SIZE(level_infos); i++) {
		if (level_infos[i].max_mbs >= mbs) {
			min_level = level_infos[i].level;

			/* Adjust level upward if current is too low, except for level 1.b */
			if (min_level > (int32_t)level_idc &&
				min_level != H264_LEVEL_1_b) {
				level_idc = min_level;
				h264e_dbg_ps("set level to %s\n", level_infos[i].name);
			}
			break;
		}
	}

	return level_idc;
}

/*
 * Set H.264 Sequence Parameter Set (SPS) values
 * Initializes SPS based on encoding configuration, profile, and level
 */
void h264e_set_sps(struct h264e_ctx_s *ctx, struct h264e_sps_s *sps, int sps_id)
{
	static const int sub_width_c[4] = { 1, 2, 2, 1};
	static const int sub_height_c[4] = { 1, 2, 1, 1};
	struct vc_enc_set_cfg_s *enc_cfg =  ctx->cfg;
	struct vc_enc_h264_cfg_s *h264 = &enc_cfg->codec.h264;
	struct EncRefInfo *info = enc_ref_cfg_get_dpb_info(enc_cfg->ref_cfg);
	unsigned int i;
	int frext_profile = ((h264->profile == FREXT_HP) ||
							(h264->profile == FREXT_Hi10P) ||
							(h264->profile == FREXT_Hi422) ||
							(h264->profile == FREXT_Hi444) ||
							(h264->profile == FREXT_CAVLC444));
	unsigned int auto_crop_right = VC_ALIGN(enc_cfg->prep.width, 16) - enc_cfg->prep.width;
	unsigned int auto_crop_bottom = VC_ALIGN(enc_cfg->prep.height, 16) - enc_cfg->prep.height;

	/* Sequence Parameter Set initialization */
	vc_assert(sps != NULL);

	/* Set profile and level - calculated based on config and resolution */
	sps->profile_idc = h264->profile;
	sps->level_idc = identify_level(enc_cfg, h264->level);

	/* Initialize constraint flags based on profile */
	sps->constrained_set0_flag = 0;
	sps->constrained_set1_flag = 0;
	sps->constrained_set2_flag = 0;
	sps->constrained_set3_flag = 0;
	sps->constrained_set4_flag = 0;
	sps->constrained_set5_flag = 0;

	/* Set constraint flags according to profile type */
	switch (sps->profile_idc) {
	case BASELINE : {
		sps->constrained_set0_flag = 1;
		sps->constrained_set1_flag = 1;
	} break;
	case MAIN : {
		sps->constrained_set1_flag = 1;
	} break;
	default : {
		;
	} break;
	}

	/* Handle special level 1.b and FRExt intra-only profile cases */
	if ((sps->level_idc == 9) && !is_FREXT_profile(sps->profile_idc)) {
		sps->constrained_set3_flag = 1;
		sps->level_idc = 11;
	} else if (frext_profile && h264->intra_profile) {
		sps->constrained_set3_flag = 1;
	} else {
		sps->constrained_set3_flag = 0;
	}

	osal_memset(&sps->vui, 0, sizeof(struct H264eVui));

	/* Parameter Set ID */
	sps->sps_id = sps_id;

	/* Fidelity Range Extensions (FRExt) configuration */
	sps->bit_depth_luma_minus8   = 0;
	sps->bit_depth_chroma_minus8 = 0;
	sps->lossless_qpprime_flag = 0;

	/* Frame numbering and POC configuration */
	sps->log2_max_frame_num_minus4 = 12;
	sps->log2_max_poc_lsb_minus4 = 12;

	/* Picture Order Count (POC) type 0 configuration */
	sps->pic_order_cnt_type = 0;
	sps->num_ref_frames_in_pic_order_cnt_cycle = 1;
	sps->delta_pic_order_always_zero_flag = 0;
	sps->offset_for_non_ref_pic = 0;
	sps->offset_for_top_to_bottom_field = 0;

	/* Set reference frame offsets */
	for (i  = 0; i < sps->num_ref_frames_in_pic_order_cnt_cycle; i++)
		sps->offset_for_ref_frame[i] = 2;

	/* Number of reference frames from DPB size */
	sps->num_ref_frames = info->dpb_size;

	/* Allow gaps in frame number values */
	sps->gaps_in_frame_num_value_allowed_flag = 1;

	/* Frame format: progressive frame only */
	sps->frame_mbs_only = 1;

	/* Picture size in macroblocks (aligned to 16x16) */
	sps->pic_width_in_mbs_minus1  = (VC_ALIGN(enc_cfg->prep.width, 16) >> 4) - 1;
	sps->pic_height_in_mbs_minus1 = ((VC_ALIGN(enc_cfg->prep.height, 16) >> 4) /
		(2 - sps->frame_mbs_only)) - 1;

	/* MB adaptive frame field disabled */
	sps->mb_adaptive_frame_field_flag = 0;

	/* VUI parameters: aspect ratio */
	sps->vui.vui_present = h264->h264_vui.aspect_ratio_info.aspect_ratio_info_present_flag;
	sps->chroma_format_idc = 1;  /* 4:2:0 chroma subsampling */
	sps->separate_colour_plane_flag = 0;
	sps->direct8x8_inference = (h264->h264_trans.u32_inter_trans_mode == 2 ||
			h264->h264_trans.u32_intra_trans_mode == 2) ? 1 : 0;

	/* Set all VUI parameters */
	set_vui_parameters(sps, &h264->h264_vui);

	/* Handle automatic frame cropping */
	if (auto_crop_right || auto_crop_bottom) {
		sps->cropping_flag = 1;
		sps->crop.left = 0;
		sps->crop.top = 0;
		sps->crop.right =  (auto_crop_right / sub_width_c[sps->chroma_format_idc]);
		sps->crop.bottom = (auto_crop_bottom / (sub_height_c[sps->chroma_format_idc] *
						(2 - sps->frame_mbs_only)));
		if (auto_crop_right % sub_width_c[sps->chroma_format_idc])
			vc_err("automatic frame cropping (width) not possible\n");

		if (auto_crop_bottom % (sub_height_c[sps->chroma_format_idc] *
			(2 - sps->frame_mbs_only))) {
			vc_err("automatic frame cropping (height) not possible\n");
		}
	} else {
		sps->cropping_flag = 0;
	}
}

/*
 * Set H.264 Picture Parameter Set (PPS) values
 * Initializes PPS based on SPS and encoding configuration
 */
void h264e_set_pps(struct h264e_ctx_s *ctx, struct h264e_sps_s *sps, struct h264e_pps_s *pps, int pps_id)
{
	struct vc_enc_set_cfg_s *enc_cfg =  ctx->cfg;
	struct vc_enc_h264_cfg_s *h264 = &enc_cfg->codec.h264;
	unsigned int i;

	/* Reference to SPS and PPS ID */
	pps->sps_id = sps->sps_id;
	pps->pps_id = pps_id;

	/* Entropy coding mode: CABAC vs CAVLC */
	pps->entropy_coding_mode = (h264->h264_entropy.entropy_enc_mode_i ||
		h264->h264_entropy.entropy_enc_mode_i);

	/* Transform 8x8 mode: enabled for High Profile */
	pps->transform_8x8_mode_flag = (h264->h264_trans.u32_inter_trans_mode == 2 ||
	h264->h264_trans.u32_intra_trans_mode == 2) ? 1 : 0;

	/* Scaling matrix present flags: not used */
	pps->pic_scaling_matrix_present_flag = 0;
	for (i = 0; i < 12; i++)
		pps->pic_scaling_list_present_flag[i] = 0;

	/* Bottom field POC: not used (progressive frame only) */
	pps->bottom_field_pic_order_in_frame_present = 0;
	pps->num_slice_groups_minus1 = 0;

	/* Default reference list sizes */
	pps->num_ref_idx_l0_default_active_minus1 = 0;  /* L0: 1 reference */
	pps->num_ref_idx_l1_default_active_minus1 = 0;  /* L1: 1 reference */

	/* Weighted prediction: disabled */
	pps->weighted_pred_flag  = 0;
	pps->weighted_bipred_idc = 0;

	/* Picture initialization QP and QS */
	pps->pic_init_qp_minus26 = 0;
	pps->pic_init_qs_minus26 = 0;

	/* Chroma QP offset */
	pps->chroma_qp_index_offset = h264->h264_trans.chroma_qp_index_offset;
	pps->cb_qp_index_offset = pps->cr_qp_index_offset = pps->chroma_qp_index_offset;

	/* Deblocking filter control: present if any parameter is non-zero */
	pps->deblocking_filter_control_present_flag =
			(h264->h264_dblk.slice_alpha_c0_offset_div2 ||
			h264->h264_dblk.slice_beta_offset_div2 ||
			h264->h264_dblk.disable_deblocking_filter_idc);

	/* Constrained intra prediction: from config */
	pps->constrained_intra_pred_flag = h264->constrained_intra_pred_mode;

	/* Redundant picture count: disabled */
	pps->redundant_pic_cnt_present_flag = 0;
}

/*
 * Encode H.264 VUI (Video Usability Information) into bitstream
 * VUI contains timing, display, and color information
 */
static void h264e_code_vui(struct vc_write_ctx_s *bs, struct H264eVui *vui)
{
	if (vui->vui_present) {
		/* Aspect ratio information */
		H264E_WRITE_CODE(bs, vui->aspect_ratio_info_present, 1,
			"aspect_ratio_info_present");
		if (vui->aspect_ratio_info_present) {
			H264E_WRITE_CODE(bs, vui->aspect_ratio_idc, 8, "aspect_ratio_idc");
			if (vui->aspect_ratio_idc == H264_EXTENDED_SAR) {
				H264E_WRITE_CODE(bs, vui->sar_width, 16, "sar_width");
				H264E_WRITE_CODE(bs, vui->sar_height, 16, "sar_height");
			}
		}

		/* Overscan information */
		H264E_WRITE_CODE(bs, vui->overscan_info_present, 1, "overscan_info_present");
		if (vui->overscan_info_present) {
			H264E_WRITE_CODE(bs, vui->overscan_appropriate_flag, 1,
				"overscan_appropriate_flag");
		}

		/* Video signal type information */
		H264E_WRITE_CODE(bs, vui->signal_type_present, 1, "signal_type_present");
		if (vui->signal_type_present) {
			H264E_WRITE_CODE(bs, vui->vidformat, 3, "vidformat");
			H264E_WRITE_CODE(bs, vui->fullrange, 1, "fullrange");
			H264E_WRITE_CODE(bs, vui->color_description_present, 1,
				"color_description_present");
			if (vui->color_description_present) {
				H264E_WRITE_CODE(bs, vui->colorprim, 8, "colorprim");
				H264E_WRITE_CODE(bs, vui->colortrc, 8, "colortrc");
				H264E_WRITE_CODE(bs, vui->colmatrix, 8, "colmatrix");
			}
		}

		/* Chroma location information */
		H264E_WRITE_CODE(bs, vui->chroma_loc_info_present, 1, "chroma_loc_info_present");
		if (vui->chroma_loc_info_present) {
			H264E_WRITE_UVLC(bs, vui->chroma_loc_top, "chroma_loc_top");
			H264E_WRITE_UVLC(bs, vui->chroma_loc_bottom, "chroma_loc_bottom");
		}

		/* Timing information */
		H264E_WRITE_CODE(bs, vui->timing_info_present, 1, "timing_info_present");
		if (vui->timing_info_present) {
			H264E_WRITE_CODE(bs, vui->num_units_in_tick >> 16, 16, "num_units_in_tick");
			H264E_WRITE_CODE(bs, vui->num_units_in_tick & 0xffff,
				16, "num_units_in_tick");
			H264E_WRITE_CODE(bs, vui->time_scale >> 16, 16, "time_scale");
			H264E_WRITE_CODE(bs, vui->time_scale & 0xffff, 16, "time_scale");
			H264E_WRITE_CODE(bs, vui->fixed_frame_rate, 1, "fixed_frame_rate");
		}

		/* HRD parameters */
		H264E_WRITE_CODE(bs, vui->nal_hrd_parameters_present, 1,
			"nal_hrd_parameters_present");
		H264E_WRITE_CODE(bs, vui->vcl_hrd_parameters_present, 1,
			"vcl_hrd_parameters_present");

		/* Picture structure information */
		H264E_WRITE_CODE(bs, vui->pic_struct_present, 1, "pic_struct_present");

		/* Bitstream restriction information */
		H264E_WRITE_CODE(bs, vui->bitstream_restriction, 1, "bitstream_restriction");
		if (vui->bitstream_restriction) {
			H264E_WRITE_CODE(bs, vui->motion_vectors_over_pic_boundaries, 1,
							"motion_vectors_over_pic_boundaries");
			H264E_WRITE_UVLC(bs, vui->max_bytes_per_pic_denom,
				"max_bytes_per_pic_denom");
			H264E_WRITE_UVLC(bs, vui->max_bits_per_mb_denom,
				"max_bits_per_mb_denom");
			H264E_WRITE_UVLC(bs, vui->log2_max_mv_length_horizontal,
				"log2_max_mv_length_horizontal");
			H264E_WRITE_UVLC(bs, vui->log2_max_mv_length_vertical,
				"log2_max_mv_length_vertical");
			H264E_WRITE_UVLC(bs, vui->num_reorder_frames, "num_reorder_frames");
			H264E_WRITE_UVLC(bs, vui->max_dec_frame_buffering,
				"max_dec_frame_buffering");
		}
	}
}

/*
 * Encode H.264 Sequence Parameter Set (SPS) into bitstream
 * Writes all SPS fields including profile, level, picture size, and VUI information
 */
void h264e_code_sps(struct vc_write_ctx_s *bs, struct h264e_sps_s *sps)
{
	unsigned int i;

	/* Profile and level information */
	H264E_WRITE_CODE(bs, sps->profile_idc, 8, "SPS: profile_idc");
	H264E_WRITE_FLAG(bs, sps->constrained_set0_flag, "SPS: constrained_set0_flag");
	H264E_WRITE_FLAG(bs, sps->constrained_set1_flag, "SPS: constrained_set1_flag");
	H264E_WRITE_FLAG(bs, sps->constrained_set2_flag, "SPS: constrained_set2_flag");
	H264E_WRITE_FLAG(bs, sps->constrained_set3_flag, "SPS: constrained_set3_flag");
	H264E_WRITE_CODE(bs, 0, 4, "SPS: reserved_zero_4bits");
	H264E_WRITE_CODE(bs, sps->level_idc, 8, "SPS: level_idc");
	H264E_WRITE_UVLC(bs, sps->sps_id, "SPS: seq_parameter_set_id");

	/* Fidelity Range Extensions (FRExt) information */
	if (is_FREXT_profile(sps->profile_idc)) {
		H264E_WRITE_UVLC(bs, sps->chroma_format_idc, "SPS: chroma_format_idc");
		H264E_WRITE_UVLC(bs, sps->bit_depth_luma_minus8, "SPS: bit_depth_luma_minus8");
		H264E_WRITE_UVLC(bs, sps->bit_depth_chroma_minus8, "SPS: bit_depth_chroma_minus8");
		H264E_WRITE_FLAG(bs, sps->lossless_qpprime_flag,
			"SPS: lossless_qpprime_y_zero_flag");
		H264E_WRITE_FLAG(bs, sps->seq_scaling_matrix_present_flag,
			"SPS: seq_scaling_matrix_present_flag");
	}

	/* Frame numbering and POC (Picture Order Count) */
	H264E_WRITE_UVLC(bs, sps->log2_max_frame_num_minus4, "SPS: log2_max_frame_num_minus4");
	H264E_WRITE_UVLC(bs, sps->pic_order_cnt_type, "SPS: pic_order_cnt_type");

	/* POC type 0 parameters */
	if (sps->pic_order_cnt_type == 0) {
		H264E_WRITE_UVLC(bs, sps->log2_max_poc_lsb_minus4,
			"SPS: log2_max_pic_order_cnt_lsb_minus4");
	}
	/* POC type 1 parameters */
	else if (sps->pic_order_cnt_type == 1) {
		H264E_WRITE_FLAG(bs, sps->delta_pic_order_always_zero_flag,
			"SPS: delta_pic_order_always_zero_flag");
		H264E_WRITE_SVLC(bs, sps->offset_for_non_ref_pic, "SPS: offset_for_non_ref_pic");
		H264E_WRITE_SVLC(bs, sps->offset_for_top_to_bottom_field,
			"SPS: offset_for_top_to_bottom_field");
		H264E_WRITE_UVLC(bs, sps->num_ref_frames_in_pic_order_cnt_cycle,
					"SPS: num_ref_frames_in_pic_order_cnt_cycle");
		for (i = 0; i < sps->num_ref_frames_in_pic_order_cnt_cycle; i++)
			H264E_WRITE_SVLC(bs, sps->offset_for_ref_frame[i],
				"SPS: offset_for_ref_frame");
	}

	/* Reference frame management */
	H264E_WRITE_UVLC(bs, sps->num_ref_frames, "SPS: num_ref_frames");
	H264E_WRITE_FLAG(bs, sps->gaps_in_frame_num_value_allowed_flag,
		"SPS: gaps_in_frame_num_value_allowed_flag");

	/* Picture size and frame type */
	H264E_WRITE_UVLC(bs, sps->pic_width_in_mbs_minus1, "SPS: pic_width_in_mbs_minus1");
	H264E_WRITE_UVLC(bs, sps->pic_height_in_mbs_minus1, "SPS: pic_height_in_map_units_minus1");
	H264E_WRITE_FLAG(bs, sps->frame_mbs_only, "SPS: frame_mbs_only_flag");

	if (!sps->frame_mbs_only)
		H264E_WRITE_FLAG(bs, sps->mb_adaptive_frame_field_flag,
			"SPS: mb_adaptive_frame_field_flag");

	/* Direct inference and cropping */
	H264E_WRITE_FLAG(bs, sps->direct8x8_inference, "SPS: direct_8x8_inference_flag");
	H264E_WRITE_FLAG(bs, sps->cropping_flag, "SPS: frame_cropping_flag");

	if (sps->cropping_flag) {
		H264E_WRITE_UVLC(bs, sps->crop.left, "SPS: frame_crop_left_offset");
		H264E_WRITE_UVLC(bs, sps->crop.right, "SPS: frame_crop_right_offset");
		H264E_WRITE_UVLC(bs, sps->crop.top, "SPS: frame_crop_top_offset");
		H264E_WRITE_UVLC(bs, sps->crop.bottom, "SPS: frame_crop_bottom_offset");
	}

	/* VUI (Video Usability Information) */
	H264E_WRITE_FLAG(bs, sps->vui.vui_present, "SPS: vui_parameters_present_flag");

	if (sps->vui.vui_present)
		h264e_code_vui(bs, &sps->vui);

	vc_writer_trailing(bs);
}

/*
 * Encode H.264 Picture Parameter Set (PPS) into bitstream
 * Writes all PPS fields including reference lists, QP, and coding modes
 */
void h264e_code_pps(struct vc_write_ctx_s *bs, struct h264e_pps_s *pps, int profile_idc)
{
	/* PPS ID and SPS reference */
	H264E_WRITE_UVLC(bs, pps->pps_id, "PPS: pic_parameter_set_id");
	H264E_WRITE_UVLC(bs, pps->sps_id, "PPS: seq_parameter_set_id");

	/* Entropy coding and prediction */
	H264E_WRITE_FLAG(bs, pps->entropy_coding_mode, "PPS: entropy_coding_mode_flag");
	H264E_WRITE_FLAG(bs, pps->bottom_field_pic_order_in_frame_present,
					"PPS: bottom_field_pic_order_in_frame_present_flag");
	H264E_WRITE_UVLC(bs, pps->num_slice_groups_minus1, "PPS: num_slice_groups_minus1");

	/* Reference list default sizes */
	H264E_WRITE_UVLC(bs, pps->num_ref_idx_l0_default_active_minus1,
					"PPS: num_ref_idx_l0_default_active_minus1");
	H264E_WRITE_UVLC(bs, pps->num_ref_idx_l1_default_active_minus1,
					"PPS: num_ref_idx_l1_default_active_minus1");

	/* Weighted prediction mode */
	H264E_WRITE_FLAG(bs, pps->weighted_pred_flag, "PPS: weighted_pred_flag");
	H264E_WRITE_CODE(bs, pps->weighted_bipred_idc, 2, "PPS: profilweighted_bipred_idc_idc");

	/* Initial QP and QS */
	H264E_WRITE_SVLC(bs, pps->pic_init_qp_minus26, "PPS: pic_init_qp_minus26");
	H264E_WRITE_SVLC(bs, pps->pic_init_qs_minus26, "PPS: pic_init_qs_minus26");

	/* Chroma QP offset */
	if (is_FREXT_profile(profile_idc))
		vc_writer_put_se(bs, pps->cb_qp_index_offset);
	else
		vc_writer_put_se(bs, pps->chroma_qp_index_offset);

	/* Deblocking and constraint flags */
	H264E_WRITE_FLAG(bs, pps->deblocking_filter_control_present_flag,
					"PPS: deblocking_filter_control_present_flag");
	H264E_WRITE_FLAG(bs, pps->constrained_intra_pred_flag,
					"PPS: constrained_intra_pred_flag");
	H264E_WRITE_FLAG(bs, pps->redundant_pic_cnt_present_flag,
					"PPS: redundant_pic_cnt_present_flag");

	/* FRExt extensions */
	if (is_FREXT_profile(profile_idc)) {
		H264E_WRITE_FLAG(bs, pps->transform_8x8_mode_flag,
			"PPS: transform_8x8_mode_flag");
		H264E_WRITE_FLAG(bs, pps->pic_scaling_matrix_present_flag,
			"PPS: pic_scaling_matrix_present_flag");
		H264E_WRITE_SVLC(bs, pps->cr_qp_index_offset,
			"PPS: second_chroma_qp_index_offset");
	}

	vc_writer_trailing(bs);
}

/*
 * Insert SEI (Supplemental Enhancement Information) message into bitstream
 * SEI messages provide additional information beyond video coding syntax
 */
unsigned int h264e_insert_sei(void *dst, unsigned char uuid[16],
						const void *payload, int type, int size, int pkt_size)
{
	const unsigned char *src = (unsigned char *)payload;
	struct vc_write_ctx_s bs;
	struct vc_write_ctx_s *bit = &bs;
	int uuid_size = 16;
	int payload_size = size + uuid_size;
	int sei_size = 0;
	int i;

	h264e_dbg_sei("write sei to pkt\n");

	vc_writer_init(bit, dst, pkt_size);

	/* NAL unit start code and header */
	vc_writer_put_raw_bits(bit, 0, 24);                    /* start_code_prefix 00 00 00 */
	vc_writer_put_raw_bits(bit, 1, 8);                     /* 01 */
	vc_writer_put_raw_bits(bit, 0, 1);                     /* forbidden_zero_bit */
	vc_writer_put_raw_bits(bit, NALU_PRIORITY_DISPOSABLE, 2); /* nal_ref_idc */
	vc_writer_put_raw_bits(bit, H264_NALU_TYPE_SEI, 5);   /* nal_unit_type = SEI */

	/* SEI payload type */
	for (i = 0; i <= type - 255; i += 255)
		H264E_WRITE_CODE(bit, 0xff, 8, "");
	H264E_WRITE_CODE(bit, type - i, 8, "");

	/* SEI payload size */
	for (i = 0; i <= payload_size - 255; i += 255)
		H264E_WRITE_CODE(bit, 0xff, 8, "");
	H264E_WRITE_CODE(bit, payload_size - i, 8, "");

	/* UUID and payload data */
	for (i = 0; i < uuid_size; i++)
		H264E_WRITE_CODE(bit, uuid[i], 8, "");
	for (i = 0; i < size; i++)
		H264E_WRITE_CODE(bit, src[i], 8, "");

	vc_writer_trailing(bit);

	sei_size = vc_writer_bytes(bit);

	h264e_dbg_sei("sei data length %u\n", sei_size);

	return sei_size;
}

/*
 * Write H.264 NAL unit header
 * Specifies NAL unit type and priority level
 */
void h264e_write_nal_type(struct vc_write_ctx_s *bs, enum h264_nalu_type_e nal_type, int nal_reference_idc)
{
	vc_writer_put_bits(bs, 0, 1);                 /* forbidden_zero_bit */
	vc_writer_put_bits(bs, nal_reference_idc, 2); /* nal_ref_idc */
	vc_writer_put_bits(bs, nal_type, 5);          /* nal_unit_type */
}

static const unsigned char start_code[4] = {0x0, 0x0, 0x0, 0x1};  /* NAL unit start code prefix */

/*
 * Write H.264 SPS into header buffer
 * Generates complete SPS NAL unit with start code and syntax
 */
static enum vc_ret_e h264e_write_sps(struct h264e_ctx_s *ctx, struct h264e_sps_s *sps)
{
	struct vc_write_ctx_s bs;

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	if (!ctx->hdr_buf) {
		vc_err("hdr buf is NULL\n");
		return VC_NOK;
	}

	/* Set SPS parameters from configuration */
	h264e_set_sps(ctx, sps, 0);

	/* Write start code and NAL unit */
	osal_memcpy(&ctx->hdr_buf[ctx->hdr_size], start_code, 4);
	ctx->hdr_size += 4;
	vc_writer_init(&bs, &ctx->hdr_buf[ctx->hdr_size], ctx->hdr_buf_len - ctx->hdr_size);
	h264e_write_nal_type(&bs, H264_NALU_TYPE_SPS, NALU_PRIORITY_HIGHEST);
	h264e_code_sps(&bs, sps);

	/* Update header size tracking */
	ctx->hdr_size_wo_startcode += vc_writer_bytes(&bs);
	ctx->hdr_size += vc_writer_bytes(&bs);
	return VC_OK;
}

/*
 * Write H.264 PPS into header buffer
 * Generates complete PPS NAL unit with start code and syntax
 */
static enum vc_ret_e h264e_write_pps(struct h264e_ctx_s *ctx, struct h264e_pps_s *pps)
{
	struct vc_write_ctx_s bs;
	int offset = VC_ALIGN(ctx->hdr_size, 16);  /* Align PPS to 16-byte boundary */

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	if (!ctx->hdr_buf) {
		vc_err("hdr buf is NULL\n");
		return VC_NOK;
	}

	/* Set PPS parameters from SPS and configuration */
	h264e_set_pps(ctx, &ctx->sps, pps, 0);

	/* Write start code and NAL unit */
	osal_memcpy(&ctx->hdr_buf[offset], start_code, 4);
	ctx->hdr_size += 4;
	vc_writer_init(&bs, &ctx->hdr_buf[offset + 4], ctx->hdr_buf_len - offset);
	h264e_write_nal_type(&bs, H264_NALU_TYPE_PPS, NALU_PRIORITY_HIGHEST);
	h264e_code_pps(&bs, pps, ctx->sps.profile_idc);

	/* Update header size tracking */
	ctx->hdr_size_wo_startcode += vc_writer_bytes(&bs);
	ctx->hdr_size += vc_writer_bytes(&bs);
	return VC_OK;
}

/*
 * Generate H.264 parameter set information (SPS + PPS)
 * Creates both SPS and PPS NAL units and stores offset/length information
 */
enum vc_ret_e h264e_gen_ps_info(struct h264e_ctx_s *ctx, struct vc_hdr_pack_s *hdr)
{
	struct h264e_sps_s *sps = &ctx->sps;
	struct h264e_pps_s *pps = &ctx->pps;

	/* Initialize header tracking */
	ctx->hdr_size = 0;
	ctx->hdr_size_wo_startcode = 0;

	/* Generate and store SPS */
	hdr[0].offset = 0;
	h264e_write_sps(ctx, sps);
	hdr[0].len = ctx->hdr_size;
	hdr[0].nal_type = NAL_SPS;

	/* Generate and store PPS */
	hdr[1].offset = VC_ALIGN(ctx->hdr_size, 16);
	h264e_write_pps(ctx, pps);
	hdr[1].len = ctx->hdr_size - hdr[0].len;
	hdr[1].nal_type = NAL_PPS;

	return VC_OK;
}

