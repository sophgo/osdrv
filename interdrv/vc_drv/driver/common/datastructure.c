// SPDX-License-Identifier: GPL-2.0+
 /* COPYRIGHT (C) 2020   CHIPS&MEDIA INC. ALL RIGHTS RESERVED
  *
  * author:
  *
  *
  */

#include "datastructure.h"
#include "osal.h"

struct queue_s *queue_create(uint32_t item_cnt,
					uint32_t item_size)
{
	struct queue_s *queue = NULL;
	uint32_t size  = item_cnt*item_size;

	queue = osal_vmalloc(sizeof(struct queue_s));
	if (queue == NULL)
		return NULL;

	queue->size   = item_cnt;
	queue->item_size = item_size;
	queue->count  = 0;
	queue->front  = 0;
	queue->rear   = 0;
	queue->buffer = osal_vmalloc(size);
	queue->lock = NULL;

	return queue;
}

struct queue_s *queue_create_with_lock(uint32_t item_cnt,
							uint32_t item_size)
{
	struct queue_s *queue = NULL;
	uint32_t size  = item_cnt * item_size;

	queue = osal_vmalloc(sizeof(struct queue_s));
	if (queue == NULL)
		return NULL;

	queue->size   = item_cnt;
	queue->item_size = item_size;
	queue->count  = 0;
	queue->front  = 0;
	queue->rear   = 0;
	queue->buffer = osal_vmalloc(size);
	queue->lock = osal_vzalloc(sizeof(osal_mutex));
	osal_mutex_init(queue->lock);

	return queue;
}

void queue_destroy(struct queue_s *queue)
{
	if (queue == NULL)
		return;

	if (queue->buffer)
		osal_vfree(queue->buffer);

	if (queue->lock) {
		osal_mutex_destroy(queue->lock);
		osal_vfree(queue->lock);
	}

	osal_vfree(queue);
}

int queue_enqueue(struct queue_s *queue, void *data)
{
	uint8_t *ptr;
	uint32_t      offset;

	if (queue == NULL)
		return 0;

	/* Queue is full */
	if (queue->count == queue->size)
		return -1;

	if (queue->lock)
		osal_mutex_lock(queue->lock);

	offset = queue->rear * queue->item_size;
	ptr = &queue->buffer[offset];
	osal_memcpy(ptr, data, queue->item_size);
	queue->rear++;
	queue->rear %= queue->size;
	queue->count++;

	if (queue->lock)
		osal_mutex_unlock(queue->lock);

	return 1;
}

void *queue_dequeue(struct queue_s *queue)
{
	void *data;
	uint32_t offset;

	if (queue == NULL)
		return NULL;

	/* Queue is empty */
	if (queue->count == 0)
		return NULL;

	if (queue->lock)
		osal_mutex_lock(queue->lock);

	offset = queue->front * queue->item_size;
	data   = (void *)&queue->buffer[offset];
	queue->front++;
	queue->front %= queue->size;
	queue->count--;

	if (queue->lock)
		osal_mutex_unlock(queue->lock);

	return data;
}

void queue_flush(struct queue_s *queue)
{
	if (queue == NULL)
		return;

	if (queue->lock)
		osal_mutex_lock(queue->lock);

	queue->count = 0;
	queue->front = 0;
	queue->rear  = 0;

	if (queue->lock)
		osal_mutex_unlock(queue->lock);
}

void *queue_peek(struct queue_s *queue)
{
	uint32_t      offset;
	void *temp;

	if (queue == NULL)
		return NULL;

	/* Queue is empty */
	if (queue->count == 0)
		return NULL;

	if (queue->lock)
		osal_mutex_lock(queue->lock);

	offset = queue->front * queue->item_size;
	temp = (void *)&queue->buffer[offset];

	if (queue->lock)
		osal_mutex_unlock(queue->lock);

	return  temp;
}

uint32_t queue_get_cnt(struct queue_s *queue)
{
	uint32_t      cnt;

	if (queue == NULL)
		return 0;

	if (queue->lock)
		osal_mutex_lock(queue->lock);

	cnt = queue->count;

	if (queue->lock)
		osal_mutex_unlock(queue->lock);

	return cnt;
}

struct queue_s *queue_copy(struct queue_s *dstQ, struct queue_s *srcQ)
{
	struct queue_s *queue = NULL;
	uint32_t bufferSize;

	if (dstQ == NULL) {
		queue = osal_vmalloc(sizeof(struct queue_s));
		if (queue == NULL)
			return NULL;
		osal_memset((void *)queue, 0x00, sizeof(struct queue_s));
	} else {
		queue = dstQ;
	}

	bufferSize      = srcQ->size * srcQ->item_size;
	queue->size     = srcQ->size;
	queue->item_size = srcQ->item_size;
	queue->count    = srcQ->count;
	queue->front    = srcQ->front;
	queue->rear     = srcQ->rear;

	if (queue->buffer)
		osal_vfree(queue->buffer);

	queue->buffer = osal_vmalloc(bufferSize);
	osal_memcpy(queue->buffer, srcQ->buffer, bufferSize);

	return queue;
}

