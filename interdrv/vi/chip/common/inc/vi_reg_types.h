#ifndef _VI_REG_TYPES_H_
#define _VI_REG_TYPES_H_

/*
 * vi_reg_types.h - Guarded gateway for register union types (84 union reg_*)
 *
 * vi_tile_ops.h needs the 84 union reg_* types from vi_reg_fields.h (via
 * vi_tun_cfg.h).  The include path differs between kernel and host test builds:
 *
 *   Kernel build:  -I.../uapi/  →  #include "isp/vi_tun_cfg.h" (with prefix)
 *   Host test:     -I. (test dir) →  vi_tile_shim.h (u32 stub + vi_reg_fields.h)
 *
 * This header picks the right path based on build mode, replacing the old
 * vi_ip_comm.h gateway that pulled in chip-specific types unnecessarily.
 */

#if defined(__KERNEL__) || defined(CONFIG_KERNEL_RHINO) || defined(CONFIG_KERNEL_RTT)
#  include "osal.h"            /* u32 etc. */
#  include "isp/vi_tun_cfg.h"  /* 84 union reg_* (kernel -I = uapi/, needs isp/ prefix) */
#else
#  include "vi_tile_shim.h"    /* Host test: u32 stub + vi_reg_fields.h (test -I. hits) */
#endif

#endif /* _VI_REG_TYPES_H_ */
