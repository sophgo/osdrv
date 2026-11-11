#include "osal.h"
#include "sys_uapi.h"
#include "comm_sys.h"
#include "sys_common.h"
#include "sys_debug.h"
#include "base_ctx.h"
#include "base_cb.h"
#include "vi_cb.h"
#include "vpss_cb.h"
#include "sys_ctx.h"

static int _sys_call_cb(u32 m_id, u32 cmd_id, void *data)
{
	struct base_exe_m_cb exe_cb;

	exe_cb.callee = m_id;
	exe_cb.caller = E_MODULE_SYS;
	exe_cb.cmd_id = cmd_id;
	exe_cb.data   = (void *)data;

	return base_exe_module_cb(&exe_cb);
}

int sys_ctrl_set_vivpss_mode(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_device *ndev = (struct sys_device *)private_data;

	CHECK_IOCTL_CMD(cmd, vi_vpss_mode_s);

	osal_mutex_lock(&ndev->dev_lock);
	if (osal_copy_from_user(&ndev->vivpss_mode, (const void *)arg, sizeof(vi_vpss_mode_s))) {
		osal_mutex_unlock(&ndev->dev_lock);
		return OSAL_EINVAL;
	}
	osal_mutex_unlock(&ndev->dev_lock);

	if (_sys_call_cb(E_MODULE_VI, VI_CB_SET_VIVPSSMODE, &ndev->vivpss_mode) != 0)
		TRACE_SYS(DBG_ERR, "VI_CB_SET_VIVPSSMODE failed\n");

	if (_sys_call_cb(E_MODULE_VPSS, VPSS_CB_SET_VIVPSSMODE, &ndev->vivpss_mode) != 0)
		TRACE_SYS(DBG_ERR, "VPSS_CB_SET_VIVPSSMODE failed\n");

	return 0;
}

int sys_ctrl_get_vivpss_mode(unsigned int cmd, void *arg, void *private_data)
{
	struct sys_device *ndev = (struct sys_device *)private_data;

	CHECK_IOCTL_CMD(cmd, vi_vpss_mode_s);

	osal_mutex_lock(&ndev->dev_lock);
	if (osal_copy_to_user((void *)arg, &ndev->vivpss_mode, sizeof(vi_vpss_mode_s))) {
		osal_mutex_unlock(&ndev->dev_lock);
		return OSAL_EINVAL;
	}
	osal_mutex_unlock(&ndev->dev_lock);
	return 0;
}

int sys_ctrl_read_chip_id(unsigned int cmd, void *arg, void *private_data)
{
	unsigned int chip_id = 0;

	CHECK_IOCTL_CMD(cmd, unsigned int);
	chip_id = sys_comm_read_chip_id();
	if (osal_copy_to_user((void *)arg, &chip_id, sizeof(unsigned int)))
		return OSAL_EINVAL;
	return 0;
}

int sys_ctrl_read_chip_version(unsigned int cmd, void *arg, void *private_data)
{
	unsigned int chip_version = 0;

	CHECK_IOCTL_CMD(cmd, unsigned int);
	chip_version = sys_comm_read_chip_version();
	if (osal_copy_to_user((void *)arg, &chip_version, sizeof(unsigned int)))
		return OSAL_EINVAL;
	return 0;
}

int sys_ctrl_read_chip_pwr_on_reason(unsigned int cmd, void *arg, void *private_data)
{
	unsigned int reason = 0;

	CHECK_IOCTL_CMD(cmd, unsigned int);
	reason = sys_comm_read_chip_pwr_on_reason();
	if (osal_copy_to_user((void *)arg, &reason, sizeof(unsigned int)))
		return OSAL_EINVAL;
	return 0;
}

static osal_ioctl_cmd sys_cmd_list[] = {
	{ SYS_IOC_SET_VIVPSSMODE, sys_ctrl_set_vivpss_mode },
	{ SYS_IOC_GET_VIVPSSMODE, sys_ctrl_get_vivpss_mode },
	{ SYS_IOC_READ_CHIP_ID, sys_ctrl_read_chip_id },
	{ SYS_IOC_READ_CHIP_VERSION, sys_ctrl_read_chip_version },
	{ SYS_IOC_READ_CHIP_PWR_ON_REASON, sys_ctrl_read_chip_pwr_on_reason },
};

osal_ioctl_cmd *sys_ioctl_get_cmd(void)
{
	return sys_cmd_list;
}

int sys_ioctl_get_cmd_cnt(void)
{
	return sizeof(sys_cmd_list) / sizeof(sys_cmd_list[0]);
}
