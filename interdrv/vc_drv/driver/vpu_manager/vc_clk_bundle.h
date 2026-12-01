/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Role-based clock bundle for the VC codec devices.
 *
 * A codec device (h264c/coda9, jpeg) touches a small set of clocks that map
 * to three logical roles:
 *
 *   VC_CLK_BUS  - shared interconnect clock (clk_axi_video_codec); declared
 *                 by several nodes, the CCF aggregates the enable count, so
 *                 sharing needs no driver-side refcount.
 *   VC_CLK_CORE - the codec main clock (clk_vc_src0 / clk_vc_src1); src0 is
 *                 shared between coda9 and jpeg on cv190x, private on cv184x.
 *   VC_CLK_APB  - the codec config-bank clock (clk_apb_h264c/clk_apb_jpeg).
 *
 * Which physical clocks fill which role is a property of the chip's clock
 * tree and lives in the platform glue / DT - this code is chip agnostic.
 * Every enable/disable pair is balanced per holder, so PM can force the
 * whole domain off simply by dropping every hold of each bundle.
 *
 * Locking: on/off and the PM gate/restore pair are serialized by a
 * per-bundle osal_mutex.  The same bundle is touched from the job worker
 * thread, the isr thread, userspace ioctl paths and the PM thread; every
 * caller runs in thread context, so a sleeping lock is fine.  It keeps the
 * enable loops and the hold_cnt/pm_gated bookkeeping atomic, so pairs stay
 * balanced (no leaked CCF enable count, no double-disable WARN) and a
 * straggler cannot enable the domain behind PM's back.
 */
#ifndef VC_CLK_BUNDLE_H__
#define VC_CLK_BUNDLE_H__

#include "osal.h"

enum vc_clk_role {
	VC_CLK_BUS = 0,   /* shared interconnect clock */
	VC_CLK_CORE,      /* codec main clock */
	VC_CLK_APB,       /* codec config-bank clock */
	VC_CLK_ROLE_BUTT,
};

/* A clock may appear more than once per role (e.g. jpeg core: src1 +
 * shared src0 + the jpeg core gate itself) */
#define VC_CLK_PER_ROLE_MAX	3

struct vc_clk_bundle {
	osal_clk *clks[VC_CLK_ROLE_BUTT][VC_CLK_PER_ROLE_MAX];
	u8 n[VC_CLK_ROLE_BUTT];
	osal_mutex lock;  /* serializes on/off and the PM gate/restore pair */
	u32 hold_cnt;    /* number of live holders; clocks held while > 0 */
	bool resume_on;  /* PM snapshot: was on when PM gated the domain */
	bool pm_gated;   /* PM owns the domain; runtime on() is rejected */
};

void vc_clk_bundle_init(struct vc_clk_bundle *b);
void vc_clk_bundle_deinit(struct vc_clk_bundle *b);
void vc_clk_bundle_add(struct vc_clk_bundle *b, enum vc_clk_role role,
		       osal_clk *clk);
void vc_clk_bundle_prepare(struct vc_clk_bundle *b);
void vc_clk_bundle_unprepare(struct vc_clk_bundle *b);
int vc_clk_bundle_on(struct vc_clk_bundle *b);
int vc_clk_bundle_off(struct vc_clk_bundle *b);
bool vc_clk_bundle_any(const struct vc_clk_bundle *b);
/* PM force-gate / restore; see vpu_pm_gate_domain() for the protocol. */
void vc_clk_bundle_pm_gate(struct vc_clk_bundle *b);
void vc_clk_bundle_pm_restore(struct vc_clk_bundle *b);

#endif /* VC_CLK_BUNDLE_H__ */
