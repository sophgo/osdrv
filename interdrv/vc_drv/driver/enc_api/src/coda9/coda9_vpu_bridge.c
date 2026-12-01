#include "vc_cfg.h"

#ifdef ENABLE_CODA988_ENC

#ifndef PLATFORM_ALIOS
#include <linux/slab.h>
#include <linux/dma-buf.h>
#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/clk.h>
#include <linux/interrupt.h>
#include <linux/bitops.h>
#include <linux/io.h>
#include <linux/moduleparam.h>
#include <linux/reset.h>
#endif

#include "coda9_vpu_bridge.h"
#include "vdi.h"
#include "vdi_osal.h"
#include "vpuapifunc.h"
#include "vpuapi.h"
#include "osal.h"
#include "vc_log.h"
#include "vc_cfg.h"
#include "drv_venc.h"
#include "vpu_dev.h"
#include "vpu_common.h"
#include "coda9_regdefine.h"
#include "coda9.h"
#include "vpuconfig.h"

#define CODA9_RESTORE_20260703 1

#define CODA9_PALLADIUM_COMMON_PHYS 0x82000000ULL
#define CODA9_DIAG_CODA_BASE 0x80000000ULL
#define CODA9_DIAG_CODA_END  0x90000000ULL
#define CODA9_DIAG_ION_BASE  0x82100000ULL
#define CODA9_DIAG_ION_END   0x86100000ULL
#define CODA9_DIAG_COMMON_BASE 0x82000000ULL
#define CODA9_DIAG_COMMON_END  0x82100000ULL
#define CODA9_DIAG_VERSION "pld-bmtest-run-20260716-04"
#define CODA9_DIAG_COMMON_USE_ION 0
#define CODA9_DIAG_WAIT_BULK_READS 0

#define VC_FAB_REG_4	0x10
#define VC_FAB_REG_9	0x24
#define VC_FAB_REG_30	0x30
#define VC_FAB_REG_34	0x34
#define VC_FAB_REG_44	0x44
#define CODA9_CLK_TOP_BASE	0x03002000
#define CODA9_CLK_TOP_SIZE	0x1000
#define CODA9_VPU_REG_BASE	0x0B010000
#define CODA9_CLK_REG_EN2	0x008
#define CODA9_CLK_REG_EN4	0x010
#define CODA9_CLK_REG_BYP0	0x030
#define CODA9_CLK_REG_AXI_DIV	0x0e4
#define CODA9_CLK_REG_VC_SRC0_DIV 0x0ec
#define CODA9_CLK_AXI_VIDEO_CODEC	BIT(8)
#define CODA9_CLK_VC_SRC0		BIT(9)
#define CODA9_CLK_H264C		BIT(10)
#define CODA9_CLK_APB_H264C		BIT(14)
#define CODA9_CLK_CFG_REG_VC		BIT(0)
#define CODA9_CLK_BYP_AXI_VIDEO_CODEC	BIT(26)
#define CODA9_CLK_BYP_VC_SRC0		BIT(27)
#define VC_FAB_MMU_CTRL		0x40
#define CODA9_TOP_RESET_BASE	0x03003000
#define CODA9_TOP_RESET_SIZE	0x100
#define CODA9_SOFT_RSTN_0	0x00
#define CODA9_SOFT_RSTN_2	0x08
#define CODA9_RSTN_H264C	BIT(3)
#define CODA9_RSTN_VCSYS	BIT(31)
#define CODA9_VPU_REG_LAST	0x23fc
#define CODA9_VC_FAB_REG_LAST	0x00fc
#define CODA9_VC_SBM_REG_LAST	0x00fc
#define CODA9_VC_MMU_REG_LAST	0x03fc
#define CODA9_TOP_CLK_REG_LAST	0x0ffc
#define CODA9_TOP_RESET_REG_LAST	0x00fc

static unsigned long g_coda9_inst_mask;
static bool g_coda9_vc_fab_initialized;
static bool g_coda9_bmtest_clocks_prepared;
static bool g_coda9_adapter_initialized;
#ifndef PLATFORM_ALIOS
static void __iomem *g_coda9_vpu_reg_base;
#endif
static void __iomem *g_coda9_clk_top_dbg;
static void __iomem *g_coda9_top_reset_dbg;
/* PLD UART console output can stall the VENC caller.  Keep verbose clock and
 * fabric traces opt-in; sequence state is exposed through module parameters. */
static bool coda9_console_trace;
module_param_named(coda9_console_trace, coda9_console_trace, bool, 0644);
MODULE_PARM_DESC(coda9_console_trace,
		 "Enable verbose synchronous CODA9 clock/fabric console tracing");

static bool coda9_pre_poll_dump;
module_param_named(coda9_pre_poll_dump, coda9_pre_poll_dump, bool, 0644);
MODULE_PARM_DESC(coda9_pre_poll_dump,
		 "Dump VPU/VC_FAB/SBM/MMU before ENC_SEQ_INIT RUN_COMMAND (slow on PLD)");

static unsigned int coda9_bmtest_mask = CODA9_BMTEST_ALIGN_VCFAB;
module_param_named(coda9_bmtest_mask, coda9_bmtest_mask, uint, 0644);
MODULE_PARM_DESC(coda9_bmtest_mask,
		 "bmtest alignment: bit0 raw clocks, bit1 H264 remap off, bit2 line-buffer IRQ off, bit3 VC_FAB, bit4 encoder parameter profile, bit5 frame-memory control; default bit 3 only (bit0 is Palladium-only: on EVB the CCF clock bundle owns the VC clocks and bit0 must stay off)");

static unsigned int coda9_sec_axi_mask =
	CODA9_SEC_AXI_BIT | CODA9_SEC_AXI_IP |
	CODA9_SEC_AXI_DBK_Y | CODA9_SEC_AXI_DBK_C;
module_param_named(coda9_sec_axi_mask, coda9_sec_axi_mask, uint, 0644);
MODULE_PARM_DESC(coda9_sec_axi_mask,
		 "Coda9 secondary AXI SRAM mask: bit0 BIT, bit1 IP, bit2 DBK-Y, bit3 DBK-C, bit4 OVL, bit5 BTP; default 0x0f for H.264 validation");

static unsigned int coda9_diag_stage;
static unsigned int coda9_diag_poll;
static unsigned int coda9_diag_busy;
static unsigned int coda9_diag_pc;
static unsigned int coda9_diag_int_sts;
static unsigned int coda9_diag_int_reason;
static unsigned int coda9_diag_seq_success;
module_param_named(coda9_diag_stage, coda9_diag_stage, uint, 0444);
module_param_named(coda9_diag_poll, coda9_diag_poll, uint, 0444);
module_param_named(coda9_diag_busy, coda9_diag_busy, uint, 0444);
module_param_named(coda9_diag_pc, coda9_diag_pc, uint, 0444);
module_param_named(coda9_diag_int_sts, coda9_diag_int_sts, uint, 0444);
module_param_named(coda9_diag_int_reason, coda9_diag_int_reason, uint, 0444);
module_param_named(coda9_diag_seq_success, coda9_diag_seq_success, uint, 0444);
MODULE_PARM_DESC(coda9_diag_stage, "Last nonblocking CODA9 sequence stage");
MODULE_PARM_DESC(coda9_diag_poll, "Poll index captured at the last CODA9 stage");
MODULE_PARM_DESC(coda9_diag_busy, "BIT_BUSY_FLAG captured at the last CODA9 wait snapshot");
MODULE_PARM_DESC(coda9_diag_pc, "BIT_CUR_PC captured at the last CODA9 wait snapshot");
MODULE_PARM_DESC(coda9_diag_int_sts, "BIT_INT_STS captured at the last CODA9 wait snapshot");
MODULE_PARM_DESC(coda9_diag_int_reason, "BIT_INT_REASON captured at the last CODA9 wait snapshot");
MODULE_PARM_DESC(coda9_diag_seq_success, "RET_ENC_SEQ_END_SUCCESS captured at the last CODA9 wait snapshot");

#define coda9_trace(fmt, ...) \
	do { \
		if (READ_ONCE(coda9_console_trace)) \
			pr_info(fmt, ##__VA_ARGS__); \
	} while (0)

/*
 * Runtime-switchable clk gating trace (default off; this path runs on
 * every VPU command).  Enable with:
 *   echo 1 > /sys/module/cv190x_vc_drv/parameters/coda9_clk_trace
 * Each line shows: request (enable/disable), VDI cache short-circuit
 * (CACHED, no hardware action), Palladium keep-clocks path (PLD), or the
 * real bundle transition, plus the CCF enable counts of the three venc
 * clocks after the operation (via clk_get_rate-less debug reads).
 */
/* Non-static: vdi.c's vdi_set_clock_gate() logs share this flag via extern;
 * both objects link into the same cv190x_vc_drv.ko so no export is needed. */
bool coda9_clk_trace;
module_param_named(coda9_clk_trace, coda9_clk_trace, bool, 0644);
MODULE_PARM_DESC(coda9_clk_trace,
		 "Trace every coda9 EnterVcodecLock/LeaveVcodecLock clock gate");

/* Hold the venc bundle for the whole coda9 session (DEFAULT).  Every
 * on-target attempt to let a clock-disable actually reach the hardware has
 * hard-wedged the machine at the gate write itself (4/4 runs: per-frame
 * leave, last-frame tail, close path) - the CCF gate write never returned,
 * i.e. the codec-domain AXI bridge deadlocks when its bus clock drops with
 * in-flight traffic.  This also matches the framework contract documented
 * in vpu_manager.c: "coda9 cannot gate per frame, so the adapter holds the
 * venc bundle for its whole session" - the old ko's bundle refcount leak
 * accidentally enforced exactly this and was stable for years.  Enable-
 * direction requests still run normally.  The PM suspend path is NOT
 * affected: vpu_pm_gate_domain() drains all work and calls
 * vc_clk_bundle_pm_gate() directly, bypassing this switch.  Set
 * coda9_skip_clk_disable=0 only for future gating experiments. */
bool coda9_skip_clk_disable = true;
module_param_named(coda9_skip_clk_disable, coda9_skip_clk_disable, bool, 0644);
MODULE_PARM_DESC(coda9_skip_clk_disable,
		 "DIAGNOSTIC: hold venc clocks on, log disable requests only");

static void __iomem *coda9_vpu_reg_base(void)
{
#ifdef PLATFORM_ALIOS
	return (void __iomem *)CODA9_VPU_REG_BASE;
#else
	return READ_ONCE(g_coda9_vpu_reg_base);
#endif
}

static int coda9_map_vpu_registers(void)
{
#ifndef PLATFORM_ALIOS
	if (!g_coda9_vpu_reg_base)
		g_coda9_vpu_reg_base = ioremap(CODA9_VPU_REG_BASE,
					      VPU_BIT_REG_SIZE);
	if (!g_coda9_vpu_reg_base) {
		pr_err("CODA9_TRACE: ioremap VPU registers failed phys=0x%x size=0x%x\n",
		       CODA9_VPU_REG_BASE, VPU_BIT_REG_SIZE);
		return -ENOMEM;
	}
#endif
	return 0;
}

static void coda9_unmap_vpu_registers(void)
{
#ifndef PLATFORM_ALIOS
	if (g_coda9_vpu_reg_base) {
		iounmap(g_coda9_vpu_reg_base);
		WRITE_ONCE(g_coda9_vpu_reg_base, NULL);
	}
#endif
}

extern int sbm_combo_clk_enable(void);
extern int sbm_combo_clk_disable(void);
extern bool sbm_combo_clk_available(void);

/*
 * Kernel-side firmware (bitcode) cache.
 *
 * LoadFirmware() reads the BIT firmware from the filesystem into a vmalloc
 * buffer, which initEncOneFrame() frees right after VPU_InitWithBitcode().
 * After a system suspend the clocks are gated and the BIT core loses its
 * code; resume must re-download the firmware. At that point userspace is
 * frozen, so the file cannot be re-read: keep the first successfully seen
 * bitcode here for the lifetime of the module.
 */
static Uint16 *g_coda9_bitcode;
static Uint32 g_coda9_bitcode_size;

void coda9_cache_bitcode(const Uint16 *code, Uint32 size_in_word)
{
	if (!code || !size_in_word)
		return;
	if (g_coda9_bitcode)
		return;

	g_coda9_bitcode = osal_vmalloc(size_in_word * sizeof(Uint16));
	if (!g_coda9_bitcode) {
		pr_err("CODA9_PM: bitcode cache alloc failed (%u words)\n",
		       size_in_word);
		return;
	}
	osal_memcpy((void *)g_coda9_bitcode, (const void *)code,
		    size_in_word * sizeof(Uint16));
	g_coda9_bitcode_size = size_in_word;
	pr_info("CODA9_PM: bitcode cached (%u words)\n", size_in_word);
}

bool coda9_enc_adapter_bitcode_ready(void)
{
	return g_coda9_bitcode && g_coda9_bitcode_size;
}

int coda9_enc_adapter_suspend(void)
{
	return coda9_vpu_adapter_suspend();
}

/*
 * Full firmware re-download for PM resume.
 *
 * Must be called after coda9_vpu_adapter_resume() restored clocks/fabric,
 * with no encoder open (channels re-open afterwards and their START ioctl
 * re-runs cviInitEncoder(), which needs the firmware already alive).
 */
int coda9_enc_adapter_resume(void)
{
	RetCode ret;
	int bridge_ret;

	if (!READ_ONCE(g_coda9_adapter_initialized)) {
		pr_info("CODA9_PM: adapter not initialized, resume fw skipped\n");
		return 0;
	}

	if (!coda9_enc_adapter_bitcode_ready()) {
		pr_err("CODA9_PM: no cached bitcode, cannot re-download firmware\n");
		return -1;
	}

	bridge_ret = coda9_vpu_adapter_resume();
	if (bridge_ret)
		return bridge_ret;

	ret = VPU_InitWithBitcode(0, g_coda9_bitcode, g_coda9_bitcode_size);
	if (ret != RETCODE_SUCCESS && ret != RETCODE_CALLED_BEFORE) {
		pr_err("CODA9_PM: firmware re-download failed ret=%d\n", ret);
		return -1;
	}

	pr_info("CODA9_PM: firmware re-downloaded (%u words)\n",
		g_coda9_bitcode_size);
	return 0;
}

int coda9_bmtest_align_enabled(unsigned int feature)
{
	return !!(READ_ONCE(coda9_bmtest_mask) & feature);
}

unsigned int coda9_get_sec_axi_mask(void)
{
	return READ_ONCE(coda9_sec_axi_mask) & CODA9_SEC_AXI_MASK_ALL;
}

bool coda9_diag_pre_poll_dump_enabled(void)
{
	return READ_ONCE(coda9_pre_poll_dump);
}

static int coda9_bmtest_prepare_clocks(void)
{
	u32 en2_before, en2_after;
	u32 en4_before, en4_after;
	u32 byp_before, byp_after;
	u32 axi_div_before, axi_div_after;
	u32 vc_div_before, vc_div_after;
	u32 required_en2 = CODA9_CLK_AXI_VIDEO_CODEC | CODA9_CLK_VC_SRC0 |
		CODA9_CLK_H264C | CODA9_CLK_APB_H264C;

	if (!coda9_bmtest_align_enabled(CODA9_BMTEST_ALIGN_CLOCKS))
		return 0;
	if (READ_ONCE(g_coda9_bmtest_clocks_prepared))
		return 0;

	if (!g_coda9_clk_top_dbg)
		g_coda9_clk_top_dbg = ioremap(CODA9_CLK_TOP_BASE,
					       CODA9_CLK_TOP_SIZE);
	if (!g_coda9_clk_top_dbg)
		return -ENOMEM;

	en2_before = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_EN2);
	en4_before = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_EN4);
	byp_before = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_BYP0);
	axi_div_before = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_AXI_DIV);
	vc_div_before = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_VC_SRC0_DIV);

	writel(en2_before | required_en2,
	       g_coda9_clk_top_dbg + CODA9_CLK_REG_EN2);
	writel(en4_before | CODA9_CLK_CFG_REG_VC,
	       g_coda9_clk_top_dbg + CODA9_CLK_REG_EN4);
	writel(byp_before & ~(CODA9_CLK_BYP_AXI_VIDEO_CODEC |
			      CODA9_CLK_BYP_VC_SRC0),
	       g_coda9_clk_top_dbg + CODA9_CLK_REG_BYP0);
	wmb();

	en2_after = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_EN2);
	en4_after = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_EN4);
	byp_after = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_BYP0);
	axi_div_after = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_AXI_DIV);
	vc_div_after = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_VC_SRC0_DIV);

	coda9_trace("CODA9_BMTEST: clocks en2=%08x->%08x en4=%08x->%08x byp0=%08x->%08x axi_div=%08x->%08x vc_div=%08x->%08x\n",
		en2_before, en2_after, en4_before, en4_after,
		byp_before, byp_after, axi_div_before, axi_div_after,
		vc_div_before, vc_div_after);

	if ((en2_after & required_en2) != required_en2 ||
	    !(en4_after & CODA9_CLK_CFG_REG_VC) ||
	    (byp_after & (CODA9_CLK_BYP_AXI_VIDEO_CODEC |
			  CODA9_CLK_BYP_VC_SRC0)) ||
	    axi_div_after != axi_div_before ||
	    vc_div_after != vc_div_before) {
		pr_err("CODA9_BMTEST: clock alignment verification failed\n");
		return -EIO;
	}

	WRITE_ONCE(g_coda9_bmtest_clocks_prepared, true);
	return 0;
}

static int coda9_disable_h264_remap_at(void __iomem *reg_top,
					const char *tag, unsigned int shift)
{
	u32 before, after;
	u32 mmu_mask = 0x3u << shift;

	if (!reg_top)
		return -ENODEV;

	before = readl(reg_top + VC_FAB_MMU_CTRL);
	/* AR_MMU_DISABLE is encoded as 3, not 0.  Keep mode/page fields intact. */
	after = (before & ~mmu_mask) | (AR_MMU_DISABLE << shift);
	writel(after, reg_top + VC_FAB_MMU_CTRL);
	wmb();
	after = readl(reg_top + VC_FAB_MMU_CTRL);
	coda9_trace("CODA9_REMAP[%s]: VC_FAB_MMU_CTRL=0x%08x->0x%08x "
		"(H264 remap temporarily disabled for encoder setup)\n",
		tag ? tag : "unknown", before, after);

	if (((after >> shift) & 0x3u) != AR_MMU_DISABLE) {
		pr_err("CODA9_REMAP[%s]: H264 remap disable verification failed\n",
			tag ? tag : "unknown");
		return -EIO;
	}

	return 0;
}

static int coda9_bmtest_disable_h264_remap(void __iomem *reg_top)
{
	if (!coda9_bmtest_align_enabled(CODA9_BMTEST_ALIGN_REMAP))
		return 0;

	return coda9_disable_h264_remap_at(reg_top, "adapter_init", 16);
}

int coda9_disable_h264_addr_remap(int productId)
{
	unsigned int shift = productId == PRODUCT_ID_420L ? 16 : 0;

	return coda9_disable_h264_remap_at(g_vepu_io_info ?
					      g_vepu_io_info->reg_top : NULL,
					      "enc_seq_init", shift);
}

void coda9_diag_mark(unsigned int stage)
{
	WRITE_ONCE(coda9_diag_stage, stage);
}

static __maybe_unused void coda9_diag_capture(unsigned int stage,
					      unsigned int poll)
{
	WRITE_ONCE(coda9_diag_poll, poll);
	WRITE_ONCE(coda9_diag_busy, vdi_read_register(0, BIT_BUSY_FLAG));
	WRITE_ONCE(coda9_diag_pc, vdi_read_register(0, BIT_CUR_PC));
	WRITE_ONCE(coda9_diag_int_sts, vdi_read_register(0, BIT_INT_STS));
	WRITE_ONCE(coda9_diag_int_reason, vdi_read_register(0, BIT_INT_REASON));
	WRITE_ONCE(coda9_diag_seq_success,
		   vdi_read_register(0, RET_ENC_SEQ_END_SUCCESS));
	coda9_diag_mark(stage);
}

static void coda9_dump_clk_top_state(const char *tag)
{
	u32 en2;
	u32 en4;

	if (!READ_ONCE(coda9_console_trace))
		return;

	if (!g_coda9_clk_top_dbg)
		g_coda9_clk_top_dbg = ioremap(CODA9_CLK_TOP_BASE,
					       CODA9_CLK_TOP_SIZE);
	if (!g_coda9_clk_top_dbg) {
		pr_err("CODA9_TRACE: clk_top[%s] ioremap failed base=0x%x\n",
			tag ? tag : "unknown", CODA9_CLK_TOP_BASE);
		return;
	}

	en2 = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_EN2);
	en4 = readl(g_coda9_clk_top_dbg + CODA9_CLK_REG_EN4);
	coda9_trace("CODA9_TRACE: clk_top[%s] en2=0x%08x axi_video_codec(bit8)=%u vc_src0(bit9)=%u h264c(bit10)=%u apb_h264c(bit14)=%u en4=0x%08x cfg_reg_vc(bit0)=%u\n",
		tag ? tag : "unknown",
		en2, !!(en2 & CODA9_CLK_AXI_VIDEO_CODEC),
		!!(en2 & CODA9_CLK_VC_SRC0),
		!!(en2 & CODA9_CLK_H264C),
		!!(en2 & CODA9_CLK_APB_H264C),
		en4, !!(en4 & CODA9_CLK_CFG_REG_VC));
}

static void __iomem *coda9_get_top_reset_base(const char *tag)
{
	if (!g_coda9_top_reset_dbg)
		g_coda9_top_reset_dbg = ioremap(CODA9_TOP_RESET_BASE,
						 CODA9_TOP_RESET_SIZE);
	if (!g_coda9_top_reset_dbg) {
		pr_err("CODA9_TRACE: top_reset[%s] ioremap failed base=0x%x\n",
			tag ? tag : "unknown", CODA9_TOP_RESET_BASE);
		return NULL;
	}

	return g_coda9_top_reset_dbg;
}

static void coda9_dump_top_reset_state(const char *tag)
{
	void __iomem *top_reset;
	u32 soft0;
	u32 soft2;

	if (!READ_ONCE(coda9_console_trace))
		return;

	top_reset = coda9_get_top_reset_base(tag);
	if (!top_reset)
		return;

	soft0 = readl(top_reset + CODA9_SOFT_RSTN_0);
	soft2 = readl(top_reset + CODA9_SOFT_RSTN_2);
	coda9_trace("CODA9_TRACE: top_reset[%s] SOFT_RSTN_0=0x%08x h264c(bit3)=%u SOFT_RSTN_2=0x%08x vcsys(bit31)=%u\n",
		tag ? tag : "unknown",
		soft0, !!(soft0 & CODA9_RSTN_H264C),
		soft2, !!(soft2 & CODA9_RSTN_VCSYS));
}

/* Deassert the VPU top-level software reset so the BIT core comes out of
 * reset and its registers (product_code @0x1044 etc.) read back correctly.
 * SOFT_RSTN_0 bit3 = h264c, SOFT_RSTN_2 bit31 = vcsys.  Both must be set.
 * On Palladium the bootrom/FPGA init handles this; on EVB real silicon the
 * driver must do it, otherwise vdi_read_register() returns 0 and vdi_init
 * fails with "Unknown product id 0x00000000".
 * Non-static: resume must redo this after the platform may have reset it. */
int coda9_deassert_vpu_reset(void)
{
	void __iomem *top_reset;
	u32 soft0, soft2, need0, need2;

	top_reset = coda9_get_top_reset_base("deassert");
	if (!top_reset)
		return -ENOMEM;

	soft0 = readl(top_reset + CODA9_SOFT_RSTN_0);
	soft2 = readl(top_reset + CODA9_SOFT_RSTN_2);

	need0 = soft0 | CODA9_RSTN_H264C;
	need2 = soft2 | CODA9_RSTN_VCSYS;

	writel(need0, top_reset + CODA9_SOFT_RSTN_0);
	writel(need2, top_reset + CODA9_SOFT_RSTN_2);
	wmb();

	soft0 = readl(top_reset + CODA9_SOFT_RSTN_0);
	soft2 = readl(top_reset + CODA9_SOFT_RSTN_2);
	coda9_trace("CODA9_TRACE: top_reset[deassert] SOFT_RSTN_0=0x%08x h264c(bit3)=%u SOFT_RSTN_2=0x%08x vcsys(bit31)=%u\n",
		soft0, !!(soft0 & CODA9_RSTN_H264C),
		soft2, !!(soft2 & CODA9_RSTN_VCSYS));

	if (!(soft0 & CODA9_RSTN_H264C) || !(soft2 & CODA9_RSTN_VCSYS)) {
		pr_err("CODA9_TRACE: top_reset deassert verify failed\n");
		return -EIO;
	}

	return 0;
}

static int coda9_clk_enabled(osal_clk *clk)
{
	return clk ? osal_clk_is_enabled(clk) : -1;
}

static void coda9_dump_extra_clk_state(const char *tag, struct dev_info *io_info)
{
	if (!READ_ONCE(coda9_console_trace))
		return;

	if (!io_info)
		return;

	coda9_trace("CODA9_TRACE: local_clk[%s] vc_src0=%px/%d ve_apb=%px/%d h264c=%px/%d keep_on=%d\n",
		tag ? tag : "unknown",
		io_info->clk, coda9_clk_enabled(io_info->clk),
		io_info->vpu_apb_clk, coda9_clk_enabled(io_info->vpu_apb_clk),
		io_info->h264c_clk, coda9_clk_enabled(io_info->h264c_clk),
		io_info->keep_clocks_on);
}

static __maybe_unused void
coda9_dump_bridge_state(const char *tag, struct dev_info *io_info, int deep)
{
	if (!READ_ONCE(coda9_console_trace))
		return;

	if (!tag)
		tag = "unknown";

	coda9_dump_clk_top_state(tag);
	coda9_dump_top_reset_state(tag);

	if (!io_info) {
		coda9_trace("CODA9_TRACE: bridge[%s] io=NULL\n", tag);
		return;
	}

	coda9_trace("CODA9_TRACE: bridge[%s] io=%px coda9_reg=%px vepu_reg=%px top=%px sbm=%px mmu=%px irq=%d sbm_irq=%d clk=%px apb=%px deep=%d\n",
		tag, io_info, (void *)CODA9_VPU_REG_BASE, io_info->reg_base,
		io_info->reg_top,
		io_info->sbm_reg_base, io_info->mmu_reg_base,
		io_info->vpu_irq, io_info->sbm_irq, io_info->clk,
		io_info->vpu_apb_clk, deep);

	if (!deep)
		return;

	coda9_dump_extra_clk_state(tag, io_info);

	coda9_trace("CODA9_TRACE: bridge[%s] clk_en=%d apb_en=%d\n",
		tag,
		io_info->clk ? osal_clk_is_enabled(io_info->clk) : -1,
		io_info->vpu_apb_clk ? osal_clk_is_enabled(io_info->vpu_apb_clk) : -1);

	if (io_info->reg_top) {
		coda9_trace("CODA9_TRACE: bridge[%s] vc_fab REG4=0x%08x REG9=0x%08x REG30=0x%08x REG34=0x%08x REG44=0x%08x\n",
			tag,
			readl(io_info->reg_top + VC_FAB_REG_4),
			readl(io_info->reg_top + VC_FAB_REG_9),
			readl(io_info->reg_top + VC_FAB_REG_30),
			readl(io_info->reg_top + VC_FAB_REG_34),
			readl(io_info->reg_top + VC_FAB_REG_44));
	}

	if (io_info->sbm_reg_base) {
		coda9_trace("CODA9_TRACE: bridge[%s] sbm[00]=0x%08x sbm[04]=0x%08x sbm[08]=0x%08x sbm[0c]=0x%08x\n",
			tag,
			readl(io_info->sbm_reg_base + 0x00),
			readl(io_info->sbm_reg_base + 0x04),
			readl(io_info->sbm_reg_base + 0x08),
			readl(io_info->sbm_reg_base + 0x0c));
	}
}

void coda9_diag_dump_pre_seq_snapshot(const char *tag)
{
	struct dev_info *io_info = g_vepu_io_info;

	if (!READ_ONCE(coda9_console_trace))
		return;

	if (!tag)
		tag = "unknown";

	if (!io_info) {
		coda9_trace("CODA9_PRE_SEQ[%s]: io_info=NULL\n", tag);
		return;
	}

	coda9_trace("CODA9_PRE_SEQ[%s]: common_use_ion=%d reg_top=%px sbm=%px mmu=%px\n",
		tag, CODA9_DIAG_COMMON_USE_ION, io_info->reg_top,
		io_info->sbm_reg_base, io_info->mmu_reg_base);

	if (io_info->reg_top) {
		coda9_trace("CODA9_PRE_SEQ[%s]: vc_fab REG4=0x%08x REG9=0x%08x REG30=0x%08x REG34=0x%08x REG40=0x%08x REG44=0x%08x\n",
			tag,
			readl(io_info->reg_top + VC_FAB_REG_4),
			readl(io_info->reg_top + VC_FAB_REG_9),
			readl(io_info->reg_top + 0x30),
			readl(io_info->reg_top + 0x34),
			readl(io_info->reg_top + 0x40),
			readl(io_info->reg_top + 0x44));
	}

	if (io_info->sbm_reg_base) {
		coda9_trace("CODA9_PRE_SEQ[%s]: sbm[00]=0x%08x [04]=0x%08x [08]=0x%08x [0c]=0x%08x [78]=0x%08x [7c]=0x%08x\n",
			tag,
			readl(io_info->sbm_reg_base + 0x00),
			readl(io_info->sbm_reg_base + 0x04),
			readl(io_info->sbm_reg_base + 0x08),
			readl(io_info->sbm_reg_base + 0x0c),
			readl(io_info->sbm_reg_base + 0x78),
			readl(io_info->sbm_reg_base + 0x7c));
		coda9_trace("CODA9_PRE_SEQ[%s]: sbm[80]=0x%08x [88]=0x%08x [90]=0x%08x [94]=0x%08x\n",
			tag,
			readl(io_info->sbm_reg_base + 0x80),
			readl(io_info->sbm_reg_base + 0x88),
			readl(io_info->sbm_reg_base + 0x90),
			readl(io_info->sbm_reg_base + 0x94));
	}

	if (io_info->mmu_reg_base) {
		coda9_trace("CODA9_PRE_SEQ[%s]: mmu[00]=0x%08x [04]=0x%08x [08]=0x%08x [0c]=0x%08x [40]=0x%08x\n",
			tag,
			readl(io_info->mmu_reg_base + 0x00),
			readl(io_info->mmu_reg_base + 0x04),
			readl(io_info->mmu_reg_base + 0x08),
			readl(io_info->mmu_reg_base + 0x0c),
			readl(io_info->mmu_reg_base + 0x40));
	}
}

static void coda9_diag_dump_mmio_range(const char *name, const char *tag,
					       void __iomem *base, u32 last)
{
	u32 off;

	if (!base) {
		coda9_trace("CODA9_PRE_POLL_%s[%s]: unavailable\n", name, tag);
		return;
	}

	coda9_trace("CODA9_PRE_POLL_%s[%s]: range=0x0000-0x%04x\n",
		name, tag, last);
	for (off = 0; off <= last; off += 0x10) {
		coda9_trace("CODA9_PRE_POLL_%s[%s] off=0x%04x: %08x %08x %08x %08x\n",
			name, tag, off,
			readl(base + off), readl(base + off + 0x4),
			readl(base + off + 0x8), readl(base + off + 0xc));
	}
}

void coda9_diag_dump_pre_run_registers(const char *tag)
{
	struct dev_info *io_info = g_vepu_io_info;

	if (!tag)
		tag = "unknown";

	coda9_trace("CODA9_PRE_POLL_BEGIN[%s]: before BIT_RUN_COMMAND\n", tag);
	if (!io_info) {
		coda9_trace("CODA9_PRE_POLL_ABORT[%s]: io_info=NULL\n", tag);
		return;
	}

	/* These ranges match the bmtest pre-poll dump exactly. */
	coda9_diag_dump_mmio_range("VPU", tag,
					   coda9_vpu_reg_base(),
					   CODA9_VPU_REG_LAST);
	coda9_diag_dump_mmio_range("VCFAB", tag, io_info->reg_top,
					   CODA9_VC_FAB_REG_LAST);
	coda9_diag_dump_mmio_range("SBM", tag, io_info->sbm_reg_base,
					   CODA9_VC_SBM_REG_LAST);
	coda9_diag_dump_mmio_range("MMU", tag, io_info->mmu_reg_base,
					   CODA9_VC_MMU_REG_LAST);
	coda9_trace("CODA9_PRE_POLL_END[%s]: all pre-run register reads completed\n",
		tag);
}

static int coda9_vc_fab_init_for_enc(void __iomem *reg_top)
{
	u32 reg4, reg9, reg30, reg34, reg44;
	u32 val;

	if (!reg_top)
		return -ENODEV;
	if (READ_ONCE(g_coda9_vc_fab_initialized))
		return 0;

	/* bmtest coda988_test.c skipped REG4 bit0 (VC SRAM enable) because the
	 * Palladium platform leaves VC SRAM enabled by default. On EVB real
	 * silicon the VPU BIT register block (0xb020000) reads back all-zero
	 * unless VC SRAM is explicitly enabled here, so we set bit0 too. */

	val = readl(reg_top + VC_FAB_REG_9);
	val |= BIT(0);          /* reg_en_h264_codec */
	writel(val, reg_top + VC_FAB_REG_9);

	val = readl(reg_top + VC_FAB_REG_4);
	val &= ~BIT(0);         /* disable CPU access to VC SRAM */
	val |= BIT(2);          /* reg_vc_sm_soft_rstn */
	val |= BIT(3);          /* reg_ip_aclk_en_force */
	val &= ~BIT(1);         /* reg_vc_bsram_stop = 0 */
	val |= BIT(15);         /* reg_busy_disable */
	writel(val, reg_top + VC_FAB_REG_4);

	val = readl(reg_top + VC_FAB_REG_30);
	val |= BIT(0);          /* reg_dis_fab_lp_opt */
	writel(val, reg_top + VC_FAB_REG_30);

	writel(0, reg_top + VC_FAB_REG_34); /* reg_h264_cg_dis */

	val = readl(reg_top + VC_FAB_REG_44);
	val |= BIT(0);          /* reg_h264_sbm_cg_en */
	val &= ~(0x7u << 8);    /* reg_h264_sbm_cg_div = 0 */
	writel(val, reg_top + VC_FAB_REG_44);
	writel(val | BIT(4), reg_top + VC_FAB_REG_44);
	writel(val, reg_top + VC_FAB_REG_44);

	reg4 = readl(reg_top + VC_FAB_REG_4);
	reg9 = readl(reg_top + VC_FAB_REG_9);
	reg30 = readl(reg_top + VC_FAB_REG_30);
	reg34 = readl(reg_top + VC_FAB_REG_34);
	reg44 = readl(reg_top + VC_FAB_REG_44);
	/* CPU VC-SRAM access must remain disabled after fabric setup. */
	if ((reg4 & (BIT(2) | BIT(3) | BIT(15))) !=
	    (BIT(2) | BIT(3) | BIT(15)) ||
	    (reg4 & (BIT(0) | BIT(1))) || !(reg9 & BIT(0)) ||
	    !(reg30 & BIT(0)) ||
	    reg34 != 0 || !(reg44 & BIT(0)) || (reg44 & (0x7u << 8))) {
		pr_err("CODA9_VCFAB: init verify failed REG4=0x%08x REG9=0x%08x REG30=0x%08x REG34=0x%08x REG44=0x%08x\n",
		       reg4, reg9, reg30, reg34, reg44);
		return -EIO;
	}

	WRITE_ONCE(g_coda9_vc_fab_initialized, true);
	coda9_trace("CODA9_VCFAB: initialized REG4=0x%08x REG9=0x%08x REG30=0x%08x REG34=0x%08x REG44=0x%08x\n",
		reg4, reg9, reg30, reg34, reg44);
	return 0;
}

/* Reference to vc_drv's global device info - declared in vpu_dev.h/vpu_common.h */

/* ---- VDI extern function implementations ---- */
/* These bridge coda988's VDI layer to vc_drv's kernel infrastructure.
 * In the original coda988_drv, these were provided by cvi_vc_drv.c through
 * a /dev/vcodec kernel driver using ioctl. Since we're integrating directly
 * into vc_drv's kernel module, we bypass the device node and access
 * hardware directly through vc_drv's already-mapped resources. */

static int coda9_diag_addr_in_range(unsigned long long addr, unsigned int size,
					   unsigned long long start,
					   unsigned long long end)
{
	return addr >= start && size <= end - start && addr + size <= end;
}

static void coda9_diag_dump_addr(const char *name, unsigned long long addr,
					unsigned int size)
{
	coda9_trace("CODA9_ADDR: %s addr=0x%llx size=0x%x coda_range=%d ion_range=%d common_reserved_range=%d\n",
		name, addr, size,
		coda9_diag_addr_in_range(addr, size, CODA9_DIAG_CODA_BASE,
					 CODA9_DIAG_CODA_END),
		coda9_diag_addr_in_range(addr, size, CODA9_DIAG_ION_BASE,
					 CODA9_DIAG_ION_END),
		coda9_diag_addr_in_range(addr, size, CODA9_DIAG_COMMON_BASE,
					 CODA9_DIAG_COMMON_END));
}

int vpu_get_common_memory(vpudrv_buffer_t *vdb)
{
	if (!vdb)
		return -1;

	if (!vdb->size)
		vdb->size = SIZE_COMMON;

	if (g_vepu_io_info && g_vepu_io_info->coda9_common_phys &&
	    g_vepu_io_info->coda9_common_size >= vdb->size) {
		vdb->phys_addr = g_vepu_io_info->coda9_common_phys;
		vdb->base = g_vepu_io_info->coda9_common_phys;
		coda9_trace("CODA9_TRACE: using DT common memory\n");
	} else {
		vdb->phys_addr = CODA9_PALLADIUM_COMMON_PHYS;
		vdb->base = CODA9_PALLADIUM_COMMON_PHYS;
		pr_warn("CODA9_TRACE: coda9-common DT resource missing; falling back to PLD address 0x%llx\n",
			(unsigned long long)CODA9_PALLADIUM_COMMON_PHYS);
	}
	vdb->virt_addr = 0;
	coda9_trace("CODA9_TRACE: common memory phys=0x%llx size=0x%x\n",
		(unsigned long long)vdb->phys_addr, vdb->size);
	coda9_diag_dump_addr("common", (unsigned long long)vdb->phys_addr,
			      vdb->size);

	return 0;
}

int vpu_release_common_memory(vpudrv_buffer_t *p_vdb)
{
	/* Common memory is managed by VDI's mm.c allocator, not by us */
	return 0;
}

/* Coda9 owns the VPU completion IRQ.  The generic VEPU handler uses a
 * different register protocol and is not registered with CODA9 enabled. */
static osal_wait g_coda9_int_wait;
static bool g_coda9_irq_registered;
static bool g_coda9_irq_ready;
static u32 g_coda9_irq_reason;
/* Mirror of the physical venc-bundle state, updated by the real on/off
 * transitions in vpu_set_clock_gate_ext().  The hardirq touches the codec
 * registers directly and cannot take the clock mutex, so it must refuse to
 * run its MMIO while the bundle is gated -- an unclocked readl on this bus
 * wedges the whole system. */
static bool g_coda9_clks_on;

static int coda9_irq_pending(const void *unused)
{
	(void)unused;
	return READ_ONCE(g_coda9_irq_reason) != 0;
}

static int coda9_vpu_irq_handler(int irq, void *param)
{
	struct dev_info *io_info = g_vepu_io_info;
	void __iomem *reg_base = coda9_vpu_reg_base();
	u32 int_sts;
	u32 int_reason;

	(void)irq;
	(void)param;

	if (!READ_ONCE(g_coda9_irq_ready) || !READ_ONCE(g_coda9_clks_on) ||
	    !io_info || !reg_base)
		return OSAL_IRQ_NONE;

	int_sts = readl(reg_base + BIT_INT_STS);
	if (!int_sts)
		return OSAL_IRQ_NONE;

	int_reason = readl(reg_base + BIT_INT_REASON);
	/* Deassert the level IRQ here.  The waiter clears BIT_INT_REASON after
	 * consuming the event, matching the Coda9 firmware handshake. */
	writel(1, reg_base + BIT_INT_CLEAR);
	if (!int_reason)
		return OSAL_IRQ_HANDLED;

	WRITE_ONCE(g_coda9_irq_reason, int_reason);
	osal_wait_wakeup(&g_coda9_int_wait);
	return OSAL_IRQ_HANDLED;
}

static int coda9_register_vpu_irq(void)
{
	struct dev_info *io_info = g_vepu_io_info;
	int ret;

	if (READ_ONCE(g_coda9_irq_registered))
		return 0;
	if (!io_info || !io_info->reg_base || io_info->vpu_irq < 0)
		return -ENODEV;

	ret = osal_irq_request(io_info->vpu_irq, coda9_vpu_irq_handler, NULL,
				       "coda9_vpu", &g_coda9_int_wait);
	if (ret) {
		pr_err("CODA9_TRACE: request VPU IRQ %d failed: %d\n",
		       io_info->vpu_irq, ret);
		return ret;
	}

	WRITE_ONCE(g_coda9_irq_registered, true);
	coda9_trace("CODA9_TRACE: IRQ bridge enabled on VPU IRQ %d\n",
		io_info->vpu_irq);
	return 0;
}

static void coda9_unregister_vpu_irq(void)
{
	if (READ_ONCE(g_coda9_irq_registered) && g_vepu_io_info)
		osal_irq_free(g_vepu_io_info->vpu_irq, &g_coda9_int_wait);
	WRITE_ONCE(g_coda9_irq_registered, false);
}

void coda9_prepare_vpu_irq_wait(void)
{
	void __iomem *reg_base;

	/* A command that timed out may finish after its caller returns.  Drop its
	 * cached completion and acknowledge the hardware before issuing a new
	 * command, so the next waiter cannot consume that stale event. */
	WRITE_ONCE(g_coda9_irq_reason, 0);
	if (!READ_ONCE(g_coda9_irq_ready))
		return;
	reg_base = coda9_vpu_reg_base();
	if (!reg_base)
		return;

	writel(0, reg_base + BIT_INT_REASON);
	writel(1, reg_base + BIT_INT_CLEAR);
	WRITE_ONCE(g_coda9_irq_reason, 0);
}

int vpu_wait_interrupt(vpudrv_intr_info_t *p_intr_info)
{
	if (!p_intr_info)
		return -1;
	if (!READ_ONCE(g_coda9_irq_registered))
		return -1;

	if (p_intr_info->timeout == OSAL_WAIT_FOREVER) {
		if (osal_wait_interruptible(&g_coda9_int_wait,
					    coda9_irq_pending, NULL))
			return -1;
	} else if (osal_wait_timeout_uninterruptible(&g_coda9_int_wait,
						       coda9_irq_pending, NULL,
						       p_intr_info->timeout) <= 0) {
		pr_err("CODA9_TRACE: VPU IRQ wait timed out after %d ms\n",
		       p_intr_info->timeout);
		return -1;
	}

	p_intr_info->intr_reason = READ_ONCE(g_coda9_irq_reason);
	WRITE_ONCE(g_coda9_irq_reason, 0);
	p_intr_info->intr_tv_sec = 0;
	p_intr_info->intr_tv_nsec = 0;

	return 0;
}

int vpu_set_clock_gate_ext(struct clk_ctrl_info *p_info)
{
	/* Bridge to vc_drv's clock management.
	 * The whole venc bundle (bus + core + apb) is managed by
	 * sbm_combo_clk_enable/disable(); the bundle internally dedups
	 * shared clocks with the jpeg side through the CCF enable count.
	 * Palladium keeps a separate lifetime reference, so per-operation
	 * enable/disable must not alter the hardware state there. */
	struct dev_info *io_info = g_vepu_io_info;
	int ret;

	if (!p_info)
		return -1;

	if (READ_ONCE(coda9_clk_trace))
		pr_info("CODA9_CLK: %s request enable=%d cached_state=%d\n",
			__func__, p_info->enable,
			io_info ? 1 : -1);

	if (!io_info || !sbm_combo_clk_available()) {
		DRV_VENC_WARN("coda988 vpu_set_clock_gate_ext: no clock info\n");
		return -1;
	}

	/* bmtest leaves the complete VC clock domain running.  The Palladium
	 * device-tree lifetime references own these clocks, so per-operation
	 * enable/disable must not alter the hardware state. */
	if (io_info->keep_clocks_on) {
		if (p_info->enable) {
			ret = coda9_bmtest_prepare_clocks();
			/* Clocks are pinned on by DT lifetime references, so
			 * the hardirq may always trust the registers here. */
			WRITE_ONCE(g_coda9_clks_on, true);
			if (READ_ONCE(coda9_clk_trace))
				pr_info("CODA9_CLK: PLD path enable ret=%d (clocks pinned by DT)\n",
					ret);
			return ret;
		}
		if (READ_ONCE(coda9_clk_trace))
			pr_info("CODA9_CLK: PLD path disable no-op (clocks pinned by DT)\n");
		return 0;
	}

	if (p_info->enable) {
		/* One shot brings up the whole venc bundle: bus
		 * (clk_axi_video_codec) + core (clk_vc_src0) + apb
		 * (clk_apb_h264c).  Shared clocks stay up while the jpeg
		 * bundle holds its own enable; all clocks are prepare()d once
		 * at probe, so only the enable count is touched here. */
		ret = sbm_combo_clk_enable();
		if (ret) {
			if (READ_ONCE(coda9_clk_trace))
				pr_info("CODA9_CLK: bundle ON failed ret=%d\n",
					ret);
			return ret;
		}
		WRITE_ONCE(g_coda9_clks_on, true);
		if (READ_ONCE(coda9_clk_trace))
			pr_info("CODA9_CLK: bundle ON ok\n");
	} else {
		if (READ_ONCE(coda9_skip_clk_disable)) {
			/* DIAGNOSTIC: hold the bundle.  The hardirq shadow
			 * stays true because the clocks really do stay on. */
			if (READ_ONCE(coda9_clk_trace))
				pr_info("CODA9_CLK: bundle OFF skipped (coda9_skip_clk_disable, clocks held)\n");
			return 0;
		}
		/* Publish "clocks off" before the gate lands so the hardirq
		 * can never race into the dark window, then gate. */
		WRITE_ONCE(g_coda9_clks_on, false);
		ret = sbm_combo_clk_disable();
		if (ret) {
			if (READ_ONCE(coda9_clk_trace))
				pr_info("CODA9_CLK: bundle OFF failed ret=%d\n",
					ret);
			return ret;
		}
		if (READ_ONCE(coda9_clk_trace))
			pr_info("CODA9_CLK: bundle OFF ok\n");
	}

	return 0;
}

int vpu_get_instance_pool(vpudrv_buffer_t *p_vdb)
{
	/* Allocate the instance pool via vzalloc.
	 * vdi_get_instance_pool() calls us to allocate memory; we must NOT
	 * call back into vdi_get_instance_pool() (circular recursion).
	 * With USE_VMALLOC_FOR_INSTANCE_POOL_MEMORY defined, vdi.c uses
	 * phys_addr as the vmalloc pointer. */
	void *pool;

	if (!p_vdb)
		return -1;

	coda9_trace("CODA9_TRACE: vpu_get_instance_pool, size=%lu\n", (unsigned long)p_vdb->size);

	pool = vzalloc(p_vdb->size);
	if (!pool) {
		pr_err("CODA9_TRACE: vpu_get_instance_pool vzalloc failed\n");
		return -1;
	}

	p_vdb->phys_addr = (phys_addr_t)(uintptr_t)pool;
	p_vdb->virt_addr = (unsigned char *)pool;

	coda9_trace("CODA9_TRACE: vpu_get_instance_pool ok, pool=%px\n", pool);
	return 0;
}

int vpu_open_instance(vpudrv_inst_info_t *p_inst_info)
{
	if (!p_inst_info)
		return -1;

	if (p_inst_info->inst_idx >= MAX_NUM_INSTANCE)
		return -1;

	g_coda9_inst_mask |= BIT(p_inst_info->inst_idx);
	p_inst_info->inst_open_count = hweight_long(g_coda9_inst_mask);
	coda9_trace("CODA9_TRACE: vpu_open_instance inst=%u count=%d\n",
		p_inst_info->inst_idx, p_inst_info->inst_open_count);
	return 0;
}

int vpu_close_instance(vpudrv_inst_info_t *p_inst_info)
{
	if (!p_inst_info)
		return -1;

	if (p_inst_info->inst_idx >= MAX_NUM_INSTANCE)
		return -1;

	g_coda9_inst_mask &= ~BIT(p_inst_info->inst_idx);
	p_inst_info->inst_open_count = hweight_long(g_coda9_inst_mask);
	coda9_trace("CODA9_TRACE: vpu_close_instance inst=%u count=%d\n",
		p_inst_info->inst_idx, p_inst_info->inst_open_count);
	return 0;
}

int vpu_reset(void)
{
	/* VPU hardware reset - use Coda9's own reset mechanism */
	return Coda9VpuReset(0, SW_RESET_SAFETY);
}

int vpu_get_register_info(vpudrv_buffer_t *p_vdb_register)
{
	if (!p_vdb_register)
		return -1;

	/* Coda9 H.264 is at 0x0B010000; 0x0B020000 is the Wave4/VEPU window. */
	p_vdb_register->virt_addr = coda9_vpu_reg_base();
	if (!p_vdb_register->virt_addr)
		return -1;
	p_vdb_register->size = VPU_BIT_REG_SIZE;
	/* The adapter owns this mapping; VDI must not unmap it on release. */
	p_vdb_register->phys_addr = 0;

	return 0;
}

int vpu_get_chip_version(unsigned int *p_chip_version)
{
	if (!p_chip_version)
		return -1;

	/*
	 * vdi_get_product_version() calls this function to initialize
	 * vdi->chip_version. Reading vdi->chip_version here is circular and
	 * leaves it at zero, which later makes the VDI reject valid CODA980
	 * addresses as belonging to an unsupported chip.
	 */
	*p_chip_version = CHIP_ID_CV190X;

	return 0;
}

int vpu_get_chip_cabability(unsigned int *p_chip_capability)
{
	if (p_chip_capability)
		*p_chip_capability =
			(g_vepu_io_info && g_vepu_io_info->mmu_reg_base) ?
			VCODEC_QUIRK_SUPPORT_VC_ADDR_REMAP : 0;

	return 0;
}

int vpu_get_clock_frequency(unsigned long *p_clk_rate)
{
	struct dev_info *io_info = g_vepu_io_info;
	struct clk *hw_clk;

	if (!p_clk_rate)
		return -1;

	if (!io_info || !io_info->clk) {
		*p_clk_rate = 0;
		return -1;
	}

	/* Unwrap osal_clk to get the underlying struct clk * and use
	 * the kernel's clk_get_rate(). osal doesn't provide a get_rate
	 * wrapper, so we access the internal void*clk field directly.
	 * RC rate control algorithms use this value as the time base. */
	hw_clk = (struct clk *)io_info->clk->clk;
	if (hw_clk)
		*p_clk_rate = clk_get_rate(hw_clk);
	else
		*p_clk_rate = 0;

	return 0;
}

int vpu_get_single_core_config(int *pSingleCoreConfig)
{
	if (pSingleCoreConfig)
		*pSingleCoreConfig = 1; /* Single core Coda9 configuration */
	return 0;
}

int vpu_op_write(vpu_bit_firmware_info_t *p_bit_firmware_info, size_t len)
{
	/* Write firmware code to VPU BIT processor registers.
	 * The original coda988 driver did this through a kernel driver ioctl
	 * that wrote to VPU registers. Since we have direct register access
	 * through vc_drv's mapped reg_base, we write directly.
	 *
	 * Firmware loading sequence for Coda9:
	 * 1. Write BIT_CODE_RUN = 0 to halt the BIT processor
	 * 2. Write each firmware word to BIT_CODE_DOWN registers
	 * 3. Set BIT_CODE_RUN = 1 to start the BIT processor
	 */
	int i;
	unsigned long core_idx;
	unsigned long reg_base_offset;

	if (!p_bit_firmware_info)
		return -1;

	core_idx = p_bit_firmware_info->core_idx;
	reg_base_offset = p_bit_firmware_info->reg_base_offset;

	/* Halt BIT processor */
	vdi_write_register(core_idx, reg_base_offset + BIT_CODE_RUN, 0);

	/* Write firmware data: 512 words per vpu_op_write call.
	 * The firmware is loaded in chunks - each call writes 512 words. */
	for (i = 0; i < 512; i++) {
		vdi_write_register(core_idx,
				   reg_base_offset + BIT_CODE_DOWN,
				   p_bit_firmware_info->bit_code[i]);
	}

	/* Start BIT processor */
	vdi_write_register(core_idx, reg_base_offset + BIT_CODE_RUN, 1);

	return 0;
}

/* ---- Lock functions ---- */

static osal_mutex g_coda9_vcodec_mutex;

void vcodec_lock(void)
{
	osal_mutex_lock(&g_coda9_vcodec_mutex);
}

void vcodec_unlock(void)
{
	osal_mutex_unlock(&g_coda9_vcodec_mutex);
}

int vcodec_trylock(void)
{
	return osal_mutex_trylock(&g_coda9_vcodec_mutex);
}

int vcodec_is_locked(void)
{
	return osal_mutex_is_locked(&g_coda9_vcodec_mutex);
}

/* ---- Coda988 VPU adapter init/shutdown ---- */

int coda9_vpu_adapter_init(void)
{
	int ret;
	coda9_trace("CODA9_TRACE: coda9_vpu_adapter_init enter\n");
	coda9_trace("CODA9_DIAG_VERSION: %s adapter_init\n", CODA9_DIAG_VERSION);

	osal_mutex_init(&g_coda9_vcodec_mutex);
	osal_wait_init(&g_coda9_int_wait);
	WRITE_ONCE(g_coda9_irq_ready, false);
	WRITE_ONCE(g_coda9_irq_reason, 0);
	g_coda9_inst_mask = 0;

	ret = coda9_bmtest_prepare_clocks();
	if (ret) {
		pr_err("CODA9_BMTEST: clock preparation failed: %d\n", ret);
		goto err_adapter;
	}

	/* Bring the VPU BIT core out of reset before any VPU register access.
	 * Required on EVB real silicon (Palladium's bootrom already deasserts).
	 * Must happen after clocks are on, otherwise the deassert write itself
	 * would target an unclocked reset block. */
	ret = coda9_deassert_vpu_reset();
	if (ret) {
		pr_err("CODA9_TRACE: VPU reset deassert failed: %d\n", ret);
		goto err_adapter;
	}

	ret = coda9_map_vpu_registers();
	if (ret)
		goto err_adapter;

	/* Coda9 H.264 has a separate register window from Wave4/VEPU. */
	{
		void __iomem *rb = coda9_vpu_reg_base();

		coda9_trace("CODA9_VPU_DUMP: coda9_reg_base=%px "
			"[0x0]=0x%08x [0x4]=0x%08x [0x8]=0x%08x "
			"[0x1044]=0x%08x [0x1048]=0x%08x\n",
			rb,
			readl(rb + 0x0000), readl(rb + 0x0004),
			readl(rb + 0x0008),
			readl(rb + 0x1044), readl(rb + 0x1048));
	}

	if (coda9_bmtest_align_enabled(CODA9_BMTEST_ALIGN_VCFAB)) {
		ret = coda9_vc_fab_init_for_enc(g_vepu_io_info ?
						g_vepu_io_info->reg_top : NULL);
		if (ret) {
			pr_err("CODA9_VCFAB: initialization failed: %d\n", ret);
			goto err_adapter;
		}
	} else {
		coda9_trace("CODA9_VCFAB: preserving platform configuration (bit3 disabled)\n");
	}

	/*
	 * initMcuEnv() takes EnterVcodecLock() before VPU_InitWithBitcode().
	 * That lock path calls vdi_set_clock_gate(), so the VDI context must
	 * already exist.  Do not count a task here: VPU_InitWithBitcode() owns
	 * the task reference and the single firmware boot.
	 */
	ret = vdi_init(0, FALSE);
	if (ret < 0) {
		pr_err("CODA9_TRACE: adapter VDI setup failed: %d\n", ret);
		goto err_adapter;
	}

	/* Keep VC_FAB/MMU changes after the first VPU APB access.  This makes
	 * clock-domain failures distinguishable from address-remap failures. */
	ret = coda9_bmtest_disable_h264_remap(g_vepu_io_info ?
					       g_vepu_io_info->reg_top : NULL);
	if (ret) {
		pr_err("CODA9_BMTEST: remap preparation failed: %d\n", ret);
		goto err_vdi;
	}

	WRITE_ONCE(g_coda9_irq_ready, true);
	ret = coda9_register_vpu_irq();
	if (ret) {
		goto err_vdi;
	}

	WRITE_ONCE(g_coda9_adapter_initialized, true);
	coda9_trace("CODA9_TRACE: coda9_vpu_adapter_init SUCCESS, VDI ready; firmware deferred to VPU_InitWithBitcode\n");
	return 0;

err_vdi:
	WRITE_ONCE(g_coda9_irq_ready, false);
	vdi_release(0);
err_adapter:
	coda9_unmap_vpu_registers();
	osal_wait_destroy(&g_coda9_int_wait);
	osal_mutex_destroy(&g_coda9_vcodec_mutex);
	return ret;
}

int coda9_vpu_adapter_prepare_vdi(void)
{
	int ret;

	/*
	 * VPU_DeInit() releases the final channel's VDI context, while the
	 * adapter's mutex, waitqueue and fabric setup remain module-global.
	 * Recreate only the per-VDI state before the next channel is opened.
	 */
	ret = vdi_init(0, FALSE);
	if (ret < 0) {
		pr_err("CODA9_TRACE: VDI prepare failed ret=%d\n", ret);
		return ret;
	}

	coda9_trace("CODA9_TRACE: VDI ready for encoder open task_num=%d\n",
		vdi_get_task_num(0));
	return 0;
}

int coda9_vpu_adapter_deinit(void)
{
	vdi_info_t *vdi;

	if (!READ_ONCE(g_coda9_adapter_initialized))
		return 0;

	WRITE_ONCE(g_coda9_irq_ready, false);
	coda9_unregister_vpu_irq();
	vdi = vdi_get_vdi_info(0);
	if (vdi) {
		/*
		 * VPU_DeInit() normally releases the VDI object when the last
		 * encoder closes. Only touch Coda9 registers while that mapping
		 * still exists; module remove must also be safe after the final
		 * channel has already closed.
		 */
		Coda9VpuReset(0, SW_RESET_SAFETY);
		vdi_release(0);
	} else {
		coda9_trace("CODA9_TRACE: VDI already released, skip hardware reset\n");
	}
	osal_wait_destroy(&g_coda9_int_wait);
	osal_mutex_destroy(&g_coda9_vcodec_mutex);
	coda9_unmap_vpu_registers();
	g_coda9_inst_mask = 0;
	g_coda9_vc_fab_initialized = false;
	g_coda9_bmtest_clocks_prepared = false;
	if (g_coda9_bitcode) {
		osal_vfree(g_coda9_bitcode);
		g_coda9_bitcode = NULL;
	}
	g_coda9_bitcode_size = 0;
	WRITE_ONCE(g_coda9_adapter_initialized, false);
	return 0;
}

/*
 * PM suspend entry for the Coda9 adapter layer.
 *
 * Preconditions enforced by the caller (vc_drv _vc_drv_suspend):
 *  - every VENC channel is in VENC_CHN_STATE_SUSPEND (new sends rejected),
 *  - the SBM worker has paused and acknowledged,
 *  - the coda9 hardware lock is free (no VPU command in flight).
 *
 * Here we:
 *  1. quiesce the BIT core with the documented safety reset sequence
 *     (Coda9VpuReset SW_RESET_SAFETY) so no bus transaction is pending,
 *  2. mark the cached VDI clock state as off (hardware clocks are gated
 *     afterwards by the vpu_manager power-domain suspend),
 *  3. invalidate the "firmware alive" view: after clocks are gated the
 *     BIT processor loses its code, so resume must re-download firmware.
 */
int coda9_vpu_adapter_suspend(void)
{
	vdi_info_t *vdi;

	if (!READ_ONCE(g_coda9_adapter_initialized)) {
		pr_info("CODA9_PM: adapter not initialized, suspend no-op\n");
		return 0;
	}

	vdi = vdi_get_vdi_info(0);
	if (vdi) {
		/*
		 * Coda9VpuReset polls BWB/bus-idle registers - raw MMIO behind
		 * the shared VC gates.  With a live session the adapter holds
		 * the venc bundle, but a jpeg-only (or already-closed) session
		 * leaves it OFF here, and an unclocked access is a silent bus
		 * hang on riscv.  Hold the bundle for the reset; the drop is
		 * fine either way since the power-domain gate follows.
		 */
		if (sbm_combo_clk_enable()) {
			pr_err("CODA9_PM: venc bundle enable failed, skip HW quiesce\n");
			return -1;
		}
		Coda9VpuReset(0, SW_RESET_SAFETY);
		sbm_combo_clk_disable();
		/*
		 * Clock state cache: vdi_set_clock_gate() short-circuits when
		 * the cached state equals the requested state. Suspend gates
		 * the clocks behind the VDI's back (power-domain suspend), so
		 * reset the cache to 0; the next SetClockGate(1) actually
		 * re-enables the hardware clocks.
		 */
		vdi->clock_state = 0;
	} else {
		pr_info("CODA9_PM: VDI already released, hardware quiesce skipped\n");
	}

	pr_info("CODA9_PM: coda9 adapter suspended\n");
	return 0;
}

/*
 * PM resume counterpart to coda9_vpu_adapter_suspend().
 *
 * The caller (vc_drv _vc_drv_resume) runs this BEFORE firmware re-download
 * and BEFORE any channel re-open, with the power-domain clocks already
 * restored. Steps:
 *  1. re-deassert the VPU software resets (h264c + vcsys),
 *  2. clear the vc_fab "already initialized" guard so the fabric init is
 *     re-run (platform registers may have been reset),
 *  3. re-run the fabric init and the h264 remap disable,
 *  4. the BIT core is now powered but running no firmware; the firmware
 *     re-download happens via VPU_InitWithBitcode() on the next
 *     cviVEncOpen()/START path, using the adapter's cached bitcode.
 */
int coda9_vpu_adapter_resume(void)
{
	int ret;

	if (!READ_ONCE(g_coda9_adapter_initialized)) {
		pr_info("CODA9_PM: adapter not initialized, resume no-op\n");
		return 0;
	}

	/*
	 * The steps below are raw MMIO (reset deassert, vc_fab init, h264
	 * remap).  Neither the normal resume path (the suspend quiesce drops
	 * the venc bundle before the pm snapshot, so the power-domain restore
	 * leaves it off) nor the suspend-abort rollback path guarantees clocks
	 * here - hold the bundle for the whole sequence.
	 */
	ret = sbm_combo_clk_enable();
	if (ret) {
		pr_err("CODA9_PM: venc bundle enable failed (%d), skip resume\n",
		       ret);
		return ret;
	}

	/* The VDI register mapping survives suspend (devm_ioremap). Only the
	 * clock-state cache had to be reset at suspend; nothing else to do
	 * for the VDI object itself. */

	ret = coda9_deassert_vpu_reset();
	if (ret) {
		pr_err("CODA9_PM: VPU reset deassert failed: %d\n", ret);
		goto out_clk;
	}

	/* Force vc_fab re-init: the platform fabric registers may have been
	 * lost while the clocks were gated. */
	WRITE_ONCE(g_coda9_vc_fab_initialized, false);

	if (coda9_bmtest_align_enabled(CODA9_BMTEST_ALIGN_VCFAB)) {
		ret = coda9_vc_fab_init_for_enc(g_vepu_io_info ?
						g_vepu_io_info->reg_top : NULL);
		if (ret) {
			pr_err("CODA9_PM: vc_fab re-init failed: %d\n", ret);
			goto out_clk;
		}
	}

	ret = coda9_bmtest_disable_h264_remap(g_vepu_io_info ?
					      g_vepu_io_info->reg_top : NULL);
	if (ret) {
		pr_err("CODA9_PM: h264 remap disable failed: %d\n", ret);
		goto out_clk;
	}

	pr_info("CODA9_PM: coda9 adapter resumed (firmware re-download deferred to next open)\n");
out_clk:
	sbm_combo_clk_disable();
	return ret;
}

/* ---- Register access functions for coda988 cvi_vc_drv compatibility ----
 * These bridge the cvi_vc_drv_read/write_vc_reg API (used by
 * main_enc_cvitest.c and cvi_enc_internal.c) to vc_drv's register mappings.
 * REG_CTRL uses vc_ctrl (0x0B030000), matching bmtest's CTRL_BASE_ADDR.
 * REG_SBM uses vc_drv's sbm_reg_base from the DT-provided MMIO region.
 * REG_REMAP uses vc_drv's mmu_reg_base from the DT-provided MMIO region. */

unsigned int cvi_vc_drv_read_vc_reg(REG_TYPE eRegType, unsigned long addr)
{
	void *reg_base = NULL;

	switch (eRegType) {
	case REG_CTRL:
		reg_base = g_vepu_io_info ? g_vepu_io_info->reg_top : NULL;
		break;
	case REG_SBM:
		reg_base = g_vepu_io_info ? g_vepu_io_info->sbm_reg_base : NULL;
		break;
	case REG_REMAP:
		reg_base = g_vepu_io_info ? g_vepu_io_info->mmu_reg_base : NULL;
		break;
	default:
		return 0;
	}

	if (!reg_base)
		return 0;

	return readl((void *)((unsigned long)reg_base + addr));
}

void cvi_vc_drv_write_vc_reg(REG_TYPE eRegType, unsigned long addr,
			     unsigned int data)
{
	void *reg_base = NULL;

	switch (eRegType) {
	case REG_CTRL:
		reg_base = g_vepu_io_info ? g_vepu_io_info->reg_top : NULL;
		break;
	case REG_SBM:
		reg_base = g_vepu_io_info ? g_vepu_io_info->sbm_reg_base : NULL;
		break;
	case REG_REMAP:
		reg_base = g_vepu_io_info ? g_vepu_io_info->mmu_reg_base : NULL;
		break;
	default:
		return;
	}

	if (!reg_base)
		return;

	writel(data, (void *)((unsigned long)reg_base + addr));
}

unsigned int coda9_vc_reg_read(REG_TYPE eRegType, unsigned long addr)
{
	return cvi_vc_drv_read_vc_reg(eRegType, addr);
}

void coda9_vc_reg_write(REG_TYPE eRegType, unsigned long addr,
			unsigned int data)
{
	cvi_vc_drv_write_vc_reg(eRegType, addr, data);
}

#endif /* ENABLE_CODA988_ENC */
