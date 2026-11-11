#ifndef _VI_IP_COMM_H_
#define _VI_IP_COMM_H_

#include "isp/vi_tun_cfg.h"
#include "isp/vi_isp.h"
#include "comm_vi.h"
#include "vi_common.h"
#include "osal.h"
#include "vi_ip_types.h"   /* shared types extracted from this file (identical across chips) */


enum isp_blk_id_t {
	ISP_BLK_ID_PRE_RAW_FE0,
	ISP_BLK_ID_CSIBDG0,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG0,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG0_GB,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG0_GR,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG0_R,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG1,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG1_GB,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG1_GR,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG1_R,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG2,
	ISP_BLK_ID_DMA_CTL_CSI0_BDG3,
	ISP_BLK_ID_PRE_RAW_FE0_LSC0,
	ISP_BLK_ID_PRE_RAW_FE0_LSC1,
	ISP_BLK_ID_DMA_CTL_FE0_CLSC_LE,
	ISP_BLK_ID_AE_HIST_FE0,
	ISP_BLK_ID_DMA_CTL_FE0_AE_HIST_LE,
	ISP_BLK_ID_DMA_CTL_FE0_AE_HIST_SE,

	ISP_BLK_ID_PRE_RAW_FE1,
	ISP_BLK_ID_CSIBDG1,
	ISP_BLK_ID_DMA_CTL_CSI1_BDG0,
	ISP_BLK_ID_DMA_CTL_CSI1_BDG1,
	ISP_BLK_ID_PRE_RAW_FE1_LSC0,
	ISP_BLK_ID_PRE_RAW_FE1_LSC1,
	ISP_BLK_ID_DMA_CTL_FE1_CLSC_LE,
	ISP_BLK_ID_AE_HIST_FE1,
	ISP_BLK_ID_DMA_CTL_FE1_AE_HIST_LE,
	ISP_BLK_ID_DMA_CTL_FE1_AE_HIST_SE,

	ISP_BLK_ID_PRE_RAW_FE2,
	ISP_BLK_ID_CSIBDG2,
	ISP_BLK_ID_DMA_CTL_CSI2_BDG0,
	ISP_BLK_ID_PRE_RAW_FE2_LSC0,
	ISP_BLK_ID_DMA_CTL_FE2_CLSC_LE,
	ISP_BLK_ID_AE_HIST_FE2,
	ISP_BLK_ID_DMA_CTL_FE2_AE_HIST_LE,

	ISP_BLK_ID_WDMA_CORE1,
	ISP_BLK_ID_WDMA_CORE2,
	ISP_BLK_ID_WDMA_CORE3,
	ISP_BLK_ID_WDMA_CORE4,
	ISP_BLK_ID_WDMA_CORE_LAST = ISP_BLK_ID_WDMA_CORE4,

	ISP_BLK_ID_RAWTOP0,
	ISP_BLK_ID_RAWTOP1,
	ISP_BLK_ID_BNR,
	ISP_BLK_ID_FUSION,
	ISP_BLK_ID_MAPCURVE,
	ISP_BLK_ID_BLC_DG_WB0,
	ISP_BLK_ID_BLC_DG_WB1,
	ISP_BLK_ID_DPC,
	ISP_BLK_ID_AF,
	ISP_BLK_ID_DMA_CTL_AF_W,

	ISP_BLK_ID_LSCR,
	ISP_BLK_ID_DMA_CTL_LSCR_HIST,
	ISP_BLK_ID_DRC,
	ISP_BLK_ID_DMA_CTL_DRC_POLY_R,
	ISP_BLK_ID_DMA_CTL_DRC_POLY_W,
	ISP_BLK_ID_DMA_CTL_DRC_HIST,
	ISP_BLK_ID_CFA,

	ISP_BLK_ID_RGBTOP,
	ISP_BLK_ID_PRE_EE_EXT,
	ISP_BLK_ID_PFR,
	ISP_BLK_ID_CCM,
	ISP_BLK_ID_RGBGAMMA,
	ISP_BLK_ID_RGB_DITHER,
	ISP_BLK_ID_CLUT,
	ISP_BLK_ID_DMA_CTL_CLUT_R,
	ISP_BLK_ID_CSC,

	ISP_BLK_ID_YUVTOP,
	ISP_BLK_ID_YUV_DITHER,
	ISP_BLK_ID_PRE_EE_FRONT,
	ISP_BLK_ID_PRE_EE_BACK,
	ISP_BLK_ID_LDCI,
	ISP_BLK_ID_DMA_CTL_LDCI_W,
	ISP_BLK_ID_DMA_CTL_LDCI_R,
	ISP_BLK_ID_DMA_CTL_LDCI_HIST,
	ISP_BLK_ID_LDCI_MAP_CORE,
	ISP_BLK_ID_TNR,
	ISP_BLK_ID_DMA_CTL_TNR_LD_Y,
	ISP_BLK_ID_DMA_CTL_TNR_LD_C,
	ISP_BLK_ID_DMA_CTL_TNR_LD_MO,
	ISP_BLK_ID_DMA_CTL_TNR_LD_MV,
	ISP_BLK_ID_DMA_CTL_TNR_LD_FCB,
	ISP_BLK_ID_DMA_CTL_TNR_ST_Y,
	ISP_BLK_ID_DMA_CTL_TNR_ST_C,
	ISP_BLK_ID_DMA_CTL_TNR_ST_MO,
	ISP_BLK_ID_DMA_CTL_TNR_ST_MV,
	ISP_BLK_ID_DMA_CTL_TNR_ST_FCB,
	ISP_BLK_ID_DMA_CTL_TNR_ST_MSP,
	ISP_BLK_ID_FBCE,
	ISP_BLK_ID_FBCD,
	ISP_BLK_ID_CNR,
	ISP_BLK_ID_DMA_CTL_CNR_Y_W,
	ISP_BLK_ID_DMA_CTL_CNR_C_W,
	ISP_BLK_ID_DMA_CTL_CNR_Y_R,
	ISP_BLK_ID_DMA_CTL_CNR_C_R,
	ISP_BLK_ID_CA,
	ISP_BLK_ID_CA_LITE,
	ISP_BLK_ID_POST_EE,
	ISP_BLK_ID_YCURVE,
	ISP_BLK_ID_YUV_CROP_Y,
	ISP_BLK_ID_DMA_CTL_YUV_CROP_Y,
	ISP_BLK_ID_YUV_CROP_C,
	ISP_BLK_ID_DMA_CTL_YUV_CROP_C,
	ISP_BLK_ID_DMA_CTL_YUV_RDMA_Y,
	ISP_BLK_ID_DMA_CTL_YUV_RDMA_C,
	ISP_BLK_ID_RESIZE,
	ISP_BLK_ID_DMA_CTL_RESIZE,

	ISP_BLK_ID_ISPTOP,
	ISP_BLK_ID_RDMA_CORE1,
	ISP_BLK_ID_RDMA_CORE2,
	ISP_BLK_ID_RDMA_CORE3,
	ISP_BLK_ID_RDMA_CORE_LAST = ISP_BLK_ID_RDMA_CORE3,
	ISP_BLK_ID_CSIBDG0_LITE,
	ISP_BLK_ID_DMA_CTL_BT0_LITE0,
	ISP_BLK_ID_DMA_CTL_BT0_LITE1,
	ISP_BLK_ID_DMA_CTL_BT0_LITE2,
	ISP_BLK_ID_DMA_CTL_BT0_LITE3,
	ISP_BLK_ID_PRE_RAW_VI_SEL,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE_GB,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE_GR,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_LE_R,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE_GB,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE_GR,
	ISP_BLK_ID_DMA_CTL_PRE_VI_SEL_SE_R,
	ISP_BLK_ID_PRE_RAW_VI_SEL_CROP_LE,
	ISP_BLK_ID_PRE_RAW_VI_SEL_CROP_SE,
	ISP_BLK_ID_CMDQ,

	ISP_BLK_ID_MAX
};

/* =========================================================================
 * CHIP-SPECIFIC BUFFER LAYOUT (cv184x)
 * isp_buf_addrs and _membuf are defined here (not in common) because the
 * set of DMA buffers varies between chip generations.
 * ========================================================================= */

/**
 * enum isp_cnr_plane - CNR buffer plane selector (cv184x)
 */
enum isp_cnr_plane {
	ISP_CNR_Y   = 0,
	ISP_CNR_C   = 1,
	ISP_CNR_MAX = 2,
};

/*
 * struct isp_buf_addrs - DMA buffer physical addresses (cv184x layout)
 */
struct isp_buf_addrs {
	u64 pre_fe[ISP_FE_CHN_MAX][OFFLINE_RAW_BUF_NUM];
	u64 pre_ai_isp[ISP_FE_CHN_MAX][OFFLINE_RAW_BUF_NUM];
	u64 yuv_yuyv[ISP_FE_CHN_MAX][OFFLINE_YUV_BUF_NUM]; /* yuv sensor is yuyv format */
	u64 clsc;
	u64 clut;
	u64 tdnr[TNR_ST_MAX][BUF_MAX];
	u64 ldci_lmap[BUF_MAX];
	u64 drc_poly[BUF_MAX];
	u64 cnr[ISP_CNR_MAX];  /* [ISP_CNR_Y]=luma, [ISP_CNR_C]=chroma */
	u64 msp[MSP_CHN_NUM][MSP_BUF_MAX];
};

/*
 * struct isp_buf_sync - statistics-buffer ownership / lock state.
 * Separates synchronisation primitives and index tracking from the
 * raw address table so lock-held sections touch a smaller cache footprint.
 */
struct isp_buf_sync {
	struct sop_isp_sts_mem sts_mem[BUF_MAX];
	osal_spinlock          pre_fe_sts_lock;
	u8                     pre_fe_sts_busy_idx;
	u8                     pre_fe_sts_in_use;
	osal_spinlock          post_sts_lock;
	u8                     post_sts_busy_idx;
	u8                     post_sts_in_use;
};

struct _membuf {
	struct isp_buf_addrs	addrs;
	struct isp_buf_sync	sync;
};

#endif /* _VI_IP_COMM_H_ */
