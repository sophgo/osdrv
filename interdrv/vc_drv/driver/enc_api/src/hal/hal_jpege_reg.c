// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "enc_hal_api.h"
#include "vc_cfg.h"
#include "vc_mem.h"
#include "reg_jpeg_mc.h"
#include "reg_jpeg_gbu.h"
#include "reg_jpeg_bbc.h"
#include "vc_common.h"
#include "vc_bitwrite.h"
#include "hal_hw_bufs.h"
#include "vc_device.h"
#include "vc_log.h"
#include "hal_vepu_common.h"

#define vc_writer_put_raw_32bits(ctx, val) do { \
	vc_writer_put_raw_bits((ctx), ((val) & 0xffff0000) >> 16, 16); \
	vc_writer_put_raw_bits((ctx), ((val) & 0x0000ffff), 16); \
} while (0)

enum JPU_CLASS_TYPE {
    /*for jpeg*/
	JPU_CLASS_DEC_INFO   = 0,
	JPU_CLASS_BBC,
	JPU_CLASS_GBU,
	JPU_CLASS_MC,
	JPU_CLASS_HUFF,
	JPU_CLASS_QMAT,
	JPU_CLASS_GBU_BUF,
	/*handle bbc interrupt*/
	JPU_CLASS_RESET_BUF,
	/*jpeg result return*/
	JPU_CLASS_SBM_ON,
	JPU_CLASS_PIC_STATUS,
	JPU_CLASS_BBC_WR_PTR,

	JPU_CLASS_BUTT,
};

/*used to handle interupt*/
enum jpeg_interrupt_e {
	INT_JPEG_DONE = 0,
	INT_JPEG_ERROR = 1,
	INT_JPEG_BIT_BUF_EMPTY = 2,
	INT_JPEG_BIT_BUF_FULL = 2,
	INT_JPEG_PARIAL_OVERFLOW = 3,
	INT_JPEG_PARIAL_BUF0_EMPTY = 4,
	INT_JPEG_PARIAL_BUF1_EMPTY,
	INT_JPEG_PARIAL_BUF2_EMPTY,
	INT_JPEG_PARIAL_BUF3_EMPTY,
	INT_JPEG_BIT_BUF_STOP
};

struct vc_jpeg_reg_s {
	VC_JPEG_MC_C   vc_jpeg_mc_reg;
	VC_JPEG_HUFF_C vc_jpeg_huff_reg;
	VC_JPEG_QMAT_C vc_jpeg_qmat_reg;
	VC_JPEG_GBU_C  vc_jpeg_gbu_reg;
	VC_JPEG_BBC_C  vc_jpeg_bbc_reg;
};

struct hal_jpege_ctx_s {
	struct vc_enc_set_cfg_s     *cfg;
	struct vc_device            *dev;
	/* syntax for input from enc_impl */
	unsigned int                updated;

	void                        *reg;
	unsigned int                huff_tab_size;
	unsigned char               *gbu_buffer;
	struct vc_write_ctx_s       gbu_bs;

	physical_address      stream_rd_ptr;
	physical_address      stream_wr_ptr;
	physical_address      stream_buf_start_addr;
	physical_address      stream_buf_end_addr;
	int                   stream_buf_size;

	/* syntax for output to enc_impl */
	// struct enc_rc_task_info_s		hal_rc_cfg;


	/*used to handle interupt*/
	struct stream_overflow_s     reserve_stream;
	unsigned int                pic_status;
	unsigned int                bbc_wr_ptr;

	struct jpeg_enc_info_s      *enc_info;
};

// const char jpege_lendian[4] = { 0x49, 0x49, 0x2A, 0x00 };
// const char jpege_bendian[4] = { 0x4D, 0x4D, 0x00, 0x2A };
// const char *jfif = "JFIF";
// const char *jfxx = "JFXX";
// const char *exif = "Exif";
unsigned char jpeg_comp_info_table[5][24] = {
	{ 00, 02, 02, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 420
	{ 00, 02, 01, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 422H
	{ 00, 01, 02, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 422V
	{ 00, 01, 01, 00, 00, 00, 01, 01, 01, 01, 01, 01,
	  02, 01, 01, 01, 01, 01, 03, 00, 00, 00, 00, 00 }, // 444
	{ 00, 01, 01, 00, 00, 00, 01, 00, 00, 00, 00, 00,
	  02, 00, 00, 00, 00, 00, 03, 00, 00, 00, 00, 00 }, // 400
};

static void init_vc_jpeg_mc_reg(VC_JPEG_MC_C *mc)
{
	osal_memset(mc, 0, sizeof(VC_JPEG_MC_C));
	mc->h2C.reg_jpg_op_bus_req_num = 0x1;
	mc->h2C.reg_jpg_op_partial_line_num = 0x16;
}

static void init_vc_jpeg_gbu_reg(VC_JPEG_GBU_C *gbu)
{
	osal_memset(gbu, 0, sizeof(VC_JPEG_GBU_C));
}

static void init_vc_jpeg_bbc_reg(VC_JPEG_BBC_C *bbc)
{
	osal_memset(bbc, 0, sizeof(VC_JPEG_BBC_C));
}

static void init_vc_jpeg_huff_reg(VC_JPEG_HUFF_C *huff)
{
	osal_memset(huff, 0, sizeof(VC_JPEG_HUFF_C));
}

static void init_vc_jpeg_qmat_reg(VC_JPEG_QMAT_C *qmat)
{
	osal_memset(qmat, 0, sizeof(VC_JPEG_QMAT_C));
}

static void jpege_reg_init(struct vc_jpeg_reg_s *reg)
{
	if (!reg) {
		vc_err_f("jpeg reg mem no alloc\n");
		return;
	}
	init_vc_jpeg_mc_reg(&reg->vc_jpeg_mc_reg);
	init_vc_jpeg_huff_reg(&reg->vc_jpeg_huff_reg);
	init_vc_jpeg_qmat_reg(&reg->vc_jpeg_qmat_reg);
	init_vc_jpeg_gbu_reg(&reg->vc_jpeg_gbu_reg);
	init_vc_jpeg_bbc_reg(&reg->vc_jpeg_bbc_reg);
}

int jpege_gen_huff_tab(struct hal_jpege_ctx_s *ctx, int tabNum)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	int p, i, l, lastp, si, maxsymbol;
	int *huffsize = vc_calloc(int, 256);
	int *huffcode = vc_calloc(int, 256);
	int code;
	unsigned char *bitleng, *huffval;
	unsigned int *ehufco, *ehufsi;

	bitleng = enc_info->huff_bits_ptr[tabNum];
	huffval = enc_info->huff_val_ptr[tabNum];
	ehufco = enc_info->huff_code[tabNum];
	ehufsi = enc_info->huff_size[tabNum];

	maxsymbol = tabNum & 1 ? 256 : 16;

	/* Figure C.1: make table of Huffman code length for each symbol */

	p = 0;
	for (l = 1; l <= 16; l++) {
		i = bitleng[l - 1];
		if (i < 0 || p + i > maxsymbol) {
			vc_free(huffsize);
			vc_free(huffcode);
			return 0;
		}
		while (i--)
			huffsize[p++] = l;
	}
	lastp = p;

	/* Figure C.2: generate the codes themselves */
	/* We also validate that the counts represent a legal Huffman code tree.
	 */

	code = 0;
	si = huffsize[0];
	p = 0;
	while (huffsize[p] != 0) {
		while (huffsize[p] == si) {
			huffcode[p++] = code;
			code++;
		}
		if (code >= (1 << si)) {
			vc_free(huffsize);
			vc_free(huffcode);
			return 0;
		}
		code <<= 1;
		si++;
	}

	/* Figure C.3: generate encoding tables */
	/* These are code and size indexed by symbol value */

	for (i = 0; i < 256; i++)
		ehufsi[i] = 0x00;

	for (i = 0; i < 256; i++)
		ehufco[i] = 0x00;

	for (p = 0; p < lastp; p++) {
		i = huffval[p];
		if (i < 0 || i >= maxsymbol || ehufsi[i]) {
			vc_free(huffsize);
			vc_free(huffcode);
			return 0;
		}
		ehufco[i] = huffcode[p];
		ehufsi[i] = huffsize[p];
	}

	vc_free(huffsize);
	vc_free(huffcode);
	return 1;
}

int jpege_load_huff_tab(struct hal_jpege_ctx_s *ctx)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	VC_JPEG_HUFF_C *huff_reg = &reg->vc_jpeg_huff_reg;
	int i, j, t;
	int huff_data;

	for (i = 0; i < 4; i++)
		jpege_gen_huff_tab(ctx, i);

	huff_reg->h80.reg_jpg_huff_ctrl_mode = 1;
	huff_reg->h80.reg_jpg_huff_ctrl_auto = 1;

	for (j = 0; j < 4; j++) {
		t = (j == 0) ? AC_TABLE_INDEX0 :
			(j == 1) ? AC_TABLE_INDEX1 :
			(j == 2) ? DC_TABLE_INDEX0 :
					 DC_TABLE_INDEX1;

		for (i = 0; i < 256; i++) {
			if ((t == DC_TABLE_INDEX0 || t == DC_TABLE_INDEX1) &&
				(i > 15)) // DC
				break;

			if ((enc_info->huff_size[t][i] == 0) &&
				(enc_info->huff_code[t][i] == 0))
				huff_data = 0;
			else {
				huff_data = (enc_info->huff_size[t][i] -
						1); // Code length (1 ~ 16), 4-bit
				huff_data = (huff_data << 16) |
					   (enc_info->huff_code[t][i]); // Code
				// word,
				// 16-bit
			}
			huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = huff_data;
		}
	}
	return 1;
}

int jpege_load_qmat_tab(struct hal_jpege_ctx_s *ctx)
{
#ifdef WIN32
	__uint64 dividend = 0x80000, divisor = 0;
	__uint64 quotient;
#else
	unsigned long long dividend = 0x80000, divisor = 0;
	unsigned long long quotient;
#endif
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	VC_JPEG_QMAT_C *qmat_reg = &reg->vc_jpeg_qmat_reg;
	int comp, i, t;

	for (comp = 0; comp < 3; comp++) {
		int quant_id = enc_info->comp_info_tab_ptr[comp][3];
		if (quant_id >= 4)
			return 0;
		t = (comp == 0) ? Q_COMPONENT0 :
			(comp == 1) ? Q_COMPONENT1 :
					Q_COMPONENT2;
		qmat_reg->h90[comp * 2].val = 0x3 + t;
		for (i = 0; i < 64; i++) {
			divisor = enc_info->qmat_tab_ptr[quant_id][i];
			quotient = osal_div_u64(dividend, divisor);
			// enhace bit precision & rounding Q
			qmat_reg->h98[comp * 64 + i].val = (divisor << 20) |
											(quotient & 0xFFFFF);
		}
		qmat_reg->h90[comp * 2 + 1].val = t;
	}

	return 1;
}

static void jpege_write_soi(struct hal_jpege_ctx_s *ctx)
{
	vc_writer_put_raw_bits(&ctx->gbu_bs, 0xFFD8, 16);
}

static void jpege_write_dqt(struct hal_jpege_ctx_s *ctx, enum jpg_table_mode_e enTableMode)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	int i;

	vc_writer_put_raw_bits(&ctx->gbu_bs, 0xFFDB, 16);
	if (enTableMode == JPG_TBL_NORMAL) {
		vc_writer_put_raw_bits(&ctx->gbu_bs, 0x004300, 24);
		for (i = 0; i < 64; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->qmat_tab_ptr[0][i] << 24 |
						   enc_info->qmat_tab_ptr[0][i + 1] << 16 |
						   enc_info->qmat_tab_ptr[0][i + 2] << 8 |
						   enc_info->qmat_tab_ptr[0][i + 3]);
		}
		if (enc_info->source_format != JPEG_FORMAT_400) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFDB0043);
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x01, 8);

			for (i = 0; i < 64; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->qmat_tab_ptr[1][i] << 24 |
							   enc_info->qmat_tab_ptr[1][i + 1] << 16 |
							   enc_info->qmat_tab_ptr[1][i + 2] << 8 |
							   enc_info->qmat_tab_ptr[1][i + 3]);
			}
		}
	} else { // if (enTableMode == JPG_TBL_MERGE)
		if (enc_info->source_format != JPEG_FORMAT_400)
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x008400, 24);
		else
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x004400, 24);

		for (i = 0; i < 64; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->qmat_tab_ptr[0][i] << 24 |
						   enc_info->qmat_tab_ptr[0][i + 1] << 16 |
						   enc_info->qmat_tab_ptr[0][i + 2] << 8 |
						   enc_info->qmat_tab_ptr[0][i + 3]);
		}

		if (enc_info->source_format != JPEG_FORMAT_400) {
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x01, 8);
			for (i = 0; i < 64; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->qmat_tab_ptr[1][i] << 24 |
							   enc_info->qmat_tab_ptr[1][i + 1] << 16 |
							   enc_info->qmat_tab_ptr[1][i + 2] << 8 |
							   enc_info->qmat_tab_ptr[1][i + 3]);
			}
		}
	}
}

static void jpege_write_dht(struct hal_jpege_ctx_s *ctx, enum jpg_table_mode_e enTableMode)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	int i;
	vc_writer_put_raw_bits(&ctx->gbu_bs, 0xFFC4, 16);

	if (enTableMode == JPG_TBL_NORMAL) {
		vc_writer_put_raw_bits(&ctx->gbu_bs, 0x001F00, 24);

		for (i = 0; i < 16; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_bits_ptr[0][i] << 24 |
						   enc_info->huff_bits_ptr[0][i + 1] << 16 |
						   enc_info->huff_bits_ptr[0][i + 2] << 8 |
						   enc_info->huff_bits_ptr[0][i + 3]);
		}

		for (i = 0; i < 12; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_val_ptr[0][i] << 24 |
						   enc_info->huff_val_ptr[0][i + 1] << 16 |
						   enc_info->huff_val_ptr[0][i + 2] << 8 |
						   enc_info->huff_val_ptr[0][i + 3]);
		}
		vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFC400B5);
		vc_writer_put_raw_bits(&ctx->gbu_bs, 0x10, 8);

		for (i = 0; i < 16; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_bits_ptr[1][i] << 24 |
						   enc_info->huff_bits_ptr[1][i + 1] << 16 |
						   enc_info->huff_bits_ptr[1][i + 2] << 8 |
						   enc_info->huff_bits_ptr[1][i + 3]);
		}

		for (i = 0; i < 160; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_val_ptr[1][i] << 24 |
						   enc_info->huff_val_ptr[1][i + 1] << 16 |
						   enc_info->huff_val_ptr[1][i + 2] << 8 |
						   enc_info->huff_val_ptr[1][i + 3]);
		}
		vc_writer_put_raw_bits(&ctx->gbu_bs,
						enc_info->huff_val_ptr[1][160] << 8 |
							enc_info->huff_val_ptr[1][161], 16);

		if (enc_info->source_format != JPEG_FORMAT_400) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFC4001F);
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x01, 8);

			for (i = 0; i < 16; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_bits_ptr[2][i] << 24 |
							   enc_info->huff_bits_ptr[2][i + 1] << 16 |
							   enc_info->huff_bits_ptr[2][i + 2] << 8 |
							   enc_info->huff_bits_ptr[2][i + 3]);
			}

			for (i = 0; i < 12; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_val_ptr[2][i] << 24 |
							   enc_info->huff_val_ptr[2][i + 1] << 16 |
							   enc_info->huff_val_ptr[2][i + 2] << 8 |
							   enc_info->huff_val_ptr[2][i + 3]);
			}

			vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFC400B5);
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x11, 8);

			for (i = 0; i < 16; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_bits_ptr[3][i] << 24 |
							   enc_info->huff_bits_ptr[3][i + 1] << 16 |
							   enc_info->huff_bits_ptr[3][i + 2] << 8 |
							   enc_info->huff_bits_ptr[3][i + 3]);
			}

			for (i = 0; i < 160; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_val_ptr[3][i] << 24 |
							   enc_info->huff_val_ptr[3][i + 1] << 16 |
							   enc_info->huff_val_ptr[3][i + 2] << 8 |
							   enc_info->huff_val_ptr[3][i + 3]);
			}
			vc_writer_put_bits(&ctx->gbu_bs,
							enc_info->huff_val_ptr[3][160] << 8 |
								enc_info->huff_val_ptr[3][161], 16);
		}
	} else { // if (enTableMode == JPG_TBL_MERGE)
		if (enc_info->source_format != JPEG_FORMAT_400)
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x01A200, 24);
		else
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x00D400, 24);

		for (i = 0; i < 16; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_bits_ptr[0][i] << 24 |
						   enc_info->huff_bits_ptr[0][i + 1] << 16 |
						   enc_info->huff_bits_ptr[0][i + 2] << 8 |
						   enc_info->huff_bits_ptr[0][i + 3]);
		}

		for (i = 0; i < 12; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_val_ptr[0][i] << 24 |
						   enc_info->huff_val_ptr[0][i + 1] << 16 |
						   enc_info->huff_val_ptr[0][i + 2] << 8 |
						   enc_info->huff_val_ptr[0][i + 3]);
		}
		vc_writer_put_raw_bits(&ctx->gbu_bs, 0x10, 8);

		for (i = 0; i < 16; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_bits_ptr[1][i] << 24 |
						   enc_info->huff_bits_ptr[1][i + 1] << 16 |
						   enc_info->huff_bits_ptr[1][i + 2] << 8 |
						   enc_info->huff_bits_ptr[1][i + 3]);
		}

		for (i = 0; i < 160; i += 4) {
			vc_writer_put_raw_32bits(&ctx->gbu_bs,
					   enc_info->huff_val_ptr[1][i] << 24 |
						   enc_info->huff_val_ptr[1][i + 1] << 16 |
						   enc_info->huff_val_ptr[1][i + 2] << 8 |
						   enc_info->huff_val_ptr[1][i + 3]);
		}
		vc_writer_put_raw_bits(&ctx->gbu_bs,
								enc_info->huff_val_ptr[1][160] << 8 |
								enc_info->huff_val_ptr[1][161], 16);

		if (enc_info->source_format != JPEG_FORMAT_400) {
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x01, 8);

			for (i = 0; i < 16; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_bits_ptr[2][i] << 24 |
							   enc_info->huff_bits_ptr[2][i + 1] << 16 |
							   enc_info->huff_bits_ptr[2][i + 2] << 8 |
							   enc_info->huff_bits_ptr[2][i + 3]);
			}

			for (i = 0; i < 12; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_val_ptr[2][i] << 24 |
							   enc_info->huff_val_ptr[2][i + 1] << 16 |
							   enc_info->huff_val_ptr[2][i + 2] << 8 |
							   enc_info->huff_val_ptr[2][i + 3]);
			}
			vc_writer_put_raw_bits(&ctx->gbu_bs, 0x11, 8);

			for (i = 0; i < 16; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_bits_ptr[3][i] << 24 |
							   enc_info->huff_bits_ptr[3][i + 1] << 16 |
							   enc_info->huff_bits_ptr[3][i + 2] << 8 |
							   enc_info->huff_bits_ptr[3][i + 3]);
			}

			for (i = 0; i < 160; i += 4) {
				vc_writer_put_raw_32bits(&ctx->gbu_bs,
						   enc_info->huff_val_ptr[3][i] << 24 |
							   enc_info->huff_val_ptr[3][i + 1] << 16 |
							   enc_info->huff_val_ptr[3][i + 2] << 8 |
							   enc_info->huff_val_ptr[3][i + 3]);
			}
			vc_writer_put_raw_bits(&ctx->gbu_bs,
								enc_info->huff_val_ptr[3][160] << 8 |
								enc_info->huff_val_ptr[3][161], 16);
		}
	}
}

static void jpege_write_dri(struct hal_jpege_ctx_s *ctx, unsigned char bOpt)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;

	if (!bOpt || enc_info->rst_intval) {
		vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFDD0004);
		vc_writer_put_raw_bits(&ctx->gbu_bs, enc_info->rst_intval, 16);
	}
}

static void jpege_write_sof0(struct hal_jpege_ctx_s *ctx)
{
	unsigned char *comp_info_tab_ptr[4];
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	int i, frameFormat;

	vc_writer_put_raw_bits(&ctx->gbu_bs, 0xFFC0, 16);
	vc_writer_put_raw_bits(&ctx->gbu_bs, 8 + (enc_info->comp_num * 3), 16);
	vc_writer_put_raw_bits(&ctx->gbu_bs, 0x08, 8);

	if (enc_info->rotation_angle == 90 || enc_info->rotation_angle == 270)
	vc_writer_put_raw_32bits(&ctx->gbu_bs,
							enc_info->open_param.pic_width << 16 |
							enc_info->open_param.pic_height);
	else
	vc_writer_put_raw_32bits(&ctx->gbu_bs,
							enc_info->open_param.pic_height << 16 |
							enc_info->open_param.pic_width);

	vc_writer_put_raw_bits(&ctx->gbu_bs, enc_info->comp_num, 8);

#if defined(LIBCVIJPULITE)
	for (i = 0; i < enc_info->comp_num; i++) {
		vc_writer_put_raw_bits(&ctx->gbu_bs, i + 1, 8);
		vc_writer_put_raw_bits(&ctx->gbu_bs,
								((enc_info->comp_info_tab_ptr[i][1] << 4) & 0xF0) +
									(enc_info->comp_info_tab_ptr[i][2] & 0x0F), 8);
		vc_writer_put_raw_bits(&ctx->gbu_bs, enc_info->comp_info_tab_ptr[i][3], 8);
	}
#else
	frameFormat = enc_info->source_format;
	if (enc_info->rotation_enable &&
		(enc_info->rotation_angle == 90 || enc_info->rotation_angle == 270)) {
		frameFormat = (frameFormat == JPEG_FORMAT_422) ? JPEG_FORMAT_224 :
				  (frameFormat == JPEG_FORMAT_224) ? JPEG_FORMAT_422 :
								  frameFormat;
	}

	comp_info_tab_ptr[0] = jpeg_comp_info_table[frameFormat];
	comp_info_tab_ptr[1] = comp_info_tab_ptr[0] + 6;
	comp_info_tab_ptr[2] = comp_info_tab_ptr[1] + 6;
	comp_info_tab_ptr[3] = comp_info_tab_ptr[2] + 6;

	for (i = 0; i < enc_info->comp_num; i++) {
		vc_writer_put_raw_bits(&ctx->gbu_bs, i + 1, 8);
		vc_writer_put_raw_bits(&ctx->gbu_bs,
								((comp_info_tab_ptr[i][1] << 4) & 0xF0) +
								(comp_info_tab_ptr[i][2] & 0x0F), 8);
		vc_writer_put_raw_bits(&ctx->gbu_bs, comp_info_tab_ptr[i][3], 8);
	}
#endif
}

//#ifdef MJPEG_INTERFACE_API
//static void jpege_write_app14_adobe(struct hal_jpege_ctx_s *ctx)
//{
//	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
//	if (enc_info->rgbPacked) {
//		vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFEE000E);
//		vc_writer_put_raw_32bits(&ctx->gbu_bs, 0x41646F62); // 'ADOBE'
//		vc_writer_put_raw_32bits(&ctx->gbu_bs, 0x65640000);
//		vc_writer_put_raw_bits(&ctx->gbu_bs, enc_info->frame_idx, 16);
//		vc_writer_put_raw_bits(&ctx->gbu_bs, 0x0000, 16);
//	}
//}
//#endif

static void jpege_write_app0_jfif(struct hal_jpege_ctx_s *ctx)
{
	vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFE00010); // APP0 marker, length 16
	vc_writer_put_raw_32bits(&ctx->gbu_bs, 0x4A464946); // 'JFIF'
	vc_writer_put_raw_32bits(&ctx->gbu_bs, 0x00010100); // '\0'
		// major version 1
		// minor version 1
		// no units for x/y density
	vc_writer_put_raw_32bits(&ctx->gbu_bs, 0x00010001); // x/y aspect ratio 1:1
	vc_writer_put_raw_bits(&ctx->gbu_bs, 0x0000, 16); // thumbnail size 0x0
}

static void jpege_write_app9_frmidx(struct hal_jpege_ctx_s *ctx)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;

	vc_writer_put_raw_32bits(&ctx->gbu_bs, 0xFFE90004);
	vc_writer_put_raw_bits(&ctx->gbu_bs, enc_info->frame_idx, 16);
}

static void jpege_write_app15_userdata(struct hal_jpege_ctx_s *ctx)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	int i;

	if (enc_info->user_data_len > 0) {
		for (i = 0; i < (int)enc_info->user_data_len; ++i) {
			vc_writer_put_raw_bits(&ctx->gbu_bs, enc_info->user_data[i], 8);
		}
		enc_info->user_data_len = 0;
	}
}

int jpege_write_header(struct hal_jpege_ctx_s *ctx)
{
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	int i;

	if (!enc_info->para_set)
		return 0;

	if (ctx->gbu_bs.byte_cnt > 0)
		vc_writer_reset(&ctx->gbu_bs);

	for (i = 0; i < JPG_MARKER_ORDER_CNT; i++) {
		int done = 0;
		switch (enc_info->jpg_marker_order[i]) {
		case JPG_SOI:
			jpege_write_soi(ctx);
			break;
		case JPG_DQT:
			jpege_write_dqt(ctx, JPG_TBL_NORMAL);
			break;
		case JPG_DQT_MERGE:
			jpege_write_dqt(ctx, JPG_TBL_MERGE);
			break;
		case JPG_DHT:
			jpege_write_dht(ctx, JPG_TBL_NORMAL);
			break;
		case JPG_DHT_MERGE:
			jpege_write_dht(ctx, JPG_TBL_MERGE);
			break;
		case JPG_DRI:
			jpege_write_dri(ctx, 0);
			break;
		case JPG_DRI_OPT:
			jpege_write_dri(ctx, 1);
			break;
		case JPG_SOF0:
			jpege_write_sof0(ctx);
			break;
		case JPG_JFIF:
			jpege_write_app0_jfif(ctx);
			break;
		case JPG_FRAME_INDEX:
			jpege_write_app9_frmidx(ctx);
			break;
		case JPG_ADOBE:
// #ifdef MJPEG_INTERFACE_API
//			jpege_write_app14_adobe(ctx);
// #endif
			break;
		case JPG_USER_DATA:
			jpege_write_app15_userdata(ctx);
			break;
		default:
			done = 1;
			break;
		}

		if (done)
			break;
	}

	enc_info->frame_idx++;

	return 1;
}

enum vc_ret_e  hal_jpege_init(void *hal, struct vc_enc_hal_cfg_s *cfg)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;
	struct vc_enc_jpeg_cfg_s *jpeg = &cfg->cfg->codec.jpeg;

	vc_device_init(&ctx->dev, VPU_CLIENT_JPU_ENC);
	ctx->gbu_buffer = vc_calloc(unsigned char, 4096);
	osal_memset(&ctx->gbu_bs, 0, sizeof(struct vc_write_ctx_s));
	vc_writer_init(&ctx->gbu_bs, ctx->gbu_buffer, 4096);
	ctx->reg = vc_calloc(struct vc_jpeg_reg_s, 1);
	ctx->huff_tab_size = 0;
	ctx->cfg = cfg->cfg;

	ctx->enc_info = &jpeg->enc_info;

	return VC_OK;
}

enum vc_ret_e  hal_jpege_deinit(void *hal)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;

	if (ctx->reg) {
		vc_free(ctx->reg);
		ctx->reg = NULL;
	}

	if (ctx->gbu_buffer) {
		vc_free(ctx->gbu_buffer);
		ctx->gbu_buffer = NULL;
	}

	if (ctx->dev) {
		vc_device_deinit(ctx->dev);
		ctx->dev = NULL;
	}
	return VC_OK;
}

enum vc_ret_e  hal_jpege_gen_regs(void *hal, struct hal_enc_task_s *task)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;
	struct jpeg_enc_info_s *enc_info = ctx->enc_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	VC_JPEG_MC_C *mc_reg = &reg->vc_jpeg_mc_reg;
	VC_JPEG_GBU_C *gbu_reg = &reg->vc_jpeg_gbu_reg;
	VC_JPEG_BBC_C *bbc_reg = &reg->vc_jpeg_bbc_reg;
	unsigned int rot_mir_enable;
	unsigned int rot_mir_mode;
#ifndef LIBCVIJPULITE
	int val;
#endif

	if (task->frame == NULL) {
		vc_err_f("input frame is null");
		return VC_ERR_VALUE;
	}
	if (enc_info->packed_format == PACKED_FORMAT_444) {
		int stride = task->frame->stride;
		if (stride < enc_info->open_param.pic_width * 2) {
			vc_err_f("input frame stride is too small");
			return VC_ERR_VALUE;
		}
	}

	jpege_reg_init(reg);

	enc_info->source_format = task->frame->format;
	enc_info->packed_format = task->frame->packed_format;
	enc_info->chroma_interleave = task->frame->chroma_interleave;
	if (task->output->is_ring) {
		struct ring_buf_s *r_buf =  &task->output->rbuffer;

		ctx->stream_buf_start_addr = r_buf->buf->phy_addr + r_buf->start_offset + task->output->length;
		ctx->stream_buf_size = (r_buf->size & ~(0x3ff));
		ctx->stream_buf_end_addr = r_buf->buf->phy_addr + r_buf->start_offset + (r_buf->size & ~(0x3ff));
	} else {
		ctx->stream_buf_start_addr = task->output->buffer.phy_addr + task->output->length;
		ctx->stream_buf_size = task->output->buffer.size;
		ctx->stream_buf_end_addr = task->output->buffer.phy_addr + task->output->buffer.size;
	}

	ctx->stream_wr_ptr = ctx->stream_buf_start_addr;

	rot_mir_enable = 0;
	rot_mir_mode = 0;
	if (enc_info->rotation_enable) {
		rot_mir_enable = 0x10; // Enable rotator
		switch (enc_info->rotation_angle) {
		case VC_ENC_ROT_0:
			rot_mir_mode |= 0x0;
			break;
		case VC_ENC_ROT_90:
			rot_mir_mode |= 0x1;
			break;
		case VC_ENC_ROT_180:
			rot_mir_mode |= 0x2;
			break;
		case VC_ENC_ROT_270:
			rot_mir_mode |= 0x3;
			break;
		}
	}

	if (enc_info->mirror_enable) {
		rot_mir_enable = 0x10; // Enable rotator
		switch (enc_info->mirror_direction) {
		case MIRDIR_NONE:
			rot_mir_mode |= 0x0;
			break;
		case MIRDIR_VER:
			rot_mir_mode |= 0x4;
			break;
		case MIRDIR_HOR:
			rot_mir_mode |= 0x8;
			break;
		case MIRDIR_HOR_VER:
			rot_mir_mode |= 0xc;
			break;
		}
	}


	mc_reg->h28.reg_jpg_clp_mode = 0;

	bbc_reg->h230.reg_jpg_bbc_ext_stream_buf_base_addr = ctx->stream_buf_start_addr;
	bbc_reg->h208.reg_jpg_bbc_ext_stream_buf_end_addr =  ctx->stream_buf_end_addr;
	bbc_reg->h20C.reg_jpg_bbc_ext_stream_buf_wr_ptr = ctx->stream_buf_start_addr;
	bbc_reg->h210.reg_jpg_bbc_ext_stream_buf_rd_ptr = ctx->stream_buf_start_addr;
	bbc_reg->h22C.reg_jpg_bbc_ext_stream_buf_cur_page_pos = 0;
	bbc_reg->h21C.reg_jpg_bbc_data_cnt = 64;
	bbc_reg->h214.reg_jpg_bbc_ext_stream_buf_start_addr = ctx->stream_buf_start_addr;
	bbc_reg->h218.reg_jpg_bbc_int_stream_buf_start_addr = 0;

	gbu_reg->h110.reg_jpg_gbu_gram_bit_ptr = 0;
	gbu_reg->h114.reg_jpg_gbu_gram_word_ptr = 0;
	gbu_reg->h140.reg_jpg_gbu_gram_stream_start_ptr = 0;
	gbu_reg->h100.reg_jpg_gbu_init_ff_dec = 0;
	gbu_reg->h100.reg_jpg_gbu_init_dec = 0;
	gbu_reg->h100.reg_jpg_gbu_flush_enc = 0;
	gbu_reg->h144.reg_jpg_gbu_gram_stream_end_ptr = (64 * 2) - 1;
	gbu_reg->h148.reg_jpg_gbu_gram_int_ptr = 64;
	gbu_reg->h14C.reg_jpg_gbu_halt_ptr = 64;

	mc_reg->h10.reg_jpg_ctrl_mode = enc_info->use_partial;
	mc_reg->h10.reg_jpg_ctrl_write_check_en = JPU_CHECK_WRITE_RESPONSE_BVALID_SIGNAL;
	mc_reg->h10.reg_jpg_ctrl_enc_en = 1;
	mc_reg->h10.reg_jpg_ctrl_tc_dir = 1;

	mc_reg->h20.reg_jpg_scl_down_sampling_en = 0;
	if (enc_info->packed_format == PACKED_FORMAT_NONE) {
		mc_reg->h30.reg_jpg_dpb_uv_interleave_mode =
			((enc_info->chroma_interleave == 0) ? 0 :
			(enc_info->chroma_interleave == 1) ? 2 : 3);
		mc_reg->h30.reg_jpg_dpb_pack_mode = (0 << 3) | (0 << 2) | 0;
		mc_reg->h30.reg_jpg_dpb_frame_endian = enc_info->frame_endian;
	} else if (enc_info->packed_format == PACKED_FORMAT_444) {
		mc_reg->h30.reg_jpg_dpb_uv_interleave_mode =
			((enc_info->chroma_interleave == 0) ? 0 :
			(enc_info->chroma_interleave == 1) ? 2 : 3);
		mc_reg->h30.reg_jpg_dpb_pack_mode = (1 << 3) | (0 << 2) | 0;
		mc_reg->h30.reg_jpg_dpb_frame_endian = enc_info->frame_endian;
	} else {
		mc_reg->h30.reg_jpg_dpb_uv_interleave_mode =
			((enc_info->chroma_interleave == 0) ? 0 :
			(enc_info->chroma_interleave == 1) ? 2 : 3);
		mc_reg->h30.reg_jpg_dpb_pack_mode = (0 << 3) | (1 << 2) | (enc_info->packed_format - 1);
		mc_reg->h30.reg_jpg_dpb_frame_endian = enc_info->frame_endian;
	}
	mc_reg->hB0.reg_jpg_rst_interval = enc_info->rst_intval;
	bbc_reg->h228.reg_jpg_bbc_endianness = enc_info->stream_endian;
	bbc_reg->h228.reg_jpg_bbc_auto_run = 1;
	mc_reg->h2C.reg_jpg_op_bus_req_num = enc_info->bus_req_num;
	mc_reg->h2C.reg_jpg_op_partial_buf_num = enc_info->partial_buf_num;
	mc_reg->h2C.reg_jpg_op_partial_line_num = enc_info->partial_line_num;

	// Load HUFFTab
	jpege_load_huff_tab(ctx);

	// Load QMATTab
	jpege_load_qmat_tab(ctx);

	jpege_write_header(ctx);

	// although rotator is enable, this picture size must not be changed
	// from widh to height.
	mc_reg->h14.reg_jpg_pic_width = enc_info->aligned_width;
	mc_reg->h14.reg_jpg_pic_height = enc_info->aligned_height;
	mc_reg->h1C.reg_jpg_rot_mir_en = rot_mir_enable;
	mc_reg->h1C.reg_jpg_rot_mir_mode = rot_mir_mode;

	mc_reg->h18.reg_jpg_mcu_comp2_info = enc_info->comp_info[2];
	mc_reg->h18.reg_jpg_mcu_comp1_info = enc_info->comp_info[1];
	mc_reg->h18.reg_jpg_mcu_comp0_info = enc_info->comp_info[0];
	mc_reg->h18.reg_jpg_mcu_comp_num = enc_info->comp_num;
	mc_reg->h18.reg_jpg_mcu_block_num = enc_info->mcu_block_num;

	// JpgEncGbuResetReg
	gbu_reg->h100.reg_jpg_gbu_flush_enc =  enc_info->stuff_byte_enable; // stuffing "FF" data where
	// frame end

	if (enc_info->use_partial) {
		int i;
		for (i = 0; i < enc_info->partial_buf_num; i++) {
			// TODO: to be done
			// JpuWriteReg(MJPEG_DPB_BASE00_REG + (i * 12),
			//     pBasFrame[i].buf_addr_y);
			// JpuWriteReg(MJPEG_DPB_BASE01_REG + (i * 12),
			//     pBasFrame[i].buf_addr_cb);
			// JpuWriteReg(MJPEG_DPB_BASE02_REG + (i * 12),
			//     pBasFrame[i].buf_addr_cr);
			;
		}
	} else {
		mc_reg->h34.reg_jpg_dpb_base0_buf_y_addr = task->frame->phy_addr_y;
		mc_reg->h38.reg_jpg_dpb_base0_buf_cb_addr = task->frame->phy_addr_cb;
		mc_reg->h3C.reg_jpg_dpb_base0_buf_cr_addr = task->frame->phy_addr_cr;
	}

#ifdef LIBCVIJPULITE
	mc_reg->h64.reg_jpg_dpb_stride_y = pBasFrame->strideY;
	mc_reg->h68.reg_jpg_dpb_stride_c = pBasFrame->strideC;
#else
	mc_reg->h64.reg_jpg_dpb_stride_y = task->frame->stride;

	val = (enc_info->source_format == JPEG_FORMAT_420 ||
		   enc_info->source_format == JPEG_FORMAT_422 ||
		   enc_info->source_format == JPEG_FORMAT_400) ? 2 : 1;
	if (enc_info->chroma_interleave)
		mc_reg->h68.reg_jpg_dpb_stride_c = (task->frame->stride / val) << 1;
	else
		mc_reg->h68.reg_jpg_dpb_stride_c = task->frame->stride / val;
#endif

	if (enc_info->use_partial) {
		mc_reg->h0.reg_jpg_start_pic = 1;
		mc_reg->h0.reg_jpg_start_partial = 1;
	} else {
		// TODO: it seems that this is not used?
		// pJpgInst->u64StartTime = jpgGetCurrentTime();
		mc_reg->h0.reg_jpg_start_pic = 1;
	}
	return VC_OK;
}

enum vc_ret_e  hal_jpege_start(void *hal, struct hal_enc_task_s *task)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	struct vpu_dev_reg_cfg_s wr_cfg;
	struct vpu_dev_reg_cfg_s rd_cfg;

	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_BBC, &reg->vc_jpeg_bbc_reg,
						 0x0 + 208, sizeof(VC_JPEG_BBC_C));
	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_GBU, &reg->vc_jpeg_gbu_reg,
						 0x0 + 100, sizeof(VC_JPEG_GBU_C));
	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_MC, &reg->vc_jpeg_mc_reg,
						 0x0, sizeof(VC_JPEG_MC_C));
	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_HUFF, &reg->vc_jpeg_huff_reg,
						 0x0 + 80, (ctx->huff_tab_size + 2) * sizeof(int));
	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_QMAT, &reg->vc_jpeg_qmat_reg,
						 0x0 + 90, sizeof(VC_JPEG_QMAT_C));
	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_GBU_BUF, ctx->gbu_buffer,
						 0x0, ctx->gbu_bs.byte_cnt);


	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, JPU_CLASS_PIC_STATUS, &ctx->pic_status,
						 0x0, sizeof(int));
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, JPU_CLASS_BBC_WR_PTR, &ctx->bbc_wr_ptr,
						 0x0, sizeof(int));

	// check if reserve stream used, if used, release it
	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_RESET_BUF, task->output->buffer.ptr,
						 0x0, sizeof(void *));

	// get reserve stream
	vc_add_reg_rd_cfg(ctx->dev, &rd_cfg, JPU_CLASS_RESET_BUF, &ctx->reserve_stream,
						 0x0, sizeof(struct stream_overflow_s));

	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_SBM_ON, &ctx->cfg->sbm_on,
						 0x0, 4);

	vc_device_send_req(ctx->dev);

	return VC_OK;
}

enum vc_ret_e  hal_jpege_wait(void *hal, struct hal_enc_task_s *task)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;

	if (vc_device_poll(ctx->dev)) {
		vc_err("wait result fail\n");
	}
	return VC_OK;
}

enum vc_ret_e  hal_jpege_ret_task(void *hal, struct hal_enc_task_s *task)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;
	struct enc_rc_task_info_s *ret_info = &task->rc_task->info;
	unsigned int bitstream_size;
	physical_address wr_ptr_addr = ctx->bbc_wr_ptr;

	bitstream_size = wr_ptr_addr - ctx->stream_buf_start_addr;
	ctx->stream_wr_ptr = wr_ptr_addr;
	ret_info->bit_real = bitstream_size * 8;
	ctx->huff_tab_size = 0;
	task->hw_length = bitstream_size;
	if (ctx->reserve_stream.size > 0) {
		unsigned int bs_len = 0;

		bs_len = ctx->reserve_stream.size + bitstream_size;
		hal_proc_overflow_bs(&ctx->reserve_stream, bs_len, task, NULL);
		task->hw_length = bs_len;
		ret_info->bit_real = bs_len * 8;
	}

	if (ctx->cfg->sbm_on)
		vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);

	return VC_OK;
}
enum vc_ret_e  hal_jpege_set_isr_cb(void *hal, void *func, int chan_id)
{
	struct hal_jpege_ctx_s *ctx = (struct hal_jpege_ctx_s *)hal;

	vc_device_register_cb(ctx->dev, func, chan_id);
	return VC_OK;
}
const struct vc_enc_hal_api_s hal_jpege_api = {
	.name = "hal_jpege_api",
	.coding = CODEC_JPEG,
	.ctx_size = sizeof(struct hal_jpege_ctx_s),
	.flag = 0,
	.init = hal_jpege_init,
	.deinit = hal_jpege_deinit,
	.prepare = NULL,
	.gen_regs = hal_jpege_gen_regs,
	.start = hal_jpege_start,
	.wait = hal_jpege_wait,
	.ret_task = hal_jpege_ret_task,
	.set_isr_cb = hal_jpege_set_isr_cb,
};