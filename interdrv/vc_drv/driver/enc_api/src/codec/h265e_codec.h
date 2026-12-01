/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H265E_CODEC__H__
#define __H265E_CODEC__H__
#include "vc_enc_cmd.h"
#include "h265e_ps.h"
#include "h265e_slice.h"
#include "vc_err.h"
#include "vc_log.h"
#include "vc_bitwrite.h"
#include "vc_rc_cfg.h"
#include "vc_packet.h"



#define H265E_DBG_FUNCTION          (0x00000001)
#define H265E_DBG_PS                (0x00000002)
#define H265E_DBG_DPB               (0x00000004)
#define H265E_DBG_DPB_REF           (0x00000008)

#define H265E_DBG_SLICE             (0x0000000c)
#define H265E_DBG_HEADER            (0x00000100)

#define H265E_HDR_BUF_SIZE           2048
#define H265E_SEI_BUF_SIZE           1024

extern unsigned int h265e_debug;

#define h265e_dbg(flag, fmt, ...)   _vc_dbg(h265e_debug, flag, fmt, ## __VA_ARGS__)
#define h265e_dbg_f(flag, fmt, ...) _vc_dbg_f(h265e_debug, flag, fmt, ## __VA_ARGS__)
#define h265e_dbg_func(fmt, ...)    h265e_dbg_f(H265E_DBG_FUNCTION, fmt, ## __VA_ARGS__)
#define h265e_dbg_ps(fmt, ...)      h265e_dbg(H265E_DBG_PS, fmt, ## __VA_ARGS__)
#define h265e_dbg_dpb(fmt, ...)     h265e_dbg(H265E_DBG_DPB, fmt, ## __VA_ARGS__)
#define h265e_dbg_slice(fmt, ...)   h265e_dbg(H265E_DBG_SLICE, fmt, ## __VA_ARGS__)

struct h265e_ctx_s {
	struct vc_enc_set_cfg_s       *cfg;

	struct h265e_vps_s            vps;
	struct h265e_sps_s            sps;
	struct h265e_pps_s            pps;
	struct h265e_slice_s          slice;
	struct h265e_dpb_s            dpb;
	unsigned char              *hdr_buf;
	unsigned int             hdr_size;
	unsigned int             hdr_offset;
	unsigned int             hdr_size_wo_startcode;
	unsigned int             hdr_buf_len;
	unsigned int             dpb_init_done;
};

#define H265E_WRITE_CODE(bs, val, length, name) { \
	h265e_dbg_ps("write bits name %s, count %d, val %d\n", name, length, val); \
	vc_writer_put_bits(bs, val, length); } \

#define H265E_WRITE_UVLC(bs, val, name) { \
	h265e_dbg_ps("write ue name %s, val %d\n", name,  val); \
	vc_writer_put_ue(bs, val); } \

#define H265E_WRITE_SVLC(bs, val, name) { \
	h265e_dbg_ps("write se name %s, val %d\n", name,  val); \
	vc_writer_put_se(bs, val); } \

#define H265E_WRITE_FLAG(bs, val, name)  { \
	h265e_dbg_ps("write one bit name %s, val %d\n", name, val); \
	vc_writer_put_bits(bs, val, 1); } \

enum vc_ret_e h265e_write_slice_header(struct h265e_ctx_s *ctx,
	struct h265e_slice_s *slice, struct vc_packet_s *pkt);
enum vc_ret_e h265e_slice_init(struct h265e_ctx_s *ctx, struct enc_rc_task_s *task);
void h265e_update_slice_list(struct h265e_slice_s *slice, struct dpb_buf_mgr_s *dpb);
void h265e_write_nal_type (struct vc_write_ctx_s *bs, enum NalUnitType nal_type);
enum vc_ret_e h265e_gen_ps_info(struct h265e_ctx_s *ctx, struct vc_hdr_pack_s *hdr);
unsigned int h265e_insert_sei(void *dst, unsigned char uuid[16], const void *payload,
			 int size, int pkt_size);

#endif /*__H265E_CODEC__H__*/

