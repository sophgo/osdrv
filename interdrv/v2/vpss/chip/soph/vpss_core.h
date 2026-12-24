#ifndef _VPSS_CORE_H_
#define _VPSS_CORE_H_

#include <linux/kernel.h>
#include <linux/interrupt.h>
#include <linux/version.h>
#include <linux/miscdevice.h>
#include <linux/semaphore.h>

#include "base_ctx.h"
#include <linux/defines.h>
#include <linux/vpss_uapi.h>

#include "scaler.h"

extern struct vpss_device *g_vpss_dev;

#include <vpss_cb.h>

#define DEVICE_FROM_DTS 1

#define VIP_MAX_PLANES 3

#define INTR_IMG_IN (1 << 0)
#define INTR_SC     (1 << 1)

#if 0
#define VIP_CLK_RATIO_MASK(CLK_NAME) VIP_SYS_REG_CK_COEF_##CLK_NAME##_MASK
#define VIP_CLK_RATIO_OFFSET(CLK_NAME) VIP_SYS_REG_CK_COEF_##CLK_NAME##_OFFSET
#define VIP_CLK_RATIO_CONFIG(CLK_NAME, RATIO) \
	vip_sys_reg_write_mask(VIP_SYS_REG_CK_COEF_##CLK_NAME, \
		VIP_CLK_RATIO_MASK(CLK_NAME), \
		RATIO << VIP_CLK_RATIO_OFFSET(CLK_NAME))
#endif

enum vip_state {
	VIP_IDLE,
	VIP_RUNNING,
	VIP_END,
	VIP_ONLINE,
};

struct vpss_core {
	enum vpss_dev vpss_type;
	unsigned int irq_num;
	atomic_t state;
	spinlock_t vpss_lock;
	struct clk *clk_src;
	struct clk *clk_apb;
	struct clk *clk_vpss;
	struct timespec64 ts_start;
	struct timespec64 ts_end;
	u16 fps;
	u32 hw_duration;
	u32 hw_duration_total;
	u32 duty_ratio;
	u32 duty_ratio_long;
	u8 intr_status;
	u8 tile_mode;
	u8 map_chn;
	u8 is_online;
	u32 checksum;
	u32 start_cnt;
	u32 int_cnt;
	u16 timeout_cnt;
#ifdef MEDIA_V3
	u32 sysc_cap_st_val;
	u32 sysc_cap_end_val;
	u32 sysc_cap_dur_val[1000];
#endif
	void *job;
};

struct vpss_device {
	struct miscdevice miscdev;
	spinlock_t lock;
	struct vpss_core vpss_cores[VPSS_MAX];
	struct semaphore g_vpss_core_sem;
	struct scaler *scaler;
	void *hal;
	void *bmdi;
	struct timer_list vpss_timer;
};

void vpss_hw_late_init(struct scaler *s);
irqreturn_t vpss_isr(int irq, void *data);
void vpss_dev_init(struct vpss_device *dev);
void vpss_dev_deinit(struct vpss_device *dev);

unsigned long vpss_dmabuf_fd_to_paddr(int dmabuf_fd);

#endif /* _VPSS_CORE_H_ */
