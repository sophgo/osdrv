/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "h265e_codec.h"
#include "h2645_type.h"
#include "h265_type.h"
#include "vc_common.h"
#include "vc_packet.h"
#include "rc_kernel/rc_kernel.h"
#include "rc_kernel/float_point/float_point.h"

#define MAPPING_TLB_SIZE 58
const uint8_t auc_chroma_scale[NUM_CHROMA_FORMAT][MAPPING_TLB_SIZE] = {
	{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
	21, 22, 23, 24, 25, 26, 27, 28, 29, 29, 30, 31, 32, 33, 33, 34, 34, 35, 35,
	36, 36, 37, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51},
	{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
	21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39,
	40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 51, 51, 51, 51, 51, 51 },
	{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
	21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39,
	40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 51, 51, 51, 51, 51, 51 }
};

static inline int32_t get_scaled_chroma_qp(int32_t unscaled_chroma_qp,
	const enum ChromaFormat ch_fmt)
{
	return auc_chroma_scale[ch_fmt][VC_CLIP3(0, (MAPPING_TLB_SIZE - 1), unscaled_chroma_qp)];
}

/* Check if NAL unit type indicates IDR (Instantaneous Decoder Refresh) picture */
static int get_idr_pic_flag(enum NalUnitType nal_unit_type)
{
	return nal_unit_type == NAL_UNIT_CODED_SLICE_IDR_W_RADL ||
		nal_unit_type == NAL_UNIT_CODED_SLICE_IDR_N_LP;
}

/* Check if NAL unit type indicates RAP (Random Access Point) picture */
static int get_rap_pic_flag(enum NalUnitType nal_unit_type)
{
	return nal_unit_type == NAL_UNIT_CODED_SLICE_IDR_W_RADL
		|| nal_unit_type == NAL_UNIT_CODED_SLICE_IDR_N_LP
		|| nal_unit_type == NAL_UNIT_CODED_SLICE_BLA_N_LP
		|| nal_unit_type == NAL_UNIT_CODED_SLICE_BLA_W_RADL
		|| nal_unit_type == NAL_UNIT_CODED_SLICE_BLA_W_LP
		|| nal_unit_type == NAL_UNIT_CODED_SLICE_CRA;
}

/* Encode short-term reference picture set (ST-RPS) into bitstream
 * RPS specifies which previous pictures are available for inter prediction
 * Supports both inter-RPS prediction (delta coding) and explicit listing
 */
static void code_st_refpic_set(struct vc_write_ctx_s *bs,
			struct ref_picture_set_s *rps, int idx)
{
	if (idx > 0) {
		H265E_WRITE_CODE(bs, rps->inter_rps_prediction, 1,
					"inter_RPS_prediction_flag"); /* inter_RPS_prediction_flag */
	}

	vc_assert(rps->inter_rps_prediction == 0);
	if (rps->inter_rps_prediction) {
		int deltaRPS = rps->delta_rps;
		int j;

		H265E_WRITE_UVLC(bs,
				  rps->delta_ridx_minus1, "delta_ridx_minus1");
		H265E_WRITE_CODE(bs, (deltaRPS >= 0 ? 0 : 1), 1, "deltaRPS");
		H265E_WRITE_UVLC(bs, (int)(osal_abs(deltaRPS) - 1), "abs deltaRPSm1");
		for (j = 0; j < rps->num_ref_idc; j++) {
			int refIdc = rps->ref_idc[j];

			H265E_WRITE_CODE(bs, (refIdc == 1 ? 1 : 0), 1, "refIdc");
			if (refIdc != 1)
				H265E_WRITE_CODE(bs, refIdc >> 1, 1, "refIdc");
		}
	} else {
		int prev = 0;
		int j;

		H265E_WRITE_UVLC(bs, rps->num_negative_pics, "num_negative_pics");
		H265E_WRITE_UVLC(bs, rps->num_positive_pics, "num_positive_pics");
		for (j = 0; j < rps->num_negative_pics; j++) {
			H265E_WRITE_UVLC(bs, prev - rps->delta_poc[j] - 1, "dealt poc");
			prev = rps->delta_poc[j];
			H265E_WRITE_CODE(bs, rps->refed[j], 1, "used");
		}
		prev = 0;
		for (j = rps->num_negative_pics;
			j < rps->num_negative_pics + rps->num_positive_pics; j++) {
			H265E_WRITE_UVLC(bs, rps->delta_poc[j] - prev - 1, "");
			prev = rps->delta_poc[j];
			H265E_WRITE_CODE(bs, rps->used[j], 1, "");
		}
	}
}

/* Find matching long-term reference picture (LTRP) in SPS
 * Searches for LTRP matching given POC LSB and used flag
 * Returns index if found (1), otherwise returns 0
 */
static unsigned char find_matching_ltrp(struct h265e_slice_s *slice, unsigned int *ltrps_idx,
			 int ltrp_poc, unsigned int usedFlag)
{
	unsigned int lsb = ltrp_poc % (1 << slice->sps->bits_for_poc);
	unsigned int k;

	for (k = 0; k < slice->sps->num_long_term_ref_pic_sps; k++) {
		if ((lsb == slice->sps->lt_ref_pic_poc_lsb_sps[k])
		    && (usedFlag ==
			slice->sps->used_by_curr_pic_lt_sps_flag[k])) {
			*ltrps_idx = k;
			return 1;
		}
	}
	return 0;
}

/* Calculate number of reference pictures in current RPS
 * Counts how many pictures in RPS are marked as used (refed)
 */
static int get_num_rps_cur_templist(struct ref_picture_set_s *rps)
{
	int num_rps_curr_temp_list = 0;
	int i;

	for (i = 0;
	     i <
	     rps->num_negative_pics + rps->num_positive_pics +
	     rps->num_long_term_pics; i++) {
		if (rps->refed[i])
			num_rps_curr_temp_list++;
	}
	return num_rps_curr_temp_list;
}

/* Encode long-term reference picture set (LT-RPS) into bitstream
 * LT-RPS uses POC LSB + MSB for identifying pictures across POC wraparound cycles
 * Supports both SPS-based LTRPs and slice-specific LTRP encoding
 */
static void code_lt_rps(struct vc_write_ctx_s *bs,
	struct h265e_slice_s *slice, struct ref_picture_set_s *rps)
{
	if (slice->sps->long_term_ref_pics_present_flag) {
		int num_ltrp_sh = rps->num_long_term_pics;
		int ltrp_in_sps[ENC_MAX_REF_FRAMES];
		int num_ltrp_sps = 0;
		unsigned int ltrp_idx;
		int counter = 0;
		int k;
		int bits_for_ltrp_in_sps = 0;
		int prev_delta_msb = 0;
		int offset = 0;

		for (k = rps->num_of_pictures - 1;
				k > rps->num_of_pictures - rps->num_long_term_pics - 1; k--) {
			if (find_matching_ltrp(slice, &ltrp_idx, rps->poc[k], rps->used[k])) {
				ltrp_in_sps[num_ltrp_sps] = ltrp_idx;
				num_ltrp_sps++;
			} else
				counter++;
		}

		num_ltrp_sh -= num_ltrp_sps;

		while (slice->sps->num_long_term_ref_pic_sps >
			(unsigned int) (1 << bits_for_ltrp_in_sps))
			bits_for_ltrp_in_sps++;

		if (slice->sps->num_long_term_ref_pic_sps > 0)
			H265E_WRITE_UVLC(bs, num_ltrp_sps, "num_ltrp_sps");

		H265E_WRITE_UVLC(bs, num_ltrp_sh, "num_ltrp_sh");

		/* Note: LSBs of LT ref. pic. POCs must be sorted before
		 * Not sorted here because LT ref indices will be used in setRefPicList()
		 */
		prev_delta_msb = 0;
		offset = rps->num_negative_pics + rps->num_positive_pics;
		for (k = rps->num_of_pictures - 1; k > offset - 1; k--) {
			if (counter < num_ltrp_sps) {
				if (bits_for_ltrp_in_sps > 0) {
					H265E_WRITE_CODE(bs, ltrp_in_sps[counter],
						bits_for_ltrp_in_sps, "ltrp_in_sps");
				}
			} else {
				H265E_WRITE_CODE(bs, rps->poc_lsblt[k],
					slice->sps->bits_for_poc, "poc_lsblt");
				H265E_WRITE_CODE(bs, rps->refed[k], 1, "used");
			}
			H265E_WRITE_CODE(bs, rps->delta_poc_msb_present_flag[k], 1,
				"delta_poc_msb_present_flag");
			if (rps->delta_poc_msb_present_flag[k]) {
				unsigned int deltaFlag = 0;

				if ((k == rps->num_of_pictures - 1)
					|| (k == rps->num_of_pictures - 1 - num_ltrp_sps))
					deltaFlag = 1;
				if (deltaFlag) {
					H265E_WRITE_UVLC(bs, rps->delta_poc_msb_cycle_lt[k],
						"delta_poc_msb_cycle_lt");
				} else {
					int diff_delta_msb = rps->delta_poc_msb_cycle_lt[k]
						- prev_delta_msb;
					H265E_WRITE_UVLC(bs, diff_delta_msb, "diff_delta_msb");
				}
				prev_delta_msb = rps->delta_poc_msb_cycle_lt[k];
			}
		}
	}
}

/* Encode H.265 slice header into bitstream
 * Encodes all slice-level parameters: POC, references, QP, deblocking, SAO flags
 * Called after NAL header to complete slice header structure
 */
static void h265e_code_slice_header(struct vc_write_ctx_s *bs, struct h265e_slice_s *slice)
{
	const enum ChromaFormat format                = slice->sps->chroma_format_idc;
	const unsigned char     chroma_enabled         = (format != CHROMA_400);
	unsigned char is_sao_enabled = slice->sps->sao_enable_flag && (slice->sao_enabled_flag[0] ||
						  (chroma_enabled && slice->sao_enabled_flag[1]));
	unsigned char is_dbf_enabled = (!slice->slice_deblocking_filter_disable);
	int slice_dealt_qp = slice->slice_qp - (slice->pps->pic_init_qp_minus26 + 26);
	struct ref_picture_set_s *rps = slice->rps;

	H265E_WRITE_FLAG(bs, 1, "first_slice_segment_in_pic_flag");

	if (get_rap_pic_flag(slice->nal_type))
		H265E_WRITE_FLAG(bs, 0, "no_output_of_prior_pics_flag");

	H265E_WRITE_UVLC(bs, slice->pps->pps_pic_parameter_set_id, "slice_pic_parameter_set_id");
	H265E_WRITE_UVLC(bs, slice->slice_type,       "slice_type");
	if (!get_idr_pic_flag(slice->nal_type)) {
		int num_bits = 0;
		unsigned int pic_order_cnt_lsb = (slice->poc + (1 << slice->sps->bits_for_poc)) &
				(((1 << slice->sps->bits_for_poc) - 1));
		H265E_WRITE_CODE(bs, pic_order_cnt_lsb,
			slice->sps->bits_for_poc, "slice_pic_order_cnt_lsb");
		if (slice->rps_idx >= 0) {
			H265E_WRITE_FLAG(bs, 1, "short_term_ref_pic_set_sps_flag");
			while ((1 << num_bits) < slice->sps->rps_list.num_short_term_ref_pic_sets)
				num_bits++;


			if (num_bits > 0)
				H265E_WRITE_CODE(bs, slice->rps_idx, num_bits,
					"short_term_ref_pic_set_idx");

		} else {
			H265E_WRITE_FLAG(bs, 0, "short_term_ref_pic_set_sps_flag");
			code_st_refpic_set(bs, rps,
				slice->sps->rps_list.num_short_term_ref_pic_sets);
		}

		code_lt_rps(bs, slice, rps);

		if (slice->sps->sps_temporal_mvp_enable_flag) {
			H265E_WRITE_FLAG(bs, slice->enable_tmvp_flag,
				"slice_temporal_mvp_enabled_flag");
		}
	}

	if (!IS_INTRA(slice->slice_type)) {
		unsigned char override_flag = ((slice->num_ref_idx[REF_PIC_LIST_0] !=
						slice->pps->num_ref_idx_l0_default_active)
						|| (IS_INTER_B(slice->slice_type) &&
						slice->num_ref_idx[REF_PIC_LIST_1] !=
						slice->pps->num_ref_idx_l1_default_active));
		H265E_WRITE_FLAG(bs, override_flag ? 1 : 0, "num_ref_idx_active_override_flag");
		if (override_flag) {
			H265E_WRITE_UVLC(bs, slice->num_ref_idx[REF_PIC_LIST_0] - 1,
							"num_ref_idx_l0_active_minus1");
			if (IS_INTER_B(slice->slice_type)) {
				H265E_WRITE_UVLC(bs, slice->num_ref_idx[REF_PIC_LIST_1] - 1,
				"num_ref_idx_l1_active_minus1");
			} else {
				slice->num_ref_idx[REF_PIC_LIST_1] = 0;
			}
		}
	} else {
		slice->num_ref_idx[REF_PIC_LIST_0] = 0;
		slice->num_ref_idx[REF_PIC_LIST_1] = 0;
	}

	if (slice->pps->lists_modification_present_flag && get_num_rps_cur_templist(rps) > 1) {
		struct rpl_modification_s *rpl_modification = &slice->rpl_modification;

		if (!IS_INTRA(slice->slice_type)) {
			H265E_WRITE_CODE(bs,
						rpl_modification->rpl_modification_flag_l0 ? 1 : 0,
						1, "rpl_modification_flag_l0");
			if (rpl_modification->rpl_modification_flag_l0) {
				int num_rps_curr_temp_list0 = get_num_rps_cur_templist(rps);

				if (num_rps_curr_temp_list0 > 1) {
					int length = 1, i;

					num_rps_curr_temp_list0--;
					while (num_rps_curr_temp_list0 >>= 1)
						length++;
					for (i = 0; i < (unsigned int) slice->num_ref_idx[0]; i++) {
						H265E_WRITE_CODE(bs,
							rpl_modification->ref_pic_set_idx_l0[i],
							length, "ref_pic_set_idx_l0");
					}
				}
			}
		}
	}

	if (!IS_INTRA(slice->slice_type))
		H265E_WRITE_UVLC(bs, MRG_MAX_NUM_CANDS - slice->max_num_merge_cand,
			"five_minus_max_num_merge_cand");

	H265E_WRITE_SVLC(bs, slice_dealt_qp, "slice_qp_delta");

	if (slice->pps->deblocking_filter_control_present_flag) {
		if (slice->pps->deblocking_filter_override_enabled_flag) {
			H265E_WRITE_FLAG(bs, slice->slice_deblocking_filter_override_flag,
					"deblocking_filter_override_flag");
		}
		if (slice->slice_deblocking_filter_override_flag) {
			H265E_WRITE_FLAG(bs, slice->slice_deblocking_filter_disable,
					"slice_deblocking_filter_disabled_flag");
			if (!slice->slice_deblocking_filter_disable) {
				H265E_WRITE_SVLC(bs,
					slice->slice_deblocking_filter_beta_offset_div2,
					"slice_beta_offset_div2");
				H265E_WRITE_SVLC(bs, slice->slice_deblocking_filter_tc_offset_div2,
					"slice_tc_offset_div2");
			}
		}
	}

	if (slice->pps->loop_filter_across_slices_enabled_flag &&
		(is_sao_enabled || is_dbf_enabled)) {
		H265E_WRITE_FLAG(bs, slice->loop_filter_across_slices_enabled_flag ? 1 : 0,
			"slice_loop_filter_across_slices_enabled_flag");
	}

	vc_writer_trailing(bs);
}

/* Write H.265 slice header to packet with start code
 * Emits NAL start code (00 00 00 01) followed by NAL unit type and slice header
 * Returns packet containing complete slice header ready for bitstream output
 */
enum vc_ret_e h265e_write_slice_header(struct h265e_ctx_s *ctx,
	struct h265e_slice_s *slice, struct vc_packet_s *pkt)
{
	struct vc_write_ctx_s bs;
	unsigned char *ptr = pkt->data + pkt->length;
	unsigned int slice_hdr_len = 0;

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	vc_writer_init(&bs, ptr, 20);

	/* start_code_prefix 00 00 00 01 */
	vc_writer_put_raw_bits(&bs, 0, 24);
	vc_writer_put_raw_bits(&bs, 1, 8);
	h265e_write_nal_type(&bs, slice->nal_type);
	h265e_code_slice_header(&bs, slice);
	slice_hdr_len = vc_writer_bytes(&bs);
	pkt->length += slice_hdr_len;
	pkt->hdr_size = slice_hdr_len;
	return VC_OK;
}

/* Initialize H.265 slice structure for current frame encoding
 * Sets slice type (I/P/B), POC, NAL type, QP, deblocking, SAO, reference parameters
 * Configures CTU address ranges and temporal flags based on task requirements
 */
enum vc_ret_e h265e_slice_init(struct h265e_ctx_s *ctx, struct enc_rc_task_s *task)
{
	struct h265e_slice_s *slice = &ctx->slice;
	const struct vc_enc_set_cfg_s *cfg = ctx->cfg;
	struct h265e_sps_s *sps = &ctx->sps;
	struct h265e_pps_s *pps = &ctx->pps;
	struct h265e_dpb_s  *dpb = &ctx->dpb;
	int qp = 0;

	slice->sps = sps;
	slice->pps = pps;
	slice->vps = &ctx->vps;
	slice->dpb = &ctx->dpb;

	slice->no_output_prior_pics_flag = 0;

	if (task->status.is_intra)
		slice->slice_type = I_SLICE;
	else
		slice->slice_type = P_SLICE;

	slice->slice_qp = task->info.qp_target;
	slice->sao_enabled_flag[0] = cfg->codec.h265.h265_sao.slice_sao_luma_flag;
	slice->sao_enabled_flag[1] = cfg->codec.h265.h265_sao.slice_sao_chroma_flag;
	slice->slice_deblocking_filter_disable = 0;
	slice->loop_filter_across_slices_enabled_flag = 1;
	slice->max_num_merge_cand = 2;
	slice->col_from_l0_flag = 1;
	slice->col_ref_idx = 0;
	slice->rps_idx = -1;
	slice->enable_tmvp_flag = 0;
	qp = slice->slice_qp;

	if (slice->slice_type == I_SLICE) {
		slice->nal_type = NAL_UNIT_CODED_SLICE_IDR_W_RADL;
		dpb->gop_idx = 0;
		slice->poc = 0;
	} else {
		slice->poc++;
		slice->nal_type = NAL_UNIT_CODED_SLICE_TRAIL_R;
		if (slice->pre_slice_type != I_SLICE)
			slice->enable_tmvp_flag = slice->sps->sps_temporal_mvp_enable_flag;
	}
	slice->pre_slice_type = slice->slice_type;
	if (pps->cabac_init_present_flag && !pps->dependent_slice_segments_enable_falg) {
		vc_err("Not support m_encCABACTableIdx\n");
		return -1;
	}

	slice->cabac_table_idx = slice->slice_type;
	slice->gop_idx = dpb->gop_idx;
	slice->slice_cur_start_ctu_ts_addr = 0;
	slice->slice_cur_end_ctu_ts_addr = ((cfg->prep.width + 63) / 64) *
		((cfg->prep.height + 63) / 64);
	slice->slice_deblocking_filter_disable =
		cfg->codec.h265.h265_dblk.slice_deblocking_filter_disabled_flag;
	slice->slice_deblocking_filter_beta_offset_div2 =
		cfg->codec.h265.h265_dblk.slice_beta_offset_div2;
	slice->slice_deblocking_filter_tc_offset_div2 =
		cfg->codec.h265.h265_dblk.slice_tc_offset_div2;
	slice->slice_chroma_qp_delta[0] = slice->slice_chroma_qp_delta[1] =
		slice->slice_chroma_qp_delta[2] = 0;
	qp = slice->slice_qp;
	if (cfg->hw.force_chroma_weight == 0) {
		int32_t chromaQPOffset = slice->pps->pps_cb_qp_offset +
			slice->slice_chroma_qp_delta[1];
		int32_t qpc = (qp + chromaQPOffset < 0) ? qp :
				get_scaled_chroma_qp(qp + chromaQPOffset,
				slice->sps->chroma_format_idc);
		unsigned int tmpWeight = FLOAT_POW(FLOAT_VAL_2,
						FLOAT_DIV(INT_TO_FLOAT(qp - qpc), FLOAT_VAL_3));

		slice->chroma_weight = VC_CLIP3(1, 0xff,
			FLOAT_TO_INT((FLOAT_MUL(tmpWeight,
			INT_TO_FLOAT(1 << CHROMA_WEIGHT_FRAC_BIT)))));
	} else {
		slice->chroma_weight = cfg->hw.force_chroma_weight;
	}
	return VC_OK;
}
