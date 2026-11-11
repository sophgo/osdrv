#ifndef _DRIVER_CIF_H_
#define _DRIVER_CIF_H_

/* DTS reg-names / interrupt-names — used with osal_platform_get_*_byname */
#define CIF_RES_NAME_MAC0      "csi_mac0"
#define CIF_RES_NAME_WRAP0     "csi_wrap0"
#define CIF_RES_NAME_MAC1      "csi_mac1"
#define CIF_RES_NAME_PAD_CTRL  "pad_ctrl"
#define CIF_RES_NAME_MCLK_GEN "mclk_gen"
#define CIF_IRQ_NAME_MAC0      "csi0"
#define CIF_IRQ_NAME_MAC1      "csi1"

/* AliOS fallback: physical base addresses (no DTS / MMU) */
#define DPHY_TOP_BASE		(0x0A0D0000)
#define SENSOR_MAC0_BASE	(0x0A0C2000)
#define SENSOR_MAC1_BASE	(0x0A0C4000)
#define CIF_MCLK_GEN_PHYS_BASE	(0x03002800)

/* AliOS fallback: IRQ numbers */
#define VIVO_INT_CSI_MAC0	      26
#define VIVO_INT_CSI_MAC1	      27

#endif
