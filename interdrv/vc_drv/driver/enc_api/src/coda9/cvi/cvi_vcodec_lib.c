/*
 * Copyright Cvitek Technologies Inc.
 *
 * Created Time: July, 2020
 */
#include "cvi_vcodec_lib.h"
#include "vdi_osal.h"

#ifdef CLI_DEBUG_SUPPORT
#include "tcli.h"

void vcodec_register_cmd(void);
#endif

static atomic_t vcodecInited = ATOMIC_INIT(false);

#ifdef PLATFORM_ALIOS
unsigned int vcodec_mask = (CVI_MASK_CURR | CVI_MASK_TRACE | CVI_MASK_CFG | CVI_MASK_RC);
unsigned int vcodec_level = 7;
#else
unsigned int vcodec_mask = (CVI_MASK_ERR | CVI_MASK_WARN);
unsigned int vcodec_level = NONE;
#endif
module_param(vcodec_mask, uint, 0644);
MODULE_PARM_DESC(vcodec_mask,
	"Coda9 log mask: Linux default ERR|WARN; set TRACE/CFG/RC bits to enable diagnostics");
module_param(vcodec_level, uint, 0644);
MODULE_PARM_DESC(vcodec_level,
	"Coda9 LogMsg maximum level: NONE=0 INFO=1 WARN=2 ERR=3 TRACE=4");

/* Enable address remap: VPU DMA writes past the frame buffer by up to one
 * page (256KB). Without remap, this corrupts adjacent k_mm heap blocks.
 * With remap enabled, the VPU's MMU constrains DMA to the page-mapped
 * region. The 256KB guard (VDI_ION_TAIL_GUARD_SIZE) absorbs any residual
 * overflow past the last page during channel close. */
unsigned int addrRemapEn = 1;
module_param(addrRemapEn, uint, 0644);
MODULE_PARM_DESC(addrRemapEn, "Enable Coda9 address-remap framebuffer allocation");
unsigned int ARMode = AR_MODE_OFFSET;
module_param(ARMode, uint, 0644);
MODULE_PARM_DESC(ARMode, "Coda9 address-remap mode: 0=original, 1=offset");
uint ARExtraLine = AR_DEFAULT_EXTRA_LINE;
module_param(ARExtraLine, uint, 0644);
MODULE_PARM_DESC(ARExtraLine, "Coda9 address-remap extra lines; sampled when a VENC channel is initialized");

unsigned int coda9_rotation;
module_param(coda9_rotation, uint, 0644);
MODULE_PARM_DESC(coda9_rotation, "Coda9 H.264 rotation angle: 0, 90, 180 or 270");

unsigned int coda9_mirror;
module_param(coda9_mirror, uint, 0644);
MODULE_PARM_DESC(coda9_mirror, "Coda9 H.264 mirror direction: 0=none, 1=vertical, 2=horizontal, 3=both");

int cviVcodecInit(void)
{
	bool expect = false;

	if (atomic_cmpxchg(&vcodecInited, expect, true)) {
		CVI_VC_INFO("vcodecInited\n");
		return -1;
	}

#ifdef CLI_DEBUG_SUPPORT
	TcliInit();
	vcodec_register_cmd();
#endif

	cviVcodecMask();
	CVI_VC_TRACE("CODA9_ADDR_REMAP_CONFIG: addrRemapEn=%u ARMode=%u ARExtraLine=%u\n",
		addrRemapEn, ARMode, ARExtraLine);

	return 0;
}

void cviVcodecDeinit(void)
{
	atomic_set(&vcodecInited, false);
}

void cviVcodecMask(void)
{
	SetMaxLogLevel(vcodec_level);

	CVI_VC_TRACE("max_log_level = %d\n", GetMaxLogLevel());
}

int cviVcodecGetEnv(char *envVar)
{
	if (strcmp(envVar, "addrRemapEn") == 0)
		return addrRemapEn;

	if (strcmp(envVar, "ARMode") == 0)
		return ARMode;

	if (strcmp(envVar, "ARExtraLine") == 0)
		return ARExtraLine;

	if (strcmp(envVar, "coda9_rotation") == 0)
		return coda9_rotation;

	if (strcmp(envVar, "coda9_mirror") == 0)
		return coda9_mirror;

	return -1;
}

int cviSetCoreIdx(int *pCoreIdx, CodStd stdMode)
{
	if (stdMode == STD_AVC) {
		*pCoreIdx = 0;
	} else {
		CVI_VC_ERR("Phobos3 Coda9 venc supports H.264 only, stdMode = %d\n",
			   stdMode);
		CVI_VC_ERR("stdMode = %d\n", stdMode);
		return -1;
	}

	CVI_VC_TRACE("stdMode = %d, coreIdx = %d\n", stdMode, *pCoreIdx);

	return 0;
}

Uint64 cviGetCurrentTime(void)
{
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
	struct timespec64 ts;
#else
	struct timespec ts;
#endif

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
	ktime_get_ts64(&ts);
#else
	ktime_get_ts(&ts);
#endif

	return ts.tv_sec * 1000000 + ts.tv_nsec / 1000; // in us
}
