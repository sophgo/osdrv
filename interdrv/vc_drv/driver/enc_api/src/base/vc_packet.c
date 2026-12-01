// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#define MODULE_TAG "vc_packet"
#include "vc_packet.h"

#include "vc_mem.h"

enum {
	PKT_EOS = 1,
	PKT_NEED_FREE = (1 << 1),
};

struct vc_packet_s *vc_pack_alloc(void)
{
	struct vc_packet_s *pkt = vc_calloc(struct vc_packet_s, 1);

	pkt->flag |= PKT_NEED_FREE;
	return pkt;
}

void vc_pack_free(struct vc_packet_s *pkt)
{
	if (pkt && (pkt->flag & PKT_NEED_FREE))
		vc_free(pkt);
}
