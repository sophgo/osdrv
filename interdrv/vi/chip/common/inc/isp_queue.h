#ifndef __ISP_QUEUE_H__
#define __ISP_QUEUE_H__

#include "osal_list.h"
#include "vi_ip_types.h"   /* sop_isp_raw/sop_isp_fe_chn_num/vi_rect/_ai_cfg (shared, was vi_ip_comm.h) */

enum isp_buf_status {
	INTERNAL_BUFFER,
	EXTERNAL_BUFFER,
};

enum isp_buf_source {
	PRE_FE,
	PRE_AI_ISP,
};

struct isp_buffer {
	struct osal_list_head	list;
	u8			is_ext;
	u8			pipe;
	enum sop_isp_raw	raw_num;
	enum sop_isp_fe_chn_num chn_num;
	enum isp_buf_source	source;
	struct vi_rect		crop;
	struct _ai_cfg		ai_cfg;
	u64			vb_blk;
	u64			addr;
	u32			size;
	u32			byr_size;
	u32			frm_num;
	u32			ir_idx;
	osal_timeval		tv;
};

struct isp_queue {
	struct osal_list_head	rdy_queue;
	osal_spinlock		lock;
	u32			num_rdy;
	enum sop_isp_raw	raw_num;
	u8			depth;
};

void isp_buf_init(struct isp_queue *q);
void isp_buf_destroy(struct isp_queue *q);
struct isp_buffer *isp_buf_next(struct isp_queue *q);
struct isp_buffer *isp_buf_last(struct isp_queue *q);
void isp_buf_queue(struct isp_queue *q, struct isp_buffer *b);
struct isp_buffer *isp_buf_remove(struct isp_queue *q);
int isp_buf_empty(struct isp_queue *q);
int isp_buf_overflow(struct isp_queue *q);

#endif /* __ISP_QUEUE_H__ */