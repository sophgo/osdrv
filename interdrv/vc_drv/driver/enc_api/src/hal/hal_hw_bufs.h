/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __HAL_HW_BUFS_H__
#define __HAL_HW_BUFS_H__
#include "osal_types.h"
#include "vc_buffer.h"
#include "hal_lite_mmu.h"

#define MAX_FRAME_BUFFER 8
struct hw_buf_arry_s {
	struct vc_buffer_s buf[MAX_FRAME_BUFFER];
	unsigned int pitch;
	unsigned int mem_align;
	unsigned int size;
};

struct hw_buf_st_s {
	struct vc_buffer_s buf;
	unsigned int pitch;
	unsigned int mem_align;
	unsigned int size;
};

struct cmdq_s {
	uint32_t *buf_ptr;
	int32_t pos;
	struct vc_buffer_s cmdq_buf;
	int32_t cmdq_buf_size;
};

struct hw_bufs_mgr_s {
	unsigned int max_dpb_num;
	struct addr_remap_s addr_remap;
	struct hw_buf_arry_s mv;
	struct hw_buf_arry_s frm[2]; //luma, chroma, vbc_meta
	struct hw_buf_st_s ref_rec[2];
	struct hw_buf_arry_s vbc_meta;
	struct hw_buf_st_s ai_dqp;
	struct hw_buf_st_s isp_dqp;
	unsigned int rec_ref_shared;
	struct vb_buf_pool_s *pool;
	struct cmdq_s cmdq_ctx;
};

struct hw_bufs_cfg_s {
	unsigned int max_dpb_num;
	int width;
	int height;
	int is_avc;
	int vbc_en;
	int is_rec_ref_shared;
	struct vb_buf_pool_s *pool;
};

enum vc_ret_e hw_bufs_mgr_init(struct hw_bufs_mgr_s *buf_mgr, struct hw_bufs_cfg_s *cfg);
void hw_bufs_mgr_deinit(struct hw_bufs_mgr_s *buf_mgr);
unsigned int get_hw_pitch(struct hw_bufs_mgr_s *buf_mgr, char *name);
uint64_t get_hw_base(struct hw_bufs_mgr_s *buf_mgr, char *name, int index);
unsigned int get_hw_size(struct hw_bufs_mgr_s *buf_mgr, char *name, int index);
#endif /*__HAL_HWBUFS_H__*/
