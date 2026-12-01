/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H264E_PS__H__
#define __H264E_PS__H__

#include "h2645_type.h"
#include "h264_type.h"

#define MAX_REF_FRM_POC_CYCLE  256

/*
 * H.264 VUI (Video Usability Information) parameters
 */
struct H264eVui {
	unsigned int      vui_present;           /* VUI present flag */

	int      aspect_ratio_info_present;      /* Aspect ratio info present */
	int      aspect_ratio_idc;               /* Aspect ratio IDC */
	int      sar_width;                      /* SAR width */
	int      sar_height;                     /* SAR height */

	int      overscan_info_present;          /* Overscan info present */
	int      overscan_appropriate_flag;      /* Overscan appropriate flag */

	int      signal_type_present;            /* Signal type present */
	int      vidformat;                      /* Video format */
	int      fullrange;                      /* Full range flag */
	int      color_description_present;      /* Color description present */
	int      colorprim;                      /* Color primaries */
	int      colortrc;                       /* Color transfer characteristic */
	int      colmatrix;                      /* Color matrix coefficient */

	int      chroma_loc_info_present;        /* Chroma location info present */
	int      chroma_loc_top;                 /* Chroma location top */
	int      chroma_loc_bottom;              /* Chroma location bottom */

	int      timing_info_present;            /* Timing info present */
	unsigned int      num_units_in_tick;     /* Units in tick */
	unsigned int      time_scale;            /* Time scale */
	int      fixed_frame_rate;               /* Fixed frame rate flag */

	int      nal_hrd_parameters_present;     /* NAL HRD parameters present */
	int      vcl_hrd_parameters_present;     /* VCL HRD parameters present */

	struct {
		int  cpb_cnt;                              /* CPB count */
		int  bit_rate_scale;                       /* Bitrate scale */
		int  cpb_size_scale;                       /* CPB size scale */
		int  bit_rate_value;                       /* Bitrate value */
		int  cpb_size_value;                       /* CPB size value */
		int  bit_rate_unscaled;                    /* Unscaled bitrate */
		int  cpb_size_unscaled;                    /* Unscaled CPB size */
		int  cbr_hrd;                              /* CBR HRD flag */

		int  initial_cpb_removal_delay_length;     /* Initial CPB removal delay length */
		int  cpb_removal_delay_length;             /* CPB removal delay length */
		int  dpb_output_delay_length;              /* DPB output delay length */
		int  time_offset_length;                   /* Time offset length */
	} hrd;

	int      pic_struct_present;              /* Picture structure present */
	int      bitstream_restriction;           /* Bitstream restriction flag */
	int      motion_vectors_over_pic_boundaries; /* Motion vectors over boundaries */
	int      max_bytes_per_pic_denom;         /* Max bytes per picture denominator */
	int      max_bits_per_mb_denom;           /* Max bits per MB denominator */
	int      log2_max_mv_length_horizontal;   /* Log2 max horizontal MV length */
	int      log2_max_mv_length_vertical;     /* Log2 max vertical MV length */
	int      num_reorder_frames;              /* Number of reorder frames */
	int      max_dec_frame_buffering;         /* Max decoded frame buffering */
};

/*
 * H.264 SPS (Sequence Parameter Set) structure
 */
struct h264e_sps_s {
	int      profile_idc;                       /* Profile IDC */

	int      constrained_set0_flag;             /* Constraint flag 0 */
	int      constrained_set1_flag;             /* Constraint flag 1 */
	int      constrained_set2_flag;             /* Constraint flag 2 */
	int      constrained_set3_flag;             /* Constraint flag 3 */
	int      constrained_set4_flag;             /* Constraint flag 4 */
	int      constrained_set5_flag;             /* Constraint flag 5 */

	int      level_idc;                         /* Level IDC */
	int      sps_id;                            /* SPS ID */

	int      chroma_format_idc;                 /* Chroma format (1:4:2:0) */
	unsigned int      bit_depth_luma_minus8;    /* Luma bit depth minus 8 */
	unsigned int      bit_depth_chroma_minus8;  /* Chroma bit depth minus 8 */
	unsigned int      lossless_qpprime_flag;    /* Lossless QP prime flag */
	unsigned int      seq_scaling_matrix_present_flag; /* Scaling matrix present */
	int      seq_scaling_list_present_flag[12]; /* Scaling list present flags */
	int      scaling_list4x4[6][16];            /* 4x4 scaling matrix */
	int      scaling_list8x8[6][64];            /* 8x8 scaling matrix */
	unsigned int      use_default_scaling_matrix4x4_flag[6];  /* Use default 4x4 */
	unsigned int      use_default_scaling_matrix8x8_flag[6];  /* Use default 8x8 */
	int      log2_max_frame_num_minus4;         /* Log2 max frame number */
	int      pic_order_cnt_type;                /* POC type (0/1/2) */
	int      log2_max_poc_lsb_minus4;           /* Log2 max POC LSB (POC type 0) */

	int      num_ref_frames;                    /* Number of reference frames */
	int      offset_for_ref_frame[MAX_REF_FRM_POC_CYCLE]; /* POC offset for ref frames */
	int      num_ref_frames_in_pic_order_cnt_cycle; /* Frames in POC cycle */
	int      gaps_in_frame_num_value_allowed;   /* Allow gaps in frame numbers */
	int      offset_for_non_ref_pic;            /* POC offset for non-ref picture */
	int      delta_pic_order_always_zero_flag;  /* Delta POC always zero flag */
	int      offset_for_top_to_bottom_field;    /* POC offset top to bottom */

	int      pic_width_in_mbs_minus1;           /* Picture width in MBs minus 1 */
	int      pic_height_in_mbs_minus1;          /* Picture height in MBs minus 1 */

	int      frame_mbs_only;                    /* Frame MBs only flag */
	int      direct8x8_inference;               /* Direct 8x8 inference flag */
	int      mb_adaptive_frame_field_flag;      /* MB adaptive frame field flag */
	int      separate_colour_plane_flag;        /* Separate color plane flag */
	int      gaps_in_frame_num_value_allowed_flag; /* Gaps in frame num allowed */
	int      cropping_flag;                     /* Frame cropping flag */
	struct {
		int  left;                              /* Left cropping */
		int  right;                             /* Right cropping */
		int  top;                               /* Top cropping */
		int  bottom;                            /* Bottom cropping */
	} crop;

	struct H264eVui    vui;                     /* VUI information */
};

/*
 * H.264 PPS (Picture Parameter Set) structure
 */
struct h264e_pps_s {
	int      pps_id;                             /* PPS ID */
	int      sps_id;                             /* Reference SPS ID */

	int      entropy_coding_mode;                /* 0:CAVLC, 1:CABAC */
	int      transform_8x8_mode_flag;            /* 8x8 transform enable */

	unsigned int      pic_scaling_matrix_present_flag;  /* Scaling matrix present */
	unsigned int      pic_scaling_list_present_flag[12]; /* Scaling list present flags */
	int      scaling_list4x4[6][16];             /* 4x4 scaling matrix */
	int      scaling_list8x8[6][64];             /* 8x8 scaling matrix */
	unsigned int      use_default_scaling_matrix4x4_flag[6];  /* Use default 4x4 */
	unsigned int      use_default_scaling_matrix8x8_flag[6];  /* Use default 8x8 */

	int      bottom_field_pic_order_in_frame_present;  /* Bottom field POC present */
	int      num_slice_groups_minus1;            /* Number of slice groups minus 1 */

	int      num_ref_idx_l0_default_active_minus1;  /* Default L0 ref index count */
	int      num_ref_idx_l1_default_active_minus1;  /* Default L1 ref index count */

	int      weighted_pred_flag;                 /* Weighted prediction enable */
	int      weighted_bipred_idc;                /* Weighted bipred type */

	int      pic_init_qp_minus26;                /* Initial QP minus 26 */
	int      pic_init_qs_minus26;                /* Initial QS minus 26 */

	int      chroma_qp_index_offset;             /* Chroma QP offset */
	int      cb_qp_index_offset;                 /* Cb QP offset */
	int      cr_qp_index_offset;                 /* Cr QP offset */
	int      second_chroma_qp_index_offset_present; /* Second chroma offset present */
	int      second_chroma_qp_index_offset;      /* Second chroma QP offset */

	int      deblocking_filter_control_present_flag; /* Deblock control present */
	int      constrained_intra_pred_flag;        /* Constrained intra prediction */
	int      redundant_pic_cnt_present_flag;     /* Redundant picture count present */

	int      scaling_list_mode;                  /* Scaling list mode */
	int      use_default_scaling_matrix[H264_SCALING_MATRIX_TYPE_BUTT]; /* Use default scaling */
};

/*
 * H.264 slice header processing structures
 * 
 * Reorder and MMCO syntax are generated by DPB and attached to slice.
 * Unsupported features: Field encoding, MBAFF, B slices
 */

/* Reference Picture List Modification Operation (RPLM) */
struct H264eRplmo {
	int      modification_of_pic_nums_idc;      /* Modification operation type */
	int      abs_diff_pic_num_minus1;           /* Absolute difference of pic nums minus 1 */
	int      long_term_pic_idx;                 /* Long-term picture index */
	int      abs_diff_view_idx_minus1;          /* Absolute difference of view index */
};

/*
 * Reorder information for reference picture list
 */
struct h264e_reorder_info_s {
	int      rd_cnt;                            /* Read count */
	int      wr_cnt;                            /* Write count */
	int      size;                              /* Buffer size */
	struct H264eRplmo  ops[H264E_MAX_REFS_CNT]; /* RPLM operations */
};

/*
 * Memory Management Control Operations (MMCO) structure
 * 
 * Operation types:
 *  0 - End memory_management_control_operation loop
 *  1 - Mark short-term reference picture as "unused for reference" (uses difference_of_pic_nums_minus1)
 *  2 - Mark long-term reference picture as "unused for reference" (uses long_term_pic_num)
 *  3 - Mark short-term picture as "used for long-term reference" (uses difference_of_pic_nums_minus1 and long_term_frame_idx)
 *  4 - Specify max long-term frame index (uses max_long_term_frame_idx_plus1)
 *  5 - Mark all reference pictures as "unused for reference"
 *  6 - Mark current picture as "used for long-term reference" (uses long_term_frame_idx)
 */
struct H264eMmco {
	int      mmco;                              /* Memory management operation type */
	int      difference_of_pic_nums_minus1;     /* Pic num difference for MMCO 1/3 */
	int      long_term_pic_num;                 /* Long-term pic number for MMCO 2 */
	int      long_term_frame_idx;               /* Long-term frame index for MMCO 3/6 */
	int      max_long_term_frame_idx_plus1;     /* Max long-term index for MMCO 4 */
};

#define MAX_H264E_MMCO_CNT      8

/*
 * Decoded picture buffer reference marking information
 */
struct h264e_marking_info_s {
	int      idr_flag;                          /* IDR picture flag */
	int      no_output_of_prior_pics;           /* No output of prior pics (IDR) */
	int      long_term_reference_flag;          /* Long-term reference flag (IDR) */
	int      adaptive_ref_pic_buffering;        /* Adaptive reference buffering flag */
	int      rd_cnt;                            /* Read count */
	int      wr_cnt;                            /* Write count */
	int      size;                              /* Buffer size */
	struct H264eMmco   ops[MAX_H264E_MMCO_CNT]; /* MMCO operations */
};

#endif /*__H264E_PS__H__*/
