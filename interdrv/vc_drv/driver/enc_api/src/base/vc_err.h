/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_ERR_H__
#define __VC_ERR_H__

#define CVI_OK                   0
#define CVI_SUCCESS              0

enum vc_ret_e {
	VC_SUCCESS                 = 0,
	VC_OK                      = 0,

	VC_NOK                     = -1,
	VC_ERR_UNKNOW              = -2,
	VC_ERR_NULL_PTR            = -3,
	VC_ERR_MALLOC              = -4,
	VC_ERR_OPEN_FILE           = -5,
	VC_ERR_VALUE               = -6,
	VC_ERR_READ_BIT            = -7,
	VC_ERR_TIMEOUT             = -8,
	VC_ERR_PERM                = -9,

	VC_ERR_ENC_INIT            = -10,
	VC_ERR_ENC_OPEN            = -11,
	VC_ERR_ENC_USER_DATA       = -12,
	VC_ERR_ENC_H264_ENTROPY    = -13,
	VC_ERR_ENC_H264_TRANS      = -14,
	VC_ERR_ENC_H265_TRANS      = -15,
	VC_ERR_ENC_IS_SUPER_FRAME  = -16,
	VC_ERR_ENC_H264_VUI        = -17,
	VC_ERR_ENC_H265_VUI        = -18,
	VC_ERR_ENC_H264_SPLIT      = -19,
	VC_ERR_ENC_H265_SPLIT      = -20,
	VC_ERR_ENC_H264_DBLK       = -21,
	VC_ERR_ENC_H265_DBLK       = -22,
	VC_ERR_ENC_H264_INTRA_PRED = -23,
	VC_ERR_ENC_H265_SAO        = -24,
	VC_ERR_ENC_H265_PU         = -25,
	VC_ERR_ENC_HW_CFG          = -26,
	VC_ERR_ENC_JPEG_QUALITY     = -27,
	VC_ERR_ENC_JPEG_MCU_PER_ECS = -28,
	VC_ERR_ENC_JPEG_SBM_ENABLE  = -29,
	VC_ERR_BS_OVERFLOW          = -30,
	VC_ERR_ENC_DEBREATH_EFFECT  = -31,
	VC_DROP_FRAM                = -40,
};

#endif /*__VC_ERR_H__*/
