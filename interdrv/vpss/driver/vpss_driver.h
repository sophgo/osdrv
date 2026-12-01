#ifndef __VPSS_DRIVER_H__
#define __VPSS_DRIVER_H__

#include "osal.h"
#include "vpss_define.h"
#include "vpss_core.h"
#include "vpss_device.h"
#include "vpss_ctx.h"

struct vpss_drv_dev {
	osal_dev *dev;
	osal_spinlock lock;
	osal_timer timer;
	struct vpss_core core[VPSS_CORE_NUM];
	struct vpss_device device[VPSS_DEVICE_NUM];
	struct vpss_ctx ctx;
	bool is_open;
};


/* ---- module param ---- */

extern u32 vpss_tasklet_en;
extern u32 sbm_wait_vc_done;


#endif /* __VPSS_DRIVER_H__ */
