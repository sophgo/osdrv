#include "osal.h"
#include "common.h"
#include "comm_vb.h"
#include "vb.h"
#include "base_debug.h"
#include "base_ctrl.h"
#include "base_uapi.h"
#include "bind.h"
#include "base_ctx.h"

int base_vb_ctrl(void *arg)
{
	int ret = 0;
	struct vb_ext_control p;

	if (osal_copy_from_user(&p, arg, sizeof(struct vb_ext_control)))
		return -1;

	switch (p.id) {
	case VB_IOCTL_SET_CONFIG: {
		struct vb_cfg cfg;

		osal_memset(&cfg, 0, sizeof(struct vb_cfg));
		if (osal_copy_from_user(&cfg, p.ptr, sizeof(struct vb_cfg))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_SET_CONFIG copy failed.\n");
			ret = -1;
			break;
		}
		ret = vb_set_config(&cfg);
		break;
	}

	case VB_IOCTL_GET_CONFIG: {
		struct vb_cfg cfg;

		ret = vb_get_config(&cfg);
		osal_copy_to_user(p.ptr, &cfg, sizeof(struct vb_cfg));
		break;
	}

	case VB_IOCTL_INIT:
		ret = vb_init();
		break;

	case VB_IOCTL_EXIT:
		ret = vb_exit();
		break;

	case VB_IOCTL_CREATE_POOL: {
		struct vb_pool_cfg cfg;

		osal_memset(&cfg, 0, sizeof(struct vb_pool_cfg));
		if (osal_copy_from_user(&cfg, p.ptr, sizeof(struct vb_pool_cfg))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_CREATE_POOL copy failed.\n");
			ret = -1;
			break;
		}

		ret = vb_create_pool(&cfg);
		if (ret == 0)
			osal_copy_to_user(p.ptr, &cfg, sizeof(struct vb_pool_cfg));
		break;
	}

	case VB_IOCTL_CREATE_EX_POOL: {
		struct vb_pool_ex_cfg *cfg;

		cfg = (struct vb_pool_ex_cfg *)osal_kmalloc(sizeof(struct vb_pool_ex_cfg), OSAL_GFP_ATOMIC);
		osal_memset(cfg, 0, sizeof(struct vb_pool_ex_cfg));
		if (osal_copy_from_user(cfg, p.ptr, sizeof(struct vb_pool_ex_cfg))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_CREATE_EX_POOL copy failed.\n");
			ret = -1;
			osal_kfree(cfg);
			break;
		}

		ret = vb_create_ex_pool(cfg);
		if (ret == 0)
			osal_copy_to_user(p.ptr, cfg, sizeof(struct vb_pool_ex_cfg));
		osal_kfree(cfg);
		break;
	}

	case VB_IOCTL_DESTROY_POOL: {
		vb_pool pool_id;

		pool_id = (vb_pool)p.value;
		ret = vb_destroy_pool(pool_id);
		break;
	}

	case VB_IOCTL_GET_BLOCK: {
		struct vb_blk_cfg cfg;
		vb_blk block;

		osal_memset(&cfg, 0, sizeof(struct vb_blk_cfg));
		if (osal_copy_from_user(&cfg, p.ptr, sizeof(struct vb_blk_cfg))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_GET_BLOCK copy failed.\n");
			ret = -1;
			break;
		}

		block = vb_get_block_with_id(cfg.pool_id, cfg.blk_size, ID_USER);
		if (block == VB_INVALID_HANDLE)
			ret = -1;
		else {
			cfg.blk = (uint64_t)block;
			osal_copy_to_user(p.ptr, &cfg, sizeof(struct vb_blk_cfg));
		}
		break;
	}

	case VB_IOCTL_RELEASE_BLOCK: {
		vb_blk blk = (vb_blk)p.value64;

		ret = vb_release_block(blk);
		break;
	}

	case VB_IOCTL_PHYS_TO_HANDLE: {
		struct vb_blk_info blk_info;
		vb_blk block;

		osal_memset(&blk_info, 0, sizeof(struct vb_blk_info));
		if (osal_copy_from_user(&blk_info, p.ptr, sizeof(struct vb_blk_info))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_PHYS_TO_HANDLE copy failed.\n");
			ret = -1;
			break;
		}

		block = vb_phys_addr2handle(blk_info.phy_addr);
		if (block == VB_INVALID_HANDLE)
			ret = -1;
		else {
			blk_info.blk = (uint64_t)block;
			osal_copy_to_user(p.ptr, &blk_info, sizeof(struct vb_blk_info));
		}
		break;
	}

	case VB_IOCTL_GET_BLK_INFO: {
		struct vb_blk_info blk_info;

		osal_memset(&blk_info, 0, sizeof(struct vb_blk_info));
		if (osal_copy_from_user(&blk_info, p.ptr, sizeof(struct vb_blk_info))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_GET_BLK_INFO copy failed.\n");
			ret = -1;
			break;
		}

		ret = vb_get_blk_info(&blk_info);
		if (ret == 0)
			osal_copy_to_user(p.ptr, &blk_info, sizeof(struct vb_blk_info));
		break;
	}

	case VB_IOCTL_GET_POOL_CFG: {
		struct vb_pool_cfg pool_cfg;

		osal_memset(&pool_cfg, 0, sizeof(struct vb_pool_cfg));
		if (osal_copy_from_user(&pool_cfg, p.ptr, sizeof(struct vb_pool_cfg))) {
			TRACE_BASE(DBG_ERR, "VB_IOCTL_GET_POOL_CFG copy failed.\n");
			ret = -1;
			break;
		}

		ret = vb_get_pool_cfg(&pool_cfg);
		if (ret == 0)
			osal_copy_to_user(p.ptr, &pool_cfg, sizeof(struct vb_pool_cfg));
		break;
	}

	case VB_IOCTL_GET_POOL_MAX_CNT: {
		p.value = vb_get_pool_max_cnt();
		break;
	}

	case VB_IOCTL_PRINT_POOL: {
		vb_pool pool_id;

		pool_id = (vb_pool)p.value;
		ret = vb_print_pool(pool_id);
		break;
	}

	default:
		break;
	}

	osal_copy_to_user(arg, &p, sizeof(struct vb_ext_control));
	return ret;
}

int base_ctrl_vb(unsigned int cmd, void *arg, void *private_data)
{
	CHECK_IOCTL_CMD(cmd, struct vb_ext_control);

	return base_vb_ctrl(arg);
}

int base_ctrl_set_bind_cfg(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_bind_cfg bind_cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct sys_bind_cfg);
	if (osal_copy_from_user(&bind_cfg, (const void *)arg, sizeof(struct sys_bind_cfg)))
		return -1;

	if (bind_cfg.is_bind)
		ret = mmf_bind(&bind_cfg.mmf_chn_src, &bind_cfg.mmf_chn_dst);
	else
		ret = unbind(&bind_cfg.mmf_chn_src, &bind_cfg.mmf_chn_dst);

	return ret;
}

int base_ctrl_get_bind_cfg(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_bind_cfg bind_cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct sys_bind_cfg);
	if (osal_copy_from_user(&bind_cfg, (const void *)arg, sizeof(struct sys_bind_cfg)))
		return -1;

	if (bind_cfg.get_by_src)
		ret = bind_get_dst(&bind_cfg.mmf_chn_src, &bind_cfg.bind_dst);
	else
		ret = bind_get_src(&bind_cfg.mmf_chn_dst, &bind_cfg.mmf_chn_src);

	if (ret) {
		TRACE_BASE(DBG_ERR, "BASE_GET_BINDCFG failed\n");
		return ret;
	}

	if (osal_copy_to_user((void *)arg, &bind_cfg, sizeof(struct sys_bind_cfg)))
		return -1;
	return 0;
}

int base_ctrl_ion_alloc(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_ion_data stIonDate;
	void *addr_v = NULL;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct sys_ion_data);
	if (osal_copy_from_user(&stIonDate, (const void *)arg, sizeof(struct sys_ion_data)))
		return OSAL_EINVAL;

	ret = osal_ion_alloc((unsigned long *)&stIonDate.addr_p, &addr_v, stIonDate.name,
			stIonDate.size, stIonDate.cached);
	if (ret) {
		TRACE_BASE(DBG_ERR, "osal_ion_alloc fail\n");
		return ret;
	}

	if (osal_copy_to_user((void *)arg, &stIonDate, sizeof(struct sys_ion_data)))
		return OSAL_EINVAL;

	return 0;
}

int base_ctrl_ion_free(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_ion_data stIonDate;
	int len;

	CHECK_IOCTL_CMD(cmd, struct sys_ion_data);
	if (osal_copy_from_user(&stIonDate, (const void *)arg, sizeof(struct sys_ion_data)))
		return OSAL_EINVAL;

	len = osal_ion_free(stIonDate.addr_p);
	if (len < 0) {
		TRACE_BASE(DBG_ERR, "osal_ion_free fail\n");
		return OSAL_EINVAL;
	}
	stIonDate.size = len;

	if (osal_copy_to_user((void *)arg, &stIonDate, sizeof(struct sys_ion_data)))
		return OSAL_EINVAL;
	return 0;
}

int base_ctrl_cache_invld(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_cache_op stCacheOp;

	CHECK_IOCTL_CMD(cmd, struct sys_cache_op);
	if (osal_copy_from_user(&stCacheOp, (const void *)arg, sizeof(struct sys_cache_op)))
		return OSAL_EINVAL;

	return osal_ion_cache_invalidate(stCacheOp.addr_p, stCacheOp.addr_v, stCacheOp.size);
}

int base_ctrl_cache_flush(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_cache_op stCacheOp;

	CHECK_IOCTL_CMD(cmd, struct sys_cache_op);
	if (osal_copy_from_user(&stCacheOp, (const void *)arg, sizeof(struct sys_cache_op)))
		return OSAL_EINVAL;

	return osal_ion_cache_flush(stCacheOp.addr_p, stCacheOp.addr_v, stCacheOp.size);
}

int base_ctrl_set_aov_mode(unsigned int cmd, void *arg, void *private_data)
{
	bool is_aov;

	CHECK_IOCTL_CMD(cmd, bool);
	if (osal_copy_from_user(&is_aov, (const void *)arg, sizeof(is_aov)))
		return -1;

	return base_set_aov_mode(private_data, is_aov);
}

int base_ctrl_get_aov_mode(unsigned int cmd, void *arg, void *private_data)
{
	bool is_aov = base_get_aov_mode(private_data);

	CHECK_IOCTL_CMD(cmd, bool);
	if (osal_copy_to_user((void *)arg, &is_aov, sizeof(is_aov)))
		return -1;

	return 0;
}

osal_ioctl_cmd base_ioctl_cmd[] = {
	{.cmd = BASE_VB_CMD, .handler = base_ctrl_vb},
	{.cmd = BASE_SET_BINDCFG, .handler = base_ctrl_set_bind_cfg},
	{.cmd = BASE_GET_BINDCFG, .handler = base_ctrl_get_bind_cfg},
	{.cmd = BASE_ION_ALLOC, .handler = base_ctrl_ion_alloc},
	{.cmd = BASE_ION_FREE, .handler = base_ctrl_ion_free},
	{.cmd = BASE_CACHE_INVLD, .handler = base_ctrl_cache_invld},
	{.cmd = BASE_CACHE_FLUSH, .handler = base_ctrl_cache_flush},
	{.cmd = BASE_SET_AOV_MODE, .handler = base_ctrl_set_aov_mode},
	{.cmd = BASE_GET_AOV_MODE, .handler = base_ctrl_get_aov_mode},

};

osal_ioctl_cmd *base_ioctl_get_cmd(void)
{
	return base_ioctl_cmd;
}

int base_ioctl_get_cmd_cnt(void)
{
	return sizeof(base_ioctl_cmd) / sizeof(base_ioctl_cmd[0]);
}
