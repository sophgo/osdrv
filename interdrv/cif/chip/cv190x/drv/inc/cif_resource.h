#ifndef __CIF_RESOURCE_H__
#define __CIF_RESOURCE_H__

#include "osal.h"
#include "driver_cif.h"

/*
 * AliOS resource table (no DTS / MMU).
 * Linux ignores this and uses DTS instead.
 * AliOS uses this for osal_platform_get_*_byname() lookups.
 */
const osal_resource cif_resource_table[] = {
	{
		.name  = CIF_RES_NAME_MAC0,
		.start = SENSOR_MAC0_BASE,
		.end   = SENSOR_MAC0_BASE + 0x1FFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = CIF_RES_NAME_WRAP0,
		.start = DPHY_TOP_BASE,
		.end   = DPHY_TOP_BASE + 0xFFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = CIF_RES_NAME_MAC1,
		.start = SENSOR_MAC1_BASE,
		.end   = SENSOR_MAC1_BASE + 0x1FFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = CIF_RES_NAME_MCLK_GEN,
		.start = CIF_MCLK_GEN_PHYS_BASE,
		.end   = CIF_MCLK_GEN_PHYS_BASE + 0xFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = CIF_IRQ_NAME_MAC0,
		.start = VIVO_INT_CSI_MAC0,
		.end   = VIVO_INT_CSI_MAC0,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = CIF_IRQ_NAME_MAC1,
		.start = VIVO_INT_CSI_MAC1,
		.end   = VIVO_INT_CSI_MAC1,
		.flags = OSAL_IORESOURCE_IRQ,
	},
};

#endif
