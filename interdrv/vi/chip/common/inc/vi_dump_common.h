/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __VI_DUMP_COMMON_H__
#define __VI_DUMP_COMMON_H__

#ifdef __KERNEL__
#include <linux/kernel.h>
#else
#include <stdio.h>
#endif

#include "vi_reg.h"	/* ISP_RD/WR_REG_BA; was vi_defines.h (driver layer, reverse dep) */

struct reg_tbl {
	int addr_ofs;
	int val_ofs;
	int data;
	int mask;
};

struct gamma_tbl {
	char name[16];
	int length;
	uintptr_t addr;
	struct reg_tbl enable;
	struct reg_tbl shdw_sel;
	struct reg_tbl force_clk_enable;
	struct reg_tbl prog_en;
	struct reg_tbl raddr;
	struct reg_tbl rdata_r;
	struct reg_tbl rdata_gb;
};

#define JSON_START_POS    128

#define SET_BITS(addr_ofs, val_ofs)						\
	do {									\
		reg_addr = reg_base + addr_ofs;					\
		data = ISP_RD_REG_BA(reg_addr) | (0x1 << val_ofs);		\
		ISP_WR_REG_BA(reg_addr, data);					\
	} while (0)

#define CLEAR_BITS(addr_ofs, val_ofs)						\
	do {									\
		reg_addr = reg_base + addr_ofs;					\
		data = ISP_RD_REG_BA(reg_addr) & (~(0x1 << val_ofs));		\
		ISP_WR_REG_BA(reg_addr, data);					\
	} while (0)

#define WAIT_IP_DISABLE(addr_ofs, val_ofs)			\
	do {							\
		do {						\
			osal_usleep_range(1, 10);			\
			reg_addr = reg_base + addr_ofs;		\
			data = ISP_RD_REG_BA(reg_addr);		\
		} while (((data >> val_ofs) & 0x1) != 0);	\
	} while (0)

#define SET_REGISTER_COMMON(addr_ofs, val_ofs, on_off)		\
	do {							\
		if (!on_off) {/* off */				\
			CLEAR_BITS(addr_ofs, val_ofs);		\
		} else {/* on */				\
			SET_BITS(addr_ofs, val_ofs);		\
		}						\
	} while (0)

#define GET_REGISTER_COMMON(addr_ofs, val_ofs, ret)		\
	do {							\
		reg_addr = reg_base + addr_ofs;			\
		data = ISP_RD_REG_BA(reg_addr);			\
		ret = (data >> val_ofs) & 0x1;			\
	} while (0)

#define SET_SW_MODE_ENABLE(addr_ofs, val_ofs, on_off)		\
	SET_REGISTER_COMMON(addr_ofs, val_ofs, on_off)

#define SET_SW_MODE_MEM_SEL(addr_ofs, val_ofs, mem_id)		\
	SET_REGISTER_COMMON(addr_ofs, val_ofs, mem_id)

#define DUMP_LUT_BASE(data_tbl, data_mask, r_addr, r_trig, r_data)	\
	do {								\
		for (i = 0 ; i < length; i++) {				\
			reg_addr = reg_base + r_addr;			\
			ISP_WR_REG_BA(reg_addr, i);			\
									\
			reg_addr = reg_base + r_trig;			\
			data = (ISP_RD_REG_BA(reg_addr) | (0x1 << 31));	\
			ISP_WR_REG_BA(reg_addr, data);			\
									\
			reg_addr = reg_base + r_data;			\
			data = ISP_RD_REG_BA(reg_addr);			\
			data_tbl[i] = (data & data_mask);		\
		}							\
	} while (0)

#define DUMP_LUT_COMMON(data_tbl, data_mask, sw_mode, r_addr, r_trig, r_data)	\
	do {									\
		reg_addr = reg_base + sw_mode;					\
		data = 0x1;							\
		ISP_WR_REG_BA(reg_addr, data);					\
										\
		DUMP_LUT_BASE(data_tbl, data_mask, r_addr, r_trig, r_data);	\
										\
		reg_addr = reg_base + sw_mode;					\
		data = 0x0;							\
		ISP_WR_REG_BA(reg_addr, data);					\
	} while (0)

#define FPRINTF_TBL(data_tbl)								\
	do {										\
		pos += sprintf(addr + pos, "\t\"%s\": {\n", name);			\
		pos += sprintf(addr + pos, "\t\t\"length\": %u,\n", length);		\
		pos += sprintf(addr + pos, "\t\t\"lut\": [\n");				\
		pos += sprintf(addr + pos, "\t\t\t");					\
		for (i = 0 ; i < length; i++) {						\
			if (i == length - 1) {						\
				pos += sprintf(addr + pos, "%u\n", data_tbl[i]);	\
			} else if (i % 16 == 15) {					\
				pos += sprintf(addr + pos, "%u,\n\t\t\t", data_tbl[i]); \
			} else {							\
				pos += sprintf(addr + pos, "%u,\t", data_tbl[i]);	\
			}								\
		}									\
		pos += sprintf(addr + pos, "\t\t]\n\t},\n");				\
	} while (0)

/*****************************************************************************
 * Common helper: dump a gamma LUT table
 *
 * Caller must have local variables: reg_base, reg_addr, data, i, pos, name,
 * length, addr (the buffer pointer).
 *****************************************************************************/
static inline void _dump_gamma_table(void *addr, struct gamma_tbl *tbl, int *offset)
{
	uint32_t data;
	uint32_t length = tbl->length;
	char name[32];
	uintptr_t reg_base = tbl->addr;
	uintptr_t reg_addr;
	uint32_t i = 0;
	uint8_t r_sel = 0;
	int pos = *offset;

	uint32_t *data_gamma_r = NULL;
	uint32_t *data_gamma_g = NULL;
	uint32_t *data_gamma_b = NULL;

	data_gamma_r = osal_vmalloc(sizeof(uint32_t) * length);
	data_gamma_g = osal_vmalloc(sizeof(uint32_t) * length);
	data_gamma_b = osal_vmalloc(sizeof(uint32_t) * length);

	if (!data_gamma_r || !data_gamma_g || !data_gamma_b)
		goto cleanup_gamma;

	SET_REGISTER_COMMON(tbl->prog_en.addr_ofs, tbl->prog_en.val_ofs, 1);

	GET_REGISTER_COMMON(tbl->prog_en.addr_ofs, 4, r_sel);
	SET_REGISTER_COMMON(tbl->raddr.addr_ofs, tbl->raddr.val_ofs, r_sel);

	for (i = 0 ; i < length; i++) {
		reg_addr = reg_base + tbl->raddr.addr_ofs;
		data = (ISP_RD_REG_BA(reg_addr) & (~tbl->raddr.mask)) | i;
		ISP_WR_REG_BA(reg_addr, data);

		reg_addr = reg_base + tbl->rdata_r.addr_ofs;
		data = (ISP_RD_REG_BA(reg_addr) | (0x1 << tbl->rdata_r.val_ofs));
		ISP_WR_REG_BA(reg_addr, data);

		reg_addr = reg_base + tbl->rdata_r.addr_ofs;
		data = ISP_RD_REG_BA(reg_addr);
		data_gamma_r[i] = (data & tbl->rdata_r.mask);

		reg_addr = reg_base + tbl->rdata_gb.addr_ofs;
		data = ISP_RD_REG_BA(reg_addr);
		data_gamma_g[i] = (data & tbl->rdata_gb.mask);
		data_gamma_b[i] = ((data >> tbl->rdata_gb.val_ofs) & tbl->rdata_gb.mask);
	}

	osal_memset(name, 0, sizeof(name));
	osal_strcpy(name, tbl->name);
	osal_strcpy(name + osal_strlen(name), "_r");
	FPRINTF_TBL(data_gamma_r);

	osal_memset(name, 0, sizeof(name));
	osal_strcpy(name, tbl->name);
	osal_strcpy(name + osal_strlen(name), "_g");
	FPRINTF_TBL(data_gamma_g);

	osal_memset(name, 0, sizeof(name));
	osal_strcpy(name, tbl->name);
	osal_strcpy(name + osal_strlen(name), "_b");
	FPRINTF_TBL(data_gamma_b);

cleanup_gamma:
	osal_vfree(data_gamma_r);
	osal_vfree(data_gamma_g);
	osal_vfree(data_gamma_b);

	*offset = pos;
}

/*****************************************************************************
 * Common helper: dump CLUT (3D LUT) table from DMA memory
 *
 * @clut_phy_addr:  physical address of the CLUT buffer in pipe->bufpool
 *****************************************************************************/
static inline void _dump_clut_table(u64 clut_phy_addr, void *addr, int *offset)
{
	uint32_t length = 17 * 17 * 17;
	uint32_t *data_clut_r = NULL;
	uint32_t *data_clut_g = NULL;
	uint32_t *data_clut_b = NULL;
	uint32_t *p_clut = (uint32_t *)osal_phys_to_virt(clut_phy_addr);
	char name[32] = {0};
	int pos = *offset;
	uint32_t r_idx, g_idx, b_idx, idx;
	uint32_t packed_value;
	int i = 0;

	data_clut_r = osal_vmalloc(sizeof(uint32_t) * length);
	data_clut_g = osal_vmalloc(sizeof(uint32_t) * length);
	data_clut_b = osal_vmalloc(sizeof(uint32_t) * length);

	if (!data_clut_r || !data_clut_g || !data_clut_b)
		goto cleanup_clut;

	for (b_idx = 0; b_idx < 17; b_idx++) {
		for (g_idx = 0; g_idx < 17; g_idx++) {
			for (r_idx = 0; r_idx < 17; r_idx++) {
				idx = b_idx * 289 + g_idx * 17 + r_idx;
				packed_value = p_clut[idx];

				// Extract values from packed data
				data_clut_b[idx] = packed_value & 0x3FF;          // bits 0-9
				data_clut_g[idx] = (packed_value >> 10) & 0x3FF;  // bits 10-19
				data_clut_r[idx] = (packed_value >> 20) & 0x3FF;  // bits 20-29
			}
		}
	}

	snprintf(name, sizeof(name), "clut_r");
	FPRINTF_TBL(data_clut_r);

	snprintf(name, sizeof(name), "clut_g");
	FPRINTF_TBL(data_clut_g);

	snprintf(name, sizeof(name), "clut_b");
	FPRINTF_TBL(data_clut_b);

cleanup_clut:
	osal_vfree(data_clut_r);
	osal_vfree(data_clut_g);
	osal_vfree(data_clut_b);

	*offset = pos;
}

#endif /* __VI_DUMP_COMMON_H__ */
