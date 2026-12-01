// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "vpu_debug.h"
#include "vpu_common.h"
#include "vc_clk_bundle.h"
#include "vpu_manager.h"

static struct vpu_manager g_vpu_manager;
unsigned int vpu_dev_debug;

int vpu_manager_init(struct dev_info *vepu_io, struct dev_info *jpu_io)
{
	int ret = 0, i;
	struct vpu_manager *manager = &g_vpu_manager;
	struct vpu_jobqueue *queue = NULL;
	struct vpu_dev *venc_dev = NULL;
	struct vpu_dev *jpu_dev = NULL;

	//dev_info(dev, "vpu start\n");

	if (!manager)
		return OSAL_EINVAL;

	osal_memset(manager, 0, sizeof(*manager));
	g_manager = manager;

	manager->jobqueue_cnt = VPU_DEVICE_BUTT;

	for (i = 0; i < manager->jobqueue_cnt; i++) {
		queue = vpu_jobqueue_init();
		if (!queue)
			continue;

		manager->job_queues[i] = queue;
	}
	osal_mutex_init(&manager->instance_lock);
	OSAL_INIT_LIST_HEAD(&manager->instance_list);

	if (vepu_io) {
		venc_dev = venc_probe(vepu_io, manager);
		if (!venc_dev) {
			vpu_err("venc_dev create fail\n");
			ret = -1;
		}
	}
	if (jpu_io) {
		jpu_dev = jpu_probe(jpu_io, manager);
		if (!jpu_dev) {
			vpu_err("jpu_dev create fail\n");
			ret = -1;
		}
	}
	return ret;
}

int vpu_manager_remove(void)
{
	struct vpu_jobqueue *queue;
	int i;
	struct vpu_manager *manager = g_manager;

	if (g_manager == NULL) {
		vpu_err("server already remove\n");
		return 0;
	}

	for (i = 0; i < VPU_DEVICE_BUTT; i++)
		vpu_remove_driver(manager, i);

	for (i = 0; i < manager->jobqueue_cnt; i++) {
		queue = manager->job_queues[i];
		if (!queue)
			continue;
		osal_mutex_destroy(&queue->instance_lock);
		osal_mutex_destroy(&queue->pending_lock);
		osal_spin_lock_destroy(&queue->running_lock);
		osal_mutex_destroy(&queue->dev_lock);
		osal_vfree(queue);
	}
	osal_mutex_destroy(&manager->instance_lock);
	g_manager = NULL;
	vpu_err("remove successs\n");
	return 0;
}

int vpu_manager_suspend(void)
{
	struct vpu_manager *manager = g_manager;

	if (g_manager == NULL) {
		vpu_err("server is null\n");
		return 0;
	}
	vpu_dev_suspend(manager);

	return 0;
}

int vpu_manager_suspend_strict(void)
{
	struct vpu_manager *manager = g_manager;

	if (g_manager == NULL) {
		vpu_err("server is null\n");
		return 0;
	}
	return vpu_dev_suspend_strict(manager);
}

int vpu_manager_power_domain_suspend(void)
{
	struct vpu_manager *manager = g_manager;

	if (!manager)
		return 0;
	return vpu_pm_gate_domain(manager);
}

int vpu_manager_power_domain_resume(void)
{
	struct vpu_manager *manager = g_manager;

	if (!manager)
		return 0;
	return vpu_pm_ungate_domain(manager);
}

/*
 * Session-clock entry for the coda9 adapter (coda9_vpu_bridge).
 *
 * coda9 cannot gate per frame (dual-OS small core), so the adapter holds
 * the venc bundle for its whole session.  The bundle shares the bus and
 * src0 clocks with the jpu bundle via the CCF enable count; "available"
 * simply means the venc device exists and has clocks.
 */
int sbm_combo_clk_enable(void)
{
	struct vpu_manager *manager = g_manager;

	if (!manager || !manager->sub_devices[VPU_DEVICE_VEPU])
		return -1;
	return vc_clk_bundle_on(
		&manager->sub_devices[VPU_DEVICE_VEPU]->clk_bundle);
}

int sbm_combo_clk_disable(void)
{
	struct vpu_manager *manager = g_manager;

	if (!manager || !manager->sub_devices[VPU_DEVICE_VEPU])
		return -1;
	return vc_clk_bundle_off(
		&manager->sub_devices[VPU_DEVICE_VEPU]->clk_bundle);
}

bool sbm_combo_clk_available(void)
{
	struct vpu_manager *manager = g_manager;

	return manager && manager->sub_devices[VPU_DEVICE_VEPU] &&
	       vc_clk_bundle_any(&manager->sub_devices[VPU_DEVICE_VEPU]->clk_bundle);
}
