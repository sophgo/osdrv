/* SPDX-License-Identifier: (GPL-2.0+ OR MIT) */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "hal_lite_mmu.h"
#include "vc_common.h"
#include "vc_log.h"
#include "vc_err.h"

unsigned int lite_mmu_debug;
void vc_sbm_irq_enable(int bit)
{
	unsigned int reg;

	// sbm interrupt enable (1: enable, 0: disable/clear)
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x08);
	// [13]: push0
	reg |= (0x1 << bit);
	vc_lite_mmu_write_reg(REG_SBM, 0x08, reg);
	lite_mmu_dbg_reg("%s %d reg_08:0x%x bit %d\n", __func__, __LINE__, reg, bit);
}

void vc_sbm_irq_disable(int bit)
{
	unsigned int reg;

	// printk("%s\n", __FUNCTION__);
	// sbm interrupt enable (1: enable, 0: disable/clear)
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x08);
	// [13]: push0
	reg &= ~(0x1 << bit);
	vc_lite_mmu_write_reg(REG_SBM, 0x08, reg);
	lite_mmu_dbg_reg("%s %d reg_08:0x%x, bit %d\n", __func__, __LINE__, reg, bit);
}

int vc_set_sbm_reg(struct venc_sbm_setting_s *pst_sbm_setting, int start)
{
	unsigned int  src_height_align = 0;
	int reg = 0;

	lite_mmu_dbg_reg("\n");
	// Set Register 0x0
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
	/* Clear all programmable mode/size/count fields before applying the
	 * current frame configuration.  In particular, clear sb_size[17] so a
	 * previous 128-line configuration cannot leak into a 64-line frame. */
	reg &= ~(0xFF00FFF0 | (1 << 17));

	// sb_nb, H265 SBC0 mode, H264 SBC1 mode, JPEG SBC2 mode
	if (pst_sbm_setting->codec & 0x1)
		reg |= (pst_sbm_setting->sb_mode << 4);
	else if (pst_sbm_setting->codec & 0x2)
		reg |= (pst_sbm_setting->sb_mode << 8);
	else if (pst_sbm_setting->codec & 0x4)
		reg |= (pst_sbm_setting->sb_mode << 12);

	reg |= (pst_sbm_setting->sb_size << 17);
	reg |= (pst_sbm_setting->sb_nb << 24);

	if ((pst_sbm_setting->sb_ybase1 != 0) && (pst_sbm_setting->sb_uvbase1 != 0))
		reg |= (1 << 19); // 1: sbc0/sbc1 sync with interface0 and  sbc2  sync with  interface1

	vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
	lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x00 = 0x%x\n", reg);

	// pri interface
	if ((pst_sbm_setting->sb_ybase != 0) && (pst_sbm_setting->sb_uvbase != 0)) {
		// pri address setting /////////////////////////////////////////////
		// Set Register 0x20
		lite_mmu_dbg_reg("pri sbm setting in\n");
		/* sb_size selects the number of luma lines per slice: 64 or 128.
		 * The slice-count field stores ceil(height / lines_per_slice). */
		reg = pst_sbm_setting->sb_size ?
			((pst_sbm_setting->src_height + 127) >> 7) << 22 :
			((pst_sbm_setting->src_height + 63) >> 6) << 22;

		vc_lite_mmu_write_reg(REG_SBM, 0x20, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x20 = 0x%x\n", reg);

		reg = ((pst_sbm_setting->y_stride >> 4) << 4) + ((pst_sbm_setting->uv_stride >> 4) << 20);

		vc_lite_mmu_write_reg(REG_SBM, 0x24, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x24 = 0x%x\n", reg);

		reg = VC_SBM_PRI_MMU_LUNMA_ADDR;
		vc_lite_mmu_write_reg(REG_SBM, 0x28, reg);

		lite_mmu_dbg_reg("p_sbm_setting->src_ybase  = 0x%x\n", pst_sbm_setting->src_ybase);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x28 = 0x%x\n", reg);

		// Set Register 0x2C   src y end addr
		src_height_align = ((pst_sbm_setting->src_height + 15) >> 4) << 4;
		reg = VC_SBM_PRI_MMU_LUNMA_ADDR + src_height_align * pst_sbm_setting->y_stride;
		vc_lite_mmu_write_reg(REG_SBM, 0x2C, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x2C = 0x%x\n", reg);

		// Set Register 0x30   sb y base addr
		vc_lite_mmu_write_reg(REG_SBM, 0x30, pst_sbm_setting->sb_ybase);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x30 = 0x%x\n", pst_sbm_setting->sb_ybase);

		reg = VC_SBM_PRI_MMU_CR_ADDR;
		vc_lite_mmu_write_reg(REG_SBM, 0x34, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x34 = 0x%x\n", reg);

		// Set Register 0x38   src c end addr
		reg = VC_SBM_PRI_MMU_CR_ADDR + src_height_align * pst_sbm_setting->uv_stride / 2;
		vc_lite_mmu_write_reg(REG_SBM, 0x38, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x38 = 0x%x\n", reg);

		// Set Register 0x3C   sb c base addr
		vc_lite_mmu_write_reg(REG_SBM, 0x3C, pst_sbm_setting->sb_uvbase);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x3C = 0x%x\n", pst_sbm_setting->sb_uvbase);
	}

	// sec interface
	if ((pst_sbm_setting->sb_ybase1 != 0) && (pst_sbm_setting->sb_uvbase1 != 0)) {
		// sec address setting /////////////////////////////////////////////
		// Set Register 0x40

		reg = pst_sbm_setting->sb_size ?
			((pst_sbm_setting->src_height + 127) >> 7) << 22 :
			((pst_sbm_setting->src_height + 63) >> 6) << 22;
		vc_lite_mmu_write_reg(REG_SBM, 0x40, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x40 = 0x%x\n", reg);

		// Set Register 0x44
		reg = ((pst_sbm_setting->y_stride >> 4) << 4) + ((pst_sbm_setting->uv_stride >> 4) << 20);
		vc_lite_mmu_write_reg(REG_SBM, 0x44, reg);

		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x44 = 0x%x\n", reg);

		// Set Register 0x48   src y base addr
		reg = VC_SBM_SEC_MMU_LUNMA_ADDR;
		vc_lite_mmu_write_reg(REG_SBM, 0x48, reg);

		// Set Register 0x4C   src y end addr
		src_height_align = ((pst_sbm_setting->src_height + 15) >> 4) << 4;
		reg = VC_SBM_SEC_MMU_LUNMA_ADDR + src_height_align * pst_sbm_setting->y_stride;

		vc_lite_mmu_write_reg(REG_SBM, 0x4C, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x4C = 0x%x\n", reg);

		// Set Register 0x50   sb y base addr
		reg = pst_sbm_setting->sb_ybase1;

		vc_lite_mmu_write_reg(REG_SBM, 0x50, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x50 = 0x%x\n", reg);

		// Set Register 0x54   src c base addr
		reg = VC_SBM_SEC_MMU_CR_ADDR;
		vc_lite_mmu_write_reg(REG_SBM, 0x54, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x54 = 0x%x\n", reg);

		// Set Register 0x58   src c end addr
		reg = VC_SBM_SEC_MMU_CR_ADDR + src_height_align * pst_sbm_setting->uv_stride / 2;
		vc_lite_mmu_write_reg(REG_SBM, 0x58, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x58 = 0x%x\n", reg);

		// Set Register 0x5C   sb c base addr
		vc_lite_mmu_write_reg(REG_SBM, 0x5C, pst_sbm_setting->sb_uvbase1);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM 0x5C = 0x%x\n", pst_sbm_setting->sb_uvbase1);
	}

	/* Arm the frame-start pulse only after the complete SBM map is ready.
	 * The Coda H.264 consumer uses bit 11 (H.265 bit 7, JPEG bit 15) to
	 * reset/align the producer and consumer slice pointers. */
	if (start) {
		reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
		if (pst_sbm_setting->codec & 0x1)
			reg |= (1 << 7);
		else if (pst_sbm_setting->codec & 0x2)
			reg |= (1 << 11);
		else if (pst_sbm_setting->codec & 0x4)
			reg |= (1 << 15);
		vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
		lite_mmu_dbg_reg("VC_REG_BANK_SBM frame_start 0x00 = 0x%x\n", reg);
	}
	return VC_OK;
}

static int vc_find_write_entry(struct addr_remap_s *par, int comp, struct enc_ref_info *ref_info)
{
	int found_page, curr_page;
	int i, j;

	if (ref_info->ref_idx >= 0 && ref_info->ref_idx != ref_info->rec_idx) {
		for (i = 0; i < par->num_frame_page[comp]; i++) {
			int new_entry = par->fb_page_index[ref_info->ref_idx][comp][i];

			par->read_phy_addr[comp][i] = par->page_table[comp][new_entry].phy_addr;
		}
	}
	// find from unused pages
	curr_page = 0;
	lite_mmu_dbg_reg("no_use_cur_ref_idx %d\n",  ref_info->no_use_cur_ref_idx);
	for (j = 0; j < par->num_vir_page_in_fbs[comp]; j++) {
		//check no used for ref
		lite_mmu_dbg_reg("list page %d flag %d ref_idx %d no_use_cur_ref_idx %d\n",
		j, par->page_table[comp][j].flag, ref_info->ref_idx, ref_info->no_use_cur_ref_idx);

		if (par->page_table[comp][j].flag != ref_info->ref_idx &&
			par->page_table[comp][j].flag != ref_info->no_use_cur_ref_idx) {
			/*only one lt ref when rec no lt can't replace*/
			if (par->page_table[comp][j].is_lt_ref && !ref_info->is_lt)
				continue;

			found_page = j;
			if (ref_info->is_non_ref) {
				par->fb_page_index[ref_info->rec_idx][comp][curr_page] = found_page;
				par->page_table[comp][found_page].flag = par->fb_num;
				par->page_table[comp][found_page].is_lt_ref = 0;
			} else {
				par->fb_page_index[ref_info->rec_idx][comp][curr_page] = found_page;
				par->page_table[comp][found_page].flag = ref_info->rec_idx;
				par->page_table[comp][found_page].is_lt_ref = ref_info->is_lt;
				lite_mmu_dbg_reg("index %d rec_idx %d  tab flag %d, phy %x\n",
				curr_page, ref_info->rec_idx, par->page_table[comp][found_page].flag,
				par->page_table[comp][found_page].phy_addr);
			}
			curr_page++;

			if (curr_page >= par->num_frame_page[comp]) {
				lite_mmu_dbg_reg("find finished, curr_page = %d\n", curr_page);
				return 0;
			}
		}
	}

	if (ref_info->is_non_ref) {
		/*repeat non use page for non ref pic to avoid ref be over write*/
		for (i = curr_page; i < par->num_frame_page[comp]; i++) {
			found_page = i % curr_page;
			par->fb_page_index[ref_info->rec_idx][comp][i] =
				par->fb_page_index[ref_info->rec_idx][comp][found_page];
		}
		return 0;
	}


	if (ref_info->ref_idx < 0 || ref_info->ref_idx == ref_info->rec_idx)
		return 0;
	// find from the last written Frame Buffer
	for (j = 0; j < par->num_vir_page_in_fbs[comp]; j++) {

		found_page = par->fb_page_index[ref_info->ref_idx][comp][j];
		par->fb_page_index[ref_info->rec_idx][comp][curr_page] = found_page;
		par->page_table[comp][found_page].flag = ref_info->rec_idx;

		lite_mmu_dbg_reg("x index %d rec_idx %d  tab flag %d, phy %x\n",
				curr_page, ref_info->rec_idx, par->page_table[comp][found_page].flag,
				par->page_table[comp][found_page].phy_addr);

		curr_page++;

		if (curr_page >= par->num_frame_page[comp]) {
			lite_mmu_dbg_reg("top of last_write_fb, curr_page = %d\n", curr_page);
			return 0;
		}
	}
	vc_err("curr_page = %d, not enough free page\n", curr_page);
	return -1;
}

static int vc_cfg_page_table_entry(struct addr_remap_s *par, int comp,
	lite_mmu_reg *mmu_table, struct enc_ref_info *ref_info)
{
	int reg_start_addr;
	int i;

	lite_mmu_dbg_reg("ref_idx = %d rec_idx= %d is_lt %d\n",
		ref_info->ref_idx, ref_info->rec_idx, ref_info->is_lt);
	if (ref_info->ref_idx != -1) {
		reg_start_addr = ref_info->ref_idx *
			(par->num_frame_page[AR_COMP_LUMA] + par->num_frame_page[AR_COMP_CHROMA]);
		reg_start_addr += comp * par->num_frame_page[AR_COMP_LUMA];
		reg_start_addr <<= 2;   /*table address is 32bit*/
		for (i = 0; i < par->num_frame_page[comp]; i++) {
			mmu_table->mmu_table[(reg_start_addr >> 2) + 1] = par->read_phy_addr[comp][i];
			lite_mmu_dbg_reg("[%d] ref, reg_start_addr = 0x%X, phy_addr = 0x%X\n",
				i, reg_start_addr, par->read_phy_addr[comp][i]);
			reg_start_addr += 4;
		}
	}

	reg_start_addr = ref_info->rec_idx *
		(par->num_frame_page[AR_COMP_LUMA] + par->num_frame_page[AR_COMP_CHROMA]);
	reg_start_addr += comp * par->num_frame_page[AR_COMP_LUMA];
	reg_start_addr <<= 2;

	for (i = 0; i < par->num_frame_page[comp]; i++) {
		int new_entry = par->fb_page_index[ref_info->rec_idx][comp][i];
		int phy_addr = par->page_table[comp][new_entry].phy_addr;

		if (new_entry >= AR_MAX_NUM_PAGE_TABLE_ENTRY) {
			vc_err("comp = %d, i = %d\n", comp, i);
			return -1;
		}

		lite_mmu_dbg_reg("[%d] page idx = %d, reg_start_addr = 0x%X, phy_addr = 0x%X\n",
				i, new_entry, reg_start_addr, phy_addr);

		mmu_table->mmu_table[(reg_start_addr >> 2) + 1] = phy_addr;
		par->read_phy_addr[comp][i] = phy_addr;

		reg_start_addr += 4;
	}

	return 0;
}

int vc_reset_page_table_flag(struct addr_remap_s *par, int only_st)
{
	int comp, j;

	lite_mmu_dbg_reg("vc_reset_page_table_flag only_st = %d\n", only_st);
	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		for (j = 0; j < par->num_vir_page_in_fbs[comp]; j++) {
			if (only_st) {
				if (!par->page_table[comp][j].is_lt_ref)
					par->page_table[comp][j].flag = AR_MAX_FB_NUM;
			} else {
				par->page_table[comp][j].flag = AR_MAX_FB_NUM;
				par->page_table[comp][j].is_lt_ref = 0;
			}
		}
	}
	return 0;
}

int vc_config_page_table(struct addr_remap_s *par, lite_mmu_reg *mmu_table,
	struct enc_ref_info *ref_info)
{
	int comp;
	int ret = 0;
	int val = 0;

	// Enable vc addr remap, reg VC_FAB_MMU_CTRL
	val |= (par->mmu_enable & 0x3);
	val |= ((par->mode & 0x1) << 2);
	val |= ((par->page_size_sel & 0x3) << 4);

	lite_mmu_dbg_reg("ref_idx = %d, rec_idx %d\n", ref_info->ref_idx, ref_info->rec_idx);
	mmu_table->fab_cfg = (val << 16);
	mmu_table->size = par->fb_num * (par->num_frame_page[AR_COMP_LUMA]
		+ par->num_frame_page[AR_COMP_CHROMA]) + 1;
	mmu_table->mmu_table[0] = mmu_table->fab_cfg;
	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		ret = vc_find_write_entry(par, comp, ref_info);
		if (ret < 0) {
			vc_err("vc_find_write_entry, comp = %d\n", comp);
			return -1;
		}
		ret = vc_cfg_page_table_entry(par, comp, mmu_table, ref_info);
	}
	return ret;
}

static int vc_pksip_copy_entry(struct addr_remap_s *par, int comp, struct enc_ref_info *ref_info)
{
	int i, j;

	for (j = 0; j < par->num_vir_page_in_fbs[comp]; j++) {
		if (par->page_table[comp][j].flag != ref_info->ref_idx) {
			par->page_table[comp][j].flag = par->fb_num;
				par->page_table[comp][j].is_lt_ref = 0;
		}
	}

	if (ref_info->ref_idx >= 0 && ref_info->ref_idx != ref_info->rec_idx) {
		for (i = 0; i < par->num_frame_page[comp]; i++) {
			int new_entry = par->fb_page_index[ref_info->ref_idx][comp][i];
			
			par->fb_page_index[ref_info->rec_idx][comp][i] = new_entry;
			par->page_table[comp][new_entry].flag = ref_info->rec_idx;
			par->page_table[comp][new_entry].is_lt_ref = ref_info->is_lt;
		}
	}
	
	return 0;
}

int vc_pskip_update_page_table(struct addr_remap_s *par, lite_mmu_reg *mmu_table,
	struct enc_ref_info *ref_info)
{
	int comp;
	int ret = 0;

	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		ret = vc_pksip_copy_entry(par, comp, ref_info);
	}
	return ret;
}

void vc_print_page_table(struct addr_remap_s *par)
{

	int comp, i, val, addr;
	int fb;

	lite_mmu_dbg_reg("page_table -------------------------------------\n");
	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		lite_mmu_dbg_reg("page_table[%d]\n", comp);
		lite_mmu_dbg_reg("num_phy_page_in_fbs = %d\n", par->num_phy_page_in_fbs[comp]);

		for (i = 0; i < par->num_vir_page_in_fbs[comp]; i++) {
			struct page_entry_s *p_entry = &par->page_table[comp][i];

			lite_mmu_dbg_reg("[%d] phy_addr = 0x%X, flag = 0x%X\n", i, p_entry->phy_addr, p_entry->flag);
		}
	}

	lite_mmu_dbg_reg("addr remap registers --------------------------\n");
	addr = 0;
	for (fb = 0; fb < 2; fb++) {
		lite_mmu_dbg_reg("fb = %d\n", fb);
		for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
			lite_mmu_dbg_reg("comp = %d\n", comp);
			for (i = 0; i < par->num_frame_page[comp]; i++) {
				val = vc_lite_mmu_read_reg(REG_REMAP, addr);
				lite_mmu_dbg_reg("addr = 0x%X, val = 0x%X\n", addr, val);
				addr += 4;
			}
		}
	}
}
