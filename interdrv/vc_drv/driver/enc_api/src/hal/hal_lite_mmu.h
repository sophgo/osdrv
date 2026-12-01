/* SPDX-License-Identifier: (GPL-2.0+ OR MIT) */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __HAL_LITE_MMU_H__
#define __HAL_LITE_MMU_H__

#include "vc_cfg.h"

#define SMB_IRQ 18
#define VC_REMAP_REG_BASE           0x0B050000
#define VC_SBM_REG_BASE             0x0B058000

/**
 * SBM MMU address remapping, address range need to outside of
 * ddr memory range.
 */
#define VC_SBM_PRI_MMU_LUNMA_ADDR   0xA0000000
#define VC_SBM_PRI_MMU_CR_ADDR      0xA8000000
#define VC_SBM_SEC_MMU_LUNMA_ADDR   0xB0000000
#define VC_SBM_SEC_MMU_CR_ADDR      0xB8000000

/* AR_* macros and ADDR_REMAP_* enums are also defined in coda9's vpuapi.h
 * (typedef enum _AddrRemapMode_ etc.) and cvi_vcodec_lib.h. Guard them so a
 * compilation unit that already pulled in the coda9 definitions (via vpuapi.h)
 * does not redefine them here. */
#ifndef AR_PAGE_SIZE_OFFSET
#define AR_PAGE_SIZE_OFFSET         17
#endif
#ifndef AR_PHY_ADDR_SHIFT
#define AR_PHY_ADDR_SHIFT           16
#endif
#ifndef AR_MMU_ENABLE_OFFSET
#define AR_MMU_ENABLE_OFFSET        31
#endif
#ifndef AR_MAX_NUM_PAGE_TABLE_ENTRY
#define AR_MAX_NUM_PAGE_TABLE_ENTRY 64
#endif
#ifndef AR_MAX_FB_NUM
#define AR_MAX_FB_NUM               4
#endif
#ifndef AR_DEFAULT_EXTRA_LINE
#define AR_DEFAULT_EXTRA_LINE	    192
#endif
#ifndef SBM_IRQ_PUSH_BIT
#define SBM_IRQ_PUSH_BIT 13
#endif
#ifndef SBM_IRQ_FRAME_DOEN_BIT
#define SBM_IRQ_FRAME_DOEN_BIT 0
#endif
#ifndef SBM_IRQ_JPEGE_FRAME_DOEN_BIT
#define SBM_IRQ_JPEGE_FRAME_DOEN_BIT 1
#endif

#define LITE_MMU_DBG_FUNCTION          (0x00000001)
#define LITE_MMU_DBG_REG             (0x00000002)

extern unsigned int lite_mmu_debug;
#define lite_mmu_dbg(flag, fmt, ...)   _vc_dbg(lite_mmu_debug, flag, fmt, ## __VA_ARGS__)
#define lite_mmu_dbg_reg(fmt, ...)    lite_mmu_dbg(LITE_MMU_DBG_REG, fmt, ## __VA_ARGS__)

#ifndef VC_CODEC_TYPE_DEFINED
#define VC_CODEC_TYPE_DEFINED
enum VC_CODEC_TYPE {
	eAVC = 0,
	eHEVC = 1,
	NUMBER_OF_CODEC_TYPE = 2
};
#endif

#ifndef REG_TYPE_DEFINED
#define REG_TYPE_DEFINED
enum REG_TYPE {
	REG_SBM = 0,
	REG_REMAP,
};
#endif

/* AR_MODE_* / AR_PAGE_* / AR_MMU_* / AR_COMP_* enumerators are also defined
 * by coda9's vpuapi.h (typedef enum _AddrRemapMode_ etc.). Share the same
 * guards so whichever header is included first defines them. */
#ifndef ADDR_REMAP_MODE_TYPEDEF_DEFINED
#define ADDR_REMAP_MODE_TYPEDEF_DEFINED
enum ADDR_REMAP_MODE_E {
	AR_MODE_ORIG = 0,
	AR_MODE_OFFSET
};
#endif

#ifndef ADDR_REMAP_PAGESIZE_TYPEDEF_DEFINED
#define ADDR_REMAP_PAGESIZE_TYPEDEF_DEFINED
enum ADDR_REMAPPAGE_SIZE_E {
	AR_PAGE_128KB = 0,
	AR_PAGE_256KB,
	AR_PAGE_512KB,
	AR_PAGE_1024KB,
};
#endif

#ifndef ADDR_REMAP_MMU_TYPEDEF_DEFINED
#define ADDR_REMAP_MMU_TYPEDEF_DEFINED
enum ADDR_REMAP_MMU_ENABE_E {
	AR_MMU_BIT31 = 0,
	AR_MMU_BIT30,
	AR_MMU_BIT29,
	AR_MMU_DISABLE,
};
#endif

#ifndef ADDR_REMAP_COMP_TYPEDEF_DEFINED
#define ADDR_REMAP_COMP_TYPEDEF_DEFINED
enum ADDR_REAMP_COMP_E {
	AR_COMP_LUMA = 0,
	AR_COMP_CHROMA,
	AR_COMP_MAX,
};
#endif

struct page_entry_s {
	uint32_t phy_addr; // physical address
	int32_t flag;
	int32_t is_lt_ref;     // Frame Buffer index
};

struct addr_remap_s {
	uint32_t mode;            // 0 = original mode, 1 = offset mode
	uint32_t page_size_sel;     // 0 = 128KB, 1 = 256KB, 2 = 512KB, 3 = 1024KB
	uint32_t page_size_in_bit;   // page_size represented in 2's power
	uint32_t page_size;        // actual page_size
	uint32_t mmu_enable;       // 0 = bit31, 1 = bit30, 2 = bit29, 3 = disable

	/* Basic size of frame buffer is one frame. Beyond that, use num_extra_line */
	uint32_t num_extra_line;

	/* page_table contains informaiton of all the pages, phy_addr & flag */
	struct page_entry_s page_table[AR_COMP_MAX][AR_MAX_NUM_PAGE_TABLE_ENTRY];

	/* index of each page for each frame buffer */
	int8_t fb_page_index[AR_MAX_FB_NUM][AR_COMP_MAX][AR_MAX_NUM_PAGE_TABLE_ENTRY];
	uint32_t read_phy_addr[AR_COMP_MAX][AR_MAX_NUM_PAGE_TABLE_ENTRY];

	/* number of pages in one frame buffer for Luma or Chroma component */
	int32_t num_frame_page[AR_COMP_MAX];

	/* number of pages in one frame buffer for Luma or Chroma component */
	int32_t num_vir_page_in_fbs[AR_COMP_MAX];

	/* number of pages in all frame buffers for Luma or Chroma component,
	 * including extra-line size
	 */
	int32_t num_phy_page_in_fbs[AR_COMP_MAX];

	int32_t fb_num;  // frame buffer index of the written frame
};

struct enc_ref_info {
	int ref_idx;
	int rec_idx;
	int is_lt;
	int no_use_cur_ref_idx;
	int is_non_ref;
};

typedef struct _lite_mmu_reg_ {
	uint32_t mmu_table[AR_MAX_NUM_PAGE_TABLE_ENTRY * 2 + 1];
	uint32_t fab_cfg;
	uint32_t size;
} lite_mmu_reg;

extern unsigned int vc_lite_mmu_read_reg(enum REG_TYPE e_reg_type, u32 addr);
extern void vc_lite_mmu_write_reg(enum REG_TYPE e_reg_type, u32 addr,
		u32 data);
int vc_set_sbm_reg(struct venc_sbm_setting_s *pst_sbm_setting, int start);
void vc_sbm_irq_disable(int bit);
void vc_sbm_irq_enable(int bit);
int vc_init_addr_remap(struct addr_remap_s *par, void *buf_mgr);
int vc_config_page_table(struct addr_remap_s *par, lite_mmu_reg *mmu_table,
	struct enc_ref_info *ref_info);
int vc_reset_page_table_flag(struct addr_remap_s *par, int only_st);
void vc_print_page_table(struct addr_remap_s *par);
int vc_pskip_update_page_table(struct addr_remap_s *par, lite_mmu_reg *mmu_table,
	struct enc_ref_info *ref_info);
#endif /*__HAL_LITE_MMU_H__*/
