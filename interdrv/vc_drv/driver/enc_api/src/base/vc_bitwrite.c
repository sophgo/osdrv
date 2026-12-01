// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */


#include "vc_log.h"
#include "vc_bitwrite.h"

static const unsigned char ue_size_tab[256] = {
	1, 1, 3, 3, 5, 5, 5, 5, 7, 7, 7, 7, 7, 7, 7, 7,
	9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
	11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
	11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
	13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
	13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
	13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
	13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
};

enum vc_ret_e vc_writer_status(struct vc_write_ctx_s *ctx)
{
	if (ctx->byte_cnt > ctx->size) {
		ctx->overflow = 1;
		return VC_NOK;
	}

	return VC_OK;
}

enum vc_ret_e vc_writer_reset(struct vc_write_ctx_s *ctx)
{
	ctx->stream = ctx->buffer;
	ctx->byte_cnt = 0;
	ctx->byte_buffer = 0;
	ctx->buffered_bits = 0;
	ctx->zero_bytes = 0;
	ctx->overflow = 0;
	ctx->emul_cnt = 0;

	return VC_OK;
}

enum vc_ret_e vc_writer_init(struct vc_write_ctx_s *ctx, void *p, int size)
{
	enum vc_ret_e ret;

	ctx->buffer = p;
	ctx->stream = p;
	ctx->size = size;
	ctx->byte_cnt = 0;
	ctx->overflow = 0;
	ctx->byte_buffer = 0;
	ctx->buffered_bits = 0;
	ctx->zero_bytes = 0;
	ctx->emul_cnt = 0;

	ret = vc_writer_status(ctx);
	if (ret)
		vc_err_f("failed to init with overflow config\n");

	return ret;
}

void vc_writer_put_raw_bits(struct vc_write_ctx_s *ctx, int val, int len)
{
	int bits;
	unsigned int byte_buffer = ctx->byte_buffer;
	unsigned char *stream = ctx->stream;

	if (vc_writer_status(ctx))
		return;

	vc_assert(val < (1 << len));
	vc_assert(len < 25);

	bits = len + ctx->buffered_bits;
	val <<= (32 - bits);
	byte_buffer = byte_buffer | val;

	while (bits > 7) {
		*stream = (unsigned char) (byte_buffer >> 24);

		bits -= 8;
		byte_buffer <<= 8;
		stream++;
		ctx->byte_cnt++;
	}

	ctx->byte_buffer = byte_buffer;
	ctx->buffered_bits = (unsigned char) bits;
	ctx->stream = stream;
}

void vc_writer_flush(struct vc_write_ctx_s *ctx)
{
	unsigned int byte_buffer = ctx->byte_buffer;
	unsigned char *stream = ctx->stream;

	if (vc_writer_status(ctx))
		return;

	if (ctx->buffered_bits)
		*stream = (unsigned char) (byte_buffer >> 24);
}

void vc_writer_put_bits(struct vc_write_ctx_s *ctx, int val, int len)
{
	int bits;
	unsigned char *stream = ctx->stream;
	unsigned int byte_buffer = ctx->byte_buffer;

	if (val) {
		vc_assert(val < (1 << len));
		vc_assert(len < 25);
	}
	bits = len + ctx->buffered_bits;

	byte_buffer = byte_buffer | ((unsigned int) val << (32 - bits));

	while (bits > 7) {
		int zeroBytes = ctx->zero_bytes;
		int byteCnt = ctx->byte_cnt;

		if (vc_writer_status(ctx))
			return;

		*stream = (unsigned char) (byte_buffer >> 24);

		byteCnt++;
		if ((zeroBytes == 2) && (*stream < 4)) {
			*stream++ = 3;
			*stream = (unsigned char) (byte_buffer >> 24);
			byteCnt++;
			zeroBytes = 0;
			ctx->emul_cnt++;
		}

		if (*stream == 0)
			zeroBytes++;
		else
			zeroBytes = 0;
		bits -= 8;
		byte_buffer <<= 8;
		stream++;
		ctx->zero_bytes = zeroBytes;
		ctx->byte_cnt = byteCnt;
		ctx->stream = stream;
	}

	ctx->buffered_bits = (unsigned char) bits;
	ctx->byte_buffer = byte_buffer;
}

void vc_writer_align_zero(struct vc_write_ctx_s *ctx)
{
	if (ctx->buffered_bits)
		vc_writer_put_raw_bits(ctx, 0, 8 - ctx->buffered_bits);
}

void vc_writer_align_one(struct vc_write_ctx_s *ctx)
{
	if (ctx->buffered_bits) {
		int len = 8 - ctx->buffered_bits;

		vc_writer_put_raw_bits(ctx, (1 << len) - 1, len);
	}
}

void vc_writer_trailing(struct vc_write_ctx_s *ctx)
{
	vc_writer_put_bits(ctx, 1, 1);
	if (ctx->buffered_bits)
		vc_writer_put_bits(ctx, 0, 8 - ctx->buffered_bits);
}

void vc_writer_put_ue(struct vc_write_ctx_s *ctx, unsigned int val)
{
	int size = 0;
	int tmp = ++val;

	if (tmp >= 0x10000) {
		size = 32;
		tmp >>= 16;
	}
	if (tmp >= 0x100) {
		size += 16;
		tmp >>= 8;
	}
	size += ue_size_tab[tmp];

	vc_writer_put_bits(ctx, 0, size >> 1);
	vc_writer_put_bits(ctx, val, (size >> 1) + 1);
}

void vc_writer_put_se(struct vc_write_ctx_s *ctx, int val)
{
	unsigned int tmp;

	if (val > 0)
		tmp = (unsigned int) (2 * val - 1);
	else
		tmp = (unsigned int) (-2 * val);

	vc_writer_put_ue(ctx, tmp);
}

int vc_writer_bytes(struct vc_write_ctx_s *ctx)
{
	return ctx->byte_cnt + (ctx->buffered_bits > 0);
}

int vc_writer_bits(struct vc_write_ctx_s *ctx)
{
	return ctx->byte_cnt * 8 + ctx->buffered_bits;
}

int vc_exp_golomb_signed(int val)
{
	int tmp = 0;

	if (val > 0)
		val = 2 * val;
	else
		val = -2 * val + 1;

	while (val >> ++tmp)
		;

	return tmp * 2 - 1;
}
