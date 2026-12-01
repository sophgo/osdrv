
#include "drv_venc.h"
#include "comm_venc.h"
#include "defines.h"
#include "venc.h"
#include "bind.h"
#include "float_point.h"
#include "osal.h"
#include "base_cb.h"
#include "vpss_cb.h"
#include "vi_cb.h"

venc_context *g_venc_chns_ctx;
unsigned int venc_log_lv = 1;
unsigned int sbm_legacy_serial_wait = 1;
unsigned int sbm_legacy_serial_wait_timeout_ms = 50;
#define VENC_ASYNC_STREAM_WAIT_TIMEOUT_MS 2000
#define VENC_ASYNC_STREAM_READY_DEPTH 8
#define VENC_SBM_STOP_DUMMY_TIMEOUT_MS 2000

unsigned int venc_codec_debug;

/*
 * Bound VPSS->VENC input must not build a raw-frame backlog.  Online VPSS keeps
 * two jobs armed, so a deep VENC input queue can consume every small VPSS output
 * VB pool before the encoder has a chance to return any raw frame.
 */
#define VENC_BIND_WAITQ_DEPTH 1

/*
 * Compile-time SBM tracing.  Keep this disabled in production builds; enable
 * with -DVENC_SBM_DEBUG=1 when building vc_drv.  The trace is deliberately
 * in the VENC driver (rather than the sample) so it also covers bound mode.
 */
#ifndef VENC_SBM_DEBUG
#define VENC_SBM_DEBUG 1
#endif

#if VENC_SBM_DEBUG
static void venc_sbm_debug_dump(const char *tag, int chn)
{
	/* Keep each printk below the kernel message length limit. */
	DRV_VENC_LOG("SBMDBG %s chn=%d cfg0 00=%08x 08=%08x 0c=%08x 14=%08x "
		"20=%08x 24=%08x\n",
		tag, chn,
		vc_lite_mmu_read_reg(REG_SBM, 0x00),
		vc_lite_mmu_read_reg(REG_SBM, 0x08),
		vc_lite_mmu_read_reg(REG_SBM, 0x0c),
		vc_lite_mmu_read_reg(REG_SBM, 0x14),
		vc_lite_mmu_read_reg(REG_SBM, 0x20),
		vc_lite_mmu_read_reg(REG_SBM, 0x24));
	DRV_VENC_LOG("SBMDBG %s chn=%d cfg1 28=%08x 2c=%08x 30=%08x 34=%08x "
		"38=%08x 3c=%08x\n", tag, chn,
		vc_lite_mmu_read_reg(REG_SBM, 0x28),
		vc_lite_mmu_read_reg(REG_SBM, 0x2c),
		vc_lite_mmu_read_reg(REG_SBM, 0x30),
		vc_lite_mmu_read_reg(REG_SBM, 0x34),
		vc_lite_mmu_read_reg(REG_SBM, 0x38),
		vc_lite_mmu_read_reg(REG_SBM, 0x3c));
	DRV_VENC_LOG("SBMDBG %s chn=%d ptr 80=%08x 84=%08x 88=%08x 90=%08x "
		"94=%08x\n", tag, chn,
		vc_lite_mmu_read_reg(REG_SBM, 0x80),
		vc_lite_mmu_read_reg(REG_SBM, 0x84),
		vc_lite_mmu_read_reg(REG_SBM, 0x88),
		vc_lite_mmu_read_reg(REG_SBM, 0x90),
		vc_lite_mmu_read_reg(REG_SBM, 0x94));
}
#define VENC_SBM_DBG(fmt, ...) DRV_VENC_LOG("SBMDBG " fmt, ##__VA_ARGS__)
#define VENC_SBM_DUMP(tag, chn) venc_sbm_debug_dump((tag), (chn))
#else
#define VENC_SBM_DBG(fmt, ...) do { } while (0)
#define VENC_SBM_DUMP(tag, chn) do { } while (0)
#endif

#ifndef FPGA_PORTING
#define WAIT_SBM_TIMEOUT 2000
#else
#define WAIT_SBM_TIMEOUT 20000
#endif
#define VENC_SBM_IDLE_WAIT_TIMEOUT_MS 1000

#ifdef USE_VB_POOL
extern int32_t vb_create_pool(struct vb_pool_cfg *config);
extern int32_t vb_get_config(struct vb_cfg *pst_vb_config);
extern vb_blk vb_get_block_with_id(vb_pool pool_id, uint32_t blk_size,
				   mod_id_e mod_id);
extern uint64_t vb_handle2phys_addr(vb_blk blk);
extern vb_blk vb_phys_addr2handle(uint64_t u64_phy_addr);
extern int32_t vb_release_block(vb_blk blk);
#endif
extern int sbm_combo_clk_enable(void);
extern int sbm_combo_clk_disable(void);
extern int sbm_wait_interrupt(int timeout);
extern void reset_wake_sbm_waitting(void);
extern void poll_wake_sbm_waitting(void);
extern void clean_sbm_interrupt_flag(void);
int sbm_venc_side_drop_one_frm(venc_chn ve_chn, struct venc_sbm_setting_s *pst_sbm_setting);

static int32_t tc_thrd_default[RC_TEXTURE_THR_SIZE] = {0, 0, 0, 0, 3, 3, 5, 5, 8, 8, 8, 15, 15, 20, 25, 25};

static inline int check_struct_size(size_t venc_size, size_t vc_size)
{
	if (venc_size != vc_size) {
		DRV_VENC_ERR("struct data size error!\n");
		return -1;
	}
	return 0;
}

static int _drv_process_result(venc_chn_context *p_chn_handle,
						venc_stream_s *pst_stream);

venc_vb_ctx_s	venc_vb_ctx[VENC_MAX_CHN_NUM];

void *get_chns_ctx(void)
{
	if (!g_venc_chns_ctx) {
		DRV_VENC_ERR("g_venc_chns_ctx no init\n");
		return NULL;
	}

	return (void *)g_venc_chns_ctx;
}

venc_chn_context *get_chn_handle(venc_chn ve_chn)
{
	if (!g_venc_chns_ctx) {
		DRV_VENC_ERR("g_venc_chns_ctx no init\n");
		return NULL;
	}
	if (ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM) {
		DRV_VENC_ERR("invalid venc channel %d\n", ve_chn);
		return NULL;
	}

	return g_venc_chns_ctx->chn_handle[ve_chn];
}

static inline venc_sbm_context *get_sbm_ctx(void)
{
	if (!g_venc_chns_ctx) {
		DRV_VENC_ERR("g_venc_chns_ctx no init\n");
		return NULL;
	}

	return &g_venc_chns_ctx->sbm_context;
}

bool venc_async_stream_ready_full(venc_chn_context *p_chn_handle);
bool venc_sbm_owner_waiting_for_push(venc_chn *owner_chn);

static void venc_cb_vpss_sbm_frm_done(void *arg);
static inline void set_chn_status(venc_chn ve_chn, VENC_CHN_STATE state);
static int destroy_check_remove_fbm_thread(venc_chn ve_chn);
static uint64_t _drv_get_current_time_us(void);
static int set_sbm_enable(venc_chn_context *p_chn_handle,
	unsigned int sbm_en);

static void venc_sbm_frame_done(venc_chn_context *p_chn_handle)
{
	if (!p_chn_handle || p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN)
		return;

	p_chn_handle->is_encoding = 0;
	osal_wait_wakeup(&p_chn_handle->wait_frm_done);
}

static inline venc_fbm_context *get_fbm_ctx(void);

static inline venc_fbm_context *get_fbm_ctx(void)
{
	if (!g_venc_chns_ctx) {
		DRV_VENC_ERR("g_venc_chns_ctx no init\n");
		return NULL;
	}

	return &g_venc_chns_ctx->fbm_context;
}

static const struct venc_encoder_ops *venc_encoder_ops(
	venc_chn_context *p_chn_handle)
{
	return p_chn_handle && p_chn_handle->enc_ctx.api ?
		p_chn_handle->enc_ctx.api->encoder_ops : NULL;
}

static const char *venc_encoder_name(venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	return ops && ops->name ? ops->name : "unknown";
}

static bool venc_defer_stream_ready(venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	return p_chn_handle && p_chn_handle->isr_cb_mode && ops &&
		ops->stream_done_is_deferred &&
		ops->stream_done_is_deferred(p_chn_handle);
}

static bool venc_encoder_defers_stream_completion(
	venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	return ops && ops->stream_done_is_deferred &&
		ops->stream_done_is_deferred(p_chn_handle);
}

static void venc_encoder_stream_released(venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->stream_released)
		ops->stream_released(p_chn_handle);
}

static bool venc_encoder_has_serial_hw(venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	return ops && ops->lock_hw && ops->unlock_hw;
}

static int venc_encoder_lock_hw(venc_chn_context *p_chn_handle,
	const char *reason)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (!ops || !ops->lock_hw)
		return 0;

	return ops->lock_hw(p_chn_handle->ve_chn, reason);
}

static void venc_encoder_unlock_hw(venc_chn_context *p_chn_handle,
	const char *reason)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->unlock_hw)
		ops->unlock_hw(p_chn_handle->ve_chn, reason);
}

static bool venc_unbind_direct_serial_hw(venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	return p_chn_handle && p_chn_handle->p_vb_enc_ctx &&
		!p_chn_handle->p_vb_enc_ctx->curr_bind_mode &&
		p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN &&
		ops && ops->set_unbind_serial_mode &&
		ops->wait_bound_frame_done && ops->capture_done_stream &&
		ops->lock_frame_hw && ops->unlock_hw;
}

static void venc_unbind_unlock_hw(venc_chn_context *p_chn_handle,
	const char *reason)
{
	if (!p_chn_handle || !p_chn_handle->unbind_hw_locked)
		return;

	p_chn_handle->unbind_hw_locked = 0;
	venc_encoder_unlock_hw(p_chn_handle, reason);
}

static int venc_encoder_set_unbind_serial_mode(
	venc_chn_context *p_chn_handle, bool enable)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (!ops || !ops->set_unbind_serial_mode)
		return 0;

	return ops->set_unbind_serial_mode(p_chn_handle, enable);
}

static void venc_unbind_encoding_done(venc_chn_context *p_chn_handle)
{
	if (!p_chn_handle)
		return;

	p_chn_handle->is_encoding = 0;
	osal_wait_wakeup(&p_chn_handle->wait_frm_done);
}

static void venc_drop_undelivered_ready_stream(
	venc_chn_context *p_chn_handle, const char *reason)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);
	venc_fbm_context *fbm_ctx;

	if (!p_chn_handle || !ops || !ops->has_delivered_stream ||
	    ops->has_delivered_stream(p_chn_handle))
		return;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return;
	}
	if (p_chn_handle->p_chn_vars &&
	    p_chn_handle->p_chn_vars->chn_status.u32_left_stream_frames) {
		DRV_VENC_WARN("drop undelivered ready stream chn=%d reason=%s\n",
			p_chn_handle->ve_chn, reason ? reason : "unknown");
		p_chn_handle->p_chn_vars->chn_status.u32_left_stream_frames = 0;
	}
	p_chn_handle->bind_stream_pending = 0;
	p_chn_handle->is_encoding = 0;
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	osal_wait_wakeup(&p_chn_handle->wait_frm_done);
	fbm_ctx = get_fbm_ctx();
	if (fbm_ctx)
		osal_wait_wakeup(&fbm_ctx->vb_wait);
}

static int venc_encoder_lock_frame_hw(
	venc_chn_context *p_chn_handle, const char *reason)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->lock_frame_hw)
		return ops->lock_frame_hw(p_chn_handle->ve_chn, reason);

	return venc_encoder_lock_hw(p_chn_handle, reason);
}

static void venc_encoder_sbm_priority_set(
	venc_chn_context *p_chn_handle, bool value)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->sbm_priority_set)
		ops->sbm_priority_set(value);
}

static void venc_encoder_sbm_priority_clear(venc_chn ve_chn)
{
	venc_fbm_context *fbm_ctx;
	venc_chn_context *p_chn_handle =
		(ve_chn >= 0 && ve_chn < VENC_MAX_CHN_NUM) ?
		get_chn_handle(ve_chn) : NULL;
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->sbm_priority_set)
		ops->sbm_priority_set(false);

	fbm_ctx = get_fbm_ctx();
	if (fbm_ctx)
		osal_wait_wakeup(&fbm_ctx->vb_wait);
}

static bool venc_encoder_has_unconsumed_sbm_push(
	venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->has_unconsumed_sbm_push)
		return ops->has_unconsumed_sbm_push(p_chn_handle);

	return true;
}

static int venc_encoder_wait_bound_frame_done(
	venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (!ops || !ops->wait_bound_frame_done)
		return -1;

	return ops->wait_bound_frame_done(p_chn_handle);
}

static int venc_encoder_wait_sbm_frame_done(
	venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (!ops || !ops->wait_sbm_frame_done)
		return -1;

	return ops->wait_sbm_frame_done(p_chn_handle);
}

static int venc_encoder_capture_done_stream(
	venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (!ops || !ops->capture_done_stream)
		return 0;

	return ops->capture_done_stream(p_chn_handle);
}

static u32 venc_encoder_expected_sbm_slices(
	venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	return ops && ops->expected_sbm_slices ?
		ops->expected_sbm_slices(p_chn_handle) : 0;
}

static int venc_encoder_validate_sbm_complete(
	venc_chn_context *p_chn_handle, u32 expected, u32 *done_reg)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (!ops || !ops->validate_sbm_complete)
		return -1;

	return ops->validate_sbm_complete(p_chn_handle, expected, done_reg);
}

static void venc_encoder_reset_scheduler(venc_chn_context *p_chn_handle)
{
	const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);

	if (ops && ops->reset_scheduler)
		ops->reset_scheduler();
}

static void venc_mark_stream_ready(venc_chn_context *p_chn_handle,
	const char *reason)
{
	venc_chn_vars *p_chn_vars;
	venc_chn_status_s *p_chn_stat;

	if (!p_chn_handle || !p_chn_handle->p_chn_vars)
		return;

	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_stat = &p_chn_vars->chn_status;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return;
	}
	if (venc_defer_stream_ready(p_chn_handle) &&
	    p_chn_stat->u32_left_stream_frames >=
		    VENC_ASYNC_STREAM_READY_DEPTH) {
		DRV_VENC_WARN("stream ready queue full chn=%d reason=%s left=%u, keep depth and drop oldest accounting\n",
			p_chn_handle->ve_chn, reason ? reason : "unknown",
			p_chn_stat->u32_left_stream_frames);
	} else {
		p_chn_stat->u32_left_stream_frames++;
	}
	osal_wait_wakeup(&p_chn_handle->wait_queue);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	DRV_VENC_INFO("stream ready chn=%d reason=%s left=%u\n",
		p_chn_handle->ve_chn, reason ? reason : "unknown",
		p_chn_stat->u32_left_stream_frames);
}

bool venc_async_stream_ready_full(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars;

	if (!p_chn_handle || !p_chn_handle->p_chn_vars ||
	    !venc_defer_stream_ready(p_chn_handle))
		return false;

	p_chn_vars = p_chn_handle->p_chn_vars;
	return p_chn_vars->chn_status.u32_left_stream_frames >=
		VENC_ASYNC_STREAM_READY_DEPTH;
}

static int venc_async_stream_slot_condition(const void *param)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)param;
	venc_chn_vars *p_chn_vars;

	if (!p_chn_handle || !p_chn_handle->p_chn_vars)
		return 1;

	p_chn_vars = p_chn_handle->p_chn_vars;
	return !venc_async_stream_ready_full(p_chn_handle) ||
		!p_chn_handle->chn_enable ||
		p_chn_vars->chn_state == VENC_CHN_STATE_ERR_EXIT ||
		p_chn_vars->chn_state == VENC_CHN_STATE_STOP_ENC;
}

static int venc_wait_async_stream_slot(venc_chn_context *p_chn_handle,
	const char *path)
{
	int ret;

	if (!venc_async_stream_ready_full(p_chn_handle))
		return 0;

		DRV_VENC_INFO("deferred async ready full chn=%d path=%s left=%u, wait userspace GetStream\n",
		p_chn_handle->ve_chn, path ? path : "unknown",
		p_chn_handle->p_chn_vars->chn_status.u32_left_stream_frames);
	ret = osal_wait_uninterruptible(&p_chn_handle->wait_queue,
		venc_async_stream_slot_condition, p_chn_handle);
	if (ret < 0)
		return ret;

	if (!p_chn_handle->chn_enable ||
	    p_chn_handle->p_chn_vars->chn_state != VENC_CHN_STATE_START_ENC)
		return DRV_ERR_VENC_BUSY;

	return venc_async_stream_ready_full(p_chn_handle) ?
		DRV_ERR_VENC_BUSY : 0;
}

static void venc_kick_async_stream_slot_waiters(venc_chn_context *p_chn_handle,
	const char *reason)
{
	if (!p_chn_handle || !venc_defer_stream_ready(p_chn_handle))
		return;

	osal_wait_wakeup(&p_chn_handle->wait_queue);
	{
		venc_fbm_context *fbm_ctx = get_fbm_ctx();

		if (fbm_ctx)
			osal_wait_wakeup(&fbm_ctx->vb_wait);
	}
}

static const char *venc_bound_mode_name(enum venc_bound_input_mode mode)
{
	switch (mode) {
	case VENC_BOUND_SBM:
		return "sbm";
	case VENC_BOUND_FRAME:
		return "frame";
	default:
		return "none";
	}
}

static u32 venc_stream_total_len(const venc_stream_s *pst_stream)
{
	u32 i;
	u32 total_len = 0;

	if (!pst_stream || !pst_stream->pst_pack)
		return 0;

	for (i = 0; i < pst_stream->u32_pack_count && i < MAX_NUM_PACKS; i++)
		total_len += pst_stream->pst_pack[i].u32_len;

	return total_len;
}

static u32 venc_route_generation_locked(venc_chn ve_chn)
{
	struct venc_source_route *route;

	if (!g_venc_chns_ctx || ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return 0;

	route = &g_venc_chns_ctx->route_table[ve_chn];
	if (!route->running)
		return 0;

	return route->generation;
}

static u32 venc_route_generation(venc_chn ve_chn)
{
	u32 generation;

	if (!g_venc_chns_ctx || ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return 0;

	osal_mutex_lock(&g_venc_chns_ctx->route_mutex);
	generation = venc_route_generation_locked(ve_chn);
	osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
	return generation;
}

static enum venc_bound_input_mode venc_channel_route_mode(venc_chn ve_chn)
{
	struct venc_source_route *route;
	enum venc_bound_input_mode mode = VENC_BOUND_NONE;

	if (!g_venc_chns_ctx || ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return VENC_BOUND_NONE;

	osal_mutex_lock(&g_venc_chns_ctx->route_mutex);
	route = &g_venc_chns_ctx->route_table[ve_chn];
	if (route->running)
		mode = route->mode;
	osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);

	return mode;
}

static void venc_sbm_request_reset(const char *reason, venc_chn ve_chn)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();

	if (!p_sbm_handle)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	p_sbm_handle->need_reset = 1;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);
	reset_wake_sbm_waitting();
	DRV_VENC_WARN("SBM reset pending reason=%s chn=%d\n", reason, ve_chn);
}

struct venc_sbm_pending_request {
	venc_chn chn;
	u8 snr_num;
	u64 frm_num;
	u32 generation;
};

static bool venc_sbm_pending_take(struct venc_sbm_pending_request *request)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	bool pending = false;

	if (!g_venc_chns_ctx || !p_sbm_handle || !request)
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	if (p_sbm_handle->sbm_start_pending) {
		request->chn = p_sbm_handle->pending_sbm_chn;
		request->snr_num = p_sbm_handle->pending_snr_num;
		request->frm_num = p_sbm_handle->pending_frm_num;
		request->generation = p_sbm_handle->pending_generation;
		p_sbm_handle->sbm_start_ready = 0;
		pending = true;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	return pending;
}

static bool venc_sbm_pending_route_valid(
	const struct venc_sbm_pending_request *request)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	struct venc_source_route *route;
	venc_chn_context *p_chn_handle;
	bool valid = false;

	if (!g_venc_chns_ctx || !p_sbm_handle || !request ||
	    request->chn < 0 || request->chn >= VENC_MAX_CHN_NUM)
		return false;

	p_chn_handle = get_chn_handle(request->chn);
	if (!p_chn_handle)
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	route = &g_venc_chns_ctx->route_table[request->chn];
	valid = route->running && route->mode == VENC_BOUND_SBM &&
		route->generation == request->generation &&
		route->vpss_grp == request->snr_num &&
		p_chn_handle->chn_enable &&
		p_chn_handle->sbm_state != VENC_SBM_STATE_CHN_CLOSED;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	return valid;
}

static void venc_sbm_pending_clear(venc_chn ve_chn)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	if (p_sbm_handle->pending_sbm_chn == ve_chn) {
		p_sbm_handle->sbm_start_pending = 0;
		p_sbm_handle->sbm_start_ready = 0;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);
}

static void venc_sbm_owner_start_locked(venc_chn ve_chn, u8 snr_num,
	u64 frm_num, u32 generation)
{
	struct venc_sbm_legacy_owner *owner;

	owner = &g_venc_chns_ctx->sbm_owner;
	owner->venc_chn = ve_chn;
	owner->snr_num = snr_num;
	owner->frm_num = frm_num;
	owner->generation = generation;
	owner->send_ret = 0;
	owner->active = 1;
	owner->pushed = 0;
	owner->hw_active = 0;
	owner->hw_done = 0;
	owner->vpss_done = 0;
	owner->pos_valid = 0;
	owner->y_pos = -1;
	owner->uv_pos = -1;
}

static void venc_sbm_owner_start(venc_chn ve_chn, u8 snr_num, u64 frm_num,
	u32 generation)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	venc_sbm_owner_start_locked(ve_chn, snr_num, frm_num, generation);
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	DRV_VENC_INFO("SBM owner start venc%d snr=%u frm=%llu gen=%u\n",
		ve_chn, snr_num, (unsigned long long)frm_num, generation);
}

static void venc_sbm_owner_mark_pos(venc_chn ve_chn, int y_pos, int uv_pos)
{
	struct venc_sbm_legacy_owner *owner;
	struct venc_sbm_legacy_owner snapshot;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	int updated = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = &g_venc_chns_ctx->sbm_owner;
	if (owner->active && owner->venc_chn == ve_chn) {
		owner->pos_valid = 1;
		owner->y_pos = y_pos;
		owner->uv_pos = uv_pos;
		snapshot = *owner;
		updated = 1;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (updated)
		DRV_VENC_INFO("SBM owner pos venc%d snr=%u frm=%llu gen=%u y=%d uv=%d\n",
			ve_chn, snapshot.snr_num,
			(unsigned long long)snapshot.frm_num,
			snapshot.generation, y_pos, uv_pos);
}

static void venc_sbm_owner_mark_push(venc_chn ve_chn)
{
	struct venc_sbm_legacy_owner *owner;
	struct venc_sbm_legacy_owner snapshot;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	int updated = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = &g_venc_chns_ctx->sbm_owner;
	if (owner->active && owner->venc_chn == ve_chn) {
		owner->pushed = 1;
		owner->hw_done = 0;
		snapshot = *owner;
		updated = 1;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (updated)
		DRV_VENC_INFO("SBM owner push venc%d snr=%u frm=%llu gen=%u\n",
			ve_chn, snapshot.snr_num,
			(unsigned long long)snapshot.frm_num, snapshot.generation);
}

static void venc_sbm_owner_mark_send_result(venc_chn ve_chn, int ret)
{
	struct venc_sbm_legacy_owner *owner;
	struct venc_sbm_legacy_owner snapshot;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	int updated = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = &g_venc_chns_ctx->sbm_owner;
	if (owner->active && owner->venc_chn == ve_chn) {
		owner->send_ret = ret;
		if (ret == 0)
			owner->hw_active = 1;
		else
			owner->hw_active = 0;
		snapshot = *owner;
		updated = 1;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (updated)
		DRV_VENC_INFO("SBM owner send-result venc%d ret=%d snr=%u frm=%llu gen=%u active=%u pushed=%u hw_active=%u\n",
			ve_chn, ret, snapshot.snr_num,
			(unsigned long long)snapshot.frm_num, snapshot.generation,
			snapshot.active, snapshot.pushed, snapshot.hw_active);
}

static void venc_sbm_owner_mark_hw_done(venc_chn ve_chn)
{
	struct venc_sbm_legacy_owner *owner;
	struct venc_sbm_legacy_owner snapshot;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	int updated = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = &g_venc_chns_ctx->sbm_owner;
	if (owner->active && owner->venc_chn == ve_chn) {
		owner->hw_active = 0;
		owner->hw_done = 1;
		snapshot = *owner;
		updated = 1;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (updated)
		DRV_VENC_INFO("SBM owner hw-done venc%d snr=%u frm=%llu gen=%u\n",
			ve_chn, snapshot.snr_num,
			(unsigned long long)snapshot.frm_num, snapshot.generation);
}

static void venc_sbm_owner_mark_vpss_done(venc_chn ve_chn)
{
	struct venc_sbm_legacy_owner *owner;
	struct venc_sbm_legacy_owner snapshot;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	venc_fbm_context *fbm_ctx;
	int updated = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = &g_venc_chns_ctx->sbm_owner;
	if (owner->active && owner->venc_chn == ve_chn) {
		owner->active = 0;
		owner->vpss_done = 1;
		snapshot = *owner;
		updated = 1;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (updated)
		DRV_VENC_INFO("SBM owner vpss-done venc%d snr=%u frm=%llu gen=%u pushed=%u hw_done=%u send_ret=%d\n",
			ve_chn, snapshot.snr_num,
			(unsigned long long)snapshot.frm_num, snapshot.generation,
			snapshot.pushed, snapshot.hw_done, snapshot.send_ret);
	if (updated)
		venc_encoder_sbm_priority_clear(ve_chn);
	fbm_ctx = get_fbm_ctx();
	if (fbm_ctx)
		osal_wait_wakeup(&fbm_ctx->vb_wait);
}

static bool venc_sbm_work_pending_or_active(void)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	bool busy = false;

	if (!g_venc_chns_ctx || !p_sbm_handle)
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	busy = !!p_sbm_handle->sbm_start_pending ||
		!!g_venc_chns_ctx->sbm_owner.active;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	return busy;
}

bool venc_sbm_owner_waiting_for_push(venc_chn *owner_chn)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	struct venc_sbm_legacy_owner owner;
	bool waiting = false;

	if (!g_venc_chns_ctx || !p_sbm_handle)
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = g_venc_chns_ctx->sbm_owner;
	if (owner.active && !owner.pushed) {
		waiting = true;
		if (owner_chn)
			*owner_chn = owner.venc_chn;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	return waiting;
}

static bool venc_sbm_route_is_running_locked(venc_chn chn)
{
	struct venc_source_route *route;

	if (!g_venc_chns_ctx || chn < 0 || chn >= VENC_MAX_CHN_NUM)
		return false;

	route = &g_venc_chns_ctx->route_table[chn];
	return route->running && route->mode == VENC_BOUND_SBM;
}

static bool venc_sbm_try_mark_submit_once(venc_chn ve_chn)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	struct venc_sbm_legacy_owner owner;
	struct venc_sbm_legacy_owner *last;
	bool duplicate = false;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = g_venc_chns_ctx->sbm_owner;
	last = &g_venc_chns_ctx->sbm_last_submit;

	if (!owner.active || owner.venc_chn != ve_chn) {
		osal_spin_unlock(&p_sbm_handle->sbm_spin);
		DRV_VENC_WARN("drop SBM push without matching owner chn=%d owner=%d active=%u\n",
			ve_chn, owner.venc_chn, owner.active);
		return false;
	}

	if (g_venc_chns_ctx->sbm_last_submit_valid &&
	    last->venc_chn == owner.venc_chn &&
	    last->snr_num == owner.snr_num &&
	    last->frm_num == owner.frm_num &&
	    last->generation == owner.generation)
		duplicate = true;
	else
		*last = owner;
	g_venc_chns_ctx->sbm_last_submit_valid = 1;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (duplicate) {
		DRV_VENC_WARN("drop duplicate SBM submit chn=%d snr=%u frm=%llu gen=%u\n",
			owner.venc_chn, owner.snr_num,
			(unsigned long long)owner.frm_num, owner.generation);
		VENC_SBM_DUMP("duplicate-sbm-submit", owner.venc_chn);
	}

	return !duplicate;
}

static bool venc_sbm_push_channel_still_valid(venc_chn ve_chn,
	const char *stage)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	struct venc_sbm_legacy_owner owner;
	bool valid = false;
	const char *reason = "invalid";

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	owner = g_venc_chns_ctx->sbm_owner;
	if (!venc_sbm_route_is_running_locked(ve_chn)) {
		reason = "route-stopped";
	} else if (owner.active && owner.venc_chn != ve_chn) {
		reason = "owner-changed";
	} else if (owner.active &&
		   (owner.hw_active || owner.hw_done || owner.send_ret != 0)) {
		reason = "owner-not-consumable";
	} else if (!owner.active &&
		   p_sbm_handle->curr_sbm_chn != ve_chn &&
		   g_venc_chns_ctx->active_sbm_chn != ve_chn) {
		reason = "no-owner-fallback";
	} else {
		valid = true;
		reason = owner.active ? "owner" : "route-fallback";
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (!valid)
		DRV_VENC_WARN("drop stale SBM push chn=%d stage=%s reason=%s owner=%d active=%u pushed=%u hw_active=%u hw_done=%u send_ret=%d curr=%d active_sbm=%d\n",
			ve_chn, stage ? stage : "unknown", reason,
			owner.venc_chn, owner.active, owner.pushed,
			owner.hw_active, owner.hw_done, owner.send_ret,
			p_sbm_handle->curr_sbm_chn,
			g_venc_chns_ctx->active_sbm_chn);

	return valid;
}

static void venc_sbm_abort_channel_state(venc_chn ve_chn, const char *reason)
{
	struct venc_sbm_legacy_owner snapshot;
	struct venc_sbm_legacy_owner *owner;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	venc_chn_context *p_chn_handle;
	int owner_cleared = 0;
	int state_was_running = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	p_chn_handle = get_chn_handle(ve_chn);
	if (!p_chn_handle)
		return;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	if (p_chn_handle->sbm_state == VENC_SBM_STATE_FRM_RUN) {
		p_chn_handle->sbm_state = VENC_SBM_STATE_IDLE;
		state_was_running = 1;
	}
	p_chn_handle->is_encoding = 0;
	p_sbm_handle->need_reset = 0;
	if (p_sbm_handle->pending_sbm_chn == ve_chn) {
		p_sbm_handle->sbm_start_pending = 0;
		p_sbm_handle->sbm_start_ready = 0;
	}

	owner = &g_venc_chns_ctx->sbm_owner;
	if (owner->active && owner->venc_chn == ve_chn) {
		owner->active = 0;
		owner->hw_active = 0;
		owner->send_ret = -1;
		owner->vpss_done = 1;
		snapshot = *owner;
		owner_cleared = 1;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	/*
	 * VPSS online error/reset aborts the current producer transaction.
	 * Release only VENC's local legacy-owner state here; VPSS is already
	 * resetting/re-queueing the job in its own error path.
	 */
	reset_wake_sbm_waitting();
	vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
	osal_wait_wakeup(&p_chn_handle->wait_frm_done);
	{
		venc_fbm_context *fbm_ctx = get_fbm_ctx();

		if (fbm_ctx)
			osal_wait_wakeup(&fbm_ctx->vb_wait);
	}

	if (owner_cleared)
		DRV_VENC_WARN("SBM owner abort venc%d reason=%s snr=%u frm=%llu gen=%u pushed=%u hw_done=%u\n",
			ve_chn, reason ? reason : "unknown", snapshot.snr_num,
			(unsigned long long)snapshot.frm_num, snapshot.generation,
			snapshot.pushed, snapshot.hw_done);
	else if (state_was_running)
		DRV_VENC_WARN("SBM state abort venc%d reason=%s\n",
			ve_chn, reason ? reason : "unknown");
	if (owner_cleared || state_was_running ||
	    p_sbm_handle->pending_sbm_chn == ve_chn)
		venc_encoder_sbm_priority_clear(ve_chn);
}

static void venc_route_log_state(const char *tag, venc_chn ve_chn)
{
	struct venc_sbm_legacy_owner owner;
	struct venc_source_route route;
	int have_route = 0;
	s32 active_sbm_chn;
	u32 route_generation;

	if (!g_venc_chns_ctx)
		return;

	osal_mutex_lock(&g_venc_chns_ctx->route_mutex);
	owner = g_venc_chns_ctx->sbm_owner;
	active_sbm_chn = g_venc_chns_ctx->active_sbm_chn;
	route_generation = g_venc_chns_ctx->route_generation;
	if (ve_chn >= 0 && ve_chn < VENC_MAX_CHN_NUM &&
	    g_venc_chns_ctx->route_table[ve_chn].running) {
		route = g_venc_chns_ctx->route_table[ve_chn];
		have_route = 1;
	}
	osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);

	if (have_route) {
		DRV_VENC_INFO("%s route venc%d grp=%u chn=%u mode=%s gen=%u active_sbm=%d owner venc%d active=%u pushed=%u hw_active=%u hw_done=%u vpss_done=%u pos_valid=%u y=%d uv=%d send_ret=%d\n",
			tag, ve_chn, route.vpss_grp, route.vpss_chn,
			venc_bound_mode_name(route.mode), route.generation,
			active_sbm_chn, owner.venc_chn, owner.active,
			owner.pushed, owner.hw_active, owner.hw_done,
			owner.vpss_done, owner.pos_valid, owner.y_pos,
			owner.uv_pos, owner.send_ret);
		return;
	}

	DRV_VENC_INFO("%s route venc%d none route_gen=%u active_sbm=%d owner venc%d active=%u pushed=%u hw_active=%u hw_done=%u vpss_done=%u pos_valid=%u y=%d uv=%d send_ret=%d\n",
		tag, ve_chn, route_generation, active_sbm_chn, owner.venc_chn,
		owner.active, owner.pushed, owner.hw_active, owner.hw_done,
		owner.vpss_done, owner.pos_valid, owner.y_pos, owner.uv_pos,
		owner.send_ret);
}

static int venc_route_reserve(venc_chn ve_chn, u8 vpss_grp, u8 vpss_chn,
	enum venc_bound_input_mode mode)
{
	int i;
	struct venc_source_route *route;

	if (!g_venc_chns_ctx)
		return -1;
	if (ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return DRV_ERR_VENC_INVALID_CHNID;
	if (mode == VENC_BOUND_NONE)
		return DRV_ERR_VENC_ILLEGAL_PARAM;

	osal_mutex_lock(&g_venc_chns_ctx->route_mutex);
	route = &g_venc_chns_ctx->route_table[ve_chn];

	if (route->running) {
		if (route->vpss_grp == vpss_grp && route->vpss_chn == vpss_chn &&
		    route->mode == mode && route->venc_chn == ve_chn) {
			osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
			return 0;
		}

		DRV_VENC_ERR("venc%d route already running grp=%u chn=%u mode=%s, reject grp=%u chn=%u mode=%s\n",
			ve_chn, route->vpss_grp, route->vpss_chn,
			venc_bound_mode_name(route->mode), vpss_grp, vpss_chn,
			venc_bound_mode_name(mode));
		osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
		return DRV_ERR_VENC_BUSY;
	}

	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		struct venc_source_route *other = &g_venc_chns_ctx->route_table[i];

		if (!other->running || i == ve_chn)
			continue;
		if (other->vpss_grp != vpss_grp || other->vpss_chn != vpss_chn)
			continue;

		DRV_VENC_ERR("VPSS route conflict grp=%u chn=%u: venc%d/%s already running, reject venc%d/%s\n",
			vpss_grp, vpss_chn, other->venc_chn,
			venc_bound_mode_name(other->mode), ve_chn,
			venc_bound_mode_name(mode));
		osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
		return DRV_ERR_VENC_BUSY;
	}

	if (mode == VENC_BOUND_SBM &&
	    g_venc_chns_ctx->active_sbm_chn >= 0 &&
	    g_venc_chns_ctx->active_sbm_chn != ve_chn) {
		if (sbm_legacy_serial_wait) {
			DRV_VENC_WARN("experimental SBM serial route enabled: active venc%d, reserve venc%d without VPSS ABI change\n",
				g_venc_chns_ctx->active_sbm_chn, ve_chn);
			goto reserve_route;
		}
		DRV_VENC_ERR("only one VPSS SBM route is supported without VPSS timing change: active venc%d, reject venc%d, serial_wait=%u\n",
			g_venc_chns_ctx->active_sbm_chn, ve_chn,
			sbm_legacy_serial_wait);
		osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
		return DRV_ERR_VENC_BUSY;
	}

	reserve_route:
	osal_spin_lock(&g_venc_chns_ctx->sbm_context.sbm_spin);
	route->running = 1;
	route->vpss_grp = vpss_grp;
	route->vpss_chn = vpss_chn;
	route->mode = mode;
	route->venc_chn = ve_chn;
	route->generation = ++g_venc_chns_ctx->route_generation;
	if (mode == VENC_BOUND_SBM && g_venc_chns_ctx->active_sbm_chn < 0)
		g_venc_chns_ctx->active_sbm_chn = ve_chn;
	osal_spin_unlock(&g_venc_chns_ctx->sbm_context.sbm_spin);

	DRV_VENC_INFO("reserve VPSS route venc%d grp=%u chn=%u mode=%s gen=%u active_sbm=%d\n",
		ve_chn, vpss_grp, vpss_chn, venc_bound_mode_name(mode),
		route->generation, g_venc_chns_ctx->active_sbm_chn);
	osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
	return 0;
}

static void venc_route_release(venc_chn ve_chn)
{
	struct venc_source_route *route;
	venc_sbm_context *p_sbm_handle;
	int notify_vpss_done = 0;
	int request_reset = 0;
	int release_sbm_priority = 0;

	if (!g_venc_chns_ctx || ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return;

	p_sbm_handle = &g_venc_chns_ctx->sbm_context;
	osal_mutex_lock(&g_venc_chns_ctx->route_mutex);
	osal_spin_lock(&g_venc_chns_ctx->sbm_context.sbm_spin);
	route = &g_venc_chns_ctx->route_table[ve_chn];
		if (route->running) {
			DRV_VENC_INFO("release VPSS route venc%d grp=%u chn=%u mode=%s gen=%u\n",
				ve_chn, route->vpss_grp, route->vpss_chn,
				venc_bound_mode_name(route->mode), route->generation);
			if (route->mode == VENC_BOUND_SBM &&
			    (p_sbm_handle->sbm_start_pending ||
			     p_sbm_handle->sbm_start_ready) &&
			    p_sbm_handle->pending_sbm_chn == ve_chn) {
				p_sbm_handle->sbm_start_pending = 0;
				p_sbm_handle->sbm_start_ready = 0;
				release_sbm_priority = 1;
			}
				if (route->mode == VENC_BOUND_SBM &&
				    g_venc_chns_ctx->active_sbm_chn == ve_chn)
				g_venc_chns_ctx->active_sbm_chn = -1;
			if (route->mode == VENC_BOUND_SBM &&
			    g_venc_chns_ctx->sbm_owner.venc_chn == ve_chn &&
			    g_venc_chns_ctx->sbm_owner.active) {
				release_sbm_priority = 1;
				notify_vpss_done = !g_venc_chns_ctx->sbm_owner.vpss_done;
				request_reset = g_venc_chns_ctx->sbm_owner.hw_active &&
					!g_venc_chns_ctx->sbm_owner.hw_done;
				g_venc_chns_ctx->sbm_owner.active = 0;
				g_venc_chns_ctx->sbm_owner.hw_active = 0;
				g_venc_chns_ctx->sbm_owner.vpss_done = 1;
				DRV_VENC_WARN("release active SBM owner venc%d gen=%u pushed=%u hw_done=%u send_ret=%d notify_vpss=%d reset=%d\n",
					ve_chn, g_venc_chns_ctx->sbm_owner.generation,
					g_venc_chns_ctx->sbm_owner.pushed,
					g_venc_chns_ctx->sbm_owner.hw_done,
					g_venc_chns_ctx->sbm_owner.send_ret,
					notify_vpss_done, request_reset);
			}
			osal_memset(route, 0, sizeof(*route));
			route->venc_chn = -1;
		}
	osal_spin_unlock(&g_venc_chns_ctx->sbm_context.sbm_spin);
	osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);

	if (request_reset)
		venc_sbm_request_reset("route-release-active-owner", ve_chn);
	if (release_sbm_priority)
		venc_encoder_sbm_priority_clear(ve_chn);
	if (notify_vpss_done) {
		venc_chn done_chn = ve_chn;

		venc_cb_vpss_sbm_frm_done((void *)&done_chn);
	}
}

static int venc_route_check_sbm_switch(venc_chn ve_chn, u8 snr_num,
	u64 frm_num, u32 *generation)
{
	struct venc_source_route *route;
	struct venc_sbm_legacy_owner owner_snapshot;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	int ret = 0;

	if (!g_venc_chns_ctx || !p_sbm_handle ||
	    ve_chn < 0 || ve_chn >= VENC_MAX_CHN_NUM)
		return -1;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	route = &g_venc_chns_ctx->route_table[ve_chn];
	owner_snapshot = g_venc_chns_ctx->sbm_owner;
	if (!route->running || route->mode != VENC_BOUND_SBM) {
		DRV_VENC_ERR("reject SBM switch venc%d snr=%u frm=%llu: no running SBM route\n",
			ve_chn, snr_num, (unsigned long long)frm_num);
		ret = -1;
	} else if (route->vpss_grp != snr_num) {
		DRV_VENC_ERR("reject SBM switch venc%d snr=%u frm=%llu: route grp=%u chn=%u gen=%u\n",
			ve_chn, snr_num, (unsigned long long)frm_num,
			route->vpss_grp, route->vpss_chn, route->generation);
		ret = -1;
	} else if (g_venc_chns_ctx->active_sbm_chn != ve_chn) {
		if (sbm_legacy_serial_wait) {
			if (!owner_snapshot.active) {
				/*
				 * In serial mode active_sbm_chn records the last producer
				 * selected; it is not a permanent reservation owner.
				 */
				if (generation)
					*generation = route->generation;
				goto out_unlock;
			}
			DRV_VENC_ERR("reject SBM switch venc%d snr=%u frm=%llu: serial owner active venc%d frm=%llu active=%u\n",
				ve_chn, snr_num, (unsigned long long)frm_num,
				owner_snapshot.venc_chn,
				(unsigned long long)owner_snapshot.frm_num,
				owner_snapshot.active);
			ret = -1;
			goto out_unlock;
		}
		DRV_VENC_ERR("reject SBM switch venc%d snr=%u frm=%llu: active_sbm=%d\n",
			ve_chn, snr_num, (unsigned long long)frm_num,
			g_venc_chns_ctx->active_sbm_chn);
		ret = -1;
	} else if (owner_snapshot.active) {
		bool same_deferred_start;

		same_deferred_start =
			p_sbm_handle->sbm_start_ready &&
			owner_snapshot.venc_chn == ve_chn &&
			owner_snapshot.snr_num == snr_num &&
			owner_snapshot.frm_num == frm_num &&
			owner_snapshot.generation == route->generation &&
			p_sbm_handle->pending_sbm_chn == ve_chn &&
			p_sbm_handle->pending_snr_num == snr_num &&
			p_sbm_handle->pending_frm_num == frm_num &&
			p_sbm_handle->pending_generation == route->generation &&
			!owner_snapshot.pushed &&
			!owner_snapshot.hw_active &&
			!owner_snapshot.hw_done && owner_snapshot.send_ret == 0;
		if (same_deferred_start) {
			/*
			 * A deferred start publishes the owner before VPSS retries
			 * this producer transaction.  That retry is the acceptance
			 * handshake, so let only this exact frame through.
			 */
			if (generation)
				*generation = route->generation;
		} else {
			DRV_VENC_ERR("reject SBM switch venc%d snr=%u frm=%llu: previous owner active venc%d snr=%u frm=%llu gen=%u pushed=%u hw_active=%u hw_done=%u vpss_done=%u send_ret=%d\n",
				ve_chn, snr_num, (unsigned long long)frm_num,
				owner_snapshot.venc_chn, owner_snapshot.snr_num,
				(unsigned long long)owner_snapshot.frm_num,
				owner_snapshot.generation, owner_snapshot.pushed,
				owner_snapshot.hw_active, owner_snapshot.hw_done,
				owner_snapshot.vpss_done, owner_snapshot.send_ret);
			ret = -1;
		}
	} else if (generation) {
		*generation = route->generation;
	}
out_unlock:
	osal_spin_unlock(&p_sbm_handle->sbm_spin);
	return ret;
}

static void venc_start_failure_cleanup(venc_chn ve_chn, int route_reserved)
{
	venc_chn_context *p_chn_handle;

	if (route_reserved)
		venc_route_release(ve_chn);

	p_chn_handle = get_chn_handle(ve_chn);
	if (!p_chn_handle)
		return;

	p_chn_handle->chn_enable = 0;
	p_chn_handle->is_encoding = 0;
	p_chn_handle->bind_stream_pending = 0;
	if (p_chn_handle->p_vb_enc_ctx &&
	    p_chn_handle->p_vb_enc_ctx->curr_bind_mode) {
		const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);
		int ret = 0;

		if (ops && ops->disable_bind_mode)
			ret = ops->disable_bind_mode(p_chn_handle);
		if (ret != 0)
			DRV_VENC_ERR("cleanup disable %s bind failed, ret=%d\n",
				venc_encoder_name(p_chn_handle), ret);
		p_chn_handle->p_vb_enc_ctx->curr_bind_mode = 0;
		destroy_check_remove_fbm_thread(ve_chn);
	}
	if (p_chn_handle->p_chn_vars) {
		p_chn_handle->p_chn_vars->chn_state = VENC_CHN_STATE_INIT;
		set_chn_status(ve_chn, VENC_CHN_STATE_INIT);
	}
}

drv_venc_param_mod_s *get_param_mod_ctx(void)
{
	if (!g_venc_chns_ctx) {
		DRV_VENC_ERR("g_venc_chns_ctx no init\n");
		return NULL;
	}

	return &g_venc_chns_ctx->mod_param;
}

static inline void set_chn_status(venc_chn ve_chn, VENC_CHN_STATE state)
{
	if (!g_venc_chns_ctx) {
		DRV_VENC_ERR("g_venc_chns_ctx no init\n");
		return;
	}

	g_venc_chns_ctx->chn_status[ve_chn] = state;
}

static inline void venc_chn_free(venc_chn ve_chn)
{
	if (get_chn_handle(ve_chn)) {
		osal_vfree(get_chn_handle(ve_chn));
		g_venc_chns_ctx->chn_handle[ve_chn] = NULL;
	}
	g_venc_chns_ctx->chn_status[ve_chn] = VENC_CHN_STATE_NONE;
}

static inline unsigned int _drv_get_num_packs(payload_type_e en_type)
{
	return MAX_NUM_PACKS;
}

static inline int _drv_check_common_rcparam_helper(
	unsigned int u32_max_iprop, unsigned int u32_min_iprop,
	unsigned int u32_max_iqp, unsigned int u32_min_iqp,
	unsigned int u32_max_qp, unsigned int u32_min_qp)
{
	int ret = 0;

	ret = ((u32_max_iprop >= DRV_H26X_MAX_I_PROP_MIN) &&
		(u32_max_iprop <= DRV_H26X_MAX_I_PROP_MAX)) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_max_iprop", u32_max_iprop);
		return ret;
	}

	ret = ((u32_min_iprop >= DRV_H26X_MIN_I_PROP_MIN) &&
		(u32_min_iprop <= DRV_H26X_MAX_I_PROP_MAX)) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_min_iprop", u32_min_iprop);
		return ret;
	}

	ret = (u32_max_iqp <= 51) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_max_iqp", u32_max_iqp);
		return ret;
	}

	ret = (u32_min_iqp <= 51) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_min_iqp", u32_min_iqp);
		return ret;
	}

	ret = (u32_max_qp <= 51) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_max_qp", u32_max_qp);
		return ret;
	}

	ret = (u32_min_qp <= 51) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_min_qp", u32_min_qp);
		return ret;
	}

	return ret;
}

static inline int _drv_check_common_rcparam(
	const venc_rc_param_s *pst_rc_param, venc_attr_s *p_venc_attr, venc_rc_mode_e en_rc_mode)
{
	int ret;

	ret = (pst_rc_param->u32_row_qp_delta <= DRV_H26X_ROW_QP_DELTA_MAX) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_row_qp_delta", pst_rc_param->u32_row_qp_delta);
		return ret;
	}

	if (p_venc_attr->en_type != PT_H265 ||
		pst_rc_param->s32_first_frame_start_qp != 63) {
		ret = ((pst_rc_param->s32_first_frame_start_qp >= 0) &&
			(pst_rc_param->s32_first_frame_start_qp <= 51)) ? 0 : DRV_ERR_VENC_RC_PARAM;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"s32_first_frame_start_qp", pst_rc_param->s32_first_frame_start_qp);
			return ret;
		}
	}

	ret = (pst_rc_param->u32_thrd_lv <= DRV_H26X_THRDLV_MAX) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_thrd_lv", pst_rc_param->u32_thrd_lv);
		return ret;
	}

	ret = ((pst_rc_param->s32_bg_delta_qp >= DRV_H26X_BG_DELTA_QP_MIN) &&
		(pst_rc_param->s32_bg_delta_qp <= DRV_H26X_BG_DELTA_QP_MAX)) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"s32_bg_delta_qp", pst_rc_param->s32_bg_delta_qp);
		return ret;
	}

	switch (en_rc_mode) {
	case VENC_RC_MODE_H264CBR:
		{
			const venc_param_h264_cbr_s *pprc = &pst_rc_param->st_param_h264_cbr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H264VBR:
		{
			const venc_param_h264_vbr_s *pprc = &pst_rc_param->st_param_h264_vbr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H264AVBR:
		{
			const venc_param_h264_avbr_s *pprc = &pst_rc_param->st_param_h264_avbr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H264UBR:
		{
			const venc_param_h264_ubr_s *pprc = &pst_rc_param->st_param_h264_ubr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H265CBR:
		{
			const venc_param_h265_cbr_s *pprc = &pst_rc_param->st_param_h265_cbr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H265VBR:
		{
			const venc_param_h265_vbr_s *pprc = &pst_rc_param->st_param_h265_vbr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H265AVBR:
		{
			const venc_param_h265_avbr_s *pprc = &pst_rc_param->st_param_h265_avbr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	case VENC_RC_MODE_H265UBR:
		{
			const venc_param_h265_ubr_s *pprc = &pst_rc_param->st_param_h265_ubr;

			ret = _drv_check_common_rcparam_helper(pprc->u32_max_iprop,
				pprc->u32_min_iprop, pprc->u32_max_iqp,
				pprc->u32_min_iqp, pprc->u32_max_qp, pprc->u32_min_qp);
		}
		break;
	default:
		break;
	}

	return ret;
}

void *drv_venc_get_share_mem(void)
{
	return NULL;
}

static uint64_t _drv_get_current_time(void)
{
	osal_timeval ts;

	osal_gettimeofday(&ts);
	return ts.tv_sec * 1000 + ts.tv_usec / 1000; // in ms
}

static uint64_t _drv_get_current_time_us(void)
{
	osal_timeval ts;

	osal_gettimeofday(&ts);
	return ts.tv_sec * 1000000ULL + ts.tv_usec;
}

static void _drv_update_venc_irq_time_fallback(venc_chn_context *p_chn_handle,
	uint64_t irq_time_us, uint64_t fallback_start_us, const char *reason)
{
	venc_chn_vars *p_chn_vars;
	uint64_t start_time_us;
	uint64_t elapsed_us;

	if (!p_chn_handle || !p_chn_handle->p_chn_vars)
		return;

	p_chn_vars = p_chn_handle->p_chn_vars;
	if (osal_mutex_lock(&p_chn_handle->chn_shm_mutex) != 0)
		return;
	start_time_us = p_chn_vars->u64_time_send_frame_us;
	if ((!start_time_us || irq_time_us < start_time_us) &&
	    fallback_start_us && irq_time_us >= fallback_start_us) {
		DRV_VENC_WARN("latency start fallback chn=%d reason=%s start=%llu fallback=%llu irq=%llu\n",
			p_chn_handle->ve_chn, reason ? reason : "unknown",
			(unsigned long long)start_time_us,
			(unsigned long long)fallback_start_us,
			(unsigned long long)irq_time_us);
		start_time_us = fallback_start_us;
	}
	if (!start_time_us || irq_time_us < start_time_us) {
		DRV_VENC_WARN("latency update skipped chn=%d reason=%s start=%llu irq=%llu\n",
			p_chn_handle->ve_chn, reason ? reason : "unknown",
			(unsigned long long)start_time_us,
			(unsigned long long)irq_time_us);
		osal_mutex_unlock(&p_chn_handle->chn_shm_mutex);
		return;
	}

	elapsed_us = irq_time_us - start_time_us;
	p_chn_vars->st_fps.hw_time = elapsed_us;
	p_chn_vars->st_fps.max_hw_time =
		MAX(p_chn_vars->st_fps.max_hw_time, elapsed_us);
	p_chn_vars->u64_time_send_frame_us = 0;
	osal_mutex_unlock(&p_chn_handle->chn_shm_mutex);
}

static void _drv_update_venc_irq_time(venc_chn_context *p_chn_handle,
					      uint64_t irq_time_us)
{
	_drv_update_venc_irq_time_fallback(p_chn_handle, irq_time_us, 0,
		"normal");
}

#ifdef BIND_MODE
static int _drv_venc_recv_qbuf(mmf_chn_s chn, vb_blk blk, void *data)
{
	int ret;
	venc_chn venc_chn = chn.chn_id;
	venc_chn_context *p_chn_handle;
	venc_vb_ctx_s *p_vb_enc_ctx;
	struct vb_s *vb = (struct vb_s *)(uintptr_t)blk;

	// sanity check
	if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM) {
		DRV_VENC_ERR("invalid venc chn\n");
		return -1;
	}

	p_chn_handle = get_chn_handle(venc_chn);
	p_vb_enc_ctx = &venc_vb_ctx[venc_chn];
	if (!p_chn_handle || !p_vb_enc_ctx->curr_bind_mode) {
		DRV_VENC_WARN("drop bound input for inactive venc chn %d\n",
			venc_chn);
		return -1;
	}

	/*
	 * Backends with one hardware command slot must not build a raw-frame
	 * backlog. If we queue more VPSS raw frames while the channel is still
	 * encoding or already has one raw frame waiting, a small VPSS output VB
	 * pool can be exhausted as:
	 *   two VPSS online jobs + one or more VENC queued/current raw frames.
	 * Drop the late raw frame here; vb_done_handler() will release VPSS's
	 * reference after this callback returns.
	 */
	{
		const struct venc_encoder_ops *ops = venc_encoder_ops(p_chn_handle);
		int waitq_busy = !base_mod_jobs_waitq_empty(&p_vb_enc_ctx->vb_jobs);

		if (ops && ops->bound_input_accepted &&
		    !ops->bound_input_accepted(p_chn_handle, waitq_busy)) {
			DRV_VENC_INFO("drop %s bound input chn=%d phy=0x%llx "
			"is_encoding=%u bind_pending=%u waitq_busy=%u\n",
				venc_encoder_name(p_chn_handle), venc_chn,
				vb ? (unsigned long long)vb->buf.phy_addr[0] : 0,
				p_chn_handle->is_encoding,
				p_chn_handle->bind_stream_pending, waitq_busy);
			return -1;
		}
	}

	ret = vb_qbuf(chn, CHN_TYPE_IN, &p_vb_enc_ctx->vb_jobs, blk);
	if (!ret) {
		DRV_VENC_DBG("venc chn %d recv qbuf vb 0x%lx\n", venc_chn, (unsigned long)blk);
		osal_wait_wakeup(&g_venc_chns_ctx->fbm_context.vb_wait);
	}
	return ret;
}
#endif
#ifdef BIND_MODE
static int vpu_isr_cb(int ve_chn)
{
	int ret = 0;
	mmf_chn_s chn = { .mod_id = ID_VENC,
			.dev_id = 0,
			.chn_id = 0 };

	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_context *p_chn_handle = NULL;
	venc_vb_ctx_s *p_vb_enc_ctx = NULL;
	venc_chn_attr_s *p_chn_attr = NULL;
	venc_fbm_context *fbm_ctx = get_fbm_ctx();
	uint64_t irq_time_us = _drv_get_current_time_us();

	DRV_VENC_DBG("vpu_isr_cb ve_chn %d\n", ve_chn);
	p_chn_handle = get_chn_handle(ve_chn);
	if (p_chn_handle == NULL) {
		DRV_VENC_ERR("null pointer\n");
		return -1;
	}
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_attr = p_chn_handle->p_chn_attr;
	p_vb_enc_ctx = p_chn_handle->p_vb_enc_ctx;
	chn.chn_id = ve_chn;
	if (p_chn_attr->st_venc_attr.en_type == PT_JPEG ||
		p_chn_attr->st_venc_attr.en_type == PT_MJPEG)
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_JPEG_OP_ISR_CB,
						(void *)NULL);
	else
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_ISR_CB,
						(void *)NULL);

	/* Keep the latency start across re-encode interrupts; clear it only on
	 * the final success or failure. */
	if (ret == 0)
		_drv_update_venc_irq_time(p_chn_handle, irq_time_us);
	else if (ret != VC_REENC_FRAME && p_chn_handle->p_chn_vars)
		p_chn_handle->p_chn_vars->u64_time_send_frame_us = 0;

	if (ret == VC_REENC_FRAME)
		return 0;

	if (p_chn_handle->cur_blk != VB_INVALID_HANDLE) {
		vb_done_handler(chn, CHN_TYPE_IN, &p_vb_enc_ctx->vb_jobs, p_chn_handle->cur_blk);
		p_chn_handle->cur_blk = VB_INVALID_HANDLE;
	}

	p_chn_handle->is_encoding = 0;
	osal_wait_wakeup(&fbm_ctx->vb_wait);
	osal_wait_wakeup(&p_chn_handle->wait_frm_done);
	return ret;
}

static int vb_que_func(const void *param)
{
	venc_fbm_context *fbm_ctx = (venc_fbm_context *)param;
	int flag = 0;
	chan_info_s *chan_info, *n;
	venc_vb_ctx_s *p_vb_enc_ctx = NULL;
	venc_chn_context *p_chn_handle = NULL;

	if (!fbm_ctx)
		return 0;

	if (!osal_mutex_trylock(&fbm_ctx->fbm_mutex))
		return fbm_ctx->fbm_exit;
	osal_list_for_each_entry_safe(chan_info, n,
				&fbm_ctx->chn_list, list) {
		p_chn_handle = get_chn_handle(chan_info->chan_id);
		if (!p_chn_handle || !p_chn_handle->chn_enable ||
		    p_chn_handle->is_encoding)
			continue;
	p_vb_enc_ctx = p_chn_handle->p_vb_enc_ctx;
		if (!p_vb_enc_ctx || !p_vb_enc_ctx->curr_bind_mode)
			continue;
		if (venc_encoder_has_serial_hw(p_chn_handle) &&
		    venc_sbm_work_pending_or_active())
			continue;
		if (venc_async_stream_ready_full(p_chn_handle))
			continue;
		if (!base_mod_jobs_waitq_empty(&p_vb_enc_ctx->vb_jobs)) {
			flag = 1;
			break;
		}
	}
	osal_mutex_unlock(&fbm_ctx->fbm_mutex);
	DRV_VENC_DBG("vb_que_func chn_idl=%d\n", flag);
	return  flag || fbm_ctx->fbm_exit;
}
static int fbm_event_handler(void *data)
{
	venc_fbm_context *fbm_ctx = (venc_fbm_context *)data;
	mmf_chn_s chn = { .mod_id = ID_VENC,
				.dev_id = 0,
				.chn_id = 0 };
	int ret = 0;

	while (!osal_kthread_should_stop()) {
		chan_info_s *chan_info, *n;
		venc_vb_ctx_s *p_vb_enc_ctx = NULL;
		venc_chn_context *p_chn_handle = NULL;

		osal_wait_interruptible(&fbm_ctx->vb_wait, vb_que_func, fbm_ctx);

		if (fbm_ctx->fbm_exit)
			break;

		osal_mutex_lock(&fbm_ctx->fbm_mutex);
		osal_list_for_each_entry_safe(chan_info, n,
				&fbm_ctx->chn_list, list) {
			vb_blk blk;
			struct vb_s *vb;
			video_frame_info_s st_vframe;
			video_frame_s *pst_vframe = &st_vframe.video_frame;
			int i;
			int s32_set_frame_milliSec = 0;
			int work_chn;
			bool serial_backend;
			bool deferred_backend;
			bool serial_hw_locked = false;
			uint64_t send_start_us;

			DRV_VENC_DBG("fbm_event_handler chn:%d\n",
				chan_info->chan_id);
				work_chn = chan_info->chan_id;
				p_chn_handle = get_chn_handle(work_chn);
				if (!p_chn_handle || p_chn_handle->is_encoding ||
				    !p_chn_handle->chn_enable) {
					continue;
				}
				p_vb_enc_ctx = p_chn_handle->p_vb_enc_ctx;
				if (!p_vb_enc_ctx || !p_vb_enc_ctx->curr_bind_mode) {
					continue;
				}

			serial_backend = venc_encoder_has_serial_hw(p_chn_handle);
			deferred_backend =
				venc_encoder_defers_stream_completion(p_chn_handle);
				if (serial_backend && venc_sbm_work_pending_or_active()) {
					DRV_VENC_DBG("defer %s frame bind chn:%d while SBM work pending/active\n",
						venc_encoder_name(p_chn_handle),
						work_chn);
					continue;
				}
				if (venc_async_stream_ready_full(p_chn_handle)) {
					DRV_VENC_INFO("defer %s frame bind chn=%d because async ready full left=%u\n",
						venc_encoder_name(p_chn_handle), work_chn,
						p_chn_handle->p_chn_vars->chn_status.u32_left_stream_frames);
					continue;
				}
			if (base_mod_jobs_waitq_empty(&p_vb_enc_ctx->vb_jobs)) {
				DRV_VENC_DBG("no vb in queue.\n");
				continue;
			}

			blk = base_mod_jobs_waitq_pop(&p_vb_enc_ctx->vb_jobs);
			if (blk == VB_INVALID_HANDLE) {
				DRV_VENC_DBG("No more vb for dequeue.\n");
				continue;
			}
			chn.chn_id = work_chn;
				osal_memset(&st_vframe, 0, sizeof(st_vframe));
				vb = (struct vb_s *)(uintptr_t)blk;
				DRV_VENC_DBG("chn %d vb:0x%lx, vb phy:0x%lx, vb_buf phy:0x%lx\n",
					work_chn, (unsigned long)blk,
					(unsigned long)vb->phy_addr,
					(unsigned long)vb->buf.phy_addr[0]);
			vb_add_tag(blk, ID_VENC);
			for (i = 0; i < 3; i++) {
				pst_vframe->phyaddr[i] = vb->buf.phy_addr[i];
				pst_vframe->stride[i] = vb->buf.stride[i];
				DRV_VENC_DBG("phy: 0x%llx, stride: 0x%x\n",
							pst_vframe->phyaddr[i],
							pst_vframe->stride[i]);
			}
			pst_vframe->pts = vb->buf.pts;
			pst_vframe->pixel_format = vb->buf.pixel_format;
			pst_vframe->private_data = vb;
				DRV_VENC_DBG("h26x_handle chn:%d send.\n", work_chn);
				s32_set_frame_milliSec = 20000;

				DRV_VENC_DBG("[%d]\n", work_chn);
				if (serial_backend) {
					osal_mutex_unlock(&fbm_ctx->fbm_mutex);
					ret = venc_encoder_lock_frame_hw(
						p_chn_handle,
						"frame-bind");
					osal_mutex_lock(&fbm_ctx->fbm_mutex);
					if (ret != 0) {
						vb_done_handler(chn, CHN_TYPE_IN,
							&p_vb_enc_ctx->vb_jobs, blk);
						continue;
					}
					serial_hw_locked = true;
					p_chn_handle = get_chn_handle(work_chn);
					p_vb_enc_ctx = p_chn_handle ?
						p_chn_handle->p_vb_enc_ctx : NULL;
					if (!p_chn_handle || !p_vb_enc_ctx ||
				    !p_chn_handle->chn_enable ||
				    !p_vb_enc_ctx->curr_bind_mode) {
					venc_encoder_unlock_hw(p_chn_handle,
						"frame-bind-stopped");
						serial_hw_locked = false;
						vb_done_handler(chn, CHN_TYPE_IN,
							p_vb_enc_ctx ?
							&p_vb_enc_ctx->vb_jobs :
						NULL, blk);
						continue;
					}
				}
				/*
				 * Mark the raw input as owned before PIC_RUN is submitted.
				 * Otherwise VPSS may queue another bound raw frame in the
				 * small window between SendFrame entry and the post-submit
				 * is_encoding update below.
				 */
				if (serial_backend) {
					p_chn_handle->is_encoding = 1;
					p_chn_handle->cur_blk = blk;
				}
				send_start_us = _drv_get_current_time_us();
				ret = drv_venc_send_frame(work_chn, &st_vframe,
					s32_set_frame_milliSec);

				if (ret == DRV_ERR_VENC_INIT ||
				    ret == DRV_ERR_VENC_FRC_NO_ENC ||
				    ret == DRV_ERR_VENC_BUSY ||
				    ret == VC_ENC_SKIP_FRAME) {
					if (serial_hw_locked) {
						venc_encoder_unlock_hw(p_chn_handle,
							"frame-bind-no-encode");
						serial_hw_locked = false;
					}
					DRV_VENC_INFO("no encode,continue\n");
					vb_done_handler(chn, CHN_TYPE_IN,
						&p_vb_enc_ctx->vb_jobs, blk);
					if (serial_backend) {
						p_chn_handle->cur_blk = VB_INVALID_HANDLE;
						p_chn_handle->is_encoding = 0;
						osal_wait_wakeup(&p_chn_handle->wait_frm_done);
					}
					continue;
				}
				if (ret != 0) {
					if (serial_hw_locked) {
						venc_encoder_unlock_hw(p_chn_handle,
							"frame-bind-send-fail");
						serial_hw_locked = false;
					}
					vb_done_handler(chn, CHN_TYPE_IN,
						&p_vb_enc_ctx->vb_jobs, blk);
					if (serial_backend) {
						p_chn_handle->cur_blk = VB_INVALID_HANDLE;
						p_chn_handle->is_encoding = 0;
						osal_wait_wakeup(&p_chn_handle->wait_frm_done);
					}
					continue;
				}
			p_chn_handle->is_encoding = 1;
			p_chn_handle->cur_blk = blk;

				/*
				 * A backend with deferred completion consumes its own IRQ
				 * through WAIT_FRAME_DONE.  The hardware lock is released as
				 * soon as that IRQ-only wait returns; stream capture below
				 * is software post-processing and does not reserve Coda9.
				 */
				if (deferred_backend) {
					int done_chn = work_chn;

				/* The VPU wait may block until the hardware IRQ. Let
				 * stop_recvframe acquire fbm_mutex and disable the channel
				 * if the hardware is slow or needs recovery. */
				DRV_VENC_INFO("%s bind wait frame done start chn=%d\n",
					venc_encoder_name(p_chn_handle), done_chn);
				osal_mutex_unlock(&fbm_ctx->fbm_mutex);
				ret = venc_encoder_wait_bound_frame_done(p_chn_handle);
				if (serial_hw_locked) {
					venc_encoder_unlock_hw(p_chn_handle,
						"frame-bind-wait-done");
					serial_hw_locked = false;
				}
				osal_mutex_lock(&fbm_ctx->fbm_mutex);
				DRV_VENC_INFO("%s bind wait frame done end chn=%d ret=%d\n",
					venc_encoder_name(p_chn_handle), done_chn, ret);

				p_chn_handle = get_chn_handle(done_chn);
				if (!p_chn_handle) {
					DRV_VENC_ERR("bind channel %d gone after wait frame done\n",
						done_chn);
					vb_done_handler(chn, CHN_TYPE_IN, NULL, blk);
					break;
				}
				p_vb_enc_ctx = p_chn_handle->p_vb_enc_ctx;
				if (!p_vb_enc_ctx) {
					DRV_VENC_ERR("bind vb context missing, chn=%d\n",
						done_chn);
					vb_done_handler(chn, CHN_TYPE_IN, NULL, blk);
					p_chn_handle->cur_blk = VB_INVALID_HANDLE;
					p_chn_handle->is_encoding = 0;
					osal_wait_wakeup(&p_chn_handle->wait_frm_done);
					break;
				}
				chn.chn_id = done_chn;
				if (ret == 0)
					ret = venc_encoder_capture_done_stream(
						p_chn_handle);
				if (ret != 0) {
					DRV_VENC_ERR("bind wait frame done failed, backend=%s ret=%d\n",
						venc_encoder_name(p_chn_handle), ret);
					vb_done_handler(chn, CHN_TYPE_IN,
						&p_vb_enc_ctx->vb_jobs, blk);
					p_chn_handle->cur_blk = VB_INVALID_HANDLE;
					p_chn_handle->is_encoding = 0;
					osal_wait_wakeup(&fbm_ctx->vb_wait);
					osal_wait_wakeup(&p_chn_handle->wait_frm_done);
					break;
				}

				/*
				 * stop_recvframe() may have disabled the channel while
				 * WAIT_FRAME_DONE was waiting for the VDI IRQ. In that
				 * case the completed frame must be discarded here rather
				 * than becoming a stream owned by a channel that is
				 * already stopping.
				 */
				if (!p_chn_handle->chn_enable ||
				    !p_vb_enc_ctx->curr_bind_mode) {
					const struct venc_encoder_ops *ops =
						venc_encoder_ops(p_chn_handle);

					if (ops && ops->disable_bind_mode)
						ops->disable_bind_mode(p_chn_handle);
					vb_done_handler(chn, CHN_TYPE_IN,
						&p_vb_enc_ctx->vb_jobs, blk);
					p_chn_handle->cur_blk = VB_INVALID_HANDLE;
					p_chn_handle->is_encoding = 0;
					osal_wait_wakeup(&fbm_ctx->vb_wait);
					osal_wait_wakeup(&p_chn_handle->wait_frm_done);
					break;
				}

			p_chn_handle->bind_stream_pending = 1;
			_drv_update_venc_irq_time_fallback(p_chn_handle,
				_drv_get_current_time_us(), send_start_us,
				"backend-bind-wait-done");
				vb_done_handler(chn, CHN_TYPE_IN,
					&p_vb_enc_ctx->vb_jobs, blk);
				p_chn_handle->cur_blk = VB_INVALID_HANDLE;
				p_chn_handle->is_encoding = 0;
				osal_wait_wakeup(&fbm_ctx->vb_wait);
				osal_wait_wakeup(&p_chn_handle->wait_frm_done);
				venc_mark_stream_ready(p_chn_handle,
					"backend-bind-wait-done");
				DRV_VENC_INFO("%s bind frame complete, copied stream ready, hardware reusable, chn=%d\n",
					venc_encoder_name(p_chn_handle), done_chn);
				break;
			}
			if (serial_hw_locked) {
				venc_encoder_unlock_hw(p_chn_handle,
					"frame-bind-unhandled");
				serial_hw_locked = false;
			}
		}
		osal_mutex_unlock(&fbm_ctx->fbm_mutex);
	}
	osal_kthread_exit();
	return 0;
}
#endif

static int _check_venc_chn_handle(venc_chn ve_chn)
{
	if (g_venc_chns_ctx == NULL) {
		DRV_VENC_ERR("Call VENC Destroy before Create, failed\n");
		return DRV_ERR_VENC_UNEXIST;
	}

	if (get_chn_handle(ve_chn) == NULL) {
		DRV_VENC_ERR("VENC Chn #%d haven't created !\n", ve_chn);
		return DRV_ERR_VENC_INVALID_CHNID;
	}

	return 0;
}

int drv_venc_dual_os_chn_check(venc_chn ve_chn)
{
	return get_chn_handle(ve_chn) == NULL ? DRV_ERR_VENC_INVALID_CHNID : 0;
}

static void _drv_venc_init_mod_param(drv_venc_param_mod_s *pmod_param)
{
	if (!pmod_param)
		return;

	osal_memset(pmod_param, 0, sizeof(*pmod_param));
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[0] = JPEGE_MARKER_SOI;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[1] =
		JPEGE_MARKER_FRAME_INDEX;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[2] = JPEGE_MARKER_USER_DATA;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[3] = JPEGE_MARKER_DRI_OPT;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[4] = JPEGE_MARKER_DQT;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[5] = JPEGE_MARKER_DHT;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[6] = JPEGE_MARKER_SOF0;
	pmod_param->st_jpege_mod_param.jpeg_aarker_order[7] = JPEGE_MARKER_BUTT;
	pmod_param->st_h264e_mod_param.u32_user_data_max_len = USERDATA_MAX_DEFAULT;
	pmod_param->st_h265e_mod_param.u32_user_data_max_len = USERDATA_MAX_DEFAULT;
}

static int _drv_venc_init_ctx_handle(void)
{

	if (g_venc_chns_ctx == NULL) {
		g_venc_chns_ctx = osal_vzalloc(sizeof(venc_context));
		if (g_venc_chns_ctx == NULL) {
			DRV_VENC_ERR("venc_context create failure\n");
			return DRV_ERR_VENC_NOMEM;
		}
		_drv_venc_init_mod_param(get_param_mod_ctx());
		osal_spin_lock_init(&g_venc_chns_ctx->sbm_context.sbm_spin);
		g_venc_chns_ctx->active_sbm_chn = -1;
		g_venc_chns_ctx->sbm_owner.venc_chn = -1;
		g_venc_chns_ctx->sbm_last_submit.venc_chn = -1;
		/*
		 * SBM register programming is a device-global operation. Keep
		 * one mutex for the lifetime of the VENC module so channel
		 * create/start/stop cannot race the SBM worker.
		 */
		osal_mutex_init(&g_venc_chns_ctx->sbm_context.sbm_mutex);
		osal_mutex_init(&g_venc_chns_ctx->fbm_context.fbm_mutex);
		OSAL_INIT_LIST_HEAD(&g_venc_chns_ctx->fbm_context.chn_list);
		osal_mutex_init(&g_venc_chns_ctx->route_mutex);
		osal_mutex_init(&g_venc_chns_ctx->stop_mutex);
		osal_wait_init(&g_venc_chns_ctx->fbm_context.vb_wait);
		osal_wait_init(&g_venc_chns_ctx->sbm_context.sbm_pause_wait);
	}

	return 0;
}


int drv_venc_init(void)
{
	int ret = 0;
#ifdef BIND_MODE
	struct vbq_recv_s recv_vb = {_drv_venc_recv_qbuf, NULL};
	base_register_recv_cb(ID_VENC, &recv_vb);
#endif

	ret = _drv_venc_init_ctx_handle();
	if (ret != 0) {
		DRV_VENC_ERR("venc_context\n");
		ret = DRV_ERR_VENC_NOMEM;
	}
	return ret;
}

void drv_venc_deinit(void)
{
	int i;
	int ret;

	if (!g_venc_chns_ctx)
		return;

	/*
	 * Platform remove can race with a userspace process that still owns a
	 * channel. Close every remaining encoder instance before destroying the
	 * shared context so the backend can release VDI/VPU resources in order.
	 */
	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		venc_chn_context *p_chn_handle = get_chn_handle(i);

		if (!p_chn_handle)
			continue;

		if (p_chn_handle->p_chn_vars &&
		    p_chn_handle->p_chn_vars->chn_state ==
			    VENC_CHN_STATE_START_ENC) {
			ret = drv_venc_stop_recvframe(i);
			if (ret != 0)
				DRV_VENC_ERR("stop chn %d during deinit failed, ret=%d\n",
					i, ret);
		}

		ret = drv_venc_destroy_chn(i);
		if (ret != 0)
			DRV_VENC_ERR("destroy chn %d during deinit failed, ret=%d\n",
				i, ret);
	}

#ifdef BIND_MODE
	base_unregister_recv_cb(ID_VENC);
#endif
	osal_spin_lock_destroy(&g_venc_chns_ctx->sbm_context.sbm_spin);
	osal_mutex_destroy(&g_venc_chns_ctx->sbm_context.sbm_mutex);
	osal_mutex_destroy(&g_venc_chns_ctx->fbm_context.fbm_mutex);
	osal_mutex_destroy(&g_venc_chns_ctx->route_mutex);
	osal_mutex_destroy(&g_venc_chns_ctx->stop_mutex);
	osal_wait_destroy(&g_venc_chns_ctx->fbm_context.vb_wait);
	osal_wait_destroy(&g_venc_chns_ctx->sbm_context.sbm_pause_wait);
	if (g_venc_chns_ctx)
		osal_vfree(g_venc_chns_ctx);
	g_venc_chns_ctx = NULL;
}

static int _drv_init_frc_softfloat(venc_chn_context *p_chn_handle,
		unsigned int u32_src_frame_rate, DRV_FR32 fr32_dst_frame_rate)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_frc *pvf = &p_chn_vars->frc;
	int ret = 0;
	int dst_fr_denom;
	int dst_fr_fract;
	unsigned int src_frame_rate;
	unsigned int dst_framerate;
	int src_fr_checker, dst_fr_checker;

	dst_fr_denom = (fr32_dst_frame_rate >> 16) & 0xFFFF;
	dst_fr_fract = (fr32_dst_frame_rate & 0xFFFF);

	dst_framerate = INT_TO_FLOAT(dst_fr_fract);
	if (dst_fr_denom != 0)
		dst_framerate = FLOAT_DIV(dst_framerate, INT_TO_FLOAT(dst_fr_denom));

	dst_fr_denom = (u32_src_frame_rate >> 16) & 0xFFFF;
	dst_fr_fract = (u32_src_frame_rate & 0xFFFF);

	src_frame_rate = INT_TO_FLOAT(dst_fr_fract);
	if (dst_fr_denom != 0)
		src_frame_rate = FLOAT_DIV(src_frame_rate, INT_TO_FLOAT(dst_fr_denom));

	src_fr_checker = FLOAT_TO_INT(FLOAT_MUL(src_frame_rate, FLOAT_VAL_10000));
	dst_fr_checker = FLOAT_TO_INT(FLOAT_MUL(dst_framerate, FLOAT_VAL_10000));

	if (src_fr_checker > dst_fr_checker) {
		if (FLOAT_EQ(src_frame_rate, FLOAT_VAL_0) ||
			FLOAT_EQ(dst_framerate, FLOAT_VAL_0)) {
			DRV_VENC_ERR(
				"Dst frame rate(%d), Src frame rate(%d), not supported\n",
				dst_framerate, src_frame_rate);
			pvf->b_frc_enable = 0;
			ret = DRV_ERR_VENC_NOT_SUPPORT;
			return ret;
		}
		pvf->b_frc_enable = 1;
		pvf->src_frame_dur =
			FLOAT_TO_INT(FLOAT_DIV(FLOAT_VAL_FRC_TIME_SCALE, src_frame_rate));
		pvf->dst_frame_dur =
			FLOAT_TO_INT(FLOAT_DIV(FLOAT_VAL_FRC_TIME_SCALE, dst_framerate));
		pvf->src_ts = pvf->src_frame_dur;
		pvf->dst_ts = pvf->dst_frame_dur;
	} else if (src_fr_checker == dst_fr_checker) {
		pvf->b_frc_enable = 0;
	} else {
		pvf->b_frc_enable = 0;
		DRV_VENC_ERR(
			"Dst frame rate(%d) > Src frame rate(%d), not supported\n",
			dst_framerate, src_frame_rate);
		ret = DRV_ERR_VENC_NOT_SUPPORT;
		return ret;
	}

	return ret;
}


static int _drv_init_frc(venc_chn_context *p_chn_handle,
		unsigned int u32_src_frame_rate, DRV_FR32 fr32_dst_frame_rate)
{
	int ret = 0;

	ret = _drv_init_frc_softfloat(p_chn_handle, u32_src_frame_rate, fr32_dst_frame_rate);

	return ret;
}


static int _drv_check_framerate(venc_chn_context *p_chn_handle,
				  unsigned int *pu32_src_frame_rate,
				  DRV_FR32 *pfr32_dst_frame_rate,
				  unsigned char b_vari_fps_en)
{
	int ret = 0;

	int frame_rate_div, frame_rate_res;
	// TODO: use soft-floating to replace it
	int f_src_frmrate, f_dst_frmrate;

	ret = (b_vari_fps_en <= DRV_VARI_FPS_EN_MAX) ?
		0 : DRV_ERR_VENC_ILLEGAL_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"b_vari_fps_en", b_vari_fps_en);
		return ret;
	}

	if (*pfr32_dst_frame_rate == 0) {
		DRV_VENC_WARN("set fr32_dst_frame_rate to %d\n",
				  DEST_FRAMERATE_DEF);
		*pfr32_dst_frame_rate = DEST_FRAMERATE_DEF;
	}

	if (*pu32_src_frame_rate == 0) {
		DRV_VENC_WARN("set u32_src_frame_rate to %d\n",
				  *pfr32_dst_frame_rate);
		*pu32_src_frame_rate = *pfr32_dst_frame_rate;
	}

	frame_rate_div = (*pfr32_dst_frame_rate >> 16);
	frame_rate_res = *pfr32_dst_frame_rate & 0xFFFF;

	if (frame_rate_div == 0)
		f_dst_frmrate = frame_rate_res;
	else
		f_dst_frmrate = frame_rate_res / frame_rate_div;

	frame_rate_div = (*pu32_src_frame_rate >> 16);
	frame_rate_res = *pu32_src_frame_rate & 0xFFFF;

	if (frame_rate_div == 0)
		f_src_frmrate = frame_rate_res;
	else
		f_src_frmrate = frame_rate_res / frame_rate_div;

	if (f_dst_frmrate > DEST_FRAMERATE_MAX ||
		f_dst_frmrate < DEST_FRAMERATE_MIN) {
		DRV_VENC_ERR("fr32_dst_frame_rate = 0x%X, not support\n",
				 *pfr32_dst_frame_rate);
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (f_src_frmrate > SRC_FRAMERATE_MAX ||
		f_src_frmrate < SRC_FRAMERATE_MIN) {
		DRV_VENC_ERR("u32_src_frame_rate = %d, not support\n",
				 *pu32_src_frame_rate);
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (f_dst_frmrate > f_src_frmrate) {
		*pfr32_dst_frame_rate = *pu32_src_frame_rate;
		DRV_VENC_WARN("f_dst_frmrate > f_src_frmrate\n");
		DRV_VENC_WARN("=> fr32_dst_frame_rate = u32_src_frame_rate\n");
	}

	ret = _drv_init_frc(p_chn_handle, *pu32_src_frame_rate, *pfr32_dst_frame_rate);

	return ret;
}

static int _drv_venc_reg_vbbuf(venc_chn ve_chn)
{
	int ret = 0;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_context *p_chn_handle = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (p_enc_ctx->base.ioctl) {
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_REG_VB_BUFFER,
						 NULL);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_REG_VB_BUFFER, %d\n", ret);
			return ret;
		}
	}

	return ret;
}

static int _drv_venc_set_pixelformat(venc_chn ve_chn,
					pixel_format_e format,
					unsigned char b_cbcr_interleave,
					unsigned char b_nv21)
{
	int ret = 0;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_context *p_chn_handle = NULL;
	struct in_pixel_format_s in_pixel_format;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	in_pixel_format.b_cbcr_interleave = b_cbcr_interleave;
	in_pixel_format.b_nv21 = b_nv21;
	in_pixel_format.format = format;

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_IN_PIXEL_FORMAT,
					 (void *)&in_pixel_format);

	return ret;
}

static int _drv_check_rcmode_attr(venc_chn_context *p_chn_handle)
{
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	int ret = 0;

	if (p_chn_attr->st_venc_attr.en_type == PT_MJPEG) {
		if (p_chn_attr->st_rc_attr.en_rc_mode == VENC_RC_MODE_MJPEGCBR) {
			venc_mjpeg_cbr_s *pstMjpegeCbr =
				&p_chn_attr->st_rc_attr.st_mjpeg_cbr;

			ret =  _drv_check_framerate(
				p_chn_handle, &pstMjpegeCbr->u32_src_frame_rate,
				&pstMjpegeCbr->fr32_dst_frame_rate,
				pstMjpegeCbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_MJPEGFIXQP) {
			venc_mjpeg_fixqp_s *pstMjpegeFixQp =
				&p_chn_attr->st_rc_attr.st_mjpeg_fixqp;

			ret = _drv_check_framerate(
				p_chn_handle, &pstMjpegeFixQp->u32_src_frame_rate,
				&pstMjpegeFixQp->fr32_dst_frame_rate,
				pstMjpegeFixQp->b_vari_fps_en);
		} else {
			ret = DRV_ERR_VENC_NOT_SUPPORT;
			DRV_VENC_ERR("en_rc_mode = %d, not support\n",
					 p_chn_attr->st_rc_attr.en_rc_mode);
		}
	} else if (p_chn_attr->st_venc_attr.en_type == PT_H264) {
		if (p_chn_attr->st_rc_attr.en_rc_mode == VENC_RC_MODE_H264CBR) {
			venc_h264_cbr_s *pst_h264_cbr =
				&p_chn_attr->st_rc_attr.st_h264_cbr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h264_cbr->u32_src_frame_rate,
				&pst_h264_cbr->fr32_dst_frame_rate,
				pst_h264_cbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H264VBR) {
			venc_h264_vbr_s *pst_h264_vbr =
				&p_chn_attr->st_rc_attr.st_h264_vbr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h264_vbr->u32_src_frame_rate,
				&pst_h264_vbr->fr32_dst_frame_rate,
				pst_h264_vbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H264AVBR) {
			venc_h264_avbr_s *pst_h264_avbr =
				&p_chn_attr->st_rc_attr.st_h264_avbr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h264_avbr->u32_src_frame_rate,
				&pst_h264_avbr->fr32_dst_frame_rate,
				pst_h264_avbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H264FIXQP) {
			venc_h264_fixqp_s *pst_h264_fixqp =
				&p_chn_attr->st_rc_attr.st_h264_fixqp;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h264_fixqp->u32_src_frame_rate,
				&pst_h264_fixqp->fr32_dst_frame_rate,
				pst_h264_fixqp->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H264UBR) {
			venc_h264_ubr_s *pst_h264_ubr =
				&p_chn_attr->st_rc_attr.st_h264_ubr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h264_ubr->u32_src_frame_rate,
				&pst_h264_ubr->fr32_dst_frame_rate,
				pst_h264_ubr->b_vari_fps_en);
		} else {
			ret = DRV_ERR_VENC_NOT_SUPPORT;
			DRV_VENC_ERR("en_rc_mode = %d, not support\n",
					 p_chn_attr->st_rc_attr.en_rc_mode);
		}
	} else if (p_chn_attr->st_venc_attr.en_type == PT_H265) {
		if (p_chn_attr->st_rc_attr.en_rc_mode == VENC_RC_MODE_H265CBR) {
			VENC_H265_CBR_S *pst_h265_cbr =
				&p_chn_attr->st_rc_attr.st_h265_cbr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h265_cbr->u32_src_frame_rate,
				&pst_h265_cbr->fr32_dst_frame_rate,
				pst_h265_cbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H265VBR) {
			VENC_H265_VBR_S *pst_h265_vbr =
				&p_chn_attr->st_rc_attr.st_h265_vbr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h265_vbr->u32_src_frame_rate,
				&pst_h265_vbr->fr32_dst_frame_rate,
				pst_h265_vbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H265AVBR) {
			VENC_H265_AVBR_S *pst_h265_avbr =
				&p_chn_attr->st_rc_attr.st_h265_avbr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h265_avbr->u32_src_frame_rate,
				&pst_h265_avbr->fr32_dst_frame_rate,
				pst_h265_avbr->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H265FIXQP) {
			VENC_H265_FIXQP_S *pst_h265_fixqp =
				&p_chn_attr->st_rc_attr.st_h265_fixqp;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h265_fixqp->u32_src_frame_rate,
				&pst_h265_fixqp->fr32_dst_frame_rate,
				pst_h265_fixqp->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H265QPMAP) {
			venc_h265_qpmap_s *pst_h265_qpmap =
				&p_chn_attr->st_rc_attr.st_h265_qpmap;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h265_qpmap->u32_src_frame_rate,
				&pst_h265_qpmap->fr32_dst_frame_rate,
				pst_h265_qpmap->b_vari_fps_en);
		} else if (p_chn_attr->st_rc_attr.en_rc_mode ==
			   VENC_RC_MODE_H265UBR) {
			VENC_H265_UBR_S *pst_h265_ubr =
				&p_chn_attr->st_rc_attr.st_h265_ubr;

			ret = _drv_check_framerate(
				p_chn_handle, &pst_h265_ubr->u32_src_frame_rate,
				&pst_h265_ubr->fr32_dst_frame_rate,
				pst_h265_ubr->b_vari_fps_en);
		} else {
			ret = DRV_ERR_VENC_NOT_SUPPORT;
			DRV_VENC_ERR("en_rc_mode = %d, not support\n",
					 p_chn_attr->st_rc_attr.en_rc_mode);
		}
	}

	return ret;
}

static unsigned int _drv_venc_get_gop(const venc_rc_attr_s *p_rc_attr)
{
	switch (p_rc_attr->en_rc_mode) {
	case VENC_RC_MODE_H264CBR:
		return p_rc_attr->st_h264_cbr.u32_gop;
	case VENC_RC_MODE_H264VBR:
		return p_rc_attr->st_h264_vbr.u32_gop;
	case VENC_RC_MODE_H264AVBR:
		return p_rc_attr->st_h264_avbr.u32_gop;
	case VENC_RC_MODE_H264QVBR:
		return p_rc_attr->st_h264_qvbr.u32_gop;
	case VENC_RC_MODE_H264FIXQP:
		return p_rc_attr->st_h264_fixqp.u32_gop;
	case VENC_RC_MODE_H264QPMAP:
		return p_rc_attr->st_h264_qpmap.u32_gop;
	case VENC_RC_MODE_H264UBR:
		return p_rc_attr->st_h264_ubr.u32_gop;
	case VENC_RC_MODE_H265CBR:
		return p_rc_attr->st_h265_cbr.u32_gop;
	case VENC_RC_MODE_H265VBR:
		return p_rc_attr->st_h265_vbr.u32_gop;
	case VENC_RC_MODE_H265AVBR:
		return p_rc_attr->st_h265_avbr.u32_gop;
	case VENC_RC_MODE_H265QVBR:
		return p_rc_attr->st_h265_qvbr.u32_gop;
	case VENC_RC_MODE_H265FIXQP:
		return p_rc_attr->st_h265_fixqp.u32_gop;
	case VENC_RC_MODE_H265QPMAP:
		return p_rc_attr->st_h265_qpmap.u32_gop;
	case VENC_RC_MODE_H265UBR:
		return p_rc_attr->st_h265_ubr.u32_gop;
	default:
		return 0;
	}
}

static int _drv_check_gop_attr(venc_chn_context *p_chn_handle)
{
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_rc_attr_s *p_rc_attr = &p_chn_attr->st_rc_attr;
	venc_gop_attr_s *p_gop_attr = &p_chn_attr->st_gop_attr;
	unsigned int u32_gop = _drv_venc_get_gop(p_rc_attr);
	int ret;

	if (p_chn_attr->st_venc_attr.en_type == PT_JPEG ||
		p_chn_attr->st_venc_attr.en_type == PT_MJPEG) {
		return 0;
	}

	if (u32_gop == 0) {
		DRV_VENC_ERR("en_rc_mode = %d, not support\n", p_rc_attr->en_rc_mode);
		return DRV_ERR_VENC_RC_PARAM;
	}

	switch (p_gop_attr->en_gop_mode) {
	case VENC_GOPMODE_NORMALP:
		ret = ((p_gop_attr->st_normalp.s32_ip_qp_delta >= DRV_H26X_NORMALP_IP_QP_DELTA_MIN) &&
			(p_gop_attr->st_normalp.s32_ip_qp_delta <= DRV_H26X_NORMALP_IP_QP_DELTA_MAX)) ?
			0 : DRV_ERR_VENC_GOP_ATTR;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"s32_ip_qp_delta", p_gop_attr->st_normalp.s32_ip_qp_delta);
			return ret;
		}
		break;

	case VENC_GOPMODE_SMARTP:
		ret = ((p_gop_attr->st_smartp.u32_bg_interval >= u32_gop) &&
			(p_gop_attr->st_smartp.u32_bg_interval <= DRV_H26X_SMARTP_BG_INTERVAL_MAX)) ?
			0 : DRV_ERR_VENC_GOP_ATTR;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"u32_bg_interval", p_gop_attr->st_normalp.s32_ip_qp_delta);
			return ret;
		}
		ret = ((p_gop_attr->st_smartp.s32_bg_qp_delta >= DRV_H26X_SMARTP_BG_QP_DELTA_MIN) &&
			(p_gop_attr->st_smartp.s32_bg_qp_delta <= DRV_H26X_SMARTP_BG_QP_DELTA_MAX)) ?
			0 : DRV_ERR_VENC_GOP_ATTR;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"s32_bg_qp_delta", p_gop_attr->st_normalp.s32_ip_qp_delta);
			return ret;
		}
		ret = ((p_gop_attr->st_smartp.s32_vi_qp_delta >= DRV_H26X_SMARTP_VI_QP_DELTA_MIN) &&
			(p_gop_attr->st_smartp.s32_vi_qp_delta <= DRV_H26X_SMARTP_VI_QP_DELTA_MAX)) ?
			0 : DRV_ERR_VENC_GOP_ATTR;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"s32_vi_qp_delta", p_gop_attr->st_smartp.s32_vi_qp_delta);
			return ret;
		}
		if ((p_gop_attr->st_smartp.u32_bg_interval % u32_gop) != 0) {
			DRV_VENC_ERR(
				"u32_bg_interval %d, not a multiple of u32_gop %d\n",
				p_gop_attr->st_adv_smartp.u32_bg_interval, u32_gop);
			return DRV_ERR_VENC_GOP_ATTR;
		}
		break;

	default:
		DRV_VENC_ERR("en_gop_mode = %d, not support\n",
				 p_gop_attr->en_gop_mode);
		return DRV_ERR_VENC_GOP_ATTR;
	}

	return 0;
}

static int _drv_set_default_rcparam(venc_chn_context *p_chn_handle)
{
	int ret = 0;
	venc_chn_attr_s *p_chn_attr;
	venc_attr_s *p_venc_attr;
	venc_rc_attr_s *prcatt;
	venc_rc_param_s *prcparam;

	p_chn_attr = p_chn_handle->p_chn_attr;
	p_venc_attr = &p_chn_attr->st_venc_attr;
	prcatt = &p_chn_attr->st_rc_attr;
	prcparam = &p_chn_handle->rc_param;

	prcparam->u32_row_qp_delta = DRV_H26X_ROW_QP_DELTA_DEFAULT;
	prcparam->s32_first_frame_start_qp =
		((p_venc_attr->en_type == PT_H265) ? 63 : DEF_IQP);
	prcparam->s32_initial_delay = DRV_INITIAL_DELAY_DEFAULT;
	prcparam->u32_thrd_lv = DRV_H26X_THRDLV_DEFAULT;
	prcparam->b_bg_enhance_en = DRV_H26X_BG_ENHANCE_EN_DEFAULT;
	prcparam->s32_bg_delta_qp = DRV_H26X_BG_DELTA_QP_DEFAULT;
	osal_memcpy(prcparam->u32_thrd_i, tc_thrd_default, RC_TEXTURE_THR_SIZE*sizeof(unsigned int));
	osal_memcpy(prcparam->u32_thrd_p, tc_thrd_default, RC_TEXTURE_THR_SIZE*sizeof(unsigned int));
	if (p_venc_attr->en_type == PT_H264) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_H264CBR) {
			venc_param_h264_cbr_s *pst_param_h264_cbr =
				&prcparam->st_param_h264_cbr;

			SET_DEFAULT_RC_PARAM(pst_param_h264_cbr);
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264VBR) {
			venc_param_h264_vbr_s *pst_param_h264_vbr =
				&prcparam->st_param_h264_vbr;

			SET_DEFAULT_RC_PARAM(pst_param_h264_vbr);
			pst_param_h264_vbr->s32_change_pos =
				DRV_H26X_CHANGE_POS_DEFAULT;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264AVBR) {
			venc_param_h264_avbr_s *pst_param_h264_avbr =
				&prcparam->st_param_h264_avbr;

			SET_DEFAULT_RC_PARAM(pst_param_h264_avbr);
			pst_param_h264_avbr->s32_change_pos =
				DRV_H26X_CHANGE_POS_DEFAULT;
			pst_param_h264_avbr->s32_min_still_percent =
				DRV_H26X_MIN_STILL_PERCENT_DEFAULT;
			pst_param_h264_avbr->u32_max_still_qp =
				DRV_H26X_MAX_STILL_QP_DEFAULT;
			pst_param_h264_avbr->u32_motion_sensitivity =
				DRV_H26X_MOTION_SENSITIVITY_DEFAULT;
			pst_param_h264_avbr->s32_avbr_frm_lost_open =
				DRV_H26X_AVBR_FRM_LOST_OPEN_DEFAULT;
			pst_param_h264_avbr->s32_avbr_frm_gap =
				DRV_H26X_AVBR_FRM_GAP_DEFAULT;
			pst_param_h264_avbr->s32_avbr_pure_still_thr =
				DRV_H26X_AVBR_PURE_STILL_THR_DEFAULT;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264UBR) {
			venc_param_h264_ubr_s *pst_param_h264_ubr =
				&prcparam->st_param_h264_ubr;

			SET_DEFAULT_RC_PARAM(pst_param_h264_ubr);
		}
	} else if (p_venc_attr->en_type == PT_H265) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_H265CBR) {
			venc_param_h265_cbr_s *pst_param_h265_cbr =
				&prcparam->st_param_h265_cbr;

			SET_DEFAULT_RC_PARAM(pst_param_h265_cbr);
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265VBR) {
			venc_param_h265_vbr_s *pst_param_h265_vbr =
				&prcparam->st_param_h265_vbr;

			SET_DEFAULT_RC_PARAM(pst_param_h265_vbr);
			pst_param_h265_vbr->s32_change_pos =
				DRV_H26X_CHANGE_POS_DEFAULT;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265AVBR) {
			venc_param_h265_avbr_s *pst_param_h265_avbr =
				&prcparam->st_param_h265_avbr;

			SET_DEFAULT_RC_PARAM(pst_param_h265_avbr);
			pst_param_h265_avbr->s32_change_pos =
				DRV_H26X_CHANGE_POS_DEFAULT;
			pst_param_h265_avbr->s32_min_still_percent =
				DRV_H26X_MIN_STILL_PERCENT_DEFAULT;
			pst_param_h265_avbr->u32_max_still_qp =
				DRV_H26X_MAX_STILL_QP_DEFAULT;
			pst_param_h265_avbr->u32_motion_sensitivity =
				DRV_H26X_MOTION_SENSITIVITY_DEFAULT;
			pst_param_h265_avbr->s32_avbr_frm_lost_open =
				DRV_H26X_AVBR_FRM_LOST_OPEN_DEFAULT;
			pst_param_h265_avbr->s32_avbr_frm_gap =
				DRV_H26X_AVBR_FRM_GAP_DEFAULT;
			pst_param_h265_avbr->s32_avbr_pure_still_thr =
				DRV_H26X_AVBR_PURE_STILL_THR_DEFAULT;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265QPMAP) {
			venc_param_h265_cbr_s *pst_param_h265_cbr =
				&prcparam->st_param_h265_cbr;

			// When using QP Map, we use CBR as basic setting
			SET_DEFAULT_RC_PARAM(pst_param_h265_cbr);
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265UBR) {
			venc_param_h265_ubr_s *pst_param_h265_ubr =
				&prcparam->st_param_h265_ubr;

			SET_DEFAULT_RC_PARAM(pst_param_h265_ubr);
		}
	} else if (p_venc_attr->en_type == PT_MJPEG){
		if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGCBR) {
			venc_param_mjpeg_cbr_s *pst_param_mjpg_cbr =
				&prcparam->st_param_mjpeg_cbr;

			pst_param_mjpg_cbr->u32_max_qfactor = Q_TABLE_MAX;
			pst_param_mjpg_cbr->u32_min_qfactor = Q_TABLE_MIN;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGVBR) {
			venc_param_mjpeg_vbr_s *pst_param_mjpg_vbr =
				&prcparam->st_param_mjpeg_vbr;

			pst_param_mjpg_vbr->u32_min_qfactor = Q_TABLE_MAX;
			pst_param_mjpg_vbr->u32_max_qfactor = Q_TABLE_MIN;
			pst_param_mjpg_vbr->s32_change_pos = 90;
		}
	}

	return ret;
}

static void _drv_init_vfps(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_vfps *p_vfps = &p_chn_vars->vfps;

	osal_memset(p_vfps, 0, sizeof(venc_vfps));
	p_vfps->u64_stat_time = DRV_DEF_VFPFS_STAT_TIME * 1000 * 1000;
}


static int _drv_set_chn_default(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_attr_s *p_venc_attr = &p_chn_attr->st_venc_attr;
	venc_jpeg_param_s *pvjp = &p_chn_vars->st_jpeg_param;
	venc_cu_prediction_s *pcup = &p_chn_vars->cu_prediction;
	venc_superframe_cfg_s *pcsf = &p_chn_vars->st_super_frm_param;
	venc_frame_param_s *pfp = &p_chn_vars->frame_param;
	int ret = 0;

	if (p_venc_attr->en_type == PT_H264) {
		p_chn_handle->h264_vui.stVuiAspectRatio.aspect_ratio_idc =
			DRV_H26X_ASPECT_RATIO_IDC_DEFAULT;
		p_chn_handle->h264_vui.stVuiAspectRatio.sar_width =
			DRV_H26X_SAR_WIDTH_DEFAULT;
		p_chn_handle->h264_vui.stVuiAspectRatio.sar_height =
			DRV_H26X_SAR_HEIGHT_DEFAULT;
		p_chn_handle->h264_vui.stVuiTimeInfo.num_units_in_tick =
			DRV_H26X_NUM_UNITS_IN_TICK_DEFAULT;
		p_chn_handle->h264_vui.stVuiTimeInfo.time_scale =
			DRV_H26X_TIME_SCALE_DEFAULT;
		p_chn_handle->h264_vui.stVuiVideoSignal.video_format =
			DRV_H26X_VIDEO_FORMAT_DEFAULT;
		p_chn_handle->h264_vui.stVuiVideoSignal.colour_primaries =
			DRV_H26X_COLOUR_PRIMARIES_DEFAULT;
		p_chn_handle->h264_vui.stVuiVideoSignal.transfer_characteristics =
			DRV_H26X_TRANSFER_CHARACTERISTICS_DEFAULT;
		p_chn_handle->h264_vui.stVuiVideoSignal.matrix_coefficients =
			DRV_H26X_MATRIX_COEFFICIENTS_DEFAULT;
	} else if (p_venc_attr->en_type == PT_H265) {
		p_chn_handle->h265_vui.stVuiAspectRatio.aspect_ratio_idc =
			DRV_H26X_ASPECT_RATIO_IDC_DEFAULT;
		p_chn_handle->h265_vui.stVuiAspectRatio.sar_width =
			DRV_H26X_SAR_WIDTH_DEFAULT;
		p_chn_handle->h265_vui.stVuiAspectRatio.sar_height =
			DRV_H26X_SAR_HEIGHT_DEFAULT;
		p_chn_handle->h265_vui.stVuiTimeInfo.num_units_in_tick =
			DRV_H26X_NUM_UNITS_IN_TICK_DEFAULT;
		p_chn_handle->h265_vui.stVuiTimeInfo.time_scale =
			DRV_H26X_TIME_SCALE_DEFAULT;
		p_chn_handle->h265_vui.stVuiTimeInfo.num_ticks_poc_diff_one_minus1 =
			DRV_H265_NUM_TICKS_POC_DIFF_ONE_MINUS1_DEFAULT;
		p_chn_handle->h265_vui.stVuiVideoSignal.video_format =
			DRV_H26X_VIDEO_FORMAT_DEFAULT;
		p_chn_handle->h265_vui.stVuiVideoSignal.colour_primaries =
			DRV_H26X_COLOUR_PRIMARIES_DEFAULT;
		p_chn_handle->h265_vui.stVuiVideoSignal.transfer_characteristics =
			DRV_H26X_TRANSFER_CHARACTERISTICS_DEFAULT;
		p_chn_handle->h265_vui.stVuiVideoSignal.matrix_coefficients =
			DRV_H26X_MATRIX_COEFFICIENTS_DEFAULT;
	}
	p_chn_handle->svc_param.complex_scene_low_th = SENCE_SIMPLE_TH;
	p_chn_handle->svc_param.complex_scene_hight_th = SENCE_CPLX_TH;
	p_chn_handle->svc_param.middle_min_percent = SENCE_MIDDLE_MIN_PERCENT;
	p_chn_handle->svc_param.complex_min_percent = SENCE_CPLX_MIN_PERCENT;

	if (p_venc_attr->en_type == PT_H264) {
		if (p_venc_attr->u32_profile == H264E_PROFILE_BASELINE) {
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_i =
				H264E_ENTROPY_CAVLC;
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_p =
				H264E_ENTROPY_CAVLC;
		} else {
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_i =
				H264E_ENTROPY_CABAC;
			p_chn_handle->h264_entropy.u32_entropy_enc_mode_p =
				H264E_ENTROPY_CABAC;
		}
	}

	pvjp->u32_qfactor = Q_TABLE_DEFAULT;
	pcup->u32_intra_cost = DRV_H26X_INTRACOST_DEFAULT;
	pcsf->super_frm_mode_en = DRV_H26X_SUPER_FRM_MODE_DEFAULT;
	pcsf->u32_super_ifrm_bits_thr = DRV_H26X_SUPER_I_BITS_THR_DEFAULT;
	pcsf->u32_super_pfrm_bits_thr = DRV_H26X_SUPER_P_BITS_THR_DEFAULT;
	pfp->u32_frame_qp = DRV_H26X_FRAME_QP_DEFAULT;
	pfp->u32_frame_bits = DRV_H26X_FRAME_BITS_DEFAULT;

	ret = _drv_set_default_rcparam(p_chn_handle);
	if (ret < 0) {
		DRV_VENC_ERR("drv_set_default_rcparam\n");
		return ret;
	}

	p_chn_vars->vbpool.h_pic_info_vb_pool = VB_INVALID_POOLID;
#ifdef BIND_MODE
	base_mod_jobs_init(&venc_vb_ctx[p_chn_handle->ve_chn].vb_jobs,
		VENC_BIND_WAITQ_DEPTH, 1, 0);
#endif
	_drv_init_vfps(p_chn_handle);

	return ret;
}

static int _drv_set_rcparam_to_drv(venc_chn_context *p_chn_handle)
{
	int ret = 0;
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	venc_rc_param_s *prcparam = &p_chn_handle->rc_param;
	venc_attr_s *p_venc_attr = &p_chn_attr->st_venc_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;

	if (p_enc_ctx->base.ioctl) {
		struct rc_param_s rcp, *prcp = &rcp;

		prcp->u32_row_qp_delta = prcparam->u32_row_qp_delta;
		prcp->first_frm_start_qp = prcparam->s32_first_frame_start_qp;
		prcp->u32_thrd_lv = prcparam->u32_thrd_lv;
		prcp->s32_initial_delay = prcparam->s32_initial_delay;
		prcp->s32_change_pos = 0;

		osal_memcpy(prcp->tc_thrd_i, prcparam->u32_thrd_i,
			RC_TEXTURE_THR_SIZE * sizeof(unsigned int));
		osal_memcpy(prcp->tc_thrd_p, prcparam->u32_thrd_p,
			RC_TEXTURE_THR_SIZE * sizeof(unsigned int));

		if (p_venc_attr->en_type == PT_H264) {
			if (prcatt->en_rc_mode == VENC_RC_MODE_H264CBR) {
				venc_param_h264_cbr_s *pst_param_h264_cbr =
					&prcparam->st_param_h264_cbr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h264_cbr);
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264VBR) {
				venc_param_h264_vbr_s *pst_param_h264_vbr =
					&prcparam->st_param_h264_vbr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h264_vbr);
				prcp->s32_change_pos =
					pst_param_h264_vbr->s32_change_pos;
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264AVBR) {
				venc_param_h264_avbr_s *pst_param_h264_avbr =
					&prcparam->st_param_h264_avbr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h264_avbr);
				prcp->s32_change_pos =
					pst_param_h264_avbr->s32_change_pos;
				prcp->s32_min_still_percent =
					pst_param_h264_avbr->s32_min_still_percent;
				prcp->u32_max_still_qp =
					pst_param_h264_avbr->u32_max_still_qp;
				prcp->u32_motion_sensitivity =
					pst_param_h264_avbr->u32_motion_sensitivity;
				prcp->s32_avbr_frm_lost_open =
					pst_param_h264_avbr->s32_avbr_frm_lost_open;
				prcp->s32_avbr_frm_gap =
					pst_param_h264_avbr->s32_avbr_frm_gap;
				prcp->s32_avbr_pure_still_thr =
					pst_param_h264_avbr->s32_avbr_pure_still_thr;

			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264UBR) {
				venc_param_h264_ubr_s *pst_param_h264_ubr =
					&prcparam->st_param_h264_ubr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h264_ubr);
			}
		} else if (p_venc_attr->en_type == PT_H265) {
			if (prcatt->en_rc_mode == VENC_RC_MODE_H265CBR) {
				venc_param_h265_cbr_s *pst_param_h265_cbr =
					&prcparam->st_param_h265_cbr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h265_cbr);
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265VBR) {
				venc_param_h265_vbr_s *pst_param_h265_vbr =
					&prcparam->st_param_h265_vbr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h265_vbr);
				prcp->s32_change_pos =
					pst_param_h265_vbr->s32_change_pos;
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265AVBR) {
				venc_param_h265_avbr_s *pst_param_h265_avbr =
					&prcparam->st_param_h265_avbr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h265_avbr);
				prcp->s32_change_pos =
					pst_param_h265_avbr->s32_change_pos;
				prcp->s32_min_still_percent =
					pst_param_h265_avbr->s32_min_still_percent;
				prcp->u32_max_still_qp =
					pst_param_h265_avbr->u32_max_still_qp;
				prcp->u32_motion_sensitivity =
					pst_param_h265_avbr->u32_motion_sensitivity;
				prcp->s32_avbr_frm_lost_open =
					pst_param_h265_avbr->s32_avbr_frm_lost_open;
				prcp->s32_avbr_frm_gap =
					pst_param_h265_avbr->s32_avbr_frm_gap;
				prcp->s32_avbr_pure_still_thr =
					pst_param_h265_avbr->s32_avbr_pure_still_thr;
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265QPMAP) {
				venc_param_h265_cbr_s *pst_param_h265_cbr =
					&prcparam->st_param_h265_cbr;

				// When using QP Map, we use CBR as basic setting
				SET_COMMON_RC_PARAM(prcp, pst_param_h265_cbr);
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265UBR) {
				venc_param_h265_ubr_s *pst_param_h265_ubr =
					&prcparam->st_param_h265_ubr;

				SET_COMMON_RC_PARAM(prcp, pst_param_h265_ubr);
			}
		} else if (p_venc_attr->en_type == PT_MJPEG) {
			if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGCBR) {
				venc_param_mjpeg_cbr_s *pst_param_mjpeg_cbr =
					&prcparam->st_param_mjpeg_cbr;
				prcp->s32_change_pos = 100;
				prcp->u32_max_qfactor = pst_param_mjpeg_cbr->u32_max_qfactor;
				prcp->u32_min_qfactor = pst_param_mjpeg_cbr->u32_min_qfactor;
			} else if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGVBR) {
				venc_param_mjpeg_vbr_s *pst_param_mjpeg_vbr =
					&prcparam->st_param_mjpeg_vbr;
				prcp->s32_change_pos = pst_param_mjpeg_vbr->s32_change_pos;
				prcp->u32_max_qfactor = pst_param_mjpeg_vbr->u32_max_qfactor;
				prcp->u32_min_qfactor = pst_param_mjpeg_vbr->u32_min_qfactor;
			}
		}

		if(p_venc_attr->en_type == PT_MJPEG)
			ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_JPEG_OP_SET_RC_PARAM,
						 (void *)prcp);
		else
			ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_RC_PARAM,
						 (void *)prcp);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_SET_RC_PARAM, %d\n", ret);
			return ret;
		}
	} else {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	return ret;
}

static int _drv_h26x_trans_chn_attr(venc_chn_attr_s *p_inchn_attr,
				 struct vid_chn_attr_s *p_out_attr)
{
	int ret = -1;
	venc_rc_attr_s *pst_rc_attr = NULL;

	if ((p_inchn_attr == NULL) || (p_out_attr == NULL))
		return ret;

	pst_rc_attr = &p_inchn_attr->st_rc_attr;

	if (p_inchn_attr->st_venc_attr.en_type == PT_H264) {
		if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H264CBR) {
			p_out_attr->u32_bit_rate = pst_rc_attr->st_h264_cbr.u32_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h264_cbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h264_cbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H264VBR) {
			p_out_attr->u32_bit_rate =
				pst_rc_attr->st_h264_vbr.u32_max_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h264_vbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h264_vbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H264AVBR) {
			p_out_attr->u32_bit_rate =
				pst_rc_attr->st_h264_avbr.u32_max_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h264_avbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h264_avbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H264FIXQP) {
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h264_fixqp.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h264_fixqp.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H264UBR) {
			p_out_attr->u32_bit_rate = pst_rc_attr->st_h264_ubr.u32_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h264_ubr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h264_ubr.fr32_dst_frame_rate;
			ret = 0;
		}
	} else if (p_inchn_attr->st_venc_attr.en_type == PT_H265) {
		if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H265CBR) {
			p_out_attr->u32_bit_rate = pst_rc_attr->st_h265_cbr.u32_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h265_cbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h265_cbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H265VBR) {
			p_out_attr->u32_bit_rate =
				pst_rc_attr->st_h265_vbr.u32_max_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h265_vbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h265_vbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H265AVBR) {
			p_out_attr->u32_bit_rate =
				pst_rc_attr->st_h265_avbr.u32_max_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h265_avbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h265_avbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H265FIXQP) {
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h265_fixqp.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h265_fixqp.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_H265UBR) {
			p_out_attr->u32_bit_rate = pst_rc_attr->st_h265_ubr.u32_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_h265_ubr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_h265_ubr.fr32_dst_frame_rate;
			ret = 0;
		}
	}

	return ret;
}

static int _drv_jpg_trans_chn_attr(venc_chn_attr_s *p_inchn_attr,
				jpeg_chn_attr *p_out_attr)
{
	int ret = -1;
	venc_rc_attr_s *pst_rc_attr = NULL;
	venc_attr_s *pst_venc_attr = NULL;

	if ((p_inchn_attr == NULL) || (p_out_attr == NULL))
		return ret;

	pst_rc_attr = &(p_inchn_attr->st_rc_attr);
	pst_venc_attr = &(p_inchn_attr->st_venc_attr);

	if (p_inchn_attr->st_venc_attr.en_type == PT_MJPEG) {
		p_out_attr->pic_width = pst_venc_attr->u32_pic_width;
		p_out_attr->pic_height = pst_venc_attr->u32_pic_height;
		if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_MJPEGCBR) {
			p_out_attr->u32_bit_rate = pst_rc_attr->st_mjpeg_cbr.u32_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_mjpeg_cbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_mjpeg_cbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_MJPEGVBR) {
			p_out_attr->u32_bit_rate =
				pst_rc_attr->st_mjpeg_vbr.u32_max_bit_rate;
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_mjpeg_vbr.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_mjpeg_vbr.fr32_dst_frame_rate;
			ret = 0;
		} else if (pst_rc_attr->en_rc_mode == VENC_RC_MODE_MJPEGFIXQP) {
			p_out_attr->u32_src_frame_rate =
				pst_rc_attr->st_mjpeg_fixqp.u32_src_frame_rate;
			p_out_attr->fr32_dst_frame_rate =
				pst_rc_attr->st_mjpeg_fixqp.fr32_dst_frame_rate;
			ret = 0;
		}
	} else if (p_inchn_attr->st_venc_attr.en_type == PT_JPEG) {
		p_out_attr->pic_width = pst_venc_attr->u32_pic_width;
		p_out_attr->pic_height = pst_venc_attr->u32_pic_height;
		ret = 0;
	}

	return ret;
}

static int
_drv_venc_check_jpege_format(const venc_mod_jpege_s *p_jpegemod_param)
{
	int i;
	unsigned int marker_cnt[JPEGE_MARKER_BUTT];
	const jpege_marker_type_e *p = p_jpegemod_param->jpeg_aarker_order;

	switch (p_jpegemod_param->en_jpege_format) {
	case JPEGE_FORMAT_DEFAULT:
	case JPEGE_FORMAT_TYPE_1:
		return 0;
	case JPEGE_FORMAT_CUSTOM:
		// proceed to check marker order validity
		break;
	default:
		DRV_VENC_ERR("Unknown JPEG format %d\n",
				 p_jpegemod_param->en_jpege_format);
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}

	osal_memset(marker_cnt, 0, sizeof(marker_cnt));

	if (p[0] != JPEGE_MARKER_SOI) {
		DRV_VENC_ERR("The first jpeg marker must be SOI\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}

	for (i = 0; i < JPEG_MARKER_ORDER_CNT; i++) {
		int type = p[i];

		if (type >= JPEGE_MARKER_SOI && type < JPEGE_MARKER_BUTT)
			marker_cnt[type] += 1;
		else
			break;
	}

	if (marker_cnt[JPEGE_MARKER_SOI] == 0) {
		DRV_VENC_ERR("There must be one SOI\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}
	if (marker_cnt[JPEGE_MARKER_SOF0] == 0) {
		DRV_VENC_ERR("There must be one SOF0\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}
	if (marker_cnt[JPEGE_MARKER_DQT] == 0 &&
		marker_cnt[JPEGE_MARKER_DQT_MERGE] == 0) {
		DRV_VENC_ERR("There must be one DQT or DQT_MERGE\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}
	if (marker_cnt[JPEGE_MARKER_DQT] > 0 &&
		marker_cnt[JPEGE_MARKER_DQT_MERGE] > 0) {
		DRV_VENC_ERR("DQT and DQT_MERGE are mutually exclusive\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}
	if (marker_cnt[JPEGE_MARKER_DHT] > 0 &&
		marker_cnt[JPEGE_MARKER_DHT_MERGE] > 0) {
		DRV_VENC_ERR("DHT and DHT_MERGE are mutually exclusive\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}
	if (marker_cnt[JPEGE_MARKER_DRI] > 0 &&
		marker_cnt[JPEGE_MARKER_DRI_OPT] > 0) {
		DRV_VENC_ERR("DRI and DRI_OPT are mutually exclusive\n");
		return DRV_ERR_VENC_JPEG_MARKER_ORDER;
	}

	for (i = JPEGE_MARKER_SOI; i < JPEGE_MARKER_BUTT; i++) {
		if (marker_cnt[i] > 1) {
			DRV_VENC_ERR("Repeating marker type %d present\n", i);
			return DRV_ERR_VENC_JPEG_MARKER_ORDER;
		}
	}

	return 0;
}

static void _drv_venc_config_jpege_format(venc_mod_jpege_s *p_jpegemod_param)
{
	switch (p_jpegemod_param->en_jpege_format) {
	case JPEGE_FORMAT_DEFAULT:
		p_jpegemod_param->jpeg_aarker_order[0] = JPEGE_MARKER_SOI;
		p_jpegemod_param->jpeg_aarker_order[1] = JPEGE_MARKER_FRAME_INDEX;
		p_jpegemod_param->jpeg_aarker_order[2] = JPEGE_MARKER_USER_DATA;
		p_jpegemod_param->jpeg_aarker_order[3] = JPEGE_MARKER_DRI_OPT;
		p_jpegemod_param->jpeg_aarker_order[4] = JPEGE_MARKER_DQT;
		p_jpegemod_param->jpeg_aarker_order[5] = JPEGE_MARKER_DHT;
		p_jpegemod_param->jpeg_aarker_order[6] = JPEGE_MARKER_SOF0;
		p_jpegemod_param->jpeg_aarker_order[7] = JPEGE_MARKER_BUTT;
		return;
	case JPEGE_FORMAT_TYPE_1:
		p_jpegemod_param->jpeg_aarker_order[0] = JPEGE_MARKER_SOI;
		p_jpegemod_param->jpeg_aarker_order[1] = JPEGE_MARKER_JFIF;
		p_jpegemod_param->jpeg_aarker_order[2] = JPEGE_MARKER_DQT_MERGE;
		p_jpegemod_param->jpeg_aarker_order[3] = JPEGE_MARKER_SOF0;
		p_jpegemod_param->jpeg_aarker_order[4] = JPEGE_MARKER_DHT_MERGE;
		p_jpegemod_param->jpeg_aarker_order[5] = JPEGE_MARKER_DRI;
		p_jpegemod_param->jpeg_aarker_order[6] = JPEGE_MARKER_BUTT;
		return;
	default:
		return;
	}
}

static void _drv_set_fps(venc_chn_context *p_chn_handle, int curr_fps)
{
	DRV_FR32 fr32_dst_frame_rate = curr_fps & 0xFFFF;
	venc_chn_attr_s *p_chn_attr;
	venc_rc_attr_s *prcatt;

	p_chn_attr = p_chn_handle->p_chn_attr;
	prcatt = &p_chn_attr->st_rc_attr;

	if (p_chn_attr->st_venc_attr.en_type == PT_H264) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_H264CBR)
			prcatt->st_h264_cbr.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H264VBR)
			prcatt->st_h264_vbr.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H264AVBR)
			prcatt->st_h264_avbr.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H264FIXQP)
			prcatt->st_h264_fixqp.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H264UBR)
			prcatt->st_h264_ubr.fr32_dst_frame_rate = fr32_dst_frame_rate;
	} else if (p_chn_attr->st_venc_attr.en_type == PT_H265) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_H265CBR)
			prcatt->st_h265_cbr.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H265VBR)
			prcatt->st_h265_vbr.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H265AVBR)
			prcatt->st_h265_avbr.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H265FIXQP)
			prcatt->st_h265_fixqp.fr32_dst_frame_rate = fr32_dst_frame_rate;
		else if (prcatt->en_rc_mode == VENC_RC_MODE_H265UBR)
			prcatt->st_h265_ubr.fr32_dst_frame_rate = fr32_dst_frame_rate;
	}
}

static int _drv_check_fps(venc_chn_context *p_chn_handle,
			   const video_frame_info_s *pst_frame)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_vfps *p_vfps = &p_chn_vars->vfps;
	const video_frame_s *pst_vframe = &pst_frame->video_frame;
	int ret = 0;
	int next_fps;

	if (p_vfps->u64_prev_sec == 0) {
		p_vfps->u64_prev_sec = pst_vframe->pts;
	} else {
		if (pst_vframe->pts - p_vfps->u64_prev_sec >=
			p_vfps->u64_stat_time) {
			next_fps = p_vfps->num_frms_in_one_sec /
				  DRV_DEF_VFPFS_STAT_TIME;

			_drv_set_fps(p_chn_handle, next_fps);

			p_vfps->u64_prev_sec = pst_vframe->pts;
			p_vfps->num_frms_in_one_sec = 0;

			ret = DRV_ERR_VENC_STAT_VFPS_CHANGE;
		}
	}
	p_vfps->num_frms_in_one_sec++;

	return ret;
}


static int _drv_set_chn_attr(venc_chn_context *p_chn_handle)
{
	struct vid_chn_attr_s vidchn_attr = { 0 };
	jpeg_chn_attr jpg_chnAttr = { 0 };
	int ret = 0;
	venc_chn_attr_s *p_chn_attr;
	venc_attr_s *p_venc_attr;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;

	p_chn_attr = p_chn_handle->p_chn_attr;
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_venc_attr = &p_chn_attr->st_venc_attr;
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	if (p_venc_attr->en_type == PT_H265 || p_venc_attr->en_type == PT_H264) {
		ret = _drv_h26x_trans_chn_attr(p_chn_handle->p_chn_attr,
						  &vidchn_attr);
		if (ret != 0) {
			DRV_VENC_ERR("h26x trans_chn_attr fail, %d\n", ret);
			goto CHECK_RC_ATTR_RET;
		}

		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_CHN_ATTR,
						 (void *)&vidchn_attr);
	} else if (p_venc_attr->en_type == PT_MJPEG ||
		   p_venc_attr->en_type == PT_JPEG) {
		ret = _drv_jpg_trans_chn_attr(p_chn_handle->p_chn_attr,
						 &jpg_chnAttr);
		if (ret != 0) {
			DRV_VENC_ERR("mjpeg trans_chn_attr fail, %d\n", ret);
			goto CHECK_RC_ATTR_RET;
		}

		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_JPEG_OP_SET_CHN_ATTR,
						 (void *)&jpg_chnAttr);
	}

	if (ret != 0) {
		DRV_VENC_ERR(
			"DRV_H26X_OP_SET_CHN_ATTR or DRV_JPEG_OP_SET_CHN_ATTR, %d\n",
			ret);
		goto CHECK_RC_ATTR_RET;
	}

	ret = _drv_check_rcmode_attr(p_chn_handle); // RC side framerate control

CHECK_RC_ATTR_RET:
	p_chn_vars->b_attr_change = 0;
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0) {
		DRV_VENC_ERR("drv_check_rcmode_attr fail, %d\n", ret);
		return ret;
	}

	ret = _drv_check_gop_attr(p_chn_handle);
	if (ret != 0) {
		DRV_VENC_ERR("drv_check_gop_attr fail, %d\n", ret);
		return ret;
	}

	return ret;
}

static int _drv_check_frc(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_frc *pvf = &p_chn_vars->frc;
	int ifEncode = 1;

	if (pvf->b_frc_enable) {
		if (pvf->src_ts < pvf->dst_ts)
			ifEncode = 0;
	}

	return ifEncode;
}

static int _drv_update_frc_dst(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_frc *pvf = &p_chn_vars->frc;

	if (pvf->b_frc_enable) {
		if (pvf->src_ts >= pvf->dst_ts)
			pvf->dst_ts += pvf->dst_frame_dur;
	}

	return pvf->b_frc_enable;
}

static int _drv_update_frc_src(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_frc *pvf = &p_chn_vars->frc;

	if (pvf->b_frc_enable)
		pvf->src_ts += pvf->src_frame_dur;

	return pvf->b_frc_enable;
}

static void _drv_check_frc_overflow(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_frc *pvf = &p_chn_vars->frc;

	if (pvf->src_ts >= FRC_TIME_OVERFLOW_OFFSET &&
		pvf->dst_ts >= FRC_TIME_OVERFLOW_OFFSET) {
		pvf->src_ts -= FRC_TIME_OVERFLOW_OFFSET;
		pvf->dst_ts -= FRC_TIME_OVERFLOW_OFFSET;
	}
}


static inline int _drv_check_vui_aspectratio(
	const venc_vui_aspect_ratio_s *pst_vui_aspect_ratio, int s32_err) {
	int ret = 0;

	ret = (pst_vui_aspect_ratio->aspect_ratio_info_present_flag <= 1) ? 0 : s32_err;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"aspect_ratio_info_present_flag",
			pst_vui_aspect_ratio->aspect_ratio_info_present_flag);
		return ret;
	}

	if (pst_vui_aspect_ratio->aspect_ratio_info_present_flag) {
		ret = (pst_vui_aspect_ratio->sar_width >= DRV_H26X_SAR_WIDTH_MIN) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n", "sar_width", pst_vui_aspect_ratio->sar_width);
			return ret;
		}

		ret = (pst_vui_aspect_ratio->sar_height >= DRV_H26X_SAR_HEIGHT_MIN) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n", "sar_height",
				pst_vui_aspect_ratio->sar_height);
			return ret;
		}
	}

	ret = (pst_vui_aspect_ratio->overscan_info_present_flag <= 1) ? 0 : s32_err;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"overscan_info_present_flag",
			pst_vui_aspect_ratio->overscan_info_present_flag);
		return ret;
	}

	if (pst_vui_aspect_ratio->overscan_info_present_flag) {
		ret = (pst_vui_aspect_ratio->overscan_appropriate_flag <= 1) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"overscan_appropriate_flag",
				pst_vui_aspect_ratio->overscan_appropriate_flag);
			return ret;
		}
	}

	return ret;
}

static inline int _drv_check_vui_h264_timinginfo(
	const venc_vui_h264_time_info_s *pst_vui_h264_timing_info, int s32_err) {
	int ret = 0;

	DRV_VENC_DBG(
		"timing_info_present_flag %u, fixed_frame_rate_flag %u\n",
		pst_vui_h264_timing_info->timing_info_present_flag,
		pst_vui_h264_timing_info->fixed_frame_rate_flag);
	DRV_VENC_DBG("num_units_in_tick %u, time_scale %u\n",
		pst_vui_h264_timing_info->num_units_in_tick,
		pst_vui_h264_timing_info->time_scale);

	if (pst_vui_h264_timing_info->timing_info_present_flag) {
		ret = (pst_vui_h264_timing_info->fixed_frame_rate_flag <= 1) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"fixed_frame_rate_flag",
				pst_vui_h264_timing_info->fixed_frame_rate_flag);
			return ret;
		}

		ret = ((pst_vui_h264_timing_info->num_units_in_tick >=
			DRV_H26X_NUM_UNITS_IN_TICK_MIN) &&
			(pst_vui_h264_timing_info->num_units_in_tick <=
			DRV_H26X_NUM_UNITS_IN_TICK_MAX)) ?
			0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n", "num_units_in_tick",
				pst_vui_h264_timing_info->num_units_in_tick);
			return ret;
		}

		ret = ((pst_vui_h264_timing_info->time_scale >= DRV_H26X_TIME_SCALE_MIN) &&
			(pst_vui_h264_timing_info->time_scale <= DRV_H26X_TIME_SCALE_MAX)) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n", "time_scale",
				pst_vui_h264_timing_info->time_scale);
			return ret;
		}
	}

	return ret;
}

static inline int _drv_check_vui_h265_timinginfo(
	const venc_vui_h265_time_info_s *pst_vui_h265_timing_info, int s32_err) {
	int ret = 0;

	DRV_VENC_DBG(
		"timing_info_present_flag %u, num_units_in_tick %u, time_scale %u\n",
		pst_vui_h265_timing_info->timing_info_present_flag,
		pst_vui_h265_timing_info->num_units_in_tick,
		pst_vui_h265_timing_info->time_scale);
	DRV_VENC_DBG("num_ticks_poc_diff_one_minus1 %u\n",
			 pst_vui_h265_timing_info->num_ticks_poc_diff_one_minus1);

	ret = (pst_vui_h265_timing_info->timing_info_present_flag <= 1) ? 0 : s32_err;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"timing_info_present_flag",
			pst_vui_h265_timing_info->timing_info_present_flag);
		return ret;
	}

	if (pst_vui_h265_timing_info->timing_info_present_flag) {
		ret = ((pst_vui_h265_timing_info->num_units_in_tick
			>= DRV_H26X_NUM_UNITS_IN_TICK_MIN) &&
			(pst_vui_h265_timing_info->num_units_in_tick
			<= DRV_H26X_NUM_UNITS_IN_TICK_MAX)) ?
			0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n", "num_units_in_tick",
				pst_vui_h265_timing_info->num_units_in_tick);
			return ret;
		}

		ret = ((pst_vui_h265_timing_info->time_scale >= DRV_H26X_TIME_SCALE_MIN) &&
			(pst_vui_h265_timing_info->time_scale <= DRV_H26X_TIME_SCALE_MAX)) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n", "time_scale",
				pst_vui_h265_timing_info->time_scale);
			return ret;
		}

		ret = (pst_vui_h265_timing_info->num_ticks_poc_diff_one_minus1
			<= DRV_H265_NUM_TICKS_POC_DIFF_ONE_MINUS1_MAX) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"num_ticks_poc_diff_one_minus1",
				pst_vui_h265_timing_info->num_ticks_poc_diff_one_minus1);
			return ret;
		}
	}

	return ret;
}

static inline int _drv_check_vui_videosignal(
	const venc_vui_video_signal_s *pst_vui_video_signal,
	unsigned char u8_video_format_max, int s32_err) {
	int ret = 0;

	DRV_VENC_DBG(
		"video_signal_type_present_flag %u, video_format %d, video_full_range_flag %u\n",
		pst_vui_video_signal->video_signal_type_present_flag,
		pst_vui_video_signal->video_format,
		pst_vui_video_signal->video_full_range_flag);
	DRV_VENC_DBG(
		"colour_description_present_flag %u, colour_primaries %u\n",
		pst_vui_video_signal->colour_description_present_flag,
		pst_vui_video_signal->colour_primaries);
	DRV_VENC_DBG(
		"transfer_characteristics %u, matrix_coefficients %u\n",
		pst_vui_video_signal->transfer_characteristics,
		pst_vui_video_signal->matrix_coefficients);

	ret = (pst_vui_video_signal->video_signal_type_present_flag <= 1) ? 0 : s32_err;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"video_signal_type_present_flag",
			pst_vui_video_signal->video_signal_type_present_flag);
		return ret;
	}

	if (pst_vui_video_signal->video_signal_type_present_flag) {
		ret = (pst_vui_video_signal->video_format <= u8_video_format_max) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"video_format", pst_vui_video_signal->video_format);
			return ret;
		}

		ret = (pst_vui_video_signal->video_full_range_flag <= 1) ? 0 : s32_err;
		if (ret != 0) {
			DRV_VENC_ERR("error, %s = %d\n",
				"video_full_range_flag", pst_vui_video_signal->video_full_range_flag);
			return ret;
		}

		if (pst_vui_video_signal->colour_description_present_flag) {
			ret = (pst_vui_video_signal->colour_description_present_flag <= 1) ?
					0 : s32_err;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"colour_description_present_flag",
					pst_vui_video_signal->colour_description_present_flag);
				return ret;
			}
		}
	}

	return ret;
}

static inline int _drv_check_bitstream_restrict(
	const venc_vui_bitstream_restric_s *pstBitstreamRestrict, int s32_err) {
	int ret = 0;

	ret = (pstBitstreamRestrict->bitstream_restriction_flag <= 1) ? 0 : s32_err;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"bitstream_restriction_flag",
			pstBitstreamRestrict->bitstream_restriction_flag);
		return ret;
	}

	return ret;
}

static int _drv_check_h264_vui_param(const venc_h264_vui_s *pst_h264_vui)
{
	int ret = 0;

	ret = _drv_check_vui_aspectratio(&pst_h264_vui->stVuiAspectRatio,
				   DRV_ERR_VENC_H264_VUI);
	if (ret != 0)
		return ret;
	ret = _drv_check_vui_h264_timinginfo(&pst_h264_vui->stVuiTimeInfo,
				   DRV_ERR_VENC_H264_VUI);
	if (ret != 0)
		return ret;
	ret = _drv_check_vui_videosignal(&pst_h264_vui->stVuiVideoSignal,
				   DRV_H264_VIDEO_FORMAT_MAX,
				   DRV_ERR_VENC_H264_VUI);
	if (ret != 0)
		return ret;
	ret = _drv_check_bitstream_restrict(&pst_h264_vui->stVuiBitstreamRestric,
					DRV_ERR_VENC_H264_VUI);
	if (ret != 0)
		return ret;
	return ret;
}

static int _drv_check_h265_vui_param(const venc_h265_vui_s *pst_h265_vui)
{
	int ret = 0;

	ret = _drv_check_vui_aspectratio(&pst_h265_vui->stVuiAspectRatio,
				   DRV_ERR_VENC_H265_VUI);
	if (ret != 0)
		return ret;

	ret = _drv_check_vui_h265_timinginfo(&pst_h265_vui->stVuiTimeInfo,
				   DRV_ERR_VENC_H265_VUI);
	if (ret != 0)
		return ret;

	ret = _drv_check_vui_videosignal(&pst_h265_vui->stVuiVideoSignal,
				   DRV_H265_VIDEO_FORMAT_MAX,
				   DRV_ERR_VENC_H265_VUI);
	if (ret != 0)
		return ret;
	ret = _drv_check_bitstream_restrict(&pst_h265_vui->stVuiBitstreamRestric,
					DRV_ERR_VENC_H265_VUI);
	if (ret != 0)
		return ret;
	return ret;
}

static int _drv_set_h264_vui(venc_chn_context *p_chn_handle,
				  venc_h264_vui_s *pst_h264_vui)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_h264_vui_s), sizeof(struct h264_vui_s)))
		return -1;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H264_VUI,
				  (void *)(pst_h264_vui));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set h264 vui %d", ret);

	return ret;
}

static int _drv_set_h265_vui(venc_chn_context *p_chn_handle,
				  venc_h265_vui_s *pst_h265_vui)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_h265_vui_s), sizeof(struct h265_vui_s)))
		return -1;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H265_VUI,
				  (void *)(pst_h265_vui));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set h265 vui %d", ret);

	return ret;
}

#ifdef USE_VB_POOL
static int _drv_venc_update_vb_conf(venc_chn_context *p_chn_handle,
					struct vb_venc_buf_cfg_s  *p_vb_venc_cfg,
					int vb_set_frm_buf_size, int vb_set_frm_buf_cnt)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	int j = 0;

	for (j = 0; j < vb_set_frm_buf_cnt; j++) {
		uint64_t u64_phy_addr;

		p_chn_vars->vb_blk[j] =
			vb_get_block_with_id(p_chn_vars->vbpool.h_pic_vb_pool,
						 vb_set_frm_buf_size, ID_VENC);
		if (p_chn_vars->vb_blk[j] == VB_INVALID_HANDLE) {
			//not enough size in VB  or VB  pool not create
			DRV_VENC_ERR(
				"Not enough size in VB  or VB  pool Not create\n");
			return DRV_ERR_VENC_NOMEM;
		}

		u64_phy_addr = vb_handle2phys_addr(p_chn_vars->vb_blk[j]);
		p_chn_vars->frm_array[j].phy_addr = u64_phy_addr;
		p_chn_vars->frm_array[j].size = vb_set_frm_buf_size;
		p_chn_vars->frm_array[j].virt_addr =
			vb_handle2virt_addr(p_chn_vars->vb_blk[j]);
		p_vb_venc_cfg->vb_mode_addr[j] = u64_phy_addr;
	}

	p_chn_vars->frm_num = vb_set_frm_buf_cnt;
	p_vb_venc_cfg->vb_set_frm_buf_cnt = vb_set_frm_buf_cnt;
	p_vb_venc_cfg->vb_set_frm_buf_size = vb_set_frm_buf_size;

	return 0;
}
#endif

#ifdef BIND_MODE
static int _drv_venc_alloc_vbbuf(venc_chn ve_chn)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_attr_s *p_chn_attr = NULL;
	venc_attr_s *p_venc_attr = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	drv_venc_param_mod_s *p_mod_param = NULL;
	vb_source_e vb_source;
	struct vb_venc_buf_cfg_s vb_enc_cfg;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_attr = p_chn_handle->p_chn_attr;
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_venc_attr = &p_chn_attr->st_venc_attr;
	p_mod_param = get_param_mod_ctx();

	if (p_venc_attr->en_type == PT_H264) {
		vb_source =
			p_mod_param->st_h264e_mod_param.en_h264e_vb_source;
	} else if (p_venc_attr->en_type == PT_H265) {
		vb_source =
			p_mod_param->st_h265e_mod_param.en_h265e_vb_source;
	} else {
		vb_source = VB_SOURCE_COMMON;
	}

	osal_memset(&vb_enc_cfg, 0, sizeof(struct vb_venc_buf_cfg_s));
	vb_enc_cfg.vb_type = VB_SOURCE_COMMON;

	if (vb_source == VB_SOURCE_PRIVATE) {
		struct vb_pool_cfg st_vb_pool_cfg;

		osal_memset(&st_vb_pool_cfg, 0, sizeof(struct vb_pool_cfg));
		if (p_chn_vars->b_has_vb_pool == 0) {
#ifdef USE_VB_POOL
			//step1 get vb info from vpu driver: calculate buffersize and buffer count
			ret = p_enc_ctx->base.ioctl(p_enc_ctx,
							 DRV_H26X_OP_GET_VB_INFO,
							 (void *)&vb_enc_cfg);

			if (ret != 0) {
				DRV_VENC_ERR("DRV_H26X_OP_GET_VB_INFO, %d\n",
						 ret);
				return ret;
			}

			st_vb_pool_cfg.blk_size = vb_enc_cfg.vb_get_frm_buf_size;
			st_vb_pool_cfg.blk_cnt = vb_enc_cfg.vb_get_frm_buf_cnt;
			st_vb_pool_cfg.remap_mode = VB_REMAP_MODE_NONE;
			if (vb_create_pool(&st_vb_pool_cfg) == 0) {
				p_chn_vars->vbpool.h_pic_vb_pool =
					st_vb_pool_cfg.pool_id;
			}
			p_chn_vars->b_has_vb_pool = 1;
			ret = _drv_venc_update_vb_conf(
				p_chn_handle, &vb_enc_cfg,
				vb_enc_cfg.vb_get_frm_buf_size,
				vb_enc_cfg.vb_get_frm_buf_cnt);
			if (ret != 0) {
				DRV_VENC_ERR("_drv_venc_update_vb_conf, %d\n",
						 ret);
				return ret;
			}
#endif
			vb_enc_cfg.vb_type = VB_SOURCE_PRIVATE;
		}
	} else if (vb_source == VB_SOURCE_USER) {
#ifdef USE_VB_POOL
		struct vb_cfg pst_vb_config;
		int s32_user_setupfrm_cnt;
		int s32_user_setup_frm_size;
		//step1 get vb info from vpu driver: calculate the buffersize and buffer count
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_GET_VB_INFO,
						 (void *)&vb_enc_cfg);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_GET_VB_INFO, %d\n", ret);
			return ret;
		}

		//totally setup by user vbpool id, if not been attachVB return failure
		if (p_chn_vars->b_has_vb_pool == 0) {
			DRV_VENC_ERR("[error][%s][%d]\n", __func__, __LINE__);
			DRV_VENC_ERR("Not attach vb pool for channel[%d]\n",
					 ve_chn);
			return DRV_ERR_VENC_NOT_SUPPORT;
		}
//check the VB config and compare with VPU requirement
		ret = vb_get_config(&pst_vb_config);
		if (ret == 0) {
			if ((int)pst_vb_config
					.comm_pool[p_chn_vars->vbpool.h_pic_vb_pool]
					.blk_size <
				vb_enc_cfg.vb_get_frm_buf_size) {
				DRV_VENC_WARN(
					"[Warning] create size is smaller than require size\n");
			}
			if ((int)pst_vb_config
					.comm_pool[p_chn_vars->vbpool.h_pic_vb_pool]
					.blk_size < vb_enc_cfg.vb_get_frm_buf_cnt) {
				DRV_VENC_WARN(
					"[Warning] create blk is smaller than require blk\n");
			}
		} else
			DRV_VENC_ERR("Error while DRV_VB_GetConfig\n");

		s32_user_setup_frm_size =
			pst_vb_config.comm_pool[p_chn_vars->vbpool.h_pic_vb_pool]
				.blk_size;

		if (s32_user_setup_frm_size < vb_enc_cfg.vb_get_frm_buf_size) {
			DRV_VENC_WARN(
				"Buffer size too small for frame buffer : user mode VB pool[%d] < [%d]n",
				pst_vb_config
					.comm_pool[p_chn_vars->vbpool.h_pic_vb_pool]
					.blk_size,
				vb_enc_cfg.vb_get_frm_buf_size);
		}

		s32_user_setupfrm_cnt = vb_enc_cfg.vb_get_frm_buf_cnt;
		s32_user_setup_frm_size = vb_enc_cfg.vb_get_frm_buf_size;
		ret = _drv_venc_update_vb_conf(p_chn_handle, &vb_enc_cfg,
						  s32_user_setup_frm_size,
						  s32_user_setupfrm_cnt);
		if (ret != 0) {
			DRV_VENC_ERR("_drv_venc_update_vb_conf, %d\n", ret);
			return ret;
		}
#endif
		vb_enc_cfg.vb_type = VB_SOURCE_USER;
	}

	if (p_enc_ctx->base.ioctl && p_chn_vars->b_has_vb_pool) {
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_VB_BUFFER,
						 (void *)&vb_enc_cfg);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_SET_VB_BUFFER, %d\n", ret);
			return ret;
		}
	}

	return ret;
}
#endif

static int _drv_init_chn_ctx(venc_chn ve_chn, const venc_chn_attr_s *pst_attr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;

	g_venc_chns_ctx->chn_handle[ve_chn] = osal_vzalloc(sizeof(venc_chn_context));
	if (get_chn_handle(ve_chn) == NULL) {
		DRV_VENC_ERR("Allocate chn_handle memory failed !\n");
		ret = DRV_ERR_VENC_NOMEM;
		goto ERR_DRV_INIT_CHN_CTX;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_handle->ve_chn = ve_chn;

	ret = osal_mutex_init(&p_chn_handle->chn_mutex);
	if (ret != 0) {
		DRV_VENC_ERR("init chn_mutex failed, ret=%d\n", ret);
		goto ERR_DRV_INIT_CHN_CTX_1;
	}
	ret = osal_mutex_init(&p_chn_handle->chn_shm_mutex);
	if (ret != 0) {
		DRV_VENC_ERR("init chn_shm_mutex failed, ret=%d\n", ret);
		goto ERR_DRV_INIT_CHN_CTX_1;
	}
	ret = osal_wait_init(&p_chn_handle->wait_queue);
	if (ret != 0) {
		DRV_VENC_ERR("init wait_queue failed, ret=%d\n", ret);
		goto ERR_DRV_INIT_CHN_CTX_1;
	}
	ret = osal_wait_init(&p_chn_handle->wait_frm_done);
	if (ret != 0) {
		DRV_VENC_ERR("init wait_frm_done failed, ret=%d\n", ret);
		goto ERR_DRV_INIT_CHN_CTX_1;
	}

	p_chn_handle->p_chn_attr = osal_vmalloc(sizeof(venc_chn_attr_s));
	if (p_chn_handle->p_chn_attr == NULL) {
		DRV_VENC_ERR("Allocate p_chn_attr memory failed !\n");
		ret = DRV_ERR_VENC_NOMEM;
		goto ERR_DRV_INIT_CHN_CTX_1;
	}

	osal_memcpy(p_chn_handle->p_chn_attr, pst_attr, sizeof(venc_chn_attr_s));
	if (p_chn_handle->p_chn_attr->st_venc_attr.es_buf_queue_depth) {
		p_chn_handle->p_chn_attr->st_venc_attr.es_buf_queue_depth =
			CLIP3(5, 128, p_chn_handle->p_chn_attr->st_venc_attr.es_buf_queue_depth);
	}
	p_chn_handle->p_chn_vars = osal_vzalloc(sizeof(venc_chn_vars));
	if (p_chn_handle->p_chn_vars == NULL) {
		DRV_VENC_ERR("Allocate p_chn_vars memory failed !\n");
		ret = DRV_ERR_VENC_NOMEM;
		goto ERR_DRV_INIT_CHN_CTX_2;
	}

	p_chn_handle->p_chn_vars->chn_state = VENC_CHN_STATE_INIT;

	p_chn_handle->p_vb_enc_ctx = &venc_vb_ctx[ve_chn];
	osal_memset(p_chn_handle->p_vb_enc_ctx, 0, sizeof(venc_vb_ctx_s));

	p_enc_ctx = &p_chn_handle->enc_ctx;
	if (venc_create_enc_ctx(p_enc_ctx, p_chn_handle) < 0) {
		DRV_VENC_ERR("venc_create_enc_ctx\n");
		ret = DRV_ERR_VENC_NOMEM;
		goto ERR_DRV_INIT_CHN_CTX_3;
	}

	ret = p_enc_ctx->base.init(p_enc_ctx);
	if (ret != 0) {
		DRV_VENC_ERR("base init,ret %#x\n", ret);
		goto ERR_DRV_INIT_CHN_CTX_3;
	}

	ret = _drv_check_rcmode_attr(p_chn_handle);
	if (ret != 0) {
		DRV_VENC_ERR("drv_check_rcmode_attr\n");
		goto ERR_DRV_INIT_CHN_CTX_3;
	}

	ret = _drv_check_gop_attr(p_chn_handle);
	if (ret != 0) {
		DRV_VENC_ERR("drv_check_gop_attr\n");
		goto ERR_DRV_INIT_CHN_CTX_3;
	}

	ret = _drv_set_chn_default(p_chn_handle);
	if (ret != 0) {
		DRV_VENC_ERR("drv_set_chn_default,ret %#x\n", ret);
		goto ERR_DRV_INIT_CHN_CTX_3;
	}

	return ret;

ERR_DRV_INIT_CHN_CTX_3:
	if (p_chn_handle->p_chn_vars) {
		osal_vfree(p_chn_handle->p_chn_vars);
		p_chn_handle->p_chn_vars = NULL;
	}
ERR_DRV_INIT_CHN_CTX_2:
	if (p_chn_handle->p_chn_attr) {
		osal_vfree(p_chn_handle->p_chn_attr);
		p_chn_handle->p_chn_attr = NULL;
	}
ERR_DRV_INIT_CHN_CTX_1:
	if (p_chn_handle->wait_frm_done.wait)
		osal_wait_destroy(&p_chn_handle->wait_frm_done);
	if (p_chn_handle->wait_queue.wait)
		osal_wait_destroy(&p_chn_handle->wait_queue);
	if (p_chn_handle->chn_shm_mutex.mutex)
		osal_mutex_destroy(&p_chn_handle->chn_shm_mutex);
	if (p_chn_handle->chn_mutex.mutex)
		osal_mutex_destroy(&p_chn_handle->chn_mutex);
	venc_chn_free(ve_chn);
ERR_DRV_INIT_CHN_CTX:

	return ret;
}

int drv_venc_get_left_streamframes(int ve_chn)
{
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_chn_status_s *p_chn_stat = NULL;

	if (get_chn_handle(ve_chn) == NULL)
		return -2;

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_stat = &p_chn_vars->chn_status;

	return p_chn_stat->u32_left_stream_frames;
}

static int _drv_set_venc_perfattr_to_proc(venc_chn_context *p_chn_handle)
{
	int ret = 0;
	venc_chn_vars *p_chn_vars = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	uint64_t u64_cur_time = _drv_get_current_time();

	p_chn_vars = p_chn_handle->p_chn_vars;
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars->get_strm_cnt -= p_enc_ctx->base.ps_cnt;
	p_chn_vars->total_strm_get -= p_enc_ctx->base.ps_cnt;
	p_enc_ctx->base.ps_cnt = 0;
	if (osal_mutex_lock(&p_chn_handle->chn_shm_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_shm_mutex\n");
		return -1;
	}
	if ((u64_cur_time - p_chn_vars->u64_last_get_strm_ts) > SEC_TO_MS) {
		p_chn_vars->st_fps.out_fps =
			(unsigned int)((p_chn_vars->get_strm_cnt * SEC_TO_MS) /
				  ((unsigned int)(u64_cur_time -
						 p_chn_vars->u64_last_get_strm_ts)));
		p_chn_vars->u64_last_get_strm_ts = u64_cur_time;
		p_chn_vars->get_strm_cnt = 0;
	}
	osal_mutex_unlock(&p_chn_handle->chn_shm_mutex);

	return ret;
}

static int _drv_process_result(venc_chn_context *p_chn_handle,
				venc_stream_s *pst_stream)
{
	venc_chn_vars *p_chn_vars = NULL;
	venc_chn_attr_s *p_chn_attr;
	venc_attr_s *p_venc_attr;
	int ret = 0;

	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_attr = p_chn_handle->p_chn_attr;
	p_venc_attr = &p_chn_attr->st_venc_attr;

	p_chn_vars->get_strm_cnt += pst_stream->u32_pack_count;
	p_chn_vars->total_strm_get += pst_stream->u32_pack_count;
	ret = _drv_set_venc_perfattr_to_proc(p_chn_handle);
	if (ret != 0) {
		DRV_VENC_ERR("(chn %d) _drv_set_venc_perfattr_to_proc fail\n",
				 p_chn_handle->ve_chn);
		return ret;
	}

	if (p_venc_attr->en_type == PT_JPEG || p_venc_attr->en_type == PT_MJPEG) {
		if (pst_stream->u32_pack_count > 0) {
			venc_pack_s *ppack = &pst_stream->pst_pack[pst_stream->u32_pack_count - 1];
			int j;

			for (j = (ppack->u32_len - ppack->u32_offset - 1); j > 0; j--) {
				unsigned char *tmp_ptr = ppack->pu8_addr + ppack->u32_offset + j;

				if (tmp_ptr[0] == 0xd9 && tmp_ptr[-1] == 0xff)
					break;
			}
			ppack->u32_len = ppack->u32_offset + j + 1;
		}
	}

	return ret;
}

static void _drv_update_chn_status(venc_chn_context *p_chn_handle)
{
	venc_chn_vars *p_chn_vars = p_chn_handle->p_chn_vars;
	venc_chn_status_s *p_chn_stat = &p_chn_vars->chn_status;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	bool was_async_full;
	bool stream_consumed = false;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return;
	}

	p_chn_stat->st_venc_strm_info.u32_mean_qp =
		p_enc_ctx->ext.vid.stream_info.u32_mean_qp;
	was_async_full = venc_async_stream_ready_full(p_chn_handle);
	if (p_chn_stat->u32_left_stream_frames) {
		p_chn_stat->u32_left_stream_frames--;
		stream_consumed = true;
	} else {
		DRV_VENC_WARN("stream ready count underflow avoided chn=%d\n",
			p_chn_handle->ve_chn);
	}

	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (stream_consumed && was_async_full)
		venc_kick_async_stream_slot_waiters(p_chn_handle,
			"get-stream-consumed");
}


static int _drv_set_venc_chnattr_to_proc(venc_chn ve_chn,
					   const video_frame_info_s *pst_frame)
{
	int ret = 0;
	venc_chn_vars *p_chn_vars = NULL;
	venc_chn_context *p_chn_handle = NULL;
	uint64_t u64_cur_time = _drv_get_current_time();

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	if (pst_frame == NULL) {
		DRV_VENC_ERR("pst_frame is NULL\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;

	if (osal_mutex_lock(&p_chn_handle->chn_shm_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_shm_mutex\n");
		return -1;
	}
	osal_memcpy(&p_chn_vars->st_frm_info, pst_frame, sizeof(video_frame_info_s));
	if ((u64_cur_time - p_chn_vars->u64_last_send_frm_ts) > SEC_TO_MS) {
		p_chn_vars->st_fps.in_fps =
			(unsigned int)((p_chn_vars->send_frm_cnt * SEC_TO_MS) /
				  (unsigned int)(u64_cur_time -
						p_chn_vars->u64_last_send_frm_ts));
		p_chn_vars->u64_last_send_frm_ts = u64_cur_time;
		p_chn_vars->send_frm_cnt = 0;
	}
	osal_mutex_unlock(&p_chn_handle->chn_shm_mutex);

	return ret;
}

static int _drv_venc_h265_set_trans(venc_chn_context *p_chn_handle,
				   venc_h265_trans_s *pst_h265_trans)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_h265_trans_s), sizeof(struct h265_trans_s)))
		return -1;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H265_TRANS,
				  (void *)(pst_h265_trans));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set h265 trans %d", ret);

	return ret;
}

static int _drv_check_rc_param(venc_chn_context *p_chn_handle,
				   const venc_rc_param_s *pst_rc_param)
{
	venc_chn_attr_s *p_chn_attr = p_chn_handle->p_chn_attr;
	venc_attr_s *p_venc_attr = &p_chn_attr->st_venc_attr;
	venc_rc_attr_s *prcatt = &p_chn_attr->st_rc_attr;
	int ret = 0;

	ret = ((pst_rc_param->s32_initial_delay >= DRV_INITIAL_DELAY_MIN) &&
		(pst_rc_param->s32_initial_delay <= DRV_INITIAL_DELAY_MAX)) ?
		0 : DRV_ERR_VENC_RC_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"s32_initial_delay", pst_rc_param->s32_initial_delay);
		return ret;
	}

	if (p_venc_attr->en_type == PT_H264) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_H264CBR) {
			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264VBR) {
			const venc_param_h264_vbr_s *pprc =
				&pst_rc_param->st_param_h264_vbr;

			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
			ret = ((pprc->s32_change_pos >= DRV_H26X_CHANGE_POS_MIN) &&
				(pprc->s32_change_pos <= DRV_H26X_CHANGE_POS_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_change_pos", pprc->s32_change_pos);
				return ret;
			}
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264AVBR) {
			const venc_param_h264_avbr_s *pprc =
				&pst_rc_param->st_param_h264_avbr;

			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
			ret = ((pprc->s32_change_pos >= DRV_H26X_CHANGE_POS_MIN) &&
				(pprc->s32_change_pos <= DRV_H26X_CHANGE_POS_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_change_pos", pprc->s32_change_pos);
				return ret;
			}
			ret = ((pprc->s32_min_still_percent >= DRV_H26X_MIN_STILL_PERCENT_MIN) &&
				(pprc->s32_min_still_percent <= DRV_H26X_MIN_STILL_PERCENT_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_min_still_percent", pprc->s32_min_still_percent);
				return ret;
			}
			ret = ((pprc->u32_max_still_qp >= pprc->u32_min_qp) &&
				(pprc->u32_max_still_qp <= pprc->u32_max_qp)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"u32_max_still_qp", pprc->u32_max_still_qp);
				return ret;
			}
			ret = ((pprc->u32_motion_sensitivity >= DRV_H26X_MOTION_SENSITIVITY_MIN) &&
				(pprc->u32_motion_sensitivity <= DRV_H26X_MOTION_SENSITIVITY_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"u32_motion_sensitivity", pprc->u32_motion_sensitivity);
				return ret;
			}
			ret = ((pprc->s32_avbr_frm_lost_open >= DRV_H26X_AVBR_FRM_LOST_OPEN_MIN) &&
				(pprc->s32_avbr_frm_lost_open <= DRV_H26X_AVBR_FRM_LOST_OPEN_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_avbr_frm_lost_open", pprc->s32_avbr_frm_lost_open);
				return ret;
			}
			ret = ((pprc->s32_avbr_frm_gap >= DRV_H26X_AVBR_FRM_GAP_MIN) &&
				(pprc->s32_avbr_frm_gap <= DRV_H26X_AVBR_FRM_GAP_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_avbr_frm_gap", pprc->s32_avbr_frm_gap);
				return ret;
			}
			ret = ((pprc->s32_avbr_pure_still_thr >= DRV_H26X_AVBR_PURE_STILL_THR_MIN) &&
				(pprc->s32_avbr_pure_still_thr <= DRV_H26X_AVBR_PURE_STILL_THR_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_avbr_pure_still_thr", pprc->s32_avbr_pure_still_thr);
				return ret;
			}
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H264UBR) {
			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
		}
	} else if (p_venc_attr->en_type == PT_H265) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_H265CBR) {
			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265VBR) {
			const venc_param_h265_vbr_s *pprc =
				&pst_rc_param->st_param_h265_vbr;

			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
			ret = ((pprc->s32_change_pos >= DRV_H26X_CHANGE_POS_MIN) &&
				(pprc->s32_change_pos <= DRV_H26X_CHANGE_POS_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_change_pos", pprc->s32_change_pos);
				return ret;
			}
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265AVBR) {
			const venc_param_h265_avbr_s *pprc =
				&pst_rc_param->st_param_h265_avbr;

			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
			ret = ((pprc->s32_change_pos >= DRV_H26X_CHANGE_POS_MIN) &&
				(pprc->s32_change_pos <= DRV_H26X_CHANGE_POS_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_change_pos", pprc->s32_change_pos);
				return ret;
			}
			ret = ((pprc->s32_min_still_percent >= DRV_H26X_MIN_STILL_PERCENT_MIN) &&
				(pprc->s32_min_still_percent <= DRV_H26X_MIN_STILL_PERCENT_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_min_still_percent", pprc->s32_min_still_percent);
				return ret;
			}
			ret = ((pprc->u32_max_still_qp >= pprc->u32_min_qp) &&
				(pprc->u32_max_still_qp <= pprc->u32_max_qp)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"u32_max_still_qp", pprc->u32_max_still_qp);
				return ret;
			}
			ret = ((pprc->u32_motion_sensitivity >= DRV_H26X_MOTION_SENSITIVITY_MIN) &&
				(pprc->u32_motion_sensitivity <= DRV_H26X_MOTION_SENSITIVITY_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"u32_motion_sensitivity", pprc->u32_motion_sensitivity);
				return ret;
			}
			ret = ((pprc->s32_avbr_frm_lost_open >= DRV_H26X_AVBR_FRM_LOST_OPEN_MIN) &&
				(pprc->s32_avbr_frm_lost_open <= DRV_H26X_AVBR_FRM_LOST_OPEN_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_avbr_frm_lost_open", pprc->s32_avbr_frm_lost_open);
				return ret;
			}
			ret = ((pprc->s32_avbr_frm_gap >= DRV_H26X_AVBR_FRM_GAP_MIN) &&
				(pprc->s32_avbr_frm_gap <= DRV_H26X_AVBR_FRM_GAP_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_avbr_frm_gap", pprc->s32_avbr_frm_gap);
				return ret;
			}
			ret = ((pprc->s32_avbr_pure_still_thr >= DRV_H26X_AVBR_PURE_STILL_THR_MIN) &&
				(pprc->s32_avbr_pure_still_thr <= DRV_H26X_AVBR_PURE_STILL_THR_MAX)) ?
				0 : DRV_ERR_VENC_RC_PARAM;
			if (ret != 0) {
				DRV_VENC_ERR("error, %s = %d\n",
					"s32_avbr_pure_still_thr", pprc->s32_avbr_pure_still_thr);
				return ret;
			}
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_H265UBR) {
			ret = _drv_check_common_rcparam(pst_rc_param, p_venc_attr, prcatt->en_rc_mode);
			if (ret != 0)
				return ret;
		}
	} else if (p_venc_attr->en_type == PT_MJPEG) {
		if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGCBR) {
			const venc_param_mjpeg_cbr_s *pst_param_mjpg_cbr =
				&pst_rc_param->st_param_mjpeg_cbr;
			if (pst_param_mjpg_cbr->u32_min_qfactor <= 0 ||
				pst_param_mjpg_cbr->u32_min_qfactor > Q_TABLE_MAX) {
				DRV_VENC_ERR("error, %s = %d\n",
					"cbr u32_min_qfactor", pst_param_mjpg_cbr->u32_min_qfactor);
				return DRV_ERR_VENC_RC_PARAM;
			}
			if (pst_param_mjpg_cbr->u32_max_qfactor < pst_param_mjpg_cbr->u32_min_qfactor ||
				pst_param_mjpg_cbr->u32_max_qfactor > Q_TABLE_MAX) {
				DRV_VENC_ERR("error, %s = %d\n",
					"cbr u32_max_qfactor", pst_param_mjpg_cbr->u32_max_qfactor);
				return ret;
			}
		} else if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGVBR) {
			const venc_param_mjpeg_vbr_s *pst_param_mjpg_vbr =
				&pst_rc_param->st_param_mjpeg_vbr;
			if (pst_param_mjpg_vbr->u32_min_qfactor <= 0 ||
				pst_param_mjpg_vbr->u32_min_qfactor > Q_TABLE_MAX) {
				DRV_VENC_ERR("error, %s = %d\n",
					"vbr u32_min_qfactor", pst_param_mjpg_vbr->u32_min_qfactor);
				return DRV_ERR_VENC_RC_PARAM;
			}

			if (pst_param_mjpg_vbr->u32_max_qfactor < pst_param_mjpg_vbr->u32_min_qfactor ||
				pst_param_mjpg_vbr->u32_max_qfactor > Q_TABLE_MAX) {
				DRV_VENC_ERR("error, %s = %d\n",
					"vbr u32_max_qfactor", pst_param_mjpg_vbr->u32_max_qfactor);
				return DRV_ERR_VENC_RC_PARAM;
			}

			if (pst_param_mjpg_vbr->s32_change_pos < 50 ||
				pst_param_mjpg_vbr->s32_change_pos > 100) {
				DRV_VENC_ERR("error, %s = %d\n",
					"vbr s32ChangePos", pst_param_mjpg_vbr->s32_change_pos);
				return DRV_ERR_VENC_RC_PARAM;
			}
		}
	}

	return ret;
}

static int _drv_venc_jpeg_insert_userdata(venc_chn_context *p_chn_handle,
					 unsigned char *pu8_data, unsigned int u32_len)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	jpeg_user_data st_user_data;

	st_user_data.user_data = pu8_data;
	st_user_data.len = u32_len;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_JPEG_OP_SET_USER_DATA,
				  (void *)(&st_user_data));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("jpeg failed to insert user data, %d", ret);
	return ret;
}

static int _drv_venc_h26x_insert_userdata(venc_chn_context *p_chn_handle,
					 unsigned char *pu8_data, unsigned int u32_len)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	struct user_data_s st_user_data;

	st_user_data.user_data = pu8_data;
	st_user_data.len = u32_len;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_USER_DATA,
				  (void *)(&st_user_data));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("h26x failed to insert user data, %d", ret);
	return ret;
}

static int _drv_venc_h264_set_entropy(venc_chn_context *p_chn_handle,
					 venc_h264_entropy_s *pstH264Entropy)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_h264_entropy_s), sizeof(struct h264_entropy_s)))
		return -1;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H264_ENTROPY,
				  (void *)(pstH264Entropy));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set h264 entropy, %d", ret);

	return ret;
}

static int _drv_venc_h265_set_predunit(venc_chn_context *p_chn_handle,
		venc_h265_pu_s *pst_h265_pred_unit)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_h265_pu_s), sizeof(struct h265_pu_s)))
		return -1;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H265_PRED_UNIT,
		   (void *)(pst_h265_pred_unit));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set h265 PredUnit %d", ret);

	return ret;
}

static int _drv_venc_h265_get_predunit(venc_chn_context *p_chn_handle,
		venc_h265_pu_s *pst_h265_pred_unit)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_GET_H265_PRED_UNIT,
		   (void *)(pst_h265_pred_unit));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to get h265 PredUnit %d", ret);

	return ret;
}

static int _drv_venc_h264_set_trans(venc_chn_context *p_chn_handle,
				   venc_h264_trans_s *pst_h264_trans)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_h264_trans_s), sizeof(struct h264_trans_s)))
		return -1;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H264_TRANS,
				  (void *)(pst_h264_trans));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set h264 trans %d", ret);

	return ret;
}

#if 0
static int _drv_venc_set_bh_hwcfg(venc_chn_context *p_chn_handle,
		struct venc_backhoe_hwcfg *pbh_hwcfg)
{
	int ret;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_BH_HW_CFG,
		   (void *)(pbh_hwcfg));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0)
		DRV_VENC_ERR("failed to set backhoe hwcfg %d", ret);

	return ret;
}
#endif
/**
 * @brief Create One VENC Channel.
 * @param[in] ve_chn VENC Channel Number.
 * @param[in] pst_attr pointer to venc_chn_attr_s.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_create_chn(venc_chn ve_chn, const venc_chn_attr_s *pst_attr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;

	ret = _drv_init_chn_ctx(ve_chn, pst_attr);
	if (ret != 0) {
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	ret = p_enc_ctx->base.open(g_venc_chns_ctx, p_chn_handle);
	if (ret != 0) {
		if (p_chn_handle->p_chn_vars) {
			osal_vfree(p_chn_handle->p_chn_vars);
			p_chn_handle->p_chn_vars = NULL;
		}
		if (p_chn_handle->p_chn_attr) {
			osal_vfree(p_chn_handle->p_chn_attr);
			p_chn_handle->p_chn_attr = NULL;
		}
		osal_mutex_destroy(&p_chn_handle->chn_mutex);
		osal_mutex_destroy(&p_chn_handle->chn_shm_mutex);
		osal_wait_destroy(&p_chn_handle->wait_frm_done);
		osal_wait_destroy(&p_chn_handle->wait_queue);
		venc_chn_free(ve_chn);
		return ret;
	}

	p_chn_handle->b_sb_skip_frm = 0;
	set_chn_status(ve_chn, VENC_CHN_STATE_INIT);
	venc_route_log_state("create-chn", ve_chn);
	return ret;
}
#ifdef BIND_MODE
static int venc_cb_vpss_get_sbm_info(void *arg)
{
	struct base_exe_m_cb exe_cb;

	/* Notify vi to send buffer as soon as possible */
	exe_cb.callee = E_MODULE_VPSS;
	exe_cb.caller = E_MODULE_VCODEC;
	exe_cb.cmd_id = VPSS_CB_GET_SBM_INFO;
	exe_cb.data   = arg;
	return base_exe_module_cb(&exe_cb);
}
#endif
int drv_venc_start_recvframe(venc_chn ve_chn,
				const venc_recv_pic_param_s *pst_recv_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;

	#ifdef BIND_MODE
		venc_vb_ctx_s *p_vb_enc_ctx = NULL;
		mmf_chn_s st_bind_src;
		mmf_chn_s chn = {.mod_id = ID_VENC, .dev_id = 0, .chn_id = ve_chn};
		struct vpss_sbm_cfg st_sbm_cfg;
		int vpss_bound = 0;
		int is_bind_mode = 0;
		int route_reserved = 0;
		enum venc_bound_input_mode route_mode = VENC_BOUND_NONE;
	#endif

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_enc_ctx = &p_chn_handle->enc_ctx;
#ifdef BIND_MODE
	p_vb_enc_ctx = p_chn_handle->p_vb_enc_ctx;
	osal_memset(&st_sbm_cfg, 0, sizeof(st_sbm_cfg));
	ret = bind_get_src(&chn, &st_bind_src);
	DRV_VENC_DBG("get bind src, ret:%d\n", ret);
	if (ret == 0 && st_bind_src.mod_id == ID_VPSS) {
		pixel_format_e pixel_format;
		unsigned char cbcr_interleave;
		unsigned char nv21;

		st_sbm_cfg.grp_id = st_bind_src.dev_id;
		st_sbm_cfg.chn_id = st_bind_src.chn_id;
		ret = venc_cb_vpss_get_sbm_info((void *)&st_sbm_cfg);
		if (ret != 0) {
			DRV_VENC_ERR("get VPSS SBM info failed, ret:%d\n", ret);
			return ret;
		}
		vpss_bound = 1;
		VENC_SBM_DBG("get-vpss-cfg chn=%d grp=%d vpss_chn=%d slice=%u line=%u "
			"size=%ux%u fmt=%u y=%llx uv=%llx p2=%llx stride=%u/%u/%u\n",
			ve_chn, st_sbm_cfg.grp_id, st_sbm_cfg.chn_id,
			st_sbm_cfg.st_sbm_cfg.slice_mode, st_sbm_cfg.st_sbm_cfg.line_num,
			st_sbm_cfg.st_sbm_cfg.width, st_sbm_cfg.st_sbm_cfg.height,
			st_sbm_cfg.st_sbm_cfg.pixel_format,
			(unsigned long long)st_sbm_cfg.st_sbm_cfg.phy_addr[0],
			(unsigned long long)st_sbm_cfg.st_sbm_cfg.phy_addr[1],
			(unsigned long long)st_sbm_cfg.st_sbm_cfg.phy_addr[2],
			st_sbm_cfg.st_sbm_cfg.stride[0], st_sbm_cfg.st_sbm_cfg.stride[1],
			st_sbm_cfg.st_sbm_cfg.stride[2]);

			if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264 ||
				p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265) {
				pixel_format = st_sbm_cfg.st_sbm_cfg.pixel_format;
			switch (pixel_format) {
			case PIXEL_FORMAT_NV12:
				cbcr_interleave = 1;
				nv21 = 0;
				break;
			case PIXEL_FORMAT_NV21:
				cbcr_interleave = 1;
				nv21 = 1;
				break;
			default:
				DRV_VENC_ERR("h26x SBM input must be NV12 or NV21, got %u\n",
					pixel_format);
				return DRV_ERR_VENC_ILLEGAL_PARAM;
			}
			ret = _drv_venc_set_pixelformat(ve_chn, pixel_format,
				cbcr_interleave, nv21);
			if (ret != 0) {
				DRV_VENC_ERR("set bound input pixel format failed, ret:%d\n", ret);
				return ret;
			}
			DRV_VENC_INFO("SBM input before start: format=%u interleave=%u nv21=%u\n",
				pixel_format, cbcr_interleave, nv21);
				p_chn_vars->first_pixel_format = pixel_format;
				p_chn_vars->b_send_first_frm = 1;
			}
			route_mode = st_sbm_cfg.st_sbm_cfg.slice_mode ?
				VENC_BOUND_SBM : VENC_BOUND_FRAME;
			ret = venc_route_reserve(ve_chn, st_sbm_cfg.grp_id,
				st_sbm_cfg.chn_id, route_mode);
			if (ret != 0)
				return ret;
			route_reserved = 1;
		}
	#endif

	p_chn_vars->s32_recv_pic_num = pst_recv_param->s32_recv_pic_num;

	DRV_VENC_INFO("start-recv chn=%d mutex wait\n", ve_chn);
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
	#ifdef BIND_MODE
		venc_start_failure_cleanup(ve_chn, route_reserved);
	#endif
		return -1;
	}
	DRV_VENC_INFO("start-recv chn=%d mutex acquired\n", ve_chn);

	if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264 ||
		p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265) {
#ifdef BIND_MODE
		ret = _drv_venc_alloc_vbbuf(ve_chn);
				if (ret != 0) {
					DRV_VENC_ERR("_drv_venc_alloc_vbbuf\n");
					osal_mutex_unlock(&p_chn_handle->chn_mutex);
				#ifdef BIND_MODE
					venc_start_failure_cleanup(ve_chn, route_reserved);
				#endif
					return DRV_ERR_VENC_NOBUF;
				}
	#endif
			DRV_VENC_INFO("start-recv chn=%d register vb begin\n", ve_chn);
			ret = _drv_venc_reg_vbbuf(ve_chn);
			DRV_VENC_INFO("start-recv chn=%d register vb ret=%d\n", ve_chn, ret);
				if (ret != 0) {
					osal_mutex_unlock(&p_chn_handle->chn_mutex);
				#ifdef BIND_MODE
					venc_start_failure_cleanup(ve_chn, route_reserved);
				#endif
					return ret;
				}
		}

	if (p_enc_ctx->base.ioctl) {
		if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265 ||
			p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264) {
			DRV_VENC_INFO("start-recv chn=%d backend START begin\n", ve_chn);
			ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_START, NULL);
			DRV_VENC_INFO("start-recv chn=%d backend START ret=%d\n", ve_chn, ret);
				if (ret != 0) {
					DRV_VENC_ERR("DRV_H26X_OP_START, %d\n", ret);
					osal_mutex_unlock(&p_chn_handle->chn_mutex);
				#ifdef BIND_MODE
					venc_start_failure_cleanup(ve_chn, route_reserved);
				#endif
					return ret;
				}
			}
#ifdef JPU_ENABLE
		else {
			ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_JPEG_OP_START, NULL);
				if (ret != 0) {
					DRV_VENC_ERR("DRV_JPEG_OP_START, %d\n", ret);
					osal_mutex_unlock(&p_chn_handle->chn_mutex);
				#ifdef BIND_MODE
					venc_start_failure_cleanup(ve_chn, route_reserved);
				#endif
					return -1;
				}
			}
#endif
	}
	osal_mutex_unlock(&p_chn_handle->chn_mutex);
	p_chn_vars->chn_state = VENC_CHN_STATE_START_ENC;
	set_chn_status(ve_chn, VENC_CHN_STATE_START_ENC);
#ifdef BIND_MODE
	if (vpss_bound) {
		if (p_enc_ctx->base.ioctl) {
			if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265 ||
				p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264) {
				is_bind_mode = 1;
					ret = p_enc_ctx->base.ioctl(p_enc_ctx,
						DRV_H26X_OP_SET_BIND_MODE, (void *)&is_bind_mode);
					if (ret != 0) {
						DRV_VENC_ERR("DRV_H26X_OP_SET_BIND_MODE, %d\n", ret);
						venc_start_failure_cleanup(ve_chn, route_reserved);
						return ret;
					}
				}
		}
		DRV_VENC_DBG("st_bind_src.dev_id:%d, st_bind_src.chn_id %d\n",
			st_bind_src.dev_id, st_bind_src.chn_id);
		p_vb_enc_ctx->curr_bind_mode = 1;
		if (st_sbm_cfg.st_sbm_cfg.slice_mode) {
			venc_sbm_context *p_sbm_handle = get_sbm_ctx();

				if (!p_sbm_handle) {
					DRV_VENC_ERR("p_sbm_handle is null\n");
					venc_start_failure_cleanup(ve_chn, route_reserved);
					return -1;
				}

				if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_JPEG) {
					p_sbm_handle->jpeg_en = 1;
				}

				ret = drv_venc_set_sbm_info(ve_chn, &st_sbm_cfg.st_sbm_cfg, 0);
				VENC_SBM_DBG("set-sbm-info chn=%d ret=%d\n", ve_chn, ret);
				VENC_SBM_DUMP("start-recv-after-set", ve_chn);
				if (ret != 0) {
					venc_start_failure_cleanup(ve_chn, route_reserved);
					return ret;
				}
					if (venc_encoder_defers_stream_completion(p_chn_handle) &&
					    (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264 ||
					     p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265)) {
						/*
						 * Deferred backends complete SBM in the worker after
						 * their hardware frame-done event. GetStream must not
						 * be woken at PIC_RUN submit time.
						 */
						p_chn_handle->isr_cb_mode = 1;
						p_chn_handle->bind_stream_pending = 0;
					}
					osal_spin_lock(&p_sbm_handle->sbm_spin);
					p_chn_handle->chn_enable = 1;
					osal_spin_unlock(&p_sbm_handle->sbm_spin);
					DRV_VENC_INFO("venc bind SBM start ok chn=%d grp=%d vpss_chn=%d backend=%s defer_stream=%u\n",
						ve_chn, st_sbm_cfg.grp_id, st_sbm_cfg.chn_id,
						venc_encoder_name(p_chn_handle),
						p_chn_handle->isr_cb_mode);
					venc_route_log_state("start-recv-sbm-ok", ve_chn);
					return 0;
				} else if (!p_vb_enc_ctx->thread) {
				venc_fbm_context *p_fbm_handle = get_fbm_ctx();
				chan_info_s *chn_info;
			struct venc_isr_cb_info_s cb_info = {0};

				if (!p_fbm_handle) {
					DRV_VENC_ERR("p_fbm_handle is null\n");
					venc_start_failure_cleanup(ve_chn, route_reserved);
					return -1;
				}
				chn_info = osal_malloc(sizeof(chan_info_s));
				if (!chn_info) {
					DRV_VENC_ERR("alloc bind channel info failed\n");
					venc_start_failure_cleanup(ve_chn, route_reserved);
					return DRV_ERR_VENC_NOMEM;
				}
			osal_mutex_lock(&p_fbm_handle->fbm_mutex);
			if (!p_fbm_handle->p_fbm_thread) {
				p_fbm_handle->fbm_exit = 0;
				OSAL_INIT_LIST_HEAD(&p_fbm_handle->chn_list);
				p_fbm_handle->p_fbm_thread = osal_kthread_create(fbm_event_handler,
							(void *)p_fbm_handle, "vc_fbm", 8192);
				if (!p_fbm_handle->p_fbm_thread) {
					osal_mutex_unlock(&p_fbm_handle->fbm_mutex);
					osal_free(chn_info);
					DRV_VENC_ERR("fbm thread create failed\n");
					venc_start_failure_cleanup(ve_chn, route_reserved);
					return DRV_ERR_VENC_NOMEM;
				}
				osal_kthread_set_priority(p_fbm_handle->p_fbm_thread, OSAL_TASK_PRIORITY_HIGH);
			}
			chn_info->chan_id = ve_chn;
			OSAL_INIT_LIST_HEAD(&chn_info->list);
			osal_list_add_tail(&chn_info->list, &p_fbm_handle->chn_list);
			osal_mutex_unlock(&p_fbm_handle->fbm_mutex);

			/*
			 * Backends without an explicit deferred-completion contract use
			 * the generic ISR callback. Deferred backends consume their own
			 * completion event in the bind worker.
			 */
			if (!venc_encoder_defers_stream_completion(p_chn_handle)) {
				cb_info.chn_id = ve_chn;
				cb_info.isr_cb = vpu_isr_cb;

				if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_JPEG ||
					p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_MJPEG)
					ret = p_enc_ctx->base.ioctl(p_enc_ctx,
						DRV_JPEG_OP_SET_ISR_CB, (void *)&cb_info);
				else
					ret = p_enc_ctx->base.ioctl(p_enc_ctx,
						DRV_H26X_OP_SET_ISR_CB, (void *)&cb_info);
				if (ret != 0) {
					osal_mutex_lock(&p_fbm_handle->fbm_mutex);
					osal_list_del(&chn_info->list);
						osal_mutex_unlock(&p_fbm_handle->fbm_mutex);
						osal_free(chn_info);
						DRV_VENC_ERR("set ISR callback failed, ret=%d\n", ret);
						venc_start_failure_cleanup(ve_chn, route_reserved);
						return ret;
					}
				}

			p_chn_handle->chn_enable = 1;
			/* Keep bound channels asynchronous from vc_drv's point of view. */
			p_chn_handle->isr_cb_mode = 1;
				p_chn_handle->bind_stream_pending = 0;
				p_vb_enc_ctx->curr_bind_mode = 1;
				DRV_VENC_INFO("venc bind frame start ok chn=%d grp=%d vpss_chn=%d backend=%s\n",
					ve_chn, st_sbm_cfg.grp_id, st_sbm_cfg.chn_id,
					venc_encoder_name(p_chn_handle));
				venc_route_log_state("start-recv-frame-ok", ve_chn);
			}
		}
#endif
	if (!p_chn_handle->chn_enable){
		venc_sbm_context *p_sbm_handle = get_sbm_ctx();
		if (!p_sbm_handle) {
			p_chn_handle->chn_enable = 1;
			return 0;
		}
			if (!p_sbm_handle->p_sbm_enc_thread && p_sbm_handle->sbm_info) {
				if (drv_venc_set_sbm_info(ve_chn, p_sbm_handle->sbm_info, 0)) {
					DRV_VENC_ERR("drv_venc_set_sbm_info is null\n");
				#ifdef BIND_MODE
					venc_start_failure_cleanup(ve_chn, route_reserved);
				#endif
					return -1;
				}
		}

		if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_JPEG)
			p_sbm_handle->jpeg_en = 1;

		osal_spin_lock(&p_sbm_handle->sbm_spin);
		p_chn_handle->chn_enable = 1;
		osal_spin_unlock(&p_sbm_handle->sbm_spin);
	}
	venc_route_log_state("start-recv-ok", ve_chn);
	return 0;
}

#define SBM_WAIT_TIMEOUT_DELAY 20000
int wait_frm_condition(const void *param)
{
	int condition;
	venc_chn_context *p_chn_handle = (venc_chn_context *)param;

	condition = !p_chn_handle->is_encoding;
	return (condition > 0);
}

static int get_stream_condition(const void *param)
{
	venc_chn_context *p_chn_handle = (venc_chn_context *)param;
	venc_chn_vars *p_chn_vars;

	if (!p_chn_handle || !p_chn_handle->p_chn_vars)
		return 1;

	p_chn_vars = p_chn_handle->p_chn_vars;
	return p_chn_vars->chn_status.u32_left_stream_frames ||
		p_chn_vars->chn_state == VENC_CHN_STATE_ERR_EXIT ||
		p_chn_vars->chn_state == VENC_CHN_STATE_STOP_ENC;
}

static bool venc_sbm_stop_frame_starting(venc_chn_context *p_chn_handle)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	bool starting = false;

	if (!g_venc_chns_ctx || !p_sbm_handle || !p_chn_handle ||
	    p_chn_handle->ve_chn < 0 ||
	    p_chn_handle->ve_chn >= VENC_MAX_CHN_NUM ||
	    !p_chn_handle->chn_enable ||
	    p_chn_handle->sbm_state == VENC_SBM_STATE_CHN_CLOSED)
		return false;

	if (!venc_encoder_has_unconsumed_sbm_push(p_chn_handle))
		return false;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	if (g_venc_chns_ctx->sbm_owner.active &&
	    g_venc_chns_ctx->sbm_owner.venc_chn == p_chn_handle->ve_chn)
		starting = true;
	else if (p_sbm_handle->curr_sbm_chn == p_chn_handle->ve_chn ||
		 g_venc_chns_ctx->active_sbm_chn == p_chn_handle->ve_chn)
		starting = true;
	else if (p_sbm_handle->sbm_start_pending &&
		 p_sbm_handle->pending_sbm_chn == p_chn_handle->ve_chn)
		starting = true;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	return starting;
}

static int venc_sbm_complete_frame_for_stop(
	venc_chn_context *p_chn_handle)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	u32 expected_slices;
	u32 initial_reg94;
	u32 initial_pop_count;
	u32 initial_push_count;
	u32 push_count;
	u32 pop_count;
	u32 reg94;
	u32 reg14;
	int wait_ms;
	int ret = 0;

	if (!p_chn_handle || !p_sbm_handle)
		return 0;

	for (wait_ms = 0; wait_ms < VENC_SBM_STOP_DUMMY_TIMEOUT_MS;
		wait_ms++) {
		if (p_chn_handle->is_encoding &&
		    p_chn_handle->sbm_state == VENC_SBM_STATE_FRM_RUN)
			break;
		if (!venc_sbm_stop_frame_starting(p_chn_handle))
			return 0;
		osal_msleep(1);
	}

	if (!p_chn_handle->is_encoding ||
	    p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN) {
		DRV_VENC_ERR("SBM stop frame start timeout chn=%d state=%u reg94=0x%08x\n",
			p_chn_handle->ve_chn, p_chn_handle->sbm_state,
			vc_lite_mmu_read_reg(REG_SBM, 0x94));
		return DRV_ERR_VENC_BUSY;
	}

	expected_slices = venc_encoder_expected_sbm_slices(p_chn_handle);
	if (!expected_slices || expected_slices > 0x3f) {
		DRV_VENC_ERR("invalid SBM slice count for stop chn=%d expected=%u reg94=0x%08x\n",
			p_chn_handle->ve_chn, expected_slices,
			vc_lite_mmu_read_reg(REG_SBM, 0x94));
		return DRV_ERR_VENC_BUSY;
	}

	if (osal_mutex_lock(&p_sbm_handle->sbm_mutex) != 0) {
		DRV_VENC_ERR("can not lock sbm_mutex chn=%d\n",
			p_chn_handle->ve_chn);
		return DRV_ERR_VENC_BUSY;
	}
	if (!p_chn_handle->is_encoding ||
	    p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN) {
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
		return 0;
	}

	initial_reg94 = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	initial_push_count = initial_reg94 & 0x3f;
	initial_pop_count = (initial_reg94 >> 16) & 0x3f;
	if (initial_push_count > expected_slices ||
	    initial_pop_count > expected_slices) {
		DRV_VENC_ERR("invalid SBM slice counters for stop chn=%d push=%u pop=%u expected=%u reg94=0x%08x\n",
			p_chn_handle->ve_chn, initial_push_count,
			initial_pop_count, expected_slices, initial_reg94);
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
		return DRV_ERR_VENC_BUSY;
	}
	DRV_VENC_INFO("complete partial SBM frame on stop chn=%d encoded_slices=%u remaining_slices=%u push=%u expected=%u reg94=0x%08x\n",
		p_chn_handle->ve_chn, initial_pop_count,
		expected_slices - initial_pop_count, initial_push_count,
		expected_slices, initial_reg94);

	reg14 = vc_lite_mmu_read_reg(REG_SBM, 0x14);
	vc_lite_mmu_write_reg(REG_SBM, 0x14, reg14 | 0x1);
	osal_mutex_unlock(&p_sbm_handle->sbm_mutex);

	for (wait_ms = 0; wait_ms < VENC_SBM_STOP_DUMMY_TIMEOUT_MS; wait_ms++) {
		if (osal_mutex_lock(&p_sbm_handle->sbm_mutex) != 0) {
			DRV_VENC_ERR("can not lock sbm_mutex chn=%d\n",
				p_chn_handle->ve_chn);
			ret = DRV_ERR_VENC_BUSY;
			break;
		}

		if (!p_chn_handle->is_encoding ||
		    p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN) {
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
			break;
		}

		reg94 = vc_lite_mmu_read_reg(REG_SBM, 0x94);
		push_count = reg94 & 0x3f;
		pop_count = (reg94 >> 16) & 0x3f;

		if (pop_count == expected_slices) {
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
			break;
		}

		if (pop_count > expected_slices) {
			DRV_VENC_ERR("SBM stop dummy over-consumed chn=%d reg94=0x%08x pop=%u expected=%u\n",
				p_chn_handle->ve_chn, reg94, pop_count,
				expected_slices);
			ret = DRV_ERR_VENC_BUSY;
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
			break;
		}

		if (push_count == pop_count) {
			reg14 = vc_lite_mmu_read_reg(REG_SBM, 0x14);
			vc_lite_mmu_write_reg(REG_SBM, 0x14, reg14 | 0x4);
		}
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
		osal_msleep(1);
	}

	if (wait_ms >= VENC_SBM_STOP_DUMMY_TIMEOUT_MS) {
		DRV_VENC_ERR("SBM stop dummy completion timeout chn=%d expected=%u reg94=0x%08x\n",
			p_chn_handle->ve_chn, expected_slices,
			vc_lite_mmu_read_reg(REG_SBM, 0x94));
		ret = DRV_ERR_VENC_BUSY;
	}

	if (osal_mutex_lock(&p_sbm_handle->sbm_mutex) == 0) {
		int validate_ret;
		u32 final_reg94 = 0;

		reg14 = vc_lite_mmu_read_reg(REG_SBM, 0x14);
		vc_lite_mmu_write_reg(REG_SBM, 0x14, reg14 & ~0x1);
		if (ret == 0) {
			validate_ret = venc_encoder_validate_sbm_complete(
				p_chn_handle, expected_slices, &final_reg94);
			if (validate_ret != 0) {
				DRV_VENC_ERR("SBM stop frame incomplete chn=%d ret=%d reg94=0x%08x expected=%u\n",
					p_chn_handle->ve_chn, validate_ret,
					final_reg94, expected_slices);
				ret = DRV_ERR_VENC_BUSY;
			}
		}
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
	} else {
		DRV_VENC_ERR("can not lock sbm_mutex to disable dummy chn=%d\n",
			p_chn_handle->ve_chn);
		ret = DRV_ERR_VENC_BUSY;
	}
	if (ret == 0)
		DRV_VENC_INFO("SBM stop dummy completion done chn=%d expected=%u reg94=0x%08x\n",
			p_chn_handle->ve_chn, expected_slices,
			vc_lite_mmu_read_reg(REG_SBM, 0x94));

	return ret;
}

static int venc_wait_get_stream_ready(venc_chn_context *p_chn_handle,
	int s32_milli_sec)
{
	int ret;
	int wait_ms = s32_milli_sec;
	VENC_CHN_STATE chn_state;
	u32 left_stream_frames;

	if (wait_ms == 0)
		wait_ms = VENC_ASYNC_STREAM_WAIT_TIMEOUT_MS;

	/*
	 * Deferred backends keep GetStream asynchronous: wait on vc_drv's
	 * stream-ready accounting first, without taking the backend stream lock.
	 */
	if (venc_defer_stream_ready(p_chn_handle) &&
	    !get_stream_condition(p_chn_handle)) {
		if (wait_ms < 0) {
			ret = osal_wait_interruptible(&p_chn_handle->wait_queue,
				get_stream_condition, p_chn_handle);
			if (ret < 0)
				return DRV_ERR_VENC_BUSY;
		} else {
			ret = osal_wait_timeout_interruptible(&p_chn_handle->wait_queue,
				get_stream_condition, p_chn_handle, wait_ms);
			if (ret <= 0)
				return DRV_ERR_VENC_BUSY;
		}
	}

	chn_state = p_chn_handle->p_chn_vars->chn_state;
	left_stream_frames =
		p_chn_handle->p_chn_vars->chn_status.u32_left_stream_frames;

	if (chn_state == VENC_CHN_STATE_ERR_EXIT)
		return DRV_ERR_VENC_EXIST;

	/*
	 * StopRecvFrame may have completed the last SBM picture with dummy
	 * slices.  Keep those already-published streams retrievable, while a
	 * stopped channel with no ready stream remains unavailable.
	 */
	if (chn_state != VENC_CHN_STATE_START_ENC &&
	    (!venc_defer_stream_ready(p_chn_handle) ||
	     chn_state != VENC_CHN_STATE_STOP_ENC || !left_stream_frames))
		return DRV_ERR_VENC_BUSY;

	if (venc_defer_stream_ready(p_chn_handle) && !left_stream_frames)
		return DRV_ERR_VENC_BUSY;

	if (!venc_defer_stream_ready(p_chn_handle))
		return 0;
	if (get_stream_condition(p_chn_handle))
		return 0;

	if (wait_ms < 0) {
		ret = osal_wait_interruptible(&p_chn_handle->wait_queue,
			get_stream_condition, p_chn_handle);
		if (ret < 0)
			return DRV_ERR_VENC_BUSY;
	} else {
		ret = osal_wait_timeout_interruptible(&p_chn_handle->wait_queue,
			get_stream_condition, p_chn_handle, wait_ms);
		if (ret <= 0)
			return DRV_ERR_VENC_BUSY;
	}

	if (!get_stream_condition(p_chn_handle))
		return DRV_ERR_VENC_BUSY;

	return 0;
}

static void venc_drop_stale_stream_ready(venc_chn_context *p_chn_handle,
	const char *reason)
{
	venc_chn_vars *p_chn_vars;
	venc_chn_status_s *p_chn_stat;
	bool was_async_full;
	bool stream_dropped = false;

	if (!p_chn_handle || !p_chn_handle->p_chn_vars ||
	    !venc_defer_stream_ready(p_chn_handle))
		return;

	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_stat = &p_chn_vars->chn_status;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return;
	}
	was_async_full = venc_async_stream_ready_full(p_chn_handle);
	if (p_chn_stat->u32_left_stream_frames) {
		p_chn_stat->u32_left_stream_frames--;
		stream_dropped = true;
		DRV_VENC_WARN("drop stale deferred stream ready chn=%d reason=%s left=%u\n",
			p_chn_handle->ve_chn, reason ? reason : "unknown",
			p_chn_stat->u32_left_stream_frames);
	}
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (stream_dropped && was_async_full)
		venc_kick_async_stream_slot_waiters(p_chn_handle,
			"drop-stale-stream-ready");
}

static int venc_stop_recvframe_locked(venc_chn ve_chn)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_vb_ctx_s *p_vb_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_sbm_context *p_sbm_handle = NULL;
	enum venc_bound_input_mode route_mode;
	bool was_sbm_bound;
	bool was_frame_bound;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	if (!p_chn_handle) {
		DRV_VENC_ERR("get p_chn_handle fail %d\n", ve_chn);
		return -1;
	}

	p_chn_vars = p_chn_handle->p_chn_vars;
	p_vb_enc_ctx = p_chn_handle->p_vb_enc_ctx;
	route_mode = venc_channel_route_mode(ve_chn);
	was_sbm_bound = route_mode == VENC_BOUND_SBM;
	was_frame_bound = route_mode == VENC_BOUND_FRAME ||
		(route_mode == VENC_BOUND_NONE && p_vb_enc_ctx->curr_bind_mode == 1);
	venc_route_log_state("stop-recv-enter", ve_chn);
	DRV_VENC_INFO("stop recv route mode chn=%d route=%s bind=%u sbm_state=%u encoding=%u stream_pending=%u\n",
		ve_chn, venc_bound_mode_name(route_mode),
		p_vb_enc_ctx->curr_bind_mode, p_chn_handle->sbm_state,
		p_chn_handle->is_encoding, p_chn_handle->bind_stream_pending);

	if (route_mode == VENC_BOUND_NONE && p_vb_enc_ctx->curr_bind_mode == 0) {
		int serial_ret;

		p_chn_handle->chn_enable = 0;
		osal_wait_wakeup(&p_chn_handle->wait_queue);

		if (p_chn_handle->is_encoding ||
		    p_chn_handle->unbind_hw_locked) {
			ret = osal_wait_timeout_interruptible(
				&p_chn_handle->wait_frm_done,
				wait_frm_condition, p_chn_handle,
				SBM_WAIT_TIMEOUT_DELAY);
			if (ret <= 0) {
				DRV_VENC_ERR("unbind frame done timeout chn=%d\n",
					ve_chn);
				return DRV_ERR_VENC_BUSY;
			}
		}

		serial_ret = venc_encoder_set_unbind_serial_mode(
			p_chn_handle, false);
		if (serial_ret != 0)
			DRV_VENC_ERR("disable %s unbind serial mode failed chn=%d ret=%d\n",
				venc_encoder_name(p_chn_handle), ve_chn,
				serial_ret);
		ret = serial_ret;
		if (ret == 0)
			venc_drop_undelivered_ready_stream(p_chn_handle,
				"unbind-stop");
	}

	if (was_frame_bound) {
		venc_fbm_context *fbm_ctx = get_fbm_ctx();

		/* Stop accepting new input before waiting for the current backend
		 * frame or its userspace stream release. Do not hold fbm_mutex
		 * while waiting: the worker needs that mutex to finish the frame. */
		if (fbm_ctx)
			osal_mutex_lock(&fbm_ctx->fbm_mutex);
		p_chn_handle->chn_enable = 0;
		osal_wait_wakeup(&p_chn_handle->wait_queue);
		if (fbm_ctx)
			osal_mutex_unlock(&fbm_ctx->fbm_mutex);
		ret = osal_wait_timeout_interruptible(&p_chn_handle->wait_frm_done,
				wait_frm_condition,
				p_chn_handle,
				SBM_WAIT_TIMEOUT_DELAY);
		if (ret <= 0) {
			DRV_VENC_ERR("bind frame done timeout chn=%d\n", ve_chn);
			return DRV_ERR_VENC_BUSY;
		}
		p_vb_enc_ctx->curr_bind_mode = 0;

		{
			const struct venc_encoder_ops *ops =
				venc_encoder_ops(p_chn_handle);
			int disable_ret = 0;

			if (ops && ops->disable_bind_mode)
				disable_ret = ops->disable_bind_mode(p_chn_handle);
			if (!disable_ret && p_chn_handle->bind_stream_pending) {
				p_chn_handle->bind_stream_pending = 0;
				p_chn_handle->is_encoding = 0;
				osal_wait_wakeup(&p_chn_handle->wait_frm_done);
				if (fbm_ctx)
					osal_wait_wakeup(&fbm_ctx->vb_wait);
			}
			if (disable_ret != 0)
				DRV_VENC_ERR("disable %s bind mode failed, ret=%d\n",
					venc_encoder_name(p_chn_handle), disable_ret);
			if (disable_ret == 0)
				venc_drop_undelivered_ready_stream(p_chn_handle,
					"bind-stop");
		}
		DRV_VENC_INFO("fbm thread end\n");
		ret = 0;
	}
	p_sbm_handle = get_sbm_ctx();
	if (p_sbm_handle &&
		p_sbm_handle->p_sbm_enc_thread &&
		p_chn_handle->sbm_state != VENC_SBM_STATE_CHN_CLOSED) {
		int pending_dropped = 0;
		int complete_ret = 0;

		if (was_sbm_bound) {
			complete_ret = venc_sbm_complete_frame_for_stop(
				p_chn_handle);
			if (complete_ret != 0)
				return complete_ret;
		}

		osal_mutex_lock(&p_sbm_handle->sbm_mutex);
		osal_spin_lock(&p_sbm_handle->sbm_spin);
		p_chn_handle->chn_enable = 0;
		if (p_sbm_handle->pending_sbm_chn == ve_chn) {
			p_sbm_handle->sbm_start_pending = 0;
			p_sbm_handle->sbm_start_ready = 0;
			pending_dropped = 1;
		}
		osal_spin_unlock(&p_sbm_handle->sbm_spin);
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);

		if (pending_dropped)
			venc_encoder_sbm_priority_clear(ve_chn);
		osal_wait_wakeup(&p_chn_handle->wait_queue);
		poll_wake_sbm_waitting();
		ret = osal_wait_timeout_interruptible(&p_chn_handle->wait_frm_done,
				wait_frm_condition,
				p_chn_handle,
				SBM_WAIT_TIMEOUT_DELAY);
		if (ret <= 0)
			DRV_VENC_ERR("SBM frame done timeout chn=%d\n", ve_chn);
		if (ret <= 0)
			return DRV_ERR_VENC_BUSY;
		/* A successful wait returns the remaining jiffies, not a VENC status. */
		ret = 0;

		if (was_sbm_bound) {
			const struct venc_encoder_ops *ops =
				venc_encoder_ops(p_chn_handle);
			int disable_ret;

			p_vb_enc_ctx->curr_bind_mode = 0;
			disable_ret = set_sbm_enable(p_chn_handle, 0);
			if (disable_ret != 0) {
				DRV_VENC_ERR("disable %s SBM failed chn=%d ret=%d\n",
					venc_encoder_name(p_chn_handle), ve_chn,
					disable_ret);
				return disable_ret;
			}

			disable_ret = 0;
			if (ops && ops->disable_bind_mode)
				disable_ret = ops->disable_bind_mode(p_chn_handle);
			if (disable_ret != 0) {
				DRV_VENC_ERR("disable %s bind mode after SBM failed chn=%d ret=%d\n",
					venc_encoder_name(p_chn_handle), ve_chn,
					disable_ret);
				return disable_ret;
			}
		}
	}
	p_chn_vars->chn_state = VENC_CHN_STATE_STOP_ENC;
	set_chn_status(ve_chn, VENC_CHN_STATE_STOP_ENC);
	osal_wait_wakeup(&p_chn_handle->wait_queue);
	venc_route_release(ve_chn);
	venc_route_log_state("stop-recv-exit", ve_chn);
	DRV_VENC_INFO("stop receive ok\n");
	return ret;
}

int drv_venc_stop_recvframe(venc_chn ve_chn)
{
	int ret;

	if (!g_venc_chns_ctx)
		return -1;

	osal_mutex_lock(&g_venc_chns_ctx->stop_mutex);
	ret = venc_stop_recvframe_locked(ve_chn);
	osal_mutex_unlock(&g_venc_chns_ctx->stop_mutex);
	return ret;
}

static int venc_notify_vpss_pipeline_stop(u8 vpss_grp)
{
	struct vpss_pipeline_stop_info stop_info = {
		.vpss_grp = vpss_grp,
	};
	struct base_exe_m_cb exe_cb = {
		.callee = E_MODULE_VPSS,
		.caller = E_MODULE_VCODEC,
		.cmd_id = VPSS_CB_PIPELINE_STOP,
		.data = &stop_info,
	};
	int ret;

	ret = base_exe_module_cb(&exe_cb);
	if (ret != 0)
		DRV_VENC_ERR("VPSS pipeline stop failed grp=%u ret=%d\n",
			vpss_grp, ret);
	return ret;
}

int drv_venc_pipeline_stop(u8 vpss_grp, u8 vpss_chn, bool stop_vpss)
{
	int active_sbm_routes = 0;
	int ret = 0;
	int i;

	if (g_venc_chns_ctx) {
		osal_mutex_lock(&g_venc_chns_ctx->route_mutex);
		for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
			struct venc_source_route *route =
				&g_venc_chns_ctx->route_table[i];

			if (!route->running || route->mode != VENC_BOUND_SBM ||
			    route->vpss_grp != vpss_grp)
				continue;
			if (vpss_chn != VENC_PIPELINE_STOP_ALL_CHN &&
			    route->vpss_chn != vpss_chn)
				continue;
			active_sbm_routes++;
		}
		osal_mutex_unlock(&g_venc_chns_ctx->route_mutex);
	}

	/*
	 * Without stop_vpss this callback is an ownership probe used by VPSS.
	 * A positive return means an encoder route still references the shared
	 * SBM ring; it does not stop or wait for that encoder route.
	 */
	if (!stop_vpss)
		return active_sbm_routes;

	DRV_VENC_INFO("SBM pipeline stop begin grp=%u chn=%u stop_vpss=%u\n",
		vpss_grp, vpss_chn, !!stop_vpss);

	/*
	 * VENC owns its channel lifecycle.  An upstream stop is only a
	 * notification; a partially encoded SBM picture is completed with dummy
	 * slices when VENC itself calls StopRecvFrame.
	 */
	if (stop_vpss) {
		ret = venc_notify_vpss_pipeline_stop(vpss_grp);
		if (ret != 0)
			DRV_VENC_ERR("VPSS pipeline stop failed grp=%u ret=%d\n",
				vpss_grp, ret);
	}

	DRV_VENC_INFO("SBM pipeline stop end grp=%u chn=%u ret=%d\n",
		vpss_grp, vpss_chn, ret);
	return ret;
}

/**
 * @brief Query the current channel status of encoder
 * @param[in] ve_chn VENC Channel Number.
 * @param[out] pst_status Current channel status of encoder
 * @retval 0 Success
 * @retval Non-0 Failure, Please see the error code table
 */
int drv_venc_query_status(venc_chn ve_chn, venc_chn_status_s *pst_status)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_attr_s *p_venc_attr = NULL;
	venc_chn_status_s *p_chn_stat = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_chn_attr_s *p_chn_attr = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_attr = p_chn_handle->p_chn_attr;
	p_chn_stat = &p_chn_vars->chn_status;
	p_venc_attr = &p_chn_attr->st_venc_attr;

	osal_memcpy(pst_status, p_chn_stat, sizeof(venc_chn_status_s));
	pst_status->u32_cur_packs = _drv_get_num_packs(p_venc_attr->en_type);

	return ret;
}
int drv_venc_send_frame_ex(venc_chn ve_chn,
				 const user_frame_info_s *pst_user_frame,
				 int s32_milli_sec)
{
	const video_frame_info_s *pst_frame = &pst_user_frame->st_user_frame;
	struct user_rc_info_s user_rc_info, *puri = &user_rc_info;
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	int ret = 0;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_enc_ctx = &p_chn_handle->enc_ctx;

	osal_memcpy(&p_chn_vars->st_user_rc_info, &pst_user_frame->st_user_rc_info,
		   sizeof(user_rc_info_s));

	puri->map_mode = p_chn_vars->st_user_rc_info.map_mode;
	puri->u64_qp_map_phy_addr = p_chn_vars->st_user_rc_info.u64_qp_map_phy_addr;
	puri->u64_ai_map_phy_addr = p_chn_vars->st_user_rc_info.u64_ai_map_phy_addr;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_USER_RC_INFO,
					 (void *)puri);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0) {
		DRV_VENC_ERR("DRV_H26X_OP_SET_USER_RC_INFO, %X\n", ret);
		return ret;
	}

	ret = drv_venc_send_frame(ve_chn, pst_frame, s32_milli_sec);

	return ret;
}


/**
 * @brief Get encoded bitstream
 * @param[in] ve_chn VENC Channel Number.
 * @param[out] pst_stream pointer to video_frame_info_s.
 * @param[in] s32_milli_sec TODO VENC
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_get_stream(venc_chn ve_chn, venc_stream_s *pst_stream,
			   int s32_milli_sec)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	uint64_t get_stream_e;
	venc_chn_attr_s *p_chn_attr;
	unsigned int ready_before_get = 0;

	if (!pst_stream)
		return DRV_ERR_VENC_NULL_PTR;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_attr = p_chn_handle->p_chn_attr;

	if (p_chn_handle->b_sb_skip_frm == 1) {
		//DRV_VENC_ERR("SbSkipFrm\n");
		return DRV_ERR_VENC_BUSY;
	}

	if (p_chn_vars->chn_state == VENC_CHN_STATE_ERR_EXIT)
		return DRV_ERR_VENC_EXIST;

	ret = venc_wait_get_stream_ready(p_chn_handle, s32_milli_sec);
	if (ret != 0)
		return ret;

	ready_before_get = p_chn_vars->chn_status.u32_left_stream_frames;

	pst_stream->pst_pack = osal_vmalloc(sizeof(venc_pack_s) *
			_drv_get_num_packs(p_chn_attr->st_venc_attr.en_type));
	if (pst_stream->pst_pack == NULL)
		return DRV_ERR_VENC_NOMEM;

	ret = p_enc_ctx->base.get_stream(p_enc_ctx, pst_stream, s32_milli_sec);
	if (ret != 0) {
		if ((s32_milli_sec >= 0) && (ret == DRV_ERR_VENC_BUSY)) {
			//none block mode: timeout
			DRV_VENC_DBG("Non-blcok mode timeout\n");
		} else {
			//block mode
			if (ret != DRV_ERR_VENC_EMPTY_STREAM_FRAME &&
				ret != DRV_ERR_VENC_GET_STREAM_END)
				DRV_VENC_INFO("get_stream, ret = %d\n", ret);
		}

		osal_vfree(pst_stream->pst_pack);
		pst_stream->pst_pack = NULL;
		/*
		 * DRV_ERR_VENC_BUSY is the timeout path: the VPU may still be
		 * consuming the current SBM source buffer.  Other errors have
		 * already left the backend's get-stream state, so do not leave the
		 * SBM channel permanently marked as busy.
		 */
		if (ret != DRV_ERR_VENC_BUSY)
			venc_sbm_frame_done(p_chn_handle);
		if (ret != DRV_ERR_VENC_BUSY)
			venc_encoder_stream_released(p_chn_handle);
		if (venc_defer_stream_ready(p_chn_handle) && ready_before_get &&
		    ret == DRV_ERR_VENC_EMPTY_STREAM_FRAME)
			venc_drop_stale_stream_ready(p_chn_handle,
				"deferred-ready-count-mismatch");
		return ret;
	}

	ret = _drv_process_result(p_chn_handle, pst_stream);
	if (ret != 0) {
		int release_status = 0;

		DRV_VENC_ERR("(chn %d) _drv_process_result fail\n", ve_chn);
		if (p_enc_ctx->base.release_stream)
			release_status = p_enc_ctx->base.release_stream(p_enc_ctx,
								 pst_stream);
		if (release_status != 0)
			DRV_VENC_ERR("release stream after result processing failure "
				     "failed, ret=%d\n", release_status);
		osal_vfree(pst_stream->pst_pack);
		pst_stream->pst_pack = NULL;
		venc_sbm_frame_done(p_chn_handle);
		venc_encoder_stream_released(p_chn_handle);
		return ret;
	}
	get_stream_e = _drv_get_current_time();
	p_chn_vars->total_time += (get_stream_e - p_chn_vars->u64_time_send_frame);

	_drv_update_chn_status(p_chn_handle);
	if (venc_defer_stream_ready(p_chn_handle) &&
	    p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN &&
	    !p_chn_handle->bind_stream_pending)
		_drv_update_venc_irq_time(p_chn_handle,
			_drv_get_current_time_us());
	DRV_VENC_INFO("get stream ok chn=%d gen=%u seq=%u packs=%u bytes=%u bind_pending=%u sbm_state=%u\n",
		ve_chn, venc_route_generation(ve_chn),
		pst_stream->u32_seq, pst_stream->u32_pack_count,
		venc_stream_total_len(pst_stream), p_chn_handle->bind_stream_pending,
		p_chn_handle->sbm_state);

	/*
	 * Legacy SBM reaches final hardware completion through get_stream().
	 * Deferred SBM is completed by the backend wait hook before ownership is
	 * published, so GetStream only transfers bitstream ownership.
	 */
	if (p_chn_handle->sbm_state == VENC_SBM_STATE_FRM_RUN &&
	    !venc_defer_stream_ready(p_chn_handle)) {
		venc_sbm_context *p_sbm_handle = get_sbm_ctx();

		/* Make the next PUSH consumable before releasing VPSS. */
		venc_sbm_frame_done(p_chn_handle);
		venc_sbm_owner_mark_hw_done(ve_chn);
		/*
		 * Completion belongs to the channel whose stream was just
		 * collected. curr_sbm_chn is only a routing hint for the shared
		 * PUSH IRQ and may already have been overwritten by another VPSS
		 * callback when GetStream runs.
		 */
		if (p_sbm_handle) {
			venc_chn done_chn = ve_chn;

			vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
			VENC_SBM_DUMP("next-frame-irq-armed", ve_chn);
			venc_sbm_owner_mark_vpss_done(ve_chn);
			venc_cb_vpss_sbm_frm_done((void *)&done_chn);
		}
	}
	return ret;
}

int drv_venc_release_stream(venc_chn ve_chn, venc_stream_s *pst_stream)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;

	if (!pst_stream)
		return DRV_ERR_VENC_NULL_PTR;

	if (pst_stream->u32_pack_count > MAX_NUM_PACKS)
		return DRV_ERR_VENC_ILLEGAL_PARAM;

	if (pst_stream->u32_pack_count != 0 && !pst_stream->pst_pack)
		return DRV_ERR_VENC_NULL_PTR;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;

	ret = p_enc_ctx->base.release_stream(p_enc_ctx, pst_stream);
	if (ret != 0) {
		DRV_VENC_ERR("release_stream, ret = %d\n", ret);
		return ret;
	}

	/*
	 * A deferred backend stream slot is released only after userspace returns
	 * the bitstream. The backend hook wakes the next bound submission.
	 */
	venc_encoder_stream_released(p_chn_handle);
	DRV_VENC_INFO("release stream ok chn=%d gen=%u seq=%u packs=%u bind_pending=%u sbm_state=%u\n",
		ve_chn, venc_route_generation(ve_chn),
		pst_stream->u32_seq, pst_stream->u32_pack_count,
		p_chn_handle->bind_stream_pending, p_chn_handle->sbm_state);
	venc_route_log_state("release-stream", ve_chn);

	p_chn_vars->frame_idx++;

	if (p_chn_handle->jpg_frm_skip_cnt)
		p_chn_handle->jpg_frm_skip_cnt--;

	return ret;
}


/**
 * @brief Send encoder module parameters
 * @param[in] venc_param_mod_s.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_set_modparam(const venc_param_mod_s *pstmod_param)
{
	int ret = 0;
	venc_context *p_venc_handle;
	unsigned int *p_user_data_max_len;
	drv_venc_param_mod_s *p_mod_param = NULL;

	if (pstmod_param == NULL) {
		DRV_VENC_ERR("pstmod_param NULL !\n");
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	}

	ret = _drv_venc_init_ctx_handle();
	if (ret != 0) {
		DRV_VENC_ERR("drv_venc_set_modparam  init failure\n");
		return ret;
	}
	p_venc_handle = get_chns_ctx();
	p_mod_param = get_param_mod_ctx();
	if (p_mod_param == NULL || p_venc_handle == NULL) {
		DRV_VENC_ERR(
			"drv_venc_set_modparam venc_context global handle not create\n");
		return DRV_ERR_VENC_NULL_PTR;
	} else {
		if (pstmod_param->en_venc_mod_type == MODTYPE_H264E) {
			osal_memcpy(&p_mod_param->st_h264e_mod_param,
				   &pstmod_param->st_h264e_mod_param,
				   sizeof(venc_mod_h264e_s));

			p_user_data_max_len =
				&(p_mod_param->st_h264e_mod_param
					  .u32_user_data_max_len);
			*p_user_data_max_len =
				MIN(*p_user_data_max_len, USERDATA_MAX_LIMIT);
		} else if (pstmod_param->en_venc_mod_type == MODTYPE_H265E) {
			osal_memcpy(&p_mod_param->st_h265e_mod_param,
				   &pstmod_param->st_h265e_mod_param,
				   sizeof(venc_mod_h265e_s));

			p_user_data_max_len =
				&(p_venc_handle->mod_param.st_h265e_mod_param
					  .u32_user_data_max_len);
			*p_user_data_max_len =
				MIN(*p_user_data_max_len, USERDATA_MAX_LIMIT);
		} else if (pstmod_param->en_venc_mod_type == MODTYPE_JPEGE) {
			ret = _drv_venc_check_jpege_format(
				&pstmod_param->st_jpege_mod_param);
			if (ret != 0) {
				DRV_VENC_ERR(
					"drv_venc_set_modparam  JPEG marker order error\n");
				return ret;
			}
			osal_memcpy(&p_venc_handle->mod_param.st_jpege_mod_param,
				   &pstmod_param->st_jpege_mod_param,
				   sizeof(venc_mod_jpege_s));
			_drv_venc_config_jpege_format(
				&p_venc_handle->mod_param.st_jpege_mod_param);
		}
	}

	return ret;
}

/**
 * @brief Get encoder module parameters
 * @param[in] venc_param_mod_s.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_get_modparam(venc_param_mod_s *pstmod_param)
{
	int ret;
	drv_venc_param_mod_s *p_mod_param = NULL;

	if (pstmod_param == NULL) {
		DRV_VENC_ERR("pstmod_param NULL !\n");
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	}

	ret = _drv_venc_init_ctx_handle();
	if (ret != 0) {
		DRV_VENC_ERR("drv_venc_get_modparam  init failure\n");
		return ret;
	}

	p_mod_param = get_param_mod_ctx();
	if (p_mod_param == NULL) {
		DRV_VENC_ERR(
			"drv_venc_get_modparam venc_context global handle not create\n");
		return DRV_ERR_VENC_NULL_PTR;

	} else {
		if (pstmod_param->en_venc_mod_type == MODTYPE_H264E) {
			osal_memcpy(&pstmod_param->st_h264e_mod_param,
				   &p_mod_param->st_h264e_mod_param,
				   sizeof(venc_mod_h264e_s));
		} else if (pstmod_param->en_venc_mod_type == MODTYPE_H265E) {
			osal_memcpy(&pstmod_param->st_h265e_mod_param,
				   &p_mod_param->st_h265e_mod_param,
				   sizeof(venc_mod_h265e_s));
		} else if (pstmod_param->en_venc_mod_type == MODTYPE_JPEGE) {
			osal_memcpy(&pstmod_param->st_jpege_mod_param,
				   &p_mod_param->st_jpege_mod_param,
				   sizeof(venc_mod_jpege_s));
		}
	}

	return 0;
}

/**
 * @brief encoder module attach vb buffer
 * @param[in] ve_chn VENC Channel Number.
 * @param[in] pst_pool venc_chn_pool_s.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_attach_vbpool(venc_chn ve_chn, const venc_chn_pool_s *pst_pool)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	drv_venc_param_mod_s *p_mod_param = NULL;
	vb_source_e vb_source = VB_SOURCE_COMMON;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_mod_param = get_param_mod_ctx();
	if (pst_pool == NULL) {
		DRV_VENC_ERR("pst_pool = NULL\n");
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	}

	if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_JPEG ||
		p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_MJPEG) {
		DRV_VENC_ERR("Not support Picture type\n");
		return DRV_ERR_VENC_NOT_SUPPORT;

	} else if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264)
		vb_source = p_mod_param->st_h264e_mod_param
					.en_h264e_vb_source;
	else if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265)
		vb_source = p_mod_param->st_h265e_mod_param
					.en_h265e_vb_source;

	if (vb_source != VB_SOURCE_USER) {
		DRV_VENC_ERR("Not support vb_source:%d\n", vb_source);
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	p_chn_handle->p_chn_vars->b_has_vb_pool = 1;
	p_chn_handle->p_chn_vars->vbpool = *pst_pool;

	return 0;
}

/**
 * @brief encoder module detach vb buffer
 * @param[in] ve_chn VENC Channel Number.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_detach_vbpool(venc_chn ve_chn)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_vars *p_chn_vars = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	if (p_chn_vars->b_has_vb_pool == 0) {
		DRV_VENC_ERR("ve_chn= %d vbpool not been attached\n", ve_chn);
		return DRV_ERR_VENC_NOT_SUPPORT;

	} else {
		if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265 ||
			(p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264)) {
#ifdef USE_VB_POOL
			int i = 0;

			for (i = 0; i < (int)p_chn_vars->frm_num; i++) {
				vb_blk blk;
				blk = vb_phys_addr2handle(
					p_chn_vars->frm_array[i].phy_addr);
				if (blk != VB_INVALID_HANDLE)
					vb_release_block(blk);
			}
#endif
		} else {
			DRV_VENC_ERR("Not Support Type with b_has_vb_pool on\n");
			return DRV_ERR_VENC_NOT_SUPPORT;
		}

		p_chn_vars->b_has_vb_pool = 0;
	}

	return 0;
}

/**
 * @brief Send one frame to encode
 * @param[in] ve_chn VENC Channel Number.
 * @param[in] pst_frame pointer to video_frame_info_s.
 * @param[in] s32_milli_sec TODO VENC
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_send_frame(venc_chn ve_chn, const video_frame_info_s *pst_frame,
			   int s32_milli_sec)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_chn_status_s *p_chn_stat = NULL;
	int i = 0;
	bool unbind_hw_owned = false;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}
	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_chn_stat = &p_chn_vars->chn_status;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	if (p_chn_vars->chn_state == VENC_CHN_STATE_SUSPEND) {
		osal_mutex_unlock(&p_chn_handle->chn_mutex);
		if (p_chn_handle->sbm_state == VENC_SBM_STATE_FRM_RUN) {
			DRV_VENC_ERR("VENC_CHN_STATE_SUSPEND drop frame\n");
			sbm_venc_side_drop_one_frm(ve_chn,  &p_chn_handle->st_sbm_setting);
		}
		return DRV_ERR_VENC_BUSY;
	}
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (p_chn_vars->chn_state != VENC_CHN_STATE_START_ENC)
		return DRV_ERR_VENC_INIT;

	if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264 ||
		p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265) {
		if (pst_frame->video_frame.pixel_format != PIXEL_FORMAT_NV12 &&
			pst_frame->video_frame.pixel_format != PIXEL_FORMAT_NV21 &&
			pst_frame->video_frame.pixel_format != PIXEL_FORMAT_YUV_PLANAR_420) {
			DRV_VENC_ERR("h26x input must be YUV420P, NV12 or NV21\n");
			return DRV_ERR_VENC_ILLEGAL_PARAM;
		}
	}

	/* Start latency measurement at SendFrame entry; deferred paths finish later. */
	p_chn_vars->u64_time_send_frame_us = _drv_get_current_time_us();

	if (p_chn_vars->b_send_first_frm == 0) {
		unsigned char b_cbcr_interleave = 0;
		unsigned char b_nv21 = 0;
		int pixel_format_ret;

		switch (pst_frame->video_frame.pixel_format) {
		case PIXEL_FORMAT_NV12:
			b_cbcr_interleave = 1;
			b_nv21 = 0;
			break;
		case PIXEL_FORMAT_NV16:
		case PIXEL_FORMAT_NV61:
			b_cbcr_interleave = 1;
			b_nv21 = 0;
			break;
		case PIXEL_FORMAT_NV21:
			b_cbcr_interleave = 1;
			b_nv21 = 1;
			break;
		case PIXEL_FORMAT_YUV_PLANAR_420:
		default:
			b_cbcr_interleave = 0;
			b_nv21 = 0;
			break;
		}

		DRV_VENC_DBG("CHROMA_DIAG first input: chn=%d format=%d size=%ux%u "
			"phy=%llx/%llx/%llx stride=%u/%u/%u interleave=%u nv21=%u\n",
			ve_chn, pst_frame->video_frame.pixel_format,
			pst_frame->video_frame.width, pst_frame->video_frame.height,
			(unsigned long long)pst_frame->video_frame.phyaddr[0],
			(unsigned long long)pst_frame->video_frame.phyaddr[1],
			(unsigned long long)pst_frame->video_frame.phyaddr[2],
			pst_frame->video_frame.stride[0],
			pst_frame->video_frame.stride[1],
			pst_frame->video_frame.stride[2],
			b_cbcr_interleave, b_nv21);
		pixel_format_ret = _drv_venc_set_pixelformat(
			ve_chn, pst_frame->video_frame.pixel_format,
			b_cbcr_interleave, b_nv21);
		DRV_VENC_DBG("CHROMA_DIAG set input format: chn=%d ret=%d\n",
			ve_chn, pixel_format_ret);
		p_chn_vars->first_pixel_format =
			pst_frame->video_frame.pixel_format;
		p_chn_vars->b_send_first_frm = 1;
	} else {
		if (p_chn_vars->first_pixel_format !=
			pst_frame->video_frame.pixel_format) {
			if (p_chn_handle->p_chn_attr->st_venc_attr.en_type ==
					PT_H264 ||
				p_chn_handle->p_chn_attr->st_venc_attr.en_type ==
					PT_H265) {
				DRV_VENC_ERR("Input en_pixel_format change\n");
				p_chn_vars->u64_time_send_frame_us = 0;
				return DRV_ERR_VENC_ILLEGAL_PARAM;
			}
		}
	}

	if (venc_unbind_direct_serial_hw(p_chn_handle)) {
		if (p_chn_handle->is_encoding) {
			p_chn_vars->u64_time_send_frame_us = 0;
			return DRV_ERR_VENC_BUSY;
		}

		ret = venc_encoder_lock_frame_hw(p_chn_handle,
			"unbind-frame");
		if (ret != 0) {
			p_chn_vars->u64_time_send_frame_us = 0;
			return ret;
		}

		if (p_chn_vars->chn_state != VENC_CHN_STATE_START_ENC ||
		    !p_chn_handle->chn_enable) {
			venc_encoder_unlock_hw(p_chn_handle,
				"unbind-frame-stopped");
			p_chn_vars->u64_time_send_frame_us = 0;
			return DRV_ERR_VENC_INIT;
		}

		ret = venc_encoder_set_unbind_serial_mode(p_chn_handle, true);
		if (ret != 0) {
			venc_encoder_unlock_hw(p_chn_handle,
				"unbind-frame-mode-fail");
			p_chn_vars->u64_time_send_frame_us = 0;
			return ret;
		}

		p_chn_handle->unbind_hw_locked = 1;
		p_chn_handle->is_encoding = 1;
		unbind_hw_owned = true;
	}

	for (i = 0; i < 3; i++)
		p_chn_vars->stride[i] = pst_frame->video_frame.stride[i];

	p_chn_vars->send_frm_cnt++;
	p_chn_vars->total_frm_send++;
	ret = _drv_set_venc_chnattr_to_proc(ve_chn, pst_frame);
	if (ret != 0) {
		DRV_VENC_ERR("(chn %d) _drv_set_venc_chnattr_to_proc fail\n", ve_chn);
		p_chn_vars->u64_time_send_frame_us = 0;
		goto unbind_hw_done;
	}
	p_chn_vars->u64_time_send_frame = _drv_get_current_time();
	if (p_enc_ctx->base.b_vari_fps_en) {
		ret = _drv_check_fps(p_chn_handle, pst_frame);
		if (ret == DRV_ERR_VENC_STAT_VFPS_CHANGE) {
			p_chn_vars->b_attr_change = 1;
			ret = _drv_set_chn_attr(p_chn_handle);
			if (ret != 0) {
				DRV_VENC_ERR("drv_set_chn_attr, %d\n", ret);
				p_chn_vars->u64_time_send_frame_us = 0;
				goto unbind_hw_done;
			}
		} else if (ret < 0) {
			DRV_VENC_ERR("drv_check_fps, %d\n", ret);
			p_chn_vars->u64_time_send_frame_us = 0;
			goto unbind_hw_done;
		}
		DRV_VENC_INFO("send_frame chn=%d before enc_one_pic frame=%u timeout=%d\n",
			ve_chn, p_chn_vars->send_frm_cnt, s32_milli_sec);
		ret = p_enc_ctx->base.enc_one_pic(p_enc_ctx, pst_frame, s32_milli_sec);
		DRV_VENC_INFO("send_frame chn=%d after enc_one_pic frame=%u ret=%d\n",
			ve_chn, p_chn_vars->send_frm_cnt, ret);
		if (ret != 0 && ret != VC_ENC_SKIP_FRAME) {
			if (ret == DRV_ERR_VENC_BUSY)
				DRV_VENC_WARN("chn:%d enc_one_pic Error, VPU is busy\n", ve_chn);
			else
				DRV_VENC_ERR("chn:%d enc_one_pic Error, ret = %d\n",
					ve_chn, ret);
			p_chn_vars->u64_time_send_frame_us = 0;
			goto unbind_hw_done;
		}
		if (ret == VC_ENC_SKIP_FRAME)
			p_chn_vars->u64_time_send_frame_us = 0;
	} else {

		if (p_chn_vars->b_attr_change == 1) {
			ret = _drv_set_chn_attr(p_chn_handle);
			if (ret != 0) {
				DRV_VENC_ERR("drv_set_chn_attr, %d\n", ret);
				p_chn_vars->u64_time_send_frame_us = 0;
				goto unbind_hw_done;
			}
		}
		ret = _drv_check_frc(p_chn_handle);
		if (ret <= 0) {
			_drv_update_frc_src(p_chn_handle);
			if (p_chn_handle->sbm_state == VENC_SBM_STATE_FRM_RUN) {
				DRV_VENC_ERR("frc drop frame\n");
				sbm_venc_side_drop_one_frm(ve_chn,  &p_chn_handle->st_sbm_setting);
			}
			p_chn_vars->u64_time_send_frame_us = 0;
			ret = DRV_ERR_VENC_FRC_NO_ENC;
			goto unbind_hw_done;
		}
		DRV_VENC_INFO("send_frame chn=%d before enc_one_pic frame=%u timeout=%d\n",
			ve_chn, p_chn_vars->send_frm_cnt, s32_milli_sec);
		ret = p_enc_ctx->base.enc_one_pic(p_enc_ctx, pst_frame, s32_milli_sec);
		DRV_VENC_INFO("send_frame chn=%d after enc_one_pic frame=%u ret=%d\n",
			ve_chn, p_chn_vars->send_frm_cnt, ret);
		if (ret != 0 && ret != VC_ENC_SKIP_FRAME) {
			if (ret == DRV_ERR_VENC_FRC_NO_ENC)
				DRV_VENC_WARN("enc_one_pic frame lost\n");
			else
				DRV_VENC_ERR("enc_one_pic chn %d Error, ret = %d\n",
					ve_chn, ret);

			p_chn_vars->u64_time_send_frame_us = 0;
			goto unbind_hw_done;
		}
		if (ret == VC_ENC_SKIP_FRAME)
			p_chn_vars->u64_time_send_frame_us = 0;

		_drv_update_frc_dst(p_chn_handle);
		_drv_update_frc_src(p_chn_handle);
		_drv_check_frc_overflow(p_chn_handle);
	}

unbind_hw_done:
	if (unbind_hw_owned) {
		int done_ret = ret;

		if (ret != 0) {
			venc_unbind_unlock_hw(p_chn_handle,
				"unbind-frame-submit-fail");
			venc_encoder_set_unbind_serial_mode(p_chn_handle, false);
			venc_unbind_encoding_done(p_chn_handle);
			return ret;
		}

		done_ret = venc_encoder_wait_bound_frame_done(p_chn_handle);
		venc_unbind_unlock_hw(p_chn_handle, "unbind-frame-hw-done");
		if (done_ret != 0) {
			DRV_VENC_ERR("unbind wait frame done failed chn=%d ret=%d\n",
				ve_chn, done_ret);
			venc_encoder_reset_scheduler(p_chn_handle);
			venc_encoder_set_unbind_serial_mode(p_chn_handle, false);
			venc_unbind_encoding_done(p_chn_handle);
			return done_ret;
		}

		done_ret = venc_encoder_capture_done_stream(p_chn_handle);
		if (done_ret != 0) {
			DRV_VENC_ERR("unbind capture done stream failed chn=%d ret=%d\n",
				ve_chn, done_ret);
			venc_encoder_set_unbind_serial_mode(p_chn_handle, false);
			venc_unbind_encoding_done(p_chn_handle);
			return done_ret;
		}

		p_chn_vars->curr_pts = pst_frame->video_frame.pts;
		p_enc_ctx->base.u64_pts = p_chn_vars->curr_pts;
		if (!p_chn_handle->chn_enable) {
			DRV_VENC_INFO("unbind frame completed during stop chn=%d\n",
				ve_chn);
			venc_encoder_set_unbind_serial_mode(p_chn_handle, false);
			venc_unbind_encoding_done(p_chn_handle);
			return 0;
		}

		p_chn_handle->bind_stream_pending = 1;
		_drv_update_venc_irq_time_fallback(p_chn_handle,
			_drv_get_current_time_us(),
			p_chn_vars->u64_time_send_frame_us,
			"backend-unbind-wait-done");
		venc_mark_stream_ready(p_chn_handle, "backend-unbind-wait-done");
		venc_unbind_encoding_done(p_chn_handle);
		DRV_VENC_INFO("%s unbind frame complete, copied stream ready, hardware reusable, chn=%d\n",
			venc_encoder_name(p_chn_handle), ve_chn);
		return 0;
	}

	/*
	 * Non-deferred backends wait for the IRQ inside enc_one_pic(). Deferred
	 * backends consume completion later, so stamping time here would create a
	 * fake sub-ms SendFrame-to-IRQ latency.
	 */
	if (!p_chn_handle->isr_cb_mode && ret == 0 &&
	    !venc_encoder_defers_stream_completion(p_chn_handle))
		_drv_update_venc_irq_time(p_chn_handle, _drv_get_current_time_us());

	if (venc_defer_stream_ready(p_chn_handle)) {
		DRV_VENC_INFO("defer stream ready chn=%d backend=%s\n",
			ve_chn, venc_encoder_name(p_chn_handle));
		p_chn_vars->curr_pts = pst_frame->video_frame.pts;
		p_enc_ctx->base.u64_pts = p_chn_vars->curr_pts;
	} else {
		if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
			DRV_VENC_ERR("can not lock chn_mutex\n");
			return -1;
		}
		p_chn_stat->u32_left_stream_frames++;
		osal_wait_wakeup(&p_chn_handle->wait_queue);
		p_chn_vars->curr_pts = pst_frame->video_frame.pts;
		p_enc_ctx->base.u64_pts = p_chn_vars->curr_pts;
		osal_mutex_unlock(&p_chn_handle->chn_mutex);
	}

	if (ret == VC_ENC_SKIP_FRAME && !venc_defer_stream_ready(p_chn_handle)) {
	} else if (!ret && !p_chn_handle->isr_cb_mode &&
		   !venc_encoder_defers_stream_completion(p_chn_handle)) {
	} else if (ret != DRV_ERR_VENC_INIT &&
			ret != DRV_ERR_VENC_FRC_NO_ENC &&
			ret != DRV_ERR_VENC_BUSY && ret) {
	}
	return ret;
}

static int set_sbm_enable(venc_chn_context *p_chn_handle,
	unsigned int sbm_en)
{
	int ret = 0;
	venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;
	VENC_SBM_DBG("enable chn=%d value=%u state=%d\n",
		p_chn_handle->ve_chn, sbm_en, p_chn_handle->sbm_state);

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return 0;
	}

	if (p_enc_ctx->base.ioctl) {
		if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265 ||
			p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264) {
			ret = p_enc_ctx->base.ioctl(p_enc_ctx,
				DRV_H26X_OP_SET_SBM_ENABLE, (void *)&sbm_en);
			if (ret != 0) {
				DRV_VENC_ERR("DRV_H26X_OP_SET_SBM_ENABLE, %d\n", ret);
				osal_mutex_unlock(&p_chn_handle->chn_mutex);
				return ret;
			}
		} else {
			ret = p_enc_ctx->base.ioctl(p_enc_ctx,
				DRV_JPEG_OP_SET_SBM_ENABLE, (void *)&sbm_en);
			if (ret != 0) {
				DRV_VENC_ERR("DRV_JPEG_OP_SET_SBM_ENABLE, %d\n", ret);
				osal_mutex_unlock(&p_chn_handle->chn_mutex);
				return ret;
			}
		}
	}
	osal_mutex_unlock(&p_chn_handle->chn_mutex);
	VENC_SBM_DUMP(sbm_en ? "enable-after" : "disable-after", p_chn_handle->ve_chn);

	if (ret != 0)
		DRV_VENC_ERR("failed to set sbm enable %d", ret);
	return ret;
}
static int venc_sbm_get_skip_frm_status(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;
	int pop_cnt_pri = 0;
	int push_cnt_pri = 0;
	int target_slice_cnt;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x, 0x90= 0x%x\n", reg,
		vc_lite_mmu_read_reg(REG_SBM, 0x90));

	push_cnt_pri = reg & 0x3F;
	pop_cnt_pri = (reg >> 16) & 0x3F;

	if (pst_sbm_setting->sb_size == 0)
		target_slice_cnt = (pst_sbm_setting->src_height + 63) / 64;
	else
		target_slice_cnt = (pst_sbm_setting->src_height + 127) / 128;

	DRV_VENC_INFO("push_cnt_pri=%d, pop_cnt_pri=%d, src_height=%d, target_slice_cnt=%d\n",
		push_cnt_pri, pop_cnt_pri, pst_sbm_setting->src_height, target_slice_cnt);

	if ((pop_cnt_pri == target_slice_cnt) || (push_cnt_pri > target_slice_cnt) || (pop_cnt_pri == 0x3f)) {
		ret = 1;
		DRV_VENC_INFO("p_sbm_setting->src_height=%d, p_sbm_setting->sb_size=%d, target_slice_cnt=%d\n",
			pst_sbm_setting->src_height, pst_sbm_setting->sb_size, target_slice_cnt);
	}

	return ret;
}
/**
 * @brief Destroy One VENC Channel.
 * @param[in] ve_chn VENC Channel Number.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
extern void wake_sbm_waitting(void);
extern void clean_sbm_exit_flag(void);

int reset_sbm(int clr_all)
{
	int ret = 0;
	int reg = 0;
	VENC_SBM_DBG("reset clr_all=%d\n", clr_all);
	VENC_SBM_DUMP("reset-before", -1);
	//DRV_VENC_INFO("%s pid:%d comm:%s\n", __func__, current->pid, current->comm);
	DRV_VENC_INFO("Before sw reset sb =================\n");
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x00 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x00));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x80 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x80));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x84 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x84));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x88 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x88));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x90 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x90));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x94));

	// Reset VC SB ctrl
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
	reg |= 0x8;  // reset all
	vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);

	if (clr_all)
		vc_lite_mmu_write_reg(REG_SBM, 0x00, 0);
	VENC_SBM_DUMP("reset-after", -1);


	DRV_VENC_INFO("After sw reset sb =================\n");
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x00 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x00));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x80 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x80));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x84 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x84));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x88 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x88));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x90 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x90));
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x94));

	return ret;
}

static void venc_cb_vpss_sbm_reset(void *arg)
{
	struct base_exe_m_cb exe_cb;
	/* Notify vi to send buffer as soon as possible */
	exe_cb.callee = E_MODULE_VPSS;
	exe_cb.caller = E_MODULE_VCODEC;
	exe_cb.cmd_id = VPSS_CB_RESET_SBM;
	exe_cb.data   = arg;
	base_exe_module_cb(&exe_cb);
}

static int destroy_check_remove_sbm_thread(void)
{
	venc_chn i = 0;
	venc_chn_context *p_chn_handle = NULL;
	unsigned char b_free_sbm_thread = 1;
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();

	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		p_chn_handle = get_chn_handle(i);
		if (p_chn_handle != NULL && p_chn_handle->sbm_state == VENC_SBM_STATE_FRM_RUN) {
			b_free_sbm_thread = 0;
			break;
		}
	}

	if (p_sbm_handle->p_sbm_enc_thread && b_free_sbm_thread) {
		p_sbm_handle->sbm_exit = 1;
		wake_sbm_waitting();
		DRV_VENC_INFO("sbm thread exit\n");
		osal_kthread_destroy(p_sbm_handle->p_sbm_enc_thread, 1);
			p_sbm_handle->p_sbm_enc_thread = NULL;
			reset_sbm(1);
		venc_cb_vpss_sbm_reset(NULL);
		clean_sbm_exit_flag();
		p_sbm_handle->sbm_exit = 0;
		if (p_sbm_handle->sbm_info) {
			osal_free(p_sbm_handle->sbm_info);
			p_sbm_handle->sbm_info = NULL;
		}
		DRV_VENC_INFO("sbm thread exit ok\n");
	}
	if (p_sbm_handle->sbm_clk_en && !p_sbm_handle->p_sbm_enc_thread) {
		sbm_combo_clk_disable();
		p_sbm_handle->sbm_clk_en = 0;
	}
	return 0;
}

static void venc_scheduler_reset_if_idle(venc_chn closing_chn)
{
	venc_sbm_context *p_sbm_handle;
	venc_chn i;
	int busy;

	if (!g_venc_chns_ctx)
		return;

	p_sbm_handle = &g_venc_chns_ctx->sbm_context;
	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		if (i != closing_chn && get_chn_handle(i))
			return;
	}

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	busy = !!p_sbm_handle->sbm_start_pending ||
		!!p_sbm_handle->sbm_start_ready ||
		!!g_venc_chns_ctx->sbm_owner.active;
	if (!busy) {
		p_sbm_handle->curr_sbm_chn = -1;
		p_sbm_handle->pending_sbm_chn = -1;
		p_sbm_handle->sbm_start_pending = 0;
		p_sbm_handle->sbm_start_ready = 0;
		p_sbm_handle->need_reset = 0;
		g_venc_chns_ctx->active_sbm_chn = -1;
		osal_memset(&g_venc_chns_ctx->sbm_owner, 0,
			sizeof(g_venc_chns_ctx->sbm_owner));
		g_venc_chns_ctx->sbm_owner.venc_chn = -1;
		osal_memset(&g_venc_chns_ctx->sbm_last_submit, 0,
			sizeof(g_venc_chns_ctx->sbm_last_submit));
		g_venc_chns_ctx->sbm_last_submit.venc_chn = -1;
		g_venc_chns_ctx->sbm_last_submit_valid = 0;
	}
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	if (busy) {
		DRV_VENC_WARN("skip scheduler reset: shared SBM still busy\n");
		return;
	}

	venc_encoder_reset_scheduler(get_chn_handle(closing_chn));
	DRV_VENC_INFO("VENC shared scheduler reset after last channel chn=%d\n",
		closing_chn);
}
static int destroy_check_remove_fbm_thread(venc_chn ve_chn)
{
	venc_fbm_context *p_fbm_handle = get_fbm_ctx();
	chan_info_s *chan_info, *n;

	if (!p_fbm_handle->p_fbm_thread)
		return 0;
	osal_mutex_lock(&p_fbm_handle->fbm_mutex);
	osal_list_for_each_entry_safe(chan_info, n,
				&p_fbm_handle->chn_list,
				list) {
		if (chan_info->chan_id == ve_chn) {
			osal_list_del(&chan_info->list);
			osal_free(chan_info);
			chan_info = NULL;
			break;
		}
	}
	if (osal_list_empty(&p_fbm_handle->chn_list)) {
		if (p_fbm_handle->p_fbm_thread) {
			p_fbm_handle->fbm_exit = 1;
			DRV_VENC_INFO("fbm thread destroy in\n");
			osal_wait_wakeup(&p_fbm_handle->vb_wait);
			osal_kthread_destroy(p_fbm_handle->p_fbm_thread, 1);
			DRV_VENC_INFO("fbm thread destroy ok\n");
			p_fbm_handle->p_fbm_thread = NULL;
			osal_list_del_init(&p_fbm_handle->chn_list);
		}
	}
	osal_mutex_unlock(&p_fbm_handle->fbm_mutex);
	return 0;
}
int drv_venc_destroy_chn(venc_chn ve_chn)
{
	int ret = 0;
	int stop_ret = 0;
	int was_sbm = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_sbm_context *p_sbm_handle = NULL;

	// mmf_chn_s chn = { .mod_id = ID_VENC,
	//           .dev_id = 0,
	//           .chn_id = 0};

	if (!g_venc_chns_ctx)
		return -1;

	osal_mutex_lock(&g_venc_chns_ctx->stop_mutex);
	if (get_chn_handle(ve_chn) == NULL) {
		DRV_VENC_INFO("vd_chn: %d already destroyed.\n", ve_chn);
		osal_mutex_unlock(&g_venc_chns_ctx->stop_mutex);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_sbm_handle = get_sbm_ctx();
	venc_route_log_state("destroy-chn-enter", ve_chn);

	/* Destroy must be safe even if userspace skipped StopRecvFrame. */
	if (p_chn_vars && p_chn_vars->chn_state == VENC_CHN_STATE_START_ENC) {
		stop_ret = venc_stop_recvframe_locked(ve_chn);
		if (stop_ret != 0)
			DRV_VENC_ERR("stop chn=%d before destroy failed, ret=%d\n",
				ve_chn, stop_ret);
		if (stop_ret != 0) {
			osal_mutex_unlock(&g_venc_chns_ctx->stop_mutex);
			return stop_ret;
		}
	}

	was_sbm = p_chn_handle->sbm_state != VENC_SBM_STATE_IDLE;
	if (p_chn_vars)
		p_chn_vars->chn_state = VENC_CHN_STATE_STOP_ENC;
	p_chn_handle->chn_enable = 0;
	osal_wait_wakeup(&p_chn_handle->wait_queue);
#ifdef BIND_MODE
	base_mod_jobs_exit(&venc_vb_ctx[ve_chn].vb_jobs);
#endif

	if (p_chn_vars->b_has_vb_pool == 1 &&
		(p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264 ||
		p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265)) {
#ifdef USE_VB_POOL
		unsigned int i = 0;
#endif
#ifdef USE_VB_POOL
		{
		vb_source_e vb_source;
			drv_venc_param_mod_s *p_mod_param = NULL;

			p_mod_param = get_param_mod_ctx();
		if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264) {
			vb_source =
				p_mod_param->st_h264e_mod_param.en_h264e_vb_source;
		} else if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265) {
			vb_source =
				p_mod_param->st_h265e_mod_param.en_h265e_vb_source;
		} else {
			vb_source = VB_SOURCE_COMMON;
		}

		for (i = 0; i < p_chn_vars->frm_num; i++) {
			vb_blk blk;

			blk = vb_phys_addr2handle(
				p_chn_vars->frm_array[i].phy_addr);
			if (blk != VB_INVALID_HANDLE)
				vb_release_block(blk);
		}

		if (vb_source == VB_SOURCE_PRIVATE) {
			vb_destroy_pool(p_chn_vars->vbpool.h_pic_vb_pool);
		}
		}
#endif

		p_chn_vars->b_has_vb_pool = 0;
	}

	if (was_sbm) {
		osal_mutex_lock(&p_sbm_handle->sbm_mutex);
		if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_JPEG)
			p_sbm_handle->jpeg_en = 0;
		p_chn_handle->sbm_state = VENC_SBM_STATE_CHN_CLOSED;
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
		set_sbm_enable(p_chn_handle, 0);
		if (p_sbm_handle->sbm_num)
			p_sbm_handle->sbm_num--;
	}

	venc_route_release(ve_chn);
	destroy_check_remove_fbm_thread(ve_chn);
	destroy_check_remove_sbm_thread();
	venc_scheduler_reset_if_idle(ve_chn);

	DRV_VENC_INFO("backend close begin chn=%d\n", ve_chn);
	ret = p_enc_ctx->base.close(p_enc_ctx);
	DRV_VENC_INFO("backend close end chn=%d ret=%d\n", ve_chn, ret);

	if (p_chn_handle->p_chn_vars) {
		osal_vfree(p_chn_handle->p_chn_vars);
		p_chn_handle->p_chn_vars = NULL;
	}

	if (p_chn_handle->p_chn_attr) {
		osal_vfree(p_chn_handle->p_chn_attr);
		p_chn_handle->p_chn_attr = NULL;
	}

	osal_mutex_destroy(&p_chn_handle->chn_mutex);
	osal_mutex_destroy(&p_chn_handle->chn_shm_mutex);
	osal_wait_destroy(&p_chn_handle->wait_frm_done);
	osal_wait_destroy(&p_chn_handle->wait_queue);

	venc_route_log_state("destroy-chn-exit", ve_chn);
	venc_chn_free(ve_chn);
	osal_mutex_unlock(&g_venc_chns_ctx->stop_mutex);
	return ret;
}

/**
 * @brief Resets a VENC channel.
 * @param[in] ve_chn VENC Channel Number.
 * @retval 0 Success
 * @retval Non-0 Failure, please see the error code table
 */
int drv_venc_reset_chn(venc_chn ve_chn)
{
	/* from Hisi,
	 * You are advised to call HI_MPI_VENC_ResetChn
	 * to reset the channel before switching the format of the input image
	 * from non-single-component format to single-component format.
	 */
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	payload_type_e en_type;
	venc_chn_vars *p_chn_vars = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;

	if (p_chn_vars->chn_state == VENC_CHN_STATE_START_ENC) {
		DRV_VENC_ERR("Chn %d is not stopped, failure\n", ve_chn);
		return DRV_ERR_VENC_BUSY;
	}

	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;
	if (en_type == PT_JPEG) {
		venc_enc_ctx *p_enc_ctx = &p_chn_handle->enc_ctx;

		if (p_enc_ctx->base.ioctl) {
			ret = p_enc_ctx->base.ioctl(
				p_enc_ctx, DRV_JPEG_OP_RESET_CHN, NULL);
			if (ret != 0) {
				DRV_VENC_ERR(
					"DRV_JPEG_OP_RESET_CHN fail, ret = %d\n",
					ret);
				return ret;
			}
		}
	}

	// TODO: + Check resolution to decide if release memory / + re-init FW

	return ret;
}

int drv_venc_set_jpeg_param(venc_chn ve_chn,
				  const venc_jpeg_param_s *pst_jpeg_param)
{
	venc_chn_context *p_chn_handle = NULL;
	venc_jpeg_param_s *pvjp = NULL;
	int ret = 0;
	venc_mjpeg_fixqp_s *pst_mjpeg_fix_qp;
	venc_rc_attr_s *prcatt;
	venc_chn_vars *p_chn_vars;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;
	pvjp = &p_chn_vars->st_jpeg_param;

	if (p_enc_ctx->base.ioctl) {
		ret = p_enc_ctx->base.ioctl(
			p_enc_ctx, DRV_JPEG_OP_SET_MCUPER_ECS,
			(void *)&pst_jpeg_param->u32_mcu_per_ecs);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_JPEG_OP_SET_MCUPER_ECS, %d\n", ret);
			return -1;
		}
	}

	if (pst_jpeg_param->u32_qfactor > Q_TABLE_MAX) {
		DRV_VENC_ERR("u32_qfactor <= 0 || >= 100, ret = %d\n",
				 ret);
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	}

	prcatt = &p_chn_handle->p_chn_attr->st_rc_attr;
	pst_mjpeg_fix_qp = &prcatt->st_mjpeg_fixqp;

	prcatt->en_rc_mode = VENC_RC_MODE_MJPEGFIXQP;
	pst_mjpeg_fix_qp->u32_qfactor = pst_jpeg_param->u32_qfactor;

	if (p_enc_ctx->base.ioctl) {
		ret = p_enc_ctx->base.ioctl(
			p_enc_ctx, DRV_JPEG_OP_SET_QUALITY,
			(void *)&pst_mjpeg_fix_qp->u32_qfactor);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_JPEG_OP_SET_QUALITY, %d\n", ret);
			return -1;
		}
	}

	osal_memcpy(pvjp, pst_jpeg_param, sizeof(venc_jpeg_param_s));

	return ret;
}

int drv_venc_get_jpeg_param(venc_chn ve_chn, venc_jpeg_param_s *pst_jpeg_param)
{
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_jpeg_param_s *pvjp = NULL;
	int ret = 0;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;

	pvjp = &p_chn_vars->st_jpeg_param;

	if (p_enc_ctx->base.ioctl) {
		ret = p_enc_ctx->base.ioctl(
			p_enc_ctx, DRV_JPEG_OP_GET_QUALITY,
			(void *)&pvjp->u32_qfactor);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_JPEG_OP_SET_QUALITY, %d\n", ret);
			return -1;
		}
	}

	osal_memcpy(pst_jpeg_param, &p_chn_vars->st_jpeg_param, sizeof(venc_jpeg_param_s));

	return ret;
}

int drv_venc_set_mjpeg_param(venc_chn ve_chn,
				  const venc_mjpeg_param_s *pst_mjpeg_param)
{
	venc_chn_context *p_chn_handle = NULL;
	venc_mjpeg_param_s *pvmjpe = NULL;
	int ret = 0;
	venc_mjpeg_fixqp_s *pst_mjpeg_fix_qp;
	venc_jpeg_param_s st_jpeg_param = {0};
	venc_rc_attr_s *prcatt;
	venc_chn_vars *p_chn_vars;
	venc_enc_ctx *p_enc_ctx;
	int i;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;
	pvmjpe = &p_chn_vars->st_mjpeg_param;

	if (p_enc_ctx->base.ioctl) {
		ret = p_enc_ctx->base.ioctl(
			p_enc_ctx, DRV_JPEG_OP_SET_MCUPER_ECS,
			(void *)&pst_mjpeg_param->u32_mcu_per_ecs);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_JPEG_OP_SET_MCUPER_ECS, %d\n", ret);
			return -1;
		}
	}

	prcatt = &p_chn_handle->p_chn_attr->st_rc_attr;

	// only FixQp mod can set quality by user
	if (prcatt->en_rc_mode == VENC_RC_MODE_MJPEGFIXQP) {
		pst_mjpeg_fix_qp = &prcatt->st_mjpeg_fixqp;

		st_jpeg_param.u32_qfactor = pst_mjpeg_fix_qp->u32_qfactor;
		st_jpeg_param.u32_mcu_per_ecs = pst_mjpeg_param->u32_mcu_per_ecs;
		for (i = 0; i < ARRAY_SIZE(st_jpeg_param.u8_y_qt); i++) {
			st_jpeg_param.u8_y_qt[i]   = pst_mjpeg_param->u8_y_qt[i];
			st_jpeg_param.u8_cb_qt[i]  = pst_mjpeg_param->u8_cb_qt[i];
			st_jpeg_param.u8_cr_qt[i]  = pst_mjpeg_param->u8_cr_qt[i];
		}

		if (p_enc_ctx->base.ioctl) {
			ret = p_enc_ctx->base.ioctl(
				p_enc_ctx, DRV_JPEG_OP_SET_QUALITY,
				(void *)&st_jpeg_param);
			if (ret != 0) {
				DRV_VENC_ERR("DRV_JPEG_OP_SET_QUALITY, %d\n", ret);
				return -1;
			}
		}
	}

	osal_memcpy(pvmjpe, pst_mjpeg_param, sizeof(venc_mjpeg_param_s));

	return ret;
}

int drv_venc_get_mjpeg_param(venc_chn ve_chn, venc_mjpeg_param_s *pst_mjpeg_param)
{
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_vars *p_chn_vars = NULL;
	venc_mjpeg_param_s *pvmjpe = NULL;
	venc_jpeg_param_s st_jpeg_param = {0};
	int ret = 0;
	venc_enc_ctx *p_enc_ctx;
	int i;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_chn_vars = p_chn_handle->p_chn_vars;

	pvmjpe = &p_chn_vars->st_mjpeg_param;

	if (p_enc_ctx->base.ioctl) {
		ret = p_enc_ctx->base.ioctl(
			p_enc_ctx, DRV_JPEG_OP_GET_QUALITY,
			(void *)&st_jpeg_param);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_JPEG_OP_SET_QUALITY, %d\n", ret);
			return -1;
		}
	}

	for (i = 0; i < ARRAY_SIZE(st_jpeg_param.u8_y_qt); i++) {
		pvmjpe->u8_y_qt[i] = st_jpeg_param.u8_y_qt[i];
		pvmjpe->u8_cb_qt[i] = st_jpeg_param.u8_cb_qt[i];
		pvmjpe->u8_cr_qt[i] = st_jpeg_param.u8_cr_qt[i];
	}

	osal_memcpy(pst_mjpeg_param, &p_chn_vars->st_mjpeg_param, sizeof(venc_mjpeg_param_s));

	return ret;
}

int drv_venc_request_idr(venc_chn ve_chn, unsigned char req_idr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	payload_type_e en_type;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (en_type == PT_H264 || en_type == PT_H265) {
		if (p_enc_ctx->base.ioctl) {
			if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
				DRV_VENC_ERR("can not lock chn_mutex\n");
				return -1;
			}
			ret =
				p_enc_ctx->base.ioctl(p_enc_ctx,
							DRV_H26X_OP_SET_REQUEST_IDR,
							(void *)&req_idr);
				osal_mutex_unlock(&p_chn_handle->chn_mutex);
			if (ret != 0) {
				DRV_VENC_ERR(
					"DRV_H26X_OP_SET_REQUEST_IDR, %d\n",
					ret);
				return ret;
			}
		}
	}

	return ret;
}

int drv_venc_enable_idr(venc_chn ve_chn, unsigned char enable_idr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	payload_type_e en_type;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (en_type == PT_H264 || en_type == PT_H265) {
		if (p_enc_ctx->base.ioctl) {
			if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
				DRV_VENC_ERR("can not lock chn_mutex\n");
				return -1;
			}
				ret =
					p_enc_ctx->base.ioctl(p_enc_ctx,
								DRV_H26X_OP_SET_ENABLE_IDR,
								(void *)&enable_idr);
				osal_mutex_unlock(&p_chn_handle->chn_mutex);
				if (ret != 0) {
					DRV_VENC_ERR(
						"DRV_H26X_OP_SET_ENABLE_IDR, %d\n",
						ret);
				return ret;
			}
		}
	}

	return ret;
}


int drv_venc_set_chn_attr(venc_chn ve_chn, const venc_chn_attr_s *pst_chn_attr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_rc_attr_s *pst_rc_attr = NULL;
	venc_attr_s *pst_venc_attr = NULL;

	if (pst_chn_attr == NULL) {
		DRV_VENC_ERR("pst_chn_attr == NULL\n");
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	}

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	if ((p_chn_handle->p_chn_attr == NULL) || (p_chn_handle->p_chn_vars == NULL)) {
		DRV_VENC_ERR("p_chn_attr or p_chn_vars is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	if (pst_chn_attr->st_venc_attr.en_type !=
		p_chn_handle->p_chn_attr->st_venc_attr.en_type) {
		DRV_VENC_ERR("en_type is incorrect\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	pst_rc_attr = &(p_chn_handle->p_chn_attr->st_rc_attr);
	pst_venc_attr = &(p_chn_handle->p_chn_attr->st_venc_attr);

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	osal_memcpy(pst_rc_attr, &pst_chn_attr->st_rc_attr, sizeof(venc_rc_attr_s));
	osal_memcpy(pst_venc_attr, &pst_chn_attr->st_venc_attr, sizeof(venc_attr_s));
	p_chn_handle->p_chn_vars->b_attr_change = 1;
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	return ret;
}

int drv_venc_get_chn_attr(venc_chn ve_chn, venc_chn_attr_s *pst_chn_attr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	osal_memcpy(pst_chn_attr, p_chn_handle->p_chn_attr, sizeof(venc_chn_attr_s));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	return ret;
}

int drv_venc_get_rc_param(venc_chn ve_chn, venc_rc_param_s *pst_rc_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	osal_memcpy(pst_rc_param, &p_chn_handle->rc_param, sizeof(venc_rc_param_s));

	return ret;
}

int drv_venc_set_rc_param(venc_chn ve_chn, const venc_rc_param_s *pst_rc_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_attr_s *p_chn_attr;
	venc_attr_s *p_venc_attr;
	venc_rc_param_s *prcparam;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_attr = p_chn_handle->p_chn_attr;
	p_venc_attr = &p_chn_attr->st_venc_attr;
	prcparam = &p_chn_handle->rc_param;

	ret = _drv_check_rc_param(p_chn_handle, pst_rc_param);
	if (ret != 0) {
		DRV_VENC_ERR("_drv_check_rc_param\n");
		return ret;
	}

	osal_memcpy(prcparam, pst_rc_param, sizeof(venc_rc_param_s));

	if (p_venc_attr->en_type == PT_H264 || p_venc_attr->en_type == PT_H265) {
		prcparam->s32_first_frame_start_qp =
			(prcparam->s32_first_frame_start_qp < 0 ||
			 prcparam->s32_first_frame_start_qp > 51) ?
					  ((p_venc_attr->en_type == PT_H265) ? 63 :
									DEF_IQP) :
					  prcparam->s32_first_frame_start_qp;

		if (pst_rc_param->s32_first_frame_start_qp !=
			prcparam->s32_first_frame_start_qp) {
			DRV_VENC_DBG(
				"pst_rc_param 1stQp = %d, prcparam 1stQp = %d\n",
				pst_rc_param->s32_first_frame_start_qp,
				prcparam->s32_first_frame_start_qp);
		}
	}

	ret = _drv_set_rcparam_to_drv(p_chn_handle);
	if (ret < 0) {
		DRV_VENC_ERR("drv_set_rcparam_to_drv\n");
		return ret;
	}

	return ret;
}

int drv_venc_get_ref_param(venc_chn ve_chn, venc_ref_param_s *pst_ref_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	osal_memcpy(pst_ref_param, &p_chn_handle->ref_param, sizeof(venc_ref_param_s));

	return ret;
}

int drv_venc_set_ref_param(venc_chn ve_chn,
				 const venc_ref_param_s *pst_ref_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	p_enc_ctx = &p_chn_handle->enc_ctx;

	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (p_enc_ctx->base.ioctl && (en_type == PT_H264 || en_type == PT_H265)) {
		unsigned int tempLayer = 1;

		if (pst_ref_param->u32_base == 1 && pst_ref_param->u32_enhance == 1 &&
			pst_ref_param->b_enable_pred == 1)
			tempLayer = 2;
		else if (pst_ref_param->u32_base == 2 &&
			 pst_ref_param->u32_enhance == 1 &&
			 pst_ref_param->b_enable_pred == 1)
			tempLayer = 3;

		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_REF_PARAM,
					 (void *)&tempLayer);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_SET_REF_PARAM, %d\n", ret);
			return ret;
		}
	}

	osal_memcpy(&p_chn_handle->ref_param, pst_ref_param, sizeof(venc_ref_param_s));
	return ret;
}

int drv_venc_set_cu_prediction(venc_chn ve_chn,
				 const venc_cu_prediction_s *pst_cu_prediction)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_cu_prediction_s), sizeof(struct cu_prediction_s)))
		return -1;
	if (p_enc_ctx->base.ioctl) {
		if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
			DRV_VENC_ERR("can not lock chn_mutex\n");
			return -1;
		}
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_PREDICT,
					 (void *)pst_cu_prediction);
		if (ret < 0) {
			DRV_VENC_ERR("_drv_set_cupred_impl\n");
			return ret;
		}
		osal_mutex_unlock(&p_chn_handle->chn_mutex);
		}
	return ret;
}


int drv_venc_get_cu_prediction(venc_chn ve_chn,
				 venc_cu_prediction_s *pst_cu_prediction)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_cu_prediction_s *pcup;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	pcup = &p_chn_handle->p_chn_vars->cu_prediction;

	osal_memcpy(pst_cu_prediction, pcup, sizeof(venc_cu_prediction_s));

	return ret;
}

int drv_venc_get_roi_attr(venc_chn ve_chn, unsigned int u32_index,
				venc_roi_attr_s *pst_roi_attr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	p_enc_ctx = &p_chn_handle->enc_ctx;

	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (p_enc_ctx->base.ioctl && (en_type == PT_H264 || en_type == PT_H265)) {
		struct roi_param_s roi_param;

		osal_memset(&roi_param, 0x0, sizeof(roi_param));
		roi_param.roi_index = u32_index;
		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_GET_ROI_PARAM,
						 (void *)&roi_param);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_SET_ROI_PARAM, %d\n", ret);
			return -1;
		}
		pst_roi_attr->u32_index = roi_param.roi_index;
		pst_roi_attr->b_enable = roi_param.roi_enable_flag;
		pst_roi_attr->b_abs_qp = roi_param.is_absolute_qp;
		pst_roi_attr->s32_qp = roi_param.roi_qp;
		pst_roi_attr->st_rect.x = roi_param.roi_rect_x;
		pst_roi_attr->st_rect.y = roi_param.roi_rect_y;
		pst_roi_attr->st_rect.width = roi_param.roi_rect_width;
		pst_roi_attr->st_rect.height = roi_param.roi_rect_height;
		pst_roi_attr->b_skip = roi_param.roi_skip;
	}

	return ret;
}

int drv_venc_set_framelost_strategy(venc_chn ve_chn,
					  const venc_framelost_s *pst_frm_lost_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	payload_type_e en_type;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (en_type == PT_H264 || en_type == PT_H265) {
		if (p_enc_ctx->base.ioctl) {
			struct frame_lost_s frame_lost_setting;

			if (pst_frm_lost_param->b_frm_lost_open) {
				// If frame lost is on, check parameters
				if (pst_frm_lost_param->frm_lost_mode_en !=
					FRMLOST_PSKIP) {
					DRV_VENC_ERR(
						"frame lost mode = %d, unsupport\n",
						(int)(pst_frm_lost_param
								  ->frm_lost_mode_en));
					return DRV_ERR_VENC_NOT_SUPPORT;
				}

				frame_lost_setting.frame_lost_mode =
					pst_frm_lost_param->frm_lost_mode_en;
				frame_lost_setting.enc_frm_gaps =
					pst_frm_lost_param->u32_enc_frm_gaps;
				frame_lost_setting.frm_lost_open =
					pst_frm_lost_param->b_frm_lost_open;
				frame_lost_setting.frm_lost_bps_thr =
					pst_frm_lost_param->u32_frm_lost_bps_thr;
			} else {
				// set gap and threshold back to 0
				frame_lost_setting.frame_lost_mode =
					pst_frm_lost_param->frm_lost_mode_en;
				frame_lost_setting.enc_frm_gaps = 0;
				frame_lost_setting.frm_lost_open = 0;
				frame_lost_setting.frm_lost_bps_thr = 0;
			}
			DRV_VENC_DBG(
				"b_frm_lost_open = %d, frame_lost_mode = %d, u32_enc_frm_gaps = %d, u32_frm_lost_bps_thr = %d\n",
				frame_lost_setting.frm_lost_open,
				frame_lost_setting.frame_lost_mode,
				frame_lost_setting.enc_frm_gaps,
				frame_lost_setting.frm_lost_bps_thr);
			if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
				DRV_VENC_ERR("can not lock chn_mutex\n");
				return -1;
			}
			ret = p_enc_ctx->base.ioctl(
				p_enc_ctx, DRV_H26X_OP_SET_FRAME_LOST_STRATEGY,
				(void *)(&frame_lost_setting));
			osal_mutex_unlock(&p_chn_handle->chn_mutex);
			if (ret != 0) {
				DRV_VENC_ERR(
					"DRV_H26X_OP_SET_FRAME_LOST_STRATEGY, %d\n",
					ret);
				return ret;
			}
			osal_memcpy(&p_chn_handle->p_chn_vars->frame_lost,
				   pst_frm_lost_param, sizeof(venc_framelost_s));
		}
	}

	return ret;
}

int drv_venc_set_roi_attr(venc_chn ve_chn, const venc_roi_attr_s *pst_roi_attr)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	p_enc_ctx = &p_chn_handle->enc_ctx;

	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (p_enc_ctx->base.ioctl && (en_type == PT_H264 || en_type == PT_H265)) {
		struct roi_param_s roi_param;

		if (p_chn_handle->p_chn_attr->st_rc_attr.en_rc_mode ==
			VENC_RC_MODE_H265FIXQP) {
			DRV_VENC_ERR(
				"[H265]ROI does not support FIX QP mode.\n");
			return -1;
		}
		osal_memset(&roi_param, 0x0, sizeof(roi_param));
		roi_param.roi_index = pst_roi_attr->u32_index;
		roi_param.roi_enable_flag = pst_roi_attr->b_enable;
		roi_param.is_absolute_qp = pst_roi_attr->b_abs_qp;
		roi_param.roi_qp = pst_roi_attr->s32_qp;
		roi_param.roi_rect_x = pst_roi_attr->st_rect.x;
		roi_param.roi_rect_y = pst_roi_attr->st_rect.y;
		roi_param.roi_rect_width = pst_roi_attr->st_rect.width;
		roi_param.roi_rect_height = pst_roi_attr->st_rect.height;
		//roi_param.roi_skip = pst_roi_attr->b_skip;

		ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_ROI_PARAM,
						 (void *)&roi_param);
		if (ret != 0) {
			DRV_VENC_ERR("DRV_H26X_OP_SET_ROI_PARAM, %d\n", ret);
			return -1;
		}

		if (osal_mutex_lock(&p_chn_handle->chn_shm_mutex) != 0) {
			DRV_VENC_ERR("can not lock chn_shm_mutex\n");
			return -1;
		}
		osal_memcpy(&p_chn_handle->p_chn_vars->st_roi_attr[pst_roi_attr->u32_index],
			   pst_roi_attr, sizeof(venc_roi_attr_s));
		osal_mutex_unlock(&p_chn_handle->chn_shm_mutex);
	}

	return ret;
}

int drv_venc_get_framelost_strategy(venc_chn ve_chn,
					  venc_framelost_s *pst_frm_lost_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	if (p_chn_handle->p_chn_vars) {
		osal_memcpy(pst_frm_lost_param, &p_chn_handle->p_chn_vars->frame_lost,
			   sizeof(venc_framelost_s));
	} else {
		ret = DRV_ERR_VENC_NOT_CONFIG;
	}

	return ret;
}

int drv_venc_set_chn_param(venc_chn ve_chn,
			 const venc_chn_param_s *pst_chn_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle;
	venc_chn_vars *p_chn_vars;
	rect_s *prect;
	venc_enc_ctx_base *pvecb;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	if (VENC_SBM_DEBUG)
		DRV_VENC_DBG("set_chn_param: p_chn_handle=%p p_chn_vars=%p\n",
			     p_chn_handle, p_chn_vars);
	prect = &p_chn_vars->st_chn_param.st_crop_cfg.st_rect;
	pvecb = &p_chn_handle->enc_ctx.base;

	osal_memcpy(&p_chn_vars->st_chn_param, pst_chn_param, sizeof(venc_chn_param_s));

	if ((prect->x & 0xF) || (prect->y & 0xF)) {
		prect->x &= (~0xF);
		prect->y &= (~0xF);
	}

	pvecb->x = prect->x;
	pvecb->y = prect->y;

	return ret;
}

int drv_venc_get_chn_param(venc_chn ve_chn, venc_chn_param_s *pst_chn_param)
{
	int ret = 0;
	venc_chn_param_s *pvcp;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	pvcp = &p_chn_handle->p_chn_vars->st_chn_param;

	osal_memcpy(pst_chn_param, pvcp, sizeof(venc_chn_param_s));

	return ret;
}

int drv_venc_insert_userdata(venc_chn ve_chn, unsigned char *pu8_data, unsigned int u32_len)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pu8_data == NULL || u32_len == 0) {
		ret = -2;
		DRV_VENC_ERR("no user data\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	if (en_type == PT_JPEG || en_type == PT_MJPEG)
		ret = _drv_venc_jpeg_insert_userdata(p_chn_handle, pu8_data, u32_len);
	else if (en_type == PT_H264 || en_type == PT_H265)
		ret = _drv_venc_h26x_insert_userdata(p_chn_handle, pu8_data, u32_len);


	if (ret != 0)
		DRV_VENC_ERR("failed to insert user data %d", ret);
	return ret;
}


int drv_venc_set_h264_entropy(venc_chn ve_chn,
				const venc_h264_entropy_s *pst_h264_entropy)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_attr_s *p_venc_attr;
	venc_enc_ctx *p_enc_ctx;
	venc_h264_entropy_s h264_entropy;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_entropy == NULL) {
		DRV_VENC_ERR("no user data\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_venc_attr = &p_chn_handle->p_chn_attr->st_venc_attr;
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (p_venc_attr->en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (p_venc_attr->u32_profile == H264E_PROFILE_BASELINE) {
		if (pst_h264_entropy->u32_entropy_enc_mode_i !=
				H264E_ENTROPY_CAVLC ||
			pst_h264_entropy->u32_entropy_enc_mode_p !=
				H264E_ENTROPY_CAVLC) {
			DRV_VENC_ERR(
				"h264 Baseline Profile only supports CAVLC\n");
			return DRV_ERR_VENC_NOT_SUPPORT;
		}
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	osal_memcpy(&h264_entropy, pst_h264_entropy, sizeof(venc_h264_entropy_s));
	ret = _drv_venc_h264_set_entropy(p_chn_handle, &h264_entropy);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h264_entropy, &h264_entropy,
			   sizeof(venc_h264_entropy_s));
	} else {
		DRV_VENC_ERR("failed to set h264 entropy %d", ret);
		ret = DRV_ERR_VENC_H264_ENTROPY;
	}

	return ret;
}

int drv_venc_get_h264_entropy(venc_chn ve_chn,
				venc_h264_entropy_s *pst_h264_entropy)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_entropy == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h264 entropy param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	osal_memcpy(pst_h264_entropy, &p_chn_handle->h264_entropy,
		   sizeof(venc_h264_entropy_s));
	return 0;
}

int drv_venc_set_h264_trans(venc_chn ve_chn,
				  const venc_h264_trans_s *pst_h264_trans)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	venc_h264_trans_s h264_trans;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_trans == NULL) {
		DRV_VENC_ERR("no h264 trans param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	osal_memcpy(&h264_trans, pst_h264_trans, sizeof(venc_h264_trans_s));
	ret = _drv_venc_h264_set_trans(p_chn_handle, &h264_trans);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h264_trans, &h264_trans,
			   sizeof(venc_h264_trans_s));
	} else {
		DRV_VENC_ERR("failed to set h264 trans %d", ret);
		ret = DRV_ERR_VENC_H264_TRANS;
	}

	return ret;
}

int drv_venc_get_h264_trans(venc_chn ve_chn, venc_h264_trans_s *pst_h264_trans)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_trans == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h264 trans param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	osal_memcpy(pst_h264_trans, &p_chn_handle->h264_trans, sizeof(venc_h264_trans_s));
	return 0;
}

int drv_venc_set_h265_predunit(venc_chn ve_chn, const venc_h265_pu_s *pst_pred_unit)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	venc_h265_pu_s h265_pred_unit;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_pred_unit == NULL) {
		DRV_VENC_ERR("no h265 PredUnit\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	osal_memcpy(&h265_pred_unit, pst_pred_unit, sizeof(venc_h265_pu_s));
	ret = _drv_venc_h265_set_predunit(p_chn_handle, &h265_pred_unit);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h265_pred_unit, &h265_pred_unit,
			   sizeof(venc_h265_pu_s));
	} else {
		DRV_VENC_ERR("failed to set h265 PredUnit %d", ret);
		ret = DRV_ERR_VENC_H265_PRED_UNIT;
	}

	return ret;
}

int drv_venc_get_h265_predunit(venc_chn ve_chn, venc_h265_pu_s *pst_pred_unit)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_pred_unit == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h265 PredUnit\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	ret = _drv_venc_h265_get_predunit(p_chn_handle, &p_chn_handle->h265_pred_unit);

	if (ret == 0) {
		osal_memcpy(pst_pred_unit, &p_chn_handle->h265_pred_unit, sizeof(venc_h265_pu_s));
	} else {
		DRV_VENC_ERR("failed to get h265 PredUnit %d", ret);
		ret = DRV_ERR_VENC_H265_PRED_UNIT;
	}

	return 0;
}

int drv_venc_set_h265_trans(venc_chn ve_chn,
				  const venc_h265_trans_s *pst_h265_trans)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	venc_h265_trans_s h265_trans;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_trans == NULL) {
		DRV_VENC_ERR("no h265 trans param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	osal_memcpy(&h265_trans, (void *)pst_h265_trans, sizeof(venc_h265_trans_s));
	ret = _drv_venc_h265_set_trans(p_chn_handle, &h265_trans);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h265_trans, &h265_trans,
			   sizeof(venc_h265_trans_s));
	} else {
		DRV_VENC_ERR("failed to set h265 trans %d", ret);
		ret = DRV_ERR_VENC_H265_TRANS;
	}

	return ret;
}

int drv_venc_get_h265_trans(venc_chn ve_chn, venc_h265_trans_s *pst_h265_trans)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_trans == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h265 trans param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return DRV_ERR_VENC_NOT_SUPPORT;
	}

	osal_memcpy(pst_h265_trans, &p_chn_handle->h265_trans, sizeof(venc_h265_trans_s));
	return 0;
}

int
drv_venc_set_superframe_strategy(venc_chn ve_chn,
				   const venc_superframe_cfg_s *pst_super_frm_param)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_chn_vars *p_chn_vars = NULL;
	venc_enc_ctx *p_enc_ctx;
	struct super_frame_s super, *p_super = &super;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_super_frm_param == NULL) {
		DRV_VENC_ERR("pst_super_frm_param = NULL\n");
		return -2;
	}

	if (pst_super_frm_param->super_frm_mode_en != SUPERFRM_NONE &&
		(pst_super_frm_param->u32_super_ifrm_bits_thr == 0 || pst_super_frm_param->u32_super_pfrm_bits_thr == 0)) {
		DRV_VENC_ERR("super_ifrm_bits_thr and super_pfrm_bits_thr must not be zero when super_frm_mode_en is not NONE\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_enc_ctx = &p_chn_handle->enc_ctx;
	p_super->super_frm_mode_en =
		(pst_super_frm_param->super_frm_mode_en == SUPERFRM_NONE) ?
				  DRV_SUPERFRM_NONE :
				  DRV_SUPERFRM_REENCODE_IDR;
	p_super->super_ifrm_bits_thr = pst_super_frm_param->u32_super_ifrm_bits_thr;
	p_super->super_pfrm_bits_thr = pst_super_frm_param->u32_super_pfrm_bits_thr;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_SUPER_FRAME,
					 (void *)p_super);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_vars->st_super_frm_param, (void *)pst_super_frm_param,
			   sizeof(venc_superframe_cfg_s));
	}

	return ret;
}

int drv_venc_get_superframe_strategy(venc_chn ve_chn,
					   venc_superframe_cfg_s *pst_super_frm_param)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_chn_vars *p_chn_vars = NULL;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_super_frm_param == NULL) {
		ret = -2;
		DRV_VENC_ERR("pst_super_frm_param = NULL\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;

	osal_memcpy(pst_super_frm_param, &p_chn_vars->st_super_frm_param,
		   sizeof(venc_superframe_cfg_s));
	return 0;
}

int drv_venc_calc_frame_param(venc_chn ve_chn,
				venc_frame_param_s *pst_frm_param)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	struct frame_param_s frmp, *pfp = &frmp;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_frm_param == NULL) {
		DRV_VENC_ERR("pst_frm_param is NULL\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_CALC_FRAME_PARAM,
					 (void *)(pfp));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret != 0) {
		DRV_VENC_ERR("failed to calculate FrameParam %d", ret);
		ret = DRV_ERR_VENC_FRAME_PARAM;
	}

	pst_frm_param->u32_frame_qp = pfp->u32_frame_qp;
	pst_frm_param->u32_frame_bits = pfp->u32_frame_bits;
	return ret;
}

int drv_venc_set_frame_param(venc_chn ve_chn,
				   const venc_frame_param_s *pst_frm_param)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	venc_chn_vars *p_chn_vars;
	struct frame_param_s frmp, *pfp = &frmp;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_frm_param == NULL) {
		DRV_VENC_ERR("pst_frm_param is NULL\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	pfp->u32_frame_qp = pst_frm_param->u32_frame_qp;
	pfp->u32_frame_bits = pst_frm_param->u32_frame_bits;

	ret = (pfp->u32_frame_qp <= DRV_H26X_FRAME_QP_MAX) ?
		0 : DRV_ERR_VENC_ILLEGAL_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_frame_qp",
			pfp->u32_frame_qp);
		return ret;
	}
	ret = ((pfp->u32_frame_bits >= DRV_H26X_FRAME_BITS_MIN) &&
		(pfp->u32_frame_bits <= DRV_H26X_FRAME_BITS_MAX)) ?
		0 : DRV_ERR_VENC_ILLEGAL_PARAM;
	if (ret != 0) {
		DRV_VENC_ERR("error, %s = %d\n",
			"u32_frame_bits", pfp->u32_frame_bits);
		return ret;
	}

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_FRAME_PARAM,
					 (void *)(pfp));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_vars->frame_param, pst_frm_param,
			   sizeof(venc_frame_param_s));
	} else {
		DRV_VENC_ERR("failed to set FrameParam %d", ret);
		ret = DRV_ERR_VENC_FRAME_PARAM;
	}

	return ret;
}

int drv_venc_get_frame_param(venc_chn ve_chn,
				   venc_frame_param_s *pst_frm_param)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_chn_vars *p_chn_vars;
	venc_frame_param_s *pfp;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_frm_param == NULL) {
		ret = -2;
		DRV_VENC_ERR("no param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_chn_vars = p_chn_handle->p_chn_vars;
	pfp = &p_chn_vars->frame_param;

	osal_memcpy(pst_frm_param, pfp, sizeof(venc_frame_param_s));

	return ret;
}


int drv_venc_set_h264_vui(venc_chn ve_chn, const venc_h264_vui_s *pst_h264_vui)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	venc_h264_vui_s h264_vui;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_vui == NULL) {
		DRV_VENC_ERR("no h264 vui param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	ret = _drv_check_h264_vui_param(pst_h264_vui);
	if (ret != 0) {
		DRV_VENC_ERR("invalid h264 vui param, %d\n", ret);
		return ret;
	}

	osal_memcpy(&h264_vui, pst_h264_vui, sizeof(venc_h264_vui_s));
	ret = _drv_set_h264_vui(p_chn_handle, &h264_vui);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h264_vui, &h264_vui, sizeof(venc_h264_vui_s));
	} else {
		DRV_VENC_ERR("failed to set h264 vui %d", ret);
		ret = DRV_ERR_VENC_H264_VUI;
	}

	return ret;
}

int drv_venc_set_h265_vui(venc_chn ve_chn, const venc_h265_vui_s *pst_h265_vui)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	venc_h265_vui_s h265_vui;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_vui == NULL) {
		DRV_VENC_ERR("no h265 vui param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	ret = _drv_check_h265_vui_param(pst_h265_vui);
	if (ret != 0) {
		DRV_VENC_ERR("invalid h265 vui param, %d\n", ret);
		return ret;
	}

	osal_memcpy(&h265_vui, pst_h265_vui, sizeof(venc_h265_vui_s));
	ret = _drv_set_h265_vui(p_chn_handle, &h265_vui);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h265_vui, &h265_vui, sizeof(venc_h265_vui_s));
	} else {
		DRV_VENC_ERR("failed to set h265 vui %d", ret);
		ret = DRV_ERR_VENC_H265_VUI;
	}

	return ret;
}

int drv_venc_get_h264_vui(venc_chn ve_chn, venc_h264_vui_s *pst_h264_vui)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_vui == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h264 vui param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	osal_memcpy(pst_h264_vui, &p_chn_handle->h264_vui, sizeof(venc_h264_vui_s));
	return 0;
}

int drv_venc_get_h265_vui(venc_chn ve_chn, venc_h265_vui_s *pst_h265_vui)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_vui == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h265 vui param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	osal_memcpy(pst_h265_vui, &p_chn_handle->h265_vui, sizeof(venc_h265_vui_s));
	return 0;
}

int drv_venc_set_h264_slicesplit(venc_chn ve_chn, const venc_h264_slice_split_s *pst_slice_split)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	struct h264_split_s h264_split;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_slice_split == NULL) {
		DRV_VENC_ERR("no h264 split param\n");
		return -2;
	}

	if (pst_slice_split->b_split_enable == 1
			&& pst_slice_split->u32_mb_line_num == 0) {
		DRV_VENC_ERR("invalid h264 split param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	h264_split.b_split_enable = pst_slice_split->b_split_enable;
	h264_split.u32_mb_line_num = pst_slice_split->u32_mb_line_num;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H264_SPLIT,
					 (void *)&h264_split);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h264_split, pst_slice_split, sizeof(venc_h264_slice_split_s));
	} else {
		DRV_VENC_ERR("failed to set h264 split %d", ret);
		ret = DRV_ERR_VENC_H264_SPLIT;
	}

	return ret;
}

int drv_venc_get_h264_slicesplit(venc_chn ve_chn, venc_h264_slice_split_s *pst_h264_split)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_split == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h264 split param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	osal_memcpy(pst_h264_split, &p_chn_handle->h264_split, sizeof(venc_h264_slice_split_s));
	return 0;
}

int drv_venc_set_h265_slicesplit(venc_chn ve_chn, const venc_h265_slice_split_s *pst_slice_split)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	struct h265_split_s h265_split;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_slice_split == NULL) {
		DRV_VENC_ERR("no h265 split param\n");
		return -2;
	}

	if (pst_slice_split->b_split_enable == 1
			&& pst_slice_split->u32_lcu_line_num == 0) {
		DRV_VENC_ERR("invalid h265 split param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	h265_split.b_split_enable = pst_slice_split->b_split_enable;
	h265_split.u32_lcu_line_num = pst_slice_split->u32_lcu_line_num;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H265_SPLIT,
					 (void *)&h265_split);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h265_split, pst_slice_split, sizeof(venc_h265_slice_split_s));
	} else {
		DRV_VENC_ERR("failed to set h265 split %d", ret);
		ret = DRV_ERR_VENC_H265_SPLIT;
	}

	return ret;
}

int drv_venc_get_h265_slicesplit(venc_chn ve_chn, venc_h265_slice_split_s *pst_h265_split)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_split == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h265 split param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	osal_memcpy(pst_h265_split, &p_chn_handle->h265_split, sizeof(venc_h265_slice_split_s));
	return 0;
}

int drv_venc_set_h264_dblk(venc_chn ve_chn, const venc_h264_dblk_s *pst_h264_dblk)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	struct h264_dblk_s h264_dblk;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_dblk == NULL) {
		ret = -2;
		DRV_VENC_ERR("pst_h264_dblk is NULL\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	h264_dblk.disable_deblocking_filter_idc =
		pst_h264_dblk->disable_deblocking_filter_idc;
	h264_dblk.slice_alpha_c0_offset_div2 = pst_h264_dblk->slice_alpha_c0_offset_div2;
	h264_dblk.slice_beta_offset_div2 = pst_h264_dblk->slice_beta_offset_div2;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H264_DBLK, (void *)(&h264_dblk));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);
	if (ret == 0)
		osal_memcpy(&p_chn_handle->h264_dblk, pst_h264_dblk, sizeof(venc_h264_dblk_s));
	else
		DRV_VENC_ERR("failed to set h264 dblk %d", ret);

	return ret;
}

int drv_venc_get_h264_dblk(venc_chn ve_chn, venc_h264_dblk_s *pst_h264_dblk)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_dblk == NULL) {
		ret = -2;
		DRV_VENC_ERR("pst_h264_dblk is NULL\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	osal_memcpy(pst_h264_dblk, &p_chn_handle->h264_dblk, sizeof(venc_h264_dblk_s));
	return 0;
}

int drv_venc_set_h265_dblk(venc_chn ve_chn, const venc_h265_dblk_s *pst_h265_dblk)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	struct h265_dblk_s h265_dblk;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_dblk == NULL) {
		ret = -2;
		DRV_VENC_ERR("pst_h265_dblk is NULL\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	osal_memcpy(&h265_dblk, pst_h265_dblk, sizeof(venc_h265_dblk_s));
	h265_dblk.slice_beta_offset_div2 = pst_h265_dblk->slice_beta_offset_div2;
	h265_dblk.slice_deblocking_filter_disabled_flag =
		pst_h265_dblk->slice_deblocking_filter_disabled_flag;
	h265_dblk.slice_tc_offset_div2 = pst_h265_dblk->slice_tc_offset_div2;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H265_DBLK, (void *)(&h265_dblk));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);
	if (ret == 0)
		osal_memcpy(&p_chn_handle->h264_dblk, pst_h265_dblk, sizeof(venc_h265_dblk_s));
	else
		DRV_VENC_ERR("failed to set h265 dblk %d", ret);

	return ret;
}

int drv_venc_get_h265_dblk(venc_chn ve_chn, venc_h265_dblk_s *pst_h265_dblk)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_dblk == NULL) {
		ret = -2;
		DRV_VENC_ERR("pst_h265_dblk is NULL\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	osal_memcpy(pst_h265_dblk, &p_chn_handle->h265_dblk, sizeof(venc_h265_dblk_s));
	return 0;
}

int drv_venc_set_h264_intrapred(venc_chn ve_chn,
	const venc_h264_intra_pred_s *pst_h264_intra_pred)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	struct h264_intra_pred_s h264_intra_pred;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_intra_pred == NULL) {
		DRV_VENC_ERR("no h264 intra pred param\n");
		return -2;
	}

	if (pst_h264_intra_pred->constrained_intra_pred_flag != 0 &&
			pst_h264_intra_pred->constrained_intra_pred_flag != 1) {
		DRV_VENC_ERR("intra pred param invalid:%u\n"
					, pst_h264_intra_pred->constrained_intra_pred_flag);
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	h264_intra_pred.constrained_intra_pred_flag =
		pst_h264_intra_pred->constrained_intra_pred_flag;

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H264_INTRA_PRED,
					 (void *)&h264_intra_pred);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h264_intra_pred, pst_h264_intra_pred,
			sizeof(venc_h264_intra_pred_s));
	} else {
		DRV_VENC_ERR("failed to set intra pred %d", ret);
		ret = DRV_ERR_VENC_H264_INTRA_PRED;
	}

	return ret;
}

int drv_venc_get_h264_intrapred(venc_chn ve_chn,
	venc_h264_intra_pred_s *pst_h264_intra_pred)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h264_intra_pred == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h264 intra pred param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H264) {
		DRV_VENC_ERR("not h264 encode channel\n");
		return -1;
	}

	osal_memcpy(pst_h264_intra_pred, &p_chn_handle->h264_intra_pred, sizeof(venc_h264_intra_pred_s));
	return 0;
}

int drv_venc_set_h265_sao(venc_chn ve_chn, const venc_h265_sao_s *pst_h265_sao)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	payload_type_e en_type;
	struct h265_sao_s h265_sao;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_sao == NULL) {
		DRV_VENC_ERR("no h265 sao param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	h265_sao.slice_sao_chroma_flag = pst_h265_sao->slice_sao_chroma_flag;
	h265_sao.slice_sao_luma_flag = pst_h265_sao->slice_sao_luma_flag;
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_H265_SAO,
				  (void *)(&h265_sao));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->h265_sao, &h265_sao, sizeof(venc_h265_sao_s));
	} else {
		DRV_VENC_ERR("failed to set h265 sao %d", ret);
		ret = DRV_ERR_VENC_H265_SAO;
	}

	return ret;
}

int drv_venc_get_h265_sao(venc_chn ve_chn, venc_h265_sao_s *pst_h265_sao)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	payload_type_e en_type;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_h265_sao == NULL) {
		ret = -2;
		DRV_VENC_ERR("no h265 sao param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	if (en_type != PT_H265) {
		DRV_VENC_ERR("not h265 encode channel\n");
		return -1;
	}

	osal_memcpy(pst_h265_sao, &p_chn_handle->h265_sao, sizeof(venc_h265_sao_s));
	return 0;
}
static void venc_cb_vpss_sbm_frm_done(void *arg)
{
	struct base_exe_m_cb exe_cb;
	/* Notify vi to send buffer as soon as possible */
	exe_cb.callee = E_MODULE_VPSS;
	exe_cb.caller = E_MODULE_VCODEC;
	exe_cb.cmd_id = VPSS_CB_SBM_FRM_DONE;
	exe_cb.data   = arg;
	base_exe_module_cb(&exe_cb);
}

extern int sbm_wait_interrupt_event(int timeout, u32 mask, u32 *status);

static void venc_cb_vi_retrigger(void)
{
	struct base_exe_m_cb exe_cb;

	exe_cb.callee = E_MODULE_VI;
	exe_cb.caller = E_MODULE_VCODEC;
	exe_cb.cmd_id = VI_CB_QBUF_TRIGGER;
	exe_cb.data = NULL;
	if (base_exe_module_cb(&exe_cb) != 0)
		DRV_VENC_WARN("VI did not accept the deferred SBM retrigger\n");
}

static bool venc_sbm_setup_pending(
	const struct venc_sbm_pending_request *request, bool *hw_locked)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	venc_chn_context *p_chn_handle;
	u8 need_reset;
	u32 ptr_reg;
	int ret;

	if (!p_sbm_handle || !request || !hw_locked)
		return false;

	if (!venc_sbm_pending_route_valid(request)) {
		venc_sbm_pending_clear(request ? request->chn : -1);
		venc_encoder_sbm_priority_clear(request ? request->chn : -1);
		return false;
	}

	p_chn_handle = get_chn_handle(request->chn);
	if (!p_chn_handle || !p_sbm_handle->sbm_info ||
	    p_chn_handle->sbm_state == VENC_SBM_STATE_CHN_CLOSED) {
		DRV_VENC_WARN("deferred SBM start rejected chn=%d cfg=%p state=%d\n",
			request->chn,
			p_sbm_handle->sbm_info,
			p_chn_handle ? p_chn_handle->sbm_state : -1);
		venc_sbm_pending_clear(request->chn);
		venc_encoder_sbm_priority_clear(request->chn);
		return false;
	}

	/*
	 * Protect the shared SBM frame-start programming only.  Holding Coda9
	 * until the producer push would prevent another SBM channel from opening
	 * or starting its encoder instance.
	 */
	if (venc_encoder_has_serial_hw(p_chn_handle)) {
		if (venc_encoder_lock_hw(p_chn_handle, "sbm-setup") != 0) {
			venc_sbm_pending_clear(request->chn);
			venc_encoder_sbm_priority_clear(request->chn);
			return false;
		}
		*hw_locked = true;

		if (!venc_sbm_pending_route_valid(request)) {
			venc_sbm_pending_clear(request->chn);
			venc_encoder_sbm_priority_clear(request->chn);
			venc_encoder_unlock_hw(p_chn_handle,
				"sbm-setup-stopped");
			*hw_locked = false;
			return false;
		}
	}

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	need_reset = p_sbm_handle->need_reset;
	p_sbm_handle->need_reset = 0;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);
	if (need_reset) {
		reset_sbm(0);
		reset_wake_sbm_waitting();
	}

	/* Drop a stale push latch from the previous picture before restarting. */
	vc_sbm_irq_disable(SBM_IRQ_PUSH_BIT);
	clean_sbm_interrupt_flag();
	osal_mutex_lock(&p_sbm_handle->sbm_mutex);
	ret = vc_set_sbm_reg(&p_chn_handle->st_sbm_setting, 1);
	ptr_reg = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
	if (ret != 0 || ptr_reg != 0) {
		DRV_VENC_ERR("deferred SBM setup failed chn=%d ret=%d reg94=0x%08x\n",
			request->chn, ret, ptr_reg);
		venc_sbm_pending_clear(request->chn);
		venc_encoder_sbm_priority_clear(request->chn);
		venc_sbm_request_reset("deferred-sbm-setup-fail", request->chn);
		if (*hw_locked) {
			venc_encoder_unlock_hw(p_chn_handle, "sbm-setup-fail");
			*hw_locked = false;
		}
		return false;
	}
	if (*hw_locked) {
		venc_encoder_unlock_hw(p_chn_handle, "sbm-frame-start");
		*hw_locked = false;
	}
	vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);

	/* Owner must be active before ready is published, or a retry could race. */
	venc_sbm_owner_start(request->chn, request->snr_num,
		request->frm_num, request->generation);
	osal_spin_lock(&p_sbm_handle->sbm_spin);
	p_sbm_handle->sbm_start_ready = 1;
	p_sbm_handle->sbm_start_pending = 0;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);

	VENC_SBM_DUMP("switch-after-deferred-setup", request->chn);
	DRV_VENC_INFO("SBM deferred setup+start chn=%d gen=%u snr=%u frm=%llu slices=%u\n",
		request->chn, request->generation, request->snr_num,
		(unsigned long long)request->frm_num,
		venc_encoder_expected_sbm_slices(p_chn_handle));
	venc_cb_vi_retrigger();
	return true;
}

static bool venc_sbm_wait_deferred_push(
	const struct venc_sbm_pending_request *request, u32 *irq_status)
{
	u32 status;
	int wait_ret;

	while (!osal_kthread_should_stop()) {
		venc_sbm_context *p_sbm_handle = get_sbm_ctx();

		if (p_sbm_handle && p_sbm_handle->sbm_exit)
			return false;
		if (!venc_sbm_pending_route_valid(request))
			return false;

		status = 0;
		wait_ret = sbm_wait_interrupt_event(WAIT_SBM_TIMEOUT,
			(1U << SBM_IRQ_PUSH_BIT), &status);
		if (wait_ret == -1) {
			DRV_VENC_ERR("deferred SBM push timeout chn=%d reg94=0x%08x\n",
				request->chn, vc_lite_mmu_read_reg(REG_SBM, 0x94));
			return false;
		}
		if (status & (1U << SBM_IRQ_PUSH_BIT)) {
			*irq_status = status;
			return true;
		}
	}

	return false;
}

static int venc_sbm_send_frame_thread(void *data)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_sbm_context *p_sbm_handle = NULL;
	video_frame_info_s st_video_frame_info;
	osal_timeval ts;
		u32 irq_status;
		uint64_t send_start_us;
		bool hw_locked = false;
		venc_chn work_sbm_chn;
		struct venc_sbm_pending_request pending_request;
		bool have_pending;
		int wait_ret;
		bool frame_failed;
		u32 done_reg;
	u32 expected_slices;
	venc_chn failed_chn;

	vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
	(void) data;
	p_sbm_handle = get_sbm_ctx();
	VENC_SBM_DBG("thread-start irq-push-enabled\n");
	VENC_SBM_DUMP("thread-start", -1);
	while (!osal_kthread_should_stop()) {
		if (p_sbm_handle->sbm_exit)
			break;

		/*
		 * PM suspend handshake: when a suspend is in progress, stop
		 * touching SBM/coda9 hardware and ack, then sleep until resume.
		 * Checked at the loop top only, so an in-flight picture always
		 * finishes before we pause (suspend drains it separately).
		 */
		if (osal_atomic_read(&p_sbm_handle->sbm_pause_atomic)) {
			osal_atomic_set(&p_sbm_handle->sbm_paused_atomic, 1);
			osal_wait_wakeup(&p_sbm_handle->sbm_pause_wait);
			while (osal_atomic_read(&p_sbm_handle->sbm_pause_atomic) &&
			       !p_sbm_handle->sbm_exit &&
			       !osal_kthread_should_stop()) {
				osal_msleep(20);
			}
			osal_atomic_set(&p_sbm_handle->sbm_paused_atomic, 0);
			if (p_sbm_handle->sbm_exit)
				break;
			continue;
		}

		/*
		 * One VPSS push IRQ starts one encoder picture.  The producer and
		 * consumer counters describe slices of that picture, not queued
		 * pictures.  Treating push != pop as another frame re-submits the
		 * same Coda command before GetStream handles its completion IRQ.
		 * sbm_wait_interrupt() consumes a latched IRQ, so it also covers an
		 * IRQ which arrived before this thread reached the wait.
		 */
		irq_status = 0;
		frame_failed = false;
		done_reg = 0;
		expected_slices = 0;
		p_chn_handle = NULL;
		work_sbm_chn = -1;
		wait_ret = 0;

		have_pending = venc_sbm_pending_take(&pending_request);
		if (!have_pending) {
			wait_ret = sbm_wait_interrupt_event(
					VENC_SBM_IDLE_WAIT_TIMEOUT_MS,
					(1U << SBM_IRQ_PUSH_BIT), &irq_status);
			/* A switch callback may race with IRQ wakeup. */
			have_pending = venc_sbm_pending_take(&pending_request);
		}
		if (!have_pending) {
			if (p_sbm_handle->sbm_exit)
				break;

			if (wait_ret == -1) {
				VENC_SBM_DBG("irq-wait-timeout timeout_ms=%d curr_chn=%d exit=%u\n",
					WAIT_SBM_TIMEOUT,
					p_sbm_handle->curr_sbm_chn,
					p_sbm_handle->sbm_exit);
				VENC_SBM_DUMP("irq-wait-timeout",
					p_sbm_handle->curr_sbm_chn);
				if (!p_sbm_handle->jpeg_en) {
					DRV_VENC_LOG("wait 0x94=0x%x 0x90=0x%x\n",
						vc_lite_mmu_read_reg(REG_SBM, 0x94),
						vc_lite_mmu_read_reg(REG_SBM, 0x90));
					DRV_VENC_LOG("wait sbm irq timeout\n");
				}
				continue;
			} else if (!(irq_status & (1U << SBM_IRQ_PUSH_BIT))) {
				VENC_SBM_DBG("ignore non-push sbm irq status=0x%08x\n",
					irq_status);
				continue;
			}
		} else {
			p_chn_handle = get_chn_handle(pending_request.chn);
			hw_locked = false;
			if (!venc_sbm_setup_pending(&pending_request,
					&hw_locked))
				continue;
			if (!venc_sbm_wait_deferred_push(&pending_request,
					&irq_status)) {
				venc_sbm_abort_channel_state(pending_request.chn,
					"deferred-sbm-push-fail");
				venc_sbm_request_reset("deferred-sbm-push-fail",
					pending_request.chn);
				if (hw_locked) {
					venc_encoder_unlock_hw(p_chn_handle,
						"sbm-push-fail");
					hw_locked = false;
				}
				continue;
			}
			work_sbm_chn = pending_request.chn;
		}
		if (osal_kthread_should_stop() || g_venc_chns_ctx == NULL)
		{
			if (hw_locked) {
				venc_encoder_unlock_hw(p_chn_handle,
					"sbm-thread-stop");
				hw_locked = false;
			}
			break;
		}

		if (p_sbm_handle->sbm_exit) {
			if (hw_locked) {
				venc_encoder_unlock_hw(p_chn_handle,
					"sbm-thread-exit");
				hw_locked = false;
			}
			break;
		}

		osal_spin_lock(&p_sbm_handle->sbm_spin);
		if (work_sbm_chn < 0)
			work_sbm_chn = p_sbm_handle->curr_sbm_chn;
		osal_spin_unlock(&p_sbm_handle->sbm_spin);

			ret = _check_venc_chn_handle(work_sbm_chn);
			if (ret == DRV_ERR_VENC_UNEXIST) {
				DRV_VENC_ERR("VENC closed\n");
				if (hw_locked) {
					venc_encoder_unlock_hw(p_chn_handle,
						"sbm-venc-closed");
					hw_locked = false;
				}
				break;
		} else if (ret == DRV_ERR_VENC_INVALID_CHNID) {
			DRV_VENC_ERR("VENC chn(%d) closed\n", work_sbm_chn);
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}

				p_chn_handle = get_chn_handle(work_sbm_chn);
		if (!p_chn_handle) {
			DRV_VENC_ERR("VENC chn(%d) handle missing\n",
				work_sbm_chn);
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
		if (!venc_sbm_push_channel_still_valid(work_sbm_chn,
				"before-ready-slot"))
		{
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
		if (p_chn_handle->is_encoding) {
			VENC_SBM_DBG("ignore push while frame pending chn=%d\n",
				p_chn_handle->ve_chn);
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
		ret = venc_wait_async_stream_slot(p_chn_handle, "sbm");
		if (ret != 0) {
			DRV_VENC_WARN("defer SBM encode chn=%d because async ready full/stopped ret=%d\n",
				p_chn_handle->ve_chn, ret);
			if (hw_locked) {
				frame_failed = true;
				goto frame_cleanup_unlocked;
			}
			continue;
		}
		if (!venc_sbm_push_channel_still_valid(work_sbm_chn,
				"after-ready-slot"))
		{
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
		if (!venc_encoder_has_unconsumed_sbm_push(p_chn_handle)) {
			DRV_VENC_ERR("SBM push has no unconsumed slice chn=%d reg94=0x%08x\n",
				p_chn_handle->ve_chn,
				vc_lite_mmu_read_reg(REG_SBM, 0x94));
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
			VENC_SBM_DBG("push-irq chn=%d state=%d enable=%u snr=%u frm=%llu "
					"vpss_pos=y%d/uv%d\n", p_chn_handle->ve_chn,
				p_chn_handle->sbm_state, p_chn_handle->chn_enable,
				p_sbm_handle->st_sbm_info.snr_num,
				(unsigned long long)p_sbm_handle->st_sbm_info.frm_num,
				p_sbm_handle->y_pos, p_sbm_handle->uv_pos);
			VENC_SBM_DUMP("push-irq", p_chn_handle->ve_chn);
			venc_sbm_owner_mark_push(p_chn_handle->ve_chn);
		/* Do not compare the VPSS position callback with the current SBM read
		 * pointer here.  VPSS reports the pointer at scheduler time (before its
		 * job runs), while frm_start intentionally realigns the ring at each
		 * frame boundary.  The two values therefore refer to different frame
		 * epochs; treating a difference as an error drops every subsequent frame
		 * (the observed "sbm mismatch ... vpss y=0 uv=0"). */

		osal_memcpy(&st_video_frame_info, &p_chn_handle->st_video_frame_info,
			sizeof(video_frame_info_s));

		osal_mutex_lock(&p_sbm_handle->sbm_mutex);
		p_sbm_handle->cur_sbm_seting = &p_chn_handle->st_sbm_setting;
		if (p_chn_handle->sbm_state == VENC_SBM_STATE_IDLE) {
			/* The complete SBM setup (0x00, 0x20~0x3c and source windows)
			 * was programmed by drv_venc_set_sbm_info() before VPSS started.
			 * Do not reprogram it after the first push IRQ: VPSS may already
			 * have filled ring slots at this point. */
			set_sbm_enable(p_chn_handle, 1);
			p_chn_handle->sbm_state = VENC_SBM_STATE_FRM_RUN;
			VENC_SBM_DBG("state idle->run chn=%d\n", p_chn_handle->ve_chn);
		}
		if (!p_chn_handle->chn_enable
			|| p_chn_handle->sbm_state != VENC_SBM_STATE_FRM_RUN) {
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
			p_chn_handle->st_video_frame_info.video_frame.private_data =
				(void *)&p_sbm_handle->st_sbm_info;
		if (!venc_sbm_try_mark_submit_once(p_chn_handle->ve_chn)) {
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
			frame_failed = true;
			goto frame_cleanup_unlocked;
		}
		expected_slices = venc_encoder_expected_sbm_slices(p_chn_handle);
		p_chn_handle->is_encoding = 1;
			osal_gettimeofday(&ts);
			p_chn_handle->enc_ctx.base.u64_pts =
				ts.tv_sec * 1000000 + ts.tv_usec;
			p_chn_handle->st_video_frame_info.video_frame.pts =
				p_chn_handle->enc_ctx.base.u64_pts;
			if (venc_encoder_has_serial_hw(p_chn_handle) && !hw_locked) {
				venc_chn lock_chn = p_chn_handle->ve_chn;

				osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
				ret = venc_encoder_lock_hw(p_chn_handle, "sbm");
				if (ret == 0)
					hw_locked = true;
				osal_mutex_lock(&p_sbm_handle->sbm_mutex);
				p_chn_handle = get_chn_handle(lock_chn);
				if (ret != 0 || !p_chn_handle ||
				    !p_chn_handle->chn_enable ||
				    p_chn_handle->sbm_state !=
					    VENC_SBM_STATE_FRM_RUN) {
					venc_sbm_owner_mark_send_result(lock_chn,
						ret);
					frame_failed = true;
					goto frame_cleanup_locked;
				}
			}
			if (venc_encoder_has_serial_hw(p_chn_handle) && !hw_locked)
			{
				frame_failed = true;
				goto frame_cleanup_locked;
			}
			send_start_us = _drv_get_current_time_us();
			ret = drv_venc_send_frame(p_chn_handle->ve_chn,
				&p_chn_handle->st_video_frame_info, -1);
			if (ret != 0) {
				if (ret == DRV_ERR_VENC_BUSY) {
					venc_cb_vpss_sbm_frm_done(
							(void *)&p_chn_handle->ve_chn);
				}
				frame_failed = true;
			}
			venc_sbm_owner_mark_send_result(p_chn_handle->ve_chn, ret);
			VENC_SBM_DBG("send-frame-return chn=%d gen=%u ret=%d\n",
				p_chn_handle->ve_chn,
				venc_route_generation(p_chn_handle->ve_chn), ret);
			VENC_SBM_DUMP("send-frame-return", p_chn_handle->ve_chn);
			if (ret == 0 && venc_defer_stream_ready(p_chn_handle)) {
				int done_chn = p_chn_handle->ve_chn;
				int validate_ret;

				osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
				DRV_VENC_INFO("%s SBM wait frame done start chn=%d\n",
					venc_encoder_name(p_chn_handle), done_chn);
				ret = venc_encoder_wait_sbm_frame_done(p_chn_handle);
				if (hw_locked) {
					venc_encoder_unlock_hw(p_chn_handle,
						"sbm-wait-done");
					hw_locked = false;
				}
				osal_mutex_lock(&p_sbm_handle->sbm_mutex);
				DRV_VENC_INFO("%s SBM wait frame done end chn=%d ret=%d\n",
					venc_encoder_name(p_chn_handle), done_chn, ret);
				p_chn_handle = get_chn_handle(done_chn);
				if (!p_chn_handle) {
					DRV_VENC_ERR("SBM channel %d gone after wait frame done\n",
						done_chn);
					work_sbm_chn = done_chn;
					p_chn_handle = NULL;
					frame_failed = true;
					goto frame_cleanup_locked;
				}
				if (ret == 0)
					ret = venc_encoder_capture_done_stream(
						p_chn_handle);
				if (ret != 0) {
					DRV_VENC_ERR("%s SBM wait frame done failed, chn=%d ret=%d\n",
						venc_encoder_name(p_chn_handle),
						done_chn, ret);
					frame_failed = true;
				} else {
					validate_ret = venc_encoder_validate_sbm_complete(
						p_chn_handle, expected_slices,
						&done_reg);
					if (validate_ret != 0) {
						frame_failed = true;
					} else {
						_drv_update_venc_irq_time_fallback(
							p_chn_handle,
							_drv_get_current_time_us(),
							send_start_us,
							"backend-sbm-wait-done");
						venc_sbm_owner_mark_hw_done(done_chn);
						vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
						VENC_SBM_DUMP("next-frame-irq-armed",
							done_chn);
						p_chn_handle->bind_stream_pending = 1;
						venc_sbm_pending_clear(done_chn);
						venc_sbm_owner_mark_vpss_done(done_chn);
						venc_cb_vpss_sbm_frm_done(
							(void *)&done_chn);
						venc_mark_stream_ready(p_chn_handle,
							"backend-sbm-wait-done");
					}
				}
				p_chn_handle->is_encoding = 0;
			}
frame_cleanup_locked:
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
frame_cleanup_unlocked:
			if (frame_failed) {
				failed_chn = p_chn_handle ?
					p_chn_handle->ve_chn : work_sbm_chn;

				if (failed_chn >= 0) {
					venc_sbm_abort_channel_state(failed_chn,
						"backend-sbm-frame-fail");
					venc_sbm_request_reset(
						"backend-sbm-frame-fail", failed_chn);
				}
			}
			if (hw_locked) {
				venc_encoder_unlock_hw(p_chn_handle,
					"sbm-unhandled");
				hw_locked = false;
			}
			if (p_chn_handle) {
				osal_wait_wakeup(&p_chn_handle->wait_frm_done);
				VENC_SBM_DUMP("send-frame-return",
					p_chn_handle->ve_chn);
				DRV_VENC_INFO("send end chn=%d gen=%u ret=%d; deferred SBM done is handled in worker before GetStream\n",
					p_chn_handle->ve_chn,
					venc_route_generation(p_chn_handle->ve_chn),
					ret);
			}
		}
	DRV_VENC_LOG("sbm_send_frame_thread exit\n");
	osal_kthread_exit();
	return ret;
}

int drv_venc_set_sbm_info(int venc_chn, struct sbm_cfg *sbm_info, int s32_milli_sec)
{
	venc_chn_context *p_chn_handle;
	venc_sbm_context *p_sbm_handle;
	video_frame_info_s st_virt_video_frame;
	video_frame_s *pst_vframe = &st_virt_video_frame.video_frame;
	struct venc_sbm_setting_s st_sbm_setting = {0};
	p_sbm_handle = get_sbm_ctx();

	if (!p_sbm_handle || !sbm_info)
		return -1;

	if (!p_sbm_handle->sbm_info) {
		p_sbm_handle->sbm_info = osal_calloc(sizeof(struct sbm_cfg), 1);
		if (!p_sbm_handle->sbm_info) {
			DRV_VENC_ERR("alloc sbm_info failed\n");
			return -1;
		}
	}
	if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM) {
		DRV_VENC_INFO("11 venc chn no create\n");
		return -1;
	}
	p_chn_handle = get_chn_handle(venc_chn);
	if (!p_chn_handle) {
		DRV_VENC_INFO("venc chn no create\n");
		return -1;
	}

	/*
	 * Keep the legacy global copy current for the fallback start path.
	 * The actual frame geometry is stored in p_chn_handle->st_sbm_setting;
	 * without this refresh, the second channel can inherit channel 0's
	 * dimensions and addresses.
	 */
	osal_mutex_lock(&p_sbm_handle->sbm_mutex);
	osal_memcpy(p_sbm_handle->sbm_info, sbm_info, sizeof(struct sbm_cfg));
	/* Producer positions are per-frame callbacks and restart from zero. */
	p_sbm_handle->y_pos = 0;
	p_sbm_handle->uv_pos = 0;
	osal_mutex_unlock(&p_sbm_handle->sbm_mutex);

	p_sbm_handle->curr_sbm_chn = venc_chn;
	VENC_SBM_DBG("set-info-enter chn=%d wait_ms=%d slice=%u line=%u size=%ux%u fmt=%u "
		"y=%llx uv=%llx p2=%llx stride=%u/%u/%u\n",
		venc_chn, s32_milli_sec, sbm_info->slice_num, sbm_info->line_num,
		sbm_info->width, sbm_info->height, sbm_info->pixel_format,
		(unsigned long long)sbm_info->phy_addr[0],
		(unsigned long long)sbm_info->phy_addr[1],
		(unsigned long long)sbm_info->phy_addr[2],
		sbm_info->stride[0], sbm_info->stride[1], sbm_info->stride[2]);
	if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H265) {
		st_sbm_setting.codec = 0x1;
	} else if (p_chn_handle->p_chn_attr->st_venc_attr.en_type == PT_H264) {
		st_sbm_setting.codec = 0x2;
	} else {
		st_sbm_setting.codec = 0x4;
	}
	st_sbm_setting.sb_mode = 1;
	st_sbm_setting.sb_nb = sbm_info->slice_num;
	st_sbm_setting.sb_size = (sbm_info->line_num == 64 ? 0 : 1); //64 line
	st_sbm_setting.y_stride = sbm_info->stride[0];
	st_sbm_setting.uv_stride = sbm_info->stride[1];
	st_sbm_setting.src_height = sbm_info->height;

	osal_memset(pst_vframe, 0, sizeof(*pst_vframe));
	pst_vframe->pixel_format = sbm_info->pixel_format;
	pst_vframe->width = sbm_info->width;
	pst_vframe->height = sbm_info->height;
	pst_vframe->stride[0] = sbm_info->stride[0];
	pst_vframe->stride[1] = sbm_info->stride[1];
	pst_vframe->stride[2] = sbm_info->stride[2];

	pst_vframe->time_ref = 0;
	pst_vframe->pts = 0;
	pst_vframe->dynamic_range = DYNAMIC_RANGE_SDR8;

	st_sbm_setting.sb_ybase1 = 0;
	st_sbm_setting.sb_uvbase1 = 0;
	st_sbm_setting.sb_ybase = sbm_info->phy_addr[0];
	st_sbm_setting.sb_uvbase = sbm_info->phy_addr[1];
	pst_vframe->phyaddr[0] = VC_SBM_PRI_MMU_LUNMA_ADDR;
	pst_vframe->phyaddr[1] = VC_SBM_PRI_MMU_CR_ADDR;
	st_sbm_setting.src_ybase = pst_vframe->phyaddr[0];
	st_sbm_setting.src_uvbase = pst_vframe->phyaddr[1];

	if (!p_sbm_handle->sbm_clk_en) {
		if (sbm_combo_clk_enable()) {
			DRV_VENC_ERR("sbm combo clk enable failed\n");
			return -1;
		}
		p_sbm_handle->sbm_clk_en = 1;
	}

	/* The first route seeds the shared map.  Later routes only store their
	 * per-channel map; the worker programs it before each producer switch. */
	if (!p_sbm_handle->p_sbm_enc_thread) {
		osal_mutex_lock(&p_sbm_handle->sbm_mutex);
		if (vc_set_sbm_reg(&st_sbm_setting, 0) != 0) {
			osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
			DRV_VENC_ERR("initial SBM setup failed chn=%d\n", venc_chn);
			return -1;
	}
		osal_mutex_unlock(&p_sbm_handle->sbm_mutex);
	} else {
		DRV_VENC_INFO("defer initial SBM map chn=%d until producer switch\n", venc_chn);
	}
	VENC_SBM_DUMP("set-info-after-map", venc_chn);
	/* Read back the hardware SBM map immediately after programming it.  The
	 * VENC consumer must use the same Y/UV ring addresses supplied by VPSS. */
	DRV_VENC_INFO("SBM_COMPARE_VENC chn=%d codec=%u mode=%u size=%ux%u line=%u slices=%u "
		"vp_y=0x%llx vp_uv=0x%llx stride=%u/%u src_y=0x%x src_uv=0x%x\n",
		venc_chn, st_sbm_setting.codec, st_sbm_setting.sb_mode,
		st_sbm_setting.src_height ? sbm_info->width : 0,
		st_sbm_setting.src_height, sbm_info->line_num, sbm_info->slice_num,
		(unsigned long long)sbm_info->phy_addr[0],
		(unsigned long long)sbm_info->phy_addr[1],
		st_sbm_setting.y_stride, st_sbm_setting.uv_stride,
		st_sbm_setting.src_ybase, st_sbm_setting.src_uvbase);
	DRV_VENC_INFO("SBM_COMPARE_VENC_REG chn=%d [00]=0x%08x [0c]=0x%08x "
		"[20]=0x%08x [24]=0x%08x [28]=0x%08x [2c]=0x%08x "
		"[30]=0x%08x [34]=0x%08x [38]=0x%08x [3c]=0x%08x\n",
		venc_chn,
		vc_lite_mmu_read_reg(REG_SBM, 0x00),
		vc_lite_mmu_read_reg(REG_SBM, 0x0c),
		vc_lite_mmu_read_reg(REG_SBM, 0x20),
		vc_lite_mmu_read_reg(REG_SBM, 0x24),
		vc_lite_mmu_read_reg(REG_SBM, 0x28),
		vc_lite_mmu_read_reg(REG_SBM, 0x2c),
		vc_lite_mmu_read_reg(REG_SBM, 0x30),
		vc_lite_mmu_read_reg(REG_SBM, 0x34),
		vc_lite_mmu_read_reg(REG_SBM, 0x38),
		vc_lite_mmu_read_reg(REG_SBM, 0x3c));

	osal_memcpy(&p_chn_handle->st_sbm_setting, &st_sbm_setting,
		sizeof(struct venc_sbm_setting_s));

	DRV_VENC_INFO("st_sbm_setting.sb_ybase = 0x%x, st_sbm_setting.sb_uvbase = 0x%x\n",
		st_sbm_setting.sb_ybase, st_sbm_setting.sb_uvbase);

	DRV_VENC_INFO("st_sbm_setting.src_ybase = 0x%x, st_sbm_setting.src_uvbase = 0x%x\n",
		st_sbm_setting.src_ybase, st_sbm_setting.src_uvbase);

	DRV_VENC_INFO(" (P0:0x%llx, P1:0x%llx) (S0:%d, S1:%d)\n", pst_vframe->phyaddr[0], pst_vframe->phyaddr[1],
					pst_vframe->stride[0], pst_vframe->stride[1]);
	DRV_VENC_INFO(" (W:%d, H:%d)\n", pst_vframe->width, pst_vframe->height);

	osal_memcpy(&p_chn_handle->st_video_frame_info, &st_virt_video_frame,
			sizeof(video_frame_info_s));

	if (p_chn_handle->sbm_state != VENC_SBM_STATE_IDLE)
		DRV_VENC_INFO("p_chn_handle->sbm_state(%d) != VENC_SBM_STATE_IDLE",
			p_chn_handle->sbm_state);

	p_chn_handle->sbm_state = VENC_SBM_STATE_IDLE;

	if (!p_sbm_handle->p_sbm_enc_thread) {
		p_sbm_handle->p_sbm_enc_thread = osal_kthread_create(venc_sbm_send_frame_thread,
						(void *)NULL, "cvitask_vc_sb", 8192);
		if (!p_sbm_handle->p_sbm_enc_thread) {
			DRV_VENC_ERR(
				"venc-sbm-send_frame_threadfor chn %d\n",
				venc_chn);
			goto SBM_SET_FAILURE;
		}
		osal_kthread_set_priority(p_sbm_handle->p_sbm_enc_thread,
			OSAL_TASK_PRIORITY_ABOVE_HIGH);
	}
	return 0;
SBM_SET_FAILURE:
	return -1;
}

static int venc_sbm_en_dummy_push(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;

	// Enable sb dummy push
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x14);
	reg |= 0x1;  // reg_pri_push_ow_en bit0
	vc_lite_mmu_write_reg(REG_SBM, 0x14, reg);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x14 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x14));

	return ret;
}

static int venc_sbm_trig_dummy_push(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;
	int pop_cnt_pri = 0;
	int push_cnt_pri = 0;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x\n", reg);

	push_cnt_pri = reg & 0x3F;
	pop_cnt_pri = (reg >> 16) & 0x3F;
	DRV_VENC_INFO("push_cnt_pri=%d, pop_cnt_pri=%d\n", push_cnt_pri, pop_cnt_pri);

	if (push_cnt_pri == pop_cnt_pri) {
		reg = vc_lite_mmu_read_reg(REG_SBM, 0x14);
		reg |= 0x4;  // reg_pri_push_ow bit2
		vc_lite_mmu_write_reg(REG_SBM, 0x14, reg);
		DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x94));
	}

	return ret;
}
static int venc_sbm_dis_dummy_push(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x14);
	reg &= (~0x1);  // reg_pri_push_ow_en bit0
	vc_lite_mmu_write_reg(REG_SBM, 0x14, reg);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x14 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x14));

	return ret;
}

int sbm_skip_overflow_frm(venc_chn ve_chn, struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	venc_enc_ctx *p_enc_ctx;
	int s32_count = 0;
	int max_count = 0;
	unsigned int u32_reg94;
	unsigned int u32_reg90;
	unsigned int u32_reg80;


	DRV_VENC_DBG("ve_chn = %d\n", ve_chn);
	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);

	p_enc_ctx = &p_chn_handle->enc_ctx;

	ret = venc_sbm_en_dummy_push(pst_sbm_setting);
	p_chn_handle->b_sb_skip_frm = 1;

	// store before skip
	u32_reg80 = vc_lite_mmu_read_reg(REG_SBM, 0x80);
	u32_reg90 = vc_lite_mmu_read_reg(REG_SBM, 0x90);
	u32_reg94 = vc_lite_mmu_read_reg(REG_SBM, 0x94);

	// pri push cnt is 0 just return
	if (!(u32_reg94 & 0x3F)) {
		DRV_VENC_DBG("Chn:%d NO slice pushed, just return,80:0x%x, 90:0x%x, 94:0x%x\n",
			ve_chn, u32_reg80, u32_reg90, u32_reg94);
		ret = 0;
		goto SKIP_FRAME_END;
	}

	if (pst_sbm_setting->sb_size == 0)
		max_count = (pst_sbm_setting->src_height + 63) / 64;
	else
		max_count = (pst_sbm_setting->src_height + 127) / 128;

	// 1ms for 1 slice buff, give more time to process
	max_count *= 3;

	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_FRAME_OVERFLOW, NULL);
	if (ret != 0) {
		DRV_VENC_ERR("set frame overflow failed, ret=%d\n", ret);
		goto SKIP_FRAME_END;
	}

	while (1) {
		ret = venc_sbm_trig_dummy_push(pst_sbm_setting);
		ret = venc_sbm_get_skip_frm_status(pst_sbm_setting);
		if (ret == 1) {
			ret = 0;
			DRV_VENC_INFO("chn:%d pushcnt:%d maxcnt:%d\n", ve_chn, s32_count, max_count);
			DRV_VENC_INFO("SkipFrm done old 80:0x%x, 90:0x%x, 94:0x%x; new 80:0x%x, 90:0x%x, 94:0x%x\n",
				u32_reg80,
				u32_reg90,
				u32_reg94,
				vc_lite_mmu_read_reg(REG_SBM, 0x80),
				vc_lite_mmu_read_reg(REG_SBM, 0x90),
				vc_lite_mmu_read_reg(REG_SBM, 0x94));
			break;
		}
		osal_mdelay(100);
		if (s32_count > max_count) {
			DRV_VENC_ERR("skip one frm fail\n");
			ret = -1;
			break;
		}
		s32_count++;
	}

SKIP_FRAME_END:
	p_chn_handle->b_sb_skip_frm = 0;
	venc_sbm_dis_dummy_push(pst_sbm_setting);

	return ret;
}

int drv_venc_cb_skip_frame(int venc_chn, int s32_milli_sec)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM)
		return -1;

	p_chn_handle =  get_chn_handle(venc_chn);
	if (!p_chn_handle)
		return -1;

	ret = sbm_skip_overflow_frm(venc_chn, &p_chn_handle->st_sbm_setting);

	reset_sbm(0);
	venc_sbm_abort_channel_state(venc_chn, "skip-frame-reset");

	return ret;
}

int drv_venc_cb_snap_jpg_frame(int venc_chn, unsigned int frm_cnt)
{
	int ret = 0;
	venc_chn_context *p_chn_handle;

	if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM)
		return -1;
	p_chn_handle = get_chn_handle(venc_chn);
	if (!p_chn_handle)
		return -1;
	if ((p_chn_handle->p_chn_attr->st_venc_attr.en_type != PT_JPEG) ||
		(p_chn_handle->p_chn_attr->st_venc_attr.en_type != PT_MJPEG)) {
		DRV_VENC_ERR("Can't find jpeg encoder\n");
		return -1;
	}

	p_chn_handle->jpg_frm_skip_cnt = frm_cnt;
	DRV_VENC_INFO("chn(%d), jpg_frm_skip_cnt = %d\n", venc_chn, p_chn_handle->jpg_frm_skip_cnt);

	ret = 0;

	return ret;
}

extern int reg_read(u32 *reg);

int drv_venc_cb_switch_chn(int venc_chn, u8 snr_num, u64 frm_num)
{
	venc_chn_context *p_chn_handle;
	venc_sbm_context *p_sbm_handle;
	u32 generation = 0;
	int ret;

	if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM) {
		DRV_VENC_ERR("venc chn is invalid\n");
		return -1;
	}
	p_chn_handle = get_chn_handle(venc_chn);
	if (!p_chn_handle) {
		DRV_VENC_ERR("venc chn no create\n");
		return -1;
	}
	p_sbm_handle = get_sbm_ctx();
	if (!p_sbm_handle) {
		DRV_VENC_ERR("p_sbm_handle is null\n");
		return -1;
	}
	ret = venc_route_check_sbm_switch(venc_chn, snr_num, frm_num,
		&generation);
	if (ret != 0)
		return ret;

	osal_spin_lock(&p_sbm_handle->sbm_spin);
	if (!p_chn_handle->chn_enable ||
		p_chn_handle->p_chn_vars->chn_state == VENC_CHN_STATE_SUSPEND) {
		osal_spin_unlock(&p_sbm_handle->sbm_spin);
		VENC_SBM_DBG("switch-reject chn=%d snr=%u frm=%llu reason=disabled\n",
			venc_chn, snr_num, (unsigned long long)frm_num);
		return -1;
	}

	if (p_sbm_handle->sbm_start_ready &&
	    p_sbm_handle->pending_sbm_chn == venc_chn &&
	    p_sbm_handle->pending_snr_num == snr_num &&
	    p_sbm_handle->pending_frm_num == frm_num &&
	    p_sbm_handle->pending_generation == generation) {
		g_venc_chns_ctx->active_sbm_chn = venc_chn;
		osal_spin_unlock(&p_sbm_handle->sbm_spin);
		VENC_SBM_DBG("switch-ready chn=%d snr=%u frm=%llu\n",
			venc_chn, snr_num, (unsigned long long)frm_num);
		return 0;
	}

	if (p_sbm_handle->sbm_start_pending) {
		osal_spin_unlock(&p_sbm_handle->sbm_spin);
		DRV_VENC_WARN("defer duplicate SBM switch chn=%d snr=%u frm=%llu pending_chn=%d pending_frm=%llu\n",
			venc_chn, snr_num, (unsigned long long)frm_num,
			p_sbm_handle->pending_sbm_chn,
			(unsigned long long)p_sbm_handle->pending_frm_num);
		return -1;
	}

	p_sbm_handle->curr_sbm_chn = venc_chn;
	g_venc_chns_ctx->active_sbm_chn = venc_chn;
	p_sbm_handle->st_sbm_info.snr_num = snr_num;
	p_sbm_handle->st_sbm_info.frm_num = frm_num;
	p_sbm_handle->pending_sbm_chn = venc_chn;
	p_sbm_handle->pending_snr_num = snr_num;
	p_sbm_handle->pending_frm_num = frm_num;
	p_sbm_handle->pending_generation = generation;
	p_sbm_handle->sbm_start_pending = 1;
	p_sbm_handle->sbm_start_ready = 0;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);
	venc_encoder_sbm_priority_set(p_chn_handle, true);

	/*
	 * This callback may be reached from VI/VPSS online tasklet context with
	 * scheduler spinlocks held.  It must neither sleep on shared encoder
	 * hardware locks nor program the frame-start sequence there.  Queue exactly one
	 * producer request, wake the sleeping SBM worker, and report "not ready"
	 * until that worker owns the encoder and has completed frm_start.
	 */
	VENC_SBM_DBG("switch-deferred chn=%d gen=%u snr=%u frm=%llu state=%d pos=y%d/uv%d\n",
		venc_chn, generation, snr_num, (unsigned long long)frm_num,
		p_chn_handle->sbm_state, p_sbm_handle->y_pos, p_sbm_handle->uv_pos);
	poll_wake_sbm_waitting();
	return -1;
}

int drv_venc_cb_vpss_sbm_pos(int y_pos, int uv_pos)
{
	venc_sbm_context *p_sbm_handle;
	venc_chn curr_sbm_chn;

	p_sbm_handle = get_sbm_ctx();
	if (!p_sbm_handle) {
		DRV_VENC_ERR("p_sbm_handle is null\n");
		return -1;
	}
	/* VPSS reports positions in the same order as venc_vpss_sbm_pos:
	 * Y first, then UV.  Keep them in that order; swapping them makes the
	 * before-send check compare the Y pointer against the UV slot (and vice
	 * versa), which can reset/drop a valid frame or make VENC read the wrong
	 * ring-buffer entry. */
	osal_spin_lock(&p_sbm_handle->sbm_spin);
	p_sbm_handle->y_pos = y_pos;
	p_sbm_handle->uv_pos = uv_pos;
	curr_sbm_chn = p_sbm_handle->curr_sbm_chn;
	osal_spin_unlock(&p_sbm_handle->sbm_spin);
	VENC_SBM_DBG("vpss-pos y=%d uv=%d\n", y_pos, uv_pos);
	venc_sbm_owner_mark_pos(curr_sbm_chn, y_pos, uv_pos);
	return 0;
}

static int venc_sbm_en_dummy_pop(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;

	// Enable sb dummy pop
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x14);
	reg |= 0x10;  // reg_pri_pop_ow_en bit4
	vc_lite_mmu_write_reg(REG_SBM, 0x14, reg);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x14 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x14));

	return ret;
}

static int venc_sbm_trig_dummy_pop(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;
	int pop_cnt_pri = 0;
	int push_cnt_pri = 0;
	int target_slice_cnt = 0;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x94);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x\n", reg);

	push_cnt_pri = reg & 0x3F;
	pop_cnt_pri = (reg >> 16) & 0x3F;
	DRV_VENC_INFO("push_cnt_pri=%d, pop_cnt_pri=%d\n", push_cnt_pri, pop_cnt_pri);
	if (pst_sbm_setting->sb_size == 0)
		target_slice_cnt = (pst_sbm_setting->src_height + 63) / 64;
	else
		target_slice_cnt = (pst_sbm_setting->src_height + 127) / 128;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x90);
	DRV_VENC_INFO("0x80 = 0x%x 0x88 = 0x%x 0x90 = 0x%x 0x94 = 0x%x",
	vc_lite_mmu_read_reg(REG_SBM, 0x80),
	vc_lite_mmu_read_reg(REG_SBM, 0x88),
	vc_lite_mmu_read_reg(REG_SBM, 0x90),
	vc_lite_mmu_read_reg(REG_SBM, 0x94));

	if ((pop_cnt_pri <= target_slice_cnt) && reg) {
		reg = vc_lite_mmu_read_reg(REG_SBM, 0x14);
		reg |= 0x40;  // reg_pri_push_ow bit6
		vc_lite_mmu_write_reg(REG_SBM, 0x14, reg);
		DRV_VENC_INFO("VC_REG_BANK_SBM 0x94 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x94));
	}

	return ret;
}
static int venc_sbm_dis_dummy_pop(struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	int reg = 0;

	reg = vc_lite_mmu_read_reg(REG_SBM, 0x14);
	reg &= (~0x10);  // reg_pri_push_ow_en bit0
	vc_lite_mmu_write_reg(REG_SBM, 0x14, reg);
	DRV_VENC_INFO("VC_REG_BANK_SBM 0x14 = 0x%x\n", vc_lite_mmu_read_reg(REG_SBM, 0x14));

	return ret;
}

int sbm_venc_side_drop_one_frm(venc_chn ve_chn, struct venc_sbm_setting_s *pst_sbm_setting)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	int s32_count = 0;
	int max_count = 0;
	int reg = 0;
	unsigned int u32_reg94;
	unsigned int u32_reg90;
	unsigned int u32_reg80;
#ifdef ENABLE_CODA988_ENC
	int used_hw_drop = 0;
#else
	int used_hw_drop = 1;
#endif
	DRV_VENC_DBG("ve_chn = %d\n", ve_chn);
	reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);

	// bit7 sbc0 h265, bit11 sbc1 h264, bit15 sbc2 jpeg
	if (used_hw_drop) {
		if(pst_sbm_setting->codec == 0x4) {
			vc_sbm_irq_enable(SBM_IRQ_JPEGE_FRAME_DOEN_BIT);
			reg |= (1 << 14);
		} else {
			vc_sbm_irq_enable(SBM_IRQ_FRAME_DOEN_BIT);
			reg |= (1 << 6);
		}
	}

	if (pst_sbm_setting->codec == 0x4)
		reg |= (1 << 15);
	else if (pst_sbm_setting->codec == 0x1)
		reg |= (1 << 7);
	else if (pst_sbm_setting->codec == 0x2)
		reg |= (1 << 11);

	vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
	if (used_hw_drop) {
		DRV_VENC_INFO("used hw drop in\n");
		if (sbm_wait_interrupt(2000) == -1) {
			DRV_VENC_ERR("auto skip fail\n");
		}
		reg = vc_lite_mmu_read_reg(REG_SBM, 0x00);
		reg &= ~(1 << 6);
		reg &= ~(1 << 14);
		vc_lite_mmu_write_reg(REG_SBM, 0x00, reg);
		if(pst_sbm_setting->codec == 0x4)
			vc_sbm_irq_disable(SBM_IRQ_JPEGE_FRAME_DOEN_BIT);
		else
			vc_sbm_irq_disable(SBM_IRQ_FRAME_DOEN_BIT);

		vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
		DRV_VENC_INFO("drop frame done 80:0x%x, 88 0x%x 90:0x%x, 94:0x%x\n",
				vc_lite_mmu_read_reg(REG_SBM, 0x80),
				vc_lite_mmu_read_reg(REG_SBM, 0x88),
				vc_lite_mmu_read_reg(REG_SBM, 0x90),
				vc_lite_mmu_read_reg(REG_SBM, 0x94));
		return 0;
	}
	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);


	ret = venc_sbm_en_dummy_pop(pst_sbm_setting);
	//p_chn_handle->b_sb_skip_frm = 1;

	// store before skip
	u32_reg80 = vc_lite_mmu_read_reg(REG_SBM, 0x80);
	u32_reg90 = vc_lite_mmu_read_reg(REG_SBM, 0x90);
	u32_reg94 = vc_lite_mmu_read_reg(REG_SBM, 0x94);

	// pri push cnt is 0 just return
	if (!(u32_reg94 & 0x3F)) {
		DRV_VENC_DBG("Chn:%d NO slice pushed, just return,80:0x%x, 90:0x%x, 94:0x%x\n",
			ve_chn, u32_reg80, u32_reg90, u32_reg94);
		ret = 0;
		goto SKIP_FRAME_END;
	}

	if (pst_sbm_setting->sb_size == 0)
		max_count = (pst_sbm_setting->src_height + 63) / 64;
	else
		max_count = (pst_sbm_setting->src_height + 127) / 128;

	// 1ms for 1 slice buff, give more time to process
	max_count *= 3;

	while (1) {
		ret = venc_sbm_trig_dummy_pop(pst_sbm_setting);
		ret = venc_sbm_get_skip_frm_status(pst_sbm_setting);
		if (ret == 1) {
			ret = 0;
			DRV_VENC_INFO("chn:%d pushcnt:%d maxcnt:%d\n", ve_chn, s32_count, max_count);
			DRV_VENC_INFO("SkipFrm done old 80:0x%x, 90:0x%x, 94:0x%x; new 80:0x%x, 90:0x%x, 94:0x%x\n",
				u32_reg80,
				u32_reg90,
				u32_reg94,
				vc_lite_mmu_read_reg(REG_SBM, 0x80),
				vc_lite_mmu_read_reg(REG_SBM, 0x90),
				vc_lite_mmu_read_reg(REG_SBM, 0x94));
			break;
		}
		osal_mdelay(1);
		if (s32_count > max_count) {
			DRV_VENC_ERR("skip one frm fail\n");
			ret = -1;
			break;
		}
		s32_count++;
	}

SKIP_FRAME_END:
	p_chn_handle->b_sb_skip_frm = 0;
	venc_sbm_dis_dummy_pop(pst_sbm_setting);

	return ret;
}

#if 0
int drv_venc_set_bh_hwcfg(venc_chn ve_chn,
				  const struct venc_backhoe_hwcfg *phw_cfg)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;
	struct venc_backhoe_hwcfg hw_cfg;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (phw_cfg == NULL) {
		DRV_VENC_ERR("no backhoe hwcfg param\n");
		return -2;
	}

	p_chn_handle = handle->chn_handle[ve_chn];
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return DRV_ERR_VENC_NULL_PTR;
	}

	osal_memcpy(&hw_cfg, phw_cfg, sizeof(struct venc_backhoe_hwcfg));
	ret = _drv_venc_set_bh_hwcfg(p_chn_handle, &hw_cfg);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->bh_hwcfg, &hw_cfg,
			   sizeof(struct venc_backhoe_hwcfg));
	} else {
		DRV_VENC_ERR("failed to set backhoe hwcfg %d", ret);
		ret = DRV_ERR_VENC_BH_HWCFG;
	}

	return ret;
}

int drv_venc_get_bh_hwcfg(venc_chn ve_chn, struct venc_backhoe_hwcfg *hw_cfg)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (hw_cfg == NULL) {
		ret = -2;
		DRV_VENC_ERR("no backhoe hw param\n");
		return ret;
	}

	p_chn_handle = handle->chn_handle[ve_chn];

	osal_memcpy(hw_cfg, &p_chn_handle->bh_hwcfg, sizeof(struct venc_backhoe_hwcfg));
	return 0;
}
#endif
int drv_venc_enable_svc(venc_chn ve_chn, unsigned int enable)
{
	int ret = 0;
	venc_chn_context *p_chn_handle = NULL;
	payload_type_e en_type;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret) {
		DRV_VENC_ERR("_check_venc_chn_handle Error, ret = %d\n", ret);
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	en_type = p_chn_handle->p_chn_attr->st_venc_attr.en_type;

	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (en_type == PT_H264 || en_type == PT_H265) {
		p_chn_handle->svc_enable = enable;
		if (p_enc_ctx->base.ioctl) {
			if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
				DRV_VENC_ERR("can not lock chn_mutex\n");
				return -1;
			}
			ret =
				p_enc_ctx->base.ioctl(p_enc_ctx,
							DRV_H26X_OP_SET_ENABLE_SVC,
							(void *)&enable);
			osal_mutex_unlock(&p_chn_handle->chn_mutex);
			if (ret) {
				DRV_VENC_ERR(
					"DRV_H26X_OP_SET_ENABLE_SVC, %d\n",
					ret);
				return ret;
			}
		}
	}

	return ret;
}

int drv_venc_set_svc_param(venc_chn ve_chn, venc_svc_param_s *pst_svc_param)
{
	int ret = 0;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret) {
		DRV_VENC_ERR("_check_venc_chn_handle, %d\n", ret);
		return ret;
	}

	if (!pst_svc_param) {
		DRV_VENC_ERR("no svc param\n");
		return DRV_ERR_VENC_ILLEGAL_PARAM;
	}

	if (pst_svc_param->complex_scene_detect_en &&
	   pst_svc_param->complex_scene_low_th >=
	   pst_svc_param->complex_scene_hight_th) {
		DRV_VENC_ERR("scene_th error low_th %d, hight_th %d",
				pst_svc_param->complex_scene_low_th,
				pst_svc_param->complex_scene_hight_th);
		return -1;
	}

	if (pst_svc_param->complex_scene_detect_en &&
	   pst_svc_param->middle_min_percent >=
	   pst_svc_param->complex_min_percent) {
		DRV_VENC_ERR("scene bit percent error middle_percent %d, hight_percent %d",
				pst_svc_param->middle_min_percent,
				pst_svc_param->complex_min_percent);
		return -1;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}

	if (check_struct_size(sizeof(venc_svc_param_s), sizeof(struct svc_param_s)))
		return -1;
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_SVC_PARAM,
					 (void *)pst_svc_param);
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (!ret) {
		osal_memcpy(&p_chn_handle->svc_param, pst_svc_param, sizeof(venc_svc_param_s));
	} else {
		DRV_VENC_ERR("failed to set svc param %d", ret);
		ret = DRV_ERR_VENC_SVC_PARAM;
	}

	return ret;
}

int drv_venc_get_svc_param(venc_chn ve_chn, venc_svc_param_s *pst_svc_param)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret) {
		DRV_VENC_ERR("_check_venc_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_svc_param == NULL) {
		ret = DRV_ERR_VENC_ILLEGAL_PARAM;
		DRV_VENC_ERR("no svc param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	osal_memcpy(pst_svc_param, &p_chn_handle->svc_param, sizeof(venc_svc_param_s));
	return 0;
}

void *drv_venc_get_chn_wait(venc_chn ve_chn)
{
	venc_chn_context *p_chn_handle;

	p_chn_handle = get_chn_handle(ve_chn);
	return p_chn_handle->wait_queue.wait;
}

int drv_venc_set_hierarchicalqp(venc_chn ve_chn,
	const venc_hierarchical_qp_s *pst_hierarchical_qp)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_hierarchical_qp == NULL) {
		DRV_VENC_ERR("no hierarchical_qp param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_hierarchical_qp_s), sizeof(struct hierarchical_qp_s)))
		return -1;
	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}
	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_SET_HIER_QP,
				  (void *)(pst_hierarchical_qp));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->st_hierarchical_qp, pst_hierarchical_qp,
			sizeof(venc_hierarchical_qp_s));
	} else {
		DRV_VENC_ERR("failed to set hierarchical_qp %d", ret);
	}

	return ret;
}

int drv_venc_get_hierarchicalqp(venc_chn ve_chn,
				   venc_hierarchical_qp_s *pst_hierarchical_qp)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret) {
		DRV_VENC_ERR("_check_venc_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_hierarchical_qp == NULL) {
		ret = DRV_ERR_VENC_ILLEGAL_PARAM;
		DRV_VENC_ERR("no hierarchical_qp param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	osal_memcpy(pst_hierarchical_qp, &p_chn_handle->st_hierarchical_qp,
		sizeof(venc_hierarchical_qp_s));
	return 0;
}

int drv_venc_set_chn_suspend(void)
{
	venc_chn_context *p_chn_handle = NULL;
	int i = 0;

	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		p_chn_handle = get_chn_handle(i);
		if (p_chn_handle != NULL) {
			venc_chn_vars *p_chn_vars = NULL;

			p_chn_vars = p_chn_handle->p_chn_vars;
			osal_mutex_lock(&p_chn_handle->chn_mutex);
			p_chn_vars->chn_state = VENC_CHN_STATE_SUSPEND;
			osal_mutex_unlock(&p_chn_handle->chn_mutex);
		}
	}
	return 0;
}

/*
 * Pause the SBM worker and wait for the ack. Returns 0 on success,
 * -1 if the worker did not acknowledge within the timeout (either it
 * is stuck in the hardware path or it does not exist).
 * Call AFTER drv_venc_set_chn_suspend() and BEFORE touching SBM registers.
 */
int drv_venc_sbm_pause_for_suspend(int timeout_ms)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();
	int waited = 0;

	if (!p_sbm_handle || !p_sbm_handle->p_sbm_enc_thread)
		return 0;

	osal_atomic_set(&p_sbm_handle->sbm_pause_atomic, 1);
	while (!osal_atomic_read(&p_sbm_handle->sbm_paused_atomic) &&
	       waited < timeout_ms) {
		osal_msleep(10);
		waited += 10;
	}
	if (!osal_atomic_read(&p_sbm_handle->sbm_paused_atomic)) {
		DRV_VENC_ERR("sbm worker pause ack timeout (%d ms)\n", timeout_ms);
		return -1;
	}
	DRV_VENC_LOG("sbm worker paused after %d ms\n", waited);
	return 0;
}

void drv_venc_sbm_resume_from_suspend(void)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();

	if (!p_sbm_handle)
		return;

	osal_atomic_set(&p_sbm_handle->sbm_pause_atomic, 0);
	/* Worker clears sbm_paused_atomic itself on wakeup; also clear here so
	 * back-to-back suspend/resume cycles cannot see a stale ack. */
	osal_atomic_set(&p_sbm_handle->sbm_paused_atomic, 0);
	osal_wait_wakeup(&p_sbm_handle->sbm_pause_wait);
}

/*
 * Quiesce the SBM block for PM suspend.  Must run AFTER the SBM worker is
 * paused (drv_venc_sbm_pause_for_suspend) and the job queues are drained,
 * i.e. when all codec hardware is idle.  With the venc bundle held:
 *  - mask every SBM interrupt source, so no pending/late IRQ can hit the
 *    unclocked SBM registers in hardirq context after the power-domain
 *    gate (silent bus hang on riscv), and
 *  - clear half-pushed frame state (reset_sbm).
 * The bundle hold is dropped unconditionally at the end (even when a live
 * session held it): PM tears the domain down right after, and
 * drv_venc_set_chn_resume() re-establishes the hold on resume/rollback,
 * which keeps the pm_gate snapshot clean (venc bundle always off there).
 */
int drv_venc_sbm_quiesce_for_suspend(void)
{
	venc_sbm_context *p_sbm_handle = get_sbm_ctx();

	if (!p_sbm_handle)
		return 0;

	if (sbm_combo_clk_enable()) {
		DRV_VENC_ERR("quiesce: sbm combo clk enable failed\n");
		return -1;
	}

	vc_sbm_irq_disable(SBM_IRQ_JPEGE_FRAME_DOEN_BIT);
	vc_sbm_irq_disable(SBM_IRQ_FRAME_DOEN_BIT);
	vc_sbm_irq_disable(SBM_IRQ_PUSH_BIT);
	reset_sbm(1);
	sbm_combo_clk_disable();
	return 0;
}

int drv_venc_set_chn_resume(void)
{
	venc_sbm_context *p_sbm_handle = NULL;
	venc_chn_context *p_chn_handle;
	int i = 0;

	p_sbm_handle = get_sbm_ctx();
	if (!p_sbm_handle)
		return -1;
	if (p_sbm_handle->p_sbm_enc_thread) {
		/* Clocks: on the normal resume path the power-domain restore
		 * re-establishes the session hold the suspend gate dropped,
		 * and on the suspend-abort rollback path the hold never left
		 * (the quiesce bracket is refcount-balanced).  Either way the
		 * bundle is on behind the register accesses below; do NOT
		 * enable here - an extra hold would leak at thread exit. */
		DRV_VENC_LOG("sbm resume set reg\n");
		vc_set_sbm_reg(p_sbm_handle->cur_sbm_seting, 0);
	}

	for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
		p_chn_handle = get_chn_handle(i);
		if (p_chn_handle != NULL) {
			venc_chn_vars *p_chn_vars = NULL;

			p_chn_vars = p_chn_handle->p_chn_vars;
			osal_mutex_lock(&p_chn_handle->chn_mutex);
			p_chn_vars->chn_state = VENC_CHN_STATE_START_ENC;
			osal_mutex_unlock(&p_chn_handle->chn_mutex);
		}
	}

	if (p_sbm_handle->p_sbm_enc_thread) {
		DRV_VENC_LOG("sbm resume enable irq\n");
		vc_sbm_irq_enable(SBM_IRQ_PUSH_BIT);
	}
	return 0;
}

int drv_venc_check_chn_is_working(venc_chn ve_chn)
{
	venc_chn_context *p_chn_handle = NULL;
	venc_chn_vars *p_chn_vars = NULL;

	if (g_venc_chns_ctx == NULL)
		return 0;

	p_chn_handle = get_chn_handle(ve_chn);

	if (!p_chn_handle)
		return 0;

	p_chn_vars = p_chn_handle->p_chn_vars;
	if (p_chn_vars->chn_state != VENC_CHN_STATE_STOP_ENC) {
		return 1;
	}
	return 0;
}

int drv_venc_set_debreatheffect(venc_chn ve_chn,
			   const venc_debreatheffect_s *pst_debreath_effect)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;
	venc_enc_ctx *p_enc_ctx;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret != 0) {
		DRV_VENC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_debreath_effect == NULL) {
		DRV_VENC_ERR("no debreatheffect param\n");
		return -2;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	p_enc_ctx = &p_chn_handle->enc_ctx;

	if (check_struct_size(sizeof(venc_debreatheffect_s), sizeof(struct debreatheffect_s)))
		return -1;

	if (!p_enc_ctx->base.ioctl) {
		DRV_VENC_ERR("base.ioctl is NULL\n");
		return -1;
	}

	if (osal_mutex_lock(&p_chn_handle->chn_mutex) != 0) {
		DRV_VENC_ERR("can not lock chn_mutex\n");
		return -1;
	}
	ret = p_enc_ctx->base.ioctl(p_enc_ctx, DRV_H26X_OP_SET_DEBREATH_EFFECT,
				  (void *)(pst_debreath_effect));
	osal_mutex_unlock(&p_chn_handle->chn_mutex);

	if (ret == 0) {
		osal_memcpy(&p_chn_handle->st_debreath_effect, pst_debreath_effect,
			sizeof(venc_debreatheffect_s));
	} else {
		DRV_VENC_ERR("failed to set debreatheffect %d", ret);
	}
	return 0;
}

int drv_venc_get_debreatheffect(venc_chn ve_chn,
				   venc_debreatheffect_s *pst_debreath_effect)
{
	int ret = -1;
	venc_chn_context *p_chn_handle;

	ret = _check_venc_chn_handle(ve_chn);
	if (ret) {
		DRV_VENC_ERR("_check_venc_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_debreath_effect == NULL) {
		ret = DRV_ERR_VENC_ILLEGAL_PARAM;
		DRV_VENC_ERR("no debreatheffect param\n");
		return ret;
	}

	p_chn_handle = get_chn_handle(ve_chn);
	osal_memcpy(pst_debreath_effect, &p_chn_handle->st_debreath_effect,
		sizeof(venc_debreatheffect_s));

	return ret;
}
