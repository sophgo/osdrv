#ifndef _VI_IP_TYPES_H_
#define _VI_IP_TYPES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "osal.h"   /* u8/u16/u32/u64/bool/uintptr_t */

#define OFFLINE_RAW_BUF_NUM		2
#define OFFLINE_YUV_BUF_NUM		2
#define BUF_NUM				2
#define MSP_CHN_NUM			2
#define MSP_BUF_MAX			3

#ifndef _OFST
#define _OFST(_BLK_T, _REG)       ((uintptr_t)&(((struct _BLK_T *)0)->_REG))
#endif

enum TNR_IDX {
	TNR_ST_Y,
	TNR_ST_C,
	TNR_ST_MV,
	TNR_ST_MO,
	TNR_ST_FCB,
	TNR_ST_MAX,
};

enum BUF_IDX {
	BUF_IDX0,
	BUF_IDX1,
	BUF_MAX,
};

enum sop_isp_raw {
	ISP_PRERAW0,
	ISP_PRERAW1,
	ISP_PRERAW2,
	ISP_PRERAW_LITE0,
	ISP_PRERAW_VIRT0,
	ISP_PRERAW_VIRT1,
	ISP_PRERAW_MAX,
};

enum sop_isp_fe_chn_num {
	ISP_FE_CH0,
	ISP_FE_CH1,
	ISP_FE_CH2,
	ISP_FE_CH3,
	ISP_FE_CHN_MAX,
};

struct _fe_dbg_i {
	u32		fe_idle_sts;
	u32		fe_done_sts;
};

struct _post_dbg_i {
	u32		top_sts_0;
	u32		top_sts_1;
};

struct _dma_dbg_i {
	u32		wdma_err[4];
	u32		wdma_idle[4];
	u32		rdma_err[3];
	u32		rdma_idle[3];
	u8		wdma_cnt;
	u8		rdma_cnt;
};

struct _csi_bdg_chn_dbg_i {
	u32		dbg_0;
	u32		dbg_1;
	u32		dbg_2;
	u32		dbg_3;
};

struct _csibdg_dbg_i {
	u32				bdg_int_sts_0;
	u32				bdg_int_sts_1;
	u32				bdg_fifo_of_cnt;

	struct _csi_bdg_chn_dbg_i	chn_dbg[ISP_FE_CHN_MAX];

	u8				bdg_w_gt_cnt[ISP_FE_CHN_MAX];
	u8				bdg_w_ls_cnt[ISP_FE_CHN_MAX];
	u8				bdg_h_gt_cnt[ISP_FE_CHN_MAX];
	u8				bdg_h_ls_cnt[ISP_FE_CHN_MAX];
};

struct _isp_dg_info {
	struct _fe_dbg_i	fe_sts[ISP_PRERAW_MAX];
	struct _post_dbg_i	post_sts;
	struct _dma_dbg_i	dma_sts;
	struct _csibdg_dbg_i	bdg_dbg[ISP_PRERAW_MAX];
};

struct vi_rect {
	u16 x;
	u16 y;
	u16 w;
	u16 h;
};

struct isp_ccm_cfg {
	u16 coef[3][3];
};

struct vi_fbc_cfg {
	u8	cu_size;
	u8	target_cr; //compression ratio
	u8	is_lossless; // lossless or lossy
	u32	y_bs_size; //Y WDMA seglen
	u32	c_bs_size; //C WDMA seglen
	u32	y_buf_size; //total Y buf size
	u32	c_buf_size; //total C buf size
};

struct slc_cfg_s {
	u32 le_buf_size;
	u32 se_buf_size;
	u32 le_w_thshd;
	u32 se_w_thshd;
	u32 le_r_thshd;
	u32 se_r_thshd;
};

struct slice_buf_s {
	u16 line_delay; //sensor exposure ratio
	u16 buffer; //cover for read/write latency, axi latency..etc
	u8  main_max_grid_size; //main path rgbmap grid size
	u8  sub_max_grid_size; //sub path rgbmap grid size
	u8  min_r_thshd; // minimum read threshold
	struct slc_cfg_s main_path;
	struct slc_cfg_s sub_path;
};
/*
 * To indicate the 1st two pixel in the bayer_raw.
 */
enum isp_bayer_type_e {
	ISP_BAYER_TYPE_BG = 0,
	ISP_BAYER_TYPE_GB,
	ISP_BAYER_TYPE_GR,
	ISP_BAYER_TYPE_RG,
	//for RGBIR
	ISP_BAYER_TYPE_GRGBI = 8,
	ISP_BAYER_TYPE_RGBGI = 9,
	ISP_BAYER_TYPE_GBGRI = 10,
	ISP_BAYER_TYPE_BGRGI = 11,
	ISP_BAYER_TYPE_IGRGB = 12,
	ISP_BAYER_TYPE_IRGBG = 13,
	ISP_BAYER_TYPE_IBGRG = 14,
	ISP_BAYER_TYPE_IGBGR = 15,
//	ISP_BAYER_TYPE_MAX,
};

enum isp_scene_e {
	ISP_SCENE_ISP = 0,
	ISP_SCENE_ONLINE,
	ISP_SCENE_BYPASS,
	ISP_SCENE_MAX,
};

enum isp_bnr_out_e {
	ISP_BNR_OUT_BYPASS = 0,
	ISP_BNR_OUT_B_DELAY,
	ISP_BNR_OUT_FACTOR,
	ISP_BNR_OUT_B_NL,
	ISP_BNR_OUT_RESV_0,
	ISP_BNR_OUT_RESV_1,
	ISP_BNR_OUT_RESV_2,
	ISP_BNR_OUT_RESV_3,
	ISP_BNR_OUT_B_OUT,
	ISP_BNR_OUT_INTENSITY,
	ISP_BNR_OUT_DELTA,
	ISP_BNR_OUT_NOT_SM,
	ISP_BNR_OUT_FLAG_V,
	ISP_BNR_OUT_FLAG_H,
	ISP_BNR_OUT_FLAG_D45,
	ISP_BNR_OUT_FLAG_D135,
	ISP_BNR_OUT_MAX,
};

enum isp_fs_out_e {
	ISP_FS_OUT_FS = 0,
	ISP_FS_OUT_SHORT,
	ISP_FS_OUT_LONG,
	ISP_FS_OUT_0,
	ISP_FS_OUT_MAX,
};

enum isp_raw_path_e {
	ISP_RAW_PATH_LE = 0,
	ISP_RAW_PATH_SE,
	ISP_RAW_PATH_MAX,
};

enum ai_fmt {
	FMT_INT8,
	FMT_FP16,
	FMT_FP32,
	FMT_BF16,
};

enum ai_round {
	ROUND_IEEE_NEAREST_EVEN = 0,     // IEEE round to nearest (even)
	ROUND_IEEE_TO_ZERO = 1,          // IEEE round to zero
	ROUND_IEEE_POS_INF = 2,          // IEEE round to positive infinity
	ROUND_IEEE_NEG_INF = 3,          // IEEE round to negative infinity
	ROUND_NEAREST_UP = 4,            // round to nearest up
	ROUND_AWAY_FROM_ZERO = 5,        // round away from zero
	ROUND_RESERVED_6 = 6,            // reserved
	ROUND_RESERVED_7 = 7,            // reserved
	ROUND_MAX
};

struct _ai_cfg {
	bool is_raw_planar;
	enum ai_fmt fmt;
	enum ai_round round;
};

#ifdef __cplusplus
}
#endif

#endif /* _VI_IP_TYPES_H_ */
