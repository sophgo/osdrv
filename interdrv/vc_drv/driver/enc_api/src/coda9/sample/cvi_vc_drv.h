/*
 * Compatibility header for coda988 integration into vc_drv.
 * Provides the types, macros, and function declarations that were
 * originally in coda988's cvi_vc_drv.h, mapped to vc_drv's VDI layer.
 */
#ifndef __CVI_VC_DRV_H__
#define __CVI_VC_DRV_H__

#ifndef PLATFORM_ALIOS
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/io.h>
#endif

/* cvi_venc.h removed - it's a user-space MPP API header that requires
 * linux/cvi_comm_video.h and other user-space includes not available
 * in kernel module builds. The REG_TYPE and register access functions
 * are sufficient for kernel module use. */

/* Register access functions - implemented in coda9_vpu_bridge.c.
 * These bridge the coda988 cvi_vc_drv register access API to vc_drv's
 * VDI layer, which uses vdi_read/write_register for the same MMIO space.
 * REG_CTRL maps to the VPU control register space (offset 0x0).
 * REG_SBM   maps to the Stream Buffer Manager register space (offset 0x4000).
 * REG_REMAP maps to the address remap register space (offset 0x4200).
 */
typedef enum {
	REG_CTRL = 0,
	REG_SBM,
	REG_REMAP,
} REG_TYPE;

unsigned int cvi_vc_drv_read_vc_reg(REG_TYPE eRegType, unsigned long addr);
void cvi_vc_drv_write_vc_reg(REG_TYPE eRegType, unsigned long addr,
			     unsigned int data);

/* Macros matching the original coda988 driver API */
#define CtrlWriteReg(CORE, ADDR, DATA)	cvi_vc_drv_write_vc_reg(REG_CTRL, ADDR, DATA)
#define CtrlReadReg(CORE, ADDR)		cvi_vc_drv_read_vc_reg(REG_CTRL, ADDR)
#define RemapWriteReg(CORE, ADDR, DATA)	cvi_vc_drv_write_vc_reg(REG_REMAP, ADDR, DATA)
#define RemapReadReg(CORE, ADDR)	cvi_vc_drv_read_vc_reg(REG_REMAP, ADDR)

#endif /* __CVI_VC_DRV_H__ */
