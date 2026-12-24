//-----------------------------------------------------------------------------
// COPYRIGHT (C) 2020   CHIPS&MEDIA INC. ALL RIGHTS RESERVED
//
// This file is distributed under BSD 3 clause and LGPL2.1 (dual license)
// SPDX License Identifier: BSD-3-Clause
// SPDX License Identifier: LGPL-2.1-only
//
// The entire notice above must be reproduced on all authorized copies.
//
// Description  :
//-----------------------------------------------------------------------------
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/interrupt.h>
#include <linux/ioport.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/dma-mapping.h>
#include <linux/wait.h>
#include <linux/list.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/sched.h>
#include <linux/version.h>
#include <linux/kthread.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_graph.h>
#include <linux/of_device.h>
#include <linux/reset.h>
#include <linux/of_reserved_mem.h>
#include <linux/version.h>
#include <linux/device.h>
#include <linux/seq_file.h>
#include <linux/io.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/proc_fs.h>
#include <linux/atomic.h>

#if LINUX_VERSION_CODE > KERNEL_VERSION(5,4,0)
#include <linux/sched/signal.h>
#endif

#define MAX_JPU_STAT_WIN_SIZE  10
#define JPU_INFO_STAT_INTERVAL 100
/* X2 cv84x6 (MEDIA_V3): JPG cclk 800M, ND bin keeps 800M (chip-side decision).
 * A2 cv186x: clk_vesys_jpeg_* 650M. */
#if defined(MEDIA_V3)
#define JPU_STAT_CYCLES  800000000
#else
#define JPU_STAT_CYCLES  650000000
#endif


#include "../../../jpuapi/jpuconfig.h"
#include "jpu.h"
#include "jpulog.h"
#include "ion.h"
#include "platform.h"
#include "vc_drv_proc.h"

// #define ENABLE_DEBUG_MSG
#ifdef ENABLE_DEBUG_MSG
#define DPRINTK(args...)           printk(KERN_INFO args)
#else
#define DPRINTK(args...)
#endif

static struct file *g_filp;


/* definitions to be changed as customer  configuration */
/* if you want to have clock gating scheme frame by frame */
#ifdef PLATFORM_SOC
#define JPU_SUPPORT_ISR
#endif
/* if the platform driver knows the name of this driver */
/* JPU_PLATFORM_DEVICE_NAME */
#define JPU_SUPPORT_PLATFORM_DRIVER_REGISTER

#define JPU_PLATFORM_DEVICE_NAME    "sophgo,jpu"
#define JPU_CLK_NAME                "jpege"
#define JPU_DEV_NAME                "jpu"

#define JPU_REG_BASE_ADDR           0x75300000
#define JPU_REG_SIZE                0x10000

#ifdef MEDIA_V3
#define JPEG_TOP_RESET_REG          0x22000008
/* X2 has no top EXT reg; the extension-address helpers below are A2-only
 * (callers are compiled out under MEDIA_V3) and never run. */
#define JPEG_TOP_REG_EXT            0x21000010
#else
#define JPEG_TOP_REG_EXT            0x21000010
#define JPEG_TOP_RESET_REG          0x28103000
#endif

#ifndef VM_RESERVED	/*for kernel up to 3.7.0 version*/
#define VM_RESERVED   (VM_DONTEXPAND | VM_DONTDUMP)
#endif

#define JPU_SUPPORT_ION_MEMORY

typedef struct jpu_drv_context_t {
    struct fasync_struct *async_queue;
    u32 open_count;                     /*!<< device reference count. Not instance count */
    u32 interrupt_reason[MAX_NUM_JPU_CORE][MAX_JPEG_NUM_INSTANCE];
} jpu_drv_context_t;


/* To track the allocated memory buffer */
typedef struct jpudrv_buffer_pool_t {
    struct list_head        list;
    struct jpudrv_buffer_t  jb;
    struct file*            filp;
} jpudrv_buffer_pool_t;

/* To track the instance index and buffer in instance pool */
typedef struct jpudrv_instance_list_t {
    struct list_head    list;
    unsigned long       inst_idx;
    struct file*        filp;
} jpudrv_instance_list_t;


typedef struct jpudrv_instance_pool_t {
    unsigned char codecInstPool[MAX_JPEG_NUM_INSTANCE][MAX_JPEG_INST_HANDLE_SIZE];
} jpudrv_instance_pool_t;

static struct proc_dir_entry *entry = NULL;

jpu_inst_info_t jpu_inst_info[MAX_NUM_JPU_CORE] = {0};

jpu_statistic_info_t s_jpu_usage_info = {0};

static int jpu_hw_reset(int idx);
#ifdef VC_SUPPORT_CLOCK_CONTROL
struct clk *jpu_clk_get(struct device *dev);
void jpu_clk_disable(int core_idx);
void jpu_clk_enable(int core_idx);
#endif
// end customer definition

static jpudrv_buffer_t s_instance_pool = {0};
static jpu_drv_context_t s_jpu_drv_context;
static int s_jpu_open_ref_count = 0;
static struct delayed_work jpu_monitor_work;

#ifdef MEDIA_V3
static int s_jpu_irq[MAX_NUM_JPU_CORE] = {116, 117, 118};
#else
static int s_jpu_irq[MAX_NUM_JPU_CORE] = {46, 47, 48, 49};
#endif
int jpu_core_irq_count[MAX_NUM_JPU_CORE] = {0};
int irq_status[MAX_NUM_JPU_CORE] = {0};

struct class *jpu_class;
unsigned long virt_top_addr_ext = 0;


static jpudrv_buffer_t s_jpu_register[MAX_NUM_JPU_CORE] = {0};

typedef struct _jpu_power_ctrl_ {
    struct clk *jpu_sys_clk[MAX_NUM_JPU_CORE];
    struct clk *jpu_apb_clk[MAX_NUM_JPU_CORE];
    struct clk *jpu_src;
#ifdef MEDIA_V3
    struct clk *jpu_fab_200m;
    struct clk *jpu_fab_1p2g;
#endif
} jpu_power_ctrl;

#ifdef MEDIA_V3
static const char *const jpu_clk_name[2*MAX_NUM_JPU_CORE+1] = {
            "jpeg_vesys0", "jpeg_vesys1", "jpeg_vesys2",
            "jpeg_apb0", "jpeg_apb1", "jpeg_apb2",
            "jpeg_src",
};
#else
/* cv186x: MAX_NUM_JPU_CORE is 4, so the table needs all 9 entries. A
 * 7-entry initializer leaves [7]/[8] NULL and every handle past index 2
 * lands on the wrong gate (f8d59acab regression). */
static const char *const jpu_clk_name[2*MAX_NUM_JPU_CORE+1] = {
            "jpeg_vesys0", "jpeg_vesys1", "jpeg_vesys2", "jpeg_vesys3",
            "jpeg_apb0", "jpeg_apb1", "jpeg_apb2", "jpeg_apb3",
            "jpeg_src",
};
#endif
#ifdef MEDIA_V3
static int s_jpu_reg_phy_base[MAX_NUM_JPU_CORE] = {0x22020000, 0x22030000, 0x22040000};
#else
static int s_jpu_reg_phy_base[MAX_NUM_JPU_CORE] = {0x21020000, 0x21030000, 0x21040000, 0x21050000};
#endif

static jpu_power_ctrl jpu_pwm_ctrl = {0};
#ifdef PLATFORM_SOC
static struct device *jpu_dev;
#endif
static atomic_t *s_interrupt_flag;
static spinlock_t *s_interrupt_lock;
static wait_queue_head_t *s_interrupt_wait_q;


// static spinlock_t s_jpu_lock = __SPIN_LOCK_UNLOCKED(s_jpu_lock);
static DEFINE_MUTEX(s_jpu_lock);

#if LINUX_VERSION_CODE < KERNEL_VERSION(2,6,36)
static DECLARE_MUTEX(s_jpu_sem);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(6, 4, 0)
static DEFINE_SEMAPHORE(s_jpu_sem, 1);
#else
static DEFINE_SEMAPHORE(s_jpu_sem);
#endif

static DEFINE_MUTEX(jpu_mutex);
static struct list_head s_jbp_head = LIST_HEAD_INIT(s_jbp_head);
static struct list_head s_inst_list_head = LIST_HEAD_INIT(s_inst_list_head);

#define NPT_BASE                                0x0000
#define NPT_REG_SIZE                            0x300
#define MJPEG_PIC_STATUS_REG(_inst_no)          (NPT_BASE + (_inst_no*NPT_REG_SIZE) + 0x004)

#define ReadJpuRegister(core,addr)           platform_readl(core/MAX_NUM_JPU_CORE_CHIP, s_jpu_register[core].phys_addr + addr, s_jpu_register[core].virt_addr + addr)
#define WriteJpuRegister(core,addr, val)     platform_writel(core/MAX_NUM_JPU_CORE_CHIP, s_jpu_register[core].phys_addr + addr, s_jpu_register[core].virt_addr + addr, val)


extern int jpu_core_init_resources(void);
extern void jpu_core_cleanup_resources(void);

uint32_t jpu_get_extension_address(int core_idx)
{
    uint32_t origin_value = 0;
    uint32_t ret = 0;
    int shift = 0;

    shift = (core_idx%MAX_NUM_JPU_CORE_CHIP + 1) * 4;
    mutex_lock(&s_jpu_lock);
    origin_value = platform_readl(core_idx/MAX_NUM_JPU_CORE_CHIP, JPEG_TOP_REG_EXT, virt_top_addr_ext);
    ret = ((origin_value >> shift) & 0xf);
    mutex_unlock(&s_jpu_lock);
    return ret;
}

void jpu_set_extension_address(int core_idx, uint32_t addr)
{
    uint32_t origin_value = 0;
    uint32_t bit_mask = 0;
    uint32_t new_value = 0;
    int shift = 0;
    int soc_idx = core_idx/MAX_NUM_JPU_CORE_CHIP;

    DPRINTK("[JPUDRV] jpu_set_extension_address: core_idx=%d, addr=0x%lx\n", core_idx, addr);

    switch (core_idx%MAX_NUM_JPU_CORE_CHIP) {
        case 0:  // jpu core 0
            bit_mask = 0xffffff0f;
            shift = 4;
            break;
        case 1:  // jpu core 1
            bit_mask = 0xfffff0ff;
            shift = 8;
            break;
        case 2:  // jpu core 2
            bit_mask = 0xffff0fff;
            shift = 12;
            break;
        case 3:  // jpu core 3
            bit_mask = 0xfff0ffff;
            shift = 16;
            break;
        default:
            JLOG(ERR, "[JPUDRV] jpu_set_extension_address failed, invalid core index: %d\n", core_idx);
            return;
    }

    mutex_lock(&s_jpu_lock);
    origin_value = platform_readl(soc_idx, JPEG_TOP_REG_EXT, virt_top_addr_ext);
    new_value = (origin_value & bit_mask) | ((addr & 0xf) << shift);
    platform_writel(soc_idx, JPEG_TOP_REG_EXT, virt_top_addr_ext, new_value);
    mutex_unlock(&s_jpu_lock);
    return;
}

void jpu_sw_top_reset(int core_idx)
{
    uint32_t origin_value = 0;
    uint32_t bit_mask = 0;
    unsigned long virt_top_reset_addr = 0;
    int soc_idx = core_idx/MAX_NUM_JPU_CORE_CHIP;

    switch (core_idx%MAX_NUM_JPU_CORE_CHIP) {
#ifdef MEDIA_V3
        case 0:  // jpu core 0
            bit_mask = 1 << 1;
            break;
        case 1:  // jpu core 1
            bit_mask = 1 << 2;
            break;
        case 2:  // jpu core 2
            bit_mask = 1 << 3;
            break;
#else
        case 0:  // jpu core 0
            bit_mask = 0xffffffff & (~(1 << 18));
            break;
        case 1:  // jpu core 1
            bit_mask = 0xffffffff & (~(1 << 19));
            break;
        case 2:  // jpu core 2
            bit_mask = 0xffffffff & (~(1 << 20));
            break;
        case 3:  // jpu core 3
            bit_mask = 0xffffffff & (~(1 << 21));
            break;
#endif
        default:
            JLOG(ERR, "[JPUDRV] jpu_top_reset failed, invalid core index: %d\n", core_idx);
            return;
    }
    DPRINTK("[JPUDRV] jpu_top_reset: bit_mask = 0x%lx\n", bit_mask);

    mutex_lock(&s_jpu_lock);
    virt_top_reset_addr = (unsigned long)platform_ioremap(JPEG_TOP_RESET_REG, 4);
    origin_value = platform_readl(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr);
    DPRINTK("[JPUDRV] jpu_top_reset: origin_value = 0x%lx\n", origin_value);
    /* The final write-back of origin_value is what releases reset. If a
     * previous pulse left this core's reset bit stuck at the asserted level,
     * origin_value carries that stuck level and the write-back would re-arm
     * the self-locking reset instead of releasing it. So force this core's
     * bit to the "reset released" level before using origin_value, touching
     * no other bit. The asserted/released polarity differs by platform:
     *   MEDIA_V3 : bit_mask = (1<<N), 1 = reset asserted -> release = clear bit
     *   else     : bit_mask = ~(1<<N), 0 = reset asserted -> release = set bit
     */
#ifdef MEDIA_V3
    origin_value &= ~bit_mask;
    platform_writel(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr, origin_value | bit_mask);
#else
    origin_value |= ~bit_mask;
    platform_writel(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr, origin_value & bit_mask);
#endif
    udelay(10);
    platform_writel(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr, origin_value);
    /* verify the reset bit actually returned to the released level; a stuck
     * bit leaves the core in reset (MMIO reads 0, no irq) and only a retry
     * can release it. The "still asserted" test differs by polarity. */
    {
        int retry;
        for (retry = 0; retry < 3; retry++) {
#ifdef MEDIA_V3
            if (!(platform_readl(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr) & bit_mask))
                break;
#else
            if (platform_readl(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr) & ~bit_mask)
                break;
#endif
            platform_writel(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr, origin_value);
            udelay(10);
        }
        if (retry >= 3)
            JLOG(ERR, "[JPUDRV] jpu_top_reset: core %d reset bit stuck, reg=0x%x\n",
                 core_idx, platform_readl(soc_idx, JPEG_TOP_RESET_REG, virt_top_reset_addr));
    }
    platform_iounmap((void *)virt_top_reset_addr);
    mutex_unlock(&s_jpu_lock);

    return;
}

static int jpu_alloc_dma_buffer(jpudrv_buffer_t *jb)
{
    if (!jb)
        return -1;
#ifdef JPU_SUPPORT_ION_MEMORY
    if (platform_base_ion_alloc(jb->soc_idx, (uint64_t *)&jb->phys_addr, (void **)&jb->virt_addr, "jpeg_ion", jb->size, jb->is_cached) != 0) {
        JLOG(ERR, "[JPUDRV] Physical memory allocation error size=%lu\n", jb->size);
        return -1;
    }
    jb->base = jb->phys_addr;
    base_ion_cache_invalidate(jb->phys_addr, (void *)jb->virt_addr, jb->size);
#else
    jb->base = (unsigned long)dma_alloc_coherent(jpu_dev, PAGE_ALIGN(jb->size), (dma_addr_t *) (&jb->phys_addr), GFP_DMA | GFP_KERNEL);
    if ((void *)(jb->base) == NULL) {
        JLOG(ERR, "[JPUDRV] Physical memory allocation error size=%lu\n", jb->size);
        return -1;
    }
    jb->virt_addr = jb->base;
#endif
    return 0;
}

static void jpu_free_dma_buffer(jpudrv_buffer_t *jb)
{
    if (!jb) {
        return;
    }
    if (jb->base)
#ifdef JPU_SUPPORT_ION_MEMORY
        platform_base_ion_free(jb->soc_idx, jb->phys_addr);
#else
        dma_free_coherent(jpu_dev, PAGE_ALIGN(jb->size), (void *)jb->base, jb->phys_addr);
#endif
}

int jpu_invalidate_cache(jpudrv_buffer_t *jb)
{
#ifdef JPU_SUPPORT_ION_MEMORY
    if (base_ion_cache_invalidate((uint64_t)jb->phys_addr, (void *)jb->virt_addr, jb->size) != 0) {
        JLOG(ERR, "[JPUDRV] invalidate cache failed, paddr: %lx, vaddr: %lx, size=%lu\n", jb->phys_addr, jb->virt_addr, jb->size);
        return -1;
    }
#endif
    return 0;
}

int jpu_flush_cache(jpudrv_buffer_t *jb)
{
#ifdef JPU_SUPPORT_ION_MEMORY
    if (base_ion_cache_flush((uint64_t)jb->phys_addr, (void *)jb->virt_addr, jb->size) != 0) {
        JLOG(ERR, "[JPUDRV] flush cache failed, paddr: %lx, vaddr: %lx, size=%lu\n", jb->phys_addr, jb->virt_addr, jb->size);
        return -1;
    }
#endif
    return 0;
}

int get_max_num_jpu_core(void) {

    return MAX_NUM_JPU_CORE_CHIP*platform_get_soc_cnt();
}

irqreturn_t jpu_irq_handler(int param, void *dev_id)
{
    int i;
    u32 flag;
    int core;
    unsigned long flags;

    DPRINTK("[JPUDRV][+]%s, irq:%d\n", __func__, irq);

#ifdef PLATFORM_SOC
    for(core = 0; core < MAX_NUM_JPU_CORE; core++)
    {
        if(s_jpu_irq[core] == param)
            break;
    }
#else
    core = param;
#endif

	platform_disable_irq(core/MAX_NUM_JPU_CORE_CHIP, s_jpu_irq[core%MAX_NUM_JPU_CORE_CHIP]);
    jpu_core_irq_count[core]++;
    irq_status[core] = 0;

    flag = 0;
    for (i=0; i< MAX_NUM_REGISTER_SET; i++) {
        flag = ReadJpuRegister(core, MJPEG_PIC_STATUS_REG(i));
        if (flag != 0) {
            break;
        }
    }

    if (i != 0) {
        pr_err("%s,%d,invalid inst idx : %d\n", __func__,__LINE__, i);
    }

    spin_lock_irqsave(&s_interrupt_lock[core*MAX_JPEG_NUM_INSTANCE + i], flags);
    s_jpu_drv_context.interrupt_reason[core][i] = flag;
    spin_unlock_irqrestore(&s_interrupt_lock[core*MAX_JPEG_NUM_INSTANCE + i], flags);
    atomic_set(&s_interrupt_flag[core*MAX_JPEG_NUM_INSTANCE + i], 1);
    DPRINTK("[JPUDRV][%d] core:%d INTERRUPT FLAG: %08x, %08x\n", i, core, s_jpu_drv_context.interrupt_reason[core][i], MJPEG_PIC_STATUS_REG(i));

    if (s_jpu_drv_context.async_queue)
        kill_fasync(&s_jpu_drv_context.async_queue, SIGIO, POLL_IN);    // notify the interrupt to userspace

    wake_up(&s_interrupt_wait_q[core * MAX_JPEG_NUM_INSTANCE + i]);

    DPRINTK("[JPUDRV][-]%s flag=0x%x\n", __func__, flag);
    return IRQ_HANDLED;
}

int jpu_get_register_info(int core_idx, jpudrv_buffer_t *arg)
{
    memcpy(arg, &s_jpu_register[core_idx], sizeof(jpudrv_buffer_t));
    return 0;
}

int jpu_reset(int core_idx)
{
    jpu_hw_reset(core_idx);
    return 0;
}

int jpu_enable_irq(int core_idx)
{
    if(jpu_core_irq_count[core_idx] <= 0)
    {
        jpu_core_irq_count[core_idx] = 0;
        return 0;
    }
    platform_enable_irq(core_idx/MAX_NUM_JPU_CORE_CHIP, s_jpu_irq[core_idx%MAX_NUM_JPU_CORE_CHIP]);
    jpu_core_irq_count[core_idx]--;
    irq_status[core_idx] = 1;

    return 0;
}

int jpu_wait_interrupt(jpudrv_intr_info_t *arg)
{
    jpudrv_intr_info_t *p_info = (jpudrv_intr_info_t *)arg;
    int ret;
    u32 instance_no;
    u32 core_idx;
    unsigned long flags;

    instance_no = p_info->inst_idx;
    core_idx = p_info->core_idx;

    DPRINTK("[JPUDRV] 2 INSTANCE NO: %u, core_idx:%u s_interrupt_flag:%d\n",
        instance_no, core_idx, atomic_read(&s_interrupt_flag[core_idx* MAX_JPEG_NUM_INSTANCE + instance_no]));
    ret = wait_event_timeout(s_interrupt_wait_q[core_idx * MAX_JPEG_NUM_INSTANCE + instance_no],
                            atomic_read(&s_interrupt_flag[core_idx * MAX_JPEG_NUM_INSTANCE + instance_no]) != 0,
                            msecs_to_jiffies(p_info->timeout));
    if (!ret) {
        DPRINTK("[JPUDRV] INSTANCE NO: %d ETIME\n", instance_no);
        return -ETIME;
    }

    DPRINTK("[JPUDRV] INST(%u) s_interrupt_flag(%d), reason(0x%08x)\n", instance_no,
        atomic_read(&s_interrupt_flag[core_idx* MAX_JPEG_NUM_INSTANCE + instance_no]),
        s_jpu_drv_context.interrupt_reason[core_idx][instance_no]);

    spin_lock_irqsave(&s_interrupt_lock[core_idx* MAX_JPEG_NUM_INSTANCE + instance_no], flags);
    p_info->intr_reason = s_jpu_drv_context.interrupt_reason[core_idx][instance_no];
    spin_unlock_irqrestore(&s_interrupt_lock[core_idx* MAX_JPEG_NUM_INSTANCE + instance_no], flags);
    atomic_set(&s_interrupt_flag[core_idx*MAX_JPEG_NUM_INSTANCE + instance_no], 0);
    s_jpu_drv_context.interrupt_reason[core_idx][instance_no] = 0;
    return 0;
}

int jpu_free_memory(jpudrv_buffer_t *arg)
{
    jpudrv_buffer_pool_t *jbp, *n;
    jpudrv_buffer_t jb;

    DPRINTK("[JPUDRV][+]VDI_IOCTL_FREE_PHYSICALMEMORY\n");
    down(&s_jpu_sem);
    memcpy(&jb, (jpudrv_buffer_t *)arg, sizeof(jpudrv_buffer_t));

    if (jb.base)
        jpu_free_dma_buffer(&jb);

    mutex_lock(&s_jpu_lock);
    list_for_each_entry_safe(jbp, n, &s_jbp_head, list) {
        if (jbp->jb.base == jb.base) {
            list_del(&jbp->list);
            kfree(jbp);
            break;
        }
    }
    mutex_unlock(&s_jpu_lock);

    up(&s_jpu_sem);
    DPRINTK("[JPUDRV][-]VDI_IOCTL_FREE_PHYSICALMEMORY\n");

    return 0;
}

int jpu_alloc_memory(jpudrv_buffer_t *arg)
{
    jpudrv_buffer_pool_t *jbp;
    int ret;

    DPRINTK("[JPUDRV][+]JDI_IOCTL_ALLOCATE_PHYSICAL_MEMORY\n");
    down(&s_jpu_sem);
    jbp = kzalloc(sizeof(jpudrv_buffer_pool_t), GFP_KERNEL);
    if (!jbp) {
        up(&s_jpu_sem);
        return -ENOMEM;
    }

    memcpy(&(jbp->jb), (jpudrv_buffer_t *)arg, sizeof(jpudrv_buffer_t));

    ret = jpu_alloc_dma_buffer(&(jbp->jb));
    if (ret == -1)
    {
        ret = -ENOMEM;
        kfree(jbp);
        up(&s_jpu_sem);
        return ret;
    }
    memcpy(arg, &(jbp->jb), sizeof(jpudrv_buffer_t));

    mutex_lock(&s_jpu_lock);
    list_add(&jbp->list, &s_jbp_head);
    mutex_unlock(&s_jpu_lock);

    up(&s_jpu_sem);

    DPRINTK("[JPUDRV][-]JDI_IOCTL_ALLOCATE_PHYSICAL_MEMORY\n");

    return 0;
}

int jpu_open_device(void)
{
    DPRINTK("[JPUDRV][+] %s\n", __func__);

    mutex_lock(&s_jpu_lock);

    s_jpu_drv_context.open_count++;

    if(!g_filp)
        g_filp = vmalloc(sizeof(struct file));
    g_filp->private_data = (void *)(&s_jpu_drv_context);
    mutex_unlock(&s_jpu_lock);

    DPRINTK("[JPUDRV][-] %s\n", __func__);

    return 1;
}

int jpu_get_instancepool(jpudrv_buffer_t* arg)
{
    DPRINTK("[JPUDRV][+]JDI_IOCTL_GET_INSTANCE_POOL\n");

    down(&s_jpu_sem);
    if (s_instance_pool.base != 0) {
        memcpy(arg, &s_instance_pool, sizeof(jpudrv_buffer_t));
    } else {
        memcpy(&s_instance_pool, (jpudrv_buffer_t *)arg, sizeof(jpudrv_buffer_t));
        s_instance_pool.size      = PAGE_ALIGN(s_instance_pool.size);
        s_instance_pool.base      = (unsigned long)vmalloc(s_instance_pool.size);
        s_instance_pool.phys_addr = s_instance_pool.base;

        if (s_instance_pool.base != 0) {
            memset((void *)s_instance_pool.base, 0x0, s_instance_pool.size); /*clearing memory*/
            memcpy(arg, &s_instance_pool, sizeof(jpudrv_buffer_t));
        }else {
            JLOG(ERR, "allocate failed,no memory for jpeg instance pool.\n");
        }
    }
    up(&s_jpu_sem);

    JLOG(INFO, "[JPUDRV][-]JDI_IOCTL_GET_INSTANCE_POOL: %s base: %lx, size: %lu\n",
            (s_instance_pool.base ? "OK" : "NG"),
            s_instance_pool.base, s_instance_pool.size);

    return 0;
}



static int jpu_update_usage_info(jpu_statistic_info_t *jpu_usage_info)
{
    int ret = 0, i;

    /* update usage */
    for (i = 0; i < get_max_num_jpu_core(); i++) {
        int jpu_woking_time_ms = 0;
        int jpu_instant_usage = 0;
        int j;


        jpu_woking_time_ms = (uint64_t)jpu_usage_info->jpu_stat_cycles[i]  * 1000 / JPU_STAT_CYCLES;
        jpu_woking_time_ms = (jpu_woking_time_ms > JPU_INFO_STAT_INTERVAL) ? JPU_INFO_STAT_INTERVAL: jpu_woking_time_ms;
        jpu_usage_info->jpu_stat_cycles[i] = 0;

        jpu_usage_info->jpu_working_time_in_ms[i] += jpu_woking_time_ms;
        jpu_usage_info->jpu_total_time_in_ms[i] += JPU_INFO_STAT_INTERVAL;

        jpu_usage_info->jpu_working_array[i][jpu_usage_info->jpu_status_index[i]] = jpu_woking_time_ms;
        jpu_usage_info->jpu_status_index[i]++;
        jpu_usage_info->jpu_status_index[i] %= MAX_JPU_STAT_WIN_SIZE;

        for (j = 0; j < MAX_JPU_STAT_WIN_SIZE; j++)
            jpu_instant_usage += jpu_usage_info->jpu_working_array[i][j];

        jpu_usage_info->jpu_instant_usage[i] = (jpu_instant_usage) / MAX_JPU_STAT_WIN_SIZE;
        jpu_usage_info->jpu_instant_usage[i] = (jpu_usage_info->jpu_instant_usage[i] > 100) ? 100 : jpu_usage_info->jpu_instant_usage[i];
    }

    return ret;
}

static void jpu_monitor_work_fn(struct work_struct *work)
{
    if (!READ_ONCE(s_jpu_open_ref_count))
        return;

    jpu_update_usage_info(&s_jpu_usage_info);
    schedule_delayed_work(&jpu_monitor_work,
                          msecs_to_jiffies(100));
}

void jpu_clear_stat_info(int coreIdx)
{
    s_jpu_usage_info.jpu_working_time_in_ms[coreIdx] = 0;
    s_jpu_usage_info.jpu_total_time_in_ms[coreIdx] = 0;
    s_jpu_usage_info.jpu_stat_cycles[coreIdx] = 0;
    s_jpu_usage_info.jpu_status_index[coreIdx] = 0;
    s_jpu_usage_info.jpu_instant_usage[coreIdx] = 0;
    memset(s_jpu_usage_info.jpu_working_array[coreIdx], 0, MAX_JPU_STAT_WIN_SIZE*sizeof(int));
}


int jpu_open_instance(jpudrv_inst_info_t *inst_info)
{
    mutex_lock(&s_jpu_lock);

    if (++s_jpu_open_ref_count == 1) {
        schedule_delayed_work(&jpu_monitor_work, 0);
    }
    inst_info->inst_open_count = s_jpu_open_ref_count;

    mutex_unlock(&s_jpu_lock);

    DPRINTK("[JPUDRV] JDI_IOCTL_OPEN_INSTANCE inst_idx=%d, s_jpu_open_ref_count=%d, inst_open_count=%d\n",
            (int)inst_info->inst_idx, s_jpu_open_ref_count, inst_info->inst_open_count);
    return 0;
}

int jpu_close_instance(jpudrv_inst_info_t *inst_info)
{
    DPRINTK("[JPUDRV][+]JDI_IOCTL_CLOSE_INSTANCE\n");
    int i = 0;
    mutex_lock(&s_jpu_lock);


    if (--s_jpu_open_ref_count == 0) {
        for(i = 0; i < get_max_num_jpu_core(); i++) {
            jpu_clear_stat_info(i);
        }
        cancel_delayed_work_sync(&jpu_monitor_work);
    }
    inst_info->inst_open_count = s_jpu_open_ref_count;
    mutex_unlock(&s_jpu_lock);

    DPRINTK("[JPUDRV] JDI_IOCTL_CLOSE_INSTANCE inst_idx=%d, s_jpu_open_ref_count=%d, inst_open_count=%d\n",
            (int)inst_info->inst_idx, s_jpu_open_ref_count, inst_info->inst_open_count);
    return 0;
}

int jpu_set_clock_gate(int core_idx, int *enable)
{
    u32 clkgate;

    clkgate = *enable;
#ifdef VC_SUPPORT_CLOCK_CONTROL
    if (clkgate)
        jpu_clk_enable(core_idx);
    else
        jpu_clk_disable(core_idx);
#endif /* VC_SUPPORT_CLOCK_CONTROL */

    return 0;
}

int jpu_register_clk(struct platform_device *pdev)
{
    int ret;
    int i;

    for (i = 0; i < MAX_NUM_JPU_CORE; i++) {
        jpu_pwm_ctrl.jpu_sys_clk[i] = devm_clk_get(&pdev->dev, jpu_clk_name[i]);
        if (IS_ERR(jpu_pwm_ctrl.jpu_sys_clk[i])) {
            ret = PTR_ERR(jpu_pwm_ctrl.jpu_sys_clk[i]);
            dev_err(&pdev->dev, "failed to retrieve jpu %s clock",  jpu_clk_name[i]);
            return ret;
        }

        jpu_pwm_ctrl.jpu_apb_clk[i] = devm_clk_get(&pdev->dev, jpu_clk_name[i + MAX_NUM_JPU_CORE]);
        if (IS_ERR(jpu_pwm_ctrl.jpu_apb_clk[i])) {
            ret = PTR_ERR(jpu_pwm_ctrl.jpu_apb_clk[i]);
            dev_err(&pdev->dev, "failed to retrieve jpu %s clock",  jpu_clk_name[i + MAX_NUM_JPU_CORE]);
            return ret;
        }
    }

    jpu_pwm_ctrl.jpu_src = devm_clk_get(&pdev->dev, jpu_clk_name[2 * MAX_NUM_JPU_CORE]);
    if (IS_ERR(jpu_pwm_ctrl.jpu_src)) {
        ret = PTR_ERR(jpu_pwm_ctrl.jpu_src);
        dev_err(&pdev->dev, "failed to retrieve jpu %s clock", jpu_clk_name[2 * MAX_NUM_JPU_CORE]);
        return ret;
    }

#ifdef MEDIA_V3
    jpu_pwm_ctrl.jpu_fab_200m = devm_clk_get(&pdev->dev, "jpeg_fab_200m");
    if (IS_ERR(jpu_pwm_ctrl.jpu_fab_200m)) {
        ret = PTR_ERR(jpu_pwm_ctrl.jpu_fab_200m);
        dev_err(&pdev->dev, "failed to retrieve jpeg_fab_200m clock");
        return ret;
    }
    jpu_pwm_ctrl.jpu_fab_1p2g = devm_clk_get(&pdev->dev, "jpeg_fab_1p2g");
    if (IS_ERR(jpu_pwm_ctrl.jpu_fab_1p2g)) {
        ret = PTR_ERR(jpu_pwm_ctrl.jpu_fab_1p2g);
        dev_err(&pdev->dev, "failed to retrieve jpeg_fab_1p2g clock");
        return ret;
    }
#endif

    return 0;
}

#ifdef CONFIG_PM
int jpeg_drv_suspend(struct platform_device *pdev, pm_message_t state)
{
#ifdef VC_SUPPORT_CLOCK_CONTROL
    int i;

    mutex_lock(&s_jpu_lock);
    if (!s_jpu_open_ref_count) {
        mutex_unlock(&s_jpu_lock);
        return 0;
    }
    mutex_unlock(&s_jpu_lock);
    for (i=0; i<MAX_NUM_JPU_CORE; i++) {
        jpu_clk_disable(i);
    }
#endif
    return 0;

}
int jpeg_drv_resume(struct platform_device *pdev)
{
#ifdef VC_SUPPORT_CLOCK_CONTROL
    int i;

    mutex_lock(&s_jpu_lock);
    if (!s_jpu_open_ref_count) {
        mutex_unlock(&s_jpu_lock);
        return 0;
    }
    mutex_unlock(&s_jpu_lock);
    for (i=0; i<MAX_NUM_JPU_CORE; i++)
        jpu_clk_enable(i);
#endif

    return 0;
}
#endif /* !CONFIG_PM */


static int jpuinfo_show(struct seq_file *m, void *v)
{
    int core_idx = 0;
    u32 bw_r, bw_w;
    struct timespec64 ts;
    u64 currentTs;

    ktime_get_ts64(&ts);
    currentTs = ts.tv_sec * 1000 + ts.tv_nsec/1000000;


    for (core_idx = 0; core_idx < get_max_num_jpu_core(); core_idx++) {
        seq_printf(m, "{\"jpu_coreid\":%d, \"instance_count\":%d, \"usage(instant|long)\":%d%%|%llu%%", core_idx, s_jpu_open_ref_count,
            s_jpu_usage_info.jpu_instant_usage[core_idx],
            s_jpu_usage_info.jpu_total_time_in_ms[core_idx] > 0?
            s_jpu_usage_info.jpu_working_time_in_ms[core_idx] * 100 / s_jpu_usage_info.jpu_total_time_in_ms[core_idx] : 0);

        /* per-core jpgN BWC counters; absent -> skip the field */
        if (vc_bw_jpg_dmbps(core_idx / MAX_NUM_JPU_CORE_CHIP,
                            core_idx % MAX_NUM_JPU_CORE_CHIP, &bw_r, &bw_w))
            seq_printf(m, ", \"ddr\":\"r=%u.%u w=%u.%u MB/s\"",
                bw_r / 10, bw_r % 10, bw_w / 10, bw_w % 10);
        seq_printf(m, ",\n");
    }



    if(s_jpu_open_ref_count > 0) {
        for (core_idx = 0; core_idx < get_max_num_jpu_core(); core_idx++) {
            seq_printf(m, "{\"instance_id\":%d, \"status\":%s, \"res\":%dx%d, "
                        "\"dec_nr\":%llu, \"dec_err_nr\":%llu, \"last_dec_err\":%d,"
                        "\"enc_nr\":%llu, \"enc_err_nr\":%llu, \"last_enc_err\":%d,"
                        "\"fps\":%d}\n",
                        jpu_inst_info[core_idx].instance_id,
                        jpu_inst_info[core_idx].state ? (jpu_inst_info[core_idx].state == DEC ? "DEC" : "ENC") : "IDLE",
                        jpu_inst_info[core_idx].width, jpu_inst_info[core_idx].height,
                        jpu_inst_info[core_idx].dec_nr, jpu_inst_info[core_idx].dec_err_nr, jpu_inst_info[core_idx].last_dec_err,
                        jpu_inst_info[core_idx].enc_nr, jpu_inst_info[core_idx].enc_err_nr, jpu_inst_info[core_idx].last_enc_err,
                        jpu_inst_info[core_idx].fps);
        }
    }


    return 0;
}


static int jpuinfo_open(struct inode *inode, struct file *file) {
    return single_open(file, jpuinfo_show, NULL);
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops jpeg_proc_fops = {
    .proc_open = jpuinfo_open,
    .proc_read = seq_read,
    .proc_lseek = seq_lseek,
    .proc_release = single_release,
};
#else
static const struct file_operations jpeg_proc_fops = {
    .owner = THIS_MODULE,
    .open = jpuinfo_open,
    .read = seq_read,
    .llseek = seq_lseek,
    .release = single_release,
};
#endif

int jpeg_platform_init(struct platform_device *pdev)
{
    u32 i;
    int err = 0;
    struct resource *res = NULL;

    DPRINTK("[JPUDRV] begin jpeg_platform_init\n");

    s_interrupt_wait_q = vzalloc(MAX_NUM_JPU_CORE*MAX_JPEG_NUM_INSTANCE*sizeof(wait_queue_head_t));
    s_interrupt_lock =  vzalloc(MAX_NUM_JPU_CORE*MAX_JPEG_NUM_INSTANCE*sizeof(spinlock_t));
    s_interrupt_flag = vzalloc(MAX_NUM_JPU_CORE*MAX_JPEG_NUM_INSTANCE*sizeof(int));

    for (i=0; i<MAX_NUM_JPU_CORE * MAX_JPEG_NUM_INSTANCE; i++) {
        init_waitqueue_head(&s_interrupt_wait_q[i]);
        spin_lock_init(&s_interrupt_lock[i]);
        atomic_set(&s_interrupt_flag[i], 0);
    }

    jpu_core_init_resources();
    s_instance_pool.base = 0;
    for(i = 0; i < MAX_NUM_JPU_CORE; i++) {

        if (pdev) {
            res = platform_get_resource(pdev, IORESOURCE_MEM, i);
        }
        if (res) {/* if platform driver is implemented */
            s_jpu_register[i].phys_addr = res->start;
            s_jpu_register[i].size  = resource_size(res);
        } else {
            s_jpu_register[i].phys_addr = s_jpu_reg_phy_base[i%MAX_NUM_JPU_CORE_CHIP];
            s_jpu_register[i].size      = JPU_REG_SIZE;
        }
        s_jpu_register[i].virt_addr = (unsigned long)platform_ioremap(s_jpu_register[i].phys_addr, s_jpu_register[i].size);
        DPRINTK("[JPUDRV] : jpu base address get from defined value physical base addr==0x%lx, virtual base=0x%lx\n", s_jpu_register[i].phys_addr, s_jpu_register[i].virt_addr);
    }

#ifdef PLATFORM_SOC
    jpu_dev = &pdev->dev;
    err = dma_set_mask_and_coherent(jpu_dev, DMA_BIT_MASK(64));
    if (err) {
        JLOG(ERR, "dma_set_mask_and_coherent 64 fail\n");
        err = dma_set_mask_and_coherent(jpu_dev, DMA_BIT_MASK(32));
		if (err) {
	        JLOG(ERR, "dma_set_mask_and_coherent 32 fail\n");
	        goto ERROR_PROVE_DEVICE;
	    }
    }
#endif

    entry = proc_create(JPUINFO_PROC_NAME, 0666, NULL, &jpeg_proc_fops);
    INIT_DELAYED_WORK(&jpu_monitor_work, jpu_monitor_work_fn);

#ifdef JPU_SUPPORT_ISR
        for(i = 0; i < MAX_NUM_JPU_CORE; i++) {
            if (pdev) {
                err = platform_get_irq(pdev, i);
                if (err < 0) {
                    printk(KERN_ERR "[JPUDRV] : fail to get jpu irq %d, err:%d\n", i, err);
                    goto ERROR_PROVE_DEVICE;
                }
                s_jpu_irq[i] = err;
                DPRINTK("[JPUDRV] : jpu irq number get from platform driver irq=0x%x\n", s_jpu_irq[i]);
            }

            err = request_irq(s_jpu_irq[i], jpu_irq_handler, IRQF_TRIGGER_NONE, "JPU_CODEC_IRQ", (void *)(&s_jpu_drv_context));
            if (err) {
                printk(KERN_ERR "[JPUDRV] :  fail to register interrupt handler\n");
                goto ERROR_PROVE_DEVICE;
            }
        }
#endif

#ifndef MEDIA_V3
        virt_top_addr_ext = (unsigned long)platform_ioremap(JPEG_TOP_REG_EXT,4);
#endif

#ifdef VC_SUPPORT_CLOCK_CONTROL
        if (jpu_register_clk(pdev)) {
            DPRINTK("[JPUDRV] : jpeg clock init failed\n");
            goto ERROR_PROVE_DEVICE;
        }
#endif
        return err;
#if defined(PLATFORM_SOC) || defined(VC_SUPPORT_CLOCK_CONTROL)
ERROR_PROVE_DEVICE:
#endif

    for(i=0; i < MAX_NUM_JPU_CORE; i++) {
        if (s_jpu_register[i].virt_addr)
            platform_iounmap((void *)s_jpu_register[i].virt_addr);
        s_jpu_register[i].virt_addr = 0;
    }

    DPRINTK("[JPUDRV] end jpeg_init result=0x%x\n", err);
    return err;
}

void jpeg_platform_exit(void)
{
    int i;
    DPRINTK("[JPUDRV] [+]jpeg_exit\n");

    /* The monitor work re-queues itself while a JPEG instance is open. Make sure
     * no run of it is left armed: its timer lives in this module's memory. */
    cancel_delayed_work_sync(&jpu_monitor_work);

    if (s_instance_pool.base) {
        vfree((const void *)s_instance_pool.base);
        s_instance_pool.base = 0;
    }

#ifdef JPU_SUPPORT_ISR
    for(i = 0; i < MAX_NUM_JPU_CORE; i++) {
        if (s_jpu_irq[i])
            free_irq(s_jpu_irq[i], &s_jpu_drv_context);
    }
#endif

    if (entry) {
        proc_remove(entry);
        entry = NULL;
    }


    for(i = 0; i < MAX_NUM_JPU_CORE; i++) {
        if (s_jpu_register[i].virt_addr)
            platform_iounmap((void*)s_jpu_register[i].virt_addr);
        s_jpu_register[i].virt_addr = 0;
    }

    #ifndef MEDIA_V3
    if (virt_top_addr_ext) {
        platform_iounmap((void *)virt_top_addr_ext);
        virt_top_addr_ext = 0;
    }
    #endif

    jpu_core_cleanup_resources();
    vfree(s_interrupt_wait_q);
    vfree(s_interrupt_lock);
    vfree(s_interrupt_flag);
    DPRINTK("[JPUDRV] [-]jpeg_exit\n");

    return;
}

static int jpu_hw_reset(int idx)
{
    DPRINTK("[JPUDRV] request jpu reset from application. \n");
    return 0;
}

#ifdef VC_SUPPORT_CLOCK_CONTROL
struct clk *jpu_clk_get(struct device *dev)
{
    return devm_clk_get(dev, JPU_CLK_NAME);
}
void jpu_clk_put(struct clk *clk)
{
   // if (!(clk == NULL || IS_ERR(clk)))
    //    clk_put(clk);
}
void jpu_clk_enable(int core_idx)
{
#if defined(MEDIA_V3)
    /* cv84x6: SRC[core](sys+apb)+AXI+FAB_1P2G shared with VENC via one dts node; CCF merges enable_count. */
    clk_prepare_enable(jpu_pwm_ctrl.jpu_sys_clk[core_idx]);
    clk_prepare_enable(jpu_pwm_ctrl.jpu_apb_clk[core_idx]);
    clk_prepare_enable(jpu_pwm_ctrl.jpu_src);
    clk_prepare_enable(jpu_pwm_ctrl.jpu_fab_1p2g);
    /* fab_200m: vesys reg-bus clk, always-on (gating hangs the board). */
    if (!IS_ERR_OR_NULL(jpu_pwm_ctrl.jpu_fab_200m) &&
        !__clk_is_enabled(jpu_pwm_ctrl.jpu_fab_200m))
        clk_prepare_enable(jpu_pwm_ctrl.jpu_fab_200m);
#else
    /* cv186x: these are JPEG-private gates (src2 + per-core core/apb), safe
     * to gate on demand. Plain paired calls — no __clk_is_enabled guards:
     * the bootloader leaves the gates on with CCF count 0, so a guarded
     * enable is a no-op while the guarded disable still fires and drives
     * the enable_count negative ("already disabled" splat). ve_axi_vesys
     * (the shared VE/JPEG bus gate) is deliberately NOT held here. */
    clk_prepare_enable(jpu_pwm_ctrl.jpu_sys_clk[core_idx]);
    clk_prepare_enable(jpu_pwm_ctrl.jpu_src);
    clk_prepare_enable(jpu_pwm_ctrl.jpu_apb_clk[core_idx]);
#endif
}

void  jpu_clk_disable(int core_idx)
{
#if defined(MEDIA_V3)
    /* paired disable of the 4 per-core shared gates; fab_200m stays always-on. */
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_fab_1p2g);
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_src);
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_apb_clk[core_idx]);
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_sys_clk[core_idx]);
#else
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_sys_clk[core_idx]);
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_src);
    clk_disable_unprepare(jpu_pwm_ctrl.jpu_apb_clk[core_idx]);
#endif
}
#endif

void jpu_lock(void)
{
    mutex_lock(&jpu_mutex);
}

void jpu_unlock(void)
{
    mutex_unlock(&jpu_mutex);
}

