#ifndef __VI_CTX_H__
#define __VI_CTX_H__

#ifdef __cplusplus
	extern "C" {
#endif

#include "defines.h"
#include "comm_vi.h"
#include "comm_sys.h"
#include "module/osal_mutex.h"
#include "module/osal_atomic.h"

#define VI_SHARE_MEM_SIZE           (0x2000)

/*
 * vi_chn_ctx — per-channel state within a pipe.
 *
 * Groups all channel attributes, output status, geometry (crop, LDC,
 * rotation) and buffer-allocation bookkeeping for one VI output channel.
 */
struct vi_chn_ctx {
	__u8                 enable;
	vi_chn_attr_s        attr;
	vi_chn_status_s      status;
	vi_crop_info_s       crop;
	rotation_e           rotation;
	vi_ldc_attr_s        ldc_attr;
	vi_early_interrupt_s early_int;
	__u32                blk_size;
};

/*
 * vi_pipe_ctx — per-pipe configuration and channel sub-objects.
 *
 * Owns the per-pipe mutex, creation/active state, frame-source selection,
 * pipe geometry / dump attributes, and the full array of channel slots.
 * Replacing the previous flat [VI_MAX_PIPE_NUM][VI_MAX_CHN_NUM] arrays so
 * that all pipe-level and channel-level state travels together as one unit.
 */
struct vi_pipe_ctx {
	osal_mutex             lock;
	__u8                   is_created;
	__u8                   bypass_frm;
	vi_pipe_frame_source_e source;
	vi_pipe_attr_s         attr;
	crop_info_s            crop;
	vi_dump_attr_s         dump_attr;
	struct vi_chn_ctx      chn[VI_MAX_CHN_NUM];
};

/*
 * vi_dev_ctx — per-device configuration.
 *
 * Consolidates the device mutex, enable flag, and all device-level
 * attribute structs (geometry, extended options, timing, pipe binding).
 */
struct vi_dev_ctx {
	__u8                  enable;
	osal_mutex            lock;
	vi_dev_attr_s         attr;
	vi_dev_attr_ex_s      attr_ex;
	vi_dev_timing_attr_s  timing_attr;
	vi_dev_bind_pipe_s    bind_pipe;
};

/*
 * vi_global_ctx — system-wide VI state.
 *
 * Tracks the total number of active devices, the VI-VPSS pipe-mode
 * selection, and the module behavioural parameters.
 */
struct vi_global_ctx {
	osal_atomic     total_dev_num;
	vi_vpss_mode_s  mode;
	vi_mode_param_s mod_param;
};

/*
 * vi_ctx — shared-memory context between the kernel VI driver and the
 * SDK / user layer.
 *
 * Hierarchy:
 *   global           system-wide mode, module params, device count
 *   dev[MAX_DEV]     one vi_dev_ctx per physical VI input device
 *   pipe[MAX_PIPE]   one vi_pipe_ctx per ISP output pipe;
 *                      each contains chn[MAX_CHN] channel slots
 *   chn_bind[][]     cross-pipe extended-channel bindings
 *   ext_chn_attr[]   attributes for extended (scaled) output channels
 *   vi_raw_blk[]     VB handles used for raw-dump frame capture
 */
struct vi_ctx {
	struct vi_global_ctx  global;
	struct vi_dev_ctx     dev[VI_MAX_DEV_NUM];
	struct vi_pipe_ctx    pipe[VI_MAX_PIPE_NUM];
	/* Cross-pipe extended channel bindings */
	__s32             chn_bind[VI_MAX_CHN_NUM][VI_MAX_EXTCHN_BIND_PER_CHN];
	vi_ext_chn_attr_s ext_chn_attr[VI_MAX_EXT_CHN_NUM];
	__u64             vi_raw_blk[2];
};

#ifdef __cplusplus
}
#endif

#endif /* __VI_CTX_H__ */
