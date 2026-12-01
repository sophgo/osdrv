#include "osal_types.h"
#include "osal.h"
#include "venc.h"
#include "enc_ctx.h"
#include "drv_venc.h"
#include "enc_interface.h"
#include "datastructure.h"
#include "vi_cb.h"

#include "coda9_enc_adapter.h"

#define JPEG_STREAM_CNT (2)

static const struct venc_dev_api *h26x_enc_apis[] = {
	&coda9_enc_api,
	&enc_api,
};

static int enc_getdev_api(venc_enc_ctx *p_enc_ctx, enum ENC_DEV_TYPE dev_type)
{
	int ret = 0;
	unsigned int i;
	const struct venc_dev_api **apis = h26x_enc_apis;
	unsigned int api_cnt = ARRAY_SIZE(h26x_enc_apis);

	for (i = 0; i < api_cnt; i++) {
		const struct venc_dev_api *api = apis[i];

		if (api->dev_type == dev_type) {
			p_enc_ctx->api = api;
			return ret;
		}
	}
	return DRV_ERR_VENC_ILLEGAL_PARAM;
}

static void _set_src_info(drv_frame_buf_s *psi, venc_enc_ctx *p_enc_ctx,
				const video_frame_info_s *pst_frame)
{
	venc_enc_ctx_base *pvecb = &p_enc_ctx->base;
	const video_frame_s *pst_vframe;

	pst_vframe = &pst_frame->video_frame;

	psi->stride_y = pst_vframe->stride[0];
	psi->stride_c = pst_vframe->stride[1];
	psi->vb_y.phys_addr =
		pst_vframe->phyaddr[0] + psi->stride_y * pvecb->y + pvecb->x;

	switch (pst_vframe->pixel_format) {
	case PIXEL_FORMAT_YUV_PLANAR_422:
		psi->format = JPEG_FORMAT_422;
		psi->packed_format = PACKED_FORMAT_NONE;
		psi->chroma_interleave = JPEG_CBCR_SEPARATED;
		psi->vb_cb.phys_addr = pst_vframe->phyaddr[1] +
						psi->stride_c * pvecb->y + pvecb->x / 2;
		psi->vb_cr.phys_addr = pst_vframe->phyaddr[2] +
						psi->stride_c * pvecb->y + pvecb->x / 2;
		break;
	case PIXEL_FORMAT_NV16:
	case PIXEL_FORMAT_NV61:
		psi->format = JPEG_FORMAT_422;
		psi->packed_format = PACKED_FORMAT_NONE;
		psi->chroma_interleave = JPEG_CBCR_INTERLEAVE;
		psi->vb_cb.phys_addr = pst_vframe->phyaddr[1] +
						psi->stride_c * pvecb->y + pvecb->x / 2;
		psi->vb_cr.phys_addr = pst_vframe->phyaddr[2] +
						psi->stride_c * pvecb->y + pvecb->x / 2;
		break;
	case PIXEL_FORMAT_YUYV:
		psi->format = JPEG_FORMAT_422;
		psi->packed_format = PACKED_FORMAT_422_YUYV;
		psi->chroma_interleave = JPEG_CBCR_INTERLEAVE;
		psi->vb_cb.phys_addr = 0;
		psi->vb_cr.phys_addr = 0;
		break;
	case PIXEL_FORMAT_UYVY:
		psi->format = JPEG_FORMAT_422;
		psi->packed_format = PACKED_FORMAT_422_UYVY;
		psi->chroma_interleave = JPEG_CBCR_INTERLEAVE;
		psi->vb_cb.phys_addr = 0;
		psi->vb_cr.phys_addr = 0;
		break;
	case PIXEL_FORMAT_YVYU:
		psi->format = JPEG_FORMAT_422;
		psi->packed_format = PACKED_FORMAT_422_YVYU;
		psi->chroma_interleave = JPEG_CBCR_INTERLEAVE;
		psi->vb_cb.phys_addr = 0;
		psi->vb_cr.phys_addr = 0;
		break;
	case PIXEL_FORMAT_VYUY:
		psi->format = JPEG_FORMAT_422;
		psi->packed_format = PACKED_FORMAT_422_VYUY;
		psi->chroma_interleave = JPEG_CBCR_INTERLEAVE;
		psi->vb_cb.phys_addr = 0;
		psi->vb_cr.phys_addr = 0;
		break;
	case PIXEL_FORMAT_NV12:
	case PIXEL_FORMAT_NV21:
		psi->format = JPEG_FORMAT_420;
		psi->packed_format = PACKED_FORMAT_NONE;
		psi->chroma_interleave =
			(pst_vframe->pixel_format == PIXEL_FORMAT_NV12) ?
						JPEG_CBCR_INTERLEAVE :
						JPEG_CRCB_INTERLEAVE;
		psi->vb_cb.phys_addr = pst_vframe->phyaddr[1] +
						psi->stride_c * pvecb->y / 2 + pvecb->x;
		psi->vb_cr.phys_addr = 0;
		break;
	case PIXEL_FORMAT_YUV_PLANAR_444:
		psi->format = JPEG_FORMAT_444;
		psi->packed_format = PACKED_FORMAT_NONE;
		psi->chroma_interleave = JPEG_CBCR_SEPARATED;
		psi->vb_cb.phys_addr = pst_vframe->phyaddr[1] +
						psi->stride_c * pvecb->y + pvecb->x;
		psi->vb_cr.phys_addr = pst_vframe->phyaddr[2] +
						psi->stride_c * pvecb->y + pvecb->x;
		break;
	case PIXEL_FORMAT_YUV_400:
		psi->format = JPEG_FORMAT_400;
		psi->packed_format = PACKED_FORMAT_NONE;
		psi->chroma_interleave = JPEG_CBCR_SEPARATED;
		psi->vb_cb.phys_addr = 0;
		psi->vb_cr.phys_addr = 0;
		break;
	case PIXEL_FORMAT_YUV_PLANAR_420:
	default:
		psi->format = JPEG_FORMAT_420;
		psi->packed_format = PACKED_FORMAT_NONE;
		psi->chroma_interleave = JPEG_CBCR_SEPARATED;
		psi->vb_cb.phys_addr = pst_vframe->phyaddr[1] +
						psi->stride_c * pvecb->y / 2 +
						pvecb->x / 2;
		psi->vb_cr.phys_addr = pst_vframe->phyaddr[2] +
						psi->stride_c * pvecb->y / 2 +
						pvecb->x / 2;
		break;
	}

	psi->width = pst_vframe->width;
	psi->height = pst_vframe->height;
	psi->vb_y.virt_addr = (void *)pst_vframe->viraddr[0] +
					(psi->vb_y.phys_addr - pst_vframe->phyaddr[0]);
	psi->vb_cb.virt_addr = (void *)pst_vframe->viraddr[1] +
					(psi->vb_cb.phys_addr - pst_vframe->phyaddr[1]);
	psi->vb_cr.virt_addr = (void *)pst_vframe->viraddr[2] +
					(psi->vb_cr.phys_addr - pst_vframe->phyaddr[2]);

	}


#ifdef JPU_ENABLE
static int jpege_init(void *ctx)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	enum ENC_DEV_TYPE dev_type = ENC_BKE_DEV;

	if (enc_getdev_api(p_enc_ctx, dev_type))
		return DRV_ERR_VENC_NOT_SUPPORT;
	if (p_enc_ctx->api->dev_init)
		p_enc_ctx->api->dev_init();
#if 0
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;

	p_enc_ctx->ext.jpeg.handle = jpeg_enc_init();
	if (p_enc_ctx->ext.jpeg.handle == NULL) {
		DRV_VENC_ERR("jpeg_init\n");
		return -1;
	}
#endif
	return status;
}

static int jpege_close(void *ctx)
{
	int status = 0;
	void *p_handle;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;

#if 0
	if (p_handle != NULL) {
		jpeg_enc_close(p_handle);
		jpeg_enc_deinit(p_handle);
		p_enc_ctx->ext.jpeg.handle = NULL;
	}
#endif
	p_handle = p_enc_ctx->ext.jpeg.handle;
	if (p_enc_ctx->api && p_enc_ctx->api->dev_close) {
		status = p_enc_ctx->api->dev_close(p_handle);
	}
	p_enc_ctx->ext.jpeg.handle = NULL;
	return status;
}

static int jpege_open(void *handle, void *pchnctx)
{
	venc_context *p_handle = (venc_context *)handle;
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	int status = 0;
	//drv_jpg_config config;
	struct jpeg_enc_config_param_s jpege_cfg;
	venc_rc_attr_s *prcatt = NULL;
	venc_attr_s *p_venc_attr = &p_chn_attr->st_venc_attr;
	struct init_enc_cfg_s init_enc_cfg, *p_init_enc_cfg;
	enum ENC_DEV_TYPE dev_type = ENC_BKE_DEV;

	if (enc_getdev_api(p_enc_ctx, dev_type))
		return DRV_ERR_VENC_NOT_SUPPORT;

	p_init_enc_cfg = &init_enc_cfg;
	osal_memset(p_init_enc_cfg, 0, sizeof(struct init_enc_cfg_s));

	osal_memset(&jpege_cfg, 0, sizeof(struct jpeg_enc_config_param_s));

	// JPEG marker order
	osal_memcpy(jpege_cfg.jpg_marker_order,
			p_handle->mod_param.st_jpege_mod_param.jpeg_aarker_order,
			JPG_MARKER_ORDER_BUF_SIZE);

	jpege_cfg.pic_width = p_enc_ctx->base.width;
	jpege_cfg.pic_height = p_enc_ctx->base.height;
	jpege_cfg.chroma_interleave = JPEG_CBCR_SEPARATED;
	//jpege_cfg.mir_dir = p_chn_attr->st_venc_attr.en_mirror_dirextion;
	//jpege_cfg.rot_angle = p_chn_attr->st_venc_attr.en_rotation;
	//jpege_cfg.external_bs_addr = p_chn_attr->st_venc_attr.u64_external_buf_addr;
	jpege_cfg.single_es_buffer =
		p_handle->mod_param.st_jpege_mod_param.b_single_es_buf;
	if (jpege_cfg.single_es_buffer)
		jpege_cfg.bitstream_buf_size =
			p_handle->mod_param.st_jpege_mod_param.u32_single_es_buf_size;
	else
		jpege_cfg.bitstream_buf_size = p_chn_attr->st_venc_attr.u32_buf_size;

	if (!jpege_cfg.bitstream_buf_size) {
		if (jpege_cfg.external_bs_addr) {
			DRV_VENC_ERR("user set external bs buffer, but bs size is 0, check it.\n");
			return DRV_ERR_VENC_ILLEGAL_PARAM;
		}
		jpege_cfg.bitstream_buf_size = 512 * 1024;
	}
/*
	switch (p_chn_attr->st_venc_attr.en_pixel_format) {
	case PIXEL_FORMAT_YUV_PLANAR_422:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		break;
	case PIXEL_FORMAT_YUYV:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_422_YUYV;
		jpege_cfg.chroma_interleave = JPEG_CBCR_INTERLEAVE;
		break;
	case PIXEL_FORMAT_UYVY:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_422_UYVY;
		jpege_cfg.chroma_interleave = JPEG_CBCR_INTERLEAVE;
		break;
	case PIXEL_FORMAT_YVYU:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_422_YVYU;
		jpege_cfg.chroma_interleave = JPEG_CBCR_INTERLEAVE;
		break;
	case PIXEL_FORMAT_VYUY:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_422_VYUY;
		jpege_cfg.chroma_interleave = JPEG_CBCR_INTERLEAVE;
		break;
	case PIXEL_FORMAT_NV16:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		jpege_cfg.chroma_interleave = JPEG_CBCR_INTERLEAVE;
		break;
	case PIXEL_FORMAT_NV61:
		jpege_cfg.source_format = JPEG_FORMAT_422;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		jpege_cfg.chroma_interleave = JPEG_CRCB_INTERLEAVE;
		break;
	case PIXEL_FORMAT_NV12:
		jpege_cfg.source_format = JPEG_FORMAT_420;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		jpege_cfg.chroma_interleave = JPEG_CBCR_INTERLEAVE;
		break;
	case PIXEL_FORMAT_NV21:
		jpege_cfg.source_format = JPEG_FORMAT_420;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		jpege_cfg.chroma_interleave = JPEG_CRCB_INTERLEAVE;
		break;
	case PIXEL_FORMAT_YUV_400:
		jpege_cfg.source_format = JPEG_FORMAT_400;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		break;
	case PIXEL_FORMAT_YUV_PLANAR_444:
		jpege_cfg.source_format = JPEG_FORMAT_444;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		break;
	case PIXEL_FORMAT_YUV_PLANAR_420:
		jpege_cfg.source_format = JPEG_FORMAT_420;
		jpege_cfg.packed_format = PACKED_FORMAT_NONE;
		break;
	default:
		DRV_VENC_ERR("jpeg not support fmt:%d\n", p_chn_attr->st_venc_attr.en_pixel_format);
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	DRV_VENC_WARN("fmt:%d sfmt:%d pfmt:%d\n", p_chn_attr->st_venc_attr.en_pixel_format,
		jpege_cfg.source_format, jpege_cfg.packed_format);
*/
	if ((jpege_cfg.bitstream_buf_size & 0x3FF) != 0) {
		DRV_VENC_WARN("%s bitstream_buf_size (0x%x) must align to 1024\n",
					__func__, jpege_cfg.bitstream_buf_size);
		jpege_cfg.bitstream_buf_size -= jpege_cfg.bitstream_buf_size&0x3FF;
		//return DRV_ERR_VENC_NOT_SUPPORT;
	}
	prcatt = &p_chn_attr->st_rc_attr;

	if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGFIXQP) {
		venc_mjpeg_fixqp_s *pst_mjpeg_fix_qp = &prcatt->st_mjpeg_fixqp;

		p_init_enc_cfg->rc_mode = RC_MODE_FIXQP;
		jpege_cfg.quality = pst_mjpeg_fix_qp->u32_qfactor;
		jpege_cfg.framerate = 25;
	} else {
		venc_mjpeg_cbr_s *pst_mjpeg_cbr = &prcatt->st_mjpeg_cbr;
		int frame_rate_div, frame_rate_res;

		p_init_enc_cfg->rc_mode = RC_MODE_CBR;
		jpege_cfg.bitrate = pst_mjpeg_cbr->u32_bit_rate;
		frame_rate_div = (pst_mjpeg_cbr->fr32_dst_frame_rate >> 16);
		frame_rate_res = pst_mjpeg_cbr->fr32_dst_frame_rate & 0xFFFF;

		if (frame_rate_div == 0) {
			jpege_cfg.framerate = frame_rate_res;
		} else {
			jpege_cfg.framerate =
				((frame_rate_div - 1) << 16) + frame_rate_res;
		}
	}
	p_init_enc_cfg->codec = CODEC_JPEG;
	p_init_enc_cfg->width = p_enc_ctx->base.width;
	p_init_enc_cfg->height = p_enc_ctx->base.height;
	p_init_enc_cfg->bitstream_buffer_size = p_venc_attr->u32_buf_size;
	p_init_enc_cfg->s32_chn_num = p_chn_handle->ve_chn;
	p_init_enc_cfg->user_data_max_len = USER_DATA_BUF_SIZE;
	p_init_enc_cfg->b_es_buf_queue_en = p_venc_attr->b_es_buf_queue_en;
	p_init_enc_cfg->es_buf_queue_depth = p_venc_attr->es_buf_queue_depth;

	p_init_enc_cfg->init_jpeg_cfg = &jpege_cfg;
	if (p_enc_ctx->api && p_enc_ctx->api->dev_open) {
		p_enc_ctx->ext.jpeg.handle = p_enc_ctx->api->dev_open(p_init_enc_cfg);
	}
	if (!p_enc_ctx->ext.jpeg.handle) {
		DRV_VENC_ERR("jpeg_open failed\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}
	return status;
}

static int jpege_enc_one_pic(void *ctx,
					const video_frame_info_s *pst_frame,
					int s32_milli_sec)
{
	void *p_handle;
	drv_frame_buf_s src_info = {0}, *psi = &src_info;
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	struct enc_one_pic_cfg_s enc_one_pic_cfg = {0};
	struct enc_one_pic_cfg_s *p_pic_cfg = &enc_one_pic_cfg;

	p_handle = p_enc_ctx->ext.jpeg.handle;
	if (!p_handle) {
		/* Encoder was closed (or never opened); never pass NULL down to
		 * venc_enc_one_pic(), which dereferences it unconditionally. */
		DRV_VENC_ERR("jpeg handle is NULL, drop frame\n");
		return DRV_ERR_VENC_INIT;
	}

	_set_src_info(psi, p_enc_ctx, pst_frame);

	p_pic_cfg->addr_y = psi->vb_y.virt_addr;
	p_pic_cfg->addr_cb = psi->vb_cb.virt_addr;
	p_pic_cfg->addr_cr = psi->vb_cr.virt_addr;

	p_pic_cfg->phy_addr_y = psi->vb_y.phys_addr;
	p_pic_cfg->phy_addr_cb = psi->vb_cb.phys_addr;
	p_pic_cfg->phy_addr_cr = psi->vb_cr.phys_addr;
	p_pic_cfg->u64_pts = pst_frame->video_frame.pts;

	p_pic_cfg->stride = psi->stride_y;
	p_pic_cfg->format = psi->format;
	p_pic_cfg->packed_format = psi->packed_format;
	p_pic_cfg->src_end = pst_frame->video_frame.srcend;
	p_pic_cfg->chroma_interleave = psi->chroma_interleave;

	if (p_enc_ctx->api && p_enc_ctx->api->dev_enc_one_pic) {
		status = p_enc_ctx->api->dev_enc_one_pic(p_handle, p_pic_cfg,
					s32_milli_sec);
	}

	if (status) {
		/* A per-frame send failure (typically VC_DROP_FRAM because the
		 * pkt queue is full = consumer not draining) is transient: drop
		 * this frame and keep the encoder alive.  Closing it here left
		 * ext.jpeg.handle NULL with nobody reopening it, so the very next
		 * frame faulted in venc_enc_one_pic() (NULL->send_frame_count++,
		 * mtval 0x6828) and took the whole system down. */
		DRV_VENC_ERR("Failed to jpeg_enc_send_frame, ret = %x, drop frame\n", status);
		return DRV_ERR_VENC_BUSY;
	}

	return status;
}

static int jpege_ioctl(void *ctx, int op, void *arg)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	int curr_op;

	if (p_enc_ctx->ext.jpeg.handle == NULL) {
		DRV_VENC_ERR("jpeg handle is NULL, please call jpege_open first\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	curr_op = (op & DRV_JPEG_OP_MASK) >> DRV_JPEG_OP_SHIFT;
	if (curr_op == 0) {
		DRV_VENC_WARN("op = 0x%X, curr_op = 0x%X\n", op, curr_op);
		return 0;
	}

	if (p_enc_ctx->api && p_enc_ctx->api->dev_ioctl)
		status = p_enc_ctx->api->dev_ioctl(p_enc_ctx->ext.jpeg.handle, -curr_op, arg);

	if (status != 0) {
		DRV_VENC_ERR("jpeg_ioctl, curr_op = 0x%X, status = %d\n",
								curr_op, status);
		return status;
	}
	return status;
}
#endif
static int vid_enc_init(void *ctx)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	enum ENC_DEV_TYPE dev_type = ENC_CNM_DEV;

	if (enc_getdev_api(p_enc_ctx, dev_type)) {
		return DRV_ERR_VENC_NOT_SUPPORT;
	}
	if (p_enc_ctx->api && p_enc_ctx->api->dev_init) {
		p_enc_ctx->api->dev_init();
	}
	return status;
}

static int vid_enc_open(void *handle, void *pchnctx)
{
	venc_context *p_handle = (venc_context *)handle;
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	int status = 0;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	venc_attr_s *p_venc_attr = &p_chn_attr->st_venc_attr;
	struct init_enc_cfg_s init_enc_cfg, *p_init_enc_cfg;

	p_init_enc_cfg = &init_enc_cfg;
	osal_memset(p_init_enc_cfg, 0, sizeof(struct init_enc_cfg_s));

	/* The video path is H.264 on Coda9; JPEG uses jpege_open below. */
	p_init_enc_cfg->codec = CODEC_H264;
	p_init_enc_cfg->width = p_enc_ctx->base.width;
	p_init_enc_cfg->height = p_enc_ctx->base.height;
	p_init_enc_cfg->u32_profile = p_enc_ctx->base.u32_profile;
	p_init_enc_cfg->rc_mode = p_enc_ctx->base.rc_mode;
	p_init_enc_cfg->bitrate = 0;
	if (p_init_enc_cfg->codec == CODEC_H264) {
		p_init_enc_cfg->user_data_max_len =
			p_handle->mod_param.st_h264e_mod_param.u32_user_data_max_len;
		p_init_enc_cfg->single_luma_buf =
			p_venc_attr->st_attr_h264e.b_single_luma_buf;
		p_init_enc_cfg->b_single_es_buf =
			p_handle->mod_param.st_h264e_mod_param.b_single_es_buf;
		p_init_enc_cfg->rec_ref_shared =
			p_venc_attr->st_attr_h264e.b_rcn_ref_share_buf;
		p_init_enc_cfg->h264_entropy_enc_mode_i =
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_i;
		p_init_enc_cfg->h264_entropy_enc_mode_p =
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_p;
		p_init_enc_cfg->h264_entropy_enc_mode_b =
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_b;
		p_init_enc_cfg->h264_cabac_init_idc =
			p_chn_handle->h264_entropy.cabac_init_idc;
		p_venc_attr->st_attr_h264e.u32_save_bw_level = CLIP3(
			0, 10, (int32_t)p_venc_attr->st_attr_h264e.u32_save_bw_level);	
		p_init_enc_cfg->u32_save_bw_level =
			p_venc_attr->st_attr_h264e.u32_save_bw_level;
	}

	if (p_init_enc_cfg->b_single_es_buf) {
		if (p_init_enc_cfg->codec == CODEC_H264)
			p_init_enc_cfg->bitstream_buffer_size =
				p_handle->mod_param.st_h264e_mod_param
					.u32_single_es_buf_size;
	} else {
		p_init_enc_cfg->bitstream_buffer_size = p_venc_attr->u32_buf_size;
	}
	p_init_enc_cfg->s32_chn_num = p_chn_handle->ve_chn;
	p_init_enc_cfg->b_es_buf_queue_en = p_venc_attr->b_es_buf_queue_en;
	p_init_enc_cfg->es_buf_queue_depth = p_venc_attr->es_buf_queue_depth;

	if (p_enc_ctx->ext.vid.set_init_cfg_rc)
		p_enc_ctx->ext.vid.set_init_cfg_rc(p_init_enc_cfg, p_chn_handle);

	if (p_enc_ctx->api && p_enc_ctx->api->dev_open) {
		p_enc_ctx->ext.vid.p_handle = p_enc_ctx->api->dev_open(p_init_enc_cfg);
	}

	if (!p_enc_ctx->ext.vid.p_handle) {
		DRV_VENC_ERR("internal_venc_open\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	return status;
}

static void set_init_cfg_gop(struct init_enc_cfg_s *p_init_enc_cfg,
				venc_chn_context *p_chn_handle)
{
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_gop_attr_s *pga = &p_chn_attr->st_gop_attr;

	p_init_enc_cfg->virtual_i_period = 0;

	if (pga->en_gop_mode == VENC_GOPMODE_NORMALP) {
		p_init_enc_cfg->s32_ip_qp_delta = pga->st_normalp.s32_ip_qp_delta;

	} else if (pga->en_gop_mode == VENC_GOPMODE_SMARTP) {
		p_init_enc_cfg->virtual_i_period = p_init_enc_cfg->gop;
		p_init_enc_cfg->gop = pga->st_smartp.u32_bg_interval;
		p_init_enc_cfg->s32_bg_qp_delta = pga->st_smartp.s32_bg_qp_delta;
		p_init_enc_cfg->s32_vi_qp_delta = pga->st_smartp.s32_vi_qp_delta;
	}
}

static void h264e_set_initcfg_fixqp(struct init_enc_cfg_s *p_init_enc_cfg,
				void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	venc_h264_fixqp_s *pst_h264_fixqp = &prcatt->st_h264_fixqp;

	p_init_enc_cfg->iqp = pst_h264_fixqp->u32_i_qp;
	p_init_enc_cfg->pqp = pst_h264_fixqp->u32_p_qp;
	p_init_enc_cfg->gop = pst_h264_fixqp->u32_gop;
	p_init_enc_cfg->framerate = (int)pst_h264_fixqp->fr32_dst_frame_rate;

	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h264e_set_initcfg_cbr(struct init_enc_cfg_s *p_init_enc_cfg,
				void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	venc_h264_cbr_s *pst_h264_cbr = &prcatt->st_h264_cbr;

	p_init_enc_cfg->stat_time = pst_h264_cbr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h264_cbr->u32_gop;
	p_init_enc_cfg->bitrate = pst_h264_cbr->u32_bit_rate;
	p_init_enc_cfg->framerate = (int)pst_h264_cbr->fr32_dst_frame_rate;

	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h264e_set_initcfg_vbr(struct init_enc_cfg_s *p_init_enc_cfg,
					void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	venc_h264_vbr_s *pst_h264_vbr = &prcatt->st_h264_vbr;
	venc_rc_param_s *prcparam = &p_chn_handle->rc_param;

	p_init_enc_cfg->stat_time = pst_h264_vbr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h264_vbr->u32_gop;
	p_init_enc_cfg->bitrate = pst_h264_vbr->u32_max_bit_rate;
	p_init_enc_cfg->framerate = (int)pst_h264_vbr->fr32_dst_frame_rate;
	p_init_enc_cfg->s32_change_pos = prcparam->st_param_h264_vbr.s32_change_pos;

	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h264e_set_initcfg_avbr(struct init_enc_cfg_s *p_init_enc_cfg,
				void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	venc_h264_avbr_s *pst_h264_avbr = &prcatt->st_h264_avbr;
	venc_param_h264_avbr_s *pprc = &p_chn_handle->rc_param.st_param_h264_avbr;

	p_init_enc_cfg->stat_time = pst_h264_avbr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h264_avbr->u32_gop;
	p_init_enc_cfg->framerate = (int)pst_h264_avbr->fr32_dst_frame_rate;
	p_init_enc_cfg->bitrate = pst_h264_avbr->u32_max_bit_rate;
	p_init_enc_cfg->s32_change_pos = pprc->s32_change_pos;
	p_init_enc_cfg->s32_min_still_percent = pprc->s32_min_still_percent;
	p_init_enc_cfg->u32_max_still_qp = pprc->u32_max_still_qp;
	p_init_enc_cfg->u32_motion_sensitivity = pprc->u32_motion_sensitivity;
	p_init_enc_cfg->s32_avbr_frm_lost_open = pprc->s32_avbr_frm_lost_open;
	p_init_enc_cfg->s32_avbr_frm_gap = pprc->s32_avbr_frm_gap;
	p_init_enc_cfg->s32_avbr_pure_still_thr = pprc->s32_avbr_pure_still_thr;

	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h264e_set_initcfg_ubr(struct init_enc_cfg_s *p_init_enc_cfg,
						void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	venc_h264_ubr_s *pst_h264_ubr = &prcatt->st_h264_ubr;

	p_init_enc_cfg->stat_time = pst_h264_ubr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h264_ubr->u32_gop;
	p_init_enc_cfg->bitrate = pst_h264_ubr->u32_bit_rate;
	p_init_enc_cfg->framerate = (int)pst_h264_ubr->fr32_dst_frame_rate;

	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static unsigned int h26x_nal_header_offset(const venc_pack_s *ppack)
{
	if (ppack->u32_len >= 4 &&
	    ppack->pu8_addr[0] == 0 && ppack->pu8_addr[1] == 0 &&
	    ppack->pu8_addr[2] == 0 && ppack->pu8_addr[3] == 1)
		return 4;

	if (ppack->u32_len >= 3 &&
	    ppack->pu8_addr[0] == 0 && ppack->pu8_addr[1] == 0 &&
	    ppack->pu8_addr[2] == 1)
		return 3;

	return 0;
}

static int h264e_map_nalu_type(venc_pack_s *ppack, int nal_type)
{
	int h264_nalu_type[] = {
		-1,
		H264E_NALU_ISLICE,
		H264E_NALU_PSLICE,
		H264E_NALU_BSLICE,
		H264E_NALU_IDRSLICE,
		H264E_NALU_SPS,
		H264E_NALU_PPS,
		H264E_NALU_SEI,
	};
	int nalu_type;
	unsigned int nal_offset;

	if (!ppack) {
		DRV_VENC_ERR("ppack is NULL\n");
		return -1;
	}

	if (!ppack->pu8_addr) {
		DRV_VENC_ERR("ppack->pu8_addr is NULL\n");
		return -1;
	}

	nal_offset = h26x_nal_header_offset(ppack);
	if (ppack->u32_len <= nal_offset) {
		DRV_VENC_ERR("invalid h264 pack len = %u, nal_offset = %u\n",
			     ppack->u32_len, nal_offset);
		return -1;
	}

	nalu_type = ppack->pu8_addr[nal_offset] & 0x1f;

	if (nal_type < NAL_NONE || nal_type >= NAL_MAX) {
		DRV_VENC_ERR("nal_type = %d\n", nal_type);
		return -1;
	}

	if (nalu_type == H264_NALU_TYPE_IDR)
		ppack->data_type.en_h264e_type = H264E_NALU_IDRSLICE;
	else
		ppack->data_type.en_h264e_type = h264_nalu_type[nal_type];

	DRV_VENC_DBG("en_h264e_type = %d\n", ppack->data_type.en_h264e_type);
	return 0;
}

#if 0 /* H.265 encoder backend is not part of the Coda9 product. */
static void h265e_set_initcfg_fixqp(struct init_enc_cfg_s *p_init_enc_cfg,
				void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	VENC_H265_FIXQP_S *pst_h265_fixqp = &prcatt->st_h265_fixqp;

	p_init_enc_cfg->iqp = pst_h265_fixqp->u32_i_qp;
	p_init_enc_cfg->pqp = pst_h265_fixqp->u32_p_qp;
	p_init_enc_cfg->gop = pst_h265_fixqp->u32_gop;
	p_init_enc_cfg->framerate = (int)pst_h265_fixqp->fr32_dst_frame_rate;
	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h265e_set_initcfg_cbr(struct init_enc_cfg_s *p_init_enc_cfg,
			void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	VENC_H265_CBR_S *pst_h265_cbr = &prcatt->st_h265_cbr;

	p_init_enc_cfg->stat_time = pst_h265_cbr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h265_cbr->u32_gop;
	p_init_enc_cfg->bitrate = pst_h265_cbr->u32_bit_rate;
	p_init_enc_cfg->framerate = (int)pst_h265_cbr->fr32_dst_frame_rate;
	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h265e_set_initcfg_vbr(struct init_enc_cfg_s *p_init_enc_cfg,
			void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	VENC_H265_VBR_S *pst_h265_vbr = &prcatt->st_h265_vbr;
	venc_rc_param_s *prcparam = &p_chn_handle->rc_param;

	p_init_enc_cfg->stat_time = pst_h265_vbr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h265_vbr->u32_gop;
	p_init_enc_cfg->bitrate = pst_h265_vbr->u32_max_bit_rate;
	p_init_enc_cfg->s32_change_pos = prcparam->st_param_h265_vbr.s32_change_pos;
	p_init_enc_cfg->framerate = (int)pst_h265_vbr->fr32_dst_frame_rate;
	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h265e_set_initcfg_avbr(struct init_enc_cfg_s *p_init_enc_cfg,
				void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	VENC_H265_AVBR_S *pst_h265_avbr = &prcatt->st_h265_avbr;
	venc_param_h265_avbr_s *pprc = &p_chn_handle->rc_param.st_param_h265_avbr;

	p_init_enc_cfg->stat_time = pst_h265_avbr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h265_avbr->u32_gop;
	p_init_enc_cfg->framerate = (int)pst_h265_avbr->fr32_dst_frame_rate;
	p_init_enc_cfg->bitrate = pst_h265_avbr->u32_max_bit_rate;
	p_init_enc_cfg->s32_change_pos = pprc->s32_change_pos;
	p_init_enc_cfg->s32_min_still_percent = pprc->s32_min_still_percent;
	p_init_enc_cfg->u32_max_still_qp = pprc->u32_max_still_qp;
	p_init_enc_cfg->u32_motion_sensitivity = pprc->u32_motion_sensitivity;
	p_init_enc_cfg->s32_avbr_frm_lost_open = pprc->s32_avbr_frm_lost_open;
	p_init_enc_cfg->s32_avbr_frm_gap = pprc->s32_avbr_frm_gap;
	p_init_enc_cfg->s32_avbr_pure_still_thr = pprc->s32_avbr_pure_still_thr;
	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h265e_set_initcfg_qpmap(struct init_enc_cfg_s *p_init_enc_cfg,
					 void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	venc_h265_qpmap_s *pst_h265_qpmap = &prcatt->st_h265_qpmap;

	p_init_enc_cfg->stat_time = pst_h265_qpmap->u32_stat_time;
	p_init_enc_cfg->gop = pst_h265_qpmap->u32_gop;
	p_init_enc_cfg->bitrate =
		DEAULT_QP_MAP_BITRATE; // QpMap uses CBR as basic settings
	p_init_enc_cfg->framerate = (int)pst_h265_qpmap->fr32_dst_frame_rate;
	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static void h265e_set_initcfg_ubr(struct init_enc_cfg_s *p_init_enc_cfg,
				void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	VENC_H265_UBR_S *pst_h265_ubr = &prcatt->st_h265_ubr;

	p_init_enc_cfg->stat_time = pst_h265_ubr->u32_stat_time;
	p_init_enc_cfg->gop = pst_h265_ubr->u32_gop;
	p_init_enc_cfg->bitrate = pst_h265_ubr->u32_bit_rate;
	p_init_enc_cfg->framerate = (int)pst_h265_ubr->fr32_dst_frame_rate;

	set_init_cfg_gop(p_init_enc_cfg, p_chn_handle);
}

static int h265e_map_nalu_type(venc_pack_s *ppack, int nal_type)
{
	int h265nalu_type[] = {
		-1,
		H265E_NALU_ISLICE,
		H265E_NALU_PSLICE,
		H265E_NALU_BSLICE,
		H265E_NALU_IDRSLICE,
		H265E_NALU_SPS,
		H265E_NALU_PPS,
		H265E_NALU_SEI,
		H265E_NALU_VPS,
	};
	int nalu_type;
	unsigned int nal_offset;

	if (!ppack) {
		DRV_VENC_ERR("ppack is NULL\n");
		return -1;
	}

	if (!ppack->pu8_addr) {
		DRV_VENC_ERR("ppack->pu8_addr is NULL\n");
		return -1;
	}

	nal_offset = h26x_nal_header_offset(ppack);
	if (ppack->u32_len < nal_offset + 2) {
		DRV_VENC_ERR("invalid h265 pack len = %u, nal_offset = %u\n",
			     ppack->u32_len, nal_offset);
		return -1;
	}

	nalu_type = (ppack->pu8_addr[nal_offset] & 0x7f) >> 1;

	if (nal_type < NAL_NONE || nal_type >= NAL_MAX) {
		DRV_VENC_ERR("nal_type = %d\n", nal_type);
		return -1;
	}

	if (nalu_type == H265_NALU_TYPE_W_RADL ||
		nalu_type == H265_NALU_TYPE_N_LP)
		ppack->data_type.en_h265e_type = H265E_NALU_IDRSLICE;
	else
		ppack->data_type.en_h265e_type = h265nalu_type[nal_type];

	DRV_VENC_DBG("en_h265e_type = %d\n", ppack->data_type.en_h265e_type);
	return 0;
}
#endif

static int vid_enc_close(void *ctx)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;

	if (p_enc_ctx->ext.vid.p_handle) {
		if (p_enc_ctx->api && p_enc_ctx->api->dev_close)
			status = p_enc_ctx->api->dev_close(p_enc_ctx->ext.vid.p_handle);

		if (status < 0) {
			DRV_VENC_ERR("venc_close, status = %d\n", status);
			return status;
		}
	}

	return status;
}

static int venc_cb_vi_get_motion_info(void *arg)
{
	struct base_exe_m_cb exe_cb;

	/* Notify vi to send buffer as soon as possible */
	exe_cb.callee = E_MODULE_VI;
	exe_cb.caller = E_MODULE_VCODEC;
	exe_cb.cmd_id = VI_CB_MSP_GET_INFO;
	exe_cb.data   = arg;
	return base_exe_module_cb(&exe_cb);
}
static void venc_get_motion_info(const video_frame_s *p_video_frame,
	struct enc_one_pic_cfg_s *p_pic_cfg, unsigned int motion_map_en,
	unsigned int sbm_enable)
{
	struct vi_cb_msp_info motion_info;

	osal_memset(&motion_info, 0, sizeof(struct vi_cb_msp_info));
	if (p_video_frame->private_data) {
		if (sbm_enable) {
			struct cb_sbm_chn_info_s *info =
				(struct cb_sbm_chn_info_s *)p_video_frame->private_data;

			motion_info.vi_pipe = info->snr_num;
			motion_info.frm_num = info->frm_num - 1;
			DRV_VENC_DBG("sbm snr_num = %d, frm_num = %lld\n",
				info->snr_num, info->frm_num);
		} else {
			struct vb_s *blk = (struct vb_s *)p_video_frame->private_data;

			motion_info.vi_pipe = blk->buf.dev_num;
			motion_info.frm_num = blk->buf.frm_num;
			DRV_VENC_DBG("vb snr_num = %d, frm_num = %d\n",
				blk->buf.dev_num, blk->buf.frm_num);
		}
		if (!venc_cb_vi_get_motion_info(&motion_info)) {
			p_pic_cfg->pic_motion_level = motion_info.mlv_i.motion_lv;
			p_pic_cfg->pic_dci_level = motion_info.mlv_i.dci_lv;
			DRV_VENC_DBG("motion level = %d, dci level = %d\n",
				motion_info.mlv_i.motion_lv, motion_info.mlv_i.dci_lv);
			if (motion_map_en) {
				int i = 0;

				for(i = 0; i < MSP_CHN_MAX; i++) {
					if(p_video_frame->width == motion_info.mlv_i.msp[i].width &&
						p_video_frame->height == motion_info.mlv_i.msp[i].height) {
						if (p_pic_cfg->pic_motion_level < 180) {
							p_pic_cfg->map_mode = MAP_MODE_MOTIONMAP;
							p_pic_cfg->phy_qpmap = motion_info.mlv_i.msp[i].phy_addr;
							DRV_VENC_DBG("motion map phy addr = 0x%lx\n",
								(unsigned long)motion_info.mlv_i.msp[i].phy_addr);
						}
						break;
					}
				}
			}
		}
	}
}

static int vid_enc_enc_one_pic(void *ctx,
			const video_frame_info_s *pst_frame,
			int s32_milli_sec)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	struct enc_one_pic_cfg_s *p_pic_cfg = NULL;
	drv_frame_buf_s *psi = NULL;
	unsigned int svc_enable = 0;
	unsigned int sbm_enable = 0;
	static unsigned int chroma_diag_seq;

	if (!p_enc_ctx->ext.vid.p_handle) {
		DRV_VENC_ERR("enc handle is NULL, check open first\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	//osal_memset(p_pic_cfg, 0, sizeof(struct enc_one_pic_cfg_s));
	p_pic_cfg  = osal_calloc(1, sizeof(struct enc_one_pic_cfg_s));
	if (!p_pic_cfg) {
		DRV_VENC_ERR("malloc enc_one_pic_cfg_s failed\n");
		return DRV_ERR_VENC_NULL_PTR;
	}
	psi = osal_calloc(1, sizeof(drv_frame_buf_s));
	if (!psi) {
		DRV_VENC_ERR("malloc drv_frame_buf_s failed\n");
		osal_free(p_pic_cfg);
		return DRV_ERR_VENC_NULL_PTR;
	}
	_set_src_info(psi, p_enc_ctx, pst_frame);

	p_pic_cfg->addr_y = psi->vb_y.virt_addr;
	p_pic_cfg->addr_cb = psi->vb_cb.virt_addr;
	p_pic_cfg->addr_cr = psi->vb_cr.virt_addr;

	p_pic_cfg->phy_addr_y = psi->vb_y.phys_addr;
	p_pic_cfg->phy_addr_cb = psi->vb_cb.phys_addr;
	p_pic_cfg->phy_addr_cr = psi->vb_cr.phys_addr;
	p_pic_cfg->u64_pts = pst_frame->video_frame.pts;
	p_pic_cfg->src_end = pst_frame->video_frame.srcend;
	p_pic_cfg->src_idx = pst_frame->video_frame.frame_idx;
	p_pic_cfg->stride = psi->stride_y;
	switch (pst_frame->video_frame.pixel_format) {
	case PIXEL_FORMAT_NV12:
		p_pic_cfg->cbcr_interleave = 1;
		p_pic_cfg->nv21 = 0;
		break;
	case PIXEL_FORMAT_NV21:
		p_pic_cfg->cbcr_interleave = 1;
		p_pic_cfg->nv21 = 1;
		break;
	case PIXEL_FORMAT_YUV_PLANAR_420:
	default:
		p_pic_cfg->cbcr_interleave = 0;
		p_pic_cfg->nv21 = 0;
		break;
	}
	if (chroma_diag_seq < 2 && p_pic_cfg->addr_cb &&
		pst_frame->video_frame.width >= 8 &&
		pst_frame->video_frame.height >= 2 && psi->stride_c >=
			pst_frame->video_frame.width) {
		unsigned int width = pst_frame->video_frame.width;
		unsigned int height = pst_frame->video_frame.height;
		unsigned int stride_c = psi->stride_c;

		DRV_VENC_DBG("CHROMA_DIAG mapped input: frame=%u format=%d "
			"raw_phy=%llx/%llx/%llx raw_stride=%u/%u/%u "
			"mapped_phy=%llx/%llx/%llx stride=%u interleave=%u nv21=%u\n",
			p_pic_cfg->src_idx, pst_frame->video_frame.pixel_format,
			(unsigned long long)pst_frame->video_frame.phyaddr[0],
			(unsigned long long)pst_frame->video_frame.phyaddr[1],
			(unsigned long long)pst_frame->video_frame.phyaddr[2],
			pst_frame->video_frame.stride[0],
			pst_frame->video_frame.stride[1],
			pst_frame->video_frame.stride[2],
			(unsigned long long)p_pic_cfg->phy_addr_y,
			(unsigned long long)p_pic_cfg->phy_addr_cb,
			(unsigned long long)p_pic_cfg->phy_addr_cr,
			p_pic_cfg->stride, p_pic_cfg->cbcr_interleave,
			p_pic_cfg->nv21);
		DRV_VENC_DBG("VENC_CHROMA_DIAG seq=%u src_idx=%u size=%ux%u "
			"format=%d stride_c=%u raw_vir=%lx enc_vir=%lx "
			"phy=%llx interleave=%u nv21=%u data_read=0\n",
			chroma_diag_seq, p_pic_cfg->src_idx, width, height,
			pst_frame->video_frame.pixel_format, stride_c,
			(unsigned long)pst_frame->video_frame.viraddr[1],
			(unsigned long)p_pic_cfg->addr_cb,
			(unsigned long long)p_pic_cfg->phy_addr_cb,
			p_pic_cfg->cbcr_interleave, p_pic_cfg->nv21);
		chroma_diag_seq++;
	}
	if (p_enc_ctx->api && p_enc_ctx->api->dev_ioctl)
		p_enc_ctx->api->dev_ioctl(p_enc_ctx->ext.vid.p_handle,
			H26X_OP_GET_SBM_ENABLE, &sbm_enable);
	if (p_enc_ctx->api && p_enc_ctx->api->dev_ioctl)
		p_enc_ctx->api->dev_ioctl(p_enc_ctx->ext.vid.p_handle,
			H26X_OP_GET_ENABLE_SVC, &svc_enable);
	venc_get_motion_info(&pst_frame->video_frame, p_pic_cfg,
		((svc_enable && p_enc_ctx->base.rc_mode <= RC_MODE_AVBR) ||
		p_enc_ctx->base.rc_mode == RC_MODE_AVBR), sbm_enable);

	if (p_enc_ctx->api && p_enc_ctx->api->dev_enc_one_pic) {
		status = p_enc_ctx->api->dev_enc_one_pic(p_enc_ctx->ext.vid.p_handle, p_pic_cfg,
				s32_milli_sec);
	}

	if (p_pic_cfg)
		osal_free(p_pic_cfg);

	if (psi)
		osal_free(psi);

	if (status == OSAL_ETIME) {
		DRV_VENC_WARN("internal_venc_enc_one_pic, status = %d\n", status);
		return DRV_ERR_VENC_BUSY;
	}

	if (status == VC_ERROR_DROP_FRAME)
		status = DRV_ERR_VENC_FRC_NO_ENC;

	return status;
}

static int vid_enc_get_stream(void *ctx, venc_stream_s *pst_stream,
				int s32_milli_sec)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	struct venc_strm_info_s *p_stream_info = &p_enc_ctx->ext.vid.stream_info;
	struct queue_s *psp = NULL;
	venc_pack_s *ppack = NULL;
	struct st_pack_s *pqpacks = NULL;
	unsigned int idx = 0;
	int total_packs = 0;
	unsigned int enc_hw_timeus = 0;
	void *p_handle = p_enc_ctx->ext.vid.p_handle;

	if (p_enc_ctx->base.en_type == PT_MJPEG
		|| p_enc_ctx->base.en_type == PT_JPEG) {
		p_stream_info = &p_enc_ctx->ext.jpeg.stream_info;
		p_handle = p_enc_ctx->ext.jpeg.handle;
	}

	if (!p_handle) {
		DRV_VENC_ERR("enc handle is NULL, check open first\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	pst_stream->u32_pack_count = 0;
	if (p_enc_ctx->api && p_enc_ctx->api->dev_get_stream)
		status = p_enc_ctx->api->dev_get_stream(p_handle, p_stream_info,
					s32_milli_sec);
	if (status == OSAL_ETIME || status == OSAL_EBUSY) {
		return DRV_ERR_VENC_BUSY;
	} else if (status) {
		DRV_VENC_ERR("get stream failed,status %d\n", status);
		return status;
	}

	psp = (struct queue_s *)p_stream_info->psp;
	if (!psp) {
		DRV_VENC_INFO("psp is null\n");
		status = DRV_ERR_VENC_NULL_PTR;
		goto release_backend_stream;
	}

	total_packs = queue_get_cnt(psp);
	if (total_packs == 0) {
		status = DRV_ERR_VENC_GET_STREAM_END;
		goto release_backend_stream;
	}

	p_enc_ctx->base.ps_cnt = 0;
	for (idx = 0; (idx < total_packs) && (idx < MAX_NUM_PACKS); idx++) {
		ppack = &pst_stream->pst_pack[idx];

		if (!ppack) {
			DRV_VENC_ERR("get NULL pack, uPackCount:%d idx:%d\n",
				pst_stream->u32_pack_count, idx);
			break;
		}
		osal_memset(ppack, 0, sizeof(venc_pack_s));
		pqpacks = queue_dequeue(psp);
		if (!pqpacks)
			continue;

		// psp->pack[idx].b_used = 1;
		ppack->u64_phy_addr = pqpacks->u64_phy_addr;
		ppack->pu8_addr = pqpacks->addr;
		ppack->u32_len = pqpacks->len;
		ppack->u64_pts = pqpacks->u64_pts;
		ppack->u32_offset = 0;
		ppack->u64_ring_base_phy_addr = pqpacks->ring_base_phy_addr;
		enc_hw_timeus = pqpacks->u32_enc_hw_time;
		ppack->u32_ring_buf_len = pqpacks->ring_buf_len;
		if (p_enc_ctx->base.en_type != PT_MJPEG && p_enc_ctx->base.en_type != PT_JPEG) {
			status = p_enc_ctx->ext.vid.map_nalu_type(
				ppack, pqpacks->nal_type);
			if (status) {
				DRV_VENC_ERR("map_nalu_type, status = %d\n", status);
				goto release_backend_stream;
			}
		} else {
			ppack->data_type.en_jpeg_type = JPEGE_PACK_PIC;
		}
		if (pqpacks->nal_type >= NAL_SPS)
			p_enc_ctx->base.ps_cnt++;

		pst_stream->u32_pack_count++;
	}
	pst_stream->u32_seq = p_stream_info->seq;
	p_stream_info->seq++;
	p_enc_ctx->base.u64_enc_hw_time = p_stream_info->enc_hw_time ?
		p_stream_info->enc_hw_time : (uint64_t)enc_hw_timeus;

	return status;

release_backend_stream:
	if (p_enc_ctx->base.release_stream) {
		int release_status;

		release_status = p_enc_ctx->base.release_stream(p_enc_ctx,
							 pst_stream);
		if (release_status != 0)
			DRV_VENC_ERR("release stream after get failure failed, ret=%d\n",
				     release_status);
	}
	return status;
}

static int vid_enc_release_stream(void *ctx, venc_stream_s *pst_stream)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	struct st_pack_s venc_pack[MAX_NUM_PACKS] = {0};
	int idx = 0;
	void *p_handle = p_enc_ctx->ext.vid.p_handle;

	if (p_enc_ctx->base.en_type == PT_MJPEG
		|| p_enc_ctx->base.en_type == PT_JPEG) {
		p_handle = p_enc_ctx->ext.jpeg.handle;
	}

	if (!p_handle) {
		DRV_VENC_ERR("enc handle is NULL, check open first\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	for (idx = 0; (idx < pst_stream->u32_pack_count) && (idx < MAX_NUM_PACKS); idx++) {
		venc_pack[idx].u64_phy_addr = pst_stream->pst_pack[idx].u64_phy_addr;
		venc_pack[idx].addr = pst_stream->pst_pack[idx].pu8_addr;
		venc_pack[idx].len = pst_stream->pst_pack[idx].u32_len;
		venc_pack[idx].ring_base_phy_addr = pst_stream->pst_pack[idx].u64_ring_base_phy_addr;
		venc_pack[idx].ring_buf_len = pst_stream->pst_pack[idx].u32_ring_buf_len;
		venc_pack[idx].nal_type = NAL_P;
		if (p_enc_ctx->base.en_type != PT_MJPEG && p_enc_ctx->base.en_type != PT_JPEG) {
			if (pst_stream->pst_pack[idx].data_type.en_h264e_type == H264E_NALU_SEI) {
				venc_pack[idx].nal_type = NAL_SEI;
			}
			if (pst_stream->pst_pack[idx].data_type.en_h264e_type == H264E_NALU_SPS) {
				venc_pack[idx].nal_type = NAL_SPS;
			}
			if (pst_stream->pst_pack[idx].data_type.en_h264e_type == H264E_NALU_PPS) {
				venc_pack[idx].nal_type = NAL_PPS;
			}
		}
	}

	if (p_enc_ctx->api && p_enc_ctx->api->dev_release_stream) {
		status = p_enc_ctx->api->dev_release_stream(p_handle,
							venc_pack, pst_stream->u32_pack_count);
	}
	if (status != 0) {
		DRV_VENC_ERR("internal_venc_release_stream, status = %d\n", status);
		return status;
	}

	return status;
}

static int vid_enc_ioctl(void *ctx, int op, void *arg)
{
	int status = 0;
	venc_enc_ctx *p_enc_ctx = (venc_enc_ctx *)ctx;
	int curr_op;

	if (!p_enc_ctx->ext.vid.p_handle) {
		DRV_VENC_ERR("enc handle is NULL, check open first\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	curr_op = (op & DRV_H26X_OP_MASK) >> DRV_H26X_OP_SHIFT;
	if (curr_op == 0) {
		DRV_VENC_WARN("op = 0x%X, curr_op = 0x%X\n", op, curr_op);
		return DRV_ERR_VENC_NOT_SUPPORT;
	}
	if (!p_enc_ctx->api || !p_enc_ctx->api->dev_ioctl)
		return DRV_ERR_VENC_NOT_SUPPORT;

	status = p_enc_ctx->api->dev_ioctl(p_enc_ctx->ext.vid.p_handle,
					   curr_op, arg);
	if (status != 0 && status != VC_REENC_FRAME) {
		DRV_VENC_ERR("internal_venc_ioctl, curr_op = 0x%X, status = %d\n",
					curr_op, status);
		return status;
	}

	return status;
}


int venc_create_enc_ctx(venc_enc_ctx *p_enc_ctx, void *pchnctx)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)pchnctx;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_attr_s *p_venc_attr = &p_chn_attr->st_venc_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	int status = 0;

	VENC_MEMSET(p_enc_ctx, 0, sizeof(venc_enc_ctx));
	switch (p_venc_attr->en_type) {
	#ifdef JPU_ENABLE
	case PT_JPEG:
	case PT_MJPEG:
		p_enc_ctx->base.init = &jpege_init;
		p_enc_ctx->base.open = &jpege_open;
		p_enc_ctx->base.close = &jpege_close;
		p_enc_ctx->base.enc_one_pic = &jpege_enc_one_pic;
		p_enc_ctx->base.get_stream = &vid_enc_get_stream;
		p_enc_ctx->base.release_stream = &vid_enc_release_stream;
		p_enc_ctx->base.ioctl = &jpege_ioctl;
		break;
	#endif
	case PT_H264:
		p_enc_ctx->base.init = &vid_enc_init;
		p_enc_ctx->base.open = &vid_enc_open;
		p_enc_ctx->base.close = &vid_enc_close;
		p_enc_ctx->base.enc_one_pic = &vid_enc_enc_one_pic;
		p_enc_ctx->base.get_stream = &vid_enc_get_stream;
		p_enc_ctx->base.release_stream = &vid_enc_release_stream;
		p_enc_ctx->base.ioctl = &vid_enc_ioctl;

		p_enc_ctx->ext.vid.set_Init_cfg_fix_qp = h264e_set_initcfg_fixqp;
		p_enc_ctx->ext.vid.set_Init_cfg_cbr = h264e_set_initcfg_cbr;
		p_enc_ctx->ext.vid.set_Init_cfg_vbr = h264e_set_initcfg_vbr;
		p_enc_ctx->ext.vid.set_Init_cfg_avbr = h264e_set_initcfg_avbr;
		p_enc_ctx->ext.vid.set_Init_cfg_ubr = h264e_set_initcfg_ubr;
		p_enc_ctx->ext.vid.map_nalu_type = h264e_map_nalu_type;

		p_enc_ctx->base.u32_profile = p_venc_attr->u32_profile;
		p_enc_ctx->base.rc_mode = prcatt->en_rc_mode - VENC_RC_MODE_H264CBR;

		if (p_enc_ctx->base.rc_mode == RC_MODE_CBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_cbr;
			p_enc_ctx->base.b_vari_fps_en = prcatt->st_h264_cbr.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_VBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_vbr;
			p_enc_ctx->base.b_vari_fps_en = prcatt->st_h264_vbr.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_AVBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_avbr;
			p_enc_ctx->base.b_vari_fps_en =
				prcatt->st_h264_avbr.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_FIXQP) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_fix_qp;
			p_enc_ctx->base.b_vari_fps_en =
				prcatt->st_h264_fixqp.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_UBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_ubr;
			p_enc_ctx->base.b_vari_fps_en = prcatt->st_h264_ubr.b_vari_fps_en;
		}
		break;
	/* H.265 is not supported by this Coda9-only product. */
#if 0
	case PT_H265:
		p_enc_ctx->base.init = &vid_enc_init;
		p_enc_ctx->base.open = &vid_enc_open;
		p_enc_ctx->base.close = &vid_enc_close;
		p_enc_ctx->base.enc_one_pic = &vid_enc_enc_one_pic;
		p_enc_ctx->base.get_stream = &vid_enc_get_stream;
		p_enc_ctx->base.release_stream = &vid_enc_release_stream;
		p_enc_ctx->base.ioctl = &vid_enc_ioctl;

		p_enc_ctx->ext.vid.set_Init_cfg_fix_qp = h265e_set_initcfg_fixqp;
		p_enc_ctx->ext.vid.set_Init_cfg_cbr = h265e_set_initcfg_cbr;
		p_enc_ctx->ext.vid.set_Init_cfg_vbr = h265e_set_initcfg_vbr;
		p_enc_ctx->ext.vid.set_Init_cfg_avbr = h265e_set_initcfg_avbr;
		p_enc_ctx->ext.vid.set_init_cfg_qp_map = h265e_set_initcfg_qpmap;
		p_enc_ctx->ext.vid.set_Init_cfg_ubr = h265e_set_initcfg_ubr;
		p_enc_ctx->ext.vid.map_nalu_type = h265e_map_nalu_type;

		p_enc_ctx->base.u32_profile = p_venc_attr->u32_profile;
		p_enc_ctx->base.rc_mode = prcatt->en_rc_mode - VENC_RC_MODE_H265CBR;

		if (p_enc_ctx->base.rc_mode == RC_MODE_CBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_cbr;
			p_enc_ctx->base.b_vari_fps_en = prcatt->st_h265_cbr.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_VBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_vbr;
			p_enc_ctx->base.b_vari_fps_en = prcatt->st_h265_vbr.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_AVBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_avbr;
			p_enc_ctx->base.b_vari_fps_en =
				prcatt->st_h265_avbr.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_FIXQP) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_fix_qp;
			p_enc_ctx->base.b_vari_fps_en =
				prcatt->st_h265_fixqp.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_QPMAP) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_init_cfg_qp_map;
			p_enc_ctx->base.b_vari_fps_en =
				prcatt->st_h265_qpmap.b_vari_fps_en;
		} else if (p_enc_ctx->base.rc_mode == RC_MODE_UBR) {
			p_enc_ctx->ext.vid.set_init_cfg_rc =
				p_enc_ctx->ext.vid.set_Init_cfg_ubr;
			p_enc_ctx->base.b_vari_fps_en = prcatt->st_h265_ubr.b_vari_fps_en;
		}
		break;
#endif
	default:
		DRV_VENC_ERR("en_type = %d\n", p_venc_attr->en_type);
		return -1;
	}
	p_enc_ctx->base.en_type = p_venc_attr->en_type;
	p_enc_ctx->base.width = p_venc_attr->u32_pic_width;
	p_enc_ctx->base.height = p_venc_attr->u32_pic_height;

	return status;
}
