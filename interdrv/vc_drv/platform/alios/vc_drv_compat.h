#ifndef __VC_DRV_COMPAT_H__
#define __VC_DRV_COMPAT_H__

/* AliOS compatibility shims for the vc_drv venc/vdec driver.
 *
 * The Phobos3 vc_drv sources were written for the Linux kernel and call
 * pr_info()/printk() directly, and the coda988 encoder adapter uses
 * struct mutex/ktime/module_param from linux headers. On AliOS there is no
 * linux printk.h, mutex.h, ktime.h or moduleparam.h header available;
 * route them to OSAL / libc equivalents so the driver compiles without
 * pulling in any linux header. */
#include "osal.h"
#include <stdbool.h>
#include <errno.h>
#include <aos/kernel.h>
#include <string.h>

/* Linux __iomem marker is a no-op address-space attribute; strip it on
 * AliOS so plain pointers parse. */
#ifndef __iomem
#define __iomem
#endif

#ifndef pr_info
#define pr_info(fmt, ...)  osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef pr_err
#define pr_err(fmt, ...)   osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef pr_warn
#define pr_warn(fmt, ...)  osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef pr_notice
#define pr_notice(fmt, ...) osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef pr_dbg
#define pr_dbg(fmt, ...)   osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef printk
#define printk(fmt, ...)    osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef dev_info
#define dev_info(dev, fmt, ...)  osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef dev_err
#define dev_err(dev, fmt, ...)    osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

#ifndef dev_warn
#define dev_warn(dev, fmt, ...)  osal_printk_auto(fmt, ##__VA_ARGS__)
#endif

/* Linux struct mutex -> OSAL mutex. The coda988 adapter uses
 * mutex_lock/unlock/init/destroy/trylock; map them to the OSAL mutex API. */
struct mutex {
	osal_mutex lock;
};

static inline void mutex_init(struct mutex *m)
{
	osal_mutex_init(&m->lock);
}

static inline void mutex_destroy(struct mutex *m)
{
	osal_mutex_destroy(&m->lock);
}

static inline void mutex_lock(struct mutex *m)
{
	osal_mutex_lock(&m->lock);
}

static inline void mutex_unlock(struct mutex *m)
{
	osal_mutex_unlock(&m->lock);
}

static inline int mutex_trylock(struct mutex *m)
{
	return osal_mutex_trylock(&m->lock);
}

/* ktime: coda9 adapter uses ktime_get()/ktime_us_delta() only to measure
 * elapsed wall-clock microseconds around wait_frame_done. Map them onto
 * osal_gettimeofday(). */
typedef struct {
	osal_timeval tv;
} ktime_t;

static inline ktime_t ktime_get(void)
{
	ktime_t kt;
	osal_gettimeofday(&kt.tv);
	return kt;
}

static inline long long ktime_us_delta(ktime_t later, ktime_t earlier)
{
	return (long long)osal_timeval_sub(later.tv, earlier.tv) * 1000LL;
}

/* Linux module_param / module_param_named / MODULE_PARM_DESC are Linux kernel
 * module-parameter macros; AliOS has no module loader, so make them no-ops. */
#define module_param(name, type, perm)
#define module_param_named(name, value, type, perm)
#define module_param_array(name, type, num, perm)
#define MODULE_PARM_DESC(name, desc)

/* Linux 'uint' / 'ulong' / 'u8/u16/u32/u64' shorthand types. */
typedef unsigned int uint;
typedef unsigned long ulong;

/* Linux timespec64 / ktime_get_ts: coda9 uses them only for elapsed time.
 * Map onto osal_gettimeofday-derived microseconds. */
struct timespec64 {
	long long tv_sec;
	long long tv_nsec;
};

static inline void ktime_get_ts64(struct timespec64 *ts)
{
	osal_timeval tv;
	osal_gettimeofday(&tv);
	ts->tv_sec = tv.tv_sec;
	ts->tv_nsec = (long long)tv.tv_usec * 1000LL;
}

/* Compatibility alias used by older code paths. */
#define ktime_get_ts(ts) ktime_get_ts64(ts)

/* LINUX_VERSION_CODE / KERNEL_VERSION: coda9 gates 5.10+ code paths on these.
 * Define a 5.10-compatible value so the guarded (newer) code paths compile. */
#ifndef LINUX_VERSION_CODE
#define LINUX_VERSION_CODE 0x050a00
#endif
#ifndef KERNEL_VERSION
#define KERNEL_VERSION(a, b, c) (((a) << 16) + ((b) << 8) + (c))
#endif

/* Linux readl/writel map onto OSAL io accessors. readl/writel take a
 * pointer-ish address (reg_base + offset); osal_io_read/write take an
 * unsigned long. Note the argument order is swapped for writel. */
#ifndef readl
#define readl(addr)        osal_io_read((unsigned long)(addr))
#endif

#ifndef writel
#define writel(val, addr) osal_io_write((unsigned long)(addr), (val))
#endif

/* ioremap/iounmap -> OSAL. */
#ifndef ioremap
#define ioremap(phys, size)            osal_ioremap((phys), (size))
#endif

#ifndef ioremap_nocache
#define ioremap_nocache(phys, size)    osal_ioremap_nocache((phys), (size))
#endif

#ifndef iounmap
#define iounmap(addr, size)            osal_iounmap((addr), (size))
#endif

/* Linux memory allocators -> AliOS heap. */
#ifndef kmalloc
#define kmalloc(size, flags)           aos_malloc(size)
#endif

#ifndef kzalloc
#define kzalloc(size, flags)           aos_zalloc(size)
#endif

#ifndef kcalloc
#define kcalloc(n, size, flags)        aos_zalloc((n) * (size))
#endif

#ifndef kfree
#define kfree(ptr)                      aos_free(ptr)
#endif

#ifndef vmalloc
#define vmalloc(size)                   aos_malloc(size)
#endif

#ifndef vfree
#define vfree(ptr)                      aos_free(ptr)
#endif

#ifndef vzalloc
#define vzalloc(size)                   aos_zalloc(size)
#endif

/* Linux physical-address type. */
#ifndef phys_addr_t
typedef unsigned long phys_addr_t;
#endif

/* Linux memory barriers. RISC-V fence equivalents; on a single-core C906L the
 * compiler-only barrier + fence is sufficient for MMIO ordering. */
#ifndef wmb
#define wmb()  asm volatile("fence ow,ow" ::: "memory")
#endif
#ifndef rmb
#define rmb()  asm volatile("fence ir,ir" ::: "memory")
#endif
#ifndef mb
#define mb()   asm volatile("fence rw,rw" ::: "memory")
#endif
#ifndef smp_mb
#define smp_mb() asm volatile("fence rw,rw" ::: "memory")
#endif
#ifndef dma_wmb
#define dma_wmb() wmb()
#endif
#ifndef dma_rmb
#define dma_rmb() rmb()
#endif

/* Linux bitops: hweight_long (population count). */
static inline unsigned long hweight_long(unsigned long w)
{
	unsigned long c = 0;
	while (w) {
		c += w & 1UL;
		w >>= 1;
	}
	return c;
}

/* Linux clk: clk_get_rate is not available before probe on AliOS; return 0.
 * Use a forward-declared struct tag so the API matches Linux without pulling
 * in <linux/clk.h>. */
struct clk;
static inline unsigned long clk_get_rate(struct clk *clk)
{
	(void)clk;
	return 0;
}

/* Linux bitops BIT already defined above; also provide BITS_PER_LONG.
 * Use a fixed constant (not sizeof) so it is usable in #if expressions. */
#ifndef BITS_PER_LONG
#define BITS_PER_LONG 64
#endif

/* Linux genmask / GENMASK helpers used sparingly by coda9. */
#ifndef GENMASK
#define GENMASK(h, l) (((~0UL) << (l)) & (~0UL >> (BITS_PER_LONG - 1 - (h))))
#endif

/* Linux bitops. */
#ifndef BIT
#define BIT(nr)                         (1UL << (nr))
#endif

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x)                   (sizeof(x) / sizeof((x)[0]))
#endif

/* likely/unlikely hints; no branch hints on AliOS newlib build. */
#ifndef likely
#define likely(x)                        (x)
#endif

#ifndef unlikely
#define unlikely(x)                      (x)
#endif

/* Linux wait/wake primitives used sparingly by the coda9 bridge: map onto
 * OSAL wait. The coda9 code only needs wake_up()/wake_up_all() and an init'd
 * wait queue; keep minimal inline shims. */
typedef osal_wait wait_queue_head_t;

static inline void init_waitqueue_head(wait_queue_head_t *w)
{
	osal_wait_init(w);
}

static inline void wake_up(wait_queue_head_t *w)
{
	osal_wait_wakeup(w);
}

static inline void wake_up_all(wait_queue_head_t *w)
{
	osal_wait_wakeup(w);
}

static inline void wake_up_interruptible(wait_queue_head_t *w)
{
	osal_wait_wakeup_interruptible(w);
}

/* wait_event_killable(): coda9 uses it to wait on a condition with killable
 * semantics. AliOS RTOS has no signal/kill, so map onto an interruptible
 * timeout wait with the condition evaluated inline. Returns 0 on condition
 * met. Implemented as a macro so the condition expression is re-evaluated. */
#define wait_event_killable(w, cond) \
({ \
	int __ret = 0; \
	while (!(cond)) { \
		osal_wait_timeout_interruptible(&(w), NULL, NULL, 100); \
	} \
	__ret; \
})

#define wait_event(w, cond) wait_event_killable(w, cond)

/* fatal_signal_pending(current): Linux checks whether the current task has a
 * fatal signal pending. AliOS RTOS has no signal delivery, so always return
 * 0 (never killed). */
#define fatal_signal_pending(task)  0
#define signal_pending(task)        0

/* Linux 'current' task macro. AliOS has no current-task pointer used here;
 * the coda9 code only passes it to fatal_signal_pending(), which is a no-op.
 * Use NULL. */
#define current   ((void *)0)

/* READ_ONCE / WRITE_ONCE: plain volatile access on AliOS. */
#ifndef READ_ONCE
#define READ_ONCE(x)        (*(volatile typeof(x) *)&(x))
#endif

#ifndef WRITE_ONCE
#define WRITE_ONCE(x, v)    (*(volatile typeof(x) *)&(x) = (v))
#endif

/* DEFINE_MUTEX / DEFINE_SPINLOCK / DECLARE_WAIT_QUEUE_HEAD: Linux static
 * initializers. AliOS needs runtime init (osal_*_init), so expand to a
 * definition plus an init helper run from the driver probe; here we provide
 * the storage and a constructor attribute to init at module load. */
#define DEFINE_MUTEX(name) \
	struct mutex name = { .lock = 0 }; \
	__attribute__((constructor)) static void __init_##name(void) { mutex_init(&name); }

#define DEFINE_SPINLOCK(name) \
	spinlock_t name; \
	__attribute__((constructor)) static void __init_##name(void) { spin_lock_init(&name); }

#define DECLARE_WAIT_QUEUE_HEAD(name) \
	wait_queue_head_t name; \
	__attribute__((constructor)) static void __init_##name(void) { init_waitqueue_head(&name); }

/* osal_mutex_trylock returns TRUE on acquisition; use the direct state query
 * here so a held mutex is not mistaken for an available one. */
static inline int mutex_is_locked(struct mutex *m)
{
	return osal_mutex_is_locked(&m->lock);
}

/* mutex_lock_interruptible: AliOS has no interruptible mutex; map to plain
 * lock and return 0 (success, not interrupted). */
static inline int mutex_lock_interruptible(struct mutex *m)
{
	osal_mutex_lock(&m->lock);
	return 0;
}

static inline int mutex_lock_killable(struct mutex *m)
{
	osal_mutex_lock(&m->lock);
	return 0;
}

/* ktime_get_ns: nanosecond monotonic time. Map onto osal_gettimeofday.
 * NSEC_PER_USEC is provided by libc_stub <time.h> (1000); do not redefine. */
static inline unsigned long long ktime_get_ns(void)
{
	osal_timeval tv;
	osal_gettimeofday(&tv);
	/* osal_timeval_sub only gives diffs; for an absolute ns since boot we
	 * approximate via tv fields (sec*1e9 + usec*1e3). This is wall-clock,
	 * not monotonic, but sufficient for the coda9 elapsed-time checks. */
	return (unsigned long long)tv.tv_sec * 1000000000ULL +
	       (unsigned long long)tv.tv_usec * 1000ULL;
}

/* Linux spinlock -> OSAL spinlock. */
typedef osal_spinlock spinlock_t;

static inline void spin_lock_init(spinlock_t *l)
{
	osal_spin_lock_init(l);
}

static inline void spin_lock(spinlock_t *l)
{
	osal_spin_lock(l);
}

static inline void spin_unlock(spinlock_t *l)
{
	osal_spin_unlock(l);
}

static inline void spin_lock_irqsave(spinlock_t *l, unsigned long *flags)
{
	osal_spin_lock_irqsave(l, flags);
}

static inline void spin_unlock_irqrestore(spinlock_t *l, unsigned long *flags)
{
	osal_spin_unlock_irqrestore(l, flags);
}

/* Linux atomic_t -> OSAL atomic. */
typedef osal_atomic atomic_t;

/* Linux atomic helpers used by coda9. */
#ifndef atomic_set
#define atomic_set(a, v)  osal_atomic_set((a), (v))
#endif

#ifndef atomic_read
#define atomic_read(a)    osal_atomic_read((a))
#endif

#ifndef ATOMIC_INIT
#define ATOMIC_INIT(i)    ((atomic_t){.counter = (i)})
#endif

#ifndef atomic_cmpxchg
#define atomic_cmpxchg(v, old, new)  osal_atomic_cmpxchg((v), (old), (new))
#endif

/* Delay helpers. */
#ifndef msleep
#define msleep(msecs)      osal_msleep(msecs)
#endif

#ifndef udelay
#define udelay(usecs)      osal_udelay(usecs)
#endif

#ifndef mdelay
#define mdelay(msecs)      osal_mdelay(msecs)
#endif

#ifndef usleep_range
#define usleep_range(lo, hi)  osal_udelay((lo))
#endif

/* Linux IS_ERR/PTR_ERR/ERR_PTR: coda9 only checks IS_ERR on ioremap result;
 * AliOS ioremap returns NULL on failure rather than an error pointer. */
static inline long IS_ERR(const void *ptr)
{
	return (unsigned long)ptr >= (unsigned long)-4095UL;
}

static inline long PTR_ERR(const void *ptr)
{
	return (long)(unsigned long)ptr;
}

static inline void *ERR_PTR(long error)
{
	return (void *)(unsigned long)error;
}

/* copy_from_user/copy_to_user: AliOS is flat (no MMU), so user/kernel
 * addresses are the same; use memcpy. */
#ifndef copy_from_user
#define copy_from_user(to, from, n)  (memcpy((to), (from), (n)), 0)
#endif

#ifndef copy_to_user
#define copy_to_user(to, from, n)    (memcpy((to), (from), (n)), 0)
#endif

/* phys_to_virt / virt_to_phys: AliOS is flat (no MMU), physical == virtual. */
#ifndef phys_to_virt
#define phys_to_virt(phys)  ((void *)(unsigned long)(phys))
#endif
#ifndef virt_to_phys
#define virt_to_phys(virt)  ((unsigned long)(virt))
#endif

/* Linux memcpy_toio / memcpy_fromio: AliOS MMIO is flat, use memcpy. */
#ifndef memcpy_toio
#define memcpy_toio(dst, src, n)    memcpy((dst), (src), (n))
#endif
#ifndef memcpy_fromio
#define memcpy_fromio(dst, src, n)  memcpy((dst), (src), (n))
#endif
#ifndef memset_io
#define memset_io(dst, c, n)        memset((dst), (c), (n))
#endif

/* Linux linked-list support. coda9 (main_helper.h) embeds struct list_head in
 * its UserDataList and uses list_for_each_entry_safe. Provide a minimal
 * list_head + the iteration macro backed by it. */
struct list_head {
	struct list_head *next, *prev;
};

static inline void INIT_LIST_HEAD(struct list_head *list)
{
	list->next = list;
	list->prev = list;
}

static inline void list_add_tail(struct list_head *n, struct list_head *head)
{
	n->prev = head->prev;
	n->next = head;
	head->prev->next = n;
	head->prev = n;
}

static inline void list_del(struct list_head *entry)
{
	entry->prev->next = entry->next;
	entry->next->prev = entry->prev;
	entry->next = (void *)0;
	entry->prev = (void *)0;
}

static inline int list_empty(const struct list_head *head)
{
	return head->next == head;
}

#define list_for_each_entry_safe(pos, n, head, member) \
	for (pos = (void *)((head)->next) - offsetof(typeof(*pos), member), \
	     n = (void *)(pos->member.next) - offsetof(typeof(*pos), member); \
	     &pos->member != (head); \
	     pos = n, \
	     n = (void *)(pos->member.next) - offsetof(typeof(*pos), member))

/* Linux do_div: 64-bit unsigned division (dividend modified in place, returns
 * remainder). coda9 uses it with unsigned long long dividends. Use a plain
 * unsigned long long internal type so it matches the coda9 u64 usage. */
#ifndef do_div
#define do_div(n, base) ({ \
	unsigned long long __base = (unsigned long long)(base); \
	unsigned long long __rem = (unsigned long long)(n) % __base; \
	(n) = (unsigned long long)(n) / __base; \
	__rem; \
})
#endif

/* Linux __maybe_unused / __always_unused annotations. */
#ifndef __maybe_unused
#define __maybe_unused  __attribute__((unused))
#endif
#ifndef __always_unused
#define __always_unused  __attribute__((unused))
#endif
#ifndef __init
#define __init
#endif
#ifndef __exit
#define __exit
#endif
#ifndef __read_mostly
#define __read_mostly
#endif

/* Linux kthread API: AliOS RTOS stubs for coda9 sample code compatibility.
 * The coda9 main_enc_cvitest.c test program uses kthread_run/stop, but the
 * actual cviVEnc* API functions don't need threads (they're synchronous calls).
 * Provide minimal stubs so the file compiles; the test harness code paths
 * won't actually run on AliOS. */
struct task_struct;

static inline struct task_struct *kthread_run(int (*threadfn)(void *data),
					       void *data,
					       const char namefmt[], ...)
{
	/* AliOS cviVEnc* API is called directly, not via kthread test harness.
	 * Return a dummy non-NULL pointer so IS_ERR check passes. */
	return (struct task_struct *)1;
}

static inline int kthread_stop(struct task_struct *k)
{
	/* No-op: test harness thread control not used on AliOS. */
	return 0;
}

static inline int kthread_should_stop(void)
{
	/* Never stop: test harness not active. */
	return 0;
}

#ifndef IS_ERR
#define IS_ERR(ptr) ((unsigned long)(ptr) > (unsigned long)(-4096))
#endif

/* Linux sched_setscheduler: test harness only, no-op on AliOS.
 * AliOS POSIX layer already defines sched_setscheduler(pid_t, ...), but Linux
 * kernel version takes struct task_struct*. The test harness code at line 6909
 * of main_enc_cvitest.c is conditioned out on AliOS (see __linux__ guard there). */
#ifndef SCHED_RR
#define SCHED_RR 2
#endif

/* Linux proc_fs / seq_file: debugging output used by cviVEncShowChnInfo.
 * AliOS has no /proc filesystem; provide minimal stubs so the code compiles.
 * The actual ioctl path that calls these debug functions won't be used. */

/* Forward declare umode_t before proc_create uses it. */
#ifndef umode_t
typedef unsigned short umode_t;
#endif

struct seq_file {
	char *buf;
	size_t size;
	size_t count;
};

static inline __attribute__((format(printf, 2, 3)))
void seq_printf(struct seq_file *m, const char *fmt, ...)
{
	/* AliOS: debug output via seq_file not supported. Could redirect to
	 * osal_printk if needed, but for now it's a silent no-op. */
	(void)m; (void)fmt;
}

struct proc_dir_entry;

static inline struct proc_dir_entry *proc_create(const char *name, umode_t mode,
						  struct proc_dir_entry *parent,
						  const void *proc_fops)
{
	(void)name; (void)mode; (void)parent; (void)proc_fops;
	return NULL;
}

static inline void proc_remove(struct proc_dir_entry *de)
{
	(void)de;
}

/* Linux completion API: map to AOS semaphores for AliOS.
 * Linux completion is a one-time synchronization primitive. AliOS AOS provides
 * aos_sem which can be used to implement the same semantics.
 * Note: aos_sem_t is void* pointer type. */
struct completion {
	aos_sem_t sem;
};

static inline void init_completion(struct completion *x)
{
	aos_sem_new(&x->sem, 0);  /* Binary semaphore, initially blocked */
}

static inline void reinit_completion(struct completion *x)
{
	/* Re-initialize by freeing and recreating the semaphore */
	aos_sem_free(&x->sem);
	aos_sem_new(&x->sem, 0);
}

static inline void complete(struct completion *x)
{
	aos_sem_signal(&x->sem);
}

static inline void wait_for_completion(struct completion *x)
{
	aos_sem_wait(&x->sem, AOS_WAIT_FOREVER);
}

static inline int wait_for_completion_interruptible(struct completion *x)
{
	/* AliOS aos_sem_wait is not interruptible; map to indefinite wait.
	 * Return 0 on success, -ERESTARTSYS on interrupt (not supported here). */
	aos_sem_wait(&x->sem, AOS_WAIT_FOREVER);
	return 0;
}

static inline unsigned long wait_for_completion_timeout(struct completion *x,
							unsigned long timeout)
{
	/* timeout is in jiffies (converted from usecs by usecs_to_jiffies).
	 * aos_sem_wait returns 0 on success, -1 on timeout.
	 * Return 0 on timeout, >0 on success (Linux convention). */
	int ret = aos_sem_wait(&x->sem, timeout);
	return (ret == 0) ? 1 : 0;  /* Success: return non-zero; timeout: return 0 */
}

/* Linux jiffies conversion. AliOS AOS uses milliseconds.
 * usecs_to_jiffies: convert microseconds to jiffies (ms for AOS). */
static inline unsigned long usecs_to_jiffies(unsigned long usecs)
{
	return usecs / 1000;  /* Convert usec to msec for aos_sem_wait */
}

#endif /* __VC_DRV_COMPAT_H__ */

