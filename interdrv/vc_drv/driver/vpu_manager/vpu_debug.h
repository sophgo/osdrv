/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VPU_DEBUG_H__
#define __VPU_DEBUG_H__
#include "osal_types.h"

#define DEBUG_FUNCTION              0x00000001
#define DEBUG_POWER                 0x00000002
#define DEBUG_CLOCK                 0x00000004
#define DEBUG_IRQ_STATUS            0x00000008
#define DEBUG_RUN                   0x00000010
#define DEBUG_REGISTER              0x00000020
#define DEBUG_TASK_INFO             0x00000040
#define DEBUG_TIMING                0x00000080
#define DEBUG_SET_REG               0x00000100
#define DEBUG_GET_REG               0x00000200
#define DEBUG_DUMP_ERR_REG          0x00000400
#define DEBUG_SESSION               0x00000800
#define DEBUG_DEVICE                0x00001000
#define DEBUG_RESET                 0x00002000
#define DEBUG_IRQ_CHECK             0x00004000
#define DEBUG_GET_STATUS            0x00008000
#define DEBUG_SHOW_PERF             0x00010000
#define DEBUG_DUMP_SBM_REG          0x00020000
#define DEBUG_RING_BUF              0x00040000
extern unsigned int vpu_dev_debug;

#define vpu_debug_unlikely(type)				\
		(vpu_dev_debug & (type))

#if CONFIG_LOG
#define vpu_printk(fmt, args...)				\
	do {							\
		osal_printk_auto("%s:%d: " fmt, \
			 __func__, __LINE__, ##args);		\
	} while (0)
#else
#define vpu_printk(fmt, args...) do {} while (0)
#endif

#define vpu_debug_func(type, fmt, args...)			\
	do {							\
		if (vpu_dev_debug & (type)) {		\
			vpu_printk("%s:%d: " fmt,			\
				 __func__, __LINE__, ##args);	\
		}						\
	} while (0)

#define vpu_debug(type, fmt, args...)				\
	do {							\
		if (vpu_dev_debug & (type)) {		\
			vpu_printk(fmt, ##args);			\
		}						\
	} while (0)

#define vpu_debug_enter()					\
	do {							\
		if (vpu_dev_debug & DEBUG_FUNCTION) {	\
			vpu_printk("%s:%d: enter\n",		\
				 __func__, __LINE__);		\
		}						\
	} while (0)

#define vpu_debug_leave()					\
	do {							\
		if (vpu_dev_debug & DEBUG_FUNCTION) {	\
			vpu_printk("%s:%d: leave\n",		\
				 __func__, __LINE__);		\
		}						\
	} while (0)

#define vpu_err(fmt, args...)					\
		vpu_printk("%s:%d: " fmt, __func__, __LINE__, ##args)

#define vpu_log(fmt, args...)					\
		vpu_printk("%s:%d: " fmt, __func__, __LINE__, ##args)

#define vpu_dbg_instance(fmt, args...)				\
	do {							\
		if (vpu_dev_debug & DEBUG_SESSION) {	\
			vpu_printk(fmt, ##args);			\
		}						\
	} while (0)

#endif /*__VPU_DEBUG_H__*/

