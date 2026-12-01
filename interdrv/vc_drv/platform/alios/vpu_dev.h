#ifndef VPU_DEV_H__
#define VPU_DEV_H__

#include "vpu_manager.h"

/* Global VPU/JPU device info, defined in vpu_dev.c. The coda9 bridge accesses
 * them as pointers (g_vepu_io_info->...). */
extern struct dev_info *g_vepu_io_info;
extern struct dev_info *g_jpu_io_info;

int vpu_dev_register(void);
void vpu_dev_unregister(void);
#endif /* VPU_DEV_H__ */
