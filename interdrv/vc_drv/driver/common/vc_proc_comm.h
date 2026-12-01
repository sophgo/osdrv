/* SPDX-License-Identifier: GPL-2.0+ */
/* COPYRIGHT (C) 2020   * INC. ALL RIGHTS RESERVED
 *
 * author:
 *
 *
 */

#ifndef __VC_PROC_COMM_H__
#define __VC_PROC_COMM_H__
#include "osal.h"

int venc_proc_show(void *m, void *v);
int codecinst_proc_show(void *m, void *v);
int h264e_proc_show(void *m, void *v);
int jpege_proc_show(void *m, void *v);
int rc_proc_show(void *m, void *v);
#ifdef ENABLE_DEC
int vdec_proc_show(void *m, void *v);
#endif

#endif /*  __VC_PROC_COMM_H__ */

