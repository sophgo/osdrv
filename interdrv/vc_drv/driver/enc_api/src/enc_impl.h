/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef ENC_IMPL_H__
#define ENC_IMPL_H__

#include "vc_rc.h"
#include "enc_codec_api.h"
#include "enc_hal_api.h"
#include "vc_packet.h"
#include "vc_enc_ref_vdpb.h"
#include "datastructure.h"
#include "osal.h"
#include "vc_ring_buf.h"

union vc_enc_hdr_stat_s {
	unsigned int val;
	struct {
		unsigned int ready: 1;              /* Header is ready */
		unsigned int added_by_ctrl: 1;     /* Added by control */
		unsigned int added_by_mode: 1;     /* Added by mode change */
		unsigned int added_by_change: 1;   /* Added by configuration change */
	};
};

struct vc_enc_inst_s {
	enum CODEC_TYPE coding;
	struct enc_codec_ctx_s *enc_codec;      /* Codec context */
	struct vc_enc_hal_impl_s *enc_hal;      /* Hardware HAL context */
	struct vc_enc_set_cfg_s cfg;            /* Configuration */
	struct vc_enc_set_cfg_s impl_cfg;       /* Implementation configuration */
	struct vb_venc_buf_cfg_s vb_venc_buf;   /* Video buffer configuration */

	int64_t time_base;                      /* Time base */
	int64_t time_end;                       /* Time end */
	int64_t init_time;                      /* Initialization time */
	int send_frame_count;                   /* Frame count */
	int frame_force_drop;                   /* Force drop frame flag */
	int hal_info_updated;                   /* Hardware info updated flag */
	int chn_id;                             /* Channel ID */

	struct vc_rc_impl_s *rc_ctx;            /* Rate control context */
	struct enc_rc_task_s rc_task;           /* Rate control task */

	union vc_enc_hdr_stat_s hdr_status;     /* Header status */

	struct enc_one_pic_cfg_s *frame;        /* Frame configuration */
	struct vc_packet_s str_pkt;             /* Stream packet */
	struct stream_pack_s stream_pack;       /* Stream pack */
	struct enc_ref_vdpb_impl_s *refs;       /* Reference frames */

	/* Base task information */
	unsigned int task_idx;                  /* Task index */
	int64_t task_pts;                       /* Task PTS */

	unsigned int reset_flag;                /* Reset flag */

	struct vc_hdr_pack_s hdr_pack[MAX_HDR_CNT];  /* Header pack buffer */
	struct vc_packet_s   hdr_pkt;           /* Header packet */
	struct vc_packet_s   sei_pkt;           /* SEI packet */
	unsigned int    hdr_len;                /* Header length */
	void            *enc_task;              /* Encoder task */
	unsigned int    stream_buf_size;        /* Stream buffer size */
	unsigned int    start_flag;             /* Start flag */
	unsigned int    hw_run;                 /* Hardware running flag */
	unsigned int    enc_status;             /* Encoding status */
	unsigned int    qpmap_en;               /* QP map enable flag */
	unsigned int    rc_user_cfg_udp;        /* RC user configuration UDP */
	unsigned int    force_idr;              /* Force IDR frame */
	unsigned int    strm_end;               /* Stream end flag */
	unsigned int    ring_buf_en;            /* Ring buffer enable */
	unsigned int    svc_enable;             /* SVC enable flag */
	struct ring_buf_impl_s  ring_buf_impl;  /* Ring buffer implementation */
	struct vc_buffer_s   ring_hw_buf;       /* Ring buffer for hardware */
	struct queue_s    *stream_que;          /* Stream queue */
	struct queue_s    *pkt_queue;           /* Packet queue */
	struct queue_s    *internal_que;        /* Internal queue */
	unsigned int    pkt_que_depth;          /* Packet queue depth */
	unsigned int    cur_frm_overflow;       /* Current frame overflow */
	unsigned int    single_es_buf;          /* Single ES buffer */
	osal_atomic   es_buf_invalid;           /* ES buffer invalid flag */

	osal_mutex    venc_lock;                /* VENC lock */
	osal_wait     stream_wait;              /* Stream wait event */
	osal_mutex    stream_lock;              /* Stream lock */
	osal_wait     es_buf_wait;              /* ES buffer wait event */
	int64_t       continue_drop_cnt;        /* Continuous drop count */
	unsigned int  drop_yuv_cnt;             /* Drop yuv number */
	unsigned int  last_jpeg_bs_size;        /* Last JPEG bitstream size */
	int64_t       move_next_skip;           /* Move next skip count */
	unsigned int rate_frm_cnt;              /* Rate frame count */
	unsigned int save_bw_level;             /* Saved bandwidth level (H.264) */
	unsigned int isr_direct_cb;             /* ISR direct callback flag */
	unsigned int drop_pkt_cnt;              /* Drop encoded frame count after encode */
};

#ifdef __cplusplus
extern "C" {
#endif
enum vc_ret_e vc_enc_init(struct vc_enc_inst_s **enc_impl, struct init_enc_cfg_s *cfg);
enum vc_ret_e vc_enc_deinit(struct vc_enc_inst_s *enc_impl);
enum vc_ret_e vc_enc_start(struct vc_enc_inst_s *enc_impl);
enum vc_ret_e vc_enc_stop(struct vc_enc_inst_s *enc_impl);
enum vc_ret_e vc_enc_cmd(struct vc_enc_inst_s *enc_impl, enum enc_cmd_e cmd, void *param);
enum vc_ret_e vc_enc_oneframe(struct vc_enc_inst_s *enc_impl,
		struct enc_one_pic_cfg_s *frame, struct vc_packet_s *packet);
void vc_enc_release_pack(struct vc_enc_inst_s *enc_impl, uint64_t u64_phy_addr);
void vc_enc_set_isr_cb(struct vc_enc_inst_s *enc_impl, void *func, int chan_id);
enum vc_ret_e vc_enc_isr_process(struct vc_enc_inst_s *enc_impl);
#ifdef __cplusplus
}
#endif
#endif
