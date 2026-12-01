/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_LOG_H__
#define __VC_LOG_H__
#include "osal.h"

extern unsigned int vc_debug;

#if CONFIG_LOG
#define vc_printk(fmt, args...)				\
	do {							\
		osal_printk_auto("%s:%d: " fmt,		\
			 __func__, __LINE__, ##args);		\
	} while (0)
#else
#define vc_printk(fmt, args...) do {} while (0)
#endif

#define _vc_dbg(debug, flag, fmt, args...)    \
	do {                                      \
		if (debug & flag)                     \
			vc_printk("%s:%d: " fmt, __func__, __LINE__, ##args);  \
	} while (0)

#define vc_dbg(flag, fmt, ...) _vc_dbg(vc_debug, flag, fmt, ## __VA_ARGS__)
#define vc_err(fmt, ...)  vc_printk("%d: " fmt, __LINE__, ## __VA_ARGS__)

#define vc_log(fmt, ...)  vc_printk("%d: " fmt, __LINE__, ## __VA_ARGS__)

#define vc_log_f(fmt, ...)  vc_printk("%s:%d: " fmt, __func__, __LINE__, ## __VA_ARGS__)

#define vc_err_f(fmt, args...)  vc_printk("%s:%d: " fmt, __func__, __LINE__, ##args)

#define _vc_dbg_f(debug, flag, fmt, ...) \
	do {                                 \
		if (debug & flag)            \
			vc_printk("%s:%d: " fmt, __func__, __LINE__, ## __VA_ARGS__); \
	} while (0)
#define vc_dbg_f(flag, fmt, ...) _vc_dbg_f(vc_debug, flag, fmt, ## __VA_ARGS__)

#define VC_STRINGS(x)      VC_TO_STRING(x)
#define VC_TO_STRING(x)    #x

#define vc_assert(cond)								   \
	do {                                               \
		if (!(cond)) {                                 \
			vc_err("Assertion %s failed at %s:%d\n",   \
			VC_STRINGS(cond), __func__, __LINE__); \
		}                                              \
	} while (0)

#endif /*__VC_LOG_H__*/
