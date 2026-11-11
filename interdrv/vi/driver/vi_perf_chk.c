#include <vi_defines.h>
#include "module/osal_math.h"
#include "base_common.h"
#include "vi_perf_chk.h"

#define ISP_MEASURE_FRM	100
/* tile mode per-tile 耗时数组的上限, 与 vi_tile_ops.h TILE_NUM_MAX 一致 */
#define VI_TILE_NUM_MAX	8

struct isp_post_status {
	osal_timeval sw_trig_time;
	osal_timeval trig_time;
	osal_timeval eof_time;
	u32 cost_sum;
	u32 trig_cnt;
	u32 frame_cnt;
	/* tile mode: per-tile trig->eof / sw_trig->eof 耗时, 帧结束时求和 */
	u32 tile_hw_cost[VI_TILE_NUM_MAX];
	u32 tile_cost[VI_TILE_NUM_MAX];
};

struct isp_fe_status {
	osal_timeval sof_time;
	osal_timeval eof_time;
	u32 cost_sum;
	u32 frame_cnt;
};

struct isp_perf_chk {
	struct isp_fe_status fe_status[ISP_PRERAW_MAX];
	struct isp_post_status post_status[VI_MAX_PIPE_NUM];
};

static struct isp_perf_chk time_chk;

void vi_perf_init(void)
{
	osal_memset(&time_chk, 0, sizeof(struct isp_perf_chk));
}

u32 vi_perf_fe_cost_time(u8 raw_num, u8 chn_num)
{
	if (raw_num >= ISP_PRERAW_MAX)
		return 0;

	return get_diff_in_us(time_chk.fe_status[raw_num].sof_time, time_chk.fe_status[raw_num].eof_time);
}

u32 vi_perf_post_cost_time(u8 pipe, enum E_POST_TYPE trig_type)
{
	if (pipe >= VI_MAX_PIPE_NUM)
		return 0;

	if (trig_type == E_POST_TYPE_SW)
		return get_diff_in_us(time_chk.post_status[pipe].sw_trig_time, time_chk.post_status[pipe].eof_time);
	else
		return get_diff_in_us(time_chk.post_status[pipe].trig_time, time_chk.post_status[pipe].eof_time);
}

u32 vi_perf_post_trig_cnt(u8 pipe)
{
	if (pipe >= VI_MAX_PIPE_NUM)
		return 0;

	return time_chk.post_status[pipe].trig_cnt;
}

static u32 post_tile_cost_sum(const u32 *cost, u8 tile_num)
{
	u32 sum = 0, tile_i;

	for (tile_i = 0; tile_i < tile_num && tile_i < VI_TILE_NUM_MAX; tile_i++)
		sum += cost[tile_i];

	return sum;
}

/* tile mode: 一帧耗时 = 各 tile 耗时之和 */
u32 vi_perf_post_tile_cost_sum(u8 pipe, u8 tile_num, bool is_hw)
{
	if (pipe >= VI_MAX_PIPE_NUM)
		return 0;

	return post_tile_cost_sum(is_hw ? time_chk.post_status[pipe].tile_hw_cost
					: time_chk.post_status[pipe].tile_cost,
				  tile_num);
}

void vi_record_sof_perf(struct vi_dev *vdev, u8 raw_num, u8 chn_num)
{
	if (raw_num >= ISP_PRERAW_MAX)
		return;

	osal_gettimeofday(&time_chk.fe_status[raw_num].sof_time);
}

void vi_record_fe_perf(struct vi_dev *vdev, u8 raw_num, u8 chn_num)
{
	if (raw_num >= ISP_PRERAW_MAX)
		return;

	osal_gettimeofday(&time_chk.fe_status[raw_num].eof_time);

	time_chk.fe_status[raw_num].cost_sum +=
	 get_diff_in_us(time_chk.fe_status[raw_num].sof_time, time_chk.fe_status[raw_num].eof_time);
	time_chk.fe_status[raw_num].frame_cnt++;
}

void vi_record_post_end(struct vi_dev *vdev, u8 pipe)
{
	if (pipe >= VI_MAX_PIPE_NUM)
		return;

	osal_gettimeofday(&time_chk.post_status[pipe].eof_time);

	time_chk.post_status[pipe].cost_sum += get_diff_in_us(time_chk.post_status[pipe].trig_time,
								time_chk.post_status[pipe].eof_time);
	time_chk.post_status[pipe].frame_cnt++;
}

/* tile mode: 每 tile 的 postraw done 时调用, 记录该 tile 的 SW/HW 耗时,
 * 帧耗时在 _isp_postraw_update_status 中对各 tile 求和 */
void vi_record_post_tile_end(struct vi_dev *vdev, u8 pipe, u8 tile_idx)
{
	if (pipe >= VI_MAX_PIPE_NUM || tile_idx >= VI_TILE_NUM_MAX)
		return;

	osal_gettimeofday(&time_chk.post_status[pipe].eof_time);

	time_chk.post_status[pipe].tile_hw_cost[tile_idx] =
		get_diff_in_us(time_chk.post_status[pipe].trig_time,
			       time_chk.post_status[pipe].eof_time);
	time_chk.post_status[pipe].tile_cost[tile_idx] =
		get_diff_in_us(time_chk.post_status[pipe].sw_trig_time,
			       time_chk.post_status[pipe].eof_time);
}

void vi_record_post_trigger(struct vi_dev *vdev, u8 pipe, enum E_POST_TYPE trig_type)
{
	if (pipe >= VI_MAX_PIPE_NUM)
		return;

	if (trig_type == E_POST_TYPE_HW) {
		time_chk.post_status[pipe].trig_cnt++;
		osal_gettimeofday(&time_chk.post_status[pipe].trig_time);
	} else
		osal_gettimeofday(&time_chk.post_status[pipe].sw_trig_time);

}

void vi_perf_record_dump(void)
{
	u8 raw_num = 0, pipe = 0;

	for (raw_num = 0; raw_num < ISP_PRERAW_MAX; raw_num++) {
		if (time_chk.fe_status[raw_num].frame_cnt >= ISP_MEASURE_FRM) {
			vi_pr(VI_DBG, "FE RAW%d cost time avg=%llu us\n",
			     raw_num,
			     osal_div_u64(time_chk.fe_status[raw_num].cost_sum, time_chk.fe_status[raw_num].frame_cnt));
			time_chk.fe_status[raw_num].cost_sum = 0;
			time_chk.fe_status[raw_num].frame_cnt = 0;
		}
	}

	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (time_chk.post_status[pipe].frame_cnt >= ISP_MEASURE_FRM) {
			vi_pr(VI_DBG, "Post RAW%d cost time avg=%llu us\n", pipe,
			      osal_div_u64(time_chk.post_status[pipe].cost_sum, time_chk.post_status[pipe].frame_cnt));
			time_chk.post_status[pipe].cost_sum = 0;
			time_chk.post_status[pipe].frame_cnt = 0;
		}
	}
}
