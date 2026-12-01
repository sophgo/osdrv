#include "osal.h"
#include "ldc_debug.h"
#include "ldc_proc.h"
#include "ldc_sdk.h"
#include "ldc.h"
#include "ldc_comm_layer.h"
#include "ldc_core.h"
#include "ldc_init.h"
#include "ldc_ioctl.h"
#include "ldc_resource.h"
#include "comm_math.h"

#define LDC_DRV_NAME "soph-ldc-drv"
#define LDC_DEV_NAME "soph-ldc"
#define LDC_MATCH_DTS "cvitek,gdc"

u32 ldc_log_lv = DBG_WARN;
osal_module_param(ldc_log_lv, int, 0644);

static osal_atomic ldc_open_count;

static struct ldc_vdev *ldc_dev;

static int ldc_isr(int irq, void *data)
{
	struct ldc_ctx *ctx = (struct ldc_ctx *)data;
	struct ldc_core *core;
	int top_id, i;
	unsigned char intr_status;
	struct ldc_job *done_job;
	unsigned long flags;

	if (!ctx) {
		TRACE_LDC(DBG_ERR, "invalid ldc_dev\n");
		return OSAL_IRQ_HANDLED;
	}

	for (i = 0; i < ctx->core_num; i++) {
		core = &ctx->core[i];
		if (core->irq_num == irq) {
			top_id = i;
			osal_spin_lock_irqsave(&core->core_lock, &flags);
			done_job = osal_list_first_entry(&core->list, struct ldc_job, node);
			osal_spin_unlock_irqrestore(&core->core_lock, &flags);

			if ((!done_job)) {
				TRACE_LDC(DBG_NOTICE, "null done job\n");
				goto CMDQ_STATUS_UNKOWN;
			}

			if ((done_job->coreid != top_id)) {
				TRACE_LDC(DBG_NOTICE, "done job core[%d] not match with [%d]\n"
					, done_job->coreid, top_id);
				goto CMDQ_STATUS_UNKOWN;
			}

			if (done_job->use_cmdq) {
				intr_status = ldc_cmdq_intr_status(top_id);
				if (intr_status) {
					ldc_cmdq_intr_clr(top_id, intr_status);
					TRACE_LDC(DBG_DEBUG, "ldc_%d irqn(%d) cmdq-status(0x%x)\n"
						, top_id, irq, intr_status);

					if ((intr_status & 0x04) && ldc_cmdq_is_sw_restart(top_id)) {
						TRACE_LDC(DBG_DEBUG, "cmdq-sw restart\n");
						ldc_cmdq_sw_restart(top_id);
					}
				} else {
					goto CMDQ_STATUS_UNKOWN;
				}
			} else {
CMDQ_STATUS_UNKOWN:
				intr_status = ldc_intr_status(top_id);
				TRACE_LDC(DBG_INFO, "ldc_%d, irq(%d), status(0x%x)\n"
					, top_id, irq, intr_status);
				ldc_intr_clr(intr_status, top_id);
			}
			ldc_intr_ctrl(0x00, top_id);
			ldc_disable(top_id);

			/* handle irq completion */
			if (!ctx || !done_job)
				return OSAL_IRQ_HANDLED;

			if (top_id < 0 || top_id >= LDC_DEV_MAX_CNT) {
				TRACE_LDC(DBG_ERR, "invalid ldc_dev_%d\n", top_id);
				return OSAL_IRQ_HANDLED;
			}

			if (done_job->use_cmdq) {
				TRACE_LDC(DBG_DEBUG, "core(%d) cmdq status(%#x)\n", top_id, intr_status);
			} else {
				if (!(intr_status & BIT(0))) {
					TRACE_LDC(DBG_ERR, "core(%d) axi read err, status(%#x)\n", top_id, intr_status);
					return OSAL_IRQ_HANDLED;
				}
			}

			osal_atomic_set(&ctx->core[top_id].state, LDC_CORE_STATE_END);
			TRACE_LDC(DBG_INFO, "core(%d) state set(%d)\n", top_id, LDC_CORE_STATE_END);

			{
				struct ldc_core *core = &ctx->core[top_id];
				ldc_wkup_frm_done_work(core);
			}
		}
	}

	return OSAL_IRQ_HANDLED;
}

int ldc_open(void *private_data)
{
	struct ldc_vdev *ndev = ldc_dev;
	int i;

	if (!ndev) {
		TRACE_LDC(DBG_ERR, "cannot find ldc private data\n");
		return OSAL_ENODEV;
	}

	i = osal_atomic_inc_return(&ldc_open_count);
	if (i > 1) {
		TRACE_LDC(DBG_DEBUG, "ldc_open: open %d times\n", i);
		return 0;
	}

	TRACE_LDC(DBG_INFO, "ldc_open\n");

	return 0;
}

int ldc_release(void *private_data)
{
	struct ldc_vdev *ndev = ldc_dev;
	int i;

	if (!ndev) {
		TRACE_LDC(DBG_ERR, "Cannot find ldc private data\n");
		return OSAL_ENODEV;
	}

	i = osal_atomic_dec_return(&ldc_open_count);
	if (i) {
		TRACE_LDC(DBG_DEBUG, "ldc_close: open %d times\n", i);
		return 0;
	}

	TRACE_LDC(DBG_INFO, "ldc_release.\n");
	return 0;
}

static osal_fileops ldc_fops = {
	.open = ldc_open,
	.release = ldc_release,
};

static int ldc_probe(osal_platform_device *pdev)
{
	struct ldc_vdev *ndev;
	int ret;
	int i;

	ndev = osal_kzalloc(sizeof(*ndev), OSAL_GFP_KERNEL);
	if (!ndev)
		return OSAL_ENOMEM;

	ldc_dev = ndev;

	ret = ldc_init_resources(pdev, &ndev->ctx);
	if (ret) {
		TRACE_LDC(DBG_ERR, "Failed to ldc init resource\n");
		goto err_free_dev;
	}

	ndev->dev = osal_dev_create(LDC_DEV_NAME);
	if (!ndev->dev) {
		TRACE_LDC(DBG_ERR, "osal_dev_create fail.\n");
		ret = OSAL_ENOMEM;
		goto err_free_dev;
	}
	ldc_fops.cmd_list = ldc_ioctl_get_cmd();
	ldc_fops.cmd_cnt = ldc_ioctl_get_cmd_cnt();
	ndev->dev->fops = &ldc_fops;
	ret = osal_dev_register(ndev->dev);
	if (ret) {
		TRACE_LDC(DBG_ERR, "osal_dev_register fail.\n");
		goto err_destroy_dev;
	}

	for (i = 0; i < LDC_DEV_MAX_CNT; ++i) {
		ret = osal_irq_request(ndev->ctx.core[i].irq_num, ldc_isr,
				       0, "ldc0", &ndev->ctx);
		if (ret) {
			TRACE_LDC(DBG_ERR, "Unable to request ldc IRQ(%d)\n",
				   ndev->ctx.core[i].irq_num);
			goto err_irq_request;
		}
	}

	ret = ldc_proc_create(&ndev->ctx);
	if (ret) {
		TRACE_LDC(DBG_ERR, "Failed to create ldc proc\n");
		goto err_proc_create;
	}

	for (i = 0; i < LDC_DEV_MAX_CNT; i++) {
		osal_atomic_set(&ndev->ctx.core[i].clk_en, false);
	}

	ldc_dev_init(&ndev->ctx);

	if (ldc_sw_init(&ndev->ctx)) {
		TRACE_LDC(DBG_ERR, "ldc sw init fail\n");
		goto err_sw_init;
	}

	if (ldc_reg_cb(&ndev->ctx)) {
		TRACE_LDC(DBG_ERR, "Failed to register ldc cb\n");
		ret = OSAL_EINVAL;
		goto err_reg_cb;
	}

	{
		struct ldc_ctx **ctx = get_ldc_ctx_addr();
		*ctx = &ldc_dev->ctx;
	}
	osal_platform_set_drvdata(pdev, ndev);

	TRACE_LDC(DBG_WARN, "ldc probe done\n");
	return 0;

err_reg_cb:
	ldc_sw_deinit(&ndev->ctx);
err_sw_init:
	ldc_dev_deinit(&ndev->ctx);
	ldc_proc_remove();
err_proc_create:
	for (--i; i >= 0; --i)
		osal_irq_free(ndev->ctx.core[i].irq_num, &ndev->ctx);
	osal_dev_unregister(ndev->dev);
	osal_dev_destroy(ndev->dev);
	osal_kfree(ndev);
	return ret;
err_irq_request:
	for (--i; i >= 0; --i)
		osal_irq_free(ndev->ctx.core[i].irq_num, &ndev->ctx);
	osal_dev_unregister(ndev->dev);
err_destroy_dev:
	osal_dev_destroy(ndev->dev);
err_free_dev:
	osal_kfree(ndev);
	return ret;
}

static int ldc_remove(osal_platform_device *pdev)
{
	struct ldc_vdev *ndev = osal_platform_get_drvdata(pdev);
	int i;

	if (!ndev) {
		TRACE_LDC(DBG_ERR, "Can not get ldc drvdata\n");
		return OSAL_EINVAL;
	}

	ldc_rm_cb();
	ldc_sw_deinit(&ndev->ctx);
	ldc_dev_deinit(&ndev->ctx);

	ldc_proc_remove();

	for (i = 0; i < LDC_DEV_MAX_CNT; ++i)
		osal_irq_free(ndev->ctx.core[i].irq_num, &ndev->ctx);
	ldc_deinit_resources(pdev, &ndev->ctx);
	osal_dev_unregister(ndev->dev);
	osal_dev_destroy(ndev->dev);
	osal_kfree(ndev);
	osal_platform_set_drvdata(pdev, NULL);

	TRACE_LDC(DBG_WARN, "ldc remove done\n");
	return 0;
}

// static osal_pmops ldc_pm_ops = {
// 	.pm_suspend = (void *)ldc_core_suspend,
// 	.pm_resume = (void *)ldc_core_resume,
// };

static osal_platform_driver ldc_driver = {
	.name = LDC_DRV_NAME,
	.probe = ldc_probe,
	.remove = ldc_remove,
	// .pmops = &ldc_pm_ops,
	.of_match_table = LDC_MATCH_DTS,
	.resource_table = ldc_resource_table,
	.resource_count = ARRAY_SIZE(ldc_resource_table),
};

osal_module_platform_driver(ldc_driver, 5);
OSAL_MODULE_DESCRIPTION("Soph SoC LDC driver");
OSAL_MODULE_LICENSE("GPL");

#if defined(CONFIG_KERNEL_RHINO)
#include <stdlib.h>
#include <aos/cli.h>

long ldc_driver_ioctl(unsigned int cmd, unsigned long arg)
{
	unsigned int i;
	osal_ioctl_cmd *cmd_list = ldc_fops.cmd_list;
	int cmd_cnt = ldc_fops.cmd_cnt;
	osal_platform_device *pdev;
	struct ldc_vdev *ndev;
	static int ldc_open = 0;

	if (!cmd) {
		TRACE_LDC(DBG_ERR, "cmd is null\n");
		return -1;
	}
	pdev = (osal_platform_device *)ldc_driver.private_data;
	ndev = osal_platform_get_drvdata(pdev);

	//open device
	if (!ldc_open) {
		ndev->dev->fops->open(ndev->dev);
		ldc_open = 1;
	}

	for (i = 0; i < cmd_cnt; i++) {
		if (cmd_list[i].cmd == cmd)
			return cmd_list[i].handler(cmd, (void *)arg, ndev->dev);
	}

	return OSAL_EINVAL;
}

static void set_ldc_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set ldc_log_lv, (%d) -> (%d).\n", ldc_log_lv, level);
		ldc_log_lv = level;
	} else {
		aos_debug_printf("ldc_log_lv = %d.\n", ldc_log_lv);
	}
}

ALIOS_CLI_CMD_REGISTER(set_ldc_log_level, ldc_log_lv, set ldc_log_lv);
#endif
