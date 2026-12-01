#include "osal.h"
#if !defined(CONFIG_KERNEL_RHINO) && !defined(CONFIG_KERNEL_RTT)
#include <linux/mm.h>
#endif
#include "vi_core.h"
#include "base_cb.h"
#include "vi_common.h"
#include "vi_defines.h"
#include "vi.h"
#include "vi_ioctl.h"
#include "vi_ctx.h"
#include "vi_resource.h"
#include "proc/vi_proc.h"

#ifdef CONFIG_KERNEL_RHINO
#include <stdlib.h>
#include <aos/cli.h>
#endif

#define VI_DRV_NAME            "soph-vi-drv"
#define VI_DEV_NAME            "soph-vi"
#define VI_MATCH_DTS           "cvitek,vi"
#define VI_IRQ_NAME            "isp"

/* control vi log level */
u32 vi_log_lv = VI_WARN;
osal_module_param(vi_log_lv, int, 0644);

/* vblanking period */
u32 patgen_vblanking = 112;
osal_module_param(patgen_vblanking, int, 0644);

/* Register-write trace for offline post path (debug only) */
u32 vi_post_wr_trace;
u32 vi_post_wr_in_post;
osal_module_param(vi_post_wr_trace, int, 0644);

static uintptr_t isp_reg_vbase;
static u64 isp_reg_pbase;

void __vi_wr_trace(unsigned long addr, u32 val, const char *blk,
		   const char *reg, const char *fld, const char *fn, int line)
{
	unsigned long long phys;

	if (isp_reg_vbase && addr >= (unsigned long)isp_reg_vbase)
		phys = isp_reg_pbase + (unsigned long long)(addr - (unsigned long)isp_reg_vbase);
	else
		phys = addr;
	vi_pr(VI_DBG, "wr 0x%llx = 0x%08x (%s) @ %d\n",
	      phys, val, reg, line);
}

#if defined(CONFIG_KERNEL_RHINO) || defined(__ALIOS__)
static const char * const clk_isp_name[] = {
	"reg_clk_csi_be_vip_en"
};

static const char * const clk_mac_name[] = {
	"reg_clk_csi_mac0_vip_en", "reg_clk_csi_mac1_vip_en", "reg_clk_csi_mac2_vip_en",
};
#else
static const char * const clk_isp_name[] = {
	"clk_csi_be"
};

static const char * const clk_mac_name[] = {
	"clk_csi_mac0", "clk_csi_mac1", "clk_csi_mac2"
};
#endif

static int _vi_clk_ctrl(struct vi_core_dev *vi_dev, u8 enable)
{
	int rc = 0;
#ifndef CONFIG_FPGA
	u8 i = 0;
	struct vi_dev *vdev = &vi_dev->vdev;

	for (i = 0; i < ARRAY_SIZE(vdev->hw.clk_isp); ++i) {
		if (vdev->hw.clk_isp[i]) {
			if (enable) {
				osal_clk_prepare_enable(vdev->hw.clk_isp[i]);
			} else {
				if (osal_clk_is_enabled(vdev->hw.clk_isp[i]))
					osal_clk_disable_unprepare(vdev->hw.clk_isp[i]);
			}
		} else {
			vi_pr(VI_ERR, "clk_isp(%d) is null\n", i);
			rc = OSAL_EAGAIN;
			goto EXIT;
		}
	}

	for (i = 0; i < ARRAY_SIZE(vdev->hw.clk_mac); ++i) {
		if (vdev->hw.clk_mac[i]) {
			if (enable) {
				osal_clk_prepare_enable(vdev->hw.clk_mac[i]);
			} else {
				if (osal_clk_is_enabled(vdev->hw.clk_mac[i]))
					osal_clk_disable_unprepare(vdev->hw.clk_mac[i]);
			}
		} else {
			vi_pr(VI_ERR, "clk_mac(%d) is null\n", i);
			rc = OSAL_EAGAIN;
			goto EXIT;
		}
	}
EXIT:
#endif
	return rc;
}

static int vi_open(void *private_data)
{
	int ret = 0;
	struct vi_core_dev *vi_dev = (struct vi_core_dev *)private_data;

	if (!osal_atomic_read(&vi_dev->dev_open_cnt)) {
		_vi_clk_ctrl(vi_dev, true);
		vi_sw_reset(&vi_dev->vdev);
		vi_pr(VI_INFO, "-\n");
	}

	osal_atomic_inc(&vi_dev->dev_open_cnt);

	return ret;
}

static int vi_release(void *private_data)
{
	int ret = 0;
	int open_cnt = 0;
	struct vi_core_dev *vi_dev = (struct vi_core_dev *)private_data;

	open_cnt = osal_atomic_dec_return(&vi_dev->dev_open_cnt);

	if (open_cnt < 0) {
		osal_atomic_set(&vi_dev->dev_open_cnt, 0);
	} else if (open_cnt == 0) {
		vi_sdk_release(&vi_dev->vdev);
		_vi_clk_ctrl(vi_dev, false);
		vi_pr(VI_INFO, "-\n");
	}

	return ret;
}

static int vi_mmap(osal_vm *vm, unsigned long start, unsigned long end,
		   unsigned long vm_pgoff, void *private_data)
{
#if defined(CONFIG_KERNEL_RHINO) || defined(CONFIG_KERNEL_RTT)
	(void)vm;
	(void)start;
	(void)end;
	(void)vm_pgoff;
	(void)private_data;

	return 0;
#else
	struct vm_area_struct *vma = (struct vm_area_struct *)vm->vm;
	struct vi_core_dev *vi_dev = (struct vi_core_dev *)private_data;
	struct vi_dev *vdev = &vi_dev->vdev;
	unsigned long offset = vm_pgoff << PAGE_SHIFT;
	unsigned long size = end - start;
	void *pos;

	pos = vdev->hw.shared_mem;
	if (!pos)
		return OSAL_EINVAL;

	if ((size + offset) > VI_SHARE_MEM_SIZE)
		return OSAL_EINVAL;

	while (size > 0) {
		if (remap_pfn_range(vma, start, virt_to_pfn(pos), PAGE_SIZE, vma->vm_page_prot))
			return OSAL_EAGAIN;
		start += PAGE_SIZE;
		pos += PAGE_SIZE;
		size -= PAGE_SIZE;
	}

	return 0;
#endif
}

static unsigned int vi_poll(osal_poll *opoll, void *private_data)
{
	struct vi_core_dev *dev = (struct vi_core_dev *)private_data;
	struct vi_dev *vdev = &dev->vdev;
	struct isp_event_q *event_q = &vdev->event_q;
	unsigned int res = 0;
	unsigned long flags;

	if (!opoll)
		return OSAL_POLLERR;

	/* POLLPRI: event queue */
	osal_spin_lock_irqsave(&event_q->lock, &flags);
	if (!osal_list_empty(&event_q->list)) {
		res = OSAL_POLLPRI;
		osal_spin_unlock_irqrestore(&event_q->lock, &flags);
	} else {
		osal_spin_unlock_irqrestore(&event_q->lock, &flags);
		osal_poll_wait(opoll, &vdev->isp_event_wait_q);
		/* Re-check: AliOS blocks in osal_poll_wait and needs
		 * re-check after wakeup; Linux registers only and
		 * kernel re-invokes this callback. */
		osal_spin_lock_irqsave(&event_q->lock, &flags);
		if (!osal_list_empty(&event_q->list))
			res = OSAL_POLLPRI;
		osal_spin_unlock_irqrestore(&event_q->lock, &flags);
	}

	return res;
}

/* Common ioctl implementation for VI_IOC_S_CTRL / VI_IOC_G_CTRL / VI_IOC_SDK_CTRL */
static int _vi_core_ioctl(unsigned int cmd, void *arg, void *private_data)
{
	struct vi_core_dev *dev = (struct vi_core_dev *)private_data;
	struct vi_dev *vdev = &dev->vdev;
	struct vi_ext_control ext_ctrl;
	struct vi_ctrl ctrl;
	void *user_ptr = NULL;
	int size = 0;
	int value = 0;
	long ret = 0;

	if (!arg)
		return OSAL_EINVAL;

	osal_memset(&ext_ctrl, 0, sizeof(ext_ctrl));
	osal_memset(&ctrl, 0, sizeof(ctrl));

	if (osal_copy_from_user(&ext_ctrl, arg, sizeof(ext_ctrl)))
		return OSAL_EFAULT;

	switch (cmd) {
	case VI_IOC_S_CTRL:
	case VI_IOC_G_CTRL:
		user_ptr = ext_ctrl.size ? ext_ctrl.ptr : NULL;
		size = ext_ctrl.size;
		value = ext_ctrl.value;
		ctrl.reserved[0] = ext_ctrl.reserved[0];
		break;
	case VI_IOC_SDK_CTRL:
		user_ptr = ext_ctrl.sdk_cfg.size ? ext_ctrl.sdk_cfg.ptr : NULL;
		size = ext_ctrl.sdk_cfg.size;
		value = ext_ctrl.sdk_cfg.value;
		ctrl.reserved[1] = ext_ctrl.sdk_cfg.reserved[0];
		break;
	default:
		return OSAL_EINVAL;
	}

	if (size) {
		ctrl.ptr = osal_kmalloc(size, OSAL_GFP_KERNEL);
		if (!ctrl.ptr)
			return OSAL_ENOMEM;
		if (osal_copy_from_user(ctrl.ptr, user_ptr, size)) {
			osal_kfree(ctrl.ptr);
			return OSAL_EFAULT;
		}
	} else {
		ctrl.val = value;
	}

	ctrl.dev = ext_ctrl.sdk_cfg.dev;
	ctrl.pipe = ext_ctrl.sdk_cfg.pipe;
	ctrl.chn = ext_ctrl.sdk_cfg.chn;
	ctrl.size = size;
	ctrl.id = ext_ctrl.id;

	ret = vi_ioctl(vdev, cmd, &ctrl);

	/* write back */
	switch (cmd) {
	case VI_IOC_S_CTRL:
	case VI_IOC_G_CTRL:
		ext_ctrl.value = ctrl.val;
		break;
	case VI_IOC_SDK_CTRL:
		ext_ctrl.sdk_cfg.value = ctrl.val;
		break;
	}

	if (size && ctrl.ptr) {
		osal_copy_to_user(user_ptr, ctrl.ptr, size);
		osal_kfree(ctrl.ptr);
		ctrl.ptr = NULL;
	}

	osal_copy_to_user(arg, &ext_ctrl, sizeof(ext_ctrl));

	return ret;
}

static int vi_ioctl_s_ctrl(unsigned int cmd, void *arg, void *private_data)
{
	return _vi_core_ioctl(VI_IOC_S_CTRL, arg, private_data);
}

static int vi_ioctl_g_ctrl(unsigned int cmd, void *arg, void *private_data)
{
	return _vi_core_ioctl(VI_IOC_G_CTRL, arg, private_data);
}

static int vi_ioctl_sdk_ctrl(unsigned int cmd, void *arg, void *private_data)
{
	return _vi_core_ioctl(VI_IOC_SDK_CTRL, arg, private_data);
}

static osal_ioctl_cmd vi_ioctl_cmds[] = {
	{.cmd = VI_IOC_S_CTRL, .handler = vi_ioctl_s_ctrl},
	{.cmd = VI_IOC_G_CTRL, .handler = vi_ioctl_g_ctrl},
	{.cmd = VI_IOC_SDK_CTRL, .handler = vi_ioctl_sdk_ctrl},
};

static osal_fileops vi_fops = {
	.open = vi_open,
	.release = vi_release,
	.mmap = vi_mmap,
	.poll = vi_poll,
	.cmd_list = vi_ioctl_cmds,
	.cmd_cnt = ARRAY_SIZE(vi_ioctl_cmds),
};

static int vi_core_cb(void *dev, cb_modules_id caller, u32 cmd, void *arg)
{
	return vi_cb(dev, caller, cmd, arg);
}

static int vi_core_rm_cb(void)
{
	return base_rm_module_cb(E_MODULE_VI);
}

static int vi_core_register_cb(struct vi_dev *dev)
{
	struct base_m_cb_info reg_cb;

	reg_cb.module_id = E_MODULE_VI;
	reg_cb.dev = (void *)dev;
	reg_cb.cb = vi_core_cb;

	return base_reg_module_cb(&reg_cb);
}

static int vi_core_isr(int irq, void *priv)
{
	struct vi_dev *vdev = priv;

	vi_irq_handler(vdev);

	return OSAL_IRQ_HANDLED;
}

static int vi_core_clk_init(struct vi_core_dev *vi_dev)
{
	int ret = 0;
#ifndef CONFIG_FPGA
	u8 i = 0;
	osal_platform_device *pdev = vi_dev->pdev;

	for (i = 0; i < ARRAY_SIZE(clk_isp_name); ++i) {
		vi_dev->vdev.hw.clk_isp[i] = osal_platform_get_clk_byname(pdev, clk_isp_name[i]);
		if (vi_dev->vdev.hw.clk_isp[i] == NULL)
			vi_pr(VI_ERR, "Cannot get clk for %s\n", clk_isp_name[i]);
	}

	for (i = 0; i < ARRAY_SIZE(clk_mac_name); ++i) {
		vi_dev->vdev.hw.clk_mac[i] = osal_platform_get_clk_byname(pdev, clk_mac_name[i]);
		if (vi_dev->vdev.hw.clk_mac[i] == NULL)
			vi_pr(VI_ERR, "Cannot get clk for %s\n", clk_mac_name[i]);
	}
#endif
	return ret;
}

static void vi_core_clk_deinit(struct vi_core_dev *vi_dev)
{
#ifndef CONFIG_FPGA
	u8 i = 0;
	osal_platform_device *pdev = vi_dev->pdev;

	for (i = 0; i < ARRAY_SIZE(clk_isp_name); ++i) {
		osal_platform_put_clk(pdev, vi_dev->vdev.hw.clk_isp[i]);
		vi_dev->vdev.hw.clk_isp[i] = NULL;
	}

	for (i = 0; i < ARRAY_SIZE(clk_mac_name); ++i) {
		osal_platform_put_clk(pdev, vi_dev->vdev.hw.clk_mac[i]);
		vi_dev->vdev.hw.clk_mac[i] = NULL;
	}
#endif
}

static int vi_probe(osal_platform_device *pdev)
{
	struct vi_core_dev *vi_dev;
	struct vi_dev *vdev;
	osal_resource *res;
	int ret = 0;

	vi_dev = osal_kzalloc(sizeof(*vi_dev), OSAL_GFP_KERNEL);
	if (!vi_dev)
		return OSAL_ENOMEM;

	vi_dev->pdev = pdev;
	vdev = &vi_dev->vdev;

	/* Wire sub-device ctx pointers and vi back-pointers */
	vi_subdev_init(vdev);
	vdev->chip_ops = vi_get_chip_ops();

	/* Shared memory for proc */
	vdev->hw.shared_mem = osal_kzalloc(VI_SHARE_MEM_SIZE, OSAL_GFP_KERNEL);
	if (!vdev->hw.shared_mem) {
		ret = OSAL_ENOMEM;
		goto err_shared_mem;
	}

	/* ISP register base */
	res = osal_platform_get_resource_byname(pdev, OSAL_IORESOURCE_MEM, "isp");
	if (!res) {
		/* fallback: unnamed MEM resource index 0 */
		res = osal_platform_get_resource(pdev, OSAL_IORESOURCE_MEM, 0);
	}
	if (!res) {
		vi_pr(VI_ERR, "No memory resource defined\n");
		ret = OSAL_ENODEV;
		goto err_ioremap;
	}

	vdev->hw.reg_base = osal_devm_ioremap(pdev, res->start, osal_resource_size(res));
	if (!vdev->hw.reg_base) {
		vi_pr(VI_ERR, "ioremap failed\n");
		ret = OSAL_ENODEV;
		goto err_ioremap;
	}

	isp_reg_vbase = (uintptr_t)vdev->hw.reg_base;
	isp_reg_pbase = (u64)res->start;

	vi_pr(VI_INFO, "res-reg: start: 0x%lx, end: 0x%lx, virt-addr(%p).\n",
	      res->start, res->end, vdev->hw.reg_base);

	/* Interrupt */
	vdev->hw.irq_num = osal_platform_get_irq_byname(pdev, VI_IRQ_NAME);
	if (vdev->hw.irq_num < 0) {
		vi_pr(VI_ERR, "No IRQ resource for %s\n", VI_IRQ_NAME);
		ret = OSAL_ENODEV;
		goto err_get_irq;
	}

	/* Clock */
	ret = vi_core_clk_init(vi_dev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to init clk, err %d\n", ret);
		goto err_clk_init;
	}

	/* Register char device */
	vi_dev->dev = osal_dev_create(VI_DEV_NAME);
	if (!vi_dev->dev) {
		vi_pr(VI_ERR, "osal_dev_create fail.\n");
		ret = OSAL_ENOMEM;
		goto err_dev_register;
	}
	vi_dev->dev->fops = &vi_fops;
	vi_dev->dev->private_data = vi_dev;
	ret = osal_dev_register(vi_dev->dev);
	if (ret) {
		vi_pr(VI_ERR, "osal_dev_register fail.\n");
		goto err_dev_register;
	}

	ret = vi_create_instance(vdev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to create instance, err %d\n", ret);
		goto err_create_instance;
	}

	ret = vi_create_proc(vdev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to create proc, err %d\n", ret);
		goto err_create_proc;
	}

	ret = osal_irq_request(vdev->hw.irq_num, vi_core_isr, NULL, "vi_isr", vdev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to request irq_num(%d) ret(%d)\n",
		      vdev->hw.irq_num, ret);
		ret = OSAL_EINVAL;
		goto err_req_irq;
	}

	ret = vi_core_register_cb(vdev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to register vi cb, err %d\n", ret);
		goto err_register_cb;
	}

	osal_platform_set_drvdata(pdev, vi_dev);
	vi_pr(VI_WARN, "vi probe done\n");

	return 0;

err_register_cb:
	osal_irq_free(vdev->hw.irq_num, vdev);
err_req_irq:
	vi_destroy_proc(vdev);
err_create_proc:
	vi_destroy_instance(vdev);
err_create_instance:
	osal_dev_unregister(vi_dev->dev);
	osal_dev_destroy(vi_dev->dev);
	vi_dev->dev = NULL;
err_dev_register:
	vi_core_clk_deinit(vi_dev);
err_clk_init:
err_get_irq:
err_ioremap:
	if (vdev->hw.shared_mem)
		osal_kfree(vdev->hw.shared_mem);
err_shared_mem:
	osal_kfree(vi_dev);
	return ret;
}

static int vi_remove(osal_platform_device *pdev)
{
	int ret = 0;
	struct vi_core_dev *vi_dev = osal_platform_get_drvdata(pdev);
	struct vi_dev *vdev;

	if (!vi_dev) {
		vi_pr(VI_ERR, "VI device is not initialized!\n");
		return OSAL_EINVAL;
	}

	vdev = &vi_dev->vdev;

	ret = vi_destroy_instance(vdev);
	if (ret)
		vi_pr(VI_ERR, "Failed to destroy instance, err %d\n", ret);

	ret = vi_core_rm_cb();
	if (ret)
		vi_pr(VI_ERR, "Failed to rm vi cb, err %d\n", ret);

	vi_destroy_proc(vdev);

	osal_irq_free(vdev->hw.irq_num, vdev);

	if (vdev->hw.shared_mem) {
		osal_kfree(vdev->hw.shared_mem);
		vdev->hw.shared_mem = NULL;
	}

	osal_dev_unregister(vi_dev->dev);
	osal_dev_destroy(vi_dev->dev);
	vi_dev->dev = NULL;

	vi_core_clk_deinit(vi_dev);

	osal_kfree(vi_dev);
	osal_platform_set_drvdata(pdev, NULL);

	vi_pr(VI_WARN, "vi remove done\n");
	return 0;
}

static int vi_suspend_cb(void *private_data)
{
	struct vi_core_dev *dev = (struct vi_core_dev *)private_data;
	int ret;

	if (!dev) {
		vi_pr(VI_ERR, "VI device is not initialized!\n");
		return OSAL_EINVAL;
	}

	osal_atomic_set(&dev->vdev.state, E_STATE_SUSPEND);

	ret = vi_suspend(&dev->vdev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to suspend vi, err %d\n", ret);
		goto err_suspend;
	}

	_vi_clk_ctrl(dev, false);
	vi_pr(VI_INFO, "-\n");

	return 0;

err_suspend:
	vi_resume(&dev->vdev);
	osal_atomic_set(&dev->vdev.state, E_STATE_DEFAULT);
	return ret;
}

static int vi_resume_cb(void *private_data)
{
	struct vi_core_dev *dev = (struct vi_core_dev *)private_data;
	int ret;

	if (!dev) {
		vi_pr(VI_ERR, "VI device is not initialized!\n");
		return OSAL_EINVAL;
	}

	_vi_clk_ctrl(dev, true);

	ret = vi_resume(&dev->vdev);
	if (ret) {
		vi_pr(VI_ERR, "Failed to resume vi, err %d\n", ret);
		return ret;
	}

	vi_pr(VI_INFO, "-\n");
	osal_atomic_set(&dev->vdev.state, E_STATE_DEFAULT);

	return 0;
}

static osal_pmops vi_pm_ops = {
	.pm_suspend = vi_suspend_cb,
	.pm_resume = vi_resume_cb,
};

static osal_platform_driver vi_driver = {
	.name = VI_DRV_NAME,
	.probe = vi_probe,
	.remove = vi_remove,
	.pmops = &vi_pm_ops,
	.of_match_table = VI_MATCH_DTS,
	.resource_table = vi_resource_table,
	.resource_count = ARRAY_SIZE(vi_resource_table),
};

osal_module_platform_driver(vi_driver, 5);
OSAL_MODULE_DESCRIPTION("Cvitek video input driver");
OSAL_MODULE_LICENSE("GPL");

#ifdef CONFIG_KERNEL_RHINO

static int vi_event_wait_cond(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;

	return !osal_list_empty(&vdev->event_q.list);
}

static int vi_dbg_wait_cond(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;

	if (osal_atomic_read(&vdev->isp_dbg_flag)) {
		osal_atomic_set(&vdev->isp_dbg_flag, 0);
		return 1;
	}

	return 0;
}

int driver_vi_poll_event(void)
{
	osal_platform_device *pdev;
	struct vi_core_dev *ndev;

	pdev = (osal_platform_device *)vi_driver.private_data;
	if (!pdev)
		return OSAL_ENODEV;

	ndev = osal_platform_get_drvdata(pdev);
	if (!ndev)
		return OSAL_ENODEV;

	return osal_wait_timeout_interruptible(&ndev->vdev.isp_event_wait_q,
					       vi_event_wait_cond,
					       &ndev->vdev, 1000);
}

int driver_vi_poll_dbg(void)
{
	osal_platform_device *pdev;
	struct vi_core_dev *ndev;

	pdev = (osal_platform_device *)vi_driver.private_data;
	if (!pdev)
		return OSAL_ENODEV;

	ndev = osal_platform_get_drvdata(pdev);
	if (!ndev)
		return OSAL_ENODEV;

	return osal_wait_uninterruptible(&ndev->vdev.isp_dbg_wait_q,
					 vi_dbg_wait_cond,
					 &ndev->vdev);
}

int driver_vi_open(void)
{
	osal_platform_device *pdev;
	struct vi_core_dev *ndev;

	pdev = (osal_platform_device *)vi_driver.private_data;
	if (!pdev)
		return OSAL_ENODEV;

	ndev = osal_platform_get_drvdata(pdev);
	if (!ndev || !ndev->dev || !ndev->dev->fops->open)
		return OSAL_ENODEV;

	return ndev->dev->fops->open(ndev->dev->private_data);
}

int driver_vi_release(void)
{
	osal_platform_device *pdev;
	struct vi_core_dev *ndev;

	pdev = (osal_platform_device *)vi_driver.private_data;
	if (!pdev)
		return OSAL_ENODEV;

	ndev = osal_platform_get_drvdata(pdev);
	if (!ndev || !ndev->dev || !ndev->dev->fops->release)
		return OSAL_ENODEV;

	return ndev->dev->fops->release(ndev->dev->private_data);
}

long driver_vi_ioctl(unsigned int cmd, unsigned long arg)
{
	unsigned int i;
	osal_platform_device *pdev;
	struct vi_core_dev *ndev;
	int ret;

	if (!cmd) {
		vi_pr(VI_ERR, "cmd is null\n");
		return OSAL_EINVAL;
	}

	pdev = (osal_platform_device *)vi_driver.private_data;
	if (!pdev)
		return OSAL_ENODEV;

	ndev = osal_platform_get_drvdata(pdev);
	if (!ndev)
		return OSAL_ENODEV;

	if (!osal_atomic_read(&ndev->dev_open_cnt)) {
		ret = driver_vi_open();
		if (ret)
			return ret;
	}

	for (i = 0; i < vi_fops.cmd_cnt; i++) {
		if (vi_fops.cmd_list[i].cmd == cmd)
			return vi_fops.cmd_list[i].handler(cmd, (void *)arg, ndev);
	}

	return OSAL_EINVAL;
}

static void set_vi_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		osal_printk("Set vi_log_lv, (%d) -> (%d).\n", vi_log_lv, level);
		vi_log_lv = level;
	} else {
		osal_printk("vi_log_lv = %d.\n", vi_log_lv);
	}
}

ALIOS_CLI_CMD_REGISTER(set_vi_log_level, vi_log_lv, set vi_log_lv);

static void set_patgen_vblanking_cmd(int32_t argc, char **argv)
{
	if (argc == 2) {
		patgen_vblanking = atoi(argv[1]);
	} else {
		osal_printk("Usage: patgen_vblanking [num] eg: patgen_vblanking 120.\n");
	}

	osal_printk("patgen_vblanking(%d).\n", patgen_vblanking);
}

ALIOS_CLI_CMD_REGISTER(set_patgen_vblanking_cmd, patgen_vblanking, set patgen_vblanking);

#endif
