/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_MEM_H__
#define __VC_MEM_H__

#include "osal_types.h"

#define vc_malloc_with_caller(type, count, caller)  \
	((type *)vc_osal_malloc(caller, sizeof(type) * (count)))

#define vc_malloc(type, count)  \
	((type *)vc_osal_malloc(__func__, sizeof(type) * (count)))

#define vc_malloc_size(type, size)  \
	((type *)vc_osal_malloc(__func__, size))

#define vc_calloc_size(type, size)  \
	((type *)vc_osal_calloc(__func__, size))

#define vc_calloc(type, count)  \
	((type *)vc_osal_calloc(__func__, sizeof(type) * (count)))

#define vc_realloc(ptr, type, count) \
	((type *)vc_osal_realloc(__func__, ptr, sizeof(type) * (count)))

#define vc_free(ptr) \
	vc_osal_free(__func__, ptr)

#define VC_FREE(ptr)   do { if (ptr) vc_free(ptr); ptr = NULL; } while (0)
#define VC_FCLOSE(fp)  do { if (fp)  fclose(fp);     fp = NULL; } while (0)

#ifdef __cplusplus
extern "C" {
#endif

void *vc_osal_malloc(const char *caller, size_t size);
void *vc_osal_calloc(const char *caller, size_t size);
void *vc_osal_realloc(const char *caller, void *ptr, size_t size);
void vc_osal_free(const char *caller, void *ptr);

#ifdef __cplusplus
}
#endif
#endif /*__VC_MEM_H__*/
