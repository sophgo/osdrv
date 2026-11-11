#include "vi.h"
#include "vi_params.h"
#include "comm_errno.h"
#include "base_common.h"
#include "base_cb.h"
#include "cif_cb.h"
#include "vpss_cb.h"
#include "venc_cb.h"
#include "vi_cb.h"
#include "ldc_cb.h"
#include "snsr_cb.h"
#include "vbq.h"

#include "cmdq.h"
#include "vi_sys.h"
#include "comm_math.h"
#include "vi_dma_ctrl.h"
#include "vi_fe_ip_ctrl.h"
#include "vi_subsys_ctrl.h"
#include "vi_raw_ip_ctrl.h"
#include "vi_rgb_ip_ctrl.h"
#include "vi_yuv_ip_ctrl.h"
#include "vi_tun_ip_ctrl.h"
#include "vi_isp_buf_ctrl.h"
#include "vi_debug.h"

#include "vi_perf_chk.h"
#include "vi_raw_dump.h"

#include "vi_misc.h"
#include "vi_ext.h"

#ifdef __KERNEL__
#include <linux/kernel.h>
#else
#include <stdio.h>
#endif

#define VI_MAX_LIST_NUM		(0x20)
#define VI_TIMEOUT_MS		(1000)

static u32 vi_first_set_bit(u32 mask)
{
	u32 bit = 0;

	while (mask && !(mask & 1)) {
		mask >>= 1;
		bit++;
	}
	return bit;
}

/*******************************************************
 *  Global variables
 ******************************************************/
struct overflow_info *g_overflow_info;

enum sop_isp_state {
	ISP_STATE_IDLE,
	ISP_STATE_RUNNING,
	ISP_STATE_PREPARE,
};

enum sop_isp_bw_limit {
	ISP_BW_LIMIT_RDMA,
	ISP_BW_LIMIT_WDMA0,
	ISP_BW_LIMIT_WDMA1,
	ISP_BW_LIMIT_MAX,
};

enum sop_vi_err {
	ISP_SUCCESS,
	ISP_NO_BUFFER,
	ISP_ERROR,
	ISP_STOP,
	ISP_DROP_FRM,
	ISP_RUNNING,
};

struct _vi_gdc_cb_param {
	mmf_chn_s chn;
	enum gdc_usage usage;
};

struct _vi_buffer {
	__u32			pipe_id; // raw_id
	__u32			chn_id; // out_buf_chn
	__u32			sequence;
	osal_timeval		tv;
	__u32			reserved;
};

/*******************************************************
 *  Internal APIs
 ******************************************************/
static inline void _vi_wake_up_post_th(struct vi_dev *vdev)
{
	enum E_VI_TH th_id = E_VI_TH_POSTRAW;

	osal_atomic_set(&vdev->vi_th[th_id].flag, vdev->chip_ops->preraw_max);
	osal_tasklet_schedule(&vdev->vi_th[th_id].tasklet);
}

static void vi_gdc_callback(struct vi_dev *vdev, void *param, vb_blk blk)
{
	struct _vi_gdc_cb_param *_param = param;
	int pipe, chn;

	if (!param)
		return;

	pipe = _param->chn.dev_id;
	chn = _param->chn.chn_id;

	vi_pr(VI_DBG, "vi pipe(%d) chn(%d) usage(%d)\n", pipe, chn, _param->usage);
	osal_atomic_set(&vdev->isp.pipe[pipe].mesh[chn].gdc_flag, 0);
	if (blk != VB_INVALID_HANDLE)
		vb_done_handler(_param->chn, CHN_TYPE_OUT, &vdev->isp.pipe[pipe].vi_jobs[chn], blk);
	osal_vfree(param);
}

static s32 _mesh_gdc_do_op_cb(enum gdc_usage usage, const void *usage_param,
			      struct vb_s *vb_in, pixel_format_e pixformat, u64 mesh_addr,
			      u8 sync_io, void *cb_param, u32 cb_param_size,
			      mod_id_e mod_id, rotation_e rotation)
{
	struct mesh_gdc_cfg cfg;
	struct base_exe_m_cb exe_cb;

	osal_memset(&cfg, 0, sizeof(cfg));
	cfg.usage = usage;
	cfg.usage_param = usage_param;
	cfg.vb_in = vb_in;
	cfg.pix_format = pixformat;
	cfg.mesh_addr = mesh_addr;
	cfg.sync_io = sync_io;
	cfg.cb_param = cb_param;
	cfg.cb_param_size = cb_param_size;
	cfg.rotation = rotation;

	exe_cb.callee = E_MODULE_LDC;
	exe_cb.caller = E_MODULE_VI;
	exe_cb.cmd_id = LDC_CB_MESH_GDC_OP;
	exe_cb.data   = &cfg;
	return base_exe_module_cb(&exe_cb);
}

static void _vi_release_ext_buf(u64 phy_addr)
{
	vb_blk blk = 0;

	blk = vb_phys_addr2handle(phy_addr);
	if (blk != VB_INVALID_HANDLE) {
		vb_release_block(blk);
	}
}

void isp_snr_cfg_enq(struct isp_snr_cfg *snr_cfg_queue, struct sop_isp_snr_update *snr_node)
{
	unsigned long flags;
	struct _isp_snr_i2c_node *n;
	struct _isp_crop_node  *c_n;
	struct isp_snr_queue *snr_i2c_queue = &snr_cfg_queue->i2c_queue;
	struct isp_snr_queue *snr_crop_queue = &snr_cfg_queue->crop_queue;

	if (snr_node == NULL)
		return;

	osal_spin_lock_irqsave(&snr_cfg_queue->lock, &flags);

	if (snr_node->snr_cfg_node.isp.need_update) {
		c_n = osal_kmalloc(sizeof(*c_n), OSAL_GFP_ATOMIC);
		if (c_n == NULL) {
			vi_pr(VI_ERR, "SNR cfg node alloc size(%zu) fail\n", sizeof(*n));
			osal_spin_unlock_irqrestore(&snr_cfg_queue->lock, &flags);
			return;
		}
		osal_memcpy(&c_n->n, &snr_node->snr_cfg_node.isp, sizeof(struct snsr_isp_s));
		osal_list_add_tail(&c_n->list, &snr_crop_queue->list);
	}

	if (snr_node->snr_cfg_node.snsr.need_update) {
		if (snr_i2c_queue->num_rdy < VI_MAX_LIST_NUM) {
			n = osal_kmalloc(sizeof(*n), OSAL_GFP_ATOMIC);
			if (n == NULL) {
				vi_pr(VI_ERR, "SNR cfg node alloc size(%zu) fail\n", sizeof(*n));
				osal_spin_unlock_irqrestore(&snr_cfg_queue->lock, &flags);
				return;
			}
		} else {
			n = osal_list_first_entry(&snr_i2c_queue->list, struct _isp_snr_i2c_node, list);
			osal_list_del_init(&n->list);
			snr_i2c_queue->num_rdy--;
		}

		osal_memcpy(&n->n, &snr_node->snr_cfg_node.snsr, sizeof(struct snsr_regs_s));
		osal_list_add_tail(&n->list, &snr_i2c_queue->list);
		++snr_i2c_queue->num_rdy;
	}

	osal_spin_unlock_irqrestore(&snr_cfg_queue->lock, &flags);
}

static inline bool is_bypass_frame(struct vi_dev *vdev, const u8 pipe)
{
	struct isp_ctx *ctx = (struct isp_ctx *)&vdev->ctx;
	bool is_bypass = false;

	is_bypass = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) < ctx->pipe[pipe].cfg.bypass_num;

	return is_bypass;
}

static void _vi_update_yuvtop_out_cfg(struct vi_dev *vdev, uint8_t pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	bool is_bypass = is_bypass_frame(vdev, pipe);
	bool is_offline_scaler = ctx->pipe[pipe].cfg.is_offline_scaler;

	// for online scaler: enable output when not bypassing, for offline scaler: always disable
	ispblk_yuvtop_out_config(ctx, !is_offline_scaler && !is_bypass);

	ispblk_yuvcrop_dma_enable(ctx, pipe, is_bypass);

	vi_pr(VI_DBG, "pipe(%d) postraw_frm_num=%d, bypass_num=%d, is_bypass=%d\n",
		pipe, osal_atomic_read(&vdev->isp.pipe[pipe].frm_num), ctx->pipe[pipe].cfg.bypass_num, is_bypass);
}

static u32 _is_drop_next_frame(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const enum sop_isp_fe_chn_num chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	u32 start_drop_num = ctx->csi[raw_num].cfg.frm.drop_ref_frm_num;
	u32 end_drop_num = start_drop_num + ctx->csi[raw_num].cfg.frm.drop_frm_cnt;
	u32 frm_num = 0, frm_done_num = 0;
	u8 pipe = 0;
	u32 rx_frm_cnt = ctx->csi[raw_num].cfg.frm.rx_frm_cnt;
	u32 rx_ref_frm_num = ctx->csi[raw_num].cfg.frm.rx_ref_frm_num;

	if (ctx->csi[raw_num].cfg.is_drop_next_frame) {
		//for tuning_dis, shoudn't trigger preraw;
		if ((ctx->is_multi_sensor) && (!ctx->csi[raw_num].cfg.is_yuv_sensor)) {
			pipe = tuning_dis[0] > 0 ? tuning_dis[0] - 1 : 0;
			if ((tuning_dis[0] > 0) && (ctx->pipe[pipe].cfg.bind_raw != raw_num)) {
				vi_pr(VI_DBG, "input buf is not equal to current tuning number\n");
				return 1;
			}
		}

		frm_done_num = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);
		if (osal_atomic_read(&vdev->is_drop) ||
			(rx_frm_cnt && (frm_done_num >= rx_ref_frm_num + rx_frm_cnt)))
			return 1;

		//if sof_num in [start_sof, end_sof), shoudn't trigger preraw;
		frm_num = osal_atomic_read(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]);

		if ((start_drop_num != 0) && (frm_num >= start_drop_num) && (frm_num < end_drop_num))
			return 1;
	}

	return 0;
}

static void _set_drop_frm_info(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	struct isp_i2c_data *i2c_data)
{
	struct isp_ctx *ctx = (struct isp_ctx *)(&vdev->ctx);

	if (!i2c_data->drop_frame)
		return;

	ctx->csi[raw_num].cfg.frm.drop_frm_cnt = i2c_data->drop_frame_cnt;

	ctx->csi[raw_num].cfg.is_drop_next_frame = true;
	ctx->csi[raw_num].cfg.frm.drop_ref_frm_num = osal_atomic_read(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]);

	vi_pr(VI_DBG, "raw_%d, drop_ref_frm_num=%d, drop frame=%d\n", raw_num,
				ctx->csi[raw_num].cfg.frm.drop_ref_frm_num,
				i2c_data->drop_frame_cnt);
}

static void _clear_drop_frm_info(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = (struct isp_ctx *)(&vdev->ctx);

	ctx->csi[raw_num].cfg.frm.drop_frm_cnt = 0;
	ctx->csi[raw_num].cfg.frm.drop_ref_frm_num = 0;
	ctx->csi[raw_num].cfg.is_drop_next_frame = false;
	ctx->csi[raw_num].cfg.frm.reset_frm = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);
}

static void _isp_crop_update_chk(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	struct _isp_crop_node *node)
{
	struct isp_ctx *ctx = &vdev->ctx;
	u16 del_node = true;
	unsigned long flags;
	enum sop_isp_fe_chn_num chn_num = ISP_FE_CH0;
	u8 chn_max = ctx->csi[raw_num].cfg.is_hdr_on ? ISP_FE_CH1 : ISP_FE_CH0;

	if (node->n.dly_frm_num == 0) {

		for (chn_num = ISP_FE_CH0; chn_num <= chn_max; chn_num++) {
			ctx->csi[raw_num].cfg.geom.crop[chn_num].x = node->n.wdr.img_size[chn_num].start_x;
			ctx->csi[raw_num].cfg.geom.crop[chn_num].y = node->n.wdr.img_size[chn_num].start_y;
			ctx->csi[raw_num].cfg.geom.crop[chn_num].w = node->n.wdr.img_size[chn_num].active_w;
			ctx->csi[raw_num].cfg.geom.crop[chn_num].h = node->n.wdr.img_size[chn_num].active_h;

			vi_pr(VI_DBG, "Preraw_%d, crop[%d] x:y:w:h=%d:%d:%d:%d\n", raw_num, chn_num,
						ctx->csi[raw_num].cfg.geom.crop[chn_num].x,
						ctx->csi[raw_num].cfg.geom.crop[chn_num].y,
						ctx->csi[raw_num].cfg.geom.crop[chn_num].w,
						ctx->csi[raw_num].cfg.geom.crop[chn_num].h);
		}

		//TODO maybe have different chn size eg:ov48b
		ctx->csi[raw_num].cfg.geom.csibdg_width =
					node->n.wdr.img_size[0].width;
		ctx->csi[raw_num].cfg.geom.csibdg_height =
					node->n.wdr.img_size[0].height;
		ctx->csi[raw_num].cfg.rgb_color_mode_pre_crop =
						bayer_type_before_crop(ctx->csi[raw_num].cfg.rgb_color_mode,
								ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].x,
								ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].y);
		/*mux sensor update at fe_done*/
		ispblk_csibdg_crop_update(ctx, raw_num, true);
		ispblk_csibdg_update_size(ctx, raw_num);
	} else {
		node->n.dly_frm_num--;
		del_node = false;
	}

	if (del_node) {
		vi_pr(VI_DBG, "crop del node and free\n");
		osal_spin_lock_irqsave(&vdev->csi[raw_num].snr_cfg.lock, &flags);
		osal_list_del_init(&node->list);
		osal_kfree(node);
		osal_spin_unlock_irqrestore(&vdev->csi[raw_num].snr_cfg.lock, &flags);
	}
}

static void _isp_crop_update(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	struct _isp_crop_node **_crop_n,
	const u16 _crop_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct _isp_crop_node *node;
	u16 i = 0;

	if (ctx->is_rawreplay || ctx->csi[raw_num].cfg.is_patgen_en)
		return;

	for (i = 0; i < _crop_num; i++) {
		node = _crop_n[i];

		_isp_crop_update_chk(vdev, raw_num, node);
	}
}

static void _snr_i2c_update(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	struct _isp_snr_i2c_node **_i2c_n,
	const u16 _i2c_num,
	int is_vblank_update)
{
	struct _isp_snr_i2c_node *node;
	struct _isp_snr_i2c_node *next_node;
	struct isp_i2c_data *i2c_data;
	struct isp_i2c_data *next_i2c_data;
	unsigned long flags;
	u16 i = 0, j = 0;
	// 0: Delete Node, 1: Postpone Node, 2: Do nothing
	u16 del_node = 0;
	u32 dev_mask = 0;
	u32 cmd = burst_i2c_en ? CVI_SNS_I2C_BURST_QUEUE : CVI_SNS_I2C_WRITE;
	u32 fe_frm_num = 0;
	u32 magic_num = 0;
	u32 max_magic_num = 0;

	if (vdev->ctx.is_rawreplay || vdev->ctx.csi[raw_num].cfg.is_patgen_en)
		return;

	fe_frm_num = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);

	for (j = 0; j < _i2c_num; j++) {
		node = _i2c_n[j];

		vi_pr(VI_DBG, "raw_num=%d, i2c_num=%d, j=%d, magic_num=%d, fe_frm_num=%d, v_blank_update=%d\n",
				raw_num, _i2c_num, j, node->n.magic_num, fe_frm_num, is_vblank_update);

		magic_num = is_vblank_update ? node->n.magic_num_vblank : node->n.magic_num;
		max_magic_num = MAX(node->n.magic_num_vblank, node->n.magic_num);
		//magic num set by ISP team. fire i2c when magic num same as last fe frm num.
		if (magic_num == fe_frm_num || (magic_num < fe_frm_num && (j + 1) >= _i2c_num)) {
			if (magic_num != fe_frm_num) {
				vi_pr(VI_WARN, "exception handle, send delayed i2c data.\n");
			}

			for (i = 0; i < node->n.regs_num; i++) {
				i2c_data = &node->n.i2c_data[i];

				vi_pr(VI_DBG, "i2cdata[%d]:i2c_addr=0x%x write:0x%x needvblank:%d needupdate:%d\n", i,
				i2c_data->reg_addr, i2c_data->data, i2c_data->vblank_update, i2c_data->update);

				if (burst_i2c_en)
					dev_mask |= BIT(i2c_data->i2c_dev);

				if (!i2c_data->update)
					continue;

				//means need to update
				if (i2c_data->dly_frm_num == 0) {
					if ((i2c_data->vblank_update && is_vblank_update)
						|| (!i2c_data->vblank_update && !is_vblank_update)) {
						vi_sys_cmm_cb_i2c(cmd, (void *)i2c_data);
						i2c_data->update = 0;

						_set_drop_frm_info(vdev, raw_num, i2c_data);
					} else {
						del_node = 1;
					}
				} else {
					if ((i2c_data->vblank_update && is_vblank_update)
						|| (!i2c_data->vblank_update && !is_vblank_update)) {
						vi_pr(VI_DBG, "addr=0x%x, dly_frm=%d\n",
							i2c_data->reg_addr, i2c_data->dly_frm_num);
						i2c_data->dly_frm_num--;
					}
					del_node = 1;
				}
			}

			if (max_magic_num < fe_frm_num) {
				vi_pr(VI_DBG, "max_magic_num %d < fe_frm_num %d, postpone i2c node\n",
					max_magic_num, fe_frm_num);
				del_node = 1;
			}
		} else if (magic_num < fe_frm_num) {
			if ((j + 1) < _i2c_num) {
				next_node = _i2c_n[j + 1];
				for (i = 0; i < next_node->n.regs_num; i++) {
					next_i2c_data = &next_node->n.i2c_data[i];
					i2c_data = &node->n.i2c_data[i];

					if (i2c_data->update && next_i2c_data->update == 0) {
						next_i2c_data->update = i2c_data->update;
						vi_pr(VI_WARN, "exception handle, i2c node merge, addr: 0x%x\n",
							i2c_data->reg_addr);
					}
				}

				del_node = 0;
			} else {
				// impossible case
			}
		} else {
			del_node = 2;
		}

		if (del_node == 0) {
			vi_pr(VI_DBG, "i2c node %d del node and free\n", j);
			osal_spin_lock_irqsave(&vdev->csi[raw_num].snr_cfg.lock, &flags);
			osal_list_del_init(&node->list);
			--vdev->csi[raw_num].snr_cfg.i2c_queue.num_rdy;
			osal_kfree(node);
			osal_spin_unlock_irqrestore(&vdev->csi[raw_num].snr_cfg.lock, &flags);
		} else if (del_node == 1) {
			if (is_vblank_update)
				node->n.magic_num_vblank++;
			else
				node->n.magic_num++;
			vi_pr(VI_DBG, "postpone i2c node, magic_num_vblank:%d, magic_num:%d, fe_frm_num:%d\n",
					node->n.magic_num_vblank, node->n.magic_num, fe_frm_num);
		}
	}

	while (dev_mask) {
		u32 tmp = vi_first_set_bit(dev_mask);

		vi_sys_cmm_cb_i2c(CVI_SNS_I2C_BURST_FIRE, (void *)&tmp);
		dev_mask &= ~BIT(tmp);
	}
}

static void _isp_snr_cfg_deq_and_fire(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	int needvblank)
{
	struct osal_list_head *pos, *temp;
	struct _isp_snr_i2c_node *i2c_n[VI_MAX_LIST_NUM], *i2c_n_temp;
	struct _isp_crop_node *crop_n[VI_MAX_LIST_NUM];
	osal_spinlock *lock = &vdev->csi[raw_num].snr_cfg.lock;
	struct isp_snr_queue *i2c_queue = &vdev->csi[raw_num].snr_cfg.i2c_queue;
	struct isp_snr_queue *crop_queue = &vdev->csi[raw_num].snr_cfg.crop_queue;
	unsigned long flags;
	u16 i2c_num = 0, crop_num = 0;
	int i;

	osal_spin_lock_irqsave(lock, &flags);
	if (needvblank == 0) {
		osal_list_for_each_safe(pos, temp, &i2c_queue->list) {
			i2c_n[i2c_num] = osal_list_entry(pos, struct _isp_snr_i2c_node, list);
			i2c_num++;
		}

		osal_list_for_each_safe(pos, temp, &crop_queue->list) {
			if (crop_num < i2c_num) {
				crop_n[crop_num] = osal_list_entry(pos, struct _isp_crop_node, list);
				crop_num++;
			}
		}
	} else {
		osal_list_for_each_safe(pos, temp, &i2c_queue->list) {
			i2c_n_temp = osal_list_entry(pos, struct _isp_snr_i2c_node, list);
			for (i = 0; i < i2c_n_temp->n.regs_num; i++) {
				if (i2c_n_temp->n.i2c_data[i].vblank_update &&
				    i2c_n_temp->n.i2c_data[i].update) {
					i2c_n[i2c_num] = i2c_n_temp;
					i2c_num++;
					break;
				}
			}
		}
	}

	osal_spin_unlock_irqrestore(lock, &flags);

	if (i2c_num > 0)
		_snr_i2c_update(vdev, raw_num, i2c_n, i2c_num, needvblank);

	if (crop_num > 0)
		_isp_crop_update(vdev, raw_num, crop_n, crop_num);
}

static inline void _vi_clear_mmap_fbc_ring_base(struct vi_dev *vdev, const u8 pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;

	//Clear mmap previous ring base to start addr after first frame done.
	if (ctx->is_3dnr_on && (ctx->pipe[pipe].cfg.first_frm_cnt == 1)) {
		if (ctx->is_fbc_on) {
			ispblk_fbc_chg_to_sw_mode(&vdev->ctx);
			ispblk_fbc_clear_fbcd_ring_base(&vdev->ctx);
		}
	}
}

static inline void _vi_wake_up_preraw_th(struct vi_dev *vdev, const enum sop_isp_raw raw_num)
{
	unsigned long flags;
	struct _isp_raw_num_n *n = NULL;
	struct isp_sof_raw_num_q *raw_num_q = &vdev->pre_raw_num_q;
	enum E_VI_TH th_id = E_VI_TH_PRERAW;

	osal_spin_lock_irqsave(&raw_num_q->lock, &flags);

	if (raw_num_q->count < VI_MAX_LIST_NUM) {
		n = osal_kzalloc(sizeof(*n), OSAL_GFP_ATOMIC);
		if (n) {
			raw_num_q->count++;
		} else {
			vi_pr(VI_ERR, "pre_raw_num_q osal_kzalloc size(%zu) fail\n", sizeof(*n));
			goto unlock;
		}
	} else if (!osal_list_empty(&raw_num_q->list)) {
		n = osal_list_first_entry(&raw_num_q->list, struct _isp_raw_num_n, list);
		osal_list_del_init(&n->list);
	}

	if (!n) {
		vi_pr(VI_ERR, "Failed to get raw_num node\n");
		goto unlock;
	}

	n->raw_num = raw_num;
	osal_list_add_tail(&n->list, &raw_num_q->list);

unlock:
	osal_spin_unlock_irqrestore(&raw_num_q->lock, &flags);

	if (n) {
		osal_atomic_set(&vdev->vi_th[th_id].flag, vdev->chip_ops->preraw_max);
		osal_wait_wakeup(&vdev->vi_th[th_id].wq);
	}
}

void vi_event_queue(struct vi_dev *vdev, const u32 type, const u32 frm_num)
{
	unsigned long flags;
	struct vi_event_k *ev_k = NULL;
	struct isp_event_q *event_q;
	osal_timeval osal_tv;

	if (!vdev || type >= VI_EVENT_MAX) {
		vi_pr(VI_ERR, "Param invalid, vdev is NULL or type(%d) error\n", type);
		return;
	}

	event_q = &vdev->event_q;

	osal_spin_lock_irqsave(&event_q->lock, &flags);

	if (event_q->count < VI_MAX_LIST_NUM) {
		ev_k = osal_kzalloc(sizeof(*ev_k), OSAL_GFP_ATOMIC);
		if (ev_k) {
			event_q->count++;
		} else {
			vi_pr(VI_ERR, "event queue osal_kzalloc size(%zu) fail\n", sizeof(*ev_k));
			goto unlock;
		}
	} else if (!osal_list_empty(&event_q->list)) {
		ev_k = osal_list_first_entry(&event_q->list, struct vi_event_k, list);
		osal_list_del_init(&ev_k->list);
	}

	if (!ev_k) {
		vi_pr(VI_ERR, "Failed to get event node\n");
		goto unlock;
	}

	ev_k->ev.type = type;
	ev_k->ev.frame_sequence = frm_num;

	osal_gettimeofday(&osal_tv);
	ev_k->ev.pts = osal_tv.tv_sec * 1000000 + osal_tv.tv_usec;

	osal_list_add_tail(&ev_k->list, &event_q->list);

unlock:
	osal_spin_unlock_irqrestore(&event_q->lock, &flags);

	if (ev_k) {
		osal_wait_wakeup(&vdev->isp_event_wait_q);
	}
}

void sop_isp_dqbuf_list(struct vi_dev *vdev, const u32 frm_num,
			const u8 pipe_id, const u8 chn_id, osal_timeval tv)
{
	unsigned long flags;
	struct _isp_dqbuf_n *n;
	struct isp_buf_q *dqbuf_q = &vdev->buf_mgr.dqbuf_q;

	n = osal_kzalloc(sizeof(struct _isp_dqbuf_n), OSAL_GFP_ATOMIC);
	if (n == NULL) {
		vi_pr(VI_ERR, "DQbuf kmalloc size(%zu) fail\n", sizeof(struct _isp_dqbuf_n));
		return;
	}
	n->pipe_id	= pipe_id;
	n->chn_id	= chn_id;
	n->frm_num	= frm_num;
	n->tv		= tv;

	osal_spin_lock_irqsave(&dqbuf_q->lock, &flags);
	osal_list_add_tail(&n->list, &dqbuf_q->list);
	osal_spin_unlock_irqrestore(&dqbuf_q->lock, &flags);
}

int vi_dqbuf(struct isp_buf_q *dqbuf_q, struct _vi_buffer *b)
{
	unsigned long flags;
	struct _isp_dqbuf_n *n = NULL;
	int ret = -1;

	osal_spin_lock_irqsave(&dqbuf_q->lock, &flags);
	if (!osal_list_empty(&dqbuf_q->list)) {
		n = osal_list_first_entry(&dqbuf_q->list, struct _isp_dqbuf_n, list);
		b->pipe_id		= n->pipe_id;
		b->chn_id		= n->chn_id;
		b->sequence		= n->frm_num;
		b->tv			= n->tv;
		osal_list_del_init(&n->list);
		osal_kfree(n);
		ret = 0;
	}
	osal_spin_unlock_irqrestore(&dqbuf_q->lock, &flags);

	return ret;
}

static int _vi_call_cb(u32 m_id, u32 cmd_id, void *data)
{
	struct base_exe_m_cb exe_cb;

	exe_cb.callee = m_id;
	exe_cb.caller = E_MODULE_VI;
	exe_cb.cmd_id = cmd_id;
	exe_cb.data   = (void *)data;

	return base_exe_module_cb(&exe_cb);
}

static int _isp_bypass_buf_enq(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const u8 hw_chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct sop_isp_buf *b = NULL;
	enum isp_blk_id_t dmaid;
	u64 tmp_addr = 0, i = 0;
	u8 pipe = ctx->csi[raw_num].cfg.bind_pipe[hw_chn_num];
	u8 chn = 0;

	if (sop_isp_rdy_buf_empty(&vdev->isp.pipe[pipe].qbuf_q[chn])) {
		vi_pr(VI_WARN, "fe_%d chn_num_%d bypass outbuf is empty\n", raw_num, hw_chn_num);
		return 0;
	}

	b = sop_isp_rdy_buf_next(&vdev->isp.pipe[pipe].qbuf_q[chn]);
	if (b == NULL)
		return 0;

	vi_pr(VI_DBG, "update ypass outbuf: 0x%llx pipe_%d chn(%d)\n",
			b->buf.planes[0].addr, pipe, chn);

	dmaid = csibdg_dma_find_hwid(raw_num, hw_chn_num);

	if (ctx->csi[raw_num].cfg.is_422_to_420) {
		for (i = 0; i < 2; i++) {
			tmp_addr = b->buf.planes[i].addr;
			if (osal_atomic_read(&vdev->csi[raw_num].frm_num[hw_chn_num]) == 0)
				ispblk_dma_yuv_bypass_config(ctx, dmaid + i, tmp_addr, raw_num);
			else
				ispblk_dma_setaddr(ctx, dmaid + i, tmp_addr);
		}
	} else {
		tmp_addr = b->buf.planes[0].addr;

		if (osal_atomic_read(&vdev->csi[raw_num].frm_num[hw_chn_num]) == 0)
			ispblk_dma_yuv_bypass_config(ctx, dmaid, tmp_addr, raw_num);
		else
			ispblk_dma_setaddr(ctx, dmaid, tmp_addr);
	}

	return 1;
}

static void _isp_yuv_bypass_trigger(struct vi_dev *vdev, const enum sop_isp_raw raw_num, const u8 hw_chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;

	if (osal_atomic_read(&vdev->isp_err_handle_flag) == 1)
		return;

	if (osal_atomic_read(&vdev->stream.csi_streamon[raw_num])) {
		if (osal_atomic_cmpxchg(&vdev->csi[raw_num].pre_fe_state[hw_chn_num],
					ISP_STATE_IDLE, ISP_STATE_RUNNING) ==
					ISP_STATE_RUNNING) {
			vi_pr(VI_DBG, "fe_%d chn_num_%d is running\n", raw_num, hw_chn_num);
			return;
		}

		if (_isp_bypass_buf_enq(vdev, raw_num, hw_chn_num))
			isp_pre_trig(ctx, raw_num, hw_chn_num);
		else {
			osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[hw_chn_num], ISP_STATE_IDLE);
		}
	}
}

void _vi_postraw_ctrl_setup(struct vi_dev *vdev, uint8_t pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;

	if (!ctx->pipe[pipe].cfg.is_enable)
		return;

	if (ctx->pipe[pipe].cfg.is_yuv_sensor &&
		ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_BYPASS)
		return;

	vdev->chip_ops->rawtop_init(&vdev->ctx);
	vdev->chip_ops->rgbtop_init(&vdev->ctx);
	vdev->chip_ops->yuvtop_init(&vdev->ctx);

	ispblk_preraw_vi_sel_config(ctx);
}

void _vi_pre_fe_ctrl_setup(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct cif_yuv_swap_s swap = {0};

	if (ctx->csi[raw_num].cfg.is_yuv_sensor) {
		if (ctx->csi[raw_num].cfg.is_422_to_420) {
			swap.devno = raw_num;
			swap.yc_swap = 1;
			swap.uv_swap = 1;
			_vi_call_cb(E_MODULE_CIF, MIPI_SET_YUV_SWAP, &swap);
		}
	}

	vdev->chip_ops->pre_fe_init(ctx, raw_num);
}

static void vi_csi_sw_init(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t chn = 0;

	osal_atomic_set(&vdev->csi[raw_num].drop_frm_num, 0);
	osal_atomic_set(&vdev->csi[raw_num].dump_frm_num, 0);
	ctx->csi[raw_num].chn_str_num        = 0;

	for (chn = 0; chn < vdev->chip_ops->fe_chn_max; chn++) {
		osal_atomic_set(&vdev->csi[raw_num].sof_cnt[chn], 0);
		osal_atomic_set(&vdev->csi[raw_num].frm_num[chn], 0);
		vdev->csi[raw_num].raw_dump.isp_byr[chn] = 0;

		osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[chn], ISP_STATE_IDLE);
		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn], RAWDUMP_IDLE);
	}

	osal_atomic_set(&vdev->csi[raw_num].int_flag, RAWDUMP_IDLE);
	osal_atomic_set(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en, SMOOTH_RAWDUMP_IDLE);
	osal_atomic_set(&vdev->csi[raw_num].err_times, 0);

	OSAL_INIT_LIST_HEAD(&vdev->csi[raw_num].snr_cfg.i2c_queue.list);
	vdev->csi[raw_num].snr_cfg.i2c_queue.num_rdy = 0;
	OSAL_INIT_LIST_HEAD(&vdev->csi[raw_num].snr_cfg.crop_queue.list);
	vdev->csi[raw_num].snr_cfg.crop_queue.num_rdy = 0;

	osal_atomic_set(&vdev->csi[raw_num].ai_int_flag, E_AI_WAKE_TYPE_NONE);
}

void vi_csi_ctrl_init(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw phy_raw = raw_num;
	u8 i = 0;
	struct cif_attr_s cif_attr;

	vi_csi_sw_init(vdev, raw_num);

	if (!ctx->csi[raw_num].cfg.is_patgen_en) {
		phy_raw = find_phy_raw_num(ctx, raw_num);
		/* Get stagger vsync info from cif */
		cif_attr.devno = phy_raw;
		if (_vi_call_cb(E_MODULE_CIF, CIF_CB_GET_CIF_ATTR, &cif_attr) == 0) {
			ctx->csi[raw_num].cfg.is_stagger_vsync = cif_attr.stagger_vsync;

			ctx->csi[raw_num].cfg.geom.csibdg_width  = cif_attr.img_size.width;
			ctx->csi[raw_num].cfg.geom.csibdg_height = cif_attr.img_size.height;
			ctx->csi[raw_num].cfg.geom.max_width     = cif_attr.img_size.max_width;
			ctx->csi[raw_num].cfg.geom.max_height    = cif_attr.img_size.max_height;

			for (i = 0; i < ctx->csi[raw_num].cfg.chn_num; i++) {
				ctx->csi[raw_num].cfg.geom.crop[i].w = cif_attr.img_size.active_w;
				ctx->csi[raw_num].cfg.geom.crop[i].h = cif_attr.img_size.active_h;
				ctx->csi[raw_num].cfg.geom.crop[i].x = cif_attr.img_size.start_x;
				ctx->csi[raw_num].cfg.geom.crop[i].y = cif_attr.img_size.start_y;
			}

			ctx->csi[raw_num].cfg.rgb_color_mode_pre_crop =
						bayer_type_before_crop(ctx->csi[raw_num].cfg.rgb_color_mode,
								cif_attr.img_size.start_x, cif_attr.img_size.start_y);
		} else {
			vi_pr(VI_ERR, "get cif attr fail\n");
			return;
		}
	}

	if (ctx->is_rawreplay) {
		ctx->csi[raw_num].cfg.geom.csibdg_width = vdev->usr_pic.crop.width;
		ctx->csi[raw_num].cfg.geom.csibdg_height = vdev->usr_pic.crop.height;

		for (i = 0; i < ctx->csi[raw_num].cfg.chn_num; i++) {
			ctx->csi[raw_num].cfg.geom.crop[i].w = vdev->usr_pic.crop.width;
			ctx->csi[raw_num].cfg.geom.crop[i].h = vdev->usr_pic.crop.height;
			ctx->csi[raw_num].cfg.geom.crop[i].x = vdev->usr_pic.crop.left;
			ctx->csi[raw_num].cfg.geom.crop[i].y = vdev->usr_pic.crop.top;
		}
	}

	if (ctx->cfg_info.slot.raw_num == vdev->chip_ops->preraw_max && !ctx->csi[raw_num].cfg.is_yuv_sensor) {
		//Postraw out size
		ctx->cfg_info.slot.raw_num = raw_num;
	}

	if (_is_fe_post_slice(ctx))
		vi_calculate_slice_buf_setting(ctx, raw_num);

	vi_pr(VI_DBG, "raw_num(%d) is_hdr(%d) is_yuv_sensor(%d) mux_mode(%d)\n", raw_num,
							ctx->csi[raw_num].cfg.is_hdr_on,
							ctx->csi[raw_num].cfg.is_yuv_sensor,
							ctx->csi[raw_num].cfg.mux_mode);
	vi_pr(VI_INFO, "color_mode(%d) csibdg(%d:%d) max(%d:%d)\n",
		ctx->csi[raw_num].cfg.rgb_color_mode,
		ctx->csi[raw_num].cfg.geom.csibdg_width, ctx->csi[raw_num].cfg.geom.csibdg_height,
		ctx->csi[raw_num].cfg.geom.max_width, ctx->csi[raw_num].cfg.geom.max_height);
}

void vi_isp_ctrl_init(struct vi_dev *vdev, uint8_t pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t	raw_num = ctx->pipe[pipe].cfg.bind_raw;
	uint8_t chn = 0;

	osal_atomic_set(&vdev->isp.pipe[pipe].frm_num, 0);
	ctx->pipe[pipe].cfg.first_frm_rst = true;
	ctx->pipe[pipe].cfg.bypass_num = 0;
	ctx->pipe[pipe].cfg.is_enable = true;

	//TODO need know which chn is bind to pipe
	osal_memcpy(&ctx->pipe[pipe].cfg.crop, &ctx->csi[raw_num].cfg.geom.crop[chn], sizeof(struct vi_rect));
	ctx->pipe[pipe].cfg.scene_mode = ctx->csi[raw_num].cfg.scene_mode;
	ctx->pipe[pipe].cfg.is_yuv_sensor = ctx->csi[raw_num].cfg.is_yuv_sensor;

	if (ctx->is_rawreplay) {
		ctx->pipe[pipe].cfg.crop.w = vdev->usr_pic.crop.width;
		ctx->pipe[pipe].cfg.crop.h = vdev->usr_pic.crop.height;
		ctx->pipe[pipe].cfg.crop.x = vdev->usr_pic.crop.left;
		ctx->pipe[pipe].cfg.crop.y = vdev->usr_pic.crop.top;

		ctx->pipe[pipe].cfg.crop_se.w = vdev->usr_pic.crop.width;
		ctx->pipe[pipe].cfg.crop_se.h = vdev->usr_pic.crop.height;
		ctx->pipe[pipe].cfg.crop_se.x = vdev->usr_pic.crop.left;
		ctx->pipe[pipe].cfg.crop_se.y = vdev->usr_pic.crop.top;

		ctx->pipe[pipe].cfg.rgb_color_mode = bayer_type_mapping(vdev->usr_pic.fmt.code);
	}

	ctx->pipe[pipe].cfg.post_img_w = ctx->pipe[pipe].cfg.crop.w;
	ctx->pipe[pipe].cfg.post_img_h = ctx->pipe[pipe].cfg.crop.h;
	ctx->pipe[pipe].cfg.rgb_color_mode = ctx->csi[raw_num].cfg.rgb_color_mode;

	//cnr config to for 190x only 8 or 16
	ctx->pipe[pipe].cfg.cnr_scale_shift = 3;
	ctx->pipe[pipe].cfg.cnr_cur_scale_shift =
			ctx->pipe[pipe].cfg.cnr_pre_scale_shift = ctx->pipe[pipe].cfg.cnr_scale_shift;
	ctx->pipe[pipe].cfg.is_hdr_on = ctx->csi[raw_num].cfg.is_hdr_on;

	if (ctx->cfg_info.slot.pipe == vdev->chip_ops->max_pipe_num) {
		//Postraw out size
		ctx->cfg_info.is_hdr_on = ctx->pipe[pipe].cfg.is_hdr_on = ctx->csi[raw_num].cfg.is_hdr_on;
		ctx->cfg_info.slot.pipe = pipe;
		ctx->cfg_info.img.w = ctx->pipe[pipe].cfg.crop.w;
		ctx->cfg_info.img.h = ctx->pipe[pipe].cfg.crop.h;

		vi_pr(VI_INFO, "Rgb raw_num(%d) pipe(%d) init_w_h(%d:%d)\n", raw_num, ctx->cfg_info.slot.pipe,
		      ctx->cfg_info.img.w, ctx->cfg_info.img.h);
	}

	vi_pr(VI_INFO, "pipe(%d) yuv((%d) crop_x_y_w_h(%d:%d:%d:%d), cnr_shift(%d)",
			pipe, ctx->pipe[pipe].cfg.is_yuv_sensor,
			ctx->pipe[pipe].cfg.crop.x, ctx->pipe[pipe].cfg.crop.y,
			ctx->pipe[pipe].cfg.crop.w, ctx->pipe[pipe].cfg.crop.h,
			ctx->pipe[pipe].cfg.cnr_scale_shift);

	/* tile mode init: is_tile_en 已由 vi_csi_start_streaming 据 FE geom.crop 置位，
	 * tile_init 据此 gate，填 hw_param + calc（BE 侧 post_update_setting 用）。
	 * FE DMA 几何不依赖此处的 hw_param——ispblk_dma_* 走 vi_tile_dpcm_fe_geom 纯函数。*/
	if (vdev->chip_ops->tile_ops && vdev->chip_ops->tile_ops->tile_init)
		vdev->chip_ops->tile_ops->tile_init(&vdev->ctx, pipe);
}

void vi_scene_ctrl(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ISP_PRERAW0;

	if (ctx->is_ctrl_inited)
		return;

	ctx->is_3dnr_on = true;

	if (_is_fe_post_offline(ctx)) { //Multi sensor scenario
		ctx->is_fbc_on = false;
		ctx->is_multi_sensor = true;
		if (ctx->is_rawreplay) { // dram->postraw
			ctx->is_slice_buf_on = false;
			ctx->is_fbc_on = true;
		}
	} else { //Single sensor onthefly or slicebuf
		raw_num = ctx->cfg_info.slot.raw_num;
		ctx->is_multi_sensor = false;
		ctx->is_fbc_on = true;

		if (ctx->csi[raw_num].cfg.is_yuv_sensor) { // yuv sensor
			ctx->csi[raw_num].cfg.is_422_to_420 = false;

			if (ctx->csi[raw_num].cfg.mux_mode > 0 &&
			    ctx->csi[raw_num].cfg.inf_mode >= VI_MODE_BT656 &&
			    ctx->csi[raw_num].cfg.inf_mode <= VI_MODE_BT1120_INTERLEAVED) {
				ctx->csi[raw_num].cfg.is_bt_demux = true;
				if (ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_ISP) {
					ctx->csi[raw_num].cfg.scene_mode = ISP_SCENE_ONLINE;
				}
			}
		}
	}

	ctx->is_ctrl_inited = true;

	vi_pr(VI_INFO, "is_3dnr_on[%d], is_fbc_on[%d]\n", ctx->is_3dnr_on, ctx->is_fbc_on);
}

void _vi_bw_cal_set(struct vi_dev *vdev)
{
#ifdef BW_CAL
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_proc_ctx = NULL;
	void __iomem *bw_limiter;
	u64 bwladdr[ISP_BW_LIMIT_MAX] = {0x0A074020, 0x0A072020, 0x0A078020}; // rdma, wdma0, wdma1
	u32 data_size[ISP_BW_LIMIT_MAX] = {0}, BW[ISP_PRERAW_MAX][ISP_BW_LIMIT_MAX] = {0};
	u32 total_bw = 0, bwlwin = 0, bwltxn = 0, margin = 125, fps = 25;
	u32 def_bwltxn = 4, def_fps = 25;
	u32 width, height;
	u8 i, yuv_chn_num;
	enum sop_isp_raw raw_num = ISP_PRERAW0;

	vi_proc_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);

	for (raw_num = ISP_PRERAW0; raw_num < vdev->chip_ops->preraw_max; raw_num++) {
		if (!ctx->csi[raw_num].cfg.is_enable)
			continue;

		fps = vi_proc_ctx->dev[raw_num].attr.snr_fps ?
			vi_proc_ctx->dev[raw_num].attr.snr_fps :
			def_fps;
		width = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].w;
		height = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].h;

		if (!ctx->csi[raw_num].cfg.is_yuv_sensor) {//RGB sensor
			if (!ctx->csi[raw_num].cfg.is_hdr_on) {
				data_size[ISP_BW_LIMIT_RDMA] = (411 * width * height) / 128 + 50052;
				data_size[ISP_BW_LIMIT_WDMA0] = (396 * width * height) / 128 + 8160;
				data_size[ISP_BW_LIMIT_WDMA1] = (391 * width * height) / 128 + 21536;
			} else {
				data_size[ISP_BW_LIMIT_RDMA] = (630 * width * height) / 128 + 50052;
				data_size[ISP_BW_LIMIT_WDMA0] = (792 * width * height) / 128 + 8160;
				data_size[ISP_BW_LIMIT_WDMA1] = (394 * width * height) / 128 + 38496;
			}
		} else { //YUV sensor
			yuv_chn_num = ctx->csi[raw_num].cfg.mux_mode + 1;
			data_size[ISP_BW_LIMIT_RDMA] = (192 * yuv_chn_num * width * height) / 128;
			data_size[ISP_BW_LIMIT_WDMA0] = (192 * yuv_chn_num * width * height) / 128;
			data_size[ISP_BW_LIMIT_WDMA1] = 0;
		}

		for (i = 0; i < ISP_BW_LIMIT_MAX; ++i) {
			BW[raw_num][i] = (fps * data_size[i]) / 1000000 + 1;
		}
	}

	// TODO
	// just restrain RDMA now, WDMA0/WDMA1 wait for Brian
	// for (i = 0; i < BW_LIMIT_MAX; ++i) {
	for (i = 0; i < 1; ++i) {
		total_bw = 0;

		for (raw_num = ISP_PRERAW0; raw_num < vdev->chip_ops->preraw_max; raw_num++) {
			total_bw += BW[raw_num][i];
		}

		for (bwltxn = def_bwltxn; bwltxn > 1; --bwltxn) {
			bwlwin = bwltxn * 256000 / ((((total_bw * 33) / 10) * margin) / 100);
			if (bwlwin <= 1024)
				break;
		}

		bw_limiter = osal_ioremap(bwladdr[i], 0x4);
		osal_io_write(bw_limiter, ((bwltxn << 10) | bwlwin));
		vi_pr(VI_INFO, "isp %s bw_limiter=0x%x, BW=%d, bwltxn=%d, bwlwin=%d\n",
				(i == 0) ? "rdma" : ((i == 1) ? "wdma0" : "wdma1"),
				osal_io_read(bw_limiter), total_bw, bwltxn, bwlwin);
		osal_iounmap(bw_limiter, 0x4);
	}
#endif
}

static int _vi_mux_dev_gpio_init(struct isp_ctx *ctx, const enum sop_isp_raw raw_num)
{
	int rc = 0;
	u8 i = 0, j = 0;
	u8 cur_idx = 0;
	char label[16] = {0};
	struct csi_gpio *gpio = NULL;
	struct _csi_switch_info *info = &ctx->csi[raw_num].cfg.switch_info;

	if (!ctx->csi[raw_num].cfg.is_mux_dev)
		return 0;

	cur_idx = info->cur_idx;

	for (i = 0; i < VI_MAX_DEV_SWITCH_DEPTH; i++) {
		gpio = &info->snr_arr[cur_idx].gpio[i];
		if (!gpio->enable)
			continue;
		snprintf(label, sizeof(label), "gpio%d(%d, %d)", i, gpio->port, gpio->pin);
		rc = vi_misc_gpio_request(&gpio->handle, gpio->port, gpio->pin, label);
		if (rc) {
			vi_pr(VI_ERR, "request for gpio(%d) failed:%d\n", gpio->pin, rc);
			goto err_gpio_req;
		}

		rc = vi_misc_gpio_dir(&gpio->handle, gpio->port, gpio->pin, 1, gpio->pol);
		if (rc) {
			vi_pr(VI_ERR, "fail to set gpio(%d) dir failed:%d\n",
				gpio->pin, rc);
			goto err_gpio_req;
		}
	}

	return rc;

err_gpio_req:
	for (j = 0; j < i; j++) {
		gpio = &info->snr_arr[0].gpio[j];
		if (!gpio->enable)
			continue;
		vi_misc_gpio_free(&gpio->handle, gpio->port, gpio->pin);
	}

	return rc;
}

static int _vi_mux_dev_gpio_deinit(struct isp_ctx *ctx, const enum sop_isp_raw raw_num)
{
	u8 i = 0;
	u8 cur_idx = 0;
	struct csi_gpio *gpio = NULL;
	struct _csi_switch_info *info = &ctx->csi[raw_num].cfg.switch_info;

	if (!ctx->csi[raw_num].cfg.is_mux_dev)
		return 0;

	for (i = 0; i < VI_MAX_DEV_SWITCH_DEPTH; i++) {
		gpio = &info->snr_arr[cur_idx].gpio[i];
		if (!gpio->enable)
			continue;
		vi_misc_gpio_free(&gpio->handle, gpio->port, gpio->pin);
	}

	return 0;
}

void vi_sw_reset(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;

	ctx->is_ctrl_inited     = false;
	ctx->is_ai_isp          = false;
	ctx->virt_raw_offset    = 0;
	ctx->cfg_info.slot.raw_num   = vdev->chip_ops->preraw_max;
	ctx->cfg_info.slot.pipe      = vdev->chip_ops->max_pipe_num;
	vdev->usr_pic.source        = ISP_SOURCE_DEV;

	osal_atomic_set(&vdev->isp_dbg_flag, 0);
	osal_atomic_set(&vdev->state, E_STATE_DEFAULT);
	osal_atomic_set(&vdev->is_drop, 0);
	osal_atomic_set(&ctx->is_post_done, 0);
}

static int _pre_fe_outbuf_enque(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const enum sop_isp_fe_chn_num chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum isp_blk_id_t dmaid;
	enum sop_isp_raw phy_raw = find_phy_raw_num(ctx, raw_num);
	struct isp_queue *fe_out_q = &vdev->buf_mgr.pre_fe_out_q[phy_raw][chn_num];
	struct isp_buffer *b = NULL;
	bool is_dump_raw = false;

	dmaid = csibdg_dma_find_hwid(phy_raw, chn_num);

	if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_START) {
		if (ctx->csi[raw_num].cfg.is_hdr_on) {
			/*
			 * case 1: dump raw before csi recive image, dump raw directly
			 * case 2: dump raw after csi recive image, dump raw next frame, make sure the same frame is dumped by checking frm num,
			 * For staggered sensor, dump raw only when both channels are ready,
			 * replace dma addr with raw dump buf addr at the same time to make sure the same frame is dumped.
			 */
			if (osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]) == osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH1])) {
				osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH0], RAWDUMP_PREPARE);
				osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH1], RAWDUMP_PREPARE);
				is_dump_raw = (ctx->csi[raw_num].cfg.frm.reset_frm == osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]));
			}
		} else { //for linear sensor, dump raw directly
			osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num], RAWDUMP_PREPARE);
			is_dump_raw = true;
		}
	} else if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_PREPARE) {
		is_dump_raw = true;
	} else if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_DONE
			&& osal_atomic_read(&vdev->csi[raw_num].raw_dump.isp_smooth_raw_dump_en) == SMOOTH_RAWDUMP_START) {
		is_dump_raw = true;
	}

	if (is_dump_raw) {
		fe_out_q = &vdev->csi[raw_num].raw_dump.buf_q[chn_num];

		vi_pr(VI_DBG, "pre_fe raw_dump cfg ch_%d start\n", chn_num);

		b = isp_buf_next(fe_out_q);
		if (b == NULL) {
			vi_pr(VI_ERR, "Pre_fe_%d LE raw_dump outbuf is empty\n", raw_num);
			return 0;
		}

		ispblk_dma_setaddr(ctx, dmaid, b->addr);

		osal_atomic_set(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num], RAWDUMP_PREPARE_DONE);

		if (vdev->chip_ops->fe_raw_dump_suspend)
			vdev->chip_ops->fe_raw_dump_suspend(ctx, raw_num, chn_num);
	} else {
		b = isp_buf_next(fe_out_q);
		if (!b) {
			vi_pr(VI_INFO, "pre_fe_%d chn_num_%d outbuf is empty\n", raw_num, chn_num);
			return 0;
		}

		/*0~3 BGbGrR ---> RGrBGb*/
		if (ctx->csi[raw_num].cfg.is_ai_isp && ctx->csi[raw_num].cfg.ai_cfg.is_raw_planar) {
			ispblk_dma_setaddr(ctx, dmaid + 3, b->addr);
			ispblk_dma_setaddr(ctx, dmaid + 2, b->addr + b->size / 4);
			ispblk_dma_setaddr(ctx, dmaid + 0, b->addr + (b->size * 2) / 4);
			ispblk_dma_setaddr(ctx, dmaid + 1, b->addr + (b->size * 3) / 4);
		} else {
			ispblk_dma_setaddr(ctx, dmaid, b->addr);
		}
	}

	return 1;
}

static int _postraw_inbuf_enq_check(
	struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_queue *post_in_q = NULL, *post_in_se_q = NULL;
	struct isp_buffer *b = NULL, *b_se = NULL;
	int ret = 0;

	post_in_q = ctx->is_hdr_on ? &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH0] : &vdev->buf_mgr.postraw_in_q;

retry:
	b = isp_buf_next(post_in_q);
	if (!b) {
		if (post_in_q == &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH0]) {
			post_in_q = &vdev->buf_mgr.postraw_in_q;
			goto retry;
		} else {
			vi_pr(VI_DBG, "postraw_in_q buf is empty\n");
		}
		return 1;
	}

	post_in_se_q = (post_in_q == &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH0])
					? &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH1]
					: NULL;
	if (post_in_se_q) {
		b_se = isp_buf_next(post_in_se_q);
		if (b_se == NULL) {
			post_in_q = &vdev->buf_mgr.postraw_in_q;
			vi_pr(VI_DBG, "Pre_be se input syn buf is empty\n");
			goto retry;
		}

		if ((tuning_dis[0] > 0 && tuning_dis[0] - 1 != b_se->pipe) ||
			!ctx->pipe[b_se->pipe].cfg.chn_enable) {
			b_se = isp_buf_remove(post_in_se_q);
			if (b_se->is_ext == EXTERNAL_BUFFER) {
				isp_raw_dump_vb_queue(vdev, b_se, true);
			} else {
				isp_buf_queue(&vdev->buf_mgr.pre_fe_out_q[b_se->raw_num][b_se->chn_num], b_se);
				vi_pr(VI_DBG, "return se to fe_out_q\n");
			}
		}
	}

	//wdr mode check se first
	if ((tuning_dis[0] > 0 && tuning_dis[0] - 1 != b->pipe) ||
		!ctx->pipe[b->pipe].cfg.chn_enable) {
		b = isp_buf_remove(post_in_q);
		if (b->is_ext == EXTERNAL_BUFFER) {
			isp_raw_dump_vb_queue(vdev, b, true);
		} else {
			isp_buf_queue(&vdev->buf_mgr.pre_fe_out_q[b->raw_num][b->chn_num], b);
			vi_pr(VI_DBG, "return le to fe_out_q\n");
		}
		goto retry;
	}

	ctx->cfg_info.slot.raw_num = b->raw_num;
	ctx->cfg_info.slot.chn_num = b->chn_num;
	ctx->cfg_info.slot.pipe = b->pipe;
	ctx->cfg_info.is_hdr_on = b_se ? true : false;
	ctx->cfg_info.is_yuv = false;
	ctx->cfg_info.ai_cfg = b->ai_cfg;

	ctx->pipe[b->pipe].cfg.crop.x = b->crop.x;
	ctx->pipe[b->pipe].cfg.crop.y = b->crop.y;
	ctx->pipe[b->pipe].cfg.crop.w = ctx->cfg_info.img.w =
							ctx->pipe[b->pipe].cfg.post_img_w;
	ctx->pipe[b->pipe].cfg.crop.h = ctx->cfg_info.img.h =
							ctx->pipe[b->pipe].cfg.post_img_h;

	ctx->pipe[b->pipe].cfg.tv = b->tv;

	//YUV sensor, offline return error, online than config be read dma.
	if (ctx->pipe[b->pipe].cfg.is_yuv_sensor) {
		ctx->cfg_info.is_yuv = true;

		if (ctx->pipe[b->pipe].cfg.scene_mode == ISP_SCENE_BYPASS)
			return 1;

		vi_pr(VI_DBG, "YUV fe->dram->yuv post input buf_addr = 0x%llx\n", b->addr);
		ispblk_pre_vi_sel_yuv_config(ctx, b->addr, b->raw_num);

		return ret;
	}

	if (b->ai_cfg.is_raw_planar) {
		ispblk_pre_vi_sel_buf_config(ctx, b->pipe, b->addr, b->size, true,
					     b_se ? b_se->addr : 0, b_se ? b_se->size : 0);
	} else {
		ispblk_pre_vi_sel_dma_config(ctx, b->pipe, b->addr,
					     b_se ? b_se->addr : 0);
	}

	vi_pr(VI_DBG, "next buf raw[%d]chn[%d] pipe(%d) w:h(%d:%d)\n", ctx->cfg_info.slot.raw_num, ctx->cfg_info.slot.chn_num, ctx->cfg_info.slot.pipe,
			ctx->cfg_info.img.w, ctx->cfg_info.img.h);

	return ret;
}

static void _postraw_outbuf_enque(
	struct vi_dev *vdev,
	const u8 pipe,
	const u8 chn_num)
{
	struct vi2_buffer *vb2_buf;
	struct sop_isp_buf *b = NULL;
	struct isp_ctx *ctx = &vdev->ctx;

	//Get the buffer for postraw output buffer
	b = sop_isp_rdy_buf_next(&vdev->isp.pipe[pipe].qbuf_q[chn_num]);
	if (b == NULL) {
		vi_pr(VI_DBG, "postraw_%d chn_%d next buffer is empty\n", pipe, chn_num);
		return;
	}

	vb2_buf = &b->buf;

	vi_pr(VI_DBG, "update isp-buf: 0x%llx-0x%llx\n",
		vb2_buf->planes[0].addr, vb2_buf->planes[1].addr);

	ctx->pipe[pipe].bufpool.addrs.y_buf = (uint64_t)vb2_buf->planes[0].addr;
	ctx->pipe[pipe].bufpool.addrs.c_buf = (uint64_t)vb2_buf->planes[1].addr;
}

static u8 _postraw_outbuf_empty(
	struct vi_dev *vdev,
	const u8 pipe,
	const u8 hw_chn_num)
{
	u8 ret = 0;

	if (sop_isp_rdy_buf_empty(&vdev->isp.pipe[pipe].qbuf_q[hw_chn_num])) {
		vi_pr(VI_DBG, "postraw pipe_%d chn_%d output buffer is empty\n", pipe, hw_chn_num);
		ret = 1;
	}

	return ret;
}

void _postraw_outbuf_enq(struct vi_dev *vdev, const u8 pipe, const u8 chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;

	if (osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) < ctx->pipe[pipe].cfg.bypass_num)
		return;

	_postraw_outbuf_enque(vdev, pipe, chn_num);
}

/*
 * update cfg by raw_num when post_num==0, maybe will update by raw_num and chn_num.
 */
static void _postraw_update_cfg_from_user(struct vi_dev *vdev, const u8 pipe, const u8 chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);

	if (!vi_ctx->pipe[pipe].chn[chn_num].crop.enable) {
		ctx->pipe[pipe].cfg.is_postout_crop = false;
		return;
	}

	ctx->pipe[pipe].cfg.postout_crop.x = vi_ctx->pipe[pipe].chn[chn_num].crop.crop_rect.x;
	ctx->pipe[pipe].cfg.postout_crop.y = vi_ctx->pipe[pipe].chn[chn_num].crop.crop_rect.y;
	ctx->pipe[pipe].cfg.postout_crop.w = vi_ctx->pipe[pipe].chn[chn_num].crop.crop_rect.width;
	ctx->pipe[pipe].cfg.postout_crop.h = vi_ctx->pipe[pipe].chn[chn_num].crop.crop_rect.height;
	ctx->pipe[pipe].cfg.is_postout_crop = true;

	vi_pr(VI_DBG, "chn_num[%d] crop(%d,%d,%d,%d)\n",
			chn_num, ctx->pipe[pipe].cfg.postout_crop.x,
			ctx->pipe[pipe].cfg.postout_crop.y,
			ctx->pipe[pipe].cfg.postout_crop.w,
			ctx->pipe[pipe].cfg.postout_crop.h);
}

static void postraw_update_sw_param(struct vi_dev *vdev, const u8 pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	vi_vpss_mode_s vi_vpss_mode = vi_ctx->global.mode;

	ctx->pipe[pipe].cfg.is_offline_scaler = (vi_vpss_mode.mode[pipe] == VI_ONLINE_VPSS_OFFLINE)
						|| (vi_vpss_mode.mode[pipe] == VI_OFFLINE_VPSS_OFFLINE)
						|| (vi_vpss_mode.mode[pipe] == VI_SLICE_VPSS_OFFLINE);
	ctx->pipe[pipe].cfg.bypass_num = vi_ctx->pipe[pipe].bypass_frm;

}

/*
 * for postraw offline only.
 *  trig preraw if there is output buffer in preraw output.
 */
s8 _pre_hw_enque(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const enum sop_isp_fe_chn_num chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw phy_raw = raw_num;
	int pipe = 0;

	//ISP frame error handling
	if (osal_atomic_read(&vdev->isp_err_handle_flag) == 1) {
		vi_pr(VI_DBG, "wait err_handling done\n");
		return -ISP_ERROR;
	}

	if (!osal_atomic_read(&vdev->stream.csi_streamon[raw_num]) && !ctx->is_rawreplay) {
		vi_pr(VI_DBG, "VI not ready\n");
		return -ISP_STOP;
	}

	if (_is_drop_next_frame(vdev, raw_num, chn_num)) {
		vi_pr(VI_DBG, "Pre_fe_%d chn_num_%d drop_frame_num %d\n",
				raw_num, chn_num, osal_atomic_read(&vdev->csi[raw_num].drop_frm_num));
		return -ISP_DROP_FRM;
	}

	if (_is_fe_post_offline(ctx)) { //fe->dram->post
		phy_raw = find_phy_raw_num(ctx, raw_num);
		if (osal_atomic_cmpxchg(&vdev->csi[phy_raw].pre_fe_state[chn_num],
					ISP_STATE_IDLE, ISP_STATE_RUNNING) ==
					ISP_STATE_RUNNING) {
			vi_pr(VI_DBG, "Pre_fe_%d chn_num_%d is running\n", raw_num, chn_num);
			return -ISP_RUNNING;
		}

		// only if fe->dram
		if (_pre_fe_outbuf_enque(vdev, raw_num, chn_num)) {
			isp_pre_trig(ctx, raw_num, chn_num);
		} else {
			osal_atomic_set(&vdev->csi[phy_raw].pre_fe_state[chn_num], ISP_STATE_IDLE);
			return -ISP_NO_BUFFER;
		}
	} else if (_is_all_online(ctx)) {
		if (osal_atomic_read(&vdev->stream.isp_streamon[pipe]) == 0) {
			vi_pr(VI_DBG, "raw_num(%d) is not streaming\n", raw_num);
			return -ISP_STOP;
		}

		if (osal_atomic_cmpxchg(&vdev->postraw_state,
					ISP_STATE_IDLE, ISP_STATE_RUNNING) ==
					ISP_STATE_RUNNING) {
			vi_pr(VI_DBG, "Postraw is running\n");
			return -ISP_RUNNING;
		}

		pipe = ctx->csi[raw_num].cfg.bind_pipe[chn_num];
		if (ctx->pipe[pipe].cfg.is_offline_scaler) { //Scaler onffline mode
			if (_postraw_outbuf_empty(vdev, pipe, chn_num)) {
				osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				return -ISP_NO_BUFFER;
			}

			_postraw_outbuf_enq(vdev, pipe, chn_num);
		}

		if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_START)
			_isp_fe_raw_dump_cfg(vdev, raw_num, chn_num);

		isp_pre_trig(ctx, raw_num, chn_num);
		//online mode, record post trig by preraw
		vi_record_post_trigger(vdev, pipe, E_POST_TYPE_HW);
	} else if (_is_fe_post_slice(ctx)) { //fe->slice->post
		if (osal_atomic_cmpxchg(&vdev->csi[raw_num].pre_fe_state[chn_num],
					ISP_STATE_IDLE, ISP_STATE_RUNNING) ==
					ISP_STATE_RUNNING) {
			vi_pr(VI_DBG, "Pre_fe_%d chn_num_%d is running\n", raw_num, chn_num);
			return -ISP_RUNNING;
		}

		/*don't care fe state, only call by post_hw_enque*/
		if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_START)
			_isp_fe_raw_dump_cfg(vdev, raw_num, chn_num);
		isp_pre_trig(ctx, raw_num, chn_num);
	}

	return ISP_SUCCESS;
}

/**
 * try to trigger preraw and linespliter after postraw done or drop frame done
 */
static void isp_trig_whole_preraw(struct vi_dev *vdev, const enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;

	_pre_hw_enque(vdev, raw_num, ISP_FE_CH0);
	if (ctx->csi[raw_num].cfg.is_hdr_on) {
		_pre_hw_enque(vdev, raw_num, ISP_FE_CH1);
	}
}


void vi_preraw_trigger(struct vi_dev *vdev, const u8 pipe, const u8 chn)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num;
	enum sop_isp_fe_chn_num fe_max, fe_chn;

	if (osal_atomic_read(&vdev->stream.isp_streamon[pipe]) == 0)
		return;

	raw_num = ctx->pipe[pipe].cfg.bind_raw;
	fe_max = (enum sop_isp_fe_chn_num)ctx->csi[raw_num].cfg.mux_mode;

	if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_BYPASS)
		for (fe_chn = ISP_FE_CH0; fe_chn <= fe_max; fe_chn++) {
			_isp_yuv_bypass_trigger(vdev, raw_num, fe_chn);
		}
	else {
		if (!_is_fe_post_slice(&vdev->ctx))
			isp_trig_whole_preraw(vdev, raw_num);
	}
}

static u32 _is_fisrt_frm_after_drop(
	struct vi_dev *vdev,
	const u8 pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	u32 first_frm_num_after_drop = ctx->pipe[pipe].cfg.isp_reset_frm;
	u32 frm_num = 0;

	frm_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);

	if ((first_frm_num_after_drop != 0) && (frm_num == first_frm_num_after_drop)) {
		vi_pr(VI_DBG, "reset isp frm_num[%d]\n", frm_num);
		ctx->pipe[pipe].cfg.isp_reset_frm = 0;
		return 1;
	} else
		return 0;
}

static inline void _post_ctrl_update(struct vi_dev *vdev, const u8 pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw dst_raw = ctx->pipe[pipe].cfg.bind_raw;

	_vi_clear_mmap_fbc_ring_base(vdev, pipe);

	//TODO need refator
	if (ctx->is_3dnr_on) {
		//To set apply the prev frm or not for manr/3dnr
		if (ctx->pipe[pipe].cfg.first_frm_rst ||
		    _is_fisrt_frm_after_drop(vdev, dst_raw)) {
			ctx->pipe[pipe].cfg.first_frm_rst = false;
			isp_first_frm_reset(ctx, 1, osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) > 0);
		} else {
			isp_first_frm_reset(ctx, 0, false);
		}
	}
}

static inline int _isp_clk_dynamic_en(struct vi_dev *vdev, bool en)
{
#ifdef TODO_VI
	if (clk_dynamic_en && vdev->isp_clk[5]) {
		struct isp_ctx *ctx = &vdev->ctx;

		if (en && !__clk_is_enabled(vdev->isp_clk[5])) {
			if (clk_enable(vdev->isp_clk[5])) {
				vi_pr(VI_ERR, "[ERR] ISP_CLK(%s) enable fail\n", CLK_ISP_NAME[5]);
				if (_is_fe_be_online(ctx))
					osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				else if (_is_be_post_online(ctx)) {
					osal_atomic_set(&vdev->pre_be_state[ISP_BE_CH0], ISP_STATE_IDLE);
					osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				}

				return -1;
			}

			vi_pr(VI_DBG, "enable clk(%s)\n", CLK_ISP_NAME[5]);
		} else if (!en && __clk_is_enabled(vdev->isp_clk[5])) {
			clk_disable(vdev->isp_clk[5]);

			vi_pr(VI_DBG, "disable clk(%s)\n", CLK_ISP_NAME[5]);
		}
	} else { //check isp_top_clk is enabled
		struct isp_ctx *ctx = &vdev->ctx;

		if (!__clk_is_enabled(vdev->isp_clk[5])) {
			if (clk_enable(vdev->isp_clk[5])) {
				vip_pr(ERR, "[ERR] ISP_CLK(%s) enable fail\n", CLK_ISP_NAME[5]);
				if (_is_fe_be_online(ctx))
					osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				else if (_is_be_post_online(ctx)) {
					osal_atomic_set(&vdev->pre_be_state[ISP_BE_CH0], ISP_STATE_IDLE);
					osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				}
			}
		}
	}
#endif
	return 0;
}

static void vi_calc_pre_dci_motion(struct vi_dev *vdev, uint8_t pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	unsigned long flags;
	uint8_t dci_idx = 0;
	uint32_t i = 0;
	uint64_t dci_sum = 0;
	struct _membuf *pool;
	uint8_t *dci_vaddr = NULL;
	uint16_t dci_lv = 0;
	int total_cnt = 0, dci_means = 0;
	int dci_value = 0;
	uint32_t still, trans, motion;
	uint32_t w, h;
	uint8_t motion_lv;
	uint8_t idx = (osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) - 1) % MSP_BUF_MAX;
	struct mlv_i_s *mlv_i = &vdev->isp.pipe[pipe].mlv_i[idx];

	//TODO
	return;
	if (ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ISP) {
		return;
	}

	if (osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) == 0 || mlv_i->frm_num == osal_atomic_read(&vdev->isp.pipe[pipe].frm_num)) {
		return;
	}

	pool = &ctx->pipe[pipe].bufpool;

	osal_spin_lock_irqsave(&pool->sync.post_sts_lock, &flags);
	if (pool->sync.post_sts_in_use == 1) {
		dci_idx = pool->sync.post_sts_busy_idx ^ 1;
	} else {
		if (_is_fe_post_offline(ctx))
			dci_idx = pool->sync.post_sts_busy_idx;
		else
			dci_idx = pool->sync.post_sts_busy_idx ^ 1;
	}
	osal_spin_unlock_irqrestore(&pool->sync.post_sts_lock, &flags);

	dci_vaddr = (uint8_t *)osal_phys_to_virt(pool->sync.sts_mem[dci_idx].ldci_hist.phy_addr);

	for (i = 0; i < 256; i++) {
		dci_value = *(uint16_t *)&dci_vaddr[i * 2];
		total_cnt += dci_value;
	}

	dci_means = total_cnt >> 8;

	for (i = 0; i < 256; i++) {
		dci_value = *(uint16_t *)&dci_vaddr[i * 2];
		dci_sum += ABS(dci_value - dci_means);
	}

	if (dci_means)
		dci_lv = 511 - osal_div_u64(dci_sum, dci_means);

	//calc motion lv
	ispblk_mctf_mmap_status(ctx, &still, &trans, &motion);

	if ((still + trans + motion) != 0) {
		motion_lv = osal_div_u64((trans + motion) * 255, (still + trans + motion));
	} else {
		motion_lv = 0;
	}

	mlv_i->msp[MSP_MASTER_CHN].width = w = ctx->pipe[pipe].cfg.crop.w;
	mlv_i->msp[MSP_MASTER_CHN].height = h = ctx->pipe[pipe].cfg.crop.h;
	mlv_i->msp[MSP_MASTER_CHN].phy_addr = pool->addrs.msp[MSP_MASTER_CHN][idx];
	mlv_i->msp[MSP_MASTER_CHN].len = ((UPPER(w, 2) * UPPER(h, 2) >> 4) + 3) >> 2;

	mlv_i->msp[MSP_SLAVE_CHN].width = w = ctx->pipe[pipe].cfg.resize_w;
	mlv_i->msp[MSP_SLAVE_CHN].height = h = ctx->pipe[pipe].cfg.resize_h;
	mlv_i->msp[MSP_SLAVE_CHN].phy_addr = pool->addrs.msp[MSP_SLAVE_CHN][idx];
	mlv_i->msp[MSP_SLAVE_CHN].len = ((UPPER(w, 2) * UPPER(h, 2) >> 4) + 3) >> 2;

	mlv_i->dci_lv = dci_lv;
	mlv_i->motion_lv = motion_lv;
	mlv_i->frm_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);

	vi_pr(VI_DBG, "pipe(%d) idx(%d) dci_lv=%d, motion_lv=%d frm=%d\n",
			pipe, idx, dci_lv, motion_lv, osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
}

static void _vi_fill_tile_info(struct tile_info *ti,
			       struct tile_hw_param *p, u8 tile_idx)
{
	u32 i, img_w = p->img_width;

	ti->h_tile_num = p->count_h;
	ti->v_tile_num = p->count_v;
	ti->index = tile_idx;

	if (p->count_h <= 1) {
		ti->h_tile_node[0].dst.start = 0;
		ti->h_tile_node[0].dst.end = img_w - 1;
		ti->h_tile_node[0].in.start = 0;
		ti->h_tile_node[0].in.end = img_w - 1;
	} else {
		/* in = tile DMA 窗口 (含 guard, 全图绝对坐标, 来自几何 tw[]).
		 * dst = in.start + yuvcrop_x: 从 isp_tile_top_calc 算出的 crop 寄存器
		 * gold (tile-local) 反推到全图坐标, 与 ispblk_yuvcrop_update 写硬件的值同源. */
		struct isp_top_tile_cfg *t0 = &p->tile[0].top;
		struct isp_top_tile_cfg *t1 = &p->tile[1].top;

		ti->h_tile_node[0].in.start = 0;
		ti->h_tile_node[0].in.end = p->tw[0] - 1;
		ti->h_tile_node[0].dst.start = t0->yuvcrop_y_x.bits.crop_start_x;
		ti->h_tile_node[0].dst.end = t0->yuvcrop_y_x.bits.crop_end_x;

		ti->h_tile_node[1].in.start = img_w - p->tw[1];
		ti->h_tile_node[1].in.end = img_w - 1;
		ti->h_tile_node[1].dst.start = ti->h_tile_node[1].in.start
			+ t1->yuvcrop_y_x.bits.crop_start_x;
		ti->h_tile_node[1].dst.end = ti->h_tile_node[1].in.start
			+ t1->yuvcrop_y_x.bits.crop_end_x;
	}

	for (i = 0; i < p->count_v; i++) {
		u32 idx = i * p->count_h;
		u32 th = p->th[idx];
		u32 ot = p->overlap_top[idx];
		u32 dma_y = p->row_y[idx] - ot;
		struct isp_top_tile_cfg *t = &p->tile[idx].top;

		ti->v_tile_node[i].in.start = dma_y;
		ti->v_tile_node[i].in.end = dma_y + th - 1;
		/* dst = dma_y + yuvcrop_y: crop 寄存器 gold (tile-local) → 全图 */
		ti->v_tile_node[i].dst.start = dma_y + t->yuvcrop_y.bits.crop_start_y;
		ti->v_tile_node[i].dst.end = dma_y + t->yuvcrop_y.bits.crop_end_y;
	}
}

/*
 * - postraw offline -
 *  trig postraw if there is in/out buffer for postraw
 * - postraw online -
 *  trig preraw if there is output buffer for postraw
 */
static void _post_hw_enque(
	struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ISP_PRERAW0;
	enum sop_isp_fe_chn_num chn_num = ISP_FE_CH0;
	u8 pipe = 0, pre_pipe = ctx->cfg_info.slot.pipe;
	bool has_tile = false, is_first_tile = false;

	if (osal_atomic_read(&vdev->isp_err_handle_flag) == 1) {
		vi_pr(VI_DBG, "wait err_handing done\n");
		return;
	}

	if (_is_fe_post_offline(ctx)) { //fe->be->dram->post
		if (osal_atomic_cmpxchg(&vdev->postraw_state,
					ISP_STATE_IDLE, ISP_STATE_RUNNING) ==
					ISP_STATE_RUNNING) {
			vi_pr(VI_DBG, "Postraw is running\n");
			return;
		}

		if (_postraw_inbuf_enq_check(vdev)) {
			osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
			return;
		}

		raw_num = ctx->cfg_info.slot.raw_num;
		pipe = ctx->cfg_info.slot.pipe;
		chn_num = ctx->cfg_info.slot.chn_num;

		has_tile = ctx->pipe[pipe].hw_param.tile_num > 1;
		is_first_tile = !has_tile || ctx->pipe[pipe].tile_idx == 0;

		vi_pr(VI_DBG, "_post_hw_enque: pipe=%d has_tile=%d tile_idx=%d first=%d\n",
		      pipe, has_tile, has_tile ? ctx->pipe[pipe].tile_idx : 0, is_first_tile);

		vi_record_post_trigger(vdev, pipe, E_POST_TYPE_SW);

		/* per-frame */
		if (is_first_tile) {
			postraw_update_sw_param(vdev, pipe);

			if (ctx->pipe[pipe].cfg.is_offline_scaler) {
				if (_postraw_outbuf_empty(vdev, pipe, chn_num)) {
					osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
					return;
				}
				_postraw_update_cfg_from_user(vdev, pipe, chn_num);
				_postraw_outbuf_enq(vdev, pipe, chn_num);
			}

			if (_isp_clk_dynamic_en(vdev, true) < 0)
				return;

			if (pre_pipe != pipe
				|| (!has_tile && osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) == 0)) {
				ispblk_post_yuv_cfg_update(ctx, pipe);
			}

			if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_ISP) {
				postraw_tuning_update(ctx, pipe);

				_post_ctrl_update(vdev, pipe);
			}

			ispblk_fbc_debug_info(ctx);
			vi_calc_pre_dci_motion(vdev, pre_pipe);
			_vi_update_yuvtop_out_cfg(vdev, pipe);

			if (vdev->chip_ops->tile_ops && has_tile)
				vdev->chip_ops->tile_ops->update_calc(ctx, &ctx->pipe[pipe].hw_param);
		}

		if (!ctx->pipe[pipe].cfg.is_offline_scaler) {
			struct vpss_online_cb_info post_para = {0};

			post_para.snr_num = pipe;
			post_para.frm_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) + 1;
			post_para.ts = ctx->pipe[pipe].cfg.tv;
			if (has_tile) {
				_vi_fill_tile_info(&post_para.tile,
						   &ctx->pipe[pipe].hw_param,
						   ctx->pipe[pipe].tile_idx);
			}

			if (!is_bypass_frame(vdev, pipe) &&
				_vi_call_cb(E_MODULE_VPSS, VPSS_CB_VI_ONLINE_TRIGGER, &post_para) != 0) {
				vi_pr(VI_DBG, "snr_num_%d, sc_%d is running\n", raw_num, pipe);
				osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				return;
			}
		}

		if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_ISP) {
			vdev->chip_ops->post_dma_update(&vdev->ctx, pipe,
							osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
			vdev->chip_ops->post_sts_buf_swap(ctx, pipe);
		}

		vdev->chip_ops->post_update_setting(ctx, &ctx->pipe[pipe].hw_param);

		isp_post_trig(ctx);
		vi_record_post_trigger(vdev, pipe, E_POST_TYPE_HW);

	} else if (_is_all_online(ctx)) { //on-the-fly
		if (osal_atomic_read(&vdev->postraw_state) == ISP_STATE_RUNNING) {
			vi_pr(VI_DBG, "Postraw is running\n");
			return;
		}

		raw_num = ctx->cfg_info.slot.raw_num;
		pipe = ctx->cfg_info.slot.pipe;
		chn_num = ctx->cfg_info.slot.chn_num;

		vi_record_post_trigger(vdev, pipe, E_POST_TYPE_SW);
		postraw_update_sw_param(vdev, pipe);

		if (_is_drop_next_frame(vdev, raw_num, chn_num)) {
			vi_pr(VI_DBG, "%d chn_num_%d drop_frame_num %d\n",
					raw_num, chn_num, osal_atomic_read(&vdev->csi[raw_num].drop_frm_num));
			return;
		}

		if (!ctx->pipe[pipe].cfg.is_offline_scaler && !is_bypass_frame(vdev, pipe)) { //Scaler online mode
			struct vpss_online_cb_info post_para = {0};

			/* VI Online VPSS sc cb trigger */
			post_para.snr_num = pipe;
			post_para.frm_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) + 1;
			osal_gettimeofday(&post_para.ts);
			if (ctx->pipe[pipe].hw_param.tile_num > 1)
				_vi_fill_tile_info(&post_para.tile,
						   &ctx->pipe[pipe].hw_param,
						   ctx->pipe[pipe].tile_idx);
			if (_vi_call_cb(E_MODULE_VPSS, VPSS_CB_VI_ONLINE_TRIGGER, &post_para) != 0) {
				vi_pr(VI_DBG, "snr_num_%d, sc_%d is running\n", raw_num, pipe);
				osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
				return;
			}
		}

		ispblk_cnr_dyn_scale_rate(ctx);
		ispblk_post_cnr_dma_update(ctx, pipe);

		if (ctx->pipe[pipe].cfg.first_frm_rst) {
			ctx->pipe[pipe].cfg.first_frm_rst = false;
			isp_first_frm_reset(ctx, true, false);
		} else {
			isp_first_frm_reset(ctx, false, false);
		}

		_vi_clear_mmap_fbc_ring_base(vdev, pipe);
		// vi_tuning_gamma_ips_update(ctx, raw_num);
		// vi_tuning_clut_update(ctx, raw_num);

		ispblk_fbc_debug_info(ctx);

		_vi_update_yuvtop_out_cfg(vdev, pipe);

		if (!ctx->is_rawreplay)
			_pre_hw_enque(vdev, raw_num, ISP_FE_CH0);

		vi_calc_pre_dci_motion(vdev, pre_pipe);
	} else if (_is_fe_post_slice(ctx)) {
		raw_num = ctx->cfg_info.slot.raw_num;
		pipe = ctx->cfg_info.slot.pipe;
		chn_num = ctx->cfg_info.slot.chn_num;

		if (osal_atomic_read(&vdev->stream.isp_streamon[pipe]) == 0) {
			vi_pr(VI_DBG, "stop streaming\n");
			return;
		}

		//Things have to be done in post done
		if (osal_atomic_cmpxchg(&ctx->is_post_done, 1, 0) == 1) { //Change is_post_done flag to 0
			if (ctx->pipe[pipe].cfg.is_offline_scaler) { //Scaler offline mode
				if (!_postraw_outbuf_empty(vdev, pipe, ISP_FE_CH0)) {
					_postraw_update_cfg_from_user(vdev, pipe, ISP_FE_CH0);
					_postraw_outbuf_enq(vdev, pipe, ISP_FE_CH0);
				}
			}

			_vi_clear_mmap_fbc_ring_base(vdev, pipe);

			vi_tuning_gamma_ips_update(ctx, pipe);
			vi_tuning_clut_update(ctx, pipe);

			ispblk_fbc_debug_info(ctx);

			_vi_update_yuvtop_out_cfg(vdev, pipe);
		} else { //Things have to be done in be done for fps issue
			if (osal_atomic_read(&vdev->stream.isp_streamon[pipe])) {
				if (osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH0]) == ISP_STATE_RUNNING ||
				    osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH1]) == ISP_STATE_RUNNING) {
					vi_pr(VI_DBG, "fe is running\n");
					return;
				}

				vi_record_post_trigger(vdev, pipe, E_POST_TYPE_SW);
				//Scaler online mode
				if (!ctx->pipe[pipe].cfg.is_offline_scaler && !is_bypass_frame(vdev, pipe)) {
					struct vpss_online_cb_info post_para = {0};

					/* VI Online VPSS sc cb trigger */
					post_para.snr_num = pipe;
					post_para.frm_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) + 1;
					osal_gettimeofday(&post_para.ts);
					if (ctx->pipe[pipe].hw_param.tile_num > 1)
						_vi_fill_tile_info(&post_para.tile,
								   &ctx->pipe[pipe].hw_param,
								   ctx->pipe[pipe].tile_idx);
					if (_vi_call_cb(E_MODULE_VPSS, VPSS_CB_VI_ONLINE_TRIGGER, &post_para) != 0) {
						vi_pr(VI_DBG, "snr_num_%d, sc_%d is not ready\n", raw_num, pipe);
						return;
					}
				}
			}

			osal_atomic_set(&vdev->postraw_state, ISP_STATE_RUNNING);

			isp_post_trig(ctx);
			vi_record_post_trigger(vdev, pipe, E_POST_TYPE_HW);

			if (!ctx->is_rawreplay) {
				_pre_hw_enque(vdev, raw_num, ISP_FE_CH0);
				if (ctx->csi[raw_num].cfg.is_hdr_on)
					_pre_hw_enque(vdev, raw_num, ISP_FE_CH1);
			}

			vi_calc_pre_dci_motion(vdev, pre_pipe);
		}
	}
}


/*******************************************************
 *  File operations for core
 ******************************************************/

static int vi_cb_msp_config(struct vi_dev *vdev, struct vi_cb_msp_cfg *msp_cfg)
{
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t pipe = 0;

	if (!vdev || !msp_cfg) {
		vi_pr(VI_ERR, "Invalid input: vdev or msp_cfg is null\n");
		return OSAL_EINVAL;
	}

	pipe = msp_cfg->vi_pipe;

	if (pipe >= vdev->chip_ops->max_pipe_num) {
		vi_pr(VI_ERR, "Invalid pipe: %d\n", pipe);
		return OSAL_EINVAL;
	}

	if (!osal_atomic_read(&vdev->stream.isp_streamon[pipe])) {
		vi_pr(VI_ERR, "pipe%d stream_off\n", pipe);
		return OSAL_EINVAL;
	}

	if (!msp_cfg->is_resize) {
		osal_atomic_set(&ctx->pipe[pipe].cfg.resize_en, 0);
		return 0;
	}

	if (msp_cfg->width > ctx->pipe[pipe].cfg.crop.w ||
		msp_cfg->height > ctx->pipe[pipe].cfg.crop.h) {
		vi_pr(VI_ERR, "Invalid resize: width=%d, height=%d\n", msp_cfg->width, msp_cfg->height);
		return OSAL_EINVAL;
	}

	ctx->pipe[pipe].cfg.resize_w = msp_cfg->width;
	ctx->pipe[pipe].cfg.resize_h = msp_cfg->height;

	osal_atomic_set(&ctx->pipe[pipe].cfg.resize_en, 1);

	return 0;
}

static int vi_cb_msp_info(struct vi_dev *vdev, struct vi_cb_msp_info *msp_info)
{
	uint8_t pipe = 0, idx = 0;
	struct mlv_i_s *mlv_i;

	if (!vdev || !msp_info) {
		vi_pr(VI_ERR, "Invalid input: vdev or msp_info is null\n");
		return OSAL_EINVAL;
	}

	pipe = msp_info->vi_pipe;

	if (pipe >= vdev->chip_ops->max_pipe_num || msp_info->frm_num == 0) {
		vi_pr(VI_ERR, "Invalid pipe: %d, frm_%lld\n", pipe, msp_info->frm_num);
		return OSAL_EINVAL;
	}

	if (!osal_atomic_read(&vdev->stream.isp_streamon[pipe])) {
		vi_pr(VI_ERR, "pipe%d stream_off\n", pipe);
		return OSAL_EINVAL;
	}

	idx = osal_div_u64_rem(msp_info->frm_num - 1, MSP_BUF_MAX);
	mlv_i = &vdev->isp.pipe[pipe].mlv_i[idx];

	if (msp_info->frm_num == mlv_i->frm_num)
		goto find_msp_info;

	// If the frame number is not equal, it means the frame is not ready yet, try to get the latest one
	if (msp_info->frm_num < 2) {
		vi_pr(VI_ERR, "Invalid frame number: %lld\n", msp_info->frm_num);
		return OSAL_EINVAL;
	}

	idx = osal_div_u64_rem(msp_info->frm_num - 2, MSP_BUF_MAX);
	mlv_i = &vdev->isp.pipe[pipe].mlv_i[idx];

find_msp_info:

	osal_memcpy(&msp_info->mlv_i, mlv_i, sizeof(struct mlv_i_s));

	vi_pr(VI_DBG, "pipe_%d expected: %lld, now: %lld\n", pipe, msp_info->frm_num, mlv_i->frm_num);

	return 0;
}

/********************************************************************************
 *  VI event handler related
 *******************************************************************************/
void vi_destroy_dbg_thread(struct vi_dev *vdev)
{
	osal_atomic_set(&vdev->isp_dbg_flag, 1);
	osal_wait_wakeup(&vdev->isp_dbg_wait_q);
}

static void _vi_timeout_chk(struct vi_dev *vdev)
{
	if (++vdev->timeout_cnt >= 2) {
		osal_atomic_set(&vdev->isp_dbg_flag, 1);
		osal_wait_wakeup(&vdev->isp_dbg_wait_q);
		vdev->timeout_cnt = 0;
	}
}

static void _vi_update_chn_real_frame_rate(vi_chn_status_s *vi_chn_status, uint32_t sequence)
{
	u64 duration, cur_time;
	osal_timeval osal_tv;

	osal_gettimeofday(&osal_tv);
	cur_time = osal_tv.tv_sec * 1000000L + osal_tv.tv_usec;
	duration = cur_time - vi_chn_status->prev_time;

	if (duration >= 1000000) {
		vi_chn_status->frame_rate = vi_chn_status->frame_num;
		vi_chn_status->frame_num = 0;
		vi_chn_status->prev_time = cur_time;
	}

	vi_chn_status->int_cnt++;
	vi_chn_status->frame_num++;
	vi_chn_status->recv_pic = sequence;

	vi_pr(VI_DBG, "FrameRate=%d\n", vi_chn_status->frame_rate);
}

static int vi_event_thread_wait_cond_func(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;
	enum E_VI_TH th_id = E_VI_TH_EVENT_HANDLER;

	return osal_atomic_read(&vdev->vi_th[th_id].flag)
		|| !osal_list_empty(&vdev->buf_mgr.dqbuf_q.list)
		|| osal_atomic_read(&vdev->vi_th[th_id].exit_flag);
}

static int vi_ldc_handle_op(struct vi_dev *vdev, mmf_chn_s *mmf_chn, vb_blk blk)
{
	uint8_t pipe = mmf_chn->dev_id;
	uint8_t chn = mmf_chn->chn_id;
	struct vb_s *vb = (struct vb_s *)(uintptr_t)blk;
	struct gdc_mesh *pmesh = &vdev->isp.pipe[pipe].mesh[chn];
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	struct _vi_gdc_cb_param cb_param = { .chn = *mmf_chn};

	if (!osal_atomic_cmpxchg(&pmesh->gdc_flag, 0, 1)) {
		if (vi_ctx->pipe[pipe].chn[chn].ldc_attr.enable) {
			cb_param.usage = GDC_USAGE_LDC;

			if (_mesh_gdc_do_op_cb(GDC_USAGE_LDC
				, &vi_ctx->pipe[pipe].chn[chn].ldc_attr.attr
				, vb, vi_ctx->pipe[pipe].chn[chn].attr.pixel_format
				, pmesh->paddr
				, 0, &cb_param
				, sizeof(cb_param), ID_VI
				, vi_ctx->pipe[pipe].chn[chn].ldc_attr.attr.rotation) != 0) {
				osal_atomic_set(&pmesh->gdc_flag, 0);
				vi_pr(VI_ERR, "gdc LDC failed.\n");
			}
			return 0;
		} else if (vi_ctx->pipe[pipe].chn[chn].rotation != ROTATION_0) {

			if (_mesh_gdc_do_op_cb(GDC_USAGE_ROTATION
				, NULL
				, vb, vi_ctx->pipe[pipe].chn[chn].attr.pixel_format
				, pmesh->paddr
				, 0, &cb_param
				, sizeof(cb_param), ID_VI
				, vi_ctx->pipe[pipe].chn[chn].rotation) != 0) {
				osal_atomic_set(&pmesh->gdc_flag, 0);
				vi_pr(VI_ERR, "gdc rotation failed.\n");
			}
			return 0;
		}
		osal_atomic_set(&pmesh->gdc_flag, 0);
	} else {
		vi_pr(VI_WARN, "pipe(%d) chn(%d) drop frame due to gdc op blocked.\n", pipe, chn);
		// release blk if gdc not done yet
		vb_release_block(blk);
		return 0;
	}

	return -1;
}

static void vi_handle_online_frm_done(struct vi_dev *vdev, struct _vi_buffer *b)
{
	uint8_t pipe = b->pipe_id;
	uint8_t chn = b->chn_id;
	struct isp_buf_q *qbuf_q = &vdev->isp.pipe[pipe].qbuf_q[chn];

	if (sop_isp_rdy_buf_empty(qbuf_q))
		return;

	while (!sop_isp_rdy_buf_empty(qbuf_q)) {
		//clean ready buffer
		sop_isp_rdy_buf_remove(qbuf_q);
	}

	base_mod_jobs_clear(&vdev->isp.pipe[pipe].vi_jobs[chn]);
}

static void vi_handle_offline_frm_done(struct vi_dev *vdev, struct _vi_buffer *b)
{
	struct vb_s *vb = NULL;
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t pipe = b->pipe_id;
	uint8_t chn = b->chn_id;
	vb_blk blk = VB_INVALID_HANDLE;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	mmf_chn_s mmf_chn = {.mod_id = ID_VI, .dev_id = pipe, .chn_id = chn};

	if (ctx->pipe[pipe].cfg.bypass_num >= b->sequence) {
		//Release buffer if bypass_frm is not zero
		vi_pr(VI_DBG, "skip vb\n");
		return;
	}

	blk = vdev->buf_mgr.ops.dqbuf(mmf_chn, vdev);
	if (blk == VB_INVALID_HANDLE) {
		vi_pr(VI_ERR, "pipe(%d) chn(%d) can't get vb-blk.\n", pipe, chn);
		return;
	}

	vb = (struct vb_s *)(uintptr_t)blk;

	vb->buf.dev_num = pipe;
	vb->buf.frm_num = b->sequence;
	vb->buf.pts = (uint64_t)b->tv.tv_sec * 1000000 +  b->tv.tv_usec;

	vi_pr(VI_DBG, "dqbuf(%#llx) cnt(%d) pipe=%d chn=%d, skip_frm(%d) frm_num=%d\n",
			(unsigned long long)vb->phy_addr, osal_atomic_read(&vb->usr_cnt), pipe,
			chn, ctx->pipe[pipe].cfg.bypass_num, b->sequence);

	if (vi_ldc_handle_op(vdev, &mmf_chn, blk) != 0) {
		vb_done_handler(mmf_chn, CHN_TYPE_OUT, &vdev->isp.pipe[pipe].vi_jobs[chn], blk);
	}

	if (!(vi_ctx->pipe[pipe].chn[chn].enable))
		return;

	if (vdev->buf_mgr.ops.qbuf(mmf_chn, vdev) != 0) {
		vb_pool poolid = VB_INVALID_POOLID;

		if (vi_ctx->pipe[pipe].chn[chn].attr.bind_vb_pool == VB_INVALID_POOLID)
			poolid = find_vb_pool(vi_ctx->pipe[pipe].chn[chn].blk_size);
		else
			poolid = vi_ctx->pipe[pipe].chn[chn].attr.bind_vb_pool;

		if (poolid != VB_INVALID_POOLID)
			vb_acquire_block(vdev->buf_mgr.ops.qbuf, mmf_chn, poolid, vdev);
	}
}

static int _vi_event_handler_thread(void *arg)
{
	struct vi_dev *vdev = (struct vi_dev *)arg;
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	int ret = 0;
	enum E_VI_TH th_id = E_VI_TH_EVENT_HANDLER;
	int pipe, chn;
	struct _vi_buffer b;
	uint32_t flag = 0;

	while (!osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
		ret = osal_wait_timeout_uninterruptible(&vdev->vi_th[th_id].wq,
					vi_event_thread_wait_cond_func,
					vdev,
					VI_TIMEOUT_MS);

		if (osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
			osal_kthread_exit();
			break;
		}

		if (osal_atomic_read(&vdev->vi_th[th_id].flag) != 0) {
			flag = osal_atomic_read(&vdev->vi_th[th_id].flag) - 1;
			osal_atomic_set(&vdev->vi_th[th_id].flag, 0);
		}

		if (!ret) {
			if (vdev->usr_pic.delay) {
				_vi_timeout_chk(vdev);
			}
			continue;
		} else {
			if (vi_dqbuf(&vdev->buf_mgr.dqbuf_q, &b)) {
				vi_pr(VI_DBG, "illegal wakeup raw_num[%d]\n", flag);
				continue;
			}

			pipe = b.pipe_id;
			chn = b.chn_id;

			_vi_update_chn_real_frame_rate(&vi_ctx->pipe[pipe].chn[chn].status, b.sequence);

			if (!_is_post_sc_online(ctx, pipe)) {
				vi_handle_offline_frm_done(vdev, &b);
			} else {
				vi_handle_online_frm_done(vdev, &b);
			}
		}
	}

	vi_pr(VI_INFO, "%s exit\n", vdev->vi_th[th_id].th_name);
	osal_atomic_set(&vdev->vi_th[th_id].thread_exit, 1);

	return 0;
}

/*******************************************************
 *  Irq handlers
 ******************************************************/

static void _vi_record_debug_info(struct isp_ctx *ctx)
{
	struct vi_reg_info *vi_info = NULL;

	if (g_overflow_info)
		return;

	g_overflow_info = osal_kzalloc(sizeof(*g_overflow_info), OSAL_GFP_ATOMIC);
	if (!g_overflow_info) {
		vi_pr(VI_ERR, "g_overflow_info osal_kzalloc size(%zu) fail\n", sizeof(struct overflow_info));
		return;
	}

	vi_info = &g_overflow_info->vi_info;

	if (_is_fe_post_slice(ctx) &&
	    !ctx->pipe[ISP_PRERAW0].cfg.is_offline_scaler) { //VPSS online
		if (_vi_call_cb(E_MODULE_VPSS, VPSS_CB_OVERFLOW_CHECK, g_overflow_info) != 0)
			vi_pr(VI_ERR, "VPSS_CB_OVERFLOW_CHECK is failed\n");
	}

	ispblk_overflow_record_reg_info(ctx, (void *)vi_info);
}

static void _vi_show_debug_info(void)
{
	struct vi_reg_info *vi_info = NULL;
	u8 i = 0;

	if (!g_overflow_info)
		return;

	vi_info = &g_overflow_info->vi_info;

	if (vi_info->enable) {
		vi_info->enable = false;
		vi_pr(VI_INFO, "ISP_TOP, blk_idle(h38)=0x%x\n", vi_info->isp_top.blk_idle);
		for (i = 0; i <= 6; i++) {
			vi_pr(VI_INFO, "dbus_sel=%d, r_0=0x%x, r_4=0x%x, r_8=0x%x, r_c=0x%x\n",
				i,
				vi_info->isp_top.dbus_sel[i].r_0,
				vi_info->isp_top.dbus_sel[i].r_4,
				vi_info->isp_top.dbus_sel[i].r_8,
				vi_info->isp_top.dbus_sel[i].r_c);
		}
		vi_pr(VI_INFO, "PRE_RAW_FE0, preraw(h34)=0x%x, fe_idle(h50)=0x%x\n",
			vi_info->preraw_fe.preraw_info,
			vi_info->preraw_fe.fe_idle_info);
		vi_pr(VI_INFO, "PRE_RAW_BE, preraw_be(h14)=0x%x, be_dma_idle(h18)=0x%x, ip_idle(h1c)=0x%x\n",
			vi_info->preraw_be.preraw_be_info,
			vi_info->preraw_be.be_dma_idle_info,
			vi_info->preraw_be.ip_idle_info);
		vi_pr(VI_INFO, "PRE_RAW_BE, stvalid_status(h28)=0x%x, stready_status(h2c)=0x%x\n",
			vi_info->preraw_be.stvalid_status,
			vi_info->preraw_be.stready_status);
		vi_pr(VI_INFO, "RAW_TOP, stvalid_status(h40)=0x%x, stready_status(h44)=0x%x, dma_idle(h60)=0x%x\n",
			vi_info->rawtop.stvalid_status,
			vi_info->rawtop.stready_status,
			vi_info->rawtop.dma_idle);
		vi_pr(VI_INFO, "RGB_TOP, ip_stvalid_status(h50)=0x%x, ip_stready_status(h54)=0x%x\n",
			vi_info->rgbtop.ip_stvalid_status,
			vi_info->rgbtop.ip_stready_status);
		vi_pr(VI_INFO, "RGB_TOP, dmi_stvalid_status(h58)=0x%x, dmi_stready_status(h5c)=0x%x\n",
			vi_info->rgbtop.dmi_stvalid_status,
			vi_info->rgbtop.dmi_stready_status);
		vi_pr(VI_INFO, "RGB_TOP xcnt_rpt=0x%x, ycnt_rpt=0x%x\n",
			vi_info->rgbtop.xcnt_rpt,
			vi_info->rgbtop.ycnt_rpt);
		vi_pr(VI_INFO, "YUV_TOP debug_state(h18)=0x%x, stvalid_status(h6c)=0x%x, stready_status(h70)=0x%x\n",
			vi_info->yuvtop.debug_state,
			vi_info->yuvtop.stvalid_status,
			vi_info->yuvtop.stready_status);
		vi_pr(VI_INFO, "YUV_TOP xcnt_rpt=0x%x, ycnt_rpt=0x%x\n",
			vi_info->yuvtop.xcnt_rpt,
			vi_info->yuvtop.ycnt_rpt);
		vi_pr(VI_INFO, "rdma28, dbg_sel(h000)=0x%x, status(h014)=0x%x\n",
			vi_info->rdma28[0].dbg_sel,
			vi_info->rdma28[0].status);
		vi_pr(VI_INFO, "rdma28, dbg_sel(h000)=0x%x, status(h014)=0x%x\n",
			vi_info->rdma28[1].dbg_sel,
			vi_info->rdma28[1].status);
	}

	osal_kfree(g_overflow_info);
	g_overflow_info = NULL;
}

static void _vi_err_retrig_pre_fe(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num;
	enum sop_isp_fe_chn_num fe_max, fe_chn;

	if (!_is_fe_post_offline(ctx)) {
		/* Online and slice-buffer modes restart through the post tasklet.
		 * It will re-run the VPSS online trigger and pre-FE handshake.
		 */
		_vi_wake_up_post_th(vdev);
		return;
	}

	for (raw_num = ISP_PRERAW0; raw_num < ISP_PRERAW_VIRT0; raw_num++) {
		if (!ctx->csi[raw_num].cfg.is_enable)
			continue;
		if (osal_atomic_read(&vdev->csi[raw_num].err_times) > 30) {
			vi_pr(VI_ERR, "raw_%d too much errors happened\n", raw_num);
			continue;
		}

		vi_pr(VI_WARN, "fe_%d trig retry %d times\n", raw_num, osal_atomic_read(&vdev->csi[raw_num].err_times));

		//yuv sensor offline2sc
		if (ctx->csi[raw_num].cfg.is_yuv_sensor &&
			ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_BYPASS) {
			fe_max = (enum sop_isp_fe_chn_num)ctx->csi[raw_num].cfg.mux_mode;
			for (fe_chn = ISP_FE_CH0; fe_chn <= fe_max; fe_chn++) {
				_isp_yuv_bypass_trigger(vdev, raw_num, fe_chn);
			}
		} else { //rgb senosr or yuv sensor online2sc
			fe_max = ctx->csi[raw_num].cfg.is_hdr_on
				     ? ISP_FE_CH1
				     : ctx->csi[raw_num].cfg.mux_mode;
			for (fe_chn = ISP_FE_CH0; fe_chn <= fe_max; fe_chn++) {
				_pre_hw_enque(vdev, raw_num, fe_chn);
			}
		}
	}
}

static void _vi_buffer_recycle_to_fe(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *b = NULL;
	enum sop_isp_raw raw_num;
	struct isp_queue *post_in_q = &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH0];
	struct isp_queue *post_in_se_q = &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH1];

	if (!_is_fe_post_offline(ctx))
		return;

	if (!ctx->is_hdr_on)
		return;

	while ((b = isp_buf_next(post_in_q)) != NULL) {
		b = isp_buf_remove(post_in_q);
		raw_num = b->raw_num;
		if (b->is_ext == EXTERNAL_BUFFER) {
			isp_raw_dump_vb_queue(vdev, b, true);
		} else {
			isp_buf_queue(&vdev->buf_mgr.pre_fe_out_q[b->raw_num][b->chn_num], b);
		}

		if (osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]) !=
			osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH1])) {
			vi_pr(VI_WARN, "pre_fe_frm_num[%d](%d, %d)\n",
				raw_num, osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]),
				osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH1]));
			osal_atomic_set(&vdev->csi[raw_num].frm_num[ISP_FE_CH1],
				osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]));
		}

		b = isp_buf_remove(post_in_se_q);
		if (!b)
			continue;
		if (b->is_ext == EXTERNAL_BUFFER) {
			isp_raw_dump_vb_queue(vdev, b, false);
		} else {
			isp_buf_queue(&vdev->buf_mgr.pre_fe_out_q[b->raw_num][b->chn_num], b);
		}
	}
}

void _vi_err_handler(struct vi_dev *vdev, const enum sop_isp_raw err_raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num;
	enum sop_isp_fe_chn_num fe_chn;
	int count = 10;
	bool fe_idle, post_idle;
	uint8_t pipe;
	bool rst_vpss = false;
	bool recovery_degraded = false;

	//step 1 : set frm vld = 0
	isp_frm_err_handler(ctx, err_raw_num, 1);

	//step 2 : wait to make sure post and the other fe is done.
	while (--count > 0) {
		if (_is_fe_post_offline(ctx)) {
			fe_idle = post_idle = true;

			for (raw_num = ISP_PRERAW0; raw_num < vdev->chip_ops->preraw_max; raw_num++) {
				if (!ctx->csi[raw_num].cfg.is_enable)
					continue;
				if (osal_atomic_read(&vdev->csi[raw_num].err_times) && count < 5)
					continue;
				for (fe_chn = ISP_FE_CH0; fe_chn < vdev->chip_ops->fe_chn_max; fe_chn++) {
					if (osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[fe_chn]) != ISP_STATE_IDLE) {
						fe_idle = false;
						break;
					}
				}
			}

			if (!(osal_atomic_read(&vdev->postraw_state) == ISP_STATE_IDLE))
				post_idle = false;

			if (fe_idle && post_idle)
				break;

			vi_pr(VI_WARN, "wait fe/be/post idle count(%d) for be_post_online\n", count);
		} else {
			/*onthefly or slicebuf skip wait others fe done */
			break;
		}

		osal_usleep_range(5 * 1000, 10 * 1000);
	}

	//cur post pipe
	pipe = ctx->cfg_info.slot.pipe;

	//If fe/be/post not done;
	if (count == 0) {
		rst_vpss = !ctx->pipe[pipe].cfg.is_offline_scaler;

		vi_pr(VI_ERR, "isp status fe_0(ch0:%d, ch1:%d, ch2:%d, ch3:%d)\n",
				osal_atomic_read(&vdev->csi[ISP_PRERAW0].pre_fe_state[ISP_FE_CH0]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW0].pre_fe_state[ISP_FE_CH1]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW0].pre_fe_state[ISP_FE_CH2]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW0].pre_fe_state[ISP_FE_CH3]));
		vi_pr(VI_ERR, "isp status fe_1(ch0:%d, ch1:%d)\n",
				osal_atomic_read(&vdev->csi[ISP_PRERAW1].pre_fe_state[ISP_FE_CH0]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW1].pre_fe_state[ISP_FE_CH1]));
		vi_pr(VI_ERR, "isp status fe_2(ch0:%d)\n",
				osal_atomic_read(&vdev->csi[ISP_PRERAW2].pre_fe_state[ISP_FE_CH0]));
		vi_pr(VI_ERR, "isp status fe_lite0(ch0:%d, ch1:%d, ch2:%d, ch3:%d)\n",
				osal_atomic_read(&vdev->csi[ISP_PRERAW_LITE0].pre_fe_state[ISP_FE_CH0]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW_LITE0].pre_fe_state[ISP_FE_CH1]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW_LITE0].pre_fe_state[ISP_FE_CH2]),
				osal_atomic_read(&vdev->csi[ISP_PRERAW_LITE0].pre_fe_state[ISP_FE_CH3]));
		vi_pr(VI_ERR, "isp status postraw(%d)\n", osal_atomic_read(&vdev->postraw_state));
	} else {
		rst_vpss = !_is_fe_post_offline(ctx) && !ctx->pipe[pipe].cfg.is_offline_scaler;
	}

	//step 3 : set csibdg sw abort and wait abort done
	for (raw_num = ISP_PRERAW0; raw_num < vdev->chip_ops->preraw_max; raw_num++) {
		if (!ctx->csi[raw_num].cfg.is_enable)
			continue;

		if (isp_frm_err_handler(ctx, raw_num, 3) < 0)
			recovery_degraded = true;
	}

	//step 4 : isp sw reset and vip reset pull up
	isp_frm_err_handler(ctx, err_raw_num, 4);

	//send err cb to vpss if vpss online
	if (rst_vpss) { //VPSS online
		struct vpss_online_err_handle_info err_cb = {0};

		/* VPSS Online error handle */
		err_cb.snr_num = pipe;
		if (_vi_call_cb(E_MODULE_VPSS, VPSS_CB_ONLINE_ERR_HANDLE, &err_cb) != 0) {
			vi_pr(VI_ERR, "VPSS_CB_ONLINE_ERR_HANDLE is failed\n");
		}
	}

	//step 5 : isp sw reset and vip reset pull down
	isp_frm_err_handler(ctx, err_raw_num, 5);

	//step 6 : wait ISP idle
	if (isp_frm_err_handler(ctx, err_raw_num, 6) < 0)
		recovery_degraded = true;

	if (recovery_degraded)
		vi_pr(VI_ERR, "ISP recovery degraded, force sw state idle and retrig\n");

	//step 7 : reset sw state to idle
	for (raw_num = ISP_PRERAW0; raw_num < vdev->chip_ops->preraw_max; raw_num++) {
		osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH0], ISP_STATE_IDLE);
		osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH1], ISP_STATE_IDLE);
		osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH2], ISP_STATE_IDLE);
		osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH3], ISP_STATE_IDLE);
	}
	osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);

	//step 8 : set fbcd dma to hw mode if fbc is on
	if (ctx->is_fbc_on) {
		ispblk_fbc_tnr_hw_mode(ctx);
	}

	//step 9 : reset first frame count
	for (fe_chn = ISP_FE_CH0; fe_chn < vdev->chip_ops->fe_chn_max; fe_chn++) {
		pipe = ctx->csi[err_raw_num].cfg.bind_pipe[fe_chn];
		ctx->pipe[pipe].cfg.first_frm_cnt = 0;
		ctx->pipe[pipe].cfg.first_frm_rst = true;
	}

	//step 10 : show overflow info
	_vi_show_debug_info();

	_vi_buffer_recycle_to_fe(vdev);

	//Let postraw trigger go
	osal_atomic_set(&vdev->isp_err_handle_flag, 0);

	//retrig pre_fe
	_vi_err_retrig_pre_fe(vdev);
}

static bool _vi_error_handler_state_idle(struct vi_dev *vdev)
{
	enum E_VI_TH th_id = E_VI_TH_ERR_HANDLER;

	return osal_atomic_read(&vdev->isp_err_handle_flag) == 0 &&
	       osal_atomic_read(&vdev->isp_err_handler_busy) == 0 &&
	       osal_atomic_read(&vdev->vi_th[th_id].flag) == 0;
}

static bool _vi_error_handler_is_idle(struct vi_dev *vdev)
{
	unsigned long flags;
	bool idle;

	osal_spin_lock_irqsave(&vdev->isp_err_lock, &flags);
	idle = _vi_error_handler_state_idle(vdev);
	osal_spin_unlock_irqrestore(&vdev->isp_err_lock, &flags);

	return idle;
}

static int _vi_error_handler_quiesce(struct vi_dev *vdev)
{
	enum E_VI_TH th_id = E_VI_TH_ERR_HANDLER;
	int count = 100;
	unsigned long flags;

	/* Block new error IRQs before the reverse VENC/VPSS drain. */
	osal_spin_lock_irqsave(&vdev->isp_err_lock, &flags);
	osal_atomic_set(&vdev->isp_err_quiesce_flag, 1);
	osal_spin_unlock_irqrestore(&vdev->isp_err_lock, &flags);

	while (count-- > 0) {
		if (_vi_error_handler_is_idle(vdev))
			break;
		osal_msleep(10);
	}

	if (!_vi_error_handler_is_idle(vdev)) {
		vi_pr(VI_ERR,
			"ISP error handler busy: gate(%d) busy(%d) pending(%d)\n",
			osal_atomic_read(&vdev->isp_err_handle_flag),
			osal_atomic_read(&vdev->isp_err_handler_busy),
			osal_atomic_read(&vdev->vi_th[th_id].flag));
		return -1;
	}

	osal_atomic_set(&vdev->vi_th[th_id].flag, 0);
	return 0;
}

static int _vi_error_handler_resume(struct vi_dev *vdev)
{
	unsigned long flags;
	bool idle;

	osal_spin_lock_irqsave(&vdev->isp_err_lock, &flags);
	idle = _vi_error_handler_state_idle(vdev);
	if (idle)
		osal_atomic_set(&vdev->isp_err_quiesce_flag, 0);
	osal_spin_unlock_irqrestore(&vdev->isp_err_lock, &flags);

	if (!idle) {
		vi_pr(VI_ERR, "ISP error handler not clean before start\n");
		return -1;
	}
	return 0;
}

static int vi_err_wait_cond_func(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;
	enum E_VI_TH th_id = E_VI_TH_ERR_HANDLER;

	return osal_atomic_read(&vdev->vi_th[th_id].flag)
		|| osal_atomic_read(&vdev->vi_th[th_id].exit_flag);
}

static int _vi_err_handler_thread(void *arg)
{
	int ret = 0;
	struct vi_dev *vdev = (struct vi_dev *)arg;
	enum sop_isp_raw err_raw_num = ISP_PRERAW0;
	enum E_VI_TH th_id = E_VI_TH_ERR_HANDLER;
	unsigned long flags;
	bool handle_err;

	while (!osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
		ret = osal_wait_timeout_uninterruptible(&vdev->vi_th[th_id].wq,
							vi_err_wait_cond_func,
							vdev,
							VI_TIMEOUT_MS);

		if (osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
			osal_kthread_exit();
			break;
		}

		if (ret <= 0)
			continue;

		handle_err = false;
		osal_spin_lock_irqsave(&vdev->isp_err_lock, &flags);
		if (osal_atomic_read(&vdev->vi_th[th_id].flag) != 0) {
			err_raw_num = osal_atomic_read(&vdev->vi_th[th_id].flag) - 1;
			osal_atomic_set(&vdev->vi_th[th_id].flag, 0);
			osal_atomic_set(&vdev->isp_err_handler_busy, 1);
			handle_err = true;
		}
		osal_spin_unlock_irqrestore(&vdev->isp_err_lock, &flags);

		if (handle_err) {
			_vi_err_handler(vdev, err_raw_num);

			osal_spin_lock_irqsave(&vdev->isp_err_lock, &flags);
			osal_atomic_set(&vdev->isp_err_handler_busy, 0);
			osal_spin_unlock_irqrestore(&vdev->isp_err_lock, &flags);
		}
	}

	vi_pr(VI_INFO, "%s exit\n", vdev->vi_th[th_id].th_name);
	osal_atomic_set(&vdev->vi_th[th_id].thread_exit, 1);

	return 0;
}

static inline void vi_err_wake_up_th(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_fe_chn_num fe_chn = ISP_FE_CH0;
	enum sop_isp_fe_chn_num fe_max = ctx->csi[raw_num].cfg.is_hdr_on
					? ISP_FE_CH1
					: ctx->csi[raw_num].cfg.mux_mode;
	unsigned long flags;
	bool ignored = false;
	bool handler_running = false;

	//record err_num;
	osal_atomic_inc(&vdev->csi[raw_num].err_times);

	for (fe_chn = ISP_FE_CH0; fe_chn <= fe_max; fe_chn++) {
		vi_pr(VI_WARN, "dbg_0=0x%x, dbg_1=0x%x, dbg_2=0x%x, dbg_3=0x%x\n",
		      ctx->dg_info.bdg_dbg[raw_num].chn_dbg[fe_chn].dbg_0,
		      ctx->dg_info.bdg_dbg[raw_num].chn_dbg[fe_chn].dbg_1,
		      ctx->dg_info.bdg_dbg[raw_num].chn_dbg[fe_chn].dbg_2,
		      ctx->dg_info.bdg_dbg[raw_num].chn_dbg[fe_chn].dbg_3);
	}

	osal_spin_lock_irqsave(&vdev->isp_err_lock, &flags);
	if (osal_atomic_read(&vdev->isp_err_quiesce_flag)) {
		ignored = true;
	} else if (osal_atomic_cmpxchg(&vdev->isp_err_handle_flag, 0, 1) != 0) {
		handler_running = true;
	} else {
		osal_atomic_set(&vdev->vi_th[E_VI_TH_ERR_HANDLER].flag, raw_num + 1);
	}
	osal_spin_unlock_irqrestore(&vdev->isp_err_lock, &flags);

	if (ignored) {
		vi_pr(VI_WARN, "ignore ISP error during stream stop raw(%d)\n",
			raw_num);
		return;
	}

	if (handler_running) {
		vi_pr(VI_WARN, "err_handler running\n");
		return;
	}

	osal_wait_wakeup(&vdev->vi_th[E_VI_TH_ERR_HANDLER].wq);
}

u32 isp_err_chk(struct vi_dev *vdev, struct isp_ctx *ctx, struct isr_decoded *decoded)
{
	u32 ret = 0;
	enum sop_isp_raw raw_num;
	enum sop_isp_fe_chn_num ch;
	u8 i, flags;
	bool chn_active[ISP_FE_CHN_MAX];
	struct _isp_dg_info *dg_info = &ctx->dg_info;
	const struct vi_chip_ops *ops = vdev->chip_ops;

	for (raw_num = ISP_PRERAW0; raw_num < ops->preraw_max; raw_num++) {
		if (!ctx->csi[raw_num].cfg.is_enable)
			continue;

		if (decoded->fifo_overflow[raw_num]) {
			vi_pr(VI_ERR, "CSIBDG_%d fifo overflow\n", raw_num);
			_vi_record_debug_info(ctx);
			dg_info->bdg_dbg[raw_num].bdg_fifo_of_cnt++;
			vi_err_wake_up_th(vdev, raw_num);
			ret = -1;
		}

		if (decoded->frm_size_over_max[raw_num]) {
			vi_pr(VI_ERR, "CSIBDG_%d frm size over max\n", raw_num);
			ret = -1;
		}

		if (decoded->dma_error[raw_num]) {
			if (decoded->axi_err) {
				vi_pr(VI_ERR, "DMA axi error\n");
				ret = -1;
			} else if (decoded->axi_mismatch) {
				vi_pr(VI_ERR, "DMA axi mismatch\n");
				ret = -1;
			} else if (decoded->wdma_buf_full) {
				vi_pr(VI_WARN, "WDMA buffer full\n");
			}

			for (i = 0; i < decoded->wdma_cnt; i++)
				vi_pr(VI_WARN, "wdma%d err 0x%x idle 0x%x\n",
				       i + 1, decoded->wdma_err[i], decoded->wdma_idle[i]);
			for (i = 0; i < decoded->rdma_cnt; i++)
				vi_pr(VI_WARN, "rdma%d err 0x%x idle 0x%x\n",
				       i + 1, decoded->rdma_err[i], decoded->rdma_idle[i]);
		}

		/* Check per-channel width/height errors with channel gating */
		osal_memset(chn_active, 0, sizeof(chn_active));
		chn_active[ISP_FE_CH0] = true;

		if (ctx->csi[raw_num].cfg.is_hdr_on ||
		    ctx->csi[raw_num].cfg.mux_mode > VI_WORK_MODE_1MULTIPLEX)
			chn_active[ISP_FE_CH1] = true;
		if (ctx->csi[raw_num].cfg.mux_mode > VI_WORK_MODE_2MULTIPLEX)
			chn_active[ISP_FE_CH2] = true;
		if (ctx->csi[raw_num].cfg.mux_mode > VI_WORK_MODE_3MULTIPLEX)
			chn_active[ISP_FE_CH3] = true;

		for (ch = ISP_FE_CH0; ch < ops->fe_chn_max; ch++) {
			if (!chn_active[ch])
				continue;

			flags = decoded->chn_err_flags[raw_num][ch];

			if (flags & CHN_ERR_WIDTH_GT) {
				vi_pr(VI_ERR, "CSIBDG_%d CH%d frm width greater than setting(%d)\n",
				      raw_num, ch, ctx->csi[raw_num].cfg.geom.csibdg_width);
				dg_info->bdg_dbg[raw_num].bdg_w_gt_cnt[ch]++;
				vi_err_wake_up_th(vdev, raw_num);
				ret = -1;
			}
			if (flags & CHN_ERR_WIDTH_LS) {
				vi_pr(VI_ERR, "CSIBDG_%d CH%d frm width less than setting(%d)\n",
				      raw_num, ch, ctx->csi[raw_num].cfg.geom.csibdg_width);
				dg_info->bdg_dbg[raw_num].bdg_w_ls_cnt[ch]++;
				vi_err_wake_up_th(vdev, raw_num);
				ret = -1;
			}
			if (flags & CHN_ERR_HEIGHT_GT) {
				vi_pr(VI_ERR, "CSIBDG_%d CH%d frm height greater than setting(%d)\n",
				      raw_num, ch, ctx->csi[raw_num].cfg.geom.csibdg_height);
				dg_info->bdg_dbg[raw_num].bdg_h_gt_cnt[ch]++;
				vi_err_wake_up_th(vdev, raw_num);
				ret = -1;
			}
			if (flags & CHN_ERR_HEIGHT_LS) {
				vi_pr(VI_ERR, "CSIBDG_%d CH%d frm height less than setting(%d)\n",
				      raw_num, ch, ctx->csi[raw_num].cfg.geom.csibdg_height);
				dg_info->bdg_dbg[raw_num].bdg_h_ls_cnt[ch]++;
				vi_err_wake_up_th(vdev, raw_num);
				ret = -1;
			}
		}
	}

	return ret;
}

/*
 * Check if should start drop frame for preraw
 * Handles multi-sensor tuning and buffer overflow conditions
 */
static void _preraw_check_start_drop(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	uint8_t pipe = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	u32 rx_frm_cnt = ctx->csi[raw_num].cfg.frm.rx_frm_cnt;
	u32 rx_ref_frm_num = ctx->csi[raw_num].cfg.frm.rx_ref_frm_num;
	u32 fe_frm_num = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);

	// Multi-sensor tuning drop check
	if ((ctx->is_multi_sensor) && (!ctx->csi[raw_num].cfg.is_yuv_sensor)) {
		pipe = tuning_dis[0] > 0 ? tuning_dis[0] - 1 : 0;
		if ((tuning_dis[0] > 0) && (ctx->pipe[pipe].cfg.bind_raw != raw_num)) {
			vi_pr(VI_DBG, "raw_%d pipe_%d start drop\n", ctx->pipe[pipe].cfg.bind_raw, pipe);
			ctx->csi[raw_num].cfg.is_drop_next_frame = true;
		}
	}

	// Global drop flag or buffer overflow check
	if (osal_atomic_read(&vdev->is_drop) || (rx_frm_cnt && (rx_frm_cnt + rx_ref_frm_num <= fe_frm_num))) {
		ctx->csi[raw_num].cfg.is_drop_next_frame = true;
		vi_pr(VI_DBG, "raw_%d start drop rx_frm_cnt(%d)\n" , raw_num, ctx->csi[raw_num].cfg.frm.rx_frm_cnt);
	}
}

static void isp_post_tasklet(unsigned long data)
{
	struct vi_dev *vdev = (struct vi_dev *)data;
	u32 __wr_save = vi_post_wr_in_post;

	/* cv190x debug: scope register-write trace to the post window.
	 * vi_post_wr_trace is the master enable; mirror it into the window
	 * marker only for the duration of _post_hw_enque so the ISP_WR_*
	 * macros (chip/cv190x/inc/vi_reg.h) log addr+val. Toggle in the
	 * caller so early returns inside _post_hw_enque still restore it.
	 * cv184x macros don't read the marker -> no-op there. */
	vi_post_wr_in_post = vi_post_wr_trace;
	_post_hw_enque(vdev);
	vi_post_wr_in_post = __wr_save;
}

static int vi_preraw_wait_cond_func(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;
	enum E_VI_TH th_id = E_VI_TH_PRERAW;

	return osal_atomic_read(&vdev->vi_th[th_id].flag)
		|| osal_atomic_read(&vdev->vi_th[th_id].exit_flag);
}

static int _vi_preraw_thread(void *arg)
{
	int ret = 0;
	struct vi_dev *vdev = (struct vi_dev *)arg;
	enum sop_isp_raw raw_num = ISP_PRERAW0;
	struct isp_ctx *ctx = &vdev->ctx;
	struct osal_list_head *pos, *temp;
	struct _isp_raw_num_n *n[VI_MAX_LIST_NUM] = {0};
	struct isp_sof_raw_num_q *raw_num_q = &vdev->pre_raw_num_q;
	unsigned long flags;
	u32 enq_num = 0, i = 0;
	u8 pipe = 0;
	enum E_VI_TH th_id = E_VI_TH_PRERAW;

	while (!osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
		ret = osal_wait_timeout_uninterruptible(&vdev->vi_th[th_id].wq,
							vi_preraw_wait_cond_func,
							vdev,
							VI_TIMEOUT_MS);

		if (osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
			osal_kthread_exit();
			break;
		}

		if (ret <= 0)
			continue;

		osal_atomic_set(&vdev->vi_th[th_id].flag, 0);

		osal_spin_lock_irqsave(&raw_num_q->lock, &flags);
		osal_list_for_each_safe(pos, temp, &raw_num_q->list) {
			n[enq_num] = osal_list_entry(pos, struct _isp_raw_num_n, list);
			if (enq_num + 1 >= VI_MAX_LIST_NUM || n[enq_num] == NULL)
				break;
			enq_num++;
		}
		osal_spin_unlock_irqrestore(&raw_num_q->lock, &flags);

		for (i = 0; i < enq_num; i++) {
			if (!n[i])
				continue;
			raw_num = n[i]->raw_num;

			osal_spin_lock_irqsave(&raw_num_q->lock, &flags);
			osal_list_del_init(&n[i]->list);
			--raw_num_q->count;
			osal_kfree(n[i]);
			osal_spin_unlock_irqrestore(&raw_num_q->lock, &flags);

			pipe = ctx->csi[raw_num].cfg.bind_pipe[0];

			if (!ctx->pipe[pipe].cfg.is_enable)
				continue;

			/* rawreplay 无真实 sensor，不走 snr cfg 出队/pre_fe tuning；
			 * 其 postraw 侧 per-frame 更新（含 postraw_tuning_update）由
			 * _post_hw_enque 统一处理，此处只处理非 rawreplay 路径。 */
			if (!ctx->is_rawreplay) {
				_isp_snr_cfg_deq_and_fire(vdev, raw_num, 0);

				pre_fe_tuning_update(&vdev->ctx, raw_num);

				//fe->be->dram->post or on the fly
				if (_is_all_online(ctx) || _is_fe_post_slice(ctx)) {
					postraw_tuning_update(ctx, pipe);
				}
			}

			_preraw_check_start_drop(vdev, raw_num);

			if (ctx->csi[raw_num].cfg.is_drop_next_frame && !ctx->csi[raw_num].cfg.frm.rx_frm_cnt) {
				//if !is_drop_next_frame, set is_drop_next_frame flags false;
				if (_is_drop_next_frame(vdev, raw_num, ISP_FE_CH0))
					osal_atomic_inc(&vdev->csi[raw_num].drop_frm_num);
				else {
					vi_pr(VI_DBG, "raw_%d stop drop\n", raw_num);
					ctx->pipe[pipe].cfg.isp_reset_frm =
						osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]) + 1;
					_clear_drop_frm_info(vdev, raw_num);
				}

				//vi onthefly and vpss online will trigger preraw in post_hw_enque
				if (_is_all_online(ctx) && !ctx->pipe[pipe].cfg.is_offline_scaler)
					continue;

				//TODO raw_num maybe not RAW_)
				if (!ctx->is_rawreplay) {
					isp_trig_whole_preraw(vdev, raw_num);
				}
			}
		}

		enq_num = 0;
	}

	vi_pr(VI_INFO, "%s exit\n", vdev->vi_th[th_id].th_name);
	osal_atomic_set(&vdev->vi_th[th_id].thread_exit, 1);

	return 0;
}

static inline void _vi_wake_up_ai_isp_th(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	enum E_VI_TH th_id = E_VI_TH_AI_ISP;

	osal_atomic_set(&vdev->vi_th[th_id].flag, raw_num + 1);
	osal_wait_wakeup(&vdev->vi_th[th_id].wq);
}

static int vi_ai_isp_wait_cond_func(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;
	enum E_VI_TH th_id = E_VI_TH_AI_ISP;

	return osal_atomic_read(&vdev->vi_th[th_id].flag)
		|| osal_atomic_read(&vdev->vi_th[th_id].exit_flag);
}

static int vi_ai_isp_wait_tpu_cond(const void *param)
{
	osal_atomic *flag = (osal_atomic *)param;

	return (osal_atomic_read(flag) == E_AI_WAKE_TYPE_AI_ISP_TH);
}

static void _isp_ai_isp_handler(struct vi_dev *vdev, const enum sop_isp_raw raw_num)
{
	int ret = 0, timeout = 200;
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t pipe = ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0];
	struct isp_buffer *in_buf = NULL, *out_buf = NULL;
	struct isp_queue *fe_out_q = NULL, *post_in_q = NULL;
	struct vi_ai_isp_info *ai_isp_info = &vdev->isp.pipe[pipe].ai_isp_info;
	enum sop_isp_fe_chn_num fe_chn = ISP_FE_CH0;
	enum sop_isp_fe_chn_num fe_max = ctx->csi[raw_num].cfg.is_hdr_on
					? ISP_FE_CH1
					: ISP_FE_CH0;
	bool is_skip_ai_isp = true;
	u64 frm_num;
	osal_timeval tv;

	while (fe_chn <= fe_max) {
		in_buf = isp_buf_next(&vdev->buf_mgr.pre_ai_isp_in_q[raw_num][fe_chn]);
		if (in_buf == NULL) {
			vi_pr(VI_DBG, "AI_ISP inbuf is empty for raw %d, fe_chn %d\n", raw_num, fe_chn);
			return;
		}

		out_buf = isp_buf_next(&vdev->buf_mgr.pre_ai_isp_out_q[raw_num][fe_chn]);
		if (out_buf == NULL) {
			vi_pr(VI_DBG, "AI_ISP outbuf is empty for raw %d, fe_chn %d\n", raw_num, fe_chn);
			return;
		}

		ai_isp_info->input_addr[fe_chn] = in_buf->addr;
		ai_isp_info->output_addr[fe_chn] = out_buf->addr;
		ai_isp_info->size = in_buf->byr_size;
		fe_chn++;
	}

	if (osal_atomic_read(&ctx->pipe[pipe].cfg.ai_isp_en)) {
		ai_isp_info->vi_pipe = pipe;

		osal_atomic_set(&vdev->csi[raw_num].ai_int_flag, E_AI_WAKE_TYPE_MW);
		osal_wait_wakeup(&vdev->csi[raw_num].ai_wait_q);

		ret = osal_wait_timeout_uninterruptible(&vdev->csi[raw_num].ai_wait_q,
								vi_ai_isp_wait_tpu_cond,
								&vdev->csi[raw_num].ai_int_flag,
								timeout);

		is_skip_ai_isp = ((ret <= 0) || (in_buf->addr == ai_isp_info->output_addr[fe_chn - 1])
					 || !osal_atomic_read(&ctx->pipe[pipe].cfg.ai_isp_en));
	}

	for (fe_chn = ISP_FE_CH0; fe_chn <= fe_max; fe_chn++) {
		fe_out_q = &vdev->buf_mgr.pre_fe_out_q[raw_num][fe_chn];
		post_in_q = (ctx->csi[raw_num].cfg.is_hdr_on)
				? &vdev->buf_mgr.postraw_wdr_in_q[fe_chn]
				: &vdev->buf_mgr.postraw_in_q;

		in_buf = isp_buf_remove(&vdev->buf_mgr.pre_ai_isp_in_q[raw_num][fe_chn]);
		if (in_buf == NULL) {
			vi_pr(VI_ERR, "AI_ISP inbuf is empty for raw %d, fe_chn %d\n", raw_num, fe_chn);
			continue;
		}

		if (is_skip_ai_isp) {
			isp_buf_queue(post_in_q, in_buf);
			vi_pr(VI_DBG, "AI_ISP skip raw %d, fe_chn %d\n", raw_num, fe_chn);
		} else {
			frm_num = in_buf->frm_num;
			tv = in_buf->tv;
			if (in_buf->is_ext == EXTERNAL_BUFFER) {
				osal_kfree(in_buf);
			} else {
				isp_buf_queue(fe_out_q, in_buf);
			}

			out_buf = isp_buf_remove(&vdev->buf_mgr.pre_ai_isp_out_q[raw_num][fe_chn]);
			if (out_buf == NULL) {
				vi_pr(VI_ERR, "AI_ISP outbuf is empty for raw %d, fe_chn %d\n", raw_num, fe_chn);
				continue;
			}
			out_buf->ai_cfg = ctx->csi[raw_num].cfg.ai_cfg;
			out_buf->tv = tv;
			out_buf->frm_num = frm_num;
			isp_buf_queue(post_in_q, out_buf);
		}
	}

	if (ctx->is_rawreplay) {
		osal_atomic_set(&vdev->csi[raw_num].ai_int_flag, E_AI_WAKE_TYPE_NONE);

		if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH0]) == RAWDUMP_START)
			_isp_fe_raw_dump_cfg(vdev, raw_num, ISP_FE_CH0);
	}

	_vi_wake_up_post_th(vdev);
}

static int _vi_ai_isp_handler_thread(void *arg)
{
	int ret = 0;
	enum sop_isp_raw raw_num = ISP_PRERAW0;
	struct vi_dev *vdev = (struct vi_dev *)arg;
	enum E_VI_TH th_id = E_VI_TH_AI_ISP;

	while (!osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
		ret = osal_wait_timeout_uninterruptible(&vdev->vi_th[th_id].wq,
							vi_ai_isp_wait_cond_func,
							vdev,
							VI_TIMEOUT_MS);

		if (osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
			osal_kthread_exit();
			break;
		}

		if (ret <= 0)
			continue;

		raw_num = osal_atomic_read(&vdev->vi_th[th_id].flag) - 1;
		osal_atomic_set(&vdev->vi_th[th_id].flag, 0);

		if (vdev->vi_th[th_id].w_thread && vdev->vi_th[th_id].w_thread->task)
			_isp_ai_isp_handler(vdev, raw_num);
	}

	vi_pr(VI_INFO, "%s exit\n", vdev->vi_th[th_id].th_name);
	osal_atomic_set(&vdev->vi_th[th_id].thread_exit, 1);

	return 0;
}

static int vi_vblank_wait_cond_func(const void *param)
{
	struct vi_dev *vdev = (struct vi_dev *)param;
	enum E_VI_TH th_id = E_VI_TH_VBLANK_HANDLER;

	return osal_atomic_read(&vdev->vi_th[th_id].flag)
		|| osal_atomic_read(&vdev->vi_th[th_id].exit_flag);
}

static int _vi_vblank_handler_thread(void *arg)
{
	int ret = 0;
	struct vi_dev *vdev = (struct vi_dev *)arg;
	enum sop_isp_raw raw_num = ISP_PRERAW0;
	enum E_VI_TH th_id = E_VI_TH_VBLANK_HANDLER;

	while (!osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
		ret = osal_wait_timeout_uninterruptible(&vdev->vi_th[th_id].wq,
							vi_vblank_wait_cond_func,
							vdev,
							VI_TIMEOUT_MS);

		if (osal_atomic_read(&vdev->vi_th[th_id].exit_flag)) {
			osal_kthread_exit();
			break;
		}

		if (ret <= 0)
			continue;

		raw_num = osal_atomic_read(&vdev->vi_th[th_id].flag) - 1;

		osal_atomic_set(&vdev->vi_th[th_id].flag, 0);

		if (vdev->vi_th[th_id].w_thread && vdev->vi_th[th_id].w_thread->task)
			_isp_snr_cfg_deq_and_fire(vdev, raw_num, 1);
	}

	vi_pr(VI_INFO, "%s exit\n", vdev->vi_th[th_id].th_name);
	osal_atomic_set(&vdev->vi_th[th_id].thread_exit, 1);

	return 0;
}

static inline void _vi_wake_up_vblank_th(struct vi_dev *vdev, const enum sop_isp_raw raw_num)
{
	enum E_VI_TH th_id = E_VI_TH_VBLANK_HANDLER;

	osal_atomic_set(&vdev->vi_th[th_id].flag, raw_num + 1);
	osal_wait_wakeup(&vdev->vi_th[th_id].wq);
}

static void _isp_yuv_online_handler(struct vi_dev *vdev, const enum sop_isp_raw raw_num, const u8 hw_chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;

	if (_is_fe_post_offline(ctx)) { //fe->dram->post
		struct isp_buffer *b = NULL;
		struct isp_queue *fe_out_q, *post_in_q;

		fe_out_q = &vdev->buf_mgr.pre_fe_out_q[raw_num][hw_chn_num];
		post_in_q = &vdev->buf_mgr.postraw_in_q;

		b = isp_buf_remove(fe_out_q);
		if (b == NULL) {
			vi_pr(VI_DBG, "YUV_ISP Pre_fe_%d chn_num_%d outbuf is empty\n", raw_num, hw_chn_num);
			return;
		}

		b->crop.x = 0;
		b->crop.y = 0;
		b->crop.w = ctx->csi[raw_num].cfg.geom.crop[hw_chn_num].w;
		b->crop.h = ctx->csi[raw_num].cfg.geom.crop[hw_chn_num].h;
		b->raw_num = raw_num;
		b->pipe = vi_get_pipe_by_raw_chn(ctx, raw_num, hw_chn_num);
		osal_gettimeofday(&b->tv);

		isp_buf_queue(post_in_q, b);

		osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[hw_chn_num], ISP_STATE_IDLE);

		vi_pr(VI_DBG, "YUV fe->dram->yuv raw_num=%d frame number=%d out buf_addr=0x%llx\n",
			  raw_num, osal_atomic_read(&vdev->csi[raw_num].frm_num[hw_chn_num]), b->addr);

		_vi_wake_up_post_th(vdev);
		_vi_wake_up_vblank_th(vdev, raw_num);

		if (!ctx->is_rawreplay) {
			_pre_hw_enque(vdev, raw_num, hw_chn_num);
		}
	}
}

static void _vi_wake_up_event_th(struct vi_dev *vdev, const u8 pipe)
{
	enum E_VI_TH th_id = E_VI_TH_EVENT_HANDLER;

	if (!osal_atomic_read(&vdev->stream.isp_streamon[pipe]))
		return;

	osal_atomic_set(&vdev->vi_th[th_id].flag, pipe + 1);
	osal_wait_wakeup(&vdev->vi_th[th_id].wq);
}

static void _isp_bypass_handler(struct vi_dev *vdev, const enum sop_isp_raw raw_num, const u8 hw_chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	u8 pipe = ctx->csi[raw_num].cfg.bind_pipe[hw_chn_num];
	u8 chn = 0;
	osal_timeval osal_tv;

	osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[hw_chn_num], ISP_STATE_IDLE);

	sop_isp_rdy_buf_remove(&vdev->isp.pipe[pipe].qbuf_q[chn]);

	osal_gettimeofday(&osal_tv);
	sop_isp_dqbuf_list(vdev, osal_atomic_read(&vdev->csi[raw_num].frm_num[hw_chn_num]),
			   pipe, chn, osal_tv);

	_vi_wake_up_event_th(vdev, pipe);

	_isp_yuv_bypass_trigger(vdev, raw_num, hw_chn_num);
}

static void _isp_sof_handler(struct vi_dev *vdev, const enum sop_isp_raw raw_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct _isp_dqbuf_n *n = NULL;
	struct isp_buf_q *dq_q = &vdev->buf_mgr.dqbuf_q;
	unsigned long flags;

	if (osal_atomic_read(&vdev->stream.csi_streamon[raw_num]) == 0)
		return;

	if (!(_is_fe_post_slice(ctx)) || ctx->csi[raw_num].cfg.is_drop_next_frame)
		_vi_wake_up_preraw_th(vdev, raw_num);

	_vi_wake_up_post_th(vdev);

	osal_spin_lock_irqsave(&dq_q->lock, &flags);
	if (!osal_list_empty(&dq_q->list)) {
		n = osal_list_first_entry(&dq_q->list, struct _isp_dqbuf_n, list);
		_vi_wake_up_event_th(vdev, n->pipe_id);
	}
	osal_spin_unlock_irqrestore(&dq_q->lock, &flags);

	isp_sync_task_process(raw_num);

	vi_event_queue(vdev, VI_EVENT_PRE0_SOF + ctx->csi[raw_num].cfg.bind_pipe[ISP_FE_CH0],
						osal_atomic_read(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]));
}

/*call by fe done*/
static enum sop_isp_raw _convert_cur_rtn_next(
	struct isp_ctx *ctx,
	enum sop_isp_raw raw_num,
	enum sop_isp_raw *cur_raw)
{
	u8 cur_idx = 0;
	u8 next_idx = 0;
	enum sop_isp_raw next_raw = raw_num;
	struct _csi_switch_info *info = &ctx->csi[raw_num].cfg.switch_info;

	if (!ctx->csi[raw_num].cfg.is_mux_dev) {
		*cur_raw = raw_num;
		return raw_num;
	}

	cur_idx = info->cur_idx;
	*cur_raw = info->snr_arr[cur_idx].cur_raw;

	next_idx = (cur_idx + 1) % info->cur_nums;
	next_raw = info->snr_arr[next_idx].cur_raw;

	return next_raw;
}

static void _mux_dev_cfg_gpio(struct isp_ctx *ctx, const enum sop_isp_raw raw_num)
{
	u8 i = 0;
	u8 next_idx = 0;
	struct csi_gpio *gpio = NULL;
	void *handle = NULL;
	struct _csi_switch_info *info = &ctx->csi[raw_num].cfg.switch_info;
	enum sop_isp_raw next_raw = raw_num;

	if (!ctx->csi[raw_num].cfg.is_mux_dev)
		return;

	next_idx = (info->cur_idx + 1) % info->cur_nums;
	next_raw = info->snr_arr[next_idx].cur_raw;

	for (i = 0; i < VI_MAX_DEV_SWITCH_DEPTH; i++) {
		handle = info->snr_arr[0].gpio[i].handle;
		gpio = &info->snr_arr[next_idx].gpio[i];
		if (!gpio->enable)
			continue;
		vi_misc_gpio_set_value(&handle, gpio->port, gpio->pin, gpio->pol);
		vi_pr(VI_DBG, "next_idx(%d), next_raw(%d) pin(%d,%d), pol(%d)\n",
				next_idx, next_raw, gpio->port, gpio->pin, gpio->pol);
	}

	info->pre_idx = info->cur_idx;
	info->cur_idx = next_idx;
	ispblk_csibdg_crop_update(ctx, next_raw, false);
	ispblk_csibdg_update_size(ctx, next_raw);
	ispblk_csibdg_wdma_crop_config(ctx, next_raw, ctx->csi[next_raw].cfg.geom.crop[ISP_FE_CH0], true);
}

static inline void _isp_pre_fe_done_handler(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const enum sop_isp_fe_chn_num chn_num)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw cur_raw = raw_num;
	enum sop_isp_raw next_raw = raw_num;
	bool trigger = false;

	next_raw = _convert_cur_rtn_next(ctx, raw_num, &cur_raw);

	osal_atomic_inc(&vdev->csi[cur_raw].frm_num[chn_num]);

	ispblk_csibdg_reset(ctx, raw_num);

	//reset error times when fe_done
	if (osal_atomic_read(&vdev->csi[raw_num].err_times)) {
		osal_atomic_set(&vdev->csi[raw_num].err_times, 0);
	}

	if (ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_BYPASS) {
		_isp_bypass_handler(vdev, cur_raw, chn_num);
		vi_pr(VI_INFO, "pre_fe_%d bypass done chn_num=%d frm_num=%d\n",
					cur_raw, chn_num, osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]));
		return;
	} else if (ctx->csi[cur_raw].cfg.is_yuv_sensor) {
		vi_pr(VI_INFO, "pre_fe_%d yuv online scene(%d) done chn_num=%d frm_num=%d\n",
					cur_raw, ctx->csi[cur_raw].cfg.scene_mode,
					chn_num, osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]));
		_isp_yuv_online_handler(vdev, cur_raw, chn_num);
		return;
	}

	vi_pr(VI_INFO, "pre_fe_%d frm_done chn_num=%d frm_num=%d\n",
			cur_raw, chn_num, osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]));

	if (_is_fe_post_slice(ctx) || _is_all_online(ctx)) { //fe->slice->post or on the fly mode
		if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_DONE) {
			struct isp_buffer *b = NULL;
			struct isp_queue *fe_out_q = &vdev->csi[cur_raw].raw_dump.buf_q[chn_num];
			struct isp_queue *raw_d_q = &vdev->csi[cur_raw].raw_dump.buf_dq[chn_num];
			u32 x, y, w, h, dmaid;

			if (ctx->csi[cur_raw].cfg.geom.rawdump_crop[chn_num].w &&
				ctx->csi[cur_raw].cfg.geom.rawdump_crop[chn_num].h) {
				x = ctx->csi[cur_raw].cfg.geom.rawdump_crop[chn_num].x;
				y = ctx->csi[cur_raw].cfg.geom.rawdump_crop[chn_num].y;
				w = ctx->csi[cur_raw].cfg.geom.rawdump_crop[chn_num].w;
				h = ctx->csi[cur_raw].cfg.geom.rawdump_crop[chn_num].h;
			} else {
				x = 0;
				y = 0;
				w = ctx->csi[cur_raw].cfg.geom.crop[chn_num].w;
				h = ctx->csi[cur_raw].cfg.geom.crop[chn_num].h;
			}

			dmaid = csibdg_dma_find_hwid(raw_num, chn_num);

			if (chn_num == ISP_FE_CH0)
				osal_atomic_inc(&vdev->csi[cur_raw].dump_frm_num);

			ispblk_csidbg_dma_wr_en(ctx, raw_num, chn_num, 0);
			if (vdev->chip_ops->fe_raw_dump_resume)
				vdev->chip_ops->fe_raw_dump_resume(ctx, cur_raw, chn_num);

			b = isp_buf_remove(fe_out_q);
			if (b == NULL) {
				vi_pr(VI_ERR, "Pre_fe_%d chn_num_%d outbuf is empty\n", cur_raw, chn_num);
				return;
			}

			osal_gettimeofday(&b->tv);
			b->crop.x = x;
			b->crop.y = y;
			b->crop.w = w;
			b->crop.h = h;
			b->byr_size = ispblk_dma_get_size(ctx,
							  vi_get_pipe_by_raw_chn(ctx, cur_raw, chn_num),
							  dmaid, w, h, ctx->csi[cur_raw].cfg.is_dpcm_on);
			b->frm_num = osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]);
			b->pipe = vi_get_pipe_by_raw_chn(ctx, cur_raw, chn_num);

			isp_buf_queue(raw_d_q, b);
		}
	} else if (_is_fe_post_offline(ctx)) { //fe->dram->be->post
		struct isp_buffer *b = NULL, *b_dup = NULL;
		struct isp_queue *fe_out_q, *post_in_q, *dst_q;
		struct vb_s *vb = NULL;

		fe_out_q = &vdev->buf_mgr.pre_fe_out_q[raw_num][chn_num];
		post_in_q = (ctx->csi[cur_raw].cfg.is_hdr_on) ? &vdev->buf_mgr.postraw_wdr_in_q[chn_num]
								   : &vdev->buf_mgr.postraw_in_q;

		if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_DONE)
			fe_out_q = &vdev->csi[cur_raw].raw_dump.buf_q[chn_num];

		b = isp_buf_remove(fe_out_q);
		if (b == NULL) {
			vi_pr(VI_ERR, "Pre_fe_%d chn_num_%d outbuf is empty\n", cur_raw, chn_num);
			return;
		}

		osal_gettimeofday(&b->tv);
		b->pipe = vi_get_pipe_by_raw_chn(ctx, cur_raw, chn_num);

		if (ctx->csi[cur_raw].cfg.is_ai_isp) {
			post_in_q = &vdev->buf_mgr.pre_ai_isp_in_q[cur_raw][chn_num];
			b->ai_cfg = ctx->csi[cur_raw].cfg.ai_cfg;
		} else {
			b->ai_cfg.is_raw_planar = false;
		}

		if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_DONE) {
			u32 w = ctx->csi[cur_raw].cfg.geom.crop[chn_num].w;
			u32 h = ctx->csi[cur_raw].cfg.geom.crop[chn_num].h;
			u32 dmaid = csibdg_dma_find_hwid(raw_num, chn_num);

			if (chn_num == ISP_FE_CH0)
				osal_atomic_inc(&vdev->csi[cur_raw].dump_frm_num);

			b->crop.x = 0;
			b->crop.y = 0;
			b->crop.w = w;
			b->crop.h = h;
			b->byr_size = ispblk_dma_get_size(ctx,
							  vi_get_pipe_by_raw_chn(ctx, cur_raw, chn_num),
							  dmaid, w, h, ctx->csi[cur_raw].cfg.is_dpcm_on);
			b->frm_num = osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]);

			if (vdev->chip_ops->fe_raw_dump_resume)
				vdev->chip_ops->fe_raw_dump_resume(ctx, cur_raw, chn_num);

			if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.isp_smooth_raw_dump_en) != SMOOTH_RAWDUMP_STOP) {
				b_dup = osal_kzalloc(sizeof(struct isp_buffer), OSAL_GFP_ATOMIC);
			}

			if (b_dup) {
				*b_dup = *b;
				b_dup->is_ext = EXTERNAL_BUFFER;
				vb = (struct vb_s *)(uintptr_t)b->vb_blk;
				osal_atomic_inc_return(&vb->usr_cnt);
				osal_atomic_set(&vb->mod_ids, BIT(ID_ISP));
				isp_buf_queue(post_in_q, b_dup);
			}

			dst_q = &vdev->csi[cur_raw].raw_dump.buf_dq[chn_num];
		} else {
			dst_q = post_in_q;
		}

		if (!osal_atomic_read(&vdev->stream.isp_streamon[b->pipe]))
			dst_q = fe_out_q;

		isp_buf_queue(dst_q, b);
	}

	osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[chn_num], ISP_STATE_IDLE);

	if (vdev->chip_ops->pre_fe_sts_buf_swap) {
		vdev->chip_ops->pre_fe_sts_buf_swap(ctx, next_raw, chn_num);
	}

	if (ctx->csi[cur_raw].cfg.is_hdr_on) {
		trigger = (osal_atomic_read(&vdev->csi[cur_raw].frm_num[ISP_FE_CH0]) ==
				osal_atomic_read(&vdev->csi[cur_raw].frm_num[ISP_FE_CH1]));
	} else
		trigger = true;

	if (trigger) {
		vi_event_queue(vdev, VI_EVENT_PRE0_EOF + vi_get_pipe_by_raw_chn(ctx, cur_raw, chn_num),
				osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]));

		_vi_wake_up_vblank_th(vdev, cur_raw);

		if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.raw_dump_en[chn_num]) == RAWDUMP_DONE) {
			_isp_raw_dump_chk(vdev, cur_raw, osal_atomic_read(&vdev->csi[cur_raw].frm_num[chn_num]));
		}

		if (_is_fe_post_offline(ctx)) {
			if (ctx->csi[cur_raw].cfg.is_ai_isp)
				_vi_wake_up_ai_isp_th(vdev, cur_raw);
			else
				_vi_wake_up_post_th(vdev);
		}

	}

	if (_is_fe_post_offline(ctx) && !ctx->is_rawreplay) {
		_mux_dev_cfg_gpio(ctx, raw_num);
		_pre_hw_enque(vdev, next_raw, chn_num);
		vi_pr(VI_INFO, "fe->dram->be->post trigger raw_num=%d\n", next_raw);
	}
}

static void _isp_postraw_shaw_done_handler(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;

	if (_is_fe_post_slice(ctx)) {
		vi_pr(VI_INFO, "postraw shaw done\n");
		_vi_wake_up_preraw_th(vdev, ctx->cfg_info.slot.raw_num);
	}
}

static void _isp_postraw_update_status(struct vi_dev *vdev, const uint8_t pipe)
{
	struct isp_ctx *ctx = &vdev->ctx;
	u32 cost_time = vi_perf_post_cost_time(pipe, E_POST_TYPE_SW);
	u32 hw_cost_time = vi_perf_post_cost_time(pipe, E_POST_TYPE_HW);

	if (osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) <= 1)
		return;

	if (vdev->chip_ops->tile_ops && ctx->pipe[pipe].hw_param.tile_num > 1) {
		/* tile mode: sw/hw trig 时间戳每 tile 均被覆盖, 单对时间戳差值
		 * 只反映末 tile; 帧耗时取各 tile 之和(sw: 入队起算, hw: 触发起算) */
		hw_cost_time = vi_perf_post_tile_cost_sum(pipe, ctx->pipe[pipe].hw_param.tile_num, true);
		cost_time = vi_perf_post_tile_cost_sum(pipe, ctx->pipe[pipe].hw_param.tile_num, false);
	}

	vdev->isp.pipe[pipe].hw_status.max_cost_time = MAX(vdev->isp.pipe[pipe].hw_status.max_cost_time, cost_time);
	vdev->isp.pipe[pipe].hw_status.cost_time = cost_time;
	vdev->isp.pipe[pipe].hw_status.hw_max_cost_time = MAX(vdev->isp.pipe[pipe].hw_status.hw_max_cost_time, hw_cost_time);
	vdev->isp.pipe[pipe].hw_status.hw_cost_time = hw_cost_time;
	vdev->isp.pipe[pipe].hw_status.hw_post_trig_cnt = vi_perf_post_trig_cnt(pipe);
}

static void _isp_postraw_done_handler(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ctx->cfg_info.slot.raw_num;
	enum sop_isp_raw phy_raw, next_raw;
	enum sop_isp_fe_chn_num chn_num = ctx->cfg_info.slot.chn_num;
	uint8_t pipe = ctx->cfg_info.slot.pipe;

	if (_isp_clk_dynamic_en(vdev, false) < 0)
		return;

	osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);

	/* tile mode: 每 tile 完成后递增, 最后一 tile 才计帧 */
	if (vdev->chip_ops->tile_ops && ctx->pipe[pipe].hw_param.tile_num > 1) {
		vi_record_post_tile_end(vdev, pipe, ctx->pipe[pipe].tile_idx);

		if (++ctx->pipe[pipe].tile_idx < ctx->pipe[pipe].hw_param.tile_num) {
			vi_pr(VI_INFO, "Raw_%d Postraw_%d tile_%d_done frm_num=%d\n",
					raw_num, pipe, ctx->pipe[pipe].tile_idx,
					osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
			_vi_wake_up_post_th(vdev);
			return;
		}
		ctx->pipe[pipe].tile_idx = 0;
	} else {
		vi_record_post_end(vdev, pipe);
	}

	++ctx->pipe[pipe].cfg.first_frm_cnt;
	osal_atomic_inc(&vdev->isp.pipe[pipe].frm_num);

	vi_pr(VI_INFO, "Raw_%d Postraw_%d frm_done frm_num=%d\n", raw_num, pipe, osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));

	if (ctx->pipe[pipe].cfg.scene_mode == ISP_SCENE_ISP)
		vi_debug_frame_done(vdev, pipe);

	if (_is_fe_post_offline(ctx)) { //fe->dram->post
		/* rawreplay 构造的 EXTERNAL_BUFFER 与 AI-ISP 输出一样走
		 * isp_raw_dump_vb_queue 回收（vb_release_block + kfree），
		 * 故不再按 is_rawreplay 排除。 */
		struct isp_queue *post_in_le_q = ctx->cfg_info.is_hdr_on
						? &vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH0]
						: &vdev->buf_mgr.postraw_in_q;
		struct isp_queue *pre_out_le_q = NULL, *pre_out_se_q = NULL;
		struct isp_buffer *b = NULL;

		b = isp_buf_remove(post_in_le_q);
		if (b == NULL) {
			vi_pr(VI_ERR, "post_in_le_q is empty 0x%p\n", post_in_le_q);
			return;
		}
		if (b->raw_num >= vdev->chip_ops->preraw_max) {
			vi_pr(VI_ERR, "buf raw_num_%d is wrong\n", b->raw_num);
			return;
		}
		raw_num = b->raw_num;
		pipe = b->pipe;
		chn_num = b->chn_num;

		if (b->source == PRE_FE) {
			pre_out_le_q = &vdev->buf_mgr.pre_fe_out_q[raw_num][ISP_FE_CH0];
			pre_out_se_q = &vdev->buf_mgr.pre_fe_out_q[raw_num][ISP_FE_CH1];
		} else {
			pre_out_le_q = &vdev->buf_mgr.pre_ai_isp_out_q[raw_num][ISP_FE_CH0];
			pre_out_se_q = &vdev->buf_mgr.pre_ai_isp_out_q[raw_num][ISP_FE_CH1];
		}

		if (b->is_ext == EXTERNAL_BUFFER)
			isp_raw_dump_vb_queue(vdev, b, true);
		else
			isp_buf_queue(pre_out_le_q, b);

		if (ctx->pipe[pipe].cfg.is_hdr_on) {
			b = isp_buf_remove(&vdev->buf_mgr.postraw_wdr_in_q[ISP_FE_CH1]);
			if (b == NULL) {
				vi_pr(VI_ERR, "[ERROR] post_in_se_q is empty\n");
				return;
			}

			if (b->is_ext == EXTERNAL_BUFFER)
				isp_raw_dump_vb_queue(vdev, b, false);
			else
				isp_buf_queue(pre_out_se_q, b);
		}
	} else if (_is_all_online(ctx) || (_is_fe_post_slice(ctx))) {
		vdev->chip_ops->post_dma_update(&vdev->ctx, pipe,
						osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
		//Update postraw stt gms/ae/hist_edge_v dma size/addr
		vdev->chip_ops->post_sts_buf_swap(ctx, pipe);

		//Change post done flag to be true
		if (_is_fe_post_slice(ctx))
			osal_atomic_set(&ctx->is_post_done, 1);

		osal_gettimeofday(&ctx->pipe[pipe].cfg.tv);
	}

	ctx->pipe[pipe].cfg.cnr_pre_scale_shift = ctx->pipe[pipe].cfg.cnr_cur_scale_shift;
	ctx->pipe[pipe].cfg.cnr_cur_scale_shift = ctx->pipe[pipe].cfg.cnr_scale_shift;

	_isp_postraw_update_status(vdev, pipe);

	if (!ctx->is_rawreplay) {
		_vi_wake_up_post_th(vdev);

		if (_is_fe_post_offline(ctx)) {
			phy_raw = find_phy_raw_num(ctx, raw_num);
			/*why use cur_raw but not next raw, because we swap idx at fe_done*/
			_convert_cur_rtn_next(ctx, phy_raw, &next_raw);
			isp_trig_whole_preraw(vdev, next_raw);
		}
	}

	if (!ctx->pipe[pipe].cfg.is_yuv_sensor ||
		ctx->pipe[pipe].cfg.scene_mode != ISP_SCENE_ONLINE) { //ISP team no need yuv post done
		vi_event_queue(vdev, VI_EVENT_POST0_EOF + pipe, osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
	}

	if (ctx->pipe[pipe].cfg.chn_enable) {
		sop_isp_dqbuf_list(vdev, osal_atomic_read(&vdev->isp.pipe[pipe].frm_num), pipe, chn_num, ctx->pipe[pipe].cfg.tv);
		_vi_wake_up_event_th(vdev, pipe);

		if (ctx->pipe[pipe].cfg.is_offline_scaler) {
			//bypass mode
			if (osal_atomic_read(&vdev->isp.pipe[pipe].frm_num) <= ctx->pipe[pipe].cfg.bypass_num)
				return;

			sop_isp_rdy_buf_remove(&vdev->isp.pipe[pipe].qbuf_q[chn_num]);
		}
	}
}

static void _isp_cmdq_done_chk(struct vi_dev *vdev, const u32 cmdq_intr)
{
	uintptr_t cmdq = isp_get_cmdq_base(&vdev->ctx);

	if (cmdq_intr & BIT(0)) {
		u8 cmdq_intr_stat = cmdq_intr_status(cmdq);

		vi_pr(VI_INFO, "cmdq_intr 0x%08x\n", cmdq_intr_stat);
		cmdq_intr_clr(cmdq, cmdq_intr_stat);
	}
}

static void _isp_csibdg_lite_frame_start_chk(struct vi_dev *vdev,
					     const enum sop_isp_raw raw_num,
					     const u8 *frame_start)
{
	if (frame_start[ISP_FE_CH0]) {
		vi_record_sof_perf(vdev, raw_num, ISP_FE_CH0);
		osal_atomic_inc(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]);
		vi_pr(VI_INFO, "csibgd_lite_%d sof chn_num=%d frm_num=%d\n",
			raw_num - ISP_PRERAW_LITE0, ISP_FE_CH0,
			osal_atomic_read(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH0]));
	}

	if (frame_start[ISP_FE_CH1])
		osal_atomic_inc(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH1]);

	if (frame_start[ISP_FE_CH2])
		osal_atomic_inc(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH2]);

	if (frame_start[ISP_FE_CH3])
		osal_atomic_inc(&vdev->csi[raw_num].sof_cnt[ISP_FE_CH3]);
}

static void _isp_csibdg_lite_frame_done_chk(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const u8 *frame_done)
{
	if (frame_done[ISP_FE_CH0]) {
		vi_record_fe_perf(vdev, raw_num, ISP_FE_CH0);
		osal_atomic_inc(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH0);
	}

	if (frame_done[ISP_FE_CH1]) {
		osal_atomic_inc(&vdev->csi[raw_num].frm_num[ISP_FE_CH1]);
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH1);
	}

	if (frame_done[ISP_FE_CH2]) {
		osal_atomic_inc(&vdev->csi[raw_num].frm_num[ISP_FE_CH2]);
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH2);
	}

	if (frame_done[ISP_FE_CH3]) {
		osal_atomic_inc(&vdev->csi[raw_num].frm_num[ISP_FE_CH3]);
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH3);
	}
}

static void _isp_csibdg_line_cnt_done_chk(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const u8 *line_done)
{
	if (line_done[ISP_FE_CH0])
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH0);

	if (line_done[ISP_FE_CH1])
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH1);

	if (line_done[ISP_FE_CH2])
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH2);

	if (line_done[ISP_FE_CH3])
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH3);
}

static void _isp_pre_fe_frame_start_chk(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const u8 frame_start)
{
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw cur_raw;

	_convert_cur_rtn_next(ctx, raw_num, &cur_raw);

	if (frame_start & BIT(0)) {
		vi_record_sof_perf(vdev, cur_raw, ISP_FE_CH0);

		if (!ctx->is_rawreplay)
			osal_atomic_inc(&vdev->csi[cur_raw].sof_cnt[ISP_FE_CH0]);

		vi_pr(VI_INFO, "pre_fe_%d sof chn_num=%d frm_num=%d\n",
			cur_raw, ISP_FE_CH0, osal_atomic_read(&vdev->csi[cur_raw].sof_cnt[ISP_FE_CH0]));

		if (ctx->csi[cur_raw].cfg.is_yuv_sensor) { //YUV sensor
			if (ctx->csi[cur_raw].cfg.scene_mode == ISP_SCENE_ISP) {
				_vi_wake_up_post_th(vdev);
			}
		} else { //RGB sensor
			if (!ctx->is_rawreplay) {
				_isp_sof_handler(vdev, cur_raw);
			}
		}

		if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.raw_dump_en[ISP_FE_CH0]) == RAWDUMP_PREPARE_DONE)
			osal_atomic_set(&vdev->csi[cur_raw].raw_dump.raw_dump_en[ISP_FE_CH0], RAWDUMP_DONE);
	}

	if (frame_start & BIT(1)) {
		osal_atomic_inc(&vdev->csi[cur_raw].sof_cnt[ISP_FE_CH1]);
		if (osal_atomic_read(&vdev->csi[cur_raw].raw_dump.raw_dump_en[ISP_FE_CH1]) == RAWDUMP_PREPARE_DONE)
			osal_atomic_set(&vdev->csi[cur_raw].raw_dump.raw_dump_en[ISP_FE_CH1], RAWDUMP_DONE);
	}

	if (frame_start & BIT(2))
		osal_atomic_inc(&vdev->csi[cur_raw].sof_cnt[ISP_FE_CH2]);

	if (frame_start & BIT(3))
		osal_atomic_inc(&vdev->csi[cur_raw].sof_cnt[ISP_FE_CH3]);
}

static void _isp_pre_fe_frame_done_chk(
	struct vi_dev *vdev,
	const enum sop_isp_raw raw_num,
	const u8 frame_done)
{
	//struct isp_ctx *ctx = &vdev->ctx;

	//for mux device, we need to check the frame done by csibdg
	//if (ctx->csi[raw_num].cfg.is_mux_dev)
	//	return;

	if (frame_done & BIT(0)) {
		vi_record_fe_perf(vdev, raw_num, ISP_FE_CH0);

		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH0);
	}

	if (frame_done & BIT(1)) {
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH1);
	}

	if (frame_done & BIT(2)) {
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH2);
	}

	if (frame_done & BIT(3)) {
		_isp_pre_fe_done_handler(vdev, raw_num, ISP_FE_CH3);
	}
}

static void _isp_postraw_shadow_done_chk(
	struct vi_dev *vdev,
	const u8 shadow_done)
{
	if (shadow_done)
		_isp_postraw_shaw_done_handler(vdev);
}

static void _isp_postraw_frame_done_chk(
	struct vi_dev *vdev,
	const u8 frame_done)
{
	if (frame_done)
		_isp_postraw_done_handler(vdev);
}

void vi_irq_handler(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	const struct vi_chip_ops *ops = vdev->chip_ops;
	struct isr_decoded decoded;
	enum sop_isp_raw raw_num;

	ops->isr_decode(ctx, &decoded);

	vi_perf_record_dump();

	isp_err_chk(vdev, ctx, &decoded);

	for (raw_num = ISP_PRERAW0; raw_num < ops->preraw_max; raw_num++) {
		if (!ctx->csi[raw_num].cfg.is_enable)
			continue;

		if (ctx->csi[raw_num].cfg.is_bt_demux) {
			_isp_csibdg_lite_frame_start_chk(vdev, raw_num, decoded.lite_frame_start[raw_num]);
			_isp_csibdg_lite_frame_done_chk(vdev, raw_num, decoded.lite_frame_done[raw_num]);
		}

		if (ctx->csi[raw_num].cfg.is_mux_dev && 0)
			_isp_csibdg_line_cnt_done_chk(vdev, raw_num, decoded.line_cnt_done[raw_num]);
	}

	_isp_cmdq_done_chk(vdev, decoded.cmdq_int);

	for (raw_num = ISP_PRERAW0; raw_num < ops->preraw_max; raw_num++)
		_isp_pre_fe_frame_start_chk(vdev, raw_num, decoded.frame_start[raw_num]);

	for (raw_num = ISP_PRERAW0; raw_num < ops->preraw_max; raw_num++)
		_isp_pre_fe_frame_done_chk(vdev, raw_num, decoded.frame_done[raw_num]);

	_isp_postraw_shadow_done_chk(vdev, decoded.shaw_done_post);
	_isp_postraw_frame_done_chk(vdev, decoded.frame_done_post);
}

int vi_update_ldc_mesh(struct vi_dev *vdev,
			       vi_pipe pipe,
			       vi_chn chn,
			       const vi_ldc_attr_s *ldc_attr,
			       u64 paddr)
{
	struct gdc_mesh *pmesh = &vdev->isp.pipe[pipe].mesh[chn];
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);

	osal_mutex_lock(&pmesh->lock);
	pmesh->paddr = paddr;
	pmesh->vaddr = NULL;

	vi_ctx->pipe[pipe].chn[chn].ldc_attr = *ldc_attr;
	osal_mutex_unlock(&pmesh->lock);

	vi_pr(VI_DBG, "Pipe(%d) Chn(%d) mesh base(0x%llx)\n", pipe, chn, (unsigned long long)paddr);
	vi_pr(VI_DBG, "enable=%d, apect=%d, xyratio=%d, xoffset=%d, yoffset=%d, ratio=%d, rotation=%d\n",
			ldc_attr->enable, ldc_attr->attr.aspect,
			ldc_attr->attr.x_ratio, ldc_attr->attr.center_x_offset,
			ldc_attr->attr.center_y_offset, ldc_attr->attr.distortion_ratio,
			ldc_attr->attr.rotation);
	return 0;
}

static int vi_queue_setup(struct vi_dev *vdev, uint8_t pipe)
{
	int ret = 0, i = 0, j = 0;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	mmf_chn_s mmf_chn = {.mod_id = ID_VI, .dev_id = pipe, .chn_id = VI_CHN0};
	int num_buffers = vi_ctx->pipe[pipe].chn[VI_CHN0].attr.single_vb ? 1 : VI_CHN_0_BUF;
	vb_blk blk = VB_INVALID_HANDLE;

	for (i = 0; i < num_buffers; i++) {
		ret = vdev->buf_mgr.ops.qbuf(mmf_chn, vdev);
		if (ret) {
			vi_pr(VI_ERR, "Pipe(%d) Chn(%d) qbuf failed when switch post sc mode\n", pipe, VI_CHN0);
			goto release_buf;
		}
	}

	return ret;

release_buf:
	for (j = 0; j < i; j++) {
		blk = vdev->buf_mgr.ops.dqbuf(mmf_chn, vdev);
		if (blk != VB_INVALID_HANDLE) {
			vb_release_block(blk);
			sop_isp_rdy_buf_remove(&vdev->isp.pipe[pipe].qbuf_q[VI_CHN0]);
		}
	}

	return ret;
}

static int _vi_cb_set_vivpss_mode(struct vi_dev *vdev, vi_vpss_mode_s *vi_vpss_mode)
{
	int ret = 0;
	uint8_t pipe = 0;
	bool vi_online = false;
	bool vi_slice = false;
	bool vi_online2sc = false;
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);

	vi_online = (vi_vpss_mode->mode[0] == VI_ONLINE_VPSS_ONLINE) ||
			(vi_vpss_mode->mode[0] == VI_ONLINE_VPSS_OFFLINE);

	vi_slice = (vi_vpss_mode->mode[0] == VI_SLICE_VPSS_ONLINE) ||
			(vi_vpss_mode->mode[0] == VI_SLICE_VPSS_OFFLINE);

	//only first setting need set vi mode, others just update online/offline postraw flag
	if (!osal_atomic_read(&vdev->stream.isp_init)) {
		vi_ctx->global.mode = *vi_vpss_mode;
		ctx->is_offline_postraw = !vi_online;
		ctx->is_slice_buf_on = vi_slice;

		for (pipe = 0; pipe < vdev->chip_ops->max_pipe_num; pipe++)
			postraw_update_sw_param(vdev, pipe);

		return ret;
	}

	//check whether need to switch post sc mode
	//if onlineSc to offlineSc, need to setup qbuf, otherwise will release buf in vi_event_handler
	for (pipe = 0; pipe < vdev->chip_ops->max_pipe_num; pipe++) {
		if (!ctx->pipe[pipe].cfg.is_enable)
			continue;
		vi_online2sc = (vi_vpss_mode->mode[pipe] == VI_OFFLINE_VPSS_ONLINE) ||
				(vi_vpss_mode->mode[pipe] == VI_SLICE_VPSS_ONLINE)
				|| (vi_vpss_mode->mode[pipe] == VI_ONLINE_VPSS_ONLINE);
		if (_is_post_sc_online(ctx, pipe) && !vi_online2sc) { //onlineSc to offlineSc
			ret = vi_queue_setup(vdev, pipe);
			if (ret) {
				vi_pr(VI_ERR, "Pipe(%d) setup qbuf failed when switch post sc mode\n", pipe);
				return ret;
			}
		}
		vi_ctx->global.mode = *vi_vpss_mode;
	}

	vi_pr(VI_INFO, "set vi_online:%d, is_offline_postraw=%d\n", vi_online, ctx->is_offline_postraw);

	return ret;
}

static int _vi_cb_set_aov_mode(struct vi_dev *vdev, struct vi_cb_aov_mode_cfg *vi_aov_mode)
{
	u8 raw_num = 0;
	u8 frame_cnt = vi_aov_mode->is_aov ? 1 : 0;
	struct isp_ctx *ctx = &vdev->ctx;

	for (raw_num = 0; raw_num < vdev->chip_ops->preraw_max; raw_num++) {
		if (!ctx->csi[raw_num].cfg.is_enable)
			continue;
		{
			u32 frm_done = (u32)osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);

			ctx->csi[raw_num].cfg.frm.rx_ref_frm_num =
				(frm_done >= frame_cnt) ? (frm_done - frame_cnt) : 0;
		}
		ctx->csi[raw_num].cfg.frm.rx_frm_cnt = frame_cnt;

		vi_pr(VI_DBG, "set vi_aov_mode:%d, ref=%d, cnt=%d\n", vi_aov_mode->is_aov,
					ctx->csi[raw_num].cfg.frm.rx_ref_frm_num,
					ctx->csi[raw_num].cfg.frm.rx_frm_cnt);
	}

	return 0;
}

int vi_cb(void *dev, cb_modules_id caller, u32 cmd, void *arg)
{
	struct vi_dev *vdev;
	struct vi_ctx *vi_ctx;
	struct isp_ctx *ctx;
	int rc = -1;

	if (dev == NULL) {
		vi_pr(VI_ERR, "dev is null\n");
		return -1;
	}
	vdev = (struct vi_dev *)dev;
	vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	ctx = &vdev->ctx;

	switch (cmd) {
	case VI_CB_QBUF_TRIGGER:
		vi_pr(VI_INFO, "isp_ol_sc_trig_post\n");

		_vi_wake_up_post_th(vdev);

		rc = 0;
		break;
	case VI_CB_SC_FRM_DONE:
		vi_pr(VI_DBG, "sc frm done cb\n");

		_vi_wake_up_post_th(vdev);

		rc = 0;
		break;
	case VI_CB_SET_VIVPSSMODE:
	{
		vi_vpss_mode_s vi_vpss_mode;

		osal_memcpy(&vi_vpss_mode, arg, sizeof(vi_vpss_mode_s));

		rc = _vi_cb_set_vivpss_mode(vdev, &vi_vpss_mode);

		break;
	}
	case VI_CB_GDC_OP_DONE:
	{
		struct ldc_op_done_cfg *cfg =
			(struct ldc_op_done_cfg *)arg;

		vi_gdc_callback(vdev, cfg->param, cfg->blk);
		rc = 0;
		break;
	}
	case VI_CB_GDC_GET_CHN_ATTR:
	{
		struct ldc_op_done_cfg *ldc_cfg =
			(struct ldc_op_done_cfg *)arg;
		vi_chn_attr_s chn_attr;
		struct vi_ldc_internal_chn_attr *attr = (struct vi_ldc_internal_chn_attr *)ldc_cfg->param;

		chn_attr = vi_ctx->pipe[attr->vi_chn_attr.vi_pipe].chn[attr->vi_chn_attr.vi_chn].attr;
		attr->vi_chn_attr.size = chn_attr.size;
		rc = 0;
		break;
	}
	case VI_CB_GDC_SET_CHN_CFG:
	{
		struct ldc_op_done_cfg *ldc_cfg =
			(struct ldc_op_done_cfg *)arg;
		struct vi_ldc_internal_chn_ldc_cfg *cfg = (struct vi_ldc_internal_chn_ldc_cfg *)ldc_cfg->param;

		rc = vi_update_ldc_mesh(vdev, cfg->vi_cfg.vi_pipe, cfg->vi_cfg.vi_chn,
					 &cfg->vi_cfg.ldc_attr, cfg->vi_cfg.mesh_handle);
		break;
	}
	case VI_CB_MSP_CFG:
	{
		struct vi_cb_msp_cfg *msp_cfg = (struct vi_cb_msp_cfg *)arg;

		rc = vi_cb_msp_config(vdev, msp_cfg);
		if (rc) {
			vi_pr(VI_ERR, "msp config failed\n");
		}

		break;
	}
	case VI_CB_MSP_GET_INFO:
	{
		rc = vi_cb_msp_info(vdev, (struct vi_cb_msp_info *)arg);
		if (rc) {
			vi_pr(VI_ERR, "msp get info failed\n");
		}

		break;
	}
	case VI_CB_RESET_ISP:
	{
		vi_pr(VI_ERR, "VI_CB_RESET_ISP\n");
		_vi_record_debug_info(ctx);
		vi_err_wake_up_th(vdev, ctx->cfg_info.slot.raw_num);
		break;
	}
	case VI_CB_SET_AOV_MODE:
	{
		struct vi_cb_aov_mode_cfg vi_aov_mode;

		osal_memcpy(&vi_aov_mode, arg, sizeof(struct vi_cb_aov_mode_cfg));

		rc = _vi_cb_set_aov_mode(vdev, &vi_aov_mode);
		break;
	}
	default:
		break;
	}

	return rc;
}

int user_pic_trig(struct vi_dev *vdev, bool is_frm_rst)
{
	u8 pipe = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ISP_PRERAW0;
	enum sop_isp_fe_chn_num fe_chn = ISP_FE_CH0;
	enum sop_isp_fe_chn_num fe_max;
	bool is_ai_isp;
	struct isp_buffer *b = NULL;
	struct isp_queue *dst_q = NULL;

	if (!osal_atomic_read(&vdev->stream.isp_streamon[pipe])) {
		vi_pr(VI_DBG, "user_pic_trig: stream not on, skip\n");
		return 1;
	}

	if (!ctx->is_rawreplay)
		return 0;

	is_ai_isp = osal_atomic_read(&ctx->pipe[pipe].cfg.ai_isp_en);
	fe_max = is_ai_isp ? ISP_FE_CH0
		: (ctx->pipe[pipe].cfg.is_hdr_on ? ISP_FE_CH1
						 : ctx->csi[raw_num].cfg.mux_mode);

	if (osal_atomic_read(&vdev->csi[raw_num].ai_int_flag) != E_AI_WAKE_TYPE_NONE
		|| osal_atomic_read(&vdev->postraw_state) != ISP_STATE_IDLE) {
		vi_pr(VI_DBG, "user_pic_trig: busy ai_flag=%d postraw_state=%d, skip\n",
			osal_atomic_read(&vdev->csi[raw_num].ai_int_flag),
			osal_atomic_read(&vdev->postraw_state));
		return 1;
	}

	if (!vdev->usr_pic.phy_addr[ISP_RAW_PATH_LE]
		&& !vdev->usr_pic.phy_addr[ISP_RAW_PATH_SE]) {
		vi_pr(VI_DBG, "user_pic_trig: phy_addr all 0, skip\n");
		return 1;
	}

	/* 统一构造 isp_buffer 入队：DMA 由 _postraw_inbuf_enq_check 设定，
	 * post 序列由 _post_hw_enque 标准路径处理。 */
	for (fe_chn = ISP_FE_CH0; fe_chn <= fe_max; fe_chn++) {
		if (!vdev->usr_pic.phy_addr[fe_chn]) {
			vi_pr(VI_DBG, "usr_pic_phy_addr[%d] is 0, skip\n", fe_chn);
			continue;
		}

		b = osal_kzalloc(sizeof(struct isp_buffer), OSAL_GFP_ATOMIC);
		if (!b) {
			vi_pr(VI_DBG, "kzalloc b failed\n");
			return 1;
		}
		b->addr = vdev->usr_pic.phy_addr[fe_chn];
		b->raw_num = raw_num;
		b->chn_num = fe_chn;
		b->pipe = pipe;
		b->ir_idx = 0;
		b->is_ext = EXTERNAL_BUFFER;
		b->source = is_ai_isp ? PRE_AI_ISP : PRE_FE;
		b->frm_num = osal_atomic_read(&vdev->isp.pipe[pipe].frm_num);

		if (is_ai_isp) {
			dst_q = &vdev->buf_mgr.pre_ai_isp_in_q[raw_num][fe_chn];
		} else if (ctx->pipe[pipe].cfg.is_hdr_on) {
			dst_q = &vdev->buf_mgr.postraw_wdr_in_q[fe_chn];
		} else {
			dst_q = &vdev->buf_mgr.postraw_in_q;
		}
		isp_buf_queue(dst_q, b);

		if (!vdev->usr_pic.delay) {
			vdev->usr_pic.phy_addr[fe_chn] = 0;
		}

		vi_pr(VI_DBG, "user pic trigger preraw chn_%d frm_num=%d\n", fe_chn, b->frm_num);
	}

	if (is_ai_isp) {
		_vi_wake_up_ai_isp_th(vdev, raw_num);
	} else {
		if (osal_atomic_read(&vdev->csi[raw_num].raw_dump.raw_dump_en[ISP_FE_CH0]) == RAWDUMP_START)
			_isp_fe_raw_dump_cfg(vdev, raw_num, ISP_FE_CH0);

		vi_pr(VI_DBG, "user_pic_trig: buf enq done, wake post_th (is_hdr=%d)\n",
			ctx->pipe[pipe].cfg.is_hdr_on);
		_vi_wake_up_post_th(vdev);
	}

	return 0;
}

/* notice this function will be interrupted by ipcmsg,
 * so we need to check the param, insure the data is not NULL
 */
static void _usr_pic_timer_handler(unsigned long data)
{
	struct vi_dev *vdev = NULL;

	if ((void *)data == NULL) {
		vi_pr(VI_WARN, "timer data is NULL\n");
		return;
	}

	vdev = (struct vi_dev *)osal_timer_get_private_data((void *)data);

	user_pic_trig(vdev, false);

	vi_pr(VI_DBG, "wait next trig\n");

	if (vdev->usr_pic.timer.timer)
		osal_timer_mod(&vdev->usr_pic.timer, vdev->usr_pic.delay);
}

int usr_pic_time_remove(struct vi_dev *vdev)
{
	int ret = 0;

	if (vdev->usr_pic.timer.timer == NULL || vdev->usr_pic.timer.handler == NULL) {
		vi_pr(VI_DBG, "usr_pic_timer not init\n");
		return 0;
	}

	osal_timer_stop(&vdev->usr_pic.timer);

	ret = osal_timer_destroy_sync(&vdev->usr_pic.timer);
	if (ret) {
		vi_pr(VI_ERR, "osal_timer_destroy_sync fail\n");
		return ret;
	}

	vdev->usr_pic.timer.timer = NULL;
	vdev->usr_pic.timer.handler = NULL;

	return ret;
}

int usr_pic_timer_init(struct vi_dev *vdev)
{
	int ret = 0;

	if (vdev->usr_pic.timer.timer != NULL && vdev->usr_pic.timer.handler != NULL) {
		vi_pr(VI_DBG, "usr_pic_timer already init\n");
		return 0;
	}

	osal_memset(&vdev->usr_pic.timer, 0, sizeof(vdev->usr_pic.timer));
	vdev->usr_pic.timer.handler = _usr_pic_timer_handler;
	vdev->usr_pic.timer.data = (uintptr_t)vdev;
	vdev->usr_pic.timer.interval = vdev->usr_pic.delay ? vdev->usr_pic.delay : 30;

	ret = osal_timer_init(&vdev->usr_pic.timer);
	if (ret) {
		vi_pr(VI_ERR, "osal_timer_init fail\n");
		return ret;
	}

	return ret;
}

int usr_pic_timer_start(struct vi_dev *vdev)
{
	int ret = 0;

	vdev->usr_pic.timer.interval = vdev->usr_pic.delay;

	ret = osal_timer_start(&vdev->usr_pic.timer);
	if (ret) {
		vi_pr(VI_ERR, "osal_timer_start fail\n");
		return ret;
	}

	return ret;
}

static int clean_misc_resources(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct _isp_dqbuf_n *n = NULL, *dq_tmp = NULL;
	struct isp_buf_q *dqbuf_q = &vdev->buf_mgr.dqbuf_q;
	struct _isp_raw_num_n *raw_n = NULL, *raw_tmp = NULL;
	struct isp_sof_raw_num_q *raw_num_q = &vdev->pre_raw_num_q;
	struct vi_event_k *ev_k = NULL, *ev_tmp = NULL;
	struct isp_event_q *event_q = &vdev->event_q;
	unsigned long flags;
	struct isp_buffer *isp_b;
	uint8_t i = 0;
	union vi_sys_reset reset_apb;

	ctx->is_rawreplay = false;
	usr_pic_time_remove(vdev);

	osal_spin_lock_irqsave(&dqbuf_q->lock, &flags);
	osal_list_for_each_entry_safe(n, dq_tmp, &dqbuf_q->list, list) {
		osal_list_del_init(&n->list);
		osal_kfree(n);
	}
	osal_spin_unlock_irqrestore(&dqbuf_q->lock, &flags);

	osal_spin_lock_irqsave(&event_q->lock, &flags);
	osal_list_for_each_entry_safe(ev_k, ev_tmp, &event_q->list, list) {
		osal_list_del_init(&ev_k->list);
		osal_kfree(ev_k);
	}
	event_q->count = 0;
	osal_spin_unlock_irqrestore(&event_q->lock, &flags);

	osal_spin_lock_irqsave(&raw_num_q->lock, &flags);
	osal_list_for_each_entry_safe(raw_n, raw_tmp, &raw_num_q->list, list) {
		osal_list_del_init(&raw_n->list);
		osal_kfree(raw_n);
	}
	raw_num_q->count = 0;
	osal_spin_unlock_irqrestore(&raw_num_q->lock, &flags);

	for (i = 0; i < ISP_RAW_PATH_MAX; i++) {
		while ((isp_b = isp_buf_remove(&vdev->buf_mgr.postraw_wdr_in_q[i])) != NULL) {
			if (isp_b->is_ext == EXTERNAL_BUFFER) {
				_vi_release_ext_buf(isp_b->addr);
				osal_kfree(isp_b);
			} else {
				osal_vfree(isp_b);
			}
		}
	}

	while ((isp_b = isp_buf_remove(&vdev->buf_mgr.postraw_in_q)) != NULL) {
		if (isp_b->is_ext == EXTERNAL_BUFFER) {
			_vi_release_ext_buf(isp_b->addr);
			osal_kfree(isp_b);
		} else {
			osal_vfree(isp_b);
		}
	}

	isp_reset(ctx);
	reset_apb.raw = 0;
	reset_apb.b.reg_rst_isp_top_apb = 1;
	vi_sys_toggle_reset(reset_apb);

	osal_atomic_set(&vdev->stream.isp_init, 0);

	if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		vi_sw_reset(vdev);
	}

	vi_pr(VI_INFO, "done\n");

	return 0;
}

int vi_csi_start_streaming(struct vi_dev *vdev, uint8_t raw_num)
{
	int ret = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	struct cif_attr_s cif_attr;
	uint8_t total_chn = (ctx->csi[raw_num].cfg.is_yuv_sensor)
			? ctx->csi[raw_num].cfg.mux_mode + 1
			: ctx->csi[raw_num].cfg.is_hdr_on + 1;
	uint8_t chn_str = 0;

	if (osal_atomic_read(&vdev->stream.csi_streamon[raw_num])) {
		vi_pr(VI_INFO, "raw_num(%d) is already streaming\n", raw_num);
		return 0;
	}

	//TODO: workaround for csibdg reset issue, but need to check if it is necessary
	ispblk_csibdg_reset(ctx, raw_num);

	//sw workaround to disable csibdg enable first due to csibdg enable is on as default.
	isp_streaming(ctx, false, raw_num);

	/* FE geom.crop 在 vi_enable_dev → vi_configure_csi 已填好（先于 start_streaming）。
	 * 在 FE DMA 首配前置位 is_tile_en，使 ispblk_dma_* 的 CSIx_BDG0 case 走 tile 分支，
	 * 用 vi_tile_dpcm_fe_geom 算出正确 stride/seglen——不再依赖晚到的 tile_init。*/
	if (!ctx->is_rawreplay && vdev->chip_ops->tile_ops &&
	    vdev->chip_ops->tile_ops->tile_init) {
		u32 fw = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].w;
		u32 fh = ctx->csi[raw_num].cfg.geom.crop[ISP_FE_CH0].h;
		ctx->csi[raw_num].cfg.is_tile_en = vi_tile_is_tile_res(fw, fh);
	}

	if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		ret = vi_get_csi_ion_buf(vdev, raw_num);
		if (ret) {
			vi_pr(VI_ERR, "get csi ion buf failed\n");
			return ERR_VI_NOMEM;
		}
	} else {
		//in suspend state, record the frame num for resume
		ctx->csi[raw_num].cfg.frm.rx_ref_frm_num = osal_atomic_read(&vdev->csi[raw_num].frm_num[ISP_FE_CH0]);
	}

	_vi_mempool_reset(&ctx->csi[raw_num].mempool);

	if (!ctx->is_rawreplay) {
		ctx->csi[raw_num].out_q = vdev->buf_mgr.pre_fe_out_q[raw_num];
		_isp_pre_fe_dma_setup(&vdev->ctx, raw_num);
	}

	ctx->csi[raw_num].ai_isp_out_q = vdev->buf_mgr.pre_ai_isp_out_q[raw_num];
	_isp_pre_ai_isp_dma_setup(&vdev->ctx, raw_num);

	if (ctx->is_ai_isp && osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		ret = vi_create_thread(vdev, E_VI_TH_AI_ISP);
		if (ret) {
			vi_pr(VI_ERR, "Failed to create ai_isp thread\n");
			goto err_create_ai_isp;
		}
	}

	if (ctx->is_rawreplay)
		return 0;

	if (raw_num >= ISP_PRERAW_VIRT0) {
		vi_pr(VI_DBG, "virtual raw should not set hw\n");
		goto skip_hw_setup;
	}

	_vi_call_cb(E_MODULE_CIF, CIF_CB_RESET_LVDS, &raw_num);

	/* Get stagger vsync info from cif */
	cif_attr.devno = raw_num;
	if (_vi_call_cb(E_MODULE_CIF, CIF_CB_GET_CIF_ATTR, &cif_attr) == 0)
		ctx->csi[raw_num].cfg.is_stagger_vsync = cif_attr.stagger_vsync;

	ret = _vi_mux_dev_gpio_init(ctx, raw_num);
	if (ret) {
		vi_pr(VI_ERR, "fail to init gpio\n");
		goto fail_to_init_gpio;
	}

	_vi_pre_fe_ctrl_setup(vdev, raw_num);

	vdev->chip_ops->csi_dma_set_sw_mode(ctx, raw_num);

	if (_is_fe_post_offline(ctx)) {
		for (; chn_str < total_chn; chn_str++) {
			osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[chn_str], ISP_STATE_RUNNING);
			isp_pre_trig(ctx, raw_num, chn_str);
		}
	}

skip_hw_setup:
	osal_atomic_set(&vdev->stream.csi_streamon[raw_num], 1);

	vi_pr(VI_INFO, "raw_num [%d] scene_mode[%d] (bypass:%d, without_isp:%d, with_isp:%d)\n",
			raw_num, ctx->csi[raw_num].cfg.scene_mode,
			ISP_SCENE_BYPASS, ISP_SCENE_ONLINE, ISP_SCENE_ISP);

	return ret;

fail_to_init_gpio:
	vi_destroy_thread(vdev, E_VI_TH_AI_ISP);
err_create_ai_isp:
	vi_free_ion_buf(vdev, &ctx->csi[raw_num].mempool);

	return ret;
}

int vi_csi_stop_streaming(struct vi_dev *vdev, uint8_t raw_num)
{
	int ret = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	struct isp_buffer *isp_b;
	struct _isp_snr_i2c_node *i2c_n = NULL, *i2c_tmp = NULL;
	struct _isp_crop_node *crop_n = NULL, *crop_tmp = NULL;
	struct isp_snr_queue *i2c_queue = &vdev->csi[raw_num].snr_cfg.i2c_queue;
	struct isp_snr_queue *crop_queue = &vdev->csi[raw_num].snr_cfg.crop_queue;
	osal_spinlock *snr_node_lock = &vdev->csi[raw_num].snr_cfg.lock;
	unsigned long flags;
	int count = 10;
	int j = 0;
	uint8_t i;
	bool is_all_idle = true;
	struct _isp_raw_num_n *raw_n = NULL, *raw_tmp = NULL;
	struct isp_sof_raw_num_q *raw_num_q = &vdev->pre_raw_num_q;

	if (!osal_atomic_read(&vdev->stream.csi_streamon[raw_num])) {
		vi_pr(VI_INFO, "raw_num(%d) is already stopped\n", raw_num);
		return 0;
	}

	osal_atomic_set(&vdev->stream.csi_streamon[raw_num], 0);

	while (--count > 0) {
		if (osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH0]) == ISP_STATE_IDLE &&
			osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH1]) == ISP_STATE_IDLE &&
			osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH2]) == ISP_STATE_IDLE &&
			osal_atomic_read(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH3]) == ISP_STATE_IDLE)
			break;
		vi_pr(VI_DBG, "wait raw_num(%d) count(%d)\n", raw_num, count);
#ifdef FPGA_PORTING
		osal_msleep(500);
#else
		osal_msleep(20);
#endif
	}

	if (count == 0) {
		vi_pr(VI_WARN, "raw_num(%d) stop streaming timeout\n", raw_num);
	}

	isp_streaming(ctx, false, raw_num);

	for (j = 0; j < vdev->chip_ops->fe_chn_max; j++) {
		while ((isp_b = isp_buf_remove(&vdev->buf_mgr.pre_fe_out_q[raw_num][j])) != NULL)
			osal_vfree(isp_b);
		while ((isp_b = isp_buf_remove(&vdev->buf_mgr.pre_ai_isp_in_q[raw_num][j])) != NULL) {
			if (isp_b->is_ext == EXTERNAL_BUFFER) {
				_vi_release_ext_buf(isp_b->addr);
				osal_kfree(isp_b);
			} else {
				osal_vfree(isp_b);
			}
		}
		while ((isp_b = isp_buf_remove(&vdev->buf_mgr.pre_ai_isp_out_q[raw_num][j])) != NULL) {
			if (isp_b->is_ext == EXTERNAL_BUFFER) {
				_vi_release_ext_buf(isp_b->addr);
				osal_kfree(isp_b);
			} else {
				osal_vfree(isp_b);
			}
		}
		while ((isp_b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_dq[j])) != NULL)
			osal_vfree(isp_b);
		while ((isp_b = isp_buf_remove(&vdev->csi[raw_num].raw_dump.buf_q[j])) != NULL)
			osal_vfree(isp_b);
	}

	if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		osal_spin_lock_irqsave(snr_node_lock, &flags);
		osal_list_for_each_entry_safe(i2c_n, i2c_tmp, &i2c_queue->list, list) {
			osal_list_del_init(&i2c_n->list);
			osal_kfree(i2c_n);
		}
		i2c_queue->num_rdy = 0;

		osal_list_for_each_entry_safe(crop_n, crop_tmp, &crop_queue->list, list) {
			osal_list_del_init(&crop_n->list);
			osal_kfree(crop_n);
		}
		crop_queue->num_rdy = 0;
		osal_spin_unlock_irqrestore(snr_node_lock, &flags);
	}

	_vi_mux_dev_gpio_deinit(ctx, raw_num);

	// if suspend, no need to destroy resources
	if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		if (ctx->is_ai_isp) {
			vi_destroy_thread(vdev, E_VI_TH_AI_ISP);
		}

		ret = vi_free_ion_buf(vdev, &ctx->csi[raw_num].mempool);
		if (ret != 0) {
			vi_pr(VI_ERR, "free ion buf failed\n");
			return ret;
		}
	}

	for (i = 0; i < vdev->chip_ops->preraw_max; i++) {
		if (osal_atomic_read(&vdev->stream.csi_streamon[i])) {
			is_all_idle = false;
			break;
		}
	}

	if (is_all_idle) {
		clean_misc_resources(vdev);
	} else {
		osal_spin_lock_irqsave(&raw_num_q->lock, &flags);
		osal_list_for_each_entry_safe(raw_n, raw_tmp, &raw_num_q->list, list) {
			if (raw_n->raw_num == raw_num) {
				osal_list_del_init(&raw_n->list);
				--raw_num_q->count;
				osal_kfree(raw_n);
			}
		}
		osal_spin_unlock_irqrestore(&raw_num_q->lock, &flags);
	}

	vi_pr(VI_INFO, "raw_num(%d) stop streaming\n", raw_num);

	return 0;
}

/*start postraw*/
int vi_isp_start_streaming(struct vi_dev *vdev, uint8_t pipe, uint8_t chn)
{
	bool trig_pre = true;
	struct isp_ctx *ctx = &vdev->ctx;
	enum sop_isp_raw raw_num = ctx->pipe[pipe].cfg.bind_raw;
	bool stream_on = true;
	u32 __wr_save;

	if (_vi_error_handler_resume(vdev) != 0)
		return ERR_VI_SYS_NOTREADY;

	if (osal_atomic_read(&vdev->stream.isp_streamon[pipe])) {
		vi_pr(VI_INFO, "pipe %d chn %d already start streaming\n", pipe, chn);
		return 0;
	}

	osal_memset(&vdev->isp.pipe[pipe].hw_status, 0, sizeof(struct hw_status_s));
	postraw_update_sw_param(vdev, pipe);

	ctx->pipe[pipe].cfg.chn_enable |= BIT(chn);

	osal_atomic_set(&vdev->stream.isp_streamon[pipe], 1);

	if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		ctx->pipe[pipe].cfg.first_frm_rst = true;
		ctx->pipe[pipe].cfg.first_frm_cnt = 0;
		vi_tuning_buf_clear(pipe);
	}

	_vi_mempool_reset(&ctx->pipe[pipe].mempool);

	/* cv190x debug: trace register writes during start_streaming (base_reg:
	 * isptop / pre_raw FE / CSIBDG / raw IP init) when vi_post_wr_trace on.
	 * Save/restore so the post-window marker isn't clobbered. */
	__wr_save = vi_post_wr_in_post;
	vi_post_wr_in_post = vi_post_wr_trace;
	_vi_dma_setup(&vdev->ctx, pipe);

	if (!osal_atomic_read(&vdev->stream.isp_init)) {
		ispblk_isptop_config(ctx);
		vdev->chip_ops->isp_dma_set_sw_mode(ctx, raw_num);
		_vi_postraw_ctrl_setup(vdev, pipe);
		vdev->chip_ops->post_sts_buf_swap(ctx, pipe);
		vdev->chip_ops->post_dma_update(&vdev->ctx, pipe,
						osal_atomic_read(&vdev->isp.pipe[pipe].frm_num));
		vi_perf_init();
	}

	if (osal_atomic_read(&vdev->state) == E_STATE_SUSPEND) {
		pre_fe_tuning_update(ctx, raw_num);
		postraw_tuning_update(ctx, pipe);
	}
	vi_post_wr_in_post = __wr_save;

	if (_is_all_online(ctx) || _is_fe_post_slice(ctx)) {
		_vi_update_yuvtop_out_cfg(vdev, pipe);

		if (ctx->pipe[pipe].cfg.is_offline_scaler) { //offline mode
			_postraw_outbuf_enq(vdev, pipe, chn);
		} else { //online mode
			struct vpss_online_cb_info post_para = {0};

			/* VI Online VPSS sc cb trigger */
			post_para.snr_num = pipe;
			//post_para.is_tile = false;
			osal_gettimeofday(&post_para.ts);
			if (ctx->pipe[pipe].cfg.bypass_num == 0 &&
				_vi_call_cb(E_MODULE_VPSS, VPSS_CB_VI_ONLINE_TRIGGER, &post_para) != 0) {
				vi_pr(VI_INFO, "snr_num_%d, sc_%d is not ready. try later\n", raw_num, pipe);
				trig_pre = false;
			}
		}

		if (!ctx->is_rawreplay && trig_pre) {
			if (_is_fe_post_slice(ctx)) {
				isp_post_trig(ctx);
			}

			if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
				isp_first_frm_reset(ctx, true, false);
				ctx->pipe[pipe].cfg.first_frm_rst = false;
			} else {
				isp_first_frm_reset(ctx, false, false);
			}

			if (!ctx->csi[raw_num].cfg.is_yuv_sensor) { //RGB sensor
				isp_pre_trig(ctx, raw_num, ISP_FE_CH0);
				if (ctx->csi[raw_num].cfg.is_hdr_on)
					isp_pre_trig(ctx, raw_num, ISP_FE_CH1);
			}

			if (_is_all_online(ctx))
				osal_atomic_set(&vdev->postraw_state, ISP_STATE_RUNNING);
			else {
				osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH0], ISP_STATE_RUNNING);
				if (ctx->csi[raw_num].cfg.is_hdr_on)
					osal_atomic_set(&vdev->csi[raw_num].pre_fe_state[ISP_FE_CH1], ISP_STATE_RUNNING);
			}
		}
	} else {
		if (ctx->csi[raw_num].cfg.scene_mode == ISP_SCENE_BYPASS) {
			u8 chn_str = 0, pipe_num;

			for (; chn_str < ctx->csi[raw_num].cfg.mux_mode + 1; chn_str++) {
				pipe_num = ctx->csi[raw_num].cfg.bind_pipe[chn_str];
				if (!osal_atomic_read(&vdev->stream.isp_streamon[pipe_num])) {
					stream_on = false;
					break;
				}
			}

			if (stream_on) {
				for (chn_str = 0; chn_str < ctx->csi[raw_num].cfg.mux_mode + 1; chn_str++)
					_isp_bypass_buf_enq(vdev, raw_num, chn_str);
			}
		}
	}

	if (osal_atomic_read(&vdev->stream.isp_init) == 0) {
		osal_atomic_set(&vdev->stream.isp_init, 1);
	}

	isp_streaming(ctx, stream_on, raw_num);

	vi_pr(VI_INFO, "pipe %d chn %d start streaming\n", pipe, chn);

	return 0;
}


int vi_isp_stop_streaming(struct vi_dev *vdev, uint8_t pipe, uint8_t chn)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct sop_isp_buf *sop_vb, *tmp;
	struct isp_buf_q *qbuf_q = &vdev->isp.pipe[pipe].qbuf_q[chn];
	unsigned long flags;
	int count = 5;
	bool last_chn;

	last_chn = (ctx->pipe[pipe].cfg.chn_enable & ~BIT(chn)) == 0;
	if (last_chn) {
		struct venc_pipeline_stop_info info = {
			.vpss_grp = pipe,
			.vpss_chn = VENC_PIPELINE_STOP_ALL_CHN,
			.stop_vpss = 1,
		};
		struct base_exe_m_cb exe_cb = {
			.callee = E_MODULE_VCODEC,
			.caller = E_MODULE_VI,
			.cmd_id = VENC_CB_PIPELINE_STOP,
			.data = &info,
		};
		int ret;

		if (ctx->is_rawreplay) {
			ctx->is_rawreplay = false;
			usr_pic_time_remove(vdev);
		}

		if (_vi_error_handler_quiesce(vdev) != 0) {
			vi_pr(VI_ERR,
				"pipe(%d) ISP error handler quiesce failed\n",
				pipe);
			return ERR_VI_SYS_NOTREADY;
		}

		ret = base_exe_module_cb(&exe_cb);

		if (ret != 0)
			vi_pr(VI_WARN,
				"pipe(%d) reverse pipeline stop failed(%d)\n",
				pipe, ret);
		if (ret != 0) {
			vi_pr(VI_ERR,
				"pipe(%d) keep streaming because VENC SBM reverse stop failed(%d)\n",
				pipe, ret);
			return ERR_VI_SYS_NOTREADY;
		}
	}

	ctx->pipe[pipe].cfg.chn_enable &= ~BIT(chn);

	if (!ctx->pipe[pipe].cfg.chn_enable) {
		osal_atomic_set(&vdev->stream.isp_streamon[pipe], 0);
	}

	while (--count > 0) {
		if (osal_atomic_read(&vdev->postraw_state) == ISP_STATE_IDLE)
			break;
		vi_pr(VI_DBG, "wait pipe(%d) chn(%d) count(%d)\n", pipe, chn, count);
#ifdef FPGA_PORTING
		osal_msleep(500);
#else
		osal_msleep(20);
#endif
	}

	if (count == 0) {
		osal_atomic_set(&vdev->postraw_state, ISP_STATE_IDLE);
		vi_pr(VI_WARN, "pipe(%d) chn(%d) stop streaming timeout\n", pipe, chn);
	}

	if (osal_atomic_read(&vdev->state) != E_STATE_SUSPEND) {
		osal_spin_lock_irqsave(&qbuf_q->lock, &flags);
		osal_list_for_each_entry_safe(sop_vb, tmp, &qbuf_q->list, list) {
			osal_kfree(sop_vb);
		}
		qbuf_q->num = 0;
		OSAL_INIT_LIST_HEAD(&qbuf_q->list);
		osal_spin_unlock_irqrestore(&qbuf_q->lock, &flags);
	}

	vi_pr(VI_INFO, "done\n");

	return 0;
}

int vi_suspend(struct vi_dev *vdev)
{
	int ret = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t pipe = 0, chn = 0;
	enum sop_isp_raw raw_num = ISP_PRERAW0;

	for (pipe = 0; pipe < vdev->chip_ops->max_pipe_num; pipe++) {
		if (!ctx->pipe[pipe].cfg.is_enable)
			continue;
		for (chn = 0; chn < vdev->chip_ops->max_chn_num; chn++) {
			ret = vi_isp_stop_streaming(vdev, pipe, chn);
			if (ret) {
				vi_pr(VI_INFO, "vi stop streaming\n");
				return ret;
			}
		}

		raw_num = ctx->pipe[pipe].cfg.bind_raw;
		ret = vi_csi_stop_streaming(vdev, raw_num);
		if (ret) {
			vi_pr(VI_DBG, "vi csi stop streaming\n");
			return ret;
		}
	}

	return ret;
}

int vi_resume(struct vi_dev *vdev)
{
	int ret = 0;
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t pipe = 0, chn = 0;
	enum sop_isp_raw raw_num = ISP_PRERAW0;

	for (pipe = 0; pipe < vdev->chip_ops->max_pipe_num; pipe++) {
		if (!ctx->pipe[pipe].cfg.is_enable)
			continue;

		raw_num = ctx->pipe[pipe].cfg.bind_raw;
		ret = vi_csi_start_streaming(vdev, raw_num);
		if (ret) {
			vi_pr(VI_DBG, "vi csi start streaming\n");
			return ret;
		}
		for (chn = 0; chn < vdev->chip_ops->max_chn_num; chn++) {
			ret = vi_isp_start_streaming(vdev, pipe, chn);
			if (ret) {
				vi_pr(VI_INFO, "vi stop streaming\n");
				return ret;
			}
		}
	}

	return ret;
}

void vi_destroy_thread(struct vi_dev *vdev, enum E_VI_TH th_id)
{
	if (th_id < 0 || th_id >= E_VI_TH_MAX) {
		vi_pr(VI_ERR, "No such thread_id(%d)\n", th_id);
		return;
	}

	if (th_id == E_VI_TH_POSTRAW) {
		if (vdev->vi_th[th_id].tasklet.tasklet != NULL) {
			osal_tasklet_kill(&vdev->vi_th[th_id].tasklet);
		}
		return;
	}

	if (vdev->vi_th[th_id].w_thread != NULL) {
		osal_atomic_set(&vdev->vi_th[th_id].exit_flag, 1);
		osal_wait_wakeup(&vdev->vi_th[th_id].wq);
		osal_kthread_destroy(vdev->vi_th[th_id].w_thread, 1);

		vdev->vi_th[th_id].w_thread = NULL;
		osal_wait_destroy(&vdev->vi_th[th_id].wq);
	}
}

int vi_create_thread(struct vi_dev *vdev, enum E_VI_TH th_id)
{
	int rc = 0;
	uint32_t prio = OSAL_TASK_PRIORITY_HIGH;

	if (th_id < 0 || th_id >= E_VI_TH_MAX) {
		vi_pr(VI_ERR, "No such thread_id(%d)\n", th_id);
		return -1;
	}

	if (th_id == E_VI_TH_POSTRAW) {
		if (vdev->vi_th[th_id].tasklet.tasklet == NULL) {
			osal_memcpy(vdev->vi_th[th_id].th_name, "isp_post", sizeof(vdev->vi_th[th_id].th_name));
			vdev->vi_th[th_id].tasklet.handler = isp_post_tasklet;
			vdev->vi_th[th_id].tasklet.data = (unsigned long)vdev;

			rc = osal_tasklet_init(&vdev->vi_th[th_id].tasklet);
			if (rc != OSAL_SUCCESS) {
				vi_pr(VI_ERR, "Unable to init tasklet %s.\n", vdev->vi_th[th_id].th_name);
				return -1;
			}
			osal_atomic_set(&vdev->vi_th[th_id].flag, 0);
		}
		return 0;
	}

	if (vdev->vi_th[th_id].w_thread == NULL) {
		switch (th_id) {
		case E_VI_TH_PRERAW:
			osal_memcpy(vdev->vi_th[th_id].th_name, "task_isp_pre", sizeof(vdev->vi_th[th_id].th_name));
			vdev->vi_th[th_id].th_handler = _vi_preraw_thread;
			break;
		case E_VI_TH_VBLANK_HANDLER:
			osal_memcpy(vdev->vi_th[th_id].th_name, "task_isp_blank", sizeof(vdev->vi_th[th_id].th_name));
			vdev->vi_th[th_id].th_handler = _vi_vblank_handler_thread;
			break;
		case E_VI_TH_ERR_HANDLER:
			osal_memcpy(vdev->vi_th[th_id].th_name, "task_isp_err", sizeof(vdev->vi_th[th_id].th_name));
			vdev->vi_th[th_id].th_handler = _vi_err_handler_thread;
			break;
		case E_VI_TH_EVENT_HANDLER:
			osal_memcpy(vdev->vi_th[th_id].th_name, "vi_event_handler", sizeof(vdev->vi_th[th_id].th_name));
			vdev->vi_th[th_id].th_handler = _vi_event_handler_thread;
			break;
		case E_VI_TH_AI_ISP:
			osal_memcpy(vdev->vi_th[th_id].th_name, "vi_ai_isp", sizeof(vdev->vi_th[th_id].th_name));
			vdev->vi_th[th_id].th_handler = _vi_ai_isp_handler_thread;
			break;
		default:
			vi_pr(VI_ERR, "No such thread(%d)\n", th_id);
			return -1;
		}

		osal_atomic_set(&vdev->vi_th[th_id].flag, 0);
		osal_atomic_set(&vdev->vi_th[th_id].exit_flag, 0);
		osal_atomic_set(&vdev->vi_th[th_id].thread_exit, 0);
		if (osal_wait_init(&vdev->vi_th[th_id].wq) != OSAL_SUCCESS) {
			vi_pr(VI_ERR, "Unable to init waitqueue %s.\n",
			       vdev->vi_th[th_id].th_name);
			return -1;
		}

		vdev->vi_th[th_id].w_thread = osal_kthread_create(vdev->vi_th[th_id].th_handler,
								(void *)vdev,
								vdev->vi_th[th_id].th_name, 8192);
		if (!vdev->vi_th[th_id].w_thread) {
			vi_pr(VI_ERR, "Unable to start %s.\n", vdev->vi_th[th_id].th_name);
			return -1;
		}

		osal_kthread_set_priority(vdev->vi_th[th_id].w_thread, prio);
	}

	return rc;
}

static void _vi_init_param(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);
	u8 i = 0;

	osal_memset(ctx, 0, sizeof(*ctx));

	ctx->phys_regs = isp_get_phys_reg_bases();

	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		osal_mutex_init(&vi_ctx->dev[i].lock);
	}

	for (i = 0; i < vdev->chip_ops->max_pipe_num; i++) {
		ctx->pipe[i].cfg.rgb_color_mode     = ISP_BAYER_TYPE_GB;
		ctx->pipe[i].cfg.scene_mode     = ISP_SCENE_ISP;
		ctx->pipe[i].cfg.is_offline_scaler  = true;
		osal_mutex_init(&vi_ctx->pipe[i].lock);
	}

	osal_memset(&vdev->usr_pic.crop, 0, sizeof(vdev->usr_pic.crop));

	//ToDo sync_task_ext
	for (i = 0; i < vdev->chip_ops->preraw_max; i++) {
		osal_spin_lock_init(&vdev->csi[i].snr_cfg.lock);
		sync_task_init(i);
		OSAL_INIT_LIST_HEAD(&vdev->csi[i].snr_cfg.i2c_queue.list);
		vdev->csi[i].snr_cfg.i2c_queue.num_rdy = 0;
		OSAL_INIT_LIST_HEAD(&vdev->csi[i].snr_cfg.crop_queue.list);
		vdev->csi[i].snr_cfg.crop_queue.num_rdy = 0;
	}

	OSAL_INIT_LIST_HEAD(&vdev->pre_raw_num_q.list);
	OSAL_INIT_LIST_HEAD(&vdev->buf_mgr.dqbuf_q.list);
	OSAL_INIT_LIST_HEAD(&vdev->event_q.list);
	vdev->pre_raw_num_q.count = 0;
	vdev->event_q.count = 0;

	osal_spin_lock_init(&vdev->pre_raw_num_q.lock);
	osal_spin_lock_init(&vdev->buf_mgr.dqbuf_q.lock);
	osal_spin_lock_init(&vdev->event_q.lock);

	osal_wait_init(&vdev->isp_event_wait_q);
	osal_wait_init(&vdev->isp_dbg_wait_q);
	osal_spin_lock_init(&vdev->isp_err_lock);

	osal_atomic_set(&vdev->state, E_STATE_DEFAULT);
	osal_atomic_set(&vdev->isp_err_handle_flag, 0);
	osal_atomic_set(&vdev->isp_err_handler_busy, 0);
	osal_atomic_set(&vdev->isp_err_quiesce_flag, 0);
}

static void vi_init_resources(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	uint8_t i = 0, j = 0;

	for (i = 0; i < vdev->chip_ops->preraw_max; i++) {
		osal_spin_lock_init(&ctx->csi[i].bufpool.sync.pre_fe_sts_lock);
		osal_wait_init(&vdev->csi[i].int_wait_q);
		osal_wait_init(&vdev->csi[i].ai_wait_q);

		for (j = 0; j < vdev->chip_ops->fe_chn_max; j++) {
			isp_buf_init(&vdev->buf_mgr.pre_fe_out_q[i][j]);
			vdev->buf_mgr.pre_fe_out_q[i][j].raw_num = i;

			isp_buf_init(&vdev->buf_mgr.pre_ai_isp_in_q[i][j]);
			vdev->buf_mgr.pre_ai_isp_in_q[i][j].raw_num = i;

			isp_buf_init(&vdev->buf_mgr.pre_ai_isp_out_q[i][j]);
			vdev->buf_mgr.pre_ai_isp_out_q[i][j].raw_num = i;

			isp_buf_init(&vdev->csi[i].raw_dump.buf_q[j]);
			vdev->csi[i].raw_dump.buf_q[j].raw_num = i;

			isp_buf_init(&vdev->csi[i].raw_dump.buf_dq[j]);
			vdev->csi[i].raw_dump.buf_dq[j].raw_num = i;
			vdev->csi[i].raw_dump.buf_dq[j].depth = 1;
		}
	}

	for (i = 0; i < ISP_RAW_PATH_MAX; i++) {
		isp_buf_init(&vdev->buf_mgr.postraw_wdr_in_q[i]);
	}

	isp_buf_init(&vdev->buf_mgr.postraw_in_q);
	isp_raw_dump_init(vdev);

	for (i = 0; i < vdev->chip_ops->max_pipe_num; i++) {
		osal_spin_lock_init(&ctx->pipe[i].bufpool.sync.post_sts_lock);

		for (j = 0; j < vdev->chip_ops->max_chn_num; ++j) {
			osal_mutex_init(&vdev->isp.pipe[i].mesh[j].lock);
			osal_atomic_set(&vdev->isp.pipe[i].mesh[j].gdc_flag, 0);

			osal_spin_lock_init(&vdev->isp.pipe[i].qbuf_q[j].lock);
			OSAL_INIT_LIST_HEAD(&vdev->isp.pipe[i].qbuf_q[j].list);
			vdev->isp.pipe[i].qbuf_q[j].num = 0;
		}
	}
}

static void vi_deinit_resources(struct vi_dev *vdev)
{
	struct isp_ctx *ctx = &vdev->ctx;
	int i = 0, j = 0;

	isp_raw_dump_deinit(vdev);

	for (i = 0; i < vdev->chip_ops->preraw_max; i++) {
		osal_spin_lock_destroy(&ctx->csi[i].bufpool.sync.pre_fe_sts_lock);
		osal_wait_destroy(&vdev->csi[i].int_wait_q);
		osal_wait_destroy(&vdev->csi[i].ai_wait_q);

		for (j = 0; j < vdev->chip_ops->fe_chn_max; j++) {
			isp_buf_destroy(&vdev->buf_mgr.pre_fe_out_q[i][j]);
			isp_buf_destroy(&vdev->buf_mgr.pre_ai_isp_in_q[i][j]);
			isp_buf_destroy(&vdev->buf_mgr.pre_ai_isp_out_q[i][j]);
			isp_buf_destroy(&vdev->csi[i].raw_dump.buf_q[j]);
			isp_buf_destroy(&vdev->csi[i].raw_dump.buf_dq[j]);
		}
	}

	for (i = 0; i < vdev->chip_ops->max_pipe_num; i++) {
		for (j = 0; j < vdev->chip_ops->max_chn_num; j++) {
			osal_mutex_destroy(&vdev->isp.pipe[i].mesh[j].lock);
			osal_spin_lock_destroy(&vdev->isp.pipe[i].qbuf_q[j].lock);
		}

		osal_spin_lock_destroy(&ctx->pipe[i].bufpool.sync.post_sts_lock);
	}

	for (i = 0; i < ISP_RAW_PATH_MAX; i++) {
		isp_buf_destroy(&vdev->buf_mgr.postraw_wdr_in_q[i]);
	}

	isp_buf_destroy(&vdev->buf_mgr.postraw_in_q);
}

int vi_create_instance(struct vi_dev *vdev)
{
	int ret = 0;

	if (!vdev) {
		vi_pr(VI_ERR, "invalid data\n");
		return ERR_VI_INVALID_NULL_PTR;
	}

	vi_set_base_addr(vdev->hw.reg_base);

	_vi_init_param(vdev);

	vi_init_resources(vdev);

	ret = vi_create_thread(vdev, E_VI_TH_PRERAW);
	if (ret) {
		vi_pr(VI_ERR, "Failed to create preraw thread\n");
		goto err_create_preraw;
	}

	ret = vi_create_thread(vdev, E_VI_TH_VBLANK_HANDLER);
	if (ret) {
		vi_pr(VI_ERR, "Failed to create vblank_update thread\n");
		goto err_create_vblank;
	}

	ret = vi_create_thread(vdev, E_VI_TH_ERR_HANDLER);
	if (ret) {
		vi_pr(VI_ERR, "Failed to create err_handler thread\n");
		goto err_create_err;
	}

	ret = vi_create_thread(vdev, E_VI_TH_POSTRAW);
	if (ret) {
		vi_pr(VI_ERR, "Failed to create postraw thread\n");
		goto err_create_postraw;
	}

	return ret;

err_create_postraw:
	vi_destroy_thread(vdev, E_VI_TH_ERR_HANDLER);
err_create_err:
	vi_destroy_thread(vdev, E_VI_TH_VBLANK_HANDLER);
err_create_vblank:
	vi_destroy_thread(vdev, E_VI_TH_PRERAW);
err_create_preraw:

	return ret;
}

int vi_destroy_instance(struct vi_dev *vdev)
{
	int ret = 0, i = 0;
	struct vi_ctx *vi_ctx = (struct vi_ctx *)(vdev->hw.shared_mem);

	if (!vdev) {
		vi_pr(VI_ERR, "invalid data\n");
		return ERR_VI_INVALID_NULL_PTR;
	}

	for (i = 0; i < E_VI_TH_MAX; i++) {
		vi_destroy_thread(vdev, i);
	}

	vi_deinit_resources(vdev);

	for (i = 0; i < vdev->chip_ops->preraw_max; i++) {
		sync_task_exit(i);
		osal_spin_lock_destroy(&vdev->csi[i].snr_cfg.lock);
	}

	for (i = 0; i < VI_MAX_DEV_NUM; i++) {
		if (vi_ctx->dev[i].lock.mutex)
			osal_mutex_destroy(&vi_ctx->dev[i].lock);
	}

	for (i = 0; i < vdev->chip_ops->max_pipe_num; i++) {
		if (vi_ctx->pipe[i].lock.mutex)
			osal_mutex_destroy(&vi_ctx->pipe[i].lock);
	}

	osal_spin_lock_destroy(&vdev->pre_raw_num_q.lock);
	osal_spin_lock_destroy(&vdev->buf_mgr.dqbuf_q.lock);
	osal_spin_lock_destroy(&vdev->event_q.lock);
	osal_spin_lock_destroy(&vdev->isp_err_lock);

	osal_wait_destroy(&vdev->isp_event_wait_q);
	osal_wait_destroy(&vdev->isp_dbg_wait_q);

	return ret;
}

void vi_set_tuning_dis(int pipe, int fe_ctrl, int post_ctrl)
{
	tuning_dis[0] = pipe;
	tuning_dis[1] = fe_ctrl;
	tuning_dis[2] = post_ctrl;
}

int vi_get_ion_buf(struct vi_dev *vdev, bool is_csi, uint8_t idx, struct _mempool *mempool)
{
	int ret = 0;
	uint64_t pAddr = 0;
	void *ion_v = NULL;
	struct isp_ctx *ctx = &vdev->ctx;
	char buf_name[64] = {0};

	mempool->base = 0x80000000;
	mempool->size = 0x40000000;
	mempool->byteused = 0;

	if (is_csi) {
		if (!ctx->is_rawreplay) {
			_vi_pre_fe_get_dma_size(ctx, idx);
		}
		_vi_pre_ai_isp_get_dma_size(ctx, idx);
	} else {
		_vi_get_pipe_dma_buf_size(ctx, idx);
	}

	if (mempool->byteused == 0) {
		vi_pr(VI_INFO, "sensor bypass not need dma size\n");
		osal_memset(mempool, 0, sizeof(struct _mempool));
		return 0;
	}

	sprintf(buf_name, "VI_%s_%d", is_csi ? "CSI" : "ISP", idx);

	ret = osal_ion_alloc((unsigned long *)&pAddr, &ion_v, (uint8_t *)buf_name, mempool->byteused, true);
	if (ret != 0) {
		vi_pr(VI_ERR, "VI ion alloc size(%d) failed.\n", mempool->byteused);
		osal_memset(mempool, 0, sizeof(struct _mempool));
		return ERR_VI_NOMEM;
	}

	mempool->base = pAddr;
	mempool->size = mempool->byteused;
	mempool->byteused = 0;

	vi_pr(VI_INFO, "%s dma buf paddr(0x%llx) size=0x%x\n",
	is_csi ? "CSI" : "ISP", mempool->base, mempool->size);

	return 0;
}

int vi_get_csi_ion_buf(struct vi_dev *vdev, enum sop_isp_raw raw_num)
{
	return vi_get_ion_buf(vdev, true, raw_num, &vdev->ctx.csi[raw_num].mempool);
}

int vi_get_isp_ion_buf(struct vi_dev *vdev, const uint8_t pipe)
{
	return vi_get_ion_buf(vdev, false, pipe, &vdev->ctx.pipe[pipe].mempool);
}

int vi_free_ion_buf(struct vi_dev *vdev, struct _mempool *mempool)
{
	int ret = 0;

	if (mempool == NULL) {
		vi_pr(VI_ERR, "VI ion buf is null.\n");
		return ERR_VI_NOMEM;
	}

	if (mempool->base) {
		ret = osal_ion_free(mempool->base);
		if (ret < 0) {
			vi_pr(VI_ERR, "free ion phy fail.\n");
			return ERR_SYS_ILLEGAL_PARAM;
		}
	}

	osal_memset(mempool, 0, sizeof(struct _mempool));

	return 0;
}
