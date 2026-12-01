/* SPDX-License-Identifier: GPL-2.0+ */
/* COPYRIGHT (C) 2020   CHIPS&MEDIA INC. ALL RIGHTS RESERVED
 *
 * author:
 *
 *
 */

#ifndef __DATA_STRUCTURE_H__
#define __DATA_STRUCTURE_H__

#include "osal_types.h"
#include "osal.h"
#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */
/************************************************************************/
/* Queue                                                                */
/************************************************************************/
struct queue_data_s {
	void *data;
};

struct queue_s {
	uint8_t       *buffer;
	uint32_t      size;
	uint32_t      item_size;
	uint32_t      count;
	uint32_t      front;
	uint32_t      rear;
	osal_mutex  *lock;
};

struct queue_s *queue_create(uint32_t item_cnt, uint32_t item_size);
struct queue_s *queue_create_with_lock(uint32_t item_cnt, uint32_t item_size);
void queue_destroy(struct queue_s *queue);
/**
 * \brief       Enqueue with deep copy
 */
int queue_enqueue(struct queue_s *queue, void *data);
/**
 * \brief       Caller has responsibility for releasing the returned data
 */
void *queue_dequeue(struct queue_s *queue);
void queue_flush(struct queue_s *queue);
void *queue_peek(struct queue_s *queue);
uint32_t queue_get_cnt(struct queue_s *queue);
/**
 * \brief       @dstQ is NULL, it allocates Queue structure and then copy from @srcQ.
 */
struct queue_s *queue_copy(struct queue_s *dstQ, struct queue_s *srcQ);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __DATA_STRUCTURE_H__ */


