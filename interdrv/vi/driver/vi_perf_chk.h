#include "vi_defines.h"

enum E_POST_TYPE {
	E_POST_TYPE_HW,
	E_POST_TYPE_SW,
};

/*******************************************************************************
 *	Perf chk interfaces
 ******************************************************************************/
void vi_perf_init(void);
void vi_record_sof_perf(struct vi_dev *vdev, u8 raw_num, u8 chn_num);
void vi_record_fe_perf(struct vi_dev *vdev, u8 raw_num, u8 chn_num);
void vi_record_post_end(struct vi_dev *vdev, u8 pipe);
void vi_record_post_tile_end(struct vi_dev *vdev, u8 pipe, u8 tile_idx);
void vi_record_post_trigger(struct vi_dev *vdev, u8 pipe, enum E_POST_TYPE trig_type);
u32 vi_perf_post_cost_time(u8 pipe, enum E_POST_TYPE trig_type);
u32 vi_perf_post_tile_cost_sum(u8 pipe, u8 tile_num, bool is_hw);
u32 vi_perf_post_trig_cnt(u8 pipe);
void vi_perf_record_dump(void);

