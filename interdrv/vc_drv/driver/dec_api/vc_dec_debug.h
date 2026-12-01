/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __VC_DEC_DEBUG_H__
#define __VC_DEC_DEBUG_H__

#include "vc_log.h"
extern unsigned int vc_dec_debug;

#define VC_DEC_DBG_FUNCTION            (0x00000001)
#define VC_DEC_DBG_CFG                 (0x00000002)
#define VC_DEC_DBG_STATUS              (0x00000010)
#define VC_DEC_DBG_DETAIL              (0x00000020)
#define VC_DEC_DBG_RESET               (0x00000040)
#define VC_DEC_DBG_NOTIFY              (0x00000080)
#define VC_DEC_DBG_REENC               (0x00000100)
#define VC_DEC_DBG_FRM_STATUS          (0x00000200)


#define vc_dec_dbg_f(flag, fmt, ...)   _vc_dbg_f(vc_dec_debug, flag, fmt, ## __VA_ARGS__)


#define dec_dbg_func(fmt, ...)          vc_dec_dbg_f(VC_DEC_DBG_FUNCTION, fmt, ## __VA_ARGS__)
#define dec_dbg_cfg(fmt, ...)          	vc_dec_dbg_f(VC_DEC_DBG_CFG, fmt, ## __VA_ARGS__)
#define dec_dbg_status(fmt, ...)        vc_dec_dbg_f(VC_DEC_DBG_STATUS, fmt, ## __VA_ARGS__)
#define dec_dbg_detail(fmt, ...)        vc_dec_dbg_f(VC_DEC_DBG_DETAIL, fmt, ## __VA_ARGS__)
#define dec_dbg_notify(fmt, ...)        vc_dec_dbg_f(VC_DEC_DBG_NOTIFY, fmt, ## __VA_ARGS__)
#define dec_dbg_reenc(fmt, ...)         vc_dec_dbg_f(VC_DEC_DBG_REENC, fmt, ## __VA_ARGS__)
#define dec_dbg_frm_status(fmt, ...)    vc_dec_dbg_f(VC_DEC_DBG_FRM_STATUS, fmt, ## __VA_ARGS__)



#endif /* __VC_DEC_DEBUG_H__ */

