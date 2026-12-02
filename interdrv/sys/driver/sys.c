#include "osal.h"
#include "defines.h"
#include "sys_uapi.h"
#include "comm_sys.h"
#include "comm_math.h"
#include "base_ctx.h"
#include "sys_common.h"
#include "vi_sys.h"
#include "sys_debug.h"
#include "sys_ctrl.h"
#include "sys_ctx.h"
#include "sys_resource.h"


#define SYS_DRV_NAME "soph-sys-drv"
#define SYS_DEV_NAME "soph-sys"
#define SYS_MATCH_DTS "cvitek,sys"



u32 sys_log_lv = DBG_WARN;
osal_module_param(sys_log_lv, int, 0644);

static int sys_open(void *private_data)
{
	TRACE_SYS(DBG_DEBUG, "sys open ok\n");
	return 0;
}

static int sys_release(void *private_data)
{
	TRACE_SYS(DBG_DEBUG, "sys release ok\n");
	return 0;
}

static osal_fileops sys_fops = {
	.open = sys_open,
	.release = sys_release,
};

/* Linux: get resources from DTS, with cleanup on failure */
static int sys_init_resources(osal_platform_device *pdev, struct sys_device *ndev)
{
	int i;
	void *vi_sys_reg = NULL;
	void *ap_base[2] = {NULL, NULL};
	char *ap_reg_name[2] = {"top_base", "rtc_base"};

	/* Get vip_sys base address */
	osal_resource *res = osal_platform_get_resource_byname(pdev, OSAL_IORESOURCE_MEM, "vi_sys");
	if (!res) {
		TRACE_SYS(DBG_ERR, "vi_sys no memory resource defined\n");
		return OSAL_ENODEV;
	}
	vi_sys_reg = osal_devm_ioremap(pdev, res->start, osal_resource_size(res));
	if (!vi_sys_reg) {
		TRACE_SYS(DBG_ERR, "vi_sys ioremap failed\n");
		return OSAL_ENODEV;
	}
	TRACE_SYS(DBG_INFO, "vi_sys res-reg: start: 0x%lx, end: 0x%lx, virt-addr(%px).\n",
			res->start, res->end, vi_sys_reg);
	vi_sys_set_base_addr(vi_sys_reg);

	/* Get ap sys base address */
	for (i = 0; i < 2; i++) {
		osal_resource *ap_res = osal_platform_get_resource_byname(pdev,
				OSAL_IORESOURCE_MEM, ap_reg_name[i]);
		if (!ap_res) {
			TRACE_SYS(DBG_ERR, "%s no memory resource defined\n", ap_reg_name[i]);
			return OSAL_ENODEV;
		}
		ap_base[i] = osal_devm_ioremap(pdev, ap_res->start, osal_resource_size(ap_res));
		if (!ap_res) {
			TRACE_SYS(DBG_ERR, "ap_res ioremap failed\n");
			return OSAL_ENODEV;
		}
		TRACE_SYS(DBG_INFO, "%s res-reg: start: 0x%lx, end: 0x%lx, virt-addr(%px).\n",
				ap_reg_name[i], ap_res->start, ap_res->end, ap_base[i]);
	}

	sys_comm_set_base_addr(ap_base[0], ap_base[1]);

	return 0;
}

int sys_probe(osal_platform_device *pdev)
{
	struct sys_device *ndev;
	int ret;

	ndev = osal_kzalloc(sizeof(*ndev), OSAL_GFP_KERNEL);
	if (!ndev)
		return OSAL_ENOMEM;

	ret = osal_mutex_init(&ndev->dev_lock);
	if (ret) {
		TRACE_SYS(DBG_ERR, "Failed to init device mutex\n");
		goto err_free_dev;
	}

	/* Get hw-resources */
	ret = sys_init_resources(pdev, ndev);
	if (ret) {
		TRACE_SYS(DBG_ERR, "Failed to sys init resource\n");
		goto err_destroy_mutex;
	}

	/* Register device */
	ndev->dev = osal_dev_create(SYS_DEV_NAME);
	if (!ndev->dev) {
		TRACE_SYS(DBG_ERR, "osal_dev_create fail.\n");
		ret = OSAL_ENOMEM;
		goto err_destroy_mutex;
	}
	sys_fops.cmd_list = sys_ioctl_get_cmd();
	sys_fops.cmd_cnt = sys_ioctl_get_cmd_cnt();
	ndev->dev->fops = &sys_fops;
	ndev->dev->private_data = ndev;
	ret = osal_dev_register(ndev->dev);
	if (ret) {
		TRACE_SYS(DBG_ERR, "osal_dev_register fail.\n");
		goto err_destroy_dev;
	}

	osal_platform_set_drvdata(pdev, ndev);

	TRACE_SYS(DBG_WARN, "sys probe done\n");
	return 0;

err_destroy_dev:
	osal_dev_destroy(ndev->dev);
err_destroy_mutex:
	osal_mutex_destroy(&ndev->dev_lock);
err_free_dev:
	osal_kfree(ndev);
	return ret;
}

int sys_remove(osal_platform_device *pdev)
{
	struct sys_device *ndev = osal_platform_get_drvdata(pdev);

	vi_sys_set_base_addr(NULL);
	sys_comm_set_base_addr(NULL, NULL);
	osal_mutex_destroy(&ndev->dev_lock);
	osal_dev_unregister(ndev->dev);
	osal_dev_destroy(ndev->dev);
	osal_kfree(ndev);
	osal_platform_set_drvdata(pdev, NULL);

	return 0;
}

static osal_platform_driver sys_driver = {
	.name = SYS_DRV_NAME,
	.probe = sys_probe,
	.remove = sys_remove,
	.of_match_table = SYS_MATCH_DTS,
	.resource_table = sys_resource_table,
	.resource_count = ARRAY_SIZE(sys_resource_table),
};

osal_module_platform_driver(sys_driver);
OSAL_MODULE_DESCRIPTION("Soph SoC SYS driver");
OSAL_MODULE_LICENSE("GPL");

#if defined(CONFIG_KERNEL_RHINO)
/* AliOS: exported driver entry points */
#include <stdlib.h>
#include <aos/cli.h>


long sys_driver_ioctl(unsigned int cmd, unsigned long arg)
{
	unsigned int i;
    osal_ioctl_cmd *cmd_list = sys_ioctl_get_cmd();
    int cmd_cnt = sys_ioctl_get_cmd_cnt();
	osal_platform_device *pdev;
	struct sys_device *ndev;
	static int dev_opened = 0;

	if (!cmd) {
		TRACE_SYS(DBG_ERR, "cmd is null\n");
		return -1;
	}
	pdev = (osal_platform_device *)sys_driver.private_data;
	ndev = osal_platform_get_drvdata(pdev);

	//open device
	if (!dev_opened) {
		ndev->dev->fops->open(ndev);
		dev_opened = 1;
	}

	for (i = 0; i < cmd_cnt; i++) {
		if (cmd_list[i].cmd == cmd) {
			return cmd_list[i].handler(cmd, (void *)arg, ndev);
		}
	}

    return OSAL_EINVAL;
}

static void set_sys_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set sys_log_lv, (%d) -> (%d).\n", sys_log_lv, level);
		sys_log_lv = level;
	} else {
		aos_debug_printf("sys_log_lv = %d.\n", sys_log_lv);
	}
}

ALIOS_CLI_CMD_REGISTER(set_sys_log_level, sys_log_lv, set sys_log_lv);
#endif
