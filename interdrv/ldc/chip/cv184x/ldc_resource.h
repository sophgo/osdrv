#ifndef __LDC_RESOURCE_H__
#define __LDC_RESOURCE_H__

#include "osal.h"

const osal_resource ldc_resource_table[] = {
	{
		.name  = "ldc0",
		.start = 0x0a096000,
		.end   = 0x0a097fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "ldc0",
		.start = 62,
		.end   = 62,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "reg_clk_ldc_vip_en",
		.start = 0x030020f0,
		.end   = 15,
		.flags = OSAL_IORESOURCE_CLK,
	},
};

#endif
