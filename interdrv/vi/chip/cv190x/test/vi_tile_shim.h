/* vi_tile_shim.h — Host-side shim for tile calc test
 *
 * Provides userspace type definitions and includes the real uapi register
 * union definitions from vi_reg_fields.h.  Keeps only the minimal kernel
 * stubs that have no userspace equivalent.
 *
 * DO NOT redefine register unions here — all union types come from the
 * authoritative uapi header:
 *   osdrv/interdrv/include/chip/cv190x/uapi/isp/vi_reg_fields.h
 */
#ifndef __VI_TILE_SHIM_H__
#define __VI_TILE_SHIM_H__

#include <stdint.h>
#include <stddef.h>

/* ---- userspace type stubs (equivalent to osal_types.h !__KERNEL__) ---- */
typedef unsigned int            u32;
typedef int                     s32;
typedef unsigned short          u16;
typedef unsigned char           u8;
typedef unsigned long long      u64;
typedef long long               s64;

typedef unsigned char           __u8;
typedef unsigned short          __u16;
typedef unsigned int            __u32;
typedef unsigned long long      __u64;

/* ---- suppress defines.h (not needed for register unions) ---- */
#define __U_CVI_DEFINES_H__

/* ---- real register union definitions ---- */
#include "vi_reg_fields.h"

/* ---- kernel-only stubs (not in uapi) ---- */
struct isp_ctx {
	uintptr_t *phys_regs;
};

/* ---- logging stub: vi_tile_calc.c's *_update helpers call vi_pr(VI_DBG,...).
 * No-op for the host test (real vi_pr comes from vi_common.h in kernel). ---- */
enum { VI_DBG = 0 };
#define vi_pr(lvl, fmt, ...)	do { (void)(lvl); } while (0)

#endif /* __VI_TILE_SHIM_H__ */
