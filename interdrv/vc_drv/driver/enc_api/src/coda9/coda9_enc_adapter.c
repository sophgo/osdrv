#include "vc_cfg.h"

#ifdef ENABLE_CODA988_ENC

#ifndef PLATFORM_ALIOS
#include <linux/moduleparam.h>
#include <linux/mutex.h>
#include <linux/io.h>
#include <linux/errno.h>
#include <linux/ktime.h>
#endif

#include "coda9_enc_adapter.h"
#include "coda9_sbm.h"
#include "coda9_vpu_bridge.h"
#include "coda9_type_map.h"
#include "osal_types.h"
#include "drv_venc.h"
#include "osal.h"
#include "datastructure.h"

// #include "cvi_h265_interface.h"
#include "cvi_vcodec_lib.h"
#include "cvi_enc_internal.h"
#include "cvi_enc_rc.h"
#include "vdi.h"
#include "vdi_osal.h"
#include "vpuapifunc.h"
#include "vpu_dev.h"

extern const struct venc_encoder_ops coda9_encoder_ops;
extern void vc_seq_printf(void *file, const char *fmt, ...);

#define CODA9_RET_VCODEC_TIMEOUT (-2)
#define CODA9_READY_STREAM_DEPTH 8
/* Keep pr_info-compatible call-site alignment while selecting VENC debug. */
#define vencdbg(fmt, ...) DRV_VENC_DBG(fmt, ##__VA_ARGS__)

struct coda9_ready_stream {
	struct st_pack_s pack[CODA9_MAX_NUM_PACKS];
	int pack_count;
	unsigned int seq;
	unsigned int mean_qp;
	uint64_t enc_hw_time;
};

/* Adapter resources are shared. Firmware is initialized later by
 * VPU_InitWithBitcode(), exactly once for the VPU core. */
static int g_coda9_adapter_initialized;
static bool g_coda9_vdi_ready;
static DEFINE_MUTEX(g_coda9_lifecycle_lock);

/* A fixed reserved-memory mirror makes the completed elementary stream
 * directly readable from the PLD backdoor after ReleaseStream(). */
static bool coda9_pld_dump_enable;
static unsigned long coda9_pld_dump_used;
static unsigned long long coda9_pld_dump_phys;
static unsigned long long coda9_pld_dump_size;
static bool coda9_pld_dump_overflow;
static DEFINE_MUTEX(coda9_pld_dump_lock);

static int coda9_close_cvi_handle(void *handle, int chn)
{
	int ret;

	if (!handle)
		return -1;

	if (coda9_sbm_lock_hw(chn, "adapter-close"))
		return -1;

	ret = cviVEncClose(handle);
	coda9_sbm_unlock_hw(chn, "adapter-close");
	return ret;
}

module_param_named(coda9_pld_dump_enable, coda9_pld_dump_enable, bool, 0644);
MODULE_PARM_DESC(coda9_pld_dump_enable,
		 "Mirror Coda9 encoded ES into the PLD reserved-memory dump buffer");
module_param_named(coda9_pld_dump_used, coda9_pld_dump_used, ulong, 0444);
MODULE_PARM_DESC(coda9_pld_dump_used,
		 "Bytes written to the PLD ES dump buffer by the current encode run");
module_param_named(coda9_pld_dump_phys, coda9_pld_dump_phys, ullong, 0444);
module_param_named(coda9_pld_dump_size, coda9_pld_dump_size, ullong, 0444);
module_param_named(coda9_pld_dump_overflow, coda9_pld_dump_overflow, bool, 0444);

static void coda9_map_rc_param(const struct rc_param_s *vc_rc,
			       cviRcParam *coda_rc)
{
	osal_memset(coda_rc, 0, sizeof(*coda_rc));

	coda_rc->u32ThrdLv = vc_rc->u32_thrd_lv;
	coda_rc->bBgEnhanceEn = vc_rc->b_bg_enhance_en;
	coda_rc->s32BgDeltaQp = vc_rc->s32_bg_delta_qp;
	coda_rc->u32RowQpDelta = vc_rc->u32_row_qp_delta;
	coda_rc->firstFrmstartQp = vc_rc->first_frm_start_qp;
	coda_rc->s32ChangePos = vc_rc->s32_change_pos;
	coda_rc->u32MaxIprop = vc_rc->u32_max_iprop;
	coda_rc->u32MinIprop = vc_rc->u32_min_iprop;
	coda_rc->u32MaxQp = vc_rc->u32_max_qp;
	coda_rc->u32MinQp = vc_rc->u32_min_qp;
	coda_rc->u32MaxIQp = vc_rc->u32_max_iqp;
	coda_rc->u32MinIQp = vc_rc->u32_min_iqp;
	coda_rc->s32MinStillPercent = vc_rc->s32_min_still_percent;
	coda_rc->u32MaxStillQP = vc_rc->u32_max_still_qp;
	coda_rc->u32MotionSensitivity = vc_rc->u32_motion_sensitivity;
	coda_rc->s32AvbrFrmLostOpen = vc_rc->s32_avbr_frm_lost_open;
	coda_rc->s32AvbrFrmGap = vc_rc->s32_avbr_frm_gap;
	coda_rc->s32AvbrPureStillThr = vc_rc->s32_avbr_pure_still_thr;
	coda_rc->s32InitialDelay = vc_rc->s32_initial_delay;
	coda_rc->s32MaxReEncodeTimes = vc_rc->s32_max_re_encode_times;
}

static bool coda9_pld_dump_start(void)
{
	struct dev_info *io_info = g_vepu_io_info;

	if (!READ_ONCE(coda9_pld_dump_enable))
		return false;
	if (!io_info || !io_info->pld_es_dump_virt ||
	    !io_info->pld_es_dump_size) {
		pr_err("CODA9_PLD_DUMP: enabled but reserved memory is unavailable\n");
		return false;
	}

	mutex_lock(&coda9_pld_dump_lock);
	coda9_pld_dump_used = 0;
	coda9_pld_dump_overflow = false;
	coda9_pld_dump_phys = io_info->pld_es_dump_phys;
	coda9_pld_dump_size = io_info->pld_es_dump_size;
	mutex_unlock(&coda9_pld_dump_lock);

	CVI_VC_TRACE("CODA9_PLD_DUMP: start base=0x%llx size=0x%llx\n",
		coda9_pld_dump_phys, coda9_pld_dump_size);
	return true;
}

static void coda9_pld_dump_append(coda9_adapter_ctx_s *ctx,
				  const void *src, unsigned int len)
{
	struct dev_info *io_info;

	if (!ctx->pld_dump_started || !src || !len)
		return;

	io_info = g_vepu_io_info;
	if (!io_info || !io_info->pld_es_dump_virt)
		return;

	mutex_lock(&coda9_pld_dump_lock);
	if (coda9_pld_dump_used > coda9_pld_dump_size ||
	    len > coda9_pld_dump_size - coda9_pld_dump_used) {
		if (!coda9_pld_dump_overflow)
			pr_err("CODA9_PLD_DUMP: overflow used=0x%lx append=0x%x size=0x%llx\n",
			       coda9_pld_dump_used, len, coda9_pld_dump_size);
		coda9_pld_dump_overflow = true;
	} else {
		memcpy_toio((u8 __iomem *)io_info->pld_es_dump_virt +
			    coda9_pld_dump_used, src, len);
		wmb();
		coda9_pld_dump_used += len;
	}
	mutex_unlock(&coda9_pld_dump_lock);
}

static void coda9_pld_dump_finish(coda9_adapter_ctx_s *ctx)
{
	if (!ctx->pld_dump_started)
		return;

	mutex_lock(&coda9_pld_dump_lock);
	wmb();
	CVI_VC_TRACE("CODA9_PLD_DUMP: complete base=0x%llx used=0x%lx overflow=%u\n",
		coda9_pld_dump_phys, coda9_pld_dump_used,
		coda9_pld_dump_overflow);
	mutex_unlock(&coda9_pld_dump_lock);
	ctx->pld_dump_started = false;
}

static void coda9_free_ready_stream(struct coda9_ready_stream *ready)
{
	int i;

	if (!ready)
		return;

	for (i = 0; i < ready->pack_count && i < CODA9_MAX_NUM_PACKS; i++) {
		if (ready->pack[i].addr && ready->pack[i].need_free) {
			vencdbg("CODA9_PACK_FREE: seq=%u idx=%d addr=%px phy=0x%llx len=%d need_free=%d\n",
				ready->seq, i, ready->pack[i].addr,
				(unsigned long long)ready->pack[i].u64_phy_addr,
				ready->pack[i].len, ready->pack[i].need_free);
			vdi_ion_free(ready->pack[i].addr);
			ready->pack[i].addr = NULL;
			ready->pack[i].u64_phy_addr = 0;
			ready->pack[i].need_free = 0;
		}
	}
	ready->pack_count = 0;
}

static void coda9_flush_ready_queue(coda9_adapter_ctx_s *ctx)
{
	struct coda9_ready_stream *ready;

	if (!ctx || !ctx->ready_stream_queue)
		return;

	while ((ready = queue_dequeue(ctx->ready_stream_queue)) != NULL)
		coda9_free_ready_stream(ready);
	queue_flush(ctx->ready_stream_queue);
}

static void coda9_free_delivered_stream_locked(coda9_adapter_ctx_s *ctx)
{
	if (!ctx || !ctx->delivered_stream_valid || !ctx->delivered_stream)
		return;

	coda9_free_ready_stream(ctx->delivered_stream);
	ctx->delivered_stream_valid = false;
	ctx->stream_pending = false;
	if (ctx->vc_stream_queue)
		queue_flush(ctx->vc_stream_queue);
}

static bool coda9_uses_ready_stream_locked(coda9_adapter_ctx_s *ctx)
{
	return ctx->bind_mode || ctx->sbm_enable ||
	       ctx->serial_frame_mode || ctx->delivered_stream_valid;
}

static int coda9_capture_ready_stream_locked(coda9_adapter_ctx_s *ctx)
{
	struct coda9_ready_stream ready;
	struct coda9_ready_stream *dropped;
	stStreamPack *cvi_psp;
	int ret;
	int i;

	if (!ctx || !ctx->frame_done_pending || !ctx->cvi_stream_info ||
	    !ctx->ready_stream_queue)
		return 0;

	osal_memset(&ready, 0, sizeof(ready));
	osal_memset(ctx->cvi_stream_info, 0, sizeof(cviVEncStreamInfo));
	ret = cviVEncGetStream(ctx->cvi_handle, ctx->cvi_stream_info, -1);
	if (ret != 0) {
		pr_err("CODA9: capture ready stream get failed, ret=%d\n", ret);
		ctx->frame_done_pending = false;
		return ret;
	}

	cvi_psp = ctx->cvi_stream_info->psp;
	if (!cvi_psp || cvi_psp->totalPacks <= 0) {
		pr_warn("CODA9: capture ready stream empty\n");
		ret = OSAL_ETIME;
		goto release_backend;
	}
	if (cvi_psp->totalPacks > CODA9_MAX_NUM_PACKS) {
		pr_err("CODA9: capture pack count %d exceeds limit %d\n",
		       cvi_psp->totalPacks, CODA9_MAX_NUM_PACKS);
		ret = DRV_ERR_VENC_ILLEGAL_PARAM;
		goto release_backend;
	}

	ready.seq = ctx->next_stream_seq++;
	ready.mean_qp = ctx->cvi_stream_info->u32MeanQp;
	ready.enc_hw_time = ctx->cvi_stream_info->encHwTime;
	for (i = 0; i < cvi_psp->totalPacks && i < CODA9_MAX_NUM_PACKS; i++) {
		stPack *cvi_pack = &cvi_psp->pack[i];
		struct st_pack_s *vc_pack = &ready.pack[ready.pack_count];
		void *copy;

		if (!cvi_pack->bUsed)
			continue;
		if (!cvi_pack->addr || cvi_pack->len <= 0)
			continue;

		copy = vdi_ion_alloc(cvi_pack->len);
		if (!copy) {
			ret = DRV_ERR_VENC_NOMEM;
			goto free_ready;
		}
		osal_memcpy(copy, cvi_pack->addr, cvi_pack->len);
		vc_pack->u64_phy_addr = virt_to_phys(copy);
		vc_pack->addr = copy;
		vc_pack->len = cvi_pack->len;
		vc_pack->nal_type = cvi_pack->cviNalType;
		vc_pack->need_free = 1;
		vc_pack->u64_pts = cvi_pack->u64PTS;
		vc_pack->b_used = cvi_pack->bUsed;
		vc_pack->u32_enc_hw_time = ctx->cvi_stream_info->encHwTime;
		vdi_flush_ion_cache(vc_pack->u64_phy_addr, vc_pack->addr,
				    vc_pack->len);
		coda9_pld_dump_append(ctx, cvi_pack->addr, cvi_pack->len);
		ready.pack_count++;
	}
	if (!ready.pack_count) {
		ret = OSAL_ETIME;
		goto release_backend;
	}

	if (queue_enqueue(ctx->ready_stream_queue, &ready) <= 0) {
		dropped = queue_dequeue(ctx->ready_stream_queue);
		if (dropped) {
			pr_warn("CODA9: ready stream queue full, drop oldest chn=%d seq=%u\n",
				ctx->cvi_init_cfg.s32ChnNum, dropped->seq);
			coda9_free_ready_stream(dropped);
		}
		if (queue_enqueue(ctx->ready_stream_queue, &ready) <= 0) {
			pr_err("CODA9: enqueue ready stream failed chn=%d seq=%u\n",
			       ctx->cvi_init_cfg.s32ChnNum, ready.seq);
			ret = DRV_ERR_VENC_BUSY;
			goto free_ready;
		}
	}
	vencdbg("CODA9: captured async stream chn=%d seq=%u packs=%d ready=%u\n",
		ctx->cvi_init_cfg.s32ChnNum, ready.seq, ready.pack_count,
		queue_get_cnt(ctx->ready_stream_queue));
	ret = 0;
	goto release_backend;

free_ready:
	coda9_free_ready_stream(&ready);
release_backend:
	{
		int release_ret;

		release_ret = cviVEncReleaseStream(ctx->cvi_handle,
						   ctx->cvi_stream_info);
		if (release_ret != 0)
			pr_err("CODA9: release backend stream after capture failed, ret=%d\n",
			       release_ret);
		if (!ret)
			ret = release_ret;
	}
	ctx->frame_done_pending = false;
	return ret;
}

int coda9_enc_adapter_capture_ready_stream(void *handle)
{
	coda9_adapter_ctx_s *ctx = handle;
	int ret;

	if (!ctx)
		return DRV_ERR_VENC_NULL_PTR;

	mutex_lock(&ctx->stream_lock);
	ret = coda9_capture_ready_stream_locked(ctx);
	mutex_unlock(&ctx->stream_lock);

	return ret;
}

static int coda9_discard_ready_stream(coda9_adapter_ctx_s *ctx)
{
	int ret;
	bool async_enable = true;

	if (!ctx || !ctx->frame_done_pending || !ctx->cvi_stream_info)
		return 0;

	/*
	 * WAIT_FRAME_DONE has already consumed the VDI IRQ and populated
	 * tStreamInfo. Consume the completion token here and release the
	 * backend packs without exposing them to userspace.
	 */
	ret = cviVEncIoctl(ctx->cvi_handle, CVI_H26X_OP_SET_ASYNC_ENABLE,
			   &async_enable);
	if (ret != 0) {
		pr_err("CODA9: enable async for discard failed, ret=%d\n", ret);
		ctx->frame_done_pending = false;
		return ret;
	}

	osal_memset(ctx->cvi_stream_info, 0, sizeof(cviVEncStreamInfo));
	/* Block mode consumes the completion token already signalled by
	 * WAIT_FRAME_DONE; a zero timeout would skip wait_for_completion(). */
	ret = cviVEncGetStream(ctx->cvi_handle, ctx->cvi_stream_info, -1);
	if (ret != 0) {
		pr_err("CODA9: discard ready stream get failed, ret=%d\n", ret);
		ctx->frame_done_pending = false;
		return ret;
	}

	ret = cviVEncReleaseStream(ctx->cvi_handle, ctx->cvi_stream_info);
	if (ret != 0)
		pr_err("CODA9: discard ready stream release failed, ret=%d\n",
		       ret);
	ctx->frame_done_pending = false;
	return ret;
}

int coda9_enc_dev_set_serial_frame_mode(void *handle, bool enable)
{
	coda9_adapter_ctx_s *ctx = handle;
	bool async_enable = enable;
	int cleanup_ret;
	int ret = 0;

	if (!ctx)
		return DRV_ERR_VENC_NULL_PTR;

	mutex_lock(&ctx->stream_lock);
	if (enable) {
		if (ctx->serial_frame_mode)
			goto out_unlock;
		if (ctx->frame_done_pending || ctx->stream_pending ||
		    ctx->delivered_stream_valid) {
			ret = DRV_ERR_VENC_BUSY;
			goto out_unlock;
		}
	} else {
		if (ctx->frame_done_pending) {
			cleanup_ret = coda9_discard_ready_stream(ctx);
			if (!ret)
				ret = cleanup_ret;
		}
		coda9_flush_ready_queue(ctx);
		if (!ctx->delivered_stream_valid) {
			ctx->stream_pending = false;
			if (ctx->vc_stream_queue)
				queue_flush(ctx->vc_stream_queue);
		}
	}

	cleanup_ret = cviVEncIoctl(ctx->cvi_handle,
				   CVI_H26X_OP_SET_ASYNC_ENABLE,
				   &async_enable);
	if (!ret)
		ret = cleanup_ret;
	if (cleanup_ret == 0)
		ctx->serial_frame_mode = enable;

out_unlock:
	mutex_unlock(&ctx->stream_lock);
	return ret;
}

bool coda9_enc_dev_has_delivered_stream(void *handle)
{
	coda9_adapter_ctx_s *ctx = handle;
	bool delivered;

	if (!ctx)
		return false;

	mutex_lock(&ctx->stream_lock);
	delivered = ctx->delivered_stream_valid;
	mutex_unlock(&ctx->stream_lock);

	return delivered;
}

void coda9_enc_dev_init(void)
{
	int ret;

	mutex_lock(&g_coda9_lifecycle_lock);

	if (g_coda9_adapter_initialized) {
		vencdbg("CODA9_TRACE: adapter already initialized, preparing VDI\n");
		ret = coda9_vpu_adapter_prepare_vdi();
		g_coda9_vdi_ready = (ret == 0);
		goto out;
	}

	vencdbg("CODA9_TRACE: adapter init enter\n");
	cviVcodecInit();
	vencdbg("CODA9_TRACE: cviVcodecInit done, calling coda9_vpu_adapter_init\n");
	ret = coda9_vpu_adapter_init();
	if (ret < 0) {
		pr_err("CODA9_TRACE: coda9_vpu_adapter_init failed ret=%d\n", ret);
		g_coda9_vdi_ready = false;
		goto out;
	}
	vencdbg("CODA9_TRACE: coda9_vpu_adapter_init done ret=%d\n", ret);
	g_coda9_adapter_initialized = 1;
	g_coda9_vdi_ready = true;

out:
	mutex_unlock(&g_coda9_lifecycle_lock);
}

void coda9_enc_dev_deinit(void)
{
	mutex_lock(&g_coda9_lifecycle_lock);

	if (!g_coda9_adapter_initialized) {
		mutex_unlock(&g_coda9_lifecycle_lock);
		return;
	}

	if (vdi_get_task_num(0) > 0)
		pr_warn("CODA9_TRACE: deinit with active VDI tasks=%d\n",
			vdi_get_task_num(0));

	coda9_vpu_adapter_deinit();
	g_coda9_vdi_ready = false;
	g_coda9_adapter_initialized = 0;
	cviVcodecDeinit();

	mutex_unlock(&g_coda9_lifecycle_lock);
}

void *coda9_enc_dev_open(struct init_enc_cfg_s *init_enc_cfg)
{
	coda9_adapter_ctx_s *ctx = NULL;
	int rotation;
	int mirror;
	int ret;

	if (!init_enc_cfg)
		return NULL;

	mutex_lock(&g_coda9_lifecycle_lock);

	if (!g_coda9_adapter_initialized) {
		pr_err("CODA9_TRACE: coda9_enc_dev_open rejected: VPU adapter is not initialized\n");
		goto out;
	}

	/* dev_init has a void API. Retry here only when its VDI preparation
	 * failed, so the failure can be propagated to channel creation. */
	if (!g_coda9_vdi_ready) {
		ret = coda9_vpu_adapter_prepare_vdi();
		if (ret < 0) {
			pr_err("CODA9_TRACE: coda9_enc_dev_open rejected: VDI prepare failed ret=%d\n",
				ret);
			goto out;
		}
		g_coda9_vdi_ready = true;
	}

	ctx = osal_calloc(1, sizeof(coda9_adapter_ctx_s));
	if (!ctx)
		goto out;
	mutex_init(&ctx->stream_lock);
	mutex_init(&ctx->wait_frame_done_lock);

	coda9_map_init_enc_cfg(init_enc_cfg, &ctx->cvi_init_cfg);
	CVI_VC_TRACE("CODA9_RECON_CFG_REQUEST: chn=%d rec_ref_shared=%d addrRemapEn=%d\n",
		init_enc_cfg->s32_chn_num, init_enc_cfg->rec_ref_shared,
		ctx->cvi_init_cfg.addrRemapEn);

	if (init_enc_cfg->codec == CODEC_JPEG) {
		ctx->cvi_init_cfg.init_jpeg_cfg = NULL;
	}

	/* Store rotation/mirror from vc_cfg - coda988 applies these via
	 * VPU_EncGiveCommand inside initEncoder() on the START ioctl path.
	 * We inject them into TestEncConfig before START. */
	rotation = cviVcodecGetEnv("coda9_rotation");
	mirror = cviVcodecGetEnv("coda9_mirror");
	if (rotation != 0 && rotation != 90 && rotation != 180 && rotation != 270) {
		pr_err("CODA9_ROTATION: invalid angle=%d\n", rotation);
		osal_free(ctx);
		ctx = NULL;
		goto out;
	}
	if (mirror < 0 || mirror > 3) {
		pr_err("CODA9_ROTATION: invalid mirror=%d\n", mirror);
		osal_free(ctx);
		ctx = NULL;
		goto out;
	}
	ctx->rotation_angle = rotation;
	ctx->mirror_direction = mirror;
	vencdbg("CODA9_ROTATION: angle=%d mirror=%d\n", rotation, mirror);

	ctx->cvi_handle = cviVEncOpen(&ctx->cvi_init_cfg);
	if (!ctx->cvi_handle) {
		pr_err("CODA9_TRACE: cviVEncOpen returned NULL chn=%d codec=%d\n",
		       ctx->cvi_init_cfg.s32ChnNum, ctx->cvi_init_cfg.codec);
		osal_free(ctx);
		ctx = NULL;
		goto out;
	}

	ctx->cvi_stream_info = osal_calloc(1, sizeof(cviVEncStreamInfo));
	if (!ctx->cvi_stream_info) {
		coda9_close_cvi_handle(ctx->cvi_handle,
				       ctx->cvi_init_cfg.s32ChnNum);
		osal_free(ctx);
		ctx = NULL;
		g_coda9_vdi_ready = false;
		goto out;
	}

	/* Pre-allocate queue for stream pack translation.
	 * Each get_stream call will enqueue packs here. */
	ctx->vc_stream_queue = queue_create(CODA9_MAX_NUM_PACKS, sizeof(struct st_pack_s));
	if (!ctx->vc_stream_queue) {
		osal_free(ctx->cvi_stream_info);
		coda9_close_cvi_handle(ctx->cvi_handle,
				       ctx->cvi_init_cfg.s32ChnNum);
		osal_free(ctx);
		ctx = NULL;
		g_coda9_vdi_ready = false;
		goto out;
	}
	ctx->ready_stream_queue = queue_create(CODA9_READY_STREAM_DEPTH,
					       sizeof(struct coda9_ready_stream));
	if (!ctx->ready_stream_queue) {
		queue_destroy(ctx->vc_stream_queue);
		osal_free(ctx->cvi_stream_info);
		coda9_close_cvi_handle(ctx->cvi_handle,
				       ctx->cvi_init_cfg.s32ChnNum);
		osal_free(ctx);
		ctx = NULL;
		g_coda9_vdi_ready = false;
		goto out;
	}
	ctx->delivered_stream = osal_calloc(1, sizeof(struct coda9_ready_stream));
	if (!ctx->delivered_stream) {
		queue_destroy(ctx->ready_stream_queue);
		queue_destroy(ctx->vc_stream_queue);
		osal_free(ctx->cvi_stream_info);
		coda9_close_cvi_handle(ctx->cvi_handle,
				       ctx->cvi_init_cfg.s32ChnNum);
		osal_free(ctx);
		ctx = NULL;
		g_coda9_vdi_ready = false;
		goto out;
	}

out:
	mutex_unlock(&g_coda9_lifecycle_lock);
	return ctx;
}

int coda9_enc_dev_close(void *handle)
{
	coda9_adapter_ctx_s *ctx = (coda9_adapter_ctx_s *)handle;
	int ret;

	if (!ctx)
		return -1;

	coda9_pld_dump_finish(ctx);

	mutex_lock(&ctx->stream_lock);
	if (ctx->frame_done_pending)
		coda9_discard_ready_stream(ctx);
	coda9_flush_ready_queue(ctx);
	coda9_free_delivered_stream_locked(ctx);
	mutex_unlock(&ctx->stream_lock);

	if (ctx->vc_stream_queue)
		queue_destroy(ctx->vc_stream_queue);
	if (ctx->ready_stream_queue)
		queue_destroy(ctx->ready_stream_queue);

	if (ctx->cvi_stream_info)
		osal_free(ctx->cvi_stream_info);
	if (ctx->delivered_stream)
		osal_free(ctx->delivered_stream);

	mutex_lock(&g_coda9_lifecycle_lock);
	ret = coda9_close_cvi_handle(ctx->cvi_handle,
				      ctx->cvi_init_cfg.s32ChnNum);
	g_coda9_vdi_ready = (vdi_get_task_num(0) > 0);
	mutex_unlock(&g_coda9_lifecycle_lock);
	mutex_destroy(&ctx->stream_lock);
	mutex_destroy(&ctx->wait_frame_done_lock);
	osal_free(ctx);
	return ret;
}

int coda9_enc_dev_enc_one_pic(void *handle, struct enc_one_pic_cfg_s *pic_cfg, int milli_sec)
{
	coda9_adapter_ctx_s *ctx = (coda9_adapter_ctx_s *)handle;
	cviEncOnePicCfg cvi_pic_cfg;

	if (!ctx || !pic_cfg)
		return DRV_ERR_VENC_NULL_PTR;

	coda9_map_enc_one_pic_cfg(pic_cfg, &cvi_pic_cfg);
	return cviVEncEncOnePic(ctx->cvi_handle, &cvi_pic_cfg, milli_sec);
}

int coda9_enc_dev_get_stream(void *handle, struct venc_strm_info_s *stream_info, int milli_sec)
{
	coda9_adapter_ctx_s *ctx = (coda9_adapter_ctx_s *)handle;
	struct coda9_ready_stream *ready;
	stStreamPack *cvi_psp;
	int ret;
	int i;

	if (!ctx || !stream_info || !ctx->cvi_stream_info ||
	    !ctx->vc_stream_queue || !ctx->ready_stream_queue)
		return DRV_ERR_VENC_NULL_PTR;

	mutex_lock(&ctx->stream_lock);
	/*
	 * In bind/SBM async handoff mode WAIT_FRAME_DONE already captured the
	 * stream into ready_stream_queue and released Coda9's backend packs.
	 * Userspace GetStream must only dequeue that private copy; it must never
	 * wait on semGetStreamCmd or hold the backend stream slot.
	 */
	if (coda9_uses_ready_stream_locked(ctx)) {
		if (ctx->delivered_stream_valid) {
			vencdbg("CODA9: get async stream busy chn=%d delivered=1 ready=%u\n",
				ctx->cvi_init_cfg.s32ChnNum,
				queue_get_cnt(ctx->ready_stream_queue));
			ret = OSAL_EBUSY;
			goto out_unlock;
		}
		ready = queue_dequeue(ctx->ready_stream_queue);
		if (!ready) {
			ret = OSAL_ETIME;
			goto out_unlock;
		}
		*ctx->delivered_stream = *ready;
		ctx->delivered_stream_valid = true;
		ctx->stream_pending = true;
		queue_flush(ctx->vc_stream_queue);
		for (i = 0; i < ready->pack_count && i < CODA9_MAX_NUM_PACKS; i++)
			queue_enqueue(ctx->vc_stream_queue, &ready->pack[i]);
		stream_info->psp = ctx->vc_stream_queue;
		stream_info->enc_hw_time = ready->enc_hw_time;
		stream_info->u32_mean_qp = ready->mean_qp;
		stream_info->seq = ready->seq;
		vencdbg("CODA9: dequeue async stream chn=%d seq=%u packs=%d left_ready=%u\n",
			ctx->cvi_init_cfg.s32ChnNum, ready->seq,
			ready->pack_count, queue_get_cnt(ctx->ready_stream_queue));
		ret = 0;
		goto out_unlock;
	}

	if (ctx->stream_pending) {
		vencdbg("CODA9: get stream pending release chn=%d ready=%u delivered=%u\n",
			ctx->cvi_init_cfg.s32ChnNum,
			queue_get_cnt(ctx->ready_stream_queue),
			ctx->delivered_stream_valid);
		ret = OSAL_EBUSY;
		goto out_unlock;
	}

	osal_memset(ctx->cvi_stream_info, 0, sizeof(cviVEncStreamInfo));

	ret = cviVEncGetStream(ctx->cvi_handle, ctx->cvi_stream_info,
			       milli_sec);
	if (ret == CODA9_RET_VCODEC_TIMEOUT || ret == -EAGAIN ||
	    ret == DRV_ERR_VENC_INIT) {
		ret = OSAL_ETIME;
		goto out_unlock;
	}
	if (ret != 0) {
		ctx->frame_done_pending = false;
		goto out_unlock;
	}

	/* Translate coda988's stStreamPack packs into vc_drv's queue_s.
	 * vid_enc_get_stream() calls queue_get_cnt()/queue_dequeue() on psp,
	 * so we must provide a proper queue_s filled with struct st_pack_s entries. */
	queue_flush(ctx->vc_stream_queue);

	cvi_psp = ctx->cvi_stream_info->psp;
	if (!cvi_psp || cvi_psp->totalPacks <= 0) {
		cviVEncReleaseStream(ctx->cvi_handle, ctx->cvi_stream_info);
		ctx->frame_done_pending = false;
		ret = OSAL_ETIME;
		goto out_unlock;
	}
	if (cvi_psp->totalPacks > MAX_NUM_PACKS) {
		pr_err("CODA9: stream pack count %d exceeds vc_drv ABI limit %d\n",
		       cvi_psp->totalPacks, MAX_NUM_PACKS);
		cviVEncReleaseStream(ctx->cvi_handle, ctx->cvi_stream_info);
		ctx->frame_done_pending = false;
		ret = DRV_ERR_VENC_ILLEGAL_PARAM;
		goto out_unlock;
	}

	for (i = 0; i < cvi_psp->totalPacks && i < CODA9_MAX_NUM_PACKS; i++) {
		stPack *cvi_pack = &cvi_psp->pack[i];
		struct st_pack_s vc_pack;

		if (!cvi_pack->bUsed)
			continue;

		coda9_pld_dump_append(ctx, cvi_pack->addr, cvi_pack->len);

		osal_memset(&vc_pack, 0, sizeof(struct st_pack_s));
		vc_pack.u64_phy_addr = cvi_pack->u64PhyAddr;
		vc_pack.addr = cvi_pack->addr;
		vc_pack.len = cvi_pack->len;
		vc_pack.nal_type = cvi_pack->cviNalType;
		vc_pack.need_free = cvi_pack->need_free;
		vc_pack.u64_pts = cvi_pack->u64PTS;
		vc_pack.b_used = cvi_pack->bUsed;
		queue_enqueue(ctx->vc_stream_queue, &vc_pack);
	}

	stream_info->psp = ctx->vc_stream_queue;
	stream_info->enc_hw_time = ctx->cvi_stream_info->encHwTime;
	stream_info->u32_mean_qp = ctx->cvi_stream_info->u32MeanQp;
	stream_info->seq = cvi_psp->seq;
	ctx->frame_done_pending = false;
	ctx->stream_pending = true;

	ret = 0;

out_unlock:
	mutex_unlock(&ctx->stream_lock);
	return ret;
}

int coda9_enc_dev_release_stream(void *handle, struct st_pack_s *pst_pack, unsigned int packCnt)
{
	coda9_adapter_ctx_s *ctx = (coda9_adapter_ctx_s *)handle;
	int ret;
	unsigned int i;

	if (!ctx)
		return DRV_ERR_VENC_NULL_PTR;
	if (packCnt > MAX_NUM_PACKS)
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	if (packCnt != 0 && !pst_pack)
		return DRV_ERR_VENC_NULL_PTR;
	if (!ctx->cvi_stream_info)
		return DRV_ERR_VENC_NULL_PTR;

	mutex_lock(&ctx->stream_lock);
	if (coda9_uses_ready_stream_locked(ctx)) {
		struct coda9_ready_stream *delivered = ctx->delivered_stream;

		if (!ctx->delivered_stream_valid || !delivered ||
		    packCnt != (unsigned int)delivered->pack_count) {
			pr_err("CODA9: reject async stream release chn=%d packs=%u delivered=%u expected=%d ready=%u\n",
			       ctx->cvi_init_cfg.s32ChnNum, packCnt,
			       ctx->delivered_stream_valid,
			       ctx->delivered_stream_valid ?
			       delivered->pack_count : -1,
			       queue_get_cnt(ctx->ready_stream_queue));
			mutex_unlock(&ctx->stream_lock);
			return DRV_ERR_VENC_ILLEGAL_PARAM;
		}
		for (i = 0; i < packCnt; i++) {
			if (pst_pack[i].addr != delivered->pack[i].addr ||
			    pst_pack[i].u64_phy_addr !=
			    delivered->pack[i].u64_phy_addr ||
			    pst_pack[i].len != delivered->pack[i].len) {
				pr_err("CODA9: async stream release mismatch chn=%d pack=%u addr=%px/%px phy=0x%llx/0x%llx len=%d/%d\n",
				       ctx->cvi_init_cfg.s32ChnNum, i,
				       pst_pack[i].addr,
				       delivered->pack[i].addr,
				       (unsigned long long)
				       pst_pack[i].u64_phy_addr,
				       (unsigned long long)
				       delivered->pack[i].u64_phy_addr,
				       pst_pack[i].len,
				       delivered->pack[i].len);
				mutex_unlock(&ctx->stream_lock);
				return DRV_ERR_VENC_ILLEGAL_PARAM;
			}
		}

		vencdbg("CODA9: release delivered async stream chn=%d seq=%u packs=%u ready=%u\n",
			ctx->cvi_init_cfg.s32ChnNum, delivered->seq, packCnt,
			queue_get_cnt(ctx->ready_stream_queue));
		coda9_free_delivered_stream_locked(ctx);
		mutex_unlock(&ctx->stream_lock);
		return 0;
	}

	/* Release using the same cviVEncStreamInfo that was filled by get_stream.
	 * The psp pointer in cvi_stream_info references the encoder's internal
	 * stStreamPack buffer, which cviVEncReleaseStream uses to mark packs
	 * as released. We must not reconstruct it - we use the saved copy. */
	ret = cviVEncReleaseStream(ctx->cvi_handle, ctx->cvi_stream_info);
	if (!ret)
		ctx->stream_pending = false;
	mutex_unlock(&ctx->stream_lock);
	return ret;
}

int coda9_enc_dev_ioctl(void *handle, int op, void *arg)
{
	coda9_adapter_ctx_s *ctx = (coda9_adapter_ctx_s *)handle;
	int coda9_op;
	int ret = 0;
	int cleanup_ret;
	bool bind_mode;
	bool async_enable;

	if (!ctx)
		return DRV_ERR_VENC_NULL_PTR;

	/* Handle vc_drv GET queries for SBM/SVC - coda988 only has SET ops,
	 * so we track these in the adapter context and return directly. */
	if (op == H26X_OP_GET_SBM_ENABLE) {
		if (!arg)
			return DRV_ERR_VENC_NULL_PTR;
		*(unsigned int *)arg = ctx->sbm_enable;
		return 0;
	}
	if (op == H26X_OP_GET_ENABLE_SVC) {
		if (!arg)
			return DRV_ERR_VENC_NULL_PTR;
		*(unsigned int *)arg = ctx->svc_enable;
		return 0;
	}

	if (op == H26X_OP_SHOW_PKT_INFO) {
		unsigned int ready_cnt = 0;
		unsigned int packet_cnt = 0;

		if (!arg)
			return DRV_ERR_VENC_NULL_PTR;

		mutex_lock(&ctx->stream_lock);
		if (ctx->ready_stream_queue)
			ready_cnt = queue_get_cnt(ctx->ready_stream_queue);
		if (ctx->vc_stream_queue)
			packet_cnt = queue_get_cnt(ctx->vc_stream_queue);
		vc_seq_printf(arg,
			      "ID:%d\t No.num_packet_in_fifo: %u\t fifo_len: %u\t ReadyFrame: %u\t StreamPending: %u\t FrameDonePending: %u\n\n",
			      ctx->cvi_init_cfg.s32ChnNum, packet_cnt,
			      CODA9_MAX_NUM_PACKS, ready_cnt,
			      ctx->stream_pending, ctx->frame_done_pending);
		mutex_unlock(&ctx->stream_lock);
		return 0;
	}

	/*
	 * Coda9 has no hardware/API ioctl corresponding to the old BKE
	 * SET_BIND_MODE command. Bind mode is a vc_drv scheduling contract:
	 * the bind worker submits the VB and waits for Coda9 completion. Enable
	 * the Coda9 async stream handoff; WAIT_FRAME_DONE consumes only the
	 * frame-done IRQ, and capture_done_stream copies the ready stream after
	 * the common layer has released the hardware lock.
	 */
	if (op == H26X_OP_SET_BIND_MODE) {
		if (!arg)
			return DRV_ERR_VENC_NULL_PTR;

		bind_mode = !!*(int *)arg;
		mutex_lock(&ctx->stream_lock);
		if (!bind_mode) {
			if (ctx->frame_done_pending) {
				cleanup_ret = coda9_discard_ready_stream(ctx);
				if (!ret)
					ret = cleanup_ret;
			}
			coda9_flush_ready_queue(ctx);
			if (ctx->delivered_stream_valid) {
				vencdbg("CODA9: keep delivered async stream until ReleaseStream, chn=%d\n",
					ctx->cvi_init_cfg.s32ChnNum);
			} else {
				ctx->stream_pending = false;
				if (ctx->vc_stream_queue)
					queue_flush(ctx->vc_stream_queue);
			}
		}
		async_enable = bind_mode;
		cleanup_ret = cviVEncIoctl(ctx->cvi_handle,
					   CVI_H26X_OP_SET_ASYNC_ENABLE,
					   &async_enable);
		if (!ret)
			ret = cleanup_ret;
		if (!ret)
			ctx->bind_mode = bind_mode;
		mutex_unlock(&ctx->stream_lock);
		return ret;
	}

	if (op == H26X_OP_WAIT_FRAME_DONE) {
		int wait_ms = arg ? *(int *)arg : -1;
		ktime_t wait_start;
		s64 elapsed_us;

		if (!mutex_trylock(&ctx->wait_frame_done_lock)) {
			pr_warn("CODA9_WAIT_FRAME_DONE busy-active chn=%d timeout_ms=%d\n",
				ctx->cvi_init_cfg.s32ChnNum, wait_ms);
			return DRV_ERR_VENC_BUSY;
		}

		mutex_lock(&ctx->stream_lock);
		if (ctx->frame_done_pending) {
			pr_warn("CODA9_WAIT_FRAME_DONE busy chn=%d timeout_ms=%d bind=%u frame_done_pending=%u stream_pending=%u\n",
				ctx->cvi_init_cfg.s32ChnNum, wait_ms,
				ctx->bind_mode, ctx->frame_done_pending,
				ctx->stream_pending);
			mutex_unlock(&ctx->stream_lock);
			mutex_unlock(&ctx->wait_frame_done_lock);
			return DRV_ERR_VENC_BUSY;
		}
		vencdbg("CODA9_WAIT enter chn=%d timeout_ms=%d bind=%u sbm=%u pending=%u stream=%u\n",
			ctx->cvi_init_cfg.s32ChnNum, wait_ms, ctx->bind_mode,
			ctx->sbm_enable, ctx->frame_done_pending,
			ctx->stream_pending);
		wait_start = ktime_get();
		ret = cviVEncIoctl(ctx->cvi_handle,
				   CVI_H26X_OP_WAIT_FRAME_DONE, arg);
		elapsed_us = ktime_us_delta(ktime_get(), wait_start);
		ctx->frame_done_pending = (ret == 0);
		mutex_unlock(&ctx->stream_lock);
		mutex_unlock(&ctx->wait_frame_done_lock);
		vencdbg("CODA9_WAIT leave chn=%d ret=%d timeout_ms=%d elapsed_us=%lld pending=%u stream=%u\n",
			ctx->cvi_init_cfg.s32ChnNum, ret, wait_ms,
			elapsed_us, ctx->frame_done_pending,
			ctx->stream_pending);
		return ret;
	}

	/* Inject rotation/mirror into coda988's TestEncConfig before START.
	 * coda988's initEncoder() calls VPU_EncGiveCommand(SET_ROTATION_ANGLE,
	 * SET_MIRROR_DIRECTION) based on TestEncConfig fields. cviInitEncConfig
	 * has no rotation/mirror fields, so we use cviVEncSetRotationMirror()
	 * to patch them into the stTestEncoder's encConfig. */
	if (op == H26X_OP_START) {
		cviVEncSetRotationMirror(ctx->cvi_handle,
					 ctx->rotation_angle,
					 ctx->mirror_direction);
		ctx->pld_dump_started = coda9_pld_dump_start();
	}

	coda9_op = coda9_map_ioctl_op(op);
	if (coda9_op == 0) {
		pr_err("CODA9: unsupported H26X ioctl op=0x%x\n", op);
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (op == H26X_OP_SET_RC_PARAM) {
		cviRcParam coda_rc;

		if (!arg)
			return DRV_ERR_VENC_NULL_PTR;

		coda9_map_rc_param((const struct rc_param_s *)arg, &coda_rc);
		ret = cviVEncIoctl(ctx->cvi_handle, coda9_op, &coda_rc);
	} else if (op == H26X_OP_START) {
		if (coda9_sbm_lock_hw(ctx->cvi_init_cfg.s32ChnNum,
				      "adapter-start")) {
			ret = -1;
		} else {
			ret = cviVEncIoctl(ctx->cvi_handle, coda9_op, arg);
			coda9_sbm_unlock_hw(ctx->cvi_init_cfg.s32ChnNum,
					    "adapter-start");
		}
	} else {
		ret = cviVEncIoctl(ctx->cvi_handle, coda9_op, arg);
	}
	if (!ret && op == H26X_OP_SET_SBM_ENABLE && arg) {
		bool sbm_async_enable;

		ctx->sbm_enable = *(unsigned int *)arg;
		sbm_async_enable = ctx->bind_mode || !!ctx->sbm_enable;
		ret = cviVEncIoctl(ctx->cvi_handle,
				   CVI_H26X_OP_SET_ASYNC_ENABLE,
				   &sbm_async_enable);
		if (ret != 0)
			pr_err("CODA9: set SBM async handoff failed, enable=%u ret=%d\n",
			       ctx->sbm_enable, ret);
		else
			vencdbg("CODA9: SBM async handoff enable=%u bind=%u\n",
				ctx->sbm_enable, ctx->bind_mode);
	}
	if (!ret && op == H26X_OP_SET_ENABLE_SVC && arg)
		ctx->svc_enable = *(unsigned int *)arg;
	if (ret && op == H26X_OP_START)
		ctx->pld_dump_started = false;

	return ret;
}

const struct venc_dev_api coda9_enc_api = {
	.dev_type = ENC_CNM_DEV,
	.dev_open = coda9_enc_dev_open,
	.dev_close = coda9_enc_dev_close,
	.dev_init = coda9_enc_dev_init,
	.dev_enc_one_pic = coda9_enc_dev_enc_one_pic,
	.dev_get_stream = coda9_enc_dev_get_stream,
	.dev_release_stream = coda9_enc_dev_release_stream,
	.dev_ioctl = coda9_enc_dev_ioctl,
	.encoder_ops = &coda9_encoder_ops,
};

#endif /* ENABLE_CODA988_ENC */
