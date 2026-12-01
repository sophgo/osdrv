/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_BITWRITER_H__
#define __VC_BITWRITER_H__
#include "osal_types.h"
#include "vc_err.h"

/*
 * Bitstream writer for H.264/H.265 encoding
 */
struct vc_write_ctx_s {
	unsigned char *buffer;		/* Stream buffer start address */
	unsigned char *stream;		/* Current position in stream */
	unsigned int size;		/* Buffer size in bytes */
	unsigned int byte_cnt;		/* Bytes written */
	unsigned int byte_buffer;	/* Current byte buffer */
	unsigned int buffered_bits;	/* Bits in buffer (0-7) */
	unsigned int zero_bytes;	/* Consecutive zero bytes count */
	int overflow;			/* Buffer overflow flag */
	unsigned int emul_cnt;		/* Emulation prevention byte count */
};

enum vc_ret_e vc_writer_init(struct vc_write_ctx_s *ctx, void *p, int size);
enum vc_ret_e vc_writer_reset(struct vc_write_ctx_s *ctx);

/* Check buffer overflow status */
enum vc_ret_e vc_writer_status(struct vc_write_ctx_s *ctx);
/* Write buffered bits to memory and byte-align */
void vc_writer_flush(struct vc_write_ctx_s *ctx);

/* Write raw bits without emulation prevention byte (0x03) */
void vc_writer_put_raw_bits(struct vc_write_ctx_s *ctx, int val, int len);

/* Write bits with emulation prevention byte (0x03) insertion */
void vc_writer_put_bits(struct vc_write_ctx_s *ctx, int val, int len);

/* Pad with zero bits until byte-aligned */
void vc_writer_align_zero(struct vc_write_ctx_s *ctx);

/* Pad with one bits until byte-aligned */
void vc_writer_align_one(struct vc_write_ctx_s *ctx);

/* Write trailing bit (1) and pad with zeros to byte-align */
void vc_writer_trailing(struct vc_write_ctx_s *ctx);

/* Write unsigned Exp-Golomb code */
void vc_writer_put_ue(struct vc_write_ctx_s *ctx, unsigned int val);
/* Write signed Exp-Golomb code */
void vc_writer_put_se(struct vc_write_ctx_s *ctx, int val);

/* Get number of bytes written */
int vc_writer_bytes(struct vc_write_ctx_s *ctx);
/* Get number of bits written */
int vc_writer_bits(struct vc_write_ctx_s *ctx);

/* Convert signed value to Exp-Golomb format */
int vc_exp_golomb_signed(int val);

#endif /* __VC_BITWRITER_H__ */
