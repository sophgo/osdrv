#ifndef __RGN_DEBUG_H__
#define __RGN_DEBUG_H__

#include "osal.h"

#ifdef __cplusplus
	extern "C" {
#endif

#define RGN_ERR        1   /* error conditions                     */
#define RGN_WARN       2   /* warning conditions                   */
#define RGN_NOTICE     3   /* normal but significant condition     */
#define RGN_INFO       4   /* informational                        */
#define RGN_DEBUG      5   /* debug-level messages                 */

extern unsigned int rgn_log_lv;

#if defined(__KERNEL__)
#if CONFIG_LOG
#define TRACE_RGN(level, fmt, ...) \
	do { \
		if (level <= rgn_log_lv) { \
			if (level == RGN_ERR) \
				pr_err("%s:(%d): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == RGN_WARN) \
				pr_warn("%s:(%d): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == RGN_NOTICE) \
				pr_notice("%s:(%d): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == RGN_INFO) \
				pr_info("%s:(%d): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == RGN_DEBUG) \
				pr_debug("%s:(%d): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#else
#define TRACE_RGN(level, fmt, ...) do {} while (0)
#endif /* CONFIG_LOG */

#elif defined(CONFIG_KERNEL_RHINO)
#include <debug/dbg.h>
#include <drv/tick.h>
#include "dmesg.h"

#if CONFIG_LOG
#if CONFIG_LOG_TO_DMESG
#define TRACE_RGN(level, fmt, ...) \
	do { \
		if (level <= rgn_log_lv) { \
			dmesg_printk("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#else
#define TRACE_RGN(level, fmt, ...) \
	do { \
		if (level <= rgn_log_lv) { \
			aos_debug_printf("[%lu]%s:%d(): " fmt, csi_tick_get_us(), __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#endif /* CONFIG_LOG_TO_DMESG */
#else
#define TRACE_RGN(level, fmt, ...) do {} while (0)
#endif /* CONFIG_LOG */

#elif defined(CONFIG_KERNEL_RTT)
#include <rtthread.h>

#if CONFIG_LOG
#define TRACE_RGN(level, fmt, ...) \
	do { \
		if (level <= rgn_log_lv) { \
			rt_kprintf("[%u]%s:%d(): " fmt, (unsigned int)rt_tick_get_millisecond(), __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#else
#define TRACE_RGN(level, fmt, ...) do {} while (0)
#endif /* CONFIG_LOG */

#else
#define TRACE_RGN(level, fmt, ...) do {} while (0)
#endif /* __KERNEL__ */

#ifdef __cplusplus
}
#endif

#endif /* __RGN_DEBUG_H__ */
