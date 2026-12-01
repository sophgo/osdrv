/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VC_ENC_CMD_H__
#define __VC_ENC_CMD_H__

#include "vc_cfg.h"
#include "vc_enc_ref_preset.h"

#define QP_NUM                  52
#define ROW_Q_LUT_SIZE          9
#define TC_LUT_SIZE             16
#define LUM_LUT_SIZE            5

enum vc_format_e {
	VC_FORMAT_I420,
	VC_FORMAT_NV12,
	VC_FORMAT_NV21,
	VC_FORMAT_YUV_NONE,
	VC_FORMAT_XRGB_8888,
	VC_FORMAT_XBGR_8888,
	VC_FORMAT_RGBX_8888,
	VC_FORMAT_BGRX_8888,
	VC_FORMAT_MAX
};

enum rgb2_yuv_formula_sel_e {
	BT601_FULL_YUV_LIMIT,      /* RGB [0,255] -> YUV [16,235]/[16,240] */
	BT601_FULL_YUV_FULL,       /* RGB [0,255] -> YUV [0,255] */
	BT601_LIMIT_YUV_LIMIT,     /* RGB [16,235] -> YUV [16,235]/[16,240] */
	BT601_LIMIT1_YUV_LIMIT,    /* RGB [16,235] -> YUV [16,235]/[18.5,237.5] */
	BT709_FULL_YUV_LIMIT,      /* RGB [0,255] -> YUV [16,235]/[16,240] */
	BT709_FULL_YUV_FULL,       /* RGB [0,255] -> YUV [0,255] */
	BT709_LIMIT_YUV_LIMIT,     /* RGB [16,235] -> YUV [16,235]/[18.5,237.5] */
	FORMULA_SEL_BUTT,
};

enum enc_cmd_e {
	ENC_CMD_BASE,
	ENC_SET_PREP_CFG,
	ENC_GET_PREP_CFG,
	ENC_SET_RC_CFG,
	ENC_GET_RC_CFG,
	ENC_SET_CODEC_CFG,
	ENC_GET_CODEC_CFG,
	ENC_SET_HW_PARAM_CFG,
	ENC_RESET_CHN,

	/* runtime encoder setup control */
	ENC_SET_IDR_FRAME,
	ENC_GET_SEI_DATA,
	ENC_SET_QP_RANGE,
	ENC_SET_ROI_CFG,
	ENC_GET_ROI_CFG,
	ENC_INSRT_USERDATA,
	ENC_SET_REF_CFG,
	ENC_GET_REF_CFG,
	ENC_SET_SBM_CFG,
	ENC_SET_QMAP_CFG,
	ENC_SET_FRAME_LEVEL_RC_CFG,
	ENC_CMD_END,
};
/*
 * Rate control configuration change flags
 */
enum  VC_ENC_RC_CFG_CHANGE_E {
	VC_ENC_RC_CFG_CHANGE_RC_MODE        = (1 << 0),   /* RC mode changed */
	VC_ENC_RC_CFG_CHANGE_BPS            = (1 << 1),   /* Bitrate changed */
	VC_ENC_RC_CFG_CHANGE_FPS_IN        = (1 << 2),   /* Input FPS changed */
	VC_ENC_RC_CFG_CHANGE_FPS_OUT       = (1 << 3),   /* Output FPS changed */
	VC_ENC_RC_CFG_CHANGE_GOP           = (1 << 4),   /* GOP size changed */
	VC_ENC_RC_CFG_CHANGE_SKIP_CNT      = (1 << 5),   /* Skip frame count changed */
	VC_ENC_RC_CFG_CHANGE_MAX_REENC     = (1 << 6),   /* Max re-encode changed */
	VC_ENC_RC_CFG_CHANGE_DROP_FRM      = (1 << 7),   /* Frame drop changed */
	VC_ENC_RC_CFG_CHANGE_MAX_I_PROP    = (1 << 8),   /* Max I prop changed */
	VC_ENC_RC_CFG_CHANGE_MIN_I_PROP    = (1 << 9),   /* Min I prop changed */
	VC_ENC_RC_CFG_CHANGE_INIT_IP_RATIO = (1 << 10),  /* I/P ratio changed */
	VC_ENC_RC_CFG_CHANGE_PRIORITY      = (1 << 11),  /* Priority changed */
	VC_ENC_RC_CFG_CHANGE_SUPER_FRM     = (1 << 12),  /* Super frame changed */
	/* QP-related change flags */
	VC_ENC_RC_CFG_CHANGE_QP_INIT       = (1 << 13),  /* Initial QP changed */
	VC_ENC_RC_CFG_CHANGE_QP_RANGE      = (1 << 14),  /* QP range changed */
	VC_ENC_RC_CFG_CHANGE_QP_RANGE_I    = (1 << 15),  /* I-frame QP range changed */
	VC_ENC_RC_CFG_CHANGE_QP_MAX_STEP   = (1 << 16),  /* QP max step changed */
	VC_ENC_RC_CFG_CHANGE_QP_IP         = (1 << 17),  /* I/P QP delta changed */
	VC_ENC_RC_CFG_CHANGE_QP_VI         = (1 << 18),  /* Virtual I QP changed */
	VC_ENC_RC_CFG_CHANGE_QP_ROW        = (1 << 19),  /* Row QP changed */
	VC_ENC_RC_CFG_CHANGE_QP_ROW_I      = (1 << 20),  /* Row I QP changed */
	VC_ENC_RC_CFG_CHANGE_DEBREATH      = (1 << 21),  /* De-breathe effect changed */
	VC_ENC_RC_CFG_CHANGE_HIER_QP       = (1 << 22),  /* Hierarchical QP changed */
	VC_ENC_RC_CFG_CHANGE_ST_TIME       = (1 << 23),  /* Statistic time changed */
	VC_ENC_RC_CFG_CHANGE_SMAT_CFG      = (1 << 24),  /* Smart config changed */
	VC_ENC_RC_CFG_CHANGE_JPEG_QFCAT_CFG = (1 << 25), /* JPEG QF config changed */
	VC_ENC_RC_CFG_CHANGE_ALL           = (0xFFFFFFFF),
};

struct vc_enc_rc_cfg_s {
	unsigned int  change;

	int rc_mode;
	int ip_qp_delta;
	int bg_qp_delta;
	int vi_qp_delta;
	int i_qp;
	int p_qp;
	int gop;

	int bitrate;
	int change_pos;
	int first_frmstart_qp;

	unsigned int bg_enhance_en;
	int bg_delta_qp;
	int virtual_i_period;

	int frame_rate;
	unsigned int max_i_prop;
	unsigned int min_i_prop;
	unsigned int max_qp;
	unsigned int min_qp;
	unsigned int max_i_qp;
	unsigned int min_i_qp;
	unsigned int row_qp_delta;
	unsigned int max_qfactor;
	unsigned int min_qfactor;
	// AVBR
	int min_still_percent;
	int max_still_qp;
	int motion_sensitivity;
	int avbr_frm_lost_open;
	int avbr_frm_gap;
	int avbr_pure_still_thr;

	struct frame_lost_s frame_lost;
	struct super_frame_s supr_frm;
	struct hierarchical_qp_s hierarchical_qp;
	struct smart_rc_param_s smart_rc_cfg;
	struct debreatheffect_s debreath_effect;

	int max_re_encode_times;
	int stat_time;
	struct jpeg_enc_info_s *enc_info;
};

/*
 * Hardware configuration change flags
 */
enum  vc_enc_hw_cfg_change_e {
	/* QP-related hardware config flags */
	VC_ENC_HW_CFG_CHANGE_QP_ROW        = (1 << 0),   /* Row QP changed */
	VC_ENC_HW_CFG_CHANGE_QP_ROW_I      = (1 << 1),   /* Row I QP changed */
	VC_ENC_HW_CFG_CHANGE_AQ_THRD_I     = (1 << 2),   /* AQ threshold I changed */
	VC_ENC_HW_CFG_CHANGE_AQ_THRD_P     = (1 << 3),   /* AQ threshold P changed */
	VC_ENC_HW_CFG_CHANGE_TC_QP_EN      = (1 << 4),   /* TC QP enable changed */
	VC_ENC_HW_CFG_CHANGE_LUMA_QP_EN    = (1 << 5),   /* Luma QP enable changed */
	VC_ENC_HW_CFG_CHANGE_VBC_EN        = (1 << 6),   /* VBC enable changed */
	VC_ENC_HW_CFG_CHANGE_2ND_AXI_EN    = (1 << 7),   /* 2nd AXI enable changed */
	VC_ENC_HW_CFG_CHANGE_ENABLE_FORGRND = (1 << 8),  /* Foreground enable changed */
	VC_ENC_HW_CFG_CHANGE_REC_BUF_SHARE  = (1 << 9),  /* Rec buf share changed */
	VC_ENC_HW_CFG_CHANGE_ATTACH_VB_BUF  = (1 << 10), /* Attach VB buf changed */
	VC_ENC_HW_CFG_CHANGE_AI_DQP         = (1 << 11), /* AI DQP changed */
	VC_ENC_HW_CFG_CHANGE_AI_OBJ         = (1 << 12), /* AI object changed */
	VC_ENC_HW_CFG_CHANGE_CU_CTRL        = (1 << 13), /* CU control changed */
	VC_ENC_HW_CFG_CHANGE_MOTION_QP_OFFSET = (1 << 14), /* Motion QP offset changed */
	VC_ENC_HW_CFG_CHANGE_ALL            = (0xFFFFFFFF),
};

struct ai_map_cfg_s {
	int smart_ai_en;
	int dqp_tab[128];
	char obj_idx[64];
	int obj_size;
};

struct cu_cfg_s {
	unsigned int cu_ctrl_vaild;

	unsigned int intra32_cost;
	unsigned int intra16_cost;
	unsigned int intra8_cost;
	unsigned int inter32_cost;
	unsigned int inter16_cost;
	unsigned int inter8_cost;
};

/*
 * Hardware-related rate control configuration
 * 
 * Exposes advanced features for direct hardware behavior control.
 */
struct vc_enc_hw_cfg_s {
	unsigned int                  change;
	int                  qp_delta_row;        /* QP delta between rows in P frame */
	int                  qp_delta_row_i;      /* QP delta between rows in I frame */
	int                  rc_lcu_Level_rc;     /* RC at LCU level */
	int                  tc_thrd_i[TC_LUT_SIZE];      /* TC threshold I */
	int                  tc_thrd_p[TC_LUT_SIZE];      /* TC threshold P */
	int                  tcqp_thrd[TC_LUT_SIZE + 1];  /* TCQP threshold */
	int                  lum_thrd[LUM_LUT_SIZE];      /* Luma threshold */
	int                  lumqp_delta[LUM_LUT_SIZE];   /* Luma QP delta */
	unsigned int                  row_qp_clip;
	unsigned int                  in_row_overflow_qp_delta;
	unsigned int                  bit_err_smooth_factor;
	unsigned int                  tcqp_tune_en;
	unsigned int                  lum_qp_tune_en;
	unsigned int                  force_chroma_weight;
	unsigned int                  foreground_th_bias;
	unsigned int                  enable_foreground;
	unsigned int                  set_mvdx_limit;
	unsigned int                  set_mvdy_limit;
	unsigned int                  i4_term_ratio;       /* Scale 256 */
	unsigned int                  foreground_th_gain;  /* Scale 256 */
	unsigned int                  vbc_en;
	unsigned int                  enable_2nd_axi;
	unsigned int                  rec_ref_shared_en;
	struct vb_venc_buf_cfg_s      *p_vb_venc_buf;
	unsigned int                  cmdq_en;
	struct                        ai_map_cfg_s ai_cfg;
	struct                        cu_cfg_s cu_ctrl;
	int                           motion_qp_offset;
};

/*
 * VC preprocess parameter
 */
enum  vc_enc_prep_cfg_change_e {
	VC_ENC_PREP_CFG_CHANGE_INPUT       = (1 << 0),     /* change on input config */
	VC_ENC_PREP_CFG_CHANGE_FORMAT      = (1 << 1),     /* change on format */
	/* transform parameter */
	VC_ENC_PREP_CFG_CHANGE_ROTATION    = (1 << 2),     /* change on ration */
	VC_ENC_PREP_CFG_CHANGE_MIRRORING   = (1 << 3),     /* change on mirroring */
	/* color related parameter */
	VC_ENC_PREP_CFG_CHANGE_COLOR_RANGE = (1 << 4),    /* change on color range */
	VC_ENC_PREP_CFG_CHANGE_RGB_FORMULA = (1 << 5),
	VC_ENC_PREP_CFG_CHANGE_RGB_ENDIAN = (1 << 6),

	VC_ENC_PREP_CFG_CHANGE_ALL         = (0xFFFFFFFF),
};

/*
 * input frame rotation parameter
 * 0 - disable rotation
 * 1 - 180 degree
 * 2 - 270 degree
 * 3 - 90 degree
 */
enum vc_enc_rotation_cfg_s {
	VC_ENC_ROT_0,
	VC_ENC_ROT_180,
	VC_ENC_ROT_270,
	VC_ENC_ROT_90,
	VC_ENC_ROT_BUTT
};

struct vc_enc_jpg_format_s {
	enum jpeg_frame_format_e source_fromat;
	enum packed_output_format_e packed_format;
	enum cb_cr_interLeave_e chroma_interleave;
};
struct vc_enc_format_s {
	union {
		enum vc_format_e       h26x_format;
		struct vc_enc_jpg_format_s  jpg_format;
	};
};

struct vc_enc_prep_cfg_s {
	unsigned int              change;
	int              width;                   /* Input width */
	int              height;                  /* Input height */
	int              hor_stride;              /* Horizontal stride */
	int              ver_stride;              /* Vertical stride */
	int              max_width;               /* Maximum width */
	int              max_height;              /* Maximum height */
	struct vc_enc_format_s format;            /* Input format */
	int              range;                   /* Color range */
	enum vc_enc_rotation_cfg_s rotation;      /* Image rotation */
	int              mirroring;               /* 0:none, 1:horizontal, 2:vertical */
	enum rgb2_yuv_formula_sel_e formula;      /* RGB to YUV conversion formula */
	unsigned int              rgb_endian;     /* RGB data endianness */
};

/*
 * H.264 configurable parameter changes
 */
enum  vc_enc_h264_cfg_change_e {
	VC_ENC_H264_CFG_STREAM_TYPE            = (1 << 0),  /* Stream type changed */
	VC_ENC_H264_CFG_CHANGE_PROFILE         = (1 << 1),  /* Profile/Level changed */
	VC_ENC_H264_CFG_CHANGE_ENTROPY         = (1 << 2),  /* Entropy mode changed */
	VC_ENC_H264_CFG_CHANGE_TRANS_8x8       = (1 << 4),  /* 8x8 transform changed */
	VC_ENC_H264_CFG_CHANGE_CONST_INTRA     = (1 << 5),  /* Constrained intra changed */
	VC_ENC_H264_CFG_CHANGE_CHROMA_QP       = (1 << 6),  /* Chroma QP offset changed */
	VC_ENC_H264_CFG_CHANGE_SCALING_LIST    = (1 << 7),  /* Scaling list changed */
	VC_ENC_H264_CFG_CHANGE_DBLK            = (1 << 8),  /* Deblock filter changed */
	VC_ENC_H264_CFG_CHANGE_SPLIT           = (1 << 9),  /* Slice split changed */
	VC_ENC_H264_CFG_CHANGE_VUI             = (1 << 10), /* VUI parameters changed */
	VC_ENC_H264_CFG_CHANGE_ALL             = (0xFFFFFFFF),
};

struct vc_enc_h264_cfg_s {
	unsigned int              change;
	unsigned int              poc_type;           /* POC type 0-2 */
	unsigned int              log2_max_poc_lsb;   /* Max POC LSB (used with POC type 0) */
	unsigned int              log2_max_frame_num; /* Max frame number */
	unsigned int              gaps_not_allowed;   /* Gaps in frame numbers flag */
	int              profile;                      /* 66:Baseline, 77:Main, 100:High */
	int              intra_profile;                /* Intra-only profile */
	int              level;                        /* 10-52 (range depends on profile) */
	struct h264_entropy_s      h264_entropy;       /* CAVLC/CABAC entropy mode */
	int              constrained_intra_pred_mode; /* Constrained intra prediction */
	struct h264_trans_s        h264_trans;         /* Transform configuration */
	struct h264_dblk_s          h264_dblk;         /* Deblock filter parameters */
	struct h264_vui_s           h264_vui;          /* VUI information */
	struct h264_split_s         h264_split;        /* Slice split configuration */
	int              use_longterm;                 /* Long-term reference enable */
	int              max_ltr_frames;               /* Maximum LTR frames */
	int              max_tid;                      /* Maximum temporal ID */
	int              prefix_mode;                  /* Prefix mode */
	int              base_layer_pid;               /* Base layer picture ID */
	int              dbp_size;                     /* DBP size */
};

enum vc_enc_h265_cfg_change_e {
	VC_ENC_H265_CFG_PROFILE_LEVEL_TILER_CHANGE = (1 << 0),  /* Profile/Level/Tier changed */
	VC_ENC_H265_CFG_GOP_SIZE                   = (1 << 1),  /* GOP size changed */
	VC_ENC_H265_CFG_CHANGE_DBLK                = (1 << 2),  /* Deblock filter changed */
	VC_ENC_H265_CFG_CHANGE_SAO                 = (1 << 3),  /* SAO filter changed */
	VC_ENC_H265_CFG_CHANGE_TRANS               = (1 << 4),  /* Transform changed */
	VC_ENC_H265_CFG_CHANGE_VUI                 = (1 << 5),  /* VUI parameters changed */
	VC_ENC_H265_CFG_CHANGE_SPLIT               = (1 << 7),  /* Slice split changed */
	VC_ENC_H265_CFG_CHANGE_PU                  = (1 << 8),  /* PU configuration changed */
	VC_ENC_H265_CFG_CHANGE_ALL                 = (0xFFFFFFFF),
};


struct vc_enc_h265_cfg_s {
	unsigned int             change;
	int              profile;              /* HEVC profile */
	int              level;                /* HEVC level */
	int              tier;                 /* HEVC tier */
	int              ctu_size;             /* CTU (Coding Tree Unit) size */
	int              max_cu_size;          /* Maximum CU size */
	int              max_cu_depths;        /* Maximum CU depth */
	int              tmvp_enable;          /* TMVP (Temporal MV Prediction) enable */
	int              amp_enable;           /* AMP (Asymmetric Motion Partition) enable */
	unsigned int     num_ref;              /* Number of reference frames */
	int              bit_depth_luma;       /* Luma bit depth */
	int              bit_depth_chroma;     /* Chroma bit depth */
	int              rc_lcu_Level_rc;      /* RC at LCU level */
	int              dbp_size;             /* DBP size */
	int              igop_size;            /* IGOP size */
	struct h265_sao_s          h265_sao;   /* SAO parameters */
	struct h265_trans_s        h265_trans; /* Transform parameters */
	struct h265_vui_s          h265_vui;   /* VUI parameters */
	struct h265_split_s        h265_split; /* Slice split configuration */
	struct h265_dblk_s         h265_dblk;  /* Deblock filter parameters */
	struct h265_pu_s           h265_pu;    /* PU configuration */
};

/*
 * JPEG configurable parameter changes
 */
enum  vc_enc_jpege_cfg_change_e {
	VC_ENC_JPEGE_CFG_QUALITY               = (1 << 0),  /* Quality factor changed */
	VC_ENC_JPEGE_CFG_SPLIT                 = (1 << 1),  /* Split configuration changed */
	VC_ENC_JPEGE_CFG_CHANGE_ALL            = (0xFFFFFFFF),
};

struct vc_enc_jpeg_cfg_s {
	unsigned int             change;
	struct jpeg_enc_info_s    enc_info;  /* JPEG encoding parameters */
};

struct vc_enc_codec_cfg_s {
	enum CODEC_TYPE       coding;

	union {
		unsigned int          change;
		struct vc_enc_h264_cfg_s     h264;
		struct vc_enc_h265_cfg_s     h265;
		struct vc_enc_jpeg_cfg_s     jpeg;
	};
};

#define NUM_OF_USER_DATA_BUF 4
#define NUM_OF_PKT_QUEUE_BUF 10

struct vc_enc_set_cfg_s {
	struct vc_enc_prep_cfg_s prep;       /* Preprocessing configuration */
	struct vc_enc_rc_cfg_s   rc;         /* Rate control configuration */
	struct vc_enc_hw_cfg_s   hw;         /* Hardware configuration */
	struct vc_enc_codec_cfg_s codec;     /* Codec-specific configuration */
	struct enc_ref_cfg_s     *ref_cfg;   /* Reference frame configuration */
	unsigned int             roi_request;/* ROI request */
	struct enc_roi_cfg_s     cvi_roi[8]; /* ROI regions [0-7] */
	struct frame_param_s     usr_rc;     /* User rate control parameters */
	struct user_rc_info_s    qpmap_info; /* QP map information */
	unsigned int             sbm_on;     /* Slice buffer mode enable (online) */
	struct venc_sbm_setting_s sb_setting; /* Slice buffer mode settings */
	unsigned char            read_pos;    /* User data buffer read position */
	unsigned char            write_pos;   /* User data buffer write position */
	unsigned char            free_cnt;    /* Free buffer count */
	unsigned int             user_data_buf_size;              /* User data buffer size */
	unsigned char            *user_data_buf[NUM_OF_USER_DATA_BUF];  /* User data buffer */
	unsigned int             user_data_len[NUM_OF_USER_DATA_BUF];   /* User data length */
};
#endif /*__VC_ENC_CMD_H__*/
