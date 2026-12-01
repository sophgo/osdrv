// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "osal_types.h"
#include "vb.h"
#include "enc_impl.h"
#include "enc_codec_api.h"
#include "enc_hal_api.h"
#include "vc_enc_debug.h"
#include "vc_mem.h"
#include "h2645_type.h"
#include "h264_type.h"
#include "vc_enc_ref.h"
#include "vc_common.h"
#include "hal_lite_mmu.h"
#define PKT_PS_LEN  1024
#define PKT_SEI_LEN (5 * 1024)

struct EncTask {
	unsigned int seq_idx;
	struct hal_enc_task_s hal_task;
};

static unsigned char uuid_usr_data[16] = {
	0xfa, 0x1f, 0xef, 0x0d, 0x3c, 0xce, 0x4e, 0xa6,
	0x8a, 0x3a, 0x7e, 0x9c, 0x5c, 0x63, 0xbb, 0xbc,
};

enum vc_ret_e  init_jpeg_config(struct vc_enc_inst_s *enc_impl, struct init_enc_cfg_s  *init_enc_cfg)
{
	struct vc_enc_set_cfg_s *cfg = &enc_impl->impl_cfg;
	struct vc_enc_prep_cfg_s *prep = &enc_impl->cfg.prep;
	struct vc_enc_rc_cfg_s *rc = &cfg->rc;
	struct vc_enc_codec_cfg_s *codec = &cfg->codec;


	prep->width = init_enc_cfg->init_jpeg_cfg->pic_width;
	prep->height = init_enc_cfg->init_jpeg_cfg->pic_height;
	prep->format.jpg_format.source_fromat = init_enc_cfg->init_jpeg_cfg->source_format;
	prep->format.jpg_format.packed_format = init_enc_cfg->init_jpeg_cfg->packed_format;
	prep->format.jpg_format.chroma_interleave = init_enc_cfg->init_jpeg_cfg->chroma_interleave;
	enc_impl->stream_buf_size = init_enc_cfg->init_jpeg_cfg->bitstream_buf_size;

	rc->bitrate = init_enc_cfg->init_jpeg_cfg->bitrate;
	rc->frame_rate = init_enc_cfg->init_jpeg_cfg->framerate;
	codec->jpeg.enc_info.open_param.quality = init_enc_cfg->init_jpeg_cfg->quality;

	if (!rc->frame_rate)
		rc->frame_rate = 25;

	switch (init_enc_cfg->init_jpeg_cfg->rot_angle) {
	case 0:
		prep->rotation = VC_ENC_ROT_0;
		break;
	case 1:
		prep->rotation = VC_ENC_ROT_90;
		break;
	case 2:
		prep->rotation = VC_ENC_ROT_180;
		break;
	case 3:
		prep->rotation = VC_ENC_ROT_270;
		break;
	default:
		break;
	}

	if ((init_enc_cfg->init_jpeg_cfg->rot_angle != 0) ||
		(init_enc_cfg->init_jpeg_cfg->mir_dir != 0)) {
			prep->rotation = init_enc_cfg->init_jpeg_cfg->rot_angle;
			prep->mirroring = init_enc_cfg->init_jpeg_cfg->mir_dir;
	}

	/* JPEG marker order */
	osal_memcpy(codec->jpeg.enc_info.jpg_marker_order, init_enc_cfg->init_jpeg_cfg->jpg_marker_order,
		JPG_MARKER_ORDER_BUF_SIZE);
	codec->jpeg.enc_info.stuff_byte_enable =  init_enc_cfg->init_jpeg_cfg->enable_stuff_byte;
	codec->jpeg.enc_info.enc_header_mode = init_enc_cfg->init_jpeg_cfg->enc_header_mode;
	enc_impl->rc_user_cfg_udp = 1;
	return 1;
}

void init_enc_config(struct vc_enc_inst_s *enc_impl, struct init_enc_cfg_s *init_enc_cfg)
{
	int i;
	struct vc_enc_set_cfg_s *cfg = &enc_impl->impl_cfg;
	struct vc_enc_prep_cfg_s *prep = &enc_impl->cfg.prep;
	struct vc_enc_rc_cfg_s *rc = &cfg->rc;
	struct vc_enc_codec_cfg_s *codec = &cfg->codec;

	prep->width = init_enc_cfg->width;
	prep->height = init_enc_cfg->height;
	prep->hor_stride = prep->width;
	prep->ver_stride = prep->height;
	enc_impl->chn_id = init_enc_cfg->s32_chn_num;
	enc_dbg_detail("pic_width = %d, pic_height = %d\n", prep->width, prep->height);
	switch (init_enc_cfg->s32_rotation_angle) {
	case 0:
		prep->rotation = VC_ENC_ROT_0;
		break;
	case 1:
		prep->rotation = VC_ENC_ROT_90;
		break;
	case 2:
		prep->rotation = VC_ENC_ROT_180;
		break;
	case 3:
		prep->rotation = VC_ENC_ROT_270;
		break;
	default:
		break;
	}
	prep->mirroring = init_enc_cfg->s32_mirror_direction;

	//cfg->u32_profile = init_enc_cfg->u32_profile;
	rc->rc_mode = init_enc_cfg->rc_mode;
	//pEncConfig->decoding_refresh_type = init_enc_cfg->decoding_refresh_type;
	rc->ip_qp_delta = init_enc_cfg->s32_ip_qp_delta;
	rc->bg_qp_delta = init_enc_cfg->s32_bg_qp_delta;
	rc->vi_qp_delta = init_enc_cfg->s32_vi_qp_delta;
	enc_dbg_detail("Profile = %d, rc_mode = %d, RefreshType = %d, ",
			init_enc_cfg->u32_profile,
			rc->rc_mode,
			init_enc_cfg->decoding_refresh_type);

	enc_dbg_detail("s32_ip_qp_delta = %d, s32_bg_qp_delta = %d, s32_vi_qp_delta = %d\n",
			rc->ip_qp_delta,
			rc->bg_qp_delta,
			rc->vi_qp_delta);

	rc->i_qp = init_enc_cfg->iqp;
	rc->p_qp = init_enc_cfg->pqp;
	rc->gop = init_enc_cfg->gop;
	rc->bitrate = init_enc_cfg->bitrate;
	enc_dbg_detail("iqp = %d, pqp = %d, gop = %d, bitrate = %d\n",
		   init_enc_cfg->iqp, init_enc_cfg->pqp,
		   init_enc_cfg->gop, init_enc_cfg->bitrate);

	rc->frame_rate = init_enc_cfg->framerate;
	rc->stat_time = init_enc_cfg->stat_time;
	enc_dbg_detail("framerate = %d, stat_time = %d\n",
		init_enc_cfg->framerate, rc->stat_time);

	if (init_enc_cfg->virtual_i_period) {
		rc->virtual_i_period = init_enc_cfg->virtual_i_period;
		enc_dbg_detail("virtual_i_period = %d\n", rc->virtual_i_period);
	}

	// user data bufs
	cfg->user_data_buf_size = init_enc_cfg->user_data_max_len;
	for (i = 0; i < NUM_OF_USER_DATA_BUF; i++) {
		cfg->user_data_buf[i] =
			(unsigned char *)vc_calloc(unsigned char, cfg->user_data_buf_size);
		cfg->user_data_len[i] = 0;
	}
	codec->coding = init_enc_cfg->codec;
	if (init_enc_cfg->codec == CODEC_H264) {
		struct vc_enc_h264_cfg_s *h264 = &codec->h264;

		switch (init_enc_cfg->u32_profile) {
		case DRV_H264E_PROFILE_BASELINE:
			h264->profile = BASELINE;
			break;
		case DRV_H264E_PROFILE_MAIN:
			h264->profile = MAIN;
			break;
		case DRV_H264E_PROFILE_HIGH:
			if (init_enc_cfg->symbol_mode) {
				codec->h264.h264_entropy.entropy_enc_mode_i = CABAC;
				codec->h264.h264_entropy.entropy_enc_mode_p = CABAC;
			}
			h264->profile = FREXT_HP;
			break;
		default:
			break;
		}
	} else if (init_enc_cfg->codec == CODEC_H265) {
		struct vc_enc_h265_cfg_s *h265 = &codec->h265;
		h265->profile = init_enc_cfg->u32_profile;
	} else if (init_enc_cfg->codec == CODEC_JPEG) {
		struct vc_enc_jpeg_cfg_s *jpeg = &codec->jpeg;
		struct jpeg_enc_info_s *enc_info = &jpeg->enc_info;

		init_jpeg_config(enc_impl, init_enc_cfg);
		// JPEG use bbc buffer to write header
		enc_impl->hdr_status.ready = 1;
		rc->enc_info = enc_info;
	}
	cfg->hw.rec_ref_shared_en = init_enc_cfg->rec_ref_shared;
	enc_impl->stream_buf_size = init_enc_cfg->bitstream_buffer_size;
	enc_impl->single_es_buf = !init_enc_cfg->b_es_buf_queue_en;
	enc_impl->save_bw_level = init_enc_cfg->u32_save_bw_level;
	prep->change = VC_ENC_PREP_CFG_CHANGE_ALL;
	vc_enc_cmd(enc_impl, ENC_SET_PREP_CFG, prep);
	osal_memcpy(&enc_impl->cfg.rc, &cfg->rc, sizeof(struct vc_enc_rc_cfg_s));
	osal_memcpy(&enc_impl->cfg.codec, &cfg->codec, sizeof(struct vc_enc_codec_cfg_s));
	osal_memcpy(&enc_impl->cfg.hw, &cfg->hw, sizeof(struct vc_enc_hw_cfg_s));
}

enum vc_ret_e vc_enc_init(struct vc_enc_inst_s **enc_impl, struct init_enc_cfg_s *cfg)
{
	enum vc_ret_e ret = VC_OK;
	enum CODEC_TYPE coding = cfg->codec;
	struct enc_codec_ctx_s *enc_codec = NULL;
	struct vc_enc_inst_s *p = NULL;
	struct vc_enc_hal_impl_s *enc_hal = NULL;
	struct vc_enc_hal_cfg_s enc_hal_cfg;
	struct enc_codec_cfg_s codec_cfg;
	int pkt_que_depth = NUM_OF_PKT_QUEUE_BUF;
	if (enc_impl == NULL) {
		vc_err_f("failed to malloc context\n");
		return VC_ERR_NULL_PTR;
	}

	*enc_impl = NULL;
	p = vc_calloc(struct vc_enc_inst_s, 1);
	if (p == NULL) {
		vc_err_f("failed to malloc context\n");
		return VC_ERR_MALLOC;
	}
	osal_mutex_init(&p->stream_lock);
	osal_wait_init(&p->stream_wait);
	osal_wait_init(&p->es_buf_wait);
	osal_atomic_set(&p->es_buf_invalid, 0);
	ret = enc_ref_vdpb_init(&p->refs);
	if (ret) {
		vc_err_f("could not init enc refs\n");
		goto ERR_RET;
	}

	enc_hal_cfg.coding = coding;
	enc_hal_cfg.cfg = &p->impl_cfg;

	codec_cfg.coding = coding;
	codec_cfg.cfg = &p->impl_cfg;

	ret = enc_codec_init(&enc_codec, &codec_cfg);
	if (ret) {
		vc_err_f("could not init codec\n");
		goto ERR_RET;
	}
	osal_mutex_init(&p->venc_lock);
	init_enc_config(p, cfg);
	ret = vc_enc_hal_init(&enc_hal, &enc_hal_cfg);
	if (ret) {
		vc_err_f("could not init enc hal\n");
		goto ERR_RET;
	}

	p->enc_task = vc_calloc(struct EncTask, 1);
	if (ret) {
		vc_err_f("could not alloc EncTask\n");
		goto ERR_RET;
	}
	vc_rc_init(&p->rc_ctx, coding, NULL);

	ret = enc_ref_cfg_init(&p->impl_cfg.ref_cfg);
	if (ret)
		goto ERR_RET;

	cfg->ring_buf_en = cfg->b_es_buf_queue_en;

	if (cfg->virtual_i_period > 0) {
		struct EncRefParam ref_param;
		vc_log("smart p config in\n");
		osal_memset(&ref_param, 0, sizeof(ref_param));
		ref_param.gop_len = cfg->gop;
		ref_param.vi_len = cfg->virtual_i_period;
		if (enc_ref_cfg_apply_preset(p->impl_cfg.ref_cfg, VI, &ref_param))
			goto ERR_RET;
	} else {
		vc_log("normal ipp config in %p\n", p->impl_cfg.ref_cfg);
		ret = enc_ref_cfg_copy(p->impl_cfg.ref_cfg, enc_ref_default());
		if (ret)
			goto ERR_RET;
	}

	ret = enc_ref_vdpb_set_cfg(p->refs, p->impl_cfg.ref_cfg);
	if (ret)
		goto ERR_RET;

	ret = enc_ref_vdpb_set_rc_igop(p->refs, p->impl_cfg.rc.gop);
	if (ret)
		goto ERR_RET;

	p->coding = coding;
	p->enc_codec = enc_codec;
	p->enc_hal = enc_hal;
	p->start_flag = 0;
	p->impl_cfg.free_cnt = NUM_OF_USER_DATA_BUF;
	if (coding != CODEC_JPEG) {
		struct vc_packet_s *pkt = &p->hdr_pkt;
		if (pkt->buffer.ptr == NULL)
			ret = vc_buffer_alloc(NULL, &pkt->buffer, PKT_PS_LEN, "hdr_buf");

		if (!pkt->buffer.phy_addr)
			goto ERR_RET;
		pkt->data = pkt->buffer.ptr;
		pkt->size = PKT_PS_LEN;
		pkt->hdr_pack = p->hdr_pack;
	}
	if (p->str_pkt.buffer.ptr == NULL && !cfg->ring_buf_en) {
		if (!p->stream_buf_size)
			p->stream_buf_size = cfg->width * cfg->height;

		ret = vc_buffer_alloc(NULL, &p->str_pkt.buffer,
			p->stream_buf_size, "strem_buf");
		if (!p->str_pkt.buffer.phy_addr)
			goto ERR_RET;
	}
	p->stream_que = queue_create_with_lock(MAX_NUM_PACKS, sizeof(struct st_pack_s));
	if (!p->stream_que)
		goto ERR_RET;

	if (cfg->es_buf_queue_depth)
		pkt_que_depth = cfg->es_buf_queue_depth;
	p->pkt_que_depth = pkt_que_depth;
	p->pkt_queue = queue_create_with_lock(pkt_que_depth, sizeof(struct vc_packet_s));
	if (!p->pkt_queue)
		goto ERR_RET;

	p->internal_que = queue_create_with_lock(pkt_que_depth, sizeof(struct stream_pack_s));
	if (!p->internal_que)
		goto ERR_RET;

	if (cfg->ring_buf_en) {
		if (!p->stream_buf_size) {
			if (coding == CODEC_JPEG)
				p->stream_buf_size = cfg->width * cfg->height * 3 / 8;
			else
				p->stream_buf_size = cfg->width * cfg->height / 4;
		}

		if (coding == CODEC_JPEG)
			p->stream_buf_size = VC_MAX(p->stream_buf_size, 0x5000);

		p->stream_buf_size = VC_ALIGN(p->stream_buf_size, 4096);
		ret = vc_buffer_alloc(NULL, &p->ring_hw_buf, p->stream_buf_size, "ring_stream_buf");
		if (ret)
			goto ERR_RET;
		ring_buf_init(&p->ring_buf_impl, &p->ring_hw_buf);
		p->ring_buf_en = cfg->ring_buf_en;
	}
	*enc_impl = p;
	return ret;
ERR_RET:
	vc_enc_deinit(p);
	return ret;
}

static void set_rc_cfg(struct rc_cfg_s *cfg, struct vc_enc_set_cfg_s *cfg_set)
{
	struct vc_enc_rc_cfg_s *rc = &cfg_set->rc;
	struct vc_enc_prep_cfg_s *prep = &cfg_set->prep;
	struct vc_enc_codec_cfg_s *codec = &cfg_set->codec;

	cfg->codec = codec->coding;
	cfg->width = prep->width;
	cfg->height = prep->height;

	cfg->rc_mode            = rc->rc_mode;
	cfg->ip_qp_delta        = rc->ip_qp_delta;
	cfg->bg_qp_delta        = rc->bg_qp_delta;
	cfg->vi_qp_delta        = rc->vi_qp_delta;
	cfg->i_qp               = rc->i_qp;
	cfg->p_qp               = rc->p_qp;
	cfg->gop                = rc->gop;
	cfg->bitrate            = rc->bitrate;
	cfg->change_pos         = rc->change_pos;
	cfg->first_frmstart_qp  = rc->first_frmstart_qp;
	cfg->bg_enhance_en      = rc->bg_enhance_en;
	cfg->bg_delta_qp        = rc->bg_delta_qp;
	cfg->virtual_i_period   = rc->virtual_i_period;
	cfg->frame_rate         = rc->frame_rate;
	cfg->max_i_prop         = rc->max_i_prop;
	cfg->min_i_prop         = rc->min_i_prop;
	cfg->max_qp             = rc->max_qp;
	cfg->min_qp             = rc->min_qp;
	cfg->max_i_qp           = rc->max_i_qp;
	cfg->min_i_qp           = rc->min_i_qp;
	cfg->row_qp_delta       = rc->row_qp_delta;
	cfg->min_still_percent  = rc->min_still_percent;
	cfg->max_still_qp       = rc->max_still_qp;
	cfg->motion_sensitivity = rc->motion_sensitivity;
	cfg->avbr_frm_lost_open = rc->avbr_frm_lost_open;
	cfg->avbr_frm_gap       = rc->avbr_frm_gap;
	cfg->avbr_pure_still_thr = rc->avbr_pure_still_thr;
	cfg->max_qs = rc->max_qfactor;
	cfg->min_qs = rc->min_qfactor;
	if (rc->change & VC_ENC_RC_CFG_CHANGE_DROP_FRM)
		osal_memcpy(&cfg->frame_lost, &rc->frame_lost,
			sizeof(struct frame_lost_s));

	if (rc->change & VC_ENC_RC_CFG_CHANGE_SUPER_FRM)
		osal_memcpy(&cfg->supr_frm, &rc->supr_frm,
			sizeof(struct super_frame_s));

	if (rc->change & VC_ENC_RC_CFG_CHANGE_HIER_QP)
		osal_memcpy(&cfg->hierarchical_qp, &rc->hierarchical_qp,
			sizeof(struct hierarchical_qp_s));

	if (rc->change & VC_ENC_RC_CFG_CHANGE_DEBREATH)
		osal_memcpy(&cfg->debreath_effect, &rc->debreath_effect,
			sizeof(struct debreatheffect_s));

	if (rc->change & VC_ENC_RC_CFG_CHANGE_SMAT_CFG)
		osal_memcpy(&cfg->smart_rc_cfg, &rc->smart_rc_cfg,
			sizeof(struct smart_rc_param_s));

	cfg->max_re_encode_times = rc->max_re_encode_times;
	cfg->stat_time           = rc->stat_time;
	cfg->enc_info            = rc->enc_info;
	rc->change = 0;
}

static enum vc_ret_e vc_enc_proc_rc_update(struct vc_enc_inst_s *enc)
{
	enum vc_ret_e ret = VC_OK;
	// check and update rate control config
	if (enc->rc_user_cfg_udp) {
		struct vc_enc_set_cfg_s *cfg = &enc->impl_cfg;
		struct vc_enc_rc_cfg_s *rc_cfg = &cfg->rc;
		struct rc_cfg_s usr_cfg;

		enc_dbg_detail("rc update cfg start\n");

		osal_memset(&usr_cfg, 0, sizeof(usr_cfg));
		usr_cfg.svc_enable = enc->svc_enable;
		set_rc_cfg(&usr_cfg, cfg);
		ret = vc_rc_update_usr_cfg(enc->rc_ctx, &usr_cfg);
		rc_cfg->change = 0;

		enc_dbg_detail("rc update cfg done\n");
		enc->rc_user_cfg_udp = 0;

	}

	return ret;
}

static enum vc_ret_e add_pack_fifo(struct vc_enc_inst_s *enc_impl,
		struct stream_pack_s *psp, struct vc_packet_s *pack, int is_hdr)
{
	struct st_pack_s *pkt = NULL;
	int ret = 0;

	ret = osal_mutex_lock(&enc_impl->stream_lock);
	if (ret)
		vc_err("lock fail\n");

	if (psp->total_packs >= MAX_NUM_PACKS) {
		vc_err("pack fifo full\n");
		enc_impl->drop_pkt_cnt++;
		if (enc_impl->ring_buf_en && !pack->is_ring && !is_hdr) {
			if (pack->buffer.phy_addr) {
				vc_buffer_free(&pack->buffer);
			}
		}
		osal_mutex_unlock(&enc_impl->stream_lock);
		return VC_NOK;
	}

	pkt = &psp->pack[psp->total_packs];
	osal_memset(pkt, 0, sizeof(struct st_pack_s));

	if (pack->is_ring) {
		struct ring_buf_s  *rbuffer = &pack->rbuffer;

		pkt->u64_phy_addr = rbuffer->buf->phy_addr + rbuffer->start_offset;
		pkt->addr = pack->rbuffer.buf_start;
		pkt->need_free = 1;
		pkt->ring_base_phy_addr = rbuffer->buf->phy_addr;
		pkt->ring_buf_len =  rbuffer->buf->size;
		pack->rbuffer.use_len = pack->length;
		if (pack->length > pkt->ring_buf_len) {
			vc_log("frame pack may be error need check\n");
			vc_log("u64_phy_addr %lx base_phy_addr %lx buf_len %x length %lx\n",
				(unsigned long)pkt->u64_phy_addr,
				(unsigned long)pkt->ring_base_phy_addr,
				pkt->ring_buf_len,
				(unsigned long)pack->length);
			vc_log("start_offset %x r_pos %x, buf_size %d\n",
				pack->rbuffer.start_offset,
				pack->rbuffer.r_pos,
				pack->rbuffer.size);
		}
		if (queue_enqueue(enc_impl->pkt_queue, pack) <= 0) {
			vc_err("queue enqueue failed\n");
			osal_mutex_unlock(&enc_impl->stream_lock);
			return VC_NOK;
		}
	} else {
		pkt->u64_phy_addr = pack->buffer.phy_addr;
		pkt->addr = pack->data;
		pkt->need_free = 0;
	}
	if (enc_impl->ring_buf_en && !pack->is_ring && !is_hdr) {
		enc_dbg_status("push overflow pkt %lx\n", (unsigned long)pack->buffer.phy_addr);
		if (queue_enqueue(enc_impl->pkt_queue, pack) <= 0) {
			vc_err("queue enqueue failed\n");
			if (pack->buffer.phy_addr) {
				vc_buffer_free(&pack->buffer);
			}
			osal_mutex_unlock(&enc_impl->stream_lock);
			return VC_NOK;
		}
		pkt->need_free = 1;
	}
	pkt->nal_type = pack->nal_type;
	pkt->len = pack->length;
	pkt->u64_pts = pack->pts;
	pkt->u32_enc_hw_time = pack->enc_hw_time;
	psp->total_packs++;
	osal_mutex_unlock(&enc_impl->stream_lock);
	if (!is_hdr)
		osal_wait_wakeup(&enc_impl->stream_wait);
	return VC_OK;
}

static int vc_update_user_datas(struct vc_enc_inst_s *enc, struct vc_packet_s *packet)
{
	struct vc_enc_set_cfg_s *cfg = &enc->impl_cfg;
	int ret = 0;

	if (cfg->free_cnt >= NUM_OF_USER_DATA_BUF)
		return ret;

	if (enc->sei_pkt.buffer.ptr == NULL) {
		ret = vc_buffer_alloc(NULL, &enc->sei_pkt.buffer, cfg->user_data_buf_size * NUM_OF_USER_DATA_BUF, "sei_buf");

		if (!enc->sei_pkt.buffer.phy_addr)
			return ret;

		enc->sei_pkt.data = enc->sei_pkt.buffer.ptr;
		enc->sei_pkt.size = cfg->user_data_buf_size * NUM_OF_USER_DATA_BUF;
	}

	packet->length = 0;
	while (cfg->free_cnt < NUM_OF_USER_DATA_BUF) {
		unsigned int i = cfg->read_pos % NUM_OF_USER_DATA_BUF;
		int length = 0;

		enc_codec_add_prefix(enc->enc_codec, packet, &length, uuid_usr_data,
				    cfg->user_data_buf[i],
				    cfg->user_data_len[i]);

		cfg->free_cnt++;
		cfg->read_pos = i + 1;
	}

	if (cfg->codec.coding != CODEC_JPEG) {
		vc_buffer_flush_cache(&packet->buffer);
		add_pack_fifo(enc, &enc->stream_pack, packet, 1);
	}
	return ret;
}

static void vc_venc_update_request_idr(struct vc_enc_inst_s *enc_impl)
{
	if (enc_impl->force_idr) {
		struct EncRefFrmUsrCfg cfg;

		osal_memset(&cfg, 0, sizeof(struct EncRefFrmUsrCfg));
		cfg.force_flag |= ENC_FORCE_IDR;
		enc_ref_vdpb_set_usr_cfg(enc_impl->refs, &cfg);
		enc_impl->force_idr = 0;
	}
}

static void vc_enc_update_qpmap(struct vc_enc_inst_s *enc_impl,
	struct enc_one_pic_cfg_s *frame)
{
	if (enc_impl->impl_cfg.qpmap_info.map_mode) {
		frame->map_mode = enc_impl->impl_cfg.qpmap_info.map_mode;
		frame->phy_qpmap = enc_impl->impl_cfg.qpmap_info.u64_qp_map_phy_addr;
		frame->ai_dqp_phy_addr = enc_impl->impl_cfg.qpmap_info.u64_ai_map_phy_addr;
		enc_impl->impl_cfg.qpmap_info.map_mode = 0;
	}
}
int venc_check_force_pskip(struct vc_enc_inst_s *enc_impl);
enum vc_ret_e vc_enc_impl_cfg_reg(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	struct enc_codec_ctx_s *enc_codec = enc_impl->enc_codec;
	struct vc_enc_hal_impl_s *hal = enc_impl->enc_hal;
	struct enc_rc_task_s *rc_task = hal_task->rc_task;
	union enc_frm_status_s *frm = &hal_task->rc_task->status;
	struct enc_vdpb_stat_s *vdpb = &rc_task->vdpb;
	enum vc_ret_e ret = VC_OK;

	ret = osal_mutex_lock(&enc_impl->venc_lock);
	if (ret)
		vc_err("lock fail\n");

	//decide next pic type
	enc_ref_vdpb_get_next(enc_impl->refs, vdpb);
	frm->val = vdpb->curr.val;

	if (frm->is_intra) {
		frm->slice_type = I_SLICE;
		if (rc_task->status.force_pskip)
			enc_impl->move_next_skip = 1;
		rc_task->status.force_pskip = 0;
	} else {
		frm->slice_type = P_SLICE;
		if (enc_impl->move_next_skip) {
			rc_task->status.force_pskip = 1;
			enc_impl->move_next_skip = 0;
		}
	}


	/*append ps to idr frame*/
	if (frm->is_idr && enc_impl->coding != CODEC_JPEG) {
		int i = 0;
		for (i = 0; i < enc_impl->hdr_pkt.hdr_cnt; i++) {
			struct vc_packet_s pkt;
			struct vc_hdr_pack_s *hdr = &enc_impl->hdr_pkt.hdr_pack[i];

			osal_memset(&pkt, 0, sizeof(struct vc_packet_s));
			pkt.data = enc_impl->hdr_pkt.buffer.ptr + hdr->offset;
			pkt.length = hdr->len;
			pkt.nal_type = hdr->nal_type;
			pkt.pts = hal_task->frame->u64_pts;
			pkt.buffer.phy_addr = enc_impl->hdr_pkt.buffer.phy_addr + hdr->offset;
			add_pack_fifo(enc_impl, &enc_impl->stream_pack, &pkt, 1);
		}
	}

	ret = vc_update_user_datas(enc_impl, &enc_impl->sei_pkt);
	if (ret) {
		vc_err("vc_update_user_datas :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
	//enc_dbg_detail("task %d enc_codec_gen_hdr\n", frm->seq_idx
	enc_dbg_detail("task %d enc_codec_oneframe\n", frm->seq_idx);
	enc_dbg_detail("task %d rc hal start\n", frm->seq_idx);
	hal_task->output->pts = hal_task->frame->u64_pts;
	hal_task->output->dts = hal_task->frame->u64_pts;
	if (enc_impl->impl_cfg.rc.rc_mode == RC_MODE_UBR &&
		enc_impl->impl_cfg.usr_rc.u32_frame_qp &&
		enc_impl->impl_cfg.usr_rc.u32_frame_bits) {
		rc_task->info.bit_target = enc_impl->impl_cfg.usr_rc.u32_frame_bits;
		rc_task->info.qp_target = enc_impl->impl_cfg.usr_rc.u32_frame_qp;
		enc_impl->impl_cfg.usr_rc.u32_frame_bits = 0;
		enc_impl->impl_cfg.usr_rc.u32_frame_qp = 0;
	} else {
		rc_task->info.pic_motion_level = hal_task->frame->pic_motion_level;
		rc_task->info.pic_dci_level = hal_task->frame->pic_dci_level;
		ret = vc_rc_frm_start(enc_impl->rc_ctx, rc_task);
		if (ret) {
			vc_err("vc_rc_frm_start :%-4d failed return %d", __LINE__, ret);
			goto TASK_DONE;
		}
		if (rc_task->status.drop) {
			enc_ref_vdpb_rollback(enc_impl->refs);
			ret = VC_DROP_FRAM;
			goto TASK_DONE;
		}
	}
	ret = enc_codec_oneframe(enc_codec, hal_task);
	if (ret) {
		vc_err("enc_codec_oneframe :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
	//enc_dbg_detail("task %d hal generate reg\n", frm->seq_idx);
	ret = vc_enc_hal_gen_regs(hal, hal_task);
	if (ret) {
		vc_err("vc_enc_hal_gen_regs :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
TASK_DONE:
	osal_mutex_unlock(&enc_impl->venc_lock);
	return ret;
}

enum vc_ret_e vc_enc_impl_hw_start(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	//EncCodec enc_codec = enc_impl->enc_codec;
	struct vc_enc_hal_impl_s *hal = enc_impl->enc_hal;
	enum vc_ret_e ret = VC_OK;

	ret = vc_enc_hal_start(hal, hal_task);
	if (ret) {
		vc_err("vc_enc_hal_start :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}

TASK_DONE:
	return ret;

}

static int vc_enc_frm_reenc_process(struct vc_enc_inst_s *enc_impl,
	struct hal_enc_task_s *hal_task, int force_idr)
{
	struct EncRefFrmUsrCfg cfg;
	struct enc_codec_ctx_s *enc_codec = enc_impl->enc_codec;
	struct vc_enc_hal_impl_s *hal = enc_impl->enc_hal;
	struct enc_rc_task_s *rc_task = hal_task->rc_task;
	union enc_frm_status_s *frm = &rc_task->status;
	struct enc_vdpb_stat_s *vdpb = &rc_task->vdpb;
	union enc_frm_status_s frm_bak;
	enum vc_ret_e ret = VC_OK;

	hal_task->header_length = 0;
	hal_task->hw_length = 0;
	hal_task->length = 0;
	hal_task->output->length = 0;

	if (force_idr) {
		enc_ref_vdpb_rollback(enc_impl->refs);
		osal_memset(&cfg, 0, sizeof(struct EncRefFrmUsrCfg));
		cfg.force_flag |= ENC_FORCE_IDR;
		enc_ref_vdpb_set_usr_cfg(enc_impl->refs, &cfg);
		enc_ref_vdpb_get_next(enc_impl->refs, vdpb);
		frm_bak.val = frm->val;
		frm->val = vdpb->curr.val;

		frm->reencode = frm_bak.reencode;
		frm->reencode_times = frm_bak.reencode_times;
		if (frm->is_intra)
			frm->slice_type = I_SLICE;
		else
			frm->slice_type = P_SLICE;
		vc_rc_frm_start(enc_impl->rc_ctx, rc_task);
		ret = enc_codec_oneframe(enc_codec, hal_task);
	} else {
		ret = enc_codec_reenc_slice_hdr(enc_codec, hal_task);
		if (ret) {
			vc_err("enc_codec_reenc_slice_hdr :%-4d failed return %d", __LINE__, ret);
			goto TASK_DONE;
		}
	}
	if (!hal_task->output->is_ring)
		vc_buffer_flush_cache(&hal_task->output->buffer);
	else
		vc_buffer_flush_cache(hal_task->output->rbuffer.buf);
	ret = vc_enc_hal_gen_regs(hal, hal_task);
	if (ret) {
		vc_err("vc_enc_hal_gen_regs :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
	ret = vc_enc_hal_start(hal, hal_task);
	if (ret) {
		vc_err("vc_enc_hal_start :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
	if (!enc_impl->isr_direct_cb) {
		ret = vc_enc_hal_wait(hal, hal_task);
		if (ret) {
			vc_err("vc_enc_hal_wait :%-4d failed return %d", __LINE__, ret);
			goto TASK_DONE;
		}
		ret = vc_enc_hal_ret_task(hal, hal_task);
		if (ret) {
			vc_err("vc_enc_hal_ret_task :%-4d failed return %d", __LINE__, ret);
			goto TASK_DONE;
		}
		ret = vc_rc_frm_check_reenc(enc_impl->rc_ctx, rc_task);
		if (ret) {
			vc_err("vc_rc_frm_check_reenc :%-4d failed return %d", __LINE__, ret);
			goto TASK_DONE;
		}
	}
TASK_DONE:
	return ret;
}

enum vc_ret_e vc_enc_impl_end(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	//EncCodec enc_codec = enc_impl->enc_codec;
	struct vc_enc_hal_impl_s *hal = enc_impl->enc_hal;
	struct enc_rc_task_s *rc_task = hal_task->rc_task;
	union enc_frm_status_s *frm_st = &rc_task->status;
	enum vc_ret_e ret = VC_OK;

	ret = vc_enc_hal_wait(hal, hal_task);
	if (ret) {
		vc_err("vc_enc_hal_wait :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}

	ret = vc_enc_hal_ret_task(hal, hal_task);
	if (ret) {
		vc_err("vc_enc_hal_ret_task :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}

	ret = vc_rc_frm_check_reenc(enc_impl->rc_ctx, rc_task);
	if (ret) {
		vc_err("vc_rc_frm_check_reenc :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}

	while (frm_st->reencode &&
		frm_st->reencode_times <= enc_impl->impl_cfg.rc.max_re_encode_times) {
		if (!enc_impl->impl_cfg.sbm_on) {
			int force_idr = frm_st->super_frame_reenc_idr || enc_impl->impl_cfg.hw.rec_ref_shared_en;

			ret = vc_enc_frm_reenc_process(enc_impl, hal_task, force_idr);
			if (ret) {
					vc_err("vc_enc_frm_reenc_process :%-4d failed return %d", __LINE__, ret);
					goto TASK_DONE;
			}
			if (enc_impl->isr_direct_cb) {
				ret =  VC_REENC_FRAME;
				return ret;
			}
		} else {
			break;
		}
	}
	ret = vc_rc_frm_end(enc_impl->rc_ctx, rc_task);
	if (ret) {
		vc_err("vc_rc_frm_end :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
	if (hal_task->hw_length)
		hal_task->output->length += hal_task->hw_length;
TASK_DONE:
	return ret;
}

enum vc_ret_e vc_enc_deinit(struct vc_enc_inst_s *enc_impl)
{
	unsigned int i = 0;
	struct vc_enc_set_cfg_s *cfg = &enc_impl->impl_cfg;

	if (enc_impl == NULL) {
		vc_err_f("found NULL input\n");
		return VC_ERR_NULL_PTR;
	}

	if (enc_impl->str_pkt.buffer.phy_addr && !enc_impl->ring_buf_en) {
		vc_buffer_free(&enc_impl->str_pkt.buffer);
	}

	if (enc_impl->hdr_pkt.buffer.phy_addr)
		vc_buffer_free(&enc_impl->hdr_pkt.buffer);

	if (enc_impl->sei_pkt.buffer.phy_addr)
		vc_buffer_free(&enc_impl->sei_pkt.buffer);

	if (enc_impl->enc_codec) {
		enc_codec_deinit(enc_impl->enc_codec);
		enc_impl->enc_codec = NULL;
	}

	if (enc_impl->enc_hal) {
		vc_enc_hal_deinit(enc_impl->enc_hal);
		enc_impl->enc_hal = NULL;
	}

	if (enc_impl->refs) {
		enc_ref_vdpb_deinit(enc_impl->refs);
		enc_impl->refs = NULL;
	}

	if (enc_impl->impl_cfg.ref_cfg) {
		enc_ref_cfg_deinit(enc_impl->impl_cfg.ref_cfg);
		enc_impl->impl_cfg.ref_cfg = NULL;
	}

	if (enc_impl->rc_ctx) {
		vc_rc_deinit(enc_impl->rc_ctx);
		enc_impl->rc_ctx = NULL;
	}

	if (enc_impl->pkt_queue) {
		while (queue_get_cnt(enc_impl->pkt_queue)) {
			vc_enc_release_pack(enc_impl, 0);
		}
		queue_destroy(enc_impl->pkt_queue);
		enc_impl->pkt_queue = NULL;
	}

	if (enc_impl->stream_que) {
		queue_destroy(enc_impl->stream_que);
		enc_impl->stream_que = NULL;
	}

	if (enc_impl->internal_que) {
		queue_destroy(enc_impl->internal_que);
		enc_impl->internal_que = NULL;
	}

	if (enc_impl->enc_task) {
		vc_free(enc_impl->enc_task);
		enc_impl->enc_task = NULL;
	}

	for (i = 0; i < NUM_OF_USER_DATA_BUF; i++) {
		if (cfg->user_data_buf[i]) {
			vc_free(cfg->user_data_buf[i]);
			cfg->user_data_buf[i] = NULL;
		}
	}

	if (enc_impl->ring_buf_en)
		ring_buf_deinit(&enc_impl->ring_buf_impl);
	osal_mutex_destroy(&enc_impl->venc_lock);
	osal_mutex_destroy(&enc_impl->stream_lock);
	osal_wait_destroy(&enc_impl->stream_wait);
	osal_wait_destroy(&enc_impl->es_buf_wait);
	vc_buffer_free(&enc_impl->ring_hw_buf);
	vc_free(enc_impl);
	return VC_OK;
}
enum vc_ret_e vc_enc_start(struct vc_enc_inst_s *enc_impl)
{
	enc_impl->start_flag = 1;
	if (vc_enc_hal_prepare(enc_impl->enc_hal)){
		vc_err("vc_enc_hal_prepare failed\n");
		return VC_NOK;
	}
	return VC_OK;

}
enum vc_ret_e vc_enc_stop(struct vc_enc_inst_s *enc_impl)
{
	enc_impl->start_flag = 0;
	return VC_OK;
}

enum vc_ret_e vc_enc_proc_rc_cfg(struct vc_enc_rc_cfg_s *dst, struct vc_enc_rc_cfg_s *src)
{
	enum vc_ret_e ret = VC_OK;
	unsigned int change = src->change;

	if (change == VC_ENC_RC_CFG_CHANGE_ALL) {
		osal_memcpy(dst, src, sizeof(struct vc_enc_rc_cfg_s));
		dst->change |= change;
		src->change = 0;
		return ret;
	}

	if (change & VC_ENC_RC_CFG_CHANGE_FPS_OUT)
		dst->frame_rate = src->frame_rate;

	if (change & VC_ENC_RC_CFG_CHANGE_BPS)
		dst->bitrate = src->bitrate;

	if (change & VC_ENC_RC_CFG_CHANGE_DROP_FRM)
		osal_memcpy(&dst->frame_lost, &src->frame_lost, sizeof(struct frame_lost_s));

	if (change & VC_ENC_RC_CFG_CHANGE_SUPER_FRM)
		osal_memcpy(&dst->supr_frm, &src->supr_frm, sizeof(struct super_frame_s));

	if (change & VC_ENC_RC_CFG_CHANGE_HIER_QP)
		osal_memcpy(&dst->hierarchical_qp, &src->hierarchical_qp,
			sizeof(struct hierarchical_qp_s));

	if (change & VC_ENC_RC_CFG_CHANGE_DEBREATH) {
		osal_memcpy(&dst->debreath_effect, &src->debreath_effect,
			sizeof(struct debreatheffect_s));
	}

	if (change & VC_ENC_RC_CFG_CHANGE_SMAT_CFG)
		osal_memcpy(&dst->smart_rc_cfg, &src->smart_rc_cfg,
			sizeof(struct smart_rc_param_s));

	if (change & VC_ENC_RC_CFG_CHANGE_JPEG_QFCAT_CFG)
		dst->enc_info->open_param.quality = src->enc_info->open_param.quality;

	dst->change |= change;
	src->change = 0;
	return ret;
}


static int check_resend_hdr(enum enc_cmd_e cmd, struct vc_enc_set_cfg_s *cfg)
{
	int resend = 0;
	struct vc_enc_rc_cfg_s *rc = &cfg->rc;

	static const char *const resend_reason[] = {
		"unchanged",
		"codec/prep cfg change",
		"rc cfg change rc_mode/fps/gop",
		"set cfg change input/format ",
	};

	if (cmd == ENC_SET_IDR_FRAME) {
		resend = 1;
	} else if (cmd == ENC_SET_PREP_CFG ||
			cmd == ENC_SET_CODEC_CFG) {
		resend = 2;
	} else if (cmd == ENC_SET_RC_CFG) {
		unsigned int change = rc->change;
		unsigned int check_flag = VC_ENC_RC_CFG_CHANGE_FPS_OUT |
							VC_ENC_RC_CFG_CHANGE_GOP;

		if (change & check_flag)
			resend = 3;
	}
	enc_dbg_cfg("resend_hdr reason %s\n", resend_reason[resend]);
	return resend;
}

static enum vc_ret_e vc_enc_proc_user_data(struct vc_enc_inst_s *enc, void *param)
{
	struct user_data_s *src = (struct user_data_s *)param;
	struct vc_enc_set_cfg_s *cfg = &enc->impl_cfg;
	unsigned int i = 0;

	if (!cfg->free_cnt) {
		vc_err("user data is overflow\n");
		return VC_NOK;
	}

	i = cfg->write_pos % NUM_OF_USER_DATA_BUF;
	if (src->len > cfg->user_data_buf_size) {
		vc_err("usr data is big then %d byte len %d\n",
			  cfg->user_data_buf_size, src->len);
		return VC_NOK;
	}
	osal_memset(cfg->user_data_buf[i], 0, cfg->user_data_buf_size);
	osal_memcpy(cfg->user_data_buf[i], src->user_data, src->len);
	cfg->user_data_len[i] = src->len;
	cfg->write_pos = i + 1;
	cfg->free_cnt--;
	return VC_OK;
}

static enum vc_ret_e vc_enc_proc_roi(struct vc_enc_inst_s *enc, void *param)
{
	struct roi_param_s *roi_param = (struct roi_param_s *)param;
	int index = roi_param->roi_index;
	struct enc_roi_cfg_s *roi_cfg = NULL;
	struct vc_enc_set_cfg_s *cfg = &enc->impl_cfg;

	if (index >= 8 || index < 0) {
		vc_err("Set ROI index = %d\n", index);
		return VC_NOK;
	}
	enc_dbg_func("\n");
	roi_cfg = &cfg->cvi_roi[index];
	roi_cfg->roi_enable = roi_param->roi_enable_flag;
	roi_cfg->roi_qp_mode = roi_param->is_absolute_qp;
	roi_cfg->roi_qp = roi_param->roi_qp;
	roi_cfg->roi_rect_x = roi_param->roi_rect_x;
	roi_cfg->roi_rect_y = roi_param->roi_rect_y;
	roi_cfg->roi_skip = roi_param->roi_skip;
	roi_cfg->roi_rect_width = roi_param->roi_rect_width;
	roi_cfg->roi_rect_height = roi_param->roi_rect_height;

	enc_dbg_cfg("vEncSetRoi [%d]enable %d, qp mode %d, qp %d\n", index,
		       roi_param->roi_enable_flag, roi_param->is_absolute_qp,
			   roi_param->roi_qp);
	enc_dbg_cfg("VEncSetRoi [%d]X:%d,Y:%d,W:%d,H:%d\n", index,
		       roi_param->roi_rect_x, roi_param->roi_rect_y,
			   roi_param->roi_rect_width, roi_param->roi_rect_height);
	return VC_OK;
}

static enum vc_ret_e enc_proc_ref_cfg(struct vc_enc_inst_s *enc, void *param)
{
	struct enc_ref_cfg_s *ref_cfg = NULL;
	int  *tempLayer = (int *)param;
	enum vc_ret_e ret = VC_OK;
	struct EncRefParam ref_param;

	vc_log("*tempLayer = %d\n", *tempLayer);
	ref_param.vi_len = enc->cfg.rc.virtual_i_period;
	ref_param.gop_len = enc->cfg.rc.gop;
	if (*tempLayer < 2)
		return VC_OK;

	if (ref_cfg == NULL)
		enc_ref_cfg_init(&ref_cfg);

	if (enc->impl_cfg.ref_cfg == NULL)
		enc_ref_cfg_init(&enc->impl_cfg.ref_cfg);

	ret = enc_ref_cfg_apply_preset(ref_cfg, *tempLayer - 1, &ref_param);
	if (!ret && ref_cfg) {
		ret = enc_ref_cfg_copy(enc->impl_cfg.ref_cfg, ref_cfg);
		if (ret)
			vc_err_f("failed to copy ref cfg ret %d\n", ret);

		ret = enc_ref_vdpb_set_cfg(enc->refs, enc->impl_cfg.ref_cfg);
		if (ret)
			vc_err_f("failed to set ref cfg ret %d\n", ret);

		if (enc_ref_vdpb_update_hdr(enc->refs))
			enc->hdr_status.val = 0;
	}
	if (ref_cfg)
		enc_ref_cfg_deinit(ref_cfg);
	return ret;
}

static enum vc_ret_e enc_proc_prepare_cfg(struct vc_enc_prep_cfg_s *dst, struct vc_enc_prep_cfg_s *src)
{
	unsigned int change = src->change;
	enum vc_ret_e ret = VC_OK;

	if (change) {
		struct vc_enc_prep_cfg_s bak = *dst;

		if (change & VC_ENC_PREP_CFG_CHANGE_FORMAT)
			dst->format = src->format;

		if (change & VC_ENC_PREP_CFG_CHANGE_COLOR_RANGE)
			dst->range = src->range;
		if (change & VC_ENC_PREP_CFG_CHANGE_RGB_FORMULA)
			dst->formula = src->formula;

		if (change & VC_ENC_PREP_CFG_CHANGE_ROTATION)
			dst->rotation = src->rotation;

		if (change & VC_ENC_PREP_CFG_CHANGE_MIRRORING)
			dst->mirroring = src->mirroring;

		if (change & VC_ENC_PREP_CFG_CHANGE_RGB_ENDIAN)
			dst->rgb_endian = src->rgb_endian;

		if ((change & VC_ENC_PREP_CFG_CHANGE_INPUT) ||
			(change & VC_ENC_PREP_CFG_CHANGE_ROTATION)) {
			if (dst->rotation == VC_ENC_ROT_90 || dst->rotation == VC_ENC_ROT_270) {
				dst->width = src->height;
				dst->height = src->width;
			} else {
				dst->width = src->width;
				dst->height = src->height;
			}
			dst->hor_stride = src->hor_stride;
			dst->ver_stride = src->ver_stride;
		}

		dst->change |= change;
		if (dst->rotation && dst->mirroring) {
			vc_err("invalid rotation %d mirroring %d\n", dst->rotation, dst->mirroring);
			ret = VC_ERR_VALUE;
		}

		if (dst->rotation == VC_ENC_ROT_90 || dst->rotation == VC_ENC_ROT_270) {
			if (dst->height > dst->hor_stride || dst->width > dst->ver_stride) {
				vc_err("invalid size w:h [%d:%d] stride [%d:%d]\n",
					dst->width, dst->height,
					dst->hor_stride, dst->ver_stride);
				ret = VC_ERR_VALUE;
			}
		} else {
			if (dst->width > dst->hor_stride || dst->height > dst->ver_stride) {
				vc_err("invalid size w:h [%d:%d] stride [%d:%d]\n",
					dst->width, dst->height,
					dst->hor_stride, dst->ver_stride);
				ret = VC_ERR_VALUE;
			}
		}

		if (ret) {
			vc_err_f("failed to set new prep config\n");
			*dst = bak;
		} else {
			vc_log("VC_ENC_SET_PREP_CFG w:h [%d:%d] stride [%d:%d]\n",
					dst->width, dst->height,
					dst->hor_stride, dst->ver_stride);
		}
	}
	src->change = 0;
	return ret;
}

static enum vc_ret_e enc_proc_hw_parm(struct vc_enc_inst_s *enc, void *param)
{
	enum vc_ret_e ret = VC_OK;
	struct vc_enc_hw_cfg_s *src_hw_cfg = (struct vc_enc_hw_cfg_s *)param;
	struct vc_enc_hw_cfg_s *dst_hw_cfg = &enc->impl_cfg.hw;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_VBC_EN)
		dst_hw_cfg->vbc_en = src_hw_cfg->vbc_en;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_2ND_AXI_EN)
		dst_hw_cfg->enable_2nd_axi = src_hw_cfg->enable_2nd_axi;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_QP_ROW)
		dst_hw_cfg->qp_delta_row = src_hw_cfg->qp_delta_row;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_TC_QP_EN)
		dst_hw_cfg->tcqp_tune_en = src_hw_cfg->tcqp_tune_en;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_LUMA_QP_EN)
		dst_hw_cfg->lum_qp_tune_en = src_hw_cfg->lum_qp_tune_en;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_AQ_THRD_I)
		osal_memcpy(dst_hw_cfg->tc_thrd_i, src_hw_cfg->tc_thrd_i, TC_LUT_SIZE * sizeof(int32_t));

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_AQ_THRD_P)
		osal_memcpy(dst_hw_cfg->tc_thrd_p, src_hw_cfg->tc_thrd_p, TC_LUT_SIZE * sizeof(int32_t));

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_ENABLE_FORGRND) {
		dst_hw_cfg->enable_foreground = src_hw_cfg->enable_foreground;
		dst_hw_cfg->foreground_th_bias = src_hw_cfg->foreground_th_bias;
		dst_hw_cfg->foreground_th_gain = src_hw_cfg->foreground_th_gain;
	}

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_ATTACH_VB_BUF)
		dst_hw_cfg->p_vb_venc_buf = src_hw_cfg->p_vb_venc_buf;

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_AI_DQP) {
		dst_hw_cfg->ai_cfg.smart_ai_en = src_hw_cfg->ai_cfg.smart_ai_en;
		osal_memcpy(dst_hw_cfg->ai_cfg.dqp_tab, src_hw_cfg->ai_cfg.dqp_tab,
			sizeof(src_hw_cfg->ai_cfg.dqp_tab));
	}

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_AI_OBJ) {
		dst_hw_cfg->ai_cfg.smart_ai_en = src_hw_cfg->ai_cfg.smart_ai_en;
		osal_memcpy(dst_hw_cfg->ai_cfg.obj_idx, src_hw_cfg->ai_cfg.obj_idx,
			sizeof(src_hw_cfg->ai_cfg.obj_idx));
		dst_hw_cfg->ai_cfg.obj_size = src_hw_cfg->ai_cfg.obj_size;
	}

	if (src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_CU_CTRL) {
		osal_memcpy(&dst_hw_cfg->cu_ctrl, &src_hw_cfg->cu_ctrl,
			sizeof(dst_hw_cfg->cu_ctrl));
	}

	if(src_hw_cfg->change & VC_ENC_HW_CFG_CHANGE_MOTION_QP_OFFSET) {
		dst_hw_cfg->motion_qp_offset = src_hw_cfg->motion_qp_offset;
	}
	dst_hw_cfg->change = src_hw_cfg->change;
	src_hw_cfg->change = 0;
	return ret;
}
enum vc_ret_e vc_enc_cmd(struct vc_enc_inst_s *enc_impl, enum enc_cmd_e cmd, void *param)
{
	enum vc_ret_e ret = VC_OK;

	ret = osal_mutex_lock(&enc_impl->venc_lock);
	if (ret)
		vc_err("lock fail\n");

	switch (cmd) {
	case ENC_SET_RC_CFG: {
		struct vc_enc_rc_cfg_s *dst = &enc_impl->impl_cfg.rc;
		struct vc_enc_rc_cfg_s *src = (struct vc_enc_rc_cfg_s *)param;

		vc_enc_proc_rc_cfg(dst, src);
		enc_impl->rc_user_cfg_udp = 1;
	} break;
	case ENC_SET_IDR_FRAME: {
		enc_impl->force_idr = 1;
	} break;
	case ENC_INSRT_USERDATA: {
		ret = vc_enc_proc_user_data(enc_impl, param);
	} break;

	case ENC_SET_ROI_CFG: {
		ret = vc_enc_proc_roi(enc_impl, param);
	} break;

	case ENC_SET_SBM_CFG: {
		enc_impl->impl_cfg.sbm_on =  *(unsigned int *)param;
	} break;
	case ENC_SET_PREP_CFG: {
		ret = enc_proc_prepare_cfg(&enc_impl->impl_cfg.prep, param);
	} break;
	case ENC_SET_CODEC_CFG: {
		ret = enc_codec_proc_cfg(enc_impl->enc_codec, cmd, param);
	} break;
	case ENC_SET_REF_CFG: {
		ret = enc_proc_ref_cfg(enc_impl, param);
	} break;
	case ENC_SET_HW_PARAM_CFG: {
		ret = enc_proc_hw_parm(enc_impl, param);
	} break;
	case ENC_SET_QMAP_CFG: {
		osal_memcpy(&enc_impl->impl_cfg.qpmap_info, param,
			sizeof(struct user_rc_info_s));
	} break;
	case ENC_SET_FRAME_LEVEL_RC_CFG:{
		osal_memcpy(&enc_impl->impl_cfg.usr_rc, param,
			sizeof(struct frame_param_s));
	} break;
	default: {
		vc_err("cmd type %x is no define\n", cmd);
	} break;
	}
	if (check_resend_hdr(cmd, &enc_impl->impl_cfg)) {
		enc_impl->force_idr = 1;
		enc_impl->hdr_status.val = 0;
	}
	osal_mutex_unlock(&enc_impl->venc_lock);
	return ret;
}

static enum vc_ret_e get_stream_buf(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	struct vc_packet_s *pkt = NULL;

	if (enc_impl->ring_buf_en) {

		if (queue_get_cnt(enc_impl->pkt_queue) == enc_impl->pkt_que_depth) {
			if (!enc_impl->continue_drop_cnt) {
				vc_err("pkt queue is full\n");
				vc_log("%p pack queue num %d\n", enc_impl, queue_get_cnt(enc_impl->pkt_queue));
			}
			enc_impl->continue_drop_cnt++;
			return VC_NOK;
		}

		if (enc_impl->continue_drop_cnt) {
			vc_log("continue drop cnt %ld\n", (unsigned long)enc_impl->continue_drop_cnt);
			enc_impl->continue_drop_cnt = 0;
		}

		pkt = &enc_impl->str_pkt;
		pkt->is_ring = 1;
		if (enc_impl->coding != CODEC_JPEG) {
			if (ring_buf_get_free(&enc_impl->ring_buf_impl, &pkt->rbuffer, 128,
				10 * 1024, 0) != VC_OK) {
				vc_err("26x ring buf is alloc fail\n");
				return VC_NOK;
			}
		} else {
			int min_size = VC_MIN(enc_impl->last_jpeg_bs_size, enc_impl->ring_buf_impl.len - 0x400);

			min_size = VC_MAX(min_size, 0x4000);
			if (ring_buf_get_free(&enc_impl->ring_buf_impl, &pkt->rbuffer, 0x400,
				min_size, 1) != VC_OK) {
				vc_err("jpeg ring buf is alloc fail\n");
				return VC_NOK;
			}
		}
		pkt->data = pkt->rbuffer.buf_start;
		pkt->length = 0;
		pkt->size = pkt->rbuffer.size;
	} else {
		pkt = &enc_impl->str_pkt;
		pkt->data = pkt->buffer.ptr;
		pkt->length = 0;
		pkt->size = pkt->buffer.size;
	}
	hal_task->output = pkt;
	return VC_OK;
}

int venc_check_force_pskip(struct vc_enc_inst_s *enc_impl)
{
	int div, res;
	int rate_in = 0;
	int rate_out = 0;

	div = (enc_impl->impl_cfg.rc.frame_rate >> 16) + 1;
	res = enc_impl->impl_cfg.rc.frame_rate & 0xFFFF;
	rate_in = res / div;
	if (rate_in > enc_impl->save_bw_level)
		rate_out = rate_in - enc_impl->save_bw_level;
	else
		rate_out = rate_in;
	enc_dbg_status("check encode pskip rate_in %d rate_out %d\n", rate_in, rate_out);
	if(enc_impl->coding == CODEC_H264) {
		if ((enc_impl->impl_cfg.prep.width *
			enc_impl->impl_cfg.prep.height >= 2560 * 1440) &&
			rate_in > rate_out) {
			int32_t force_skip = 0;
			int32_t frm_cnt  = enc_impl->rate_frm_cnt;

			if (frm_cnt < 0)
				frm_cnt = rate_in - rate_out;

			frm_cnt += rate_out;

			if (frm_cnt < rate_in)
				force_skip = 1;
			else
				frm_cnt -= rate_in;

			enc_impl->rate_frm_cnt = frm_cnt;
			return force_skip;
		}
	}
	return 0;
}

enum vc_ret_e vc_enc_check_can_pskip(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	struct enc_rc_task_s *rc_task = hal_task->rc_task;
	struct EncRefFrmUsrCfg cfg;
	union enc_frm_status_s *frm = &rc_task->status;
	struct enc_vdpb_stat_s *vdpb = &rc_task->vdpb;
	enum vc_ret_e ret = VC_OK;

	ret = osal_mutex_lock(&enc_impl->venc_lock);
	if (ret)
		vc_err("lock fail\n");
	if (!enc_impl->impl_cfg.hw.rec_ref_shared_en) {
		osal_memset(&cfg, 0, sizeof(struct EncRefFrmUsrCfg));
		cfg.force_flag |= ENC_FORCE_PSKIP;
		enc_ref_vdpb_set_usr_cfg(enc_impl->refs, &cfg);
	}
	enc_ref_vdpb_get_next(enc_impl->refs, vdpb);
	frm->val = vdpb->curr.val;
	if (frm->is_intra) {
		enc_ref_vdpb_rollback(enc_impl->refs);
		ret = VC_NOK;
	}
	osal_mutex_unlock(&enc_impl->venc_lock);
	return ret;
}

enum vc_ret_e vc_enc_impl_sw_encode_pskip(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	struct enc_rc_task_s *rc_task = hal_task->rc_task;
	enum vc_ret_e ret = VC_OK;

	ret = osal_mutex_lock(&enc_impl->venc_lock);
	if (ret)
		vc_err("lock fail\n");

	rc_task->info.pic_motion_level = hal_task->frame->pic_motion_level;
	rc_task->info.pic_dci_level = hal_task->frame->pic_dci_level;
	ret = vc_rc_frm_start(enc_impl->rc_ctx, rc_task);
	if (ret) {
		vc_err("vc_rc_frm_start :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}

	ret = enc_codec_sw_enc_pskip(enc_impl->enc_codec, hal_task);
	if (ret) {
		vc_err("enc_codec_oneframe :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}
	vc_enc_hal_sw_pskip_update(enc_impl->enc_hal, hal_task);
	ret = vc_rc_frm_end(enc_impl->rc_ctx, rc_task);
	if (ret) {
		vc_err("vc_rc_frm_end :%-4d failed return %d", __LINE__, ret);
		goto TASK_DONE;
	}

	if (!enc_impl->ring_buf_en)
		vc_buffer_flush_cache(&hal_task->output->buffer);
	else
		vc_buffer_flush_cache(hal_task->output->rbuffer.buf);

	osal_atomic_inc_return(&enc_impl->es_buf_invalid);
	if (add_pack_fifo(enc_impl, &enc_impl->stream_pack, hal_task->output, 0)) {
		enc_impl->force_idr = 1;
		goto TASK_DONE;
	}
	if (hal_task->output->is_ring)
		ring_buf_put_use(&enc_impl->ring_buf_impl, &hal_task->output->rbuffer);
TASK_DONE:
	osal_mutex_unlock(&enc_impl->venc_lock);
	return ret;
}

extern int sbm_wait_interrupt(int timeout);
int vc_drop_sbm_frame_and_pskip(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task, int need_pskip)
{
	int reg = 0;
	enum vc_ret_e ret = VC_OK;

	if (need_pskip) {
		ret = vc_enc_check_can_pskip(enc_impl, hal_task);
		if (ret) {
			enc_impl->move_next_skip = 1;
			vc_err("check can pskip fail\n");
			return ret;
		}
	}

	if (!enc_impl->impl_cfg.sbm_on) {
		if (need_pskip) {
			ret = vc_enc_impl_sw_encode_pskip(enc_impl, hal_task);
		}
		return ret;
	}
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
	if (enc_impl->coding != CODEC_JPEG) {
		vc_sbm_irq_enable(SBM_IRQ_FRAME_DOEN_BIT);
		reg |= (1 << 6);
		reg |= (1 << 7);
	} else {
		vc_sbm_irq_enable(SBM_IRQ_JPEGE_FRAME_DOEN_BIT);
		reg |= (1 << 14);
		reg |= (1 << 15);
	}

	vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
	//vc_err("used hw drop in\n");
	if (need_pskip)
		vc_enc_impl_sw_encode_pskip(enc_impl, hal_task);

	if (sbm_wait_interrupt(2000) == -1) {
		vc_err("auto skip fail\n");
	}
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
	reg &= ~(1 << 6);
	reg &= ~(1 << 14);
	vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
	if (enc_impl->coding != CODEC_JPEG)
		vc_sbm_irq_disable(SBM_IRQ_JPEGE_FRAME_DOEN_BIT);
	else
		vc_sbm_irq_disable(SBM_IRQ_FRAME_DOEN_BIT);
	vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
	return 0;
}

enum vc_ret_e vc_enc_impl_update_cfg(struct vc_enc_inst_s *enc_impl, struct hal_enc_task_s *hal_task)
{
	enum vc_ret_e ret = VC_OK;
	union vc_enc_hdr_stat_s *hdr_status = &enc_impl->hdr_status;

	ret = osal_mutex_lock(&enc_impl->venc_lock);
	if (ret)
		vc_err("lock fail\n");
	if (enc_impl->coding != CODEC_JPEG) {
		if (!enc_impl->hdr_status.ready) {
			enc_codec_gen_hdr(enc_impl->enc_codec, &enc_impl->hdr_pkt);
			vc_buffer_flush_cache(&enc_impl->hdr_pkt.buffer);
			hdr_status->ready = 1;
			hal_task->header_length += enc_impl->hdr_pkt.hdr_size;
		}
		vc_venc_update_request_idr(enc_impl);
		vc_enc_update_qpmap(enc_impl, hal_task->frame);
	}
	vc_enc_proc_rc_update(enc_impl);
	osal_mutex_unlock(&enc_impl->venc_lock);
	return VC_OK;
}

enum vc_ret_e vc_enc_end_oneframe(struct vc_enc_inst_s *enc_impl)
{
	struct EncTask *task = (struct EncTask *)enc_impl->enc_task;
	struct hal_enc_task_s *hal_task = (struct hal_enc_task_s *)&task->hal_task;
	enum vc_ret_e ret = VC_NOK;

	ret = vc_enc_impl_end(enc_impl, hal_task);
	if (ret) {
		if (ret == VC_REENC_FRAME)
			return ret;

		vc_err("enc impl end err ret = %d\n", ret);
		if (hal_task->output->is_ring) {
			hal_task->output->rbuffer.use_len = 0;
			ring_buf_put_use(&enc_impl->ring_buf_impl, &hal_task->output->rbuffer);
		}

		if (enc_impl->ring_buf_en && !hal_task->output->is_ring) {
			if (hal_task->output->buffer.phy_addr) {
				vc_buffer_free(&hal_task->output->buffer);
			}
		}

		if (ret == VC_ERR_BS_OVERFLOW || ret == VC_ERR_TIMEOUT) {
			enc_impl->force_idr = 1;
			ret = 0;
		}
		return ret;
	}

	if (hal_task->rc_task->status.slice_type == I_SLICE)
		enc_impl->str_pkt.nal_type = NAL_IDR;
	else
		enc_impl->str_pkt.nal_type = NAL_P;
	if (hal_task->output->is_ring)
		vc_buffer_invalid_cache(hal_task->output->rbuffer.buf);
	else
		vc_buffer_invalid_cache(&hal_task->output->buffer);

	if (!enc_impl->cur_frm_overflow) {
		osal_atomic_inc_return(&enc_impl->es_buf_invalid);
		enc_impl->last_jpeg_bs_size = hal_task->output->length;
		if(add_pack_fifo(enc_impl, &enc_impl->stream_pack, hal_task->output, 0)) {
			enc_impl->force_idr = 1;
			goto fail;
		}
		if (hal_task->output->is_ring)
			ring_buf_put_use(&enc_impl->ring_buf_impl, &hal_task->output->rbuffer);
		queue_enqueue(enc_impl->internal_que, &enc_impl->stream_pack);
		enc_impl->stream_pack.total_packs = 0;
	} else{
		goto fail;
	}
	enc_impl->cur_frm_overflow = 0;
	return ret;
fail:
	if (hal_task->output->is_ring) {
		hal_task->output->rbuffer.use_len = 0;
		ring_buf_put_use(&enc_impl->ring_buf_impl, &hal_task->output->rbuffer);
	}
	return ret;
}
enum vc_ret_e vc_enc_oneframe(struct vc_enc_inst_s *enc_impl, struct enc_one_pic_cfg_s *frame,
					struct vc_packet_s *packet)
{
	struct EncTask *task = (struct EncTask *)enc_impl->enc_task;
	struct hal_enc_task_s *hal_task = (struct hal_enc_task_s *)&task->hal_task;
	enum vc_ret_e ret = VC_NOK;

	if (!enc_impl->start_flag)
		return VC_NOK;

	if (frame->src_end) {
		enc_impl->strm_end = 1;
		osal_wait_wakeup(&enc_impl->stream_wait);
		return VC_OK;
	}
	if (enc_impl->stream_pack.total_packs > MAX_NUM_PACKS) {
		vc_err("pack num is overflow\n");
		ret = VC_DROP_FRAM;
		goto drop_frm;
	}
	hal_task->rc_task = &enc_impl->rc_task;
	hal_task->header_length = 0;
	hal_task->hw_length = 0;
	hal_task->length = 0;
	if (packet) {
		hal_task->output = packet;
	} else {
		if (get_stream_buf(enc_impl, hal_task)) {
			ret =  VC_DROP_FRAM;
			goto drop_frm;
		}
	}
	frame->cbcr_interleave = 1; //default nv12

	hal_task->frame = frame;
	hal_task->rc_task->info.frm_idx = task->seq_idx++;

	vc_enc_impl_update_cfg(enc_impl, hal_task);
	if (venc_check_force_pskip(enc_impl) || enc_impl->move_next_skip) {
		ret = vc_drop_sbm_frame_and_pskip(enc_impl, hal_task, 1);
		if (!ret) {
			enc_impl->move_next_skip = 0;
		}
	}
	if (!ret)  {
		enc_dbg_status("force pskip suscess\n");
		ret =  VC_ENC_SKIP_FRAME;
		return ret;
	}
	ret = vc_enc_impl_cfg_reg(enc_impl, hal_task);
	if (ret) {
		if (ret != VC_DROP_FRAM) {
			vc_err("enc impl cfg err ret = %d\n", ret);
			return ret;
		}
		goto drop_frm;
	}

	if (enc_impl->coding != CODEC_JPEG) {
		if (!enc_impl->ring_buf_en)
			vc_buffer_flush_cache(&hal_task->output->buffer);
		else
			vc_buffer_flush_cache(hal_task->output->rbuffer.buf);
	}

	ret = vc_enc_impl_hw_start(enc_impl, hal_task);
	if (ret) {
		vc_err("enc impl start err ret = %d\n", ret);
		return ret;
	}
	if (!enc_impl->isr_direct_cb) {
		ret = vc_enc_end_oneframe(enc_impl);
	}
	return ret;
drop_frm:
	vc_drop_sbm_frame_and_pskip(enc_impl, hal_task, 0);
	return ret;
}

void vc_enc_release_pack(struct vc_enc_inst_s *enc_impl, uint64_t u64_phy_addr)
{
	if (queue_get_cnt(enc_impl->pkt_queue)) {
		struct vc_packet_s *pkt;

		pkt = (struct vc_packet_s *)queue_peek(enc_impl->pkt_queue);
		if (pkt->is_ring) {
			pkt = (struct vc_packet_s *)queue_dequeue(enc_impl->pkt_queue);
			ring_buf_put_free(&enc_impl->ring_buf_impl, &pkt->rbuffer);
		} else if(pkt->buffer.phy_addr) {
			pkt = (struct vc_packet_s *)queue_dequeue(enc_impl->pkt_queue);
			enc_dbg_status("release overflow pkt %lx\n", (unsigned long)u64_phy_addr);
			vc_buffer_free(&pkt->buffer);
		}
	}
}

void vc_enc_set_isr_cb(struct vc_enc_inst_s *enc_impl, void *func, int chan_id)
{
	enc_impl->isr_direct_cb = 1;
	vc_enc_hal_set_isr_cb(enc_impl->enc_hal, func, chan_id);
}

enum vc_ret_e vc_enc_isr_process(struct vc_enc_inst_s *enc_impl)
{
	return vc_enc_end_oneframe(enc_impl);
}
