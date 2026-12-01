/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 *
 * File Name: jpeg_dec_api.h
 * Description:
 *   Jpeg Codec interface
 */
#ifndef JPG_DEC_API_H
#define JPG_DEC_API_H
#include "vc_cfg.h"
#include "enc_ctx.h"
#ifdef __cplusplus
extern "C" {
#endif

#define DRV_JPG_MARKER_ORDER_CNT 16
#define DRV_JPG_MARKER_ORDER_BUF_SIZE (sizeof(int) * DRV_JPG_MARKER_ORDER_CNT)
#define DRV_JPG_DEFAULT_BUFSIZE (512 * 1024)

typedef enum {
	JPEG_MEM_MODULE = 2,
	JPEG_MEM_EXTERNAL = 3,
} jpeg_mem_type_e;

/* struct define */

/* encode config param */
typedef struct {
	int pic_width;
	int pic_height;
	int rot_angle;
	int mir_dir;
	enum jpeg_frame_format_e source_format;
	int out_num;
	enum cb_cr_interLeave_e   chroma_interleave;
	int b_en_stuff_byte;
	int enc_header_mode;
	int rand_rot_mode;
	enum packed_output_format_e packed_format;
	int quality;
	int bitrate;
	int framerate;
	int src_type;
	uint64_t external_bs_addr;
	int bitstream_buf_size;
	int single_es_buffer;
	int jpg_marker_order[DRV_JPG_MARKER_ORDER_CNT];
} jpg_enc_config_param_s;

/* decode config param */
typedef struct {
	uint64_t external_bs_addr;
	int external_bs_size;
	/* ROI param */
	int roi_enable;
	int roi_width;
	int roi_height;
	int roi_offset_x;
	int roi_offset_y;
	/* Frame Partial Mode (DON'T SUPPORT)*/
	int use_partial_mode;
	/* Rotation Angle (0, 90, 180, 270) */
	int rot_angle;
	/* mirror direction (0-no mirror, 1-vertical, 2-horizontal, 3-both) */
	int mir_dir;
	/* Scale Mode */
	int i_hor_scale_mode;
	int i_ver_scale_mode;
	/* stream data length */
	int i_data_len;
	int dst_type;
	int stream_buf_size;
	drv_frame_buf_s dec_buf;
} jpeg_dec_config_param_s;

/* jpu config param */
typedef struct {
	int type; //TO DO
	union {
		jpg_enc_config_param_s enc;
		jpeg_dec_config_param_s dec;
	} u;
	int s32_chn_num;
} drv_jpg_config;

/* JPU CODEC HANDLE */
typedef void *drv_jpg_handle;

void drv_jpg_get_version(void);

/* initial jpu core */
void jpeg_dec_init(void);
/* uninitial jpu core */
void jpeg_dec_deinit(drv_jpg_handle handle);
drv_jpg_handle jpeg_dec_open(drv_jpg_config config);
/* close and free alloced jpu handle */
int jpeg_dec_close(drv_jpg_handle jpgHandle);
/* send jpu data to decode or encode */
int jpeg_dec_send_stream(drv_jpg_handle handle, void *data, int length);
int jpeg_dec_get_frame(drv_jpg_handle handle, void *data, unsigned long int *pu64_hw_time);
/* release stream buffer */
int jpeg_dec_release_frame(drv_jpg_handle handle, void *data);

#ifdef __cplusplus
}
#endif

#endif /* JPEG_API_H
*/
