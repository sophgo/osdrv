/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H2645_DPB__H__
#define __H2645_DPB__H__
#include "h2645_type.h"
#include "vc_err.h"
#include "vc_rc_cfg.h"

enum FrmBufStatus {
	AVAIL       = 0,
	ENCODED     = 1,
	REFERENCED  = 2,
};

struct frm_buf_s {
	enum FrmBufStatus use_flag;
	union enc_frm_status_s status;
	int seq_idx;
	int poc;
	int slot_index;
	int gop_idx;
	int is_long_term;
	int used_by_cur;
	int is_ref;
	int frm_num;
	int lt_idx;
	int check_lt_msb;
};

struct dpb_buf_mgr_s {
	unsigned int max_frm_num;
	struct frm_buf_s *frm_bufs;
	struct PicRefInfo  list_pic[MAX_FRAME_BUFFER];
	int list_pic_size;
	int dpb_size;
};

enum vc_ret_e dpb_buf_mgr_init(struct dpb_buf_mgr_s *mgr, int max_frm_num);
void dpb_buf_mgr_deinit(struct dpb_buf_mgr_s *mgr);
enum vc_ret_e dbp_buf_mgr_reset_frm(struct frm_buf_s *frm_buf);
enum vc_ret_e dbp_buf_mgr_release(struct dpb_buf_mgr_s *mgr, int poc);
enum vc_ret_e dpb_mgr_get_max_frm_num(struct dpb_buf_mgr_s *mgr);
struct frm_buf_s *dpb_mgr_get(struct dpb_buf_mgr_s *mgr, int frm_cnt, int poc);
enum vc_ret_e dpb_mgr_find_index_by_poc(struct dpb_buf_mgr_s *mgr, int poc);
enum vc_ret_e dpb_mgr_find_frm_cnt_by_poc(struct dpb_buf_mgr_s *mgr, int poc);
void get_new_pic_buffer(struct dpb_buf_mgr_s *mgr,
	struct PicRefInfo **slice_list_pic, int frm_cnt, int poc);
#endif /*__H2645_DPB__H__*/
