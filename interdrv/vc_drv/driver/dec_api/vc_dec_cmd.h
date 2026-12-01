/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@*.com>
 *
 */
#ifndef __VC_DEC_CMD_H__
#define __VC_DEC_CMD_H__
#include "vc_cfg.h"


/*
 * input frame rotation parameter
 * 0 - disable rotation
 * 1 - 180 degree
 * 2 - 270 degree
 * 3 - 90 degree
 */
enum vc_dec_rotation_cfg_s {
	VC_DEC_ROT_0,
	VC_DEC_ROT_180,
	VC_DEC_ROT_270,
	VC_DEC_ROT_90,
	VC_DEC_ROT_BUTT
};

struct vc_dec_set_cfg_s {
	struct jpeg_dec_info_s dec_info;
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
	// drv_frame_buf_s dec_buf;
};

#endif /*__VC_DEC_CMD_H__*/
