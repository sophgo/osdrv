/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 *
 * File Name:
 * Description:
 */

#define MODULE_TAG "ring_buf"

#include "vc_log.h"
#include "vc_err.h"
#include "vc_mem.h"
#include "vc_buffer.h"
#include "vc_ring_buf.h"

extern void *phy_addr_vmap_ring_ptr(u32 phy_addr, u32 buf_size, uint32_t *map_ring);
extern void phy_addr_vumap_ptr(void *ptr);
uint32_t ring_buf_debug;

enum vc_ret_e ring_buf_init(struct ring_buf_impl_s *ctx, struct vc_buffer_s *buf)
{
	if (!ctx || ctx->init_done)
		return VC_NOK;

	ctx->w_pos = 0;
	ctx->r_pos = 0;
	ctx->len = buf->size;
	ctx->use_len = 0;
	ctx->buf_base = buf->ptr;//phy_addr_vmap_ring_ptr(buf->phy_addr, buf->size, &ctx->map_ring);
	ctx->buf = buf;
	ctx->init_done = 1;
	ctx->min_buf_size = 10 * 1024;
	ring_buf_dbg("ctx->len = %d, ctx->min_buf_size = %d\n", ctx->len,
			ctx->min_buf_size);

	return VC_OK;
}

enum vc_ret_e ring_buf_deinit(struct ring_buf_impl_s *ctx)
{
	if (!ctx || ctx->init_done)
		return VC_NOK;
	phy_addr_vumap_ptr(ctx->buf_base);
	return VC_OK;
}

enum vc_ret_e ring_buf_put_use(struct ring_buf_impl_s *ctx, struct ring_buf_s *buf)
{
	unsigned int  w_pos = 0, r_pos = 0;
	unsigned int  start_pos = 0, end_pos = 0;
	unsigned int  use_len = 0;

	if (!ctx || !buf || (ctx->buf != buf->buf) || !buf->use_len)
		return VC_NOK;
	w_pos = ctx->w_pos;
	r_pos = ctx->r_pos;
	start_pos = buf->start_offset;
	end_pos = ((buf->start_offset + buf->use_len) % ctx->len);

	if (w_pos >= r_pos) {
		if ((start_pos < w_pos && start_pos > r_pos) ||
			(end_pos >= r_pos && end_pos < w_pos)) {
			vc_err("param err: r_pos=%x, buf_rpos = %d, w_pos=%x, start=%x, size=%x, buf_len = %x, \
				alloc: ctx_r_pos %x, ctx_w_pos %x, last update: last_r_pos %x, last_w_pos %x\n",
				r_pos, buf->r_pos, w_pos, start_pos, buf->use_len,
				buf->size, buf->ctx_r_pos, buf->ctx_w_pos, ctx->last_r_pos, ctx->last_w_pos);
		}
	} else {
		if (start_pos >= r_pos || start_pos < w_pos ||
			end_pos < w_pos || end_pos >= r_pos) {
			vc_err("param err: r_pos=%x, buf_rpos = %d, w_pos=%x, start=%x, size=%x, buf_len = %x,\
				alloc: ctx_r_pos %x, ctx_w_pos %x, last update: last_r_pos %x, last_w_pos %x\n",
				r_pos, buf->r_pos, w_pos, start_pos, buf->use_len,
				buf->size, buf->ctx_r_pos, buf->ctx_w_pos, ctx->last_r_pos, ctx->last_w_pos);
		}
	}

	if (end_pos < r_pos)
		use_len = ctx->len + end_pos - r_pos;
	else
		use_len = end_pos - r_pos;

	ctx->w_pos = end_pos;
	ctx->last_w_pos = end_pos;
	if (ctx->use_len < use_len)
		ctx->use_len = use_len;

	ring_buf_dbg("pool %p use update ctx->r_pos %d ctx->w_pos %d\n", ctx,
			ctx->r_pos, ctx->w_pos);

	return VC_OK;
}

enum vc_ret_e ring_buf_put_free(struct ring_buf_impl_s *ctx, struct ring_buf_s *buf)
{
	unsigned int  w_pos = 0, r_pos = 0;
	unsigned int  start_pos = 0, end_pos = 0;

	if (!ctx || !buf || (ctx->buf != buf->buf) || !buf->use_len)
		return VC_NOK;
	w_pos = ctx->w_pos;
	r_pos = ctx->r_pos;
	start_pos = buf->start_offset;
	end_pos = ((buf->start_offset + buf->use_len) % ctx->len);

	if (r_pos >= w_pos) {
		if ((end_pos < r_pos && end_pos > w_pos) ||
			(start_pos >= w_pos && start_pos < r_pos)) {
			vc_err("INVALID param: r_pos=%x, w_pos=%x, start=%x, size=%x \
				alloc: ctx_r_pos %x, ctx_w_pos %x, last update: last_r_pos %x, last_w_pos %x\n",
				r_pos, w_pos, start_pos, buf->use_len,
				buf->ctx_r_pos, buf->ctx_w_pos, ctx->last_r_pos, ctx->last_w_pos);
		}
	} else {
		if (start_pos < r_pos || start_pos >= w_pos ||
			end_pos < r_pos || end_pos > w_pos) {
			vc_err("INVALID param: r_pos=%x, w_pos=%x, start=%x, size=%x \
				alloc: ctx_r_pos %x, ctx_w_pos %x, last update:last_r_pos %x, last_w_pos %x\n",
				r_pos, w_pos, start_pos, buf->use_len,
				buf->ctx_r_pos, buf->ctx_w_pos, ctx->last_r_pos, ctx->last_w_pos);
		}
	}
	ctx->r_pos = end_pos;
	ctx->last_r_pos = end_pos;
	ring_buf_dbg("pool %p free update ctx->r_pos %d ctx->w_pos %d\n", ctx,
			 ctx->r_pos, ctx->w_pos);
	return VC_OK;
}

enum vc_ret_e ring_buf_get_free(struct ring_buf_impl_s *ctx, struct ring_buf_s *buf,
	unsigned int  align, unsigned int  min_size, int is_jpeg)
{
	unsigned int  align_offset = 0;
	unsigned int  align_w_pos = 0, align_r_pos = 0;
	unsigned int  w_pos = 0, r_pos = 0;

	if (!ctx || !buf)
		return VC_NOK;
	if (min_size < ctx->min_buf_size)
		min_size = ctx->min_buf_size;
	w_pos = ctx->w_pos;
	r_pos = ctx->r_pos;
	buf->vb_id = ctx->vb_id;
	buf->cir_flag = 1;
	buf->impl = ctx;

	buf->ctx_r_pos = ctx->r_pos;
	buf->ctx_w_pos = ctx->w_pos;

	if (!is_jpeg) {
		/*avoid r_pos same as ringbuf start, vepu no triger overflow*/
		if (!w_pos && !r_pos) {
			w_pos += align;
			r_pos += align;
		}
		align_r_pos = (r_pos & ~(align - 1));
		align_r_pos = align_r_pos ? align_r_pos : ctx->len;
	}
	ring_buf_dbg("get free pool %p ctx->r_pos %d ctx->w_pos %d\n", ctx,
			 ctx->r_pos, ctx->w_pos);

	if (w_pos % align)
		align_offset = align - (w_pos & (align - 1));
	if (r_pos > w_pos) {
		if (min_size + w_pos + align_offset >= r_pos)
			return VC_NOK;
		align_w_pos = w_pos + align_offset;
		buf->start_offset = align_w_pos;
		buf->buf_start = ctx->buf_base + buf->start_offset;
		buf->r_pos = align_r_pos;
		buf->buf = ctx->buf;
		buf->size = r_pos - w_pos - align_offset;
		return VC_OK;
	}

	/* w_pos  > r_pos*/
	/*cheek tail, smaller then min size reset from start*/
	if (is_jpeg) {
		/*hw no support roll back*/
		if (w_pos - r_pos <= align) {
			ctx->w_pos = 0;
			ctx->r_pos = 0;
			buf->start_offset = 0;
			buf->buf_start = ctx->buf_base + buf->start_offset;
			buf->size = ctx->len;
			buf->buf = ctx->buf;
			return VC_OK;
		}

		if (ctx->len - (w_pos + align_offset) <  min_size) {
			align_w_pos = 0;
			align_offset = 0;
			w_pos = 0;
			if (r_pos > min_size) {
				buf->start_offset = align_w_pos;
				buf->buf_start = ctx->buf_base + buf->start_offset;
				buf->size = align_r_pos;
				buf->r_pos = align_r_pos;
				buf->buf = ctx->buf;
				return VC_OK;
			}
		} else {
			align_w_pos = w_pos + align_offset;
			buf->start_offset = align_w_pos;
			buf->buf_start = ctx->buf_base + buf->start_offset;
			buf->size = ctx->len - align_w_pos;
			buf->r_pos = align_r_pos;
			buf->buf = ctx->buf;
			return VC_OK;
		}
	} else {
		if (ctx->len - (w_pos + align_offset) <  min_size) {
			align_w_pos = 0;
			align_offset = 0;
			w_pos = 0;
			if (r_pos > min_size) {
				buf->start_offset = align_w_pos;
				buf->buf_start = ctx->buf_base + buf->start_offset;
				buf->size = r_pos;
				buf->r_pos = align_r_pos;
				buf->buf = ctx->buf;
				return VC_OK;
			} else {
				return VC_NOK;
			}
		}

		if (ctx->len - (w_pos + align_offset - r_pos) >= min_size) {
			align_w_pos = w_pos + align_offset;
			buf->start_offset = align_w_pos;
			buf->buf_start = ctx->buf_base + buf->start_offset;
			buf->size = ctx->len - align_w_pos + r_pos;
			buf->r_pos = align_r_pos;
			buf->buf = ctx->buf;
			return VC_OK;
		}
	}
	return VC_NOK;
}
