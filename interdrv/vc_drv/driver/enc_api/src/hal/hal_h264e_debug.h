/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *	 <*@.com>
 *
 */

#ifndef __HAL_H264E_DEBUG_H__
#define __HAL_H264E_DEBUG_H__

#include "vc_log.h"

extern unsigned int hal_h264e_debug;


#define HAL_H264E_DBG_SIMPLE            (0x00000001)
#define HAL_H264E_DBG_FUNCTION          (0x00000002)
#define HAL_H264E_DBG_FLOW              (0x00000004)


#define hal_h264e_dbg(flag, fmt, ...)   _vc_dbg(hal_h264e_debug, flag, fmt, ## __VA_ARGS__)
#define hal_h264e_dbg_f(flag, fmt, ...) _vc_dbg_f(hal_h264e_debug, flag, fmt, ## __VA_ARGS__)

#define hal_h264e_dbg_func(fmt, ...)    hal_h264e_dbg_f(HAL_H264E_DBG_FUNCTION, fmt, ## __VA_ARGS__)


#define hal_h264e_enter()               hal_h264e_dbg_func("enter\n")
#define hal_h264e_leave()               hal_h264e_dbg_func("leave\n")


#endif /* __HAL_H264E_DEBUG_H__ */

