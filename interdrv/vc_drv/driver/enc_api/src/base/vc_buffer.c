// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#define MODULE_TAG "vc_buffer"
#include "osal_types.h"
#include "osal.h"
#include "vc_buffer.h"
#include "vc_common.h"
#include "vc_log.h"

#define ALIGN_PAGE_4K 4096

unsigned int vc_buffer_debug;
enum vc_ret_e vc_buffer_alloc(struct vb_buf_pool_s *pool,
	struct vc_buffer_s *buffer, unsigned int size, char *name)
{
	osal_memset(buffer, 0, sizeof(struct vc_buffer_s));
	if (pool) {
		;
		buffer->pool = pool;
	} else {
		int ret = 0;
		int align_size = 0;

		align_size = VC_ALIGN(size, ALIGN_PAGE_4K) + ALIGN_PAGE_4K;
		ret = osal_ion_alloc((unsigned long *)&buffer->phy_start, &buffer->ptr, (uint8_t *)name,
				align_size, 1);
		buffer->phy_addr = VC_ALIGN(buffer->phy_start, ALIGN_PAGE_4K);
		buffer->ptr = buffer->ptr + (buffer->phy_addr - buffer->phy_start);
		buffer->size = size;
		if (ret) {
			vc_err("ion alloc buffer fail\n");
			return VC_ERR_PERM;
		}
		buffer->need_free = 1;
	}

	return VC_OK;
}
enum vc_ret_e vc_buffer_free(struct vc_buffer_s *buffer)
{
	if (buffer->pool) {
		buffer->pool = NULL;
	} else {
		if (buffer->need_free && buffer->phy_start)
			osal_ion_free(buffer->phy_start);
	}
	return VC_OK;
}

enum vc_ret_e vc_buffer_invalid_cache(struct vc_buffer_s *buffer)
{
	return osal_ion_cache_invalidate(buffer->phy_addr, buffer->ptr, buffer->size);
}

enum vc_ret_e vc_buffer_flush_cache(struct vc_buffer_s *buffer)
{
	return osal_ion_cache_flush(buffer->phy_addr, buffer->ptr, buffer->size);
}
