// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "enc_hal_api.h"
#include "vc_cfg.h"
#include "hal_h264e_debug.h"
#include "h264e_slice.h"
#include "vc_mem.h"
#include "hal_vepu_common.h"
#include "vc_common.h"
#include "hal_hw_bufs.h"
#include "vc_device.h"

unsigned int hal_h264e_debug;

struct hal_h264e_ctx_s {
	struct vc_enc_set_cfg_s *cfg;
	struct vc_device *dev;
	/* syntax for input from enc_impl */
	unsigned int updated;

	struct h264e_slice_s *slice;
	void       *reg;
	struct vc_table_reg_s  tab_reg;
	/* syntax for output to enc_impl */
	struct enc_rc_task_info_s hal_rc_cfg;
	struct hw_param_cfg_s hw_cfg;
	struct hw_bufs_mgr_s  buf_mgr;
	struct stream_overflow_s bs_ovf;

	int num_pel_in_ctu;
	int ctu_num_in_row;
	int num_ctu_row;
	int dpb_tlb_size;
	int ref_tlb_size;
	int prg_tlb_size;
	unsigned int frame_width_in_ctus;
	unsigned int frame_height_in_ctus;
	/* roi */
	void *roi_data;
	int roi_qp_mode;
	u64 iapu_phy;
	u64 ilf_b_phy;
	u64 nm_b_phy;
	uint32_t buf_init_done;
};

enum vc_ret_e hal_h264e_init(void *hal, struct vc_enc_hal_cfg_s *cfg)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;
	struct vc_enc_hw_cfg_s *enc_hw_cfg = &cfg->cfg->hw;

	hal_h264e_enter();
	ctx->cfg = cfg->cfg;
	ctx->reg = vc_calloc(struct vc_vepu_reg_s, 1);
	if (ctx->reg == NULL) {
		vc_err_f("alloc reg size fail\n");
		return VC_ERR_MALLOC;
	}
	vc_device_init(&ctx->dev, VPU_CLIENT_VEPU);
	if (!ctx->dev) {
		vc_err_f("vc dev create fail\n");
		vc_free(ctx->reg);
		return VC_ERR_MALLOC;
	}

	vepu_init_hw_cfg(enc_hw_cfg, CODEC_H264);
	ctx->roi_qp_mode = 0; /*0 max 1 min 2 avg*/
	{
		int iapu_size = VC_ALIGN(((ENC_MAX_SUPPORT_WIDTH + 63) / 64) * 128, 1024);
		int ilf_b_size = VC_ALIGN(((ENC_MAX_SUPPORT_WIDTH + 63) / 64) * 512, 1024);

		ctx->iapu_phy = vc_device_get_share_buf(ctx->dev);
		ctx->ilf_b_phy = ctx->iapu_phy + iapu_size;
		ctx->nm_b_phy = ctx->ilf_b_phy + ilf_b_size;
	}
	hal_h264e_leave();
	return VC_OK;
}

enum vc_ret_e hal_h264e_deinit(void *hal)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;

	hal_h264e_enter();
	if (ctx->buf_init_done) {
		hw_bufs_mgr_deinit(&ctx->buf_mgr);
		ctx->buf_init_done = 0;
	}
	if (ctx->reg) {
		vc_free(ctx->reg);
		ctx->reg = NULL;
	}
	if (ctx->dev) {
		vc_device_deinit(ctx->dev);
		ctx->dev = NULL;
	}
	hal_h264e_leave();
	return VC_OK;
}

// prepare function after encoder config is set
enum vc_ret_e hal_h264e_prepare(void *hal)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;
	struct EncRefInfo *ref_info = enc_ref_cfg_get_dpb_info(ctx->cfg->ref_cfg);
	struct vc_enc_prep_cfg_s *prep = &ctx->cfg->prep;
	struct vc_enc_h264_cfg_s *h264 = &ctx->cfg->codec.h264;
	struct hw_bufs_cfg_s buf_cfg;
	struct hw_bufs_mgr_s *buf_mgr = &ctx->buf_mgr;
	int ctb_size = 16;


	hal_h264e_enter();

	setup_resi_model(eAVC, h264->h264_entropy.entropy_enc_mode_i, 0,
					 &ctx->hw_cfg.rdo_cfg);

	vepu_setup_hw_base_cfg(&ctx->hw_cfg, eAVC,
		VC_ALIGN(prep->width, 16), VC_ALIGN(prep->height, 16));
	ctx->ctu_num_in_row = (prep->width + ctb_size - 1) / ctb_size;
	ctx->num_ctu_row = (prep->height  + ctb_size - 1) / ctb_size;
	ctx->frame_width_in_ctus   = ctx->ctu_num_in_row;
	ctx->frame_height_in_ctus  = ctx->num_ctu_row;
	ctx->num_pel_in_ctu = ctb_size * ctb_size;
	if (!ctx->buf_init_done) {
		osal_memset(&buf_cfg, 0, sizeof(buf_cfg));
		buf_cfg.width = prep->width;
		buf_cfg.height = prep->height;
		buf_cfg.max_dpb_num = ref_info->dpb_size + 1;
		buf_cfg.is_avc = 1;
		buf_cfg.vbc_en = ctx->cfg->hw.vbc_en;
		buf_cfg.is_rec_ref_shared = ctx->cfg->hw.rec_ref_shared_en;
		buf_cfg.pool = (struct vb_buf_pool_s *)ctx->cfg->hw.p_vb_venc_buf;
		if (hw_bufs_mgr_init(buf_mgr, &buf_cfg)) {
			hw_bufs_mgr_deinit(buf_mgr);
			return VC_NOK;
		}
		ctx->buf_init_done = 1;
	}
	vepu_update_hw_cfg(&ctx->cfg->hw, &ctx->hw_cfg, ctx->cfg->sbm_on);
	ctx->cfg->hw.change = 0;
	hal_h264e_leave();
	return VC_OK;
}

static void h264e_set_reg_vc_mm(struct hal_h264e_ctx_s *ctx,  struct hal_enc_task_s *task)
{
	struct hw_param_cfg_s *hw_cfg = &ctx->hw_cfg;
	struct vc_enc_prep_cfg_s *prep = &ctx->cfg->prep;
	struct algo_cfg_s *algo_cfg = &hw_cfg->algo_cfg;
	struct enc_setting_s *enc_setting_cfg = &hw_cfg->enc_setting_cfg;
	struct cu_ctrl_cfg_s *cu_ctrl_cfg = &hw_cfg->cu_ctrl_cfg;
	struct h264e_slice_s *slice = ctx->slice;
	//struct h264e_sps_s *sps = slice->sps;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct VC_MM_C *mm_reg = &reg->vc_mm_reg;
	struct VC_MEM_C *mem_reg = &reg->vc_mem_reg;
	struct VC_HDR_C *hdr_reg = &reg->vc_hdr_reg;
	struct VC_ENC_C *enc_reg = &reg->vc_enc_reg;

	enum slice_type_e slice_type = slice->slice_type;
	int slice_ctu_rs_start      = slice->slice_cur_start_ctu_ts_addr;
	int slice_ctu_rs_end        = slice->slice_cur_end_ctu_ts_addr;
	int ctu_width               = 16;
	int frm_width_in_ctu        = ctx->frame_width_in_ctus;

	int slice_start_x = (slice_ctu_rs_start % frm_width_in_ctu) * ctu_width;
	int slice_start_y = (slice_ctu_rs_start / frm_width_in_ctu) * ctu_width;
	int slice_end_x   = ((slice_ctu_rs_end - 1) % frm_width_in_ctu) * ctu_width;
	int slice_end_y   = ((slice_ctu_rs_end - 1) / frm_width_in_ctu) * ctu_width;
	int min_cu_size = 0;

	mm_reg->h10.reg_avc_mode = 1;
	mm_reg->h10.reg_src_vbc_ena =  0;
	mm_reg->h10.reg_vbc_ena = ctx->cfg->hw.vbc_en ? 1 : 0;

	// Source Format
	// 0: I420
	// 1: NV12
	// 2: NV21
	// 3: Reserved
	// 4: Reserved
	// 5: Tile32x32
	// 6: Tile32x16
	// 7: Tile16x32
	if (task->frame->cbcr_interleave)
		mm_reg->h80.reg_src_fmt      = 1; //todo
	else if (task->frame->nv21)
		mm_reg->h80.reg_src_fmt      = 2; //todo
	mm_reg->h80.reg_src_rotate = prep->rotation;
	mm_reg->h80.reg_src_mirror = prep->mirroring;


	if (prep->format.h26x_format > VC_FORMAT_YUV_NONE) { //rgbcase
		mm_reg->h80.reg_src_rgb_ena = 1;
		mm_reg->h80.reg_src_rgb_mode = prep->format.h26x_format - VC_FORMAT_XRGB_8888;
		mm_reg->h80.reg_src_rgb2yuv_sel = prep->formula;
		mm_reg->h80.reg_src_rgb_big_endian = prep->rgb_endian;

	}
	mm_reg->h88.val = task->frame->phy_addr_y;//get_hw_base(&ctx->buf_mgr, "src_y", -1);
	mm_reg->h90.val   = task->frame->phy_addr_cb;//get_hw_base(&ctx->buf_mgr, "src_cb", -1);
	mm_reg->h98.val   = 0x0;
	if (task->frame->phy_qpmap && (task->frame->map_mode == MAP_MODE_QPMAP)) {
		mem_reg->hA0.val = task->frame->phy_qpmap;
		mem_reg->hA8.reg_qpmap_pit = (((prep->width + 2047) / 2048) * 16 * 8) >> 5;
		enc_reg->h14.reg_enc_qpmap_mode = 1;
	}

	mm_reg->hA0.reg_src_width_m1   = prep->width - 1;
	mm_reg->hA0.reg_src_height_m1  = prep->height - 1;
//	stride = task->frame->stride ? task->frame->stride : prep->width;
	if (mm_reg->h80.reg_src_rgb_ena == 1) {
		mm_reg->hA4.reg_src_luma_pit = (VC_ALIGN(task->frame->stride * 4, 32) >> 4);
		mm_reg->hA4.reg_src_chroma_pit = 0;
	} else {
		if (prep->rotation == VC_ENC_ROT_90 || prep->rotation == VC_ENC_ROT_270) {
			mm_reg->hA4.reg_src_luma_pit   = (VC_ALIGN(prep->height, 32) >> 4);
			mm_reg->hA4.reg_src_chroma_pit = mm_reg->hA4.reg_src_luma_pit;
		} else {
			mm_reg->hA4.reg_src_luma_pit   = (VC_ALIGN(task->frame->stride, 32) >> 4);
			mm_reg->hA4.reg_src_chroma_pit = mm_reg->hA4.reg_src_luma_pit;
		}
	}

	slice_start_x = VC_ALIGN(slice_start_x, 8);
	slice_start_y = VC_ALIGN(slice_start_y, 8);
	slice_end_x   = VC_ALIGN(VC_MIN(slice_end_x + ctu_width, VC_ALIGN(prep->width, 16)), 8);
	slice_end_y   = VC_ALIGN(VC_MIN(slice_end_y + ctu_width, VC_ALIGN(prep->height, 16)), 8);

	// minus 1
	mm_reg->hA8.reg_src_st_x8 = (slice_start_x == 0) ? 0 : ((slice_start_x >> 3) - 1);
	mm_reg->hA8.reg_src_st_y8 = (slice_start_x == 0) ? 0 : ((slice_start_x >> 3) - 1);
	mm_reg->hAC.reg_src_end_x8 = (slice_end_x >> 3) - 1;
	mm_reg->hAC.reg_src_end_y8 = (slice_end_y >> 3) - 1;

	// Set width and height before firing source buffer.
	min_cu_size = 8;
	hdr_reg->sps_reg_h14.reg_pic_width_cu_m1 = VC_ALIGN(prep->width, 16) / min_cu_size  - 1;
	hdr_reg->sps_reg_h14.reg_pic_height_cu_m1 = VC_ALIGN(prep->height, 16) / min_cu_size - 1;
	hdr_reg->sps_reg_h18.reg_pic_width_ctu_m1 = (prep->width + 63) / 64 - 1;
	hdr_reg->sps_reg_h18.reg_pic_height_ctu_m1 = (prep->height + 63) / 64 - 1;

	// Set VC_ENC_h00 before firing source buffer.
	enc_reg->h00.reg_enc_force_all_intra = 0;
	enc_reg->h00.reg_enc_force_all_inter =
		(slice_type == P_SLICE) ? algo_cfg->DisablePfrmIntra : 0;
	enc_reg->h00.reg_enc_force_zero_mv   = 0;
	enc_reg->h00.reg_enc_force_skip      = 0;
	enc_reg->h00.reg_enc_multi_ref_en    = 0;
	enc_reg->h00.reg_enc_cons_mv_en      = enc_setting_cfg->enable_constrained_mv;
	enc_reg->h00.reg_enc_cons_mvd_en     = enc_setting_cfg->enable_constrained_mvd;
	enc_reg->h00.reg_enc_mv_clip_en      = 1;
	enc_reg->h00.reg_enc_cons_fme        = 0;
	enc_reg->h00.reg_enc_cons_mrg        = enc_setting_cfg->enable_constrained_merge_cand;
	enc_reg->h00.reg_enc_fg_cost_en      = algo_cfg->cost_penalty_cfg.EnableForeground;
	enc_reg->h00.reg_enc_dis_inter_i4    = algo_cfg->DisablePfrmIntra4 ? 1 : 0;


	// Set i4 early termination before reg_read_src_go.
	enc_reg->h4C.reg_i4_madi_thr        = cu_ctrl_cfg->i4_madi_thr;
	enc_reg->h4C.reg_i4_early_term_en   = 0x1;
	enc_reg->h50.reg_pic_i4_term_target = cu_ctrl_cfg->pic_target_i4_term;

	mm_reg->hB0.reg_read_src_go = 1;
//  stream bs
	mm_reg->h50.reg_bs_cavlc_1st_byte = slice->slice_header_cavlc_last_byte;
	mm_reg->h50.reg_bs_cavlc_valid_bit_nb = slice->slice_header_bit_sz & 7;
	hal_set_stream_bs_reg(mm_reg, task->output);
}

static void h264e_set_reg_vc_hdr(struct hal_h264e_ctx_s *ctx)
{
	struct h264e_slice_s *slice = ctx->slice;
	struct h264e_sps_s *sps = slice->sps;
	struct h264e_pps_s *pps = slice->pps;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct VC_HDR_C *hdr_reg = &reg->vc_hdr_reg;
	enum slice_type_e slice_type = slice->slice_type;
	uint32_t cabac_init_type = 0;
	int slice_idx = 0;
	int frame_width_in_ctus = ctx->frame_width_in_ctus;
	// not support tile, ts is equal to rs
	int slice_ts_addr_start = slice->slice_cur_start_ctu_ts_addr;
	int slice_ts_addr_end   = slice->slice_cur_end_ctu_ts_addr;

	if (slice_idx == 0) {
		hdr_reg->sps_reg_h00.reg_min_cu_sz = 1; //8
		hdr_reg->sps_reg_h00.reg_ctu_sz = 4; //64
		hdr_reg->sps_reg_h00.reg_min_tu_sz = 0;
		hdr_reg->sps_reg_h00.reg_max_tu_sz = pps->transform_8x8_mode_flag == 0 ? 0 : 1;
		hdr_reg->sps_reg_h00.reg_max_tu_dep_inter_m1 = 0;
		hdr_reg->sps_reg_h00.reg_max_tu_dep_intra_m1 = 0;
		hdr_reg->sps_reg_h00.reg_avc_txm8_flag = pps->transform_8x8_mode_flag == 0 ? 0 : 1;
		hdr_reg->sps_reg_h04.reg_luma_bitdepth = (1 << sps->bit_depth_luma_minus8);
		hdr_reg->sps_reg_h04.reg_chroma_bitdepth = (1 << sps->bit_depth_chroma_minus8);

		hdr_reg->sps_reg_h08.reg_pcm_luma_bitdepth = (1 << sps->bit_depth_luma_minus8);
		hdr_reg->sps_reg_h08.reg_pcm_chroma_bitdepth = (1 << sps->bit_depth_chroma_minus8);
		hdr_reg->sps_reg_h08.reg_pcm_min_cu_sz = 0;
		hdr_reg->sps_reg_h08.reg_pcm_ctu_sz = 0;
		hdr_reg->sps_reg_h10.reg_amp_flag = 0;
		hdr_reg->sps_reg_h10.reg_sao_flag = 0;
		hdr_reg->sps_reg_h10.reg_pcm_flag = 0;
		hdr_reg->sps_reg_h10.reg_sis_flag = 0;

		// PPS
		//pps->getDependentSliceSegmentsEnabledFlag();
		hdr_reg->pps_reg_h80.reg_dependent_slice_flag = 0;
		hdr_reg->pps_reg_h80.reg_signed_hiding_flag   = 0;
		//pps->getSignDataHidingEnabledFlag();
		hdr_reg->pps_reg_h80.reg_tile_flag            = 0;//pps->getTilesEnabledFlag();
		hdr_reg->pps_reg_h80.reg_tmp_mvp_flag         = 0;
		hdr_reg->pps_reg_h80.reg_weight_pred_flag     = pps->weighted_pred_flag;
		hdr_reg->pps_reg_h80.reg_weight_bipred_flag   = pps->weighted_bipred_idc;
		hdr_reg->pps_reg_h80.reg_use_integer_mv       = 0;
		hdr_reg->pps_reg_h80.reg_trans_bypass_flag    = 0;
		hdr_reg->pps_reg_h80.reg_entropy_sync_flag    = 0;
		hdr_reg->pps_reg_h80.reg_parallel_mgr_lvl_m2  = 0;

		hdr_reg->pps_reg_h80.reg_avc_entropy_coding   = slice->entropy;
		hdr_reg->pps_reg_h84.reg_cur_poc              = slice->poc;
	}

	hdr_reg->pps_reg_h80.reg_cons_intra_pred      = pps->constrained_intra_pred_flag;
	// Slice
	cabac_init_type = slice->cabac_init_idc;

	hdr_reg->slice_reg_h104.reg_i_slice = (slice_type == I_SLICE) ? 1 : 0;
	hdr_reg->slice_reg_h104.reg_p_slice = (slice_type == P_SLICE) ? 1 : 0;
	hdr_reg->slice_reg_h104.reg_b_slice = (slice_type == B_SLICE) ? 1 : 0;
	hdr_reg->slice_reg_h104.reg_cabac_init_type = cabac_init_type;
	hdr_reg->slice_reg_h104.reg_col_l0_flag =  1;
	hdr_reg->slice_reg_h104.reg_wb_mv_flag = (slice_type == I_SLICE) ? 0 : 1;

	hdr_reg->slice_reg_h108.reg_num_ref_l0_act_m1 = slice->num_ref_idx[REF_PIC_LIST_0] - 1;
	hdr_reg->slice_reg_h108.reg_num_ref_l1_act_m1 = slice->num_ref_idx[REF_PIC_LIST_1] - 1;
	hdr_reg->slice_reg_h108.reg_col_ref_idx       = slice->col_ref_idx;
	hdr_reg->slice_reg_h108.reg_max_merge_cand_m1 = 0;
	hdr_reg->slice_reg_h140.reg_slice_qp = slice->slice_qp;
	hdr_reg->slice_reg_h140.reg_slice_cb_qp_ofs = pps->cb_qp_index_offset;
	hdr_reg->slice_reg_h140.reg_slice_cr_qp_ofs = pps->cr_qp_index_offset;
	hdr_reg->slice_reg_h150.reg_slice_ilf_dis       = slice->disable_deblocking_filter_idc;
	hdr_reg->slice_reg_h150.reg_slice_ilf_cross_dis = 0;
	hdr_reg->slice_reg_h150.reg_slice_beta_ofs_div2 = slice->slice_beta_offset_div2;
	hdr_reg->slice_reg_h150.reg_slice_tc_ofs_div2   = slice->slice_alpha_c0_offset_div2;
	hdr_reg->slice_reg_h150.reg_sao_luma_flag       = 0;
	hdr_reg->slice_reg_h150.reg_sao_chroma_flag     = 0;


	hdr_reg->slice_reg_h160.reg_ctu_st_x = slice_ts_addr_start % frame_width_in_ctus;
	hdr_reg->slice_reg_h160.reg_ctu_st_y = slice_ts_addr_start / frame_width_in_ctus;

	hdr_reg->slice_reg_h164.reg_ctu_end_x =
		((slice_ts_addr_end - 1) % frame_width_in_ctus) / 4;
	hdr_reg->slice_reg_h164.reg_ctu_end_y =
		((slice_ts_addr_end - 1) / frame_width_in_ctus) / 4;
	hdr_reg->slice_reg_h164.reg_cu_end_x16 =
		((slice_ts_addr_end - 1) % frame_width_in_ctus) & 0x3;
	hdr_reg->slice_reg_h164.reg_cu_end_y16 =
		((slice_ts_addr_end - 1) / frame_width_in_ctus) & 0x3;
}

static void h264e_set_reg_vc_mem(struct hal_h264e_ctx_s *ctx, struct hal_enc_task_s *task)
{
	struct h264e_slice_s *slice = ctx->slice;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct VC_MEM_C *mem_reg = &reg->vc_mem_reg;
	struct VC_HDR_C *hdr_reg = &reg->vc_hdr_reg;
	struct hw_param_cfg_s *hw_cfg = &ctx->hw_cfg;
	struct algo_cfg_s *algo_cfg = &hw_cfg->algo_cfg;
	int col_fb_idx = 0;
	int curr_fb_index = slice->dpb->curr->slot_index;
	union REG64_C base64;

	ctx->ref_tlb_size = 0;
	ctx->dpb_tlb_size = 0;
	// 1. current rec frame buffer
	base64.val = get_hw_base(&ctx->buf_mgr, "luma_fb", curr_fb_index);
	mem_reg->h60.reg_cur_fb_luma_lbase   = (base64.reg_lsb >> 10);
	mem_reg->h60.reg_cur_fb_luma_mbase   = base64.reg_msb;
	base64.val = get_hw_base(&ctx->buf_mgr, "chroma_fb", curr_fb_index);
	mem_reg->h68.reg_cur_fb_chroma_lbase = ((base64.reg_lsb >> 10));
	mem_reg->h68.reg_cur_fb_chroma_mbase = base64.reg_msb;
	mem_reg->h70.reg_cur_fb_pit = (get_hw_pitch(&ctx->buf_mgr, "luma_fb") >> 5);

	// 2. DPB buffer
	if (slice->slice_type < I_SLICE) {
		int list, ch, ref_idx, reg_cnt = 0;
		uint32_t  *dpb_tbl_reg = (uint32_t  *)&ctx->tab_reg.dpb_addr;
		int list_num = IS_INTER_P(slice->slice_type) ? 1 : 2;

		for (list = 0; list < list_num; list++) {
			int ref_num = slice->num_ref_idx[list];

			for (ref_idx = 0; ref_idx < ref_num; ref_idx++) {
				int fb_index = slice->ref_fb_list[list][ref_idx];
				union REG64_C fb_base[2] = { 0 };

				fb_base[0].val = get_hw_base(&ctx->buf_mgr, "luma_fb", fb_index);
				fb_base[1].val = get_hw_base(&ctx->buf_mgr, "chroma_fb", fb_index);
				for (ch = 0; ch < 2; ch++) {
					mem_reg->h88.reg_prg_dpb_lbase_wd = fb_base[ch].reg_lsb;
					mem_reg->h88.reg_prg_dpb_mbase_wd = fb_base[ch].reg_msb;
					mem_reg->h80.reg_prg_dpb_base_go = 1;
					mem_reg->h80.reg_prg_dpb_base_idx = ch;
					mem_reg->h80.reg_prg_dpb_base_rw = 1;
					mem_reg->h80.reg_prg_dpb_base_type = 0;
					mem_reg->h80.reg_prg_dpb_base_addr = fb_index;
					dpb_tbl_reg[reg_cnt++] = mem_reg->h88.reg_prg_dpb_lbase_wd;
					dpb_tbl_reg[reg_cnt++] = mem_reg->h88.reg_prg_dpb_mbase_wd;
					dpb_tbl_reg[reg_cnt++] = mem_reg->h80.val;
				}
			}
		}
		ctx->dpb_tlb_size = reg_cnt;
	}
	mem_reg->h88.val = 0;
	mem_reg->h80.val = 0;
	// 3. ref list
	if (slice->slice_type < I_SLICE) {
		int list, ref_idx,  reg_cnt = 0;
		int list_num = IS_INTER_P(slice->slice_type) ? 1 : 2;
		uint32_t  *ref_tbl_reg = (uint32_t  *)&ctx->tab_reg.ref_list_info;

		for (list = 0; list < list_num; list++) {
			int ref_num = slice->num_ref_idx[list];

			for (ref_idx = 0; ref_idx < ref_num; ref_idx++) {
				int ref_poc = slice->ref_poc_list[list][ref_idx];
				int fb_index = slice->ref_fb_list[list][ref_idx];
				int is_lt = slice->is_used_long_term[list][ref_idx];

				// POC
				hdr_reg->slice_reg_h110.reg_prg_ref_list_wd = ref_poc;
				hdr_reg->slice_reg_h10c.reg_prg_ref_list_go = 1;
				hdr_reg->slice_reg_h10c.reg_prg_ref_list_idx = list;
				hdr_reg->slice_reg_h10c.reg_prg_ref_list_rw = 1;
				hdr_reg->slice_reg_h10c.reg_prg_ref_list_addr = (ref_idx << 1);
				ref_tbl_reg[reg_cnt++] = hdr_reg->slice_reg_h110.val;
				ref_tbl_reg[reg_cnt++] = hdr_reg->slice_reg_h10c.val;

				// FB_idx
				hdr_reg->slice_reg_h110.reg_prg_ref_list_wd =
					((fb_index << 8) | is_lt);
				hdr_reg->slice_reg_h10c.reg_prg_ref_list_addr = (ref_idx << 1) + 1;
				ref_tbl_reg[reg_cnt++] = hdr_reg->slice_reg_h110.val;
				ref_tbl_reg[reg_cnt++] = hdr_reg->slice_reg_h10c.val;
			}
		}
		ctx->ref_tlb_size = reg_cnt;
	}
	hdr_reg->slice_reg_h110.val = 0;
	hdr_reg->slice_reg_h10c.val = 0;
	// Not support scaling list 0x144 0x148 0x14c
	// 4. HW buffer
	if (slice->slice_type < I_SLICE) {
		if (slice->num_ref_idx[REF_PIC_LIST_0] > 0)
			col_fb_idx = slice->ref_fb_list[REF_PIC_LIST_0][slice->col_ref_idx];
	}

	mem_reg->h10.val = get_hw_base(&ctx->buf_mgr, "mv", col_fb_idx);
	mem_reg->h18.val = get_hw_base(&ctx->buf_mgr, "mv", curr_fb_index);
	mem_reg->h20.reg_nm_col_pit = (get_hw_pitch(&ctx->buf_mgr, "mv") >> 5);
	algo_cfg->enable_smart_enc_isp = 0;
	algo_cfg->enable_smart_enc_ai = 0;
	if (task->frame->map_mode >= MAP_MODE_MOTIONMAP) {
		if (task->frame->phy_qpmap && (task->frame->map_mode & MAP_MODE_MOTIONMAP)) {
			mem_reg->hD0.val = task->frame->phy_qpmap;
			mem_reg->hD8.val = get_hw_pitch(&ctx->buf_mgr, "isp_dqp");
			if (slice->slice_type != I_SLICE)
				algo_cfg->enable_smart_enc_isp = 1;
			else
				algo_cfg->enable_smart_enc_isp = 0;
		}
		if (task->frame->ai_dqp_phy_addr &&
			(task->frame->map_mode & MAP_MODE_AIMAP) &&
			ctx->cfg->hw.ai_cfg.smart_ai_en) {
			algo_cfg->enable_smart_enc_ai = 1;
			mem_reg->hC0.val =  task->frame->ai_dqp_phy_addr;
			mem_reg->hC8.val = get_hw_pitch(&ctx->buf_mgr, "ai_dqp");
		}
	}
	mem_reg->h00.val = ctx->nm_b_phy;
	mem_reg->h30.val = ctx->iapu_phy;
	mem_reg->h40.val =  ctx->ilf_b_phy;
}

void h264e_set_reg_vc_enc(struct hal_h264e_ctx_s *ctx, struct enc_rc_task_s *rc_task)
{
	struct hw_param_cfg_s *hw_cfg = &ctx->hw_cfg;
	struct vc_enc_hw_cfg_s *in_cfg = &ctx->cfg->hw;
	struct vc_enc_prep_cfg_s *prep_cfg = &ctx->cfg->prep;
	struct h264e_slice_s *slice = ctx->slice;
	uint32_t is_en_rc = (ctx->cfg->rc.rc_mode != RC_MODE_FIXQP);
	struct enc_setting_s *enc_cfg = &hw_cfg->enc_setting_cfg;
	struct rdo_est_cfg_s *rdo_cfg = &hw_cfg->rdo_cfg;
	struct motion_cfg_s *motion_cfg = &hw_cfg->motion_cfg;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct VC_ENC_C *enc_reg = &reg->vc_enc_reg;
	struct algo_cfg_s *algo_cfg = &hw_cfg->algo_cfg;
	int ctu_num_in_row;
	int num_ctu_row;
	uint32_t ctu_row_avg_bit;
	struct tab_offset_s tab_ctx;

	tab_ctx.base = ctx->tab_reg.enc_prg_tab;
	tab_ctx.size = ENC_PRG_TAB;
	tab_ctx.offset = 0;

	num_ctu_row = (prep_cfg->height + 63) / 64;
	ctu_num_in_row = (prep_cfg->width + 63) / 64;
	ctu_row_avg_bit = VC_MIN(rc_task->info.bit_target / num_ctu_row, (1 << ROW_AVG_BIT_BD) - 1);

	// VC_ENC_h00 had been set at top_set_reg_vc_mm() before firing source buffer.
	// Start from h04
	enc_reg->h04.reg_enc_cons_pux_lbnd = (enc_cfg->mv_x_lbnd & 0x7fff);
	enc_reg->h04.reg_enc_cons_pux_ubnd = (enc_cfg->mv_x_ubnd & 0x7fff);
	enc_reg->h08.reg_enc_cons_puy_lbnd = (enc_cfg->mv_y_lbnd & 0x7fff);
	enc_reg->h08.reg_enc_cons_puy_ubnd = (enc_cfg->mv_y_ubnd & 0x7fff);

	/*ENC IME X search range, HW only support default (-32, 31)
	 *0: -8, 7
	 *1: -16, 15
	 *2: -32, 31
	 *3: -64, 63;
	 */
	enc_reg->h0C.reg_enc_ime_xsr       = 2;
	enc_reg->h0C.reg_enc_ime_ysr       = 2;
	enc_reg->h0C.reg_enc_mrg_mvx_thr   = enc_cfg->merge_mv_thr_x;
	enc_reg->h0C.reg_enc_mrg_mvy_thr   = enc_cfg->merge_mv_thr_y;
	enc_reg->h0C.reg_enc_ime_mvdx_thr  = enc_cfg->mvd_thr_x;
	enc_reg->h0C.reg_enc_ime_mvdy_thr  = enc_cfg->mvd_thr_y;
	enc_reg->h0C.reg_avc_ime_tmp_en    =  1;

	enc_reg->h14.reg_enc_fixed_qp      = (is_en_rc == 0) ? 1 : 0;

	enc_reg->h40.reg_row_avg_bit        = is_en_rc ? ctu_row_avg_bit : 0;
	if (is_en_rc) {
		enc_reg->h44.reg_err_comp_scl  = (1 << RC_NORM_SCALE_BD) /
			VC_MAX(1, in_cfg->bit_err_smooth_factor);
		enc_reg->h44.reg_ctu_num_norm_scl   = (1 << RC_NORM_SCALE_BD) / ctu_num_in_row;
	} else {
		enc_reg->h44.reg_err_comp_scl       = 0;
		enc_reg->h44.reg_ctu_num_norm_scl   = 0;
	}
	if (rc_task->info.debreath_en) {
		enc_reg->h48.reg_row_qp_delta       = 0;
		enc_reg->h48.reg_row_ovf_qp_delta   = 0;
	} else {
		enc_reg->h48.reg_row_qp_delta       = in_cfg->row_qp_clip;
		enc_reg->h48.reg_row_ovf_qp_delta   = in_cfg->in_row_overflow_qp_delta;
	}
	enc_reg->h1C.reg_enc_max_qp         = rc_task->info.qp_max;
	enc_reg->h1C.reg_enc_min_qp         = rc_task->info.qp_min;
	enc_reg->h1C.reg_enc_max_delta_qp   = 0x1f; // 31
	enc_reg->h1C.reg_enc_min_delta_qp   = 0x20; // -32
	enc_reg->h70.reg_dist_chroma_weight = slice->chroma_weight;
	enc_reg->h54.reg_lms_lrm   = (uint16_t)FLOAT_TO_INT_MODE(FLOAT_MUL(
		INT_TO_FLOAT(1 << LMS_LR_FRAC_BD),
		rdo_cfg->sigfic_scale_lr[0]), 2);
	enc_reg->h54.reg_lms_lrc   = (uint16_t)FLOAT_TO_INT_MODE(FLOAT_MUL(
		INT_TO_FLOAT(1 << LMS_LR_FRAC_BD),
		rdo_cfg->sigfic_scale_lr[1]), 2);
	enc_reg->h58.reg_lms_m_max = (uint32_t)FLOAT_TO_INT_MODE(FLOAT_MUL(
		INT_TO_FLOAT(1 << RESI_MDL_FRAC_BD),
		rdo_cfg->sigfic_scale_max), 2);
	enc_reg->h5C.reg_lms_m_min = (uint32_t)FLOAT_TO_INT_MODE(FLOAT_MUL(
		INT_TO_FLOAT(1 << RESI_MDL_FRAC_BD),
		rdo_cfg->sigfic_scale_min), 2);
	enc_reg->h60.reg_lms_c_max = (int32_t)FLOAT_TO_INT_MODE(FLOAT_MUL(
		INT_TO_FLOAT(1 << RESI_MDL_FRAC_BD),
		rdo_cfg->sigfic_bias_clip), 2);
	enc_reg->h64.reg_lms_c_min = (int32_t)FLOAT_TO_INT_MODE(FLOAT_MUL(
		INT_TO_FLOAT(-(1 << RESI_MDL_FRAC_BD)),
		rdo_cfg->sigfic_bias_clip), 2);

	enc_reg->h70.reg_ml_mv_gain         = get_fix_point_mv_gain(motion_cfg);
	enc_reg->h70.reg_ml_satd_gain       = get_fix_point_sad_gain(motion_cfg);
	enc_reg->h74.reg_fg_th_gain         = get_fix_point_fg_thr_gain(algo_cfg);
	enc_reg->h74.reg_fg_th_ofs          = 0; // reserved
	enc_reg->h74.reg_fg_th_bias         = get_fix_point_fg_thr_bias(algo_cfg);

	enc_reg->h20.reg_enc_mv_range_lbnd = -(2 * algo_cfg->set_mvdx_limit) + 16 * 4 + 4;
	enc_reg->h20.reg_enc_mv_range_ubnd = (2 * algo_cfg->set_mvdx_limit) - 1 - 16 * 4 - 3;
	enc_reg->h24.reg_enc_mvd_range_lbnd = -algo_cfg->set_mvdx_limit * 4 + 16 * 4 + 4;
	enc_reg->h24.reg_enc_mvd_range_ubnd = algo_cfg->set_mvdx_limit * 4 - 1 - (16 * 4) - 3;

	enc_reg->h8C.reg_ai_map_en          = algo_cfg->enable_smart_enc_ai ? 1 : 0;
	enc_reg->h8C.reg_ai_smooth_qp_en    = algo_cfg->ai_smooth_map ? 1 : 0;
	enc_reg->h8C.reg_conf_scale         = (AI_CONF_SCALE & 0x3f);
	enc_reg->h8C.reg_tclip_min          = (AI_TLB_IDX_MIN & 0x1f);
	enc_reg->h8C.reg_tclip_max          = (AI_TLB_IDX_MAX & 0x1f);
	enc_reg->h8C.reg_isp_map_en         = algo_cfg->enable_smart_enc_isp ? 1 : 0;
	enc_reg->h8C.reg_skip_map_en        = algo_cfg->enable_smart_enc_isp_skipmap ? 1 : 0;
	enc_reg->h8C.reg_trans_qp           = ((in_cfg->motion_qp_offset - 3) & 0x7f);
	enc_reg->h8C.reg_motion_qp          = (in_cfg->motion_qp_offset & 0x7f);
	enc_reg->h90.reg_clip_delta_qp_min  = (CLIP_DQP_MIN & 0x7f);
	enc_reg->h90.reg_clip_delta_qp_max  = (CLIP_DQP_MAX & 0x7f);

	vepu_enc_roi_write(&tab_ctx, (struct enc_roi_cfg_s *)ctx->cfg->cvi_roi, enc_reg, 0);
	vepu_enc_tab_write(&tab_ctx, &ctx->cfg->hw, hw_cfg, rc_task, is_en_rc, 1);
	ctx->prg_tlb_size = tab_ctx.offset;
}
static void h264e_set_reg_vbc(struct hal_h264e_ctx_s *ctx)
{
	struct h264e_slice_s *slice = ctx->slice;
	struct vc_enc_prep_cfg_s *prep = &ctx->cfg->prep;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct VBC_SYS_C *vbc_sys_reg = &reg->vbc_sys_reg;
	int curr_fb_index = slice->dpb->curr->slot_index;
	union REG64_C base64;

	base64.val = get_hw_base(&ctx->buf_mgr, "vbc_meta", curr_fb_index);
	vbc_sys_reg->h60.reg_vbc_meta_base_lsb = base64.reg_lsb >> 10;
	vbc_sys_reg->h64.reg_vbc_meta_base_msb = base64.reg_msb;

	vbc_sys_reg->h68.reg_vbc_meta_pit = (get_hw_pitch(&ctx->buf_mgr, "vbc_meta") >> 5);

	base64.val = get_hw_base(&ctx->buf_mgr, "luma_fb", curr_fb_index);
	vbc_sys_reg->h70.reg_vbc_luma_base_lsb = base64.reg_lsb >> 10;
	vbc_sys_reg->h74.reg_vbc_luma_base_msb = base64.reg_msb;

	base64.val = get_hw_base(&ctx->buf_mgr, "chroma_fb", curr_fb_index);
	vbc_sys_reg->h78.reg_vbc_chroma_base_lsb = base64.reg_lsb >> 10;
	vbc_sys_reg->h7C.reg_vbc_chroma_base_msb = base64.reg_msb;

	vbc_sys_reg->hB4.reg_avc_mode = 1;
	vbc_sys_reg->hB4.reg_vbe_ve_db_dis = slice->disable_deblocking_filter_idc;
	vbc_sys_reg->hB4.reg_vbd_ve_db_dis = slice->disable_deblocking_filter_idc;

	vbc_sys_reg->hB4.reg_wbc_luma_y_offset = 1;
	vbc_sys_reg->hB4.reg_wbc_chroma_y_offset = 1;

	if (slice->slice_type < I_SLICE) {
		int ref_idx = 0;
		enum RefPicList eRefPicList = REF_PIC_LIST_0;
		int fb_index = slice->ref_fb_list[eRefPicList][ref_idx];

		base64.val = get_hw_base(&ctx->buf_mgr, "vbc_meta", fb_index);
		vbc_sys_reg->h80.reg_vbd_meta_base_lsb = base64.reg_lsb >> 10;
		vbc_sys_reg->h84.reg_vbd_meta_base_msb = base64.reg_msb;
		vbc_sys_reg->h88.reg_vbd_meta_pit = (get_hw_pitch(&ctx->buf_mgr, "vbc_meta") >> 5);

		base64.val = get_hw_base(&ctx->buf_mgr, "luma_fb", fb_index);
		vbc_sys_reg->h90.reg_vbd_luma_base_lsb = base64.reg_lsb >> 10;
		vbc_sys_reg->h94.reg_vbd_luma_base_msb = base64.reg_msb;

		base64.val = get_hw_base(&ctx->buf_mgr, "chroma_fb", fb_index);
		vbc_sys_reg->h98.reg_vbd_chroma_base_lsb =  base64.reg_lsb >> 10;
		vbc_sys_reg->h9C.reg_vbd_chroma_base_msb = base64.reg_msb;
	}
	vbc_sys_reg->hB0.reg_pic_width_m1 = (prep->width + 15) / 16 * 16 - 1;
	vbc_sys_reg->hB0.reg_pic_height_m1 = prep->height - 1;
}

enum vc_ret_e hal_h264e_gen_regs(void *hal, struct hal_enc_task_s *task)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;
	struct hw_param_cfg_s *hw_cfg = &ctx->hw_cfg;
	struct vc_enc_prep_cfg_s *prep = &ctx->cfg->prep;
	struct algo_cfg_s *algo_cfg = &hw_cfg->algo_cfg;
	struct cu_ctrl_cfg_s *cu_ctrl = &hw_cfg->cu_ctrl_cfg;
	int cu8_num = (prep->width * prep->height) >> 6;

	hal_h264e_enter();
	ctx->slice = (struct h264e_slice_s *)task->syntax.data;
	if (!ctx->slice && !ctx->slice->sps && !ctx->slice->pps) {
		vc_err_f("h264e slice sytax may be wrong\n");
		return VC_NOK;
	}
	calc_i4_term_madi_thr(cu_ctrl, algo_cfg->I4TermRatio, cu8_num, !ctx->slice->poc);
	vepu_set_pic_cost_weight(cu_ctrl, ctx->slice->slice_type == I_SLICE,
					algo_cfg->cost_penalty_cfg.EnableForeground);
	vepu_top_reg_init((struct vc_vepu_reg_s *)ctx->reg);
	osal_memset(&ctx->tab_reg, 0, sizeof(struct vc_table_reg_s));
	if (ctx->cfg->hw.vbc_en)
		h264e_set_reg_vbc(ctx);
	h264e_set_reg_vc_mm(ctx, task);
	h264e_set_reg_vc_mem(ctx, task);
	h264e_set_reg_vc_hdr(ctx);
	h264e_set_reg_vc_enc(ctx, task->rc_task);

	if (ctx->cfg->hw.rec_ref_shared_en) {
		struct h264e_slice_s *slice = ctx->slice;
		int ref_idx = slice->ref_fb_list[0][0];
		struct enc_ref_info ref_info;
		int i = 0;

		if (slice->slice_type == I_SLICE) {
			ref_idx = -1;
			vc_reset_page_table_flag(&ctx->buf_mgr.addr_remap, 0);
		}

		if (task->rc_task->vdpb.refr.is_lt_ref)
			vc_reset_page_table_flag(&ctx->buf_mgr.addr_remap, 1);

		ref_info.is_lt = task->rc_task->status.is_lt_ref;
		ref_info.is_non_ref = task->rc_task->status.is_non_ref;
		ref_info.rec_idx = slice->dpb->curr->slot_index;
		ref_info.ref_idx = ref_idx;
		ref_info.no_use_cur_ref_idx = -1;
		if (slice->st_fb_num > 1) {
			for (i = 0; i < slice->st_fb_num; i++) {
				if (slice->st_fb_list0[i] != ref_info.ref_idx &&
					slice->st_fb_list0[i] != ref_info.rec_idx) {
					ref_info.no_use_cur_ref_idx = slice->st_fb_list0[i];
					break;
				}
			}
		}

		vc_config_page_table(&ctx->buf_mgr.addr_remap,
			&ctx->tab_reg.mmu_reg, &ref_info);
	}

	if (ctx->cfg->hw.cmdq_en)
		trans_reg_to_cmdq_format(&ctx->buf_mgr.cmdq_ctx, (struct vc_vepu_reg_s *)ctx->reg,
			&ctx->tab_reg, ctx->dpb_tlb_size, ctx->ref_tlb_size);

	hal_h264e_leave();

	return VC_OK;
}

// hw operation function
enum vc_ret_e hal_h264e_start(void *hal, struct hal_enc_task_s *task)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct vpu_dev_reg_cfg_s wr_cfg;
	struct vpu_dev_reg_cfg_s rd_cfg;
	enum vc_ret_e ret = VC_OK;

	hal_h264e_enter();

	if (!ctx->cfg->hw.cmdq_en) {
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_MM,
			&reg->vc_mm_reg, CALFDOZER_REG_BASE_MM,
			sizeof(struct VC_MM_C));
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_MEM,
			&reg->vc_mem_reg, CALFDOZER_REG_BASE_MEM,
			sizeof(struct VC_MEM_C));

		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_HDR, &reg->vc_hdr_reg,
					CALFDOZER_REG_BASE_HDR, sizeof(struct VC_HDR_C));
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_L2_DPB,
					&ctx->tab_reg.dpb_addr, 0, ctx->dpb_tlb_size * 4);
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_L2_REF,
					&ctx->tab_reg.ref_list_info, 0, ctx->ref_tlb_size * 4);
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_ENC,
					&reg->vc_enc_reg, CALFDOZER_REG_BASE_ENC, sizeof(struct VC_ENC_C));
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_L2_TBL,
					&ctx->tab_reg.enc_prg_tab, 0,  ctx->prg_tlb_size * 4);
	} else {
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_CMDQ, &reg->vc_cmdq_reg,
			CALFDOZER_REG_BASE_CMDQ + 0x80, sizeof(struct VC_CMDQ_C));
	}

	if (ctx->cfg->sbm_on)
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_SBM_EN,
			&ctx->cfg->sbm_on, 0, 4);

	if (ctx->cfg->hw.rec_ref_shared_en)
		vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, VENC_CLASS_MMU,
			&ctx->tab_reg.mmu_reg.mmu_table, 0,
			ctx->tab_reg.mmu_reg.size * 4);

	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, VENC_CLASS_STAT,
					&reg->vc_stat_reg, CALFDOZER_REG_BASE_STAT, 0x138);
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, VENC_CLASS_L2_MADI,
					reg->vc_stat_reg.frm_madi_hist, 0, 32 * sizeof(int));
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, VENC_CLASS_L2_QP,
					reg->vc_stat_reg.qp_hist, 0, 52 * sizeof(int));
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, VENC_CLASS_L2_CUINF,
					reg->vc_stat_reg.cu_info, 0, 19 * sizeof(int));
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, VENC_CLASS_L2_RDO,
					reg->vc_stat_reg.rdo_param, 0,  64 * sizeof(int));
#ifdef BS_OVERFLOW_SAVE
	osal_memset(&ctx->bs_ovf, 0, sizeof(struct stream_overflow_s));
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, VENC_CLASS_OVERFLOW,
					&ctx->bs_ovf, 0, sizeof(struct stream_overflow_s));
#endif
	ret = vc_device_send_req(ctx->dev);

	hal_h264e_leave();
	return ret;
}

enum vc_ret_e hal_h264e_wait(void *hal, struct hal_enc_task_s *task)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;

	hal_h264e_enter();

	if (vc_device_poll(ctx->dev)) {
		vc_err("wait result fail\n");
		return VC_ERR_TIMEOUT;
	}

	hal_h264e_leave();
	return VC_OK;
}

// return function
enum vc_ret_e hal_h264e_ret_task(void *hal, struct hal_enc_task_s *task)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;
	struct hw_param_cfg_s *hw_cfg = &ctx->hw_cfg;
	struct h264e_slice_s *slice = ctx->slice;
	struct vc_enc_prep_cfg_s *prep = &ctx->cfg->prep;
	struct rdo_est_cfg_s *rdo_cfg = &hw_cfg->rdo_cfg;
	struct vc_vepu_reg_s *reg = (struct vc_vepu_reg_s *)ctx->reg;
	struct VC_STAT_C *reg_state = &reg->vc_stat_reg;
	struct hw_statistic_s *hw_stat = &hw_cfg->hw_stat;
	struct enc_rc_task_info_s *ret_info = &task->rc_task->info;
	int qp, qp_accum = 0, qp_cnt = 0;

	hal_h264e_enter();
	task->header_length += task->output->hdr_size;
	update_stat(reg_state, hw_stat);
	update_resi_model(rdo_cfg, reg_state, 1);
	update_madi(&hw_cfg->cu_ctrl_cfg, hw_stat, reg_state);
	{
		int blk_max_qp = hw_stat->frm_max_qp;
		int blk_min_qp = hw_stat->frm_min_qp;
		int num_pixel = VC_ALIGN(prep->width, 16) * VC_ALIGN(prep->height, 16);
		int num_skip_pixel = reg_state->cu_info[16] * (8 * 8)
			+ reg_state->cu_info[17] * (16 * 16) + reg_state->cu_info[18] * (32 * 32);
		for (qp = blk_min_qp; qp <= blk_max_qp; qp++) {
			qp_accum += reg_state->qp_hist[qp] * qp;
			qp_cnt += reg_state->qp_hist[qp];
		}

		ret_info->bit_real = (reg_state->h4C.reg_stat_frm_bso_blen -
						(task->output->length & 0xf) + task->header_length) * 8;
		hal_h264e_dbg(HAL_H264E_DBG_SIMPLE,
			"ret_info->bit_real = %d\n", ret_info->bit_real);
		hal_h264e_dbg(HAL_H264E_DBG_SIMPLE, "hw_length %zu\n",
					reg_state->h4C.reg_stat_frm_bso_blen -
					task->output->length);
		task->hw_length = reg_state->h4C.reg_stat_frm_bso_blen - (task->output->length & 0xf);
		ret_info->qp_sum = qp_accum;
		ret_info->qp_cnt = qp_cnt;
		ret_info->num_skip = num_skip_pixel;
		ret_info->num_pixel = num_pixel;
		ret_info->number_pixel_align32 = VC_ALIGN(prep->width, 32) *
			VC_ALIGN(prep->height, 32);
		ret_info->mse_sum = hw_stat->frm_mse_sum;
		ret_info->madi_sum = hw_stat->frm_madi_sum;
		ret_info->blk_delta_qp_accum = hw_stat->blk_qp_accum;
		if (slice->slice_type == I_SLICE) {
			ret_info->num_skip = 0;
			ret_info->madp_sum = 0;
		} else {
			ret_info->madp_sum = hw_stat->frm_madp_sum;
			ret_info->num_skip = num_skip_pixel;
		}
	}

	if (ctx->cfg->sbm_on)
		vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);

	task->output->enc_hw_time = reg_state->enc_cycle;
#ifdef BS_OVERFLOW_SAVE
	if (hal_proc_overflow_bs(&ctx->bs_ovf, task->hw_length + task->output->length, task, &reg->vc_mm_reg))
		return VC_ERR_BS_OVERFLOW;
#endif
	if (reg_state->h04_ovfw)
		return VC_ERR_BS_OVERFLOW;

	hal_h264e_leave();
	return VC_OK;
}

enum vc_ret_e hal_h264e_sw_pskip_update(void *hal, struct hal_enc_task_s *task)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;

	hal_h264e_enter();
	if (ctx->cfg->hw.rec_ref_shared_en) {
		struct h264e_slice_s *slice = ctx->slice;
		int ref_idx = slice->ref_fb_list[0][0];
		struct enc_ref_info ref_info;

		ref_info.is_lt = task->rc_task->status.is_lt_ref;
		ref_info.is_non_ref = task->rc_task->status.is_non_ref;
		ref_info.rec_idx = slice->dpb->curr->slot_index;
		ref_info.ref_idx = ref_idx;
		ref_info.no_use_cur_ref_idx = -1;
		vc_pskip_update_page_table(&ctx->buf_mgr.addr_remap,
			&ctx->tab_reg.mmu_reg, &ref_info);
	} else {

	}

	hal_h264e_leave();
	return VC_OK;
}

enum vc_ret_e  hal_h264e_set_isr_cb(void *hal, void *func, int chan_id)
{
	struct hal_h264e_ctx_s *ctx = (struct hal_h264e_ctx_s *)hal;

	vc_device_register_cb(ctx->dev, func, chan_id);
	return VC_OK;
}

const struct vc_enc_hal_api_s hal_h264e_api = {
	.name = "hal_h264e_api",
	.coding = CODEC_H264,
	.ctx_size = sizeof(struct hal_h264e_ctx_s),
	.flag = 0,
	.init = hal_h264e_init,
	.deinit = hal_h264e_deinit,
	.prepare = hal_h264e_prepare,
	.gen_regs = hal_h264e_gen_regs,
	.start = hal_h264e_start,
	.wait = hal_h264e_wait,
	.ret_task = hal_h264e_ret_task,
	.sw_pskip_update = hal_h264e_sw_pskip_update,
	.set_isr_cb = hal_h264e_set_isr_cb,
};
