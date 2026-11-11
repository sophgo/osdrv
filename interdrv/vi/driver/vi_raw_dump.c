#include "vi_raw_dump.h"
#include "vi_fe_ip_ctrl.h"
#include "comm_errno.h"
#include "vb.h"

void _isp_fe_raw_dump_cfg(struct vi_dev *vdev, const enum sop_isp_raw raw_num, const u8 chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b = NULL;
	struct isp_queue *fe_out_q = &vdev->csi[raw_num].raw_dump.buf_q[chn_num];
	u32 dmaid;

	dmaid = csibdg_dma_find_hwid(raw_num, chn_num);

	vi_pr(VI_DBG, "fe_be raw_dump cfg start\n");

	b = isp_buf_next(fe_out_q);
	if (b == NULL) {
		vi_pr(VI_ERR, "Pre_fe_%d LE raw_dump outbuf is empty\n", raw_num);
		return;
	}

	if (chn_num == ISP_FE_CH0) {
		if (ctx->csi[raw_num].cfg.geom.rawdump_crop[chn_num].w &&
			ctx->csi[raw_num].cfg.geom.rawdump_crop[chn_num].h) {
			vi_pr(VI_DBG, "rawdump_crop w(%d), h(%d)\n",
				ctx->csi[raw_num].cfg.geom.rawdump_crop[chn_num].w,
				ctx->csi[raw_num].cfg.geom.rawdump_crop[chn_num].h);
			vi_pr(VI_DBG, "b->crop x(%d), y(%d), w(%d), h(%d)\n",
				b->crop.x, b->crop.y, b->crop.w, b->crop.h);
			ispblk_csibdg_wdma_crop_config(ctx, raw_num, b->crop, 1);
		} else {
			ispblk_csibdg_wdma_crop_config(ctx, raw_num, b->crop, 0);
		}
	}

	ispblk_dma_setaddr(ctx, dmaid, b->addr);
	ispblk_csidbg_dma_wr_en(ctx, raw_num, chn_num, 1);

	osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num], RAWDUMP_PREPARE_DONE);

	/* raw_dump 期间挂起 FE 侧 IP（芯片差异，见 vi_chip_ops）：cv184x 存 CLSC enable+临时关；
	 * cv190x CLSC 在 raw_top、不在 FE dump 路径 → ops 为 NULL，自动跳过。 */
	if (vdev->chip_ops->fe_raw_dump_suspend)
		vdev->chip_ops->fe_raw_dump_suspend(ctx, raw_num, chn_num);
}

static int isp_dump_raw_wait_cond_func(const void *param)
{
	osal_atomic *flag = (osal_atomic *)param;

	return osal_atomic_read(flag) == RAWDUMP_DONE;
}

int isp_raw_dump(struct vi_dev *vdev, struct raw_dump_info *dump)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b;
	int ret = 0;
	u8 chn = 0;
	u8 raw_num = dump[0].raw_dump.raw_num;
	u8 chn_max = ctx->csi[raw_num].cfg.is_hdr_on + 1;

	if (vdev->csi[raw_num].raw_dump.isp_byr[ISP_FE_CH0] != 0 || vdev->csi[raw_num].raw_dump.isp_byr[ISP_FE_CH1] != 0) {
		vi_pr(VI_ERR, "Release buffer first, call put pipe dump\n");
		dump[0].is_b_not_rls = true;
		ret = ERR_VI_INVALID_PARA;
		return ret;
	}

	for (chn = 0; chn < chn_max; chn++) {
		b = osal_vzalloc(sizeof(*b));
		if (b == NULL) {
			vi_pr(VI_ERR, "fail to malloc isp_buffer\n");
			return ERR_VI_NOMEM;
		}
		b->addr = dump[chn].raw_dump.phy_addr;
		b->raw_num = raw_num;
		b->crop = ctx->csi[raw_num].cfg.geom.rawdump_crop[chn];
		b->vb_blk = vb_phys_addr2handle(dump[chn].raw_dump.phy_addr);
		vi_pr(VI_DBG, "b->crop x(%d), y(%d), w(%d), h(%d)\n",
				b->crop.x, b->crop.y, b->crop.w, b->crop.h);

		vi_pr(VI_DBG, "raw_num=%d enque raw_dump chn_%d\n", raw_num, chn);

		isp_buf_queue(&vdev->csi[raw_num].raw_dump.buf_q[chn], b);

		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn], RAWDUMP_START);
	}

	ret = osal_wait_timeout_interruptible(
		&vdev->csi[raw_num].int_wait_q, isp_dump_raw_wait_cond_func, &vdev->csi[raw_num].int_flag,
		dump[0].time_out);

	osal_atomic_set(&vdev->csi[raw_num].int_flag, RAWDUMP_IDLE);
	if (!ret) {
		vi_pr(VI_ERR, "vi get raw timeout(%d)\n", dump[0].time_out);
		dump[0].is_timeout = true;
		ret = ERR_VI_CFG_TIMEOUT;
		goto raw_dump_fail;
	}

	for (chn = 0; chn < chn_max; chn++) {
		vdev->csi[raw_num].raw_dump.isp_byr[chn] = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_dq[chn]);
		if (vdev->csi[raw_num].raw_dump.isp_byr[chn] == NULL) {
			vi_pr(VI_ERR, "Get raw_le dump buffer time_out(%d)\n", dump[chn].time_out);
			dump[chn].is_timeout = true;
			ret = ERR_VI_CFG_TIMEOUT;
			goto raw_dump_fail;
		}

		dump[chn].src_w		= vdev->csi[raw_num].raw_dump.isp_byr[chn]->crop.w;
		dump[chn].src_h		= vdev->csi[raw_num].raw_dump.isp_byr[chn]->crop.h;
		dump[chn].crop_x	= vdev->csi[raw_num].raw_dump.isp_byr[chn]->crop.x;
		dump[chn].crop_y	= vdev->csi[raw_num].raw_dump.isp_byr[chn]->crop.y;
		dump[chn].frm_num	= vdev->csi[raw_num].raw_dump.isp_byr[chn]->frm_num;
		dump[chn].pts		= vdev->csi[raw_num].raw_dump.isp_byr[chn]->tv.tv_sec * 1000000
						 + vdev->csi[raw_num].raw_dump.isp_byr[chn]->tv.tv_usec;
	}

	return 0;

raw_dump_fail:
	for (chn = 0; chn < chn_max; chn++) {
		if (vdev->csi[raw_num].raw_dump.isp_byr[chn])
			osal_vfree(vdev->csi[raw_num].raw_dump.isp_byr[chn]);
		vdev->csi[raw_num].raw_dump.isp_byr[chn] = NULL;
	}

	return ret;
}

void free_isp_byr(struct vi_dev *vdev, u8 pipe)
{
	u8 chn = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ctx->pipe[pipe].cfg.bind_raw;
	u8 chn_max = ctx->csi[raw_num].cfg.is_hdr_on + 1;

	for (chn = 0; chn < chn_max; chn++) {
		if (vdev->csi[raw_num].raw_dump.isp_byr[chn])
			osal_vfree(vdev->csi[raw_num].raw_dump.isp_byr[chn]);
		vdev->csi[raw_num].raw_dump.isp_byr[chn] = NULL;
	}
}

int isp_start_smooth_raw_dump(struct vi_dev *vdev, struct sop_vip_isp_smooth_raw_param *pstSmoothRawParam)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b = NULL;
	int ret = 0;
	u8 frm_num, chn, chn_max, i = 0;
	struct vi_rect rawdump_crop;
	enum sop_isp_raw raw_num;
	struct sop_vip_isp_raw_blk *raw_blk;

	if (pstSmoothRawParam->raw_num > VI_MAX_PIPE_NUM - 1)
		return ERR_VI_INVALID_PIPEID;

	raw_blk = (struct sop_vip_isp_raw_blk *)osal_phys_to_virt(pstSmoothRawParam->raw_blk_phyaddr);
	raw_num = ctx->pipe[pstSmoothRawParam->raw_num].cfg.bind_raw;
	frm_num = pstSmoothRawParam->frm_num;
	chn_max = ctx->csi[raw_num].cfg.is_hdr_on + 1;

	rawdump_crop.x = raw_blk->crop_x;
	rawdump_crop.y = raw_blk->crop_y;
	rawdump_crop.w = raw_blk->src_w;
	rawdump_crop.h = raw_blk->src_h;
	ctx->csi[raw_num].cfg.geom.rawdump_crop[ISP_FE_CH0] =
		ctx->csi[raw_num].cfg.geom.rawdump_crop[ISP_FE_CH1] = rawdump_crop;

	do {
		for (chn = 0; chn < chn_max; chn++) {
			b = osal_vzalloc(sizeof(*b));
			if (b == NULL) {
				vi_pr(VI_ERR, "chn_%d osal_vmalloc size(%zu) fail\n", chn, sizeof(*b));
				ret = -1;
				goto err;
			}
			b->addr = (raw_blk + i)->raw_dump.phy_addr;
			b->raw_num = raw_num;
			b->crop = rawdump_crop;
			b->vb_blk = vb_phys_addr2handle((raw_blk + i)->raw_dump.phy_addr);
			vi_pr(VI_DBG, "raw_num=%d enque raw_dump chn_%d 0x%llx, crop x(%d), y(%d), w(%d), h(%d)\n",
				raw_num, chn, b->addr,
				b->crop.x, b->crop.y, b->crop.w, b->crop.h);
			isp_buf_queue(&vdev->csi[raw_num].raw_dump.buf_q[chn], b);
			i++;
		}
	} while (i < frm_num);

	osal_atomic_set(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en, SMOOTH_RAWDUMP_START);
	osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH0], RAWDUMP_START);
	if (ctx->csi[raw_num].cfg.is_hdr_on)
		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH1], RAWDUMP_START);

	return ret;
err:
	for (chn = 0; chn < chn_max; chn++) {
		while ((b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_q[chn])) != NULL)
			osal_vfree(b);
		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn], RAWDUMP_IDLE);
	}

	osal_atomic_set(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en, SMOOTH_RAWDUMP_IDLE);

	return ret;
}

static int isp_stop_dump_raw_wait_cond_func(const void *param)
{
	osal_atomic *isp_smooth_raw_dump_en = (osal_atomic *)param;

	return osal_atomic_read(isp_smooth_raw_dump_en) == SMOOTH_RAWDUMP_IDLE;
}

int isp_stop_smooth_raw_dump(struct vi_dev *vdev, struct sop_vip_isp_smooth_raw_param *pstSmoothRawParam)
{
	int ret = 0;
	enum sop_isp_raw raw_num;
	u8 pipe = pstSmoothRawParam->raw_num;
	struct isp_ctx *ctx = &vdev->ctx;

	if (pipe > VI_MAX_PIPE_NUM - 1)
		return ERR_VI_INVALID_PIPEID;

	raw_num = ctx->pipe[pipe].cfg.bind_raw;

	osal_atomic_set(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en, SMOOTH_RAWDUMP_STOP);

	ret = osal_wait_timeout_interruptible(
		&vdev->csi[raw_num].int_wait_q, isp_stop_dump_raw_wait_cond_func,
		&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en, 3000);

	if (!ret) {
		vi_pr(VI_ERR, "vi stop raw timeout\n");
		ret = ERR_VI_CFG_TIMEOUT;
		return ret;
	}

	vi_pr(VI_DBG, "stop smooth raw dump\n");

	/* External raw-dump buffers are released by a workqueue.  Flush it before
	 * returning so userspace can safely release its own VB references and
	 * destroy the private pool.
	 */
	isp_raw_dump_vb_flush(vdev);

	return 0;
}

int isp_get_smooth_raw_dump(struct vi_dev *vdev, struct raw_dump_info *dump)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b = NULL;
	int ret = 0;
	u8 raw_num = dump[0].raw_dump.raw_num;
	u8 chn = 0, chn_max;

	vi_pr(VI_DBG, "raw_num(%d) get smooth raw dump\n", raw_num);

	if (isp_buf_empty(&vdev->csi[raw_num].raw_dump.buf_dq[chn])) {
		osal_atomic_set(&vdev->csi[raw_num].int_flag, RAWDUMP_START);
		ret = osal_wait_timeout_interruptible(
			&vdev->csi[raw_num].int_wait_q, isp_dump_raw_wait_cond_func, &vdev->csi[raw_num].int_flag,
			dump->time_out);

		osal_atomic_set(&vdev->csi[raw_num].int_flag, RAWDUMP_IDLE);
		if (!ret) {
			vi_pr(VI_ERR, "vi get raw timeout(%d)\n", dump[0].time_out);
			dump[0].is_timeout = true;
			ret = ERR_VI_CFG_TIMEOUT;
			return ret;
		}
	} else {
		vi_pr(VI_DBG, "no need to wait, buf_dq not empty\n");
	}

	chn_max = ctx->csi[raw_num].cfg.is_hdr_on + 1;
	for (chn = 0; chn < chn_max; chn++) {
		b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_dq[chn]);
		if (b == NULL) {
			vi_pr(VI_ERR, "Get raw_ch%d dump buffer fail(%d)\n", chn, dump[chn].time_out);
			osal_vfree(b);
			dump[chn].is_timeout = true;
			ret = ERR_VI_CFG_TIMEOUT;
			return ret;
		}

		osal_memset(&dump[chn], 0, sizeof(struct raw_dump_info));
		vi_pr(VI_DBG, "raw_ch%d phy_addr=0x%llx byr_size=%d frm_num=%d\n",
			chn, b->addr, b->byr_size, b->frm_num);

		dump[chn].src_w             = b->crop.w;
		dump[chn].src_h             = b->crop.h;
		dump[chn].crop_x            = b->crop.x;
		dump[chn].crop_y            = b->crop.y;
		dump[chn].frm_num           = b->frm_num;
		dump[chn].raw_dump.size     = b->byr_size;
		dump[chn].raw_dump.phy_addr = b->addr;
		dump[chn].pts               = b->tv.tv_sec * 1000000 + b->tv.tv_usec;
		osal_vfree(b);
	}

	return 0;
}

int isp_put_smooth_raw_dump(struct vi_dev *vdev, struct raw_dump_info *dump)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b = NULL;
	u8 chn, chn_max;
	u8 raw_num;

	raw_num = dump[0].raw_dump.raw_num;
	chn_max = ctx->csi[raw_num].cfg.is_hdr_on + 1;

	for (chn = 0; chn < chn_max; chn++) {
		b = osal_vzalloc(sizeof(*b));
		if (b == NULL) {
			vi_pr(VI_ERR, "le osal_vmalloc size(%zu) fail\n", sizeof(*b));
			osal_vfree(b);
			return -1;
		}
		b->addr = dump[chn].raw_dump.phy_addr;
		b->raw_num = raw_num;
		b->crop = ctx->csi[raw_num].cfg.geom.rawdump_crop[chn];
		b->vb_blk = vb_phys_addr2handle(dump[chn].raw_dump.phy_addr);
		vi_pr(VI_DBG, "raw_num=%d enque raw_dump 0x%llx, crop x(%d), y(%d), w(%d), h(%d)\n",
			raw_num, b->addr,
			b->crop.x, b->crop.y, b->crop.w, b->crop.h);
		isp_buf_queue(&vdev->csi[raw_num].raw_dump.buf_q[chn], b);
	}

	return 0;
}

static void smooth_rawdump_buffer_check(struct vi_dev *vdev, const enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b = NULL;
	u8 chn = 0;
	u8 chn_max = ctx->csi[raw_num].cfg.is_hdr_on + 1;
	struct isp_queue *raw_buf_dq = NULL, *raw_buf_q = NULL;

	for (chn = 0; chn < chn_max; chn++) {
		raw_buf_dq = &vdev->csi[raw_num].raw_dump.buf_dq[chn];
		raw_buf_q = &vdev->csi[raw_num].raw_dump.buf_q[chn];

		if (isp_buf_empty(raw_buf_q) || isp_buf_overflow(raw_buf_dq)) {
			b = isp_buf_remove(raw_buf_dq);
			if (b == NULL) {
				continue;
			}

			isp_buf_queue(raw_buf_q, b);

			vi_pr(VI_DBG, "raw_%d dq is_empty %d\n", raw_num, isp_buf_empty(raw_buf_dq));
		}
	}
}

void _isp_raw_dump_chk(struct vi_dev *vdev, const enum sop_isp_raw raw_num, const u32 frm_num)
{
	switch (osal_atomic_read(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en)) {
	default:
	case SMOOTH_RAWDUMP_IDLE:
	{
		vi_pr(VI_DBG, "raw(%d) wake up wait_q\n", raw_num);

		osal_atomic_set(&vdev->csi[raw_num].int_flag, RAWDUMP_DONE);
		osal_wait_wakeup_interruptible(&vdev->csi[raw_num].int_wait_q);

		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH0], RAWDUMP_IDLE);
		if (vdev->ctx.csi[raw_num].cfg.is_hdr_on)
			osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH1], RAWDUMP_IDLE);
		return;
	}
	case SMOOTH_RAWDUMP_START:
	{
		vi_pr(VI_DBG, "raw(%d) wake up wait_q smooth frm=%d\n", raw_num, frm_num);

		smooth_rawdump_buffer_check(vdev, raw_num);
		if (osal_atomic_read(&vdev->csi[raw_num].int_flag) == RAWDUMP_START) {
			osal_atomic_set(&vdev->csi[raw_num].int_flag, RAWDUMP_DONE);
			osal_wait_wakeup_interruptible(&vdev->csi[raw_num].int_wait_q);
		}
		return;
	}
	case SMOOTH_RAWDUMP_STOP:
	{
		struct isp_buffer *b = NULL;

		vi_pr(VI_DBG, "raw(%d) stop dump smooth\n", raw_num);

		while ((b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_dq[ISP_FE_CH0])) != NULL)
			osal_vfree(b);
		while ((b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_dq[ISP_FE_CH1])) != NULL)
			osal_vfree(b);
		while ((b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_q[ISP_FE_CH0])) != NULL)
			osal_vfree(b);
		while ((b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_q[ISP_FE_CH1])) != NULL)
			osal_vfree(b);

		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH0], RAWDUMP_IDLE);
		if (vdev->ctx.csi[raw_num].cfg.is_hdr_on)
			osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH1], RAWDUMP_IDLE);
		osal_atomic_set(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en, SMOOTH_RAWDUMP_IDLE);

		osal_wait_wakeup_interruptible(&vdev->csi[raw_num].int_wait_q);

		return;
	}
	}
}

static void raw_dump_wq_handler(osal_workqueue *worker)
{
	struct raw_dump_work *dump_work = osal_container_of((void *)worker, struct raw_dump_work, worker);
	struct isp_buffer *buf = NULL;
	vb_blk blk = 0;

	do {
		buf = isp_buf_remove(&dump_work->raw_dump_vb_q);
		if (buf) {
			if (buf->is_ext == INTERNAL_BUFFER) {
				vi_pr(VI_ERR, "buf is invalid\n");
				continue;
			}

			//for ai bnr buf->addr is invalid
			blk = vb_phys_addr2handle(buf->addr);
			if (blk != VB_INVALID_HANDLE)
				vb_release_block(blk);
			osal_kfree(buf);
		}

	} while (buf);
}

void isp_raw_dump_vb_queue(struct vi_dev *vdev, struct isp_buffer *buf, bool try2sched)
{
	isp_buf_queue(&vdev->raw_dump_work.raw_dump_vb_q, buf);

	if (try2sched)
		osal_workqueue_schedule(&vdev->raw_dump_work.worker);
}

void isp_raw_dump_vb_flush(struct vi_dev *vdev)
{
	/* Ignore the schedule result: work may already be pending, and flush_work
	 * below waits for that execution to finish.
	 */
	osal_workqueue_schedule(&vdev->raw_dump_work.worker);
	osal_workqueue_flush(&vdev->raw_dump_work.worker);
}

void isp_raw_dump_init(struct vi_dev *vdev)
{
	isp_buf_init(&vdev->raw_dump_work.raw_dump_vb_q);
	OSAL_INIT_LIST_HEAD(&vdev->raw_dump_work.raw_dump_vb_q.rdy_queue);
	vdev->raw_dump_work.raw_dump_vb_q.num_rdy = 0;
	vdev->raw_dump_work.raw_dump_vb_q.raw_num = 0;
	osal_workqueue_init(&vdev->raw_dump_work.worker, raw_dump_wq_handler);
}

void isp_raw_dump_deinit(struct vi_dev *vdev)
{
	raw_dump_wq_handler(&vdev->raw_dump_work.worker);
	osal_workqueue_destroy(&vdev->raw_dump_work.worker);
	isp_buf_destroy(&vdev->raw_dump_work.raw_dump_vb_q);
}
