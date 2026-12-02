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
		.name  = "reg_vc_clk_video_axi_en",
		.start = 0x030020e8,
		.end   = 14,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_vc_clk_vc_src0_en",
		.start = 0x030020e8,
		.end   = 15,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_vc_clk_vc_src1_en",
		.start = 0x030020e8,
		.end   = 16,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_clk_apb_en_vcsys",
		.start = 0x030020f0,
		.end   = 31,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_clk_apb_en_ve",
		.start = 0x030020f4,
		.end   = 0,
		.flags = OSAL_IORESOURCE_CLK,
	},
	{
		.name  = "reg_clk_apb_en_jpeg",
		.start = 0x030020f4,
		.end   = 1,
		.flags = OSAL_IORESOURCE_CLK,
	},
};

#endif
