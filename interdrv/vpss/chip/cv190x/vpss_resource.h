#ifndef __VPSS_RESOURCE_H__
#define __VPSS_RESOURCE_H__

#include "osal.h"

const osal_resource vpss_resource_table[] = {
	{
		.name  = "vpss_v0",
		.start = 0x0a0a0000,
		.end   = 0x0a0affff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "vpss_v1",
		.start = 0x0a0b0000,
		.end   = 0x0a0bffff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "vpss_v2",
		.start = 0x0a0f0000,
		.end   = 0x0a0fffff,
		.flags = OSAL_IORESOURCE_MEM,
	},
#ifdef CONFIG_C906B
	{
		.name  = "vpss_v0",
		.start = 64,
		.end   = 64,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "vpss_v1",
		.start = 41,
		.end   = 41,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "vpss_v2",
		.start = 42,
		.end   = 42,
		.flags = OSAL_IORESOURCE_IRQ,
	},
#else
	{
		.name  = "vpss_v0",
		.start = 45,
		.end   = 45,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "vpss_v1",
		.start = 27,
		.end   = 27,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "vpss_v2",
		.start = 28,
		.end   = 28,
		.flags = OSAL_IORESOURCE_IRQ,
	},
#endif
	{
		.name  = "clk_vpss0",
		.start = 0x0300200c,
		.end   = 23,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_vpss1",
		.start = 0x0300200c,
		.end   = 24,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_vpss2",
		.start = 0x0300200c,
		.end   = 25,
		.flags = OSAL_IORESOURCE_CLK,
	},
};

#endif
