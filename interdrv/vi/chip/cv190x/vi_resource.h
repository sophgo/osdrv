#ifndef __VI_RESOURCE_H__
#define __VI_RESOURCE_H__

#include "osal.h"

/* Chip resource table for AliOS (no DTS).
 * On Linux, resources come from DTS — this table is unused but harmless. */

const osal_resource vi_resource_table[] = {
	{
		.name  = "isp",
		.start = 0x0a000000,
		.end   = 0x0a07ffff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "isp",
		.start = 24,  /* matches DTS: interrupts = <24 IRQ_TYPE_LEVEL_HIGH> */
		.end   = 24,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "reg_clk_csi_be_vip_en",
		.start = 0x030020f0,
		.end   = 8,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_clk_csi_mac0_vip_en",
		.start = 0x030020f0,
		.end   = 5,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_clk_csi_mac1_vip_en",
		.start = 0x030020f0,
		.end   = 6,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_clk_csi_mac2_vip_en",
		.start = 0x030020f0,
		.end   = 7,
		.flags = OSAL_IORESOURCE_CLK,
	},
};

#endif
