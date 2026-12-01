#ifndef __CODA9_VPU_BRIDGE_H__
#define __CODA9_VPU_BRIDGE_H__

#include "vc_cfg.h"

#ifdef ENABLE_CODA988_ENC

#include "vdi/driver/vcodec.h"
#include "coda9_diag.h"
#include "vdi.h"

/*
 * coda9_vpu_bridge provides the kernel-side functions that coda988's VDI layer
 * expects as extern symbols. In the original coda988_drv, these are provided
 * by cvi_vc_drv.c through the kernel module. In vc_drv, we implement them
 * by bridging to vc_drv's vpu_dev/vpu_manager infrastructure.
 *
 * Key design: since vc_drv and the coda988 adapter run in the same kernel
 * module, we can directly access vc_drv's mapped registers and clocks
 * without needing a /dev/vcodec device node. This eliminates the ioctl
 * round-trip that the original coda988 driver used.
 */

/* Register type enumeration - replaces cvi_vc_drv.h's REG_TYPE.
 * Maps to vc_drv's different MMIO regions:
 *   REG_CTRL -> VPU main registers (vdi_read/write_register)
 *   REG_SBM  -> SBM registers (vc_drv's sbm_reg_base)
 *   REG_REMAP -> Address remap registers (vdi_read/write_register) */
typedef enum {
	REG_CTRL = 0,
	REG_SBM,
	REG_REMAP,
} REG_TYPE;

/* Register access functions - bridge to vc_drv infrastructure.
 * These replace the cvi_vc_drv_read/write_vc_reg functions from
 * the original coda988_drv. */
unsigned int coda9_vc_reg_read(REG_TYPE eRegType, unsigned long addr);
void coda9_vc_reg_write(REG_TYPE eRegType, unsigned long addr, unsigned int data);

/* Convenience macros matching coda988's CtrlReadReg/CtrlWriteReg
 * and RemapReadReg/RemapWriteReg macro names */
#define CtrlReadReg(CORE, ADDR) \
	((void)(CORE), coda9_vc_reg_read(REG_CTRL, ADDR))
#define CtrlWriteReg(CORE, ADDR, DATA) \
	do { (void)(CORE); coda9_vc_reg_write(REG_CTRL, ADDR, DATA); } while (0)
#define RemapReadReg(CORE, ADDR) \
	((void)(CORE), coda9_vc_reg_read(REG_REMAP, ADDR))
#define RemapWriteReg(CORE, ADDR, DATA) \
	do { (void)(CORE); coda9_vc_reg_write(REG_REMAP, ADDR, DATA); } while (0)

/* VDI extern function implementations - bridge to vc_drv vpu_dev.
 * Signatures must match what vdi.c declares as extern. */
int vpu_get_common_memory(vpudrv_buffer_t *vdb);
int vpu_release_common_memory(vpudrv_buffer_t *p_vdb);
int vpu_wait_interrupt(vpudrv_intr_info_t *p_intr_info);
void coda9_prepare_vpu_irq_wait(void);
int vpu_set_clock_gate_ext(struct clk_ctrl_info *p_info);
int vpu_get_instance_pool(vpudrv_buffer_t *p_vdb);
int vpu_open_instance(vpudrv_inst_info_t *p_inst_info);
int vpu_close_instance(vpudrv_inst_info_t *p_inst_info);
int vpu_reset(void);
int vpu_get_register_info(vpudrv_buffer_t *p_vdb_register);
int vpu_get_chip_version(unsigned int *p_chip_version);
int vpu_get_chip_cabability(unsigned int *p_chip_capability);
int vpu_get_clock_frequency(unsigned long *p_clk_rate);
int vpu_get_single_core_config(int *pSingleCoreConfig);
int vpu_op_write(vpu_bit_firmware_info_t *p_bit_firmware_info, size_t len);

/* Lock functions - bridge to osal_mutex */
void vcodec_lock(void);
void vcodec_unlock(void);
int vcodec_trylock(void);
int vcodec_is_locked(void);

/* Coda988 VPU init/shutdown via adapter */
int coda9_vpu_adapter_init(void);
int coda9_vpu_adapter_prepare_vdi(void);
int coda9_vpu_adapter_deinit(void);
int coda9_vpu_adapter_suspend(void);
int coda9_vpu_adapter_resume(void);
int coda9_deassert_vpu_reset(void);
void coda9_cache_bitcode(const Uint16 *code, Uint32 size_in_word);

/* Dump the complete VPU/fabric state before BIT_RUN_COMMAND is written. */
void coda9_diag_dump_pre_run_registers(const char *tag);
bool coda9_diag_pre_poll_dump_enabled(void);
int coda9_disable_h264_addr_remap(int productId);

#endif /* ENABLE_CODA988_ENC */
#endif /* __CODA9_VPU_BRIDGE_H__ */
