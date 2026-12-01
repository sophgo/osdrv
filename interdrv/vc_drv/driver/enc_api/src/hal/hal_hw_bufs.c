// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "vc_log.h"
#include "hal_hw_bufs.h"
#include "vc_common.h"

#define CMDQ_BUF_SIZE (10 * 1024)

struct sub_tile_meta_st {
	unsigned int address;
	unsigned char *cu_sz_arry;
};

struct tile_meta_st {
	struct sub_tile_meta_st *sub_tile_arry;
};
struct meta_st {
	int pic_width;
	int pic_height;
	int width;
	int height;
	int tile_w;
	int tile_h;
	int tile_sub_w;
	int tile_sub_h;
	int tile_cnt_x;
	int tile_cnt_y;
	int tile_sub_cnt_x;
	int tile_sub_cnt_y;
	int cu_w;
	int cu_h;
	int sub_tile_size;
	int tile_size;
	int meta_size;
	struct tile_meta_st *tile_arry;
	int frm_cnt;
	unsigned int total_compress_size;
	unsigned int offset;
};

static int calc_vbc_meta_pitch(int pic_width, int pic_height,
	int shift, int *size, int is_avc)
{
	struct meta_st vbc_meta[2];
	int ChType;
	int pitch;

	for (ChType = 0; ChType <= 1; ChType++) {
		struct meta_st *pvbc_meta = &vbc_meta[ChType];

		pvbc_meta->pic_width = (pic_width + 31) / 32 * 32;
		if (is_avc) {
			pvbc_meta->pic_height = ChType == 0 ? VC_ALIGN(pic_height, 16) :
				VC_ALIGN(pic_height, 16) / 2;
			if (ChType == 0) {
				pvbc_meta->tile_w = 64;
				pvbc_meta->tile_h = 16;
				pvbc_meta->tile_sub_w = 32;
				pvbc_meta->tile_sub_h = 16;
			} else {
				pvbc_meta->tile_w = 64;
				pvbc_meta->tile_h = 8;
				pvbc_meta->tile_sub_w = 32;
				pvbc_meta->tile_sub_h = 8;
			}
		} else {
			pvbc_meta->pic_height = ChType == 0 ? pic_height : pic_height / 2;
			if (ChType == 0) {
				pvbc_meta->tile_w = 64;
				pvbc_meta->tile_h = 64;
				pvbc_meta->tile_sub_w = 32;
				pvbc_meta->tile_sub_h = 32;
			} else {
				pvbc_meta->tile_w = 64;
				pvbc_meta->tile_h = 32;
				pvbc_meta->tile_sub_w = 32;
				pvbc_meta->tile_sub_h = 16;
			}
		}
		pvbc_meta->cu_w = 16;
		pvbc_meta->cu_h = 4;
		pvbc_meta->width = VC_ALIGN(pic_width, pvbc_meta->tile_w);
		if (is_avc)
			pvbc_meta->height = VC_ALIGN(ChType == 0 ? pic_height :
				pic_height / 2, pvbc_meta->tile_h);
		else
			pvbc_meta->height = VC_ALIGN(ChType == 0 ? pic_height :
				pic_height / 2, pvbc_meta->tile_h / 4);

		pvbc_meta->tile_cnt_x =
			VC_ALIGN(pvbc_meta->width, pvbc_meta->tile_w) /  pvbc_meta->tile_w;
		pvbc_meta->tile_cnt_y =
			VC_ALIGN(pvbc_meta->height + shift, pvbc_meta->tile_h) / pvbc_meta->tile_h;
		pvbc_meta->tile_sub_cnt_x = pvbc_meta->tile_w / pvbc_meta->tile_sub_w;
		pvbc_meta->tile_sub_cnt_y = pvbc_meta->tile_h / pvbc_meta->tile_sub_h;
		if (is_avc) {
			pvbc_meta->sub_tile_size = 6 * (pvbc_meta->tile_sub_w / pvbc_meta->cu_w) *
				(pvbc_meta->tile_sub_h / pvbc_meta->cu_h);
			pvbc_meta->tile_size = VC_ALIGN(32 + pvbc_meta->sub_tile_size *
				pvbc_meta->tile_sub_cnt_x * pvbc_meta->tile_sub_cnt_y, 8) / 8;
		} else {
			pvbc_meta->sub_tile_size = 32 +
					6 * (pvbc_meta->tile_sub_w / pvbc_meta->cu_w) *
					(pvbc_meta->tile_sub_h / pvbc_meta->cu_h);
			pvbc_meta->tile_size = VC_ALIGN(pvbc_meta->sub_tile_size *
				pvbc_meta->tile_sub_cnt_x * pvbc_meta->tile_sub_cnt_y, 8) / 8;
		}
		pvbc_meta->meta_size = pvbc_meta->tile_size *
			pvbc_meta->tile_cnt_x * pvbc_meta->tile_cnt_y;
	}
	pitch = VC_ALIGN((vbc_meta[0].tile_size + vbc_meta[1].tile_size) *
			vbc_meta[0].tile_cnt_x, 256);
	*size = pitch * vbc_meta[0].tile_cnt_y;
	return pitch;
}
static int hwbufs_init_page_table(struct addr_remap_s *par, int comp, uint32_t start_addr, uint32_t dpb_size)
{

	uint32_t curr_addr = start_addr;
	int ret = 0;
	int32_t i, j;

	lite_mmu_dbg_reg("page_table[%d]\n", comp);
	lite_mmu_dbg_reg("num_phy_page_in_fbs = %d\n", par->num_phy_page_in_fbs[comp]);

	for (i = 0; i < par->num_vir_page_in_fbs[comp]; i++) {
		struct page_entry_s *p_entry = &par->page_table[comp][i];

		p_entry->phy_addr = curr_addr;
		p_entry->flag = dpb_size;
		lite_mmu_dbg_reg("[%d] phy_addr = 0x%X, flag = 0x%X\n", i, p_entry->phy_addr, p_entry->flag);
		curr_addr += par->page_size;
	}

	if (dpb_size > AR_MAX_FB_NUM) {
		vc_err("page_table[%d]\n", comp);
		return -1;
	}

	for (i = 0; i < dpb_size; i++) {
		for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
			for (j = 0; j < par->num_frame_page[comp]; j++) {
				par->fb_page_index[i][comp][j] = j;
			}
		}
	}

	return ret;
}

static int hwbufs_init_addr_remap_fb(struct addr_remap_s *par, struct hw_bufs_mgr_s *buf_mgr)
{
	uint32_t val;
	int i;

	// Setup recon frame YUV virtual address
	val = 1 << (AR_MMU_ENABLE_OFFSET - par->mmu_enable);

	for (i = 0; i < buf_mgr->max_dpb_num; i++) {
		struct vc_buffer_s *luma_fb = (struct vc_buffer_s *)&buf_mgr->frm[AR_COMP_LUMA].buf[i];
		struct vc_buffer_s *chrome_fb = (struct vc_buffer_s *)&buf_mgr->frm[AR_COMP_CHROMA].buf[i];

		luma_fb->phy_addr = val;
		val += (par->num_frame_page[AR_COMP_LUMA] << par->page_size_in_bit);

		chrome_fb->phy_addr = val;
		val += (par->num_frame_page[AR_COMP_CHROMA] << par->page_size_in_bit);
	}

	return 0;
}

static int hwbufs_init_addr_remap(struct hw_bufs_mgr_s *buf_mgr)
{
	int extra_size_in_page[2], comp_size[2], comp_size_in_page[2];
	int frame_buf_stride = 0, ret = 0;
	struct addr_remap_s *par = &buf_mgr->addr_remap;
	int comp;
	int vb_use_size = 0;
	int i = 0;

	frame_buf_stride = buf_mgr->frm[0].pitch;
	for (i = 0; i < 4; i++) {
		int page_size_in_bit = i + AR_PAGE_SIZE_OFFSET;
		int frame_size  = 0;
		int page_entry_need = 0;

		frame_size = ROUND_UP_N_BIT(buf_mgr->frm[0].size, page_size_in_bit);
		frame_size += ROUND_UP_N_BIT(buf_mgr->frm[1].size, page_size_in_bit);
		frame_size *= buf_mgr->max_dpb_num;
		page_entry_need = frame_size >> page_size_in_bit;
		if (page_entry_need <= AR_MAX_NUM_PAGE_TABLE_ENTRY) {
			par->page_size_sel = i;
			break;
		}
	}

	par->mode = AR_MODE_OFFSET;//cviVcodecGetEnv("ARMode");
	par->num_extra_line = AR_DEFAULT_EXTRA_LINE;//cviVcodecGetEnv("ARExtraLine");
	par->mmu_enable = AR_MMU_BIT30;
	par->page_size_in_bit = par->page_size_sel + AR_PAGE_SIZE_OFFSET;
	par->page_size = 1 << par->page_size_in_bit;
	par->fb_num = buf_mgr->max_dpb_num;
	osal_memset(par->read_phy_addr, 0, sizeof(par->read_phy_addr));

	lite_mmu_dbg_reg("mode = %d, page_size = 0x%X, num_extra_line = %d\n",
			par->mode, par->page_size, par->num_extra_line);


	comp_size[AR_COMP_LUMA] = buf_mgr->frm[0].size;
	comp_size[AR_COMP_CHROMA] = buf_mgr->frm[1].size;

	extra_size_in_page[AR_COMP_LUMA] =
		ROUND_UP_N_BIT(frame_buf_stride * par->num_extra_line, par->page_size_in_bit);
	extra_size_in_page[AR_COMP_CHROMA] =
		ROUND_UP_N_BIT(extra_size_in_page[AR_COMP_LUMA] >> 1, par->page_size_in_bit);

	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		struct vc_buffer_s *p_vb_rec_fb = &buf_mgr->ref_rec[comp].buf;

		lite_mmu_dbg_reg("comp = %d\n", comp);

		comp_size_in_page[comp] = ROUND_UP_N_BIT(comp_size[comp], par->page_size_in_bit);
		par->num_frame_page[comp] = comp_size_in_page[comp] >> par->page_size_in_bit;

		if (buf_mgr->max_dpb_num > 2) /*used for longterm refrence*/
			comp_size_in_page[comp] += comp_size_in_page[comp];

		comp_size_in_page[comp] += extra_size_in_page[comp];

		par->num_vir_page_in_fbs[comp] = comp_size_in_page[comp] >> par->page_size_in_bit;

		if (par->mode == AR_MODE_ORIG)
			comp_size_in_page[comp] += par->page_size;

		p_vb_rec_fb->size = comp_size_in_page[comp];

		par->num_phy_page_in_fbs[comp] = comp_size_in_page[comp] >> par->page_size_in_bit;

		if (!buf_mgr->pool) {
			ret = vc_buffer_alloc(NULL, p_vb_rec_fb, p_vb_rec_fb->size, "rec_ref_shared");
			if (ret)
				return ret;
		} else {
			struct vb_venc_buf_cfg_s *p_vb_buf = (struct vb_venc_buf_cfg_s *)buf_mgr->pool;

			if ((p_vb_buf->vb_set_frm_buf_size - vb_use_size) > p_vb_rec_fb->size) {
				p_vb_rec_fb->phy_addr = p_vb_buf->vb_mode_addr[0] + vb_use_size;
				vb_use_size += p_vb_rec_fb->size;
				vb_use_size = VC_ALIGN(vb_use_size, 1024);
				p_vb_rec_fb->need_free = 0;
			} else {
				return VC_ERR_PERM;
			}
		}

		lite_mmu_dbg_reg("comp_size = 0x%X, comp_size_in_page = 0x%X, extra_size_in_page = 0x%X\n",
				comp_size[comp], comp_size_in_page[comp], extra_size_in_page[comp]);
		lite_mmu_dbg_reg("num_phy_page_in_fbs = 0x%X, num_vir_page_in_fbs = 0x%X\n",
				par->num_phy_page_in_fbs[comp], par->num_vir_page_in_fbs[comp]);
	}


	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		struct vc_buffer_s *p_vb_rec_fb = (struct vc_buffer_s *)&buf_mgr->ref_rec[comp].buf;
		uint32_t   phy_addr;

		if (par->mode == AR_MODE_ORIG) {
			phy_addr = ROUND_UP_N_BIT(p_vb_rec_fb->phy_addr, par->page_size_in_bit);
		} else {
			phy_addr = p_vb_rec_fb->phy_addr;
		}

		//CVI_VC_AR("fbRecon[%d], bufY = 0x%llX, bufCb = 0x%llX, bufCr = 0x%llX\n",
		//		comp, pfb->bufY, pfb->bufCb, pfb->bufCr);
		vc_log("vbReconFrameBuf[%d], phys_addr = 0x%X\n",
				comp, (uint32_t) p_vb_rec_fb->phy_addr);

		ret = hwbufs_init_page_table(par, comp, phy_addr, buf_mgr->max_dpb_num);
		if (ret != 0) {
			vc_err("hwbufs_init_page_table\n");
			return ret;
		}
	}
	hwbufs_init_addr_remap_fb(par, buf_mgr);
	return ret;
}

enum vc_ret_e hw_bufs_mgr_init(struct hw_bufs_mgr_s *buf_mgr, struct hw_bufs_cfg_s *cfg)
{
	/*setup buf size*/
	enum vc_ret_e ret = VC_OK;
	int height_in_ctu64;
	int height_in_16;
	int i = 0, j = 0;

	buf_mgr->max_dpb_num = cfg->max_dpb_num;
	buf_mgr->pool = cfg->pool;
	buf_mgr->rec_ref_shared = cfg->is_rec_ref_shared;

	if (cfg->is_avc) {
		//Col MV, col buf size is 128 byte per MB.
		buf_mgr->mv.pitch = ((cfg->width + 511) / 512) * 128;
		buf_mgr->mv.size = buf_mgr->mv.pitch * ((cfg->height + 15) / 16);
	} else {
		//Col MV, col buf size is 96 byte per CTB, and align to TWO CTBs.
		buf_mgr->mv.pitch = ((cfg->width + 127) / 128) * 96 * 2;
		buf_mgr->mv.size = buf_mgr->mv.pitch * ((cfg->height + 63) / 64);
	}
	buf_mgr->mv.mem_align = 1024;
	buf_mgr->frm[0].pitch = VC_ALIGN(cfg->width, 64);
	buf_mgr->frm[0].size = buf_mgr->frm[0].pitch * VC_ALIGN(cfg->height, 64);
	buf_mgr->frm[0].mem_align = 1024;
	//Chroma
	buf_mgr->frm[1].pitch = VC_ALIGN(cfg->width, 64);
	buf_mgr->frm[1].size = buf_mgr->frm[1].pitch * VC_ALIGN(cfg->height / 2, 64);
	buf_mgr->frm[1].mem_align = 1024;

	if (cfg->vbc_en) {
		buf_mgr->vbc_meta.pitch = calc_vbc_meta_pitch(cfg->width, cfg->width, 4,
							(int *)&buf_mgr->vbc_meta.size, cfg->is_avc);
		buf_mgr->vbc_meta.mem_align = 1024;
	}

	for (i = 0; i < cfg->max_dpb_num; i++) {
		//Luma
		if (vc_buffer_alloc(NULL, &buf_mgr->mv.buf[i],
			buf_mgr->mv.size, "mv buf")) {
			vc_err_f("mv alloc fail\n");
			return VC_ERR_MALLOC;
		}

		if (!buf_mgr->rec_ref_shared) {
			if (!buf_mgr->pool) {
				for (j = 0; j < 2; j++) {
					if (vc_buffer_alloc(NULL, &buf_mgr->frm[j].buf[i],
						buf_mgr->frm[j].size, "luma buf")) {
						vc_err_f("luma alloc fail\n");
						return VC_ERR_MALLOC;
					}
				}
			} else {
				struct vb_venc_buf_cfg_s *p_vb_buf = (struct vb_venc_buf_cfg_s *)buf_mgr->pool;
				int vb_use_size = 0;

				if (p_vb_buf->vb_set_frm_buf_cnt < i) {
					vc_err("vb buf cnt is err\n");
					return VC_ERR_MALLOC;
				}
				for (j = 0; j < 2; j++) {
					if (p_vb_buf->vb_set_frm_buf_size - vb_use_size <
						buf_mgr->frm[j].size) {
						vc_err("vb buf size is no enough\n");
						return VC_ERR_MALLOC;
					}
					buf_mgr->frm[j].buf[i].phy_addr = p_vb_buf->vb_mode_addr[i] + vb_use_size;
					vb_use_size += buf_mgr->frm[j].size;
					vb_use_size = VC_ALIGN(vb_use_size, 1024);
					buf_mgr->frm[j].buf[i].need_free = 0;
				}
			}
		}
		//vbc meta
		if (cfg->vbc_en) {
			if (buf_mgr->vbc_meta.size > 0) {
				if (vc_buffer_alloc(NULL,
				&buf_mgr->vbc_meta.buf[i],
				buf_mgr->vbc_meta.size, "meta buf")) {
					vc_err_f("meta alloc fail\n");
					return VC_ERR_MALLOC;
				}
			}
		}
	}
	if (cfg->is_avc) {
		height_in_16 = VC_ALIGN(cfg->height, 16) / 16;
		buf_mgr->ai_dqp.pitch = VC_ALIGN(cfg->width, 1024) / 1024 * 128;        // 128 bytes align
		buf_mgr->ai_dqp.size = buf_mgr->ai_dqp.pitch * height_in_16;
		buf_mgr->ai_dqp.mem_align = 1024;
	} else {
		height_in_ctu64 = VC_ALIGN(cfg->height, 64) / 64;
		buf_mgr->ai_dqp.pitch = (VC_ALIGN(cfg->width, 256) / 256) * 128;
		buf_mgr->ai_dqp.size = buf_mgr->ai_dqp.pitch * height_in_ctu64;
		buf_mgr->ai_dqp.mem_align = 16384;
	}
	/*if (vc_buffer_alloc(cfg->pool, & buf_mgr->ai_dqp.buf,
		buf_mgr->ai_dqp.size, "ai dqp buf")) {
		vc_err_f("aidqp fail\n");
		return VC_ERR_MALLOC;
	}*/

	// ISP dram buffer
	buf_mgr->isp_dqp.pitch = (VC_ALIGN(cfg->width, 256) / 256) * 16;
	buf_mgr->isp_dqp.size = buf_mgr->isp_dqp.pitch * (cfg->height >> 2);
	buf_mgr->isp_dqp.mem_align = 16384;
   /*if (vc_buffer_alloc(cfg->pool, &buf_mgr->isp_dqp.buf,
		buf_mgr->isp_dqp.size, "isp dqp buf")) {
		vc_err_f("isp dqp fail\n");
		return VC_ERR_MALLOC;
	}*/

	buf_mgr->cmdq_ctx.cmdq_buf_size = CMDQ_BUF_SIZE;
	if (vc_buffer_alloc(NULL, &buf_mgr->cmdq_ctx.cmdq_buf,
		buf_mgr->cmdq_ctx.cmdq_buf_size, "cmdq buf")) {
		vc_err_f("cmqd que buf size alloc fail\n");
		return VC_ERR_MALLOC;
	}

	buf_mgr->cmdq_ctx.buf_ptr =  buf_mgr->cmdq_ctx.cmdq_buf.ptr;

	if (buf_mgr->rec_ref_shared)
		ret = hwbufs_init_addr_remap(buf_mgr);

	return ret;
}

void hw_bufs_mgr_deinit(struct hw_bufs_mgr_s *buf_mgr)
{
	int i = 0;

	for (i = 0; i < buf_mgr->max_dpb_num; i++) {
		vc_buffer_free(&buf_mgr->mv.buf[i]);
		vc_buffer_free(&buf_mgr->vbc_meta.buf[i]);
		if (!buf_mgr->rec_ref_shared) {
			vc_buffer_free(&buf_mgr->frm[0].buf[i]);
			vc_buffer_free(&buf_mgr->frm[1].buf[i]);
		}
	}
	if (buf_mgr->rec_ref_shared) {
		vc_buffer_free(&buf_mgr->ref_rec[0].buf);
		vc_buffer_free(&buf_mgr->ref_rec[1].buf);
	}
	vc_buffer_free(&buf_mgr->cmdq_ctx.cmdq_buf);
}

unsigned int  get_hw_pitch(struct hw_bufs_mgr_s *buf_mgr, char *name)
{
	if (!buf_mgr)
		return 0;

	if (!osal_strcmp(name, "mv"))
		return buf_mgr->mv.pitch;
	else if (!osal_strcmp(name, "luma_fb"))
		return buf_mgr->frm[0].pitch;
	else if (!osal_strcmp(name, "chroma_fb"))
		return buf_mgr->frm[1].pitch;
	else if (!osal_strcmp(name, "vbc_meta"))
		return buf_mgr->vbc_meta.pitch;
	else if (!osal_strcmp(name, "ai_dqp"))
		return buf_mgr->ai_dqp.pitch;
	else if (!osal_strcmp(name, "isp_dqp"))
		return buf_mgr->isp_dqp.pitch;
	else
		return 0;
}

uint64_t get_hw_base(struct hw_bufs_mgr_s *buf_mgr, char *name, int index)
{
	if (!buf_mgr)
		return 0;

	if (!osal_strcmp(name, "ai_dqp"))
		return buf_mgr->ai_dqp.buf.phy_addr;
	else if (!osal_strcmp(name, "isp_dqp"))
		return buf_mgr->ai_dqp.buf.phy_addr;
	else if (index >= 0 && index < (int)buf_mgr->max_dpb_num) {
		if (!osal_strcmp(name, "mv"))
			return buf_mgr->mv.buf[index].phy_addr;
		else if (!osal_strcmp(name, "luma_fb"))
			return buf_mgr->frm[0].buf[index].phy_addr;
		else if (!osal_strcmp(name, "chroma_fb"))
			return buf_mgr->frm[1].buf[index].phy_addr;
		else if (!osal_strcmp(name, "vbc_meta"))
			return buf_mgr->vbc_meta.buf[index].phy_addr;
		else
			return 0;
	}
	return 0;
}

unsigned int get_hw_size(struct hw_bufs_mgr_s *buf_mgr, char *name, int index)
{
	if (!buf_mgr)
		return 0;
	if (index >= 0 && index < (int)buf_mgr->max_dpb_num) {
		if (!osal_strcmp(name, "mv"))
			return buf_mgr->mv.size;
		else if (!osal_strcmp(name, "luma_fb"))
			return buf_mgr->frm[0].size;
		else if (!osal_strcmp(name, "chroma_fb"))
			return buf_mgr->frm[1].size;
		else
			return 0;
	}
	return 0;
}
