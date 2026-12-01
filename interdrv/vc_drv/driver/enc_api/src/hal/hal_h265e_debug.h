/* SPDX-License-Identifier: GPL-2.0+ */
/*
 *Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *	 <*@.com>
 *
 */

#ifndef __HAL_H265E_DEBUG_H__
#define __HAL_H265E_DEBUG_H__

#include "vc_log.h"

#define HAL_H265E_DBG_FUNCTION          (0x00000001)
#define HAL_H265E_DBG_FLOW              (0x00000004)

#define hal_h265e_dbg(flag, fmt, ...)   _vc_dbg(hal_h265e_debug, flag, fmt, ## __VA_ARGS__)
#define hal_h265e_dbg_flow(fmt, ...)    hal_h265e_dbg(HAL_H265E_DBG_FLOW, fmt, ## __VA_ARGS__)

#define hal_h265e_enter()               hal_h265e_dbg_flow("(%d) enter\n", __LINE__)
#define hal_h265e_leave()               hal_h265e_dbg_flow("(%d) leave\n", __LINE__)

#define hal_h265e_err(fmt, ...) vc_err_f(fmt, ## __VA_ARGS__)

extern unsigned int hal_h265e_debug;

#endif

