#ifndef __VI_ISP_BUF_CTRL_H__
#define __VI_ISP_BUF_CTRL_H__

#ifdef __cplusplus
	extern "C" {
#endif

#include "isp_queue.h"

struct vi2_plane {
	__u64 addr;
};

/*outer buffer */
struct vi2_buffer {
	__u32 index;
	__u32 length;
	struct vi2_plane planes[3];
	__u32 reserved;
};

struct sop_isp_buf {
	struct vi2_buffer buf;
	struct osal_list_head list;
};

struct isp_buf_q {
	struct osal_list_head	list;
	u8			num;
	osal_spinlock		lock;
};

void sop_isp_rdy_buf_queue(struct isp_buf_q *qbuf_q, struct sop_isp_buf *b);
struct sop_isp_buf *sop_isp_rdy_buf_next(struct isp_buf_q *qbuf_q);
int sop_isp_rdy_buf_empty(struct isp_buf_q *qbuf_q);
void sop_isp_rdy_buf_remove(struct isp_buf_q *qbuf_q);

#ifdef __cplusplus
}
#endif

#endif //__VI_ISP_BUF_CTRL_H__

