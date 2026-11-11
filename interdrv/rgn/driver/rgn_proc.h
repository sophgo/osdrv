#ifndef _RGN_PROC_H_
#define _RGN_PROC_H_

#include "osal.h"
#include "base_common.h"
#include "comm_video.h"
#include "comm_region.h"
#include "rgn_ctx.h"

#define GDC_PROC_JOB_INFO_NUM      (500)
#define RGN_PROC_INFO_OFFSET       (0)

int rgn_proc_create(void);
int rgn_proc_remove(void);

#endif // _RGN_PROC_H_
