#ifndef __LDC_INIT_H__
#define __LDC_INIT_H__

#include "osal.h"
#include "ldc_core.h"

int ldc_init_resources(osal_platform_device *pdev, struct ldc_ctx *ctx);
void ldc_deinit_resources(osal_platform_device *pdev, struct ldc_ctx *ctx);

#endif
