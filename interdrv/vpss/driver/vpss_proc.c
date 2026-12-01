#include "osal.h"
#include "vpss_debug.h"
#include "vpss_driver.h"
#include "vpss_device.h"


#define VPSS_PROC_NAME  "vpss"


static const char *const vb_source[] = {"CommonVB", "UserVB", "UserIon"};

static void _pix_fmt_to_string(pixel_format_e pix_fmt, char *str, int len)
{
	switch (pix_fmt) {
	case PIXEL_FORMAT_RGB_888:
		osal_strncpy(str, "RGB_888", len);
		break;
	case PIXEL_FORMAT_BGR_888:
		osal_strncpy(str, "BGR_888", len);
		break;
	case PIXEL_FORMAT_RGB_888_PLANAR:
		osal_strncpy(str, "RGB_888_PLANAR", len);
		break;
	case PIXEL_FORMAT_BGR_888_PLANAR:
		osal_strncpy(str, "BGR_888_PLANAR", len);
		break;
	case PIXEL_FORMAT_ARGB_1555:
		osal_strncpy(str, "ARGB_1555", len);
		break;
	case PIXEL_FORMAT_ARGB_4444:
		osal_strncpy(str, "ARGB_4444", len);
		break;
	case PIXEL_FORMAT_ARGB_8888:
		osal_strncpy(str, "ARGB_8888", len);
		break;
	case PIXEL_FORMAT_RGB_BAYER_8BPP:
		osal_strncpy(str, "RGB_BAYER_8BPP", len);
		break;
	case PIXEL_FORMAT_RGB_BAYER_10BPP:
		osal_strncpy(str, "RGB_BAYER_10BPP", len);
		break;
	case PIXEL_FORMAT_RGB_BAYER_12BPP:
		osal_strncpy(str, "RGB_BAYER_12BPP", len);
		break;
	case PIXEL_FORMAT_RGB_BAYER_14BPP:
		osal_strncpy(str, "RGB_BAYER_14BPP", len);
		break;
	case PIXEL_FORMAT_RGB_BAYER_16BPP:
		osal_strncpy(str, "RGB_BAYER_16BPP", len);
		break;
	case PIXEL_FORMAT_YUV_PLANAR_422:
		osal_strncpy(str, "YUV_PLANAR_422", len);
		break;
	case PIXEL_FORMAT_YUV_PLANAR_420:
		osal_strncpy(str, "YUV_PLANAR_420", len);
		break;
	case PIXEL_FORMAT_YUV_PLANAR_444:
		osal_strncpy(str, "YUV_PLANAR_444", len);
		break;
	case PIXEL_FORMAT_YUV_400:
		osal_strncpy(str, "YUV_400", len);
		break;
	case PIXEL_FORMAT_HSV_888:
		osal_strncpy(str, "HSV_888", len);
		break;
	case PIXEL_FORMAT_HSV_888_PLANAR:
		osal_strncpy(str, "HSV_888_PLANAR", len);
		break;
	case PIXEL_FORMAT_NV12:
		osal_strncpy(str, "NV12", len);
		break;
	case PIXEL_FORMAT_NV21:
		osal_strncpy(str, "NV21", len);
		break;
	case PIXEL_FORMAT_NV16:
		osal_strncpy(str, "NV16", len);
		break;
	case PIXEL_FORMAT_NV61:
		osal_strncpy(str, "NV61", len);
		break;
	case PIXEL_FORMAT_YUYV:
		osal_strncpy(str, "YUYV", len);
		break;
	case PIXEL_FORMAT_UYVY:
		osal_strncpy(str, "UYVY", len);
		break;
	case PIXEL_FORMAT_YVYU:
		osal_strncpy(str, "YVYU", len);
		break;
	case PIXEL_FORMAT_VYUY:
		osal_strncpy(str, "VYUY", len);
		break;
	case PIXEL_FORMAT_YUV_444:
		osal_strncpy(str, "YUV_444", len);
		break;
	case PIXEL_FORMAT_FP32_C1:
		osal_strncpy(str, "FP32_C1", len);
		break;
	case PIXEL_FORMAT_FP32_C3_PLANAR:
		osal_strncpy(str, "FP32_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_INT32_C1:
		osal_strncpy(str, "INT32_C1", len);
		break;
	case PIXEL_FORMAT_INT32_C3_PLANAR:
		osal_strncpy(str, "INT32_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_UINT32_C1:
		osal_strncpy(str, "UINT32_C1", len);
		break;
	case PIXEL_FORMAT_UINT32_C3_PLANAR:
		osal_strncpy(str, "UINT32_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_FP16_C1:
		osal_strncpy(str, "FP16_C1", len);
		break;
	case PIXEL_FORMAT_FP16_C3_PLANAR:
		osal_strncpy(str, "FP16_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_BF16_C1:
		osal_strncpy(str, "BF16_C1", len);
		break;
	case PIXEL_FORMAT_BF16_C3_PLANAR:
		osal_strncpy(str, "BF16_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_INT16_C1:
		osal_strncpy(str, "INT16_C1", len);
		break;
	case PIXEL_FORMAT_INT16_C3_PLANAR:
		osal_strncpy(str, "INT16_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_UINT16_C1:
		osal_strncpy(str, "UINT16_C1", len);
		break;
	case PIXEL_FORMAT_UINT16_C3_PLANAR:
		osal_strncpy(str, "UINT16_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_INT8_C1:
		osal_strncpy(str, "INT8_C1", len);
		break;
	case PIXEL_FORMAT_INT8_C3_PLANAR:
		osal_strncpy(str, "INT8_C3_PLANAR", len);
		break;
	case PIXEL_FORMAT_UINT8_C1:
		osal_strncpy(str, "UINT8_C1", len);
		break;
	case PIXEL_FORMAT_UINT8_C3_PLANAR:
		osal_strncpy(str, "UINT8_C3_PLANAR", len);
		break;
	default:
		osal_strncpy(str, "Unknown Fmt", len);
		break;
	}
}

static int vpss_proc_read(osal_proc_entry *entry)
{
	int i, j;
	char c[32];
	struct vpss_drv_dev *dev = entry->private_data;
	struct vpss_ctx *ctx = &dev->ctx;
	struct vpss_chn_ctx *chn_ctx;
	bool single_mode = ctx->vpss_mode.mode == VPSS_MODE_SINGLE ? true : false;

	osal_seq_printf(entry->seqfile, "\nModule: [VPSS], Build Time[%s]\n", OSAL_UTS_VERSION);

	osal_seq_printf(entry->seqfile, "\n-------------------------------MODULE PARAM-------------------------------\n");
	osal_seq_printf(entry->seqfile, "%25s\n", "vpss_vb_source");
	osal_seq_printf(entry->seqfile, "%25s\n", vb_source[ctx->mod_param.vpss_buf_source]);

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS MODE----------------------------------\n");
	osal_seq_printf(entry->seqfile, "%25s%15s%15s\n", "vpss_mode", "dev0", "dev1");
	osal_seq_printf(entry->seqfile, "%25s%15s%15s\n", single_mode ? "single" : "dual", single_mode ? "N" :
		(dev->device[0].is_online ? "input_isp" : "input_mem"),
		dev->device[1].is_online ? "input_isp" : "input_mem");

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS GRP ATTR------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%20s%10s%10s%5s\n", "GrpID", "MaxW", "MaxH", "pix_fmt",
		"SrcFRate", "DstFRate", "dev");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			osal_memset(c, 0, sizeof(c));
			_pix_fmt_to_string(ctx->grp_ctx[i]->grp_attr.pixel_format, c, sizeof(c));

			osal_seq_printf(entry->seqfile, "%8s%2d%10d%10d%20s%10d%10d%5d\n",
				"#", i,
				ctx->grp_ctx[i]->grp_attr.w,
				ctx->grp_ctx[i]->grp_attr.h,
				c,
				ctx->grp_ctx[i]->grp_attr.frame_rate.src_frame_rate,
				ctx->grp_ctx[i]->grp_attr.frame_rate.dst_frame_rate,
				single_mode ? 1 : ctx->grp_ctx[i]->dev_id);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS GRP AMP CTRL------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%15s%13s%15s%8s\n", "GrpID", "Brightness", "Contrast", "Saturation",
		"Hue");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			osal_seq_printf(entry->seqfile, "%8s%2d%15d%13d%15d%8d\n",
				"#", i,
				ctx->grp_ctx[i]->proc_amp[PROC_AMP_BRIGHTNESS],
				ctx->grp_ctx[i]->proc_amp[PROC_AMP_CONTRAST],
				ctx->grp_ctx[i]->proc_amp[PROC_AMP_SATURATION],
				ctx->grp_ctx[i]->proc_amp[PROC_AMP_HUE]);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CHN ATTR------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s%10s\n",
		"GrpID", "PhyChnID", "Enable", "MirrorEn", "FlipEn", "SrcFRate", "DstFRate");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s%10s\n",
		"Depth", "Aspect", "videoX", "videoY", "videoW", "videoH", "BgColor");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				int32_t x, y;
				uint32_t w, h;

				if (!ctx->grp_ctx[i]->chn_ctxs[j].is_enabled)
					continue;
				osal_memset(c, 0, sizeof(c));
				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];
				if (chn_ctx->chn_attr.aspect_ratio.mode == ASPECT_RATIO_NONE)
					osal_strncpy(c, "NONE", sizeof(c));
				else if (chn_ctx->chn_attr.aspect_ratio.mode == ASPECT_RATIO_AUTO)
					osal_strncpy(c, "AUTO", sizeof(c));
				else if (chn_ctx->chn_attr.aspect_ratio.mode
						== ASPECT_RATIO_MANUAL)
					osal_strncpy(c, "MANUAL", sizeof(c));
				else
					osal_strncpy(c, "Invalid", sizeof(c));

				if (chn_ctx->chn_attr.aspect_ratio.mode == ASPECT_RATIO_MANUAL) {
					x = chn_ctx->chn_attr.aspect_ratio.video_rect.x;
					y = chn_ctx->chn_attr.aspect_ratio.video_rect.y;
					w = chn_ctx->chn_attr.aspect_ratio.video_rect.width;
					h = chn_ctx->chn_attr.aspect_ratio.video_rect.height;
				} else {
					x = y = 0;
					w = h = 0;
				}

				osal_seq_printf(entry->seqfile, "%8s%2d%8s%2d%10s%10s%10s%10d%10d\n%10d%10s%10d%10d%10d%10d%#10x\n",
					"#", i, "#", j,
					(chn_ctx->is_enabled) ? "y" : "N",
					(chn_ctx->chn_attr.mirror) ? "y" : "N",
					(chn_ctx->chn_attr.flip) ? "y" : "N",
					chn_ctx->chn_attr.frame_rate.src_frame_rate,
					chn_ctx->chn_attr.frame_rate.dst_frame_rate,
					chn_ctx->chn_attr.depth, c,
					x, y, w, h,
					chn_ctx->chn_attr.aspect_ratio.bgcolor);
			}
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS GRP CROP INFO-------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s%10s\n",
		"GrpID", "CropEn", "CoorType", "CoorX", "CoorY", "Width", "Height");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			osal_seq_printf(entry->seqfile, "%8s%2d%10s%10s%10d%10d%10d%10d\n",
				"#", i,
				(ctx->grp_ctx[i]->grp_crop_info.enable) ? "y" : "N",
				(ctx->grp_ctx[i]->grp_crop_info.crop_coordinate == VPSS_CROP_RATIO_COOR)
				? "RAT" : "ABS",
				ctx->grp_ctx[i]->grp_crop_info.crop_rect.x,
				ctx->grp_ctx[i]->grp_crop_info.crop_rect.y,
				ctx->grp_ctx[i]->grp_crop_info.crop_rect.width,
				ctx->grp_ctx[i]->grp_crop_info.crop_rect.height);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CHN CROP INFO-------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s%10s%10s\n",
		"GrpID", "ChnID", "CropEn", "CoorType", "CoorX", "CoorY", "Width", "Height");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				if (!ctx->grp_ctx[i]->chn_ctxs[j].is_enabled)
					continue;

				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];
				osal_seq_printf(entry->seqfile, "%8s%2d%8s%2d%10s%10s%10d%10d%10d%10d\n",
					"#", i, "#", j,
					(chn_ctx->crop_info.enable) ? "y" : "N",
					(chn_ctx->crop_info.crop_coordinate
						== VPSS_CROP_RATIO_COOR) ? "RAT" : "ABS",
					chn_ctx->crop_info.crop_rect.x,
					chn_ctx->crop_info.crop_rect.y,
					chn_ctx->crop_info.crop_rect.width,
					chn_ctx->crop_info.crop_rect.height);
			}
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS GRP WORK STATUS-----------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%20s%10s%20s%20s%20s%20s\n",
		"GrpID", "RecvCnt", "LostCnt", "StartFailCnt", "bStart",
		"CostTime(us)", "MaxCostTime(us)",
		"HwCostTime(us)", "HwMaxCostTime(us)");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			osal_seq_printf(entry->seqfile, "%8s%2d%10d%10d%20d%10s%20d%20d%20d%20d\n",
				"#", i,
				ctx->grp_ctx[i]->grp_work_status.recv_cnt,
				ctx->grp_ctx[i]->grp_work_status.lost_cnt,
				ctx->grp_ctx[i]->grp_work_status.start_fail_cnt,
				(ctx->grp_ctx[i]->is_started) ? "y" : "N",
				ctx->grp_ctx[i]->grp_work_status.cost_time,
				ctx->grp_ctx[i]->grp_work_status.max_cost_time,
				ctx->grp_ctx[i]->grp_work_status.hw_cost_time,
				ctx->grp_ctx[i]->grp_work_status.hw_max_cost_time);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CHN OUTPUT RESOLUTION-----------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%20s%10s%10s%10s%10s\n",
		"GrpID", "ChnID", "Enable", "Width", "Height", "Pixfmt", "Videofmt",
		"VbPool", "SendOK", "FrameRate");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				if (!ctx->grp_ctx[i]->chn_ctxs[j].is_enabled)
					continue;

				osal_memset(c, 0, sizeof(c));
				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];
				_pix_fmt_to_string(chn_ctx->chn_attr.pixel_format, c, sizeof(c));

				osal_seq_printf(entry->seqfile, "%8s%2d%8s%2d%10s%10d%10d%20s%10s%10d%10d%10d\n",
					"#", i, "#", j,
					(chn_ctx->is_enabled) ? "y" : "N",
					chn_ctx->chn_attr.width,
					chn_ctx->chn_attr.height,
					c,
					(chn_ctx->chn_attr.video_format
						== VIDEO_FORMAT_LINEAR) ? "LINEAR" : "UNKNOWN",
					chn_ctx->vb_pool,
					chn_ctx->chn_work_status.send_ok,
					chn_ctx->chn_work_status.real_frame_rate);
			}
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CHN ROTATE INFO-----------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s\n", "GrpID", "ChnID", "Rotate");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				if (!ctx->grp_ctx[i]->chn_ctxs[j].is_enabled)
					continue;

				osal_memset(c, 0, sizeof(c));
				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];
				if (chn_ctx->rotation == ROTATION_0)
					osal_strncpy(c, "0", sizeof(c));
				else if (chn_ctx->rotation == ROTATION_90)
					osal_strncpy(c, "90", sizeof(c));
				else if (chn_ctx->rotation == ROTATION_180)
					osal_strncpy(c, "180", sizeof(c));
				else if (chn_ctx->rotation == ROTATION_270)
					osal_strncpy(c, "270", sizeof(c));
				else
					osal_strncpy(c, "Invalid", sizeof(c));

				osal_seq_printf(entry->seqfile, "%8s%2d%8s%2d%10s\n", "#", i, "#", j, c);
			}
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CHN LDC INFO-----------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s\n",
		"GrpID", "ChnID", "Enable", "Aspect", "XRatio", "YRatio");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%20s\n", "XYRatio", "XOffset", "YOffset", "DistortionRatio");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				if (!ctx->grp_ctx[i]->chn_ctxs[j].is_enabled)
					continue;

				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];
				osal_seq_printf(entry->seqfile, "%8s%2d%8s%2d%10s%10s%10d%10d\n%10d%10d%10d%20d\n",
					"#", i, "#", j,
					(chn_ctx->ldc_attr.enable) ? "y" : "N",
					(chn_ctx->ldc_attr.attr.aspect) ? "y" : "N",
					chn_ctx->ldc_attr.attr.x_ratio,
					chn_ctx->ldc_attr.attr.y_ratio,
					chn_ctx->ldc_attr.attr.xy_ratio,
					chn_ctx->ldc_attr.attr.center_x_offset,
					chn_ctx->ldc_attr.attr.center_y_offset,
					chn_ctx->ldc_attr.attr.distortion_ratio);
			}
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CHN BUF WRAP ATTR---------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%15s\n",
		"GrpID", "ChnID", "Enable", "BufLine", "BufSize", "MemAddr");
	for (i = 0; i < VPSS_MAX_GRP_NUM; ++i) {
		if (ctx->grp_ctx[i] && ctx->grp_ctx[i]->is_created) {
			for (j = 0; j < VPSS_MAX_CHN_NUM; ++j) {
				chn_ctx = &ctx->grp_ctx[i]->chn_ctxs[j];
				if (!chn_ctx->is_enabled || !chn_ctx->buf_wrap.enable)
					continue;
				osal_seq_printf(entry->seqfile, "%8s%2d%8s%2d%10s%10d%10d%15lx\n",
					"#", i, "#", j,
					chn_ctx->buf_wrap.enable ? "Y" : "N",
					chn_ctx->buf_wrap.buf_line,
					chn_ctx->buf_wrap.wrap_buffer_size,
					(unsigned long)chn_ctx->sbm_ctx.phy_addr[0]);
			}
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS DEVICE STATUS-----------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s\n",
		"ID", "Online", "Status", "StartCnt", "IntCnt", "DutyRatio");
	for (i = 0; i < VPSS_DEVICE_NUM; ++i) {
		int state = osal_atomic_read(&dev->device[i].state);

		osal_memset(c, 0, sizeof(c));
		if (state == VPSS_DEVICE_IDLE)
			osal_strncpy(c, "Idle", sizeof(c));
		else if (state == VPSS_DEVICE_RUNNING)
			osal_strncpy(c, "Running", sizeof(c));
		else if (state == VPSS_DEVICE_END)
			osal_strncpy(c, "End", sizeof(c));

		osal_seq_printf(entry->seqfile, "%8s%2d%10s%10s%10d%10d%10d\n",
			"#", i,
			dev->device[i].is_online ? "Y" : "N",
			c,
			dev->device[i].start_cnt,
			dev->device[i].int_cnt,
			dev->device[i].duty_ratio);
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VPSS CORE STATUS-------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%12s%10s%10s%10s%10s%15s%15s\n",
		"ID", "BindDevId", "Master", "Status", "StartCnt", "IntCnt", "CmdQStartCnt", "CmdQIntCnt");
	for (i = 0; i < VPSS_CORE_NUM; ++i) {
		int core_state = osal_atomic_read(&dev->core[i].state);
		struct vpss_device *bound_dev = (struct vpss_device *)dev->core[i].data;
		int bind_dev_id = bound_dev ? bound_dev->id : -1;

		osal_memset(c, 0, sizeof(c));
		if (core_state == VPSS_IDLE)
			osal_strncpy(c, "Idle", sizeof(c));
		else if (core_state == VPSS_RUNNING)
			osal_strncpy(c, "Running", sizeof(c));
		else if (core_state == VPSS_END)
			osal_strncpy(c, "End", sizeof(c));

		osal_seq_printf(entry->seqfile, "%8s%2d%12d%10s%10s%10d%10d%15d%15d\n",
			"#", i,
			bind_dev_id,
			dev->core[i].is_master ? "Y" : "N",
			c,
			dev->core[i].start_cnt,
			dev->core[i].int_cnt,
			dev->core[i].cmdq_start_cnt,
			dev->core[i].cmdq_int_cnt);
	}

	return 0;
}


int vpss_proc_create(struct vpss_drv_dev *dev)
{
	osal_proc_entry *entry;

	entry = osal_create_proc_entry(VPSS_PROC_NAME, NULL);
	if (entry == NULL) {
		return -1;
	}
	entry->read = vpss_proc_read;
	entry->private_data = dev;
	return 0;
}

int vpss_proc_remove(struct vpss_drv_dev *dev)
{
	osal_remove_proc_entry(VPSS_PROC_NAME, NULL);
	return 0;
}
