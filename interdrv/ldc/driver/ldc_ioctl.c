#include "osal.h"
#include "ldc_debug.h"
#include "ldc_core.h"
#include "ldc_ioctl.h"
#include "ldc_sdk.h"
#include "ldc_uapi.h"
#include "base_ctx.h"
#include "comm_errno.h"
#include "comm_math.h"

static struct ldc_ctx *_get_ctx(void *private_data)
{
	return get_ldc_ctx();
}

static int ldc_ctrl_begin_job(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_handle_data data;
	struct ldc_ctx *ctx = _get_ctx(private_data);
	int ret;

	CHECK_IOCTL_CMD(cmd, struct gdc_handle_data);
	if (osal_copy_from_user(&data, arg, sizeof(data)))
		return OSAL_EINVAL;
	ret = ldc_begin_job(ctx, &data);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &data, sizeof(data)))
		return OSAL_EINVAL;
	return 0;
}

static int ldc_ctrl_end_job(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_handle_data data;
	unsigned long long handle;
	struct ldc_ctx *ctx = _get_ctx(private_data);

	CHECK_IOCTL_CMD(cmd, struct gdc_handle_data);
	if (osal_copy_from_user(&data, arg, sizeof(data)))
		return OSAL_EINVAL;
	handle = data.handle;
	return ldc_end_job(ctx, handle);
}

static int ldc_ctrl_cancel_job(unsigned int cmd, void *arg, void *private_data)
{
	unsigned long long handle;
	struct ldc_ctx *ctx = _get_ctx(private_data);

	CHECK_IOCTL_CMD(cmd, unsigned long long);
	if (osal_copy_from_user(&handle, arg, sizeof(handle)))
		return OSAL_EINVAL;
	return ldc_cancel_job(ctx, handle);
}

static int ldc_ctrl_add_rotation_task(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_task_attr attr;
	struct ldc_ctx *ctx = _get_ctx(private_data);

	CHECK_IOCTL_CMD(cmd, struct gdc_task_attr);
	if (osal_copy_from_user(&attr, arg, sizeof(attr)))
		return OSAL_EINVAL;
	return ldc_add_rotation_task(ctx, &attr);
}

static int ldc_ctrl_add_ldc_task(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_task_attr attr;
	struct ldc_ctx *ctx = _get_ctx(private_data);

	CHECK_IOCTL_CMD(cmd, struct gdc_task_attr);
	if (osal_copy_from_user(&attr, arg, sizeof(attr)))
		return OSAL_EINVAL;
	return ldc_add_ldc_task(ctx, &attr);
}

static int ldc_ctrl_set_job_identity(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_identity_attr identity;
	struct ldc_ctx *ctx = _get_ctx(private_data);

	CHECK_IOCTL_CMD(cmd, struct gdc_identity_attr);
	if (osal_copy_from_user(&identity, arg, sizeof(identity)))
		return OSAL_EINVAL;
	return ldc_set_identity(ctx, &identity);
}

static int ldc_ctrl_get_work_job(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_handle_data data;
	struct ldc_ctx *ctx = _get_ctx(private_data);
	int ret;

	CHECK_IOCTL_CMD(cmd, struct gdc_handle_data);
	ret = ldc_get_work_job(ctx, &data);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &data, sizeof(data)))
		return OSAL_EINVAL;
	return 0;
}

static int ldc_ctrl_get_chn_frm(unsigned int cmd, void *arg, void *private_data)
{
	struct gdc_chn_frm_cfg cfg;
	struct ldc_ctx *ctx = _get_ctx(private_data);
	int ret;

	CHECK_IOCTL_CMD(cmd, struct gdc_chn_frm_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = ldc_get_chn_frame(ctx, &cfg.identity, &cfg.video_frame, cfg.milli_sec);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int ldc_ctrl_init(unsigned int cmd, void *arg, void *private_data)
{
	/* SW init already done in ldc_probe, this ioctl is a no-op */
	return 0;
}

static int ldc_ctrl_deinit(unsigned int cmd, void *arg, void *private_data)
{
	/* SW deinit done in ldc_remove, this ioctl is a no-op */
	return 0;
}

static int ldc_ctrl_suspend(unsigned int cmd, void *arg, void *private_data)
{
	return ldc_suspend();
}

static int ldc_ctrl_resume(unsigned int cmd, void *arg, void *private_data)
{
	return ldc_resume();
}

static int ldc_ctrl_attach_vb_pool(unsigned int cmd, void *arg, void *private_data)
{
	struct ldc_vb_pool_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct ldc_vb_pool_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return ldc_attach_vb_pool(&cfg);
}

static int ldc_ctrl_detach_vb_pool(unsigned int cmd, void *arg, void *private_data)
{
	struct ldc_vb_pool_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct ldc_vb_pool_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return ldc_detach_vb_pool(&cfg);
}

static int ldc_ctrl_get_internal_chn_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct ldc_internal_chn_attr attr;
	struct ldc_ctx *ctx = _get_ctx(private_data);
	int ret;

	CHECK_IOCTL_CMD(cmd, struct ldc_internal_chn_attr);
	if (osal_copy_from_user(&attr, arg, sizeof(attr)))
		return OSAL_EINVAL;
	ret = ldc_get_internal_chn_attr(ctx, &attr);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &attr, sizeof(attr)))
		return OSAL_EINVAL;
	return 0;
}

static int ldc_ctrl_set_internal_chn_ldc_cfg(unsigned int cmd, void *arg, void *private_data)
{
	struct ldc_internal_chn_ldc_cfg cfg;
	struct ldc_ctx *ctx = _get_ctx(private_data);

	CHECK_IOCTL_CMD(cmd, struct ldc_internal_chn_ldc_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return ldc_set_internal_chn_ldc_cfg(ctx, &cfg);
}

static osal_ioctl_cmd ldc_cmd_list[] = {
	{ LDC_BEGIN_JOB, ldc_ctrl_begin_job },
	{ LDC_END_JOB, ldc_ctrl_end_job },
	{ LDC_CANCEL_JOB, ldc_ctrl_cancel_job },
	{ LDC_ADD_ROT_TASK, ldc_ctrl_add_rotation_task },
	{ LDC_ADD_LDC_TASK, ldc_ctrl_add_ldc_task },
	{ LDC_INIT, ldc_ctrl_init },
	{ LDC_DEINIT, ldc_ctrl_deinit },
	{ LDC_SET_JOB_IDENTITY, ldc_ctrl_set_job_identity },
	{ LDC_GET_WORK_JOB, ldc_ctrl_get_work_job },
	{ LDC_GET_CHN_FRM, ldc_ctrl_get_chn_frm },
	{ LDC_ATTACH_VB_POOL, ldc_ctrl_attach_vb_pool },
	{ LDC_DETACH_VB_POOL, ldc_ctrl_detach_vb_pool },
	{ LDC_SUSPEND, ldc_ctrl_suspend },
	{ LDC_RESUME, ldc_ctrl_resume },
	{ LDC_GET_INTER_CHN_ATTR, ldc_ctrl_get_internal_chn_attr },
	{ CVI_LDC_SET_CHN_LDC_CFG, ldc_ctrl_set_internal_chn_ldc_cfg },
};

osal_ioctl_cmd *ldc_ioctl_get_cmd(void)
{
	return ldc_cmd_list;
}

int ldc_ioctl_get_cmd_cnt(void)
{
	return ARRAY_SIZE(ldc_cmd_list);
}
