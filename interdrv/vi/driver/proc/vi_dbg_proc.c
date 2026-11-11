#include "osal.h"
#include "proc/vi_dbg_proc.h"
#include "vi_isp_buf_ctrl.h"
#include "vi_ip_types.h"
#include "vi_debug.h"

#define VI_DBG_PROC_NAME	"vi_dbg"

static int proc_isp_mode = 255;

static bool _vi_dbg_is_chip_debug_mode(int mode)
{
	return mode >= VI_DEBUG_MODE_AE_STATS && mode <= VI_DEBUG_MODE_ALL;
}

static int _vi_dbg_proc_read(osal_proc_entry *entry)
{
	struct vi_dev *vdev = (struct vi_dev *)entry->private_data;
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ISP_PRERAW0;
	enum sop_isp_fe_chn_num chn_num = ISP_FE_CH0;
	enum sop_isp_fe_chn_num chn_max = ISP_FE_CHN_MAX;
	u8 pipe = 0;
	u32 sofCnt1[ISP_PRERAW_MAX], sofCnt2[ISP_PRERAW_MAX];
	u32 frmCnt1[ISP_PRERAW_MAX], frmCnt2[ISP_PRERAW_MAX];
	u64 t2 = 0, t1 = 0;
	int i = 0;

	if (!vdev)
		return OSAL_EINVAL;

	if (proc_isp_mode == 255) {
		/* Full debug info */
		for (raw_num = ISP_PRERAW0; raw_num < ISP_PRERAW_MAX; raw_num++) {
			if (!ctx->csi[raw_num].cfg.is_enable)
				continue;
			pipe = ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0];
			sofCnt1[raw_num] = osal_atomic_read(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]);
			if (!ctx->csi[raw_num].cfg.scene_mode)
				frmCnt1[raw_num] = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);
			else
				frmCnt1[raw_num] = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);
		}

		osal_msleep(940);
		do {
			for (raw_num = ISP_PRERAW0; raw_num < ISP_PRERAW_MAX; raw_num++) {
				if (!ctx->csi[raw_num].cfg.is_enable)
					continue;
				pipe = ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0];
				sofCnt2[raw_num] = osal_atomic_read(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]);
				if (!ctx->csi[raw_num].cfg.scene_mode)
					frmCnt2[raw_num] = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);
				else
					frmCnt2[raw_num] = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);
			}
			t2 = osal_sched_clock();
		} while ((t2 - t1) < 1000000);

		osal_seq_printf(entry->seqfile, "[VI Post_Dbg_Info]\n");
		osal_seq_printf(entry->seqfile, "VIIspTopStatus0\t\t:0x%x\t\tVIIspTopStatus1\t\t:0x%x\n",
			ctx->dg_info.post_sts.top_sts_0,
			ctx->dg_info.post_sts.top_sts_1);

		osal_seq_printf(entry->seqfile, "[VI DMA_Dbg_Info]\n");
		for (i = 0; i < ctx->dg_info.dma_sts.wdma_cnt; i++)
			osal_seq_printf(entry->seqfile, "VIWdma%dErrStatus\t:0x%x\tVIWdma%dIdleStatus\t:0x%x\n",
				i + 1, ctx->dg_info.dma_sts.wdma_err[i],
				i + 1, ctx->dg_info.dma_sts.wdma_idle[i]);
		for (i = 0; i < ctx->dg_info.dma_sts.rdma_cnt; i++)
			osal_seq_printf(entry->seqfile, "VIRdma%dErrStatus\t:0x%x\tVIRdma%dIdleStatus\t:0x%x\n",
				i + 1, ctx->dg_info.dma_sts.rdma_err[i],
				i + 1, ctx->dg_info.dma_sts.rdma_idle[i]);

		for (raw_num = ISP_PRERAW0; raw_num < ISP_PRERAW_MAX; raw_num++) {
			if (!ctx->csi[raw_num].cfg.is_enable)
				continue;

			osal_seq_printf(entry->seqfile, "[VI ISP_FE_%d FE_Dbg_Info]\n", raw_num);
			osal_seq_printf(entry->seqfile, "VIPreFERawDbgSts\t:0x%x\t\tVIPreFEDbgInfo\t\t:0x%x\n",
				ctx->dg_info.fe_sts[raw_num].fe_idle_sts,
				ctx->dg_info.fe_sts[raw_num].fe_done_sts);
			osal_seq_printf(entry->seqfile, "[VI ISP_FE_%d]\n", raw_num);

			osal_seq_printf(entry->seqfile, "VIOutImgWidth\t\t:%4d\n", ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].w);
			osal_seq_printf(entry->seqfile, "VIOutImgHeight\t\t:%4d\n", ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].h);
			osal_seq_printf(entry->seqfile, "VIInImgWidth\t\t:%4d\n", ctx->csi[raw_num].cfg.geom.csibdg_width);
			osal_seq_printf(entry->seqfile, "VIInImgHeight\t\t:%4d\n", ctx->csi[raw_num].cfg.geom.csibdg_height);
			osal_seq_printf(entry->seqfile, "VIDevFPS\t\t:%4d\n", sofCnt2[raw_num] - sofCnt1[raw_num]);
			osal_seq_printf(entry->seqfile, "VIFPS\t\t\t:%4d\n", frmCnt2[raw_num] - frmCnt1[raw_num]);

			chn_max = ctx->csi[raw_num].cfg.is_yuv_sensor ?
				ctx->csi[raw_num].cfg.mux_mode + 1 : ctx->csi[raw_num].cfg.is_hdr_on + 1;
			for (chn_num = ISP_FE_CH0; chn_num < chn_max; chn_num++) {
				osal_seq_printf(entry->seqfile, "VISofCh%dCnt\t\t:%4d\n", chn_num,
					osal_atomic_read(&vdev->csi[raw_num].sof_cnt[chn_num]));
			}

			for (chn_num = ISP_FE_CH0; chn_num < chn_max; chn_num++) {
				pipe = ctx->csi[raw_num].cfg.is_hdr_on
					? ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0]
					: ctx->csi[raw_num].cfg.bind_pipe[chn_num];
				osal_seq_printf(entry->seqfile, "VIPreFECh%dCnt\t\t:%4d\n", chn_num,
					osal_atomic_read(&vdev->csi[raw_num].frm_num[chn_num]));
				osal_seq_printf(entry->seqfile, "VIPostPipe%dCnt\t\t:%4d\n", pipe,
					osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
			}

			osal_seq_printf(entry->seqfile, "VIDropCnt\t\t:%4d\n",
				osal_atomic_read(&vdev->csi[raw_num].drop_frm_num));
			osal_seq_printf(entry->seqfile, "VIDumpCnt\t\t:%4d\n",
				osal_atomic_read(&vdev->csi[raw_num].dump_frm_num));

			osal_seq_printf(entry->seqfile, "[VI ISP_FE_%d Csi_Dbg_Info]\n", raw_num);
			osal_seq_printf(entry->seqfile, "VICsiIntStatus0\t\t:0x%x\n",
				ctx->dg_info.bdg_dbg[raw_num].bdg_int_sts_0);
			osal_seq_printf(entry->seqfile, "VICsiIntStatus1\t\t:0x%x\n",
				ctx->dg_info.bdg_dbg[raw_num].bdg_int_sts_1);
			osal_seq_printf(entry->seqfile, "VICsiOverFlowCnt\t:%4d\n",
				ctx->dg_info.bdg_dbg[raw_num].bdg_fifo_of_cnt);

			for (chn_num = ISP_FE_CH0; chn_num < chn_max; chn_num++) {
				osal_seq_printf(entry->seqfile, "VICsiCh%dDbg0\t\t:0x%x\n", chn_num,
					ctx->dg_info.bdg_dbg[raw_num].chn_dbg[chn_num].dbg_0);
				osal_seq_printf(entry->seqfile, "VICsiCh%dDbg1\t\t:0x%x\n", chn_num,
					ctx->dg_info.bdg_dbg[raw_num].chn_dbg[chn_num].dbg_1);
				osal_seq_printf(entry->seqfile, "VICsiCh%dDbg2\t\t:0x%x\n", chn_num,
					ctx->dg_info.bdg_dbg[raw_num].chn_dbg[chn_num].dbg_2);
				osal_seq_printf(entry->seqfile, "VICsiCh%dDbg3\t\t:0x%x\n", chn_num,
					ctx->dg_info.bdg_dbg[raw_num].chn_dbg[chn_num].dbg_3);
			}

			osal_seq_printf(entry->seqfile, "[VI ISP_PIPE_%d Buf_Dbg_Info]\n", raw_num);
			pipe = ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0];
			osal_seq_printf(entry->seqfile, "VIPostOutBufEmpty\t:%4d\n",
				sop_isp_rdy_buf_empty(&vdev->isp.pipe[pipe].qbuf_q[ISP_FE_CH0]));
		}
	} else if (_vi_dbg_is_chip_debug_mode(proc_isp_mode)) {
		osal_seq_printf(entry->seqfile, "[VI Chip_Debug_Info]\n");
		if (!vi_debug_build_enabled()) {
			osal_seq_printf(entry->seqfile, "build=disabled\n");
			osal_seq_printf(entry->seqfile, "rebuild with CVI_VI_DEBUG=1 to enable modes 300..303\n");
		} else {
			osal_seq_printf(entry->seqfile, "build=enabled mode=%d output=kernel_log\n", proc_isp_mode);
			vi_debug_show(vdev);
		}
	}

	return 0;
}

static int _vi_dbg_proc_write(osal_proc_entry *entry, const char *buf, int count, long long *ppos)
{
	int mode;
	char cProcInputdata[32] = {'\0'};

	if (!buf || count >= (int)sizeof(cProcInputdata)) {
		vi_pr(VI_ERR, "Invalid input value\n");
		return OSAL_EINVAL;
	}

	osal_memcpy(cProcInputdata, buf, count);
	cProcInputdata[count] = '\0';

	mode = osal_strtoul(cProcInputdata, NULL, 10);

	proc_isp_mode = mode;
	if (_vi_dbg_is_chip_debug_mode(mode))
		vi_debug_set_dump_mode(mode);
	else
		vi_debug_set_dump_mode(VI_DEBUG_MODE_NONE);

	return count;
}

int vi_dbg_proc_init(struct vi_dev *vdev)
{
	osal_proc_entry *entry;

	entry = osal_create_proc_entry(VI_DBG_PROC_NAME, NULL);
	if (!entry) {
		vi_pr(VI_ERR, "vi_dbg proc creation failed\n");
		return OSAL_EAGAIN;
	}
	entry->read = _vi_dbg_proc_read;
	entry->write = _vi_dbg_proc_write;
	entry->private_data = vdev;

	return 0;
}

void vi_dbg_proc_remove(void)
{
	osal_remove_proc_entry(VI_DBG_PROC_NAME, NULL);
}
