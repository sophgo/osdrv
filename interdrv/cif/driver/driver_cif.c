#include "osal.h"
#include "cif_comm.h"
#include "driver_cif.h"
#include "cif.h"
#include "cif_ioctl.h"
#include "cif_cb.h"
#include "cif_resource.h"
#include "snsr_cb.h"

static const char *const cif_irq_name[MAX_LINK_NUM] = {
	CIF_IRQ_NAME_MAC0,
	CIF_IRQ_NAME_MAC1,
};

static const char *const cif_reg_mac_name[MAX_LINK_NUM] = {
	CIF_RES_NAME_MAC0,
	CIF_RES_NAME_MAC1,
};

static const char *const cif_reg_wrap_name = CIF_RES_NAME_WRAP0;

/* Module parameter for max MAC clock (MHz), tiered to 150/300/600/900 */
static unsigned int max_mac_clk = 900;
osal_module_param(max_mac_clk, uint, 0644);

struct cif_dev *g_cif_pdev;

/* ======================== callback ======================== */

static int cif_core_cb(void *dev, enum _cb_modules_id caller, u32 cmd, void *arg)
{
	struct cif_dev *vdev = (struct cif_dev *)dev;
	int rc = -1;

	switch (cmd) {
	case CIF_CB_GET_CIF_ATTR:
	{
		struct cif_attr_s *cif_attr = (struct cif_attr_s *)arg;
		struct cif_param *param = &vdev->link[cif_attr->devno].param;
		struct combo_dev_attr_s *rx_attr = &vdev->link[cif_attr->devno].attr;

		if (param->type == CIF_TYPE_CSI && param->hdr_en) {
			struct param_csi *csi = &param->cfg.csi;
			cif_attr->stagger_vsync = (csi->hdr_mode == CSI_HDR_MODE_VC);
		} else {
			cif_attr->stagger_vsync = 0;
		}

		osal_memcpy(&cif_attr->img_size, &rx_attr->img_size, sizeof(struct img_size_s));

		rc = 0;
		break;
	}
	case CIF_CB_RESET_LVDS:
		break;
	default:
		break;
	}

	return rc;
}

static int cif_core_register_cb(struct cif_dev *dev)
{
	struct base_m_cb_info reg_cb;

	reg_cb.module_id	= E_MODULE_CIF;
	reg_cb.dev			= (void *)dev;
	reg_cb.cb			= cif_core_cb;

	return base_reg_module_cb(&reg_cb);
}

static int cif_core_rm_cb(void)
{
	return base_rm_module_cb(E_MODULE_CIF);
}

/* ======================== ISR ======================== */

static int cif_isr(int irq, void *_link)
{
	struct link *link = (struct link *)_link;
	struct cif_ctx *ctx = &link->cif_ctx;

	if (cif_check_csi_int_sts(ctx, CIF_INT_STS_ECC_ERR_MASK))
		link->sts_csi.errcnt_ecc++;
	if (cif_check_csi_int_sts(ctx, CIF_INT_STS_CRC_ERR_MASK))
		link->sts_csi.errcnt_crc++;
	if (cif_check_csi_int_sts(ctx, CIF_INT_STS_WC_ERR_MASK))
		link->sts_csi.errcnt_wc++;
	if (cif_check_csi_int_sts(ctx, CIF_INT_STS_HDR_ERR_MASK))
		link->sts_csi.errcnt_hdr++;
	if (cif_check_csi_int_sts(ctx, CIF_INT_STS_FIFO_FULL_MASK))
		link->sts_csi.fifo_full++;

	if (link->sts_csi.errcnt_ecc > 0xFFFF ||
		link->sts_csi.errcnt_crc > 0xFFFF ||
		link->sts_csi.errcnt_hdr > 0xFFFF ||
		link->sts_csi.fifo_full > 0xFFFF ||
		link->sts_csi.errcnt_wc > 0xFFFF) {

		cif_mask_csi_int_sts(ctx, 0x1F);
		TRACE_CIF(DBG_ERR, "mask the interrupt since err cnt is full\n");
		TRACE_CIF(DBG_ERR, "ecc = %u, crc = %u, wc = %u, hdr = %u, fifo_full = %u\n",
				link->sts_csi.errcnt_ecc,
				link->sts_csi.errcnt_crc,
				link->sts_csi.errcnt_wc,
				link->sts_csi.errcnt_hdr,
				link->sts_csi.fifo_full);
	}

	cif_clear_csi_int_sts(ctx);
	return OSAL_IRQ_HANDLED;
}

void i2c_write(struct isp_i2c_data *i2c_data, unsigned short reg_addr, unsigned short data)
{
	i2c_data->reg_addr = reg_addr;
	i2c_data->data = data;
	vi_sys_cmm_cb_i2c(CVI_SNS_I2C_WRITE, (void *)i2c_data);
}

void sensor_standby_restart(struct cif_dev *dev, uint32_t devno, bool enable)
{
	int i;
	struct isp_i2c_data *i2c_data;
	struct sns_ctrl_info *sns_ctrl_info = &dev->link[devno].attr.sns_resume_i2c_info;
	i2c_data = osal_kzalloc(sizeof(struct isp_i2c_data), OSAL_GFP_KERNEL);
	if (!i2c_data) {
		TRACE_CIF(DBG_ERR, "i2c_data kzalloc failed\n");
		return;
	}

	i2c_data->i2c_dev = sns_ctrl_info->i2c_base_info.i2c_dev;
	i2c_data->dev_addr = sns_ctrl_info->i2c_base_info.dev_addr;
	i2c_data->addr_bytes = sns_ctrl_info->i2c_base_info.addr_bytes;
	i2c_data->data_bytes = sns_ctrl_info->i2c_base_info.data_bytes;
	if (enable) {
		for (i = 0; i < sns_ctrl_info->i2c_base_info.resume_seq_length; i++) {
			i2c_write(i2c_data, sns_ctrl_info->sns_resume_info[i].addr,
				sns_ctrl_info->sns_resume_info[i].data);
		}
	} else {
		for (i = 0; i < sns_ctrl_info->i2c_base_info.suspend_seq_length; i++) {
			i2c_write(i2c_data, sns_ctrl_info->sns_suspend_info[i].addr,
				sns_ctrl_info->sns_suspend_info[i].data);
		}
	}
	osal_kfree(i2c_data);
	i2c_data = NULL;
}

/* ======================== proc ======================== */

static int cif_proc_read(osal_proc_entry *entry)
{
	proc_cif_show(entry);
	return 0;
}

static int cif_proc_create(struct cif_dev *dev)
{
	osal_proc_entry *entry;

	entry = osal_create_proc_entry(CIF_PROC_NAME, NULL);
	if (entry == NULL)
		return -1;
	entry->read = cif_proc_read;
	entry->private_data = dev;
	return 0;
}

static void cif_proc_remove(struct cif_dev *dev)
{
	osal_remove_proc_entry(CIF_PROC_NAME, NULL);
}

/* ======================== PM ======================== */

static int cif_pm_suspend(void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	int i;

	if (!dev) {
		TRACE_CIF(DBG_INFO, "cif invalid suspend param\n");
		return 0;
	}


	for (i = 0; i < MAX_LINK_NUM; i++) {
		dev->is_mac_on[i] = dev->link[i].is_on;
		dev->saved_attr[i] = dev->link[i].attr;
		if (dev->is_mac_on[i]) {
			sensor_standby_restart(dev, i, 0);
			cif_enable_snsr_clk(dev, i, 0);
			cif_reset_mipi(dev, i);
		}
	}
	cif_proc_remove(dev);
	TRACE_CIF(DBG_INFO, "cif suspend end\n");
	return 0;
}

static int cif_pm_resume(void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	int i;

	if (!dev)
		return 0;

	cif_proc_create(dev);
	for (i = 0; i < MAX_LINK_NUM; i++) {
		dev->link[i].attr = dev->saved_attr[i];
		if (dev->is_mac_on[i]) {
			cif_set_dev_attr(dev, &dev->link[i].attr);
			cif_enable_snsr_clk(dev, i, 1);
			sensor_standby_restart(dev, i, 1);
		}
	}

	TRACE_CIF(DBG_INFO, "cif resume end\n");
	return 0;
}

static osal_pmops cif_pm_ops = {
	.pm_suspend = cif_pm_suspend,
	.pm_resume  = cif_pm_resume,
};

/* ========================9 probe / remove ======================== */

static osal_fileops cif_fops;

static int cif_probe(osal_platform_device *pdev)
{
	struct cif_dev *dev;
	int i, ret;
	struct link *link;

	TRACE_CIF(DBG_INFO, "cif probe enter\n");

	dev = osal_kzalloc(sizeof(*dev), OSAL_GFP_KERNEL);
	if (!dev)
		return OSAL_ENOMEM;

	g_cif_pdev = dev;
	dev->pdev = pdev;

	/* create osal character device */
	dev->osal_dev_cif = osal_dev_create(MIPI_RX_DEV_NAME);
	if (!dev->osal_dev_cif) {
		TRACE_CIF(DBG_ERR, "osal_dev_create fail.\n");
		ret = OSAL_ENOMEM;
		goto err_free_dev;
	}

	cif_fops.cmd_list = (osal_ioctl_cmd *)cif_ioctl_get_cmd();
	cif_fops.cmd_cnt = cif_ioctl_get_cmd_cnt();
	dev->osal_dev_cif->fops = &cif_fops;
	dev->osal_dev_cif->private_data = dev;

	ret = osal_dev_register(dev->osal_dev_cif);
	if (ret) {
		TRACE_CIF(DBG_ERR, "osal_dev_register fail.\n");
		goto err_destroy_dev;
	}

	/* initialize locks */
	osal_spin_lock_init(&dev->lock);
	osal_mutex_init(&dev->mutex);

#ifndef FPGA_TESTING
	/* Clock initialization — DTS clock-names: clk_cam[0..2], clk_sys_2,
	 * clk_mipimpll, clk_disppll, clk_fpll */
	dev->clk_cam[0].clk_o = osal_platform_get_clk_byname(pdev, "clk_cam[0]");
	dev->clk_cam[1].clk_o = osal_platform_get_clk_byname(pdev, "clk_cam[1]");
	dev->clk_cam[2].clk_o = osal_platform_get_clk_byname(pdev, "clk_cam[2]");
	dev->vip_sys2.clk_o   = osal_platform_get_clk_byname(pdev, "clk_sys_2");
	dev->clk_mipimpll.clk_o = osal_platform_get_clk_byname(pdev, "clk_mipimpll");
	dev->clk_disppll.clk_o  = osal_platform_get_clk_byname(pdev, "clk_disppll");
	dev->clk_fpll.clk_o     = osal_platform_get_clk_byname(pdev, "clk_fpll");
#endif

	/* map register base addresses from DTS via osal — loop for multi-MAC */
	{
		void *mac_base[MAX_LINK_NUM] = {};
		void *wrap_base = NULL;

		wrap_base = osal_devm_ioremap_resource_byname(pdev, cif_reg_wrap_name);
		if (!wrap_base) {
			TRACE_CIF(DBG_ERR, "ioremap %s failed\n", cif_reg_wrap_name);
			ret = OSAL_ENODEV;
			goto err_destroy_dev;
		}

		/* Set ctx pointers to the chip-level offset tables first,
		 * then cif_set_base_addr() will patch the values
		 * from physical offsets to ioremap'd virtual addresses. */
		for (i = 0; i < MAX_LINK_NUM; i++) {
			struct cif_ctx *ctx = &dev->link[i].cif_ctx;
			ctx->mac_phys_regs = cif_get_mac_phys_reg_bases(i);
			ctx->wrap_phys_regs = cif_get_wrap_phys_reg_bases(i);
		}

		for (i = 0; i < MAX_LINK_NUM; ++i) {
			if (!cif_reg_mac_name[i])
				break;
			mac_base[i] = osal_devm_ioremap_resource_byname(pdev, cif_reg_mac_name[i]);
			if (!mac_base[i]) {
				TRACE_CIF(DBG_ERR, "ioremap %s failed\n", cif_reg_mac_name[i]);
				ret = OSAL_ENODEV;
				goto err_destroy_dev;
			}
			cif_set_base_addr(i, mac_base[i], wrap_base);
		}
	}

	/* init pad_ctrl (optional — cv190x has no pad_ctrl in DTS) */
	dev->pad_ctrl = osal_devm_ioremap_resource_byname(pdev, CIF_RES_NAME_PAD_CTRL);
	/* pad_ctrl may be NULL if DTS has no "pad_ctrl" reg — that's OK */

	/* map MCLK_GEN register base (sensor clock PLL control) */
	dev->mclk_gen_base = osal_devm_ioremap_resource_byname(pdev, CIF_RES_NAME_MCLK_GEN);
	if (!dev->mclk_gen_base)
		TRACE_CIF(DBG_ERR, "ioremap mclk_gen failed (non-fatal for FPGA)\n");

	/* Init max mac clock (tiered from module parameter) */
	if (max_mac_clk <= 150)
		dev->max_mac_clk = 150;
	else if (max_mac_clk <= 300)
		dev->max_mac_clk = 300;
	else if (max_mac_clk <= 600)
		dev->max_mac_clk = 600;
	else
		dev->max_mac_clk = 900;

	/* request IRQ from DTS via osal */
	for (i = 0; i < MAX_LINK_NUM; ++i) {
		int irq;

		link = &dev->link[i];
		if (!cif_irq_name[i]) {
			/* No IRQ for this link (e.g. cv190x has 2 MACs, MAX_LINK_NUM=3) */
			link->irq_num = -1;
			continue;
		}
		irq = osal_platform_get_irq_byname(pdev, cif_irq_name[i]);
		if (irq < 0) {
			TRACE_CIF(DBG_ERR, "No IRQ resource for %s\n", cif_irq_name[i]);
			ret = OSAL_ENODEV;
			goto err_irq_free;
		}
		link->irq_num = irq;
		ret = osal_irq_request(link->irq_num, cif_isr, NULL, cif_irq_name[i], (void *)link);
		if (ret < 0) {
			TRACE_CIF(DBG_ERR, "request irq-%d fail\n", link->irq_num);
			goto err_irq_free;
		}
		link->cif_ctx.mac_num = i;
	}

	/* register module callback */
	if (cif_core_register_cb(dev)) {
		TRACE_CIF(DBG_ERR, "Failed to register cif cb\n");
		goto err_irq_free;
	}

	osal_platform_set_drvdata(pdev, dev);

	cif_proc_create(dev);

	TRACE_CIF(DBG_INFO, "cif probe done\n");
	return 0;

err_irq_free:
	for (i = 0; i < MAX_LINK_NUM; ++i) {
		if (dev->link[i].irq_num > 0)
			osal_irq_free(dev->link[i].irq_num, NULL);
	}
	osal_dev_unregister(dev->osal_dev_cif);
err_destroy_dev:
	osal_dev_destroy(dev->osal_dev_cif);
err_free_dev:
	osal_kfree(dev);
	g_cif_pdev = NULL;
	return ret;
}

static int cif_remove(osal_platform_device *pdev)
{
	struct cif_dev *dev = g_cif_pdev;
	int i;

	if (!dev)
		return 0;

	cif_proc_remove(dev);

	if (cif_core_rm_cb())
		TRACE_CIF(DBG_ERR, "Failed to rm cif cb\n");

	for (i = 0; i < MAX_LINK_NUM; ++i) {
		if (dev->link[i].irq_num > 0)
			osal_irq_free(dev->link[i].irq_num, NULL);
	}

	osal_dev_unregister(dev->osal_dev_cif);
	osal_dev_destroy(dev->osal_dev_cif);
	osal_kfree(dev);
	g_cif_pdev = NULL;

	TRACE_CIF(DBG_INFO, "cif remove done\n");
	return 0;
}

/* ======================== platform driver ======================== */

static osal_platform_driver cif_driver = {
	.name           = MIPI_RX_DEV_NAME,
	.probe          = cif_probe,
	.remove         = cif_remove,
	.pmops          = &cif_pm_ops,
	.of_match_table = "cvitek,cif",
	.resource_table = cif_resource_table,
	.resource_count = ARRAY_SIZE(cif_resource_table),
};

osal_module_platform_driver(cif_driver, 5);

OSAL_MODULE_DESCRIPTION("Cvitek Camera Interface Driver");
OSAL_MODULE_LICENSE("GPL");
