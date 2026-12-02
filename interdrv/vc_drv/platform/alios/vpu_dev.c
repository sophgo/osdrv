#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "vpu_dev.h"
#include "vpu_manager.h"
#include "cvi_type.h"
#include "osal.h"
#include "comm_venc.h"
#include "venc_cb.h"
#include "hal_lite_mmu.h"
#include "base_cb.h"
#include "base_ctx.h"
#include "drv_venc.h"
#include "drv_vdec.h"
#include "asm/cache.h"
#include "vc_resource.h"

/* Keep the JPU (JPEG codec) device registration in lockstep with the
 * dispatcher-level switch: the build system defines JPU_ENABLE in
 * driver.mk (Linux) and in package.yaml define: (AliOS), and the same
 * macro guards the jpege dispatch entries in enc_ctx.c / venc.c.
 * Deriving BKE_JPU_ENABLE from it guarantees the encoder software and
 * the JPU hardware device are always registered (or culled) together. */
#ifdef JPU_ENABLE
#define BKE_JPU_ENABLE
#endif

#define JPU_DRIVER_NAME         "jpu"
#define VENC_DRIVER_NAME		"vepu"

/* coda9 bridge treats g_vepu_io_info as a pointer (g_vepu_io_info->...), so
 * define it as a pointer to a statically-allocated dev_info. */
static struct dev_info _vepu_io_info;
struct dev_info *g_vepu_io_info = &_vepu_io_info;
static struct dev_info _jpu_io_info;
struct dev_info *g_jpu_io_info = &_jpu_io_info;
int g_vpu_svr_init = 0;
static int g_venc_sem_count;
static int g_vdec_sem_count;
static int g_vpu_manager_inited;
static int g_drv_venc_inited;
static int g_vdec_drv_inited;

static osal_platform_device *g_vc_pdev;

extern void drv_venc_deinit(void);
extern int drv_venc_init(void);

extern void vdec_drv_deinit(void);
extern int vdec_drv_init(void);

extern struct vpu_manager g_vpu_manager;
extern osal_semaphore g_venc_sem_arry[VENC_MAX_CHN_NUM];
extern osal_semaphore g_vdec_sem_arry[VDEC_MAX_CHN_NUM];
struct vc_drv_device {
	void *vpu_manager;
	osal_clk *vpu_axi_clk;
	osal_clk *vpu_combo_apb_clk;
};

static struct vc_drv_device g_vc_drv = {0};

struct dev_info *dev_venc_probe(void)
{
	struct dev_info *io_info = NULL;

	if (!g_vc_pdev)
		return NULL;

	io_info = g_vepu_io_info;
	io_info->reg_base = osal_devm_ioremap_resource_byname(g_vc_pdev,
								      "venc_reg");
	io_info->reg_top = osal_devm_ioremap_resource_byname(g_vc_pdev,
								      "venc_top_reg");
	io_info->sbm_reg_base = osal_devm_ioremap_resource_byname(g_vc_pdev,
									  "venc_sbm_reg");
	io_info->mmu_reg_base = osal_devm_ioremap_resource_byname(g_vc_pdev,
									  "venc_mmu_reg");
	io_info->vpu_irq = osal_platform_get_irq_byname(g_vc_pdev, "venc_irq");
	io_info->sbm_irq = osal_platform_get_irq_byname(g_vc_pdev,
								"venc_sbm_irq");
	if (!io_info->reg_base || !io_info->reg_top || !io_info->sbm_reg_base ||
	    !io_info->mmu_reg_base || io_info->vpu_irq < 0 || io_info->sbm_irq < 0)
		return NULL;

	io_info->clk = osal_platform_get_clk_byname(g_vc_pdev,
						"reg_vc_clk_vc_src0_en");
	io_info->vpu_apb_clk = osal_platform_get_clk_byname(g_vc_pdev,
						"reg_clk_apb_en_ve");
	if (!io_info->clk || !io_info->vpu_apb_clk) {
		if (io_info->vpu_apb_clk) {
			osal_clk_put(NULL, io_info->vpu_apb_clk);
			io_info->vpu_apb_clk = NULL;
		}
		if (io_info->clk) {
			osal_clk_put(NULL, io_info->clk);
			io_info->clk = NULL;
		}
		return NULL;
	}
	return io_info;
}
#ifdef BKE_JPU_ENABLE
static struct dev_info *dev_jpu_probe(void)
{
	struct dev_info *io_info = NULL;

	if (!g_vc_pdev)
		return NULL;

	io_info = g_jpu_io_info;
	io_info->reg_base = osal_devm_ioremap_resource_byname(g_vc_pdev,
								      "jpu_reg");
	io_info->vpu_irq = osal_platform_get_irq_byname(g_vc_pdev, "jpu_irq");
	if (!io_info->reg_base || io_info->vpu_irq < 0)
		return NULL;
	io_info->clk = osal_platform_get_clk_byname(g_vc_pdev,
						"reg_vc_clk_vc_src1_en");
	io_info->vpu_apb_clk = osal_platform_get_clk_byname(g_vc_pdev,
						"reg_clk_apb_en_jpeg");
	if (!io_info->clk || !io_info->vpu_apb_clk) {
		if (io_info->vpu_apb_clk) {
			osal_clk_put(NULL, io_info->vpu_apb_clk);
			io_info->vpu_apb_clk = NULL;
		}
		if (io_info->clk) {
			osal_clk_put(NULL, io_info->clk);
			io_info->clk = NULL;
		}
		return NULL;
	}
	return io_info;
}
#endif

/* Minimal version: only init semaphores, skip VPU hardware init to avoid
 * IRQ storm / blocking. VPU hardware will be initialized on first channel
 * creation instead. */
static int __maybe_unused vpu_dev_register_minimal(void) {
	int i = 0;

	if (g_vpu_svr_init)
		return 0;

	VC_DEV_LOG("vpu_dev_register_minimal: init semaphores only\n");

	/* Init VENC/VDEC semaphores (required for venc_ioctl) */
	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		if (osal_sem_init(&g_venc_sem_arry[i], 1)) {
			VC_DEV_LOG("g_venc_sem_arry init fail\n");
			return -1;
		}
	}
	for (i = 0; i < VDEC_MAX_CHN_NUM; i++) {
		if (osal_sem_init(&g_vdec_sem_arry[i], 1)) {
			VC_DEV_LOG("g_vdec_sem_arry init fail\n");
			return -1;
		}
	}

	g_vpu_svr_init = 1;
	VC_DEV_LOG("vpu_dev_register_minimal: done\n");
	return 0;
}

int vpu_dev_register(void) {
	int ret = 0;
	int i = 0;
	struct dev_info *vpu_io_info = NULL, *jpu_io_info = NULL;

	if (g_vpu_svr_init)
		return ret;

	ret = drv_venc_init();
	if (ret) {
		VC_DEV_LOG("drv_venc_init init fail\n");
		return ret;
	}
	g_drv_venc_inited = 1;

	ret = vdec_drv_init();
	if (ret) {
		VC_DEV_LOG("vdec_drv_init init fail\n");
		goto fail;
	}
	g_vdec_drv_inited = 1;
	vpu_io_info = dev_venc_probe();
#ifdef BKE_JPU_ENABLE
	jpu_io_info = dev_jpu_probe();
#endif
	if (!vpu_io_info || !vpu_io_info->clk || !vpu_io_info->vpu_apb_clk) {
		VC_DEV_LOG("VENC resource or clock setup failed\n");
		ret = -1;
		goto fail;
	}
	ret = vpu_manager_init(vpu_io_info, jpu_io_info, g_vc_drv.vpu_axi_clk, g_vc_drv.vpu_combo_apb_clk);
	g_vpu_manager_inited = 1;
	if (ret) {
		VC_DEV_LOG("vpu_manager_init failed: %d\n", ret);
		goto fail;
	}
	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		if (osal_sem_init(&g_venc_sem_arry[i], 1)) {
			VC_DEV_LOG("g_venc_sem_arry init fail\n");
			ret = -1;
			goto fail;
		}
		g_venc_sem_count++;
	}
	for (i = 0; i < VDEC_MAX_CHN_NUM; i++) {
		if (osal_sem_init(&g_vdec_sem_arry[i], 1)) {
			VC_DEV_LOG("g_vdec_sem_arry init fail\n");
			ret = -1;
			goto fail;
		}
		g_vdec_sem_count++;
	}
	g_vpu_svr_init = 1;
	return ret;

fail:
	while (g_vdec_sem_count > 0)
		osal_sem_destroy(&g_vdec_sem_arry[--g_vdec_sem_count]);
	while (g_venc_sem_count > 0)
		osal_sem_destroy(&g_venc_sem_arry[--g_venc_sem_count]);
	if (g_vpu_manager_inited) {
		vpu_manager_remove();
		g_vpu_manager_inited = 0;
	}
	if (g_vdec_drv_inited) {
		vdec_drv_deinit();
		g_vdec_drv_inited = 0;
	}
	if (g_drv_venc_inited) {
		drv_venc_deinit();
		g_drv_venc_inited = 0;
	}
	if (g_jpu_io_info && g_jpu_io_info->vpu_apb_clk) {
		osal_clk_put(NULL, g_jpu_io_info->vpu_apb_clk);
		g_jpu_io_info->vpu_apb_clk = NULL;
	}
	if (g_jpu_io_info && g_jpu_io_info->clk) {
		osal_clk_put(NULL, g_jpu_io_info->clk);
		g_jpu_io_info->clk = NULL;
	}
	if (g_vepu_io_info && g_vepu_io_info->vpu_apb_clk) {
		osal_clk_put(NULL, g_vepu_io_info->vpu_apb_clk);
		g_vepu_io_info->vpu_apb_clk = NULL;
	}
	if (g_vepu_io_info && g_vepu_io_info->clk) {
		osal_clk_put(NULL, g_vepu_io_info->clk);
		g_vepu_io_info->clk = NULL;
	}
	g_vpu_svr_init = 0;
	return ret;
}

void vpu_dev_unregister(void)
{
	if (!g_vpu_svr_init && !g_vpu_manager_inited && !g_drv_venc_inited &&
	    !g_vdec_drv_inited && !g_venc_sem_count && !g_vdec_sem_count)
		return;

	if (g_vpu_manager_inited) {
		vpu_manager_remove();
		g_vpu_manager_inited = 0;
	}
	if (g_drv_venc_inited) {
		drv_venc_deinit();
		g_drv_venc_inited = 0;
	}
	if (g_vdec_drv_inited) {
		vdec_drv_deinit();
		g_vdec_drv_inited = 0;
	}
	g_vpu_svr_init = 0;

	if (g_jpu_io_info && g_jpu_io_info->vpu_apb_clk) {
		osal_clk_put(NULL, g_jpu_io_info->vpu_apb_clk);
		g_jpu_io_info->vpu_apb_clk = NULL;
	}
	if (g_jpu_io_info && g_jpu_io_info->clk) {
		osal_clk_put(NULL, g_jpu_io_info->clk);
		g_jpu_io_info->clk = NULL;
	}
	if (g_vepu_io_info && g_vepu_io_info->vpu_apb_clk) {
		osal_clk_put(NULL, g_vepu_io_info->vpu_apb_clk);
		g_vepu_io_info->vpu_apb_clk = NULL;
	}
	if (g_vepu_io_info && g_vepu_io_info->clk) {
		osal_clk_put(NULL, g_vepu_io_info->clk);
		g_vepu_io_info->clk = NULL;
	}

	while (g_venc_sem_count > 0)
		osal_sem_destroy(&g_venc_sem_arry[--g_venc_sem_count]);
	while (g_vdec_sem_count > 0)
		osal_sem_destroy(&g_vdec_sem_arry[--g_vdec_sem_count]);
}

void driver_venc_release(void)
{
	int i = 0;

	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		if (drv_venc_check_chn_is_working(i)) {
			drv_venc_stop_recvframe(i);
			drv_venc_destroy_chn(i);
		}
	}
}

void driver_vdec_release(void)
{
	int i = 0;

	for (i = 0; i < VDEC_MAX_CHN_NUM; i++) {
		if (drv_vdec_check_chn_is_working(i))
			drv_vdec_destroy_chn(i);
	}
}

void *phy_addr_vmap_ring_ptr(u64 phy_addr, u32 buf_size, uint32_t *map_ring)
{
	void *ptr = (void *)(uintptr_t)phy_addr;
	*map_ring = 0;
	return ptr;
}

void phy_addr_vumap_ptr(void *ptr)
{
	;
}

int reg_write_relaxed(u32 val, u32 *reg)
{
	/*unsigned int *reg_addr;

	reg_addr = (unsigned int *)(reg);
	*(volatile unsigned int *)reg_addr = val;*/
	osal_io_write((uintptr_t)reg, val);
	return 0;
}

int reg_read_relaxed(u32 *reg)
{
	/*unsigned int *reg_addr;
	volatile unsigned int val;

	reg_addr = (unsigned int *)(reg);
	val = *(volatile unsigned int *)(reg_addr);*/
	return osal_io_read((uintptr_t)reg);
}

int reg_write(u32 val, u32 *reg)
{
/*	unsigned int *reg_addr;

	reg_addr = (unsigned int *)(reg);
	*(volatile unsigned int *)reg_addr = val;*/
	osal_io_write((uintptr_t)reg, val);
	return 0;
}

int reg_read(u32 *reg)
{
	/*unsigned int *reg_addr;
	volatile unsigned int val;

	reg_addr = (unsigned int *)(reg);
	val = *(volatile unsigned int *)(reg_addr);*/
	return osal_io_read((uintptr_t)reg);
}
void flush_reg(void)
{
	;
}

u8 *os_phys_to_virt_and_flush(u64 start_addr, u32 len) {
	u8 *output_stream = (u8 *)(uintptr_t)start_addr;

	inv_dcache_range((uintptr_t)start_addr, len);
	return output_stream;
}
int venc_drv_cb(void *dev, cb_modules_id caller, u32 cmd, void *arg)
{
	int ret = 0;

	switch (cmd) {
	case VENC_CB_SET_SBM_INFO:
	{
		struct venc_sbm_info *pst_sbm = (struct venc_sbm_info *)arg;

		ret = drv_venc_set_sbm_info(pst_sbm->venc_chn, &pst_sbm->st_sbm_cfg, 20000);
		break;
	}

	case VENC_CB_SKIP_FRM:
	{
		struct venc_skip_frm_info *pst_skip_info = (struct venc_skip_frm_info *)arg;

		ret = drv_venc_cb_skip_frame(pst_skip_info->venc_chn, 100);
		break;
	}

	case VENC_CB_SNAP_JPG_FRM:
	{
		struct venc_snap_frm_info *pst_sanp_info = (struct venc_snap_frm_info *)arg;

		ret = drv_venc_cb_snap_jpg_frame(pst_sanp_info->venc_chn,
										pst_sanp_info->frm_cnt);
		break;
	}

	case VENC_CB_SWITCH_CHN:
	{
		struct venc_switch_chn *pst_swith_chn = (struct venc_switch_chn *)arg;

		ret = drv_venc_cb_switch_chn(pst_swith_chn->venc_chn,
			pst_swith_chn->snr_num,
			pst_swith_chn->frm_num);

		break;
	}

	case VENC_CB_GET_VPSS_SBM_POS:
	{
		struct venc_vpss_sbm_pos *pst_sbm_pos = (struct venc_vpss_sbm_pos *)arg;

		ret = drv_venc_cb_vpss_sbm_pos(pst_sbm_pos->y_pos, pst_sbm_pos->uv_pos);
		break;
	}

	case VENC_CB_OVERFLOW_CHECK:
	{
		struct venc_reg_info *vc_info = (struct venc_reg_info *)arg;

		unsigned int reg_00 = vc_lite_mmu_read_reg(REG_SBM, 0x00);
		unsigned int reg_08 = vc_lite_mmu_read_reg(REG_SBM, 0x08);
		unsigned int reg_88 = vc_lite_mmu_read_reg(REG_SBM, 0x88);
		unsigned int reg_90 = vc_lite_mmu_read_reg(REG_SBM, 0x90);
		unsigned int reg_94 = vc_lite_mmu_read_reg(REG_SBM, 0x94);

		vc_info->enable = 1;
		vc_info->reg_00 = reg_00;
		vc_info->reg_08 = reg_08;
		vc_info->reg_88 = reg_88;
		vc_info->reg_90 = reg_90;
		vc_info->reg_94 = reg_94;

		VC_DEV_LOG("vc check reg_00=0x%x, reg_08=0x%x, reg_88=0x%x, reg_90=0x%x, reg_94=0x%x\n",
			reg_00, reg_08, reg_88, reg_90, reg_94);

		ret = 0;
		break;
	}
	default:
		break;
	}
	return ret;
}

static int __maybe_unused venc_drv_register_cb(void *dev)
{
	struct base_m_cb_info reg_cb;

	reg_cb.module_id	= E_MODULE_VCODEC;
	reg_cb.dev		= (void *)dev;
	reg_cb.cb		= venc_drv_cb;

	return base_reg_module_cb(&reg_cb);
}

int venc_clk_enable(void)
{
	drv_venc_set_chn_resume();
	return 0;
}

int venc_clk_disable(void)
{
	drv_venc_set_chn_suspend();
	vpu_manager_suspend();

	return 0;
}

static int vc_probe(osal_platform_device *pdev)
{
	int ret = 0;

	VC_DEV_LOG("%s:%d(): +\n", __func__, __LINE__);
	osal_memset(&g_vc_drv, 0, sizeof(struct vc_drv_device));
	g_vc_pdev = pdev;
	g_vc_drv.vpu_axi_clk = osal_platform_get_clk_byname(pdev,
						"reg_vc_clk_video_axi_en");
	g_vc_drv.vpu_combo_apb_clk = osal_platform_get_clk_byname(pdev,
						"reg_clk_apb_en_vcsys");
	if (!g_vc_drv.vpu_axi_clk || !g_vc_drv.vpu_combo_apb_clk) {
		VC_DEV_LOG("%s:%d(): missing combo clock axi=%p apb=%p\n",
			__func__, __LINE__, g_vc_drv.vpu_axi_clk,
			g_vc_drv.vpu_combo_apb_clk);
		if (g_vc_drv.vpu_axi_clk)
			osal_clk_put(NULL, g_vc_drv.vpu_axi_clk);
		if (g_vc_drv.vpu_combo_apb_clk)
			osal_clk_put(NULL, g_vc_drv.vpu_combo_apb_clk);
		g_vc_drv.vpu_axi_clk = NULL;
		g_vc_drv.vpu_combo_apb_clk = NULL;
		g_vc_pdev = NULL;
		return -1;
	}
	osal_clk_prepare(g_vc_drv.vpu_axi_clk);
	osal_clk_prepare(g_vc_drv.vpu_combo_apb_clk);

	ret = vpu_dev_register();
	if (ret) {
		osal_clk_unprepare(g_vc_drv.vpu_axi_clk);
		osal_clk_unprepare(g_vc_drv.vpu_combo_apb_clk);
		osal_clk_put(NULL, g_vc_drv.vpu_axi_clk);
		osal_clk_put(NULL, g_vc_drv.vpu_combo_apb_clk);
		g_vc_drv.vpu_axi_clk = NULL;
		g_vc_drv.vpu_combo_apb_clk = NULL;
		g_vc_pdev = NULL;
		return ret;
	}
	/* Online VPSS/SBM uses the VCODEC callback to switch the active encoder
	 * before the VPSS job is scheduled. Keep this registration aligned with
	 * the Linux platform path. Non-SBM FBM routes do not invoke the switch
	 * callback, so registering it does not change their frame path. */
	ret = venc_drv_register_cb((void *)&g_vc_drv);
	if (ret != 0) {
		VC_DEV_LOG("venc callback registration failed: %d\n", ret);
		vpu_dev_unregister();
		if (g_vc_drv.vpu_axi_clk) {
			osal_clk_unprepare(g_vc_drv.vpu_axi_clk);
			osal_clk_put(NULL, g_vc_drv.vpu_axi_clk);
			g_vc_drv.vpu_axi_clk = NULL;
		}
		if (g_vc_drv.vpu_combo_apb_clk) {
			osal_clk_unprepare(g_vc_drv.vpu_combo_apb_clk);
			osal_clk_put(NULL, g_vc_drv.vpu_combo_apb_clk);
			g_vc_drv.vpu_combo_apb_clk = NULL;
		}
		g_vc_pdev = NULL;
		return ret;
	}
	VC_DEV_LOG("%s:%d(): -\n", __func__, __LINE__);

	return ret;
}

static int vc_remove(osal_platform_device *pdev)
{
	vpu_dev_unregister();
	if (g_vc_drv.vpu_axi_clk) {
		osal_clk_unprepare(g_vc_drv.vpu_axi_clk);
		osal_clk_put(NULL, g_vc_drv.vpu_axi_clk);
		g_vc_drv.vpu_axi_clk = NULL;
	}
	if (g_vc_drv.vpu_combo_apb_clk) {
		osal_clk_unprepare(g_vc_drv.vpu_combo_apb_clk);
		osal_clk_put(NULL, g_vc_drv.vpu_combo_apb_clk);
		g_vc_drv.vpu_combo_apb_clk = NULL;
	}
	g_vc_pdev = NULL;
	return 0;
}

static osal_platform_driver vc_driver = {
	.name = "soph-vc-drv",
	.probe = vc_probe,
	.remove = vc_remove,
	.of_match_table = "cvitek,vc",
	.resource_table = vc_resource_table,
	.resource_count = ARRAY_SIZE(vc_resource_table),
};

osal_module_platform_driver(vc_driver);

void vc_seq_puts(void *file, const char *s) {
	printf(s);
}

void vc_seq_printf (void *file, const char *fmt, ...) {
	va_list args;

	if (!fmt)
		return;

	va_start(args, fmt);
	vprintf(fmt, args);
	va_end(args);
}

char *get_ut_version(void)
{
	return NULL;
}

char* vc_strcpy(char *dst, const char *src)
{
	return strcpy(dst, src);
}
