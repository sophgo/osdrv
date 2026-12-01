/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef VPU_COMMON_H__
#define VPU_COMMON_H__

#include "vpu_debug.h"
#include "vpu_manager.h"
#include "vc_clk_bundle.h"
#include "osal.h"

#define MHZ			(1000 * 1000)
#ifndef UL
#define UL (unsigned long)
#endif
#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x)        (sizeof(x) / sizeof((x)[0]))
#endif
#ifndef BITS_PER_LONG
#define BITS_PER_LONG 64
#endif
#ifndef BIT
#define BIT(x)		(1U << (x))
#endif
#ifndef BIT_MASK
#define BIT_MASK(nr)        (UL(1) << ((nr) % BITS_PER_LONG))
#endif
#ifndef BIT_WORD
#define BIT_WORD(nr)		((nr) / BITS_PER_LONG)
#endif

#define VPU_MAX_MSG_NUM			(16)  /* Max messages per request */
#define VPU_MAX_TASK_CAPACITY		(16)  /* Max task capacity */
#define VPU_FLAGS_MULTI_MSG		(0x00000001)  /* Multiple messages flag */
#define VPU_FLAGS_LAST_MSG		(0x00000002)  /* Last message flag */
#define MAX_TASK_CNT		(2)           /* Max concurrent tasks */

/**
 * VPU_DRIVER_TYPE - Driver types
 * @VPU_DRIVER_NULL: Invalid driver
 * @VPU_DRIVER_VEPU: Video encoder driver
 * @VPU_DRIVER_JPU: JPEG encoder driver
 * @VPU_DRIVER_BUTT: Invalid (terminator)
 */
enum VPU_DRIVER_TYPE {
	VPU_DRIVER_NULL = 0,
	VPU_DRIVER_VEPU,
	VPU_DRIVER_JPU,
	VPU_DRIVER_BUTT,
};

struct vpu_job;
struct vpu_instance;
struct vpu_jobqueue;


struct vpu_job_msgs {
	u32 flags;
	u32 req_cnt;
	struct vpu_request reqs[VPU_MAX_MSG_NUM];
	u32 set_cnt;
	u32 poll_cnt;
};

struct vpu_hw_info {
	u32 reg_num;          /* Number of registers */
	int reg_id;           /* Hardware register ID */
	u32 hw_id;            /* Hardware ID */
	u32 reg_start;        /* Start register offset */
	u32 reg_end;          /* End register offset */
	int reg_en;           /* Enable register */
};

struct vpu_clk_info {
	struct clk *clk;

	/* Clock rates */
	u32 normal_rate_hz;    /* Normal rate from device tree */
	u32 used_rate_hz;      /* Currently used rate */
};

struct vpu_dev_var {
	enum VPU_DEVICE_TYPE device_type;

	struct vpu_hw_info *hw_info;      /* Hardware information */
	struct vpu_hw_ops *hw_ops;        /* Hardware operations */
	struct vpu_dev_ops *dev_ops;      /* Device operations */
};

struct sbm_dev {
	int s_sbm_irq;                    /* SBM interrupt number */
	int s_sbm_interrupt_flag;         /* Interrupt flag */
	int s_sbm_exit_flag;              /* Exit flag */
	int s_sbm_reset;                  /* Reset flag */
	int s_sbm_poll_flag;              /* One-shot kick for a newly queued producer */
	u32 s_sbm_interrupt_status;       /* Latched raw SBM IRQ bits */
	osal_spinlock s_sbm_lock;         /* Protects SBM flags and status */
	osal_wait s_sbm_interrupt_wait_q; /* Interrupt wait queue */
	void *sbm_reg_base;               /* SBM register base */
	void *mmu_reg_base;               /* MMU register base */
};

struct vpu_dev {
	//struct device *dev;
	const struct vpu_dev_var *var;
	struct vpu_hw_ops *hw_ops;
	struct vpu_dev_ops *dev_ops;
	struct sbm_dev  sbm_ctx;
	osal_clk *vpu_clk;
	osal_clk *vpu_apb_clk;
	/* Role-based clock bundle (bus/core/apb); chip glue fills the roles.
	 * vpu_clk/vpu_apb_clk remain as legacy aliases for code that only
	 * needs the main/apb pair - the bundle is authoritative. */
	struct vc_clk_bundle clk_bundle;

	osal_task  *work_job;
	osal_wait  work_wait;
	osal_wait  work_finish_wait;
	osal_mutex   work_mutex;
	u32 worker_stop;
	u32 worker_state;
	osal_task  *isr_job;
	osal_wait  isr_wait;
	osal_mutex   isr_mutex;
	u32 isr_stop;
	/* Max job queue length */
	u32 job_capacity;

	int irq;
	bool coda_poll_mode;
	bool irq_registered;
	bool sbm_irq_registered;
	u32 irq_status;
	u32 irq_vec;
	u32 overflow_status;
	u32 overflow_flag;

	void *reg_base;

	osal_atomic reset_request;
	osal_atomic instance_index;
	osal_atomic job_count;
	osal_atomic job_index;
	osal_atomic power_enabled;
	struct vpu_job *cur_job;
	/* Spinlock for device operations */
	osal_spinlock dev_spin_lock;

	struct osal_list_head queue_link;
	struct vpu_jobqueue *queue;
	struct vpu_manager *manager;
	osal_wait suspend_wait;
	u32 jobqueue_node; //device index for vpu_jobqueue
};

struct stream_overflow_s {
	u8 *stream;
	u64 phy_addr;
	u32 size;
	int capacity;
};

struct vpu_instance {
	enum VPU_CLIENT_TYPE client_type;
	u32 index;
	/* Instance-associated device manager */
	struct vpu_manager *manager;
	struct vpu_dev *vpu;

	/* Mutex for instance job pending list */
	osal_mutex pending_lock;
	/* Job pending list for this instance */
	struct osal_list_head pending_list;

	//pid_t pid;
	osal_atomic job_count;
	osal_atomic release_request;

	/* Link to manager's instance list */
	struct osal_list_head manager_link;
	/* Link for attached/detached instances */
	struct osal_list_head instance_link;
	/* Private data for user */
	void *priv;
	/* Job array */
	void *job[MAX_TASK_CNT];

	u32 chn_id;

	/* Instance callback handlers */
	int (*process_job)(struct vpu_instance *instance,
			    struct vpu_job_msgs *msgs);

	int (*wait_result)(struct vpu_instance *instance,
			   struct vpu_job_msgs *msgs);

	void (*deinit)(struct vpu_instance *instance);

	void (*callback)(u32 chn_id);
};

/* Job states during processing */
enum vpu_job_state {
	TASK_STATE_PENDING	= 0,  /* Waiting in queue */
	TASK_STATE_RUNNING	= 1,  /* Running on hardware */
	TASK_STATE_START	= 2,  /* Started */
	TASK_STATE_HANDLE	= 3,  /* Handling */
	TASK_STATE_IRQ		= 4,  /* Interrupt received */
	TASK_STATE_FINISH	= 5,  /* Hardware complete */
	TASK_STATE_TIMEOUT	= 6,  /* Operation timeout */
	TASK_STATE_DONE		= 7,  /* Fully done */
	TASK_STATE_PREPARE	= 8,  /* Preparing */
	TASK_STATE_ABORT	= 9,  /* Aborting */
	TASK_STATE_ABORT_READY	= 10, /* Ready to abort */
	TASK_STATE_PROC_DONE	= 11, /* Processing done */
};

enum vpu_state {
	VPU_STATE_IDLE,
	VPU_STATE_RUNNING,
};


/* Job context structure */
struct vpu_job {
	/* Owning instance */
	struct vpu_instance *instance;

	/* Link to pending list in instance */
	struct osal_list_head pending_link;
	/* Link to done list in instance */
	struct osal_list_head done_link;
	/* Link to queue list */
	struct osal_list_head queue_link;

	/* Job state */
	unsigned long state;
	osal_atomic abort_request;
	/* Job start timestamp */
	osal_timeval start;
	/* Hardware information for this job */
	struct vpu_hw_info *hw_info;
	u32 job_index;
	u32 *reg;
	/* Completion wait event */
	osal_wait wait;
	u32 irq_done;
	u32 timeout_skip;
};

struct vpu_jobqueue {
	/* kworker for attached jobqueue */
	//struct kthread_worker worker;
	/* job for work queue */
	//struct job_struct *kworker_job;

	struct osal_list_head queue_link;

	/* Mutex for instance attach/detach */
	osal_mutex instance_lock;
	/* Attached instances list */
	struct osal_list_head instance_attach;
	/* Detached instances list */
	struct osal_list_head instance_detach;
	u32 detach_count;

	/* Mutex for pending list */
	osal_mutex pending_lock;
	struct osal_list_head pending_list;
	/* Spinlock for running list */
	osal_spinlock running_lock;
	struct osal_list_head running_list;

	/* Pointer to VPU manager */
	struct vpu_manager *manager;
	/* Mutex for device list */
	osal_mutex dev_lock;
	struct osal_list_head dev_list;

	osal_atomic reset_request;
	/* Max job capacity for device */
	u32 job_capacity;

};

struct vpu_manager {
	unsigned long hw_support;
	struct vpu_dev *sub_devices[VPU_DEVICE_BUTT];
	u32 jobqueue_cnt;
	struct vpu_jobqueue *job_queues[VPU_DEVICE_BUTT];

	/* Mutex for instance list */
	osal_mutex instance_lock;
	struct osal_list_head instance_list;
	u32 instance_count;

	/*
	 * Clock domain model (see vc_clk_bundle.h): every vpu_dev carries a
	 * role-based bundle; shared clocks (clk_axi_video_codec and, on this
	 * chip, clk_vc_src0) are listed in BOTH the venc and jpu bundles, and
	 * the CCF enable count aggregates them.  The manager keeps no
	 * refcount and no PM snapshot of its own - PM force-gates each
	 * bundle that is on (vpu_pm_gate_domain) and restores it on resume.
	 */
	bool domain_gated;
};

/*
 * struct vpu_hw_ops - Hardware operations
 * @init: Initialize hardware when driver probes
 * @exit: Clean up hardware when driver removes
 * @clk_on: Enable clocks
 * @clk_off: Disable clocks
 * @get_freq: Get required frequency for job
 * @set_freq: Set frequency to hardware
 * @reset: Reset hardware on error
 */
struct vpu_hw_ops {
	int (*init)(struct vpu_dev *vpu);
	int (*exit)(struct vpu_dev *vpu);
	int (*clk_on)(struct vpu_dev *vpu);
	int (*clk_off)(struct vpu_dev *vpu);
	int (*get_freq)(struct vpu_dev *vpu,
			struct vpu_job *vpu_job);
	int (*set_freq)(struct vpu_dev *vpu,
			struct vpu_job *vpu_job);
	int (*reset)(struct vpu_dev *vpu);
};

/*
 * struct vpu_dev_ops - Device operations for job processing
 * @process_job: Submit job to hardware
 * @wait_result: Poll and wait for job completion
 * @deinit: Cleanup instance
 * @alloc_job: Allocate and setup job structure
 * @prepare: Check hardware status before running
 * @run: Start encoding/decoding run
 * @irq: Top-half interrupt handler
 * @isr: Bottom-half interrupt handler
 * @finish: Read results from hardware after completion
 * @result: Return job results to userspace
 * @free_job: Release job resources
 * @init_instance: Extra initialization on instance creation
 * @free_instance: Extra cleanup on instance destruction
 * @dump_dev: Debug information dump for device
 * @sbm_irq: SBM interrupt handler
 * @get_share_buf: Get shared buffer address
 */
struct vpu_dev_ops {
	int (*process_job)(struct vpu_instance *instance,
			    struct vpu_job_msgs *msgs);
	int (*wait_result)(struct vpu_instance *instance,
			   struct vpu_job_msgs *msgs);
	void (*deinit)(struct vpu_instance *instance);
	void *(*alloc_job)(struct vpu_instance *instance,
			    struct vpu_job_msgs *msgs);
	void *(*prepare)(struct vpu_dev *vpu, struct vpu_job *job);
	int (*run)(struct vpu_dev *vpu, struct vpu_job *job);
	int (*irq)(struct vpu_dev *vpu);
	int (*isr)(struct vpu_dev *vpu);
	int (*finish)(struct vpu_dev *vpu, struct vpu_job *job);
	int (*result)(struct vpu_dev *vpu, struct vpu_job *job,
		      struct vpu_job_msgs *msgs);
	int (*free_job)(struct vpu_instance *instance,
			 struct vpu_job *job);
	int (*init_instance)(struct vpu_instance *instance);
	int (*free_instance)(struct vpu_instance *instance);
	int (*dump_dev)(struct vpu_dev *vpu);
	int (*sbm_irq)(struct vpu_dev *vpu);
	u64 (*get_share_buf)(struct vpu_dev *vpu);
};

struct vpu_jobqueue *vpu_jobqueue_init(void);

int vpu_job_init(struct vpu_instance *instance,
		  struct vpu_job *job);

int vpu_job_finish(struct vpu_instance *instance,
		    struct vpu_job *job);

int vpu_job_finalize(struct vpu_instance *instance,
		      struct vpu_job *job);

void vpu_free_job(struct vpu_job *job);

int vpu_instance_deinit(struct vpu_instance *instance);

int vpu_dev_probe(struct vpu_dev *vpu, struct vpu_manager *manager);
int vpu_dev_remove(struct vpu_dev *vpu);
void vpu_dev_shutdown(struct vpu_manager *manager);
int vpu_dev_register_manager(struct vpu_dev *vpu, struct vpu_manager *manager);

int vpu_power_on(struct vpu_dev *vpu);
int vpu_power_off(struct vpu_dev *vpu);
int vpu_dev_reset(struct vpu_dev *vpu);

int vpu_dev_handle_irq(int irq, void *param);
int vpu_dev_isr_sched(int irq, void *param);

int vpu_time_record(struct vpu_job *job);
int vpu_time_diff(struct vpu_job *job, char *step);

int vpu_get_clk_info(struct vpu_dev *vpu,
		     struct vpu_clk_info *clk_info,
		     const char *name);

int vpu_clk_set_rate(struct vpu_clk_info *clk_info);
int vpu_remove_driver(struct vpu_manager *manager, int i);
void vc_start_smb(int is_jpg);
int venc_sbm_irq(struct vpu_dev *vpu);
#ifndef __KERNEL__
static inline void set_bit(int nr, volatile unsigned long *addr)
{
	unsigned long mask = BIT_MASK(nr);
	unsigned long *p = ((unsigned long *)addr) + BIT_WORD(nr);

	*p  |= mask;
}

static inline void clear_bit(int nr, volatile unsigned long *addr)
{
	unsigned long mask = BIT_MASK(nr);
	unsigned long *p = ((unsigned long *)addr) + BIT_WORD(nr);

	*p &= ~mask;
}


static inline void change_bit(int nr, volatile unsigned long *addr)
{
	unsigned long mask = BIT_MASK(nr);
	unsigned long *p = ((unsigned long *)addr) + BIT_WORD(nr);

	*p ^= mask;
}


static inline int test_and_set_bit(int nr, volatile unsigned long *addr)
{
	unsigned long mask = BIT_MASK(nr);
	unsigned long *p = ((unsigned long *)addr) + BIT_WORD(nr);
	unsigned long old = *p;

	*p = old | mask;
	return (old & mask) != 0;
}

static inline int test_bit(int nr, const volatile unsigned long *addr)
{
	return 1UL & (addr[BIT_WORD(nr)] >> (nr & (BITS_PER_LONG-1)));
}

#ifndef BITS_PER_LONG
#define BITS_PER_LONG 64
#endif

#ifndef OPTIMIZER_HIDE_VAR
/* Make the optimizer believe the variable can be manipulated arbitrarily. */
#define OPTIMIZER_HIDE_VAR(var)                                         \
        __asm__ ("" : "=r" (var) : "0" (var))
#endif

static inline unsigned long __ffs(unsigned long word)
{
	int num = 0;

#if BITS_PER_LONG == 64
	if ((word & 0xffffffff) == 0) {
		num += 32;
		word >>= 32;
	}
#endif
	if ((word & 0xffff) == 0) {
		num += 16;
		word >>= 16;
	}
	if ((word & 0xff) == 0) {
		num += 8;
		word >>= 8;
	}
	if ((word & 0xf) == 0) {
		num += 4;
		word >>= 4;
	}
	if ((word & 0x3) == 0) {
		num += 2;
		word >>= 2;
	}
	if ((word & 0x1) == 0)
		num += 1;
	return num;
}


#define BITMAP_FIRST_WORD_MASK(start) (~0UL << ((start) & (BITS_PER_LONG - 1)))
#define __round_mask(x, y) ((__typeof__(x))((y)-1))
#define round_down(x, y) ((x) & ~__round_mask(x, y))

static inline unsigned long _find_next_bit(const unsigned long *addr1,
		const unsigned long *addr2, unsigned long nbits,
		unsigned long start, unsigned long invert)
{
	unsigned long tmp, mask;

	if (start >= nbits)
		return nbits;

	tmp = addr1[start / BITS_PER_LONG];
	if (addr2)
		tmp &= addr2[start / BITS_PER_LONG];
	tmp ^= invert;

	/* Handle 1st word. */
	mask = BITMAP_FIRST_WORD_MASK(start);

	tmp &= mask;

	start = round_down(start, BITS_PER_LONG);

	while (!tmp) {
		start += BITS_PER_LONG;
		if (start >= nbits)
			return nbits;

		tmp = addr1[start / BITS_PER_LONG];
		if (addr2)
			tmp &= addr2[start / BITS_PER_LONG];
		tmp ^= invert;
	}

	return osal_min(start + __ffs(tmp), nbits);
}
static inline unsigned long find_next_zero_bit(const unsigned long *addr, unsigned long size,
				 unsigned long offset)
{
	return _find_next_bit(addr, NULL, size, offset, ~0UL);
}

static inline unsigned long find_next_bit(const unsigned long *addr, unsigned long size,
			    unsigned long offset)
{
	return _find_next_bit(addr, NULL, size, offset, 0UL);
}

#ifndef find_first_bit
#define find_first_bit(addr, size) find_next_bit((addr), (size), 0)
#endif
#endif

#ifndef array_index_mask_nospec
static inline unsigned long array_index_mask_nospec(unsigned long index,
                                                    unsigned long size)
{
	/*
		* Always calculate and emit the mask even if the compiler
		* thinks the mask is not needed. The compiler does not take
		* into account the value of @index under speculation.
		*/
	OPTIMIZER_HIDE_VAR(index);
	return ~(long)(index | (size - 1UL - index)) >> (BITS_PER_LONG - 1);
}
#endif

/*
 * array_index_nospec - sanitize an array index after a bounds check
 *
 * For a code sequence like:
 *
 *     if (index < size) {
 *         index = array_index_nospec(index, size);
 *         val = array[index];
 *     }
 *
 * ...if the CPU speculates past the bounds check then
 * array_index_nospec() will clamp the index within the range of [0,
 * size).
 */
#ifndef array_index_nospec
#define array_index_nospec(index, size)                                 \
({                                                                      \
	typeof(index) _i = (index);                                     \
	typeof(size) _s = (size);                                       \
	unsigned long _mask = array_index_mask_nospec(_i, _s);          \
	(typeof(_i)) (_i & _mask);                                      \
})
#endif

extern int reg_write_relaxed(u32 val, u32 *reg);
extern int reg_read_relaxed(u32 *reg);
extern int reg_write(u32 val, u32 *reg);
extern int reg_read(u32 *reg);
extern void flush_reg(void);
static inline int vpu_write(struct vpu_dev *vpu, u32 reg, u32 val)
{
	int idx = reg / sizeof(u32);

	vpu_debug(DEBUG_SET_REG,
		"write reg[%03d]: %04x: 0x%08x\n", idx, reg, val);
	reg_write(val, vpu->reg_base + reg);

	return 0;
}

static inline int vpu_write_relaxed(struct vpu_dev *vpu, u32 reg, u32 val)
{
	int idx = reg / sizeof(u32);

	vpu_debug(DEBUG_SET_REG,
		"reg[%03d]:%04x: 0x%08x\n", idx, reg, val);

	reg_write_relaxed(val, vpu->reg_base + reg);

	return 0;
}

static inline u32 vpu_read(struct vpu_dev *vpu, u32 reg)
{
	u32 val = 0;
	int idx = reg / sizeof(u32);

	val = reg_read(vpu->reg_base + reg);
	vpu_debug(DEBUG_GET_REG,
		"read reg[%03d]: %04x: 0x%08x\n", idx, reg, val);

	return val;
}

static inline u32 vpu_read_relaxed(struct vpu_dev *vpu, u32 reg)
{
	u32 val = 0;
	int idx = reg / sizeof(u32);
	val = reg_read_relaxed(vpu->reg_base + reg);
	vpu_debug(DEBUG_GET_REG,
		"read reg[%03d] %04x: 0x%08x\n", idx, reg, val);

	return val;
}

static inline struct vpu_dev *
vpu_get_job_used_device(const struct vpu_job *job,
			 const struct vpu_instance *instance)
{
	return instance->vpu;
}

extern struct vpu_manager *g_manager;
int venc_remove(struct vpu_dev *vpu_debug_enter);
struct vpu_dev *venc_probe(struct dev_info *vepu_io, struct vpu_manager *manager);
struct vpu_dev *jpu_probe(struct dev_info *jpu_io, struct vpu_manager *manager);
int jpu_remove(struct vpu_dev *vpu);
void sbm_dump_reg(struct vpu_dev *vpu);
int sbm_irq_handler(int irq, void *param);
int sbm_wait_interrupt(int timeout);
int sbm_wait_interrupt_event(int timeout, u32 mask, u32 *status);
void poll_wake_sbm_waitting(void);
u8 *os_phys_to_virt_and_flush(u64 start_addr, u32 len);
int vpu_save_overflow_stream(struct stream_overflow_s *rs, u32 len, u64 start_addr);
void vpu_dev_suspend(struct vpu_manager *manager);
int vpu_dev_suspend_strict(struct vpu_manager *manager);
/* PM domain gate over the per-device bundles (see struct vpu_manager). */
int vpu_pm_gate_domain(struct vpu_manager *manager);
int vpu_pm_ungate_domain(struct vpu_manager *manager);
#endif
