#include <stdio.h>
#include <string.h>
#include "drv_venc.h"
#include "drv_vdec.h"
#include "vc_cfg.h"
#include "osal.h"
#include "venc_cb.h"
#include "hal_lite_mmu.h"
#include "base_cb.h"
#include "base_ctx.h"
#include "vc_uapi.h"
#include "vpu_dev.h"
#include "vc_os_ioctl.h"

#define VC_IOCTL_LOG(fmt, args...)    \
	do {                                      \
		VC_DEV_LOG("%s:%d: " fmt, __func__, __LINE__, ##args);  \
	} while (0)

#ifdef CLIP3
#undef CLIP3
#endif
#define CLIP3(min, max, x) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))

struct drv_vc_chn_info {
	int channel_index;
	int is_encode;
	int is_jpeg;
	unsigned int ref_cnt;
	int is_channel_exist;
	int chn_fifo_len;
};

typedef struct _venc_stream_ex_s {
	venc_stream_s *pst_stream;
	int s32_milli_sec;
} venc_stream_ex_s;

typedef struct _venc_user_data_s {
	unsigned char *pu8_data;
	unsigned int u32_len;
} venc_user_data_s;

typedef struct _video_frame_info_ex_s {
	video_frame_info_s *pst_frame;
	int s32_milli_sec;
} video_frame_info_ex_s;

typedef struct _user_frame_info_ex_s {
	user_frame_info_s *pst_user_frame;
	int s32_milli_sec;
} user_frame_info_ex_s;

typedef struct _vdec_stream_ex_s {
	vdec_stream_s *pst_stream;
	int s32_milli_sec;
} vdec_stream_ex_s;

uint32_t g_max_venc_chn_num = VENC_MAX_CHN_NUM;
struct drv_vc_chn_info venc_chn_info[VENC_MAX_CHN_NUM] = {0};
struct drv_vc_chn_info vdec_chn_info[VDEC_MAX_CHN_NUM] = {0};
static uint32_t g_venc_chn_bit_map;
static uint8_t  g_jpeg_enc_chn_bit_map[JPEG_MAX_CHN_NUM] = {0};
static uint32_t jpeg_chn_start = 64;
osal_semaphore g_venc_sem_arry[VENC_MAX_CHN_NUM];


static uint32_t g_vdec_chn_bit_map;
static uint8_t  g_jpeg_dec_chn_bit_map[JPEG_MAX_CHN_NUM] = {0};
osal_semaphore g_vdec_sem_arry[VDEC_MAX_CHN_NUM];
#define VDEC_DATA_FIFO_COUNT 11
uint32_t g_max_vdec_chn_num = VDEC_MAX_CHN_NUM;

#define VENC_DATA_FIFO_COUNT 11


int venc_ioctl(int ve_chn, unsigned int cmd,  void *arg) {
	int ret = 0;
//	unsigned long   flags;

	struct drv_vc_chn_info *p_chn_info = NULL;
	int is_jpeg = 0, i = 0;

	if (ve_chn < 0 || ve_chn > VENC_MAX_CHN_NUM) {
		VC_IOCTL_LOG("invalid channel index %d.\n", ve_chn);
		return 0;
	}
	p_chn_info = &venc_chn_info[ve_chn];

	if (cmd == DRV_VC_VCODEC_SET_CHN) {
		if (ve_chn < 0 || ve_chn > VENC_MAX_CHN_NUM) {
			VC_IOCTL_LOG("invalid channel index %d.\n", ve_chn);
			return -1;
		}
		//spin_lock_irqsave(&vc_spinlock, flags);
		p_chn_info->ref_cnt++;
		p_chn_info->channel_index = ve_chn;
		//spin_unlock_irqrestore(&vc_spinlock, flags);
		return 0;
	} else if (cmd == DRV_VC_VCODEC_GET_CHN) {
		is_jpeg = *(int *)arg;
		//spin_lock_irqsave(&vc_spinlock, flags);
		if (is_jpeg) {
			for (i = jpeg_chn_start; i < JPEG_MAX_CHN_NUM; i++) {
				if (g_jpeg_enc_chn_bit_map[i] == 0) {
					g_jpeg_enc_chn_bit_map[i] = 1;
					venc_chn_info[i].is_jpeg = true;
					//spin_unlock_irqrestore(&vc_spinlock, flags);
					return i;
				}
			}
			//spin_unlock_irqrestore(&vc_spinlock, flags);
			VC_IOCTL_LOG("get chn fd failed, not enough jpeg enc chn\n");
			return -1;
		}

		for (i = 0; i < VC_MAX_CHN_NUM; i++) {
			if (!(g_venc_chn_bit_map & (1 << i))) {
				g_venc_chn_bit_map |= (1 << i);
				venc_chn_info[i].is_jpeg = false;
				//spin_unlock_irqrestore(&vc_spinlock, flags);
				return i;
			}
		}
		//spin_unlock_irqrestore(&vc_spinlock, flags);
		VC_IOCTL_LOG("get chn fd failed, not enough venc chn\n");
		return -1;
	}

	if (cmd == DRV_VC_VENC_GET_STREAM) {
		venc_stream_ex_s *pst_stream_ex = (venc_stream_ex_s *)arg;
		venc_stream_s *pst_stream = pst_stream_ex->pst_stream;
		venc_pack_s *p_caller_pack;

		if (!pst_stream)
			return DRV_ERR_VENC_NULL_PTR;

		/*
		 * Same pack-array ownership contract as platform/linux/vc_drv.c:
		 * drv_venc_get_stream() always allocates its own pst_pack and
		 * overwrites whatever the caller passed in.  Without an ioctl
		 * copy boundary that silently orphaned a caller-provisioned
		 * array (MPI style: malloc(u32CurPacks) before GetStream, free
		 * after ReleaseStream) -> one leaked pack array per frame.
		 * Keep the caller's pointer aside; on success copy the packs
		 * out into it and free the driver's array.  A NULL caller
		 * pointer keeps the old behaviour (caller adopts the driver's
		 * array and frees it after ReleaseStream).
		 */
		p_caller_pack = pst_stream->pst_pack;
		pst_stream->pst_pack = NULL;

		ret = drv_venc_get_stream(ve_chn, pst_stream, pst_stream_ex->s32_milli_sec);
		if (ret != 0) {
			/* every error path in drv_venc_get_stream() has freed its own pst_pack */
			printf("drv_venc_get_stream with %d\n", ret);
			pst_stream->pst_pack = p_caller_pack;
			return ret;
		}

		if (pst_stream->u32_pack_count > MAX_NUM_PACKS ||
		    (pst_stream->u32_pack_count != 0 && !pst_stream->pst_pack)) {
			printf("drv_venc_get_stream returned invalid packs cnt:%u\n",
			       pst_stream->u32_pack_count);
			drv_venc_release_stream(ve_chn, pst_stream);
			osal_vfree(pst_stream->pst_pack);
			pst_stream->pst_pack = p_caller_pack;
			return DRV_ERR_VENC_ILLEGAL_PARAM;
		}

		if (p_caller_pack) {
			if (pst_stream->pst_pack) {
				memcpy(p_caller_pack, pst_stream->pst_pack,
				       sizeof(venc_pack_s) * pst_stream->u32_pack_count);
				osal_vfree(pst_stream->pst_pack);
			}
			pst_stream->pst_pack = p_caller_pack;
		}
		return 0;
	}

	if (cmd == DRV_VC_VENC_START_RECV_FRAME)
		VC_IOCTL_LOG("START_RECV sem wait chn=%d\n", ve_chn);
	if (osal_sem_down_interruptible(&g_venc_sem_arry[ve_chn])) {
		VC_IOCTL_LOG("can't get sem \n");
		return ret;
	}
	if (cmd == DRV_VC_VENC_START_RECV_FRAME)
		VC_IOCTL_LOG("START_RECV sem acquired chn=%d\n", ve_chn);
	switch (cmd) {
	case DRV_VC_VENC_CREATE_CHN: {
		venc_chn_attr_s *pst_chn_attr = (venc_chn_attr_s *)arg;

		ret = drv_venc_create_chn(ve_chn, pst_chn_attr);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_create_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = true;

		p_chn_info->chn_fifo_len = CLIP3(VENC_DATA_FIFO_COUNT, 128,
			pst_chn_attr->st_venc_attr.es_buf_queue_depth);
	} break;
	case DRV_VC_VENC_DESTROY_CHN: {
		ret = drv_venc_stop_recvframe(ve_chn);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_stop_recvframe with %d\n", ret);
		ret = drv_venc_destroy_chn(ve_chn);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_destroy_chn with %d\n", ret);
		else {
			if (p_chn_info)
				p_chn_info->is_channel_exist = false;
		}
	} break;
	case DRV_VC_VENC_RESET_CHN: {
		ret = drv_venc_reset_chn(ve_chn);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_reset_chn with %d\n", ret);
	} break;
	case DRV_VC_VENC_START_RECV_FRAME: {
		venc_recv_pic_param_s *pst_recv_param = (venc_recv_pic_param_s *)arg;

		VC_IOCTL_LOG("START_RECV driver call begin chn=%d frames=%d\n",
			ve_chn, pst_recv_param->s32_recv_pic_num);
		ret = drv_venc_start_recvframe(ve_chn, pst_recv_param);
		VC_IOCTL_LOG("START_RECV driver call done chn=%d ret=%d\n", ve_chn, ret);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_start_recvframe with %d chn_fifo_len %d\n", ret, p_chn_info->chn_fifo_len);
	} break;
	case DRV_VC_VENC_STOP_RECV_FRAME: {
		ret = drv_venc_stop_recvframe(ve_chn);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_stop_recvframe with %d\n", ret);
	} break;
	case DRV_VC_VENC_QUERY_STATUS: {
		venc_chn_status_s *pst_status = (venc_chn_status_s *)arg;

		ret = drv_venc_query_status(ve_chn, pst_status);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_query_status with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_CHN_ATTR: {
		venc_chn_attr_s *pst_chn_attr = (venc_chn_attr_s *)arg;

		ret = drv_venc_set_chn_attr(ve_chn, pst_chn_attr);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_chn_attr with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_CHN_ATTR: {
		venc_chn_attr_s *pst_chn_attr = (venc_chn_attr_s *)arg;

		ret = drv_venc_get_chn_attr(ve_chn, pst_chn_attr);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_chn_attr with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_RELEASE_STREAM: {
		venc_stream_s *pst_stream = (venc_stream_s *)arg;

		ret = drv_venc_release_stream(ve_chn, pst_stream);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_release_stream with %d\n", ret);
	} break;
	case DRV_VC_VENC_INSERT_USERDATA: {
		venc_user_data_s *pst_user_data = (venc_user_data_s *)arg;

		ret = drv_venc_insert_userdata(ve_chn, pst_user_data->pu8_data,
						 pst_user_data->u32_len);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_insert_userdata with %d\n", ret);
	} break;
	case DRV_VC_VENC_SEND_FRAME: {
		video_frame_info_ex_s *pst_frm_ex = (video_frame_info_ex_s *)arg;

		ret = drv_venc_send_frame(ve_chn, pst_frm_ex->pst_frame,
				pst_frm_ex->s32_milli_sec);
	} break;
	case DRV_VC_VENC_SEND_FRAMEEX: {
		user_frame_info_ex_s *pst_user_frm_ex = (user_frame_info_ex_s *)arg;
		ret = drv_venc_send_frame_ex(ve_chn, pst_user_frm_ex->pst_user_frame,
						  pst_user_frm_ex->s32_milli_sec);

	} break;
	case DRV_VC_VENC_REQUEST_IDR: {
		unsigned char req_idr = *(unsigned char *)arg;

		ret = drv_venc_request_idr(ve_chn, req_idr);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_request_idr with %d\n", ret);
	} break;
	case DRV_VC_VENC_ENABLE_IDR:{
		unsigned char idr_enable = *(unsigned char *)arg;

		ret = drv_venc_enable_idr(ve_chn, idr_enable);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_enable_idr with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_ROI_ATTR: {
		venc_roi_attr_s *pst_roi_attr = (venc_roi_attr_s *)arg;

		ret = drv_venc_set_roi_attr(ve_chn, pst_roi_attr);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_roi_attr with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_ROI_ATTR: {
		venc_roi_attr_s *pst_roi_attr = (venc_roi_attr_s *)arg;

		ret = drv_venc_get_roi_attr(ve_chn, pst_roi_attr->u32_index,
						 pst_roi_attr);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_roi_attr with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H264_TRANS: {
		venc_h264_trans_s *pst_h264_trans = (venc_h264_trans_s *)arg;

		ret = drv_venc_set_h264_trans(ve_chn, pst_h264_trans);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h264_trans with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_TRANS: {
		venc_h264_trans_s *pst_h264_trans = (venc_h264_trans_s *)arg;

		ret = drv_venc_get_h264_trans(ve_chn, pst_h264_trans);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h264_trans with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H265_PRED_UNIT: {
		venc_h265_pu_s *pst_h265_pred_unit = (venc_h265_pu_s *)arg;

		ret = drv_venc_set_h265_predunit(ve_chn, pst_h265_pred_unit);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h265_predunit with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_PRED_UNIT: {
		venc_h265_pu_s *pst_h265_pred_unit = (venc_h265_pu_s *)arg;

		ret = drv_venc_get_h265_predunit(ve_chn, pst_h265_pred_unit);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h265_predunit with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H264_ENTROPY: {
		venc_h264_entropy_s *pst_h264_entropy = (venc_h264_entropy_s *)arg;

		ret = drv_venc_set_h264_entropy(ve_chn, pst_h264_entropy);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h264_entropy with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_ENTROPY: {
		venc_h264_entropy_s *pst_h264_entropy = (venc_h264_entropy_s *)arg;

		ret = drv_venc_get_h264_entropy(ve_chn, pst_h264_entropy);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h264_entropy with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H264_VUI: {
		venc_h264_vui_s *pst_h264_vui = (venc_h264_vui_s *)arg;

		ret = drv_venc_set_h264_vui(ve_chn, pst_h264_vui);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h264_vui with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_VUI: {
		venc_h264_vui_s *pst_h264_vui = (venc_h264_vui_s *)arg;

		ret = drv_venc_get_h264_vui(ve_chn, pst_h264_vui);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h264_vui with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H265_VUI: {
		venc_h265_vui_s *pst_h265_vui = (venc_h265_vui_s *)arg;

		ret = drv_venc_set_h265_vui(ve_chn, pst_h265_vui);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h265_vui with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_VUI: {
		venc_h265_vui_s *pst_h265_vui = (venc_h265_vui_s *)arg;

		ret = drv_venc_get_h265_vui(ve_chn, pst_h265_vui);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h265_vui with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_JPEG_PARAM: {
		venc_jpeg_param_s *pst_jpeg_param = (venc_jpeg_param_s *)arg;

		ret = drv_venc_set_jpeg_param(ve_chn, pst_jpeg_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_jpeg_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_JPEG_PARAM: {
		venc_jpeg_param_s *pst_jpeg_param = (venc_jpeg_param_s *)arg;

		ret = drv_venc_get_jpeg_param(ve_chn, pst_jpeg_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_jpeg_param with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_MJPEG_PARAM: {
		venc_mjpeg_param_s *pst_mjpeg_param = (venc_mjpeg_param_s *)arg;

		ret = drv_venc_set_mjpeg_param(ve_chn, pst_mjpeg_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_set_mjpeg_param with:%d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_GET_MJPEG_PARAM: {
		venc_mjpeg_param_s *pst_mjpeg_param = (venc_mjpeg_param_s *)arg;

		ret = drv_venc_get_mjpeg_param(ve_chn, pst_mjpeg_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_mjpeg_param with:%d\n", ret);
			break;
		}

	} break;
	case DRV_VC_VENC_GET_RC_PARAM: {
		venc_rc_param_s *pst_rc_param = (venc_rc_param_s *)arg;

		ret = drv_venc_get_rc_param(ve_chn, pst_rc_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_rc_param with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_RC_PARAM: {
		venc_rc_param_s *pst_rc_param = (venc_rc_param_s *)arg;

		ret = drv_venc_set_rc_param(ve_chn, pst_rc_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_rc_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_REF_PARAM: {
		venc_ref_param_s *pst_ref_param = (venc_ref_param_s *)arg;

		ret = drv_venc_set_ref_param(ve_chn, pst_ref_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_ref_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_REF_PARAM: {
		venc_ref_param_s *pst_ref_param = (venc_ref_param_s *)arg;

		ret = drv_venc_get_ref_param(ve_chn, pst_ref_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_ref_param with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H265_TRANS: {
		venc_h265_trans_s *pst_h265_trans = (venc_h265_trans_s *)arg;

		ret = drv_venc_set_h265_trans(ve_chn, pst_h265_trans);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h265_trans with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_TRANS: {
		venc_h265_trans_s *pst_h265_trans = (venc_h265_trans_s *)arg;

		ret = drv_venc_get_h265_trans(ve_chn, pst_h265_trans);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h265_trans with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_FRAMELOST_STRATEGY: {
		venc_framelost_s *pst_frm_lost_param = (venc_framelost_s *)arg;

		ret = drv_venc_set_framelost_strategy(ve_chn, pst_frm_lost_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_set_framelost_strategy with %d\n",
				   ret);
		}
	} break;
	case DRV_VC_VENC_GET_FRAMELOST_STRATEGY: {
		venc_framelost_s *pst_frm_lost_param = (venc_framelost_s *)arg;

		ret = drv_venc_get_framelost_strategy(ve_chn, pst_frm_lost_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_framelost_strategy with %d\n",
				   ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_SUPERFRAME_STRATEGY: {
		venc_superframe_cfg_s *pst_super_frm_param = (venc_superframe_cfg_s *)arg;

		ret =
			drv_venc_set_superframe_strategy(ve_chn, pst_super_frm_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_set_superframe_strategy with %d\n",
				   ret);
		}
	} break;
	case DRV_VC_VENC_GET_SUPERFRAME_STRATEGY: {
		venc_superframe_cfg_s *pst_super_frm_param = (venc_superframe_cfg_s *)arg;

		ret =
			drv_venc_get_superframe_strategy(ve_chn, pst_super_frm_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_superframe_strategy with %d\n",
				   ret);
			break;
		}

	} break;
	case DRV_VC_VENC_SET_CHN_PARAM: {
		venc_chn_param_s *pst_chn_param = (venc_chn_param_s *)arg;

		ret = drv_venc_set_chn_param(ve_chn, pst_chn_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_chn_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_CHN_PARAM: {
		venc_chn_param_s *pst_chn_param = (venc_chn_param_s *)arg;

		ret = drv_venc_get_chn_param(ve_chn, pst_chn_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_chn_param with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_MOD_PARAM: {
		venc_param_mod_s *pst_mod_param = (venc_param_mod_s *)arg;

		ret = drv_venc_set_modparam(pst_mod_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_modparam with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_MOD_PARAM: {
		venc_param_mod_s *pst_mod_param = (venc_param_mod_s *)arg;

		ret = drv_venc_get_modparam(pst_mod_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_modparam with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_ATTACH_VBPOOL: {
		venc_chn_pool_s *pst_pool = (venc_chn_pool_s *)arg;

		ret = drv_venc_attach_vbpool(ve_chn, pst_pool);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_attach_vbpool with %d\n", ret);
	} break;
	case DRV_VC_VENC_DETACH_VBPOOL: {
		ret = drv_venc_detach_vbpool(ve_chn);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_detach_vbpool with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_CUPREDICTION: {
		venc_cu_prediction_s *pst_cu_prediction = (venc_cu_prediction_s *)arg;

		ret = drv_venc_set_cu_prediction(ve_chn, pst_cu_prediction);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_cu_prediction with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_CUPREDICTION: {
		venc_cu_prediction_s *pst_cu_prediction = (venc_cu_prediction_s *)arg;

		ret = drv_venc_get_cu_prediction(ve_chn, pst_cu_prediction);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_cu_prediction with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_CALC_FRAME_PARAM: {
		venc_frame_param_s *pst_frame_param = (venc_frame_param_s *)arg;

		ret = drv_venc_calc_frame_param(ve_chn, pst_frame_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_calc_frame_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_FRAME_PARAM: {
		venc_frame_param_s *pst_frame_param = (venc_frame_param_s *)arg;

		ret = drv_venc_set_frame_param(ve_chn, pst_frame_param);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_frame_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_FRAME_PARAM: {
		venc_frame_param_s *pst_frame_param = (venc_frame_param_s *)arg;

		ret = drv_venc_get_frame_param(ve_chn, pst_frame_param);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_frame_param with %d\n", ret);
			break;
		}

	} break;
	case DRV_VC_VENC_SET_H264_SLICE_SPLIT: {
		venc_h264_slice_split_s *pst_h264_split = (venc_h264_slice_split_s *)arg;

		ret = drv_venc_set_h264_slicesplit(ve_chn, pst_h264_split);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h264_slicesplit with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_SLICE_SPLIT: {
		venc_h264_slice_split_s *pst_h264_split = (venc_h264_slice_split_s *)arg;
		ret = drv_venc_get_h264_slicesplit(ve_chn, pst_h264_split);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h264_slicesplit with %d\n", ret);
			break;
		}

	} break;
	case DRV_VC_VENC_SET_H265_SLICE_SPLIT: {
		venc_h265_slice_split_s *pst_h265_split = (venc_h265_slice_split_s *)arg;

		ret = drv_venc_set_h265_slicesplit(ve_chn, pst_h265_split);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h265_slicesplit with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_SLICE_SPLIT: {
		venc_h265_slice_split_s *pst_h265_split = (venc_h265_slice_split_s *)arg;

		ret = drv_venc_get_h265_slicesplit(ve_chn, pst_h265_split);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h265_slicesplit with %d\n", ret);
			break;
		}

	} break;
	case DRV_VC_VENC_SET_H264_DBLK: {
		venc_h264_dblk_s *pst_h264_dblk = (venc_h264_dblk_s *)arg;

		ret = drv_venc_set_h264_dblk(ve_chn, pst_h264_dblk);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h264_dblk with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_DBLK: {
		venc_h264_dblk_s *pst_h264_dblk = (venc_h264_dblk_s *)arg;

		ret = drv_venc_get_h264_dblk(ve_chn, pst_h264_dblk);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h264_dblk with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H265_DBLK: {
		venc_h265_dblk_s *pst_h265_dblk = (venc_h265_dblk_s *)arg;

		ret = drv_venc_set_h265_dblk(ve_chn, pst_h265_dblk);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h265_dblk with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_DBLK: {
		venc_h265_dblk_s *pst_h265_dblk = (venc_h265_dblk_s *)arg;

		ret = drv_venc_get_h265_dblk(ve_chn, pst_h265_dblk);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h265_dblk with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_H264_INTRA_PRED: {
		venc_h264_intra_pred_s *pst_h264_intra_pred =  (venc_h264_intra_pred_s *)arg;

		ret = drv_venc_set_h264_intrapred(ve_chn, pst_h264_intra_pred);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_set_h264_intrapred with %d\n", ret);
			break;
		}
	} break;

	case DRV_VC_VENC_GET_H264_INTRA_PRED: {
		venc_h264_intra_pred_s *pst_h264_intra_pred =  (venc_h264_intra_pred_s *)arg;

		ret = drv_venc_get_h264_intrapred(ve_chn, pst_h264_intra_pred);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h264_intrapred with %d\n", ret);
			break;
		}
	} break;

	case DRV_VC_VENC_SET_H265_SAO: {
		venc_h265_sao_s *pstH265Sao = (venc_h265_sao_s *)arg;

		ret = drv_venc_set_h265_sao(ve_chn, pstH265Sao);
		if (ret != 0)
			VC_IOCTL_LOG("drv_venc_set_h265_sao with %d\n", ret);

	} break;
	case DRV_VC_VENC_GET_H265_SAO: {
		venc_h265_sao_s *pstH265Sao = (venc_h265_sao_s *)arg;

		ret = drv_venc_get_h265_sao(ve_chn, pstH265Sao);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_venc_get_h265_sao with %d\n", ret);
			break;
		}

	} break;
	case DRV_VC_VENC_ENABLE_SVC: {
		unsigned char enable_svc = *(unsigned char *)arg;

		ret = drv_venc_enable_svc(ve_chn, enable_svc);
		if (ret != 0) {
			VC_IOCTL_LOG("DRV_VC_VENC_ENABLE_SVC with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_SVC_PARAM: {
		venc_svc_param_s *pst_svc_param = (venc_svc_param_s *)arg;

		ret = drv_venc_set_svc_param(ve_chn, pst_svc_param);
		if (ret != 0) {
			VC_IOCTL_LOG("DRV_VC_VENC_SET_SVC_PARAM with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_GET_SVC_PARAM: {
		venc_svc_param_s *pst_svc_param = (venc_svc_param_s *)arg;

		ret = drv_venc_get_svc_param(ve_chn, pst_svc_param);

		if (ret != 0) {
			VC_IOCTL_LOG("DRV_VC_VENC_GET_SVC_PARAM with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_DEBREATH_EFFECT: {
		venc_debreatheffect_s *pst_debreath_effect = (venc_debreatheffect_s *)arg;

		ret = drv_venc_set_debreatheffect(ve_chn, pst_debreath_effect);
		if (ret != 0) {
			VC_IOCTL_LOG("DRV_VC_VENC_SET_DEBREATH_EFFECT with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_GET_DEBREATH_EFFECT: {
		venc_debreatheffect_s *pst_debreath_effect = (venc_debreatheffect_s *)arg;

		ret = drv_venc_get_debreatheffect(ve_chn, pst_debreath_effect);
		if (ret != 0) {
			VC_IOCTL_LOG("DRV_VC_VENC_GET_DEBREATH_EFFECT with %d\n", ret);
			break;
		}
	} break;
	default: {
		VC_IOCTL_LOG("venc un-handle cmd id: %x\n", cmd);
	} break;
	}
	osal_sem_up(&g_venc_sem_arry[ve_chn]);
	return ret;
}

int venc_ioctl_set_data_fifo_len(int ve_chn, unsigned int len)
{
	struct drv_vc_chn_info *p_chn_info = &venc_chn_info[ve_chn];

	p_chn_info->chn_fifo_len = len;
	return 0;
}

int venc_ioctl_get_data_fifo_len(int ve_chn, unsigned int *p_len)
{
	struct drv_vc_chn_info *p_chn_info = &venc_chn_info[ve_chn];

	*p_len = p_chn_info->chn_fifo_len;
	return 0;
}

int venc_ioctl_get_data_fifo_addr(int ve_chn, unsigned long long *p_phy_addr)
{
	return -1;
}


int vdec_ioctl_get_data_fifo_addr(int vd_chn, unsigned long long *p_phy_addr)
{
	return -1;
}


int vdec_ioctl(int vd_chn, unsigned int cmd,  void *arg){
	int ret = 0;
	//	unsigned long   flags;
	struct drv_vc_chn_info *p_chn_info = NULL;
	int is_jpeg = 0, i = 0;

	if (vd_chn < 0 || vd_chn > VDEC_MAX_CHN_NUM) {
		VC_IOCTL_LOG("invalid channel index %d.\n", vd_chn);
		return 0;
	}
	p_chn_info = &vdec_chn_info[vd_chn];

	if (cmd == DRV_VC_VCODEC_SET_CHN) {
		if (vd_chn < 0 || vd_chn > VENC_MAX_CHN_NUM) {
			VC_IOCTL_LOG("invalid channel index %d.\n", vd_chn);
			return -1;
		}
		//spin_lock_irqsave(&vc_spinlock, flags);
		p_chn_info->ref_cnt++;
		p_chn_info->channel_index = vd_chn;
		//spin_unlock_irqrestore(&vc_spinlock, flags);
		return 0;
	} else if (cmd == DRV_VC_VCODEC_GET_CHN) {
		is_jpeg = *(int *)arg;
		//spin_lock_irqsave(&vc_spinlock, flags);
		if (is_jpeg) {
			for (i = jpeg_chn_start; i < JPEG_MAX_CHN_NUM; i++) {
				if (g_jpeg_dec_chn_bit_map[i] == 0) {
					g_jpeg_dec_chn_bit_map[i] = 1;
					vdec_chn_info[i].is_jpeg = true;
					//spin_unlock_irqrestore(&vc_spinlock, flags);
					return i;
				}
			}
			//spin_unlock_irqrestore(&vc_spinlock, flags);
			VC_IOCTL_LOG("get chn fd failed, not enough jpeg dec chn\n");
			return -1;
		}

		for (i = 0; i < VC_MAX_CHN_NUM; i++) {
			if (!(g_vdec_chn_bit_map & (1 << i))) {
				g_vdec_chn_bit_map |= (1 << i);
				vdec_chn_info[i].is_jpeg = false;
				//spin_unlock_irqrestore(&vc_spinlock, flags);
				return i;
			}
		}
		//spin_unlock_irqrestore(&vc_spinlock, flags);
		VC_IOCTL_LOG("get chn fd failed, not enough venc chn\n");
		return -1;
	}
	if (osal_sem_down_interruptible(&g_vdec_sem_arry[vd_chn])) {
		VC_IOCTL_LOG("can't get sem \n");
		return ret;
	}
	switch (cmd) {
	case DRV_VC_VDEC_CREATE_CHN: {
		vdec_chn_attr_s *pst_chn_attr = (vdec_chn_attr_s *)arg;
		ret = drv_vdec_create_chn(vd_chn, pst_chn_attr);
		if (ret != 0)
			VC_IOCTL_LOG("drv_vdec_create_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = true;
		p_chn_info->chn_fifo_len = VDEC_DATA_FIFO_COUNT;
	} break;
	case DRV_VC_VDEC_DESTROY_CHN: {
		ret = drv_vdec_destroy_chn(vd_chn);
		if (ret != 0)
			VC_IOCTL_LOG("drv_vdec_destroy_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = false;
	} break;
	case DRV_VC_VDEC_GET_CHN_ATTR: {
		vdec_chn_attr_s *pst_chn_attr = (vdec_chn_attr_s *)arg;
		ret = drv_vdec_get_chn_attr(vd_chn, pst_chn_attr);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_get_chn_attr with %d\n", ret);
		}
	} break;
	case DRV_VC_VDEC_SET_CHN_ATTR: {
		vdec_chn_attr_s *pst_chn_attr = (vdec_chn_attr_s *)arg;
		ret = drv_vdec_set_chn_attr(vd_chn, pst_chn_attr);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_set_chn_attr with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_START_RECV_STREAM: {
		ret = drv_vdec_start_recv_stream(vd_chn);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_vdec_start_recv_stream with %d\n", ret);
		}
	} break;
	case DRV_VC_VDEC_STOP_RECV_STREAM: {
		ret = drv_vdec_stop_recv_stream(vd_chn);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_vdec_stop_recv_stream with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_QUERY_STATUS: {
		vdec_chn_status_s *st_status = (vdec_chn_status_s *)arg;
		ret = drv_vdec_query_status(vd_chn, st_status);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_query_status with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_RESET_CHN: {
		ret = drv_vdec_reset_chn(vd_chn);
		if (ret != 0) {
			VC_IOCTL_LOG("drv_vdec_reset_chn with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_SET_CHN_PARAM: {
		vdec_chn_param_s *st_chn_param = (vdec_chn_param_s *)arg;
		ret = drv_vdec_set_chn_param(vd_chn, st_chn_param);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_set_chn_param with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_GET_CHN_PARAM: {
		vdec_chn_param_s *st_chn_param = (vdec_chn_param_s *)arg;
		ret = drv_vdec_get_chn_param(vd_chn, st_chn_param);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_get_chn_param with %d\n", ret);
		}


	} break;
	case DRV_VC_VDEC_SEND_STREAM: {
		vdec_stream_ex_s *pst_stream_ex = (vdec_stream_ex_s *)arg;
		ret = drv_vdec_send_stream(vd_chn, pst_stream_ex->pst_stream,
								pst_stream_ex->s32_milli_sec);
		if(ret != 0 && ret != DRV_ERR_VDEC_BUF_FULL){
			VC_IOCTL_LOG("drv_vdec_send_stream with %d\n", ret);
		}

	} break;
	/*
		actually get_frame msg will not trigger
	*/
	case DRV_VC_VDEC_GET_FRAME: {
		video_frame_info_ex_s *pst_frm_ex = (video_frame_info_ex_s *)arg;
		ret = drv_vdec_get_frame(vd_chn, pst_frm_ex->pst_frame,
							pst_frm_ex->s32_milli_sec);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_get_frame with %d\n", ret);
		}
	} break;
	case DRV_VC_VDEC_RELEASE_FRAME: {
		video_frame_info_s *pst_frm = (video_frame_info_s *)arg;
		ret = drv_vdec_release_frame(vd_chn, pst_frm);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_release_frame with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_ATTACH_VBPOOL: {
		vdec_chn_pool_s *pst_pool = (vdec_chn_pool_s *)arg;
		ret = drv_vdec_attach_vbpool(vd_chn, pst_pool);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_attach_vbpool with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_DETACH_VBPOOL: {
		ret = drv_vdec_detach_vbpool(vd_chn);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_detach_vbpool with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_SET_MOD_PARAM: {
		vdec_mod_param_s *pst_mod_param = (vdec_mod_param_s *)arg;
		ret = drv_vdec_set_mod_param(pst_mod_param);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_set_mod_param with %d\n", ret);
		}

	} break;
	case DRV_VC_VDEC_GET_MOD_PARAM: {
		vdec_mod_param_s *pst_mod_param = (vdec_mod_param_s *)arg;
		ret = drv_vdec_get_mod_param(pst_mod_param);
		if(ret != 0){
			VC_IOCTL_LOG("drv_vdec_get_mod_param with %d\n", ret);
		}

	} break;
	default: {
		VC_IOCTL_LOG("vdec un-handle cmd id: %x\n", cmd);
	} break;
	}
	osal_sem_up(&g_vdec_sem_arry[vd_chn]);
	return ret;
}
