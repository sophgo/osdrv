#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/workqueue.h>
#include <linux/spinlock.h>
#include <linux/mutex.h>
#include "vc_drv_proc.h"
#include "platform.h"

#ifdef MEDIA_V3

/* vcsys BWC (DDR bandwidth counters), X2 cv84x6 only.
 * vesys_top 0x22000000: VE + JPG0/1/2 r/w counters @0xB0-0xCC
 * vdsys_top 0x23000000+ n*0x100000, n=0..3: VD r/w counters @0xB0-0xC0
 * (VPSS0/1/2 counters @0xC4-0xDC belong to the vpss driver's proc).
 * Counters are free-running once enabled (0x08 bit31, 0->1 clears and
 * starts, 1 keeps counting); software windows virtualize the reset.
 *
 * The registers are reached through platform_readl()/platform_writel():
 * on the SoC they are ioremapped and accessed directly; on a PCIe host the
 * same device-physical addresses go through the BAR1 windows (pcie_read_reg
 * / pcie_write_reg), so the counters work on both. The counters of each
 * chip present are kept separately (soc_idx). */
#define VCBW_MAX_CNT        8
#define VCBW_VDSYS_NUM      4
#define VCBW_SYS_NUM        (1 + VCBW_VDSYS_NUM)
#define VCBW_CNT_UNIT       16      /* bytes per counter tick */
#define VCBW_WINDOW_MS      100

#define VCBW_VESYS_BASE     0x22000000UL
#define VCBW_VDSYS_BASE(n)  (0x23000000UL + (n) * 0x100000UL)
#define VCBW_REG_CTRL       0x08
#define VCBW_BWC_EN         (1U << 31)

/* Canonical armed ctrl observed on healthy domains: bit31 BWC_EN plus
 * monitor-enable low bits (bit12 set only on vesys/jpg2). After the
 * register decays to 0 (reset pulse or stop), writing bit31 alone does
 * not reliably re-arm it -- restore the full canonical value. */
#define VCBW_CTRL_CANON_VESYS   0xE0001FF0U
#define VCBW_CTRL_CANON_VDSYS   0xE0000FF0U

struct vcbw_sys {
    void __iomem *regs;           /* SoC: ioremap of phys_base; PCIe: NULL */
    u32 phys_base;                /* device-physical base of this system */
    int soc_idx;                  /* chip these counters belong to */
    const u32 *offs;
    const char *const *names;
    int cnt;
    u32 ctrl_arm;                 /* full ctrl value to re-arm with */
    u32 last[VCBW_MAX_CNT];
    u64 total_bytes[VCBW_MAX_CNT];
    u32 cur_dmbps[VCBW_MAX_CNT];  /* 0.1 MB/s over the last window */
    u64 total_ms;
};

static const u32 vesys_offs[] = {0xB0, 0xB4, 0xB8, 0xBC, 0xC0, 0xC4, 0xC8, 0xCC};
static const char *const vesys_names[] = {
    "r_ve", "w_ve", "r_jpg0", "w_jpg0", "r_jpg1", "w_jpg1", "r_jpg2", "w_jpg2"
};
static const u32 vdsys_offs[] = {0xB0, 0xB4, 0xB8, 0xBC, 0xC0};
static const char *const vdsys_names[] = {
    "r_vd_m0", "r_vd_m1", "w_vd_m0", "w_vd_m1", "w_vd_m2"
};

static struct vcbw_sys vcbw_sys_tab[MAX_NUM_SOPHON_SOC][VCBW_SYS_NUM];
static bool vcbw_soc_inited[MAX_NUM_SOPHON_SOC];
static DEFINE_SPINLOCK(vcbw_lock);
static DEFINE_MUTEX(vcbw_init_lock);
static struct delayed_work vcbw_work;
static bool vcbw_inited;

static u32 vcbw_read(const struct vcbw_sys *s, u32 off)
{
    return platform_readl(s->soc_idx, s->phys_base + off, s->regs + off);
}

static void vcbw_write(const struct vcbw_sys *s, u32 off, u32 val)
{
    platform_writel(s->soc_idx, s->phys_base + off, s->regs + off, val);
}

/* bytes accumulated over ms -> 0.1 MB/s */
static u32 vcbw_dmbps(u64 bytes, u64 ms)
{
    if (!ms)
        return 0;
    return (u32)div64_u64(bytes * 10, ms * 1000);
}

static void vcbw_sample_sys(struct vcbw_sys *s)
{
    u32 ctrl;
    bool dead = false;
    int i;

    /* BWC self-heal at the top of each sampling window.
     * The counters die in two ways: the enable bit gets cleared (a bit0
     * reset pulse on the same top+0x08 register, e.g. vpu_top_reset on
     * last-instance close, also wipes bit31), or a counter freezes at
     * 0xFFFFFFFF while enabled (long-run lockup, only a 0->1 edge on
     * bit31 restarts it). Re-arming clears the counters, so rebuild the
     * last[] baseline immediately or the wrap-around arithmetic below
     * would produce a huge phantom delta on the next window. */
    ctrl = vcbw_read(s, VCBW_REG_CTRL);
    if (!(ctrl & VCBW_BWC_EN)) {
        dead = true;
    } else {
        for (i = 0; i < s->cnt; i++) {
            u32 now = vcbw_read(s, s->offs[i]);
            if (now == 0xFFFFFFFFU && now == s->last[i]) {
                dead = true;
                break;
            }
        }
    }

    if (dead) {
        /* Red line learned the hard way (board panic): every bit except
         * bit31 in top+0x08 is domain-function state (clock/monitor).
         * Never write a whole-word value back -- RMW strictly from a
         * fresh register read, touching only bit31. When the register
         * has decayed to 0 the canonical low bits come from ctrl_arm. */
        u32 cur = vcbw_read(s, VCBW_REG_CTRL);

        if (!cur)
            cur = s->ctrl_arm;
        vcbw_write(s, VCBW_REG_CTRL, cur & ~VCBW_BWC_EN);
        vcbw_write(s, VCBW_REG_CTRL, vcbw_read(s, VCBW_REG_CTRL) | VCBW_BWC_EN);
        for (i = 0; i < s->cnt; i++)
            s->last[i] = vcbw_read(s, s->offs[i]);
        for (i = 0; i < s->cnt; i++)
            s->cur_dmbps[i] = 0;
        s->total_ms += VCBW_WINDOW_MS;
        return;
    }

    for (i = 0; i < s->cnt; i++) {
        u32 now = vcbw_read(s, s->offs[i]);
        u32 delta = now - s->last[i];

        s->last[i] = now;
        s->total_bytes[i] += (u64)delta * VCBW_CNT_UNIT;
        s->cur_dmbps[i] = vcbw_dmbps((u64)delta * VCBW_CNT_UNIT, VCBW_WINDOW_MS);
    }
    s->total_ms += VCBW_WINDOW_MS;
}

static void vcbw_work_fn(struct work_struct *work)
{
    int soc, i;

    spin_lock(&vcbw_lock);
    for (soc = 0; soc < MAX_NUM_SOPHON_SOC; soc++) {
        if (!vcbw_soc_inited[soc])
            continue;
        for (i = 0; i < VCBW_SYS_NUM; i++)
            vcbw_sample_sys(&vcbw_sys_tab[soc][i]);
    }
    spin_unlock(&vcbw_lock);

    schedule_delayed_work(&vcbw_work, msecs_to_jiffies(VCBW_WINDOW_MS));
}

/* Per-system DDR read/write sum over the last window, in 0.1 MB/s.
 * sys_idx 0 = vesys (VE + JPG masters), 1..VCBW_VDSYS_NUM = vdsys0..3 (VD cores).
 * Returns false when BWC is absent (non-MEDIA_V3) or not yet initialized. */
bool vc_bw_sys_dmbps(int soc_idx, int sys_idx, u32 *r_dmbps, u32 *w_dmbps)
{
    unsigned long flags;
    struct vcbw_sys *s;
    u64 r = 0, w = 0;
    int j;

    if (!vcbw_inited || soc_idx < 0 || soc_idx >= MAX_NUM_SOPHON_SOC ||
        sys_idx < 0 || sys_idx >= VCBW_SYS_NUM)
        return false;

    s = &vcbw_sys_tab[soc_idx][sys_idx];
    spin_lock_irqsave(&vcbw_lock, flags);
    for (j = 0; j < s->cnt; j++) {
        if (s->names[j][0] == 'r')
            r += s->cur_dmbps[j];
        else
            w += s->cur_dmbps[j];
    }
    spin_unlock_irqrestore(&vcbw_lock, flags);

    *r_dmbps = (u32)min_t(u64, r, 0xFFFFFFFFULL);
    *w_dmbps = (u32)min_t(u64, w, 0xFFFFFFFFULL);
    return true;
}

/* Per-JPEG-core DDR read/write bandwidth over the last window, in 0.1 MB/s.
 * core_idx 0..2 (a core of chip soc_idx) -> vesys jpgN counters at
 * cur_dmbps[2+2n] (r) / [3+2n] (w), matching vesys_offs[]/vesys_names[]
 * order (r_ve, w_jpg0, w_jpg0, ...).
 * Returns false when BWC is absent (non-MEDIA_V3) or not yet initialized. */
bool vc_bw_jpg_dmbps(int soc_idx, int core_idx, u32 *r_dmbps, u32 *w_dmbps)
{
    unsigned long flags;
    struct vcbw_sys *s;

    if (!vcbw_inited || soc_idx < 0 || soc_idx >= MAX_NUM_SOPHON_SOC ||
        core_idx < 0 || core_idx * 2 + 3 >= ARRAY_SIZE(vesys_offs))
        return false;

    s = &vcbw_sys_tab[soc_idx][0];
    spin_lock_irqsave(&vcbw_lock, flags);
    *r_dmbps = s->cur_dmbps[2 + core_idx * 2];
    *w_dmbps = s->cur_dmbps[3 + core_idx * 2];
    spin_unlock_irqrestore(&vcbw_lock, flags);
    return true;
}

/* Bring up the counters of chips 0..soc_cnt-1 (those already detected are
 * left alone). Called at probe (one chip; all the SoC has) and once more
 * whenever another chip is detected (vc_drv_set_socnum). */
int vc_bw_init(int soc_cnt)
{
    struct vcbw_sys *s;
    int soc, i, j;
    u32 ctrl, base;
    bool started = false;

    if (soc_cnt < 1)
        soc_cnt = 1;
    if (soc_cnt > MAX_NUM_SOPHON_SOC)
        soc_cnt = MAX_NUM_SOPHON_SOC;

    mutex_lock(&vcbw_init_lock);
    for (soc = 0; soc < soc_cnt; soc++) {
        if (vcbw_soc_inited[soc])
            continue;

        for (i = 0; i < VCBW_SYS_NUM; i++) {
            s = &vcbw_sys_tab[soc][i];
            if (i == 0) {
                base = VCBW_VESYS_BASE;
                s->offs = vesys_offs;
                s->names = vesys_names;
                s->cnt = ARRAY_SIZE(vesys_offs);
                s->ctrl_arm = VCBW_CTRL_CANON_VESYS;
            } else {
                base = VCBW_VDSYS_BASE(i - 1);
                s->offs = vdsys_offs;
                s->names = vdsys_names;
                s->cnt = ARRAY_SIZE(vdsys_offs);
                s->ctrl_arm = VCBW_CTRL_CANON_VDSYS;
            }
            s->soc_idx = soc;
            s->phys_base = base;
#ifdef PLATFORM_SOC
            s->regs = ioremap(base, 0x1000);
            if (!s->regs)
                goto err_map;
#else
            /* PCIe: the registers are reached through the BAR1 windows */
            s->regs = NULL;
#endif
        }

        for (i = 0; i < VCBW_SYS_NUM; i++) {
            s = &vcbw_sys_tab[soc][i];
            ctrl = vcbw_read(s, VCBW_REG_CTRL);
            if (ctrl)
                s->ctrl_arm = ctrl;   /* keep live domain-function bits */
            /* arm strictly via RMW from the register itself (see red-line
             * comment in vcbw_sample_sys: never blind-write the word) */
            vcbw_write(s, VCBW_REG_CTRL, ctrl & ~VCBW_BWC_EN);
            vcbw_write(s, VCBW_REG_CTRL, vcbw_read(s, VCBW_REG_CTRL) | VCBW_BWC_EN);
            for (j = 0; j < s->cnt; j++)
                s->last[j] = vcbw_read(s, s->offs[j]);
        }
        vcbw_soc_inited[soc] = true;
    }

    if (!vcbw_inited) {
        INIT_DEFERRABLE_WORK(&vcbw_work, vcbw_work_fn);
        started = true;
    }
    vcbw_inited = true;
    mutex_unlock(&vcbw_init_lock);

    if (started)
        schedule_delayed_work(&vcbw_work, msecs_to_jiffies(VCBW_WINDOW_MS));
    return 0;

#ifdef PLATFORM_SOC
    /* only the SoC maps the registers; on PCIe there is nothing to undo */
err_map:
    for (i = 0; i < VCBW_SYS_NUM; i++) {
        s = &vcbw_sys_tab[soc][i];
        if (s->regs) {
            iounmap(s->regs);
            s->regs = NULL;
        }
        s->cnt = 0;
    }
    mutex_unlock(&vcbw_init_lock);
    return -ENOMEM;
#endif
}

void vc_bw_exit(void)
{
    int soc, i;
    struct vcbw_sys *s;

    mutex_lock(&vcbw_init_lock);
    if (!vcbw_inited) {
        mutex_unlock(&vcbw_init_lock);
        return;
    }
    cancel_delayed_work_sync(&vcbw_work);
    for (soc = 0; soc < MAX_NUM_SOPHON_SOC; soc++) {
        if (!vcbw_soc_inited[soc])
            continue;
        for (i = 0; i < VCBW_SYS_NUM; i++) {
            s = &vcbw_sys_tab[soc][i];
            if (s->regs) {
                iounmap(s->regs);
                s->regs = NULL;
            }
            s->cnt = 0;
        }
        vcbw_soc_inited[soc] = false;
    }
    vcbw_inited = false;
    mutex_unlock(&vcbw_init_lock);
}

#else /* !MEDIA_V3 */

#include <linux/types.h>
bool vc_bw_sys_dmbps(int soc_idx, int sys_idx, u32 *r_dmbps, u32 *w_dmbps)
{
    return false;
}

bool vc_bw_jpg_dmbps(int soc_idx, int core_idx, u32 *r_dmbps, u32 *w_dmbps)
{
    return false;
}

int vc_bw_init(int soc_cnt)
{
    return 0;
}

void vc_bw_exit(void)
{
}

#endif /* MEDIA_V3 */
