#include "osal.h"
#include "vpss_debug.h"
#include "vpss_driver.h"
#include "vpss_ioctl.h"
#include "vpss_init.h"
#include "vpss_resource.h"


#define VPSS_DRV_NAME "soph-vpss-drv"
#define VPSS_DEV_NAME "soph-vpss"
#define VPSS_MATCH_DTS "cvitek,vpss"


u32 vpss_log_lv = DBG_WARN;
osal_module_param(vpss_log_lv, int, 0644);

u32 vpss_tasklet_en = 1;
osal_module_param(vpss_tasklet_en, int, 0644);

u32 sbm_wait_vc_done = 1;
osal_module_param(sbm_wait_vc_done, int, 0644);


int vpss_open(void *private_data)
{
	struct vpss_drv_dev *ndev = (struct vpss_drv_dev *)private_data;

	vpss_drv_open(ndev);
	TRACE_VPSS(DBG_DEBUG, "vpss open ok\n");
	return 0;
}

int vpss_release(void *private_data)
{
	struct vpss_drv_dev *ndev = (struct vpss_drv_dev *)private_data;

	vpss_drv_release(ndev);
	TRACE_VPSS(DBG_DEBUG, "vpss release ok\n");
	return 0;
}

static osal_fileops vpss_fops = {
	.open = vpss_open,
	.release = vpss_release,
};

static int vpss_probe(osal_platform_device *pdev)
{
	struct vpss_drv_dev *ndev;
	int ret;

	ndev = osal_kzalloc(sizeof(*ndev), OSAL_GFP_KERNEL);
	if (!ndev)
		return OSAL_ENOMEM;

	ndev->dev = osal_dev_create(VPSS_DEV_NAME);
	if (!ndev->dev) {
		TRACE_VPSS(DBG_ERR, "osal_dev_create fail.\n");
		ret = OSAL_ENOMEM;
		goto err_free_dev;
	}
	vpss_fops.cmd_list = vpss_ioctl_get_cmd();
	vpss_fops.cmd_cnt = vpss_ioctl_get_cmd_cnt();
	ndev->dev->fops = &vpss_fops;
	ndev->dev->private_data = ndev;
	ret = osal_dev_register(ndev->dev);
	if (ret) {
		TRACE_VPSS(DBG_ERR, "osal_dev_register fail.\n");
		goto err_destroy_dev;
	}

	vpss_drv_init(ndev, pdev);
	osal_platform_set_drvdata(pdev, ndev);

	TRACE_VPSS(DBG_WARN, "vpss probe done\n");
	return 0;

err_destroy_dev:
	osal_dev_destroy(ndev->dev);
err_free_dev:
	osal_kfree(ndev);
	return ret;
}

static int vpss_remove(osal_platform_device *pdev)
{
	struct vpss_drv_dev *ndev = osal_platform_get_drvdata(pdev);

	vpss_drv_deinit(ndev);
	osal_dev_unregister(ndev->dev);
	osal_dev_destroy(ndev->dev);
	osal_kfree(ndev);
	osal_platform_set_drvdata(pdev, NULL);

	TRACE_VPSS(DBG_WARN, "vpss remove done\n");
	return 0;
}

static int vpss_suspend(void *private_data)
{
	struct vpss_drv_dev *ndev = (struct vpss_drv_dev *)private_data;

	if (!ndev)
		return OSAL_EINVAL;

	return vpss_drv_suspend(ndev);
}

static int vpss_resume(void *private_data)
{
	struct vpss_drv_dev *ndev = (struct vpss_drv_dev *)private_data;

	if (!ndev)
		return OSAL_EINVAL;

	return vpss_drv_resume(ndev);
}

static osal_pmops vpss_pm_ops = {
	.pm_suspend = vpss_suspend,
	.pm_resume = vpss_resume,
};

static osal_platform_driver vpss_driver = {
	.name = VPSS_DRV_NAME,
	.probe = vpss_probe,
	.remove = vpss_remove,
	.pmops = &vpss_pm_ops,
	.of_match_table = VPSS_MATCH_DTS,
	.resource_table = vpss_resource_table,
	.resource_count = sizeof(vpss_resource_table) / sizeof(vpss_resource_table[0]),
};

osal_module_platform_driver(vpss_driver);
OSAL_MODULE_DESCRIPTION("Soph SoC VPSS driver");
OSAL_MODULE_LICENSE("GPL");

#if defined(CONFIG_KERNEL_RHINO)
#include <stdlib.h>
#include <aos/cli.h>

long vpss_driver_ioctl(unsigned int cmd, unsigned long arg)
{
	unsigned int i;
	osal_ioctl_cmd *cmd_list = vpss_ioctl_get_cmd();
	int cmd_cnt = vpss_ioctl_get_cmd_cnt();
	osal_platform_device *pdev;
	struct vpss_drv_dev *ndev;
	static int vpss_open = 0;

	if (!cmd) {
		TRACE_VPSS(DBG_ERR, "cmd is null\n");
		return -1;
	}
	pdev = (osal_platform_device *)vpss_driver.private_data;
	ndev = osal_platform_get_drvdata(pdev);

	//open device
	if (!vpss_open) {
		ndev->dev->fops->open(ndev);
		vpss_open = 1;
	}

	for (i = 0; i < cmd_cnt; i++) {
		if (cmd_list[i].cmd == cmd)
			return cmd_list[i].handler(cmd, (void *)arg, ndev);
	}

	return OSAL_EINVAL;
}

static void set_vpss_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set vpss_log_lv, (%d) -> (%d).\n", vpss_log_lv, level);
		vpss_log_lv = level;
	} else {
		aos_debug_printf("vpss_log_lv = %d.\n", vpss_log_lv);
	}
}

ALIOS_CLI_CMD_REGISTER(set_vpss_log_level, vpss_log_lv, set_vpss_log_lv);
#endif
