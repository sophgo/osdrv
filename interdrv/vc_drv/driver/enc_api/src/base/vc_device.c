// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#include "vc_device.h"
#include "vpu_manager.h"
#include "vc_mem.h"
#include "vc_log.h"

#define MAX_REQ_NUM 32
struct VcDevImpl {
	int client_type;
	struct vpu_instance *instance;
	int req_cnt;
	struct vpu_request  reqs[MAX_REQ_NUM];
};
enum vc_ret_e vc_device_init(struct vc_device **ctx, enum VPU_CLIENT_TYPE type)
{
	struct VcDevImpl *p = NULL;
	enum vc_ret_e ret = VC_OK;

	p = vc_calloc(struct VcDevImpl, 1);
	if (!p) {
		vc_err("malloc dev impl fail\n");
		return VC_ERR_MALLOC;
	}
	p->instance = vpu_instance_create(type);
	if (!p->instance) {
		ret = VC_NOK;

		vc_free(p);
		vc_err("%s fail\n", __func__);
		return ret;
	}
	*ctx = (struct vc_device *)p;
	return ret;
}

enum vc_ret_e vc_device_deinit(struct vc_device *ctx)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;

	if (p->instance)
		vpu_instance_destroy(p->instance);
	else
		vc_err_f("instance is null\n");
	vc_free(p);
	return VC_OK;
}

void vc_device_register_cb(struct vc_device *ctx, void *func, int chan_id)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;

	if (p->instance)
		vpu_instance_register(p->instance, func, chan_id);
	else
		vc_err_f("instance is null\n");
}

static enum vc_ret_e vc_device_reg_wr(struct vc_device *ctx, struct vpu_dev_reg_cfg_s *cfg)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;
	struct vpu_request *vpu_req = &p->reqs[p->req_cnt];

	if (!p->req_cnt)
		osal_memset(p->reqs, 0, sizeof(p->reqs));

	vpu_req->cmd = VPU_CMD_SET_REG_WRITE;
	vpu_req->flags = 0;
	vpu_req->size = cfg->size;
	vpu_req->offset = cfg->offset;
	vpu_req->data = cfg->reg;
	vpu_req->class_type = cfg->class_type;
	p->req_cnt++;

	return VC_OK;
}

enum vc_ret_e vc_add_reg_wr_cfg(struct vc_device *ctx, struct vpu_dev_reg_cfg_s *cfg,
			 unsigned int type, void *data, unsigned int offset, unsigned int size)
{
	cfg->class_type = type;
	cfg->reg = data;
	cfg->offset = offset;
	cfg->size = size;
	return vc_device_reg_wr(ctx, cfg);
}

static enum vc_ret_e vc_device_reg_rd(struct vc_device *ctx, struct vpu_dev_reg_cfg_s *cfg)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;
	struct vpu_request *vpu_req = &p->reqs[p->req_cnt];

	if (!p->req_cnt)
		osal_memset(p->reqs, 0, sizeof(p->reqs));

	vpu_req->cmd = VPU_CMD_SET_REG_READ;
	vpu_req->flags = 0;
	vpu_req->size = cfg->size;
	vpu_req->offset = cfg->offset;
	vpu_req->class_type = cfg->class_type;
	vpu_req->data = cfg->reg;
	p->req_cnt++;

	return VC_OK;
}

enum vc_ret_e vc_add_reg_rd_cfg(struct vc_device *ctx, struct vpu_dev_reg_cfg_s *cfg,
		unsigned int type, void *data, unsigned int offset, unsigned int size)
{
	cfg->class_type = type;
	cfg->reg = data;
	cfg->offset = offset;
	cfg->size = size;
	return vc_device_reg_rd(ctx, cfg);
}

enum vc_ret_e vc_device_send_req(struct vc_device *ctx)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;
	enum vc_ret_e ret = VC_OK;

	if (p->req_cnt <= 0 || p->req_cnt > MAX_REQ_NUM) {
		vc_err("ctx %p invalid request count %d\n", ctx, p->req_cnt);
		return VC_ERR_VALUE;
	}

	/* setup flag for multi message request */
	if (p->req_cnt > 1) {
		int i;

		for (i = 0; i < p->req_cnt; i++)
			p->reqs[i].flags |= VPU_FLAGS_MULTI_MSG;
	}
	p->reqs[p->req_cnt - 1].flags |= VPU_FLAGS_LAST_MSG;

	if (p->instance)
		ret = vpu_instance_send_req(p->instance, &p->reqs[0]);
	else
		vc_err("instance is null\n");

	p->req_cnt = 0;
	return ret;
}

enum vc_ret_e vc_device_poll(struct vc_device *ctx)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;
	struct vpu_request dev_req;
	enum vc_ret_e ret = 0;

	osal_memset(&dev_req, 0, sizeof(dev_req));
	dev_req.cmd = VPU_CMD_POLL_HW_FINISH;
	dev_req.flags |= VPU_FLAGS_LAST_MSG;
	if (p->instance)
		ret = vpu_instance_send_req(p->instance, &dev_req);
	else
		vc_err("instance is null\n");
	return ret;
}

u64 vc_device_get_share_buf(struct vc_device *ctx)
{
	struct VcDevImpl *p = (struct VcDevImpl *) ctx;

	if (p->instance)
		return vpu_instance_get_share_buf(p->instance);

	vc_err_f("instance is null\n");
	return 0;
}
