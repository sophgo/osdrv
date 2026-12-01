#ifndef __VPSS_INIT_H__
#define __VPSS_INIT_H__

#include "osal.h"
#include "vpss_core.h"


int  vpss_drv_init(struct vpss_drv_dev *dev, osal_platform_device *pdev);
int  vpss_drv_deinit(struct vpss_drv_dev *dev);
int vpss_drv_open(struct vpss_drv_dev *dev);
int vpss_drv_release(struct vpss_drv_dev *dev);
int vpss_drv_suspend(struct vpss_drv_dev *dev);
int vpss_drv_resume(struct vpss_drv_dev *dev);

#endif /* __VPSS_INIT_H__ */
