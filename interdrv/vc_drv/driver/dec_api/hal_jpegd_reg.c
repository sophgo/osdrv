// SPDX-License-Identifier: GPL-2.0+
/*
 * JPEG Decoder HAL
 */

#include "dec_hal_api.h"
#include "vc_cfg.h"
#include "vc_dec_cmd.h"
#include "vc_mem.h"
#include "reg_jpeg_mc.h"
#include "reg_jpeg_gbu.h"
#include "reg_jpeg_bbc.h"
#include "vc_common.h"
#include "vc_bitwrite.h"
#include "hal_hw_bufs.h"
#include "vc_device.h"
#include "vc_log.h"


const unsigned char def_huff_val[4][162] = {
	{ // DC index 0 (Luminance DC)
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
	0x0B },
	{ // AC index 0 (Luminance AC)
	0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41,
	0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91,
	0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24,
	0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A,
	0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38,
	0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53,
	0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66,
	0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79,
	0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93,
	0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
	0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7,
	0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9,
	0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1,
	0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2,
	0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA },
	{ // DC index 1 (Chrominance DC)
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
	0x0B },
	{ // AC index 1 (Chrominance AC)
	0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12,
	0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14,
	0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
	0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17,
	0x18, 0x19, 0x1A, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37,
	0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A,
	0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65,
	0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78,
	0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A,
	0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3,
	0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5,
	0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
	0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9,
	0xDA, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2,
	0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA }
};



// to do? refactor
enum {
	Marker = 0xFF,
	FF_Marker = 0x00,

	SOI_Marker = 0xFFD8, // Start of image
	EOI_Marker = 0xFFD9, // End of image

	JFIF_CODE = 0xFFE0, // Application
	EXIF_CODE = 0xFFE1,

	DRI_Marker = 0xFFDD, // Define restart interval
	RST_Marker = 0xD, // 0xD0 ~0xD7

	DQT_Marker = 0xFFDB, // Define quantization table(s)
	DHT_Marker = 0xFFC4, // Define Huffman table(s)

	SOF_Marker = 0xFFC0, // Start of frame : Baseline DCT
	SOS_Marker = 0xFFDA, // Start of scan
};

typedef enum {
	JDI_LITTLE_ENDIAN = 0,
	JDI_BIG_ENDIAN,
	JDI_32BIT_LITTLE_ENDIAN,
	JDI_32BIT_BIG_ENDIAN,
} endian_mode;

// to do? refactor
const unsigned char def_huff_bits[4][16] = {
	{ // DC index 0 (Luminance DC)
	0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00 },
	{ // AC index 0 (Luminance AC)
	0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05, 0x05, 0x04,
	0x04, 0x00, 0x00, 0x01, 0x7D },
	{ // DC index 1 (Chrominance DC)
	0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00 },
	{ // AC index 1 (Chrominance AC)
	0x00, 0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04,
	0x04, 0x00, 0x01, 0x02, 0x77 }
};
#define MAX_MJPG_PIC_WIDTH 32768
#define MAX_MJPG_PIC_HEIGHT 32768

enum {
	SAMPLE_420 = 0xA,
	SAMPLE_H422 = 0x9,
	SAMPLE_V422 = 0x6,
	SAMPLE_444 = 0x5,
	SAMPLE_400 = 0x1
};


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
	JPU_CLASS_SBM_ON,
	/*jpeg result return*/
	JPU_CLASS_PIC_STATUS,
	JPU_CLASS_BBC_WR_PTR,


	JPU_CLASS_BUTT,
};

struct vc_jpeg_reg_s {
	VC_JPEG_MC_C   vc_jpeg_mc_reg;   // Main control registers
	VC_JPEG_HUFF_C vc_jpeg_huff_reg; // Huffman table registers
	VC_JPEG_QMAT_C vc_jpeg_qmat_reg; // Quantization table registers
	VC_JPEG_GBU_C  vc_jpeg_gbu_reg;  // Bitstream buffer registers
	VC_JPEG_BBC_C  vc_jpeg_bbc_reg;  // Bitstream control registers
};

struct hal_jpegd_ctx_s {
	struct vc_device            *dev;          // Hardware device pointer
	void                        *reg;          // Registers
	struct vc_write_ctx_s       gbu_bs;
	unsigned int                huff_tab_size;
	unsigned int                pic_status;    // Picture status
	unsigned int                bbc_wr_ptr;    // Write pointer
	struct jpeg_dec_info_s      *dec_info;     // JPEG decode information
	struct vc_buffer_s          frame_buf;
	unsigned int                cur_width;
	unsigned int                cur_height;
	enum jpeg_frame_format_e    format;
};

typedef struct {
	unsigned char *buf;
	int size;
	int point;
	int count;
	int fillendbs;
} buf_info;


enum vc_ret_e hal_jpegd_init(void *hal, struct vc_dec_hal_cfg_s *cfg)
{
	int i;
	struct hal_jpegd_ctx_s *ctx = (struct hal_jpegd_ctx_s *)hal;
	// Initialize hardware device
	vc_device_init(&ctx->dev, VPU_CLIENT_JPU_DEC);
	// Allocate memory for registers
	ctx->reg = vc_calloc(struct vc_jpeg_reg_s, 1);
	// Allocate input buffers
	ctx->huff_tab_size = 0;
	// Initialize decode information
	ctx->dec_info = &cfg->cfg->dec_info;

	for (i = 0; i < 4; i++) {
		ctx->dec_info->qmat_tab_ptr[i] = (unsigned char *)vc_calloc(unsigned char, 64);
	}
	return VC_OK;
}

enum vc_ret_e hal_jpegd_deinit(void *hal)
{
	int i;
	struct hal_jpegd_ctx_s *ctx = (struct hal_jpegd_ctx_s *)hal;
	for (i = 0; i < 4; i++) {
		vc_free(ctx->dec_info->qmat_tab_ptr[i]);
		ctx->dec_info->qmat_tab_ptr[i] = NULL;
	}

	// Free allocated resources
	if (ctx->reg) {
		vc_free(ctx->reg);
		ctx->reg = NULL;
	}

	if (ctx->dev) {
		vc_device_deinit(ctx->dev);
		ctx->dev = NULL;
	}

	if (ctx->frame_buf.phy_addr != 0)
		vc_buffer_free(&ctx->frame_buf);

	return VC_OK;
}

static void jpegd_reg_init(struct vc_jpeg_reg_s *reg)
{
	if (!reg) {
		vc_err_f("JPEG decode reg mem not allocated\n");
		return;
	}

	// Initialize all registers to zero
	osal_memset(reg, 0, sizeof(struct vc_jpeg_reg_s));
}

int jpu_init(jpu_getbit_context_t *ctx, unsigned char *buffer, int size)
{
	ctx->buffer = buffer;
	ctx->index = 0;
	ctx->size = size >> 3;

	return 1;
}

int jpu_get_used_bitcount(jpu_getbit_context_t *ctx)
{
	return ctx->index * 8;
}

int jpu_get_left_bitcount(jpu_getbit_context_t *ctx)
{
	return (ctx->size * 8) - jpu_get_used_bitcount(ctx);
}

unsigned int jpu_get_bit(jpu_getbit_context_t *ctx, int bit_num)
{
	unsigned char *p;
	unsigned int b = 0x0;

	if (bit_num > jpu_get_left_bitcount(ctx))
		return (unsigned int)-1;

	p = ctx->buffer + ctx->index;

	if (bit_num == 8) {
		b = *p;
		ctx->index++;
	} else if (bit_num == 16) {
		b = *p++ << 8;
		b |= *p++;
		ctx->index += 2;
	} else if (bit_num == 32) {
		b = *p++ << 24;
		b |= (*p++ << 16);
		b |= (*p++ << 8);
		b |= (*p++ << 0);
		ctx->index += 4;
	}

	return b;
}

unsigned int jpu_showbit(jpu_getbit_context_t *ctx, int bit_num)
{
	unsigned char *p;
	unsigned int b = 0x0;

	if (bit_num > jpu_get_left_bitcount(ctx))
		return (unsigned int)-1;

	p = ctx->buffer + ctx->index;

	if (bit_num == 8) {
		b = *p;
	} else if (bit_num == 16) {
		b = *p++ << 8;
		b |= *p++;
	} else if (bit_num == 32) {
		b = *p++ << 24;
		b |= (*p++ << 16);
		b |= (*p++ << 8);
		b |= (*p++ << 0);
	}

	return b;
}

#ifndef LIBCVIJPULITE
static int find_start_soi_code(struct jpeg_dec_info_s *dec_info)
{
	int word;

	for (;;) {
		if (jpu_get_left_bitcount(&dec_info->gbc) <= 16) {
			// printf("hit end of stream\n");
			return 0;
		}

		word = jpu_showbit(&dec_info->gbc, 16);
		if ((word > 0xFF00) && (word < 0xFFFF)) {
			if (word != SOI_Marker)
			jpu_get_bit(&dec_info->gbc, 8);
			break;
		}

		jpu_get_bit(&dec_info->gbc, 8);
	}

	return word;
}
#endif

static int wraparound_bistream_data(struct jpeg_dec_info_s *dec_info, int return_type)
{
	unsigned char *dst;
	unsigned char *src;
	unsigned char *data;
	int data_size;
	int src_size;
	int dst_size;

	src_size = 0;
	dst_size = 0;

	data_size = dec_info->stream_wr_ptr - dec_info->stream_buf_start_addr;
	data = osal_vmalloc(data_size);
	if (data_size && data)
		// JpuReadMem(dec_info->stream_buf_start_addr, data, data_size,
		// 	   dec_info->stream_endian);

	src_size = dec_info->stream_buf_size - dec_info->frame_offset;
	src = osal_vmalloc(src_size);
	dst_size = ((src_size + (JPU_GBU_SIZE - 1)) & ~(JPU_GBU_SIZE - 1));
	dst = osal_vmalloc(dst_size);
	if (dst && src) {
		osal_memset(dst, 0x00, dst_size);
		// JpuReadMem(dec_info->stream_buf_start_addr + dec_info->frame_offset, src,
		// 	   src_size, dec_info->stream_endian);

		osal_memcpy(dst + (dst_size - src_size), src, src_size);
		// JpuWriteMem(dec_info->stream_buf_start_addr, dst, dst_size,
		//     dec_info->stream_endian);
		if (data_size && data)
			// JpuWriteMem(jpg->streamBufStartAddr + dst_size, data,
			// 	    data_size, jpg->streamEndian);
		osal_vfree(src);
		osal_vfree(dst);
	}

	if (data_size && data)
		osal_vfree(data);

	if (return_type == -2) { // header wraparound
		dec_info->stream_wr_ptr =
		dec_info->stream_buf_start_addr + dst_size + data_size;
		dec_info->consume_byte = 0;
		return -2;
	} else if (return_type == -1) { // ecs_ptr wraparound
		dec_info->stream_wr_ptr =
			dec_info->stream_buf_start_addr + dst_size + data_size;
		dec_info->frame_offset = 0;
		return -1;
	}

	return 0; // error
}

static int check_start_code(struct jpeg_dec_info_s *jpg)
{
	if (jpu_showbit(&jpg->gbc, 8) == 0xFF)
		return 1;
	else
		return 0;
}

static int find_start_code( struct jpeg_dec_info_s *dec_info )
{
	int word;

	for (;;) {
		if (jpu_get_left_bitcount(&dec_info->gbc) <= 16) {
			// printf("hit end of stream\n");
			return 0;
		}

		word = jpu_showbit(&dec_info->gbc, 16);
		if ((word > 0xFF00) && (word < 0xFFFF))
			break;

		jpu_get_bit(&dec_info->gbc, 8);
	}

	return word;
}

static int decode_app_header(struct jpeg_dec_info_s *dec_info)
{
	int length;

	if (jpu_get_left_bitcount(&dec_info->gbc) < 16)
		return 0;

	length = jpu_get_bit(&dec_info->gbc, 16);
	length -= 2;

	while (length-- > 0) {
	if (jpu_get_left_bitcount(&dec_info->gbc) < 8)
		return 0;
	jpu_get_bit(&dec_info->gbc, 8);
	}

	return 1;
}

static int decode_dqt_header(struct jpeg_dec_info_s *dec_info)
{
	int pq;
	int tq;
	int i;
	int tmp;
	if (jpu_get_left_bitcount(&dec_info->gbc) < 16)
		return 0;

	// Lq, Length of DQT
	jpu_get_bit(&dec_info->gbc, 16);
	do {
		if (jpu_get_left_bitcount(&dec_info->gbc) < 4 + 4 + 8 * 64)
			return 0;

		// Pq, Quantization Precision
		tmp = jpu_get_bit(&dec_info->gbc, 8);
		// Tq, Quantization table destination identifier
		pq = (tmp >> 4) & 0xf;
		tq = tmp & 0xf;

		for (i = 0; i < 64; i++)
			dec_info->qmat_tab[tq][i] = (unsigned char)jpu_get_bit(&dec_info->gbc, 8);
	} while (!check_start_code(dec_info));

	if (pq != 0) {
		// not 8-bit
		// printf("pq is not set to zero\n");
		return 0;
	}
	return 1;
}

static int decode_dht_header(struct jpeg_dec_info_s *jpg)
{
	int tc;
	int th;
	int thtc;
	int bitcnt;
	int i;
	int tmp;
	if (jpu_get_left_bitcount(&jpg->gbc) < 16)
		return 0;

	// Length, Lh
	jpu_get_bit(&jpg->gbc, 16);

	do {
		if (jpu_get_left_bitcount(&jpg->gbc) < 8 + 8 * 16)
			return 0;

		// Table class - DC, AC
		tmp = jpu_get_bit(&jpg->gbc, 8);
		// Table destination identifier
		tc = (tmp >> 4) & 0xf;
		th = tmp & 0xf;

		// DC_ID0 (0x00) -> 0
		// AC_ID0 (0x10) -> 1
		// DC_ID1 (0x01) -> 2
		// AC_ID1 (0x11) -> 3
		thtc = ((th & 1) << 1) | (tc & 1);

		// Get Huff Bits list
		bitcnt = 0;
		for (i = 0; i < 16; i++) {
			jpg->huff_bits[thtc][i] = (unsigned char)jpu_get_bit(&jpg->gbc, 8);
			bitcnt += jpg->huff_bits[thtc][i];

			if (def_huff_bits[thtc][i] != jpg->huff_bits[thtc][i])
				jpg->use_hufftab = 1;
		}

		if (jpu_get_left_bitcount(&jpg->gbc) < 8 * bitcnt)
			return 0;

		// Get Huff Val list
		for (i = 0; i < bitcnt; i++) {
			jpg->huff_val[thtc][i] = (unsigned char)jpu_get_bit(&jpg->gbc, 8);
			if (def_huff_val[thtc][i] != jpg->huff_val[thtc][i])
				jpg->use_hufftab = 1;
		}
	} while (!check_start_code(jpg));

	return 1;
}


/* Start Of Frame */
static int decode_sof_header(struct jpeg_dec_info_s *jpg)
{
	int sample_precision;
	int sample_factor;
	int i;
	int tqi;
	unsigned char compid;
	int hsampfact[3] = {
		0,
	};
	int vsampfact[3] = {
		0,
	};
	int pic_x, pic_y;
	int num_comp;
	int tmp;

	if (jpu_get_left_bitcount(&jpg->gbc) < 16 + 8 + 16 + 16 + 8)
		return 0;

	// LF, Length of SOF
	jpu_get_bit(&jpg->gbc, 16);

	// Sample Precision: Baseline(8), P
	sample_precision = jpu_get_bit(&jpg->gbc, 8);
	if (sample_precision != 8) {
		// printf("Sample Precision is not 8\n");
		return 0;
	}

	pic_y = jpu_get_bit(&jpg->gbc, 16);
	if (pic_y > MAX_MJPG_PIC_WIDTH) {
		// printf("Picture Vertical Size limits Maximum size\n");
		return 0;
	}

	pic_x = jpu_get_bit(&jpg->gbc, 16);
	if (pic_x > MAX_MJPG_PIC_HEIGHT) {
		// printf("Picture Horizontal Size limits Maximum size\n");
		return 0;
	}

	// Number of Components in Frame: Nf
	num_comp = jpu_get_bit(&jpg->gbc, 8);
	if (num_comp > 3) {
		// printf("Picture Horizontal Size limits Maximum size\n");
	}

	if (jpu_get_left_bitcount(&jpg->gbc) < num_comp * (8 + 4 + 4 + 8))
		return 0;
	for (i = 0; i < num_comp; i++) {
		// Component ID, Ci 0 ~ 255
		compid = (unsigned char)jpu_get_bit(&jpg->gbc, 8);
		tmp = jpu_get_bit(&jpg->gbc, 8);
		// Horizontal Sampling Factor, Hi
		hsampfact[i] = (tmp >> 4) & 0xf;
		// Vertical Sampling Factor, Vi
		vsampfact[i] = tmp & 0xf;
		// Quantization Table Selector, tqi
		tqi = jpu_get_bit(&jpg->gbc, 8);

		jpg->cinfo_tab[i][0] = compid;
		jpg->cinfo_tab[i][1] = (unsigned char)hsampfact[i];
		jpg->cinfo_tab[i][2] = (unsigned char)vsampfact[i];
		jpg->cinfo_tab[i][3] = (unsigned char)tqi;
	}

	if (hsampfact[0] > 2 || vsampfact[0] > 2 ||
		(num_comp == 3 && (hsampfact[1] != 1 || hsampfact[2] != 1 ||
				vsampfact[1] != 1 || vsampfact[2] != 1))) {
		vc_err("Not Supported Sampling Factor!\n");
		return 0;
	}

	if (num_comp == 1)
		sample_factor = SAMPLE_400;
	else
		sample_factor = ((hsampfact[0] & 3) << 2) | (vsampfact[0] & 3);

	switch (sample_factor) {
	case SAMPLE_420:
		jpg->format = JPEG_FORMAT_420;
		break;
	case SAMPLE_H422:
		jpg->format = JPEG_FORMAT_422;
		break;
	case SAMPLE_V422:
		jpg->format = JPEG_FORMAT_224;
		break;
	case SAMPLE_444:
		jpg->format = JPEG_FORMAT_444;
		break;
	default: // 4:0:0
		jpg->format = JPEG_FORMAT_400;
	}

	jpg->width = pic_x;
	jpg->height = pic_y;

	return 1;
}


/* Start Of Scan */
static int decode_sos_header(struct jpeg_dec_info_s *jpg)
{
	int i, j;
	int len;
	int num_comp;
	int compid;
	int ecs_ptr;
	int ss, se, ah, al;
	int dc_hufftbl_idx[3] = {
		0,
	};
	int ac_hufftbl_idx[3] = {
		0,
	};
	int tmp;

	if (jpu_get_left_bitcount(&jpg->gbc) < 8)
		return 0;

	// Length, Ls
	len = jpu_get_bit(&jpg->gbc, 16);

	jpg->ecs_ptr = (jpu_get_used_bitcount(&jpg->gbc) >> 3) + len - 2;

	ecs_ptr = jpg->ecs_ptr + jpg->frame_offset;

#if 0
	printf("ecs_ptr=0x%x frame_offset=0x%x, ecsOffset=0x%x, wrPtr=0x%x, rdPtr0x%x\n",
		jpg->ecs_ptr, jpg->frame_offset, ecs_ptr, jpg->streamWrPtr,
		jpg->streamRdPtr);
#endif

	jpg->page_ptr = ecs_ptr >> 8; // page unit  ecs_ptr/256;
	jpg->word_ptr = (ecs_ptr & 0xF0) >> 2; // word unit ((ecs_ptr % 256) &
		// 0xF0) / 4;

	if (jpg->page_ptr & 1)
		jpg->word_ptr += 64;
	if (jpg->word_ptr & 1)
		jpg->word_ptr -= 1; // to make even.

	jpg->bitptr = (ecs_ptr & 0xF) << 3; // bit unit (ecs_ptr & 0xF) * 8;

	if (jpu_get_left_bitcount(&jpg->gbc) < 8)
		return 0;

	// Number of Components in Scan: Ns
	num_comp = jpu_get_bit(&jpg->gbc, 8);

	if (jpu_get_left_bitcount(&jpg->gbc) < num_comp * (8 + 4 + 4))
		return 0;
	for (i = 0; i < num_comp; i++) {
		// Component ID, Csj 0 ~ 255
		compid = jpu_get_bit(&jpg->gbc, 8);
		tmp = jpu_get_bit(&jpg->gbc, 8);
		// dc entropy coding table selector, Tdj
		dc_hufftbl_idx[i] = (tmp >> 4) & 0xf;
		// ac entropy coding table selector, Taj
		ac_hufftbl_idx[i] = tmp & 0xf;

		for (j = 0; j < num_comp; j++) {
			if (compid == jpg->cinfo_tab[j][0]) {
				jpg->cinfo_tab[j][4] = (unsigned char)dc_hufftbl_idx[i];
				jpg->cinfo_tab[j][5] = (unsigned char)ac_hufftbl_idx[i];
			}
		}
	}

	if (jpu_get_left_bitcount(&jpg->gbc) < 8 + 8 + 4 + 4)
		return 0;
	// Ss 0
	ss = jpu_get_bit(&jpg->gbc, 8);
	// Se 3F
	se = jpu_get_bit(&jpg->gbc, 8);
	tmp = jpu_get_bit(&jpg->gbc, 8);
	// Ah 0
	ah = (i >> 4) & 0xf;
	// Al 0
	al = tmp & 0xf;

	if ((ss != 0) || (se != 0x3F) || (ah != 0) || (al != 0)) {
		// printf("The Jpeg Image must be another profile\n");
		return 0;
	}

	return 1;
}


static int decode_dri_header(struct jpeg_dec_info_s *dec_info)
{
	if (jpu_get_left_bitcount(&dec_info->gbc) < 16 * 2)
		return 0;

	// Length, Lr
	jpu_get_bit(&dec_info->gbc, 16);

	dec_info->rst_intval = jpu_get_bit(&dec_info->gbc, 16);

	return 1;
}

static void gen_dec_hufftab(struct jpeg_dec_info_s *jpg, int tab_num)
{
	unsigned char *huff_ptr, *huff_bits;
	unsigned int *huff_max, *huff_min;

	int ptr_cnt = 0;
	int huff_code = 0;
	int zero_flag = 0;
	int data_flag = 0;
	int i;

	huff_bits = jpg->huff_bits[tab_num];
	huff_ptr = jpg->huff_ptr[tab_num];
	huff_max = jpg->huff_max[tab_num];
	huff_min = jpg->huff_min[tab_num];

	for (i = 0; i < 16; i++) {
		if (huff_bits[i]) {
			// if there is bit cnt value
			huff_ptr[i] = (unsigned char)ptr_cnt;
			ptr_cnt += huff_bits[i];
			huff_min[i] = huff_code;
			huff_max[i] = huff_code + (huff_bits[i] - 1);
			data_flag = 1;
			zero_flag = 0;
		} else {
			huff_ptr[i] = 0xFF;
			huff_min[i] = 0xFFFF;
			huff_max[i] = 0xFFFF;
			zero_flag = 1;
		}

		if (data_flag == 1) {
			if (zero_flag == 1)
				huff_code <<= 1;
			else
				huff_code = (huff_max[i] + 1) << 1;
		}
	}
}

int jpegd_decoder_header(struct hal_jpegd_ctx_s *ctx, struct hal_dec_task_s *task)
{
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	unsigned int code;
	int ret = 1;
	int i;
	int v;
	int wr_offset;
	unsigned char *b = (unsigned char*)task->stream_buf->ptr + dec_info->frame_offset;
	int size;
	if (dec_info->stream_wr_ptr == dec_info->stream_buf_start_addr)
	{
		size = dec_info->stream_buf_size - dec_info->frame_offset;
		wr_offset = dec_info->stream_buf_size;
	} else {
		if(dec_info->frame_offset >= (int)(dec_info->stream_wr_ptr - dec_info->stream_buf_start_addr))
			size = dec_info->stream_buf_size - dec_info->frame_offset;
		else
			size = (dec_info->stream_wr_ptr - dec_info->stream_buf_start_addr) - dec_info->frame_offset;

		wr_offset = (dec_info->stream_wr_ptr - dec_info->stream_buf_start_addr);
	}

	if(!b || !size) {
		ret = -1;
		goto DONE_DEC_HEADER;
	}
#ifndef LIBCVIJPULITE
	// find start code of next frame
	if(!dec_info->ecs_ptr) {
		int next_offset = 0;
		int soi_offset = 0;
		if (dec_info->consume_byte != 0) {
			// meaning is frameIdx > 0
			next_offset = dec_info->consume_byte;
			if (next_offset <= 0)
				next_offset = 2; // in order to consume start
					// code.
		}
		// consume to find the start code of next frame.
		b += next_offset;
		size -= next_offset;

		if (size < 0) {
			dec_info->consume_byte -=
				(b - ((unsigned char*)task->stream_buf->ptr + dec_info->frame_offset));
			if (dec_info->consume_byte < 0) {
				ret = 0;
				goto DONE_DEC_HEADER;
			}
			ret = -1;
			goto DONE_DEC_HEADER;
		}

		jpu_init(&dec_info->gbc, b, size * 8);
		for (;;) {
			code = find_start_soi_code(dec_info);
			if (code == 0) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}

			if (code == SOI_Marker)
				break;
		}
		soi_offset = (jpu_get_used_bitcount(&dec_info->gbc) >> 3);

		b += soi_offset;
		size -= soi_offset;
		dec_info->frame_offset += (soi_offset + next_offset);
	}
#endif

	if (dec_info->header_size > 0 &&
		(dec_info->header_size >
		(dec_info->stream_buf_size - dec_info->frame_offset))) { // if header size is
		// smaller than room of
		// stream end. copy the
		// buffer to bistream
		// start.
		return wraparound_bistream_data(dec_info, -2);
	}
	jpu_init(&dec_info->gbc, b, size * 8);
	// Initialize component information table
	for (i = 0; i < 4; i++) {
		dec_info->cinfo_tab[i][0] = 0;
		dec_info->cinfo_tab[i][1] = 0;
		dec_info->cinfo_tab[i][2] = 0;
		dec_info->cinfo_tab[i][3] = 0;
		dec_info->cinfo_tab[i][4] = 0;
		dec_info->cinfo_tab[i][5] = 0;
	}

	for (;;) {
		if (find_start_code(dec_info) == 0) {
			ret = -1;
			goto DONE_DEC_HEADER;
		}

		code = jpu_get_bit(&dec_info->gbc, 16); // getbit 2byte

		switch (code) {
		case SOI_Marker:
			break;
		case JFIF_CODE:
		case EXIF_CODE:
			if (!decode_app_header(dec_info)) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}
			break;
		case DRI_Marker:
			if (!decode_dri_header(dec_info)) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}
			break;
		case DQT_Marker:
			if (!decode_dqt_header(dec_info)) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}
			break;
		case DHT_Marker:
			if (!decode_dht_header(dec_info)) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}
			break;
		case SOF_Marker:
			if (!decode_sof_header(dec_info)) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}
			break;
		case SOS_Marker:
			if (!decode_sos_header(dec_info)) {
				ret = -1;
				goto DONE_DEC_HEADER;
			}
			// TODO we assume header size of all frame is same for
			// mjpeg case
			if (!dec_info->header_size)
			dec_info->header_size = dec_info->ecs_ptr;
			goto DONE_DEC_HEADER;
		case EOI_Marker:
			goto DONE_DEC_HEADER;
		default:
			switch (code & 0xFFF0) {
			case 0xFFE0: // 0xFFEX
			case 0xFFF0: // 0xFFFX
				if (jpu_get_left_bitcount(&dec_info->gbc) <= 0) {
					{
						ret = -1;
						goto DONE_DEC_HEADER;
					}
				} else {
					if (!decode_app_header(dec_info)) {
						ret = -1;
						goto DONE_DEC_HEADER;
					}
					break;
				}
			default:
				// in case,  restart marker is founded.
				if ((code & 0xFFF0) >= 0xFFD0 &&
					(code & 0xFFF0) <= 0xFFD7)
					break;

				// printf("code = [%x]\n", code);
				return 0;
			}
			break;
		}
	}

DONE_DEC_HEADER:
	if (ret == -1) {
		if (wr_offset < dec_info->frame_offset)
			return -2;

		return -1;
	}

	if (!dec_info->ecs_ptr)
		return 0;

	if (wr_offset - (dec_info->frame_offset + dec_info->ecs_ptr) < JPU_GBU_SIZE &&
		dec_info->streamEndflag == 0) {
		return -1;
	}

	// this bellow is workaround to avoid the case that JPU is run over
	// without interrupt.
	if (dec_info->stream_buf_size - (dec_info->frame_offset + dec_info->ecs_ptr) <
		JPU_GBU_SIZE)
		return wraparound_bistream_data(dec_info, -1);

	// Generate Huffman table information
	for (i = 0; i < 4; i++)
		gen_dec_hufftab(dec_info, i);

	// Q Idx
	v = dec_info->cinfo_tab[0][3];
	v = v << 1 | dec_info->cinfo_tab[1][3];
	v = v << 1 | dec_info->cinfo_tab[2][3];
	dec_info->q_idx = v;

	// Huff Idx[DC, AC]
	v = dec_info->cinfo_tab[0][4];
	v = v << 1 | dec_info->cinfo_tab[1][4];
	v = v << 1 | dec_info->cinfo_tab[2][4];
	dec_info->huff_dc_idx = v;

	v = dec_info->cinfo_tab[0][5];
	v = v << 1 | dec_info->cinfo_tab[1][5];
	v = v << 1 | dec_info->cinfo_tab[2][5];
	dec_info->huff_ac_idx = v;
	switch (dec_info->format) {
	case JPEG_FORMAT_420:
		dec_info->bs_req_num = 2;
		dec_info->mcu_block_num = 6;
		dec_info->comp_num = 3;
		dec_info->comp_info[0] = 10;
		dec_info->comp_info[1] = 5;
		dec_info->comp_info[2] = 5;
		dec_info->aligned_width = ((dec_info->width + 15) & ~15);
		dec_info->aligned_height = ((dec_info->height + 15) & ~15);
		dec_info->mcu_width = 16;
		dec_info->mcu_height = 16;
		break;
	case JPEG_FORMAT_422:
		dec_info->bs_req_num = 3;
		dec_info->mcu_block_num = 4;
		dec_info->comp_num = 3;
		dec_info->comp_info[0] = 9;
		dec_info->comp_info[1] = 5;
		dec_info->comp_info[2] = 5;
		dec_info->aligned_width = ((dec_info->width + 15) & ~15);
		dec_info->aligned_height = ((dec_info->height + 7) & ~7);
		dec_info->mcu_width = 16;
		dec_info->mcu_height = 8;
		break;
	case JPEG_FORMAT_224:
		dec_info->bs_req_num = 3;
		dec_info->mcu_block_num = 4;
		dec_info->comp_num = 3;
		dec_info->comp_info[0] = 6;
		dec_info->comp_info[1] = 5;
		dec_info->comp_info[2] = 5;
		dec_info->aligned_width = ((dec_info->width + 7) & ~7);
		dec_info->aligned_height = ((dec_info->height + 15) & ~15);
		dec_info->mcu_width = 8;
		dec_info->mcu_height = 16;
		break;
	case JPEG_FORMAT_444:
		dec_info->bs_req_num = 4;
		dec_info->mcu_block_num = 3;
		dec_info->comp_num = 3;
		dec_info->comp_info[0] = 5;
		dec_info->comp_info[1] = 5;
		dec_info->comp_info[2] = 5;
		dec_info->aligned_width = ((dec_info->width + 7) & ~7);
		dec_info->aligned_height = ((dec_info->height + 7) & ~7);
		dec_info->mcu_width = 8;
		dec_info->mcu_height = 8;
		break;
	case JPEG_FORMAT_400:
		dec_info->bs_req_num = 4;
		dec_info->mcu_block_num = 1;
		dec_info->comp_num = 1;
		dec_info->comp_info[0] = 5;
		dec_info->comp_info[1] = 0;
		dec_info->comp_info[2] = 0;
		dec_info->aligned_width = ((dec_info->width + 7) & ~7);
		dec_info->aligned_height = ((dec_info->height + 7) & ~7);
		dec_info->mcu_width = 8;
		dec_info->mcu_height = 8;
		break;
	}

	return 1;
}

int jpegd_setup_qmattab(struct hal_jpegd_ctx_s *ctx)
{
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	int i;
	int j;
	int table;

	for (i = 0; i < 3; i++) {
		reg->vc_jpeg_qmat_reg.h90[2 * i].val = 0x3 + i;
		reg->vc_jpeg_qmat_reg.h90[2 * i + 1].val = 0;
		reg->vc_jpeg_qmat_reg.h90[2*i].reg_jpg_qmat_ctrl_tb_dest = i;
		reg->vc_jpeg_qmat_reg.h90[2*i].rsv_2_5 = 0x0;
		reg->vc_jpeg_qmat_reg.h90[2*i].reg_jpg_qmat_ctrl_auto = 1;
		reg->vc_jpeg_qmat_reg.h90[2*i].reg_jpg_qmat_ctrl_mode = 1;

		table = dec_info->cinfo_tab[i][3];
		for (j = 0; j < 64; j++) {
			reg->vc_jpeg_qmat_reg.h98[i * 64 + j].val = dec_info->qmat_tab[table][j];
		}

	}
	return VC_OK;
}

int jpegd_load_qmat_tab(struct hal_jpegd_ctx_s *ctx)
{
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	int i = 0;
	int j = 0;
	// Load quantization tables into hardware registers
	for (i = 0; i < 3; i++) {
		if (dec_info->qmat_tab_ptr[i]) {
			reg->vc_jpeg_qmat_reg.h90[2 * i].val = 0x3 + i;
			reg->vc_jpeg_qmat_reg.h90[2 * i + 1].val = 0;
			reg->vc_jpeg_qmat_reg.h90[2*i].reg_jpg_qmat_ctrl_tb_dest = i;
			reg->vc_jpeg_qmat_reg.h90[2*i].rsv_2_5 = 0x0;
			reg->vc_jpeg_qmat_reg.h90[2*i].reg_jpg_qmat_ctrl_auto = 1;
			reg->vc_jpeg_qmat_reg.h90[2*i].reg_jpg_qmat_ctrl_mode = 1;
			for (j = 0; j < 64; j++) {
				reg->vc_jpeg_qmat_reg.h98[i * 64 + j].val = dec_info->qmat_tab_ptr[0][j];
				// vc_err_f("load qmat_tab_ptr[%d][%d]: %d\n", i, j, dec_info->qmat_tab_ptr[0][j]);
			}
		}
	}
	return VC_OK;
}

int jpegd_setup_hufftab(struct hal_jpegd_ctx_s *ctx)
{
	struct jpeg_dec_info_s *jpg = ctx->dec_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;

	VC_JPEG_HUFF_C *huff_reg = &reg->vc_jpeg_huff_reg;
	int i, j;
	int huff_data; // 16BITS
	int huff_length;
	int v;

	// JpuWriteReg(MJPEG_HUFF_CTRL_REG, 0x003);

	// DC Luma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_min[0][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}

	// DC Chroma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_min[2][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}

	// AC Luma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_min[1][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}

	// AC Chroma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_min[3][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}
	// MAX Tables
	// JpuWriteReg(MJPEG_HUFF_CTRL_REG, 0x403);
	// JpuWriteReg(MJPEG_HUFF_ADDR_REG, 0x440);

	// DC Luma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_max[0][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}
	// DC Chroma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_max[2][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}
	// AC Luma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_max[1][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}
	// AC Chroma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_max[3][j];
		v = (huff_data & 0x8000) >> 15;
		v = (v << 15) | (v << 14) | (v << 13) | (v << 12) | (v << 11) |
			(v << 10) | (v << 9) | (v << 8) | (v << 7) | (v << 6) |
			(v << 5) | (v << 4) | (v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFF) << 16) | huff_data); // 32-bit
	}

	// PTR Tables
	// JpuWriteReg(MJPEG_HUFF_CTRL_REG, 0x803);
	// JpuWriteReg(MJPEG_HUFF_ADDR_REG, 0x880);

	// DC Luma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_ptr[0][j];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}
	// DC Chroma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_ptr[2][j];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}
	// AC Luma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_ptr[1][j];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}
	// AC Chroma
	for (j = 0; j < 16; j++) {
		huff_data = jpg->huff_ptr[3][j];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}

	// VAL Tables
	// JpuWriteReg(MJPEG_HUFF_CTRL_REG, 0xC03);

	// VAL DC Luma
	huff_length = 0;
	for (i = 0; i < 12; i++)
		huff_length += jpg->huff_bits[0][i];

	for (i = 0; i < huff_length; i++) { // 8-bit, 12 row, 1 category (DC
		// Luma)
		huff_data = jpg->huff_val[0][i];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}

	for (i = 0; i < 12 - huff_length; i++) {
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = 0xFFFFFFFF;
	}

	// VAL DC Chroma
	huff_length = 0;
	for (i = 0; i < 12; i++)
		huff_length += jpg->huff_bits[2][i];
	for (i = 0; i < huff_length; i++) { // 8-bit, 12 row, 1 category (DC
		// Chroma)
		huff_data = jpg->huff_val[2][i];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}
	for (i = 0; i < 12 - huff_length; i++) {
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = 0xFFFFFFFF;
	}

	// VAL AC Luma
	huff_length = 0;
	for (i = 0; i < 162; i++)
		huff_length += jpg->huff_bits[1][i];
	for (i = 0; i < huff_length; i++) { // 8-bit, 162 row, 1 category (AC
		// Luma)
		huff_data = jpg->huff_val[1][i];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}
	for (i = 0; i < 162 - huff_length; i++) {
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = 0xFFFFFFFF;
	}

	// VAL AC Chroma
	huff_length = 0;
	for (i = 0; i < 162; i++)
		huff_length += jpg->huff_bits[3][i];
	for (i = 0; i < huff_length; i++) { // 8-bit, 162 row, 1 category (AC
		// Chroma)
		huff_data = jpg->huff_val[3][i];
		v = (huff_data & 0x80) >> 7;
		v = (v << 23) | (v << 22) | (v << 21) | (v << 20) | (v << 19) |
			(v << 18) | (v << 17) | (v << 16) | (v << 15) | (v << 14) |
			(v << 13) | (v << 12) | (v << 11) | (v << 10) | (v << 9) |
			(v << 8) | (v << 7) | (v << 6) | (v << 5) | (v << 4) |
			(v << 3) | (v << 2) | (v << 1) | (v);
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = (((v & 0xFFFFFF) << 8) | huff_data);
	}

	for (i = 0; i < 162 - huff_length; i++) {
		huff_reg->h88[ctx->huff_tab_size++].reg_jpg_huff_data = 0xFFFFFFFF;
	}
	// end SerPeriHuffTab
	// JpuWriteReg(MJPEG_HUFF_CTRL_REG, 0x000);

	return 1;
}

int jpegd_setup_gram(struct hal_jpegd_ctx_s *ctx)
{
	//-------------------------todo? refactor
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	VC_JPEG_BBC_C *bbc_reg = &reg->vc_jpeg_bbc_reg;
	VC_JPEG_GBU_C *gbu_reg = &reg->vc_jpeg_gbu_reg;

	int ext_bitbuf_curpos = dec_info->page_ptr;
	int ext_bitbuf_baseaddr = dec_info->stream_buf_start_addr;

	bbc_reg->h22C.reg_jpg_bbc_ext_stream_buf_cur_page_pos = ext_bitbuf_curpos;
	bbc_reg->h214.reg_jpg_bbc_ext_stream_buf_start_addr =
					(ext_bitbuf_baseaddr + (ext_bitbuf_curpos << 8));

	bbc_reg->h218.reg_jpg_bbc_int_stream_buf_start_addr =
					((ext_bitbuf_curpos & 1) << 6);

	bbc_reg->h21C.reg_jpg_bbc_data_cnt = 64;

	bbc_reg->h220.reg_jpg_bbc_mem_endianness = dec_info->stream_endian;
	bbc_reg->h220.reg_jpg_bbc_mem_op = 0;


	ext_bitbuf_curpos += 1;

	bbc_reg->h22C.reg_jpg_bbc_ext_stream_buf_cur_page_pos = ext_bitbuf_curpos;
	bbc_reg->h214.reg_jpg_bbc_ext_stream_buf_start_addr =
					(ext_bitbuf_baseaddr + (ext_bitbuf_curpos << 8));

	bbc_reg->h218.reg_jpg_bbc_int_stream_buf_start_addr =
					((ext_bitbuf_curpos & 1) << 6);

	bbc_reg->h21C.reg_jpg_bbc_data_cnt = 64;

	bbc_reg->h220.reg_jpg_bbc_mem_endianness = dec_info->stream_endian;
	bbc_reg->h220.reg_jpg_bbc_mem_op = 0;

	ext_bitbuf_curpos += 1;
	bbc_reg->h22C.reg_jpg_bbc_ext_stream_buf_cur_page_pos = ext_bitbuf_curpos;

	bbc_reg->h228.reg_jpg_bbc_endianness = dec_info->stream_endian;
	bbc_reg->h228.reg_jpg_bbc_auto_run = 1;

	gbu_reg->h114.reg_jpg_gbu_gram_word_ptr = dec_info->word_ptr;
	gbu_reg->h140.reg_jpg_gbu_gram_stream_start_ptr = 0;
	gbu_reg->h144.reg_jpg_gbu_gram_stream_end_ptr = (64 * 2 - 1);

	if(dec_info->page_ptr & 1) {
		gbu_reg->h148.reg_jpg_gbu_gram_int_ptr = 0;
		gbu_reg->h14C.reg_jpg_gbu_halt_ptr     = 0;
	} else {
		gbu_reg->h148.reg_jpg_gbu_gram_int_ptr = 64;
		gbu_reg->h14C.reg_jpg_gbu_halt_ptr     = 64;
	}

	gbu_reg->h100.reg_jpg_gbu_init_dec  = 1;
	gbu_reg->h160.reg_jpg_gbu_gram_ff_rptr  = dec_info->bitptr;

	return VC_OK;

}

static int get_frame_buffer_size(struct jpeg_dec_info_s *dec_info)
{
	unsigned int width_aglin = VC_ALIGN(dec_info->width, 64);
	unsigned int height_align = VC_ALIGN(dec_info->height, 64);
	unsigned int frame_buf_size = 0;

	switch (dec_info->format) {
	case JPEG_FORMAT_420:
		frame_buf_size = width_aglin * height_align * 3 / 2;
		break;
	case JPEG_FORMAT_422:
	case JPEG_FORMAT_224:
		frame_buf_size = width_aglin * height_align * 2;
		break;
	case JPEG_FORMAT_444:
		frame_buf_size = width_aglin * height_align * 3;
		break;
	case JPEG_FORMAT_400:
		frame_buf_size = width_aglin * height_align;
		break;
	default:
		frame_buf_size = width_aglin * height_align * 3 / 2;
		break;
	}
	return frame_buf_size;
}

static void setup_frame_info(struct hal_jpegd_ctx_s *ctx, struct hal_dec_task_s *task)
{
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	unsigned int width_aglin = VC_ALIGN(dec_info->width, 64);
	unsigned int height_align = VC_ALIGN(dec_info->height, 64);

	task->frame_cfg->addr[0] = ctx->frame_buf.ptr;
	task->frame_cfg->phy_addr[0] = ctx->frame_buf.phy_addr;

	switch (dec_info->format) {
	case JPEG_FORMAT_420:
		task->frame_cfg->addr[1] = ctx->frame_buf.ptr + width_aglin * height_align;
		task->frame_cfg->addr[2] = task->frame_cfg->addr[1] + (width_aglin * height_align) / 4;

		task->frame_cfg->phy_addr[1] = ctx->frame_buf.phy_addr + width_aglin * height_align;
		task->frame_cfg->phy_addr[2] = task->frame_cfg->phy_addr[1] + (width_aglin * height_align) / 4;
		task->frame_cfg->length[0] = width_aglin * height_align;
		if (dec_info->chroma_interleave) {
			task->frame_cfg->length[1] = width_aglin * height_align / 2;
			task->frame_cfg->length[2] = 0;
		} else {
			task->frame_cfg->length[1] = width_aglin * height_align / 4;
			task->frame_cfg->length[2] = width_aglin * height_align / 4;
		}
		break;
	case JPEG_FORMAT_422:
		task->frame_cfg->addr[1] = ctx->frame_buf.ptr + width_aglin * height_align;
		task->frame_cfg->addr[2] = task->frame_cfg->addr[1] + (width_aglin * height_align) / 2;

		task->frame_cfg->phy_addr[1] = ctx->frame_buf.phy_addr + width_aglin * height_align;
		task->frame_cfg->phy_addr[2] = task->frame_cfg->phy_addr[1] + (width_aglin * height_align) / 2;
		task->frame_cfg->length[0] = width_aglin * height_align;
		if (dec_info->chroma_interleave) {
			task->frame_cfg->length[1] = width_aglin * height_align;
			task->frame_cfg->length[2] = 0;
		} else {
			task->frame_cfg->length[1] = width_aglin * height_align / 2;
			task->frame_cfg->length[2] = width_aglin * height_align / 2;
		}
		break;
	case JPEG_FORMAT_224:
		task->frame_cfg->addr[1] = ctx->frame_buf.ptr + width_aglin * height_align / 2;
		task->frame_cfg->addr[2] = task->frame_cfg->addr[1] + (width_aglin * height_align) / 2;

		task->frame_cfg->phy_addr[1] = ctx->frame_buf.phy_addr + width_aglin * height_align / 2;
		task->frame_cfg->phy_addr[2] = task->frame_cfg->phy_addr[1] + (width_aglin * height_align) / 2;
		if (dec_info->chroma_interleave) {
			task->frame_cfg->length[0] = width_aglin * height_align / 2;
			task->frame_cfg->length[1] = 0;
		} else {
			task->frame_cfg->length[0] = width_aglin * height_align / 2;
			task->frame_cfg->length[1] = width_aglin * height_align / 2;
		}
		task->frame_cfg->length[2] = width_aglin * height_align;
		break;
	case JPEG_FORMAT_444:
		task->frame_cfg->addr[1] = ctx->frame_buf.ptr + width_aglin * height_align;
		task->frame_cfg->addr[2] = task->frame_cfg->addr[1] + width_aglin * height_align;

		task->frame_cfg->phy_addr[1] = ctx->frame_buf.phy_addr + width_aglin * height_align;
		task->frame_cfg->phy_addr[2] = task->frame_cfg->phy_addr[1] + width_aglin * height_align;
		task->frame_cfg->length[0] = width_aglin * height_align;
		task->frame_cfg->length[1] = width_aglin * height_align;
		task->frame_cfg->length[2] = width_aglin * height_align;
		break;
	case JPEG_FORMAT_400:
		task->frame_cfg->addr[1] = ctx->frame_buf.ptr;
		task->frame_cfg->addr[2] = task->frame_cfg->addr[1];

		task->frame_cfg->phy_addr[1] = ctx->frame_buf.phy_addr;
		task->frame_cfg->phy_addr[2] = task->frame_cfg->phy_addr[1];
		task->frame_cfg->length[0] = width_aglin * height_align;
		task->frame_cfg->length[1] = 0;
		task->frame_cfg->length[2] = 0;
		break;
	default:
		vc_log_f("unsupport format %d\n", dec_info->format);
		break;
	}
}
enum vc_ret_e hal_jpegd_gen_regs(void *hal, struct hal_dec_task_s *task)
{
	struct hal_jpegd_ctx_s *ctx = (struct hal_jpegd_ctx_s *)hal;
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	VC_JPEG_MC_C *mc_reg = &reg->vc_jpeg_mc_reg;
	// VC_JPEG_GBU_C *gbu_reg = &reg->vc_jpeg_gbu_reg;
	VC_JPEG_BBC_C *bbc_reg = &reg->vc_jpeg_bbc_reg;
	VC_JPEG_GBU_C *gbu_reg = &reg->vc_jpeg_gbu_reg;
	unsigned int rot_mir_enable;
	unsigned int rot_mir_mode;
	int val;

	if (!task->frame_cfg) {
		vc_err_f("Input buffer is null");
		return VC_ERR_VALUE;
	}

	jpegd_reg_init(reg);

	//set start addr

	dec_info->stream_buf_start_addr = task->stream_buf->phy_addr;
	dec_info->stream_wr_ptr = task->stream_buf->phy_addr + task->bs_len;
	dec_info->stream_buf_size = task->stream_buf->size;

	dec_info->stream_buf_end_addr = task->stream_buf->phy_addr + task->stream_buf->size;

	dec_info->frame_offset = 0;
	dec_info->buf_num = 1;

	//old header parse function
	val = jpegd_decoder_header(ctx, task);
	if (val == 0) {
		vc_err_f("jpegd_decoder_header failed\n");
		return VC_ERR_VALUE;
	}
	if (val == 2) { // wrap around case
		dec_info->frame_offset = 0;
		dec_info->ecs_ptr = 0;
		val = jpegd_decoder_header(ctx, task);
		if( val == 0 ) {
			vc_err_f("jpegd_decoder_header failed\n");
			return VC_ERR_VALUE;
		}
	}
	if (val == -1) { // stream empty case
		if(dec_info->streamEndflag == 1) {
			dec_info->frame_offset = -1;
			return VC_ERR_VALUE;
		}
		return VC_ERR_VALUE;
	}

	if (ctx->frame_buf.phy_addr == 0) {
		if (vc_buffer_alloc(NULL, &ctx->frame_buf,
			get_frame_buffer_size(dec_info), "frame_buf")) {
			vc_err("Failed to allocate frm buffer\n");
			return VC_ERR_MALLOC;
		}
		ctx->cur_width = dec_info->width;
		ctx->cur_height = dec_info->height;
		ctx->format = dec_info->format;
	}

	if(ctx->cur_width != dec_info->width ||
		ctx->cur_height != dec_info->height ||
		ctx->format != dec_info->format) {

		if (ctx->frame_buf.phy_addr != 0)
			vc_buffer_free(&ctx->frame_buf);
		if (vc_buffer_alloc(NULL, &ctx->frame_buf,
			get_frame_buffer_size(dec_info), "frame_buf")) {
			vc_err("Failed to allocate frm buffer\n");
			return VC_ERR_MALLOC;
		}
	}
	setup_frame_info(ctx, task);
	ctx->cur_width = dec_info->width;
	ctx->cur_height = dec_info->height;
	if(dec_info->stream_rd_ptr == dec_info->stream_buf_end_addr)
	{
		bbc_reg->h22C.reg_jpg_bbc_ext_stream_buf_cur_page_pos = 0;
		gbu_reg->h118.reg_jpg_gbu_tt_cnt_low = 0;
		gbu_reg->h11C.reg_jpg_gbu_tt_cnt_high = 0;
	}
	if (dec_info->stream_wr_ptr == dec_info->stream_buf_start_addr) {
		bbc_reg->h208.reg_jpg_bbc_ext_stream_buf_end_addr =  dec_info->stream_buf_end_addr;
	} else {
		bbc_reg->h208.reg_jpg_bbc_ext_stream_buf_end_addr =  dec_info->stream_wr_ptr;
	}

	dec_info->stride_y = VC_ALIGN(dec_info->width, 64);  // 64 align

	if (dec_info->format == JPEG_FORMAT_420 ||
		dec_info->format == JPEG_FORMAT_224)
		dec_info->frame_height = ((dec_info->height + 15) >> 4) << 4;
	else
		dec_info->frame_height = ((dec_info->height + 7) >> 3) << 3;

	dec_info->use_partial = 0;
	if(dec_info->use_partial) {
		// disable Rotator,Scaler

		dec_info->line_num = 0;

	}
	if(dec_info->rotation_enable) {
		//TODO:roi_width  roi_height roi_offset_x  roi_mcu_offset_y setted by user
		dec_info->roimcu_width = dec_info->roi_width / dec_info->mcu_width;
		dec_info->roimcu_height = dec_info->roi_height / dec_info->mcu_height;
		dec_info->roi_mcu_offset_x = dec_info->roi_offset_x / dec_info->mcu_width;
		dec_info->roi_mcu_offset_y = dec_info->roi_offset_y / dec_info->mcu_height;

		if ((dec_info->roi_offset_x > dec_info->aligned_width) ||
			(dec_info->roi_offset_y > dec_info->aligned_height) ||
			(dec_info->roi_offset_x + dec_info->roi_width > dec_info->aligned_width) ||
			(dec_info->roi_offset_y + dec_info->roi_height > dec_info->aligned_height))
			return VC_ERR_ENC_HW_CFG;

		if (((dec_info->roi_offset_x + dec_info->roi_width) < dec_info->mcu_width) ||
		((dec_info->roi_offset_y + dec_info->roi_height) < dec_info->mcu_height))
			return VC_ERR_ENC_HW_CFG;

		dec_info->roi_frame_width =
		dec_info->roimcu_width * dec_info->mcu_width;
		dec_info->roi_frame_height =
		dec_info->roimcu_height * dec_info->mcu_height;
		dec_info->roi_frame_offset_x =
		dec_info->roi_mcu_offset_x * dec_info->mcu_width;
		dec_info->roi_frame_offset_y =
		dec_info->roi_mcu_offset_y * dec_info->mcu_height;
		dec_info->roiMCUSize = dec_info->mcu_width;
	}
	mc_reg->h2C.reg_jpg_op_bus_req_num = dec_info->bs_req_num;
	mc_reg->h2C.reg_jpg_op_partial_line_num = dec_info->line_num;
	mc_reg->h2C.reg_jpg_op_partial_buf_num = dec_info->buf_num;

	mc_reg->h14.reg_jpg_pic_width = dec_info->aligned_width;
	mc_reg->h14.reg_jpg_pic_height = dec_info->aligned_height;
	// osal_printk("width:%d height:%d\n",mc_reg->h14.reg_jpg_pic_width, mc_reg->h14.reg_jpg_pic_height);

	mc_reg->h18.reg_jpg_mcu_comp_num = dec_info->comp_num;
	mc_reg->h18.reg_jpg_mcu_block_num = dec_info->mcu_block_num;
	mc_reg->h18.reg_jpg_mcu_comp0_info = dec_info->comp_info[0];
	mc_reg->h18.reg_jpg_mcu_comp1_info = dec_info->comp_info[1];
	mc_reg->h18.reg_jpg_mcu_comp2_info = dec_info->comp_info[2];

	bbc_reg->h230.reg_jpg_bbc_ext_stream_buf_base_addr = task->stream_buf->phy_addr;

	bbc_reg->h210.reg_jpg_bbc_ext_stream_buf_rd_ptr = task->stream_buf->phy_addr;
	bbc_reg->h208.reg_jpg_bbc_ext_stream_buf_end_addr = task->stream_buf->phy_addr + task->bs_len;
	bbc_reg->h20C.reg_jpg_bbc_ext_stream_buf_wr_ptr = task->stream_buf->phy_addr + task->bs_len;

	dec_info->streamEndflag = 1;

	dec_info->jpu_info.stream_end_flag = dec_info->streamEndflag;
	dec_info->jpu_info.page_ptr        = dec_info->page_ptr;
	dec_info->jpu_info.stream_buf_start_addr = dec_info->stream_buf_start_addr;
	dec_info->jpu_info.stream_endian   = dec_info->stream_endian;
	dec_info->jpu_info.word_ptr        = dec_info->word_ptr;
	dec_info->jpu_info.bit_ptr         = dec_info->bitptr;

	if (dec_info->packed_format == PACKED_FORMAT_NONE) {
		mc_reg->h30.reg_jpg_dpb_uv_interleave_mode =
			((dec_info->chroma_interleave == 0) ? 0 :
			(dec_info->chroma_interleave == 1) ? 2 : 3);
		mc_reg->h30.reg_jpg_dpb_pack_mode = (0 << 3) | (0 << 2) | 0;
		mc_reg->h30.reg_jpg_dpb_frame_endian = dec_info->frame_endian;
	} else if (dec_info->packed_format == PACKED_FORMAT_444) {
		mc_reg->h30.reg_jpg_dpb_uv_interleave_mode =
			((dec_info->chroma_interleave == 0) ? 0 :
			(dec_info->chroma_interleave == 1) ? 2 : 3);
		mc_reg->h30.reg_jpg_dpb_pack_mode = (1 << 3) | (0 << 2) | 0;
		mc_reg->h30.reg_jpg_dpb_frame_endian = dec_info->frame_endian;
	} else {
		mc_reg->h30.reg_jpg_dpb_uv_interleave_mode =
			((dec_info->chroma_interleave == 0) ? 0 :
			(dec_info->chroma_interleave == 1) ? 2 : 3);
		mc_reg->h30.reg_jpg_dpb_pack_mode = (0 << 3) | (1 << 2) | (dec_info->packed_format - 1);
		mc_reg->h30.reg_jpg_dpb_frame_endian = dec_info->frame_endian;
	}

	mc_reg->hB0.reg_jpg_rst_interval = dec_info->rst_intval;

	rot_mir_enable = 0;
	rot_mir_mode = 0;
	if (dec_info->rotation_enable) {
		rot_mir_enable = 0x10; // Enable rotator
		switch (dec_info->rotation_angle) {
		case VC_DEC_ROT_0:
			rot_mir_mode |= 0x0;
			break;
		case VC_DEC_ROT_90:
			rot_mir_mode |= 0x1;
			break;
		case VC_DEC_ROT_180:
			rot_mir_mode |= 0x2;
			break;
		case VC_DEC_ROT_270:
			rot_mir_mode |= 0x3;
			break;
		}
	}

	if (dec_info->mirror_enable) {
		rot_mir_enable = 0x10; // Enable rotator
		switch (dec_info->mirror_direction) {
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

	if (dec_info->rotation_enable || dec_info->mirror_enable) {
		mc_reg->h1C.reg_jpg_rot_mir_en = 1;
		mc_reg->h1C.reg_jpg_rot_mir_mode = 0;

		if (dec_info->rotation_enable) {
			switch (dec_info->rotation_angle) {
				case 90:
					mc_reg->h1C.reg_jpg_rot_mir_mode |= 0x1;
					break;
				case 180:
					mc_reg->h1C.reg_jpg_rot_mir_mode |= 0x2;
					break;
				case 270:
					mc_reg->h1C.reg_jpg_rot_mir_mode |= 0x3;
					break;
				default:
					break;
			}
		}

		if (dec_info->mirror_enable) {
			switch (dec_info->mirror_direction) {
				case MIRDIR_VER:
					mc_reg->h1C.reg_jpg_rot_mir_mode |= 0x4;
					break;
				case MIRDIR_HOR:
					mc_reg->h1C.reg_jpg_rot_mir_mode |= 0x8;
					break;
				case MIRDIR_HOR_VER:
					mc_reg->h1C.reg_jpg_rot_mir_mode |= 0xC;
					break;
				default:
					break;
			}
		}
	}

	// Load HUFFTab
	if (dec_info->use_hufftab) {
		if (!jpegd_setup_hufftab(ctx)) {
			vc_err_f("jpegd_setup_hufftab failed\n");
			return VC_ERR_VALUE;
		}
	}

	// Load qmat_tab
	// jpegd_load_qmat_tab(ctx);
	jpegd_setup_qmattab(ctx);

	// gbu_reg->h160.reg_jpg_gbu_gram_ff_rptr = 0x70;

	mc_reg->h1C.reg_jpg_rot_mir_en = rot_mir_enable;
	mc_reg->h1C.reg_jpg_rot_mir_mode = rot_mir_mode;

	mc_reg->h10.reg_jpg_ctrl_mode = dec_info->use_partial;
	mc_reg->h10.reg_jpg_ctrl_write_check_en = JPU_CHECK_WRITE_RESPONSE_BVALID_SIGNAL;
	mc_reg->h10.reg_jpg_ctrl_enc_en = 0;
	mc_reg->h10.reg_jpg_ctrl_tc_dir = 0;
	mc_reg->h10.reg_jpg_ctrl_user_huff_en = dec_info->use_hufftab;
	mc_reg->h10.reg_jpg_ctrl_dc_huff_idx = dec_info->huff_dc_idx;
	mc_reg->h10.reg_jpg_ctrl_ac_huff_idx = dec_info->huff_ac_idx;

	if (dec_info->use_partial) {
		// TODO: to be done
	} else {
		mc_reg->h34.reg_jpg_dpb_base0_buf_y_addr = task->frame_cfg->phy_addr[0];
		mc_reg->h38.reg_jpg_dpb_base0_buf_cb_addr = task->frame_cfg->phy_addr[1];
		mc_reg->h3C.reg_jpg_dpb_base0_buf_cr_addr = task->frame_cfg->phy_addr[2];
#if 0
		//extern buffer
		mc_reg->h34.reg_jpg_dpb_base0_buf_y_addr = dec_info->buf_y;
		mc_reg->h38.reg_jpg_dpb_base0_buf_cb_addr = dec_info->buf_cb;
		mc_reg->h3C.reg_jpg_dpb_base0_buf_cr_addr = dec_info->buf_cr;
#endif
	}
	if(dec_info->roiEnable) {
		dec_info->stride_y = dec_info->rotator_stride;
	}
	mc_reg->h64.reg_jpg_dpb_stride_y = dec_info->stride_y;
	val = (dec_info->format == JPEG_FORMAT_420 ||
		dec_info->format == JPEG_FORMAT_422 ||
		dec_info->format == JPEG_FORMAT_400) ? 2 : 1;

	if (dec_info->chroma_interleave)
		dec_info->stride_c = (dec_info->stride_y / val) << 1;
	else
		dec_info->stride_c = dec_info->stride_y / val;
	// osal_printk("chroma_interleave:%d stride_c:%d\n", dec_info->chroma_interleave, dec_info->stride_c);

	mc_reg->h68.reg_jpg_dpb_stride_c = dec_info->stride_c;
	bbc_reg->h228.reg_jpg_bbc_endianness = dec_info->stream_endian;

	if (dec_info->use_partial) {
		mc_reg->h0.reg_jpg_start_pic = 1;
		mc_reg->h0.reg_jpg_start_partial = 1;
	} else {
		// TODO: it seems that this is not used?
		// pJpgInst->u64StartTime = jpgGetCurrentTime();
		mc_reg->h0.reg_jpg_start_pic = 1;
	}
	return VC_OK;
}


enum vc_ret_e hal_jpegd_start(void *hal, struct hal_dec_task_s *task)
{
	struct hal_jpegd_ctx_s *ctx = (struct hal_jpegd_ctx_s *)hal;
	struct vc_jpeg_reg_s *reg = (struct vc_jpeg_reg_s *)ctx->reg;
	struct jpeg_dec_info_s *dec_info = ctx->dec_info;
	struct vpu_dev_reg_cfg_s wr_cfg;
	// struct vpu_dev_reg_cfg_s rd_cfg;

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

	vc_add_reg_wr_cfg(ctx->dev, &wr_cfg, JPU_CLASS_DEC_INFO, &dec_info->jpu_info,
						0, 28);

	vc_device_send_req(ctx->dev);

	return VC_OK;
}

enum vc_ret_e hal_jpegd_wait(void *hal, struct hal_dec_task_s *task)
{
	struct hal_jpegd_ctx_s *ctx = (struct hal_jpegd_ctx_s *)hal;

	// Wait for hardware to complete decoding
	if (vc_device_poll(ctx->dev)) {
		vc_err("Wait for decode completion failed\n");
		return VC_ERR_TIMEOUT;
	}

	return VC_OK;
}

enum vc_ret_e hal_jpegd_ret_task(void *hal, struct hal_dec_task_s *task)
{
	// struct hal_jpegd_ctx_s *ctx = (struct hal_jpegd_ctx_s *)hal;

	// Retrieve decoded image data
	// task->output_frame->length = ctx->dec_info->decoded_size;

	return VC_OK;
}

const struct vc_dec_hal_api_s hal_jpegd_api = {
	.name = "hal_jpegd_api",
	.coding = CODEC_JPEG,
	.ctx_size = sizeof(struct hal_jpegd_ctx_s),
	.flag = 0,
	.init = hal_jpegd_init,
	.deinit = hal_jpegd_deinit,
	.prepare = NULL,
	.gen_regs = hal_jpegd_gen_regs,
	.start = hal_jpegd_start,
	.wait = hal_jpegd_wait,
	.ret_task = hal_jpegd_ret_task,
};
