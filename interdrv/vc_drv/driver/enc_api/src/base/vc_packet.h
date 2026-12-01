/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_PACKET_H__
#define __VC_PACKET_H__
#include "osal_types.h"
#include "vc_buffer.h"
#include "vc_ring_buf.h"

#define MAX_HDR_CNT 3
struct vc_hdr_pack_s {
	uint64_t u64_phy_addr;
	int offset;
	int len;
	int nal_type;
	uint64_t u64_pts;
};
struct vc_packet_s {
	void *data;
	void *pos;
	size_t size;
	size_t length;
	size_t hdr_size;

	int64_t pts;
	int64_t dts;

	unsigned int flag;
	unsigned int layer_id;
	int nal_type;
	union {
		struct vc_buffer_s buffer;
		struct ring_buf_s  rbuffer;
	};
	unsigned int is_ring;
	unsigned int enc_hw_time;
	struct vc_hdr_pack_s *hdr_pack;
	unsigned int hdr_cnt;
};
struct vc_packet_s *vc_pack_alloc(void);
void vc_pack_free(struct vc_packet_s *pkt);
#endif /*__VC_PACKET_H__*/
