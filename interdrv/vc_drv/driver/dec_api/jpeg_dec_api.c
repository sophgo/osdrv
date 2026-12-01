#include "jpeg_dec_api.h"
#include "dec_interface.h"

/* initial jpu core */
void jpeg_dec_init(void)
{
	return;
}
/* uninitial jpu core */
void jpeg_dec_deinit(drv_jpg_handle handle)
{
	return;
}

drv_jpg_handle jpeg_dec_open(drv_jpg_config config)
{
	struct init_dec_cfg_s init_dec_cfg, *p_init_dec_cfg;
	drv_jpg_handle jpgHandle;
	p_init_dec_cfg = &init_dec_cfg;
	osal_memset(p_init_dec_cfg, 0, sizeof(struct init_dec_cfg_s));

	p_init_dec_cfg->dec_buf = config.u.dec.dec_buf;
	p_init_dec_cfg->codec = CODEC_JPEG;
	// ROI param
	p_init_dec_cfg->roi_enable = config.u.dec.roi_enable;
	p_init_dec_cfg->roi_width = config.u.dec.roi_width;
	p_init_dec_cfg->roi_height = config.u.dec.roi_height;
	p_init_dec_cfg->roi_offset_x = config.u.dec.roi_offset_x;
	p_init_dec_cfg->roi_offset_y = config.u.dec.roi_offset_y;

	// Rotation Angle (0, 90, 180, 270)
	p_init_dec_cfg->rot_angle = config.u.dec.rot_angle;
	// mirror direction (0-no mirror, 1-vertical, 2-horizontal,
	// 3-both)

	p_init_dec_cfg->mir_dir = config.u.dec.mir_dir;
	p_init_dec_cfg->i_hor_scale_mode = config.u.dec.i_hor_scale_mode;
	p_init_dec_cfg->i_ver_scale_mode = config.u.dec.i_ver_scale_mode;
	// p_init_dec_cfg->i_data_len = config.u.dec.i_data_len;
	p_init_dec_cfg->bitstream_buf_size = config.u.dec.stream_buf_size;
	jpgHandle = osal_vzalloc(sizeof(drv_jpg_handle));
	jpgHandle = dec_api.dev_open(p_init_dec_cfg);

	return jpgHandle;
}

/* close and free alloced jpu handle */
int jpeg_dec_close(drv_jpg_handle jpgHandle)
{
	dec_api.dev_close(jpgHandle);
	return 0;
}
/* send jpu data to decode or encode */
int jpeg_dec_send_stream(drv_jpg_handle handle, void *data, int length)
{
	struct dec_one_pic_cfg_s stream_cfg, *p_stream_cfg;

	p_stream_cfg = &stream_cfg;
	p_stream_cfg->bs_addr = data;
	p_stream_cfg->bs_len = length;
	dec_api.dev_dec_one_pic(handle, p_stream_cfg, 0);
	return 0;
}
int jpeg_dec_get_frame(drv_jpg_handle handle, void *frame_buf, unsigned long int *pu64_hw_time)
{
	struct disp_frame_cfg_s frame_cfg, *p_frame_cfg = &frame_cfg;
	drv_frame_buf_s *out_frame_buf = (drv_frame_buf_s *)frame_buf;

	if (!frame_buf) {
		return 1;
	}

	dec_api.dev_get_frame(handle, p_frame_cfg, *pu64_hw_time);

	out_frame_buf->format = p_frame_cfg->format;
	out_frame_buf->packed_format = p_frame_cfg->packed_format;
	out_frame_buf->chroma_interleave = p_frame_cfg->cbcr_interleave;

	out_frame_buf->vb_y.phys_addr = p_frame_cfg->phy_addr[0];
	out_frame_buf->width = p_frame_cfg->width;
    out_frame_buf->height = p_frame_cfg->height;
	out_frame_buf->stride_y = p_frame_cfg->stride_y;
	out_frame_buf->vb_y.virt_addr = (uint8_t *)p_frame_cfg->addr[0];


	switch (out_frame_buf->format) {
		case JPEG_FORMAT_400:
			out_frame_buf->vb_cb.phys_addr = 0;
			out_frame_buf->vb_cr.phys_addr = 0;
			out_frame_buf->stride_c = 0;
			out_frame_buf->vb_cb.virt_addr = NULL;
			out_frame_buf->vb_cr.virt_addr = NULL;
			break;
		case JPEG_FORMAT_422:
			out_frame_buf->vb_cb.phys_addr = p_frame_cfg->phy_addr[1];
			out_frame_buf->vb_cr.phys_addr = p_frame_cfg->phy_addr[2];
			out_frame_buf->stride_c = out_frame_buf->stride_y >> 1;
			out_frame_buf->vb_cb.virt_addr = (uint8_t *)p_frame_cfg->addr[1];
			out_frame_buf->vb_cr.virt_addr = (uint8_t *)p_frame_cfg->addr[2];
			break;
		case JPEG_FORMAT_444:
			out_frame_buf->vb_cb.phys_addr = p_frame_cfg->phy_addr[1];
			out_frame_buf->vb_cr.phys_addr = p_frame_cfg->phy_addr[2];
			out_frame_buf->stride_c = out_frame_buf->stride_y;
			out_frame_buf->vb_cb.virt_addr = (uint8_t *)p_frame_cfg->addr[1];
			out_frame_buf->vb_cr.virt_addr = (uint8_t *)p_frame_cfg->addr[2];
			break;
		case JPEG_FORMAT_420:
		default:
			if (out_frame_buf->chroma_interleave) {
				out_frame_buf->vb_cb.phys_addr = p_frame_cfg->phy_addr[1];
				out_frame_buf->vb_cb.virt_addr = (uint8_t *)p_frame_cfg->addr[1];
				out_frame_buf->vb_cr.phys_addr = 0;
				out_frame_buf->vb_cr.virt_addr = NULL;
				out_frame_buf->stride_c = out_frame_buf->stride_y;
			} else {
				out_frame_buf->vb_cb.phys_addr = p_frame_cfg->phy_addr[1];
				out_frame_buf->vb_cr.phys_addr = p_frame_cfg->phy_addr[2];
				out_frame_buf->vb_cb.virt_addr = (uint8_t *)p_frame_cfg->addr[1];
				out_frame_buf->vb_cr.virt_addr = (uint8_t *)p_frame_cfg->addr[2];
				out_frame_buf->stride_c = out_frame_buf->stride_y >> 1;
			}
			break;
	}

	//TODO
    out_frame_buf->vb_y.size = p_frame_cfg->length[0];
    out_frame_buf->vb_cb.size = p_frame_cfg->length[1];
    out_frame_buf->vb_cr.size = p_frame_cfg->length[2];


	return 0;
}
/* release stream buffer */
int jpeg_dec_release_frame(drv_jpg_handle handle,  void *data)
{
	dec_api.dev_release_frame(handle, data);
	return 0;
}
