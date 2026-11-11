#ifndef __VPSS_IOCTL_H__
#define __VPSS_IOCTL_H__

#include "osal.h"

osal_ioctl_cmd *vpss_ioctl_get_cmd(void);
int vpss_ioctl_get_cmd_cnt(void);

#endif
