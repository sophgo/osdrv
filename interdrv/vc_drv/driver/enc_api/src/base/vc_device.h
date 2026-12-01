/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __VC_DEVICE_H__
#define __VC_DEVICE_H__

#include "osal_types.h"
#include "vc_err.h"
#include "vpu_manager.h"

struct vc_device;

/* write */
struct vpu_dev_reg_cfg_s {
	void *reg;
	unsigned int size;
	unsigned int offset;
	unsigned int class_type;
};

enum vc_ret_e vc_device_init(struct vc_device **ctx, enum VPU_CLIENT_TYPE type);
enum vc_ret_e vc_device_deinit(struct vc_device *ctx);
enum vc_ret_e vc_device_poll(struct vc_device *ctx);
enum vc_ret_e vc_device_send_req(struct vc_device *ctx);
enum vc_ret_e vc_add_reg_wr_cfg(struct vc_device *ctx, struct vpu_dev_reg_cfg_s *cfg,
	unsigned int type, void *data, unsigned int offset, unsigned int size);
enum vc_ret_e vc_add_reg_rd_cfg(struct vc_device *ctx, struct vpu_dev_reg_cfg_s *cfg,
	unsigned int type, void *data, unsigned int offset, unsigned int size);
u64 vc_device_get_share_buf(struct vc_device *ctx);
void vc_device_register_cb(struct vc_device *ctx, void *func, int chan_id);

#endif /*__VC_DEVIC_H__*/
