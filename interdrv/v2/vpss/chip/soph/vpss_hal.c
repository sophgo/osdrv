#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/spinlock.h>
#include <linux/list.h>
#include <linux/delay.h>
#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/kthread.h>
#include <linux/version.h>
#include <uapi/linux/sched/types.h>

#include "vpss_hal.h"
#include "vpss_debug.h"
#include "vpss_platform.h"
#include "scaler.h"
#include "ion.h"
#include "base_common.h"
#include "base_cb.h"
#include "vi_cb.h"

#define FBD_MAX_CHN (2)
#define HAL_WAIT_TIMEOUT_MS  1000
#define IS_POWER_OF_TWO(x) ((x != 0) && ((x & (x - 1)) == 0))

enum vpss_online_state {
	VPSS_ONLINE_UNEXIST,
	VPSS_ONLINE_READY,
	VPSS_ONLINE_RUN,
	VPSS_ONLINE_CONTINUE,
};

struct vpss_task_ctx {
	wait_queue_head_t wait;
	struct task_struct *thread;
	struct list_head job_wait_queue;
	struct list_head job_online_queue;
	spinlock_t task_lock;
	u8 is_suspend;
	u8 available;
	u8 online_dev_max_num;
	u8 online_status[VPSS_ONLINE_NUM];
	struct vpss_cmdq_buf cmdq_buf[2];
};

struct vpss_convert_to_bak {
	u8 enable;
	struct vip_frmsize grp_src_size;
	unsigned int grp_bytesperline[2];
	struct vip_rect grp_crop;
	struct vip_frmsize chn_src_size;
	struct vip_frmsize chn_dst_size;
	unsigned int chn_bytesperline[2];
	struct vip_rect chn_crop;
	struct vip_rect chn_rect;
};

static struct vpss_task_ctx task_ctx;
static struct vpss_device *vpss_dev;
struct vpss_convert_to_bak convert_to_bak[VPSS_MAX];
#ifdef MEDIA_V3
	int work_mask = 0xfff; //default vpss_t + vpss_d
	int avail_mask = 0xfff;
#else
	int work_mask = 0xff; //default vpss_v + vpss_t
	int avail_mask = 0xff;
#endif
int sche_thread_enable = 1;
unsigned short reset_time[VPSS_MAX];
unsigned char core_last_sign[VPSS_MAX] = {0};

module_param(work_mask, int, 0644);

module_param(sche_thread_enable, int, 0644);

static void show_hw_state(void)
{
	u8 state[VPSS_MAX];
	u8 i;

	for (i = 0; i < VPSS_MAX; i++)
		state[i] = atomic_read(&vpss_dev->vpss_cores[i].state);

	TRACE_VPSS(DBG_DEBUG, "v(%d %d %d %d) t(%d %d %d %d) d(%d %d).\n",
		state[0], state[1], state[2], state[3], state[4], state[5], state[6],
		state[7], state[8], state[9]);
}

static int find_available_dev(u8 chn_num, struct vpss_hal_grp_cfg cfg, int after_core)
{
	int i;
	int start_idx = 0;
	int end_idx = 3;
	//int dev_num = 4;
	u8 mask = 0, mask_tmp;
	u8 user_mask = BIT(chn_num) - 1;

	for (i = start_idx; i <= end_idx; i++)
		if ((work_mask & BIT(i)) && (atomic_read(&vpss_dev->vpss_cores[i].state) == VIP_IDLE))
			mask |= BIT(i);

	for (i = start_idx; i <= end_idx; i++) {
		mask_tmp = mask;
		mask_tmp &= user_mask;
		if (!(user_mask ^ mask_tmp)){
			if (cfg.addr[2] && core_last_sign[i]){ // 3chn format limit
				after_core = i;
				mask = mask >> 1;
				continue;
			}
			return i;
		}
		//if (mask & 0x1) //v3 -> v0
		//	mask |= BIT(dev_num);
		mask = mask >> 1;
	}

	if (after_core != VPSS_MAX) {
		if(!IS_POWER_OF_TWO(work_mask))
			return after_core;
		else { // slt scene, single core, find alternative core
			for (i = 0; i < VPSS_MAX; ++i) {
				if ((avail_mask & BIT(i)) && (atomic_read(&vpss_dev->vpss_cores[i].state) == VIP_IDLE)) {
					if (cfg.addr[2] && core_last_sign[i])
						continue;
					return i;
				}
			}
		}
	}

	return -1;
}

static int job_check_hw_ready(bool is_fbd, bool is_rgn, u8 chn_num, struct vpss_hal_grp_cfg cfg)
{
	int i, start_core, after_core;

	if (is_fbd && (chn_num > FBD_MAX_CHN)) {
		TRACE_VPSS(DBG_ERR, "FBD maximum number of channels(%d), job chn num(%d).\n",
			FBD_MAX_CHN, chn_num);
		return -1;
	}

	start_core = VPSS_T0; //vpss_t -> vpss_v
	after_core = VPSS_MAX;

	if (cfg.bm_scene) {
		if (is_fbd) {
			for (i = start_core; i < VPSS_MAX; ++i) {
#ifdef MEDIA_V3
				if (i == VPSS_D0) continue;
#endif
				if ((work_mask & BIT(i)) && (atomic_read(&vpss_dev->vpss_cores[i].state) == VIP_IDLE))
					return i;
			}
#ifdef MEDIA_V3
		} else if (is_rgn && (work_mask & BIT(16))) { // pld debug
			if ((work_mask & BIT(VPSS_D0)) && (atomic_read(&vpss_dev->vpss_cores[VPSS_D0].state) == VIP_IDLE))
				return VPSS_D0;
#endif
		} else {
			for (i = 0; i < VPSS_MAX; ++i) {
#ifdef MEDIA_V3
				if ((i == VPSS_D0) && (work_mask & BIT(16))) continue; // pld debug
#endif
				if ((work_mask & BIT(i)) && (atomic_read(&vpss_dev->vpss_cores[i].state) == VIP_IDLE)) {
					if (cfg.addr[2] && core_last_sign[i]) {
						// the experiment shows that vpss_t has almost no related problems
						if (i >= VPSS_T0) after_core = i;
						continue;
					}
					return i;
				}
			}
			if (after_core != VPSS_MAX)
				return after_core;
		}
		return -1;
	}
#ifndef MEDIA_V3
	if (chn_num == 1) {
		for (i = start_core; i < VPSS_MAX; ++i) {
			if ((work_mask & BIT(i)) && (atomic_read(&vpss_dev->vpss_cores[i].state) == VIP_IDLE)){
				if ((!is_fbd) && cfg.addr[2] && core_last_sign[i]){ // 3chn format limit
					after_core = i;
					continue;
				}
				return i;
			}
		}

		if (is_fbd)
			return -1;
	} else if (chn_num == 2) {
		if ((atomic_read(&vpss_dev->vpss_cores[VPSS_T0].state) == VIP_IDLE)
			&& (atomic_read(&vpss_dev->vpss_cores[VPSS_T1].state) == VIP_IDLE)){
			if ((!is_fbd) && cfg.addr[2] && core_last_sign[VPSS_T0]) // 3chn format limit
				after_core = i;
			else
				return VPSS_T0;
		}
		if ((atomic_read(&vpss_dev->vpss_cores[VPSS_T2].state) == VIP_IDLE)
			&& (atomic_read(&vpss_dev->vpss_cores[VPSS_T3].state) == VIP_IDLE)){
			if ((!is_fbd) && cfg.addr[2] && core_last_sign[VPSS_T2]) // 3chn format limit
				after_core = i;
			else
				return VPSS_T2;
		}
		if ((work_mask & BIT(VPSS_D0))  && (work_mask & BIT(VPSS_D1))
			&& (atomic_read(&vpss_dev->vpss_cores[VPSS_D0].state) == VIP_IDLE)
			&& (atomic_read(&vpss_dev->vpss_cores[VPSS_D1].state) == VIP_IDLE)){
			if ((!is_fbd) && cfg.addr[2] && core_last_sign[VPSS_D0]) // 3chn format limit
				after_core = i;
			else
				return VPSS_D0;
		}

		if (is_fbd)
			return -1;
	}
#endif

	return find_available_dev(chn_num, cfg, after_core);
}

static int online_get_dev(struct vpss_job *job)
{
	u8 i;
	u8 chn_num = job->cfg.chn_num;
	unsigned long flags;

	if (task_ctx.online_dev_max_num >= chn_num)
		return 0;

	for (i = task_ctx.online_dev_max_num; i < chn_num; ++i)
		if (!(atomic_read(&vpss_dev->vpss_cores[i].state) == VIP_IDLE)) {
			return -1;
		}

	spin_lock_irqsave(&vpss_dev->lock, flags);
	for (i = task_ctx.online_dev_max_num; i < chn_num; i++) {
		atomic_set(&vpss_dev->vpss_cores[i].state, VIP_ONLINE);
		vpss_dev->vpss_cores[i].is_online = 1;
	}
	task_ctx.online_dev_max_num = chn_num;
	spin_unlock_irqrestore(&vpss_dev->lock, flags);

	return 0;
}

static bool check_convert_to_addr(struct vpss_hw_cfg *cfg, u8 chn_num){
	u8 i;
	for(i = 0; i < chn_num; i++)
		if(((cfg->chn_cfg[i].addr[0] & 0xf) != 0 ||
			(cfg->chn_cfg[i].addr[1] & 0xf) != 0 ||
			(cfg->chn_cfg[i].addr[2] & 0xf) != 0) && cfg->chn_cfg[i].convert_to_cfg.enable)
			return true;
	return false;
};

static int job_convert_to_min_update(struct vpss_job *job, int dev_idx, u8 *chn_idx){
	struct vpss_hw_cfg *cfg = &job->cfg;
	u8 i, chn_id;

	convert_to_bak[dev_idx].enable = true;
	convert_to_bak[dev_idx].grp_src_size = cfg->grp_cfg.src_size;
	convert_to_bak[dev_idx].grp_bytesperline[0] = cfg->grp_cfg.bytesperline[0];
	convert_to_bak[dev_idx].grp_bytesperline[1] = cfg->grp_cfg.bytesperline[1];
	convert_to_bak[dev_idx].grp_crop = cfg->grp_cfg.crop;

	cfg->grp_cfg.src_size.width = 16;
	cfg->grp_cfg.src_size.height = 16;
	cfg->grp_cfg.bytesperline[0] = 16;
	cfg->grp_cfg.bytesperline[1] = 16;
	cfg->grp_cfg.crop.top = 0;
	cfg->grp_cfg.crop.left = 0;
	cfg->grp_cfg.crop.width = 16;
	cfg->grp_cfg.crop.height = 16;

	for (i = dev_idx; i < (dev_idx + cfg->chn_num); i++) {
		chn_id = chn_idx[i - dev_idx];
		convert_to_bak[i].chn_src_size = cfg->chn_cfg[chn_id].src_size;
		convert_to_bak[i].chn_crop = cfg->chn_cfg[chn_id].crop;
		convert_to_bak[i].chn_bytesperline[0] = cfg->chn_cfg[chn_id].bytesperline[0];
		convert_to_bak[i].chn_bytesperline[1] = cfg->chn_cfg[chn_id].bytesperline[1];
		convert_to_bak[i].chn_dst_size = cfg->chn_cfg[chn_id].dst_size;
		convert_to_bak[i].chn_rect = cfg->chn_cfg[chn_id].dst_rect;

		cfg->chn_cfg[chn_id].src_size = cfg->grp_cfg.src_size;
		cfg->chn_cfg[chn_id].crop = cfg->grp_cfg.crop;
		cfg->chn_cfg[chn_id].bytesperline[0] = cfg->grp_cfg.bytesperline[0];
		cfg->chn_cfg[chn_id].bytesperline[1] = cfg->grp_cfg.bytesperline[1];
		cfg->chn_cfg[chn_id].dst_rect = cfg->grp_cfg.crop;
		cfg->chn_cfg[chn_id].dst_size = cfg->grp_cfg.src_size;
	}
	return 0;
}

#ifdef MEDIA_V3
/* ===== CV84X6 FBD two-pass workaround helpers =====
 * Backup/restore/apply helpers, mirroring the convert_to_bak pattern:
 * save original grp/chn cfg, then rewrite cfg for pass1 (YUV444 W/2xH/2)
 * or pass2 (Y_ONLY W/2 x H*3/2, Y plane follows pass1).
 */
static void fbd_bak_save(struct vpss_job *job, const u8 *chn_idx, u8 chn_num)
{
	struct vpss_hw_cfg *cfg = &job->cfg;
	u8 k;

	job->fbd_bak.grp_src_size = cfg->grp_cfg.src_size;
	job->fbd_bak.grp_crop     = cfg->grp_cfg.crop;

	for (k = 0; k < chn_num; k++) {
		u8 chn_id = chn_idx[k];
		job->fbd_bak.chn_src_size[chn_id]  = cfg->chn_cfg[chn_id].src_size;
		job->fbd_bak.chn_dst_size[chn_id]  = cfg->chn_cfg[chn_id].dst_size;
		job->fbd_bak.chn_crop[chn_id]      = cfg->chn_cfg[chn_id].crop;
		job->fbd_bak.chn_dst_rect[chn_id]  = cfg->chn_cfg[chn_id].dst_rect;
		job->fbd_bak.chn_bpl0[chn_id]      = cfg->chn_cfg[chn_id].bytesperline[0];
		job->fbd_bak.chn_bpl1[chn_id]      = cfg->chn_cfg[chn_id].bytesperline[1];
		job->fbd_bak.chn_addr0[chn_id]     = cfg->chn_cfg[chn_id].addr[0];
		job->fbd_bak.chn_addr1[chn_id]     = cfg->chn_cfg[chn_id].addr[1];
		job->fbd_bak.chn_addr2[chn_id]     = cfg->chn_cfg[chn_id].addr[2];
	}
}

static void fbd_bak_restore(struct vpss_job *job, const u8 *chn_idx, u8 chn_num)
{
	struct vpss_hw_cfg *cfg = &job->cfg;
	u8 k;

	cfg->grp_cfg.src_size = job->fbd_bak.grp_src_size;
	cfg->grp_cfg.crop     = job->fbd_bak.grp_crop;

	for (k = 0; k < chn_num; k++) {
		u8 chn_id = chn_idx[k];
		cfg->chn_cfg[chn_id].src_size        = job->fbd_bak.chn_src_size[chn_id];
		cfg->chn_cfg[chn_id].dst_size        = job->fbd_bak.chn_dst_size[chn_id];
		cfg->chn_cfg[chn_id].crop            = job->fbd_bak.chn_crop[chn_id];
		cfg->chn_cfg[chn_id].dst_rect        = job->fbd_bak.chn_dst_rect[chn_id];
		cfg->chn_cfg[chn_id].bytesperline[0] = job->fbd_bak.chn_bpl0[chn_id];
		cfg->chn_cfg[chn_id].bytesperline[1] = job->fbd_bak.chn_bpl1[chn_id];
		cfg->chn_cfg[chn_id].addr[0]         = job->fbd_bak.chn_addr0[chn_id];
		cfg->chn_cfg[chn_id].addr[1]         = job->fbd_bak.chn_addr1[chn_id];
		cfg->chn_cfg[chn_id].addr[2]         = job->fbd_bak.chn_addr2[chn_id];
	}
}

/* pass1: YUV444(RGB_PLANAR), W/2 x H/2. Y@addr[0],U@addr[1],V@addr[2] -> user bm_image addrs */
static void fbd_cfg_apply_pass1(struct vpss_job *job, const u8 *chn_idx, u8 chn_num)
{
	struct vpss_hw_cfg *cfg = &job->cfg;
	int W = job->fbd_bak.grp_src_size.width;
	int H = job->fbd_bak.grp_src_size.height;
	u8 k;

	cfg->grp_cfg.src_size.width  = W / 2;
	cfg->grp_cfg.src_size.height = H / 2;
	cfg->grp_cfg.crop.left       = 0;
	cfg->grp_cfg.crop.top        = 0;
	cfg->grp_cfg.crop.width      = W / 2;
	cfg->grp_cfg.crop.height     = H / 2;

	for (k = 0; k < chn_num; k++) {
		u8 chn_id = chn_idx[k];
		cfg->chn_cfg[chn_id].src_size.width   = W / 2;
		cfg->chn_cfg[chn_id].src_size.height  = H / 2;
		cfg->chn_cfg[chn_id].dst_size.width   = W / 2;
		cfg->chn_cfg[chn_id].dst_size.height  = H / 2;
		cfg->chn_cfg[chn_id].crop.left        = 0;
		cfg->chn_cfg[chn_id].crop.top         = 0;
		cfg->chn_cfg[chn_id].crop.width       = W / 2;
		cfg->chn_cfg[chn_id].crop.height      = H / 2;
		cfg->chn_cfg[chn_id].dst_rect.left    = 0;
		cfg->chn_cfg[chn_id].dst_rect.top     = 0;
		cfg->chn_cfg[chn_id].dst_rect.width   = W / 2;
		cfg->chn_cfg[chn_id].dst_rect.height  = H / 2;
		cfg->chn_cfg[chn_id].bytesperline[0]  = ALIGN(W / 2, 16);
		cfg->chn_cfg[chn_id].bytesperline[1]  = ALIGN(W / 2, 16);
	}

	cfg->grp_cfg.cv84x6_fbd_pass1_bytes =
		(__u64)ALIGN(W / 2, 16) * (__u64)(H / 2);
	job->fbd_bak.pass1_y_bytes = cfg->grp_cfg.cv84x6_fbd_pass1_bytes;
}

/* pass2: Y_ONLY, W/2 x H*3/2. Y plane follows pass1 Y output. */
static void fbd_cfg_apply_pass2(struct vpss_job *job, const u8 *chn_idx, u8 chn_num)
{
	struct vpss_hw_cfg *cfg = &job->cfg;
	int W = job->fbd_bak.grp_src_size.width;
	int H = job->fbd_bak.grp_src_size.height;
	u64 pass1_bytes = job->fbd_bak.pass1_y_bytes;
	u8 k;

	cfg->grp_cfg.src_size.width  = W / 2;
	cfg->grp_cfg.src_size.height = H * 3 / 2;
	cfg->grp_cfg.crop.left       = 0;
	cfg->grp_cfg.crop.top        = 0;
	cfg->grp_cfg.crop.width      = W / 2;
	cfg->grp_cfg.crop.height     = H * 3 / 2;

	for (k = 0; k < chn_num; k++) {
		u8 chn_id = chn_idx[k];
		cfg->chn_cfg[chn_id].src_size.width   = W / 2;
		cfg->chn_cfg[chn_id].src_size.height  = H * 3 / 2;
		cfg->chn_cfg[chn_id].dst_size.width   = W / 2;
		cfg->chn_cfg[chn_id].dst_size.height  = H * 3 / 2;
		cfg->chn_cfg[chn_id].crop.left        = 0;
		cfg->chn_cfg[chn_id].crop.top         = 0;
		cfg->chn_cfg[chn_id].crop.width       = W / 2;
		cfg->chn_cfg[chn_id].crop.height      = H * 3 / 2;
		cfg->chn_cfg[chn_id].dst_rect.left    = 0;
		cfg->chn_cfg[chn_id].dst_rect.top     = 0;
		cfg->chn_cfg[chn_id].dst_rect.width   = W / 2;
		cfg->chn_cfg[chn_id].dst_rect.height  = H * 3 / 2;
		cfg->chn_cfg[chn_id].bytesperline[0]  = ALIGN(W / 2, 16);
		cfg->chn_cfg[chn_id].bytesperline[1]  = 0;
		/* Y plane follows pass1 Y */
		cfg->chn_cfg[chn_id].addr[0]          = job->fbd_bak.chn_addr0[chn_id] + pass1_bytes;
		cfg->chn_cfg[chn_id].addr[1]          = 0;
		cfg->chn_cfg[chn_id].addr[2]          = 0;
	}
}

/* rebuild chn_idx[] from cfg->chn_enable[] */
static u8 fbd_rebuild_chn_idx(const struct vpss_hw_cfg *cfg, u8 *chn_idx)
{
	u8 i, j = 0;
	for (i = 0; i < VPSS_MAX_CHN_NUM; i++)
		if (cfg->chn_enable[i]) {
			chn_idx[j] = i;
			j++;
		}
	return j;
}

/* pass2 vertical tile plan. Call after fbd_cfg_apply_pass2(): grp src height is H*3/2.*/
static void fbd_p2_tile_plan(struct vpss_job *job)
{
	u32 h2 = job->cfg.grp_cfg.src_size.height;
	u32 num = DIV_ROUND_UP(h2, VPSS_HW_LIMIT_HEIGHT);

	if (num <= 1) {
		job->fbd_p2_tile_num = 1;
		job->fbd_p2_tile_cur = 0;
		job->fbd_p2_tile_h   = h2;
		return;
	}

	job->fbd_p2_tile_num = num;
	job->fbd_p2_tile_cur = 0;
	/* keep tile height even, the last tile takes the remaining rows */
	job->fbd_p2_tile_h   = ALIGN(DIV_ROUND_UP(h2, num), 2);

	TRACE_VPSS(DBG_DEBUG, "Grp(%d) fbd pass2 tile: h2(%d) num(%d) tile_h(%d)\n",
		job->grp_id, h2, job->fbd_p2_tile_num, job->fbd_p2_tile_h);
}

/* configure pass2 tile @tile_idx on one vpss core. Only VPSS is touched, FBD is not. */
static void fbd_p2_tile_apply_core(struct vpss_job *job, u8 core_idx, u8 tile_idx)
{
	u32 h2 = job->cfg.grp_cfg.src_size.height;
	u32 y_off = (u32)tile_idx * job->fbd_p2_tile_h;
	u32 h = job->fbd_p2_tile_h;

	if (y_off + h > h2)
		h = h2 - y_off;

	if (!sclr_cv84x6_fbd_pass2_tile(core_idx, y_off, h))
		TRACE_VPSS(DBG_ERR, "Grp(%d) core(%d) fbd pass2 tile(%d) cfg err.\n",
			job->grp_id, core_idx, tile_idx);
}
#endif /* MEDIA_V3 */

static int job_try_schedule(struct vpss_job *job)
{
	u8 i, chn_id, j = 0;
	u8 chn_idx[VPSS_MAX_CHN_NUM];
	u8 dev_list[VPSS_MAX_CHN_NUM] = {false, false, false, false};
	struct vpss_hw_cfg *cfg = &job->cfg;
	bool is_fbd = cfg->grp_cfg.fbd_enable;
	bool is_rgn = (cfg->chn_cfg->rgn_cfg->num_of_rgn > 0);
	u8 chn_num = cfg->chn_num;
	unsigned long flags;
	int dev_idx, dev_idx_max;
	u16 out_l_end;
	u16 online_l_width = (job->is_online && job->online_param.is_tile)
							? job->online_param.l_in.end - job->online_param.l_in.start + 1
							: 0;
	u16 online_r_start = (job->is_online && job->online_param.is_tile)
							? job->online_param.r_in.start : 0;
	u16 online_r_end = (job->is_online && job->online_param.is_tile)
							? job->online_param.r_in.end : 0;

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++)
		if (cfg->chn_enable[i]) {
			chn_idx[j] = i;
			j++;
		}

	spin_lock_irqsave(&vpss_dev->lock, flags);
	if (job->is_online)
		dev_idx = 0;
	else
		dev_idx = job_check_hw_ready(is_fbd, is_rgn, chn_num, cfg->grp_cfg);
	if (dev_idx < 0) {
		TRACE_VPSS(DBG_DEBUG, "Grp(%d), hw not ready.\n", job->grp_id);
		show_hw_state();
		spin_unlock_irqrestore(&vpss_dev->lock, flags);
		return -1;
	}

	convert_to_bak[dev_idx].enable = false;
	if (check_convert_to_addr(cfg, chn_num)){
		job_convert_to_min_update(job, dev_idx, chn_idx);
	}

#ifdef MEDIA_V3
	/* ===== CV84X6 FBD two-pass workaround init =====
	 * Mirror tile_mode pattern: detect two-pass here, drive pass1->pass2
	 * asynchronously from vpss_job_finish. Offline only.
	 * Original src_size.width/height is restored between passes via fbd_bak. */
	job->fbd_p2_tile_num = 0;
	job->fbd_p2_tile_cur = 0;
	job->fbd_p2_tile_h   = 0;
	if (is_fbd && !job->is_online &&
	    cfg->grp_cfg.cv84x6_fbd_pass == 0) {
		int W = cfg->grp_cfg.src_size.width;
		int H = cfg->grp_cfg.src_size.height;

		job->is_fbd_two_pass = true;
		job->fbd_cur_pass    = 1;

		/* record original size for _sc_ext_set_fbd / img_update */
		cfg->grp_cfg.cv84x6_fbd_orig_size.width  = W;
		cfg->grp_cfg.cv84x6_fbd_orig_size.height = H;

		/* backup original grp/chn cfg, then rewrite for pass1 */
		fbd_bak_save(job, chn_idx, chn_num);
		fbd_cfg_apply_pass1(job, chn_idx, chn_num);
		cfg->grp_cfg.cv84x6_fbd_pass = 1;
	} else {
		job->is_fbd_two_pass = false;
	}
#endif

	if ((cfg->grp_cfg.crop.width > VPSS_HW_LIMIT_WIDTH) ||
		job->online_param.is_tile) {
		job->is_tile = true;
		job->tile_mode = 0;
	} else {
		job->is_tile = false;
		/* not h-tiled: drop any tile bits left over by a previous job,
		 * otherwise they get OR'd back in by the v-tile path below. */
		job->tile_mode = 0;
	}

	if (cfg->grp_cfg.crop.height > VPSS_HW_LIMIT_HEIGHT) {
		job->is_v_tile = true;
		job->tile_mode &= SCL_TILE_BOTH;
	} else {
		job->is_v_tile = false;
	}
	job->vpss_dev_mask = 0;
	job->dev_idx_start = dev_idx;
	dev_idx_max = dev_idx + chn_num;

	if(cfg->grp_cfg.pixelformat == PIXEL_FORMAT_NV12 ||
		cfg->grp_cfg.pixelformat == PIXEL_FORMAT_NV21)
		core_last_sign[dev_idx] = true;
	else
		core_last_sign[dev_idx] = false;

	TRACE_VPSS(DBG_DEBUG, "Scheduling Grp(%d), tile(%d).\n",
		job->grp_id, job->is_tile);

	for (i = dev_idx; i < dev_idx_max; i++) {
		chn_id = chn_idx[i - dev_idx];
		dev_list[chn_id] = i;
		atomic_set(&vpss_dev->vpss_cores[i].state, VIP_RUNNING);

		job->vpss_dev_mask |= BIT(i);

		if (vpss_dev->vpss_cores[i].clk_vpss)
			clk_enable(vpss_dev->vpss_cores[i].clk_vpss);

		//if (is_fbd)
			//img_reset(dev_idx);

#ifdef MEDIA_V3
		/* CV84X6 FBD two-pass: set active for the whole job (pass1+pass2).
		 * Mark pass1 on every inst. */
		sclr_cv84x6_fbd_set_active(i, job->is_fbd_two_pass);
		sclr_cv84x6_fbd_set_pass1(i, job->is_fbd_two_pass);
#endif

		if (i == dev_idx)
			img_update(i, true, &cfg->grp_cfg);
		else
			img_update(i, false, &cfg->grp_cfg); //use dma share
		sc_update(i, &cfg->chn_cfg[chn_id], &cfg->grp_cfg);

		if (job->is_tile) {
			out_l_end = job->is_online ? job->online_param.l_out.end :
				((job->cfg.chn_cfg[chn_id].src_size.width >> 1) - 1);
			vpss_dev->vpss_cores[i].tile_mode = sclr_tile_cal_size(i, out_l_end);
			job->tile_mode |= vpss_dev->vpss_cores[i].tile_mode;
		} else {
			vpss_dev->vpss_cores[i].tile_mode = 0;
		}

		if (job->is_v_tile) {
			vpss_dev->vpss_cores[i].tile_mode |= (sclr_v_tile_cal_size(i,
				(job->cfg.chn_cfg[chn_id].src_size.height >> 1) - 1)) << SCL_V_TILE_OFFSET;
			job->tile_mode |= vpss_dev->vpss_cores[i].tile_mode;
			if((job->tile_mode & SCL_TILE_BOTH) == SCL_TILE_BOTH)
				job->tile_mode |= (job->tile_mode & SCL_V_TILE_BOTH) << SCL_V_TILE_OFFSET;
		}

		if (i == (dev_idx_max - 1))
			top_update(i, false, is_fbd); //last chn,not share
		else
			top_update(i, true, is_fbd);

		vpss_dev->vpss_cores[i].map_chn = chn_id;
		vpss_dev->vpss_cores[i].start_cnt++;
		vpss_dev->vpss_cores[i].job = (void *)job;
	}

	if (job->is_tile) {
		if (job->tile_mode & SCL_TILE_LEFT) {
			job->tile_mode &= ~SCL_TILE_LEFT;
			job->is_work_on_r_tile = false;
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_left_tile_cfg(i, online_l_width))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		} else if (job->tile_mode & SCL_TILE_RIGHT) {
			job->tile_mode &= ~SCL_TILE_RIGHT;
			job->is_work_on_r_tile = true;
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_right_tile_cfg(i, online_r_start, online_r_end))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		}
	}

	if (job->is_v_tile) {
		if ((job->tile_mode) & SCL_TILE_TOP) {
			job->tile_mode &= ~(SCL_TILE_TOP);
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_top_tile_cfg(i, false))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		} else if ((job->tile_mode) & SCL_TILE_DOWN) {
			job->tile_mode &= ~(SCL_TILE_DOWN);
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_down_tile_cfg(i, false))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		}
	}
	spin_unlock_irqrestore(&vpss_dev->lock, flags);
	atomic_set(&job->job_state, JOB_WORKING);

	TRACE_VPSS(DBG_INFO, "Grp(%d) job working, chn enable(%d %d %d %d), dev(%d %d %d %d).\n",
		job->grp_id, cfg->chn_enable[0], cfg->chn_enable[1],
		cfg->chn_enable[2], cfg->chn_enable[3], dev_list[0], dev_list[1],
		dev_list[2], dev_list[3]);

	for (i = dev_idx; i < dev_idx_max; i++) {
		ktime_get_ts64(&vpss_dev->vpss_cores[i].ts_start);
#ifdef MEDIA_V3
		vpss_dev->vpss_cores[i].sysc_cap_st_val = sclr_get_srsc_cap_value(12);
#endif
	}

	img_start(dev_idx, chn_num);

	return 0;
}


void vpss_hal_reset(u32 vpss_dev_mask, bool is_online)
{
	unsigned long flags;
	int i;

	spin_lock_irqsave(&vpss_dev->lock, flags);
	for (i = 0; i < VPSS_MAX; i++) {
		if (!(vpss_dev_mask & BIT(i)))
			continue;
		img_reset(i);
		vpss_dev->vpss_cores[i].job = NULL;
		vpss_dev->vpss_cores[i].intr_status = 0;
		if (is_online)
			atomic_set(&vpss_dev->vpss_cores[i].state, VIP_ONLINE);
		else
			atomic_set(&vpss_dev->vpss_cores[i].state, VIP_IDLE);
	}
	spin_unlock_irqrestore(&vpss_dev->lock, flags);
}

static int hal_try_schedule(void)
{
	struct vpss_job *job = NULL;
	unsigned long flags, flags_job;
	int ret = -1;

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	while (!list_empty(&task_ctx.job_wait_queue)) {
		job = list_first_entry(&task_ctx.job_wait_queue,
			struct vpss_job, list);

		spin_lock_irqsave(&job->lock, flags_job);
		if (job->is_online) {
			if (online_get_dev(job)) {
				spin_unlock_irqrestore(&job->lock, flags_job);
				break;
			}
			list_move_tail(&job->list, &task_ctx.job_online_queue);
			task_ctx.online_status[job->grp_id] = VPSS_ONLINE_READY;
			TRACE_VPSS(DBG_DEBUG, "online max chn num:%d.\n", task_ctx.online_dev_max_num);
		} else {
			if (job_try_schedule(job)) {
				//TRACE_VPSS(DBG_DEBUG, "Grp(%d), try schedule fail, wait for next time.\n",
				//	job->grp_id);
				spin_unlock_irqrestore(&job->lock, flags_job);
				break;
			}
			list_del_init(&job->list);
		}
		spin_unlock_irqrestore(&job->lock, flags_job);

		ret = 0;
	}
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);

	return ret;
}

static int schedule_thread(void *arg)
{
	struct vpss_task_ctx *ctx = (struct vpss_task_ctx *)arg;
	unsigned long timeout = msecs_to_jiffies(HAL_WAIT_TIMEOUT_MS);
	int ret;

	while (!kthread_should_stop()) {
		ret = wait_event_interruptible_timeout(ctx->wait,
			ctx->available || kthread_should_stop(), timeout);

		/*timeout*/
		if (!ret)
			continue;

		/* -%ERESTARTSYS */
		if (ret < 0 || kthread_should_stop())
			break;

		ctx->available = 0;
		hal_try_schedule();
	}

	return 0;
}

int vpss_hal_try_schedule(void)
{
	int ret = 0;

	if (sche_thread_enable) {
		task_ctx.available = 1;
		wake_up_interruptible(&task_ctx.wait);
	} else {
		ret = hal_try_schedule();
	}

	return ret;
}

int vpss_hal_init(struct vpss_device *dev)
{
#ifdef MEDIA_V3
	int i, ret;
	struct sched_param tsk;
#else
#if (LINUX_VERSION_CODE < KERNEL_VERSION(6, 0, 0))
	int i, ret;
#else
	int i;
#endif
#if (LINUX_VERSION_CODE < KERNEL_VERSION(6, 0, 0))
    struct sched_param tsk = {
        .sched_priority = MAX_USER_RT_PRIO - 4,
    };
#else
    const struct sched_attr tsk = {
        .sched_policy = SCHED_RR,
        .sched_priority = MAX_RT_PRIO - 4,
    };
#endif
#endif
	vpss_dev = dev;
	init_waitqueue_head(&task_ctx.wait);
	spin_lock_init(&task_ctx.task_lock);
	INIT_LIST_HEAD(&task_ctx.job_wait_queue);
	INIT_LIST_HEAD(&task_ctx.job_online_queue);
	task_ctx.online_dev_max_num = 0;
	task_ctx.available = 0;
	task_ctx.is_suspend = 0;

	for (i = 0; i < VPSS_ONLINE_NUM; i++)
		task_ctx.online_status[i] = VPSS_ONLINE_UNEXIST;

	for (i = 0; i < 2; i++) {
		task_ctx.cmdq_buf[i].cmdq_phy_addr = 0;
		task_ctx.cmdq_buf[i].cmdq_vir_addr = NULL;
		task_ctx.cmdq_buf[i].cmdq_buf_size = 0;
	}

	if (sche_thread_enable) {
		task_ctx.thread = kthread_run(schedule_thread, &task_ctx,
			"vpss_task_schedule");
		if (IS_ERR(task_ctx.thread))
			TRACE_VPSS(DBG_ERR, "failed to create vpss kthread\n");
#ifdef MEDIA_V3
		tsk.sched_priority = MAX_USER_RT_PRIO - 4;
		ret = sched_setscheduler(task_ctx.thread, SCHED_FIFO, &tsk);
		if (ret)
			TRACE_VPSS(DBG_WARN, "vpss schedule thread priority update failed: %d\n", ret);
#else
#if (LINUX_VERSION_CODE < KERNEL_VERSION(6, 0, 0))
		ret = sched_setscheduler(task_ctx.thread, SCHED_FIFO, &tsk);
		if (ret) {
			TRACE_VPSS(DBG_WARN, "vpss schedule thread priority update failed: %d\n", ret);
		}
#else
        	sched_setattr_nocheck(task_ctx.thread, &tsk);
#endif
#endif
	}

	return 0;
}

void vpss_hal_deinit(void)
{
	int ret;
#ifndef MEDIA_V3
	int i;
#endif
	struct vpss_job *job;
	unsigned long flags;

	if (sche_thread_enable) {
		if (!task_ctx.thread) {
			TRACE_VPSS(DBG_ERR, "vpss schedule thread not initialized yet\n");
			return;
		}
		ret = kthread_stop(task_ctx.thread);
		if (ret)
			TRACE_VPSS(DBG_ERR, "fail to stop vpss thread, err=%d\n", ret);

		task_ctx.thread = NULL;
	}

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	while (!list_empty(&task_ctx.job_wait_queue)) {
		job = list_first_entry(&task_ctx.job_wait_queue,
				struct vpss_job, list);
		list_del_init(&job->list);
	}
	while (!list_empty(&task_ctx.job_online_queue)) {
		job = list_first_entry(&task_ctx.job_online_queue,
				struct vpss_job, list);
		list_del_init(&job->list);
	}
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);
#ifndef MEDIA_V3
	for (i = 0; i < 2; i++) {
		if (task_ctx.cmdq_buf[i].cmdq_phy_addr) {
			base_ion_free(task_ctx.cmdq_buf[i].cmdq_phy_addr);
			task_ctx.cmdq_buf[i].cmdq_phy_addr = 0;
			task_ctx.cmdq_buf[i].cmdq_vir_addr = NULL;
			task_ctx.cmdq_buf[i].cmdq_buf_size = 0;
		}
	}
#endif
	vpss_dev = NULL;
}

int vpss_hal_push_job(struct vpss_job *job)
{
	unsigned long flags, flags_job;

	if (!job || !job->cfg.chn_num)
		return -1;

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	list_add_tail(&job->list, &task_ctx.job_wait_queue);

	spin_lock_irqsave(&job->lock, flags_job);
	atomic_set(&job->job_state, JOB_WAIT);
	spin_unlock_irqrestore(&job->lock, flags_job);
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);

	return 0;
}

int vpss_hal_push_online_job(struct vpss_job *job)
{
	unsigned long flags, flags_job;

	if (!job || !job->cfg.chn_num)
		return -1;

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	list_add_tail(&job->list, &task_ctx.job_online_queue);

	spin_lock_irqsave(&job->lock, flags_job);
	atomic_set(&job->job_state, JOB_WAIT);
	spin_unlock_irqrestore(&job->lock, flags_job);
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);

	return 0;
}

int vpss_hal_remove_job(struct vpss_job *job)
{
	int i, count = 20;
	unsigned long flags, flags_job;
	struct vpss_job *job_item;
	enum job_state job_state;

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	spin_lock_irqsave(&job->lock, flags_job);

	job_state = atomic_read(&job->job_state);

	if ((job_state == JOB_WORKING) || (job_state == JOB_HALF)) {
		spin_unlock_irqrestore(&job->lock, flags_job);
		spin_unlock_irqrestore(&task_ctx.task_lock, flags);

		//wait hw done
		while (--count > 0) {
			if (atomic_read(&job->job_state) == JOB_END)
				break;
			if(!job->cfg.grp_cfg.bm_scene) // cvi sence
				TRACE_VPSS(DBG_WARN, "wait count(%d)\n", count);
			usleep_range(1000, 2000);
		}
		//hw hang
		if (count == 0) {
			if(!job->cfg.grp_cfg.bm_scene) // cvi sence
				TRACE_VPSS(DBG_ERR, "Grp(%d) Wait timeout, HW hang.\n", job->grp_id);
#ifdef MEDIA_V3
			/* CV84X6 FBD two-pass: clear active/pass1 state on timeout. */
			if (job->is_fbd_two_pass) {
				for (i = 0; i < VPSS_MAX; i++) {
					if (!(job->vpss_dev_mask & BIT(i)))
						continue;
					sclr_cv84x6_fbd_set_active(i, false);
					sclr_cv84x6_fbd_set_pass1(i, false);
				}
				job->is_fbd_two_pass = false;
				job->fbd_cur_pass = 0;
				job->fbd_p2_tile_num = 0;
				job->fbd_p2_tile_cur = 0;
				job->fbd_p2_tile_h = 0;
			}
#endif
			for (i = 0; i < VPSS_MAX; i++) {
				if (!(job->vpss_dev_mask & BIT(i)))
					continue;
				vpss_stauts(i);
#ifndef MEDIA_V3
				vpss_dev->vpss_cores[i].timeout_cnt++;
#endif
				// BIT(10) always reset; BIT(11) never reset
#ifndef MEDIA_V3
				// VPSS2 and VPSS3 need binding reset, manual set BIT(13) can reset
				if(((BIT(VPSS_MAX) & work_mask) ||
					(IS_POWER_OF_TWO((work_mask & 0xf0))) ||
					(!reset_time[i] && !(BIT(VPSS_MAX + 1) & work_mask))) &&
					(i != 2 || (BIT(VPSS_MAX + 3) & work_mask))) {
#else
				if(((BIT(VPSS_MAX) & work_mask) ||
					(!reset_time[i] && !(BIT(VPSS_MAX + 1) & work_mask)))) {
#endif
					vpss_hal_reset(job->vpss_dev_mask, job->is_online);
					TRACE_VPSS(DBG_INFO, "core(%d) ready.\n", i);
					reset_time[i] = 1000;
				} else {
					work_mask &= (~BIT(i));
					avail_mask &= (~BIT(i));
					vpss_dev->vpss_cores[i].job = NULL;
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_IDLE);
					reset_time[i] = 0;
					TRACE_VPSS(DBG_DEBUG, "core(%d) mask.\n", i);
				}
				if (vpss_dev->vpss_cores[i].clk_vpss &&
					__clk_is_enabled(vpss_dev->vpss_cores[i].clk_vpss))
					clk_disable(vpss_dev->vpss_cores[i].clk_vpss);
			}
		}
		return 0;
	} else if (job_state == JOB_WAIT) {
		list_for_each_entry(job_item, &task_ctx.job_wait_queue, list) {
			if (job_item == job) {
				atomic_set(&job->job_state, JOB_INVALID);
				list_del_init(&job->list);
				spin_unlock_irqrestore(&job->lock, flags_job);
				spin_unlock_irqrestore(&task_ctx.task_lock, flags);
				return 0;
			}
		}
		list_for_each_entry(job_item, &task_ctx.job_online_queue, list) {
			if (job_item == job) {
				atomic_set(&job->job_state, JOB_INVALID);
				list_del_init(&job->list);
				spin_unlock_irqrestore(&job->lock, flags_job);
				spin_unlock_irqrestore(&task_ctx.task_lock, flags);
				return 0;
			}
		}
	}
	spin_unlock_irqrestore(&job->lock, flags_job);
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);

	return 0;
}

#ifndef MEDIA_V3
int vpss_hal_stitch_schedule(struct vpss_stitch_cfg *cfg)
{
	u8 dev_idx;
	unsigned long flags;
	int ret;
	struct vpss_cmdq_buf *cmdq_buf;

	if (task_ctx.is_suspend) {
		return -1;
	}

	spin_lock_irqsave(&vpss_dev->lock, flags);
	if (atomic_cmpxchg(&vpss_dev->vpss_cores[VPSS_D0].state,
		VIP_IDLE, VIP_RUNNING) == VIP_IDLE) {
		dev_idx = VPSS_D0;
	} else if (atomic_cmpxchg(&vpss_dev->vpss_cores[VPSS_D1].state,
		VIP_IDLE, VIP_RUNNING) == VIP_IDLE) {
		dev_idx = VPSS_D1;
	} else {
		spin_unlock_irqrestore(&vpss_dev->lock, flags);
		TRACE_VPSS(DBG_WARN, "vpss device busy.\n");
		return -1;
	}

	vpss_dev->vpss_cores[dev_idx].job = (void *)cfg;
	vpss_dev->vpss_cores[dev_idx].start_cnt++;
	spin_unlock_irqrestore(&vpss_dev->lock, flags);

	cmdq_buf = &task_ctx.cmdq_buf[dev_idx - VPSS_D0];
	if (!cmdq_buf->cmdq_phy_addr) {
		ret = base_ion_alloc(&cmdq_buf->cmdq_phy_addr, &cmdq_buf->cmdq_vir_addr,
				"vpss_cmdq_buf", VPSS_CMDQ_BUF_SIZE, true);
		if (ret) {
			TRACE_VPSS(DBG_ERR, "ion alloc fail! ret(%d)\n", ret);
			cmdq_buf->cmdq_phy_addr = 0;
			atomic_set(&vpss_dev->vpss_cores[dev_idx].state, VIP_IDLE);
			return ret;
		}
		cmdq_buf->cmdq_buf_size = VPSS_CMDQ_BUF_SIZE;
	}

	ktime_get_ts64(&vpss_dev->vpss_cores[dev_idx].ts_start);
	if (vpss_dev->vpss_cores[dev_idx].clk_vpss)
		clk_enable(vpss_dev->vpss_cores[dev_idx].clk_vpss);

	TRACE_VPSS(DBG_DEBUG, "stitch dev(%d) cfg(%px) cb(%px) data(%px).\n",
		dev_idx, cfg, cfg->job_cb, cfg->data);

	return vpss_stitch_platform(dev_idx, cmdq_buf, cfg);
}
#endif

int vpss_hal_direct_schedule(struct vpss_job *job){
	return job_try_schedule(job);
}

void vpss_hal_online_release_dev(void)
{
	unsigned long flags, flags_dev;
	int i;

	spin_lock_irqsave(&task_ctx.task_lock, flags);

	spin_lock_irqsave(&vpss_dev->lock, flags_dev);
	for (i = 0; i < task_ctx.online_dev_max_num; i++) {
		atomic_set(&vpss_dev->vpss_cores[i].state, VIP_IDLE);
		vpss_dev->vpss_cores[i].is_online = 0;
	}
	spin_unlock_irqrestore(&vpss_dev->lock, flags_dev);

	task_ctx.online_dev_max_num = 0;
	for (i = 0; i < VPSS_ONLINE_NUM; i++)
		task_ctx.online_status[i] = VPSS_ONLINE_UNEXIST;
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);
}

int vpss_hal_online_run(struct vpss_online_cb *param)
{
	int i;
	unsigned long flags, flags_job;
	struct vpss_job *work_job = NULL;
	struct vpss_job *job_item;

	if (param->snr_num >= VPSS_ONLINE_NUM) {
		TRACE_VPSS(DBG_WARN, "param->snr_num(%d) err.\n", param->snr_num);
		return -1;
	}

	TRACE_VPSS(DBG_INFO, "online trigger vpss, snr_num(%d).\n", param->snr_num);

	if (param->is_tile) {
		TRACE_VPSS(DBG_DEBUG, "is_left_tile(%d)\n" \
			"left in(%d %d) out(%d %d).\n" \
			"right in(%d %d) out(%d %d).\n",
			param->is_left_tile, param->l_in.start, param->l_in.end,
			param->l_out.start, param->l_out.end,
			param->r_in.start, param->r_in.end,
			param->r_out.start, param->r_out.end);
	}

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	if (task_ctx.online_status[param->snr_num] == VPSS_ONLINE_UNEXIST) {
		TRACE_VPSS(DBG_WARN, "vpss(%d) not ready.\n", param->snr_num);
		goto err;
	} else if (task_ctx.online_status[param->snr_num] == VPSS_ONLINE_RUN) {
		TRACE_VPSS(DBG_NOTICE, "vpss(%d) is running.\n", param->snr_num);
		goto err;
	}

	if (param->is_tile && (!param->is_left_tile)) {
		task_ctx.online_status[param->snr_num] = VPSS_ONLINE_RUN;
		spin_unlock_irqrestore(&task_ctx.task_lock, flags);
		return 0;
	}

	if (task_ctx.is_suspend) {
		spin_unlock_irqrestore(&task_ctx.task_lock, flags);
		return -1;
	}

	list_for_each_entry(job_item, &task_ctx.job_online_queue, list) {
		if (job_item->grp_id == param->snr_num) {
			work_job = job_item;
			break;
		}
	}

	if (!work_job) {
		TRACE_VPSS(DBG_WARN, "online grp(%d), Empty job.\n", param->snr_num);
		goto err;
	}

	spin_lock_irqsave(&work_job->lock, flags_job);
	for (i = 0; i < VPSS_MAX_CHN_NUM; i++) {
		if (!work_job->cfg.chn_enable[i])
			continue;
		if (work_job->cfg.chn_cfg[i].addr[0] == 0) {
			TRACE_VPSS(DBG_WARN, "online grp(%d), Not buffer.\n", param->snr_num);
			spin_unlock_irqrestore(&work_job->lock, flags_job);
			goto err;
		}
	}
	memcpy(&work_job->online_param, param, sizeof(struct vpss_online_cb));
	job_try_schedule(work_job);
	list_del_init(&work_job->list);
	spin_unlock_irqrestore(&work_job->lock, flags_job);

	task_ctx.online_status[param->snr_num] = VPSS_ONLINE_RUN;
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);

	return 0;

err:
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);
	return -1;
}

static int vpss_job_restart(struct vpss_job *job){
	u8 chn_idx[VPSS_MAX_CHN_NUM];
	u8 i, chn_id, j = 0;
	int dev_idx = job->dev_idx_start;
	int dev_idx_max = dev_idx + job->cfg.chn_num;
	struct vpss_hw_cfg *cfg = &job->cfg;
	unsigned long flags;
	u16 online_l_width = (job->is_online && job->online_param.is_tile)
							? job->online_param.l_in.end - job->online_param.l_in.start + 1
							: 0;
	u16 online_r_start = (job->is_online && job->online_param.is_tile)
							? job->online_param.r_in.start : 0;
	u16 online_r_end = (job->is_online && job->online_param.is_tile)
							? job->online_param.r_in.end : 0;

	for (i = 0; i < VPSS_MAX_CHN_NUM; i++)
		if (cfg->chn_enable[i]) {
			chn_idx[j] = i;
			j++;
		}

	cfg->grp_cfg.src_size = convert_to_bak[dev_idx].grp_src_size;
	cfg->grp_cfg.bytesperline[0] = convert_to_bak[dev_idx].grp_bytesperline[0];
	cfg->grp_cfg.bytesperline[1] = convert_to_bak[dev_idx].grp_bytesperline[1];
	cfg->grp_cfg.crop = convert_to_bak[dev_idx].grp_crop;

	if (cfg->grp_cfg.crop.width > VPSS_HW_LIMIT_WIDTH) { //output > 4608 ?
		job->is_tile = true;
		job->tile_mode = 0;
	} else {
		job->is_tile = false;
		/* not h-tiled: drop any tile bits left over by a previous job,
		 * otherwise they get OR'd back in by the v-tile path below. */
		job->tile_mode = 0;
	}

	if (cfg->grp_cfg.crop.height > VPSS_HW_LIMIT_HEIGHT) {
		job->is_v_tile = true;
		job->tile_mode &= SCL_TILE_BOTH;
	} else {
		job->is_v_tile = false;
	}

	spin_lock_irqsave(&vpss_dev->lock, flags);
	for (i = dev_idx; i < dev_idx_max; i++) {
		chn_id = chn_idx[i - dev_idx];

		cfg->chn_cfg[chn_id].src_size = convert_to_bak[i].chn_src_size;
		cfg->chn_cfg[chn_id].crop = convert_to_bak[i].chn_crop;
		cfg->chn_cfg[chn_id].bytesperline[0] = convert_to_bak[i].chn_bytesperline[0];
		cfg->chn_cfg[chn_id].bytesperline[1] = convert_to_bak[i].chn_bytesperline[1];
		cfg->chn_cfg[chn_id].dst_size = convert_to_bak[i].chn_dst_size;
		cfg->chn_cfg[chn_id].dst_rect = convert_to_bak[i].chn_rect;

		atomic_set(&vpss_dev->vpss_cores[i].state, VIP_RUNNING);
		vpss_dev->vpss_cores[i].start_cnt++;

		if (i == dev_idx)
			img_update(i, true, &cfg->grp_cfg);
		else
			img_update(i, false, &cfg->grp_cfg); //use dma share
		sc_update(i, &cfg->chn_cfg[chn_id], &cfg->grp_cfg);

		if (job->is_tile) {
			vpss_dev->vpss_cores[i].tile_mode = sclr_tile_cal_size(i,
				(job->cfg.chn_cfg[chn_id].src_size.width >> 1) - 1);
			job->tile_mode |= vpss_dev->vpss_cores[i].tile_mode;
		} else {
			vpss_dev->vpss_cores[i].tile_mode = 0;
		}

		if (job->is_v_tile) {
			vpss_dev->vpss_cores[i].tile_mode |= (sclr_v_tile_cal_size(i,
				(job->cfg.chn_cfg[chn_id].src_size.height >> 1) - 1)) << SCL_V_TILE_OFFSET;
			job->tile_mode |= vpss_dev->vpss_cores[i].tile_mode;
			if((job->tile_mode & SCL_TILE_BOTH) == SCL_TILE_BOTH)
				job->tile_mode |= (job->tile_mode & SCL_V_TILE_BOTH) << SCL_V_TILE_OFFSET;
		}
	}
	if (job->is_tile) {
		if (job->tile_mode & SCL_TILE_LEFT) {
			job->tile_mode &= ~SCL_TILE_LEFT;
			job->is_work_on_r_tile = false;
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_left_tile_cfg(i, online_l_width))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		} else if (job->tile_mode & SCL_TILE_RIGHT) {
			job->tile_mode &= ~SCL_TILE_RIGHT;
			job->is_work_on_r_tile = true;
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_right_tile_cfg(i, online_r_start, online_r_end))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		}
	}

	if (job->is_v_tile) {
		if ((job->tile_mode) & SCL_TILE_TOP) {
			job->tile_mode &= ~(SCL_TILE_TOP);
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_top_tile_cfg(i, false))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		} else if ((job->tile_mode) & SCL_TILE_DOWN) {
			job->tile_mode &= ~(SCL_TILE_DOWN);
			for (i = dev_idx; i < dev_idx_max; i++)
				if (!img_down_tile_cfg(i, false))
					atomic_set(&vpss_dev->vpss_cores[i].state, VIP_END);
		}
	}
	spin_unlock_irqrestore(&vpss_dev->lock, flags);

	TRACE_VPSS(DBG_INFO, "Grp(%d) job working, chn enable(%d %d %d %d).\n",
		job->grp_id, cfg->chn_enable[0], cfg->chn_enable[1],
		cfg->chn_enable[2], cfg->chn_enable[3]);

	convert_to_bak[dev_idx].enable = false;
	atomic_set(&job->job_state, JOB_WORKING);

	for (i = dev_idx; i < dev_idx_max; i++)
		ktime_get_ts64(&vpss_dev->vpss_cores[i].ts_start);

	img_start(dev_idx, cfg->chn_num);

	return 0;
}

static void vpss_job_finish(struct vpss_job *job)
{
	u8 i, chn_id;
	u32 max_duration = 0;
	struct vpss_device *dev = vpss_dev;
	unsigned long flags_job;

	spin_lock_irqsave(&job->lock, flags_job);
	for (i = 0; i < VPSS_MAX; i++) {
		if (!(job->vpss_dev_mask & BIT(i)))
			continue;

		if (atomic_read(&dev->vpss_cores[i].state) != VIP_END) {
			spin_unlock_irqrestore(&job->lock, flags_job);
			return;
		}
	}

	if (atomic_cmpxchg(&job->job_state, JOB_WORKING, JOB_HALF) != JOB_WORKING) {
		spin_unlock_irqrestore(&job->lock, flags_job);
		return;
	}

	if (convert_to_bak[job->dev_idx_start].enable == true){
		vpss_job_restart(job);
		spin_unlock_irqrestore(&job->lock, flags_job);
		return;
	}

#ifdef MEDIA_V3
	/* ===== CV84X6 FBD two-pass: pass1 done -> switch to pass2 =====
	 * Mirrors the tile_mode right-tile / v-tile restart block below:
	 * reconfigure HW for pass2 and kick img_start without job_cb.
	 * Locking: we hold job->lock; vpss_dev->lock is taken for HW reconfig
	 *          (same nested order as vpss_job_restart). */
	if (job->is_fbd_two_pass && job->fbd_cur_pass == 1) {
		u8 chn_idx_fbd[VPSS_MAX_CHN_NUM];
		u8 chn_num_fbd = fbd_rebuild_chn_idx(&job->cfg, chn_idx_fbd);
		struct vpss_hw_cfg *cfg = &job->cfg;
		u8 fbd_i, fbd_chn_id;
		unsigned long flags_dev;

		job->fbd_cur_pass = 2;

		/* restore original cfg then rewrite for pass2 (W/2 x H*3/2, Y_ONLY) */
		fbd_bak_restore(job, chn_idx_fbd, chn_num_fbd);
		fbd_cfg_apply_pass2(job, chn_idx_fbd, chn_num_fbd);
		cfg->grp_cfg.cv84x6_fbd_pass = 2;
		/* pass2 height (H*3/2) may exceed VPSS_HW_LIMIT_HEIGHT: plan vertical tiles */
		fbd_p2_tile_plan(job);

		spin_lock_irqsave(&vpss_dev->lock, flags_dev);
		for (fbd_i = 0; fbd_i < VPSS_MAX; fbd_i++) {
			if (!(job->vpss_dev_mask & BIT(fbd_i)))
				continue;
			fbd_chn_id = dev->vpss_cores[fbd_i].map_chn;
			if (fbd_chn_id >= VPSS_MAX_CHN_NUM) {
				TRACE_VPSS(DBG_ERR, "fbd pass2 map_chn(%d) err.\n", fbd_chn_id);
				continue;
			}
			img_update(fbd_i, (fbd_i == job->dev_idx_start), &cfg->grp_cfg);
			sc_update(fbd_i, &cfg->chn_cfg[fbd_chn_id], &cfg->grp_cfg);
			/* pass2 does not use FBD decode path */
			sclr_fbd_set_enable(fbd_i, false);
			/* pass2 reuses pass1's HW output state: must NOT reset.*/
			sclr_cv84x6_fbd_set_pass1(fbd_i, false);
			top_update(fbd_i, (fbd_i != (job->dev_idx_start + cfg->chn_num - 1)),
			           cfg->grp_cfg.fbd_enable);
			/* tile 0: override the full-height img/sc/odma cfg written above,
			 * must be done before the first trig. */
			if (job->fbd_p2_tile_num > 1)
				fbd_p2_tile_apply_core(job, fbd_i, 0);
			atomic_set(&dev->vpss_cores[fbd_i].state, VIP_RUNNING);
			dev->vpss_cores[fbd_i].start_cnt++;
			ktime_get_ts64(&dev->vpss_cores[fbd_i].ts_start);
#ifdef MEDIA_V3
			dev->vpss_cores[fbd_i].sysc_cap_st_val = sclr_get_srsc_cap_value(12);
#endif
		}
		spin_unlock_irqrestore(&vpss_dev->lock, flags_dev);

		atomic_set(&job->job_state, JOB_WORKING);
		img_start(job->dev_idx_start, job->cfg.chn_num);
		spin_unlock_irqrestore(&job->lock, flags_job);
		return;
	}

	/* CV84X6 FBD two-pass: pass2 done -> cleanup, then fall through to finish */
	if (job->is_fbd_two_pass && job->fbd_cur_pass == 2) {
		u8 chn_idx_fbd[VPSS_MAX_CHN_NUM];
		u8 chn_num_fbd;

		/* pass2 tile: trig VPSS again for the next tile. Keep active state and
		 * the fbd_bak cfg, do not reset, do not trig FBD. Cleanup only after
		 * the last tile. */
		if ((job->fbd_p2_tile_cur + 1) < job->fbd_p2_tile_num) {
			u8 fbd_i;
			unsigned long flags_dev;

			job->fbd_p2_tile_cur++;
			TRACE_VPSS(DBG_DEBUG, "Grp(%d) fbd pass2 tile %d/%d\n",
				job->grp_id, job->fbd_p2_tile_cur + 1, job->fbd_p2_tile_num);

			spin_lock_irqsave(&vpss_dev->lock, flags_dev);
			for (fbd_i = 0; fbd_i < VPSS_MAX; fbd_i++) {
				if (!(job->vpss_dev_mask & BIT(fbd_i)))
					continue;
				fbd_p2_tile_apply_core(job, fbd_i, job->fbd_p2_tile_cur);
				atomic_set(&dev->vpss_cores[fbd_i].state, VIP_RUNNING);
				dev->vpss_cores[fbd_i].start_cnt++;
				ktime_get_ts64(&dev->vpss_cores[fbd_i].ts_start);
				dev->vpss_cores[fbd_i].sysc_cap_st_val = sclr_get_srsc_cap_value(12);
			}
			spin_unlock_irqrestore(&vpss_dev->lock, flags_dev);

			atomic_set(&job->job_state, JOB_WORKING);
			img_start(job->dev_idx_start, job->cfg.chn_num);
			spin_unlock_irqrestore(&job->lock, flags_job);
			return;
		}

		job->fbd_p2_tile_num = 0;
		job->fbd_p2_tile_cur = 0;
		job->fbd_p2_tile_h = 0;
		/* Clear active/pass1 on every core that took part in this FBD job. */
		{
			int fbd_i;
			for (fbd_i = 0; fbd_i < VPSS_MAX; fbd_i++) {
				if (!(job->vpss_dev_mask & BIT(fbd_i)))
					continue;
				sclr_cv84x6_fbd_set_active(fbd_i, false);
				sclr_cv84x6_fbd_set_pass1(fbd_i, false);
			}
		}
		/* restore original cfg so the job completes with consistent state */
		chn_num_fbd = fbd_rebuild_chn_idx(&job->cfg, chn_idx_fbd);
		fbd_bak_restore(job, chn_idx_fbd, chn_num_fbd);
		job->cfg.grp_cfg.cv84x6_fbd_pass = 0;
		job->is_fbd_two_pass = false;
		job->fbd_cur_pass = 0;
		/* fall through to normal finish */
	}
#endif

	if ((job->is_v_tile) && (job->tile_mode & SCL_V_TILE_BOTH)) {
		job->tile_mode &= ~(SCL_TILE_DOWN);

		for (i = 0; i < VPSS_MAX; i++) {
			if (!(job->vpss_dev_mask & BIT(i)))
				continue;
			if (img_down_tile_cfg(i, (job->tile_mode & SCL_RIGHT_DOWN_TILE_FLAG)))
				atomic_set(&dev->vpss_cores[i].state, VIP_RUNNING);
			else
				atomic_set(&dev->vpss_cores[i].state, VIP_END);
			ktime_get_ts64(&dev->vpss_cores[i].ts_start);
			vpss_dev->vpss_cores[i].start_cnt++;
		}
		job->tile_mode &= ~SCL_RIGHT_DOWN_TILE_FLAG;
		atomic_set(&job->job_state, JOB_WORKING);
		img_start(job->dev_idx_start, job->cfg.chn_num);
		spin_unlock_irqrestore(&job->lock, flags_job);
		return;
	}

	if ((job->is_tile) && job->tile_mode) { //right tile
		u16 online_r_start = (job->is_online && job->online_param.is_tile)
								? job->online_param.r_in.start : 0;
		u16 online_r_end = (job->is_online && job->online_param.is_tile)
								? job->online_param.r_in.end : 0;
		job->tile_mode &= ~SCL_TILE_RIGHT;
		job->is_work_on_r_tile = true;

		for (i = 0; i < VPSS_MAX; i++) {
			if (!(job->vpss_dev_mask & BIT(i)))
				continue;
			if (img_right_tile_cfg(i, online_r_start, online_r_end))
				atomic_set(&dev->vpss_cores[i].state, VIP_RUNNING);
			else
				atomic_set(&dev->vpss_cores[i].state, VIP_END);
			ktime_get_ts64(&dev->vpss_cores[i].ts_start);
			dev->vpss_cores[i].start_cnt++;
		}
		if (job->is_v_tile) {
			job->tile_mode = job->tile_mode >> SCL_V_TILE_OFFSET;
			if ((job->tile_mode) & SCL_TILE_TOP) {
				job->tile_mode &= ~(SCL_TILE_TOP);
				for (i = 0; i < VPSS_MAX; i++){
					if (!(job->vpss_dev_mask & BIT(i)))
						continue;
					if (!img_top_tile_cfg(i, true))
						atomic_set(&dev->vpss_cores[i].state, VIP_END);
					else
						atomic_set(&dev->vpss_cores[i].state, VIP_RUNNING);
				}
				if(job->tile_mode)
					job->tile_mode |= SCL_RIGHT_DOWN_TILE_FLAG;
			} else if (job->tile_mode & SCL_TILE_DOWN) {
				job->tile_mode &= ~(SCL_TILE_DOWN);
				for (i = 0; i < VPSS_MAX; i++){
					if (!(job->vpss_dev_mask & BIT(i)))
						continue;
					if (!img_down_tile_cfg(i, true))
						atomic_set(&dev->vpss_cores[i].state, VIP_END);
					else
						atomic_set(&dev->vpss_cores[i].state, VIP_RUNNING);
				}
			}
		}

		atomic_set(&job->job_state, JOB_WORKING);
		img_start(job->dev_idx_start, job->cfg.chn_num);
		spin_unlock_irqrestore(&job->lock, flags_job);
#ifndef MEDIA_V3
		//wake up isp for vi-vpss online tile mode
		if (job->is_online && job->online_param.is_tile) {
			struct base_exe_m_cb exe_cb;

			task_ctx.online_status[job->grp_id] = VPSS_ONLINE_CONTINUE;

			exe_cb.callee = E_MODULE_VI;
			exe_cb.caller = E_MODULE_VPSS;
			exe_cb.cmd_id = VI_CB_SC_FRM_DONE;
			exe_cb.data = NULL;
			base_exe_module_cb(&exe_cb);
		}
#endif
		return;
	}

	//job finish
	if ((!job->is_tile) || (!job->is_v_tile) || ((job->is_tile || job->is_v_tile) && !job->tile_mode)) {

		for (i = 0; i < VPSS_MAX; ++i) {
			if (!(job->vpss_dev_mask & BIT(i)))
				continue;

			dev->vpss_cores[i].job = NULL;

			if(reset_time[i] != 0 && reset_time[i] <= 1000)
				reset_time[i]--;

			max_duration = dev->vpss_cores[i].hw_duration > max_duration ?
							dev->vpss_cores[i].hw_duration : max_duration;
			// disable clk
			if (dev->vpss_cores[i].clk_vpss)
				clk_disable(dev->vpss_cores[i].clk_vpss);

			if (!job->is_online)
				atomic_set(&dev->vpss_cores[i].state, VIP_IDLE);
			else
				task_ctx.online_status[job->grp_id] = VPSS_ONLINE_READY;

			chn_id = dev->vpss_cores[i].map_chn;
			if (chn_id >= VPSS_MAX_CHN_NUM)
				TRACE_VPSS(DBG_ERR, "map_chn err.\n");
			else
				job->checksum[chn_id] = dev->vpss_cores[i].checksum;
		}
		job->hw_duration = max_duration;
		TRACE_VPSS(DBG_DEBUG, "vpss grp(%d) Hw Duration (%d).\n", job->grp_id, max_duration);

		atomic_set(&job->job_state, JOB_END);
		job->vpss_dev_mask = 0;
		job->job_cb(&job->data);

		spin_unlock_irqrestore(&job->lock, flags_job);
		vpss_hal_try_schedule();
		return;
	}
	spin_unlock_irqrestore(&job->lock, flags_job);
}


void vpss_irq_handler(struct vpss_core *core)
{
	u8 vpss_idx = core->vpss_type;
	struct vpss_job *job = (struct vpss_job *)core->job;
	static struct timespec64 last_end[VPSS_MAX] = {0};

	if (!job) {
		TRACE_VPSS(DBG_INFO, "vpss(%d), job canceled.\n", vpss_idx);
		atomic_set(&core->state, VIP_IDLE);
		return;
	}
	if (!(job->vpss_dev_mask & BIT(vpss_idx))) {
		TRACE_VPSS(DBG_ERR, "core(%d) grp(%d) vpss_dev_mask(%x) err.\n",
			vpss_idx, job->grp_id, job->vpss_dev_mask);
		return;
	}

	atomic_set(&core->state, VIP_END);
#ifdef MEDIA_V3
	core->sysc_cap_end_val = sclr_get_srsc_cap_value(vpss_idx);
	core->sysc_cap_dur_val[core->int_cnt%1000] = core->sysc_cap_end_val - core->sysc_cap_st_val;
#endif
	ktime_get_ts64(&core->ts_end);
	core->hw_duration = get_diff_in_us(core->ts_start, core->ts_end);
	core->hw_duration_total += core->hw_duration;
	core->int_cnt++;
	core->fps = 1000000 / get_diff_in_us(last_end[vpss_idx], core->ts_end);
	last_end[vpss_idx] = core->ts_end;

	if (job->is_tile) {
		if (job->is_work_on_r_tile)
			core->tile_mode &= ~(SCL_TILE_RIGHT);
		else
			core->tile_mode &= ~(SCL_TILE_LEFT);
	}

	vpss_job_finish(job);
}

void vpss_cmdq_irq_handler(struct vpss_core *core)
{
	u8 vpss_idx = core->vpss_type;
	struct vpss_stitch_cfg *cfg = (struct vpss_stitch_cfg *)core->job;
	unsigned long flags;

	if (!cfg) {
		TRACE_VPSS(DBG_INFO, "vpss(%d), job NULL.\n", vpss_idx);
		atomic_set(&core->state, VIP_IDLE);
		return;
	}
	if (core->clk_vpss)
		clk_disable(core->clk_vpss);

	spin_lock_irqsave(&vpss_dev->lock, flags);
	atomic_set(&core->state, VIP_IDLE);
	ktime_get_ts64(&core->ts_end);
	core->hw_duration = get_diff_in_us(core->ts_start, core->ts_end);
	core->hw_duration_total += core->hw_duration;
	core->int_cnt++;
	core->job = NULL;
	spin_unlock_irqrestore(&vpss_dev->lock, flags);
	TRACE_VPSS(DBG_DEBUG, "vpss(%d) Hw Duration (%d).\n", vpss_idx, core->hw_duration);

	cfg->job_cb(cfg->data);
}

void vpss_hal_suspend(void)
{
	unsigned long flags;
	int i, count;

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	task_ctx.is_suspend = 1;
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);

	//stop online
	for (i = 0; i < VPSS_ONLINE_NUM; i++) {
		count = 20;
		//wait online frame done
		while ((task_ctx.online_status[i] == VPSS_ONLINE_RUN) ||
			(task_ctx.online_status[i] == VPSS_ONLINE_CONTINUE)) {
			usleep_range(1000, 2000);
			if (--count <= 0)
				break;
		}
		if (count == 0) {
			TRACE_VPSS(DBG_ERR, "Grp(%d) Wait timeout, online HW hang.\n", i);
			//TODO: reset dev and job
		}
	}
#ifndef MEDIA_V3
	//stop stitch
	for (i = VPSS_D0; i <= VPSS_D1; i++) {
		count = 20;
		while (atomic_read(&vpss_dev->vpss_cores[i].state) != VIP_IDLE) {
			usleep_range(1000, 2000);
			if (--count <= 0)
				break;
		}
		if (count == 0) {
			TRACE_VPSS(DBG_ERR, "vpss(%d) Wait timeout, HW hang.\n", i);
			//TODO: reset dev and job
		}
	}
#endif
}

void vpss_hal_down_reg(unsigned char inst){
	if(work_mask & BIT(VPSS_MAX + 2)) // BIT(VPSS_MAX + 2) always dump reg
		vpss_error_stauts(inst);
}

void vpss_hal_resume(void)
{
	unsigned long flags;

	spin_lock_irqsave(&task_ctx.task_lock, flags);
	task_ctx.is_suspend = 0;
	spin_unlock_irqrestore(&task_ctx.task_lock, flags);
}

/* On cv84x6 (MEDIA_V3) only the vpss_d clocks remain per-core; the shared
 * VD-domain gates are session-scoped in vpss_core.c (vpss_vd_clk_*). */
void vpss_clk_disable(void)
{
	u8 i = 0;

	for (i = 0; i < VPSS_MAX; i++) {
#ifndef MEDIA_V3
		if (vpss_dev->vpss_cores[i].clk_src)
			clk_disable(vpss_dev->vpss_cores[i].clk_src);
#endif
		if (vpss_dev->vpss_cores[i].clk_apb)
			clk_disable(vpss_dev->vpss_cores[i].clk_apb);
	}
}

void vpss_clk_enable(void)
{
	u8 i = 0;

	for (i = 0; i < VPSS_MAX; i++) {
#ifndef MEDIA_V3
		if (vpss_dev->vpss_cores[i].clk_src)
			clk_enable(vpss_dev->vpss_cores[i].clk_src);
#endif
		if (vpss_dev->vpss_cores[i].clk_apb)
			clk_enable(vpss_dev->vpss_cores[i].clk_apb);
	}
}

bool vpss_check_suspend(void)
{
	return task_ctx.is_suspend == 1;
}
