#include "osal.h"
#include "rgn_core.h"
#include "rgn_uapi.h"
#include "rgn_proc.h"
#include "comm_math.h"

#define CVI_RGN_DRV_NAME "soph-rgn-drv"
#define CVI_RGN_DEV_NAME "soph-rgn"
#define CVI_RGN_MATCH_DTS "cvitek,rgn"

unsigned int rgn_log_lv = RGN_WARN;
osal_module_param(rgn_log_lv, int, 0644);

osal_atomic dev_open_cnt;

static osal_fileops rgn_fops;

static int rgn_ioctl(unsigned int cmd, void *arg, void *private_data)
{
	int ret = OSAL_EINVAL;
	struct rgn_dev *rdev = osal_container_of(private_data, struct rgn_dev, dev);
	struct rgn_ext_control p;

	if (osal_copy_from_user(&p, arg, sizeof(struct rgn_ext_control)))
		return ret;

	switch (cmd) {
	case RGN_IOC_S_CTRL:
		ret = (int)_rgn_s_ctrl(rdev, &p);
		break;
	case RGN_IOC_G_CTRL:
		ret = (int)_rgn_g_ctrl(rdev, &p);
		break;
	default:
		ret = OSAL_ENOTTY;
		break;
	}

	if (osal_copy_to_user(arg, &p, sizeof(struct rgn_ext_control)))
		return ret;

	return ret;
}

static int rgn_open(void *private_data)
{
	struct rgn_dev *rdev = osal_container_of(private_data, struct rgn_dev, dev);

	if (!osal_atomic_read(&dev_open_cnt)) {
		_rgn_sw_init(rdev);
		TRACE_RGN(RGN_INFO, "-\n");
	}

	osal_atomic_inc_return(&dev_open_cnt);

	return 0;
}

static int rgn_release(void *private_data)
{
	struct rgn_dev *rdev = osal_container_of(private_data, struct rgn_dev, dev);

	if (osal_atomic_dec_return(&dev_open_cnt) == 0) {
		_rgn_release_op(rdev);
		TRACE_RGN(RGN_INFO, "-\n");
	}

	if (osal_atomic_read(&dev_open_cnt) < 0)
		osal_atomic_set(&dev_open_cnt, 0);

	return 0;
}

static int rgn_core_cb(void *dev, cb_modules_id caller, unsigned int cmd, void *arg)
{
	return rgn_cb(dev, caller, cmd, arg);
}

static int rgn_core_rm_cb(void)
{
	return base_rm_module_cb(E_MODULE_RGN);
}

static int rgn_core_register_cb(struct rgn_dev *rdev)
{
	struct base_m_cb_info reg_cb;

	reg_cb.module_id	= E_MODULE_RGN;
	reg_cb.dev		= (void *)rdev;
	reg_cb.cb		= rgn_core_cb;

	return base_reg_module_cb(&reg_cb);
}

static osal_ioctl_cmd rgn_ioctl_cmd_list[] = {
	{RGN_IOC_S_CTRL, rgn_ioctl},
	{RGN_IOC_G_CTRL, rgn_ioctl},
};

static int rgn_probe(osal_platform_device *pdev)
{
	struct rgn_dev *rdev;
	int ret;

	rdev = osal_kzalloc(sizeof(*rdev), OSAL_GFP_KERNEL);
	if (!rdev)
		return OSAL_ENOMEM;

	osal_spin_lock_init(&rdev->lock);
	osal_mutex_init(&rdev->mutex);

	rdev->dev = osal_dev_create(CVI_RGN_DEV_NAME);
	if (!rdev->dev) {
		TRACE_RGN(RGN_ERR, "osal_dev_create fail.\n");
		ret = OSAL_ENOMEM;
		goto err_free_dev;
	}
	rgn_fops.open = rgn_open;
	rgn_fops.release = rgn_release;
	rgn_fops.cmd_list = rgn_ioctl_cmd_list;
	rgn_fops.cmd_cnt = ARRAY_SIZE(rgn_ioctl_cmd_list);
	rdev->dev->fops = &rgn_fops;
	ret = osal_dev_register(rdev->dev);
	if (ret) {
		TRACE_RGN(RGN_ERR, "osal_dev_register fail.\n");
		goto err_destroy_dev;
	}

	if (rgn_core_register_cb(rdev)) {
		TRACE_RGN(RGN_ERR, "Failed to register rgn cb\n");
		goto err_unregister_dev;
	}

	ret = rgn_proc_create();
	if (ret) {
		TRACE_RGN(RGN_ERR, "Failed to create rgn proc\n");
		goto err_rm_cb;
	}

	osal_platform_set_drvdata(pdev, rdev);

	TRACE_RGN(RGN_WARN, "rgn probe done\n");
	return 0;

err_rm_cb:
	rgn_core_rm_cb();
err_unregister_dev:
	osal_dev_unregister(rdev->dev);
err_destroy_dev:
	osal_dev_destroy(rdev->dev);
err_free_dev:
	osal_kfree(rdev);
	return ret;
}

static int rgn_remove(osal_platform_device *pdev)
{
	struct rgn_dev *rdev = osal_platform_get_drvdata(pdev);

	if (!rdev) {
		TRACE_RGN(RGN_ERR, "Can not get rgn drvdata\n");
		return OSAL_EINVAL;
	}

	rgn_core_rm_cb();
	rgn_proc_remove();

	osal_dev_unregister(rdev->dev);
	osal_dev_destroy(rdev->dev);
	osal_mutex_destroy(&rdev->mutex);
	osal_kfree(rdev);
	osal_platform_set_drvdata(pdev, NULL);

	TRACE_RGN(RGN_WARN, "rgn remove done\n");
	return 0;
}

static osal_platform_driver rgn_driver = {
	.name = CVI_RGN_DRV_NAME,
	.probe = rgn_probe,
	.remove = rgn_remove,
	.of_match_table = CVI_RGN_MATCH_DTS,
};

osal_module_platform_driver(rgn_driver, 5);
OSAL_MODULE_DESCRIPTION("Soph SoC RGN driver");
OSAL_MODULE_LICENSE("GPL");

#if defined(CONFIG_KERNEL_RHINO)
#include <stdlib.h>
#include <aos/cli.h>

long rgn_driver_ioctl(unsigned int cmd, unsigned long arg)
{
	unsigned int i;
	osal_ioctl_cmd *cmd_list = rgn_fops.cmd_list;
	int cmd_cnt = rgn_fops.cmd_cnt;
	osal_platform_device *pdev;
	struct rgn_dev *rdev;
	static int rgn_open_flag;

	if (!cmd) {
		TRACE_RGN(RGN_ERR, "cmd is null\n");
		return -1;
	}

	pdev = (osal_platform_device *)rgn_driver.private_data;
	rdev = osal_platform_get_drvdata(pdev);
	if (!rdev) {
		TRACE_RGN(RGN_ERR, "rgn dev is null\n");
		return -1;
	}

	if (!rgn_open_flag) {
		rgn_fops.open(rdev->dev);
		rgn_open_flag = 1;
	}

	for (i = 0; i < cmd_cnt; i++) {
		if (cmd_list[i].cmd == cmd)
			return cmd_list[i].handler(cmd, (void *)arg, rdev->dev);
	}

	return OSAL_EINVAL;
}

static void set_rgn_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set rgn_log_lv, (%d) -> (%d).\n", rgn_log_lv, level);
		rgn_log_lv = level;
	} else {
		aos_debug_printf("rgn_log_lv = %d.\n", rgn_log_lv);
	}
}

ALIOS_CLI_CMD_REGISTER(set_rgn_log_level, rgn_log_lv, set rgn_log_lv);
#endif
