#ifndef __CVI_TYPE_COMPAT_H__
#define __CVI_TYPE_COMPAT_H__

/* This header provides uppercase type aliases for uapi lowercase types,
 * allowing coda988_drv code to use middleware-style naming (UPPER_CASE
 * type names) while compiling against the uapi header set which uses
 * lowercase type names (e.g. venc_chn_attr_s -> VENC_CHN_ATTR_S).
 *
 * NOTE: uapi struct member names use snake_case (e.g. en_type, st_venc_attr)
 * while the existing driver code uses camelCase (e.g. enType, stVencAttr).
 * Member name mapping cannot be done via global macros because many of
 * these names are also used as local variable/parameter names, and global
 * #define would break those.  Driver source code must be updated to use
 * the snake_case member names directly when accessing uapi structs.
 */

/* In kernel builds, include osal.h first so that <linux/kernel.h> defines
 * ALIGN/ARRAY_SIZE/BIT before vendor headers.  This prevents macro
 * redefinition errors when comm_math.h later uses #undef+redefine on
 * the same names. */
#include "osal.h"

/* Include all needed uapi headers */
#include "common.h"
#include "cvi_type.h"
#include "defines.h"
#include "comm_video.h"
#include "comm_venc.h"
#include "comm_vdec.h"
#include "comm_vb.h"
#include "comm_rc.h"
#include "comm_buffer.h"
#include "base_ctx.h"

/* === Kernel macro restore ===
 * comm_math.h uses #undef+redefine on macros that <linux/kernel.h> also
 * defines (ALIGN, ALIGN_DOWN, IS_ALIGNED, ARRAY_SIZE, BIT).  Since we
 * cannot modify the shared vendor headers, we restore the kernel's
 * definitions here after all vendor includes are processed.  In kernel
 * builds, the kernel versions are safer (ARRAY_SIZE has __must_be_array
 * type check, ALIGN uses __ALIGN_KERNEL for proper u64 handling).
 *
 * Note: re-including <linux/kernel.h> won't work because it has an
 * include guard (_LINUX_KERNEL_H).  We must explicitly #undef and
 * redefine these macros back to the kernel versions.
 *
 * BIT is intentionally NOT restored — the vendor version uses 1ULL
 * which is needed for 64-bit register operations in the driver. */
#ifdef __KERNEL__
#undef ALIGN
#define ALIGN(x, a)		__ALIGN_KERNEL((x), (a))
#undef ALIGN_DOWN
#define ALIGN_DOWN(x, a)	__ALIGN_KERNEL((x) - ((a) - 1), (a))
#undef IS_ALIGNED
#define IS_ALIGNED(x, a)	(((x) & ((typeof(x))(a) - 1)) == 0)
#undef ARRAY_SIZE
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]) + __must_be_array(arr))
#endif

/* === Type aliases (UPPERCASE -> lowercase) === */

/* From common.h */
typedef payload_type_e PAYLOAD_TYPE_E;
typedef mmf_chn_s MMF_CHN_S;
typedef mmf_version_s MMF_VERSION_S;
typedef venc_chn VENC_CHN;
typedef vdec_chn VDEC_CHN;

/* From comm_video.h */
typedef video_frame_s VIDEO_FRAME_S;
typedef video_frame_info_s VIDEO_FRAME_INFO_S;
typedef rotation_e ROTATION_E;
typedef vb_source_e VB_SOURCE_E;
typedef pixel_format_e PIXEL_FORMAT_E;
typedef video_format_e VIDEO_FORMAT_E;
typedef video_display_mode_e VIDEO_DISPLAY_MODE_E;
typedef rect_s RECT_S;
typedef size_s SIZE_S;
typedef border_s BORDER_S;
typedef point_s POINT_S;
typedef crop_info_s CROP_INFO_S;
typedef frame_rate_ctrl_s FRAME_RATE_CTRL_S;
typedef aspect_ratio_e ASPECT_RATIO_E;
typedef aspect_ratio_s ASPECT_RATIO_S;
typedef compress_mode_e COMPRESS_MODE_E;
typedef bayer_format_e BAYER_FORMAT_E;
typedef dynamic_range_e DYNAMIC_RANGE_E;
typedef color_gamut_e COLOR_GAMUT_E;
typedef data_bitwidth_e DATA_BITWIDTH_E;
typedef vb_cal_config_s VB_CAL_CONFIG_S;
typedef bitmap_s BITMAP_S;
typedef operation_mode_e OPERATION_MODE_E;
typedef mirror_type_e MIRROR_TYPE_E;
typedef video_region_info_s VIDEO_REGION_INFO_S;
typedef video_supplement_s VIDEO_SUPPLEMENT_S;
typedef frame_flag_e FRAME_FLAG_E;
typedef wdr_mode_e WDR_MODE_E;
typedef proc_amp_e PROC_AMP_E;
typedef vcodec_perf_fps_s VCODEC_PERF_FPS_S;
typedef isp_frame_info_s ISP_FRAME_INFO_S;
typedef isp_hdr_info_s ISP_HDR_INFO_S;
typedef isp_attach_info_s ISP_ATTACH_INFO_S;
typedef isp_config_info_s ISP_CONFIG_INFO_S;
typedef isp_colorgammut_info_s ISP_COLORGAMMUT_INFO_S;
typedef ldc_attr_s LDC_ATTR_S;
typedef homograph_region_s HOMOGRAPH_REGION_S;
typedef grid_info_attr_s GRID_INFO_ATTR_S;

/* From comm_vdec.h */
typedef video_mode_e VDEC_VIDEO_MODE_E;
typedef vdec_attr_video_s VDEC_ATTR_VIDEO_S;
typedef vdec_chn_attr_s VDEC_CHN_ATTR_S;
typedef vdec_stream_s VDEC_STREAM_S;
typedef vdec_userdata_s VDEC_USERDATA_S;
typedef vdec_decode_error_s VDEC_DECODE_ERROR_S;
typedef vdec_chn_status_s VDEC_CHN_STATUS_S;
typedef video_dec_mode_e VIDEO_DEC_MODE_E;
typedef video_output_order_e VIDEO_OUTPUT_ORDER_E;
typedef vdec_param_video_s VDEC_PARAM_VIDEO_S;
typedef vdec_param_picture_s VDEC_PARAM_PICTURE_S;
typedef vdec_chn_param_s VDEC_CHN_PARAM_S;
typedef vdec_prtcl_param_s VDEC_PRTCL_PARAM_S;
typedef vdec_chn_pool_s VDEC_CHN_POOL_S;
typedef vdec_video_mod_param_s VDEC_VIDEO_MOD_PARAM_S;
typedef vdec_picture_mod_param_s VDEC_PICTURE_MOD_PARAM_S;
typedef vdec_mod_param_s VDEC_MOD_PARAM_S;
typedef vdec_user_data_attr_s VDEC_USER_DATA_ATTR_S;
typedef vdec_capacity_strategy_e VDEC_CAPACITY_STRATEGY_E;
typedef vdec_evnt_e VDEC_EVNT_E;
typedef buffer_info_s BUFFER_INFO_S;
typedef vdec_buffer_info_s VDEC_BUFFER_INFO_S;
typedef seq_initial_info_s SEQ_INITIAL_INFO_S;

/* From comm_venc.h */
typedef venc_data_type_u VENC_DATA_TYPE_U;
typedef venc_pack_info_s VENC_PACK_INFO_S;
typedef venc_pack_s VENC_PACK_S;
typedef venc_stream_s VENC_STREAM_S;
typedef venc_stream_info_s VENC_STREAM_INFO_S;
typedef venc_stream_info_h264_s VENC_STREAM_INFO_H264_S;
typedef venc_stream_info_h265_s VENC_STREAM_INFO_H265_S;
typedef venc_stream_info_jpeg_s VENC_STREAM_INFO_JPEG_S;
typedef venc_stream_info_prores_s VENC_STREAM_INFO_PRORES_S;
typedef venc_sse_info_s VENC_SSE_INFO_S;
typedef venc_stream_advance_info_h264_s VENC_STREAM_ADVANCE_INFO_H264_S;
typedef venc_stream_advance_info_h265_s VENC_STREAM_ADVANCE_INFO_H265_S;
typedef venc_stream_advance_info_jpeg_s VENC_STREAM_ADVANCE_INFO_JPEG_S;
typedef venc_stream_advance_info_prores_s VENC_STREAM_ADVANCE_INFO_PRORES_S;
typedef venc_mpf_cfg_s VENC_MPF_CFG_S;
typedef venc_pic_receive_mode_e VENC_PIC_RECEIVE_MODE_E;
typedef venc_attr_jpeg_s VENC_ATTR_JPEG_S;
typedef venc_attr_h264_s VENC_ATTR_H264_S;
typedef venc_attr_h265_s VENC_ATTR_H265_S;
typedef venc_attr_prores_s VENC_ATTR_PRORES_S;
typedef venc_attr_s VENC_ATTR_S;
typedef venc_gop_mode_e VENC_GOP_MODE_E;
typedef venc_gop_normalp_s VENC_GOP_NORMALP_S;
typedef venc_gop_dualp_s VENC_GOP_DUALP_S;
typedef venc_gop_smartp_s VENC_GOP_SMARTP_S;
typedef venc_gop_advsmartp_s VENC_GOP_ADVSMARTP_S;
typedef venc_gop_bipredb_s VENC_GOP_BIPREDB_S;
typedef venc_gop_attr_s VENC_GOP_ATTR_S;
typedef venc_chn_attr_s VENC_CHN_ATTR_S;
typedef venc_recv_pic_param_s VENC_RECV_PIC_PARAM_S;
typedef venc_chn_status_s VENC_CHN_STATUS_S;
typedef venc_h264_slice_split_s VENC_H264_SLICE_SPLIT_S;
typedef venc_h264_intra_pred_s VENC_H264_INTRA_PRED_S;
typedef venc_h264_trans_s VENC_H264_TRANS_S;
typedef venc_h264_entropy_s VENC_H264_ENTROPY_S;
typedef venc_h264_poc_s VENC_H264_POC_S;
typedef venc_h264_dblk_s VENC_H264_DBLK_S;
typedef venc_h264_vui_s VENC_H264_VUI_S;
typedef venc_h265_vui_s VENC_H265_VUI_S;
typedef venc_jpeg_param_s VENC_JPEG_PARAM_S;
typedef venc_mjpeg_param_s VENC_MJPEG_PARAM_S;
typedef venc_prores_param_s VENC_PRORES_PARAM_S;
typedef venc_roi_attr_s VENC_ROI_ATTR_S;
typedef venc_roi_attr_ex_s VENC_ROI_ATTR_EX_S;
typedef venc_roibg_frame_rate_s VENC_ROIBG_FRAME_RATE_S;
typedef venc_ref_param_s VENC_REF_PARAM_S;
typedef venc_jpeg_encode_mode_e VENC_JPEG_ENCODE_MODE_E;
typedef venc_stream_buf_info_s VENC_STREAM_BUF_INFO_S;
typedef venc_h265_slice_split_s VENC_H265_SLICE_SPLIT_S;
typedef venc_h265_pu_s VENC_H265_PU_S;
typedef venc_h265_trans_s VENC_H265_TRANS_S;
typedef venc_h265_entropy_s VENC_H265_ENTROPY_S;
typedef venc_h265_dblk_s VENC_H265_DBLK_S;
typedef venc_h265_sao_s VENC_H265_SAO_S;
typedef venc_intra_refresh_mode_e VENC_INTRA_REFRESH_MODE_E;
typedef venc_intra_refresh_s VENC_INTRA_REFRESH_S;
typedef venc_modtype_e VENC_MODTYPE_E;
typedef venc_mod_h264e_s VENC_MOD_H264E_S;
typedef venc_mod_h265e_s VENC_MOD_H265E_S;
typedef venc_mod_jpege_s VENC_MOD_JPEGE_S;
typedef venc_mod_rc_s VENC_MOD_RC_S;
typedef venc_mod_venc_s VENC_MOD_VENC_S;
typedef venc_chn_param_s VENC_CHN_PARAM_S;
typedef venc_param_mod_s VENC_PARAM_MOD_S;
typedef venc_chn_pool_s VENC_CHN_POOL_S;
typedef venc_framelost_s VENC_FRAMELOST_S;
typedef venc_superframe_cfg_s VENC_SUPERFRAME_CFG_S;
typedef venc_cu_prediction_s VENC_CU_PREDICTION_S;
typedef venc_skip_bias_s VENC_SKIP_BIAS_S;
typedef venc_debreatheffect_s VENC_DEBREATHEFFECT_S;
typedef venc_hierarchical_qp_s VENC_HIERARCHICAL_QP_S;
typedef venc_rc_advparam_s VENC_RC_ADVPARAM_S;
typedef venc_frame_param_s VENC_FRAME_PARAM_S;
typedef venc_foreground_protect_s VENC_FOREGROUND_PROTECT_S;
typedef venc_scene_mode_e VENC_SCENE_MODE_E;
typedef venc_svc_param_s VENC_SVC_PARAM_S;
typedef venc_sse_cfg_s VENC_SSE_CFG_S;
typedef user_frame_info_s USER_FRAME_INFO_S;
typedef user_rc_info_s USER_RC_INFO_S;

/* VUI sub-structs */
typedef venc_vui_h264_time_info_s VENC_VUI_H264_TIME_INFO_S;
typedef venc_vui_aspect_ratio_s VENC_VUI_ASPECT_RATIO_S;
typedef venc_vui_video_signal_s VENC_VUI_VIDEO_SIGNAL_S;
typedef venc_vui_bitstream_restric_s VENC_VUI_BITSTREAM_RESTRIC_S;
typedef venc_vui_h265_time_info_s VENC_VUI_H265_TIME_INFO_S;

/* Enum types from comm_venc.h */
typedef h264e_nalu_type_e H264E_NALU_TYPE_E;
typedef h265e_nalu_type_e H265E_NALU_TYPE_E;
typedef h265e_refresh_type_e H265E_REFRESH_TYPE_E;
typedef h264e_refslice_type_e H264E_REFSLICE_TYPE_E;
typedef h264e_entropy H264E_ENTROPY;
typedef h264e_profile H264E_PROFILE;
typedef jpege_pack_type_e JPEGE_PACK_TYPE_E;
typedef jpege_marker_type_e JPEGE_MARKER_TYPE_E;
typedef jpege_format_e JPEGE_FORMAT_E;
typedef prores_pack_type_e PRORES_PACK_TYPE_E;
typedef h264e_ref_type_e H264E_REF_TYPE_E;

/* From comm_rc.h */
typedef venc_rc_mode_e VENC_RC_MODE_E;
typedef venc_rc_attr_s VENC_RC_ATTR_S;
typedef venc_rc_param_s VENC_RC_PARAM_S;
typedef venc_rc_qpmap_mode_e VENC_RC_QPMAP_MODE_E;
typedef venc_rc_priority_e VENC_RC_PRIORITY_E;
typedef venc_framelost_mode_e VENC_FRAMELOST_MODE_E;
typedef venc_superfrm_mode_e VENC_SUPERFRM_MODE_E;

/* RC attribute sub-structs */
typedef venc_h264_cbr_s VENC_H264_CBR_S;
typedef venc_h264_vbr_s VENC_H264_VBR_S;
typedef venc_h264_avbr_s VENC_H264_AVBR_S;
typedef venc_h264_fixqp_s VENC_H264_FIXQP_S;
typedef venc_h264_ubr_s VENC_H264_UBR_S;
typedef venc_h264_qpmap_s VENC_H264_QPMAP_S;
typedef venc_h265_qpmap_s VENC_H265_QPMAP_S;
typedef venc_mjpeg_cbr_s VENC_MJPEG_CBR_S;
typedef venc_mjpeg_fixqp_s VENC_MJPEG_FIXQP_S;
typedef venc_mjpeg_vbr_s VENC_MJPEG_VBR_S;

/* RC param sub-structs */
typedef venc_param_h264_cbr_s VENC_PARAM_H264_CBR_S;
typedef venc_param_h264_vbr_s VENC_PARAM_H264_VBR_S;
typedef venc_param_h264_avbr_s VENC_PARAM_H264_AVBR_S;
typedef venc_param_h264_ubr_s VENC_PARAM_H264_UBR_S;
typedef venc_param_h264_qvbr_s VENC_PARAM_H264_QVBR_S;
typedef venc_param_h265_cbr_s VENC_PARAM_H265_CBR_S;
typedef venc_param_h265_vbr_s VENC_PARAM_H265_VBR_S;
typedef venc_param_h265_avbr_s VENC_PARAM_H265_AVBR_S;
typedef venc_param_h265_ubr_s VENC_PARAM_H265_UBR_S;
typedef venc_param_h265_qvbr_s VENC_PARAM_H265_QVBR_S;
typedef venc_param_mjpeg_cbr_s VENC_PARAM_MJPEG_CBR_S;
typedef venc_param_mjpeg_vbr_s VENC_PARAM_MJPEG_VBR_S;

/* From comm_vb.h */
typedef vb_config_s VB_CONFIG_S;
typedef vb_pool_config_s VB_POOL_CONFIG_S;
typedef vb_pool_config_ex_s VB_POOL_CONFIG_EX_S;
typedef vb_remap_mode_e VB_REMAP_MODE_E;
typedef vb_pool VB_POOL;
typedef vb_blk VB_BLK;

/* CVI_FR32 — fixed-point 32-bit fraction used by rate control.
 * Same as CVI_FLOAT in this driver context (32-bit float). */
typedef CVI_FLOAT CVI_FR32;

/* Error code aliases: driver code uses CVI_ERR_VENC_* naming,
 * uapi headers define DRV_ERR_VENC_* */
#define CVI_ERR_VENC_ILLEGAL_PARAM  DRV_ERR_VENC_ILLEGAL_PARAM
#define CVI_ERR_VENC_NULL_PTR       DRV_ERR_VENC_NULL_PTR
#define CVI_ERR_VENC_NOT_SUPPORT    DRV_ERR_VENC_NOT_SUPPORT
#define CVI_ERR_VENC_BUSY           DRV_ERR_VENC_BUSY
#define CVI_ERR_VENC_NOT_CONFIG     DRV_ERR_VENC_NOT_CONFIG
#define CVI_ERR_VENC_NOT_PERM       DRV_ERR_VENC_NOT_PERM
#define CVI_ERR_VENC_INVALID_CHNID  DRV_ERR_VENC_INVALID_CHNID
#define CVI_ERR_VENC_EXIST          DRV_ERR_VENC_EXIST
#define CVI_ERR_VENC_UNEXIST        DRV_ERR_VENC_UNEXIST
#define CVI_ERR_VENC_NOMEM          DRV_ERR_VENC_NOMEM
#define CVI_ERR_VENC_NOBUF          DRV_ERR_VENC_NOBUF
#define CVI_ERR_VENC_BUF_EMPTY      DRV_ERR_VENC_BUF_EMPTY
#define CVI_ERR_VENC_BUF_FULL       DRV_ERR_VENC_BUF_FULL
#define CVI_ERR_VENC_SYS_NOTREADY   DRV_ERR_VENC_SYS_NOTREADY
#define CVI_ERR_VENC_BADADDR        DRV_ERR_VENC_BADADDR
#define CVI_ERR_VENC_SIZE_NOT_ENOUGH DRV_ERR_VENC_SIZE_NOT_ENOUGH
#define CVI_ERR_VENC_INVALID_VB     DRV_ERR_VENC_INVALID_VB
#define CVI_ERR_VENC_GET_STREAM_END DRV_ERR_VENC_GET_STREAM_END
#define CVI_ERR_VENC_INVALILD_RET   DRV_ERR_VENC_INVALILD_RET

/* VB constants used by driver code */
#undef VB_COMM_POOL_MAX_CNT
#define VB_COMM_POOL_MAX_CNT VB_POOL_MAX_BLK

/* Note: VENC_H265_CBR_S, VENC_H265_VBR_S, VENC_H265_AVBR_S,
 * VENC_H265_FIXQP_S, VENC_H265_UBR_S, VENC_H265_QVBR_S
 * are already defined as uppercase typedefs in uapi comm_rc.h (they alias
 * the H264 struct tags), so no additional typedef needed here. */

/* === Section 2: Safe member name macros (camelCase -> snake_case) ===
 * Only names that are exclusively used as struct member accesses in
 * driver code (never as variable/parameter names) are macro-mapped.
 * The remaining ~64 names that also appear as local variables or
 * function parameters must be fixed manually in driver source code. */

/* b_ prefix (boolean) */
#define bAbsQp b_abs_qp
#define bByFrame b_by_frame
#define bEnablePred b_enable_pred
#define bEndOfFrame b_end_of_frame
#define bFrmLostOpen b_frm_lost_open
#define bJpegSnapEnd b_jpeg_snap_end
#define bSingleLumaBuf b_single_luma_buf
#define bVariFpsEn b_vari_fps_en

/* en_ prefix (enum) */
#define enCompressMode en_compress_mode
#define enColorGamut en_color_gamut
#define enH264EType en_h264e_type
#define enH265EType en_h265e_type
#define enH264eVBSource en_h264e_vb_source
#define enH265eVBSource en_h265e_vb_source
#define enJpegeFormat en_jpege_format
#define enPixelFormat en_pixel_format
#define enRefreshType en_refresh_type
#define enVdecVBSource en_vdec_vb_source
#define enVencModType en_venc_mod_type
#define enVideoFormat en_video_format

/* fr32 prefix (fixed-point rate) */
#define fr32DstFrameRate fr32_dst_frame_rate

/* pu8 prefix */
#define pu8Addr pu8_addr
#define pu8VirAddr viraddr

/* s32_ prefix (signed 32-bit) */
#define s32DstFrmRate s32_dst_frm_rate
#define s32FirstFrameStartQp s32_first_frame_start_qp
#define s32Qp s32_qp

/* st_ prefix (struct) */
#define stAttrH264e st_attr_h264e
#define stCropCfg st_crop_cfg
#define stGopAttr st_gop_attr
#define stH264Cbr st_h264_cbr
#define stH264FixQp st_h264_fixqp
#define stH264AVbr st_h264_avbr
#define stH264Ubr st_h264_ubr
#define stH264Vbr st_h264_vbr
#define stH265Cbr st_h265_cbr
#define stH265FixQp st_h265_fixqp
#define stH265QpMap st_h265_qpmap
#define stH265AVbr st_h265_avbr
#define stH265Ubr st_h265_ubr
#define stH265Vbr st_h265_vbr
#define stMjpegCbr st_mjpeg_cbr
#define stMjpegVbr st_mjpeg_vbr
#define stParamH264Cbr st_param_h264_cbr
#define stParamH264AVbr st_param_h264_avbr
#define stParamH264Ubr st_param_h264_ubr
#define stParamH264Vbr st_param_h264_vbr
#define stParamH265AVbr st_param_h265_avbr
#define stParamH265Cbr st_param_h265_cbr
#define stParamH265Ubr st_param_h265_ubr
#define stParamH265Vbr st_param_h265_vbr
#define stPictureModParam st_picture_mod_param
#define stRcAttr st_rc_attr
#define stRect st_rect
#define stUserFrame st_user_frame
#define stVencStrmInfo st_venc_strm_info
#define stVideoModParam st_video_mod_param

/* u32_ prefix (unsigned 32-bit) */
#define u32Base u32_base
#define u32BufSize u32_buf_size
#define u32CurPacks u32_cur_packs
#define u32Enhance u32_enhance
#define u32EntropyEncModeI u32_entropy_enc_mode_i
#define u32EntropyEncModeP u32_entropy_enc_mode_p
#define u32Height u32_height
#define u32LeftEncPics u32_left_enc_pics
#define u32LeftPics u32_left_pics
#define u32LeftRecvPics u32_left_recv_pics
#define u32LeftStreamBytes u32_left_stream_bytes
#define u32LeftStreamFrames u32_left_stream_frames
#define u32MCUPerECS u32_mcu_per_ecs
#define u32MaxBitRate u32_max_bit_rate
#define u32MaxPicHeight u32_max_pic_height
#define u32MaxPicWidth u32_max_pic_width
#define u32MaxSliceNum u32_max_slice_num
#define u32MaxStrmCnt u32_max_strm_cnt
#define u32MiniBufMode u32_mini_buf_mode
#define u32Offset u32_offset
#define u32PackCount u32_pack_count
#define u32ParallelMode u32_parallel_mode
#define u32PicHeight u32_pic_height
#define u32PicWidth u32_pic_width
#define u32PollWakeUpFrmCnt u32_poll_wake_up_frm_cnt
#define u32Priority u32_priority
#define u32Seq u32_seq
#define u32SingleEsBufSize u32_single_es_buf_size
#define u32UserDataMaxLen u32_user_data_max_len
#define u32Width u32_width

/* u64_ prefix (unsigned 64-bit) */
#define u64PhyAddr u64_phy_addr
#define u64PTS u64_pts

/* st_ prefix — additional VENC_PARAM_MOD_S member */
#define stVencModParam st_venc_mod_param

/* pst_ prefix (pointer to struct) */
#define pstPack pst_pack

/* Union member in venc_pack_s */
#define DataType data_type

#endif /* __CVI_TYPE_COMPAT_H__ */