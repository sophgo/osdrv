#include "osal.h"
#include "osal_ioctl.h"
#include "cif_ioctl.h"
#include "cif_comm.h"
#include "cif.h"
#include "base_ctx.h"

extern struct cif_dev *g_cif_pdev;

static int cif_ioctl_set_dev_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct combo_dev_attr_s attr;

	CHECK_IOCTL_CMD(cmd, struct combo_dev_attr_s);
	if (osal_copy_from_user(&attr, arg, sizeof(attr)))
		return OSAL_EINVAL;
	return cif_set_dev_attr(dev, &attr);
}

static int cif_ioctl_set_output_clk_edge(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct clk_edge_s clk;

	CHECK_IOCTL_CMD(cmd, struct clk_edge_s);
	if (osal_copy_from_user(&clk, arg, sizeof(clk)))
		return OSAL_EINVAL;
	return cif_set_output_clk_edge(dev, &clk);
}

static int cif_ioctl_reset_mipi(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	uint32_t devno;

	CHECK_IOCTL_CMD(cmd, uint32_t);
	if (osal_copy_from_user(&devno, arg, sizeof(devno)))
		return OSAL_EINVAL;
	return cif_reset_mipi(dev, devno);
}

static int cif_ioctl_set_crop_top(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct crop_top_s crop;

	CHECK_IOCTL_CMD(cmd, struct crop_top_s);
	if (osal_copy_from_user(&crop, arg, sizeof(crop)))
		return OSAL_EINVAL;
	return cif_set_crop_top(dev, &crop);
}

static int cif_ioctl_set_crop_window(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct cif_crop_win_s win;

	CHECK_IOCTL_CMD(cmd, struct cif_crop_win_s);
	if (osal_copy_from_user(&win, arg, sizeof(win)))
		return OSAL_EINVAL;
	return cif_set_windowing(dev, &win);
}

static int cif_ioctl_set_wdr_manual(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct manual_wdr_s wdr_manu;

	CHECK_IOCTL_CMD(cmd, struct manual_wdr_s);
	if (osal_copy_from_user(&wdr_manu, arg, sizeof(wdr_manu)))
		return OSAL_EINVAL;
	return cif_set_wdr_manual(dev, &wdr_manu);
}

#ifdef SUBLVDS_IF
static int cif_ioctl_set_lvds_fp_vs(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct vsync_gen_s vsync;

	CHECK_IOCTL_CMD(cmd, struct vsync_gen_s);
	if (osal_copy_from_user(&vsync, arg, sizeof(vsync)))
		return OSAL_EINVAL;
	return cif_set_lvds_fp_vs(dev, &vsync);
}
#endif

static int cif_ioctl_reset_sensor(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	sns_rst_config rst_config;

	CHECK_IOCTL_CMD(cmd, sns_rst_config);
	if (osal_copy_from_user(&rst_config, arg, sizeof(rst_config)))
		return OSAL_EINVAL;
	return cif_reset_snsr_gpio(dev, &rst_config, 1);
}

static int cif_ioctl_unreset_sensor(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	sns_rst_config rst_config;

	CHECK_IOCTL_CMD(cmd, sns_rst_config);
	if (osal_copy_from_user(&rst_config, arg, sizeof(rst_config)))
		return OSAL_EINVAL;
	return cif_reset_snsr_gpio(dev, &rst_config, 0);
}

static int cif_ioctl_enable_sensor_clock(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	uint32_t devno;

	CHECK_IOCTL_CMD(cmd, uint32_t);
	if (osal_copy_from_user(&devno, arg, sizeof(devno)))
		return OSAL_EINVAL;
	return cif_enable_snsr_clk(dev, devno, 1);
}

static int cif_ioctl_disable_sensor_clock(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	uint32_t devno;

	CHECK_IOCTL_CMD(cmd, uint32_t);
	if (osal_copy_from_user(&devno, arg, sizeof(devno)))
		return OSAL_EINVAL;
	return cif_enable_snsr_clk(dev, devno, 0);
}

#ifdef SUBLVDS_IF
static int cif_ioctl_reset_lvds(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	uint32_t devno;

	CHECK_IOCTL_CMD(cmd, uint32_t);
	if (osal_copy_from_user(&devno, arg, sizeof(devno)))
		return OSAL_EINVAL;
	return cif_reset_lvds(dev, devno);
}
#endif

static int cif_ioctl_get_cif_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct cif_attr_s cif_attr;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct cif_attr_s);
	if (osal_copy_from_user(&cif_attr, arg, sizeof(cif_attr)))
		return OSAL_EINVAL;
	ret = cif_get_cif_attr(dev, &cif_attr);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cif_attr, sizeof(cif_attr)))
		return OSAL_EINVAL;
	return 0;
}

#if defined(BT601_IF) || defined(BT656_IF) || defined(BT1120_IF)
static int cif_ioctl_set_bt_fmt_out(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct bt_fmt_out_s bt_fmt;

	CHECK_IOCTL_CMD(cmd, struct bt_fmt_out_s);
	if (osal_copy_from_user(&bt_fmt, arg, sizeof(bt_fmt)))
		return OSAL_EINVAL;
	return cif_bt_fmt_out(dev, &bt_fmt);
}
#endif

static int cif_ioctl_set_sensor_clock(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct mclk_pll_s mclk;

	CHECK_IOCTL_CMD(cmd, struct mclk_pll_s);
	if (osal_copy_from_user(&mclk, arg, sizeof(mclk)))
		return OSAL_EINVAL;

	if (mclk.cam >= MAX_LINK_NUM)
		return OSAL_EINVAL;
	if (mclk.cam < MAX_CAM_CLK_NUM) {
		snsr_mclk[mclk.cam] = mclk.freq;
	} else {
		TRACE_CIF(DBG_ERR, "cam clk out of max clk list.\n");
	}

	return _cif_enable_snsr_clk(dev, mclk.cam, mclk.freq != CAMPLL_FREQ_NONE);
}

static int cif_ioctl_set_max_mac_clock(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	uint32_t max_mac_clk;

	CHECK_IOCTL_CMD(cmd, uint32_t);
	if (osal_copy_from_user(&max_mac_clk, arg, sizeof(max_mac_clk)))
		return OSAL_EINVAL;

	dev->max_mac_clk = max_mac_clk;

	if (dev->max_mac_clk <= 400)
		dev->max_mac_clk = 396;
	else if (dev->max_mac_clk <= 500)
		dev->max_mac_clk = 500;
	else
		dev->max_mac_clk = 594;

	return 0;
}

static int cif_ioctl_set_yuv_swap(unsigned int cmd, void *arg, void *private_data)
{
	struct cif_dev *dev = (struct cif_dev *)private_data;
	struct cif_yuv_swap_s swap;
	struct cif_ctx *ctx;

	CHECK_IOCTL_CMD(cmd, struct cif_yuv_swap_s);
	if (osal_copy_from_user(&swap, arg, sizeof(swap)))
		return OSAL_EINVAL;
	ctx = &dev->link[swap.devno].cif_ctx;

	return cif_swap_yuv(ctx, swap.uv_swap, swap.yc_swap);
}

static osal_ioctl_cmd cif_cmd_list[] = {
	{ MIPI_SET_DEV_ATTR, cif_ioctl_set_dev_attr },
	{ MIPI_SET_OUTPUT_CLK_EDGE, cif_ioctl_set_output_clk_edge },
	{ MIPI_RESET_MIPI, cif_ioctl_reset_mipi },
	{ MIPI_SET_CROP_TOP, cif_ioctl_set_crop_top },
	{ MIPI_SET_CROP_WINDOW, cif_ioctl_set_crop_window },
	{ MIPI_SET_WDR_MANUAL, cif_ioctl_set_wdr_manual },
#ifdef SUBLVDS_IF
	{ MIPI_SET_LVDS_FP_VS, cif_ioctl_set_lvds_fp_vs },
	{ MIPI_RESET_LVDS, cif_ioctl_reset_lvds },
	{ CIF_CB_RESET_LVDS, cif_ioctl_reset_lvds },
#endif
	{ MIPI_RESET_SENSOR, cif_ioctl_reset_sensor },
	{ MIPI_UNRESET_SENSOR, cif_ioctl_unreset_sensor },
	{ MIPI_ENABLE_SENSOR_CLOCK, cif_ioctl_enable_sensor_clock },
	{ MIPI_DISABLE_SENSOR_CLOCK, cif_ioctl_disable_sensor_clock },
	{ MIPI_GET_CIF_ATTR, cif_ioctl_get_cif_attr },
	{ CIF_CB_GET_CIF_ATTR, cif_ioctl_get_cif_attr },
#if defined(BT601_IF) || defined(BT656_IF) || defined(BT1120_IF)
	{ MIPI_SET_BT_FMT_OUT, cif_ioctl_set_bt_fmt_out },
#endif
	{ MIPI_SET_SENSOR_CLOCK, cif_ioctl_set_sensor_clock },
	{ MIPI_SET_MAX_MAC_CLOCK, cif_ioctl_set_max_mac_clock },
	{ MIPI_SET_YUV_SWAP, cif_ioctl_set_yuv_swap },
};

const osal_ioctl_cmd *cif_ioctl_get_cmd(void)
{
	return cif_cmd_list;
}

int cif_ioctl_get_cmd_cnt(void)
{
	return ARRAY_SIZE(cif_cmd_list);
}
