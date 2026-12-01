#ifndef __VI_COMMON_H__
#define __VI_COMMON_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "osal.h"   /* u32 etc. */

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif

#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define VI_ALIGN(x)	(((x) + 0xF) & ~0xF)		/* 16byte alignment */
#define VI_64_ALIGN(x)	(((x) + 0x3F) & ~0x3F)		/* 64byte alignment */
#define VI_256_ALIGN(x)	(((x) + 0xFF) & ~0xFF)		/* 256byte alignment */
#define VI_1K_ALIGN(x)	(((x) + 0x3FF) & ~0x3FF)	/* 1kbyte alignment */
#define VI_4K_ALIGN(x)	(((x) + 0xFFF) & ~0xFFF)	/* 4kbyte alignment */
#define ISP_ALIGN(x, y)	(((x) + ((y) - 1)) & ~((y) - 1))	/* any bytes alignment */
#define UPPER(x, y)	(((x) + ((1 << (y)) - 1)) >> (y))	/* alignment */
#define CEIL(x, y)	(((x) + ((1 << (y)))) >> (y))		/* alignment */

extern u32 vi_log_lv;
extern u32 patgen_vblanking;
extern u32 vi_post_wr_trace;
extern u32 vi_post_wr_in_post;
void __vi_wr_trace(unsigned long addr, u32 val, const char *blk,
		   const char *reg, const char *fld, const char *fn, int line);

enum vi_msg_pri {
	VI_ERR		= 1,
	VI_WARN		= 2,
	VI_NOTICE	= 3,
	VI_INFO		= 4,
	VI_DBG		= 5,
};

#if defined(__KERNEL__)
#include <linux/printk.h>

/* cv190x debug: trace register writes during the offline post window.
 * vi_post_wr_trace   - master enable (module_param, user-controlled)
 * vi_post_wr_in_post - window marker, set by isp_post_tasklet around
 *                      _post_hw_enque; ISP_WR_* macros print addr+val while set.
 * Defined in driver/vi_core.c (present for both cv190x/cv184x builds;
 * cv184x vi_reg.h macros do not reference these -> no-op there). */

#define vi_pr(level, fmt, arg...) \
	do { \
		if (level <= vi_log_lv) { \
			if (level == VI_ERR) \
				pr_err("%s:%d(): " fmt, __func__, __LINE__, ## arg); \
			else if (level == VI_WARN) \
				pr_warn("%s:%d(): " fmt, __func__, __LINE__, ## arg); \
			else if (level == VI_NOTICE) \
				pr_notice("%s:%d(): " fmt, __func__, __LINE__, ## arg); \
			else if (level == VI_INFO) \
				pr_info("%s:%d(): " fmt, __func__, __LINE__, ## arg); \
			else if (level == VI_DBG) \
				pr_info("%s:%d(): " fmt, __func__, __LINE__, ## arg); \
		} \
	} while (0)
#elif defined(CONFIG_KERNEL_RTT)
#include <rtthread.h>

#define vi_pr(level, fmt, ...) \
	do { \
		if (level <= vi_log_lv) { \
			rt_kprintf("[%u]%s:%d(): " fmt, \
				(unsigned int)rt_tick_get_millisecond(), \
				__func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#elif defined(CONFIG_KERNEL_RHINO)
#include <debug/dbg.h>
#include "dmesg.h"

/* Avoid drv/tick.h here: it pulls in the CSI device model and conflicts
 * with the VI driver's own struct csi2_dev. */
extern uint64_t csi_tick_get_us(void);

#if CONFIG_LOG
#if CONFIG_LOG_TO_DMESG
#define vi_pr(level, fmt, ...) \
	do { \
		if (level <= vi_log_lv) { \
			dmesg_printk("%s:%d(): " fmt, __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#else
#define vi_pr(level, fmt, ...) \
	do { \
		if (level <= vi_log_lv) { \
			aos_debug_printf("[%lu]%s:%d(): " fmt, csi_tick_get_us(), __func__, __LINE__, ##__VA_ARGS__); \
		} \
	} while (0)
#endif /* CONFIG_LOG_TO_DMESG */
#else
#define vi_pr(level, fmt, ...) do {} while (0)
#endif /* CONFIG_LOG */
#else
#define vi_pr(level, fmt, ...) do {} while (0)
#endif

#ifdef __cplusplus
}
#endif

#endif /* __VI_COMMON_H__ */
