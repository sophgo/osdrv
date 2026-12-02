#include "osal.h"
#include "base_ctrl.h"
#include "sys_proc.h"
#include "vb_proc.h"
#include "bind.h"
#include "vb.h"
#include "base_debug.h"
#ifdef __linux__
#include <linux/kconfig.h>
#if IS_ENABLED(CONFIG_CVITEK_C906L)
#include <linux/cvitek_c906l.h>
#define BASE_HAS_C906L 1
#endif
#endif
#include "base_cb.h"
#include "vi_cb.h"

#define BASE_DRV_NAME "soph-base-drv"
#define BASE_DEV_NAME "soph-base"
#define BASE_MATCH_DTS "cvitek,base"

#define DEBUG_PROC_DIR "soph"


struct base_device {
    osal_dev *dev;
	bool is_aov_mode;
};


u32 base_log_lv = DBG_WARN;
osal_module_param(base_log_lv, int, 0644);
uint32_t vb_max_pools = 512;
osal_module_param(vb_max_pools, uint, 0644);
uint32_t vb_pool_max_blk = 128;
osal_module_param(vb_pool_max_blk, uint, 0644);


int base_open(void *private_data)
{
    TRACE_BASE(DBG_DEBUG, "base open ok\n");
    return 0;
}

int base_release(void *private_data)
{
    struct base_device *ndev = (struct base_device *)private_data;

	if (ndev->is_aov_mode) {
		/* Application closed the device while in AOV: restore VI and C906L. */
		base_set_aov_mode(ndev, false);
	}
	TRACE_BASE(DBG_DEBUG, "base release ok\n");
    return 0;
}

static osal_fileops base_fops = {
    .open = base_open,
    .release = base_release,
};

int base_set_aov_mode(void *private_data, bool is_aov)
{
#ifndef BASE_HAS_C906L
	(void)private_data;
	(void)is_aov;
	return OSAL_ENODEV;
#else
	struct base_device *ndev = (struct base_device *)private_data;
	struct base_exe_m_cb exe_cb;
	struct vi_cb_aov_mode_cfg vi_cfg;
	int ret;

	if (!ndev)
		return -1;

	if (ndev->is_aov_mode == is_aov)
		return 0;

	/* Tell VI first: entering AOV limits it to one frame per wake-up. */
	vi_cfg.is_aov = is_aov;
	exe_cb.callee = E_MODULE_VI;
	exe_cb.caller = E_MODULE_BASE;
	exe_cb.cmd_id = VI_CB_SET_AOV_MODE;
	exe_cb.data = &vi_cfg;
	if (base_exe_module_cb(&exe_cb))
		TRACE_BASE(DBG_WARN, "VI AOV callback failed\n");

	if (is_aov)
		ret = cvi_c906l_stop();
	else
		ret = cvi_c906l_start();

	if (ret) {
		TRACE_BASE(DBG_ERR, "C906L %s failed: %d\n",
			   is_aov ? "stop" : "start", ret);
		return ret;
	}

	ndev->is_aov_mode = is_aov;
	return 0;
#endif
}

bool base_get_aov_mode(void *private_data)
{
	struct base_device *ndev = (struct base_device *)private_data;

	return ndev ? ndev->is_aov_mode : false;
}

int base_probe(osal_platform_device *pdev)
{
	struct base_device *ndev;
	int ret;

	ndev = osal_kzalloc(sizeof(*ndev), OSAL_GFP_KERNEL);
	if (!ndev)
		return OSAL_ENOMEM;

    ndev->is_aov_mode = false;

    //vb init
	if (vb_create_instance()) {
		TRACE_BASE(DBG_ERR, "vb_create_instance failed\n");
		return OSAL_ENOMEM;
	}
    //bind init
	bind_init();

    //register dev
    ndev->dev = osal_dev_create(BASE_DEV_NAME);
    if (!ndev->dev) {
    	TRACE_BASE(DBG_ERR, "osal_dev_create fail.\n");
		return OSAL_ENOMEM;
    }
    base_fops.cmd_list = base_ioctl_get_cmd(),
    base_fops.cmd_cnt = base_ioctl_get_cmd_cnt(),
    ndev->dev->fops = &base_fops;
    ndev->dev->private_data = ndev;
    ret = osal_dev_register(ndev->dev);
	if (ret) {
		TRACE_BASE(DBG_ERR, "osal_dev_register fail.\n");
		return ret;
	}

    //proc init
    osal_proc_init(DEBUG_PROC_DIR);
    if (sys_proc_create())
        TRACE_BASE(DBG_ERR, "sys proc create failed\n");
    if (vb_proc_create())
        TRACE_BASE(DBG_ERR, "sys proc create failed\n");

    //set private data
    osal_platform_set_drvdata(pdev, ndev);

#ifdef BASE_HAS_C906L
    /* Normal boot: start C906L from Linux (AOV builds). */
    ret = cvi_c906l_start();
    if (ret && ret != -ENODEV)
        TRACE_BASE(DBG_ERR, "C906L start failed: %d\n", ret);
#endif

    TRACE_BASE(DBG_WARN, "base probe done\n");

	return 0;
}

int base_remove(osal_platform_device *pdev)
{
	struct base_device *ndev = osal_platform_get_drvdata(pdev);

    vb_proc_remove();
    sys_proc_remove();
    osal_proc_exit(DEBUG_PROC_DIR);
    osal_dev_unregister(ndev->dev);
    osal_dev_destroy(ndev->dev);
	bind_deinit();
	vb_cleanup();
	vb_destroy_instance();
    osal_kfree(ndev);
    osal_platform_set_drvdata(pdev, NULL);
	TRACE_BASE(DBG_WARN, "base remove done\n");

	return 0;
}

int base_suspend(void *private_data)
{
    TRACE_BASE(DBG_INFO, "+++.\n");
    return 0;
}

int base_resume(void *private_data)
{
#ifdef BASE_HAS_C906L
	struct base_device *ndev = (struct base_device *)private_data;

	/* FSBL holds C906L in reset after AOV STR; resync driver state. */
	if (ndev && ndev->is_aov_mode)
		cvi_c906l_mark_off();
#else
	(void)private_data;
#endif

    TRACE_BASE(DBG_INFO, "+++.\n");
    return 0;
}

static osal_pmops base_pm_ops = {
    .pm_suspend = base_suspend,
    .pm_resume = base_resume,
};

static osal_platform_driver base_driver = {
    .name = BASE_DRV_NAME,
    .probe = base_probe,
	.remove = base_remove,
    .pmops = &base_pm_ops,
    .of_match_table = BASE_MATCH_DTS,
};


osal_module_platform_driver(base_driver);
OSAL_MODULE_DESCRIPTION("Cvitek base driver");
OSAL_MODULE_LICENSE("GPL");

#if defined(CONFIG_KERNEL_RHINO)
#include <stdlib.h>
#include <aos/cli.h>

long base_driver_ioctl(unsigned int cmd, unsigned long arg)
{
    unsigned int i;
    osal_ioctl_cmd *cmd_list = base_ioctl_get_cmd();
    int cmd_cnt = base_ioctl_get_cmd_cnt();
    osal_platform_device *pdev;
    struct base_device *ndev;
    static int base_open = 0;

    if (!cmd) {
        TRACE_BASE(DBG_ERR, "cmd is null\n");
        return ERR_SYS_NULL_PTR;
    }
    pdev = (osal_platform_device *)base_driver.private_data;
    ndev = osal_platform_get_drvdata(pdev);

    //open device
	if (!base_open) {
		ndev->dev->fops->open(ndev);
		base_open = 1;
	}

    for (i = 0; i < cmd_cnt; i++) {
        if (cmd_list[i].cmd == cmd) {
            return cmd_list[i].handler(cmd, (void *)arg, ndev);
        }
    }

    return OSAL_EINVAL;
}
static void set_base_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set base_log_lv, (%d) -> (%d).\n", base_log_lv, level);
		base_log_lv = level;
	} else {
		aos_debug_printf("base_log_lv = %d.\n", base_log_lv);
	}
}
ALIOS_CLI_CMD_REGISTER(set_base_log_level, base_log_lv, set base_log_lv);
#endif
