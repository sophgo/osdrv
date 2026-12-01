/*
 * cv190x VPSS device scheduling ops implementation.
 *
 * Implements struct vpss_device_ops for the cv190x chip:
 *   - Full tile management (split/update via vpss_core_tile_update)
 *   - SBM vcodec coordination (notify_vc_switch_chn)
 *   - Online param filling (struct vpss_online_cb_info)
 *   - Device reset via vpss_core_reset
 *
 * Tile computation logic ported from vpss_old/chip/cv190x/vpss_hal.c.
 * All tile ops call vpss_core_tile_update for register programming;
 * they never touch registers directly.
 */

#include "vpss_device.h"
#include "vpss_debug.h"
#include "vpss_define.h"
#include "base_common.h"
#include "base_cb.h"
#include "venc_cb.h"
#include "vpss_cb.h"
#include "osal.h"
#include "bind.h"
#include "comm_math.h"

static int notify_vc_switch_chn(u8 grp_id, u8 chn_id, u64 frm_num)
{
	int i;
	struct venc_switch_chn info;
	struct base_exe_m_cb exe_cb;
	mmf_bind_dest_s bind_dest;
	mmf_chn_s chn = {.mod_id = ID_VPSS, .dev_id = grp_id, .chn_id = chn_id};

	info.venc_chn = -1;
	if (bind_get_dst(&chn, &bind_dest) == 0) {
		for (i = 0; i < bind_dest.num; ++i) {
			if (bind_dest.mmf_chn[i].mod_id == ID_VENC)
				info.venc_chn = bind_dest.mmf_chn[i].chn_id;
		}
	}

	if (info.venc_chn == -1)
		return -1;

	info.snr_num = grp_id;
	info.frm_num = frm_num;
	exe_cb.callee = E_MODULE_VCODEC;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VENC_CB_SWITCH_CHN;
	exe_cb.data = &info;

	return base_exe_module_cb(&exe_cb);
}

/* ---- tile geometry helpers ---- */

static void image_split_by_in(u8 tile_num, u16 in, u16 out, u16 align, u16 guard_pixel,
			      struct vpss_tile_node_info *tile_node)
{
	int i;
	u16 avg;
	u32 out_len;

	if (tile_num == 1) {
		tile_node->in.start = 0;
		tile_node->in.end = in - 1;
		tile_node->dst.start = 0;
		tile_node->dst.end = in - 1;
		tile_node->out.start = 0;
		tile_node->out.end = out - 1;
		return;
	}

	avg = ALIGN(in / tile_num, align);
	out_len = (u32)avg * out / in;

	for (i = 0; i < tile_num; i++) {
		tile_node[i].out.start = out_len * i;
		tile_node[i].out.end = (i == (tile_num - 1)) ? (out - 1) : (out_len * (i + 1) - 1);
		tile_node[i].dst.start = avg * i;
		tile_node[i].dst.end = (i == (tile_num - 1)) ? (in - 1) : (avg * (i + 1) - 1);
		tile_node[i].in.start = (i == 0) ? 0 : (tile_node[i].dst.start - guard_pixel);
		tile_node[i].in.end = (i == (tile_num - 1)) ? (in - 1) : (tile_node[i].dst.end + guard_pixel);
	}
}

static void image_split_by_out(u8 tile_num, u16 in, u16 out, u16 align, u16 guard_pixel,
			       struct vpss_tile_node_info *tile_node)
{
	int i;
	u16 avg;
	u32 dst_len;

	if (tile_num == 1) {
		tile_node->in.start = 0;
		tile_node->in.end = in - 1;
		tile_node->dst.start = 0;
		tile_node->dst.end = in - 1;
		tile_node->out.start = 0;
		tile_node->out.end = out - 1;
		return;
	}

	avg = ALIGN(out / tile_num, align);
	dst_len = (u32)avg * in / out;

	for (i = 0; i < tile_num; i++) {
		tile_node[i].out.start = avg * i;
		tile_node[i].out.end = (i == (tile_num - 1)) ? (out - 1) : (avg * (i + 1) - 1);
		tile_node[i].dst.start = dst_len * i;
		tile_node[i].dst.end = (i == (tile_num - 1)) ? (in - 1) : (dst_len * (i + 1) - 1);
		tile_node[i].in.start = (i == 0) ? 0 : (tile_node[i].dst.start - guard_pixel);
		tile_node[i].in.end = (i == (tile_num - 1)) ? (in - 1) : (tile_node[i].dst.end + guard_pixel);
	}
}

static void image_split_by_ext(u8 tile_num, u16 in, u16 out, u16 align,
			       struct vpss_tile_node_info *tile_node_ext,
			       struct vpss_tile_node_info *tile_node)
{
	int i;
	u32 len, out_len;
	u32 total_len = 0;

	if (tile_num == 1) {
		tile_node->in.start = 0;
		tile_node->in.end = in - 1;
		tile_node->dst.start = 0;
		tile_node->dst.end = in - 1;
		tile_node->out.start = 0;
		tile_node->out.end = out - 1;
		return;
	}

	for (i = 0; i < tile_num; i++) {
		tile_node[i].dst.start = tile_node_ext[i].dst.start;
		tile_node[i].dst.end = tile_node_ext[i].dst.end;
		tile_node[i].in.start = tile_node_ext[i].in.start;
		tile_node[i].in.end = tile_node_ext[i].in.end;

		len = tile_node[i].dst.end - tile_node[i].dst.start + 1;
		out_len = ALIGN((u32)len * out / in, align);

		tile_node[i].out.start = total_len;
		tile_node[i].out.end = (i == (tile_num - 1)) ? (out - 1) : (total_len + out_len - 1);
		total_len += out_len;
	}
}

static void online_image_split(u8 tile_num, u16 in, u16 out, u16 align,
			       struct tile_node_info *tile_node_online,
			       struct vpss_tile_node_info *tile_node)
{
	int i;
	u32 len, out_len;
	u32 total_len = 0;

	if (tile_num == 1) {
		tile_node->in.start = 0;
		tile_node->in.end = in - 1;
		tile_node->dst.start = 0;
		tile_node->dst.end = in - 1;
		tile_node->out.start = 0;
		tile_node->out.end = out - 1;
		return;
	}

	for (i = 0; i < tile_num; i++) {
		tile_node[i].dst.start = tile_node_online[i].dst.start;
		tile_node[i].dst.end = tile_node_online[i].dst.end;
		tile_node[i].in.start = tile_node_online[i].in.start;
		tile_node[i].in.end = tile_node_online[i].in.end;

		len = tile_node[i].dst.end - tile_node[i].dst.start + 1;
		out_len = ALIGN((u32)len * out / in, align);

		tile_node[i].out.start = total_len;
		tile_node[i].out.end = (i == (tile_num - 1)) ? (out - 1) : (total_len + out_len - 1);
		total_len += out_len;
	}
}

static int sbm_image_split(struct vpss_device *device, struct vpss_job *job)
{
	u8 i;
	struct vpss_hw_cfg *cfg = &job->cfg;

	for (i = 0; i < device->core_num; i++) {
		if (!cfg->chn_enable[i])
			continue;
		if (cfg->chn_cfg[i].sb_cfg.sb_mode) {
			image_split_by_out(job->tile_ctx.h_tile_num,
					   cfg->chn_cfg[i].src_size.width,
					   cfg->chn_cfg[i].dst_rect.width,
					   2,
					   VPSS_TILE_H_GUARD,
					   job->tile_ctx.tiles[i].h_tile_node);
			image_split_by_out(job->tile_ctx.v_tile_num,
					   cfg->chn_cfg[i].src_size.height,
					   cfg->chn_cfg[i].dst_rect.height,
					   VPSS_V_TILE_ALIGN_OUT,
					   VPSS_TILE_V_GUARD,
					   job->tile_ctx.tiles[i].v_tile_node);
			return i;
		}
	}

	return -1;
}

/* ---- tile split ops ---- */

static bool vpss_check_tile(struct vpss_device *device, struct vpss_job *job)
{
	struct vpss_hw_cfg *cfg = &job->cfg;
	bool is_tile = false;
	u8 h_tile_num = 1;
	u8 v_tile_num = 1;
	u8 i;
	u16 dev_max_w;

	osal_memset(&job->tile_ctx, 0, sizeof(job->tile_ctx));

	if (device->is_online) {
		/* online: tile info comes from ISP callback (online_param) */
		struct tile_info *tile = &job->online_param.tile;

		h_tile_num = tile->h_tile_num ? tile->h_tile_num : 1;
		v_tile_num = tile->v_tile_num ? tile->v_tile_num : 1;
		if (h_tile_num <= 1 && v_tile_num <= 1)
			return false;

		job->tile_ctx.h_tile_num = h_tile_num;
		job->tile_ctx.v_tile_num = v_tile_num;
		job->tile_ctx.index = tile->index;
		TRACE_VPSS(DBG_INFO, "grp(%d) online tile h:%d v:%d index:%d.\n",
			   job->grp_id, h_tile_num, v_tile_num, job->tile_ctx.index);
		return true;
	}

	/* offline: check if input width exceeds HW limit, or SBM height exceeds limit */
	dev_max_w = device->core_list[0]->hw_limit_w;

	if (cfg->grp_cfg.crop.width > dev_max_w) {
		is_tile = true;
		h_tile_num = VPSS_H_TILE_MAX_NUM;
	}

	for (i = 0; i < device->core_num; i++) {
		if (cfg->chn_enable[i] && cfg->chn_cfg[i].sb_cfg.sb_mode &&
		    (cfg->chn_cfg[i].dst_size.height > VPSS_V_TILE_MAX_H)) {
			is_tile = true;
			v_tile_num = (cfg->chn_cfg[i].dst_size.height + VPSS_V_TILE_MAX_H - 1)
				     / VPSS_V_TILE_MAX_H;
			if (v_tile_num > VPSS_V_TILE_MAX_NUM)
				v_tile_num = VPSS_V_TILE_MAX_NUM;
		}
	}

	for (i = 0; i < device->core_num; i++)
		if (cfg->chn_enable[i] && cfg->chn_cfg[i].sb_cfg.sb_mode)
			job->tile_ctx.tiles[i].is_sbm = 1;

	job->tile_ctx.h_tile_num = h_tile_num;
	job->tile_ctx.v_tile_num = v_tile_num;
	job->tile_ctx.index = 0;

	TRACE_VPSS(DBG_INFO, "grp(%d) h_tile_num:%d v_tile_num:%d.\n",
		   job->grp_id, h_tile_num, v_tile_num);
	return is_tile;
}

static void vpss_tile_offline_split(struct vpss_device *device, struct vpss_job *job)
{
	u8 i;
	int sbm_chn;
	struct vpss_hw_cfg *cfg = &job->cfg;

	if (device->is_sbm) {
		sbm_chn = sbm_image_split(device, job);
		if (sbm_chn < 0) {
			TRACE_VPSS(DBG_ERR, "sbm_chn error.\n");
			return;
		}
		for (i = 0; i < device->core_num; i++) {
			if (!cfg->chn_enable[i])
				continue;
			if (i == sbm_chn)
				continue;
			image_split_by_ext(job->tile_ctx.h_tile_num,
					   cfg->chn_cfg[i].src_size.width,
					   cfg->chn_cfg[i].dst_rect.width,
					   2,
					   job->tile_ctx.tiles[sbm_chn].h_tile_node,
					   job->tile_ctx.tiles[i].h_tile_node);
			image_split_by_ext(job->tile_ctx.v_tile_num,
					   cfg->chn_cfg[i].src_size.height,
					   cfg->chn_cfg[i].dst_rect.height,
					   2,
					   job->tile_ctx.tiles[sbm_chn].v_tile_node,
					   job->tile_ctx.tiles[i].v_tile_node);
		}
	} else {
		for (i = 0; i < device->core_num; i++) {
			if (!cfg->chn_enable[i])
				continue;
			image_split_by_in(job->tile_ctx.h_tile_num,
					  cfg->chn_cfg[i].src_size.width,
					  cfg->chn_cfg[i].dst_rect.width,
					  2,
					  VPSS_TILE_H_GUARD,
					  job->tile_ctx.tiles[i].h_tile_node);
			image_split_by_in(job->tile_ctx.v_tile_num,
					  cfg->chn_cfg[i].src_size.height,
					  cfg->chn_cfg[i].dst_rect.height,
					  2,
					  VPSS_TILE_V_GUARD,
					  job->tile_ctx.tiles[i].v_tile_node);
		}
	}
}

static void vpss_tile_online_split(struct vpss_device *device, struct vpss_job *job)
{
	u8 i;
	struct vpss_hw_cfg *cfg = &job->cfg;
	struct tile_info *tile = &job->online_param.tile;

	/* normalize: ISP only fills tile nodes for axes that actually split;
	 * clamp so an axis with num < 2 never reads unfilled node data. */
	if (tile->h_tile_num < 2)
		tile->h_tile_num = 1;
	if (tile->v_tile_num < 2)
		tile->v_tile_num = 1;

	for (i = 0; i < device->core_num; i++) {
		if (!cfg->chn_enable[i])
			continue;
		if (cfg->chn_cfg[i].sb_cfg.sb_mode)
			job->tile_ctx.tiles[i].is_sbm = 1;
		online_image_split(job->tile_ctx.h_tile_num,
				   cfg->chn_cfg[i].src_size.width,
				   cfg->chn_cfg[i].dst_rect.width,
				   2,
				   tile->h_tile_node,
				   job->tile_ctx.tiles[i].h_tile_node);
		online_image_split(job->tile_ctx.v_tile_num,
				   cfg->chn_cfg[i].src_size.height,
				   cfg->chn_cfg[i].dst_rect.height,
				   2,
				   tile->v_tile_node,
				   job->tile_ctx.tiles[i].v_tile_node);
	}
}

/* ---- tile update ops ---- */

/**
 * tile_valid - Decide whether a tile produces output for any enabled channel.
 *
 * Same geometry test as _hw_tile_cal_size_by_input's skip branch: on each
 * axis the tile's dst window (the piece of the crop coordinate space it
 * covers) is compared against the (clamped) crop rect; the tile is missed
 * iff the crop ends at or before the window start, or starts at or after
 * the window end. A tile is missed on the job iff EVERY enabled channel
 * misses it on at least one axis -- only then may it be skipped without
 * touching the registers; if any channel's crop lands in the tile it must
 * run (the channel-level skip for the other channels is handled inside
 * _hw_tile_set_cfg).
 *
 * Skipping the missed tiles here, before tile_update probes them, keeps
 * their register writes from ever happening: a probed-but-skipped tile
 * still rewrites the img-in window and, worse, calls sclr_top_set_cfg(false)
 * which clears sc_enable for the whole job -- the following valid tile then
 * runs img-in only (no sc_frame_end) and the job hangs. SBM channels never
 * skip (cal_size_by_output has no skip branch), so an SBM channel alone
 * makes every tile valid.
 */
static bool tile_valid(struct vpss_job *job, u8 index)
{
	struct vpss_hw_cfg *cfg = &job->cfg;
	u8 x_pos = index % job->tile_ctx.h_tile_num;
	u8 y_pos = index / job->tile_ctx.h_tile_num;
	u8 i;
	bool h_miss, v_miss;
	u32 crop_x, crop_y, crop_w, crop_h;
	struct vpss_tile_node_info *h_node, *v_node;

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!cfg->chn_enable[i])
			continue;
		if (job->tile_ctx.tiles[i].is_sbm)
			return true;

		crop_x = cfg->chn_cfg[i].crop.left;
		crop_y = cfg->chn_cfg[i].crop.top;
		crop_w = cfg->chn_cfg[i].crop.width;
		crop_h = cfg->chn_cfg[i].crop.height;
		/* _hw_clamp_crop semantics: an out-of-range crop is reset to
		 * the full source, which intersects every tile. */
		if (crop_x + crop_w > cfg->chn_cfg[i].src_size.width) {
			crop_x = 0;
			crop_w = cfg->chn_cfg[i].src_size.width;
		}
		if (crop_y + crop_h > cfg->chn_cfg[i].src_size.height) {
			crop_y = 0;
			crop_h = cfg->chn_cfg[i].src_size.height;
		}

		h_node = &job->tile_ctx.tiles[i].h_tile_node[x_pos];
		v_node = &job->tile_ctx.tiles[i].v_tile_node[y_pos];
		h_miss = (job->tile_ctx.h_tile_num > 1) &&
			 ((crop_x + crop_w <= h_node->dst.start) ||
			  (crop_x >= (u32)h_node->dst.end + 1));
		v_miss = (job->tile_ctx.v_tile_num > 1) &&
			 ((crop_y + crop_h <= v_node->dst.start) ||
			  (crop_y >= (u32)v_node->dst.end + 1));

		if (!h_miss && !v_miss)
			return true;
	}

	return false;
}

static int tile_update(struct vpss_device *device, struct vpss_job *job)
{
	u8 i;
	int ret, enable_num = 0;
	struct vpss_hw_cfg *cfg = &job->cfg;

	for (i = 0; i < device->core_num; i++) {
		if (!cfg->chn_enable[i])
			continue;
		ret = vpss_core_tile_update(device->core_list[i],
							      job->tile_ctx.h_tile_num,
							      job->tile_ctx.v_tile_num,
							      job->tile_ctx.index,
							      &job->tile_ctx.tiles[i]);
		if (!ret)
			enable_num++;

	}
	job->tile_ctx.index++;

	return enable_num;
}

static int vpss_tile_offline_update(struct vpss_device *device, struct vpss_job *job)
{
	u8 last_index = job->tile_ctx.h_tile_num * job->tile_ctx.v_tile_num - 1;
	int ret = -1;

	while (job->tile_ctx.index <= last_index) {
		/* A tile that no enabled channel's crop lands in must be
		 * skipped here, without calling tile_update: probing it would
		 * still rewrite the img-in window and disable the scaler top
		 * (sc_enable), which the next valid tile never restores --
		 * the job then runs img-in only and hangs waiting for
		 * sc_frame_end. Skip straight to the tile covering the crop
		 * region; a tile containing any channel's crop always runs. */
		if (!tile_valid(job, job->tile_ctx.index)) {
			TRACE_VPSS(DBG_INFO, "grp(%d) tile[%d] no chn crop, skip.\n",
				   job->grp_id, job->tile_ctx.index);
			job->tile_ctx.index++;
			continue;
		}
		if (tile_update(device, job)) {
			ret = 0;
			break;
		} else {
			/* all channels skipped → next tile */
			continue;
		}
	}

	return ret;
}

static int vpss_tile_online_update(struct vpss_device *device, struct vpss_job *job)
{
	return !tile_update(device, job);
}

/* ---- SBM ops ---- */

static int vpss_sbm_notify_vc(struct vpss_device *device, struct vpss_job *job)
{
	int i;
	int ret = 0;
	u64 frm_num = device->is_online ? job->online_param.frm_num : 0;

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!job->cfg.chn_enable[i])
			continue;
		if (job->cfg.chn_cfg[i].sb_cfg.sb_mode &&
		    notify_vc_switch_chn(job->grp_id, i, frm_num)) {
			TRACE_VPSS(DBG_WARN, "grp(%d) chn(%d) vc sbm not ready.\n",
				   job->grp_id, i);
			ret = -1;
		}
	}

	return ret;
}

static void vpss_sbm_check_pos(struct vpss_device *device, struct vpss_core *core)
{
	int y_pos = 0, uv_pos = 0;
	struct base_exe_m_cb exe_cb;
	struct venc_vpss_sbm_pos info;

	/* get SBM position from hardware */
	vpss_core_get_sbm_pos(core, &y_pos, &uv_pos);

	/* notify vcodec */
	info.y_pos = y_pos;
	info.uv_pos = uv_pos;
	exe_cb.callee = E_MODULE_VCODEC;
	exe_cb.caller = E_MODULE_VPSS;
	exe_cb.cmd_id = VENC_CB_GET_VPSS_SBM_POS;
	exe_cb.data = &info;
	base_exe_module_cb(&exe_cb);
}

/* ---- device reset ---- */

static void _device_reset(struct vpss_device *device)
{
	int i;

	for (i = 0; i < device->core_num; i++) {
		struct vpss_core *core = device->core_list[i];
		TRACE_VPSS(DBG_NOTICE, "dev(%d) core(%d) reset...\n", device->id, core->id);
		vpss_core_dump_status(core);
		vpss_core_reset(core, core->support_sbm, true);
	}
}

/* ---- cv190x device_ops vtable instance ---- */

const struct vpss_device_ops vpss_device_ops = {
	.check_tile          = vpss_check_tile,
	.tile_offline_split  = vpss_tile_offline_split,
	.tile_online_split   = vpss_tile_online_split,
	.tile_offline_update = vpss_tile_offline_update,
	.tile_online_update  = vpss_tile_online_update,
	.sbm_notify_vc       = vpss_sbm_notify_vc,
	.sbm_check_pos       = vpss_sbm_check_pos,
	.device_reset        = _device_reset,
};
