#ifndef __VI_CORE_H__
#define __VI_CORE_H__

#include "osal.h"
#include "vi_defines.h"

struct vi_core_dev {
	osal_atomic			dev_open_cnt;
	osal_dev			*dev;
	osal_platform_device		*pdev;

	struct vi_dev		vdev;
};

#endif
