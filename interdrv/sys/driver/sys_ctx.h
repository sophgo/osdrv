#ifndef __SYS_CTX_H__
#define __SYS_CTX_H__

#include "osal.h"
#include "comm_sys.h"

struct sys_device {
	osal_dev *dev;
	osal_mutex dev_lock;
	vi_vpss_mode_s vivpss_mode;
};

#endif