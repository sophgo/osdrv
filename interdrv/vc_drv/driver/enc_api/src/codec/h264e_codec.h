/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __H264E_CODEC__H__
#define __H264E_CODEC__H__
#include "osal_types.h"
#include "vc_enc_cmd.h"
#include "h264e_ps.h"
#include "h264e_slice.h"
#include "vc_err.h"
#include "vc_log.h"
#include "vc_bitwrite.h"
#include "vc_rc_cfg.h"
#include "h2645_dpb.h"
#include "vc_packet.h"
#include "h264e_dpb.h"

#define H264E_DBG_FUNCTION          (0x00000001)
#define H264E_DBG_PS                (0x00000002)
#define H264E_DBG_DPB               (0x00000004)
#define H264E_DBG_DPB_REF           (0x00000008)
#define H264E_DBG_SLICE             (0x00000010)
#define H264E_DBG_HEADER            (0x00000020)
#define H264E_DBG_SEI               (0x00000040)
#define H264E_DBG_LIST              (0x00000080)
#define H264E_DBG_MMCO              (0x00000100)

#define H264E_HDR_BUF_SIZE           2048
#define H264E_SEI_BUF_SIZE           1024

extern unsigned int h264e_debug;

#define h264e_dbg(flag, fmt, ...)   _vc_dbg(h264e_debug, flag, fmt, ## __VA_ARGS__)
#define h264e_dbg_f(flag, fmt, ...) _vc_dbg_f(h264e_debug, flag, fmt, ## __VA_ARGS__)
#define h264e_dbg_func(fmt, ...)    h264e_dbg_f(H264E_DBG_FUNCTION, fmt, ## __VA_ARGS__)
#define h264e_dbg_ps(fmt, ...)      h264e_dbg(H264E_DBG_PS, fmt, ## __VA_ARGS__)
#define h264e_dbg_dpb(fmt, ...)     h264e_dbg(H264E_DBG_DPB, fmt, ## __VA_ARGS__)
#define h264e_dbg_slice(fmt, ...)   h264e_dbg(H264E_DBG_SLICE, fmt, ## __VA_ARGS__)
#define h264e_dbg_sei(fmt, ...)     h264e_dbg(H264E_DBG_SEI, fmt, ## __VA_ARGS__)
#define h264e_dbg_list(fmt, ...)     h264e_dbg(H264E_DBG_LIST, fmt, ## __VA_ARGS__)
#define h264e_dbg_mmco(fmt, ...)     h264e_dbg(H264E_DBG_MMCO, fmt, ## __VA_ARGS__)

struct h264e_ctx_s {
	struct vc_enc_set_cfg_s       *cfg;

	/* H.264 high level syntax */
	struct h264e_sps_s            sps;
	struct h264e_pps_s            pps;
	struct h264e_slice_s             slice;
	struct h264e_dpb_s            dpb;

	struct h264e_reorder_info_s    reorder;
	struct h264e_marking_info_s    marking;

	unsigned char            *hdr_buf;
	unsigned int             hdr_size;
	unsigned int             hdr_size_wo_startcode;
	unsigned int             hdr_buf_len;
	unsigned int             dpb_init_done;
};

#define H264E_WRITE_CODE(bs, val, length, name) { \
	h264e_dbg_ps("write bits name %s, count %d, val %d\n", name, length, val); \
	vc_writer_put_bits(bs, val, length); } \

#define H264E_WRITE_UVLC(bs, val, name) { \
	h264e_dbg_ps("write ue name %s, val %d\n", name,  val); \
	vc_writer_put_ue(bs, val); } \

#define H264E_WRITE_SVLC(bs, val, name) { \
	h264e_dbg_ps("write se name %s, val %d\n", name,  val); \
	vc_writer_put_se(bs, val); } \

#define H264E_WRITE_FLAG(bs, val, name) { \
	h264e_dbg_ps("write one bit name %s, val %d\n", name, val); \
	vc_writer_put_bits(bs, val, 1); } \

enum vc_ret_e h264e_write_slice_header(struct h264e_ctx_s *ctx,
	struct h264e_slice_s *slice, struct vc_packet_s *pkt);
int32_t h264e_slice_write_pskip(struct h264e_ctx_s *ctx, struct h264e_slice_s *slice,
	 struct vc_packet_s *pkt);
enum vc_ret_e h264e_update_slice(struct h264e_ctx_s *ctx, struct enc_rc_task_s *task);
void h264e_write_nal_type(struct vc_write_ctx_s *bs, enum h264_nalu_type_e nal_type, int nal_reference_idc);
enum vc_ret_e h264e_gen_ps_info(struct h264e_ctx_s *ctx, struct vc_hdr_pack_s *hdr);
unsigned int h264e_insert_sei(void *dst, unsigned char uuid[16], const void *payload,
			 int type, int size, int pkt_size);

#endif /*__H264E_CODEC__H__*/
