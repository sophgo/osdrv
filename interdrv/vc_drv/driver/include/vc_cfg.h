/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 *
 * File Name: common.h
 * Description: Common video definitions.
 */

#ifndef ENC_CFG_H__
#define ENC_CFG_H__
#include "comm_video.h"
#include "osal.h"

#if CONFIG_LOG
#define VC_DEV_LOG(fmt, args...)				\
	do {										\
		osal_printk_auto("%s:%d: " fmt,				\
			 __func__, __LINE__, ##args);		\
	} while (0)
#else
#define VC_DEV_LOG(fmt, args...) do {} while (0)
#endif

#ifndef physical_address
#if defined(__aarch64__) || defined(__arm__) || defined(__riscv)
#include "osal_types.h"
typedef uint64_t physical_address;
#else
#if defined(__amd64__) || defined(__x86_64__)
typedef uint64_t physical_address;
#else
typedef uint32_t physical_address;
#endif
#endif
#endif

#define VPU_MAX_RETRY_COUNT         10
#define DRV_H26X_DEFAULT_BUFSIZE    0x400000
#define MAX_GOP_NUM   8
#define VC_ERROR_DROP_FRAME (-40)
#define VC_ENC_SKIP_FRAME (-41)
#define VC_REENC_FRAME (-42)
#define JPU_GBU_SIZE 512

enum DRV_H264E_PROFILE {
	DRV_H264E_PROFILE_BASELINE = 0,
	DRV_H264E_PROFILE_MAIN,
	DRV_H264E_PROFILE_HIGH,
};

enum RC_MODE {
	RC_MODE_CBR = 0,
	RC_MODE_VBR,
	RC_MODE_AVBR,
	RC_MODE_QVBR,
	RC_MODE_FIXQP,
	RC_MODE_QPMAP,
	RC_MODE_UBR,
	RC_MODE_MAX,
};
#define RC_MODE_ENUM_DEFINED 1

enum CODEC_TYPE {
	CODEC_NONE = 0,
	CODEC_H264,
	CODEC_H265,
	CODEC_JPEG,
	CODEC_MAX,
};

enum NAL_TYPE {
	NAL_NONE = 0,
	NAL_I,
	NAL_P,
	NAL_B,
	NAL_IDR,
	NAL_SPS,
	NAL_PPS,
	NAL_SEI,
	NAL_VPS,
	NAL_MAX,
};

/*the super frame mode*/
enum SUPERFRM_MODE_E {
	DRV_SUPERFRM_NONE = 0, /* sdk don't care super frame */
	DRV_SUPERFRM_REENCODE_IDR, /* the super frame is re-encode to IDR */
	DRV_SUPERFRM_REENCODE,
	DRV_SUPERFRM_MAX
};

// H265 decoding refresh type
enum H265_REFRESH_TYPE {
	H265_RT_NON_IRAP = 0,
	H265_RT_CRA,
	H265_RT_IDR,
};

enum api_mode_e {
	API_MODE_DRIVER = 0,
	API_MODE_SDK,
	API_MODE_NON_OS,
};

enum qpmap_mode_e {
	MAP_MODE_NONE = 0,
	MAP_MODE_QPMAP = 1,
	MAP_MODE_MOTIONMAP = 1 << 1,
	MAP_MODE_AIMAP = 1 << 2,
};

#define DC_TABLE_INDEX0 0
#define AC_TABLE_INDEX0 1
#define DC_TABLE_INDEX1 2
#define AC_TABLE_INDEX1 3

#define JPG_MARKER_ORDER_CNT 16

/* default jpu device struct */
#define WIDTH_BUFFER_SIZE 4096
#define HEIGHT_BUFFER_SIZE 2220

#define JPU_FRAME_ENDIAN JPEG_LITTLE_ENDIAN
#define JPU_STREAM_ENDIAN JPEG_LITTLE_ENDIAN

#define Q_COMPONENT0 0
#define Q_COMPONENT1 0x40
#define Q_COMPONENT2 0x80

// total 16MB in jpu_reserved(DTS file), jpu kernel use 0x18058
#define CVI_STREAM_BUF_SIZE 0x0780000 // 8192*8192 jpg encode
#define CVI_LARGE_STREAM_BUF_SIZE 0x0900000 // 4096 * 2304 = 9MB

#define USER_DATA_BUF_SIZE 1024
#define USER_DATA_MARKER 0xFFEF // Application segment 15
#define USER_DATA_MARKER_CODE_SIZE 2 // 2 bytes for segment marker, 0xffef
#define USER_DATA_LENGTH_CODE_SIZE 2 // 2 bytes encoding segment length

#define JPG_MARKER_ORDER_BUF_SIZE (sizeof(int) * JPG_MARKER_ORDER_CNT)
#define JPU_CHECK_WRITE_RESPONSE_BVALID_SIGNAL 0

enum jpg_endian_mode_e {
	JPEG_LITTLE_ENDIAN = 0,
	JPEG_BIG_ENDIAN,
	JPEG_32BIT_LITTLE_ENDIAN,
	JPEG_32BIT_BIG_ENDIAN,
};

enum jpg_command_e {
	ENABLE_JPG_ROTATION,
	DISABLE_JPG_ROTATION,
	ENABLE_JPG_MIRRORING,
	DISABLE_JPG_MIRRORING,
	SET_JPG_MIRROR_DIRECTION,
	SET_JPG_ROTATION_ANGLE,
	SET_JPG_ROTATOR_OUTPUT,
	SET_JPG_ROTATOR_STRIDE,
	SET_JPG_SCALE_HOR,
	SET_JPG_SCALE_VER,
	SET_JPG_USE_PARTIAL_MODE,
	SET_JPG_PARTIAL_FRAME_NUM,
	SET_JPG_PARTIAL_LINE_NUM,
	SET_JPG_ENCODE_NEXT_LINE,
	SET_JPG_USE_STUFFING_BYTE_FF,
	ENC_JPG_GET_HEADER,
	// ENABLE_LOGGING,
	// DISABLE_LOGGING,
	JPG_CMD_END
};

enum jpg_table_mode_e {
	JPG_TBL_NORMAL,
	JPG_TBL_MERGE
};

enum jpg_enc_header_mode_e {
	ENC_HEADER_MODE_NORMAL,
	ENC_HEADER_MODE_SOS_ONLY
};

#ifndef VC_CFG_MIRDIR_DEFINED
#define VC_CFG_MIRDIR_DEFINED 1
enum jpg_mirror_direction_e {
	MIRDIR_NONE,
	MIRDIR_VER,
	MIRDIR_HOR,
	MIRDIR_HOR_VER
};
#endif

enum jpeg_frame_format_e {
	JPEG_FORMAT_420 = 0,
	JPEG_FORMAT_422 = 1,
	JPEG_FORMAT_224 = 2,
	JPEG_FORMAT_444 = 3,
	JPEG_FORMAT_400 = 4,
};

enum cb_cr_interLeave_e {
	JPEG_CBCR_SEPARATED = 0,
	JPEG_CBCR_INTERLEAVE,
	JPEG_CRCB_INTERLEAVE
};

enum packed_output_format_e {
	PACKED_FORMAT_NONE,
	PACKED_FORMAT_422_YUYV,
	PACKED_FORMAT_422_UYVY,
	PACKED_FORMAT_422_YVYU,
	PACKED_FORMAT_422_VYUY,
	PACKED_FORMAT_444,
	PACKED_FORMAT_444_RGB
};

struct jpg_frame_buffer_s {
	physical_address    buf_addr_y;
	physical_address    buf_addr_cb;
	physical_address    buf_addr_cr;
	int                 stride;
};

struct jpg_enc_initial_info_s {
	int     min_frame_buffer_count;
	int     color_components;
};

struct jpg_enc_param_set_s {
	physical_address  para_set;
	int               size;
	int               header_mode;
	int               quant_mode;
	int               huff_mode;
	int               disable_app_marker;
};

enum jpg_marker_e {
	JPG_SOI = 1,
	JPG_DQT,
	JPG_DQT_MERGE,
	JPG_DHT,
	JPG_DHT_MERGE,
	JPG_DRI,
	JPG_DRI_OPT,
	JPG_SOF0,
	JPG_JFIF,
	JPG_FRAME_INDEX,
	JPG_ADOBE,
	JPG_USER_DATA,
};

struct jpeg_enc_open_param_s {
	// open param
	unsigned int            change;

	int                     pic_width;
	int                     pic_height;
	enum jpeg_frame_format_e source_format;
	int                     restart_interval;
	int                     stream_endian;
	int                     frame_endian;
	enum cb_cr_interLeave_e chroma_interleave;
	unsigned char           huff_val[4][162];
	unsigned char           huff_bits[4][256];
	unsigned char           qmat_tab[4][64];
	enum packed_output_format_e  packed_format;
	int                     rgb_packed;
	//rate control
	int                     quality;
	int                     bitrate;
	int                     framerate;
};
typedef struct {
	unsigned int size;
	uint64_t phys_addr;
	uint64_t base;
	uint8_t *virt_addr;
} JPG_BUF;

typedef struct {
	uint32_t stream_end_flag;
	uint32_t page_ptr;
	physical_address stream_buf_start_addr;
	uint32_t stream_endian;
	uint32_t word_ptr;
	uint32_t bit_ptr;
} JPU_INFO;
typedef struct {
	enum jpeg_frame_format_e format;
	enum packed_output_format_e packed_format;
	enum cb_cr_interLeave_e chroma_interleave;
	JPG_BUF vb_y;
	JPG_BUF vb_cb;
	JPG_BUF vb_cr;
	int width;
	int height;
	int stride_y;
	int stride_c;
} drv_frame_buf_s;

typedef struct {
	unsigned char *buffer;
	int index;
	int size;
} jpu_getbit_context_t;

struct jpeg_dec_info_s {
    int width;
    int height;
	int stride_y;
	int stride_c;
	int frame_height;
    int precision;
	int rotator_stride;

	int stream_endian;
	int frame_endian;
	enum cb_cr_interLeave_e   chroma_interleave;
	enum packed_output_format_e packed_format;

	int page_ptr;
	int word_ptr;
	int bitptr;
	int ecs_ptr;
	int frame_offset;
	int consume_byte;
	int nextOffset;
	int currOffset;
	int streamEndflag;
	int header_size;
	jpu_getbit_context_t gbc;

	int rst_intval;


    unsigned char qmat_tab[4][64];
    unsigned char *qmat_tab_ptr[4];

    unsigned char huff_bits[4][256];
    unsigned char huff_val[4][162];
    unsigned char *huff_bits_ptr[4];
    unsigned char huff_ptr[4][16];

	uint32_t huff_min[4][16];
	uint32_t huff_max[4][16];

	JPU_INFO jpu_info;

	int use_hufftab;

	int huff_dc_idx;
	int huff_ac_idx;
	int q_idx;
	enum jpeg_frame_format_e format;

	physical_address buf_y;
	physical_address buf_cb;
	physical_address buf_cr;

	uint8_t * virt_buf_y;
	uint8_t * virt_buf_cb;
	uint8_t * virt_buf_cr;

	int size_buf_y;
	int size_buf_cb;
	int size_buf_cr;

	int aligned_width;
	int aligned_height;
	int bs_req_num;
	int mcu_block_num;
	int comp_num;
	int comp_info[3];

	int mcu_width;
	int mcu_height;


	unsigned char cinfo_tab[4][6];
	unsigned char qMatTab[4][64];

    physical_address stream_buf_start_addr;
    physical_address stream_buf_end_addr;
    physical_address stream_rd_ptr;
    physical_address stream_wr_ptr;
	int stream_buf_size;

    int comp_info_tab[3];

    int rotation_enable;
    int rotation_angle;
    int mirror_enable;
    int mirror_direction;

	// partial
    int bus_req_num;
	int buf_num;
	int line_num;

    int stuff_byte_enable;

    int frame_idx;
    unsigned char iso_send_frm_en;
    unsigned char sbm_en;

    unsigned int decoded_size;

    unsigned int user_data_len;
    unsigned char *user_data;
	unsigned int huff_tab_size;

	int use_partial;
	int use_huffman;

	// ROI
	int roiEnable;
	int roi_offset_x;
	int roi_offset_y;
	int roi_width;
	int roi_height;
	int roi_mcu_offset_x;
	int roi_mcu_offset_y;
	int roimcu_width;
	int roimcu_height;
	int packedFormat;
	int roi_frame_width;
	int roi_frame_height;
	int roi_frame_offset_x;
	int roi_frame_offset_y;
	int roiMCUSize;

	int dst_type;
};

struct jpeg_enc_info_s {
	struct jpeg_enc_open_param_s open_param;
	struct jpg_enc_initial_info_s initial_info;
	int                           initial_info_obtained;

	int                   rotation_enable;
	int                   mirror_enable;
	int                   mirror_direction;
	int                   rotation_angle;

	int                   aligned_width;
	int                   aligned_height;
	uint16_t                   frame_idx;
	enum jpeg_frame_format_e   source_format;
	enum packed_output_format_e packed_format;

	int                   stream_endian;
	int                   frame_endian;
	enum cb_cr_interLeave_e   chroma_interleave;

	int                   rst_intval;
	int                   bus_req_num;
	int                   mcu_block_num;
	int                   comp_num;
	int                   comp_info[3];

	// give command
	/*not used*/
	int                   disable_app_marker;
	/*not used*/
	int                   quant_mode;
	int                   stuff_byte_enable;

	unsigned int            huff_code[4][256];
	unsigned int            huff_size[4][256];
	unsigned char           *huff_val_ptr[4];
	unsigned char           *huff_bits_ptr[4];
	unsigned char           *comp_info_tab_ptr[4];
	unsigned char           *qmat_tab_ptr[4];

	struct jpg_enc_param_set_s *para_set;
	unsigned int               framebuf_stride;
	int                        enc_header_mode;

	unsigned int               user_data_len;
	unsigned char              user_data[USER_DATA_BUF_SIZE];
	enum jpg_marker_e          jpg_marker_order[JPG_MARKER_ORDER_CNT];

	unsigned char              *reserve_stream;
	unsigned int               reserve_stream_len;
	unsigned char              *final_stream;

	// TODO: to be done, partial
	int                        use_partial;
	int                        partial_line_num;
	int                        partial_buf_num;

	// TODO: to be done
	unsigned char              iso_send_frm_en;
	unsigned char              sbm_en;
};

/* used in jpeg open, DO NOT CHANGE ORDER */
struct jpeg_enc_config_param_s {
	int                         pic_width;
	int                         pic_height;
	int                         rot_angle;
	int                         mir_dir;
	enum jpeg_frame_format_e    source_format;
	int                         out_num;
	enum cb_cr_interLeave_e     chroma_interleave;
	int                         enable_stuff_byte;
	int                         enc_header_mode; /*not used*/
	int                         rand_rot_mode; /*not used*/
	enum packed_output_format_e  packed_format;
	int                          quality;
	int                          bitrate;
	int                          framerate;
	int                          src_type;
	uint64_t                     external_bs_addr;
	int                          bitstream_buf_size;
	int                          single_es_buffer; /*to be complite*/
	int                          jpg_marker_order[JPG_MARKER_ORDER_CNT];
};

struct init_enc_cfg_s {
	int codec;
	int width;
	int height;
	unsigned int u32_profile;
	unsigned int h264_entropy_enc_mode_i;
	unsigned int h264_entropy_enc_mode_p;
	unsigned int h264_entropy_enc_mode_b;
	unsigned int h264_cabac_init_idc;
	int rc_mode;
	int s32_ip_qp_delta;
	int s32_bg_qp_delta;
	int s32_vi_qp_delta;
	int iqp;
	int pqp;
	int gop;
	int virtual_i_period;
	int bitrate;
	int framerate;
	int b_vari_fps_en;
	// int maxbitrate;
	int s32_change_pos;
	int s32_min_still_percent;
	int u32_max_still_qp;
	int u32_motion_sensitivity;
	int u32_min_qp_delta;
	int s32_avbr_frm_lost_open;
	int s32_avbr_frm_gap;
	int s32_avbr_pure_still_thr;
	int b_bg_enhance_en;
	int s32_bg_delta_qp;
	int stat_time;
	unsigned int bitstream_buffer_size;
	int single_luma_buf;
	int b_single_es_buf;
	int user_data_max_len;
	int decoding_refresh_type;
	int initial_delay;
	int s32_chn_num;
	int b_es_buf_queue_en;
	int es_buf_queue_depth;
	int s32_rotation_angle;
	int s32_mirror_direction;
	int s32_cmd_queue_depth;
	int s32_enc_mode;
	int symbol_mode;
	int rec_ref_shared;
	int u32_save_bw_level; // for h264e
	int ring_buf_en;
	struct jpeg_enc_config_param_s *init_jpeg_cfg;
};

struct enc_one_pic_cfg_s {
	void *addr_y;
	void *addr_cb;
	void *addr_cr;
	uint64_t phy_addr_y;
	uint64_t phy_addr_cb;
	uint64_t phy_addr_cr;
	uint64_t phy_qpmap;
	int stride;
	int cbcr_interleave;
	int nv21;
	int pic_motion_level;
	int pic_dci_level;
	uint64_t u64_pts;
	int src_idx;
	char src_end;
	uint64_t ai_dqp_phy_addr;
	int map_mode; //0 1 qpamp 2 ISP 4 AI
	enum jpeg_frame_format_e format;
	enum packed_output_format_e packed_format;
	enum cb_cr_interLeave_e chroma_interleave;
};

struct buf_info_s {
	uint64_t phy_addr;
	void *virt_addr;
	int size;
};

#ifndef MAX_NUM_PACKS
#define MAX_NUM_PACKS 8
#endif
#ifndef H26X_BLOCK_MODE
#define H26X_BLOCK_MODE (-1)
#endif
#ifndef RET_VDEC_LOCK_TIMEOUT
#define RET_VDEC_LOCK_TIMEOUT (-2)
#endif
#ifndef MAX_NUM_ROI
#define MAX_NUM_ROI 8
#endif
struct st_pack_s {
	uint64_t u64_phy_addr;
	void *addr;
	int len;
	int nal_type;
	int need_free;
	uint64_t u64_pts;
	uint64_t u64_dts;
	int b_used;
	int enc_src_idx;
	uint64_t ring_base_phy_addr;
	uint32_t u32_avg_ctu_qp;
	uint32_t u32_enc_hw_time;
	uint32_t ring_buf_len;
};

struct stream_pack_s {
	osal_mutex packMutex;
	int total_packs;
	unsigned int drop_cnt;
	struct st_pack_s pack[MAX_NUM_PACKS];
};

struct chn_venc_info_s {
	uint32_t send_all_yuv_cnt;
	uint32_t send_ok_yuv_cnt;
	uint32_t get_strm_cnt;
	uint32_t drop_cnt;
};

struct venc_strm_info_s {
	void *psp;
	uint64_t enc_hw_time;
	uint32_t u32_mean_qp;
	uint32_t seq;
};

struct rc_param_s {
	unsigned int tc_thrd_i[RC_TEXTURE_THR_SIZE];
	unsigned int tc_thrd_p[RC_TEXTURE_THR_SIZE];
	unsigned int u32_thrd_lv;
	unsigned int b_bg_enhance_en; /* RW; Range:[0, 1];  Enable background enhancement */
	int s32_bg_delta_qp; /* RW; Range:[-51, 51]; Backgournd Qp Delta */
	unsigned int u32_row_qp_delta;
	// RW; Range:[0, 10];the start QP value of each macroblock row relative to start QP value
	int first_frm_start_qp;
	// RW; Range:[50, 100]; Indicates the ratio of the current bit rate to the maximum
	// bit rate when the QP value starts to be adjusted
	int s32_change_pos;
	unsigned int u32_max_iprop; /* RW; Range:[MinIprop, 100];the max I prop value */
	unsigned int u32_min_iprop; /* RW; Range:[1, 100];the min I prop value */
	unsigned int u32_max_qp; /* RW; Range:(MinQp, 51];the max QP value */
	unsigned int u32_min_qp; /* RW; Range:[0, 51]; the min QP value */
	unsigned int u32_max_iqp; /* RW; Range:(MinQp, 51]; max qp for i frame */
	unsigned int u32_min_iqp; /* RW; Range:[0, 51]; min qp for i frame */
	unsigned int u32_max_qfactor; /* RW; Range:(u32_min_qfactor, 10]; max qpfactor for jpg frame */
	unsigned int u32_min_qfactor; /* RW; Range:[0, 100]; min qpfactor for jpg frame */

	// RW; Range:[20, 100]; the min percent of target bitrate for still scene
	int s32_min_still_percent;
	// RW; Range:[MinIQp, MaxIQp]; the max QP value of I frame for still scene
	unsigned int u32_max_still_qp;
	unsigned int u32_motion_sensitivity; /* RW; Range:[0, 100]; Motion Sensitivity */
	unsigned int s32_avbr_frm_lost_open;
	unsigned int s32_avbr_frm_gap;
	unsigned int s32_avbr_pure_still_thr;
	int s32_initial_delay;
	int s32_max_re_encode_times; /* RW; Range:[0, 3]; Range:max number of re-encode times.*/
};

#define MAX_REG_FRAME_H26X 62
struct vb_venc_buf_cfg_s {
	int vb_type;
	//vb type private mode, get calculate buf size
	int vb_get_frm_buf_size;
	int vb_get_frm_buf_cnt;
	//vb type private mode & user mode
	//set in frm cnt & size by user
	int vb_set_frm_buf_size;
	int vb_set_frm_buf_cnt;
	uint64_t vb_mode_addr[10];
};

struct pred_s {
	unsigned int u32_intra_cost;
};

struct in_pixel_format_s {
	int b_cbcr_interleave;
	int b_nv21;
	pixel_format_e format;
};

struct roi_param_s {
	int roi_index;
	unsigned int roi_enable_flag;                 // enable roi region
	unsigned int is_absolute_qp;                // absolute qp or relative qp
	// if absolute qp, Range [0,51];if relative qp,indicates the difference with the target qp
	int roi_qp;
	int roi_skip;
	int roi_rect_x;                 // top left x position
	int roi_rect_y;                 // top left y position
	unsigned int roi_rect_width;    // pixel width of roi region
	unsigned int roi_rect_height;   // pixel height of roi region
};

struct enc_roi_cfg_s {
	int roi_enable;
	int roi_qp_mode; // b_abs_qp
	int roi_qp;
	int roi_skip;
	int roi_rect_x; // pixel position
	int roi_rect_y; // pixel position
	unsigned int roi_rect_width; // pixel width
	unsigned int roi_rect_height; // pixel width
};

struct vid_chn_attr_s {
	unsigned int
		u32_src_frame_rate; /* RW; Range:[1, 240]; the input frame rate of the venc channel */
	/* RW; Range:[0.015625, u32SrcFrmRate]; the target frame rate of the venc channel */
	unsigned int fr32_dst_frame_rate;
	unsigned int u32_bit_rate; /* RW; Range:[2, 409600]; average bitrate */
	unsigned int pic_width; ///< width of a picture to be encoded
	unsigned int pic_height; ///< height of a picture to be encoded
};

struct frame_lost_s {
	int frame_lost_mode;
	unsigned int enc_frm_gaps;
	int frm_lost_open;
	unsigned int frm_lost_bps_thr;
};

struct user_data_s {
	unsigned char *user_data;
	unsigned int len;
};


struct H265Pu {
	/* RW; Range:[0,1]; see the H.265 protocol for the meaning. */
	unsigned int constrained_intra_pred_flag;
	/* RW; Range:[0,1]; see the H.265 protocol for the meaning. */
	unsigned int  strong_intra_smoothing_enabled_flag;
};

struct h264_entropy_s {
	/* RW; Range:[0,1]; Entropy encoding mode for the I frame, 0:cavlc, 1:cabac */
	unsigned int entropy_enc_mode_i;
	/* RW; Range:[0,1]; Entropy encoding mode for the P frame, 0:cavlc, 1:cabac */
	unsigned int entropy_enc_mode_p;
	/* RW; Range:[0,1]; Entropy encoding mode for the B frame, 0:cavlc, 1:cabac */
	unsigned int entropy_enc_mode_b;
	/* RW; Range:[0,2]; see the H.264 protocol for the meaning */
	unsigned int cabac_init_idc;
};

struct h264_trans_s {
	unsigned int u32_intra_trans_mode; // RW; Range:[0,2]; Conversion mode for
		// intra-prediction,0: trans4x4, trans8x8; 1: trans4x4, 2: trans8x8
	unsigned int u32_inter_trans_mode; // RW; Range:[0,2]; Conversion mode for
		// inter-prediction,0: trans4x4, trans8x8; 1: trans4x4, 2: trans8x8

	int b_scaling_list_valid; /* RW; Range:[0,1]; enable Scaling,default: 0 */
	/* RW; Range:[1,255]; A quantization table for 8x8 inter-prediction*/
	unsigned char inter_scaling_list8X8[64];
	/* RW; Range:[1,255]; A quantization table for 8x8 intra-prediction*/
	unsigned char intra_scaling_list8X88[64];
	/* RW; Range:[-12,12];default value: 0, see the H.264 protocol for the meaning*/
	int chroma_qp_index_offset;
};

struct h265_trans_s {
	int cb_qp_offset; /* RW; Range:[-12,12]; see the H.265 protocol for the meaning. */
	int cr_qp_offset; /* RW; Range:[-12,12]; see the H.265 protocol for the meaning. */

	unsigned char b_scaling_list_enabled; /* RW; Range:[0,1]; If 1, specifies that a scaling list is used.*/

	unsigned char b_scaling_list_tu4_valid; /* RW; Range:[0,1]; If 1, ScalingList4X4 belows will be encoded.*/
	/* RW; Range:[1,255]; Scaling List for inter 4X4 block.*/
	unsigned char Inter_scaling_list4X4[2][16];
	/* RW; Range:[1,255]; Scaling List for intra 4X4 block.*/
	unsigned char Intra_scaling_list4X4[2][16];

	/* RW; Range:[0,1]; If 1, ScalingList8X8 belows will be encoded.*/
	unsigned char b_scaling_list_tu8_valid;
	/* RW; Range:[1,255]; Scaling List for inter 8X8 block.*/
	unsigned char inter_scaling_list8X8[2][64];
	/* RW; Range:[1,255]; Scaling List for intra 8X8 block.*/
	unsigned char intra_scaling_list8X88[2][64];

	/* RW; Range:[0,1]; If 1, ScalingList16X16 belows will be encoded.*/
	unsigned char b_scaling_list_tu16_Valid;
	/* RW; Range:[1,255]; Scaling List for inter 16X16 block..*/
	unsigned char inter_scaling_list16X16[2][64];
	/* RW; Range:[1,255]; Scaling List for inter 16X16 block.*/
	unsigned char intra_scaling_list16X16[2][64];

	/* RW; Range:[0,1]; If 1, ScalingList32X32 belows will be encoded.*/
	unsigned char b_scaling_list_tu32_valid;
	/* RW; Range:[1,255]; Scaling List for inter 32X32 block..*/
	unsigned char inter_scaling_list32X32[64];
	/* RW; Range:[1,255]; Scaling List for inter 32X32 block.*/
	unsigned char intra_scaling_list32X32[64];
};

#define EXTENDED_SAR 255

struct vui_aspect_ratio_s {
	// RW; Range: [0, 1]; If 1, aspect ratio info below will be encoded into vui.
	unsigned char aspect_ratio_info_present_flag;
	// RW; Range: [0, 255]; 17~254 is reserved. See the protocol for the meaning.
	unsigned char aspect_ratio_idc;
	// RW; Range: [0, 1]; If 1, overscan info below will be encoded into vui.
	unsigned char overscan_info_present_flag;
	// RW; Range: [0, 1]; See the protocol for the meaning.
	unsigned char overscan_appropriate_flag;
	// RW; Range: [1, 65535]; See the protocol for the meaning.
	unsigned short sar_width;
	unsigned short sar_height; // RW; Range: [1, 65535]; See the protocol for the meaning.
	//note: sar_width and sar_height shall be relatively prime.
};

struct vui_h264_timing_info_s {
	// RW; Range: [0, 1]; If 1, timing info below will be encoded into vui.
	unsigned char timing_info_present_flag;
	// RW; Range: [0, 1]; See the H.264 protocol for the meaning.
	unsigned char fixed_frame_rate_flag;
	// RW; Range: [1, 4294967295]; See the H.264 protocol for the meaning.
	unsigned int num_units_in_tick;
	// RW; Range: [1, 4294967295]; See the H.264 protocol for the meaning.
	unsigned int time_scale;
};

struct vui_h265_timing_info_s {
	// RW; Range: [0, 1]; If 1, timing info below will be encoded into vui.
	unsigned int timing_info_present_flag;
	// RW; Range: [1, 4294967295]; See the H.265 protocol for the meaning.
	unsigned int num_units_in_tick;
	// RW; Range: [1, 4294967295]; See the H.265 protocol for the meaning.
	unsigned int time_scale;
	// RW; Range: [0, 4294967294]; See the H.265 protocol for the meaning.
	unsigned int num_ticks_poc_diff_one_minus1;
};

struct vui_video_signal_type {
	// RW; Range: [0, 1]; If 1, video singnal info will be encoded into vui.
	unsigned char video_signal_type_present_flag;
	// RW; H.264e Range: [0, 7], H.265e Range: [0, 5]; See the protocol for the meaning.
	unsigned char video_format;
	// RW; Range: [0, 1]; See the protocol for the meaning.
	unsigned char video_full_range_flag;
	// RO; Range: [0, 1]; See the protocol for the meaning.
	unsigned char colour_description_present_flag;
	// RO; Range: [0, 255]; See the protocol for the meaning.
	unsigned char colour_primaries;
	// RO; Range: [0, 255]; See the protocol for the meaning.
	unsigned char transfer_characteristics;
	// RO; Range: [0, 255]; See the protocol for the meaning.
	unsigned char matrix_coefficients;
};

struct vui_bitstream_restriction_s {
	unsigned char
		bitstream_restriction_flag; // RW; Range: {0, 1}; See the protocol for the meaning.
};

struct h264_vui_s {
	struct vui_aspect_ratio_s aspect_ratio_info;
	struct vui_h264_timing_info_s timing_info;
	struct vui_video_signal_type video_signal_type;
	struct vui_bitstream_restriction_s bitstream_restriction;
};

struct h265_vui_s {
	struct vui_aspect_ratio_s aspect_ratio_info;
	struct vui_h265_timing_info_s timing_info;
	struct vui_video_signal_type video_signal_type;
	struct vui_bitstream_restriction_s bitstream_restriction;
};

struct h264_dblk_s {
	unsigned int disable_deblocking_filter_idc;
	int slice_alpha_c0_offset_div2;
	int slice_beta_offset_div2;
};

struct h265_dblk_s {
	unsigned int slice_deblocking_filter_disabled_flag;
	int slice_beta_offset_div2;
	int slice_tc_offset_div2;
};

struct user_rc_info_s {
	unsigned int map_mode; //0 none 1 qmap 2 isp_map 4 ai_map
	uint64_t u64_qp_map_phy_addr;
	uint64_t u64_ai_map_phy_addr;
};

struct super_frame_s {
	enum SUPERFRM_MODE_E super_frm_mode_en;
	// RW; Range:[0, 33554432];Indicate the threshold
	unsigned int super_ifrm_bits_thr;
	// of the super I frame for enabling the super frame processing mode
	unsigned int
		super_pfrm_bits_thr; // RW; Range:[0, 33554432];Indicate the threshold
	// of the super P frame for enabling the super frame processing mode
};

struct frame_param_s {
	unsigned int u32_frame_qp;
	unsigned int u32_frame_bits;
};

struct h264_split_s {
	int b_split_enable;
	// RW; Range:[0,1]; slice split enable, 1:enable, 0:disable, default value:0
	unsigned int u32_mb_line_num;
	// RW; Range:[1,(Picture height + 15)/16]; this value presents mb line number of one slice
};

struct h265_split_s {
	int b_split_enable; // RW; Range:[0,1]; slice split enable, 1:enable, default value:0
	unsigned int u32_lcu_line_num; // RW; Range:(Picture height + lcu size minus one)/lcu, lcu=64
};

struct h264_intra_pred_s {
	unsigned int constrained_intra_pred_flag;
	// RW; Range:[0,1];default: 0, see the H.264 protocol for the meaning
};

struct h265_pu_s {
	unsigned int constrained_intra_pred_flag; /* RW; Range:[0,1]; see the H.265 protocol for the meaning. */
	unsigned int strong_intra_smoothing_enabled_flag; /* RW; Range:[0,1]; see the H.265 protocol for the meaning. */
};

struct venc_intial_info_s {
	/* Caller must register at least this many framebuffers for reconstruction, driver use */
		unsigned int min_num_rec_fb;

	/* Caller must register at least this many framebuffers for source(GOP) */
		unsigned int min_num_src_fb;
};

struct h265_sao_s {
	unsigned int slice_sao_luma_flag; // RW; Range:[0,1]; Indicates whether SAO filtering is
	// performed on the luminance component of the current slice.
	unsigned int slice_sao_chroma_flag; // RW; Range:[0,1]; Indicates whether SAO filtering
	// is performed on the chrominance component of the current slice
};

struct hierarchical_qp_s {
	unsigned char hiercal_qp_en;
	int hiercal_qp_delta[4];
	int hiercal_qp_frm_num[4];
};

typedef struct _jpeg_chn_attr_ {
	/* RW; Range:[1, 240]; the input frame rate of the venc channel */
	unsigned int u32_src_frame_rate;
	/* RW; Range:[0.015625, u32SrcFrmRate]; the target frame rate of the venc channel */
	unsigned int fr32_dst_frame_rate;
	unsigned int u32_bit_rate; /* RW; Range:[2, 409600]; average bitrate */
	unsigned int pic_width; ///< width of a picture to be encoded
	unsigned int pic_height; ///< height of a picture to be encoded
} jpeg_chn_attr;

typedef struct _jpeg_user_data_ {
	unsigned char *user_data;
	unsigned int len;
} jpeg_user_data;

#define DRV_H26X_OP_BASE 0x100
#define DRV_H26X_OP_MASK 0xFF00
#define DRV_H26X_OP_SHIFT 8

#define DRV_JPEG_OP_MASK 0xFF0000
#define DRV_JPEG_OP_SHIFT 16

enum H26X_OP_NUM {
	H26X_OP_NONE = 0,
	H26X_OP_SET_RC_PARAM,
	H26X_OP_START,
	H26X_OP_GET_FD,
	H26X_OP_SET_REQUEST_IDR,
	H26X_OP_SET_ENABLE_IDR,
	H26X_OP_SET_CHN_ATTR,
	H26X_OP_SET_REF_PARAM,
	H26X_OP_SET_ROI_PARAM,
	H26X_OP_GET_ROI_PARAM,
	H26X_OP_SET_FRAME_LOST_STRATEGY,
	H26X_OP_GET_VB_INFO,
	H26X_OP_SET_VB_BUFFER,
	H26X_OP_SET_USER_DATA,
	H26X_OP_SET_PREDICT,
	H26X_OP_SET_H264_ENTROPY,
	H26X_OP_SET_H264_TRANS,
	H26X_OP_SET_H265_TRANS,
	H26X_OP_REG_VB_BUFFER,
	H26X_OP_SET_IN_PIXEL_FORMAT,
	H26X_OP_GET_CHN_INFO,
	H26X_OP_SET_USER_RC_INFO,
	H26X_OP_SET_SUPER_FRAME,
	H26X_OP_SET_H264_VUI,
	H26X_OP_SET_H265_VUI,
	H26X_OP_SET_FRAME_PARAM,
	H26X_OP_CALC_FRAME_PARAM,
	H26X_OP_SET_SBM_ENABLE,
	H26X_OP_GET_SBM_ENABLE,
	H26X_OP_WAIT_FRAME_DONE,
	H26X_OP_SET_H264_SPLIT,
	H26X_OP_SET_H265_SPLIT,
	H26X_OP_SET_H264_DBLK,
	H26X_OP_SET_H265_DBLK,
	H26X_OP_SET_H264_INTRA_PRED,
	H26X_OP_SET_CUSTOM_MAP,
	H26X_OP_GET_INITIAL_INFO,
	H26X_OP_SET_H265_SAO,
	H26X_OP_GET_ENCODE_HEADER,
	H26X_OP_SET_BIND_MODE,
	H26X_OP_SET_H265_PRED_UNIT,
	H26X_OP_GET_H265_PRED_UNIT,
	H26X_OP_SET_SBM_SETTING,
	H26X_OP_SET_FRAME_OVERFLOW,
	H26X_OP_SET_HIER_QP,
	H26X_OP_SET_ENABLE_SVC,
	H26X_OP_GET_ENABLE_SVC,
	H26X_OP_SET_SVC_PARAM,
	H26X_OP_SHOW_REAL_RC_INFO,
	H26X_OP_SET_BH_HW_CFG,
	H26X_OP_SHOW_PKT_INFO,
	H26X_OP_SET_DEBREATH_EFFECT,
	H26X_OP_SET_ISR_CB,
	H26X_OP_ISR_CB,
	H26X_OP_MAX,
};


enum venc_ioctl_op_e {
	DRV_H26X_OP_NONE                    = H26X_OP_NONE,
	DRV_H26X_OP_SET_RC_PARAM            = (H26X_OP_SET_RC_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_START                   = (H26X_OP_START << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_FD                  = (H26X_OP_GET_FD << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_REQUEST_IDR         = (H26X_OP_SET_REQUEST_IDR << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_ENABLE_IDR          = (H26X_OP_SET_ENABLE_IDR << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_CHN_ATTR            = (H26X_OP_SET_CHN_ATTR << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_REF_PARAM           = (H26X_OP_SET_REF_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_ROI_PARAM           = (H26X_OP_SET_ROI_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_ROI_PARAM           = (H26X_OP_GET_ROI_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_FRAME_LOST_STRATEGY = (H26X_OP_SET_FRAME_LOST_STRATEGY
				<< DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_VB_INFO             = (H26X_OP_GET_VB_INFO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_VB_BUFFER           = (H26X_OP_SET_VB_BUFFER << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_USER_DATA           = (H26X_OP_SET_USER_DATA << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_PREDICT             = (H26X_OP_SET_PREDICT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H264_ENTROPY        = (H26X_OP_SET_H264_ENTROPY << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H264_TRANS          = (H26X_OP_SET_H264_TRANS << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H265_TRANS          = (H26X_OP_SET_H265_TRANS << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_REG_VB_BUFFER           = (H26X_OP_REG_VB_BUFFER << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_IN_PIXEL_FORMAT     = (H26X_OP_SET_IN_PIXEL_FORMAT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_CHN_INFO            = (H26X_OP_GET_CHN_INFO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_USER_RC_INFO        = (H26X_OP_SET_USER_RC_INFO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_SUPER_FRAME         = (H26X_OP_SET_SUPER_FRAME << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H264_VUI            = (H26X_OP_SET_H264_VUI << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H265_VUI            = (H26X_OP_SET_H265_VUI << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_FRAME_PARAM         = (H26X_OP_SET_FRAME_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_CALC_FRAME_PARAM        = (H26X_OP_CALC_FRAME_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_SBM_ENABLE          = (H26X_OP_SET_SBM_ENABLE << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_SBM_ENABLE          = (H26X_OP_GET_SBM_ENABLE << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_WAIT_FRAME_DONE         = (H26X_OP_WAIT_FRAME_DONE << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H264_SPLIT          = (H26X_OP_SET_H264_SPLIT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H265_SPLIT          = (H26X_OP_SET_H265_SPLIT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H264_DBLK           = (H26X_OP_SET_H264_DBLK << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H265_DBLK           = (H26X_OP_SET_H265_DBLK << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H264_INTRA_PRED     = (H26X_OP_SET_H264_INTRA_PRED << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_CUSTOM_MAP          = (H26X_OP_SET_CUSTOM_MAP << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_INITIAL_INFO        = (H26X_OP_GET_INITIAL_INFO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H265_SAO            = (H26X_OP_SET_H265_SAO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_ENCODE_HEADER       = (H26X_OP_GET_ENCODE_HEADER << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_BIND_MODE           = (H26X_OP_SET_BIND_MODE << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_H265_PRED_UNIT      = (H26X_OP_SET_H265_PRED_UNIT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_H265_PRED_UNIT      = (H26X_OP_GET_H265_PRED_UNIT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_SBM_SETTING         = (H26X_OP_SET_SBM_SETTING << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_FRAME_OVERFLOW      = (H26X_OP_SET_FRAME_OVERFLOW << DRV_H26X_OP_SHIFT),
	DRV_H26X_SET_HIER_QP                = (H26X_OP_SET_HIER_QP << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_ENABLE_SVC          = (H26X_OP_SET_ENABLE_SVC << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_GET_ENABLE_SVC          = (H26X_OP_GET_ENABLE_SVC << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_SVC_PARAM           = (H26X_OP_SET_SVC_PARAM << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SHOW_REAL_RC_INFO       = (H26X_OP_SHOW_REAL_RC_INFO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_BH_HW_CFG           = (H26X_OP_SET_BH_HW_CFG << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SHOW_PKT_INFO           = (H26X_OP_SHOW_PKT_INFO << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_DEBREATH_EFFECT     = (H26X_OP_SET_DEBREATH_EFFECT << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_SET_ISR_CB              = (H26X_OP_SET_ISR_CB << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_ISR_CB                  = (H26X_OP_ISR_CB << DRV_H26X_OP_SHIFT),
	DRV_H26X_OP_MAX                     = (H26X_OP_MAX << DRV_H26X_OP_SHIFT),

	DRV_JPEG_OP_NONE = 0,
	DRV_JPEG_OP_SET_QUALITY = (1 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_GET_QUALITY = (2 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SET_CHN_ATTR = (3 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SET_MCUPER_ECS = (4 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_RESET_CHN = (5 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SET_USER_DATA = (6 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SHOW_CHN_INFO = (7 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_START = (8 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SET_SBM_ENABLE = (9 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_WAIT_FRAME_DONE = (10 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SET_RC_PARAM  = (11 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_SET_ISR_CB    = (12 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_ISR_CB        = (13 << DRV_JPEG_OP_SHIFT),
	DRV_JPEG_OP_MAX = (14 << DRV_JPEG_OP_SHIFT),
};

struct venc_sbm_setting_s {
	unsigned int codec; // 0x1:H265, 0x2:H264, 0x4:jpeg
	unsigned int sb_mode;
	unsigned int sb_size;
	unsigned int sb_nb;
	unsigned int y_stride;
	unsigned int uv_stride;
	unsigned int src_height;
	// pri sb address
	unsigned int sb_ybase;
	unsigned int sb_uvbase;
	unsigned int src_ybase; //[out]
	unsigned int src_uvbase; //[out]
	// sec sb address
	unsigned int sb_ybase1;
	unsigned int sb_uvbase1;
	unsigned int src_ybase1; //[out]
	unsigned int src_uvbase1; //[out]
	// status
	unsigned int status;
	//bind Vpss Chn
	int vpss_grp;
	int vpss_chn;
};

struct vb_info_s {
	unsigned char has_vb_pool;
	unsigned char vb_mode;
	unsigned int frame_buffer_vb_pool;
};

enum vdec_dec_ret_e {
	DRV_VDEC_RET_FRM_DONE = 0,
	DRV_VDEC_RET_DEC_ERR,
	DRV_VDEC_RET_NO_FB,
	DRV_VDEC_RET_LAST_FRM,
	DRV_VDEC_RET_CONTI,
	DRV_VDEC_RET_STOP,
	DRV_VDEC_RET_LOCK_TIMEOUT,
	DRV_VDEC_RET_NO_FB_WITH_DISP,
};

struct disp_frame_cfg_s {
	void *addr[4];
	unsigned int phy_addr[4];
	unsigned int length[4];
	int width;
	int height;
	int stride_y;
	int stride_c;
	enum jpeg_frame_format_e format;
	enum packed_output_format_e packed_format;
	int cbcr_interleave;
	int nv21;
	int index_frame_display;
	uint64_t dec_hw_time;
	char b_compress_frame;
	uint64_t pts;
	uint64_t dts;
	unsigned char interlaced_frame;
	unsigned char pic_type;
	unsigned char endian;
	unsigned int seqence_no;
};

struct init_dec_cfg_s {
	int codec;
	int api_mode;
	int vb_src_mode;
	int chnNum;
	int bs_buffer_size;
//   BitStreamMode BsMode;
	int frame_buffer_count;
	int wtl_enable;
	unsigned char cmd_queue_depth;
	int reorder_enable;
	unsigned int width;
	unsigned int height;
	unsigned int bitstream_buf_size;
// Jpeg dec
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
	// int i_data_len;
	int dst_type;
	drv_frame_buf_s dec_buf;
};

struct dec_one_pic_cfg_s {
	void *bs_addr;
	int bs_len;
	int b_end_of_stream;

	// output buffer format
	int cbcr_interleave;
	int nv21;
	uint64_t pts;
	uint64_t dts;
};
struct svc_param_s {
	/*enable foreground protect according motion info*/
	unsigned int fg_protect_en;
	int  fg_dealt_qp;

	/*static scene auto change bitrate according dci_lv threshold*/
	unsigned int complex_scene_detect_en;
	/*dci_lv avg < threshold as simple scene*/
	unsigned int complex_scene_low_th;
	/*dci_lv avg > threshold as complex scene*/
	unsigned int complex_scene_hight_th;
	/*middle scene still case min bitrate*/
	unsigned int middle_min_percent;
	/*complex scene still case min bitrate*/
	unsigned int complex_min_percent;

	unsigned int smart_ai_en;
	unsigned int dqp_vaild;
	unsigned int obj_tab_size;
	int dqp_table[128];
	char obj_tab[64];
};

struct cu_prediction_s {
	operation_mode_e pred_mode_en;

	unsigned int u32_intra_cost;
	unsigned int u32_intra32_cost;
	unsigned int u32_intra16_cost;
	unsigned int u32_intra8_cost;
	unsigned int u32_intra4_cost;

	unsigned int u32_inter64_cost;
	unsigned int u32_inter32_cost;
	unsigned int u32_inter16_cost;
	unsigned int u32_inter8_cost;
};

struct smart_rc_param_s {
	int fg_protect_en;
	int fg_dealt_qp;

	/*static scene auto change bitrate according dci_lv threshold*/
	int complex_scene_detect_en;
	/*dci_lv avg < threshold as simple scene Range：[0, 512]*/
	unsigned int complex_scene_low_th;
	/*dci_lv avg > threshold as complex scene Range：[0, 512]*/
	unsigned int complex_scene_hight_th;
	/*middle scene still case min bitrate*/
	unsigned int middle_min_percent;
	/*complex scene still case min bitrate*/
	unsigned int complex_min_percent;
};

struct debreatheffect_s {
	unsigned char enable;
	int s32_strength0;
	int s32_strength1;
};

struct cb_host_alloc_fb_s {
	int i_frm_buf_size;
	int i_frm_buf_num;
	int i_tmp_buf_size;
	int i_tmp_buf_num;
};

struct cb_sbm_chn_info_s {
	u8 snr_num;
	u64 frm_num;
};

struct venc_isr_cb_info_s {
	int (*isr_cb)(int ve_chn);
	int chn_id;
};

enum vdec_cb_op_e {
	DRV_H26X_DEC_CB_NONE = 0,
	DRV_H26X_DEC_CB_AllocFB,
	DRV_H26X_DEC_CB_FreeFB,
	DRV_H26X_DEC_CB_GET_DISPQ_COUNT,
	DRV_H26X_DEC_CB_MAX,
};

enum ENC_DEV_TYPE {
	ENC_CNM_DEV,
	ENC_BKE_DEV,
};

/* Encoder scheduling hooks.  vc_drv owns routes and workers; a backend owns
 * its hardware serialization and completion contract. */
struct venc_encoder_ops {
	const char *name;
	bool (*stream_done_is_deferred)(void *chn_ctx);
	void (*stream_released)(void *chn_ctx);
	bool (*bound_input_accepted)(void *chn_ctx, int waitq_busy);
	int (*disable_bind_mode)(void *chn_ctx);
	int (*set_unbind_serial_mode)(void *chn_ctx, bool enable);
	bool (*has_delivered_stream)(void *chn_ctx);
	int (*lock_hw)(int chn, const char *reason);
	int (*lock_frame_hw)(int chn, const char *reason);
	void (*unlock_hw)(int chn, const char *reason);
	void (*sbm_priority_set)(bool value);
	bool (*has_unconsumed_sbm_push)(void *chn_ctx);
	int (*wait_bound_frame_done)(void *chn_ctx);
	int (*wait_sbm_frame_done)(void *chn_ctx);
	int (*capture_done_stream)(void *chn_ctx);
	u32 (*expected_sbm_slices)(void *chn_ctx);
	int (*validate_sbm_complete)(void *chn_ctx, u32 expected,
		u32 *done_reg);
	void (*reset_scheduler)(void);
};

struct venc_dev_api {
	enum ENC_DEV_TYPE dev_type;
	void *(*dev_open)(struct init_enc_cfg_s *init_enc_cfg);
	int (*dev_close)(void *handle);
	void (*dev_init)(void);
	int (*dev_enc_one_pic)(void *handle, struct enc_one_pic_cfg_s *pic_cfg, int milli_sec);
	int (*dev_get_stream)(void *handle, struct venc_strm_info_s *stream_info, int milli_sec);
	int (*dev_release_stream)(void *handle, struct st_pack_s *pst_pack, unsigned int packCnt);
	int (*dev_ioctl)(void *handle, int op, void *arg);
	const struct venc_encoder_ops *encoder_ops;
};

struct vdec_dev_api {
	enum ENC_DEV_TYPE dev_type;
	void *(*dev_open)(struct init_dec_cfg_s *init_dec_cfg);
	int (*dev_close)(void *handle);
	void (*dev_init)(void);
	int (*dev_dec_one_pic)(void *handle, struct dec_one_pic_cfg_s *stream_info, int milli_sec);
	int (*dev_get_frame)(void *handle, struct disp_frame_cfg_s *pic_cfg, int milli_sec);
	int (*dev_release_frame)(void *handle, struct disp_frame_cfg_s *frame_cfg);
	int (*dev_ioctl)(void *handle, int op, void *arg);
};
#endif
