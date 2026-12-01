// SPDX-License-Identifier: (GPL-2.0+ OR MIT)
/*
 *
 *Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 * author:
 *
 *
 */

#ifndef __VC_RING_BUF_H__
#define __VC_RING_BUF_H__
#include "vc_buffer.h"

extern unsigned int  ring_buf_debug;

#define RING_BUF_DBG           (0x00000001)

#define ring_buf_dbg_f(flag, fmt, ...) _vc_dbg_f(ring_buf_debug, flag, fmt, ## __VA_ARGS__)
#define ring_buf_dbg(fmt, ...)    ring_buf_dbg_f(RING_BUF_DBG, fmt, ## __VA_ARGS__)

struct ring_buf_s {
	struct vc_buffer_s *buf;
	int vb_id;
	void   *buf_start;
	unsigned int  start_offset;
	unsigned int  r_pos;
	unsigned int  use_len;
	unsigned int  size;
	unsigned int  cir_flag;
	unsigned int  ctx_r_pos;
	unsigned int  ctx_w_pos;
	struct ring_buf_impl_s *impl;
};

struct ring_buf_impl_s {
	unsigned int  r_pos;
	unsigned int  w_pos;
	unsigned int  len;
	unsigned int  use_len;
	void *buf_base;
	struct vc_buffer_s *buf;
	int vb_id;
	unsigned int  init_done;
	unsigned int  map_ring;
	unsigned int  min_buf_size;
	unsigned int  last_r_pos;
	unsigned int  last_w_pos;
};

enum vc_ret_e ring_buf_init(struct ring_buf_impl_s *ctx, struct vc_buffer_s *buf);
enum vc_ret_e ring_buf_put_use(struct ring_buf_impl_s *ctx,  struct ring_buf_s *buf);
enum vc_ret_e ring_buf_put_free(struct ring_buf_impl_s *ctx, struct ring_buf_s *buf);
enum vc_ret_e ring_buf_get_free(struct ring_buf_impl_s *ctx, struct ring_buf_s *buf,
	unsigned int  align, unsigned int  min_size, int is_jpeg);
enum vc_ret_e ring_buf_deinit(struct ring_buf_impl_s *ctx);
#endif /*__VC_RING_BUF_H__*/
