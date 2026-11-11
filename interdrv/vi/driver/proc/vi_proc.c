#include "osal.h"
#include "proc/vi_proc.h"
#include "proc/vi_dbg_proc.h"
#include "vi_ctx.h"

#define VI_PRC_NAME	"vi"

static void *vi_shared_mem;

static int _vi_proc_read(osal_proc_entry *entry)
{
	struct vi_dev *vdev = (struct vi_dev *)entry->private_data;
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_proc_ctx = NULL;
	u8 i = 0, pipe = 0, chn = 0;
	char o[8], p[8];
	u8 is_rgb = 0;
	u8 raw_num = 0;

	if (!vi_shared_mem || !vdev)
		return OSAL_EINVAL;

	vi_proc_ctx = (struct vi_ctx *)(vi_shared_mem);

	osal_seq_printf(entry->seqfile, "\nModule: [VI], Build Time[%s]\n", OSAL_UTS_VERSION);
	osal_seq_printf(entry->seqfile, "\n-------------------------------MODULE PARAM-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDetectErrFrame\tDropErrFrame\n");
	osal_seq_printf(entry->seqfile, "\t\t%d\t\t%d\n",
		vi_proc_ctx->global.mod_param.detect_err_frame,
		vi_proc_ctx->global.mod_param.drop_err_frame);

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI MODE------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDevID\tPrerawFE\tPostraw\t\tScaler\n");
	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		if (vi_proc_ctx->dev[i].enable) {
			raw_num = ctx->bind_raw[i];
			pipe = ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0];
			osal_seq_printf(entry->seqfile, "\t%3d\t%7s\t\t%7s\t\t%7s\n", i,
				(ctx->is_rawreplay ? "replay_be" : "online"),
				ctx->is_offline_postraw ?
				(ctx->is_slice_buf_on ? "slice" : "offline") : "online",
				ctx->pipe[pipe].cfg.is_offline_scaler ? "offline" : "online");
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI DEV ATTR1-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDevID\tDevEn\tBindPipe\tWidth\tHeight\tIntfM\tWkM\tScanM\n");
	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		if (vi_proc_ctx->dev[i].enable) {
			osal_seq_printf(entry->seqfile, "\t%3d\t%3s\t%4s\t\t%4d\t%4d", i,
				(vi_proc_ctx->dev[i].enable ? "Y" : "N"), "Y",
				vi_proc_ctx->dev[i].attr.size.width,
				vi_proc_ctx->dev[i].attr.size.height);

			osal_memset(o, 0, 8);
			if (vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_BT656 ||
			    vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_BT601 ||
			    vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_BT1120_STANDARD ||
			    vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_BT1120_INTERLEAVED)
				osal_strncpy(o, "BT", 7);
			else if (vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_MIPI ||
				 vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_MIPI_YUV420_NORMAL ||
				 vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_MIPI_YUV420_LEGACY ||
				 vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_MIPI_YUV422)
				osal_strncpy(o, "MIPI", 7);
			else if (vi_proc_ctx->dev[i].attr.intf_mode == VI_MODE_LVDS)
				osal_strncpy(o, "LVDS", 7);

			osal_memset(p, 0, 8);
			if (vi_proc_ctx->dev[i].attr.work_mode == VI_WORK_MODE_1MULTIPLEX)
				osal_strncpy(p, "1MUX", 7);
			else if (vi_proc_ctx->dev[i].attr.work_mode == VI_WORK_MODE_2MULTIPLEX)
				osal_strncpy(p, "2MUX", 7);
			else if (vi_proc_ctx->dev[i].attr.work_mode == VI_WORK_MODE_3MULTIPLEX)
				osal_strncpy(p, "3MUX", 7);
			else if (vi_proc_ctx->dev[i].attr.work_mode == VI_WORK_MODE_4MULTIPLEX)
				osal_strncpy(p, "4MUX", 7);
			else
				osal_strncpy(p, "Other", 7);

			osal_seq_printf(entry->seqfile, "\t%4s\t%4s\t%3s\n", o, p,
				(vi_proc_ctx->dev[i].attr.scan_mode == VI_SCAN_INTERLACED) ? "I" : "P");
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI DEV ATTR2-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDevID\tAD0\tAD1\tAD2\tAD3\tSeq\tDataType\tWDRMode\n");
	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		if (!vi_proc_ctx->dev[i].enable)
			continue;

		osal_memset(o, 0, 8);
		if (vi_proc_ctx->dev[i].attr.data_seq == VI_DATA_SEQ_VUVU)
			osal_strncpy(o, "VUVU", 7);
		else if (vi_proc_ctx->dev[i].attr.data_seq == VI_DATA_SEQ_UVUV)
			osal_strncpy(o, "UVUV", 7);
		else if (vi_proc_ctx->dev[i].attr.data_seq == VI_DATA_SEQ_UYVY)
			osal_strncpy(o, "UYVY", 7);
		else if (vi_proc_ctx->dev[i].attr.data_seq == VI_DATA_SEQ_VYUY)
			osal_strncpy(o, "VYUY", 7);
		else if (vi_proc_ctx->dev[i].attr.data_seq == VI_DATA_SEQ_YUYV)
			osal_strncpy(o, "YUYV", 7);
		else if (vi_proc_ctx->dev[i].attr.data_seq == VI_DATA_SEQ_YVYU)
			osal_strncpy(o, "YVYU", 7);

		is_rgb = (vi_proc_ctx->dev[i].attr.input_data_type == VI_DATA_TYPE_RGB);
		raw_num = ctx->bind_raw[i];

		osal_seq_printf(entry->seqfile, "\t%3d\t%1d\t%1d\t%1d\t%1d\t%3s\t%4s\t\t%3s\n", i,
			vi_proc_ctx->dev[i].attr.ad_chn_id[0],
			vi_proc_ctx->dev[i].attr.ad_chn_id[1],
			vi_proc_ctx->dev[i].attr.ad_chn_id[2],
			vi_proc_ctx->dev[i].attr.ad_chn_id[3],
			(is_rgb) ? "N/A" : o, (is_rgb) ? "RGB" : "YUV",
			(vdev->ctx.csi[raw_num].cfg.is_hdr_on) ? "WDR_2F1" : "None");
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI BIND ATTR-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tMipiId\tDevID\tPipeNum\t\tPipeId\n");
	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		if (!vi_proc_ctx->dev[i].enable)
			continue;

		osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%3d\t\t", ctx->bind_raw[i], i,
			vi_proc_ctx->dev[i].bind_pipe.num);
		for (pipe = 0; pipe < vi_proc_ctx->dev[i].bind_pipe.num; pipe++) {
			osal_seq_printf(entry->seqfile, "%3d ", vi_proc_ctx->dev[i].bind_pipe.pipe_id[pipe]);
		}
		osal_seq_printf(entry->seqfile, "\n");
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI DEV TIMING ATTR-------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDevID\tDevTimingEn\tDevFrmRate\tDevWidth\tDevHeight\n");
	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		if (!vi_proc_ctx->dev[i].enable)
			continue;

		osal_seq_printf(entry->seqfile, "\t%3d\t%5s\t\t%4d\t\t%5d\t\t%5d\n", i,
			(vi_proc_ctx->dev[i].timing_attr.enable) ? "Y" : "N",
			vi_proc_ctx->dev[i].timing_attr.frm_rate,
			vi_proc_ctx->dev[i].attr.size.width,
			vi_proc_ctx->dev[i].attr.size.height);
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN ATTR1-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tPipeID\tChnID\tWidth\tHeight\tMirror\tFlip\tPixFmt\tVideoFmt\tBindPool\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_memset(o, 0, 8);
			if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_YUV_PLANAR_422)
				osal_strncpy(o, "422P", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_YUV_PLANAR_420)
				osal_strncpy(o, "420P", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_YUV_PLANAR_444)
				osal_strncpy(o, "444P", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_NV12)
				osal_strncpy(o, "NV12", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_NV21)
				osal_strncpy(o, "NV21", 7);

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%4d\t%4d\t%3s\t%2s\t%3s\t%6s\t\t%4d\n", pipe, chn,
				vi_proc_ctx->pipe[pipe].chn[chn].attr.size.width,
				vi_proc_ctx->pipe[pipe].chn[chn].attr.size.height,
				(vi_proc_ctx->pipe[pipe].chn[chn].attr.mirror) ? "Y" : "N",
				(vi_proc_ctx->pipe[pipe].chn[chn].attr.flip) ? "Y" : "N",
				o, "SDR8", vi_proc_ctx->pipe[pipe].chn[chn].attr.bind_vb_pool);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN ATT2--------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tPipeID\tChnID\tCompressMode\tDepth\tAlign\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_memset(o, 0, 8);
			if (vi_proc_ctx->pipe[pipe].chn[chn].attr.compress_mode == COMPRESS_MODE_NONE)
				osal_strncpy(o, "None", 7);
			else
				osal_strncpy(o, "Y", 7);

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%4s\t\t%3d\t%3d\n", pipe, chn,
				o, vi_proc_ctx->pipe[pipe].chn[chn].attr.depth, 32);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN OUTPUT RESOLUTION-------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDevID\tChnID\tMirror\tFlip\tWidth\tHeight\tPixFmt\tVideoFmt\tCompressMode\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_memset(o, 0, 8);
			if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_YUV_PLANAR_422)
				osal_strncpy(o, "422P", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_YUV_PLANAR_420)
				osal_strncpy(o, "420P", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_YUV_PLANAR_444)
				osal_strncpy(o, "443P", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_NV12)
				osal_strncpy(o, "NV12", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].attr.pixel_format == PIXEL_FORMAT_NV21)
				osal_strncpy(o, "NV21", 7);

			osal_memset(p, 0, 8);
			if (vi_proc_ctx->pipe[pipe].chn[chn].attr.compress_mode == COMPRESS_MODE_NONE)
				osal_strncpy(p, "None", 7);
			else
				osal_strncpy(p, "Y", 7);

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%3s\t%2s\t%4d\t%4d\t%3s\t%6s\t\t%6s\n", pipe, chn,
				(vi_proc_ctx->pipe[pipe].chn[chn].attr.mirror) ? "Y" : "N",
				(vi_proc_ctx->pipe[pipe].chn[chn].attr.flip) ? "Y" : "N",
				vi_proc_ctx->pipe[pipe].chn[chn].attr.size.width,
				vi_proc_ctx->pipe[pipe].chn[chn].attr.size.height,
				o, "SDR8", p);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN ROTATE INFO-------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tDevID\tChnID\tRotate\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_memset(o, 0, 8);
			if (vi_proc_ctx->pipe[pipe].chn[chn].rotation == ROTATION_0)
				osal_strncpy(o, "0", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].rotation == ROTATION_90)
				osal_strncpy(o, "90", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].rotation == ROTATION_180)
				osal_strncpy(o, "180", 7);
			else if (vi_proc_ctx->pipe[pipe].chn[chn].rotation == ROTATION_270)
				osal_strncpy(o, "270", 7);
			else
			osal_memcpy(o, "Invalid", sizeof("Invalid") - 1);

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%3s\n", pipe, chn, o);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN EARLY INTERRUPT INFO----------------------\n");
	osal_seq_printf(entry->seqfile, "\tPipeID\tChnID\tEnable\tLineCnt\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%3s\t%4d\n", pipe, chn,
				vi_proc_ctx->pipe[pipe].chn[chn].early_int.enable ? "Y" : "N",
				vi_proc_ctx->pipe[pipe].chn[chn].early_int.line_cnt);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN CROP INFO---------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tPipeID\tChnID\tCropEn\tCoorType\tCoorX\tCoorY\tWidth\tHeight\tTrimX\tTrimY\tTrimWid\tTrimHgt\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_memset(o, 0, 8);
			if (vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_coordinate == VI_CROP_RATIO_COOR)
				osal_strncpy(o, "RAT", 7);
			else
				osal_strncpy(o, "ABS", 7);

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%3s\t%5s\t\t%4d\t%4d\t%4d\t%4d\t%4d\t%3d\t%3d\t%4d\n", pipe, chn,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.enable ? "Y" : "N", o,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.x,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.y,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.width,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.height,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.x,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.y,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.width,
				vi_proc_ctx->pipe[pipe].chn[chn].crop.crop_rect.height);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI CHN STATUS------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\tPipeID\tChnID\tEnable\tFrameRate\tIntCnt\tRecvPic\tLostFrame\tVbFail\tWidth\tHeight\n");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%3s\t%5d\t\t%5d\t%5d\t%5d\t\t%5d\t%4d\t%4d\n", pipe, chn,
				vi_proc_ctx->pipe[pipe].chn[chn].status.enable ? "Y" : "N",
				vi_proc_ctx->pipe[pipe].chn[chn].status.frame_rate,
				vi_proc_ctx->pipe[pipe].chn[chn].status.int_cnt,
				vi_proc_ctx->pipe[pipe].chn[chn].status.recv_pic,
				vi_proc_ctx->pipe[pipe].chn[chn].status.lost_frame,
				vi_proc_ctx->pipe[pipe].chn[chn].status.vb_fail,
				vi_proc_ctx->pipe[pipe].chn[chn].status.size.width,
				vi_proc_ctx->pipe[pipe].chn[chn].status.size.height);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------VI HW STATUS------------------------------------\n");
	osal_seq_printf(entry->seqfile, "\t%3s\t%3s\t%-7s\t%10s\t%10s\t%10s\t%10s\t%10s\n",
		"PipeID", "ChnID", "Status", "CostTime(us)", "HwCostTime(us)",
		"MaxCostTime(us)", "HwMaxCostTime(us)", "HwPostTrigCnt");
	for (pipe = 0; pipe < VI_MAX_PIPE_NUM; pipe++) {
		if (!vi_proc_ctx->pipe[pipe].is_created)
			continue;

		for (chn = 0; chn < VI_MAX_CHN_NUM; chn++) {
			if (!vi_proc_ctx->pipe[pipe].chn[chn].enable)
				continue;

			osal_seq_printf(entry->seqfile, "\t%3d\t%3d\t%-7s\t%10d\t%10d\t%10d\t%10d\t%10d\n", pipe, chn,
				ctx->cfg_info.slot.pipe == pipe ? "RUNNING" : " IDLE ",
				vdev->isp.pipe[pipe].hw_status.cost_time,
				vdev->isp.pipe[pipe].hw_status.hw_cost_time,
				vdev->isp.pipe[pipe].hw_status.max_cost_time,
				vdev->isp.pipe[pipe].hw_status.hw_max_cost_time,
				vdev->isp.pipe[pipe].hw_status.hw_post_trig_cnt);
		}
	}

	return 0;
}

int vi_proc_init(struct vi_dev *vdev, void *shm)
{
	vi_shared_mem = shm;
	return 0;
}

void vi_proc_remove(void)
{
	vi_shared_mem = NULL;
}

int vi_create_proc(struct vi_dev *vdev)
{
	int ret = 0;
	osal_proc_entry *entry;

	ret = vi_proc_init(vdev, vdev->hw.shared_mem);
	if (ret < 0) {
		vi_pr(VI_ERR, "vi proc init failed\n");
		return ERR_VI_SYS_NOTREADY;
	}

	entry = osal_create_proc_entry(VI_PRC_NAME, NULL);
	if (!entry) {
		vi_pr(VI_ERR, "vi proc creation failed\n");
		return ERR_VI_SYS_NOTREADY;
	}
	entry->read = _vi_proc_read;
	entry->private_data = vdev;

	if (vi_dbg_proc_init(vdev) < 0) {
		vi_pr(VI_ERR, "vi_dbg proc init failed\n");
		return ERR_VI_SYS_NOTREADY;
	}

	return ret;
}

void vi_destroy_proc(struct vi_dev *vdev)
{
	osal_remove_proc_entry(VI_PRC_NAME, NULL);
	vi_dbg_proc_remove();
	vi_proc_remove();
}
