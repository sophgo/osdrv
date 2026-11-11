#ifndef __VI_DEBUG_H__
#define __VI_DEBUG_H__

#include "osal.h"

#define VI_DEBUG_MODE_NONE		0u
#define VI_DEBUG_MODE_AE_STATS		300u
#define VI_DEBUG_MODE_MOTION_STATS	301u
#define VI_DEBUG_MODE_DMA_SETTINGS	302u
#define VI_DEBUG_MODE_ALL		303u

struct vi_dev;

#ifdef CONFIG_CVI_VI_DEBUG

bool vi_debug_build_enabled(void);
void vi_debug_set_dump_mode(u32 mode);
void vi_debug_frame_done(struct vi_dev *vdev, u8 pipe);
void vi_debug_show(struct vi_dev *vdev);

#else

static inline bool vi_debug_build_enabled(void)
{
	return false;
}

static inline void vi_debug_set_dump_mode(u32 mode)
{
	(void)mode;
}

static inline void vi_debug_frame_done(struct vi_dev *vdev, u8 pipe)
{
	(void)vdev;
	(void)pipe;
}

static inline void vi_debug_show(struct vi_dev *vdev)
{
	(void)vdev;
}

#endif /* CONFIG_CVI_VI_DEBUG */

#endif /* __VI_DEBUG_H__ */
