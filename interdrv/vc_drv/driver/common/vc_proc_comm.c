#include "base_ctx.h"
#include "comm_venc.h"
#ifdef ENABLE_DEC
#include "comm_vdec.h"
#include "drv_vdec.h"
#include "vdec.h"
#endif
#include "drv_venc.h"
#include "venc.h"

extern uint64_t first_done_pts;
extern uint32_t g_max_venc_chn_num;
extern unsigned int sbm_legacy_serial_wait;
extern unsigned int sbm_legacy_serial_wait_timeout_ms;
#ifdef ENABLE_DEC
extern vdec_context *vdec_handle;
extern uint32_t g_max_vdec_chn_num;
#endif


extern void vc_seq_puts(void *file, const char *s);
extern void vc_seq_printf (void *file, const char *fmt, ...);
extern char *get_ut_version(void);
extern char *vc_strcpy(char *dest, const char *src);

static const char *venc_proc_bound_mode_name(enum venc_bound_input_mode mode)
{
	switch (mode) {
	case VENC_BOUND_SBM:
		return "sbm";
	case VENC_BOUND_FRAME:
		return "frame";
	default:
		return "none";
	}
}

static void venc_proc_show_stream_state(venc_enc_ctx *enc_ctx, int chn, void *m)
{
	int ret;

	ret = enc_ctx->base.ioctl(enc_ctx, DRV_H26X_OP_SHOW_PKT_INFO, m);
	if (!ret)
		return;

	vc_seq_printf(m, "ID: %d\t StreamState: unavailable(ret=%d)\n", chn, ret);
}

void get_codec_type_str(payload_type_e en_type, char *pc_codec_type)
{
	switch (en_type) {
	case PT_JPEG:
		vc_strcpy(pc_codec_type, "JPEG");
		break;
	case PT_MJPEG:
		vc_strcpy(pc_codec_type, "MJPEG");
		break;
	case PT_H264:
		vc_strcpy(pc_codec_type, "H264");
		break;
	case PT_H265:
		vc_strcpy(pc_codec_type, "H265");
		break;
	default:
		vc_strcpy(pc_codec_type, "N/A");
		break;
	}
}

void get_rc_mode_str(venc_rc_mode_e en_rc_mode, char *p_rc_mode)
{
	switch (en_rc_mode) {
	case VENC_RC_MODE_H264CBR:
	case VENC_RC_MODE_H265CBR:
	case VENC_RC_MODE_MJPEGCBR:
		vc_strcpy(p_rc_mode, "CBR");
		break;
	case VENC_RC_MODE_H264VBR:
	case VENC_RC_MODE_H265VBR:
	case VENC_RC_MODE_MJPEGVBR:
		vc_strcpy(p_rc_mode, "VBR");
		break;
	case VENC_RC_MODE_H264AVBR:
	case VENC_RC_MODE_H265AVBR:
		vc_strcpy(p_rc_mode, "AVBR");
		break;
	case VENC_RC_MODE_H264QVBR:
	case VENC_RC_MODE_H265QVBR:
		vc_strcpy(p_rc_mode, "QVBR");
		break;
	case VENC_RC_MODE_H264FIXQP:
	case VENC_RC_MODE_H265FIXQP:
	case VENC_RC_MODE_MJPEGFIXQP:
		vc_strcpy(p_rc_mode, "FIXQP");
		break;
	case VENC_RC_MODE_H264QPMAP:
	case VENC_RC_MODE_H265QPMAP:
		vc_strcpy(p_rc_mode, "QPMAP");
		break;
	default:
		vc_strcpy(p_rc_mode, "N/A");
		break;
	}
}

void get_gop_mode_str(venc_gop_mode_e en_gop_mode, char *pc_gop_mode)
{
	switch (en_gop_mode) {
	case VENC_GOPMODE_NORMALP:
		vc_strcpy(pc_gop_mode, "NORMALP");
		break;
	case VENC_GOPMODE_DUALP:
		vc_strcpy(pc_gop_mode, "DUALP");
		break;
	case VENC_GOPMODE_SMARTP:
		vc_strcpy(pc_gop_mode, "SMARTP");
		break;
	case VENC_GOPMODE_ADVSMARTP:
		vc_strcpy(pc_gop_mode, "ADVSMARTP");
		break;
	case VENC_GOPMODE_BIPREDB:
		vc_strcpy(pc_gop_mode, "BIPREDB");
		break;
	case VENC_GOPMODE_LOWDELAYB:
		vc_strcpy(pc_gop_mode, "LOWDELAYB");
		break;
	case VENC_GOPMODE_BUTT:
		vc_strcpy(pc_gop_mode, "BUTT");
		break;
	default:
		vc_strcpy(pc_gop_mode, "N/A");
		break;
	}
}

void get_pixel_format_str(pixel_format_e en_pixel_format, char *pc_pixel_format)
{
	switch (en_pixel_format) {
	case PIXEL_FORMAT_YUV_PLANAR_422:
		vc_strcpy(pc_pixel_format, "YUV422");
		break;
	case PIXEL_FORMAT_YUV_PLANAR_420:
		vc_strcpy(pc_pixel_format, "YUV420");
		break;
	case PIXEL_FORMAT_YUV_PLANAR_444:
		vc_strcpy(pc_pixel_format, "YUV444");
		break;
	case PIXEL_FORMAT_NV12:
		vc_strcpy(pc_pixel_format, "NV12");
		break;
	case PIXEL_FORMAT_NV21:
		vc_strcpy(pc_pixel_format, "NV21");
		break;
	default:
		vc_strcpy(pc_pixel_format, "N/A");
		break;
	}
}

void get_framerate(venc_chn_attr_s *pst_chn_attr, unsigned int *pu32_src_frame_rate,
			 DRV_FR32 *pfr32_dst_frame_rate)
{
	switch (pst_chn_attr->st_rc_attr.en_rc_mode) {
	case VENC_RC_MODE_H264CBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_cbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_cbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H265CBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_cbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_cbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_MJPEGCBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_mjpeg_cbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_mjpeg_cbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H264VBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_vbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_vbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H265VBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_vbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_vbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_MJPEGVBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_mjpeg_vbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_mjpeg_vbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H264FIXQP:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_fixqp.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_fixqp.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H265FIXQP:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_fixqp.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_fixqp.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_MJPEGFIXQP:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_mjpeg_fixqp.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_mjpeg_fixqp.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H264AVBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_avbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_avbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H265AVBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_avbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_avbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H264QVBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_qvbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_qvbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H265QVBR:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_qvbr.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_qvbr.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H264QPMAP:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_qpmap.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h264_qpmap.fr32_dst_frame_rate;
		break;
	case VENC_RC_MODE_H265QPMAP:
		*pu32_src_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_qpmap.u32_src_frame_rate;
		*pfr32_dst_frame_rate =
			pst_chn_attr->st_rc_attr.st_h265_qpmap.fr32_dst_frame_rate;
		break;
	default:
		break;
	}
}

int venc_proc_show(void *m, void *v)
{
	if (get_ut_version())
		vc_seq_printf(m, "Module: [VENC] System Build Time [%s]\n", get_ut_version());

	if (get_chns_ctx() != NULL) {
		int idx = 0;
		venc_context *venc_ctx = get_chns_ctx();
		drv_venc_param_mod_s *p_venc_mod_param = get_param_mod_ctx();

		vc_seq_puts(
			m,
			"-----MODULE PARAM---------------------------------------------\n");
		vc_seq_printf(
			m,
			"VencBufferCache: %u\t FrameBufRecycle: %d\t VencMaxChnNum: %u\t first_done_pts: %llu\n",
			p_venc_mod_param->st_venc_mod_param.u32_venc_buffer_cache,
			p_venc_mod_param->st_venc_mod_param.u32_frame_buf_recycle,
				g_max_venc_chn_num,
				first_done_pts);
			vc_seq_printf(
				m,
				"SbmLegacySerialWait: %u\t SbmLegacySerialWaitTimeoutMs: %u\n",
				sbm_legacy_serial_wait,
				sbm_legacy_serial_wait_timeout_ms);
			osal_mutex_lock(&venc_ctx->route_mutex);
			vc_seq_puts(
				m,
				"-----VENC VPSS ROUTE/SBM STATE---------------------------------\n");
			vc_seq_printf(
				m,
				"ActiveSbmChn: %d\t RouteGeneration: %u\t OwnerChn: %d\t OwnerActive: %u\t OwnerPushed: %u\t OwnerHwActive: %u\t OwnerHwDone: %u\t OwnerVpssDone: %u\t OwnerPosValid: %u\n",
				venc_ctx->active_sbm_chn, venc_ctx->route_generation,
				venc_ctx->sbm_owner.venc_chn, venc_ctx->sbm_owner.active,
				venc_ctx->sbm_owner.pushed, venc_ctx->sbm_owner.hw_active,
				venc_ctx->sbm_owner.hw_done, venc_ctx->sbm_owner.vpss_done,
				venc_ctx->sbm_owner.pos_valid);
			vc_seq_printf(
				m,
				"OwnerSnr: %u\t OwnerFrm: %llu\t OwnerGeneration: %u\t OwnerYPos: %d\t OwnerUvPos: %d\t OwnerSendRet: %d\n",
				venc_ctx->sbm_owner.snr_num,
				(unsigned long long)venc_ctx->sbm_owner.frm_num,
				venc_ctx->sbm_owner.generation,
				venc_ctx->sbm_owner.y_pos,
				venc_ctx->sbm_owner.uv_pos,
				venc_ctx->sbm_owner.send_ret);
		for (idx = 0; idx < VENC_MAX_CHN_NUM; idx++) {
			struct venc_source_route *route = &venc_ctx->route_table[idx];

			if (!route->running)
				continue;
			vc_seq_printf(
				m,
				"Route[%d]: venc=%d grp=%u chn=%u mode=%s gen=%u\n",
				idx, route->venc_chn, route->vpss_grp, route->vpss_chn,
				venc_proc_bound_mode_name(route->mode), route->generation);
		}
		osal_mutex_unlock(&venc_ctx->route_mutex);
	#ifdef CONFIG_ARCH_CV182X
		vc_seq_printf(
			m, "H264/H265 share singleESBuf %d\n",
			p_venc_mod_param->st_h264e_mod_param.b_single_es_buf &&
				p_venc_mod_param->st_h265e_mod_param.b_single_es_buf &&
				p_venc_mod_param->st_h264e_mod_param
						.u32_single_es_buf_size ==
					p_venc_mod_param->st_h265e_mod_param
						.u32_single_es_buf_size);
#endif

		for (idx = 0; idx < g_max_venc_chn_num; idx++) {
			venc_chn_context *chn_handle = get_chn_handle(idx);

			if (chn_handle != NULL) {
				char cCodecType[6] = { '\0' };
				char cRcMode[6] = { '\0' };
				char cGopMode[10] = { '\0' };
				char cPixelFormat[8] = { '\0' };
				unsigned int u32_src_frame_rate = 0;
				DRV_FR32 fr32_dst_frame_rate = 0;
				int roiIdx = 0;
				venc_chn_attr_s *pst_chn_attr =
					chn_handle->p_chn_attr;
				venc_chn_param_s *pst_chn_param =
					&chn_handle
						 ->p_chn_vars->st_chn_param;
				venc_chn_status_s *pchn_status =
					&chn_handle
						 ->p_chn_vars->chn_status;
				venc_stream_s *pst_stream =
					&chn_handle
						 ->p_chn_vars->st_stream;
				vcodec_perf_fps_s *pst_fps =
					&chn_handle
						 ->p_chn_vars->st_fps;
				video_frame_s *pst_vframe =
					&chn_handle
						 ->p_chn_vars->st_frm_info
						 .video_frame;
				venc_enc_ctx *p_enc_ctx = &chn_handle->enc_ctx;
				payload_type_e en_type = pst_chn_attr->st_venc_attr.en_type;

				get_codec_type_str(pst_chn_attr->st_venc_attr.en_type,
						cCodecType);
				get_rc_mode_str(pst_chn_attr->st_rc_attr.en_rc_mode,
						 cRcMode);
				get_gop_mode_str(pst_chn_attr->st_gop_attr.en_gop_mode,
						  cGopMode);
				get_pixel_format_str(pst_vframe->pixel_format,
						  cPixelFormat);
				get_framerate(pst_chn_attr, &u32_src_frame_rate,
						 &fr32_dst_frame_rate);

				vc_seq_puts(
					m,
					"-----VENC CHN ATTR 1---------------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t Width: %u\t Height: %u\t Type: %s\t RcMode: %s",
					idx, pst_chn_attr->st_venc_attr.u32_pic_width,
					pst_chn_attr->st_venc_attr.u32_pic_height,
					cCodecType, cRcMode);
				vc_seq_printf(
					m,
					"\t EsBufQueueEn: %d\t es_que_depth %d\t b_iso_send_frm_en: %d",
					pst_chn_attr->st_venc_attr.b_es_buf_queue_en,
					pst_chn_attr->st_venc_attr.es_buf_queue_depth,
					1);
				vc_seq_printf(
					m,
					"\t ByFrame: %s\t Sequence: %u\t LeftBytes: %u\t LeftFrm: %u",
					pst_chn_attr->st_venc_attr.b_by_frame ? "Y" :
										"N",
					pst_stream->u32_seq,
					pchn_status->u32_left_stream_bytes,
					pchn_status->u32_left_stream_frames);
				vc_seq_printf(
					m,
					"\t CurPacks: %u\t GopMode: %s\t Prio: %d\n",
					pchn_status->u32_cur_packs, cGopMode,
					pst_chn_param->u32_priority);

				vc_seq_puts(
					m,
					"-----VENC CHN ATTR 2-----------------------------------------------\n");
				vc_seq_printf(
					m,
					"VeStr: %s\t SrcFr: %u\t TarFr: %u\t Timeref: %u\t PixFmt: %s",
					chn_handle->p_chn_vars->chn_state == VENC_CHN_STATE_START_ENC ? "Y" : "N",
					u32_src_frame_rate, fr32_dst_frame_rate,
					pst_vframe->time_ref, cPixelFormat);
				vc_seq_printf(
					m,
					"\t PicAddr: 0x%llx\t WakeUpFrmCnt: %u\n",
					pst_vframe->phyaddr[0],
					pst_chn_param->u32_poll_wake_up_frm_cnt);

				vc_seq_puts(
					m,
					"-----VENC CROP INFO------------------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t CropEn: %s\t StartX: %d\t StartY: %d\t Width: %u\t Height: %u\n",
					idx,
					pst_chn_param->st_crop_cfg.b_enable ? "Y" :
										   "N",
					pst_chn_param->st_crop_cfg.st_rect.x,
					pst_chn_param->st_crop_cfg.st_rect.y,
					pst_chn_param->st_crop_cfg.st_rect.width,
					pst_chn_param->st_crop_cfg.st_rect.height);

				vc_seq_puts(
					m,
					"-----ROI INFO-----------------------------------------------------\n");
				for (roiIdx = 0; roiIdx < 8; roiIdx++) {
					if (chn_handle
							->p_chn_vars
							->st_roi_attr[roiIdx]
							.b_enable) {
						vc_seq_printf(
							m,
							"ID: %d\t Index: %u\t bRoiEn: %s\t b_abs_qp: %s\t Qp: %d",
							idx,
							chn_handle
								->p_chn_vars
								->st_roi_attr[roiIdx]
								.u32_index,
							chn_handle
									->p_chn_vars
									->st_roi_attr
										[roiIdx]
									.b_enable ?
									  "Y" :
									  "N",
							chn_handle
									->p_chn_vars
									->st_roi_attr
										[roiIdx]
									.b_abs_qp ?
									  "Y" :
									  "N",
							chn_handle
								->p_chn_vars
								->st_roi_attr[roiIdx]
								.s32_qp);
						vc_seq_printf(
							m,
							"\t Width: %u\t Height: %u\t StartX: %d\t StartY: %d\n",
							chn_handle
								->p_chn_vars
								->st_roi_attr[roiIdx]
								.st_rect.width,
							chn_handle
								->p_chn_vars
								->st_roi_attr[roiIdx]
								.st_rect
								.height,
							chn_handle
								->p_chn_vars
								->st_roi_attr[roiIdx]
								.st_rect.x,
							chn_handle
								->p_chn_vars
								->st_roi_attr[roiIdx]
								.st_rect.y);
					}
				}

#if 0
				vc_seq_puts(m, "-----VENC STREAM STATE---------------------------------------------\n");
				vc_seq_printf(m, "ID: %d\t FreeCnt: %d\t BusyCnt: %d\t UserCnt: %d\t UserGet: %d",
					idx, 0, 0, 0, 0);
				vc_seq_printf(m, "\t UserRls: %d\t GetTimes: %d\t Interval: %d\t FrameRate: %d\n",
					0, 0, 0, 0);
#endif
				if (pst_chn_attr->st_venc_attr.en_type == PT_H264) {
					vc_seq_puts(
						m,
						"-----VENC SVC STATE------------------------------------------------\n");
					vc_seq_printf(
						m,
						"ID: %d\t svcEnable: %s\t fg_protect_en: %s\t fg_dealt_qp: %d", idx,
						chn_handle->svc_enable ? "Y" : "N",
						chn_handle->svc_param.fg_protect_en ? "Y" : "N",
						chn_handle->svc_param.fg_dealt_qp);
					vc_seq_printf(
						m,
						"\t scene_detect_en: %s\t scene_low_th: %d\t scene_hight_th: %d",
						chn_handle->svc_param.complex_scene_detect_en ?
										"Y" : "N",
						chn_handle->svc_param.complex_scene_low_th,
						chn_handle->svc_param.complex_scene_hight_th);
					vc_seq_printf(
						m,
						"\t smart_ai_en: %s\t dqp_vaild: %d\t obj_tab_size: %d",
						chn_handle->svc_param.smart_ai_en ? "Y" : "N",
						chn_handle->svc_param.dqp_vaild,
						chn_handle->svc_param.obj_tab_size);
					vc_seq_printf(
						m,
						"\t middle_min_percent: %d\t complex_min_percent: %d\n",
						chn_handle->svc_param.middle_min_percent,
						chn_handle->svc_param.complex_min_percent);
				}

				vc_seq_puts(
					m,
					"-----VENC PTS STATE------------------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t RcvFirstFrmPts: %llu\t RcvFrmPts: %llu\n",
					idx, 0LL, pst_vframe->pts);

				vc_seq_puts(
					m,
					"-----VENC CHN PERFORMANCE------------------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t No.SendFramePerSec: %u\t No.EncFramePerSec: %u\t SendFrameToIrqTime: %llu us\t MaxSendFrameToIrqTime: %llu us\n",
					idx, pst_fps->in_fps,
					pst_fps->out_fps,
					(unsigned long long)pst_fps->hw_time,
					(unsigned long long)pst_fps->max_hw_time);

				vc_seq_puts(
						m,
						"-----VENC CHN FRAME NUM STATE------------------------------------------------\n");
				vc_seq_printf(
						m,
						"ID: %d\t No.SendFrameFrame: %lu\t No.EncFrameNum: %lu\n",
						idx, (unsigned long)chn_handle->p_chn_vars->total_frm_send,
						(unsigned long)chn_handle->p_chn_vars->total_strm_get);
					vc_seq_puts(
							m,
							"-----VENC CHN BIND/SBM STATE------------------------------------------------\n");
					vc_seq_printf(
							m,
							"ID: %d\t BindMode: %u\t SbmState: %u\t ChnEnable: %u\t IsEncoding: %u\t BindStreamPending: %u\t LeftStreamFrames: %u\n",
							idx,
							chn_handle->p_vb_enc_ctx ?
								chn_handle->p_vb_enc_ctx->curr_bind_mode : 0,
							chn_handle->sbm_state,
							chn_handle->chn_enable,
							chn_handle->is_encoding,
							chn_handle->bind_stream_pending,
							pchn_status->u32_left_stream_frames);

					if (p_enc_ctx->base.ioctl && en_type == PT_H264) {
						vc_seq_puts(
							m,
							"-----VENC CHN STREAM STATE------------------------------------------------\n");
						venc_proc_show_stream_state(p_enc_ctx, idx, m);
					} else {
						vc_seq_printf(m, "\n");
					}
			}
		}
	}
#if 0
	vc_seq_puts(
		m,
		"\n----- Debug Level STATE ----------------------------------------\n");
	vc_seq_printf(
		m,
		"VencDebugMask: 0x%X\t VencStartFrmIdx: %u\t VencEndFrmIdx: %u\t Venc_dump_path: %s\t ",
		t_venc_debug_config.u32_dbg_mask, t_venc_debug_config.u32_start_frm_idx,
		t_venc_debug_config.u32_end_frm_idx, t_venc_debug_config.c_dump_path);
	vc_seq_printf(m, "VencNoDataTimeout: %u\n",
		   t_venc_debug_config.u32_no_data_timeout);
#endif
	return 0;
}

#if 0 /* H.265 encoder proc is disabled with the current encoder backend. */
int h265e_proc_show(void *m, void *v)
{
	int idx = 0;
	drv_venc_param_mod_s *p_venc_mod_param;

	if (get_ut_version())
		vc_seq_printf(m, "Module: [H265E] System Build Time [%s]\n", get_ut_version());

	if (get_chns_ctx() == NULL)
		return 0;

	p_venc_mod_param = get_param_mod_ctx();

	vc_seq_puts(
		m,
		"-----MODULE PARAM-------------------------------------------------\n");
	vc_seq_printf(m, "OnePack: %u\t H265eVBSource: %d\t PowerSaveEn: %u",
		   p_venc_mod_param->st_h265e_mod_param.u32_one_stream_buffer,
		   p_venc_mod_param->st_h265e_mod_param.en_h265e_vb_source,
		   p_venc_mod_param->st_h265e_mod_param.u32_h265e_power_save_en);
	vc_seq_printf(
		m,
		"\t MiniBufMode: %u\t b_qp_hstgrm_en: %u\t UserDataMaxLen: %u\n",
		p_venc_mod_param->st_h265e_mod_param.u32_h265e_mini_buf_mode,
		p_venc_mod_param->st_h265e_mod_param.b_qp_hstgrm_en,
		p_venc_mod_param->st_h265e_mod_param.u32_user_data_max_len);
	vc_seq_printf(m,
		   "SingleEsBuf: %u\t SingleEsBufSize: %u\t RefreshType: %u\n",
		   p_venc_mod_param->st_h265e_mod_param.b_single_es_buf,
		   p_venc_mod_param->st_h265e_mod_param.u32_single_es_buf_size,
		   p_venc_mod_param->st_h265e_mod_param.en_refresh_type);

	for (idx = 0; idx < g_max_venc_chn_num; idx++) {
		venc_chn_context *chn_handle = get_chn_handle(idx);

		if (chn_handle != NULL &&
			chn_handle->p_chn_attr->st_venc_attr.en_type ==
				PT_H265) {
			char cGopMode[10] = { '\0' };
			venc_chn_attr_s *pst_chn_attr =
				chn_handle->p_chn_attr;
			venc_chn_param_s *pst_chn_param =
				&chn_handle->p_chn_vars->st_chn_param;
			venc_ref_param_s *pst_ref_param =
				&chn_handle->ref_param;

			get_gop_mode_str(pst_chn_attr->st_gop_attr.en_gop_mode,
					  cGopMode);

			vc_seq_puts(
				m,
				"-----CHN ATTR-----------------------------------------------------\n");
			vc_seq_printf(
				m,
				"ID: %d\t MaxWidth: %u\t MaxHeight: %u\t Width: %u\t Height: %u",
				idx, pst_chn_attr->st_venc_attr.u32_max_pic_width,
				pst_chn_attr->st_venc_attr.u32_max_pic_height,
				pst_chn_attr->st_venc_attr.u32_pic_width,
				pst_chn_attr->st_venc_attr.u32_pic_height);
			vc_seq_printf(
				m,
				"\t C2GEn: %d\t BufSize: %u\t ByFrame: %d\t GopMode: %s\t MaxStrCnt: %u\n",
				pst_chn_param->b_color2grey,
				pst_chn_attr->st_venc_attr.u32_buf_size,
				pst_chn_attr->st_venc_attr.b_by_frame, cGopMode,
				pst_chn_param->u32_max_strm_cnt);

			vc_seq_puts(
				m,
				"-----RefParam INFO---------------------------------------------\n");
			vc_seq_printf(
				m,
				"ID: %d\t EnPred: %s\t Base: %u\t Enhance: %u\t RcnRefShareBuf: %u\n",
				idx, pst_ref_param->b_enable_pred ? "Y" : "N",
				pst_ref_param->u32_base, pst_ref_param->u32_enhance,
				pst_chn_attr->st_venc_attr.st_attr_h265e
					.b_rcn_ref_share_buf);

			vc_seq_puts(
				m,
				"-----Syntax INFO---------------------------------------------\n");
			vc_seq_printf(m, "ID: %d\t Profile: Main\n", idx);
		}
	}
	return 0;
}
#endif

int codecinst_proc_show(void *m, void *v)
{
	int idx = 0;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;

	if (get_ut_version())
		vc_seq_printf(m, "Module: [CodecInst] System Build Time [%s]\n",get_ut_version());

	if (get_chns_ctx() == NULL)
		return 0;

	for (idx = 0; idx < g_max_venc_chn_num; idx++) {
		p_chn_handle = get_chn_handle(idx);
		if (p_chn_handle != NULL) {
			p_enc_ctx = &p_chn_handle->enc_ctx;
			en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

				if (p_enc_ctx->base.ioctl && en_type == PT_H264) {
				p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_GET_CHN_INFO, (void *)m);
			} else if (p_enc_ctx->base.ioctl &&
				   (en_type == PT_JPEG || en_type == PT_MJPEG)) {
				p_enc_ctx->base.ioctl(p_enc_ctx, DRV_JPEG_OP_SHOW_CHN_INFO, (void *)m);
			}
		}
	}
	return 0;
}

int h264e_proc_show(void *m, void *v)
{
	const char *const prifle[] = { "Base", "Main", "High", "Svc-t",
						  "Err" };
	int idx = 0;

	drv_venc_param_mod_s *p_venc_mod_param;
	unsigned int u32_profile;

	if (get_ut_version())
		vc_seq_printf(m, "Module: [H264E] System Build Time [%s]\n", get_ut_version());

	if (get_chns_ctx() == NULL)
		return 0;

	p_venc_mod_param = get_param_mod_ctx();

	vc_seq_puts(
		m,
		"-----MODULE PARAM-------------------------------------------------\n");
	vc_seq_printf(m, "OnePack: %u\t H264eVBSource: %d\t PowerSaveEn: %u",
		   p_venc_mod_param->st_h264e_mod_param.u32_one_stream_buffer,
		   p_venc_mod_param->st_h264e_mod_param.en_h264e_vb_source,
		   p_venc_mod_param->st_h264e_mod_param.u32_h264e_power_save_en);
	vc_seq_printf(m,
		   "\t MiniBufMode: %u\t QpHstgrmEn: %u\t UserDataMaxLen: %u\n",
		   p_venc_mod_param->st_h264e_mod_param.u32_h264e_mini_buf_mode,
		   p_venc_mod_param->st_h264e_mod_param.b_qp_hstgrm_en,
		   p_venc_mod_param->st_h264e_mod_param.u32_user_data_max_len);
	vc_seq_printf(m, "SingleEsBuf: %u\t SingleEsBufSize: %u\n",
		   p_venc_mod_param->st_h264e_mod_param.b_single_es_buf,
		   p_venc_mod_param->st_h264e_mod_param.u32_single_es_buf_size);

	for (idx = 0; idx < g_max_venc_chn_num; idx++) {
		venc_chn_context *chn_handle = get_chn_handle(idx);

		if (chn_handle != NULL &&
			chn_handle->p_chn_attr->st_venc_attr.en_type ==
				PT_H264) {
			char cGopMode[10] = { '\0' };
			venc_chn_attr_s *pst_chn_attr =
				chn_handle->p_chn_attr;
			venc_chn_param_s *pst_chn_param =
				&chn_handle->p_chn_vars->st_chn_param;
			venc_ref_param_s *pst_ref_param =
				&chn_handle->ref_param;

			get_gop_mode_str(pst_chn_attr->st_gop_attr.en_gop_mode,
					  cGopMode);

			vc_seq_puts(
				m,
				"-----CHN ATTR-----------------------------------------------------\n");
			vc_seq_printf(
				m,
				"ID: %d\t MaxWidth: %u\t MaxHeight: %u\t Width: %u\t Height: %u",
				idx, pst_chn_attr->st_venc_attr.u32_max_pic_width,
				pst_chn_attr->st_venc_attr.u32_max_pic_height,
				pst_chn_attr->st_venc_attr.u32_pic_width,
				pst_chn_attr->st_venc_attr.u32_pic_height);
			vc_seq_printf(
				m,
				"\t C2GEn: %d\t BufSize: %u\t ByFrame: %d\t GopMode: %s\t MaxStrCnt: %u\n",
				pst_chn_param->b_color2grey,
				pst_chn_attr->st_venc_attr.u32_buf_size,
				pst_chn_attr->st_venc_attr.b_by_frame, cGopMode,
				pst_chn_param->u32_max_strm_cnt);

			vc_seq_puts(
				m,
				"-----RefParam INFO---------------------------------------------\n");
			vc_seq_printf(
				m,
				"ID: %d\t EnPred: %s\t Base: %u\t Enhance: %u\t RcnRefShareBuf: %u\t SaveBwLevel: %u\n",
				idx, pst_ref_param->b_enable_pred ? "Y" : "N",
				pst_ref_param->u32_base, pst_ref_param->u32_enhance,
				pst_chn_attr->st_venc_attr.st_attr_h264e
					.b_rcn_ref_share_buf,
				pst_chn_attr->st_venc_attr.st_attr_h264e.u32_save_bw_level);

			vc_seq_puts(
				m,
				"-----Syntax INFO---------------------------------------------\n");
			u32_profile = pst_chn_attr->st_venc_attr.u32_profile;
			if (u32_profile >= 4)
				u32_profile = 4;

			vc_seq_printf(m, "ID: %d\t Profile: %s\n", idx,
				   prifle[u32_profile]);
		}
	}
	return 0;
}
int jpege_proc_show(void *m, void *v)
{
	int idx = 0;
	drv_venc_param_mod_s *p_venc_mod_param;

	if (get_ut_version())
		vc_seq_printf(m, "Module: [JPEGE] System Build Time [%s]\n", get_ut_version());

	p_venc_mod_param = get_param_mod_ctx();
	if (p_venc_mod_param == NULL)
		return 0;

	vc_seq_puts(
		m,
		"-----MODULE PARAM-------------------------------------------------\n");
	vc_seq_printf(m, "OnePack: %u\t JpegeMiniBufMode: %d",
		   p_venc_mod_param->st_jpege_mod_param.u32_one_stream_buffer,
		   p_venc_mod_param->st_jpege_mod_param.u32_jpege_mini_buf_mode);
	vc_seq_printf(m, "\t JpegClearStreamBuf: %u\t JpegeDeringMode: %u\n",
		   p_venc_mod_param->st_jpege_mod_param.u32_jpeg_clear_stream_buf, 0);
	vc_seq_printf(m,
		   "SingleEsBuf: %u\t SingleEsBufSize: %u\t JpegeFormat: %u\n",
		   p_venc_mod_param->st_jpege_mod_param.b_single_es_buf,
		   p_venc_mod_param->st_jpege_mod_param.u32_single_es_buf_size,
		   p_venc_mod_param->st_jpege_mod_param.en_jpege_format);
	vc_seq_printf(
		m,
		"jpeg_aarker_order: %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[0],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[1],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[2],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[3],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[4],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[5],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[6],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[7],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[8],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[9],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[10],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[11],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[12],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[13],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[14],
		p_venc_mod_param->st_jpege_mod_param.jpeg_aarker_order[15]);

	for (idx = 0; idx < g_max_venc_chn_num; idx++) {
		venc_chn_context *chn_handle = get_chn_handle(idx);

		if (chn_handle != NULL &&
			(chn_handle->p_chn_attr->st_venc_attr.en_type ==
				 PT_JPEG ||
			 chn_handle->p_chn_attr->st_venc_attr.en_type ==
				 PT_MJPEG)) {
			char cGopMode[10] = { '\0' };
			char cPicType[8] = { '\0' };
			unsigned int u32_qfactor = 0;
			unsigned int u32_mcu_per_ecs = 0;

			venc_chn_attr_s *pst_chn_attr =
				chn_handle->p_chn_attr;
			venc_chn_param_s *pst_chn_param =
				&chn_handle->p_chn_vars->st_chn_param;
			video_frame_s *pst_vframe =
				&chn_handle
					 ->p_chn_vars->st_frm_info.video_frame;

			get_gop_mode_str(pst_chn_attr->st_gop_attr.en_gop_mode,
					  cGopMode);
			get_pixel_format_str(pst_vframe->pixel_format, cPicType);

			if (pst_chn_attr->st_venc_attr.en_type == PT_JPEG) {
				u32_qfactor = chn_handle
							 ->p_chn_vars->st_jpeg_param
							 .u32_qfactor;
				u32_mcu_per_ecs = chn_handle
									->p_chn_vars
									->st_jpeg_param
									.u32_mcu_per_ecs;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_MJPEGFIXQP) {
				u32_qfactor = pst_chn_attr->st_rc_attr.st_mjpeg_fixqp
							 .u32_qfactor;
			}

			if (pst_chn_attr->st_venc_attr.en_type == PT_MJPEG) {
				u32_mcu_per_ecs =  chn_handle
							 ->p_chn_vars->st_mjpeg_param
							 .u32_mcu_per_ecs;
			}

			vc_seq_puts(
				m,
				"-----CHN ATTR-----------------------------------------------------\n");
			vc_seq_printf(
				m,
				"ID: %d\t bMjpeg: %s\t PicType: %s\t MaxWidth: %u\t MaxHeight: %u",
				idx,
				pst_chn_attr->st_venc_attr.en_type == PT_MJPEG ?
						  "Y" :
						  "N",
				cPicType, pst_chn_attr->st_venc_attr.u32_max_pic_width,
				pst_chn_attr->st_venc_attr.u32_max_pic_height);
			vc_seq_printf(
				m,
				"\t Width: %u\t Height: %u\t BufSize: %u\t ByFrm: %d",
				pst_chn_attr->st_venc_attr.u32_pic_width,
				pst_chn_attr->st_venc_attr.u32_pic_height,
				pst_chn_attr->st_venc_attr.u32_buf_size,
				pst_chn_attr->st_venc_attr.b_by_frame);
			vc_seq_printf(
				m,
				"\t MCU: %d\t Qfactor: %u\t C2GEn: %d\t DcfEn: %d\n",
				u32_mcu_per_ecs, u32_qfactor, pst_chn_param->b_color2grey, 0);
		}
	}
	return 0;
}

int rc_proc_show(void *m, void *v)
{
	int idx = 0;

	if (get_ut_version())
		vc_seq_printf(m, "Module: [RC] System Build Time [%s]\n", get_ut_version());

	if (get_chns_ctx() == NULL)
		return 0;

	for (idx = 0; idx < g_max_venc_chn_num; idx++) {
		venc_chn_context *chn_handle = get_chn_handle(idx);

		if (chn_handle != NULL) {
			char cCodecType[16] = { '\0' };
			char cRcMode[8] = { '\0' };
			char cQpMapMode[8] = { '\0' };
			char cGopMode[10] = { '\0' };
			unsigned int u32_gop = 0;
			unsigned int u32_stat_time = 0;
			unsigned int u32_src_frame_rate = 0;
			DRV_FR32 fr32_dst_frame_rate = 0;
			unsigned int u32_bit_rate = 0;
			unsigned int u32_i_qp = 0;
			unsigned int u32_p_qp = 0;
			unsigned int u32BQp = 0;
//			unsigned int u32_qfactor = 0;
			unsigned int u32_min_iprop = 0;
			unsigned int u32_max_iprop = 0;
			unsigned int u32_max_qp = 0;
			unsigned int u32_min_qp = 0;
			unsigned int u32_max_iqp = 0;
			unsigned int u32_min_iqp = 0;
			unsigned char b_qp_map_en = 0;
			unsigned char b_vari_fps_en = 0;
			int s32_ip_qp_delta = 0;
			unsigned int u32SPInterval = 0;
			int s32_sp_qpdelta = 0;
			unsigned int u32_bg_interval = 0;
//			int s32_bg_qp_delta = 0;
			int s32_vi_qp_delta = 0;
			unsigned int u32_bfrm_num = 0;
			int s32_b_qpdelta = 0;
			int s32_max_re_encode_times = 0;
			int s32_change_pos = 0;
			unsigned int u32_max_qfactor = 0;
			unsigned int u32_min_qfactor = 0;
			venc_rc_qpmap_mode_e en_qp_map_mode =
				VENC_RC_QPMAP_MODE_BUTT + 1;
			int s32_min_still_percent = 0;
			unsigned int u32_max_still_qp = 0;
			unsigned int u32_min_still_psnr = 0;
			unsigned int u32_min_qp_delta = 0;
			unsigned int u32_motion_sensitivity = 0;
			int s32_avbr_frm_lost_open = 0;
			int s32_avbr_frm_gap = 0;

			venc_chn_attr_s *pst_chn_attr =
				chn_handle->p_chn_attr;
			venc_rc_param_s *pRcParam =
				&chn_handle->rc_param;
			venc_superframe_cfg_s *pst_super_frm_param =
				&chn_handle
					 ->p_chn_vars->st_super_frm_param;
			venc_enc_ctx *p_enc_ctx = &chn_handle->enc_ctx;
			payload_type_e en_type = pst_chn_attr->st_venc_attr.en_type;

			get_codec_type_str(pst_chn_attr->st_venc_attr.en_type,
					cCodecType);
			get_gop_mode_str(pst_chn_attr->st_gop_attr.en_gop_mode,
					  cGopMode);
			get_framerate(pst_chn_attr, &u32_src_frame_rate,
					 &fr32_dst_frame_rate);

			switch (pst_chn_attr->st_gop_attr.en_gop_mode) {
			case VENC_GOPMODE_NORMALP:
				s32_ip_qp_delta = pst_chn_attr->st_gop_attr.st_normalp
							   .s32_ip_qp_delta;
				break;
			case VENC_GOPMODE_DUALP:
				u32SPInterval = pst_chn_attr->st_gop_attr.st_dualp
							.u32SPInterval;
				s32_sp_qpdelta = pst_chn_attr->st_gop_attr.st_dualp
							   .s32_sp_qpdelta;
				s32_ip_qp_delta = pst_chn_attr->st_gop_attr.st_dualp
							   .s32_ip_qp_delta;
				break;
			case VENC_GOPMODE_SMARTP:
				u32_bg_interval = pst_chn_attr->st_gop_attr.st_smartp
							.u32_bg_interval;
//				s32_bg_qp_delta = pst_chn_attr->st_gop_attr.st_smartp
//							   .s32_bg_qp_delta;
				s32_vi_qp_delta = pst_chn_attr->st_gop_attr.st_smartp
							   .s32_vi_qp_delta;
				break;
			case VENC_GOPMODE_ADVSMARTP:
				u32_bg_interval =
					pst_chn_attr->st_gop_attr.st_adv_smartp
						.u32_bg_interval;
//				s32_bg_qp_delta = pst_chn_attr->st_gop_attr.st_adv_smartp
//							   .s32_bg_qp_delta;
				s32_vi_qp_delta = pst_chn_attr->st_gop_attr.st_adv_smartp
							   .s32_vi_qp_delta;
				break;
			case VENC_GOPMODE_BIPREDB:
				u32_bfrm_num = pst_chn_attr->st_gop_attr.st_bipredb
							 .u32_bfrm_num;
				s32_b_qpdelta = pst_chn_attr->st_gop_attr.st_bipredb
							  .s32_b_qpdelta;
				s32_ip_qp_delta = pst_chn_attr->st_gop_attr.st_bipredb
							   .s32_ip_qp_delta;
				break;
			default:
				break;
			}

			if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				VENC_RC_MODE_H264CBR) {
				vc_strcpy(cRcMode, "CBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h264_cbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h264_cbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h264_cbr
							 .u32_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h264_cbr
							 .b_vari_fps_en;

				u32_min_iprop =
					pRcParam->st_param_h264_cbr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h264_cbr.u32_max_iprop;
				u32_max_qp = pRcParam->st_param_h264_cbr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h264_cbr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h264_cbr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h264_cbr.u32_min_iqp;
				s32_max_re_encode_times =
					pRcParam->st_param_h264_cbr
						.s32_max_re_encode_times;
				b_qp_map_en = pRcParam->st_param_h264_cbr.b_qp_map_en;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265CBR) {
				vc_strcpy(cRcMode, "CBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h265_cbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h265_cbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h265_cbr
							 .u32_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h265_cbr
							 .b_vari_fps_en;

				u32_min_iprop =
					pRcParam->st_param_h265_cbr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h265_cbr.u32_max_iprop;
				u32_max_qp = pRcParam->st_param_h265_cbr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h265_cbr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h265_cbr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h265_cbr.u32_min_iqp;
				s32_max_re_encode_times =
					pRcParam->st_param_h265_cbr
						.s32_max_re_encode_times;
				b_qp_map_en = pRcParam->st_param_h265_cbr.b_qp_map_en;
				en_qp_map_mode =
					pRcParam->st_param_h265_cbr.en_qp_map_mode;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_MJPEGCBR) {
				vc_strcpy(cRcMode, "CBR");
				u32_stat_time = pst_chn_attr->st_rc_attr.st_mjpeg_cbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_mjpeg_cbr
							 .u32_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_mjpeg_cbr
							 .b_vari_fps_en;

				u32_max_qfactor =
					pRcParam->st_param_mjpeg_cbr.u32_max_qfactor;
				u32_min_qfactor =
					pRcParam->st_param_mjpeg_cbr.u32_min_qfactor;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H264VBR) {
				vc_strcpy(cRcMode, "VBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h264_vbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h264_vbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h264_vbr
							 .u32_max_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h264_vbr
							 .b_vari_fps_en;

				s32_change_pos =
					pRcParam->st_param_h264_vbr.s32_change_pos;
				u32_min_iprop =
					pRcParam->st_param_h264_vbr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h264_vbr.u32_max_iprop;
				u32_max_qp = pRcParam->st_param_h264_vbr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h264_vbr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h264_vbr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h264_vbr.u32_min_iqp;
				b_qp_map_en = pRcParam->st_param_h264_vbr.b_qp_map_en;
				s32_max_re_encode_times =
					pRcParam->st_param_h264_vbr
						.s32_max_re_encode_times;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265VBR) {
				vc_strcpy(cRcMode, "VBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h265_vbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h265_vbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h265_vbr
							 .u32_max_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h265_vbr
							 .b_vari_fps_en;

				s32_change_pos =
					pRcParam->st_param_h265_vbr.s32_change_pos;
				u32_min_iprop =
					pRcParam->st_param_h265_vbr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h265_vbr.u32_max_iprop;
				u32_max_qp = pRcParam->st_param_h265_vbr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h265_vbr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h265_vbr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h265_vbr.u32_min_iqp;
				b_qp_map_en = pRcParam->st_param_h265_vbr.b_qp_map_en;
				s32_max_re_encode_times =
					pRcParam->st_param_h265_vbr
						.s32_max_re_encode_times;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_MJPEGVBR) {
				vc_strcpy(cRcMode, "VBR");
				u32_stat_time = pst_chn_attr->st_rc_attr.st_mjpeg_vbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_mjpeg_vbr
							 .u32_max_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_mjpeg_vbr
							 .b_vari_fps_en;

				s32_change_pos =
					pRcParam->st_param_mjpeg_vbr.s32_change_pos;
				u32_max_qfactor =
					pRcParam->st_param_mjpeg_vbr.u32_max_qfactor;
				u32_min_qfactor =
					pRcParam->st_param_mjpeg_vbr.u32_min_qfactor;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H264FIXQP) {
				vc_strcpy(cRcMode, "FIXQP");
				u32_gop =
					pst_chn_attr->st_rc_attr.st_h264_fixqp.u32_gop;
				u32_i_qp =
					pst_chn_attr->st_rc_attr.st_h264_fixqp.u32_i_qp;
				u32_p_qp =
					pst_chn_attr->st_rc_attr.st_h264_fixqp.u32_p_qp;
				u32BQp =
					pst_chn_attr->st_rc_attr.st_h264_fixqp.u32BQp;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h264_fixqp
							 .b_vari_fps_en;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265FIXQP) {
				vc_strcpy(cRcMode, "FIXQP");
				u32_gop =
					pst_chn_attr->st_rc_attr.st_h265_fixqp.u32_gop;
				u32_i_qp =
					pst_chn_attr->st_rc_attr.st_h265_fixqp.u32_i_qp;
				u32_p_qp =
					pst_chn_attr->st_rc_attr.st_h265_fixqp.u32_p_qp;
				u32BQp =
					pst_chn_attr->st_rc_attr.st_h265_fixqp.u32BQp;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h265_fixqp
							 .b_vari_fps_en;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_MJPEGFIXQP) {
				vc_strcpy(cRcMode, "FIXQP");
//				u32_qfactor = pst_chn_attr->st_rc_attr.st_mjpeg_fixqp
//							 .u32_qfactor;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_mjpeg_fixqp
							 .b_vari_fps_en;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H264AVBR) {
				vc_strcpy(cRcMode, "AVBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h264_avbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h264_avbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h264_avbr
							 .u32_max_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h264_avbr
							 .b_vari_fps_en;

				s32_change_pos =
					pRcParam->st_param_h264_avbr.s32_change_pos;
				u32_min_iprop =
					pRcParam->st_param_h264_avbr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h264_avbr.u32_max_iprop;
				s32_min_still_percent =
					pRcParam->st_param_h264_avbr
						.s32_min_still_percent;
				u32_max_still_qp =
					pRcParam->st_param_h264_avbr.u32_max_still_qp;
				u32_min_still_psnr = pRcParam->st_param_h264_avbr
							  .u32_min_still_psnr;
				u32_max_qp = pRcParam->st_param_h264_avbr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h264_avbr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h264_avbr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h264_avbr.u32_min_iqp;
				u32_min_qp_delta =
					pRcParam->st_param_h264_avbr.u32_min_qp_delta;
				u32_motion_sensitivity =
					pRcParam->st_param_h264_avbr
						.u32_motion_sensitivity;
				s32_avbr_frm_lost_open =
					pRcParam->st_param_h264_avbr
						.s32_avbr_frm_lost_open;
				s32_avbr_frm_gap =
					pRcParam->st_param_h264_avbr.s32_avbr_frm_gap;
				u32_min_still_psnr = pRcParam->st_param_h264_avbr
							  .s32_avbr_pure_still_thr;
				b_qp_map_en = pRcParam->st_param_h264_avbr.b_qp_map_en;
				s32_max_re_encode_times =
					pRcParam->st_param_h264_avbr
						.s32_max_re_encode_times;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265AVBR) {
				vc_strcpy(cRcMode, "AVBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h265_avbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h265_avbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h265_avbr
							 .u32_max_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h265_avbr
							 .b_vari_fps_en;

				s32_change_pos =
					pRcParam->st_param_h265_avbr.s32_change_pos;
				u32_min_iprop =
					pRcParam->st_param_h265_avbr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h265_avbr.u32_max_iprop;
				s32_min_still_percent =
					pRcParam->st_param_h265_avbr
						.s32_min_still_percent;
				u32_max_still_qp =
					pRcParam->st_param_h265_avbr.u32_max_still_qp;
				u32_min_still_psnr = pRcParam->st_param_h265_avbr
							  .u32_min_still_psnr;
				u32_max_qp = pRcParam->st_param_h265_avbr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h265_avbr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h265_avbr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h265_avbr.u32_min_iqp;
				u32_min_qp_delta =
					pRcParam->st_param_h265_avbr.u32_min_qp_delta;
				u32_motion_sensitivity =
					pRcParam->st_param_h265_avbr
						.u32_motion_sensitivity;
				s32_avbr_frm_lost_open =
					pRcParam->st_param_h265_avbr
						.s32_avbr_frm_lost_open;
				s32_avbr_frm_gap =
					pRcParam->st_param_h265_avbr.s32_avbr_frm_gap;
				u32_min_still_psnr = pRcParam->st_param_h265_avbr
							  .s32_avbr_pure_still_thr;
				b_qp_map_en = pRcParam->st_param_h265_avbr.b_qp_map_en;
				s32_max_re_encode_times =
					pRcParam->st_param_h265_avbr
						.s32_max_re_encode_times;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H264QVBR) {
				vc_strcpy(cRcMode, "QVBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h264_qvbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h264_qvbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h264_qvbr
							 .u32_target_bitrate;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265QVBR) {
				vc_strcpy(cRcMode, "QVBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h265_qvbr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h265_qvbr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h265_qvbr
							 .u32_target_bitrate;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H264QPMAP) {
				vc_strcpy(cRcMode, "QPMAP");
				u32_gop =
					pst_chn_attr->st_rc_attr.st_h264_qpmap.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h264_qpmap
							  .u32_stat_time;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265QPMAP) {
				vc_strcpy(cRcMode, "QPMAP");
				u32_gop =
					pst_chn_attr->st_rc_attr.st_h265_qpmap.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h265_qpmap
							  .u32_stat_time;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H264UBR) {
				vc_strcpy(cRcMode, "UBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h264_ubr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h264_ubr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h264_ubr
							 .u32_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h264_ubr
							 .b_vari_fps_en;

				u32_min_iprop =
					pRcParam->st_param_h264_ubr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h264_ubr.u32_max_iprop;
				u32_max_qp = pRcParam->st_param_h264_ubr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h264_ubr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h264_ubr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h264_ubr.u32_min_iqp;
				s32_max_re_encode_times =
					pRcParam->st_param_h264_ubr
						.s32_max_re_encode_times;
				b_qp_map_en = pRcParam->st_param_h264_ubr.b_qp_map_en;
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
				   VENC_RC_MODE_H265UBR) {
				vc_strcpy(cRcMode, "UBR");
				u32_gop = pst_chn_attr->st_rc_attr.st_h265_ubr.u32_gop;
				u32_stat_time = pst_chn_attr->st_rc_attr.st_h265_ubr
							  .u32_stat_time;
				u32_bit_rate = pst_chn_attr->st_rc_attr.st_h265_ubr
							 .u32_bit_rate;
				b_vari_fps_en = pst_chn_attr->st_rc_attr.st_h265_ubr
							 .b_vari_fps_en;

				u32_min_iprop =
					pRcParam->st_param_h265_ubr.u32_min_iprop;
				u32_max_iprop =
					pRcParam->st_param_h265_ubr.u32_max_iprop;
				u32_max_qp = pRcParam->st_param_h265_ubr.u32_max_qp;
				u32_min_qp = pRcParam->st_param_h265_ubr.u32_min_qp;
				u32_max_iqp = pRcParam->st_param_h265_ubr.u32_max_iqp;
				u32_min_iqp = pRcParam->st_param_h265_ubr.u32_min_iqp;
				s32_max_re_encode_times =
					pRcParam->st_param_h265_ubr
						.s32_max_re_encode_times;
				b_qp_map_en = pRcParam->st_param_h265_ubr.b_qp_map_en;
				en_qp_map_mode =
					pRcParam->st_param_h265_ubr.en_qp_map_mode;
			} else {
				vc_strcpy(cRcMode, "N/A");
			}

			switch (en_qp_map_mode) {
			case VENC_RC_QPMAP_MODE_MEANQP:
				vc_strcpy(cQpMapMode, "MEANQP");
				break;
			case VENC_RC_QPMAP_MODE_MINQP:
				vc_strcpy(cQpMapMode, "MINQP");
				break;
			case VENC_RC_QPMAP_MODE_MAXQP:
				vc_strcpy(cQpMapMode, "MAXQP");
				break;
			case VENC_RC_QPMAP_MODE_BUTT:
				vc_strcpy(cQpMapMode, "BUTT");
				break;
			default:
				vc_strcpy(cQpMapMode, "N/A");
				break;
			}

			vc_seq_puts(
				m,
				"------BASE PARAMS 1------------------------------------------------------\n");
			vc_seq_printf(
				m,
				"ChnId: %d\t Gop: %u\t StatTm: %u\t ViFr: %u\t TrgFr: %u\t ProType: %s",
				idx, u32_gop, u32_stat_time, u32_src_frame_rate,
				fr32_dst_frame_rate, cCodecType);
			vc_seq_printf(
				m,
				"\t RcMode: %s\t Br(kbps): %u\t FluLev: %d\t IQp: %u\t PQp: %u\t BQp: %u\n",
				cRcMode, u32_bit_rate, 0, u32_i_qp, u32_p_qp, u32BQp);

			vc_seq_puts(
				m,
				"------BASE PARAMS 2------------------------------------------------------\n");
			vc_seq_printf(
				m,
				"ChnId: %d\t MinQp: %u\t MaxQp: %u\t MinIQp: %u\t MaxIQp: %u",
				idx, u32_min_qp, u32_max_qp, u32_min_iqp, u32_max_iqp);
			vc_seq_printf(
				m,
				"\t EnableIdr: %d\t b_qp_map_en: %d\t QpMapMode: %s\n",
				0, b_qp_map_en, cQpMapMode);
			vc_seq_printf(m, "u32_row_qp_delta: %d\t",
				   pRcParam->u32_row_qp_delta);
			vc_seq_printf(
				m,
				"InitialDelay: %d\t VariFpsEn: %d\t ThrdLv: %d\t BgEnhanceEn: %d\t BgDeltaQp: %d\n",
				pRcParam->s32_initial_delay, b_vari_fps_en,
				pRcParam->u32_thrd_lv, pRcParam->b_bg_enhance_en,
				pRcParam->s32_bg_delta_qp);

			vc_seq_puts(
				m,
				"-----GOP MODE ATTR-------------------------------------------------------\n");
			vc_seq_printf(
				m,
				"ChnId: %d\t GopMode: %s\t IpQpDelta: %d\t SPInterval: %u\t SPQpDelta: %d",
				idx, cGopMode, s32_ip_qp_delta, u32SPInterval,
				s32_sp_qpdelta);
			vc_seq_printf(
				m,
				"\t Bfrm_num: %u\t BQpDelta: %d\t BgInterval: %u\t ViQpDelta: %d\n",
				u32_bfrm_num, s32_b_qpdelta, u32_bg_interval,
				s32_vi_qp_delta);

			if (pst_chn_attr->st_rc_attr.en_rc_mode ==
					VENC_RC_MODE_H264CBR ||
				pst_chn_attr->st_rc_attr.en_rc_mode ==
					VENC_RC_MODE_H265CBR) {
				vc_seq_puts(
					m,
					"-----SUPER FRAME PARAM -------------------------------------------\n");
				vc_seq_printf(
					m,
					"ChnId: %d\t FrmMode: %d\t IFrmBitsThr: %d\t PFrmBitsThr: %d\n",
					idx, pst_super_frm_param->super_frm_mode_en,
					pst_super_frm_param->u32_super_ifrm_bits_thr,
					pst_super_frm_param->u32_super_pfrm_bits_thr);

				vc_seq_puts(
					m,
					"-----RUN CBR PARAM -------------------------------------------\n");
				vc_seq_printf(
					m,
					"ChnId: %d\t MinIprop: %u\t MaxIprop: %u\t MaxQp: %u\t MinQp: %u",
					idx, u32_min_iprop, u32_max_iprop, u32_max_qp,
					u32_min_qp);
				vc_seq_printf(
					m,
					"\t MaxIQp: %u\t MinIQp: %u\t MaxReEncTimes: %d\n",
					u32_max_iqp, u32_min_iqp,
					s32_max_re_encode_times);
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
					   VENC_RC_MODE_H264VBR ||
				   pst_chn_attr->st_rc_attr.en_rc_mode ==
					   VENC_RC_MODE_H265VBR) {
				vc_seq_puts(
					m,
					"-----RUN VBR PARAM -------------------------------------------\n");
				vc_seq_printf(
					m,
					"ChnId: %d\t ChgPs: %d\t MinIprop: %u\t MaxIprop: %u\t MaxQp: %u",
					idx, s32_change_pos, u32_min_iprop,
					u32_max_iprop, u32_max_qp);
				vc_seq_printf(
					m,
					"\t MinQp: %u\t MaxIQp: %u\t MinIQp: %u\t MaxReEncTimes: %d\n",
					u32_min_qp, u32_max_iqp, u32_min_iqp,
					s32_max_re_encode_times);
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
					   VENC_RC_MODE_H264AVBR ||
				   pst_chn_attr->st_rc_attr.en_rc_mode ==
					   VENC_RC_MODE_H265AVBR) {
				vc_seq_puts(
					m,
					"-----RUN AVBR PARAM -------------------------------------------\n");
				vc_seq_printf(
					m,
					"ChnId: %d\t ChgPs: %d\t MinIprop: %u\t MaxIprop: %u\t MaxQp: %u",
					idx, s32_change_pos, u32_min_iprop,
					u32_max_iprop, u32_max_qp);
				vc_seq_printf(
					m,
					"\t MinQp: %u\t MaxIQp: %u\t MinIQp: %u\t MaxReEncTimes: %d\n",
					u32_min_qp, u32_max_iqp, u32_min_iqp,
					s32_max_re_encode_times);
				vc_seq_printf(
					m,
					"MinStillPercent: %d\t MaxStillQP: %u\t MinStillPSNR: %u\t MinQpDelta: %u\n",
					s32_min_still_percent, u32_max_still_qp,
					u32_min_still_psnr, u32_min_qp_delta);
				vc_seq_printf(
					m,
					"MotionSensitivity: %u\t AvbrFrmLostOpen: %d\t AvbrFrmGap: %d\t b_qp_map_en: %d\n",
					u32_motion_sensitivity,
					s32_avbr_frm_lost_open, s32_avbr_frm_gap,
					b_qp_map_en);
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
					   VENC_RC_MODE_MJPEGCBR) {
				vc_seq_puts(
					m,
					"-----RUN CBR PARAM -------------------------------------------\n");
				vc_seq_printf(
					m,
					"\t MinQfactor: %u\t MaxQfactor: %u\n",
					u32_min_qfactor, u32_max_qfactor);
			} else if (pst_chn_attr->st_rc_attr.en_rc_mode ==
					   VENC_RC_MODE_MJPEGVBR) {
				vc_seq_puts(
					m,
					"-----RUN VBR PARAM -------------------------------------------\n");
				vc_seq_printf(
					m,
					"\t MinQfactor: %u\t MaxQfactor: %u\n",
					u32_min_qfactor, u32_max_qfactor);
			}
			if (p_enc_ctx->base.ioctl && en_type == PT_H264)
				p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SHOW_REAL_RC_INFO, m);
		}
	}
	return 0;
}

#ifdef ENABLE_DEC
int vdec_proc_show(void *m, void *v)
{
	if (get_ut_version())
		vc_seq_printf(m, "Module: [VDEC] System Build Time [%s]\n", get_ut_version());

	if (vdec_handle != NULL) {
		int idx;
		vdec_mod_param_s *p_vdec_mod_param = &vdec_handle->g_st_mod_param;

		vc_seq_printf(
			m,
			"VdecMaxChnNum: %u\t MiniBufMode: %u\t en_vdec_vb_source: %d\t ParallelMode: %u\n",
			g_max_vdec_chn_num, p_vdec_mod_param->u32_mini_buf_mode,
			p_vdec_mod_param->en_vdec_vb_source,
			p_vdec_mod_param->u32_parallel_mode);

		vc_seq_printf(
			m,
			"MaxPicWidth: %u\t MaxPicHeight: %u\t MaxSliceNum: %u",
			p_vdec_mod_param->st_video_mod_param.u32_max_pic_width,
			p_vdec_mod_param->st_video_mod_param.u32_max_pic_height,
			p_vdec_mod_param->st_video_mod_param.u32_max_slice_num);
		vc_seq_printf(
			m,
			"\t VdhMsgNum: %u\t VdhBinSize: %u\t VdhExtMemLevel: %u",
			p_vdec_mod_param->st_video_mod_param.u32_vdh_msg_num,
			p_vdec_mod_param->st_video_mod_param.u32_vdh_bin_size,
			p_vdec_mod_param->st_video_mod_param.u32_vdh_ext_mem_level);
		vc_seq_printf(m, "\t MaxJpegeWidth: %u\t MaxJpegeHeight: %u",
			   p_vdec_mod_param->st_picture_mod_param.u32_max_pic_width,
			   p_vdec_mod_param->st_picture_mod_param.u32_max_pic_height);
		vc_seq_printf(
			m,
			"\t SupportProgressive: %d\t DynamicAllocate: %d\t CapStrategy: %d\n",
			p_vdec_mod_param->st_picture_mod_param.b_support_progressive,
			p_vdec_mod_param->st_picture_mod_param.b_dynamic_allocate,
			p_vdec_mod_param->st_picture_mod_param.en_cap_strategy);

		for (idx = 0; idx < g_max_vdec_chn_num; idx++) {
			if (vdec_handle &&
				vdec_handle->chn_handle[idx] != NULL) {
				char cCodecType[16] = { '\0' };
				char cDecMode[8] = { '\0' };
				char cOutputOrder[8] = { '\0' };
				char cCompressMode[8] = { '\0' };
				char cPixelFormat[8] = { '\0' };

				vdec_chn_context *p_chn_handle =
					vdec_handle->chn_handle[idx];

				vdec_chn_attr_s *pst_chn_attr =
					&p_chn_handle->chn_attr;
				vdec_chn_param_s *pst_chn_param =
					&p_chn_handle->chn_param;

				video_frame_s *pst_frame =
					&p_chn_handle->st_video_frame_info.video_frame;

				get_codec_type_str(pst_chn_attr->en_type, cCodecType);
				get_pixel_format_str(pst_frame->pixel_format,
						  cPixelFormat);

				switch (pst_chn_param->st_vdec_video_param.en_dec_mode) {
				case VIDEO_DEC_MODE_IP:
					vc_strcpy(cDecMode, "IP");
					break;
				case VIDEO_DEC_MODE_I:
					vc_strcpy(cDecMode, "I");
					break;
				case VIDEO_DEC_MODE_BUTT:
					vc_strcpy(cDecMode, "BUTT");
					break;
				case VIDEO_DEC_MODE_IPB:
				default:
					vc_strcpy(cDecMode, "IPB");
					break;
				}

				switch (pst_chn_param->st_vdec_video_param
						.en_output_order) {
				case VIDEO_OUTPUT_ORDER_DEC:
					vc_strcpy(cOutputOrder, "DEC");
					break;
				case VIDEO_OUTPUT_ORDER_BUTT:
					vc_strcpy(cOutputOrder, "BUTT");
					break;
				case VIDEO_OUTPUT_ORDER_DISP:
				default:
					vc_strcpy(cOutputOrder, "DISP");
					break;
				}

				switch (pst_chn_param->st_vdec_video_param
						.en_compress_mode) {
				case COMPRESS_MODE_TILE:
					vc_strcpy(cCompressMode, "TILE");
					break;
				case COMPRESS_MODE_LINE:
					vc_strcpy(cCompressMode, "LINE");
					break;
				case COMPRESS_MODE_FRAME:
					vc_strcpy(cCompressMode, "FRAME");
					break;
				case COMPRESS_MODE_BUTT:
					vc_strcpy(cCompressMode, "BUTT");
					break;
				case COMPRESS_MODE_NONE:
				default:
					vc_strcpy(cCompressMode, "NONE");
					break;
				}

				vc_seq_puts(
					m,
					"----- CHN COMM ATTR & PARAMS --------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t TYPE: %s\t MaxW: %u\t MaxH: %u\t Width: %u\t Height: %u",
					idx, cCodecType, MAX_DEC_PIC_WIDTH,
					MAX_DEC_PIC_HEIGHT, pst_frame->width,
					pst_frame->height);
				vc_seq_printf(
					m,
					"\t Stride: %u\t PixelFormat: %s\t PTS: %llu\t PA: 0x%llx\n",
					pst_frame->stride[0], cPixelFormat,
					pst_frame->pts,
					pst_frame->phyaddr[0]);

				get_pixel_format_str(pst_chn_param->en_pixel_format,
						  cPixelFormat);
				vc_seq_printf(
					m,
					"StrInputMode: %s\t StrBufSize: %u\t FrmBufSize: %u\t ParamPixelFormat %s",
					"FRAME/NOBLOCK",
					pst_chn_attr->u32StreamBufSize,
					pst_chn_attr->u32_frame_buf_size,
					cPixelFormat);
				vc_seq_printf(
					m,
					"\t FrmBufCnt: %u\t TmvBufSize: %u\n",
					pst_chn_attr->u32_frame_buf_cnt,
					pst_chn_attr->st_vdec_video_attr
						.u32_tmv_buf_size);

				vc_seq_printf(
					m,
					"ID: %d\t DispNum: %d\t DispMode: %s\t SetUserPic: %s\t EnUserPic: %s",
					idx, 2, "PLAYBACK", "N", "N");
				vc_seq_printf(
					m,
					"\t Rotation: %u\t PicPoolId: %d\t TmvPoolId: %d\t STATE: %s\n",
					0, -1, -1, "START");

				vc_seq_puts(
					m,
					"----- CHN VIDEO ATTR & PARAMS -------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t VfmwID: %d\t RefNum: %u\t TemporalMvp: %s\t ErrThr: %d",
					idx,
					pst_chn_attr->en_type == PT_H265 ? 0 : 1,
					pst_chn_attr->st_vdec_video_attr
						.u32_ref_frame_num,
					pst_chn_attr->st_vdec_video_attr
							.b_temporal_mvp_enable ?
							  "Y" :
							  "N",
					pst_chn_param->st_vdec_video_param
						.s32_err_threshold);
				vc_seq_printf(
					m,
					"\t DecMode: %s\t OutPutOrder: %s\t Compress: %s\t VideoFormat: %d",
					cDecMode, cOutputOrder, cCompressMode,
					pst_chn_param->st_vdec_video_param
						.en_video_format);
				vc_seq_printf(
					m,
					"\t MaxVPS: %u\t MaxSPS: %u\t MaxPPS: %u\t MaxSlice: %u\n",
					0, 0, 0,
					p_vdec_mod_param->st_video_mod_param
						.u32_max_slice_num);

				vc_seq_puts(
					m,
					"----- CHN PICTURE ATTR & PARAMS---------------------------------\n");
				vc_seq_printf(m, "ID: %d\t Alpha: %u\n", idx,
					   pst_chn_param->st_vdec_picture_param
						   .u32_alpha);

				vc_seq_puts(
					m,
					"-----VDEC CHN PERFORMANCE------------------------------------------------\n");
				vc_seq_printf(
					m,
					"ID: %d\t No.SendStreamPerSec: %u\t No.DecFramePerSec: %u\t HwDecTime: %llu us\n\n",
					idx, p_chn_handle->st_fps.in_fps,
					p_chn_handle->st_fps.out_fps,
					p_chn_handle->st_fps.hw_time);
			}
		}
	}
#if 0
	vc_seq_puts(
		m,
		"\n----- Debug Level STATE ----------------------------------------\n");
	vc_seq_printf(
		m,
		"VdecDebugMask: 0x%X\t VdecStartFrmIdx: %u\t VdecEndFrmIdx: %u\t Vdec_dump_path: %s\n",
		t_vdec_debug_config.u32_dbg_mask, t_vdec_debug_config.u32_start_frm_idx,
		t_vdec_debug_config.u32_end_frm_idx, t_vdec_debug_config.c_dump_path);
#endif
	return 0;
}
#endif
