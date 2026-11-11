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
		.start = 20,  /* matches legacy alios vi_core.c ISP_TOP_INT */
		.end   = 20,
		.flags = OSAL_IORESOURCE_IRQ,
	},
};

#endif
