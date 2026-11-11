#ifndef __SYS_RESOURCE_H__
#define __SYS_RESOURCE_H__

#include "osal.h"

/* Chip resource table for AliOS (no DTS).
 * On Linux, resources come from DTS — this table is unused but harmless.
 * Layout of osal_resource matches Linux struct resource for safe cross-casting. */

const osal_resource sys_resource_table[] = {
	{
		.name  = "vi_sys",
		.start = 0x0a0C8000,
		.end   = 0x0a0D7FFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "top_base",
		.start = 0x03000000,
		.end   = 0x0300FFFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "rtc_base",
		.start = 0x05026000,
		.end   = 0x05026FFF,
		.flags = OSAL_IORESOURCE_MEM,
	},
};

#endif
