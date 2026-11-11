#ifndef _LDC_IOCTL_H_
#define _LDC_IOCTL_H_

#include "osal.h"
#include "ldc_core.h"
#include "ldc_uapi.h"

osal_ioctl_cmd *ldc_ioctl_get_cmd(void);
int ldc_ioctl_get_cmd_cnt(void);

#endif /* _LDC_IOCTL_H_ */
