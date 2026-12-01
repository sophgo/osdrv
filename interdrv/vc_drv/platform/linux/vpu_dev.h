#ifndef VPU_DEV_H__
#define VPU_DEV_H__

#include "osal.h"
#include "vpu_manager.h"

int vpu_dev_register(osal_platform_device *pdev);
void vpu_dev_unregister(void);

/* Global device info - set by vpu_dev_register, used by bridge and manager */
extern struct dev_info *g_vepu_io_info;
extern struct dev_info *g_jpu_io_info;

#endif /* VPU_DEV_H__ */
