#ifndef __VPSS_DEFINE_H__
#define __VPSS_DEFINE_H__


/*-------- SW config--------*/

/* tile update API: cv190x uses vpss_tile_update */
#define VPSS_SUPPORT_TILE_UPDATE  1
/* tile parameters */
#define VPSS_V_TILE_MAX_H      384
#define VPSS_TILE_H_GUARD      128
#define VPSS_TILE_V_GUARD      64
#define VPSS_H_TILE_MAX_NUM    2
#define VPSS_V_TILE_MAX_NUM    4
#define VPSS_V_TILE_ALIGN_OUT  64

/* cmdq buffer size */
#define VPSS_CMDQ_BUF_SIZE     0x1e000
/* Additional tasks, Use CMDQ */
#define EXT_TASK_VPSS_INDEX    2



/*-------- HW config--------*/

#define VPSS_CORE_NUM          3
#define VPSS_DEVICE_NUM        2

/* gop / border / cover */
#define VPSS_GOP_NUM           1
#define VPSS_GOP_OW_NUM        8
#define VPSS_BORDER_VPP_NUM    4
#define VPSS_COVER_NUM         4

/* img input pitch alignment */
#define VPSS_IMG_IN_PITCH_ALIGN 32


/* per-core definitions */
/* vpss0 */
#define VPSS0_NAME              "vpss_v0"
#define VPSS0_CLK_NAME          "clk_vpss0"
#define VPSS0_SUPPORT_RDMA      1
#define VPSS0_SUPPORT_SBM       1
#define VPSS0_VGOP_NUM          1
#define VPSS0_HW_LIMIT_WIDTH    1088

/* vpss1 */
#define VPSS1_NAME              "vpss_v1"
#define VPSS1_CLK_NAME          "clk_vpss1"
#define VPSS1_SUPPORT_RDMA      0
#define VPSS1_SUPPORT_SBM       0
#define VPSS1_VGOP_NUM          1
#define VPSS1_HW_LIMIT_WIDTH    1088

/* vpss2 */
#define VPSS2_NAME              "vpss_v2"
#define VPSS2_CLK_NAME          "clk_vpss2"
#define VPSS2_SUPPORT_RDMA      1
#define VPSS2_SUPPORT_SBM       0
#define VPSS2_VGOP_NUM          1
#define VPSS2_HW_LIMIT_WIDTH    1920

#endif
