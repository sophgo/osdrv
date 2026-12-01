// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "h264e_codec.h"
#include "h2645_type.h"
#include "vc_common.h"
#include "vc_packet.h"

/*
 * Update H.264 slice parameters based on encoding task and reference frame status
 * Initializes slice header fields including type, NAL unit, entropy encoding, and reference frame configuration
 */
enum vc_ret_e h264e_update_slice(struct h264e_ctx_s *ctx, struct enc_rc_task_s *task)
{
	struct h264e_slice_s *slice = &ctx->slice;
	const struct vc_enc_set_cfg_s *cfg = ctx->cfg;
	struct h264e_sps_s *sps = &ctx->sps;
	struct h264e_pps_s *pps = &ctx->pps;
	struct h264e_dpb_s *dpb = &ctx->dpb;
	int is_idr = 0, i;

	/* Attach SPS, PPS, and DPB to slice */
	slice->sps = sps;
	slice->pps = pps;
	slice->dpb = dpb;

	/* Set slice type based on frame coding type (Intra/Predicted/Bidirectional) */
	if (task->status.is_intra)
		slice->slice_type = I_SLICE;
	else
		slice->slice_type = P_SLICE;

	/* Set quantization parameter from rate control */
	slice->slice_qp = task->info.qp_target;
	slice->poc = dpb->curr->poc;
	is_idr = dpb->curr->status.is_idr;
	slice->col_ref_idx = 0;

	/* Set NAL unit type and entropy coding mode based on slice type and IDR flag */
	if (slice->slice_type == I_SLICE && is_idr) {
		slice->nal_type = H264_NALU_TYPE_IDR;
		slice->entropy = cfg->codec.h264.h264_entropy.entropy_enc_mode_i ? CABAC : CAVLC;
	} else {
		slice->nal_type = H264_NALU_TYPE_SLICE;
		if (slice->slice_type == I_SLICE)
			slice->entropy = cfg->codec.h264.h264_entropy.entropy_enc_mode_i ? CABAC : CAVLC;
		else
			slice->entropy = cfg->codec.h264.h264_entropy.entropy_enc_mode_p ? CABAC : CAVLC;
	}

	/* Set CABAC initialization ID and chroma weighting */
	slice->cabac_init_idc = 0;
	if (cfg->hw.force_chroma_weight == 0)
		slice->chroma_weight = (1 << CHROMA_WEIGHT_FRAC_BIT);
	else
		slice->chroma_weight = cfg->hw.force_chroma_weight;

	/* Set NAL reference priority based on frame reference status */
	slice->nal_reference_idc = (task->status.is_non_ref) ? (NALU_PRIORITY_DISPOSABLE) :
				(is_idr) ? (NALU_PRIORITY_HIGHEST) :
				(NALU_PRIORITY_HIGH);

	/* Set slice boundaries (start/end macroblock address) */
	slice->slice_cur_start_ctu_ts_addr = 0;
	slice->slice_cur_end_ctu_ts_addr =
		((cfg->prep.width + 15) / 16) * ((cfg->prep.height + 15) / 16);

	/* Set deblocking filter parameters from configuration */
	slice->disable_deblocking_filter_idc = cfg->codec.h264.h264_dblk.disable_deblocking_filter_idc;
	slice->slice_alpha_c0_offset_div2 = cfg->codec.h264.h264_dblk.slice_alpha_c0_offset_div2;
	slice->slice_beta_offset_div2 = cfg->codec.h264.h264_dblk.slice_beta_offset_div2;

	/* Set IDR flag and manage IDR picture ID for IDR frames */
	slice->idr_flag = is_idr;

	if (slice->idr_flag) {
		slice->idr_pic_id = slice->next_idr_pic_id;
		slice->next_idr_pic_id++;
		if (slice->next_idr_pic_id >= 16)
			slice->next_idr_pic_id = 0;
	}

	/* Initialize reference frame indices and flags */
	slice->num_ref_idx[0] = 1;
	slice->num_ref_idx[1] = 0;
	slice->no_output_of_prior_pics = 0;
	if (slice->idr_flag) {
		slice->num_ref_idx[0] = 0;
		slice->long_term_reference_flag = slice->dpb->curr->status.is_lt_ref;
	} else {
		slice->long_term_reference_flag = 0;
	}

	/* Set reference frame buffer list and POC from DPB */
	if (dpb->refr) {
		slice->ref_fb_list[0][0] = dpb->refr->slot_index;
		slice->ref_poc_list[0][0] = dpb->refr->poc;
		slice->is_used_long_term[0][0] = dpb->refr->status.is_lt_ref;
	} else {
		slice->num_ref_idx[0] = 0;
		slice->ref_fb_list[0][0] = -1;
		slice->ref_poc_list[0][0] = -1;
		slice->is_used_long_term[0][0] = 0;
	}

	/* Build short-term reference frame list */
	slice->st_fb_num = 0;
	for (i = 0; i < dpb->st_size; i++) {
		slice->st_fb_list0[i] = -1;
		/*
		 * Filter short-term references by temporal layer
		 * Skip references with temporal layer >= current frame's layer
		 * (prevents encoding higher layer references from lower temporal layers)
		 */
		if (dpb->stref[i] &&
			dpb->curr->status.temporal_id > dpb->stref[i]->status.temporal_id) {
			slice->st_fb_list0[i] = slice->dpb->stref[i]->slot_index;
			slice->st_fb_num++;
		}
	}

	return 0;
}

/*
 * Write decoded reference picture marking (DRPM) information to bitstream
 * Handles both IDR frames (simple flags) and non-IDR frames (MMCO operations)
 */
void write_marking(struct vc_write_ctx_s *s, struct h264e_marking_info_s *marking)
{
	if (marking->idr_flag) {
		/* Write picture output and long-term reference flags for IDR frames */
		/* no_output_of_prior_pics_flag - whether to discard previously decoded pictures */
		vc_writer_put_bits(s, marking->no_output_of_prior_pics, 1);
		h264e_dbg_slice("used bit %2d no_output_of_prior_pics_flag %d\n",
						vc_writer_bits(s),
						marking->no_output_of_prior_pics);

		/* long_term_reference_flag - whether current frame is marked as long-term reference */
		vc_writer_put_bits(s, marking->long_term_reference_flag, 1);
		h264e_dbg_slice("used bit %2d long_term_reference_flag %d\n",
						vc_writer_bits(s),
						marking->long_term_reference_flag);
	} else {
		h264e_dbg_mmco("mmco count %d\n", marking->wr_cnt);

		h264e_marking_rd_rewind(marking);

		if (!h264e_marking_is_empty(marking)) {
			struct H264eMmco mmco;

			/*
			 * Write adaptive reference picture marking mode flag and MMCO operations
			 * adaptive_ref_pic_marking_mode_flag = 1: use explicit marking operations
			 */
			vc_writer_put_bits(s, 1, 1);
			h264e_dbg_slice("used bit %2d adaptive_ref_pic_marking_mode_flag 1\n",
							vc_writer_bits(s));

			while (h264e_marking_rd_op(marking, &mmco) == VC_OK) {
				/*
				 * Write memory management control operation (MMCO)
				 * Specifies reference frame marking or removal operations
				 */
				vc_writer_put_ue(s, mmco.mmco);
				h264e_dbg_slice("used bit %2d mm_control_operation %d\n",
								vc_writer_bits(s), mmco.mmco);

				switch (mmco.mmco) {
				case 1: {
					/* Type 1: Mark short-term reference picture as unused by difference */
					vc_writer_put_ue(s, mmco.difference_of_pic_nums_minus1);
					h264e_dbg_slice("used bit %2d dfp_nums_minus1 %d\n",
						vc_writer_bits(s),
						mmco.difference_of_pic_nums_minus1);
				} break;
				case 2: {
					/* Type 2: Mark long-term reference picture as unused */
					vc_writer_put_ue(s, mmco.long_term_pic_num);
					h264e_dbg_slice("used bit %2d long_term_pic_num %d\n",
									vc_writer_bits(s),
									mmco.long_term_pic_num);
				} break;
				case 3: {
					/* Type 3: Assign long-term frame index to short-term reference */
					vc_writer_put_ue(s, mmco.difference_of_pic_nums_minus1);
					h264e_dbg_slice("used bit %2d dfp_nums_minus1 %d\n",
							vc_writer_bits(s),
							mmco.difference_of_pic_nums_minus1);

					vc_writer_put_ue(s, mmco.long_term_frame_idx);
					h264e_dbg_slice("used bit %2d long_term_frame_idx %d\n",
						vc_writer_bits(s),
						mmco.long_term_frame_idx);
				} break;
				case 4: {
					/* Type 4: Set maximum long-term frame index */
					vc_writer_put_ue(s, mmco.max_long_term_frame_idx_plus1);
					h264e_dbg_slice("used bit %2d max_ltf_idx_plus1 %d\n",
						vc_writer_bits(s),
						mmco.max_long_term_frame_idx_plus1);
				} break;
				case 5: {
					/* Type 5: Mark all reference pictures as unused */
				} break;
				case 6: {
					/* Type 6: Assign long-term frame index to current frame */
					vc_writer_put_ue(s, mmco.long_term_frame_idx);
					h264e_dbg_slice("used bit %2d long_term_frame_idx %d\n",
						vc_writer_bits(s), mmco.long_term_frame_idx);
				} break;
				default: {
					vc_err_f("invalid mmco %d\n", mmco.mmco);
				} break;
				}
			}

			/* memory_management_control_operation = 0 marks end of MMCO operations */
			vc_writer_put_ue(s, 0);
			h264e_dbg_slice("used bit %2d memory_management_control_operation 0\n",
							vc_writer_bits(s));
		} else {
			/* No reference marking operations: adaptive_ref_pic_marking_mode_flag = 0 */
			vc_writer_put_bits(s, 0, 1);
			h264e_dbg_slice("used bit %2d adaptive_ref_pic_marking_mode_flag 0\n",
							vc_writer_bits(s));
		}
	}
}

/*
 * Encode H.264 slice header syntax
 * Writes all slice header fields including slice type, reference frames, QP, and deblocking parameters
 */
static enum vc_ret_e h264e_code_slice_header(struct vc_write_ctx_s *bs, struct h264e_slice_s *slice)
{
	struct h264e_sps_s *sps = slice->sps;
	struct h264e_pps_s *pps = slice->pps;
	struct H264eRplmo rplmo;
	int slice_type = 0;
	int  same_slicetype_for_whole_frame = 5;

	/* Convert internal slice type to H.264 syntax value and apply offset for all slice types */
	switch (slice->slice_type) {
	case I_SLICE:
		slice_type = H264_I_SLICE + same_slicetype_for_whole_frame;
		break;
	case P_SLICE:
		slice_type = H264_P_SLICE + same_slicetype_for_whole_frame;
		break;
	case B_SLICE:
		slice_type = H264_B_SLICE + same_slicetype_for_whole_frame;
		break;
	default:
		vc_err("slice_type maybe wrong\n");
		break;
	}

	/* Write slice header fields */
	/* first_mb_in_slice - starting macroblock address */
	H264E_WRITE_UVLC(bs, slice->slice_cur_start_ctu_ts_addr, "SH: first_mb_in_slice");

	/* slice_type - I/P/B slice type */
	H264E_WRITE_UVLC(bs, slice_type, "slice_type");

	/* pic_parameter_set_id - reference to PPS */
	H264E_WRITE_UVLC(bs, pps->pps_id, "SH: pic_parameter_set_id");

	/* frame_num - display order number from frame numbering counter */
	H264E_WRITE_CODE(bs, slice->dpb->curr->frm_num,
		sps->log2_max_frame_num_minus4 + 4, "SH: frame_num");

	/* idr_pic_id - identifier for IDR pictures */
	if (slice->nal_type == H264_NALU_TYPE_IDR)
		H264E_WRITE_UVLC(bs, (slice->dpb->curr->frm_num & 0x01), "idr_pic_id");

	/* POC (Picture Order Count) encoding - depends on POC type from SPS */
	if (sps->pic_order_cnt_type == 0) {
		/* Type 0: POC calculated from LSB and DPB reference POC */
		int pic_order_cnt_lsb = 0;

		if (sps->frame_mbs_only) {
			int max_poc_lsb = (1 << (sps->log2_max_poc_lsb_minus4 + 4));

			pic_order_cnt_lsb = slice->poc;
			if (pic_order_cnt_lsb >= max_poc_lsb)
				pic_order_cnt_lsb &= (max_poc_lsb - 1);
		}
		H264E_WRITE_CODE(bs, pic_order_cnt_lsb,
			sps->log2_max_poc_lsb_minus4 + 4, "pic_order_cnt_lsb");
	}

	/* Reference list modification and marking for P/B slices */
	if (slice->slice_type != I_SLICE) {
		int override_flag = 0;
		enum vc_ret_e ret = VC_OK;

		/* num_ref_idx_active_override_flag - not used here */
		H264E_WRITE_FLAG(bs, override_flag, "num_ref_idx_active_override_flag");

		/* Read and encode reference picture list reordering operations */
		ret = h264e_reorder_rd_op(slice->reorder, &rplmo);

		/*
		 * ref_pic_list_modification_flag
		 * Indicates whether reference list has been reordered
		 */
		slice->ref_pic_list_modification_flag = (ret == VC_OK);
		vc_writer_put_bits(bs, slice->ref_pic_list_modification_flag, 1);
		h264e_dbg_slice("used bit %2d ref_pic_list_modification_flag %d\n",
			vc_writer_bits(bs), slice->ref_pic_list_modification_flag);

		if (slice->ref_pic_list_modification_flag) {
			/*
			 * Write reference list modification operations
			 * Specifies how to reorder the reference picture list
			 */
			vc_writer_put_ue(bs, rplmo.modification_of_pic_nums_idc);
			h264e_dbg_slice("used bit %2d modification_of_pic_nums_idc %d\n",
							vc_writer_bits(bs),
							rplmo.modification_of_pic_nums_idc);

			switch (rplmo.modification_of_pic_nums_idc) {
			case 0:
			case 1: {
				/* Modify by picture number difference */
				vc_writer_put_ue(bs, rplmo.abs_diff_pic_num_minus1);
				h264e_dbg_slice("used bit %2d abs_diff_pic_num_minus1 %d\n",
								vc_writer_bits(bs),
								rplmo.abs_diff_pic_num_minus1);
			} break;
			case 2: {
				/* Modify by long-term picture index */
				vc_writer_put_ue(bs, rplmo.long_term_pic_idx);
				h264e_dbg_slice("used bit %2d long_term_pic_idx %d\n",
								vc_writer_bits(bs),
								rplmo.long_term_pic_idx);
			} break;
			default: {
				vc_err_f("invalid modification_of_pic_nums_idc %d\n",
							rplmo.modification_of_pic_nums_idc);
			} break;
			}

			/* modification_of_pic_nums_idc = 3 marks end of reordering operations */
			vc_writer_put_ue(bs, 3);
			h264e_dbg_slice("used bit %2d modification_of_pic_nums_idc 3\n",
							vc_writer_bits(bs));
		}
	}

	/* Decoded reference picture marking (DRPM) */
	if (slice->nal_reference_idc)
		write_marking(bs, slice->marking);

	/* CABAC initialization ID - selects initial context models for P/B slices */
	if (slice->entropy == CABAC && slice->slice_type != I_SLICE)
		H264E_WRITE_UVLC(bs, slice->cabac_init_idc, "cabac_init_idc");

	/* Quantization parameter delta relative to PPS initial value */
	H264E_WRITE_SVLC(bs, slice->slice_qp - 26 - pps->pic_init_qp_minus26, "slice_qp_delta");

	/* Deblocking filter parameters */
	if (pps->deblocking_filter_control_present_flag) {
		H264E_WRITE_UVLC(bs, slice->disable_deblocking_filter_idc,
			"disable_deblocking_filter_idc");
		if (!slice->disable_deblocking_filter_idc) {
			/* Alpha and beta offsets for luma and chroma edge strength */
			H264E_WRITE_SVLC(bs, slice->slice_alpha_c0_offset_div2,
				"slice_alpha_c0_offset_div2");
			H264E_WRITE_SVLC(bs, slice->slice_beta_offset_div2,
				"slice_beta_offset_div2");
		}
	}

	/* Align to byte boundary for CABAC mode */
	if (slice->entropy == CABAC)
		vc_writer_align_one(bs);
	return VC_OK;
}

/*
 * Write complete H.264 slice header NAL unit with start code and syntax
 * Encodes slice header into NAL unit format with start code prefix and header information
 */
enum vc_ret_e h264e_write_slice_header(struct h264e_ctx_s *ctx,
	struct h264e_slice_s *slice, struct vc_packet_s *pkt)
{
	struct vc_write_ctx_s bs;
	unsigned char *ptr = pkt->data + pkt->length;
	unsigned int slice_hdr_len = 0;

	osal_memset(&bs, 0, sizeof(struct vc_write_ctx_s));
	vc_writer_init(&bs, ptr, 20);

	/* Write NAL unit start code prefix (0x00 0x00 0x00 0x01) */
	vc_writer_put_raw_bits(&bs, 0, 24);
	vc_writer_put_raw_bits(&bs, 1, 8);

	/* Write NAL unit header (type and reference IDC) */
	h264e_write_nal_type(&bs, slice->nal_type, slice->nal_reference_idc);
	
	/* Encode slice header syntax */
	h264e_code_slice_header(&bs, slice);
	
	/* Calculate and update packet size */
	slice_hdr_len = vc_writer_bytes(&bs);
	pkt->length += slice_hdr_len - (bs.buffered_bits ? 1 : 0);
	pkt->hdr_size = slice_hdr_len - (bs.buffered_bits ? 1 : 0);

	/* Store slice header information for reference */
	slice->slice_header_bit_sz = vc_writer_bits(&bs);
	slice->slice_header_cavlc_last_byte = 0;
	
	/* For CAVLC mode, extract and store last byte bit information */
	if (slice->entropy == CAVLC) {
		unsigned char i;
		unsigned char byte = (unsigned char) (bs.byte_buffer >> (32 - bs.buffered_bits));

		h264e_dbg_slice("byte = %x bs.buffered_bits %d\n", byte, bs.buffered_bits);
		for (i = 0; i < bs.buffered_bits; i++) {
			slice->slice_header_cavlc_last_byte <<= 1;
			slice->slice_header_cavlc_last_byte |= ((byte >> i) & 1);
		}
		h264e_dbg_slice("slice->slice_header_cavlc_last_byte = %d\n",
						slice->slice_header_cavlc_last_byte);
	}
	return VC_OK;
}

/*
 * Initialize reference picture list reordering information structure
 * Allocates space for reordering operations and resets read/write counters
 */
enum vc_ret_e h264e_reorder_init(struct h264e_reorder_info_s *reorder)
{
	/* Allocate space for H264E_MAX_REFS_CNT reordering operations */
	reorder->size = H264E_MAX_REFS_CNT;
	/* Reset read and write counters */
	reorder->rd_cnt = 0;
	reorder->wr_cnt = 0;

	return VC_OK;
}

/*
 * Reset reference picture list reordering information
 * Clears read and write counters for reuse in next encoding
 */
enum vc_ret_e h264e_reorder_reset(struct h264e_reorder_info_s *info)
{
	info->wr_cnt = 0;
	info->rd_cnt = 0;
	return VC_OK;
}

/*
 * Write reordering operation to reorder list
 * Appends new reference list modification operation and increments write counter
 */
enum vc_ret_e h264e_reorder_wr_op(struct h264e_reorder_info_s *info, struct H264eRplmo *op)
{
	/* Check for buffer overflow */
	if (info->wr_cnt >= info->size) {
		vc_err_f("write too many reorder op %d vs %d\n",
			  info->wr_cnt, info->size);
		return VC_NOK;
	}

	/* Store operation and increment write counter */
	info->ops[info->wr_cnt++] = *op;
	return VC_OK;
}

/*
 * Read reordering operation from reorder list
 * Returns next operation and increments read counter
 */
enum vc_ret_e h264e_reorder_rd_op(struct h264e_reorder_info_s *info, struct H264eRplmo *op)
{
	/* Return error if no more operations to read */
	if (info->rd_cnt >= info->wr_cnt)
		return VC_NOK;

	/* Retrieve operation and increment read counter */
	*op = info->ops[info->rd_cnt++];
	return VC_OK;
}

/*
 * Initialize decoded reference picture marking (DRPM) information structure
 * Sets up buffer for Memory Management Control Operations (MMCO)
 */
enum vc_ret_e h264e_marking_init(struct h264e_marking_info_s *marking)
{
	/* Initialize marking flags */
	marking->idr_flag = 0;
	marking->no_output_of_prior_pics = 0;
	marking->long_term_reference_flag = 0;
	marking->adaptive_ref_pic_buffering = 0;
	
	/* Allocate space for MAX_H264E_MMCO_CNT marking operations */
	marking->size = MAX_H264E_MMCO_CNT;
	marking->wr_cnt = 0;
	marking->rd_cnt = 0;

	return VC_OK;
}

/*
 * Check if marking buffer is empty (all operations consumed)
 * Compares read and write counters to determine buffer state
 */
int h264e_marking_is_empty(struct h264e_marking_info_s *info)
{
	return info->rd_cnt >= info->wr_cnt;
}

/*
 * Reset write counter for marking buffer
 * Prepares buffer for fresh set of marking operations
 */
enum vc_ret_e h264e_marking_wr_rewind(struct h264e_marking_info_s *marking)
{
	marking->wr_cnt = 0;
	return VC_OK;
}

/*
 * Reset read counter for marking buffer
 * Allows re-reading marking operations from the beginning
 */
enum vc_ret_e h264e_marking_rd_rewind(struct h264e_marking_info_s *marking)
{
	marking->rd_cnt = 0;
	return VC_OK;
}

/*
 * Write marking operation (MMCO) to marking buffer
 * Appends new operation and increments write counter
 */
enum vc_ret_e h264e_marking_wr_op(struct h264e_marking_info_s *info, struct H264eMmco *op)
{
	/* Check for buffer overflow */
	if (info->wr_cnt >= info->size) {
		vc_err_f("write too many mmco op %d vs %d\n",
			  info->wr_cnt, info->size);
		return VC_NOK;
	}

	/* Store operation and increment write counter */
	info->ops[info->wr_cnt++] = *op;
	return VC_OK;
}

/*
 * Read marking operation (MMCO) from marking buffer
 * Returns next operation and increments read counter
 */
enum vc_ret_e h264e_marking_rd_op(struct h264e_marking_info_s *info, struct H264eMmco *op)
{
	/* Return error if buffer is empty or fully consumed */
	if (h264e_marking_is_empty(info))
		return VC_NOK;

	/* Retrieve operation and increment read counter */
	*op = info->ops[info->rd_cnt++];
	return VC_OK;
}

/*
 * CABAC arithmetic coding context structure
 * Maintains state and bit writing context for CABAC entropy coding
 */
typedef struct h264e_cabac_t {
    int32_t      state;                    /* Current CABAC context state */

    int32_t      low;                      /* Range lower bound value */
    int32_t      range;                    /* Current coding range */
    int32_t      queue;                    /* Output bit queue position */
    int32_t      bytes_outstanding;        /* Count of pending output bytes */

    struct vc_write_ctx_s *s;              /* Bitstream writer context */
} h264e_cabac;

/*
 * CABAC context initialization state table for skip syntax element
 * Values per context model (Intra/Inter) and slice type
 */
static const int8_t skip_init_state[3][2] = {
    { 23, 33 },
    { 22, 25 },
    { 29, 16 },
};

/*
 * Initialize CABAC context for coding
 * Sets up initial state based on QP and context model
 */
static void init_context(h264e_cabac *ctx, int32_t qp, int32_t model, struct vc_write_ctx_s *s)
{
    /* Load initialization values based on context model */
    const int8_t *init = &skip_init_state[model][0];
    
    /* Calculate initial state based on QP (adaptation to quantization level) */
    int32_t state = VC_CLIP3(1, 126, ((init[0] * qp) >> 4) + init[1]);

    /* Pack state into context (symmetric state representation) */
    ctx->state = (VC_MIN(state, 127 - state) << 1) | (state >> 6);

    /* Initialize range coder variables */
    ctx->low   = 0;
    ctx->range = 0x01FE;
    ctx->queue = -9;
    ctx->bytes_outstanding = 0;
    ctx->s     = s;
}

/*
 * Output pending byte from CABAC range coder
 * Manages overflow carry and outstanding bytes handling
 */
static inline void h264e_cabac_putbyte(h264e_cabac *ctx)
{
    if (ctx->queue >= 0) {
        /* Extract output byte from low value register */
        int32_t out = ctx->low >> (ctx->queue + 10);

        /* Clear output byte bits from low value */
        ctx->low &= (0x400 << ctx->queue) - 1;
        ctx->queue -= 8;

        if ((out & 0xff) == 0xff) {
            /* Byte 0xFF - defer output (potential carry) */
            ctx->bytes_outstanding++;
        } else {
            struct vc_write_ctx_s *s = ctx->s;
            int32_t carry = out >> 8;
            int32_t bytes_outstanding = ctx->bytes_outstanding;

            /* Write carry bits if any */
            if (ctx->queue > 0)
                vc_writer_put_bits(s, carry, ctx->queue & 0x7);

            /* Output deferred 0xFF bytes with carry subtracted */
            while (bytes_outstanding > 0) {
                vc_writer_put_bits(s, carry - 1, 8);
                bytes_outstanding--;
            }

            /* Write current output byte */
            vc_writer_put_bits(s, out, VC_MIN(8, 8 - ctx->queue));
            ctx->bytes_outstanding = 0;
        }
    }
}

/*
 * Renormalize CABAC range coder
 * Maintains coding range within valid interval by bit shifting
 */
static inline void h264e_cabac_renorm(h264e_cabac *ctx)
{
    /* Lookup table for normalization shift amount based on range value */
    static const uint8_t x264_cabac_renorm_shift[64] = {
        6, 5, 4, 4, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };

    /* Calculate left shift amount to normalize range */
    int32_t shift = x264_cabac_renorm_shift[ctx->range >> 3];

    /* Shift range and low value, update output queue */
    ctx->range <<= shift;
    ctx->low   <<= shift;
    ctx->queue  += shift;

    /* Output byte if queue has accumulated enough bits */
    h264e_cabac_putbyte(ctx);
}

/*
 * Encode skip flag using CABAC arithmetic coding
 * Implements binary arithmetic coding with context adaptation
 */
static void h264e_cabac_write_skip_flag(h264e_cabac *ctx)
{
    /* Probability LPS (Least Probable Symbol) lookup table per state and range */
    static const uint8_t h264e_cabac_range_lps[64][4] = {
        {  2,   2,   2,   2}, {  6,   7,   8,   9}, {  6,   7,   9,  10}, {  6,   8,   9,  11},
        {  7,   8,  10,  11}, {  7,   9,  10,  12}, {  7,   9,  11,  12}, {  8,   9,  11,  13},
        {  8,  10,  12,  14}, {  9,  11,  12,  14}, {  9,  11,  13,  15}, { 10,  12,  14,  16},
        { 10,  12,  15,  17}, { 11,  13,  15,  18}, { 11,  14,  16,  19}, { 12,  14,  17,  20},
        { 12,  15,  18,  21}, { 13,  16,  19,  22}, { 14,  17,  20,  23}, { 14,  18,  21,  24},
        { 15,  19,  22,  25}, { 16,  20,  23,  27}, { 17,  21,  25,  28}, { 18,  22,  26,  30},
        { 19,  23,  27,  31}, { 20,  24,  29,  33}, { 21,  26,  30,  35}, { 22,  27,  32,  37},
        { 23,  28,  33,  39}, { 24,  30,  35,  41}, { 26,  31,  37,  43}, { 27,  33,  39,  45},
        { 29,  35,  41,  48}, { 30,  37,  43,  50}, { 32,  39,  46,  53}, { 33,  41,  48,  56},
        { 35,  43,  51,  59}, { 37,  45,  54,  62}, { 39,  48,  56,  65}, { 41,  50,  59,  69},
        { 43,  53,  63,  72}, { 46,  56,  66,  76}, { 48,  59,  69,  80}, { 51,  62,  73,  85},
        { 53,  65,  77,  89}, { 56,  69,  81,  94}, { 59,  72,  86,  99}, { 62,  76,  90, 104},
        { 66,  80,  95, 110}, { 69,  85, 100, 116}, { 73,  89, 105, 122}, { 77,  94, 111, 128},
        { 81,  99, 117, 135}, { 85, 104, 123, 142}, { 90, 110, 130, 150}, { 95, 116, 137, 158},
        {100, 122, 144, 166}, {105, 128, 152, 175}, {111, 135, 160, 185}, {116, 142, 169, 195},
        {123, 150, 178, 205}, {128, 158, 187, 216}, {128, 167, 197, 227}, {128, 176, 208, 240}
    };

    /* State transition table for context update */
    static const uint8_t h264e_cabac_transition[128][2] = {
        {  0,   0}, {  1,   1}, {  2,  50}, { 51,   3}, {  2,  50}, { 51,   3}, {  4,  52}, { 53,   5},
        {  6,  52}, { 53,   7}, {  8,  52}, { 53,   9}, { 10,  54}, { 55,  11}, { 12,  54}, { 55,  13},
        { 14,  54}, { 55,  15}, { 16,  56}, { 57,  17}, { 18,  56}, { 57,  19}, { 20,  56}, { 57,  21},
        { 22,  58}, { 59,  23}, { 24,  58}, { 59,  25}, { 26,  60}, { 61,  27}, { 28,  60}, { 61,  29},
        { 30,  60}, { 61,  31}, { 32,  62}, { 63,  33}, { 34,  62}, { 63,  35}, { 36,  64}, { 65,  37},
        { 38,  66}, { 67,  39}, { 40,  66}, { 67,  41}, { 42,  66}, { 67,  43}, { 44,  68}, { 69,  45},
        { 46,  68}, { 69,  47}, { 48,  70}, { 71,  49}, { 50,  72}, { 73,  51}, { 52,  72}, { 73,  53},
        { 54,  74}, { 75,  55}, { 56,  74}, { 75,  57}, { 58,  76}, { 77,  59}, { 60,  78}, { 79,  61},
        { 62,  78}, { 79,  63}, { 64,  80}, { 81,  65}, { 66,  82}, { 83,  67}, { 68,  82}, { 83,  69},
        { 70,  84}, { 85,  71}, { 72,  84}, { 85,  73}, { 74,  88}, { 89,  75}, { 76,  88}, { 89,  77},
        { 78,  90}, { 91,  79}, { 80,  90}, { 91,  81}, { 82,  94}, { 95,  83}, { 84,  94}, { 95,  85},
        { 86,  96}, { 97,  87}, { 88,  96}, { 97,  89}, { 90, 100}, {101,  91}, { 92, 100}, {101,  93},
        { 94, 102}, {103,  95}, { 96, 104}, {105,  97}, { 98, 104}, {105,  99}, {100, 108}, {109, 101},
        {102, 108}, {109, 103}, {104, 110}, {111, 105}, {106, 112}, {113, 107}, {108, 114}, {115, 109},
        {110, 116}, {117, 111}, {112, 118}, {119, 113}, {114, 118}, {119, 115}, {116, 122}, {123, 117},
        {118, 122}, {123, 119}, {120, 124}, {125, 121}, {122, 126}, {127, 123}, {124, 127}, {126, 125}
    };

    /* Fixed skip symbol value (always 1 for skip flag encoding) */
    int32_t skip = 1;
    int32_t state = ctx->state;
    
    /* Look up LPS (least probable symbol) range from table */
    int32_t range_lps = h264e_cabac_range_lps[state >> 1][(ctx->range >> 6) - 4];

    /* Update range for MPS (most probable symbol) */
    ctx->range -= range_lps;
    
    /* If skip value is LPS, adjust low value and swap ranges */
    if (skip != (state & 1) ) {
        ctx->low += ctx->range;
        ctx->range = range_lps;
    }

    /* Update context state using transition table */
    ctx->state = h264e_cabac_transition[state][skip];

    /* Renormalize range coder after update */
    h264e_cabac_renorm(ctx);
}

/*
 * Write CABAC terminal symbol (end of slice)
 * Encodes special binary symbol indicating slice completion
 */
static void h264e_cabac_terminal(h264e_cabac *ctx)
{
    /* Fixed value 2 for terminal symbol range */
    ctx->range -= 2;
    h264e_cabac_renorm(ctx);
}

/*
 * Flush CABAC coder and output final bits
 * Completes entropy coding and writes remaining bits to bitstream
 */
static void h264e_cabac_flush(h264e_cabac *ctx)
{
    /* end_of_slice_flag = 1 - mark slice end */
    ctx->low += ctx->range - 2;
    ctx->low |= 1;
    ctx->low <<= 9;
    ctx->queue += 9;

    /* Output accumulated bytes */
    h264e_cabac_putbyte( ctx );
    h264e_cabac_putbyte( ctx );

    /* Shift remaining bits and finalize */
    ctx->low <<= -ctx->queue;
    ctx->low |= 1 << 10;
    ctx->queue = 0;

    h264e_cabac_putbyte( ctx );

    /* Output any remaining outstanding bytes */
    while (ctx->bytes_outstanding > 0) {
        vc_writer_put_bits(ctx->s, 0xff, 8);
        ctx->bytes_outstanding--;
    }
}

/*
 * Write P-skip slice with all macroblocks skipped
 * Encodes slice with all macroblocks set to skip (no residual data)
 * Used for efficient encoding when no coding gain from encoding residuals
 */
int32_t h264e_slice_write_pskip(struct h264e_ctx_s *ctx, struct h264e_slice_s *slice,
	 struct vc_packet_s *pkt)
{
	struct vc_write_ctx_s stream;
	struct vc_write_ctx_s *s = &stream;
	int32_t byte_cnt = 0;
	unsigned char *ptr = pkt->data + pkt->length;
	
	/* Calculate macroblock grid dimensions */
	int mb_w = VC_ALIGN(ctx->cfg->prep.width, 16) / 16;
	int mb_h = VC_ALIGN(ctx->cfg->prep.height, 16) / 16;

	/* Initialize bitstream writer */
	osal_memset(s, 0, sizeof(struct vc_write_ctx_s));
	vc_writer_init(s, ptr, pkt->size);

	/* Write NAL unit start code and header */
	vc_writer_put_raw_bits(s, 0, 24);
	vc_writer_put_raw_bits(s, 1, 8);
	h264e_write_nal_type(s, slice->nal_type, slice->nal_reference_idc);
	
	/* Encode slice header syntax */
	h264e_code_slice_header(s, slice);

	/* Encode macroblock skip flags using appropriate entropy coding */
	if (slice->entropy) {
		/* CABAC mode - encode skip flags with context adaptation */
		h264e_cabac ctx;
		int32_t i;

		/* Initialize CABAC context with slice QP and initialization index */
		init_context(&ctx, slice->slice_qp, slice->cabac_init_idc, s);

		/* Encode skip flag for each macroblock */
		for (i = 0; i < mb_w * mb_h; i++) {
			if (i)
				h264e_cabac_terminal(&ctx);

			h264e_cabac_write_skip_flag(&ctx);
		}
		/* Flush final bits and output remaining data */
		h264e_cabac_flush(&ctx);
	} else {
		/* CAVLC mode - encode skip count directly */
		vc_writer_put_ue(s, mb_w * mb_h);
		h264e_dbg_slice("used bit %d mb_skip_run %d\n", vc_writer_bits(s), mb_w * mb_h);
		vc_writer_trailing(s);
	}
	
	/* Finalize and return encoded size */
	vc_writer_flush(s);
	byte_cnt = s->byte_cnt + (s->buffered_bits ? 1 : 0);
	return byte_cnt;
}



