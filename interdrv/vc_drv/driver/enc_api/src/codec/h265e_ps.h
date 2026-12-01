/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H265E_PS__H__
#define __H265E_PS__H__
#include "h2645_type.h"
#include "h265_type.h"

/*
 * H.265 profile, tier, and level information
 * Describes codec capabilities and constraints
 */
struct ProfileTierLevel {
	int profile_space;                           /* Profile space (0=main, 1=reserved) */
	enum LEVEL_TIER tier_flag;                   /* Tier flag (main/high) */
	enum LEVEL_NAME level_idc;                   /* Level index (1.0 ~ 8.2) */
	enum PROFILE_NAME profile_idc;               /* Profile (main, main10, etc) */
	unsigned char profile_compatibility_flag[32];/* Profile compatibility flags (32 bits) */
	unsigned char progressive_source_flag;       /* Progressive source (1=yes, 0=no) */
	unsigned char interlaced_source_flag;        /* Interlaced source (1=yes, 0=no) */
	unsigned char non_packed_constraint_flag;    /* Non-packed constraint (1=constraint, 0=no) */
	unsigned char frame_only_constraint_flag;    /* Frame-only constraint (1=yes, 0=no) */
};

/*
 * H.265 profile/tier/level for general and sub-layers
 * Specifies codec capabilities for video hierarchy
 */
struct TComPTL {
	struct ProfileTierLevel general_ptl;         /* General PTL info */
	struct ProfileTierLevel sub_layer_ptl[6];    /* Sub-layer PTL info (up to 6 layers) */
	unsigned char sub_layer_profile_present_flag[6]; /* Sub-layer profile present flags */
	unsigned char sub_layer_level_present_flag[6];   /* Sub-layer level present flags */
};

/*
 * H.265 Video Parameter Set (VPS)
 * Highest level of parameter hierarchy, defines temporal layer capabilities
 */
struct h265e_vps_s {
	int vps_video_parameter_set_id;              /* VPS ID (0~15) */
	unsigned int vps_max_sub_layers_minus1;      /* Max temporal sub-layers (0~6, actual layers = value + 1) */

	/* Decoded picture buffer (DPB) configuration for each temporal layer */
	unsigned int vps_max_dec_pic_buffering_minus1[MAX_TLAYER];  /* DPB size - 1 for each layer */
	unsigned int vps_num_reorder_pics[MAX_TLAYER];              /* Reorder pictures count for each layer */
	unsigned int vps_max_latency_increase_plus1[MAX_TLAYER];    /* Max latency increase + 1 for each layer */

	unsigned char layer_id_included_flag[MAX_VPS_OP_SETS_PLUS1]
	[MAX_VPS_NUH_RESERVED_ZERO_LAYER_ID_PLUS1];     /* Layer ID inclusion flags for operation points */

	unsigned int vps_max_nuh_reserved_zero_layer_id; /* Max layer ID value */
	unsigned int vps_num_hrd_parameters;             /* Number of HRD parameter sets */
	unsigned int vps_max_op_sets_minus1;             /* Max operation sets - 1 */
	int vps_timing_info_present_flag;                /* Timing info present (1=yes, 0=no) */
	unsigned int vps_num_units_in_tick;              /* Time unit count in one tick */
	unsigned int vps_time_scale;                     /* Time scale (ticks per second) */
	unsigned char  vps_poc_proportional_to_timing_flag;  /* POC proportional to timing (1=yes, 0=no) */
	int vps_num_ticks_poc_diff_one_minus1;           /* POC tick difference - 1 */
	int vps_temporal_id_nesting_flag;                /* Temporal ID nesting (1=yes, 0=no) */
	struct TComPTL pc_ptl;                           /* Profile/tier/level info */
};

/*
 * Conformance window cropping information
 * Defines the visible picture area within the decoded frame
 */
struct ConformanceWindow {
	int conformance_window_flag;                 /* Window enabled (1=yes, 0=no) */
	int conf_win_left_offset;                    /* Left crop offset (luma samples) */
	int conf_win_right_offset;                   /* Right crop offset (luma samples) */
	int conf_win_top_offset;                     /* Top crop offset (luma samples) */
	int conf_win_bottom_offset;                  /* Bottom crop offset (luma samples) */
};

/*
 * Reference picture set information
 * Describes short-term and long-term reference pictures
 */
struct ref_picture_set_s {
	/* Inter RPS prediction */
	int delta_ridx_minus1;                       /* Reference RPS index - 1 */
	int delta_rps;                               /* Delta POC of current RPS vs reference RPS */
	int num_ref_idc;                             /* Number of reference IDC entries */
	int ref_idc[MAX_NUM_REF_PICS + 1];           /* Reference IDC (0=not used, 1=negative, 2=positive, 3=long-term) */

	/* Long-term reference info */
	unsigned int check_lt_msb[MAX_NUM_REF_PICS]; /* Long-term MSB check flags */
	int poc_lsblt[MAX_NUM_REF_PICS];             /* Long-term POC LSB (least significant bits) */
	int delta_poc_msb_cycle_lt[MAX_NUM_REF_PICS]; /* Long-term POC MSB cycle difference */
	unsigned int delta_poc_msb_present_flag[MAX_NUM_REF_PICS]; /* Long-term MSB present flags */

	/* Picture count and delta POC arrays */
	int num_of_pictures;                         /* Total picture count in this RPS */
	int num_negative_pics;                       /* Count of negative delta-POC pictures (past) */
	int num_positive_pics;                       /* Count of positive delta-POC pictures (future) */
	int num_long_term_pics;                      /* Count of long-term reference pictures */
	int delta_poc[MAX_NUM_REF_PICS];             /* Delta POC values for each picture */
	unsigned int used[MAX_NUM_REF_PICS];         /* Used in current reference list flag */
	unsigned int refed[MAX_NUM_REF_PICS];        /* Referenced by this RPS flag */
	int poc[MAX_NUM_REF_PICS];                   /* Picture order count values */
	int real_poc[MAX_NUM_REF_PICS];              /* Actual/real POC (accounting for wrapping) */

	/* Inter RPS prediction state */
	unsigned int inter_rps_prediction;           /* Inter RPS prediction enabled (1=yes, 0=no) */
	int number_of_negative_pictures;             /* Negative pictures from inter RPS prediction */
	int number_of_positive_pictures;             /* Positive pictures from inter RPS prediction */
};

/*
 * Reference picture set list
 * Container for all short-term reference picture sets in a sequence
 */
struct RPSList {
	int num_short_term_ref_pic_sets;             /* Number of short-term RPS defined */
	struct ref_picture_set_s rps[MAX_RPS_SET];   /* Array of RPS structures */
};

/*
 * Reference picture list modification flags
 * Allows reordering of L0 and L1 reference lists per slice
 */
struct rpl_modification_s {
	unsigned int rpl_modification_flag_l0;       /* L0 list modification enabled (1=yes, 0=no) */
	unsigned int rpl_modification_flag_l1;       /* L1 list modification enabled (1=yes, 0=no) */
	unsigned int ref_pic_set_idx_l0[REF_PIC_LIST_NUM_IDX]; /* Reordered L0 reference indices */
	unsigned int ref_pic_set_idx_l1[REF_PIC_LIST_NUM_IDX]; /* Reordered L1 reference indices */
};

/*
 * H.265 VUI (Video Usability Information) parameter set
 * Specifies video format, display characteristics, and restrictions
 */
struct h265_vui_param_set {
	/* Aspect ratio and display information */
	unsigned char aspect_ratio_info_present_flag;       /* Aspect ratio present (1=yes, 0=no) */
	unsigned char overscan_info_present_flag;           /* Overscan info present (1=yes, 0=no) */
	unsigned char overscan_appropriate_flag;            /* Overscan appropriate (1=yes, 0=no) */
	unsigned char video_signal_type_present_flag;       /* Video signal type present (1=yes, 0=no) */
	unsigned char video_full_range_flag;                /* Full range (1=full, 0=limited) */
	unsigned char colour_description_present_flag;      /* Color description present (1=yes, 0=no) */
	unsigned char chroma_loc_info_present_flag;         /* Chroma location info present (1=yes, 0=no) */
	unsigned char neutral_chroma_indication_flag;       /* Neutral chroma (1=yes, 0=no) */
	unsigned char field_seq_flag;                       /* Field sequence (1=yes, 0=no) */
	unsigned char default_display_window_flag;          /* Default display window (1=yes, 0=no) */

	/* Timing information */
	unsigned char vui_timing_info_present_flag;         /* Timing info present (1=yes, 0=no) */
	unsigned char vui_poc_proportional_to_timing_flag;  /* POC proportional to timing (1=yes, 0=no) */
	unsigned char frame_field_info_present_flag;        /* Frame/field info present (1=yes, 0=no) */

	/* HRD and restriction information */
	unsigned char hrd_parameters_present_flag;          /* HRD parameters present (1=yes, 0=no) */
	unsigned char bitstream_restriction_flag;           /* Bitstream restrictions (1=yes, 0=no) */
	unsigned char tiles_fixed_structure_flag;           /* Tiles have fixed structure (1=yes, 0=no) */
	unsigned char motion_vectors_over_pic_boundaries_flag; /* MVs can cross picture boundaries (1=yes, 0=no) */
	unsigned char restricted_ref_pic_lists_flag;        /* Restricted reference lists (1=yes, 0=no) */

	/* Aspect ratio and dimension values */
	int aspect_ratio_idc;                               /* Aspect ratio IDC (0=unspecified, 255=extended) */
	int sar_width;                                      /* Sample aspect ratio width (extended SAR) */
	int sar_height;                                     /* Sample aspect ratio height (extended SAR) */

	/* Color information */
	int video_format;                                   /* Video format (0=component, 1=PAL, 2=NTSC, 3=SECAM) */
	int colour_primaries;                               /* Color primaries standard */
	int transfer_characteristics;                       /* Transfer characteristics */
	int matrix_coefficients;                            /* Matrix coefficients for color conversion */

	/* Chroma sample location */
	int chroma_sample_loc_type_top_field;              /* Chroma location top field (0~5) */
	int chroma_sample_loc_type_bottom_field;           /* Chroma location bottom field (0~5) */

	/* Default display window offsets */
	unsigned int def_disp_win_left_offset;             /* Left offset (luma samples) */
	unsigned int def_disp_win_right_offset;            /* Right offset (luma samples) */
	unsigned int def_disp_win_top_offset;              /* Top offset (luma samples) */
	unsigned int def_disp_win_bottom_offset;           /* Bottom offset (luma samples) */

	/* Timing parameters */
	unsigned int vui_num_units_in_tick;                /* Clock units per time unit */
	unsigned int vui_time_scale;                       /* Time scale (ticks per second) */
	unsigned int vui_num_ticks_poc_diff_one_minus1;    /* POC tick difference - 1 */

	/* Restriction parameters */
	int min_spatial_segmentation_idc;                  /* Minimum spatial segmentation (0~4095) */
	int max_bytes_per_pic_denom;                       /* Maximum bytes per picture denominator */
	int max_bits_per_mincu_denom;                      /* Maximum bits per min CU denominator */
	int log2_max_mv_length_horizontal;                 /* Log2 of max horizontal MV length */
	int log2_max_mv_length_vertical;                   /* Log2 of max vertical MV length */
};
/*
 * H.265 Sequence Parameter Set (SPS)
 * Sequence-level parameters defining picture format and decoding capabilities
 */
struct h265e_sps_s {
	/* VPS and SPS IDs */
	int vps_video_parameter_set_id;                     /* Reference to VPS (0~15) */
	int sps_seq_parameter_set_id;                       /* SPS ID (0~31) */

	/* Temporal hierarchy */
	unsigned int sps_max_sub_layers_minus1;             /* Max temporal sub-layers - 1 (0~6) */
	unsigned int sps_max_dec_pic_buffering_minus1[MAX_TLAYER];  /* DPB size - 1 for each layer */
	unsigned int sps_num_reorder_pics[MAX_TLAYER];      /* Reorder picture count for each layer */
	unsigned int sps_max_latency_increase_plus1[MAX_TLAYER];    /* Max latency increase + 1 for each layer */

	/* Profile and level information */
	int sps_temporal_id_nesting_flag;                   /* Temporal ID nesting (1=yes, 0=no) */
	struct TComPTL pc_ptl;                              /* Profile/tier/level information */

	/* Picture format and resolution */
	enum ChromaFormat chroma_format_idc;                /* Chroma format (0=4:0:0, 1=4:2:0, 2=4:2:2, 3=4:4:4) */
	unsigned int pic_width_in_luma_samples;             /* Picture width in luma samples */
	unsigned int pic_height_in_luma_samples;            /* Picture height in luma samples */
	struct ConformanceWindow conf_win;                  /* Cropping window information */

	/* Bit depths and precision */
	unsigned int bit_depths[2];                         /* Bit depths: [0]=luma, [1]=chroma */
	unsigned int bits_for_poc;                          /* Bits for POC calculation */

	/* Coding block and transform unit sizes */
	unsigned int max_cu_width;                          /* Maximum CU (coding unit) width */
	unsigned int max_cu_height;                         /* Maximum CU height */
	int log2_min_coding_block_size_minus3;              /* Log2 of min CB size - 3 (value + 3 = min CB size) */
	int log2_diff_max_min_coding_block_size;            /* Log2 difference between max and min CB size */
	unsigned int log2_min_transform_block_size_minus2;  /* Log2 of min TU size - 2 */
	unsigned int m_uiQuadtreeTULog2MaxSize;             /* Log2 of max TU size */
	unsigned int max_transform_hierarchy_depth_inter;   /* Max TU hierarchy depth for inter prediction */
	unsigned int max_transform_hierarchy_depth_intra;   /* Max TU hierarchy depth for intra prediction */

	/* Feature flags */
	int scaling_list_enabled_flag;                      /* Scaling list enabled (1=yes, 0=no) */
	int pcm_enable_flag;                                /* PCM (pulse code modulation) enabled (1=yes, 0=no) */
	int amp_enable_flag;                                /* AMP (asymmetric motion partition) enabled (1=yes, 0=no) */
	int sao_enable_flag;                                /* SAO (sample adaptive offset) enabled (1=yes, 0=no) */
	int pcm_loop_filter_disable_flag;                   /* Disable loop filter on PCM blocks (1=yes, 0=no) */

	/* Reference picture information */
	struct RPSList rps_list;                            /* Reference picture set list */
	int long_term_ref_pics_present_flag;                /* Long-term references present (1=yes, 0=no) */
	int sps_temporal_mvp_enable_flag;                   /* Temporal motion vector prediction enabled (1=yes, 0=no) */
	int sps_strong_intra_smoothing_enable_flag;         /* Strong intra smoothing enabled (1=yes, 0=no) */

	/* VUI parameters */
	int vui_parameters_present_flag;                    /* VUI parameters present (1=yes, 0=no) */

	/* PCM parameters */
	unsigned int pcm_log2_max_size;                     /* Log2 of maximum PCM block size */
	unsigned int pcm_log2_min_size;                     /* Log2 of minimum PCM block size */

	/* Long-term reference picture configuration */
	unsigned int num_long_term_ref_pic_sps;            /* Number of long-term reference pictures in SPS */
	unsigned int lt_ref_pic_poc_lsb_sps[MAX_LSB_NUM];   /* POC LSB values for long-term references */
	unsigned char  used_by_curr_pic_lt_sps_flag[MAX_LSB_NUM]; /* Used by current picture flags */

	struct h265_vui_s *vui;                             /* Pointer to VUI parameter set */
};

/*
 * H.265 Picture Parameter Set (PPS)
 * Picture-level parameters defining slice-independent coding properties
 */
struct h265e_pps_s {
	/* Parameter set IDs */
	int sps_seq_parameter_set_id;                       /* Reference to SPS (0~31) */
	int pps_pic_parameter_set_id;                       /* PPS ID (0~63) */

	/* Merge and parallel processing */
	int log2_parallel_merge_level_minus2;               /* Log2 of parallel merge level - 2 */
	int num_ref_idx_l0_default_active;                  /* Default L0 reference list size */
	int num_ref_idx_l1_default_active;                  /* Default L1 reference list size */

	/* Quantization parameters */
	int pic_init_qp_minus26;                            /* Initial QP - 26 (range: -26 to 25) */
	int use_dealt_qp;                                   /* Use delta QP flag (1=yes, 0=no) */
	int max_cu_qp_dealt_depth;                          /* Max CU depth for delta QP */
	int pps_cb_qp_offset;                               /* Cb QP offset (-12 to 12) */
	int pps_cr_qp_offset;                               /* Cr QP offset (-12 to 12) */
	int pps_beta_offset_div2;                           /* Deblocking beta offset / 2 (-6 to 6) */
	int pps_tc_offset_div2;                             /* Deblocking tc offset / 2 (-6 to 6) */

	/* Slice and entropy coding flags */
	unsigned char dependent_slice_segments_enable_falg;  /* Dependent slice segments enabled (1=yes, 0=no) */
	unsigned char output_flag_present_flag;              /* Output flag in slice header (1=yes, 0=no) */
	unsigned char num_extra_slice_header_bits;           /* Number of extra slice header bits (0~2) */
	unsigned char sign_data_hiding_enabled_flag;         /* Sign data hiding enabled (1=yes, 0=no) */
	unsigned char cabac_init_present_flag;               /* CABAC initialization value present (1=yes, 0=no) */

	/* Coding restrictions */
	unsigned char constrained_intra_pred;                /* Constrained intra prediction (1=yes, 0=no) */
	unsigned char use_transform_skip;                    /* Transform skip enabled (1=yes, 0=no) */
	unsigned char pps_slice_chroma_qp_offsets_present_flag; /* Chroma QP offsets in slice (1=yes, 0=no) */

	/* Weighted prediction */
	unsigned char weighted_pred_flag;                    /* Weighted prediction in P slices (1=yes, 0=no) */
	unsigned char weighted_bipred_flag;                  /* Weighted bi-prediction in B slices (1=yes, 0=no) */

	/* Quantization bypass */
	unsigned char transquant_bypass_enable_flag;         /* Transquant bypass enabled (1=yes, 0=no) */

	/* Tile and slice segmentation */
	unsigned char tiles_enabled_flag;                    /* Tiles enabled (1=yes, 0=no) */
	unsigned char entropy_coding_sync_enabled_flag;      /* Entropy coding synchronization (1=yes, 0=no) */
	unsigned char loop_filter_across_slices_enabled_flag; /* Loop filter across slices (1=yes, 0=no) */

	/* Deblocking filter */
	unsigned char deblocking_filter_control_present_flag; /* Deblocking filter control present (1=yes, 0=no) */
	unsigned char deblocking_filter_override_enabled_flag; /* Deblocking filter override in slice (1=yes, 0=no) */
	unsigned char pps_deblocking_filter_disabled_flag;    /* Deblocking filter disabled (1=yes, 0=no) */

	/* Post-processing and modification */
	unsigned char pps_scaling_list_data_present_flag;    /* Scaling list present (1=yes, 0=no) */
	unsigned char lists_modification_present_flag;       /* Reference list modification present (1=yes, 0=no) */
	unsigned char slice_segment_header_extension_present_flag; /* Slice header extension (1=yes, 0=no) */

};
#endif /*__H265E_PS__H__*/
