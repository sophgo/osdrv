/* SPDX-License-Identifier: (GPL-2.0+ OR MIT) */
/*
 * Copyright (c) 2023 * , Ltd
 *
 * author:
 *   <*@.com>
 *
 */
#include "enc_codec_api.h"
#include "vc_cfg.h"
#include "jpege_codec.h"
#include "vc_bitwrite.h"
#include "vc_mem.h"

static unsigned char luma_dc_bits[16] = {
	0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01,
	0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static unsigned char luma_dc_value[16] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0A, 0x0B, 0x00, 0x00, 0x00, 0x00,
};
static unsigned char luma_ac_bits[16] = {
	0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03,
	0x05, 0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D,
};
static unsigned char luma_ac_value[168] = {
	0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06,
	0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08,
	0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72,
	0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
	0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45,
	0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
	0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75,
	0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
	0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3,
	0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
	0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9,
	0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
	0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4,
	0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static unsigned char chroma_dc_bits[16] = {
	0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
	0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static unsigned char chroma_dc_value[16] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0A, 0x0B, 0x00, 0x00, 0x00, 0x00,
};
static unsigned char chroma_ac_bits[16] = {
	0x00, 0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04,
	0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77,
};
static unsigned char chroma_ac_value[168] = {
	0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41,
	0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
	0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1,
	0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
	0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44,
	0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
	0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74,
	0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
	0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A,
	0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4,
	0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
	0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
	0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4,
	0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

#ifdef NOT_USED
static unsigned char luma_q[64] = {
	0x0C, 0x08, 0x08, 0x08, 0x09, 0x08, 0x0C, 0x09, 0x09, 0x0C, 0x11,
	0x0B, 0x0A, 0x0B, 0x11, 0x15, 0x0F, 0x0C, 0x0C, 0x0F, 0x15, 0x18,
	0x13, 0x13, 0x15, 0x13, 0x13, 0x18, 0x11, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x11, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
};

static unsigned char chroma_bq[64] = {
	0x0D, 0x0B, 0x0B, 0x0D, 0x0E, 0x0D, 0x10, 0x0E, 0x0E, 0x10, 0x14,
	0x0E, 0x0E, 0x0E, 0x14, 0x14, 0x0E, 0x0E, 0x0E, 0x0E, 0x14, 0x11,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x11, 0x11, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x11, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
};
static unsigned char chroma_rq[64] = {
	0x0D, 0x0B, 0x0B, 0x0D, 0x0E, 0x0D, 0x10, 0x0E, 0x0E, 0x10, 0x14,
	0x0E, 0x0E, 0x0E, 0x14, 0x14, 0x0E, 0x0E, 0x0E, 0x0E, 0x14, 0x11,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x11, 0x11, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x11, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
};
#endif
static unsigned char luma_q2[64] = {
	0x06, 0x04, 0x04, 0x04, 0x05, 0x04, 0x06, 0x05, 0x05, 0x06, 0x09,
	0x06, 0x05, 0x06, 0x09, 0x0B, 0x08, 0x06, 0x06, 0x08, 0x0B, 0x0C,
	0x0A, 0x0A, 0x0B, 0x0A, 0x0A, 0x0C, 0x10, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x10, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
};
static unsigned char chroma_bq2[64] = {
	0x07, 0x07, 0x07, 0x0D, 0x0C, 0x0D, 0x18, 0x10, 0x10, 0x18, 0x14,
	0x0E, 0x0E, 0x0E, 0x14, 0x14, 0x0E, 0x0E, 0x0E, 0x0E, 0x14, 0x11,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x11, 0x11, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x11, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
};

static unsigned char s_jpu_comp_info_table[5][24] = {
	{ 00, 02, 02, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 420
	{ 00, 02, 01, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 422H
	{ 00, 01, 02, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 422V
	{ 00, 01, 01, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 444
	{ 00, 01, 01, 00, 00, 00, 01, 00, 00, 00, 00, 00,
	  02, 00, 00, 00, 00, 00, 03, 00, 00, 00, 00, 00 }, // 400
};

#ifdef NOT_USED
static unsigned char chroma_rq2[64] = {
	0x07, 0x07, 0x07, 0x0D, 0x0C, 0x0D, 0x18, 0x10, 0x10, 0x18, 0x14,
	0x0E, 0x0E, 0x0E, 0x14, 0x14, 0x0E, 0x0E, 0x0E, 0x0E, 0x14, 0x11,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x11, 0x11, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x11, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
	0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
};
#endif

int jpeg_get_huff_tab(char *huff_file_name, struct jpeg_enc_open_param_s *param)
{
	{
		// Rearrange and insert pre-defined Huffman table to deticated
		// variable.
		osal_memcpy(param->huff_bits[DC_TABLE_INDEX0], luma_dc_bits,
			   16); // Luma DC BitLength
		osal_memcpy(param->huff_val[DC_TABLE_INDEX0], luma_dc_value,
			   16); // Luma DC HuffValue

		osal_memcpy(param->huff_bits[AC_TABLE_INDEX0], luma_ac_bits,
			   16); // Luma DC BitLength
		osal_memcpy(param->huff_val[AC_TABLE_INDEX0], luma_ac_value,
			   162); // Luma DC HuffValue

		osal_memcpy(param->huff_bits[DC_TABLE_INDEX1], chroma_dc_bits,
			   16); // Chroma DC BitLength
		osal_memcpy(param->huff_val[DC_TABLE_INDEX1], chroma_dc_value,
			   16); // Chroma DC HuffValue

		osal_memcpy(param->huff_bits[AC_TABLE_INDEX1], chroma_ac_bits,
			   16); // Chroma AC BitLength
		osal_memcpy(param->huff_val[AC_TABLE_INDEX1], chroma_ac_value,
			   162); // Chorma AC HuffValue
	}

	return 1;
}

int jpeg_get_qmat(char *qmat_file_name, struct jpeg_enc_open_param_s *param)
{
	{
		// Rearrange and insert pre-defined Q-matrix to deticated
		// variable.
#ifdef INCREASE_Q_MATRIX
		for (int idx = 0; idx < 64; idx++) {
			param->qmat_tab[DC_TABLE_INDEX0][idx] =
				(luma_q2[idx] * 3 > 255) ? 255 : luma_q2[idx] * 3;
			param->qmat_tab[AC_TABLE_INDEX0][idx] =
				(chroma_bq2[idx] * 3 > 255) ? 255 :
								   chroma_bq2[idx] * 3;
		}
#else
		osal_memcpy(param->qmat_tab[DC_TABLE_INDEX0], luma_q2, 64);
		osal_memcpy(param->qmat_tab[AC_TABLE_INDEX0], chroma_bq2, 64);
#endif
		osal_memcpy(param->qmat_tab[DC_TABLE_INDEX1],
			   param->qmat_tab[DC_TABLE_INDEX0], 64);
		osal_memcpy(param->qmat_tab[AC_TABLE_INDEX1],
			   param->qmat_tab[AC_TABLE_INDEX0], 64);
	}

	return 1;
}

int jpeg_reset_quality_table(struct jpeg_enc_info_s *enc_info)
{
	struct jpeg_enc_open_param_s *param = &enc_info->open_param;
	jpeg_get_huff_tab(NULL, param);
	jpeg_get_qmat(NULL, param);
	return 0;
}

enum vc_ret_e jpege_init(void *ctx, struct enc_codec_cfg_s *ctrl_cfg)
{
	struct jpege_ctx_s *p = (struct jpege_ctx_s *)ctx;
	struct vc_enc_codec_cfg_s *codec = NULL;
	struct vc_enc_rc_cfg_s *rc_cfg = &ctrl_cfg->cfg->rc;
	struct vc_enc_prep_cfg_s *prep = &ctrl_cfg->cfg->prep;
	struct jpeg_enc_open_param_s *open_param = NULL;

	p->cfg = ctrl_cfg->cfg;
	if (ctx == NULL) {
		vc_err_f("invalid NULL ctx\n");
		return VC_ERR_NULL_PTR;
	}
	codec = &p->cfg->codec;
	open_param = &codec->jpeg.enc_info.open_param;
	open_param->quality = 10;
	open_param->restart_interval = 0;
	open_param->source_format = JPEG_FORMAT_420;
	open_param->chroma_interleave = 0;
	open_param->packed_format = 0;
	open_param->stream_endian = JPU_STREAM_ENDIAN;
	open_param->frame_endian = JPU_FRAME_ENDIAN;
	jpeg_get_huff_tab(NULL, open_param);
	jpeg_get_qmat(NULL, open_param);
	/*
	 * default prep:
	 * 1080p
	 * YUV420SP
	 */
	prep->change = 0;
	prep->mirroring = 0;
	prep->height = 1920;
	prep->width = 1080;
	/*
	 * default rc_cfg:
	 * CBR
	 * 2Mbps +-25%
	 * 30fps
	 * gop 60
	 */
	rc_cfg->change = 0;
	rc_cfg->bitrate = 2000 * 1000;
	rc_cfg->frame_rate = 30;
	return VC_OK;
}

enum vc_ret_e  jpege_deinit(void *ctx)
{
	/*no pointer, so do nothing*/
	return VC_OK;
}

static enum vc_ret_e  set_jpeg_enc_info(struct jpeg_enc_info_s *enc_info, enum jpg_command_e cmd, void *param)
{
	switch (cmd) {
	case ENABLE_JPG_ROTATION: {
		enc_info->rotation_enable = 1;
	} break;
	case DISABLE_JPG_ROTATION: {
		enc_info->rotation_enable = 0;
	} break;
	case ENABLE_JPG_MIRRORING: {
		enc_info->mirror_enable = 1;
	} break;
	case DISABLE_JPG_MIRRORING: {
		enc_info->mirror_enable = 0;
	} break;
	case SET_JPG_MIRROR_DIRECTION: {
		enum jpg_mirror_direction_e mir_dir;

		if (param == 0) {
			return VC_ERR_ENC_INIT;
		}
		mir_dir = *(enum jpg_mirror_direction_e *)param;
		if (!(MIRDIR_NONE <= mir_dir && mir_dir <= MIRDIR_HOR_VER)) {
			return VC_ERR_ENC_INIT;
		}
		enc_info->mirror_direction = mir_dir;
	} break;
	case SET_JPG_ROTATION_ANGLE: {
		int angle;

		if (param == 0) {
			return VC_ERR_ENC_INIT;
		}
		angle = *(int *)param;
		if (angle != 0 && angle != 90 && angle != 180 && angle != 270) {
			return VC_ERR_ENC_INIT;
		}
		if (enc_info->initial_info_obtained &&
		    (angle == 90 || angle == 270)) {
			return VC_ERR_ENC_INIT;
		}
		enc_info->rotation_angle = angle;
	} break;
	case ENC_JPG_GET_HEADER: {
		if (param == 0) {
			return VC_ERR_ENC_INIT;
		}

		enc_info->para_set = (struct jpg_enc_param_set_s *)param;
		break;
	}
	case SET_JPG_USE_PARTIAL_MODE: {
		int enable;
		enable = *(int *)param;
		enc_info->use_partial = enable;

		break;
	}
	case SET_JPG_PARTIAL_FRAME_NUM: {
		int frame;
		frame = *(int *)param;
		enc_info->partial_buf_num = frame;

		break;
	}
	case SET_JPG_PARTIAL_LINE_NUM: {
		int line;
		line = *(int *)param;
		enc_info->partial_line_num = line;

		break;
	}
	case SET_JPG_ENCODE_NEXT_LINE: {
		// TODO: if need?
		// JpuWriteReg(MJPEG_PIC_START_REG, (1 << JPG_START_PARTIAL));
		break;
	}
	case SET_JPG_USE_STUFFING_BYTE_FF: {
		int enable;
		enable = *(int *)param;
		enc_info->stuff_byte_enable = enable;
		break;
	}
	default:
		return VC_ERR_ENC_INIT;
	}
	return VC_OK;
}

static int set_jpeg_initial_info(struct jpeg_enc_info_s *enc_info)
{
	struct jpg_enc_initial_info_s *info = &enc_info->initial_info;

	if (info == 0) {
		return VC_ERR_ENC_INIT;
	}

	if (enc_info->initial_info_obtained) {
		return VC_ERR_ENC_INIT;
	}

	if (enc_info->source_format == JPEG_FORMAT_400) {
		enc_info->comp_info[1] = 0;
		enc_info->comp_info[2] = 0;
	} else {
		enc_info->comp_info[1] = 5;
		enc_info->comp_info[2] = 5;
	}

	if (enc_info->source_format == JPEG_FORMAT_400)
		enc_info->comp_num = 1;
	else
		enc_info->comp_num = 3;

	if (enc_info->source_format == JPEG_FORMAT_420) {
		enc_info->mcu_block_num = 6;
		enc_info->comp_info[0] = 10;
		enc_info->bus_req_num = 2;
	} else if (enc_info->source_format == JPEG_FORMAT_422) {
		enc_info->mcu_block_num = 4;
		enc_info->bus_req_num = 3;
		enc_info->comp_info[0] = 9;
	} else if (enc_info->source_format == JPEG_FORMAT_224) {
		enc_info->mcu_block_num = 4;
		enc_info->bus_req_num = 3;
		enc_info->comp_info[0] = 6;
	} else if (enc_info->source_format == JPEG_FORMAT_444) {
		enc_info->mcu_block_num = 3;
		enc_info->comp_info[0] = 5;
		enc_info->bus_req_num = 4;
	} else if (enc_info->source_format == JPEG_FORMAT_400) {
		enc_info->mcu_block_num = 1;
		enc_info->bus_req_num = 4;
		enc_info->comp_info[0] = 5;
	}

	info->min_frame_buffer_count = 0;
	info->color_components = enc_info->comp_num;

	enc_info->initial_info_obtained = 1;

	return 0;
}

static enum vc_ret_e setup_jpeg_config(struct vc_enc_set_cfg_s *cfg)
{
	struct jpg_enc_param_set_s enc_header_param = { 0 };
	int use_partial_mode = 0;
	int partial_buf_num = 1;
	int partial_height = HEIGHT_BUFFER_SIZE;
	int i;
	unsigned int framebuf_width = 0;
	unsigned int framebuf_stride = 0;
	int src_frame_format = 0;
	unsigned int frame_buf_format = JPEG_FORMAT_420;
	int frame_format = 2;
	struct jpeg_enc_info_s *enc_info = &cfg->codec.jpeg.enc_info;
	struct vc_enc_prep_cfg_s *prep = &cfg->prep;
	struct vc_enc_rc_cfg_s *rc = &cfg->rc;

	for (i = 0; i < 4; i++) {
		enc_info->qmat_tab_ptr[i] = enc_info->open_param.qmat_tab[i];
		enc_info->huff_val_ptr[i] = enc_info->open_param.huff_val[i];
		enc_info->huff_bits_ptr[i] = enc_info->open_param.huff_bits[i];
	}

	enc_info->open_param.pic_width = prep->width;
	enc_info->open_param.pic_height = prep->height;
	enc_info->source_format = prep->format.jpg_format.source_fromat;
	enc_info->packed_format = prep->format.jpg_format.packed_format;
	enc_info->chroma_interleave = prep->format.jpg_format.chroma_interleave;

	if (PACKED_FORMAT_444_RGB == enc_info->packed_format) {
		enc_info->open_param.rgb_packed = 1;
		enc_info->open_param.packed_format = PACKED_FORMAT_444;
	}
	enc_info->open_param.bitrate = rc->bitrate;
	enc_info->open_param.framerate = rc->frame_rate;
	enc_info->open_param.quality = rc->i_qp;

	/* set bit endian order */
	enc_info->stream_endian = enc_info->open_param.stream_endian;
	enc_info->frame_endian = enc_info->open_param.frame_endian;
	enc_info->open_param.chroma_interleave = enc_info->chroma_interleave;

	// Picture size alignment
	if (enc_info->source_format == JPEG_FORMAT_420 ||
		enc_info->source_format == JPEG_FORMAT_422)
		enc_info->aligned_width = ((enc_info->open_param.pic_width + 15) >> 4) << 4;
	else
		enc_info->aligned_width = ((enc_info->open_param.pic_width + 7) >> 3) << 3;

	if (enc_info->source_format == JPEG_FORMAT_420 ||
		enc_info->source_format == JPEG_FORMAT_224)
		enc_info->aligned_height = ((enc_info->open_param.pic_height + 15) >> 4)
					<< 4;
	else
		enc_info->aligned_height = ((enc_info->open_param.pic_height + 7) >> 3) << 3;

	enc_info->comp_info_tab_ptr[0] = s_jpu_comp_info_table[frame_format];
	enc_info->comp_info_tab_ptr[1] = enc_info->comp_info_tab_ptr[0] + 6;
	enc_info->comp_info_tab_ptr[2] = enc_info->comp_info_tab_ptr[1] + 6;
	enc_info->comp_info_tab_ptr[3] = enc_info->comp_info_tab_ptr[2] + 6;

	if (enc_info->open_param.packed_format == PACKED_FORMAT_444 &&
		enc_info->source_format != JPEG_FORMAT_444) {
		vc_err_f("Invalid packed format\n");
	}
	enc_info->packed_format = enc_info->open_param.packed_format;

	if ((prep->mirroring != 0) ||
		(prep->rotation != 0)) {
		set_jpeg_enc_info(enc_info, ENABLE_JPG_ROTATION, 0);
		set_jpeg_enc_info(enc_info, ENABLE_JPG_MIRRORING, 0);
		set_jpeg_enc_info(enc_info, SET_JPG_ROTATION_ANGLE,
				&prep->rotation);
		set_jpeg_enc_info(enc_info, SET_JPG_MIRROR_DIRECTION,
				&prep->rotation);
	}
	set_jpeg_enc_info(enc_info, SET_JPG_USE_PARTIAL_MODE, &use_partial_mode);
	set_jpeg_enc_info(enc_info, SET_JPG_PARTIAL_FRAME_NUM, &partial_buf_num);
	set_jpeg_enc_info(enc_info, SET_JPG_PARTIAL_LINE_NUM, &partial_height);

	set_jpeg_initial_info(enc_info);

	src_frame_format = enc_info->open_param.source_format;
	if ((prep->rotation == VC_ENC_ROT_90) ||
		(prep->rotation == VC_ENC_ROT_270))
		frame_buf_format =
			(src_frame_format == JPEG_FORMAT_422) ? JPEG_FORMAT_224 :
			(src_frame_format == JPEG_FORMAT_224) ? JPEG_FORMAT_422 :
								src_frame_format;
	else
		frame_buf_format = src_frame_format;
	if (frame_buf_format == JPEG_FORMAT_420 || frame_buf_format == JPEG_FORMAT_422)
		framebuf_width = (((enc_info->open_param.pic_width + 15) >> 4) << 4);
	else
		framebuf_width = (((enc_info->open_param.pic_width + 7) >> 3) << 3);

	framebuf_stride = framebuf_width;
	if (enc_info->open_param.packed_format >= PACKED_FORMAT_422_YUYV &&
		enc_info->open_param.packed_format <= PACKED_FORMAT_422_VYUY) {
		framebuf_stride = framebuf_stride * 2;
		frame_buf_format = JPEG_FORMAT_422;
		if ((prep->rotation == VC_ENC_ROT_90) ||
			 (prep->rotation  == VC_ENC_ROT_270))
			frame_buf_format = JPEG_FORMAT_224;
	} else if (enc_info->open_param.packed_format == PACKED_FORMAT_444) {
		framebuf_stride = framebuf_stride * 3;
		frame_buf_format = JPEG_FORMAT_444;
	}
	enc_info->framebuf_stride = framebuf_stride;
	// Write picture header
	if (ENC_HEADER_MODE_NORMAL == enc_info->enc_header_mode) {
		enc_header_param.size = CVI_STREAM_BUF_SIZE;
		enc_header_param.header_mode =
			ENC_HEADER_MODE_NORMAL; // Encoder header disable/enable
		// control. Annex:A 1.2.3 item 13
		enc_header_param.quant_mode = JPG_TBL_NORMAL; // JPG_TBL_MERGE  //
			// Merge quantization
			// table.
			// Annex:A 1.2.3 item
			// 7
		enc_header_param.huff_mode = JPG_TBL_NORMAL; // JPG_TBL_MERGE
			// //Merge huffman
			// table.
			// Annex:A 1.2.3 item
			// 6
		enc_header_param.disable_app_marker = 0; // Remove APPn. Annex:A
			// item 11

		if (enc_header_param.header_mode == ENC_HEADER_MODE_NORMAL) {
			// make picture header
			set_jpeg_enc_info(
				enc_info, ENC_JPG_GET_HEADER,
				&enc_header_param); // return exact header size
		}
	}
	return 1;
}
enum vc_ret_e  jpege_start(void *ctx, struct hal_enc_task_s *task)
{
	struct jpege_ctx_s *p = (struct jpege_ctx_s *)ctx;
	struct vc_enc_set_cfg_s *cfg = p->cfg;
	struct jpeg_enc_info_s *enc_info = &cfg->codec.jpeg.enc_info;

	if (!p->init_cfg_done ||
		(cfg->prep.format.jpg_format.source_fromat != task->frame->format) ||
		(cfg->prep.format.jpg_format.packed_format != task->frame->packed_format) ||
		(cfg->prep.format.jpg_format.chroma_interleave !=
			task->frame->chroma_interleave) ||
		(cfg->prep.width != enc_info->open_param.pic_width) ||
		(cfg->prep.height != enc_info->open_param.pic_height)) {
		cfg->prep.format.jpg_format.source_fromat = task->frame->format;
		cfg->prep.format.jpg_format.packed_format = task->frame->packed_format;
		cfg->prep.format.jpg_format.chroma_interleave = task->frame->chroma_interleave;
		setup_jpeg_config(cfg);
		p->init_cfg_done = 1;
	}
	return VC_OK;
}

static enum vc_ret_e jpege_proc_codec_cfg(struct vc_enc_jpeg_cfg_s *dst, struct vc_enc_jpeg_cfg_s *src)
{

	return VC_OK;
}
enum vc_ret_e  jpege_proc_cfg(void *ctx, enum enc_cmd_e cmd, void *param)
{
	struct jpege_ctx_s *p = (struct jpege_ctx_s *)ctx;
	struct vc_enc_set_cfg_s *cfg = p->cfg;
	enum vc_ret_e ret = VC_OK;

	switch (cmd) {
	case ENC_SET_CODEC_CFG: {
		struct vc_enc_codec_cfg_s *codec = (struct vc_enc_codec_cfg_s *)param;
		ret = jpege_proc_codec_cfg(&cfg->codec.jpeg, &codec->jpeg);
	} break;
	default:
		vc_err("no cmd %08x found can't config\n", cmd);
		break;
	}
	return ret;

	return VC_OK;
}

enum vc_ret_e  jpege_add_sei(void *ctx, struct vc_packet_s *pkt, int *length,
	unsigned char uuid[16], const void *data, int size)
{
	struct jpege_ctx_s *p = (struct jpege_ctx_s *)ctx;
	struct vc_enc_set_cfg_s *cfg = p->cfg;
	unsigned int *len = &cfg->codec.jpeg.enc_info.user_data_len;
	unsigned char *dst = cfg->codec.jpeg.enc_info.user_data;

	if (*len + USER_DATA_MARKER_CODE_SIZE +
			USER_DATA_LENGTH_CODE_SIZE + size > cfg->user_data_buf_size) {
		vc_err("not enough user data buf left\n");
		return VC_NOK;
	}
	dst = dst + *len;
	*(dst++) = (USER_DATA_MARKER >> 8) & 0xFF;
	*(dst++) = USER_DATA_MARKER & 0xFF;
	*(dst++) = ((USER_DATA_LENGTH_CODE_SIZE + size) >> 8) & 0xFF;
	*(dst++) = (USER_DATA_LENGTH_CODE_SIZE + size) & 0xFF;
	osal_memcpy(dst, data, size);

	*len += (USER_DATA_MARKER_CODE_SIZE + USER_DATA_LENGTH_CODE_SIZE
			+ size);
	return VC_OK;
}

const struct enc_codec_api_s api_jpege = {
	.name = "jpege_syntax",
	.coding = CODEC_JPEG,
	.ctx_size = sizeof(struct jpege_ctx_s),
	.flag = 0,
	.init = jpege_init,
	.deinit = jpege_deinit,
	.proc_cfg = jpege_proc_cfg,
	.code_hdr = NULL,
	.start_one_frame = jpege_start,
	.add_prefix = jpege_add_sei,
};