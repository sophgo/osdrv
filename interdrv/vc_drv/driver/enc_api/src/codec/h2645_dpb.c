// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "vc_cfg.h"
#include "h2645_dpb.h"
#include "vc_mem.h"
#include "vc_err.h"
#include "vc_log.h"

enum vc_ret_e dpb_buf_mgr_init(struct dpb_buf_mgr_s *mgr, int max_frm_num)
{
	int i;

	if (mgr == NULL)
		return VC_NOK;
	osal_memset(mgr, 0x0, sizeof(struct dpb_buf_mgr_s));

	mgr->max_frm_num = max_frm_num;
	mgr->dpb_size = max_frm_num;
	mgr->frm_bufs = vc_calloc(struct frm_buf_s, max_frm_num);
	if (!mgr->frm_bufs) {
		vc_err_f("malloc mgr->frm_bufs fail");
		return VC_ERR_MALLOC;
	}
	for (i = 0; i < max_frm_num; i++)
		dbp_buf_mgr_reset_frm(&mgr->frm_bufs[i]);
	return VC_OK;
}
void dpb_buf_mgr_deinit(struct dpb_buf_mgr_s *mgr)
{
	if (!mgr->frm_bufs)
		return;

	if (mgr->frm_bufs) {
		vc_free(mgr->frm_bufs);
		mgr->frm_bufs = NULL;
	}
}

enum vc_ret_e dbp_buf_mgr_reset_frm(struct frm_buf_s *frm_buf)
{
	frm_buf->use_flag = AVAIL;
	frm_buf->poc = -1;
	frm_buf->seq_idx = -1;
	frm_buf->gop_idx = -1;
	frm_buf->frm_num = -1;
	frm_buf->used_by_cur = 0;
	frm_buf->is_long_term = 0;
	frm_buf->status.val = 0;
	frm_buf->is_ref = 0;
	return -1;
}

enum vc_ret_e dbp_buf_mgr_release(struct dpb_buf_mgr_s *mgr, int poc)
{
	unsigned int i;

	for (i = 0; i < mgr->max_frm_num; i++) {
		if (mgr->frm_bufs[i].poc == poc) {
			dbp_buf_mgr_reset_frm(&mgr->frm_bufs[i]);
			return i;
		}
	}
	vc_err("[ERR]not find frmbuf(poc %d) to release\n", poc);
	return -1;
}

enum vc_ret_e dpb_mgr_get_max_frm_num(struct dpb_buf_mgr_s *mgr)
{
	return mgr->max_frm_num;
}

struct frm_buf_s *dpb_mgr_get(struct dpb_buf_mgr_s *mgr, int frm_cnt, int poc)
{
	unsigned int i;

	for (i = 0; i < mgr->max_frm_num; i++) {
		if (mgr->frm_bufs[i].use_flag == AVAIL) {
			mgr->frm_bufs[i].use_flag = ENCODED;
			mgr->frm_bufs[i].poc = poc;
			mgr->frm_bufs[i].frm_num = frm_cnt;
			mgr->frm_bufs[i].status.val = 0;
			mgr->frm_bufs[i].slot_index = i;
			return &mgr->frm_bufs[i];
		}
	}
	vc_err("[ERR]not find frmbuf(poc %d) to encode\n", poc);
	return NULL;
}

enum vc_ret_e dpb_mgr_find_index_by_poc(struct dpb_buf_mgr_s *mgr, int poc)
{
	unsigned int i;

	for (i = 0; i < mgr->max_frm_num; i++) {
		if (mgr->frm_bufs[i].use_flag == ENCODED && mgr->frm_bufs[i].poc == poc)
			return i;
	}
	vc_err("[ERR]not find frmbuf(poc %d)\n", poc);
	return VC_NOK;
}

enum vc_ret_e dpb_mgr_find_frm_cnt_by_poc(struct dpb_buf_mgr_s *mgr, int poc)
{
	unsigned int i;

	for (i = 0; i < mgr->max_frm_num; i++) {
		if (mgr->frm_bufs[i].use_flag == ENCODED && mgr->frm_bufs[i].poc == poc)
			return mgr->frm_bufs[i].frm_num;
	}
	vc_err("[ERR]not find frmbuf(poc %d)\n", poc);
	return VC_NOK;
}

static void erase_pic_list(struct PicRefInfo *list_pic, int n, int poc)
{
	int i, j;

	for (i = 0; i < n; i++) {
		if (list_pic[i].poc == poc) {
			for (j = i; j < (n - 1); j++)
				list_pic[j] = list_pic[j + 1];
			break;
		}
	}
}

static void sort_pic_list(struct PicRefInfo *list_pic, int n)
{
	int i, j;

	for (i = 0; i < n; ++i) {
		for (j = 0; j < i; ++j) {
			if (list_pic[j].poc > list_pic[i].poc) {
				struct PicRefInfo tmp_pic = list_pic[j];

				list_pic[j] = list_pic[i];
				list_pic[i] = tmp_pic;
			}
		}
	}
}

void get_new_pic_buffer(struct dpb_buf_mgr_s *mgr,
	struct PicRefInfo **slice_list_pic, int frm_cnt, int poc)
{
	struct PicRefInfo *list_pic = NULL;

	sort_pic_list(mgr->list_pic, mgr->list_pic_size);
	//release frame
	while (mgr->list_pic_size >= mgr->dpb_size) {
		int poc = mgr->list_pic[0].poc;

		dbp_buf_mgr_release(mgr, poc);
		erase_pic_list(mgr->list_pic, mgr->list_pic_size, poc);
		mgr->list_pic_size--;
	}

	list_pic = &mgr->list_pic[mgr->list_pic_size++];
	list_pic->poc = poc;
	if (!dpb_mgr_get(mgr, frm_cnt, poc))
		vc_err("get  currentfrm fail\n");
	*slice_list_pic = list_pic;
}
