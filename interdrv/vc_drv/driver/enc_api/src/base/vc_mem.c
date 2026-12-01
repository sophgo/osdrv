// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */


#define MODULE_TAG "vc_mem"

#include "osal.h"
#include "vc_log.h"
#include "vc_mem.h"
#include "vc_err.h"

// vc_mem_debug bit mask
#define MEM_DEBUG_EN            (0x00000001)
// NOTE: runtime log need debug enable
#define MEM_RUNTIME_LOG         (0x00000002)
#define MEM_NODE_LOG            (0x00000004)
#define MEM_EXT_ROOM            (0x00000010)
#define MEM_POISON              (0x00000020)

// default memory align size is set to 32
#define MEM_MAX_INDEX           (0x7fffffff)
#define MEM_ALIGN               32
#define MEM_ALIGN_MASK          (MEM_ALIGN - 1)
#define MEM_ALIGNED(x)          (((x) + MEM_ALIGN_MASK) & (~MEM_ALIGN_MASK))

void *vc_osal_malloc(const char *caller, size_t size)
{
	unsigned int debug = 0;
	size_t size_align = MEM_ALIGNED(size);
	size_t size_real =
		(debug & MEM_EXT_ROOM) ? (size_align +
					  2 * MEM_ALIGN) : (size_align);
	//vc_log("call %s size_real = %zu", caller, size_real);
	//vc_log("total size %d\n", total_alloc_size);
	return osal_vmalloc(size_real);

}

void *vc_osal_calloc(const char *caller, size_t size)
{
	void *ptr = vc_osal_malloc(caller, size);

	if (ptr)
		osal_memset(ptr, 0, size);
	return ptr;
}

void *vc_osal_realloc(const char *caller, void *ptr, size_t size)
{
	//unsigned int debug = 0;
	void *ret = NULL;

	if (ptr == NULL)
		return vc_osal_malloc(caller, size);

	if (!size) {
		vc_err("warning: realloc %p to zero size\n", ptr);
		return NULL;
	}

	return ret;
}

void vc_osal_free(const char *caller, void *ptr)
{
	unsigned int debug = 0;

	if (ptr == NULL)
		return;

	if (!debug) {
		osal_vfree(ptr);
		return;
	}
}
