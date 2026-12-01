// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "h265e_codec.h"
#include "vc_bitwrite.h"
#include "vc_enc_ref.h"
#include "vc_common.h"

/* Initialize Profile-Tier-Level (PTL) structure
 * PTL defines encoding capability: profile type, coding tier (Main/High), and level (3.0-6.2)
 * Profile: 0=MAIN, 1=MAIN10 (10-bit); Tier: 0=MAIN tier, 1=HIGH tier (higher bitrate allowed)
 */
 void init_profile_tier_level(struct ProfileTierLevel *profile_tier_level, struct vc_enc_h265_cfg_s *h265)
{
	int i;

	profile_tier_level->profile_space = 0;
	profile_tier_level->tier_flag = h265->tier;
	profile_tier_level->level_idc = h265->level;
	profile_tier_level->profile_idc = h265->profile;
	for (i = 0; i < 32; i++)
		profile_tier_level->profile_compatibility_flag[i] = 0;
	profile_tier_level->profile_compatibility_flag[h265->profile] = 1;
	if (profile_tier_level->profile_idc == PROFILE_NAME_MAIN) {
		/* A Profile::MAIN10 decoder can always decode Profile::MAIN */
		profile_tier_level->profile_compatibility_flag[PROFILE_NAME_MAIN10] = 1;
	}

	profile_tier_level->progressive_source_flag = 0;
	profile_tier_level->interlaced_source_flag = 0;
	profile_tier_level->non_packed_constraint_flag = 0;
	profile_tier_level->frame_only_constraint_flag = 0;
}

/* Initialize Reference Picture Set (RPS) list structure
 * RPS: contains short-term reference picture indices and their display order differences (POC delta)
 * Currently unimplemented (num_short_term_ref_pic_sets = 0), so the loop never executes
 * RPS is used for inter prediction to specify which previous frames can be referenced
 */
static void init_rps(struct h265e_ctx_s *ctx,  struct h265e_sps_s *sps)
{
	int i, j;
	struct RPSList *rps_list = &sps->rps_list;

	osal_memset(rps_list, 0x0, sizeof(struct RPSList));
	rps_list->num_short_term_ref_pic_sets = 0; //no used

	for (i = 0; i < rps_list->num_short_term_ref_pic_sets - 1; i++) {
		int num_neg = 0;
		int num_pos = 0;
		struct ref_picture_set_s *rps = &rps_list->rps[i];

		rps->num_of_pictures = 1;
		rps->num_ref_idc = 0;
		for (j = 0; j < rps->num_of_pictures; j++) {
			rps->delta_poc[j] = -1;
			rps->used[j] = 1;
			num_neg++;
		}
		rps->num_negative_pics = num_neg;
		rps->num_positive_pics = num_pos;

		rps->inter_rps_prediction = 0;
	}
		
}

enum vc_ret_e h265e_set_vps(struct h265e_ctx_s *ctx, struct h265e_vps_s *vps)
{
	struct vc_enc_set_cfg_s *enc_cfg =  ctx->cfg;
	struct EncRefInfo *ref_info = enc_ref_cfg_get_dpb_info(enc_cfg->ref_cfg);
	int i;

	vps->vps_video_parameter_set_id = 0;
	vps->vps_max_sub_layers_minus1 = 0;
	for (i = 0; i < vps->vps_max_sub_layers_minus1 + 1; i++) {
		vps->vps_max_dec_pic_buffering_minus1[i] = ref_info->dpb_size;
		vps->vps_num_reorder_pics[i] = 0;
		vps->vps_max_latency_increase_plus1[i] = 0;
	}

	vps->vps_max_op_sets_minus1 = 0;
	vps->vps_timing_info_present_flag = 0;
	vps->vps_temporal_id_nesting_flag = ((vps->vps_max_sub_layers_minus1 == 0)) ? 1 : 0;
	vps->vps_num_hrd_parameters = 0;
	init_profile_tier_level(&vps->pc_ptl.general_ptl, &enc_cfg->codec.h265);
	return VC_OK;
}

uint8_t hevc_sub_height_c[] = {
    1, 2, 1, 1
};

/* Set Sequence Parameter Set (SPS) - sequence-level H.265 encoding parameters
 * SPS defines: picture dimensions, CU/TU sizes, bit depths, reference picture management
 * H.265 CU max size is 64x64 (vs H.264's 16x16 macroblock), providing better compression for large images
 */
enum vc_ret_e h265e_set_sps(struct h265e_ctx_s *ctx,  struct h265e_sps_s *sps, struct h265e_vps_s *vps)
{

	struct vc_enc_set_cfg_s *enc_cfg =  ctx->cfg;
	struct vc_enc_h265_cfg_s *h265 = &enc_cfg->codec.h265;
	struct h265_vui_s  *vui = &h265->h265_vui;
	int i;
	int min_cu_size = 0;
	int log2_min_cu_size = 0;
	int min_cu_depth = 0;
	struct EncRefInfo *ref_info = enc_ref_cfg_get_dpb_info(enc_cfg->ref_cfg);
	int  divisor = 0;

	enc_cfg->codec.h265.dbp_size = ref_info->dpb_size + 1;

	init_rps(ctx, sps);

	sps->vps_video_parameter_set_id = 0;
	sps->sps_seq_parameter_set_id = 0;
	sps->sps_max_sub_layers_minus1 = vps->vps_max_sub_layers_minus1;
	for (i = 0; i < sps->sps_max_sub_layers_minus1 + 1; i++) {
		sps->sps_max_dec_pic_buffering_minus1[i] = vps->vps_max_dec_pic_buffering_minus1[i];
		sps->sps_num_reorder_pics[i] = vps->vps_num_reorder_pics[i];
		sps->sps_max_latency_increase_plus1[i] = vps->vps_max_latency_increase_plus1[i];
	}

	sps->sps_temporal_id_nesting_flag = (sps->sps_max_sub_layers_minus1 == 0) ? 1 : 0;
	osal_memcpy(&sps->pc_ptl.general_ptl, &vps->pc_ptl.general_ptl, sizeof(struct ProfileTierLevel));

	sps->chroma_format_idc = CHROMA_420;
	sps->conf_win.conformance_window_flag = 1;
	sps->conf_win.conf_win_left_offset = 0;
	sps->conf_win.conf_win_right_offset = 0;
	sps->conf_win.conf_win_top_offset = 0;
	sps->conf_win.conf_win_bottom_offset = 0;
	sps->bit_depths[0] = h265->bit_depth_luma;
	sps->bit_depths[1] = h265->bit_depth_chroma;
	sps->bits_for_poc = 8;
	sps->max_cu_width = 64;
	sps->max_cu_height = 64;
	divisor = hevc_sub_height_c[sps->chroma_format_idc];
	min_cu_depth = sps->max_cu_width >> (h265->max_cu_depths - 1);
	sps->pic_width_in_luma_samples = VC_ALIGN(enc_cfg->prep.width, min_cu_depth);
	sps->pic_height_in_luma_samples = VC_ALIGN(enc_cfg->prep.height, min_cu_depth);
	sps->log2_diff_max_min_coding_block_size = h265->max_cu_depths - 1;
	min_cu_size = sps->max_cu_width >> (sps->log2_diff_max_min_coding_block_size);
	while (min_cu_size > 1) {
		min_cu_size >>= 1;
		log2_min_cu_size++;
	}
	if ((enc_cfg->prep.width % min_cu_depth) != 0) {
        uint32_t padsize = 0;
        uint32_t rem = enc_cfg->prep.width % min_cu_depth;
        padsize = min_cu_depth - rem;

        sps->conf_win.conf_win_right_offset = padsize /  divisor;
    }

    if ((enc_cfg->prep.height % min_cu_depth) != 0) {
        uint32_t padsize = 0;
        uint32_t rem = enc_cfg->prep.height % min_cu_depth;

        padsize = min_cu_depth - rem;
        sps->conf_win.conf_win_bottom_offset = padsize / divisor;
    }

	sps->log2_min_coding_block_size_minus3 = log2_min_cu_size - 3;

	sps->m_uiQuadtreeTULog2MaxSize = 4;
	sps->log2_min_transform_block_size_minus2 = 0;

	sps->max_transform_hierarchy_depth_inter = 1;
	sps->max_transform_hierarchy_depth_intra = 1;

	sps->scaling_list_enabled_flag = 0;
	sps->pcm_enable_flag = 0;
	sps->amp_enable_flag = h265->amp_enable;
	sps->sao_enable_flag = h265->h265_sao.slice_sao_luma_flag ||
		h265->h265_sao.slice_sao_chroma_flag;
	sps->long_term_ref_pics_present_flag = 0;
	sps->sps_temporal_mvp_enable_flag = h265->tmvp_enable;
	sps->sps_strong_intra_smoothing_enable_flag =
		h265->h265_pu.strong_intra_smoothing_enabled_flag;
	sps->vui_parameters_present_flag = vui->timing_info.timing_info_present_flag ||
					vui->aspect_ratio_info.aspect_ratio_info_present_flag ||
					vui->video_signal_type.video_signal_type_present_flag ||
					vui->bitstream_restriction.bitstream_restriction_flag;
	sps->vui = vui;
	sps->pcm_log2_max_size = 5;
	sps->pcm_log2_min_size = 3;
	sps->pcm_loop_filter_disable_flag = 0;
	if (ref_info->max_lt_cnt) {
		sps->num_long_term_ref_pic_sps = ref_info->max_lt_cnt;
		sps->long_term_ref_pics_present_flag = 1;
		sps->sps_temporal_mvp_enable_flag = 0; /*lt tmvp must disable*/
	}
	return VC_OK;
}

/* Set Picture Parameter Set (PPS) - picture-level encoding parameters
 * PPS defines: reference picture lists, QP offsets, deblocking filter settings, entropy coding mode
 * PPS is configured per picture and can override SPS defaults with more fine-grained control
 */
enum vc_ret_e h265e_set_pps(struct h265e_ctx_s *ctx,  struct h265e_pps_s *pps, struct h265e_sps_s *sps)
{

	struct vc_enc_set_cfg_s *enc_cfg =  ctx->cfg;
	struct vc_enc_h265_cfg_s *h265 = &enc_cfg->codec.h265;

	pps->sps_seq_parameter_set_id = 0;
	pps->pps_pic_parameter_set_id = 0;
	pps->dependent_slice_segments_enable_falg = 0;
	pps->output_flag_present_flag = 0;
	pps->num_extra_slice_header_bits = 0;
	pps->sign_data_hiding_enabled_flag = 0;
	pps->cabac_init_present_flag = 0;
	pps->num_ref_idx_l0_default_active = 1;
	pps->num_ref_idx_l1_default_active = 1;
	pps->pic_init_qp_minus26 = 0;
	pps->constrained_intra_pred = h265->h265_pu.constrained_intra_pred_flag;
	pps->use_transform_skip = 0;
	if (enc_cfg->rc.rc_mode != RC_MODE_FIXQP) {
		pps->use_dealt_qp = 1;
		if (enc_cfg->hw.rc_lcu_Level_rc)
			pps->max_cu_qp_dealt_depth = 2;
	} else {
		pps->use_dealt_qp = 0;
		pps->max_cu_qp_dealt_depth = 0;
	}

	pps->pps_cb_qp_offset = h265->h265_trans.cb_qp_offset;
	pps->pps_cr_qp_offset = h265->h265_trans.cr_qp_offset;
	pps->weighted_pred_flag = 0;
	pps->weighted_bipred_flag = 0;
	pps->transquant_bypass_enable_flag = 0;
	pps->tiles_enabled_flag = 0;
	pps->entropy_coding_sync_enabled_flag = 0;
	pps->loop_filter_across_slices_enabled_flag = 1;
	pps->pps_deblocking_filter_disabled_flag =
		h265->h265_dblk.slice_deblocking_filter_disabled_flag;
	pps->pps_scaling_list_data_present_flag = 0;
	pps->lists_modification_present_flag = 0;
	pps->log2_parallel_merge_level_minus2 = 0;
	pps->slice_segment_header_extension_present_flag = 0;
	pps->pps_tc_offset_div2 = h265->h265_dblk.slice_tc_offset_div2;
	pps->pps_beta_offset_div2 = h265->h265_dblk.slice_beta_offset_div2;
	pps->deblocking_filter_control_present_flag =
		pps->deblocking_filter_override_enabled_flag ||
		pps->pps_deblocking_filter_disabled_flag ||
		pps->pps_tc_offset_div2 != 0 ||
		pps->pps_beta_offset_div2 != 0;
	return VC_OK;
}

/* Encode Profile-Tier-Level (PTL) information to bitstream
 * PTL specifies encoder capabilities: profile (Main/Main10), tier (Main/High), level (1.0-6.2)
 * Written to NAL unit header for decoder capability matching and bitstream validation
 */
static void code_profile_tier(struct vc_write_ctx_s *bs, const struct ProfileTierLevel *ptl)
#define PTL_TRACE_TEXT(txt) txt
{
	int j;

	H265E_WRITE_CODE(bs, ptl->profile_space, 2,      PTL_TRACE_TEXT("profile_space"));
	H265E_WRITE_FLAG(bs, ptl->tier_flag == LEVEL_TIER_HIGH, PTL_TRACE_TEXT("tier_flag"));
	H265E_WRITE_CODE(bs, (int)ptl->profile_idc, 5,   PTL_TRACE_TEXT("profile_idc"));
	for (j = 0; j < 32; j++)
		H265E_WRITE_FLAG(bs, ptl->profile_compatibility_flag[j],
						PTL_TRACE_TEXT("profile_compatibility_flag[][j]"));

	H265E_WRITE_FLAG(bs, ptl->progressive_source_flag,
		PTL_TRACE_TEXT("progressive_source_flag"));
	H265E_WRITE_FLAG(bs, ptl->interlaced_source_flag,
		PTL_TRACE_TEXT("interlaced_source_flag"));
	H265E_WRITE_FLAG(bs, ptl->non_packed_constraint_flag,
		PTL_TRACE_TEXT("non_packed_constraint_flag"));
	H265E_WRITE_FLAG(bs, ptl->frame_only_constraint_flag,
		PTL_TRACE_TEXT("frame_only_constraint_flag"));

	{
		/*Reserved zero bits: total 43 bits (16+16+11) for future extension*/
		H265E_WRITE_CODE(bs, 0x0000, 16, PTL_TRACE_TEXT("reserved_zero_43bits[0..15]"));
		H265E_WRITE_CODE(bs, 0x0000, 16, PTL_TRACE_TEXT("reserved_zero_43bits[16..31]"));
		H265E_WRITE_CODE(bs, 0x000, 11, PTL_TRACE_TEXT("reserved_zero_43bits[32..42]"));
	}
	H265E_WRITE_FLAG(bs, 0,   PTL_TRACE_TEXT("inbld_flag"));
#undef PTL_TRACE_TEXT
}

static void code_ptl(struct vc_write_ctx_s *bs, const struct TComPTL *pc_ptl,
		unsigned char profile_present_flag, int max_num_subLayers_minus1)
{
	int i = 0;

	if (profile_present_flag)
		code_profile_tier(bs, &pc_ptl->general_ptl);    // Write profile/tier ID

	H265E_WRITE_CODE(bs,  (int)pc_ptl->general_ptl.level_idc, 8, "general_level_idc");
	vc_assert(max_num_subLayers_minus1 == 0); // Multi-layer not implemented

	for (i = 0; i < max_num_subLayers_minus1; i++) {
		H265E_WRITE_FLAG(bs,  pc_ptl->sub_layer_profile_present_flag[i],
			"sub_jsent_flag[i]");
		H265E_WRITE_FLAG(bs,  pc_ptl->sub_layer_level_present_flag[i],   "sub_jnt_flag[i]");
	}

	if (max_num_subLayers_minus1 > 0) {
		for (i = max_num_subLayers_minus1; i < 8; i++)
			H265E_WRITE_CODE(bs, 0, 2, "reserved_zero_2bits");
	}

	for (i = 0; i < max_num_subLayers_minus1; i++) {
		if (pc_ptl->sub_layer_profile_present_flag[i])
			code_profile_tier(bs, &pc_ptl->sub_layer_ptl[i]);  // sub_layer_...

		if (pc_ptl->sub_layer_level_present_flag[i])
			H265E_WRITE_CODE(bs, (int)(pc_ptl->sub_layer_ptl[i].level_idc),
						8, "sub_layer_level_idc[i]");
	}
}

/* Encode Reference Picture Set (RPS) to bitstream
 * RPS specifies which previous pictures are used for motion prediction (inter prediction)
 * Contains: short-term reference pictures with POC (Picture Order Count) deltas
 * Note: Inter-RPS prediction not implemented (asserts inter_rps_prediction == 0)
 */
static void code_short_term_ref_pic_set(struct vc_write_ctx_s *bs,
	const struct ref_picture_set_s *rps,  int idx)
{
	int j;

	if (idx > 0)
		H265E_WRITE_FLAG(bs, rps->inter_rps_prediction,
			"inter_ref_pic_set_prediction_flag");
	vc_assert(rps->inter_rps_prediction == 0);
	{
		int prev = 0;

		H265E_WRITE_UVLC(bs, rps->num_negative_pics, "num_negative_pics");
		H265E_WRITE_UVLC(bs, rps->num_positive_pics, "num_positive_pics");

		for (j = 0 ; j < rps->num_negative_pics; j++) {
			H265E_WRITE_UVLC(bs, prev - rps->delta_poc[j] - 1, "delta_poc_s0_minus1");
			prev = rps->delta_poc[j];
			H265E_WRITE_FLAG(bs, rps->used[j], "used_by_curr_pic_s0_flag");
		}
		prev = 0;
		for (j = rps->num_negative_pics; j < rps->num_positive_pics +
			rps->num_positive_pics;  j++) {
			H265E_WRITE_UVLC(bs, rps->delta_poc[j] - prev - 1, "delta_poc_s1_minus1");
			prev = rps->delta_poc[j];
			H265E_WRITE_FLAG(bs, rps->used[j], "used_by_curr_pic_s1_flag");
		}
	}
}

static void code_vui(struct vc_write_ctx_s *bs, const struct h265_vui_s *vui)
{
	H265E_WRITE_FLAG(bs, vui->aspect_ratio_info.aspect_ratio_info_present_flag, "aspect_ratio_info_present_flag");
	if (vui->aspect_ratio_info.aspect_ratio_info_present_flag) {
		H265E_WRITE_CODE(bs, vui->aspect_ratio_info.aspect_ratio_idc,
			8, "aspect_ratio_idc");
		if (vui->aspect_ratio_info.aspect_ratio_idc == 255) {
			H265E_WRITE_CODE(bs, vui->aspect_ratio_info.sar_width, 16, "sar_width");
			H265E_WRITE_CODE(bs, vui->aspect_ratio_info.sar_height, 16, "sar_height");
		}
	}
	H265E_WRITE_FLAG(bs, vui->aspect_ratio_info.overscan_info_present_flag,
		"overscan_info_present_flag");

	if (vui->aspect_ratio_info.overscan_info_present_flag)
		H265E_WRITE_FLAG(bs, vui->aspect_ratio_info.overscan_appropriate_flag,
			 "overscan_appropriate_flag");

	H265E_WRITE_FLAG(bs, vui->video_signal_type.video_signal_type_present_flag,
		"video_signal_type_present_flag");
	if (vui->video_signal_type.video_signal_type_present_flag) {
		const struct vui_video_signal_type *vsig_type = &vui->video_signal_type;

		H265E_WRITE_CODE(bs, vsig_type->video_format, 3, "video_format");
		H265E_WRITE_FLAG(bs, vsig_type->video_full_range_flag, "video_full_range_flag");
		H265E_WRITE_FLAG(bs, vsig_type->colour_description_present_flag,
			"colour_description_present_flag");
		if (vsig_type->colour_description_present_flag) {
			H265E_WRITE_CODE(bs, vsig_type->colour_primaries, 8, "colour_primaries");
			H265E_WRITE_CODE(bs, vsig_type->transfer_characteristics, 8,
				"transfer_characteristics");
			H265E_WRITE_CODE(bs, vsig_type->matrix_coefficients, 8, "matrix_coefficients");
		}
	}

	H265E_WRITE_FLAG(bs, 0, "chroma_loc_info_present_flag");

	H265E_WRITE_FLAG(bs, 0,
		"neutral_chroma_indication_flag");
	H265E_WRITE_FLAG(bs, 0, "field_seq_flag");
	H265E_WRITE_FLAG(bs, 0, "frame_field_info_present_flag");
	H265E_WRITE_FLAG(bs, 0, "default_display_window_flag");

	H265E_WRITE_FLAG(bs, vui->timing_info.timing_info_present_flag,
		"vui_timing_info_present_flag ");
	if (vui->timing_info.timing_info_present_flag) {
		const struct vui_h265_timing_info_s *timing_info = &vui->timing_info;

		H265E_WRITE_CODE(bs, timing_info->num_units_in_tick >> 16, 16, "vui_num_units_in_tick");
		H265E_WRITE_CODE(bs, timing_info->num_units_in_tick, 16, "vui_num_units_in_tick");
		H265E_WRITE_CODE(bs, timing_info->time_scale >> 16, 16, "vui_time_scale");
		H265E_WRITE_CODE(bs, timing_info->time_scale, 16, "vui_time_scale");

		H265E_WRITE_FLAG(bs, !!timing_info->num_ticks_poc_diff_one_minus1,
			"vui_poc_proportional_to_timing_flag");
		if (!!timing_info->num_ticks_poc_diff_one_minus1) {
			H265E_WRITE_UVLC(bs, timing_info->num_ticks_poc_diff_one_minus1,
					"vui_num_ticks_poc_diff_one_minus1");
		}
		H265E_WRITE_FLAG(bs, 0, "hrd_parameters_present_flag");
	}
	H265E_WRITE_FLAG(bs, vui->bitstream_restriction.bitstream_restriction_flag,
		"bitstream_restriction_flag");
	if (vui->bitstream_restriction.bitstream_restriction_flag) {

		H265E_WRITE_FLAG(bs, 0, "tiles_fixed_structure_flag");
		H265E_WRITE_FLAG(bs, 0,
						"motion_vectors_over_pic_boundaries_flag");
		H265E_WRITE_FLAG(bs, 0,
			"restricted_ref_pic_lists_flag");
		H265E_WRITE_UVLC(bs, 0,
			"min_spatial_segmentation_idc");
		H265E_WRITE_UVLC(bs, 0, "max_bytes_per_pic_denom");
		H265E_WRITE_UVLC(bs, 0, "max_bits_per_mincu_denom");
		H265E_WRITE_UVLC(bs, 0, "log2_max_mv_length_horizontal");
		H265E_WRITE_UVLC(bs, 0, "log2_max_mv_length_vertical");
	}
}

/* Encode Sequence Parameter Set (SPS) to bitstream
 * SPS contains picture dimensions, CU/TU configuration, reference picture constraints, and optional VUI
 * Written after VPS and before PPS in parameter set sequence
 */
static void code_sps(struct vc_write_ctx_s *bs, const struct h265e_sps_s *sps)
{

	const enum ChromaFormat format                = sps->chroma_format_idc;
	const unsigned char chroma_enabled               = (format != CHROMA_400);
	const int sub_layer_ordering_info_present_flag = 1;
	unsigned char sps_extension_present_flag = 0;
	const struct RPSList *rps_list = &sps->rps_list;
	unsigned int i;

	H265E_WRITE_CODE(bs, sps->vps_video_parameter_set_id, 4, "sps_video_parameter_set_id");
	H265E_WRITE_CODE(bs, sps->sps_max_sub_layers_minus1, 3, "sps_max_sub_layers_minus1");
	H265E_WRITE_FLAG(bs, sps->sps_temporal_id_nesting_flag ? 1 : 0,
		"sps_temporal_id_nesting_flag");
	code_ptl(bs, &sps->pc_ptl, 1, sps->sps_max_sub_layers_minus1);
	H265E_WRITE_UVLC(bs, sps->sps_seq_parameter_set_id, "sps_seq_parameter_set_id");
	H265E_WRITE_UVLC(bs, (int)sps->chroma_format_idc, "chroma_format_idc");
	if (format == CHROMA_444)
		H265E_WRITE_FLAG(bs, 0, "separate_colour_plane_flag");

	H265E_WRITE_UVLC(bs, sps->pic_width_in_luma_samples, "pic_width_in_luma_samples");
	H265E_WRITE_UVLC(bs, sps->pic_height_in_luma_samples, "pic_height_in_luma_samples");
	H265E_WRITE_FLAG(bs, sps->conf_win.conformance_window_flag, "conformance_window_flag");

	if (sps->conf_win.conformance_window_flag) {
		H265E_WRITE_UVLC(bs, sps->conf_win.conf_win_left_offset,
			"conf_win_left_offset");
		H265E_WRITE_UVLC(bs, sps->conf_win.conf_win_right_offset,
			"conf_win_right_offset");
		H265E_WRITE_UVLC(bs, sps->conf_win.conf_win_top_offset,
			"conf_win_top_offset");
		H265E_WRITE_UVLC(bs, sps->conf_win.conf_win_bottom_offset,
			"conf_win_bottom_offset");
	}

	H265E_WRITE_UVLC(bs, sps->bit_depths[0] - 8, "bit_depth_luma_minus8");
	H265E_WRITE_UVLC(bs, chroma_enabled ? (sps->bit_depths[1] - 8) : 0,
		"bit_depth_chroma_minus8");
	H265E_WRITE_UVLC(bs, sps->bits_for_poc - 4, "log2_max_pic_order_cnt_lsb_minus4");
	H265E_WRITE_FLAG(bs, sub_layer_ordering_info_present_flag,
		"sps_sub_layer_ordering_info_present_flag");
	for (i = 0; i <= sps->sps_max_sub_layers_minus1; i++) {
		H265E_WRITE_UVLC(bs, sps->sps_max_dec_pic_buffering_minus1[i],
			"sps_max_dec_pic_buffering_minus1[i]");
		H265E_WRITE_UVLC(bs, sps->sps_num_reorder_pics[i], "sps_max_num_reorder_pics[i]");
		H265E_WRITE_UVLC(bs, sps->sps_max_latency_increase_plus1[i],
			"sps_max_latency_increase_plus1[i]");
	}
	vc_assert(sps->max_cu_width == sps->max_cu_height);
	H265E_WRITE_UVLC(bs, sps->log2_min_coding_block_size_minus3,
		"log2_min_luma_coding_block_size_minus3");
	H265E_WRITE_UVLC(bs, sps->log2_diff_max_min_coding_block_size,
					"log2_diff_max_min_luma_coding_block_size");
	H265E_WRITE_UVLC(bs, sps->log2_min_transform_block_size_minus2,
					"log2_min_luma_transform_block_size_minus2");
	H265E_WRITE_UVLC(bs, sps->m_uiQuadtreeTULog2MaxSize -
				sps->log2_min_transform_block_size_minus2 - 2,
				"log2_diff_max_min_luma_transform_block_size");
	H265E_WRITE_UVLC(bs, sps->max_transform_hierarchy_depth_inter - 1,
		"max_transform_hierarchy_depth_inter");
	H265E_WRITE_UVLC(bs, sps->max_transform_hierarchy_depth_intra - 1,
		"max_transform_hierarchy_depth_intra");
	H265E_WRITE_FLAG(bs, sps->scaling_list_enabled_flag ? 1 : 0,
		"scaling_list_enabled_flag");
	vc_assert(sps->scaling_list_enabled_flag == 0);

	H265E_WRITE_FLAG(bs, sps->amp_enable_flag ? 1 : 0, "amp_enabled_flag");
	H265E_WRITE_FLAG(bs, sps->sao_enable_flag ? 1 : 0,
		"sample_adaptive_offset_enabled_flag");
	H265E_WRITE_FLAG(bs, sps->pcm_enable_flag ? 1 : 0, "pcm_enabled_flag");
	vc_assert(sps->pcm_enable_flag == 0);

	vc_assert(sps->sps_max_sub_layers_minus1 + 1 > 0);

	H265E_WRITE_UVLC(bs, rps_list->num_short_term_ref_pic_sets,
		"num_short_term_ref_pic_sets");
	for (i = 0; i < (unsigned int)rps_list->num_short_term_ref_pic_sets; i++) {
		const struct ref_picture_set_s *rps = &rps_list->rps[i];

		code_short_term_ref_pic_set(bs, rps, i);
	}
	H265E_WRITE_FLAG(bs, sps->long_term_ref_pics_present_flag ? 1 : 0,
		"long_term_ref_pics_present_flag");

	if (sps->long_term_ref_pics_present_flag) {
		H265E_WRITE_UVLC(bs, sps->num_long_term_ref_pic_sps, "num_long_term_ref_pics_sps");
		for (i = 0; i < sps->num_long_term_ref_pic_sps; i++) {
			H265E_WRITE_CODE(bs, sps->lt_ref_pic_poc_lsb_sps[i],
				sps->bits_for_poc, "lt_ref_pic_poc_lsb_sps");
			H265E_WRITE_FLAG(bs, sps->used_by_curr_pic_lt_sps_flag[i],
				"used_by_curr_pic_lt_sps_flag[i]");
		}
	}

	H265E_WRITE_FLAG(bs, sps->sps_temporal_mvp_enable_flag  ? 1 : 0,
		"sps_temporal_mvp_enabled_flag");
	H265E_WRITE_FLAG(bs, sps->sps_strong_intra_smoothing_enable_flag,
		"strong_intra_smoothing_enable_flag");
	H265E_WRITE_FLAG(bs, sps->vui_parameters_present_flag, "vui_parameters_present_flag");

	if (sps->vui_parameters_present_flag)
		code_vui(bs, sps->vui);

	H265E_WRITE_FLAG(bs, (sps_extension_present_flag ? 1 : 0), "sps_extension_present_flag");
	vc_writer_trailing(bs);
}

static void code_pps(struct vc_write_ctx_s *bs, const struct h265e_pps_s *pps)
{
	unsigned char pps_extension_present_flag = 0;

	H265E_WRITE_UVLC(bs, pps->pps_pic_parameter_set_id, "pps_pic_parameter_set_id");
	H265E_WRITE_UVLC(bs, pps->sps_seq_parameter_set_id, "pps_seq_parameter_set_id");
	H265E_WRITE_FLAG(bs, pps->dependent_slice_segments_enable_falg ? 1 : 0,
					"dependent_slice_segments_enabled_flag");
	H265E_WRITE_FLAG(bs, pps->output_flag_present_flag ? 1 : 0, "output_flag_present_flag");
	H265E_WRITE_CODE(bs, pps->num_extra_slice_header_bits, 3, "num_extra_slice_header_bits");
	H265E_WRITE_FLAG(bs, pps->sign_data_hiding_enabled_flag, "sign_data_hiding_enabled_flag");
	H265E_WRITE_FLAG(bs, pps->cabac_init_present_flag ? 1 : 0, "cabac_init_present_flag");
	H265E_WRITE_UVLC(bs, pps->num_ref_idx_l0_default_active - 1,
		"num_ref_idx_l0_default_active_minus1");
	H265E_WRITE_UVLC(bs, pps->num_ref_idx_l1_default_active - 1,
		"num_ref_idx_l1_default_active_minus1");

	H265E_WRITE_SVLC(bs, pps->pic_init_qp_minus26, "init_qp_minus26");
	H265E_WRITE_FLAG(bs, pps->constrained_intra_pred ? 1 : 0,
		"constrained_intra_pred_flag");
	H265E_WRITE_FLAG(bs, pps->use_transform_skip ? 1 : 0,  "transform_skip_enabled_flag");
	H265E_WRITE_FLAG(bs, pps->use_dealt_qp ? 1 : 0, "cu_qp_delta_enabled_flag");
	if (pps->use_dealt_qp)
		H265E_WRITE_UVLC(bs, pps->max_cu_qp_dealt_depth, "diff_cu_qp_delta_depth");

	H265E_WRITE_SVLC(bs, pps->pps_cb_qp_offset, "pps_cb_qp_offset");
	H265E_WRITE_SVLC(bs, pps->pps_cr_qp_offset, "pps_cr_qp_offset");

	H265E_WRITE_FLAG(bs, pps->pps_slice_chroma_qp_offsets_present_flag ? 1 : 0,
		"pps_slice_chroma_qp_offsets_present_flag");

	H265E_WRITE_FLAG(bs, pps->weighted_pred_flag ? 1 : 0,  "weighted_pred_flag");
	H265E_WRITE_FLAG(bs, pps->weighted_bipred_flag ? 1 : 0, "weighted_bipred_flag");
	H265E_WRITE_FLAG(bs, pps->transquant_bypass_enable_flag  ? 1 : 0,
		"transquant_bypass_enabled_flag");
	H265E_WRITE_FLAG(bs, pps->tiles_enabled_flag             ? 1 : 0, "tiles_enabled_flag");
	H265E_WRITE_FLAG(bs, pps->entropy_coding_sync_enabled_flag ? 1 : 0,
		"entropy_coding_sync_enabled_flag");

	H265E_WRITE_FLAG(bs, pps->loop_filter_across_slices_enabled_flag ? 1 : 0,
					"pps_loop_filter_across_slices_enabled_flag");
	H265E_WRITE_FLAG(bs, pps->deblocking_filter_control_present_flag ? 1 : 0,
					"deblocking_filter_control_present_flag");

	if (pps->deblocking_filter_control_present_flag) {
		H265E_WRITE_FLAG(bs, pps->deblocking_filter_override_enabled_flag ? 1 : 0,
						"deblocking_filter_override_enabled_flag");
		H265E_WRITE_FLAG(bs, pps->pps_deblocking_filter_disabled_flag ? 1 : 0,
						"pps_deblocking_filter_disabled_flag");
		if (!pps->pps_deblocking_filter_disabled_flag) {
			H265E_WRITE_SVLC(bs, pps->pps_beta_offset_div2, "pps_beta_offset_div2");
			H265E_WRITE_SVLC(bs, pps->pps_tc_offset_div2, "pps_tc_offset_div2");
		}
	}
	H265E_WRITE_FLAG(bs, pps->pps_scaling_list_data_present_flag ? 1 : 0,
					"pps_scaling_list_data_present_flag");
	vc_assert(pps->pps_scaling_list_data_present_flag == 0);

	H265E_WRITE_FLAG(bs, pps->lists_modification_present_flag,
		"lists_modification_present_flag");
	H265E_WRITE_UVLC(bs, pps->log2_parallel_merge_level_minus2,
		"log2_parallel_merge_level_minus2");
	H265E_WRITE_FLAG(bs, pps->slice_segment_header_extension_present_flag ? 1 : 0,
		"slice_segment_header_extension_present_flag");

	H265E_WRITE_FLAG(bs, (pps_extension_present_flag ? 1 : 0), "pps_extension_present_flag");

	vc_writer_trailing(bs);
}

void code_vps(struct vc_write_ctx_s *bs, const struct h265e_vps_s *vps)
{
	unsigned int i;
	const unsigned char subLayer_ordering_info_present_flag = 1;
	unsigned int ops_idx;

	H265E_WRITE_CODE(bs, vps->vps_video_parameter_set_id, 4, "vps_video_parameter_set_id");
	H265E_WRITE_FLAG(bs, 1, "vps_base_layer_internal_flag");
	H265E_WRITE_FLAG(bs, 1, "vps_base_layer_available_flag");
	H265E_WRITE_CODE(bs, 0, 6, "vps_max_layers_minus1");
	H265E_WRITE_CODE(bs, vps->vps_max_sub_layers_minus1, 3, "vps_max_sub_layers_minus1");
	H265E_WRITE_FLAG(bs, vps->vps_temporal_id_nesting_flag, "vps_temporal_id_nesting_flag");
	vc_assert(vps->vps_max_sub_layers_minus1 > 0 || vps->vps_temporal_id_nesting_flag);
	H265E_WRITE_CODE(bs, 0xffff, 16, "vps_reserved_0xffff_16bits");
	code_ptl(bs, &vps->pc_ptl, 1, vps->vps_max_sub_layers_minus1);

	H265E_WRITE_FLAG(bs, subLayer_ordering_info_present_flag,
					"vps_sub_layer_ordering_info_present_flag");

	for (i = 0; i <= vps->vps_max_sub_layers_minus1; i++) {
		H265E_WRITE_UVLC(bs, vps->vps_max_dec_pic_buffering_minus1[i],
						"vps_max_dec_pic_buffering_minus1[i]");
		H265E_WRITE_UVLC(bs, vps->vps_num_reorder_pics[i],
						"vps_max_num_reorder_pics[i]");
		H265E_WRITE_UVLC(bs, vps->vps_max_latency_increase_plus1[i],
						"vps_max_latency_increase_plus1[i]");
	}

	vc_assert(vps->vps_num_hrd_parameters <= MAX_VPS_NUM_HRD_PARAMETERS);
	vc_assert(vps->vps_max_nuh_reserved_zero_layer_id <
		MAX_VPS_NUH_RESERVED_ZERO_LAYER_ID_PLUS1);

	H265E_WRITE_CODE(bs, vps->vps_max_nuh_reserved_zero_layer_id,  6, "vps_max_layer_id");
	H265E_WRITE_UVLC(bs, vps->vps_max_op_sets_minus1, "vps_num_layer_sets_minus1");

	for (ops_idx = 1; ops_idx <= (vps->vps_max_op_sets_minus1); ops_idx++) {
		for (i = 0; i <= vps->vps_max_nuh_reserved_zero_layer_id; i++) {
			H265E_WRITE_FLAG(bs, vps->layer_id_included_flag[ops_idx][i] ? 1 : 0,
							"layer_id_included_flag[opsIdx][i]");
		}
	}
	H265E_WRITE_FLAG(bs, vps->vps_timing_info_present_flag, "vps_timing_info_present_flag");
	if (vps->vps_timing_info_present_flag) {
		H265E_WRITE_CODE(bs, vps->vps_num_units_in_tick, 32, "vps_num_units_in_tick");
		H265E_WRITE_CODE(bs, vps->vps_time_scale, 32, "vps_time_scale");
		H265E_WRITE_FLAG(bs, vps->vps_poc_proportional_to_timing_flag,
			"vps_poc_proportional_to_timing_flag");
		if (vps->vps_poc_proportional_to_timing_flag) {
			H265E_WRITE_UVLC(bs, vps->vps_num_ticks_poc_diff_one_minus1,
						"vps_num_ticks_poc_diff_one_minus1");
		}
		H265E_WRITE_UVLC(bs, vps->vps_num_hrd_parameters, "vps_num_hrd_parameters");
	}
	H265E_WRITE_FLAG(bs, 0, "vps_extension_flag");
	vc_writer_trailing(bs);
}

void h265e_write_nal_type (struct vc_write_ctx_s *bs, enum NalUnitType nal_type)
{
	vc_writer_put_bits(bs, 0, 1);	/* forbidden_zero_bit */
	vc_writer_put_bits(bs, nal_type, 6); /* nal_unit_type */
	vc_writer_put_bits(bs, 0, 6);	/* nuh_reserved_zero_6bits */
	vc_writer_put_bits(bs, 1, 3);	/* nuh_temporal_id_plus1 */
}

static const unsigned char start_code[4] = {0x0, 0x0, 0x0, 0x1};
static enum vc_ret_e h265e_write_vps(struct h265e_ctx_s *ctx, struct h265e_vps_s *vps)
{
	struct vc_write_ctx_s bs;

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	if (!ctx->hdr_buf) {
		vc_err("hdr buf is NULL\n");
		return VC_NOK;
	}
	h265e_set_vps(ctx, vps);
	osal_memcpy(&ctx->hdr_buf[ctx->hdr_size], start_code, 4);
	ctx->hdr_size += 4;
	vc_writer_init(&bs, &ctx->hdr_buf[ctx->hdr_size], ctx->hdr_buf_len - ctx->hdr_size);
	h265e_write_nal_type(&bs, NAL_UNIT_VPS);
	code_vps(&bs, vps);
	ctx->hdr_size_wo_startcode += vc_writer_bytes(&bs);
	ctx->hdr_size += vc_writer_bytes(&bs);
	ctx->hdr_offset = VC_ALIGN(ctx->hdr_size, 16);
	return VC_OK;
}

static enum vc_ret_e h265e_write_sps(struct h265e_ctx_s *ctx, struct h265e_sps_s *sps)
{
	struct vc_write_ctx_s bs;
	int start_size = ctx->hdr_size;
	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	if (!ctx->hdr_buf) {
		vc_err("hdr buf is NULL\n");
		return VC_NOK;
	}
	h265e_set_sps(ctx, sps, &ctx->vps);
	osal_memcpy(&ctx->hdr_buf[ctx->hdr_offset], start_code, 4);
	ctx->hdr_size += 4;
	vc_writer_init(&bs, &ctx->hdr_buf[ctx->hdr_offset + 4], ctx->hdr_buf_len - ctx->hdr_offset);
	h265e_write_nal_type(&bs, NAL_UNIT_SPS);
	code_sps(&bs, sps);
	ctx->hdr_size_wo_startcode += vc_writer_bytes(&bs);
	ctx->hdr_size += vc_writer_bytes(&bs);
	ctx->hdr_offset = VC_ALIGN(ctx->hdr_offset + ctx->hdr_size - start_size, 16);
	return VC_OK;
}

static enum vc_ret_e h265e_write_pps(struct h265e_ctx_s *ctx, struct h265e_pps_s *pps)
{
	struct vc_write_ctx_s bs;

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	if (!ctx->hdr_buf) {
		vc_err("hdr buf is NULL\n");
		return VC_NOK;
	}
	h265e_set_pps(ctx, pps, &ctx->sps);
	osal_memcpy(&ctx->hdr_buf[ctx->hdr_offset], start_code, 4);
	ctx->hdr_size += 4;
	vc_writer_init(&bs, &ctx->hdr_buf[ctx->hdr_offset + 4], ctx->hdr_buf_len - ctx->hdr_offset);
	h265e_write_nal_type(&bs, NAL_UNIT_PPS);
	code_pps(&bs, pps);
	ctx->hdr_size_wo_startcode += vc_writer_bytes(&bs);
	ctx->hdr_size += vc_writer_bytes(&bs);
	return VC_OK;
}

enum vc_ret_e h265e_gen_ps_info(struct h265e_ctx_s *ctx, struct vc_hdr_pack_s *hdr)
{
	struct h265e_vps_s *vps = &ctx->vps;
	struct h265e_sps_s *sps = &ctx->sps;
	struct h265e_pps_s *pps = &ctx->pps;

	ctx->hdr_size = 0;
	ctx->hdr_size_wo_startcode = 0;
	hdr[0].offset = 0;
	h265e_write_vps(ctx, vps);
	hdr[0].len = ctx->hdr_size;
	hdr[0].nal_type = NAL_VPS;
	hdr[1].offset = ctx->hdr_offset;
	h265e_write_sps(ctx, sps);
	hdr[1].len = ctx->hdr_size - hdr[0].len;
	hdr[1].nal_type = NAL_SPS;
	hdr[2].offset = ctx->hdr_offset;
	h265e_write_pps(ctx, pps);
	hdr[2].len = ctx->hdr_size - hdr[0].len - hdr[1].len;
	hdr[2].nal_type = NAL_PPS;
	return VC_OK;
}

static enum vc_ret_e h265e_sei_write(struct vc_write_ctx_s *bs, unsigned char uuid[16],
			       const unsigned char *payload, int payload_size,
			       int payload_type)
{
	int i = 0;
	int uuid_len = H265E_UUID_LENGTH;
	int data_len = payload_size;

	h265e_dbg_func("enter\n");

	if (bs->buffered_bits)
		vc_writer_trailing(bs);

	payload_size += uuid_len;

	for (i = 0; i <= payload_type - 255; i += 255)
		H265E_WRITE_CODE(bs, 0xff, 8, "");

	H265E_WRITE_CODE(bs, payload_type - i, 8, "");

	for (i = 0; i <= payload_size - 255; i += 255)
		H265E_WRITE_CODE(bs, 0xff, 8, "");

	H265E_WRITE_CODE(bs, payload_size - i, 8, "");

	for (i = 0; i < uuid_len; i++)
		H265E_WRITE_CODE(bs, uuid[i], 8, "");

	for (i = 0; i < data_len; i++)
		H265E_WRITE_CODE(bs, (unsigned int) payload[i], 8, " ");
	vc_writer_trailing(bs);
	h265e_dbg_func("leave\n");
	return VC_OK;
}

unsigned int h265e_insert_sei(void *dst, unsigned char uuid[16], const void *payload,
			 int size, int pkt_size)
{
	struct vc_write_ctx_s bs;

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	osal_memcpy(dst, (void *)start_code, 4);
	dst += 4;
	vc_writer_init(&bs, dst,  pkt_size - 4);
	h265e_write_nal_type(&bs, NAL_UNIT_PREFIX_SEI);
	h265e_sei_write(&bs, uuid, payload, size, H265_SEI_USER_DATA_UNREGISTERED);
	return vc_writer_bytes(&bs) + 4;
}

