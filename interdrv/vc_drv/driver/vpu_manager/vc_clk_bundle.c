// SPDX-License-Identifier: GPL-2.0+
/*
 * Role-based clock bundle implementation.  See vc_clk_bundle.h for the
 * role model and locking contract.  Chip-specific glue (vepu.c / jpu.c /
 * platform code) decides which physical clock fills which role; this file
 * only manages the prepare/enable lifetime per bundle.
 */
#include "vc_clk_bundle.h"
#include "vpu_debug.h"

void vc_clk_bundle_init(struct vc_clk_bundle *b)
{
	int role;

	for (role = 0; role < VC_CLK_ROLE_BUTT; role++)
		b->n[role] = 0;
	osal_mutex_init(&b->lock);
	b->hold_cnt = 0;
	b->resume_on = false;
	b->pm_gated = false;
}

void vc_clk_bundle_deinit(struct vc_clk_bundle *b)
{
	osal_mutex_destroy(&b->lock);
}

void vc_clk_bundle_add(struct vc_clk_bundle *b, enum vc_clk_role role,
		       osal_clk *clk)
{
	if (!clk || role < 0 || role >= VC_CLK_ROLE_BUTT)
		return;
	if (b->n[role] >= VC_CLK_PER_ROLE_MAX) {
		vpu_err("clk bundle role %d full\n", role);
		return;
	}
	b->clks[role][b->n[role]++] = clk;
}

/* Probe time (may sleep): prepare every clock once for the bundle life. */
void vc_clk_bundle_prepare(struct vc_clk_bundle *b)
{
	int role, i;

	for (role = 0; role < VC_CLK_ROLE_BUTT; role++)
		for (i = 0; i < b->n[role]; i++)
			osal_clk_prepare(b->clks[role][i]);
}

void vc_clk_bundle_unprepare(struct vc_clk_bundle *b)
{
	int role, i;

	for (role = 0; role < VC_CLK_ROLE_BUTT; role++)
		for (i = 0; i < b->n[role]; i++)
			osal_clk_unprepare(b->clks[role][i]);
}

/*
 * Enable every clock in the bundle, refcounted.  Holders nest freely: the
 * SBM worker holds the venc bundle for its whole thread lifetime while the
 * coda9 sample and the VDI clock-gate path enable/disable per operation -
 * the bundle must stay on until the LAST holder drops it (a boolean hold
 * would let the first per-frame disable kill the session's clocks under
 * the worker's feet).  Shared clocks (bus, shared src0) are declared by
 * every node that uses them, so the CCF enable count keeps the hardware
 * on while any bundle holds it - the driver adds no per-clock refcount of
 * its own.  Every on/off pair is strictly balanced per holder.
 */
int vc_clk_bundle_on(struct vc_clk_bundle *b)
{
	int role, i;

	osal_mutex_lock(&b->lock);
	if (b->pm_gated) {
		vpu_err("clk bundle on rejected: PM domain gated\n");
		osal_mutex_unlock(&b->lock);
		return -1;
	}
	if (b->hold_cnt == 0)
		for (role = 0; role < VC_CLK_ROLE_BUTT; role++)
			for (i = 0; i < b->n[role]; i++)
				osal_clk_enable(b->clks[role][i]);
	b->hold_cnt++;
	osal_mutex_unlock(&b->lock);
	return 0;
}

int vc_clk_bundle_off(struct vc_clk_bundle *b)
{
	int role, i;

	osal_mutex_lock(&b->lock);
	if (b->hold_cnt == 0) {
		/* Unbalanced off: keep it visible, it means a caller leaked
		 * an enable somewhere. */
		vpu_err("clk bundle off with no holders\n");
		osal_mutex_unlock(&b->lock);
		return 0;
	}
	if (--b->hold_cnt == 0)
		for (role = VC_CLK_ROLE_BUTT - 1; role >= 0; role--)
			for (i = b->n[role] - 1; i >= 0; i--)
				osal_clk_disable(b->clks[role][i]);
	osal_mutex_unlock(&b->lock);
	return 0;
}

bool vc_clk_bundle_any(const struct vc_clk_bundle *b)
{
	int role;

	for (role = 0; role < VC_CLK_ROLE_BUTT; role++)
		if (b->n[role])
			return true;
	return false;
}

/*
 * PM force-gate (called from vpu_pm_gate_domain after all hardware work
 * drained): snapshot whether this bundle was held, then drop every hold so
 * the CCF count can reach zero.  After this, runtime on() is rejected
 * until vc_clk_bundle_pm_restore() runs.
 */
void vc_clk_bundle_pm_gate(struct vc_clk_bundle *b)
{
	int role, i;

	osal_mutex_lock(&b->lock);
	b->resume_on = b->hold_cnt != 0;
	b->pm_gated = true;
	if (b->hold_cnt) {
		for (role = VC_CLK_ROLE_BUTT - 1; role >= 0; role--)
			for (i = b->n[role] - 1; i >= 0; i--)
				osal_clk_disable(b->clks[role][i]);
		b->hold_cnt = 0;
	}
	vpu_log("pm gate: bundle was_on=%d\n", b->resume_on);
	osal_mutex_unlock(&b->lock);
}

/*
 * PM restore counterpart: lift the gate and re-enable exactly the bundles
 * that were held before the gate (a single hold stands in for every
 * pre-gate holder).  Shared clocks come back as soon as the first bundle
 * re-enables them.
 */
void vc_clk_bundle_pm_restore(struct vc_clk_bundle *b)
{
	int role, i;

	osal_mutex_lock(&b->lock);
	b->pm_gated = false;
	if (b->resume_on) {
		for (role = 0; role < VC_CLK_ROLE_BUTT; role++)
			for (i = 0; i < b->n[role]; i++)
				osal_clk_enable(b->clks[role][i]);
		b->hold_cnt = 1;
	}
	b->resume_on = false;
	vpu_log("pm ungate: bundle restored=%d\n", b->hold_cnt != 0);
	osal_mutex_unlock(&b->lock);
}
