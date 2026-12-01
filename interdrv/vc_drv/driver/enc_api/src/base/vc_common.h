/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_COMMON_H__
#define __VC_COMMON_H__
#define VC_ABS(x)              ((x) < (0) ? -(x) : (x))

#define VC_MAX(a, b)           ((a) > (b) ? (a) : (b))
#define VC_MAX3(a, b, c)       VC_MAX(VC_MAX(a, b), c)
#define VC_MAX4(a, b, c, d)    VC_MAX((a), VC_MAX3((b), (c), (d)))

#define VC_MIN(a, b)            ((a) > (b) ? (b) : (a))
#define VC_MIN3(a, b, c)         VC_MIN(VC_MIN(a, b), c)
#define VC_MIN4(a, b, c, d)    VC_MIN((a), VC_MIN3((b), (c), (d)))

#define VC_DIV(a, b)           ((b) ? (a) / (b) : (a))

#define VC_CLIP3(l, h, v)      ((v) < (l) ? (l) : ((v) > (h) ? (h) : (v)))
#define VC_SIGN(a)             ((a) < (0) ? (-1) : (1))
#define VC_DIV_SIGN(a, b)      (((a) + (VC_SIGN(a) * (b)) / 2) / (b))

#define VC_SWAP(type, a, b)    do { type SWAP_tmp = b; b = a; a = SWAP_tmp; } while (0)
#define VC_ARRAY_SIZE(a)          (sizeof(a) / sizeof((a)[0]))
#define VC_ALIGN(x, a)         (((x)+(a)-1)&~((a)-1))
#define VC_VSWAP(a, b)         { a ^= b; b ^= a; a ^= b; }

#ifndef UNUSE_PARAM
#define UNUSE_PARAM(x) ((void)(x))
#endif
#define ROUND_UP_N_BIT(val, bit)	((((val) + (1 << (bit)) - 1) >> (bit)) << (bit))

#endif /*__VC_COMMON_H__*/
