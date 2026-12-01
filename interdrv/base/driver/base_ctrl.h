#ifndef __BASE_CTRL_H__
#define __BASE_CTRL_H__

#include "osal.h"

osal_ioctl_cmd *base_ioctl_get_cmd(void);
int base_ioctl_get_cmd_cnt(void);

/* Implemented in base.c (needs struct base_device). */
int base_set_aov_mode(void *private_data, bool is_aov);
bool base_get_aov_mode(void *private_data);

#endif