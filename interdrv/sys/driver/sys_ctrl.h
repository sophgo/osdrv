#ifndef __SYS_CTRL_H__
#define __SYS_CTRL_H__

#include "osal.h"

osal_ioctl_cmd *sys_ioctl_get_cmd(void);
int sys_ioctl_get_cmd_cnt(void);

#endif