/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __RC_DEBUG_H__
#define __RC_DEBUG_H__

#include "vc_log.h"

#define RC_DBG_FUNCTION             (0x00000001)
#define RC_DBG_API_IMPL             (0x00000002)
#define RC_DBG_RC                   (0x00000004)
#define RC_DBG_QP                   (0x00000008)
#define RC_DBG_CFG                  (0x00000010)
#define RC_DBG_DROP                 (0x00000020)
#define RC_DBG_RECORD               (0x00000040)
#define RC_DBG_AVBR                 (0x00000080)
#define RC_DBG_KERNEL               (0x00000100)

#define rc_dbg(flag, fmt, ...)      _vc_dbg(rc_debug, flag, fmt, ## __VA_ARGS__)
#define rc_dbg_f(flag, fmt, ...)    _vc_dbg_f(rc_debug, flag, fmt, ## __VA_ARGS__)

#define rc_dbg_func(fmt, ...)       rc_dbg_f(RC_DBG_FUNCTION, fmt, ## __VA_ARGS__)
#define rc_dbg_impl(fmt, ...)       rc_dbg_f(RC_DBG_API_IMPL, fmt, ## __VA_ARGS__)

#define rc_dbg_cfg(fmt, ...)        rc_dbg(RC_DBG_CFG, fmt, ## __VA_ARGS__)
#define rc_dbg_drop(fmt, ...)       rc_dbg(RC_DBG_DROP, fmt, ## __VA_ARGS__)
#define rc_dbg_reenc(fmt, ...)      rc_dbg(RC_DBG_RECORD, fmt, ## __VA_ARGS__)
#define rc_dbg_avbr(fmt, ...)       rc_dbg(RC_DBG_AVBR, fmt, ## __VA_ARGS__)
#define rc_dbg_kernel(fmt, ...)     rc_dbg(RC_DBG_KERNEL, fmt, ## __VA_ARGS__)
extern unsigned int rc_debug;
#endif /*__RC_DEBUG_H__*/
