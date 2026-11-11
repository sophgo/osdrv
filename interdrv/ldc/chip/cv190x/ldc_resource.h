#ifndef __LDC_RESOURCE_H__
#define __LDC_RESOURCE_H__

#include "osal.h"

const osal_resource ldc_resource_table[] = {
	{
		.name  = "ldc0",
		.start = 0x0a0c0000,
		.end   = 0x0a0c0fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
#ifdef CONFIG_C906B
	{
		.name  = "ldc0",
		.start = 28,
		.end   = 28,
		.flags = OSAL_IORESOURCE_IRQ,
	},
#else
	{
		.name  = "ldc0",
		.start = 24,
		.end   = 24,
		.flags = OSAL_IORESOURCE_IRQ,
	},
#endif
	{
		.name  = "reg_clk_ldc_vip_en",
		.start = 0x0300200c,
		.end   = 22,
		.flags = OSAL_IORESOURCE_CLK,
	},
};

#endif
