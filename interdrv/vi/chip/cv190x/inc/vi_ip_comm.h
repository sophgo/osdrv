#ifndef _VI_IP_COMM_H_
#define _VI_IP_COMM_H_

#include "isp/vi_tun_cfg.h"
#include "isp/vi_isp.h"
#include "comm_vi.h"
#include "vi_common.h"
#include "osal.h"
#include "vi_ip_types.h"   /* shared types extracted from this file (identical across chips) */

enum isp_blk_id_t {
	ISP_BLK_ID_CSIBDG0,                  //0
	ISP_BLK_ID_DMA_CTL_CSI0_BDG0,        //1
	ISP_BLK_ID_DMA_CTL_CSI0_BDG1,        //2
	ISP_BLK_ID_DMA_CTL_CSI0_BDG2,        //3
	ISP_BLK_ID_DMA_CTL_CSI0_BDG3,        //4
	ISP_BLK_ID_PRE_RAW_FE0,              //5
	ISP_BLK_ID_PRE_RAW_FE1,              //6
	ISP_BLK_ID_DMA_CTL_CLSC_R,           //7
	ISP_BLK_ID_DMA_CTL_AE_W,             //8
	ISP_BLK_ID_CSIBDG1,                  //9
	ISP_BLK_ID_DMA_CTL_CSI1_BDG0,        //10
	ISP_BLK_ID_WDMA_CORE1,               //11
	ISP_BLK_ID_WDMA_CORE_LAST = ISP_BLK_ID_WDMA_CORE1,
	ISP_BLK_ID_RAWTOP0,                  //12
	ISP_BLK_ID_RAWTOP1,                  //13
	ISP_BLK_ID_BNR,                      //14
	ISP_BLK_ID_LSC,                      //15
	ISP_BLK_ID_BLC_DG_WB,                //16
	ISP_BLK_ID_DPC,                      //17
	ISP_BLK_ID_AF,                       //18
	ISP_BLK_ID_DMA_CTL_AF_W,             //19
	ISP_BLK_ID_AE,                       //20
	ISP_BLK_ID_LSCR,                     //21
	ISP_BLK_ID_DMA_CTL_LSCR_HIST,        //22
	ISP_BLK_ID_DRC,                      //23
	ISP_BLK_ID_DMA_CTL_DRC_POLY_R,       //24
	ISP_BLK_ID_DMA_CTL_DRC_POLY_W,       //25
	ISP_BLK_ID_CFA,                      //26

	ISP_BLK_ID_RGBTOP,                   //27
	ISP_BLK_ID_PRE_EE_EXT,               //28
	ISP_BLK_ID_CCM,                      //29
	ISP_BLK_ID_RGBGAMMA,                 //30
	ISP_BLK_ID_RGB_DITHER,               //31
	ISP_BLK_ID_CLUT,                     //32
	ISP_BLK_ID_CSC,                      //33
	ISP_BLK_ID_HSV_CCTRL,                //34

	ISP_BLK_ID_YUVTOP,                   //35
	ISP_BLK_ID_CADJ,                     //36
	ISP_BLK_ID_YUV_DITHER,               //37
	ISP_BLK_ID_PRE_EE_FRONT,             //38
	ISP_BLK_ID_PRE_EE_BACK,              //39
	ISP_BLK_ID_LDCI,                     //40
	ISP_BLK_ID_LDCI_MAP_CORE,            //41
	ISP_BLK_ID_DMA_CTL_LDCI_W,           //42
	ISP_BLK_ID_DMA_CTL_LDCI_R,           //43
	ISP_BLK_ID_TNR,                      //44
	ISP_BLK_ID_DMA_CTL_TNR_LD_Y,         //45
	ISP_BLK_ID_DMA_CTL_TNR_LD_C,         //46
	ISP_BLK_ID_DMA_CTL_TNR_LD_MO,        //47
	ISP_BLK_ID_DMA_CTL_TNR_ST_Y,         //48
	ISP_BLK_ID_DMA_CTL_TNR_ST_C,         //49
	ISP_BLK_ID_DMA_CTL_TNR_ST_MO,        //50
	ISP_BLK_ID_CNR,                      //51
	ISP_BLK_ID_DMA_CTL_CNR_Y_W,          //52
	ISP_BLK_ID_DMA_CTL_CNR_Y_R,          //53
	ISP_BLK_ID_CA,                       //54
	ISP_BLK_ID_CA_LITE,                  //55
	ISP_BLK_ID_POST_EE,                  //56
	ISP_BLK_ID_YCURVE,                   //57
	ISP_BLK_ID_YUV_CROP_Y,               //58
	ISP_BLK_ID_DMA_CTL_YUV_CROP_Y,       //59
	ISP_BLK_ID_YUV_CROP_C,               //60
	ISP_BLK_ID_DMA_CTL_YUV_CROP_C,       //61

	ISP_BLK_ID_ISPTOP,                   //62
	ISP_BLK_ID_RDMA_CORE1,               //63
	ISP_BLK_ID_PRE_RAW_VI_SEL,           //64
	ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE, //65
	ISP_BLK_ID_DMA_CTL_VI_SEL_DPCM_RX,   //66
	ISP_BLK_ID_PRE_RAW_VI_SEL_CROP_LE,   //67
	ISP_BLK_ID_CMDQ,                     //68

	ISP_BLK_ID_MAX                       //69
};

/* =========================================================================
 * CHIP-SPECIFIC BUFFER LAYOUT (cv190x)
 * isp_buf_addrs and _membuf are defined here (not in common) because the
 * set of DMA buffers varies between chip generations.
 * ========================================================================= */

/**
 * enum isp_cnr_plane - CNR buffer plane selector (cv190x)
 */
enum isp_cnr_plane {
	ISP_CNR_Y   = 0,
	ISP_CNR_C   = 1,
	ISP_CNR_MAX = 2,
};

/*
 * struct isp_buf_addrs - DMA buffer physical addresses (cv190x layout)
 */
struct isp_buf_addrs {
	u64 pre_fe[ISP_FE_CHN_MAX][OFFLINE_RAW_BUF_NUM];
	u64 pre_ai_isp[ISP_FE_CHN_MAX][OFFLINE_RAW_BUF_NUM];
	u64 yuv_yuyv[ISP_FE_CHN_MAX][OFFLINE_YUV_BUF_NUM]; /* yuv sensor is yuyv format */
	u64 clsc_r;
	u64 clut;
	u64 tdnr[TNR_ST_MAX][BUF_MAX];
	u64 ldci_lmap[BUF_MAX];
	u64 drc_poly[BUF_MAX];
	u64 cnr[ISP_CNR_MAX][BUF_MAX];  /* [ISP_CNR_Y/C][BUF_IDX0/1] ping-pong */
	u64 msp[MSP_CHN_NUM][MSP_BUF_MAX];
	u64 y_buf;
	u64 c_buf;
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
