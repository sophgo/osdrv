/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_BUFFER_H__
#define __VC_BUFFER_H__
#include "osal_types.h"
#include "vc_err.h"
#include "osal.h"

struct vb_buf_pool_s;
struct vc_buffer_s {
	unsigned int         size;
	void            *ptr;
	int             fd;
	struct vb_buf_pool_s *pool;
	uint64_t         phy_addr;
	uint64_t         phy_start;
	int need_free;
};

enum vc_ret_e vc_buffer_alloc(struct vb_buf_pool_s *pool,
	struct vc_buffer_s *buffer, unsigned int size, char *name);
enum vc_ret_e vc_buffer_free(struct vc_buffer_s *buffer);
enum vc_ret_e vc_buffer_invalid_cache(struct vc_buffer_s *buffer);
enum vc_ret_e vc_buffer_flush_cache(struct vc_buffer_s *buffer);

#endif /*__VC_BUFFER_H__*/
