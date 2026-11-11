#include "osal.h"
#include "vpss_debug.h"
#include "vpss_driver.h"
#include "vpss_sdk_layer.h"
#include "vpss_rgn_ctrl.h"
#include "vpss_uapi.h"
#include "comm_errno.h"
#include "base_cb.h"
#include "venc_cb.h"
#include "comm_math.h"

static inline struct vpss_drv_dev *_get_drv_dev(void *private_data)
{
	return private_data;
}

/*
 * VPSS only needs to wait for VENC routes that own online SBM state. Frame
 * routes submit ordinary buffers and do not create an upstream lifetime
 * dependency. Keep stop_vpss clear: this ioctl is already in the VPSS stop
 * path and a nested stop would deadlock on the group lock.
 */
static int vpss_drain_venc_before_stop(vpss_grp grp_id, vpss_chn chn_id)
{
	struct venc_pipeline_stop_info info = {
		.vpss_grp = grp_id,
		.vpss_chn = chn_id,
		.stop_vpss = 0,
	};
	struct base_exe_m_cb exe_cb = {
		.callee = E_MODULE_VCODEC,
		.caller = E_MODULE_VPSS,
		.cmd_id = VENC_CB_PIPELINE_STOP,
		.data = &info,
	};
	int ret;

	TRACE_VPSS(DBG_INFO, "reverse VENC drain enter grp(%d) chn(%d)\n",
		grp_id, chn_id);
	ret = base_exe_module_cb(&exe_cb);

	if (ret != 0)
		TRACE_VPSS(DBG_ERR,
			"SBM pipeline drain unavailable, keep VPSS grp(%d) chn(%d) ret(%d)\n",
			grp_id, chn_id, ret);
	else
		TRACE_VPSS(DBG_INFO, "reverse VENC SBM drain done grp(%d) chn(%d)\n",
			grp_id, chn_id);

	return ret;
}

static int vpss_ctrl_set_mode(unsigned int cmd, void *arg, void *private_data)
{
	vpss_mode_s cfg;

	CHECK_IOCTL_CMD(cmd, vpss_mode_s);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_mode(&cfg, _get_drv_dev(private_data));
}

static int vpss_ctrl_get_mode(unsigned int cmd, void *arg, void *private_data)
{
	vpss_mode_s cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, vpss_mode_s);
	ret = vpss_get_mode(&cfg, _get_drv_dev(private_data));
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_mod_param(unsigned int cmd, void *arg, void *private_data)
{
	vpss_mod_param_s cfg;

	CHECK_IOCTL_CMD(cmd, vpss_mod_param_s);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_mod_param(&cfg, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_mod_param(unsigned int cmd, void *arg, void *private_data)
{
	vpss_mod_param_s cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, vpss_mod_param_s);
	ret = vpss_get_mod_param(&cfg, &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_get_avail_group(unsigned int cmd, void *arg, void *private_data)
{
	vpss_grp grp_id;

	CHECK_IOCTL_CMD(cmd, vpss_grp);
	grp_id = vpss_get_available_grp(&_get_drv_dev(private_data)->ctx);
	if (osal_copy_to_user(arg, &grp_id, sizeof(grp_id)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_create_group(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_grp_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_grp_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_create_grp(cfg.vpss_grp, &cfg.grp_attr, _get_drv_dev(private_data));
}

static int vpss_ctrl_destroy_group(unsigned int cmd, void *arg, void *private_data)
{
	vpss_grp grp_id;
	int ret;

	CHECK_IOCTL_CMD(cmd, vpss_grp);
	if (osal_copy_from_user(&grp_id, arg, sizeof(grp_id)))
		return OSAL_EINVAL;
	ret = vpss_drain_venc_before_stop(grp_id, VENC_PIPELINE_STOP_ALL_CHN);
	if (ret)
		return ret;
	return vpss_destroy_grp(grp_id, _get_drv_dev(private_data));
}

static int vpss_ctrl_start_group(unsigned int cmd, void *arg, void *private_data)
{
	vpss_grp grp_id;

	CHECK_IOCTL_CMD(cmd, vpss_grp);
	if (osal_copy_from_user(&grp_id, arg, sizeof(grp_id)))
		return OSAL_EINVAL;
	return vpss_start_grp(grp_id, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_stop_group(unsigned int cmd, void *arg, void *private_data)
{
	vpss_grp grp_id;
	int ret;

	CHECK_IOCTL_CMD(cmd, vpss_grp);
	if (osal_copy_from_user(&grp_id, arg, sizeof(grp_id)))
		return OSAL_EINVAL;
	ret = vpss_drain_venc_before_stop(grp_id, VENC_PIPELINE_STOP_ALL_CHN);
	if (ret)
		return ret;
	return vpss_stop_grp(grp_id, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_reset_group(unsigned int cmd, void *arg, void *private_data)
{
	vpss_grp grp_id;

	CHECK_IOCTL_CMD(cmd, vpss_grp);
	if (osal_copy_from_user(&grp_id, arg, sizeof(grp_id)))
		return OSAL_EINVAL;
	return vpss_reset_grp(grp_id, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_grp_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_grp_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_grp_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_grp_attr(cfg.vpss_grp, &cfg.grp_attr, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_grp_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_grp_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_grp_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_grp_attr(cfg.vpss_grp, &cfg.grp_attr, &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_grp_crop(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_grp_crop_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_grp_crop_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_grp_crop(cfg.vpss_grp, &cfg.crop_info, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_grp_crop(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_grp_crop_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_grp_crop_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_grp_crop(cfg.vpss_grp, &cfg.crop_info, &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_get_grp_frame(unsigned int cmd, void *arg, void *private_data)
{
	return ERR_VPSS_NOT_SUPPORT;
}

static int vpss_ctrl_set_release_grp_frame(unsigned int cmd, void *arg, void *private_data)
{
	return ERR_VPSS_NOT_SUPPORT;
}

static int vpss_ctrl_send_frame(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_snd_frm_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_snd_frm_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_send_frame(cfg.vpss_grp, &cfg.video_frame, cfg.milli_sec,
			       &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_grp_csc(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_grp_csc_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_grp_csc_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_grp_csc(&cfg, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_chn_csc(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_csc_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_csc_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_csc(&cfg, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_send_chn_frame(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_frm_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_frm_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_send_chn_frame(cfg.vpss_grp, cfg.vpss_chn, &cfg.video_frame,
				   cfg.milli_sec, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_chn_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_attr(cfg.vpss_grp, cfg.vpss_chn, &cfg.chn_attr,
				 &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_attr(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_attr(cfg.vpss_grp, cfg.vpss_chn, &cfg.chn_attr,
				&_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_enable_chn(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_en_chn_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_en_chn_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_enable_chn(cfg.vpss_grp, cfg.vpss_chn, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_disable_chn(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_en_chn_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_en_chn_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_drain_venc_before_stop(cfg.vpss_grp, cfg.vpss_chn);
	if (ret)
		return ret;
	return vpss_disable_chn(cfg.vpss_grp, cfg.vpss_chn, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_chn_crop(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_crop_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_crop_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_crop(cfg.vpss_grp, cfg.vpss_chn, &cfg.crop_info,
				 &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_crop(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_crop_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_crop_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_crop(cfg.vpss_grp, cfg.vpss_chn, &cfg.crop_info,
				&_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_rotation(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_rot_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_rot_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_rotation(cfg.vpss_grp, cfg.vpss_chn, cfg.rotation,
				     &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_rotation(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_rot_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_rot_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_rotation(cfg.vpss_grp, cfg.vpss_chn, &cfg.rotation,
				    &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_ldc(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_ldc_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_ldc_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_ldc_attr(cfg.vpss_grp, cfg.vpss_chn, &cfg.ldc_attr,
				     cfg.mesh_handle, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_ldc(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_ldc_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_ldc_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_ldc_attr(cfg.vpss_grp, cfg.vpss_chn, &cfg.ldc_attr,
				    &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_get_chn_frame(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_frm_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_frm_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_frame(cfg.vpss_grp, cfg.vpss_chn, &cfg.video_frame,
				 cfg.milli_sec, &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_release_chn_frame(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_frm_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_frm_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_release_chn_frame(cfg.vpss_grp, cfg.vpss_chn, &cfg.video_frame);
}

static int vpss_ctrl_set_chn_align(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_align_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_align_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_align(cfg.vpss_grp, cfg.vpss_chn, cfg.align,
				  &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_align(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_align_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_align_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_align(cfg.vpss_grp, cfg.vpss_chn, &cfg.align,
				 &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_yratio(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_yratio_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_yratio_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_yratio(cfg.vpss_grp, cfg.vpss_chn, cfg.y_ratio,
				   &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_yratio(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_yratio_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_yratio_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_yratio(cfg.vpss_grp, cfg.vpss_chn, &cfg.y_ratio,
				  &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_scale_coef(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_coef_level_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_coef_level_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_scale_coef_level(cfg.vpss_grp, cfg.vpss_chn, cfg.coef,
					     &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_scale_coef(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_coef_level_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_coef_level_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_scale_coef_level(cfg.vpss_grp, cfg.vpss_chn, &cfg.coef,
					    &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_draw_rect(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_draw_rect_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_draw_rect_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_draw_rect(cfg.vpss_grp, cfg.vpss_chn, &cfg.draw_rect,
				      &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_draw_rect(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_draw_rect_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_draw_rect_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_draw_rect(cfg.vpss_grp, cfg.vpss_chn, &cfg.draw_rect,
				     &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_convert(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_convert_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_convert_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_convert(cfg.vpss_grp, cfg.vpss_chn, &cfg.convert,
				    &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_convert(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_convert_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_convert_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_convert(cfg.vpss_grp, cfg.vpss_chn, &cfg.convert,
				   &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_coverex(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_coverex_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_coverex_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_rgn_coverex_cfg(cfg.vpss_grp, cfg.vpss_chn,
					&cfg.rgn_coverex_cfg, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_mosaic(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_mosaic_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_mosaic_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_rgn_mosaic_cfg(cfg.vpss_grp, cfg.vpss_chn,
				       &cfg.rgn_mosaic_cfg, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_set_gop(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_gop_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_gop_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_rgn_cfg(cfg.vpss_grp, cfg.vpss_chn, cfg.layer,
				&cfg.rgn_cfg, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_show_chn(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_en_chn_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_en_chn_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_show_chn(cfg.vpss_grp, cfg.vpss_chn, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_hide_chn(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_en_chn_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_en_chn_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_hide_chn(cfg.vpss_grp, cfg.vpss_chn, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_attach_vb_pool(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_vb_pool_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_vb_pool_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_attach_vb_pool(cfg.vpss_grp, cfg.vpss_chn, (vb_pool)cfg.vb_pool,
				   &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_detach_vb_pool(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_vb_pool_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_vb_pool_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_detach_vb_pool(cfg.vpss_grp, cfg.vpss_chn, &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_trigger_snap(unsigned int cmd, void *arg, void *private_data)
{
	return ERR_VPSS_NOT_SUPPORT;
}

static int vpss_ctrl_get_amp_ctrl(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_proc_amp_ctrl_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_proc_amp_ctrl_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_proc_amp_ctrl(cfg.type, &cfg.ctrl);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_get_amp_cfg(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_proc_amp_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_proc_amp_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_proc_amp(cfg.vpss_grp, cfg.proc_amp, &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_get_all_amp(unsigned int cmd, void *arg, void *private_data)
{
	vpss_all_proc_amp_s cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, vpss_all_proc_amp_s);
	ret = vpss_get_all_proc_amp(&cfg, &_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_set_chn_wrap(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_wrap_cfg cfg;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_wrap_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	return vpss_set_chn_bufwrap_attr(cfg.vpss_grp, cfg.vpss_chn, &cfg.wrap,
					 &_get_drv_dev(private_data)->ctx);
}

static int vpss_ctrl_get_chn_wrap(unsigned int cmd, void *arg, void *private_data)
{
	struct vpss_chn_wrap_cfg cfg;
	int ret;

	CHECK_IOCTL_CMD(cmd, struct vpss_chn_wrap_cfg);
	if (osal_copy_from_user(&cfg, arg, sizeof(cfg)))
		return OSAL_EINVAL;
	ret = vpss_get_chn_bufwrap_attr(cfg.vpss_grp, cfg.vpss_chn, &cfg.wrap,
					&_get_drv_dev(private_data)->ctx);
	if (ret)
		return ret;
	if (osal_copy_to_user(arg, &cfg, sizeof(cfg)))
		return OSAL_EINVAL;
	return 0;
}

static int vpss_ctrl_stitch(unsigned int cmd, void *arg, void *private_data)
{
	return ERR_VPSS_NOT_SUPPORT;
}

static osal_ioctl_cmd vpss_cmd_list[] = {
	{ VPSS_SET_MODE, vpss_ctrl_set_mode },
	{ VPSS_GET_MODE, vpss_ctrl_get_mode },
	{ VPSS_SET_MOD_PARAM, vpss_ctrl_set_mod_param },
	{ VPSS_GET_MOD_PARAM, vpss_ctrl_get_mod_param },
	{ VPSS_GET_AVAIL_GROUP, vpss_ctrl_get_avail_group },
	{ VPSS_CREATE_GROUP, vpss_ctrl_create_group },
	{ VPSS_DESTROY_GROUP, vpss_ctrl_destroy_group },
	{ VPSS_START_GROUP, vpss_ctrl_start_group },
	{ VPSS_STOP_GROUP, vpss_ctrl_stop_group },
	{ VPSS_RESET_GROUP, vpss_ctrl_reset_group },
	{ VPSS_SET_GRP_ATTR, vpss_ctrl_set_grp_attr },
	{ VPSS_GET_GRP_ATTR, vpss_ctrl_get_grp_attr },
	{ VPSS_SET_GRP_CROP, vpss_ctrl_set_grp_crop },
	{ VPSS_GET_GRP_CROP, vpss_ctrl_get_grp_crop },
	{ VPSS_GET_GRP_FRAME, vpss_ctrl_get_grp_frame },
	{ VPSS_SET_RELEASE_GRP_FRAME, vpss_ctrl_set_release_grp_frame },
	{ VPSS_SEND_FRAME, vpss_ctrl_send_frame },
	{ VPSS_SET_GRP_CSC_CFG, vpss_ctrl_set_grp_csc },
	{ VPSS_SET_CHN_CSC_CFG, vpss_ctrl_set_chn_csc },
	{ VPSS_SEND_CHN_FRAME, vpss_ctrl_send_chn_frame },
	{ VPSS_SET_CHN_ATTR, vpss_ctrl_set_chn_attr },
	{ VPSS_GET_CHN_ATTR, vpss_ctrl_get_chn_attr },
	{ VPSS_ENABLE_CHN, vpss_ctrl_enable_chn },
	{ VPSS_DISABLE_CHN, vpss_ctrl_disable_chn },
	{ VPSS_SET_CHN_CROP, vpss_ctrl_set_chn_crop },
	{ VPSS_GET_CHN_CROP, vpss_ctrl_get_chn_crop },
	{ VPSS_SET_CHN_ROTATION, vpss_ctrl_set_chn_rotation },
	{ VPSS_GET_CHN_ROTATION, vpss_ctrl_get_chn_rotation },
	{ VPSS_SET_CHN_LDC, vpss_ctrl_set_chn_ldc },
	{ VPSS_GET_CHN_LDC, vpss_ctrl_get_chn_ldc },
	{ VPSS_GET_CHN_FRAME, vpss_ctrl_get_chn_frame },
	{ VPSS_RELEASE_CHN_FRAME, vpss_ctrl_release_chn_frame },
	{ VPSS_SET_CHN_ALIGN, vpss_ctrl_set_chn_align },
	{ VPSS_GET_CHN_ALIGN, vpss_ctrl_get_chn_align },
	{ VPSS_SET_CHN_YRATIO, vpss_ctrl_set_chn_yratio },
	{ VPSS_GET_CHN_YRATIO, vpss_ctrl_get_chn_yratio },
	{ VPSS_SET_CHN_SCALE_COEFF_LEVEL, vpss_ctrl_set_chn_scale_coef },
	{ VPSS_GET_CHN_SCALE_COEFF_LEVEL, vpss_ctrl_get_chn_scale_coef },
	{ VPSS_SET_CHN_DRAW_RECT, vpss_ctrl_set_chn_draw_rect },
	{ VPSS_GET_CHN_DRAW_RECT, vpss_ctrl_get_chn_draw_rect },
	{ VPSS_SET_CHN_CONVERT, vpss_ctrl_set_chn_convert },
	{ VPSS_GET_CHN_CONVERT, vpss_ctrl_get_chn_convert },
	{ VPSS_SET_COVEREX_CFG, vpss_ctrl_set_coverex },
	{ VPSS_SET_MOSAIC_CFG, vpss_ctrl_set_mosaic },
	{ VPSS_SET_GOP_CFG, vpss_ctrl_set_gop },
	{ VPSS_SHOW_CHN, vpss_ctrl_show_chn },
	{ VPSS_HIDE_CHN, vpss_ctrl_hide_chn },
	{ VPSS_ATTACH_VB_POOL, vpss_ctrl_attach_vb_pool },
	{ VPSS_DETACH_VB_POOL, vpss_ctrl_detach_vb_pool },
	{ VPSS_TRIGGER_SNAP_FRAME, vpss_ctrl_trigger_snap },
	{ VPSS_GET_AMP_CTRL, vpss_ctrl_get_amp_ctrl },
	{ VPSS_GET_AMP_CFG, vpss_ctrl_get_amp_cfg },
	{ VPSS_GET_ALL_AMP, vpss_ctrl_get_all_amp },
	{ VPSS_SET_CHN_WRAP, vpss_ctrl_set_chn_wrap },
	{ VPSS_GET_CHN_WRAP, vpss_ctrl_get_chn_wrap },
	{ VPSS_STITCH, vpss_ctrl_stitch },
};

osal_ioctl_cmd *vpss_ioctl_get_cmd(void)
{
	return vpss_cmd_list;
}

int vpss_ioctl_get_cmd_cnt(void)
{
	return ARRAY_SIZE(vpss_cmd_list);
}
