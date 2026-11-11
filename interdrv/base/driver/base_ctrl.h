#ifndef __BASE_CTRL_H__
#define __BASE_CTRL_H__

#include "osal.h"

osal_ioctl_cmd *base_ioctl_get_cmd(void);
int base_ioctl_get_cmd_cnt(void);

#endif