#ifndef _LDC_PROC_H_
#define _LDC_PROC_H_

#ifdef __cplusplus
	extern "C" {
#endif

#include "ldc_common.h"
#include "ldc_core.h"

int ldc_proc_create(struct ldc_ctx *ctx);
int ldc_proc_remove(void);

#ifdef __cplusplus
}
#endif

#endif /* _LDC_PROC_H_ */
