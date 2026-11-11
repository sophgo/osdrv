#include "vi_fe_ip_ctrl.h"
#include "vi_raw_ip_ctrl.h"
#include "vi_dma_ctrl.h"
#include "vi_drv.h"
#include "base_ctx.h"
#include "comm_errno.h"

#define VI_CMDQ_BUF_SIZE	(0x20000)
#define TNR_DMA_TAIL_PADDING_SIZE	(0x80)

/*******************************************************
 *  MACRO defines
 ******************************************************/
#define CACL_DMA_SIZE(mempool, raw_num, id)				\
	do {								\
		bufsize = ispblk_dma_buf_get_size(ctx, raw_num, id);	\
		_mempool_pop(mempool, bufsize);				\
	} while (0)

#define CACL_AND_DMA_SETUP(mempool, raw_num, id)			\
	do {								\
		bufaddr = _mempool_get_addr(mempool);			\
		bufsize = ispblk_dma_config(ctx, raw_num, id, bufaddr);	\
		_mempool_pop(mempool, bufsize);				\
	} while (0)

/**
 * _vi_mempool_reset - reset the byteused and assigned buffer for each dma
 *
 */
void _vi_mempool_reset(struct _mempool *isp_mempool)
{
	isp_mempool->byteused = 0;
	isp_mempool->err = 0;
}

/**
 * _mempool_get_addr - get mempool's latest address.
 *
 * @return: the latest address of the mempool.
 */
static u64 _mempool_get_addr(struct _mempool *isp_mempool)
{
	return isp_mempool->base + isp_mempool->byteused;
}

/**
 * _mempool_pop - acquire a buffer-space from mempool.
 *
 * @param size: the space acquired.
 * @return: 0 on OOM (mempool->err is set sticky); o/w, the address of the buffer needed.
 *
 * Returns u64 (not int64_t) so callers that store the result into a u64 DMA
 * address can never silently coerce a negative error code into ~0xFFFFFFFF...
 * and program the DMA engine to write arbitrary physical memory. On OOM the
 * sticky err flag lets setup callers detect the failure and bail.
 */
static u64 _mempool_pop(struct _mempool *isp_mempool, u32 size)
{
	u64 addr;

	size = VI_ALIGN(size);

	if ((isp_mempool->byteused + size) > isp_mempool->size) {
		vi_pr(VI_ERR, "reserved_memory(0x%x) is not enough. byteused(0x%x) alloc_size(0x%x)\n",
				isp_mempool->size, isp_mempool->byteused, size);
		isp_mempool->err = 1;
		return 0;
	}

	addr = isp_mempool->base + isp_mempool->byteused;
	isp_mempool->byteused += size;

	return addr;
}

static u8 _vi_pre_fe_raw_buf_num(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	if (ctx->csi[raw_num].cfg.is_pre_fe_buf_single &&
	    !ctx->csi[raw_num].cfg.is_mux_dev &&
	    ctx->csi[raw_num].cfg.switch_info.cur_nums == 0)
		return 1;

	return OFFLINE_RAW_BUF_NUM;
}

void _vi_yuv_get_dma_size(struct isp_ctx *ctx, const enum sop_isp_raw raw_num)
{
	u32 bufsize = 0;
	u32 base = 0, dma = 0;
	u8 i = 0, j = 0;
	u8 chn_str = ctx->csi[raw_num].chn_str_num;
	u8 total_chn = chn_str + ctx->csi[raw_num].cfg.mux_mode + 1;

	base = csibdg_dma_find_hwid(raw_num, ISP_FE_CH0);

	for (i = chn_str; i < total_chn; i++) {
		dma = base + i - chn_str;

		for (j = 0; j < OFFLINE_YUV_BUF_NUM; j++) {
			bufsize = ispblk_dma_yuv_bypass_config(ctx, dma, 0, raw_num);
			vi_pr(VI_INFO, "YUV path dma_id = %d, buf_block = %d, mem byteused = 0x%x\n", dma, j, bufsize);
			_mempool_pop(&ctx->csi[raw_num].mempool, bufsize);
		}
	}
}

void _vi_pre_fe_get_dma_size(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u32 bufsize = 0;
	u8 i = 0;
	u64 buf_unalign = 0;
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;
	u32 fe_dma_id;
	enum sop_isp_fe_chn_num fe_chn = ISP_FE_CH0;
	bool ai_isp = ctx->csi[raw_num].cfg.is_ai_isp;
	u8 buf_num = _vi_pre_fe_raw_buf_num(ctx, raw_num);

	//bypass
	if (ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_BYPASS)
		return;

	if (ctx->csi[raw_num].cfg.is_yuv_sensor) {
		_vi_yuv_get_dma_size(ctx, raw_num);
		return;
	}

	if (_is_fe_post_offline(ctx) && raw_num < ISP_PRERAW_VIRT0) { //fe->dram->post
		fe_dma_id = csibdg_dma_find_hwid(raw_num, fe_chn);
		bufsize = ispblk_dma_buf_get_size(ctx, raw_num, fe_dma_id);
		for (i = 0; i < buf_num; i++) {
			buf_unalign = _mempool_get_addr(mempool);
			_mempool_pop(mempool, bufsize + (u32)(ai_isp ?
				VI_4K_ALIGN(buf_unalign) - buf_unalign : 0));
		}
	} else if (_is_fe_post_slice(ctx)) {
		fe_dma_id = csibdg_dma_find_hwid(raw_num, fe_chn);
		CACL_DMA_SIZE(mempool, raw_num, fe_dma_id);
	}
}

void _vi_pre_ai_isp_get_dma_size(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u32 bufsize = 0;
	u8 i = 0;
	u64 buf_unalign = 0;
	u32 fe_dma_id;
	enum sop_isp_fe_chn_num fe_chn = ISP_FE_CH0;
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;

	if (!ctx->csi[raw_num].cfg.is_ai_isp)
		return;

	if (ctx->csi[raw_num].cfg.is_yuv_sensor)
		return;

	fe_dma_id = csibdg_dma_find_hwid(raw_num, fe_chn);
	bufsize = ispblk_dma_buf_get_size(ctx, raw_num, fe_dma_id);
	for (i = 0; i < OFFLINE_RAW_BUF_NUM; i++) {
		buf_unalign = _mempool_get_addr(mempool);
		_mempool_pop(mempool, bufsize +
			(u32)(VI_4K_ALIGN(buf_unalign) - buf_unalign));
	}
}

void _vi_rawtop_get_dma_size(struct isp_ctx *ctx, int pipe)
{
	u32 bufsize = 0;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	//AE (cv190x: centralized DMA_CTL_AE_W, no LE/SE distinction)
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_AE_W);
	_mempool_pop(mempool, bufsize);
	_mempool_pop(mempool, bufsize);

	//CLSC (cv190x: centralized DMA_CTL_CLSC_R)
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_CLSC_R);
	_mempool_pop(mempool, bufsize);
	//af
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_AF_W);
	_mempool_pop(mempool, bufsize);
	_mempool_pop(mempool, bufsize);

	//lsc_hist
	_mempool_pop(mempool, bufsize);
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_LSCR_HIST);
	_mempool_pop(mempool, bufsize);

	//drc_poly
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_DRC_POLY_R);
	_mempool_pop(mempool, bufsize);
	_mempool_pop(mempool, bufsize);
}

static void _vi_mctf_buf_get_size(struct isp_ctx *ctx, int pipe)
{
	u64 bufaddr = 0;
	u32 bufsize = 0;
	u64 buf_unalign = 0;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	if (!ctx->is_3dnr_on)
		return;

	if (ctx->is_fbc_on) {
		buf_unalign = _mempool_get_addr(mempool);

		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));

		buf_unalign = _mempool_get_addr(mempool);
		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));

	} else {
		//TNR_ST_Y
		buf_unalign = _mempool_get_addr(mempool);

		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));

		//TNR_ST_C
		buf_unalign = _mempool_get_addr(mempool);
		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));
	}

	//TNR_ST_MO
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MO);
	_mempool_pop(mempool, bufsize);
	_mempool_pop(mempool, bufsize);
}

void _vi_yuvtop_get_dma_size(struct isp_ctx *ctx, int pipe)
{
	u32 bufsize = 0;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	//LDCI lmap
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_LDCI_W);
	_mempool_pop(mempool, bufsize);
	_mempool_pop(mempool, bufsize);

	//mctf y_st/c_st/mo_st
	_vi_mctf_buf_get_size(ctx, pipe);

	//cnr y
	bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_W);
	_mempool_pop(mempool, bufsize);
	_mempool_pop(mempool, bufsize);
}

void _vi_cmdq_get_dma_size(struct isp_ctx *ctx, int pipe)
{
	u32 bufsize = 0;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	bufsize += VI_CMDQ_BUF_SIZE;

	_mempool_pop(mempool, bufsize);
}

void _vi_get_pipe_dma_buf_size(struct isp_ctx *ctx, const uint8_t pipe)
{
	if (!ctx->pipe[pipe].cfg.is_enable)
		return;

	if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP && !ctx->is_rawreplay)
		return;

	_vi_rawtop_get_dma_size(ctx, pipe);
	_vi_yuvtop_get_dma_size(ctx, pipe);
	_vi_cmdq_get_dma_size(ctx, pipe);
}

void _vi_yuv_dma_setup(struct isp_ctx *ctx, const enum sop_isp_raw raw_num)
{
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;
	struct _membuf *pool = &ctx->csi[raw_num].bufpool;
	struct isp_buffer *b;
	u32 bufsize = 0;
	u32 base = 0, dma = 0;
	u8 i = 0, j = 0;
	u8 total_chn = ctx->csi[raw_num].cfg.mux_mode + 1;

	if (mempool->err) {
		vi_pr(VI_ERR, "mempool OOM, skip yuv dma setup (raw %u)\n", raw_num);
		return;
	}

	base = csibdg_dma_find_hwid(raw_num, ISP_FE_CH0);

	for (i = 0; i < total_chn; i++) {
		dma = base + i;

		for (j = 0; j < OFFLINE_YUV_BUF_NUM; j++) {
			b = osal_vmalloc(sizeof(*b));
			if (b == NULL) {
				vi_pr(VI_ERR, "yuv_buf isp_buf_%d vmalloc size(%zu) fail\n", j, sizeof(*b));
				return;
			}
			osal_memset(b, 0, sizeof(*b));
			b->raw_num = raw_num;
			b->chn_num = i;
			b->is_ext = INTERNAL_BUFFER;
			b->source = PRE_FE;
			bufsize = ispblk_dma_yuv_bypass_config(ctx, dma, 0, raw_num);
			pool->addrs.yuv_yuyv[i][j] = b->addr = _mempool_pop(mempool, bufsize);

			if (j == 0)
				ispblk_dma_setaddr(ctx, dma, b->addr);

			isp_buf_queue(&ctx->csi[raw_num].out_q[i], b);
		}
	}
}

static void _isp_preraw_fe_dma_dump(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u8 i = 0;
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;
	struct _membuf *csi_pool = &ctx->csi[raw_num].bufpool;
	u8 buf_num = _vi_pre_fe_raw_buf_num(ctx, raw_num);

	vi_pr(VI_INFO, "***************PRERAW_FE_%d************************\n", raw_num);
	for (i = 0; i < buf_num; i++)
		vi_pr(VI_INFO, "pre_fe_le(0x%llx)\n", csi_pool->addrs.pre_fe[ISP_FE_CH0][i]);

	if (ctx->csi[raw_num].cfg.is_yuv_sensor &&
		ctx->csi[raw_num].cfg.scene_mode != ISP_SCENE_BYPASS) {
		for (i = 0; i < ISP_FE_CHN_MAX; i++) {
			vi_pr(VI_INFO, "yuyv_yuv(0x%llx), yuyv_yuv(0x%llx)\n",
				csi_pool->addrs.yuv_yuyv[i][0], csi_pool->addrs.yuv_yuyv[i][1]);
		}
	}

	vi_pr(VI_INFO, "***************PRERAW_FE_%d************************\n", raw_num);

	vi_pr(VI_INFO, "*************************************************\n");
	vi_pr(VI_INFO, "VI total reserved memory(0x%x)\n", mempool->byteused);
	vi_pr(VI_INFO, "*************************************************\n");
}

static void _vi_rgb_dma_setup(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u64 bufaddr = 0;
	u64 buf_unalign = 0;
	u32 bufsize = 0;
	u8 i = 0;
	u32 fe_dma_id;
	struct isp_buffer *b;
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;
	struct _membuf *pool = &ctx->csi[raw_num].bufpool;
	u8 buf_num = _vi_pre_fe_raw_buf_num(ctx, raw_num);

	fe_dma_id = csibdg_dma_find_hwid(raw_num, ISP_FE_CH0);
	for (i = 0; i < buf_num; i++) {
		buf_unalign = _mempool_get_addr(mempool);
		bufaddr = ctx->csi[raw_num].cfg.is_ai_isp ? VI_4K_ALIGN(buf_unalign) : buf_unalign;
		bufsize = ispblk_dma_buf_get_size(ctx, raw_num, fe_dma_id);
		_mempool_pop(mempool, bufsize + (u32)(bufaddr - buf_unalign));

		b = osal_vzalloc(sizeof(*b));
		if (b == NULL) {
			vi_pr(VI_ERR, "raw_le isp_buf_%d vmalloc size(%zu) fail\n", i, sizeof(*b));
			return;
		}
		b->addr = bufaddr;
		b->raw_num = raw_num;
		b->chn_num = ISP_FE_CH0;
		b->ir_idx = i;
		b->is_ext = INTERNAL_BUFFER;
		b->source = PRE_FE;
		b->size = bufsize;
		pool->addrs.pre_fe[ISP_FE_CH0][i] = b->addr;
		isp_buf_queue(&ctx->csi[raw_num].out_q[ISP_FE_CH0], b);

		//default use idx 0 buffer
		if (i != 0)
			continue;
		if (ctx->csi[raw_num].cfg.is_ai_isp) {
			//dmaid is bggr, but tpu need rggb, so swap br
			ispblk_dma_config(ctx, raw_num, fe_dma_id + 3, bufaddr);
			ispblk_dma_config(ctx, raw_num, fe_dma_id + 2, bufaddr + bufsize / 4);
			ispblk_dma_config(ctx, raw_num, fe_dma_id + 0, bufaddr + bufsize / 2);
			ispblk_dma_config(ctx, raw_num, fe_dma_id + 1, bufaddr + 3 * bufsize / 4);
		} else {
			ispblk_dma_config(ctx, raw_num, fe_dma_id, bufaddr);
		}
	}
}

void _isp_pre_fe_dma_setup(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u64 bufaddr = 0;
	u32 bufsize = 0;
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;
	struct _membuf *bufpool = &ctx->csi[raw_num].bufpool;

	if (ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_BYPASS) { //YUV sensor
		return;
	}

	if (ctx->csi[raw_num].cfg.is_yuv_sensor) {
		_vi_yuv_dma_setup(ctx, raw_num);
		return;
	}

	// mux dev use phy raw buffer
	if (_is_fe_post_offline(ctx) && raw_num < ISP_PRERAW_VIRT0) { //fe->dram->post
		_vi_rgb_dma_setup(ctx, raw_num);
	} else if (_is_fe_post_slice(ctx)) {
		CACL_AND_DMA_SETUP(mempool, raw_num, csibdg_dma_find_hwid(raw_num, ISP_FE_CH0));
		bufpool->addrs.pre_fe[ISP_FE_CH0][BUF_IDX0] = bufaddr;
		ispblk_dma_setaddr(ctx, ISP_BLK_ID_DMA_CTL_PRE_RAW_VI_SEL_LE, bufaddr);
	}

	ispblk_slice_buf_config(ctx, phy_raw, _is_fe_post_slice(ctx));

	_isp_preraw_fe_dma_dump(ctx, raw_num);
}

static void _isp_pre_ai_isp_dma_dump(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u8 i = 0;
	struct _membuf *csi_pool = &ctx->csi[raw_num].bufpool;

	vi_pr(VI_INFO, "***************PRERAW_AI_ISP_%d************************\n", raw_num);

	for (i = 0; i < OFFLINE_RAW_BUF_NUM; i++)
		vi_pr(VI_INFO, "pre_ai_isp(0x%llx)\n", csi_pool->addrs.pre_ai_isp[ISP_FE_CH0][i]);

	vi_pr(VI_INFO, "************************************************\n");
}

void _isp_pre_ai_isp_dma_setup(struct isp_ctx *ctx, enum sop_isp_raw raw_num)
{
	u8 i = 0;
	u32 fe_dma_id;
	u64 bufaddr = 0;
	u64 buf_unalign = 0;
	u32 bufsize = 0;
	struct isp_buffer *b = NULL;
	struct _mempool *mempool = &ctx->csi[raw_num].mempool;
	struct _membuf *pool = &ctx->csi[raw_num].bufpool;

	if (!ctx->csi[raw_num].cfg.is_ai_isp)
		return;

	if (ctx->csi[raw_num].cfg.is_yuv_sensor)
		return;

	fe_dma_id = csibdg_dma_find_hwid(raw_num, ISP_FE_CH0);
	for (i = 0; i < OFFLINE_RAW_BUF_NUM; i++) {
		buf_unalign = _mempool_get_addr(mempool);
		bufaddr = VI_4K_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, raw_num, fe_dma_id);
		_mempool_pop(mempool, bufsize + (u32)(bufaddr - buf_unalign));
		b = osal_vzalloc(sizeof(*b));
		if (b == NULL) {
			vi_pr(VI_ERR, "raw_le isp_buf_%d vmalloc size(%zu) fail\n", i, sizeof(*b));
			return;
		}
		b->addr = bufaddr;
		b->size = bufsize;
		b->raw_num = raw_num;
		b->chn_num = ISP_FE_CH0;
		b->ir_idx = i;
		b->is_ext = INTERNAL_BUFFER;
		b->source = PRE_AI_ISP;
		pool->addrs.pre_ai_isp[ISP_FE_CH0][i] = b->addr;
		isp_buf_queue(&ctx->csi[raw_num].ai_isp_out_q[ISP_FE_CH0], b);
	}

	_isp_pre_ai_isp_dma_dump(ctx, raw_num);
}

/*isptop dma calculate*/

static void _isp_rawtop_dma_dump(struct isp_ctx *ctx, const u8 pipe)
{
	struct _membuf *bufpool = &ctx->pipe[pipe].bufpool;

	if (!ctx->pipe[pipe].cfg.is_enable)
		return;

	vi_pr(VI_INFO, "***************RAW_TOP************************\n");
	vi_pr(VI_INFO, "ae(0x%llx, 0x%llx)\n", bufpool->sync.sts_mem[0].ae_le.phy_addr,
							bufpool->sync.sts_mem[1].ae_le.phy_addr);
	vi_pr(VI_INFO, "clsc(0x%llx)\n", bufpool->addrs.clsc_r);
	vi_pr(VI_INFO, "af(0x%llx, 0x%llx)\n", bufpool->sync.sts_mem[BUF_IDX0].af.phy_addr,
		bufpool->sync.sts_mem[1].af.phy_addr);
	vi_pr(VI_INFO, "clsc(0x%llx, 0x%llx)\n", bufpool->sync.sts_mem[BUF_IDX0].lsc_hist.phy_addr,
		bufpool->sync.sts_mem[BUF_IDX1].lsc_hist.phy_addr);
	vi_pr(VI_INFO, "drc_poly(0x%llx, 0x%llx)\n", bufpool->addrs.drc_poly[BUF_IDX0],
		bufpool->addrs.drc_poly[BUF_IDX1]);

	vi_pr(VI_INFO, "*************************************************\n");
}

static void _isp_yuvtop_dma_dump(struct isp_ctx *ctx, const u8 pipe)
{
	struct _membuf *bufpool = &ctx->pipe[pipe].bufpool;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	if (!ctx->pipe[pipe].cfg.is_enable)
		return;

	vi_pr(VI_INFO, "***************YUV_TOP_%d************************\n", pipe);
	vi_pr(VI_INFO, "ldci_lmap(0x%llx, 0x%llx)\n",
			bufpool->addrs.ldci_lmap[BUF_IDX0],
			bufpool->addrs.ldci_lmap[BUF_IDX1]);
	vi_pr(VI_INFO, "tnr_y(0x%llx, 0x%llx)\n",
			bufpool->addrs.tdnr[TNR_ST_Y][BUF_IDX0],
			bufpool->addrs.tdnr[TNR_ST_Y][BUF_IDX1]);
	vi_pr(VI_INFO, "tnr_c(0x%llx, 0x%llx)\n",
			bufpool->addrs.tdnr[TNR_ST_C][BUF_IDX0],
			bufpool->addrs.tdnr[TNR_ST_C][BUF_IDX1]);
	vi_pr(VI_INFO, "tnr_mo(0x%llx, 0x%llx)\n",
			bufpool->addrs.tdnr[TNR_ST_MO][BUF_IDX0],
			bufpool->addrs.tdnr[TNR_ST_MO][BUF_IDX1]);
	vi_pr(VI_INFO, "cnr_y(0x%llx, 0x%llx)\n",
			bufpool->addrs.cnr[ISP_CNR_Y][BUF_IDX0],
			bufpool->addrs.cnr[ISP_CNR_Y][BUF_IDX1]);

	vi_pr(VI_INFO, "*************************************************\n");
	vi_pr(VI_INFO, "VI total reserved memory(0x%x)\n", mempool->byteused);
	vi_pr(VI_INFO, "*************************************************\n");
}

void _isp_rawtop_dma_setup(struct isp_ctx *ctx, const u8 pipe)
{
	u64 bufaddr = 0;
	u32 bufsize = 0;
	u32 ae, clsc;
	struct _membuf *bufpool = &ctx->pipe[pipe].bufpool;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	if (mempool->err) {
		vi_pr(VI_ERR, "mempool OOM, skip rawtop dma setup (pipe %u)\n", pipe);
		return;
	}

	ae = ISP_BLK_ID_DMA_CTL_AE_W;
	clsc = ISP_BLK_ID_DMA_CTL_CLSC_R;


	//AE (cv190x: centralized, no LE/SE distinction)
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ae);
	bufpool->sync.sts_mem[BUF_IDX0].ae_le.phy_addr = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX0].ae_le.size = bufsize;
	bufpool->sync.sts_mem[BUF_IDX1].ae_le.phy_addr = _mempool_pop(mempool, bufsize);
	bufpool->sync.sts_mem[BUF_IDX1].ae_le.size = bufsize;

	//CLSC (cv190x: centralized DMA_CTL_CLSC_R)
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, clsc);
	bufpool->addrs.clsc_r = bufaddr;

	ispblk_clsc_dma_config(ctx, pipe, bufpool->addrs.clsc_r);

	//af
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ISP_BLK_ID_DMA_CTL_AF_W);
	bufpool->sync.sts_mem[BUF_IDX0].af.phy_addr = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX0].af.size = bufsize;
	bufpool->sync.sts_mem[BUF_IDX1].af.phy_addr = _mempool_pop(mempool, bufsize);
	bufpool->sync.sts_mem[BUF_IDX1].af.size = bufsize;

	//lsc_hist
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ISP_BLK_ID_DMA_CTL_LSCR_HIST);
	bufpool->sync.sts_mem[BUF_IDX0].lsc_hist.phy_addr = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX0].lsc_hist.size = bufsize;
	bufpool->sync.sts_mem[BUF_IDX1].lsc_hist.phy_addr = _mempool_pop(mempool, bufsize);
	bufpool->sync.sts_mem[BUF_IDX1].lsc_hist.size = bufsize;

	//drc_poly
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ISP_BLK_ID_DMA_CTL_DRC_POLY_R);
	bufpool->addrs.drc_poly[BUF_IDX0] = bufaddr;
	bufpool->addrs.drc_poly[BUF_IDX1] = _mempool_pop(mempool, bufsize);

	_isp_rawtop_dma_dump(ctx, pipe);
}

static void _isp_mctf_dma_setup(struct isp_ctx *ctx, int pipe)
{
	u64 bufaddr = 0;
	u32 bufsize = 0;
	u64 buf_unalign = 0;
	struct _membuf *bufpool = &ctx->pipe[pipe].bufpool;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	if (!ctx->is_3dnr_on)
		return;

	//TNR_ST_Y/C
	if (ctx->is_fbc_on) {
		buf_unalign = _mempool_get_addr(mempool);

		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));
		bufpool->addrs.tdnr[TNR_ST_Y][BUF_IDX0] = bufaddr;

		buf_unalign = _mempool_get_addr(mempool);
		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));
		bufpool->addrs.tdnr[TNR_ST_C][BUF_IDX0] = bufaddr;
	} else {
		//TNR_ST_Y
		buf_unalign = _mempool_get_addr(mempool);
		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_Y);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));
		bufpool->addrs.tdnr[TNR_ST_Y][BUF_IDX0] = bufaddr;

		//TNR_ST_C
		buf_unalign = _mempool_get_addr(mempool);
		//ring buffer constraint. reg_base is 256 byte-align
		bufaddr = VI_256_ALIGN(buf_unalign);
		bufsize = ispblk_dma_buf_get_size(ctx, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_C);
		_mempool_pop(mempool, bufsize + TNR_DMA_TAIL_PADDING_SIZE + (u32)(bufaddr - buf_unalign));
		bufpool->addrs.tdnr[TNR_ST_C][BUF_IDX0] = bufaddr;
	}

	//TNR_LD_MO
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ISP_BLK_ID_DMA_CTL_TNR_ST_MO);
	bufpool->addrs.tdnr[TNR_ST_MO][BUF_IDX0] = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX0].mo.phy_addr = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX0].mo.size = bufsize;

	bufaddr = _mempool_get_addr(mempool);
	_mempool_pop(mempool, bufsize);
	bufpool->addrs.tdnr[TNR_ST_MO][BUF_IDX1] = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX1].mo.phy_addr = bufaddr;
	bufpool->sync.sts_mem[BUF_IDX1].mo.size = bufsize;
}

void _isp_yuvtop_dma_setup(struct isp_ctx *ctx, const u8 pipe)
{
	u64 bufaddr = 0;
	u32 bufsize = 0;
	struct _membuf *bufpool = &ctx->pipe[pipe].bufpool;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	if (mempool->err) {
		vi_pr(VI_ERR, "mempool OOM, skip yuvtop dma setup (pipe %u)\n", pipe);
		return;
	}

	//LDCI lmap
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ISP_BLK_ID_DMA_CTL_LDCI_W);
	bufpool->addrs.ldci_lmap[BUF_IDX0] = bufaddr;
	bufpool->addrs.ldci_lmap[BUF_IDX1] = _mempool_pop(mempool, bufsize);
	bufpool->sync.sts_mem[BUF_IDX0].ldci_hist.phy_addr = bufpool->addrs.ldci_lmap[BUF_IDX0];
	bufpool->sync.sts_mem[BUF_IDX0].ldci_hist.size = bufsize;
	bufpool->sync.sts_mem[BUF_IDX1].ldci_hist.phy_addr = bufpool->addrs.ldci_lmap[BUF_IDX1];
	bufpool->sync.sts_mem[BUF_IDX1].ldci_hist.size = bufsize;

	//mctf tnr y,c,mo
	_isp_mctf_dma_setup(ctx, pipe);

	//cnr y
	bufaddr = _mempool_get_addr(mempool);
	CACL_DMA_SIZE(mempool, pipe, ISP_BLK_ID_DMA_CTL_CNR_Y_W);
	bufpool->addrs.cnr[ISP_CNR_Y][BUF_IDX0] = bufaddr;
	bufpool->addrs.cnr[ISP_CNR_Y][BUF_IDX1] = _mempool_pop(mempool, bufsize);

	_isp_yuvtop_dma_dump(ctx, pipe);
}

void _isp_cmdq_dma_setup(struct isp_ctx *ctx, const u8 pipe)
{
	u64 bufaddr = 0;
	struct _mempool *mempool = &ctx->pipe[pipe].mempool;

	if (mempool->err) {
		vi_pr(VI_ERR, "mempool OOM, skip cmdq dma setup (pipe %u)\n", pipe);
		return;
	}

	bufaddr = _mempool_get_addr(mempool);
	ctx->pipe[pipe].cfg.cmdq_buf.buf_size = VI_CMDQ_BUF_SIZE;
	ctx->pipe[pipe].cfg.cmdq_buf.phy_addr = bufaddr;
	ctx->pipe[pipe].cfg.cmdq_buf.vir_addr = osal_phys_to_virt(bufaddr);
	_mempool_pop(mempool, VI_CMDQ_BUF_SIZE);
}

void _vi_dma_setup(struct isp_ctx *ctx, uint8_t pipe)
{

	if (!ctx->pipe[pipe].cfg.is_enable)
		return;
	if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP && !ctx->is_rawreplay)
		return;

	_isp_rawtop_dma_setup(ctx, pipe);
	_isp_yuvtop_dma_setup(ctx, pipe);
	_isp_cmdq_dma_setup(ctx, pipe);

	if (ctx->pipe[pipe].mempool.err)
		vi_pr(VI_ERR, "pipe %u dma setup incomplete: reserved memory exhausted\n", pipe);
}
