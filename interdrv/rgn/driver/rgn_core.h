#ifndef __RGN_CORE_H__
#define __RGN_CORE_H__

#include "osal.h"
#include "base_cb.h"
#include "rgn_debug.h"
#include "rgn_uapi.h"

struct rgn_dev {
	osal_dev		*dev;
	osal_spinlock		lock;
	osal_spinlock		rdy_lock;
	osal_mutex		mutex;
	bool			bind_fb;
};

long _rgn_s_ctrl(struct rgn_dev *rdev, struct rgn_ext_control *p);
long _rgn_g_ctrl(struct rgn_dev *rdev, struct rgn_ext_control *p);
int rgn_cb(void *dev, cb_modules_id caller, unsigned int cmd, void *arg);
int _rgn_sw_init(struct rgn_dev *rdev);
int _rgn_release_op(struct rgn_dev *rdev);
int _rgn_release_all_region(void);

#endif /* __RGN_CORE_H__ */
