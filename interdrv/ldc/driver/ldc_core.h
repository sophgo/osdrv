#ifndef _LDC_CORE_H_
#define _LDC_CORE_H_

#include "osal.h"
#include <ldc_uapi.h>
#include <ldc_common.h>
#include <ldc_ctx.h>

#ifdef DEFAULT_STACK_SIZE
#undef DEFAULT_STACK_SIZE
#endif

#define DEFAULT_STACK_SIZE 0

struct ldc_vdev {
	osal_dev *dev;
	struct ldc_ctx ctx;
};

#endif
