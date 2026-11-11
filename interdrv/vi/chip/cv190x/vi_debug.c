#include "vi.h"
#include "vi_common.h"
#include "vi_tile_ops.h"
#include "vi_debug.h"

#ifdef __KERNEL__
#include <linux/kernel.h>
#else
#include <stdio.h>
#endif

#ifndef CONFIG_CVI_VI_DEBUG
int vi_debug_disabled(void)
{
	return 0;
}
#else

#define AE_STATS_BLK_X		34u
#define AE_STATS_BLK_Y		30u
#define AE_STATS_BLK_BYTES	8u
#define AE_STATS_LOG_BUF_SIZE	1024u
#define MOTION_CHUNK_X		512u
#define MOTION_LOG_BUF_SIZE	4096u
#define MOTION_DS_X		4u
#define MOTION_DS_Y		4u
#define MOTION_MOMP_SHIFT	4u
#define MOTION_MOMP_MASK	0x3u

static osal_atomic vi_debug_mode = {
	.counter = VI_DEBUG_MODE_NONE,
};

static u16 vi_debug_ae_read_u16(const u8 *buf, u32 offset)
{
	return (u16)(buf[offset] | (buf[offset + 1] << 8));
}

static u8 vi_debug_post_sts_idx(struct isp_ctx *ctx, u8 pipe,
				bool after_buf_swap)
{
	struct _membuf *pool = &ctx->pipe[pipe].bufpool;
	unsigned long flags;
	u8 idx;

	osal_spin_lock_irqsave(&pool->sync.post_sts_lock, &flags);
	/*
	 * Frame-done runs before post_sts_buf_swap(), so the just-completed
	 * buffer is busy ^ 1.  After the swap, busy itself points to that
	 * buffer and is the latest one safe to read from proc context.
	 */
	idx = after_buf_swap ? pool->sync.post_sts_busy_idx :
			       pool->sync.post_sts_busy_idx ^ 1;
	osal_spin_unlock_irqrestore(&pool->sync.post_sts_lock, &flags);

	return idx;
}

static void vi_debug_dump_ae_stats(struct vi_dev *vdev, u8 pipe,
				   bool after_buf_swap)
{
	static char log_line[VI_MAX_PIPE_NUM][AE_STATS_LOG_BUF_SIZE];
	struct isp_ctx *ctx = &vdev->ctx;
	struct _membuf *pool = &ctx->pipe[pipe].bufpool;
	const u32 required_size = AE_STATS_BLK_X * AE_STATS_BLK_Y *
				   AE_STATS_BLK_BYTES;
	static const char * const field_names[] = {
		"r", "g", "b", "g_over_num"
	};
	/* HW block slots are [g_over_num, b, g, r]. */
	static const u32 field_offsets[] = {
		6, 4, 2, 0
	};
	u8 idx;
	u8 *ae_vaddr;
	u32 frame_num;
	u32 x, y, field;
	int pos, len;

	if (pipe >= VI_MAX_PIPE_NUM)
		return;

	idx = vi_debug_post_sts_idx(ctx, pipe, after_buf_swap);
	if (pool->sync.sts_mem[idx].ae_le.size < required_size ||
	    pool->sync.sts_mem[idx].ae_le.phy_addr == 0)
		return;

	ae_vaddr = (u8 *)osal_phys_to_virt(
			pool->sync.sts_mem[idx].ae_le.phy_addr);
	if (ae_vaddr == NULL)
		return;

	osal_ion_cache_invalidate(pool->sync.sts_mem[idx].ae_le.phy_addr,
				  ae_vaddr, required_size);

	frame_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);
	for (field = 0; field < ARRAY_SIZE(field_names); field++) {
		vi_pr(VI_INFO,
		       "AE_STATS pipe=%u frame=%u idx=%u field=%s layout=30x34\n",
		       pipe, frame_num, idx, field_names[field]);

		for (y = 0; y < AE_STATS_BLK_Y; y++) {
			pos = snprintf(log_line[pipe], AE_STATS_LOG_BUF_SIZE,
				       "AE_STATS field=%s y=%02u:",
				       field_names[field], y);
			if (pos < 0 || pos >= (int)AE_STATS_LOG_BUF_SIZE)
				return;

			for (x = 0; x < AE_STATS_BLK_X; x++) {
				u32 offset = ((y * AE_STATS_BLK_X) + x) *
					     AE_STATS_BLK_BYTES +
					     field_offsets[field];

				len = snprintf(log_line[pipe] + pos,
					       AE_STATS_LOG_BUF_SIZE - pos,
					       "%s%u", x == 0 ? "" : " ",
					       vi_debug_ae_read_u16(ae_vaddr,
								    offset));
				if (len < 0 ||
				    len >= (int)AE_STATS_LOG_BUF_SIZE - pos)
					return;
				pos += len;
			}

			pr_info("%s\n", log_line[pipe]);
		}
	}
}

static void vi_debug_motion_geometry(u32 width, u32 height, u32 *samples,
				     u32 *stride, u32 *rows)
{
	*samples = (width + 3) >> 2;
	*stride = VI_ALIGN(*samples);
	*rows = (height + 3) >> 2;
}

static u32 vi_debug_motion_downsample(const u8 *buf, u32 stride,
				      u32 x_start, u32 x_end,
				      u32 y_start, u32 y_end)
{
	u32 sum = 0;
	u32 count = 0;
	u32 x, y;

	for (y = y_start; y < y_end; y++) {
		for (x = x_start; x < x_end; x++) {
			u32 offset = (y * stride) + x;

			sum += (buf[offset] >> MOTION_MOMP_SHIFT) &
			       MOTION_MOMP_MASK;
			count++;
		}
	}

	return (sum + (count / 2)) / count;
}

static void vi_debug_motion_buffer(struct isp_ctx *ctx, u8 pipe,
				   u32 frame_num, u64 *write_addr,
				   u64 *read_addr, u8 *write_idx,
				   u8 *read_idx)
{
	struct _membuf *pool = &ctx->pipe[pipe].bufpool;
	u32 hw_frame = (frame_num > 0) ? frame_num - 1 : 0;
	u8 w_idx = ctx->is_fbc_on ? BUF_IDX0 : hw_frame % BUF_MAX;
	u8 r_idx = ctx->is_fbc_on ? BUF_IDX0 : (hw_frame + 1) % BUF_MAX;

	*write_addr = pool->addrs.tdnr[TNR_ST_MO][w_idx];
	*read_addr = pool->addrs.tdnr[TNR_ST_MO][r_idx];
	*write_idx = w_idx;
	*read_idx = r_idx;
}

static void vi_debug_dump_motion_stats(struct vi_dev *vdev, u8 pipe)
{
	static char log_line[VI_MAX_PIPE_NUM][MOTION_LOG_BUF_SIZE];
	struct isp_ctx *ctx = &vdev->ctx;
	u32 frame_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);
	u32 width = ctx->pipe[pipe].cfg.crop.w;
	u32 height = ctx->pipe[pipe].cfg.crop.h;
	u32 samples, stride, rows, size;
	u64 write_addr, read_addr;
	u8 write_idx, read_idx;
	u8 *mo_vaddr;
	u32 x, y, x_start;
	u32 out_samples, out_rows;
	int pos, len;

	if (pipe >= VI_MAX_PIPE_NUM)
		return;

	vi_debug_motion_geometry(width, height, &samples, &stride, &rows);
	out_samples = (samples + MOTION_DS_X - 1) / MOTION_DS_X;
	out_rows = (rows + MOTION_DS_Y - 1) / MOTION_DS_Y;
	size = stride * rows;
	vi_debug_motion_buffer(ctx, pipe, frame_num, &write_addr, &read_addr,
			       &write_idx, &read_idx);
	if (write_addr == 0 || size == 0)
		return;

	mo_vaddr = (u8 *)osal_phys_to_virt(write_addr);
	if (mo_vaddr == NULL)
		return;

	osal_ion_cache_invalidate(write_addr, mo_vaddr, size);

	vi_pr(VI_INFO,
	       "MOTION_STATS pipe=%u frame=%u w_idx=%u r_idx=%u field=momp layout=%ux%u raw_layout=%ux%u downsample=4x4 method=avg stride=%u size=%u\n",
	       pipe, frame_num, write_idx, read_idx, out_rows, out_samples,
	       rows, samples, stride, size);

	for (y = 0; y < out_rows; y++) {
		u32 y_start = y * MOTION_DS_Y;
		u32 y_end = MIN(y_start + MOTION_DS_Y, rows);

		for (x_start = 0; x_start < out_samples;
		     x_start += MOTION_CHUNK_X) {
			u32 x_end = MIN(x_start + MOTION_CHUNK_X, out_samples);

			pos = snprintf(log_line[pipe], MOTION_LOG_BUF_SIZE,
				       "MOTION_STATS y=%03u x[%03u-%03u]:",
				       y, x_start, x_end - 1);
			if (pos < 0 || pos >= (int)MOTION_LOG_BUF_SIZE)
				return;

			for (x = x_start; x < x_end; x++) {
				u32 src_x = x * MOTION_DS_X;
				u32 src_x_end = MIN(src_x + MOTION_DS_X,
						    samples);
				u32 value = vi_debug_motion_downsample(
					mo_vaddr, stride, src_x, src_x_end,
					y_start, y_end);

				len = snprintf(log_line[pipe] + pos,
					       MOTION_LOG_BUF_SIZE - pos,
					       "%s%u", x == x_start ? "" : " ",
					       value);
				if (len < 0 ||
				    len >= (int)MOTION_LOG_BUF_SIZE - pos)
					return;
				pos += len;
			}

			pr_info("%s\n", log_line[pipe]);
		}
	}
}

static void vi_debug_dump_dma_settings(struct vi_dev *vdev, u8 pipe,
				       bool after_buf_swap)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct tile_hw_param *tp = &ctx->pipe[pipe].hw_param;
	struct _membuf *pool = &ctx->pipe[pipe].bufpool;
	u32 frame_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);
	u32 tile_num = tp->tile_num > 0 ? tp->tile_num : 1;
	u32 width = ctx->pipe[pipe].cfg.crop.w;
	u32 height = ctx->pipe[pipe].cfg.crop.h;
	u32 samples, stride, rows, motion_size;
	u64 ae_base, motion_write_base, motion_read_base;
	u64 write_addr, read_addr;
	u8 ae_idx, write_idx, read_idx;
	u32 i;

	if (pipe >= VI_MAX_PIPE_NUM)
		return;

	ae_idx = vi_debug_post_sts_idx(ctx, pipe, after_buf_swap);
	ae_base = pool->sync.sts_mem[ae_idx].ae_le.phy_addr;
	vi_debug_motion_geometry(width, height, &samples, &stride, &rows);
	motion_size = stride * rows;
	vi_debug_motion_buffer(ctx, pipe, frame_num, &motion_write_base,
			       &motion_read_base, &write_idx, &read_idx);

	vi_pr(VI_INFO,
	       "VI_DEBUG_DMA pipe=%u frame=%u ae_idx=%u ae_base=0x%llx tiles=%u motion_w_idx=%u motion_r_idx=%u motion_layout=%ux%u motion_stride=%u motion_size=%u\n",
	       pipe, frame_num, ae_idx, ae_base, tile_num, write_idx, read_idx,
	       rows, samples, stride, motion_size);

	for (i = 0; i < tile_num && i < TILE_NUM_MAX; i++) {
		struct isp_ae_tile_cfg *ae = &tp->tile[i].ae;
		struct isp_matf_tile_cfg *matf = &tp->tile[i].matf;

		u64 blk_addr = (ae_base == 0) ? 0 :
			       ae_base + ae->blk_dma.offset;
		u64 wgt_addr = ((i == tile_num - 1) && ae_base != 0) ?
			       ae_base + ae->wgt_dma.offset : 0;

		vi_pr(VI_INFO,
		       "AE_DMA pipe=%u tile=%u blk_off=0x%x blk_addr=0x%llx wgt_off=0x%x wgt_addr=0x%llx wgt_active=%u\n",
		       pipe, i, ae->blk_dma.offset, blk_addr,
		       ae->wgt_dma.offset, wgt_addr, i == (tile_num - 1));

		write_addr = (motion_write_base == 0) ? 0 :
			     motion_write_base + matf->st_mo.offset;
		read_addr = (motion_read_base == 0) ? 0 :
			    motion_read_base + matf->ld_mo.offset;
		vi_pr(VI_INFO,
		       "MOTION_DMA pipe=%u tile=%u st_off=0x%x st_addr=0x%llx ld_off=0x%x ld_addr=0x%llx\n",
		       pipe, i, matf->st_mo.offset, write_addr,
		       matf->ld_mo.offset, read_addr);
	}
}

bool vi_debug_build_enabled(void)
{
	return true;
}

void vi_debug_set_dump_mode(u32 mode)
{
	if (mode != VI_DEBUG_MODE_NONE &&
	    (mode < VI_DEBUG_MODE_AE_STATS || mode > VI_DEBUG_MODE_ALL))
		return;

	osal_atomic_set(&vi_debug_mode, mode);
}

void vi_debug_frame_done(struct vi_dev *vdev, u8 pipe)
{
	u32 mode;

	if (vdev == NULL || pipe >= VI_MAX_PIPE_NUM)
		return;

	mode = (u32)osal_atomic_read(&vi_debug_mode);
	if (mode == VI_DEBUG_MODE_NONE)
		return;

	if (mode == VI_DEBUG_MODE_DMA_SETTINGS || mode == VI_DEBUG_MODE_ALL)
		vi_debug_dump_dma_settings(vdev, pipe, false);
	if (mode == VI_DEBUG_MODE_AE_STATS || mode == VI_DEBUG_MODE_ALL)
		vi_debug_dump_ae_stats(vdev, pipe, false);
	if ((mode == VI_DEBUG_MODE_MOTION_STATS ||
	     mode == VI_DEBUG_MODE_ALL) && vdev->ctx.is_3dnr_on)
		vi_debug_dump_motion_stats(vdev, pipe);
}

void vi_debug_show(struct vi_dev *vdev)
{
	struct isp_ctx *ctx;
	u8 max_pipe_num;
	u8 pipe;
	u32 mode;

	if (vdev == NULL)
		return;

	mode = (u32)osal_atomic_read(&vi_debug_mode);
	if (mode == VI_DEBUG_MODE_NONE)
		return;

	ctx = &vdev->ctx;
	max_pipe_num = vdev->chip_ops ? vdev->chip_ops->max_pipe_num :
					VI_MAX_PIPE_NUM;
	max_pipe_num = MIN(max_pipe_num, VI_MAX_PIPE_NUM);

	for (pipe = 0; pipe < max_pipe_num; pipe++) {
		if (osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) == 0)
			continue;

		if (mode == VI_DEBUG_MODE_DMA_SETTINGS ||
		    mode == VI_DEBUG_MODE_ALL)
			vi_debug_dump_dma_settings(vdev, pipe, true);
		if (mode == VI_DEBUG_MODE_AE_STATS ||
		    mode == VI_DEBUG_MODE_ALL)
			vi_debug_dump_ae_stats(vdev, pipe, true);
		if ((mode == VI_DEBUG_MODE_MOTION_STATS ||
		     mode == VI_DEBUG_MODE_ALL) && ctx->is_3dnr_on)
			vi_debug_dump_motion_stats(vdev, pipe);
	}
}

#endif /* CONFIG_CVI_VI_DEBUG */
