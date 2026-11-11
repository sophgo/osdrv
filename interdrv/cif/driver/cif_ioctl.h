#ifndef _CIF_IOCTL_H_
#define _CIF_IOCTL_H_

#include "osal.h"

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

const osal_ioctl_cmd *cif_ioctl_get_cmd(void);
int cif_ioctl_get_cmd_cnt(void);

#endif
