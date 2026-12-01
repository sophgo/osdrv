// SPDX-License-Identifier: GPL-2.0
/*
 * Coda9 scheduling hooks used by the common VENC bound/SBM workers.
 */
#ifndef PLATFORM_ALIOS
#include <linux/kernel.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#endif

#include "drv_venc.h"
#include "venc.h"
#include "coda9_sbm.h"

#define CODA9_BOUND_FRAME_WAIT_MAX_MS 200
#define CODA9_SBM_WAIT_MAX_MS 1000

static unsigned int coda9_bound_frame_wait_timeout_ms = 200;
static unsigned int coda9_sbm_wait_timeout_ms = 1000;
module_param(coda9_bound_frame_wait_timeout_ms, uint, 0644);
MODULE_PARM_DESC(coda9_bound_frame_wait_timeout_ms,
	"Coda9 bound-frame WAIT_FRAME_DONE timeout in ms");
module_param(coda9_sbm_wait_timeout_ms, uint, 0644);
MODULE_PARM_DESC(coda9_sbm_wait_timeout_ms,
	"Coda9 SBM WAIT_FRAME_DONE timeout in ms");

int coda9_enc_adapter_capture_ready_stream(void *handle);
int coda9_enc_dev_set_serial_frame_mode(void *handle, bool enable);
bool coda9_enc_dev_has_delivered_stream(void *handle);
extern int reset_sbm(int clr_all);
extern void clean_sbm_interrupt_flag(void);
extern void SetPendingInst(unsigned int coreIdx, void *inst,
	const char *caller_fn, int caller_line);

static DEFINE_MUTEX(coda9_hw_mutex);
static DEFINE_SPINLOCK(coda9_sched_lock);
static venc_chn coda9_hw_owner = -1;
static const char *coda9_hw_reason;
static u64 coda9_hw_lock_start_us;
static bool coda9_sbm_priority;
static bool coda9_frame_claim;
static DECLARE_WAIT_QUEUE_HEAD(coda9_sbm_priority_wait);

static venc_context *coda9_get_venc_context(void)
{
	if (!get_chns_ctx())
		return NULL;

	return (venc_context *)get_chns_ctx();
}

static bool coda9_stream_done_is_deferred(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;

	return chn_ctx != NULL;
}

static void coda9_stream_released(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;
	venc_context *venc_ctx = coda9_get_venc_context();
	venc_fbm_context *fbm_ctx;

	if (!chn_ctx || !chn_ctx->bind_stream_pending)
		return;

	chn_ctx->bind_stream_pending = 0;
	chn_ctx->is_encoding = 0;
	osal_wait_wakeup(&chn_ctx->wait_frm_done);

	fbm_ctx = venc_ctx ? &venc_ctx->fbm_context : NULL;
	if (fbm_ctx)
		osal_wait_wakeup(&fbm_ctx->vb_wait);
}

static bool coda9_bound_input_accepted(void *ctx, int waitq_busy)
{
	venc_chn_context *chn_ctx = ctx;

	return chn_ctx && !chn_ctx->is_encoding && !waitq_busy;
}

static int coda9_disable_bind_mode(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;
	int bind_mode = 0;

	if (!chn_ctx || !chn_ctx->enc_ctx.base.ioctl)
		return -1;

	return chn_ctx->enc_ctx.base.ioctl(&chn_ctx->enc_ctx,
		DRV_H26X_OP_SET_BIND_MODE, &bind_mode);
}

static int coda9_set_unbind_serial_mode(void *ctx, bool enable)
{
	venc_chn_context *chn_ctx = ctx;

	if (!chn_ctx || !chn_ctx->enc_ctx.ext.vid.p_handle)
		return -1;

	return coda9_enc_dev_set_serial_frame_mode(
		chn_ctx->enc_ctx.ext.vid.p_handle, enable);
}

static bool coda9_has_delivered_stream(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;

	if (!chn_ctx || !chn_ctx->enc_ctx.ext.vid.p_handle)
		return false;

	return coda9_enc_dev_has_delivered_stream(
		chn_ctx->enc_ctx.ext.vid.p_handle);
}

static u64 coda9_current_time_us(void)
{
	return ktime_get_ns() / NSEC_PER_USEC;
}

static void coda9_record_hw_lock(int chn, const char *reason,
	u64 lock_start_us)
{
	coda9_hw_owner = chn;
	coda9_hw_reason = reason;
	coda9_hw_lock_start_us = lock_start_us;
}

static bool coda9_frame_claim_try(void)
{
	bool claimed = false;

	spin_lock(&coda9_sched_lock);
	if (!coda9_sbm_priority && !coda9_frame_claim) {
		coda9_frame_claim = true;
		claimed = true;
	}
	spin_unlock(&coda9_sched_lock);

	return claimed;
}

static void coda9_frame_claim_clear(void)
{
	spin_lock(&coda9_sched_lock);
	coda9_frame_claim = false;
	spin_unlock(&coda9_sched_lock);
	wake_up_all(&coda9_sbm_priority_wait);
}

static bool coda9_sbm_priority_is_set(void)
{
	bool priority;

	spin_lock(&coda9_sched_lock);
	priority = coda9_sbm_priority;
	spin_unlock(&coda9_sched_lock);

	return priority;
}

static int coda9_lock_hw(int chn, const char *reason)
{
	u64 wait_start_us = coda9_current_time_us();
	u64 lock_start_us;
	int ret;

	if (!coda9_get_venc_context())
		return -1;

	ret = wait_event_killable(coda9_sbm_priority_wait, !coda9_frame_claim);
	if (ret)
		return -1;

	mutex_lock(&coda9_hw_mutex);

	lock_start_us = coda9_current_time_us();
	if (lock_start_us - wait_start_us > 100000) {
		DRV_VENC_WARN("Coda9 hw lock wait chn=%d reason=%s wait=%llu us prev_owner=%d prev_reason=%s\n",
			chn, reason ? reason : "unknown",
			(unsigned long long)(lock_start_us - wait_start_us),
			coda9_hw_owner,
			coda9_hw_reason ? coda9_hw_reason : "none");
	}

	coda9_record_hw_lock(chn, reason, lock_start_us);
	DRV_VENC_DBG("Coda9 hw lock chn=%d reason=%s\n",
		chn, reason ? reason : "unknown");
	return 0;
}

static void coda9_unlock_hw(int chn, const char *reason)
{
	venc_context *venc_ctx = coda9_get_venc_context();
	u64 unlock_us = coda9_current_time_us();
	u64 held_us = coda9_hw_lock_start_us ?
		unlock_us - coda9_hw_lock_start_us : 0;

	if (held_us > 100000)
		DRV_VENC_WARN("Coda9 hw held chn=%d owner=%d reason=%s unlock_reason=%s held=%llu us\n",
			chn, coda9_hw_owner,
			coda9_hw_reason ? coda9_hw_reason : "none",
			reason ? reason : "unknown",
			(unsigned long long)held_us);
	coda9_hw_owner = -1;
	coda9_hw_reason = NULL;
	coda9_hw_lock_start_us = 0;
	DRV_VENC_DBG("Coda9 hw unlock chn=%d reason=%s\n",
		chn, reason ? reason : "unknown");
	mutex_unlock(&coda9_hw_mutex);

	/* Coda9 has one core. A completion may unblock either frame or SBM. */
	wake_up_all(&coda9_sbm_priority_wait);
	if (venc_ctx)
		osal_wait_wakeup(&venc_ctx->fbm_context.vb_wait);
}

int coda9_sbm_lock_hw(int chn, const char *reason)
{
	u64 wait_start_us = coda9_current_time_us();
	u64 lock_start_us;

	mutex_lock(&coda9_hw_mutex);
	lock_start_us = coda9_current_time_us();
	if (lock_start_us - wait_start_us > 100000) {
		DRV_VENC_WARN("Coda9 hw lock wait chn=%d reason=%s wait=%llu us prev_owner=%d prev_reason=%s\n",
			chn, reason ? reason : "unknown",
			(unsigned long long)(lock_start_us - wait_start_us),
			coda9_hw_owner,
			coda9_hw_reason ? coda9_hw_reason : "none");
	}

	coda9_record_hw_lock(chn, reason, lock_start_us);
	return 0;
}

void coda9_sbm_unlock_hw(int chn, const char *reason)
{
	coda9_unlock_hw(chn, reason);
}

static void coda9_sbm_priority_set(bool value)
{
	spin_lock(&coda9_sched_lock);
	coda9_sbm_priority = value;
	spin_unlock(&coda9_sched_lock);
	wake_up_all(&coda9_sbm_priority_wait);
}

static void coda9_reset_scheduler(void)
{
	if (coda9_sbm_lock_hw(-1, "scheduler-reset") != 0)
		return;

	/* Drop a stale push latch before returning the shared SBM to idle. */
	vc_sbm_irq_disable(SBM_IRQ_PUSH_BIT);
	clean_sbm_interrupt_flag();
	reset_sbm(1);
	SetPendingInst(0, NULL, __func__, __LINE__);

	spin_lock(&coda9_sched_lock);
	coda9_sbm_priority = false;
	coda9_frame_claim = false;
	spin_unlock(&coda9_sched_lock);

	coda9_hw_owner = -1;
	coda9_hw_reason = NULL;
	coda9_hw_lock_start_us = 0;
	coda9_sbm_unlock_hw(-1, "scheduler-reset");
	DRV_VENC_INFO("Coda9 scheduler reset\n");
}

static int coda9_lock_frame_hw(int chn, const char *reason)
{
	int ret;
	u64 wait_start_us;
	u64 lock_start_us;

	while (!fatal_signal_pending(current)) {
		ret = wait_event_killable(coda9_sbm_priority_wait,
			!coda9_sbm_priority && !coda9_frame_claim);
		if (ret)
			return -1;
		if (!coda9_frame_claim_try())
			continue;

		/* A deferred SBM request may arrive after the frame claim above. */
		if (coda9_sbm_priority_is_set()) {
			coda9_frame_claim_clear();
			continue;
		}

		wait_start_us = coda9_current_time_us();
		if (mutex_trylock(&coda9_hw_mutex)) {
			lock_start_us = coda9_current_time_us();
			if (lock_start_us - wait_start_us > 100000)
				DRV_VENC_WARN("Coda9 frame hw lock wait chn=%d reason=%s wait=%llu us\n",
					chn, reason ? reason : "unknown",
					(unsigned long long)(lock_start_us - wait_start_us));
			coda9_record_hw_lock(chn, reason, lock_start_us);
			coda9_frame_claim_clear();
			DRV_VENC_DBG("Coda9 hw lock chn=%d reason=%s\n",
				chn, reason ? reason : "unknown");
			return 0;
		}

		/* Do not hold the claim while another transaction owns the core. */
		coda9_frame_claim_clear();
		ret = wait_event_killable(coda9_sbm_priority_wait,
			coda9_sbm_priority || !mutex_is_locked(&coda9_hw_mutex));
		if (ret)
			return -1;
	}

	return -1;
}

static int coda9_wait_timeout_ms(unsigned int configured,
	unsigned int max_ms, int chn, const char *path)
{
	unsigned int timeout = configured ? configured : max_ms;

	if (timeout > max_ms) {
		DRV_VENC_WARN("clamp Coda9 %s wait timeout chn=%d from %u ms to %u ms\n",
			path ? path : "unknown", chn, timeout, max_ms);
		timeout = max_ms;
	}

	return (int)timeout;
}

static int coda9_wait_bound_frame_done(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;
	int timeout_ms = coda9_wait_timeout_ms(
		coda9_bound_frame_wait_timeout_ms,
		CODA9_BOUND_FRAME_WAIT_MAX_MS,
		chn_ctx ? chn_ctx->ve_chn : -1, "bound-frame");

	if (!chn_ctx || !chn_ctx->enc_ctx.base.ioctl)
		return -1;

	return chn_ctx->enc_ctx.base.ioctl(&chn_ctx->enc_ctx,
		DRV_H26X_OP_WAIT_FRAME_DONE, &timeout_ms);
}

static int coda9_wait_sbm_frame_done(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;
	int timeout_ms = coda9_wait_timeout_ms(coda9_sbm_wait_timeout_ms,
		CODA9_SBM_WAIT_MAX_MS,
		chn_ctx ? chn_ctx->ve_chn : -1, "sbm");

	if (!chn_ctx || !chn_ctx->enc_ctx.base.ioctl)
		return -1;

	return chn_ctx->enc_ctx.base.ioctl(&chn_ctx->enc_ctx,
		DRV_H26X_OP_WAIT_FRAME_DONE, &timeout_ms);
}

static int coda9_capture_done_stream(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;

	if (!chn_ctx)
		return -1;

	return coda9_enc_adapter_capture_ready_stream(
		chn_ctx->enc_ctx.ext.vid.p_handle);
}

static u32 coda9_expected_sbm_slices(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;
	u32 lines_per_slice;

	if (!chn_ctx || !chn_ctx->st_sbm_setting.src_height)
		return 0;

	lines_per_slice = chn_ctx->st_sbm_setting.sb_size ? 128 : 64;
	return (chn_ctx->st_sbm_setting.src_height + lines_per_slice - 1) /
		lines_per_slice;
}

static int coda9_validate_sbm_complete(void *ctx, u32 expected,
	u32 *done_reg)
{
	venc_chn_context *chn_ctx = ctx;
	u32 reg;
	u32 push_count;
	u32 pop_count;
	bool push_complete;

	if (!chn_ctx)
		return -1;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	if (done_reg)
		*done_reg = reg;
	push_count = reg & 0x3f;
	pop_count = (reg >> 16) & 0x3f;

	/*
	 * SBM clears the push count to zero when a frame has been fully
	 * consumed.  The pop count keeps the number of consumed slices.
	 */
	push_complete = push_count == 0 || push_count == expected;
	if (!expected || !push_complete || pop_count != expected) {
		DRV_VENC_ERR("Coda9 SBM incomplete frame chn=%d reg94=0x%08x push=%u(pop-auto-clear) pop=%u expected=%u\n",
			chn_ctx->ve_chn, reg, push_count, pop_count, expected);
		return -1;
	}

	return 0;
}

static bool coda9_has_unconsumed_sbm_push(void *ctx)
{
	venc_chn_context *chn_ctx = ctx;
	u32 reg;
	u32 push_count;
	u32 pop_count;

	if (!chn_ctx)
		return false;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	push_count = reg & 0x3f;
	pop_count = (reg >> 16) & 0x3f;

	if (!push_count)
		return false;

	return ((push_count - pop_count) & 0x3f) != 0;
}

const struct venc_encoder_ops coda9_encoder_ops = {
	.name = "coda9",
	.stream_done_is_deferred = coda9_stream_done_is_deferred,
	.stream_released = coda9_stream_released,
	.bound_input_accepted = coda9_bound_input_accepted,
	.disable_bind_mode = coda9_disable_bind_mode,
	.set_unbind_serial_mode = coda9_set_unbind_serial_mode,
	.has_delivered_stream = coda9_has_delivered_stream,
	.lock_hw = coda9_lock_hw,
	.lock_frame_hw = coda9_lock_frame_hw,
	.unlock_hw = coda9_unlock_hw,
	.sbm_priority_set = coda9_sbm_priority_set,
	.has_unconsumed_sbm_push = coda9_has_unconsumed_sbm_push,
	.wait_bound_frame_done = coda9_wait_bound_frame_done,
	.wait_sbm_frame_done = coda9_wait_sbm_frame_done,
	.capture_done_stream = coda9_capture_done_stream,
	.expected_sbm_slices = coda9_expected_sbm_slices,
	.validate_sbm_complete = coda9_validate_sbm_complete,
	.reset_scheduler = coda9_reset_scheduler,
};
