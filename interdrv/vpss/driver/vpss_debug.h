#ifndef _VPSS_DEBUG_H_
#define _VPSS_DEBUG_H_

#include "osal.h"

/* Debug levels are always visible so driver code referencing them (e.g.
 * vpss_log_lv = DBG_WARN) compiles whether or not logging (CONFIG_LOG) is on. */
#define DBG_ERR        1   /* error conditions                     */
#define DBG_WARN       2   /* warning conditions                   */
#define DBG_NOTICE     3   /* normal but significant condition     */
#define DBG_INFO       4   /* informational                        */
#define DBG_DEBUG      5   /* debug-level messages                 */

#ifdef CONFIG_LOG
extern u32 vpss_log_lv;

#if defined(__KERNEL__)
#include <linux/debugfs.h>
#define TRACE_VPSS(level, fmt, ...) \
	do { \
		if (level <= vpss_log_lv) { \
			if (level == DBG_ERR) \
				pr_err("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == DBG_WARN) \
				pr_warn("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == DBG_NOTICE) \
				pr_notice("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == DBG_INFO) \
				pr_info("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
			else if (level == DBG_DEBUG) \
				printk(KERN_DEBUG "%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)

#elif defined(CONFIG_KERNEL_RHINO)
#include <debug/dbg.h>
#include <drv/tick.h>
#include "dmesg.h"

#if CONFIG_LOG_TO_DMESG
#define TRACE_VPSS(level, fmt, ...) \
	do { \
		if (level <= vpss_log_lv) { \
			dmesg_printk("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#else
#define TRACE_VPSS(level, fmt, ...) \
	do { \
		if (level <= vpss_log_lv) { \
			aos_debug_printf("[%lu]%s:%d(): " fmt, csi_tick_get_us(), __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#endif /*End of CONFIG_LOG_TO_DMESG */

#elif defined(CONFIG_KERNEL_RTT)
#include <rtthread.h>

#define TRACE_VPSS(level, fmt, ...) \
	do { \
		if (level <= vpss_log_lv) { \
			rt_kprintf("[%u]%s:%d(): " fmt, (unsigned int)rt_tick_get_millisecond(), __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)

#else
#define TRACE_VPSS(level, fmt, ...) do {} while (0)
#endif /* __KERNEL__ */

#else
#define TRACE_VPSS(level, fmt, ...) do {} while (0)
#endif /*End of CONFIG_LOG */

#endif /* _VPSS_DEBUG_H_ */
