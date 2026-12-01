/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H2645_TYPE__H__
#define __H2645_TYPE__H__

#define MAX_FRAME_BUFFER 8
#define MAX_NUM_REF_PICS 16
#define CHROMA_WEIGHT_FRAC_BIT 5
#define REF_PIC_LIST_NUM_IDX 32

enum ChromaFormat {
	CHROMA_400        = 0,
	CHROMA_420        = 1,
	CHROMA_422        = 2,
	CHROMA_444        = 3,
	NUM_CHROMA_FORMAT = 4
};

/// supported slice type
enum slice_type_e {
	B_SLICE               = 0,
	P_SLICE               = 1,
	I_SLICE               = 2,
	NUMBER_OF_SLICE_TYPES = 3
};

enum RefPicList {
	REF_PIC_LIST_0               = 0,   ///< reference list 0
	REF_PIC_LIST_1               = 1,   ///< reference list 1
	NUM_REF_PIC_LIST_01          = 2,
	REF_PIC_LIST_X               = 100  ///< special mark
};

enum ComponentID {
	COMPONENT_Y       = 0,
	COMPONENT_Cb      = 1,
	COMPONENT_Cr      = 2,
	MAX_NUM_COMPONENT = 3
};

enum symbol_mode_e {
	CAVLC,
	CABAC
};

struct PicRefInfo {
	int poc;
	int num_ref_idx[NUM_REF_PIC_LIST_01];    //  for multiple reference of current slice
	int ref_poc[NUM_REF_PIC_LIST_01][MAX_NUM_REF_PICS + 1];
	enum slice_type_e slice_type;
};

union NaluHeader {
	struct {
		unsigned short nuh_temporal_id_plus1:3;
		unsigned short nuh_layer_id:6;
		unsigned short nal_unit_type:6;
		unsigned short forbidden_zero_bit:1;
	};
	unsigned short val;
};

#define IS_INTRA(type) (type == I_SLICE)
#define IS_INTER_B(type) (type == B_SLICE)
#define IS_INTER_P(type) (type == P_SLICE)

#endif /*__H2645_TYPE__H__*/
