// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#include "vpu_common.h"
#include "vc_clk_bundle.h"
#include "sys.h"
#include "drv_venc.h"

/* Keep VPU debug masks, but also honor the VENC runtime log level. */
#undef vpu_err
#define vpu_err(fmt, args...) DRV_VENC_ERR(fmt, ##args)
#undef vpu_log
#define vpu_log(fmt, args...) DRV_VENC_DBG(fmt, ##args)
#undef vpu_debug
#define vpu_debug(type, fmt, args...) \
	do { \
		if (vpu_dev_debug & (type)) \
			DRV_VENC_DBG(fmt, ##args); \
	} while (0)
#undef vpu_debug_enter
#define vpu_debug_enter() \
	do { \
		if (vpu_dev_debug & DEBUG_FUNCTION) \
			DRV_VENC_DBG("%s:%d: enter\n", __func__, __LINE__); \
	} while (0)
#undef vpu_debug_leave
#define vpu_debug_leave() \
	do { \
		if (vpu_dev_debug & DEBUG_FUNCTION) \
			DRV_VENC_DBG("%s:%d: leave\n", __func__, __LINE__); \
	} while (0)

#define VENC_DRIVER_NAME			"vepu"

#define MEM_ALIGN(x, a)         (((x)+(a)-1)&~((a)-1))
#define MAX_WIDTH 3840
#define ALIGN_PAGE_4K 4096
#define to_venc_info(info)		\
		osal_container_of(info, struct venc_hw_info, hw)
#define to_venc_job(ctx)		\
		osal_container_of(ctx, struct venc_job, vpu_job)
#define to_venc_dev(dev)		\
		osal_container_of(dev, struct venc_dev, vpu)

#define REG_BASE_MM       0x0
#define REG_BASE_SYS      0x1000
#define REG_BASE_MEM      0x2000
#define REG_BASE_STAT     0x2400
#define REG_BASE_ENC      0x2C00
#define REG_BASE_HDR      0x6C00
#define REG_BASE_CMDQ     0x8000
#define SKIP_TIME_OUT

enum VENC_CLASS_TYPE {
	VENC_CLASS_MM	  = 0,	/* mm */
	VENC_CLASS_MEM    = 1,	/* addr mem */
	VENC_CLASS_CMDQ	  = 2,	/* CMDQ */
	VENC_CLASS_MMU	  = 3,	/* fbc addr */
	VENC_CLASS_HDR	  = 4,	/* header cfg */
	VENC_CLASS_L2_DPB = 5,
	VENC_CLASS_L2_REF = 6,
	/*program data*/
	VENC_CLASS_ENC    = 7,	/* enc */
	VENC_CLASS_L2_TBL = 8,
	VENC_CLASS_SBM_EN = 9,

	/*result return*/
	VENC_CLASS_STAT	  = 0x10,	/* stat */
	VENC_CLASS_L2_MADI = VENC_CLASS_STAT + 1,
	VENC_CLASS_L2_QP = VENC_CLASS_STAT + 2,
	VENC_CLASS_L2_CUINF = VENC_CLASS_STAT + 3,
	VENC_CLASS_L2_RDO = VENC_CLASS_STAT + 4,
	/*over flow process*/
	VENC_CLASS_OVERFLOW = VENC_CLASS_L2_RDO + 1,
	VENC_CLASS_BUTT = VENC_CLASS_STAT + 5,
};

struct venc_reg_msg {
	u32 base_s;
	u32 base_e;
};

struct venc_hw_info {
	struct vpu_hw_info hw;
	/* for register range check */
	u32 reg_class;
	struct venc_reg_msg reg_msg[VENC_CLASS_BUTT];
	/* register info */
	u32 enc_wakeup_base;
	u32 enc_start_base;
	u32 enc_reset_base;
	u32 mm_src_read_base;
	u32 mm_cmdq_trig;
	u32 vbc_wakeup_base;
	u32 vbc_start_base;
	u32 vbd_start_base;
	u32 int_en_base;
	u32 int_mask_base;
	u32 int_clr_base;
	u32 int_sta_base;
	u32 enc_wdg_base;
	u32 err_mask;
	u32 st_enc;
	u32 nm_b_base;
	u32 nm_a_base;
	u32 iapu_base;
	u32 ilf_b_base;
	u32 ilf_a_base;
};
struct venc_job {
	struct vpu_job vpu_job;
	int fmt;
	struct venc_hw_info *hw_info;

	/* class register */
	struct {
		u32 valid;
		u32 *data;
		u32 size;
	} reg[VENC_CLASS_BUTT];

	u32 irq_status;
	/* req for current job */
	u32 w_req_cnt;
	struct vpu_request w_reqs[VPU_MAX_MSG_NUM];

	u32 r_req_cnt;
	u32 stm_overflow_save;
	struct vpu_request r_reqs[VPU_MAX_MSG_NUM];
	struct stream_overflow_s *r_ovfw_stream;
	struct stream_overflow_s save_ovfw_stream;
	u32 job_no;
};

struct venc_dev {
	struct vpu_dev vpu;
	struct venc_hw_info *hw_info;
	void *virt_addr;
	void *reg_top;
	void *reg_mmu;
	void *reg_vbc;
	u32 total_size;
	u32 iommu_enable;
	u32 enable_sec_axi;
	u32 mmu_dev_id;
	u64 venc_phy_addr;
	u64 nm_b_phy;
	u64 nm_a_phy;
	u64 iapu_phy;
	u64 ilf_b_phy;
	u64 ilf_a_phy;
};

static struct venc_hw_info venc_hw_info = {
	.reg_class = VENC_CLASS_BUTT,
	.reg_msg[VENC_CLASS_MM] = {
		.base_s = REG_BASE_MM,
		.base_e = REG_BASE_MM + 0x104,
	},
	.reg_msg[VENC_CLASS_MEM] = {
		.base_s = REG_BASE_MEM,
		.base_e = REG_BASE_MEM + 0xDC,
	},

	.reg_msg[VENC_CLASS_STAT] = {
		.base_s = REG_BASE_STAT,
		.base_e = REG_BASE_STAT + 0x138,
	},
	.reg_msg[VENC_CLASS_ENC] = {
		.base_s = REG_BASE_ENC,
		.base_e = REG_BASE_ENC + 0x90,
	},
	.reg_msg[VENC_CLASS_HDR] = {
		.base_s = REG_BASE_HDR,
		.base_e = REG_BASE_HDR + 0x168,
	},

	.reg_msg[VENC_CLASS_CMDQ] = {
		.base_s = REG_BASE_CMDQ + 0x80,
		.base_e = REG_BASE_CMDQ + 0xC8,
	},

	.reg_msg[VENC_CLASS_MMU] = {
		.base_s = 0,
		.base_e = 0x408,
	},

	.reg_msg[VENC_CLASS_L2_TBL] = {
		.base_s = REG_BASE_ENC + 0x80,
		.base_e = REG_BASE_ENC + 0x88,
	},

	.reg_msg[VENC_CLASS_L2_DPB] = {
		.base_s = REG_BASE_MEM + 0x80,
		.base_e = REG_BASE_MEM + 0x88,
	},

	.reg_msg[VENC_CLASS_L2_REF] = {
		.base_s = REG_BASE_HDR + 0x10c,
		.base_e = REG_BASE_HDR + 0x110,
	},

	.reg_msg[VENC_CLASS_L2_MADI] = {
		.base_s = REG_BASE_STAT + 0x38,
		.base_e = REG_BASE_STAT + 0x38,
	},

	.reg_msg[VENC_CLASS_L2_QP] = {
		.base_s = REG_BASE_STAT + 0x18,
		.base_e = REG_BASE_STAT + 0x14,
	},

	.reg_msg[VENC_CLASS_L2_CUINF] = {
		.base_s = REG_BASE_STAT + 0x100,
		.base_e = REG_BASE_STAT + 0x104,
	},

	.reg_msg[VENC_CLASS_L2_RDO] = {
		.base_s = REG_BASE_STAT + 0xA0,
		.base_e = REG_BASE_STAT + 0xA4,
	},

	.reg_msg[VENC_CLASS_SBM_EN] = {
		.base_s = 0,
		.base_e = 0x4,
	},

	.enc_wakeup_base = REG_BASE_SYS + 0x40,
	.enc_reset_base = REG_BASE_SYS,
	.mm_src_read_base = REG_BASE_MM + 0xB0,
	.mm_cmdq_trig = REG_BASE_MM + 0x104,
	.enc_start_base = REG_BASE_HDR + 0x100,
	.int_sta_base = REG_BASE_SYS + 0x8,
	.int_en_base = REG_BASE_SYS + 0x10,
#ifndef SKIP_TIME_OUT
	.err_mask = 0x80000000,
#endif
	.nm_b_base = REG_BASE_MEM,
	.nm_a_base = REG_BASE_MEM + 0x8,
	.iapu_base = REG_BASE_MEM + 0x30,
	.ilf_b_base = REG_BASE_MEM + 0x40,
	.ilf_a_base = REG_BASE_MEM + 0x48,
};

struct SYS_hA0 {
	union {
		struct {
			uint32_t reg_vc_cc_inval_go:1;
			uint32_t reg_vc_cc_sw_rst:1;
			uint32_t rsv_2_3:2;
			uint32_t reg_vc_cc_status_clr:1;
			uint32_t rsv_5_15:11;
			uint32_t reg_vc_cc_inv_done:16;
		};
		uint32_t val;
	};
};
struct  SYS_h00 {
	union {
		struct {
			uint32_t reg_vc_sw_rst_core:1;
			uint32_t reg_vc_sw_rst_fab:1;
			uint32_t reg_vc_sw_rst_sys:1;
		};
		uint32_t val;
	};
};
struct  SYS_h04 {
	union {
		struct {
			uint32_t reg_vc_sw_rst_core_done:1;
			uint32_t reg_vc_sw_rst_fab_done:1;
			uint32_t reg_vc_sw_rst_sys_done:1;
			uint32_t rsv_3_29:27;
			uint32_t reg_vc_slice_done:1;
			uint32_t reg_vc_pic_done:1;
		};
		uint32_t val;
	};
};

struct VBC_SYS_h00 {
	union {
		struct {
			/*VBC SW Reset Core engine;*/
			uint32_t reg_vbc_sw_rst_core:1;
			uint32_t rsv_1_3:3;
			/*VBC frame start*/
			uint32_t reg_frame_start:1;
			uint32_t rsv_5_15:11;
			/*VBC SW Reset Core engine done*/
			uint32_t reg_vbc_sw_rst_core_done:1;
			uint32_t rsv_17_30:14;
			/*VBC Picture Done*/
			uint32_t reg_vbc_pic_done:1;
		};
		uint32_t val;
	};
};

struct VBC_SYS_h10 {
	union {
		struct {
			/* Cache invalidate go */
			uint32_t reg_vbc_cc_inval_go:1;
			/*Cache SW reset*/
			uint32_t reg_vbc_cc_sw_rst:1;
			uint32_t rsv_2_3:2;
			/*Cache status clear*/
			uint32_t reg_vbc_cc_status_clr:1;
			uint32_t rsv_5_15:11;
			/*Cache invalidate done*/
			uint32_t reg_vbc_cc_inv_done:16;
		};
		uint32_t val;
	};
} VBC_SYS_h10;

struct VBC_SYS_h0C {
	union {
		struct {
			/* VBC clock gating enable for core engine */
			uint32_t reg_vbc_cg_en:1;
			/*VBC clock gating enable for local arbiter*/
			uint32_t reg_vbc_cg_larb_en:1;
			/*VBC clock  enable for VBD*/
			uint32_t reg_vbc_cg_vbd_en:1;
			uint32_t rsv_3_15:13;
			/*VBC clock wakeup*/
			uint32_t reg_vbc_ck_wakeup:1;
			uint32_t rsv_17_23:7;
			/*VBC clock status*/
			uint32_t reg_vbc_ck_status:8;
		};
		uint32_t val;
	};
};
extern struct sbm_dev *g_sbm_dev;
uint64_t first_done_pts;

static int venc_clean_class_msg(struct venc_job *job)
{
	return 0;
}

static int venc_limit_req_range(struct venc_job *job, int class,
			     struct vpu_request *req_in,
			     struct vpu_request *req_out)
{
	u32 base_s, base_e, req_e, s, e;
	struct venc_hw_info *hw = job->hw_info;

	if (class < VENC_CLASS_L2_DPB || class == VENC_CLASS_ENC
		|| class == VENC_CLASS_STAT) {
		base_s = hw->reg_msg[class].base_s;
		base_e = hw->reg_msg[class].base_e;
		req_e = req_in->offset + req_in->size - sizeof(u32);
		s = osal_max(req_in->offset, base_s);
		e = osal_min(req_e, base_e);

		req_out->offset = s;
		req_out->size = e - s + sizeof(u32);
		req_out->data = (u8 *)req_in->data + (s - req_in->offset);
		req_out->class_type = class;

		if (req_in->offset < base_s || req_e > base_e)
			vpu_err("warning reg size over, req off 0x%08x size %d class %d , base_s %d, req_e %d, base_e %d\n",
				req_in->offset, req_in->size, class,
				base_s, req_e, base_e);
	} else {
		req_out->offset = req_in->offset;
		req_out->size = req_in->size;
		req_out->data = req_in->data;
		req_out->class_type = class;
	}

	return 0;
}

static int venc_get_class_msg(struct venc_job *job,
				u32 calss, struct vpu_request *msg)
{
	bool found = false;
	u32 base_s;
	struct venc_hw_info *hw = job->hw_info;

	if (!msg)
		return OSAL_EINVAL;

	osal_memset(msg, 0, sizeof(*msg));
	if (calss < VENC_CLASS_BUTT && job->reg[calss].valid) {
		base_s = hw->reg_msg[calss].base_s;
		found = true;
		msg->offset = base_s;
		msg->size = job->reg[calss].size;
		msg->data = job->reg[calss].data;
	}
	return (found ? 0 : (OSAL_EINVAL));
}

static void *job_init(struct venc_job *job)
{
	int i = 0;

	for (i = 0; i < VENC_CLASS_BUTT; i++)
		job->reg[i].valid = 0;

	job->irq_status = 0;
	job->w_req_cnt = 0;
	job->r_req_cnt = 0;
	return 0;
}

static int venc_extract_job_msg(struct vpu_instance *instance,
				   struct venc_job *job,
				   struct vpu_job_msgs *msgs)
{
	u32 i;
	struct vpu_request *req;

	vpu_debug_enter();

	for (i = 0; i < msgs->req_cnt; i++) {
		req = &msgs->reqs[i];
		if (!req->size)
			continue;

		switch (req->cmd) {
		case VPU_CMD_SET_REG_WRITE: {
			struct vpu_request *wreq;
				if (req->class_type < VENC_CLASS_BUTT) {
					wreq = &job->w_reqs[job->w_req_cnt];
					venc_limit_req_range(job, req->class_type, req, wreq);
					job->reg[req->class_type].valid = 1;
					job->reg[req->class_type].size = wreq->size;
					job->reg[req->class_type].data = wreq->data;
					job->w_req_cnt++;
				}

		} break;
		case VPU_CMD_SET_REG_READ: {
			struct vpu_request *rreq;

			if (req->class_type < VENC_CLASS_OVERFLOW) {
				rreq = &job->r_reqs[job->r_req_cnt];
				venc_limit_req_range(job, req->class_type, req, rreq);
				job->reg[req->class_type].valid = 1;
				job->reg[req->class_type].size = rreq->size;
				job->reg[req->class_type].data = rreq->data;
				job->r_req_cnt++;
			}
			if (req->class_type == VENC_CLASS_OVERFLOW) {
				job->stm_overflow_save = 1;
				job->save_ovfw_stream.size = 0;
				if (job->save_ovfw_stream.phy_addr) {
					osal_ion_free(job->save_ovfw_stream.phy_addr);
					osal_memset(&job->save_ovfw_stream, 0, sizeof(struct stream_overflow_s));
				}
				job->r_ovfw_stream = (struct stream_overflow_s *)req->data;
			}
		} break;

		default:
			break;
		}
	}

	vpu_debug(DEBUG_TASK_INFO, "w_req_cnt=%d, r_req_cnt=%d\n",
		  job->w_req_cnt, job->r_req_cnt);

	vpu_debug_enter();
	return 0;
}

static void *venc_alloc_job(struct vpu_instance *instance,
			       struct vpu_job_msgs *msgs)
{
	int ret;
	struct venc_job *job = NULL;
	struct vpu_job *vpu_job = NULL;
	struct vpu_dev *vpu = instance->vpu;
	u32 i = 0;

	vpu_debug_enter();

	for (i = 0; i < MAX_TASK_CNT; i++) {
		job = (struct venc_job *)instance->job[i];
		if (!job->vpu_job.state)
			break;
		if (i == MAX_TASK_CNT) {
			vpu_err("can't found idel job");
			job = NULL;
		}
	}

	if (!job)
		return NULL;

	job_init(job);
	vpu_job = &job->vpu_job;
	vpu_job_init(instance, vpu_job);
	vpu_job->hw_info = vpu->var->hw_info;
	job->hw_info = to_venc_info(vpu_job->hw_info);
	/* extract reqs for current job */
	ret = venc_extract_job_msg(instance, job, msgs);
	if (ret)
		goto free_job;
	vpu_job->reg = job->reg[0].data;

	vpu_debug_leave();

	return vpu_job;

free_job:
	osal_vfree(job);
	return NULL;
}

static int vpu_reset_core(struct vpu_dev *vpu)
{
	struct venc_dev *enc = to_venc_dev(vpu);
	struct venc_hw_info *hw = enc->hw_info;
	int val = 0;
	struct SYS_h00 h00;
	struct SYS_h04 h04;
	int max_cnt = 1000;

	vpu_debug_enter();
	/* core reset */
	vpu_write(vpu, hw->int_en_base, 0); //set interrupt disable
	h00.val = vpu_read(vpu, hw->enc_reset_base + 0x0);
	h00.reg_vc_sw_rst_core = 0x1;
	vpu_write(vpu, hw->enc_reset_base + 0x0, h00.val);
	do {
		osal_udelay(5);
		h04.val = vpu_read(vpu, hw->enc_reset_base + 0x4);
		if (max_cnt == 0) {
			vpu_err("reset_core fail val = %x\n", val);
			break;
		}
		max_cnt--;
	} while (!h04.reg_vc_sw_rst_core_done);

	h00.reg_vc_sw_rst_core = 0;
	vpu_write(vpu, hw->enc_reset_base + 0x0, h00.val);
	vpu_debug_leave();
	return 0;
}

static int vpu_reset_cache(struct vpu_dev *vpu)
{
	struct venc_dev *enc = to_venc_dev(vpu);
	struct venc_hw_info *hw = enc->hw_info;
	struct SYS_hA0 ha0;
	int max_cnt = 1000;

	vpu_debug_enter();
	/* cache reset */
	vpu_write(vpu, hw->int_en_base, 0); //set interrupt disable
	ha0.val = vpu_read(vpu, hw->enc_reset_base + 0xa0);
	ha0.reg_vc_cc_inval_go = 1;
	vpu_write(vpu, hw->enc_reset_base + 0xa0, ha0.val);
	do {
		osal_udelay(5);
		ha0.val = vpu_read(vpu, hw->enc_reset_base + 0xa0);
		if (max_cnt == 0) {
			vpu_err("%s fail val = %x\n", __func__, ha0.val);
			break;
		}
		max_cnt--;
	} while (ha0.reg_vc_cc_inv_done != 0xffff);
	vpu_debug_leave();
	return 0;
}

static inline int vepu_write(void  *reg_base, u32 reg, u32 val)
{
	int idx = reg / sizeof(u32);

	vpu_debug(DEBUG_SET_REG,
		  "reg[%03d]:%04x: 0x%08x\n", idx, reg, val);

	reg_write(val, reg_base + reg);

	return 0;
}

static inline u32 vepu_read(void  *reg_base, u32 reg)
{
	u32 val = 0;
	int idx = reg / sizeof(u32);

	val = reg_read(reg_base + reg);
	vpu_debug(DEBUG_GET_REG,
		  "read reg[%03d]: %04x: 0x%08x\n", idx, reg, val);

	return val;
}

static int venc_run(struct vpu_dev *vpu, struct vpu_job *vpu_job)
{
	struct venc_dev *enc = to_venc_dev(vpu);
	struct venc_job *job = to_venc_job(vpu_job);
	struct venc_hw_info *hw = enc->hw_info;
	u32 i, j;
	int sbm_en = 0;
	int cmdq_en = 0;
	int axi_wc = 0x11111111;
	int axi_rc = 0x11111111;
	struct vpu_request msg;

	vpu_debug_enter();

	if (enc->enable_sec_axi) {
		axi_wc = 0x11112212;
		axi_rc = 0x11122121;
	}

	if (enc->iommu_enable) {
		int val = enc->mmu_dev_id;

		val = (val << 8) | enc->mmu_dev_id;
		reg_write(val, enc->reg_top + 0x74);
	}

	vpu_write(vpu, hw->int_en_base, 0); //set interrupt disable
	vpu_reset_core(vpu);
	vpu_reset_cache(vpu);
	vpu_write(vpu, hw->int_en_base, 0x2001); //set interrupt enable
	vpu_write(vpu, hw->enc_wakeup_base, 1); //wake up
	vpu_write(vpu, REG_BASE_SYS + 0x18, 0x4ffff);
	vpu_write(vpu, REG_BASE_SYS + 0x104, axi_wc);
	vpu_write(vpu, REG_BASE_SYS + 0x240, axi_rc);
	vepu_write(enc->reg_top, 0x40, 0x70000); //disable address remap
	vepu_write(enc->reg_top, 0x44, 0x0);
	for (i = 0; i <= VENC_CLASS_SBM_EN; i++) {
		int ret;
		u32 s, e, off;
		u32 *regs;

		ret = venc_get_class_msg(job, i, &msg);
		if (ret)
			continue;

		switch (i) {
		case VENC_CLASS_MM:
		case VENC_CLASS_MEM:
		case VENC_CLASS_HDR:
		case VENC_CLASS_ENC: {
			s = 0;
			e = s + msg.size / sizeof(u32);
			regs = (u32 *)msg.data;

			for (j = s; j < e; j++) {
				off = msg.offset + j * sizeof(u32);

				if (off == hw->enc_start_base) {
					/*reg_cabac_init_go skip*/
					continue;
				}

				if (off == hw->mm_src_read_base) {
					/*reg_read_src_go skip*/
					continue;
				}
				vpu_write_relaxed(vpu, off, regs[j]);
			}
		} break;
		case VENC_CLASS_L2_REF:
		case VENC_CLASS_L2_TBL: {
			e = msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			for (j = 0; j < e; j += 2) {
				vpu_write(vpu, msg.offset + 0x4, regs[j]);
				vpu_write(vpu, msg.offset, regs[j + 1]);
			}
		}break;
		case VENC_CLASS_L2_DPB: {
			e = msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			for (j = 0; j < e; j += 3) {
				vpu_write(vpu, msg.offset + 0x8, regs[j]);
				vpu_write(vpu, msg.offset + 0xc, regs[j + 1]);
				vpu_write(vpu, msg.offset, regs[j + 2]);
			}
		}break;
		case VENC_CLASS_MMU: {
			e = msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			for (j = 0; j < e; j++) {
				if (j == 0) {
					vepu_write(enc->reg_top, 0x40, regs[j]);
				} else {
					vepu_write(enc->reg_mmu, ((j - 1) << 2), regs[j]);
				}
			}
			//ve axaddr overwrite disable qos due to address remap bit31 is 0
			vepu_write(enc->reg_top, 0x44, 0x101);
		}break;
		case VENC_CLASS_SBM_EN: {
			regs = (u32 *)msg.data;
			sbm_en = regs[0];
		} break;
		case VENC_CLASS_CMDQ: {
			s = 0;
			e = s + msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			for (j = s; j < e; j++) {
				off = msg.offset + j * sizeof(u32);
				vpu_write_relaxed(vpu, off, regs[j]);
			}
			cmdq_en = 1;
			vpu_write_relaxed(vpu, REG_BASE_CMDQ + 0x24, 0);
			vpu_write_relaxed(vpu, REG_BASE_CMDQ + 0x04, 0x10);
			vpu_write_relaxed(vpu, REG_BASE_CMDQ + 0x14, 4);
			vpu_write_relaxed(vpu, REG_BASE_CMDQ + 0x1c, 0x1818);
		} break;
		default:
			break;
		}
	}
	/* init current job */
	osal_spin_lock(&vpu->dev_spin_lock);
	vpu->cur_job = vpu_job;
	osal_spin_unlock(&vpu->dev_spin_lock);
	flush_reg();
	if (sbm_en) {
		//ve axaddr overwrite as qos enable
		//vepu_write(enc->reg_top, 0x44, 0x1);
		vc_start_smb(0);
	}

	if (!cmdq_en) {
		vpu_write(vpu, hw->mm_src_read_base, 0x1); //reg_read_src_go
		vpu_write(vpu, hw->enc_start_base, 0x2); //reg_cabac_init_go

		vpu_debug(DEBUG_RUN, "%s instance %d job %d\n",
				__func__, vpu_job->instance->index, vpu_job->job_index);
		vpu_write(vpu, hw->enc_start_base, 0x1); /*reg_slice_go*/
	} else {
		vpu_write(vpu, hw->mm_cmdq_trig, 0x1);
	}
	vpu_time_diff(vpu_job, "run");
	vpu_time_record(vpu_job);
	if (sbm_en)
		sbm_dump_reg(vpu);

	vpu_debug_leave();

	return 0;
}


void venc_dump_dbg(struct vpu_dev *vpu)
{
	u32 i;

	if (!(vpu_dev_debug & DEBUG_DUMP_ERR_REG))
		return;
	vpu_err("=== %s ===\n", __func__);
	for (i = 0; i < VENC_CLASS_BUTT; i++) {
		u32 j, s, e;

		s = venc_hw_info.reg_msg[i].base_s;
		e = venc_hw_info.reg_msg[i].base_e;
		if (i == VENC_CLASS_L2_DPB ||
				  i == VENC_CLASS_L2_REF ||
				  i == VENC_CLASS_L2_TBL)
			continue;

		for (j = s; j <= e; j += 4)
			vpu_err("reg[0x%0x] = 0x%08x\n", j, vpu_read(vpu, j));
	}
	vpu_err("=== %s ===\n", __func__);
}

static int venc_init(struct vpu_dev *vpu)
{
	return 0;
}

static int venc_reset(struct vpu_dev *vpu)
{
	vpu_reset_core(vpu);
	return 0;
}

static int venc_clk_on(struct vpu_dev *vpu)
{
	/* Whole bundle: bus (clk_axi_video_codec, shared with jpeg via CCF)
	 * + core (clk_vc_src0, shared) + apb (clk_apb_h264c, private).
	 * coda9 cannot gate per frame (dual-OS small core), so callers hold
	 * this for the whole session. */
	return vc_clk_bundle_on(&vpu->clk_bundle);
}

static int venc_clk_off(struct vpu_dev *vpu)
{
	return vc_clk_bundle_off(&vpu->clk_bundle);
}

static int venc_set_freq(struct vpu_dev *vpu, struct vpu_job *vpu_job)
{
	//struct venc_dev *enc = to_venc_dev(vpu);
	//struct venc_job *job = to_venc_job(vpu_job);

	return 0;
}

static int venc_irq(struct vpu_dev *vpu)
{
	struct venc_dev *enc = to_venc_dev(vpu);
	struct venc_hw_info *hw = enc->hw_info;
	struct vpu_job *vpu_job = vpu->cur_job;

	vpu_debug_enter();
	vpu->irq_status = vpu_read(vpu, hw->int_sta_base);
	vpu->irq_vec = vpu_read(vpu, REG_BASE_SYS + 0x14);

	if (!vpu->irq_status)
		return OSAL_IRQ_NONE;

	if (!vpu_job) {
		u32 int_en_val = vpu_read(vpu, hw->int_en_base) | (1 << 31);
		vpu_log("job is NULL\n");
		vpu_write(vpu, hw->int_en_base, int_en_val);
		return OSAL_IRQ_NONE;
	}
#ifdef SKIP_TIME_OUT
	if ((vpu->irq_vec & 0x80000000) && !vpu_job->timeout_skip) {
		u32 int_en_val = vpu_read(vpu, hw->int_en_base) | (1 << 31);

		vpu_job->timeout_skip = 1;
		vpu_write(vpu, hw->int_en_base, int_en_val);
		return OSAL_IRQ_NONE;
	}
#endif

	vpu_write(vpu, hw->int_en_base, (1 << 31));
	vpu_debug_leave();
	return OSAL_IRQ_WAKE_THREAD;
}

static int venc_overflow_copy(struct vpu_dev *vpu, struct venc_job *job)
{
	u32 bs_low = 0, bs_up = 0;
	u32 reg_val = 0;
	u32 reg_h80 = 0;
	u32 bs_start = vpu_read(vpu, REG_BASE_MM + 0xD0) & 0xfffffff0;
	u32 bs_end = vpu_read(vpu, REG_BASE_MM + 0xD8);
	int ret = 0;

	bs_low = vpu_read(vpu, REG_BASE_MM + 0xF4);
	bs_up = vpu_read(vpu, REG_BASE_MM + 0xFC);
	vpu_debug(DEBUG_RING_BUF, "bs_start = %x bs_end=%x bs_low %x bs_up %x\n",
		bs_start, bs_end, bs_low, bs_up);
	if (bs_end <= bs_start) {
		if(bs_start < bs_low || bs_up < bs_end) {
			vpu_log("stream address set may wrong\n");
		} else {
			ret = vpu_save_overflow_stream(&job->save_ovfw_stream, bs_up - bs_start,  bs_start);
			ret = vpu_save_overflow_stream(&job->save_ovfw_stream, bs_end - bs_low,  bs_low);
		}
	} else {
		ret = vpu_save_overflow_stream(&job->save_ovfw_stream, bs_end - bs_start,  bs_start);
	}
	vpu->overflow_status = 0;
	vpu->overflow_flag = 1;
	vpu_write(vpu, REG_BASE_MM + 0xD0, bs_start);
	vpu_write(vpu, REG_BASE_MM + 0xD8, bs_end);
	vpu_write(vpu, REG_BASE_MM + 0xF4, bs_low);
	vpu_write(vpu, REG_BASE_MM + 0xFC, bs_up);
	reg_h80 = vpu_read(vpu, REG_BASE_MM + 0x80);
	reg_val = vpu_read(vpu, REG_BASE_MM + 0xF0);
	reg_val |= (0x1 << 8);
	reg_h80 = reg_h80 & (~(0x1 << 16)); //clr slr hdr
	vpu_write(vpu, REG_BASE_MM + 0x80, reg_h80);
	if (ret) {
		vpu_log("copy fail drop overflow bs\n");
		job->stm_overflow_save = 0;
		job->save_ovfw_stream.size = 0;
	}
	vpu->irq_vec = vpu_read(vpu, REG_BASE_SYS + 0x14);
	vpu_write(vpu, REG_BASE_SYS + 0x10, 0x2001);
	vpu_write(vpu, REG_BASE_MM + 0xF0, reg_val);
	return ret;
}

static int venc_isr(struct vpu_dev *vpu)
{
	struct venc_job *job = NULL;
	struct venc_dev *enc = to_venc_dev(vpu);
	struct vpu_job *vpu_job = vpu->cur_job;

	vpu_debug_enter();
	if (!vpu_job)
		return OSAL_IRQ_HANDLED;

	job = to_venc_job(vpu_job);
	job->irq_status = vpu->irq_status;

	if (!vpu->overflow_status)
		vpu->overflow_status  = (vpu->irq_vec & 0x2000) ? 1 : 0;

	vpu_debug(DEBUG_IRQ_STATUS, "job %d fmt %d irq_status 0x%08x\n",
			vpu_job->job_index, job->fmt, job->irq_status);
	vpu_debug(DEBUG_IRQ_STATUS, "irq_vec 0x%08x bs_len %d\n", vpu->irq_vec,
		vpu_read(vpu, REG_BASE_STAT + 0x4C));
	if ((vpu->irq_vec & 0x2000) && job->stm_overflow_save) {
		clear_bit(TASK_STATE_HANDLE, &vpu_job->state);
		venc_overflow_copy(vpu, job);
		if (!(vpu->irq_vec & 0x1)) {
			return OSAL_IRQ_HANDLED;
		} else {
			int cnt = 200;
			int status = 0;

			/* due to cache, when overflow cause, the enc will go on
			 * and write bs to cache, at this moment, frame ready, it will not
			 * generate a new irq, so we need poll to check frame done.
			 */
			do {
				status = vpu_read(vpu, REG_BASE_SYS + 0x8);
				if (status & 0x200)
					break;
				osal_udelay(5);
			} while (cnt--);
			set_bit(TASK_STATE_HANDLE, &vpu_job->state);
		}
	}
	if ((vpu->irq_vec & enc->hw_info->err_mask) && !vpu->overflow_status) {
		vpu_log("job %d fmt %d irq_status 0x%08x\n",
			vpu_job->job_index, job->fmt,  job->irq_status);
		osal_atomic_inc_return(&vpu->reset_request);
		/* dump register */
		if (vpu_debug_unlikely(DEBUG_DUMP_ERR_REG)) {
			vpu_debug(DEBUG_DUMP_ERR_REG, "irq_status: %08x\n",
					job->irq_status);
			venc_dump_dbg(vpu);
		}
	}

	if (!first_done_pts) {
		osal_timeval tv;

		osal_gettimeofday(&tv);
		first_done_pts = tv.tv_sec * 1000000 + tv.tv_usec;
	}
	vpu_job_finish(vpu_job->instance, vpu_job);
	vpu_debug_leave();
	return OSAL_IRQ_WAKE_THREAD;
}

static int venc_finish(struct vpu_dev *vpu,
			 struct vpu_job *vpu_job)
{
	struct venc_job *job = to_venc_job(vpu_job);
	struct vpu_request *req;
	u32 i, j;
	u32 cycle = 0, enc_bw = 0;
	u32 *reg;

	vpu_debug_enter();
	if (vpu->irq_vec & 0x80000000)
		venc_dump_dbg(vpu);

	vpu_write(vpu, REG_BASE_STAT + 0x110, 1);
	cycle =  vpu_read(vpu, REG_BASE_STAT + 0x114);

	vpu_write(vpu, REG_BASE_STAT + 0x110, 0x101);
	enc_bw =  vpu_read(vpu, REG_BASE_STAT + 0x114);
	vpu_debug(DEBUG_SHOW_PERF, "new get cycle0 %d enc_bw1 %d\n", cycle, enc_bw);

	vpu_write(vpu, REG_BASE_STAT + 0x110, 0x301);
	enc_bw =  vpu_read(vpu, REG_BASE_STAT + 0x114);
	vpu_debug(DEBUG_SHOW_PERF, "enc_bw3 %d\n", enc_bw);
	vpu_write(vpu, REG_BASE_STAT + 0x110, 0x501);
	enc_bw =  vpu_read(vpu, REG_BASE_STAT + 0x114);
	vpu_debug(DEBUG_SHOW_PERF, "enc_bw5 %d\n", enc_bw);
	vpu_write(vpu, REG_BASE_STAT + 0x110, 0x701);
	enc_bw =  vpu_read(vpu, REG_BASE_STAT + 0x114);
	vpu_debug(DEBUG_SHOW_PERF, "enc_bw7 %d\n", enc_bw);

	for (i = 0; i < job->r_req_cnt; i++) {
		u32 off;
		u32 bs_low = 0, bs_up = 0;

		req = &job->r_reqs[i];
		reg = (u32 *)req->data;
		switch (req->class_type) {
		case VENC_CLASS_STAT:
			for (j = 0; j < req->size / sizeof(u32); j++) {
				off =  req->offset + j * sizeof(u32);
				reg[j] = vpu_read(vpu, off);
				vpu_debug(DEBUG_GET_STATUS, "status[%04x]: %08x\n",
					j * 4, reg[j]);
			}
			reg[1] = vpu->overflow_status;
			reg[2] = cycle / 600;
			reg[3] = enc_bw;
			bs_low = vpu_read(vpu, REG_BASE_MM + 0xF4);
			bs_up = vpu_read(vpu, REG_BASE_MM + 0xFC);

			if ((bs_up - bs_low) < reg[19] || job->save_ovfw_stream.size >  reg[19]) {
				u32 bs_start = vpu_read(vpu, REG_BASE_MM + 0xD0) & 0xfffffff0;
				u32 bs_end = vpu_read(vpu, REG_BASE_MM + 0xD8);
				vpu_debug(DEBUG_RING_BUF,
					"vpu->overflow_flag %d, hw len %d, ovfw_stream.size %d\n",
					vpu->overflow_flag, reg[19], job->save_ovfw_stream.size);
				vpu_debug(DEBUG_RING_BUF,
					"bs_low %x bs_up %x bs_start %x bs_end %x\n",
					bs_low, bs_up, bs_start, bs_end);
			}
			vpu->overflow_flag = 0;
			break;
		case VENC_CLASS_L2_MADI:
			for (j = 0; j < req->size / 4; j++) {
				u32 val = 1;

				val |= (j << 1);
				vpu_write(vpu, REG_BASE_STAT + 0x38, val);
				reg[j] = (vpu_read(vpu, REG_BASE_STAT + 0x38) >> 8);
				vpu_debug(DEBUG_GET_STATUS, "status[%04x]: %08x\n",
					j * 4, reg[j]);
			}
			break;
		case VENC_CLASS_L2_CUINF:
			for (j = 0; j < req->size / 4; j++) {
				u32 val = 1;

				val |= (j << 8);
				vpu_write(vpu, REG_BASE_STAT + 0x100, val);
				reg[j] = vpu_read(vpu, REG_BASE_STAT + 0x104);
				vpu_debug(DEBUG_GET_STATUS, "status[%04x]: %08x\n",
					j * 4, reg[j]);
			}
			break;
		case VENC_CLASS_L2_QP:
			for (j = 0; j < req->size / 4; j++) {
				u32 val = 1;

				val |= (j << 8);
				vpu_write(vpu, REG_BASE_STAT + 0x18, val);
				reg[j] = vpu_read(vpu, REG_BASE_STAT + 0x1c);
				vpu_debug(DEBUG_GET_STATUS, "status[%04x]: %08x\n",
					j * 4, reg[j]);
			}
			break;
		case VENC_CLASS_L2_RDO:
			for (j = 0; j < req->size / 4; j++) {
				u32 val = 1;

				val |= (j << 8);
				vpu_write(vpu, REG_BASE_STAT + 0xA0, val);
				reg[j] = (vpu_read(vpu, REG_BASE_STAT + 0xA4) & 0x3ffff);
				vpu_debug(DEBUG_GET_STATUS, "status[%04x]: %08x\n",
					j * 4, reg[j]);
			}
			break;
		default:
			break;
		}
	}

	if (job->stm_overflow_save && job->r_ovfw_stream
		&& job->save_ovfw_stream.size) {
		job->r_ovfw_stream->stream = job->save_ovfw_stream.stream;
		job->r_ovfw_stream->size = 	job->save_ovfw_stream.size;
	}
	vpu_debug_leave();

	return 0;
}

static int venc_free_job(struct vpu_instance *instance, struct vpu_job *vpu_job)
{
	struct venc_job *job = to_venc_job(vpu_job);

	vpu_job_finalize(instance, vpu_job);
	venc_clean_class_msg(job);
	return 0;
}

static int venc_init_instance(struct vpu_instance *instance)
{
	struct venc_job *job = NULL;
	u32 i = 0;

	if (!instance) {
		vpu_err("instance is null\n");
		return OSAL_EINVAL;
	}

	for (i = 0; i < MAX_TASK_CNT; i++) {
		job = osal_vzalloc(sizeof(*job));
		if (!job)
			goto fail;
		instance->job[i] = job;
	}
	return 0;

fail:
	if (job) {
		venc_clean_class_msg(job);
		osal_vfree(job);
	}
	for (i = 0 ; i < MAX_TASK_CNT; i++) {
		struct venc_job *job = (struct venc_job *)instance->job[i];

		if (job) {
			venc_clean_class_msg(job);
			osal_vfree(job);
		}
	}
	return -1;//OSAL_ENOMEM;
}

static int venc_free_instance(struct vpu_instance *instance)
{
	if (instance) {
		u32 i = 0;

		for (i = 0; i < MAX_TASK_CNT; i++) {
			struct venc_job *job = (struct venc_job *)instance->job[i];

			if (job) {
				venc_clean_class_msg(job);
				if (job->save_ovfw_stream.phy_addr) {
					osal_ion_free(job->save_ovfw_stream.phy_addr);
				}
				osal_vfree(job);
			}
		}
	}
	return 0;
}

static u64 venc_get_shared_buf(struct vpu_dev *vpu)
{
	struct venc_dev *enc = to_venc_dev(vpu);
	return MEM_ALIGN(enc->venc_phy_addr, ALIGN_PAGE_4K);
}

static struct vpu_hw_ops venc_hw_ops = {
	.init = venc_init,
	.clk_on = venc_clk_on,
	.clk_off = venc_clk_off,
	.set_freq = venc_set_freq,
	.reset = venc_reset,
};

static struct vpu_dev_ops venc_dev_ops = {
	.alloc_job = venc_alloc_job,
	.run = venc_run,
	.irq = venc_irq,
	.isr = venc_isr,
	.finish = venc_finish,
	.free_job = venc_free_job,
	.init_instance = venc_init_instance,
	.free_instance = venc_free_instance,
	.result = NULL,
	.wait_result = NULL,
	.sbm_irq = venc_sbm_irq,
	.get_share_buf = venc_get_shared_buf,
};

static const struct vpu_dev_var venc_data = {
	.device_type = VPU_DEVICE_VEPU,
	.hw_info = &venc_hw_info.hw,
	.hw_ops = &venc_hw_ops,
	.dev_ops = &venc_dev_ops,
};
struct vpu_dev *venc_probe(struct dev_info *vepu_io, struct vpu_manager *manager)
{
	int ret = 0;
	struct venc_dev *enc = NULL;
	struct vpu_dev *vpu = NULL;
	// int iapu_size = MEM_ALIGN(((MAX_WIDTH + 63) / 64) * 128, 1024);
	// int ilf_b_size = MEM_ALIGN(((MAX_WIDTH + 63) / 64) * 512, 1024);
	// int nm_b_size = MEM_ALIGN(((MAX_WIDTH + 255) / 256) * 16 * 16, 1024);
	// int total_size = iapu_size + ilf_b_size + nm_b_size;

	enc = osal_vzalloc(sizeof(*enc));
	if (!enc)
		return NULL;//OSAL_ENOMEM;

	vpu = &enc->vpu;
	vpu->jobqueue_node = VPU_DEVICE_VEPU;
	vpu->var = &venc_data;

	vpu->irq = vepu_io->vpu_irq;
	vpu->coda_poll_mode = vepu_io->keep_clocks_on;
	vpu->reg_base = vepu_io->reg_base;
	enc->reg_mmu = vepu_io->mmu_reg_base;
	enc->reg_top = vepu_io->reg_top;
	vpu->sbm_ctx.mmu_reg_base = enc->reg_mmu;
	vpu->sbm_ctx.s_sbm_irq = vepu_io->sbm_irq;
	vpu->sbm_ctx.sbm_reg_base = vepu_io->sbm_reg_base;
	/*
	 * Clock bundle (cv190x roles):
	 *   bus  = clk_axi_video_codec  (shared with jpeg via CCF enable count)
	 *   core = clk_vc_src0          (shared with jpeg via CCF enable count)
	 *         + clk_h264c           (CODA9 core, private; optional - DT
	 *                                without it just yields a NULL add)
	 *   apb  = clk_apb_h264c        (private)
	 * The legacy vpu_clk/vpu_apb_clk aliases stay NULL/private; the bundle
	 * is authoritative.  Platform glue (vpu_dev.c) passes the shared bus
	 * clock through dev_info.
	 */
	vc_clk_bundle_init(&vpu->clk_bundle);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_BUS, vepu_io->combo_axi_clk);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_CORE, vepu_io->clk);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_CORE, vepu_io->h264c_clk);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_APB, vepu_io->vpu_apb_clk);
	vpu->vpu_clk = NULL;
	vpu->vpu_apb_clk = vepu_io->vpu_apb_clk;

	ret = vpu_dev_probe(vpu, manager);
	if (ret)
		return NULL;

	g_sbm_dev = &vpu->sbm_ctx;
	osal_spin_lock_init(&vpu->sbm_ctx.s_sbm_lock);
	osal_wait_init(&vpu->sbm_ctx.s_sbm_interrupt_wait_q);

	/* Coda9 owns VPU completion IRQs. SBM remains on its dedicated line. */
	ret = osal_irq_request(vpu->sbm_ctx.s_sbm_irq,
		sbm_irq_handler, NULL, "venc_sbm", vpu);
	if (ret) {
		vpu_log("venc_sbm register interrupter runtime failed\n");
		goto failed;
	}
	vpu->sbm_irq_registered = true;

	enc->hw_info = to_venc_info(vpu->var->hw_info);

	vpu_dev_register_manager(vpu, vpu->manager);

	// {
	// 	int ret = 0;

	// 	enc->total_size = MEM_ALIGN(total_size, ALIGN_PAGE_4K) + ALIGN_PAGE_4K;
	// 	ret = osal_ion_alloc((unsigned long *)&enc->venc_phy_addr, &enc->virt_addr, (uint8_t *)"enc_iapu",
	// 			enc->total_size, 1);
	// 	if (ret)
	// 		goto failed;

	// 	enc->iapu_phy = MEM_ALIGN(enc->venc_phy_addr, ALIGN_PAGE_4K);
	// 	enc->ilf_b_phy  = enc->iapu_phy +  iapu_size;
	// 	enc->nm_b_phy =  enc->ilf_b_phy + ilf_b_size;
	// }
	return vpu;
failed:
	if (vpu->sbm_irq_registered)
		osal_irq_free(vpu->sbm_ctx.s_sbm_irq, vpu);
	g_sbm_dev = NULL;
	osal_wait_destroy(&vpu->sbm_ctx.s_sbm_interrupt_wait_q);
	osal_spin_lock_destroy(&vpu->sbm_ctx.s_sbm_lock);
	if (vpu->irq_registered)
		osal_irq_free(vpu->irq, vpu);
	vpu_dev_remove(&enc->vpu);
	return NULL;
}

int venc_remove(struct vpu_dev *vpu)
{
	struct venc_dev *enc = to_venc_dev(vpu);
	if (enc->venc_phy_addr)
		osal_ion_free(enc->venc_phy_addr);
	if (vpu->irq_registered)
		osal_irq_free(vpu->irq, vpu);
	if (vpu->sbm_irq_registered)
		osal_irq_free(vpu->sbm_ctx.s_sbm_irq, vpu);
	if (g_sbm_dev == &vpu->sbm_ctx)
		g_sbm_dev = NULL;
	vpu_dev_remove(&enc->vpu);
	osal_wait_destroy(&enc->vpu.sbm_ctx.s_sbm_interrupt_wait_q);
	osal_spin_lock_destroy(&enc->vpu.sbm_ctx.s_sbm_lock);
	osal_vfree(enc);
	return 0;
}
