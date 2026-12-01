#ifndef __VC_RESOURCE_H__
#define __VC_RESOURCE_H__

#include "osal.h"

const osal_resource vc_resource_table[] = {
	{
		.name  = "venc_reg",
		.start = 0x0b020000,
		.end   = 0x0b020fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "venc_top_reg",
		.start = 0x0b030000,
		.end   = 0x0b030fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "venc_sbm_reg",
		.start = 0x0b058000,
		.end   = 0x0b058fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "venc_mmu_reg",
		.start = 0x0b050000,
		.end   = 0x0b050fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "venc_irq",
		.start = 21,
		.end   = 21,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "venc_sbm_irq",
		.start = 23,
		.end   = 23,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "jpu_reg",
		.start = 0x0b000000,
		.end   = 0x0b000fff,
		.flags = OSAL_IORESOURCE_MEM,
	},
	{
		.name  = "jpu_irq",
		.start = 20,
		.end   = 20,
		.flags = OSAL_IORESOURCE_IRQ,
	},
	{
		.name  = "clk_axi_video_codec",
		.start = 0x03002008,
		.end   = 8,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_vc_src0",
		.start = 0x03002008,
		.end   = 9,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_vc_src1",
		.start = 0x0300200c,
		.end   = 28,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		/* JPEG core gate, REG_CLK_EN_2 bit 12 (matches linux
		 * clk-cv190x.c CV190X_CLK_JPEG).  The JPEG register file
		 * sits behind it; dev_jpu_probe() treats it as mandatory. */
		.name  = "clk_jpeg",
		.start = 0x03002008,
		.end   = 12,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_h264c",
		.start = 0x03002008,
		.end   = 10,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_apb_h264c",
		.start = 0x03002008,
		.end   = 14,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "clk_apb_jpeg",
		.start = 0x03002008,
		.end   = 13,
		.flags = OSAL_IORESOURCE_CLK,
	},
};

#endif
