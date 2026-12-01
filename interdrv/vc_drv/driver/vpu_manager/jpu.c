/* SPDX-License-Identifier: (GPL-2.0+ OR MIT) */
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

#define JPU_DRIVER_NAME			"jpu"

#define UNUSED(x)	((void)(x))


#define to_jpu_info(info)		\
		osal_container_of(info, struct jpu_hw_info, hw)
#define to_jpu_job(ctx)		\
		osal_container_of(ctx, struct jpu_job, vpu_job)
#define to_jpu_dev(dev)		\
		osal_container_of(dev, struct jpu_dev, vpu)

#define REG_JPEG_PIC_START  0x0
#define REG_JPEG_PIC_STATUS 0x4
#define REG_JPEG_INTR_MASK  0xC0
#define REG_JPEG_CYCLE_INFO_REG  0xC8
#define REG_JPEG_HUFF_CTRL  0x80
#define REG_JPEG_HUFF_ADDR  0x84
#define REG_JPEG_HUFF_DATA  0x88
#define REG_JPEG_QMAT_CTRL  0x90
#define REG_JPEG_QMAT_DATA  0x98

#define REG_JPEG_GBU_08BIT  0x120
#define REG_JPEG_GBU_16BIT  0x124
#define REG_JPEG_GBU_24BIT  0x128
#define REG_JPEG_GBU_32BIT  0x12C

#define REG_JPEG_BBC_ENDADDR 0x208
#define REG_JPEG_BBC_WR_PTR 0x20C
#define REG_JPEG_BBC_RD_PTR 0x210
#define REG_JPEG_BBC_EXT_ADDR 0x214
#define REG_JPEG_BBC_INT_ADDR 0x218
#define REG_JPEG_BBC_DATA_CNT 0x21C
#define REG_JPEG_BBC_COMMAND  0x220
#define REG_JPEG_BBC_CTRL     0x228
#define REG_JPEG_BBC_CUR_POS  0x22C
#define REG_JPEG_BBC_BAS_ADDR 0x230
#define REG_JPEG_BBC_FLUSH_CMD 0x238
#define REG_JPEG_BBC_BUSY_REG  0x224
#define REG_JPEG_BBC_STRM_CTRL_REG  0x234

enum JPU_CLASS_TYPE {
    /*for jpeg*/
	JPU_CLASS_DEC_INFO   = 0,
	JPU_CLASS_BBC,
	JPU_CLASS_GBU,
	JPU_CLASS_MC,
	JPU_CLASS_HUFF,
	JPU_CLASS_QMAT,
	JPU_CLASS_GBU_BUF,
	/*handle bbc interrupt*/
	JPU_CLASS_RESET_BUF,
	JPU_CLASS_SBM_ON,
	/*jpeg result return*/
	JPU_CLASS_PIC_STATUS,
	JPU_CLASS_BBC_WR_PTR,

	JPU_CLASS_BUTT,
};

typedef enum {
	JPEG_START_PIC = 0,
	JPEG_START_INIT,
	JPEG_START_STOP,
	JPEG_START_PARTIAL
} JpegStartCmd;

struct jpu_reg_msg {
	u32 base_s;
	u32 base_e;
};

typedef enum {
	INT_JPEG_DONE = 0,
	INT_JPEG_ERROR = 1,
	INT_JPEG_BIT_BUF_EMPTY = 2,
	INT_JPEG_BIT_BUF_FULL = 2,
	INT_JPEG_PARIAL_OVERFLOW = 3,
	INT_JPEG_PARIAL_BUF0_EMPTY = 4,
	INT_JPEG_PARIAL_BUF1_EMPTY,
	INT_JPEG_PARIAL_BUF2_EMPTY,
	INT_JPEG_PARIAL_BUF3_EMPTY,
	INT_JPEG_BIT_BUF_STOP
} JpegInterrupt;

struct jpu_hw_info {
	struct vpu_hw_info hw;
	/* for register range check */
	u32 reg_class;
	struct jpu_reg_msg reg_msg[JPU_CLASS_BUTT];
};

struct jpu_job {
	struct vpu_job vpu_job;
	int fmt;
	struct jpu_hw_info *hw_info;

	/* class register */
	struct {
		u32 valid;
		u32 *data;
		u32 size;
	} reg[JPU_CLASS_BUTT];

	u32 irq_status;
	/* req for current job */
	u32 w_req_cnt;
	struct vpu_request w_reqs[VPU_MAX_MSG_NUM];

	u32 r_req_cnt;
	struct vpu_request r_reqs[VPU_MAX_MSG_NUM];

	u32 job_no;

	u32 reserve_stream_en;
	struct stream_overflow_s save_ovfw_stream;
};

struct jpu_dev {
	struct vpu_dev vpu;
	struct jpu_hw_info *hw_info;
};

static struct jpu_hw_info jpu_hw_info = {
	.reg_class = JPU_CLASS_BUTT,
	.reg_msg[JPU_CLASS_BBC] = {
		.base_s = 0x208,
		.base_e = 0x238,
	},
	.reg_msg[JPU_CLASS_GBU] = {
		.base_s =  0x100,
		.base_e = 0x164,
	},
	.reg_msg[JPU_CLASS_MC] = {
		.base_s = 0,
		.base_e = 0x0F8,
	},
};

static u32 swap_endian(u32 val)
{
	return ((val & 0x000000FF) << 24) |
			((val & 0x0000FF00) << 8) |
			((val & 0x00FF0000) >> 8) |
			((val & 0xFF000000) >> 24);
}

static int jpu_clean_class_msg(struct jpu_job *job)
{

#if 0
	u32 i;
	u32 reg_class = job->hw_info->reg_class;
	for (i = 0; i < reg_class; i++) {
		if (job->reg[i].data) {
			job->reg[i].data = NULL;
			job->reg[i].valid = 0;
		}
	}
#endif
	return 0;
}

static int jpu_limit_req_range(struct jpu_job *job, int class,
			     struct vpu_request *req_in,
			     struct vpu_request *req_out)
{
	req_out->offset = req_in->offset;
	req_out->size = req_in->size;
	req_out->data = req_in->data;
	req_out->class_type = class;
	return 0;
}

static int jpu_get_class_msg(struct jpu_job *job,
				u32 class, struct vpu_request *msg)
{
	bool found = false;
	u32 base_s;
	struct jpu_hw_info *hw = job->hw_info;

	if (!msg)
		return OSAL_EINVAL;

	osal_memset(msg, 0, sizeof(*msg));
	if (class < JPU_CLASS_BUTT && job->reg[class].valid) {
		if (class == JPU_CLASS_HUFF || class == JPU_CLASS_QMAT ||
			class == JPU_CLASS_GBU_BUF) {
			found = true;
			msg->size = job->reg[class].size;
			msg->data = job->reg[class].data;
		} else {
			base_s = hw->reg_msg[class].base_s;
			found = true;
			msg->offset = base_s;
			msg->size = job->reg[class].size;
			msg->data = job->reg[class].data;
		}
	}
	return found ? 0 : (OSAL_EINVAL);
}

static void jpu_job_init(struct jpu_job *job)
{
	int i = 0;
	for (i = 0; i < JPU_CLASS_BUTT; i++) {
		job->reg[i].valid = 0;
	}

	job->irq_status = 0;
	job->w_req_cnt = 0;
	job->r_req_cnt = 0;
}

static int jpu_extract_job_msg(struct vpu_instance *instance,
				   struct jpu_job *job,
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
				if (req->class_type < JPU_CLASS_BUTT) {
					wreq = &job->w_reqs[job->w_req_cnt];
					jpu_limit_req_range(job, req->class_type, req, wreq);
					job->reg[req->class_type].valid = 1;
					job->reg[req->class_type].size = wreq->size;
					job->reg[req->class_type].data = wreq->data;
					job->w_req_cnt++;
				}

		} break;
		case VPU_CMD_SET_REG_READ: {
			struct vpu_request *rreq;
			if (req->class_type < JPU_CLASS_BUTT) {
				rreq = &job->r_reqs[job->r_req_cnt];
				jpu_limit_req_range(job, req->class_type, req, rreq);
				job->reg[req->class_type].valid = 1;
				job->reg[req->class_type].size = rreq->size;
				job->reg[req->class_type].data = rreq->data;
				job->r_req_cnt++;
			}
		} break;

		default: {
			break;
		}
		}
	}

	vpu_debug(DEBUG_TASK_INFO, "w_req_cnt=%d, r_req_cnt=%d\n",
		  job->w_req_cnt, job->r_req_cnt);

	vpu_debug_enter();
	return 0;
}

static int jpu_clear_status(struct vpu_dev *vpu)
{
	vpu_write_relaxed(vpu, REG_JPEG_PIC_STATUS, vpu_read(vpu, REG_JPEG_PIC_STATUS));
	return 1;
}


static int jpu_init(struct vpu_dev *vpu)
{
	return 0;
}

static int jpu_clk_on(struct vpu_dev *vpu)
{
	/* Whole bundle (cv184x/cv190x roles):
	 *   bus  = clk_axi_video_codec (shared with coda9 via CCF enable count)
	 *   core = clk_vc_src0 (cv190x: shared with coda9) + clk_vc_src1
	 *   apb  = clk_apb_jpeg (private)
	 * jpeg gates per job: on/off wrap each job. */
	return vc_clk_bundle_on(&vpu->clk_bundle);
}

static int jpu_clk_off(struct vpu_dev *vpu)
{
	return vc_clk_bundle_off(&vpu->clk_bundle);
}

static int jpu_set_freq(struct vpu_dev *vpu, struct vpu_job *vpu_job)
{
	//struct jpu_dev *enc = to_jpu_dev(vpu);
	//struct jpu_job *job = to_jpu_job(vpu_job);

	return 0;
}

static int jpu_init_codec_status(struct vpu_dev *vpu)
{
	vpu_debug_enter();

	vpu_write_relaxed(vpu, REG_JPEG_PIC_START, 1 << JPEG_START_INIT);
	jpu_clear_status(vpu);

	vpu_debug_leave();

	return 0;
}

static int jpu_sw_reset(struct vpu_dev *vpu)
{
	u64 stream_buf_start_addr;
	u64 stream_buf_end_addr;
	u64 stream_wr_ptr;
	u64 stream_rd_ptr;

	if (vpu->hw_ops->clk_on)
		vpu->hw_ops->clk_on(vpu);
	stream_buf_start_addr = vpu_read_relaxed(vpu, REG_JPEG_BBC_BAS_ADDR);
	stream_buf_end_addr = vpu_read_relaxed(vpu, REG_JPEG_BBC_ENDADDR);
	stream_wr_ptr = vpu_read_relaxed(vpu, REG_JPEG_BBC_RD_PTR);
	stream_rd_ptr = vpu_read_relaxed(vpu, REG_JPEG_BBC_WR_PTR);

	jpu_init_codec_status(vpu);

	vpu_write_relaxed(vpu, REG_JPEG_BBC_BAS_ADDR, stream_buf_start_addr);
	vpu_write_relaxed(vpu, REG_JPEG_BBC_ENDADDR, stream_buf_end_addr);
	vpu_write_relaxed(vpu, REG_JPEG_BBC_RD_PTR, stream_rd_ptr);
	vpu_write_relaxed(vpu, REG_JPEG_BBC_WR_PTR, stream_wr_ptr);
	if (vpu->hw_ops->clk_off)
		vpu->hw_ops->clk_off(vpu);
	return 0;
}

static int jpu_reset_bitstream_buffer(struct vpu_dev *vpu, u64 start_addr)
{
	vpu_write_relaxed(vpu, REG_JPEG_BBC_RD_PTR, start_addr);
	vpu_write_relaxed(vpu, REG_JPEG_BBC_WR_PTR, start_addr);
	return 0;
}

static int jpu_reset(struct vpu_dev *vpu)
{
	// struct jpu_dev *enc = to_jpu_dev(vpu);
	// struct jpu_hw_info *hw = enc->hw_info;
	// vpu_debug_enter();
	// /* core reset */
	// vpu_debug_leave();

	return 0;
}

static void *jpu_alloc_job(struct vpu_instance *instance,
			       struct vpu_job_msgs *msgs)
{
	int ret;
	struct jpu_job *job = NULL;
	struct vpu_job *vpu_job = NULL;
	struct vpu_dev *vpu = instance->vpu;
	u32 i = 0;

	vpu_debug_enter();

	for (i = 0; i < MAX_TASK_CNT; i++) {
		job = (struct jpu_job *)instance->job[i];
		if (!job->vpu_job.state)
			break;
		if (i == MAX_TASK_CNT) {
			vpu_err("can't found idel job");
			job = NULL;
		}
	}

	if (!job)
		return NULL;

	jpu_job_init(job);
	vpu_job = &job->vpu_job;
	vpu_job_init(instance, vpu_job);
	vpu_job->hw_info = vpu->var->hw_info;
	job->hw_info = to_jpu_info(vpu_job->hw_info);
	/* extract reqs for current job */
	ret = jpu_extract_job_msg(instance, job, msgs);
	if (ret)
		goto free_job;
	vpu_job->reg = job->reg[0].data;

	vpu_debug_leave();

	return vpu_job;

free_job:
	osal_kfree(job);
	return NULL;
}

static int jpu_run(struct vpu_dev *vpu, struct vpu_job *vpu_job)
{
	struct jpu_job *job = to_jpu_job(vpu_job);
	u32 i, j;
	u32 start_val = 0;
	struct vpu_request msg;
	u32 val;
	u32 dMibStatus;
	u32 dExtBitBufCurPos;
	u32 dExtBitBufBaseAddr;
	u32 stream_end_flag;
	u32 page_ptr;
	u32 stream_endian;
	u32 word_ptr;
	u32 bit_ptr;
	u32 stream_start_addr;
	u64 stream_wr_ptr;
	int client_type;
	int sbm_en = 0;

	stream_start_addr = 0;
	stream_end_flag = 0;
	client_type = (enum VPU_CLIENT_TYPE)vpu_job->instance->client_type;
	vpu_debug_enter();
	jpu_clear_status(vpu);

	if(client_type == VPU_CLIENT_JPU_DEC)
	{
		int ret;
		u32 *regs;
		ret = jpu_get_class_msg(job, JPU_CLASS_DEC_INFO, &msg);
		if(ret){

		}
		regs = (u32 *)msg.data;
		stream_end_flag = regs[0];
		page_ptr        = regs[1];
		stream_start_addr = (u32)regs[2];
		stream_endian     = regs[4];
		word_ptr          = regs[5];
		bit_ptr           = regs[6];
	}

	vpu_write_relaxed(vpu, REG_JPEG_PIC_START, 0x2);//init
	for (i = JPU_CLASS_BBC; i < JPU_CLASS_PIC_STATUS; i++) {
		int ret;
		u32 s, e, off;
		u32 *regs;
		ret = jpu_get_class_msg(job, i, &msg);
		if (ret)
			continue;
		if (i < JPU_CLASS_HUFF) {
			s = 0;
			e = s + msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			if (i == JPU_CLASS_MC) {
				s = 2;
				start_val = regs[0];
			}
			if(client_type == VPU_CLIENT_JPU_DEC) // jpu dec
			{
				for (j = s; j < e; j++) {
					off = msg.offset + j * sizeof(u32);
					if (((i == JPU_CLASS_GBU) &&
							(off > 0x0000011c) && (off < 0x00000130)) ||
						((i == JPU_CLASS_MC) &&
							(off == 0x00000088 || off == 0x00000090 || off == 0x00000098))) {
						// skip mjpeg_gbu_pbit_*_reg & huff_tab_data & qmat_tab_data
						continue;
					}
					if ((i == JPU_CLASS_BBC) &&
							((off >= 0x00000214) && (off <= 0x0000022c))) {
						// skip mjpeg_gbu_pbit_*_reg & huff_tab_data & qmat_tab_data
						continue;
					}
					if(off == 0x00000234) {
						stream_wr_ptr = vpu_read_relaxed(vpu, REG_JPEG_BBC_WR_PTR);
						if(stream_end_flag == 1) {
							val = vpu_read_relaxed(vpu, REG_JPEG_BBC_STRM_CTRL_REG);
							if ((val & (1 << 31)) == 0) {
								val = (stream_wr_ptr - stream_start_addr) / 256;
								if((stream_wr_ptr - stream_start_addr) % 256) {
									val = val + 1;
								}
							}
							vpu_write_relaxed(vpu, REG_JPEG_BBC_STRM_CTRL_REG, (1 << 31 | val));
						} else {
							vpu_write_relaxed(vpu, REG_JPEG_BBC_STRM_CTRL_REG, 0);
						}
					} else {
						vpu_write_relaxed(vpu, off, regs[j]);
					}
				}
			} else { // jpu enc
				for (j = s; j < e; j++) {
					off = msg.offset + j * sizeof(u32);
					if (((i == JPU_CLASS_GBU) &&
							(off > 0x0000011c) && (off < 0x00000130)) ||
						((i == JPU_CLASS_MC) &&
							(off == 0x00000088 || off == 0x00000098))) {
						// skip mjpeg_gbu_pbit_*_reg & huff_tab_data & qmat_tab_data
						continue;
					}
					vpu_write_relaxed(vpu, off, regs[j]);
				}
			}

		} else if (i == JPU_CLASS_HUFF) {
			s = 2;
			e = msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			vpu_write_relaxed(vpu, REG_JPEG_HUFF_CTRL, 0x3);
			if(client_type == VPU_CLIENT_JPU_DEC) {
				for (j = s; j < 64 + s; j++) {
					vpu_write_relaxed(vpu, REG_JPEG_HUFF_DATA, regs[j]);
				}
				vpu_write_relaxed(vpu, REG_JPEG_HUFF_CTRL, 0x403);
				vpu_write_relaxed(vpu, REG_JPEG_HUFF_ADDR, 0x440);
				for (j = 64 + s; j < 128 + s; j++) {
					vpu_write_relaxed(vpu, REG_JPEG_HUFF_DATA, regs[j]);
				}
				vpu_write_relaxed(vpu, REG_JPEG_HUFF_CTRL, 0x803);
				vpu_write_relaxed(vpu, REG_JPEG_HUFF_ADDR, 0x880);
				for (j = 128 + s; j < 192 + s; j++) {
					vpu_write_relaxed(vpu, REG_JPEG_HUFF_DATA, regs[j]);
				}
				vpu_write_relaxed(vpu, REG_JPEG_HUFF_CTRL, 0xC03);
				for (j = 192 + s; j < e; j++) {
					vpu_write_relaxed(vpu, REG_JPEG_HUFF_DATA, regs[j]);
				}
			}else {
				for (j = s; j < e; j++) {
					vpu_write_relaxed(vpu, REG_JPEG_HUFF_DATA, regs[j]);
				}
			}
			vpu_write_relaxed(vpu, REG_JPEG_HUFF_CTRL, 0x0);
		} else if (i == JPU_CLASS_QMAT) {
			u32 comp;
			u32 count;
			s = 7;
			e = msg.size / sizeof(u32);
			regs = (u32 *)msg.data;
			for (comp = 0; comp < 3; comp++) {
				vpu_write_relaxed(vpu, REG_JPEG_QMAT_CTRL, regs[comp * 2]);
				for (j = s + comp * 64, count = 0; count < 64; j++, count++) {
					vpu_write_relaxed(vpu, REG_JPEG_QMAT_DATA, regs[j]);
				}
				vpu_write_relaxed(vpu, REG_JPEG_QMAT_CTRL, regs[comp * 2 + 1]);
			}
		} else if (i == JPU_CLASS_GBU_BUF) {
			int r;
			s = 0;
			e = msg.size / sizeof(u32);
			r = msg.size % sizeof(u32);
			regs = (u32 *)msg.data;
			for (j = s; j < e; j++) {
				vpu_write_relaxed(vpu, REG_JPEG_GBU_32BIT,
									 swap_endian(regs[j]));
			}
			if (r == 1) {
				vpu_write_relaxed(vpu, REG_JPEG_GBU_08BIT,
									 swap_endian(regs[j]) >> 24);
			} else if (r == 2) {
				vpu_write_relaxed(vpu, REG_JPEG_GBU_16BIT,
									 swap_endian(regs[j]) >> 16);
			} else if (r == 3) {
				vpu_write_relaxed(vpu, REG_JPEG_GBU_24BIT,
									 swap_endian(regs[j]) >> 8);
			}
		} else if (i == JPU_CLASS_RESET_BUF) {
			if (!job->reserve_stream_en) {
				job->reserve_stream_en = 1;
				continue;
			}
			if (job->save_ovfw_stream.phy_addr)
				osal_ion_free(job->save_ovfw_stream.phy_addr);
			osal_memset(&job->save_ovfw_stream, 0, sizeof(struct stream_overflow_s));
			job->save_ovfw_stream.size = 0;
		} else if (i == JPU_CLASS_SBM_ON) {
			sbm_en = *(u32 *)msg.data;
		} else {
			vpu_log("jpeg class type error\n");
		}
	}
	if(client_type == VPU_CLIENT_JPU_DEC) {
		dMibStatus = 1;
		dExtBitBufCurPos = page_ptr;
		dExtBitBufBaseAddr = stream_start_addr;

		vpu_write_relaxed(vpu, REG_JPEG_BBC_CUR_POS, dExtBitBufCurPos);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_EXT_ADDR, dExtBitBufBaseAddr + (dExtBitBufCurPos << 8));
		vpu_write_relaxed(vpu, REG_JPEG_BBC_INT_ADDR, (dExtBitBufCurPos & 1) << 6);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_DATA_CNT, 0x40);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_COMMAND, (stream_endian << 1) | 0);

		while(dMibStatus == 1) {
			dMibStatus = vpu_read_relaxed(vpu, REG_JPEG_BBC_BUSY_REG);
		}
		dMibStatus = 1;
		dExtBitBufCurPos = dExtBitBufCurPos + 1;
		vpu_write_relaxed(vpu, REG_JPEG_BBC_CUR_POS, dExtBitBufCurPos);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_EXT_ADDR, dExtBitBufBaseAddr + (dExtBitBufCurPos << 8));
		vpu_write_relaxed(vpu, REG_JPEG_BBC_INT_ADDR, (dExtBitBufCurPos & 1) << 6);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_DATA_CNT, 0x40);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_COMMAND, (stream_endian << 1) | 0);

		while(dMibStatus == 1) {
			dMibStatus = vpu_read_relaxed(vpu, REG_JPEG_BBC_BUSY_REG);
		}
		dMibStatus = 1;
		dExtBitBufCurPos = dExtBitBufCurPos + 1;

		vpu_write_relaxed(vpu, REG_JPEG_BBC_CUR_POS, dExtBitBufCurPos);
		vpu_write_relaxed(vpu, 0x228, (stream_endian << 1) | 1);
		vpu_write_relaxed(vpu, 0x114, word_ptr);
		vpu_write_relaxed(vpu, 0x140, 0);
		vpu_write_relaxed(vpu, 0x144, 0x7f);

		if(page_ptr & 1) {
			vpu_write_relaxed(vpu, 0x148, 0x0);
			vpu_write_relaxed(vpu, 0x14C, 0x0);
		} else {
			vpu_write_relaxed(vpu, 0x148, 0x40);
			vpu_write_relaxed(vpu, 0x14C, 0x40);
		}

		vpu_write_relaxed(vpu, 0x100, 0x4);
		vpu_write_relaxed(vpu, 0x160, bit_ptr);
		vpu_write_relaxed(vpu, 0x100 , 0x3);
	} else {
		if (sbm_en) {
			vc_start_smb(1);
			sbm_dump_reg(vpu);
		}
	}

	flush_reg();

	vpu_write_relaxed(vpu, REG_JPEG_PIC_START, start_val);
	/* init current job */
	vpu->cur_job = vpu_job;
	vpu_debug_leave();
	return 0;
}

static int jpu_irq(struct vpu_dev *vpu)
{
	vpu->irq_status = vpu_read(vpu, REG_JPEG_PIC_STATUS);
	if (!vpu->irq_status)
		return OSAL_IRQ_NONE;

	//vpu_write_relaxed(vpu, REG_JPEG_PIC_STATUS, vpu->irq_status);

	vpu_write_relaxed(vpu, REG_JPEG_INTR_MASK, 0xFF);
	return OSAL_IRQ_WAKE_THREAD;
}

static int jpu_isr(struct vpu_dev *vpu)
{
	struct jpu_job *job = NULL;
	struct vpu_job *vpu_job = vpu->cur_job;

	if (!vpu_job)
		return OSAL_IRQ_HANDLED;
	vpu_time_diff(vpu_job, "jpu_done");
	job = to_jpu_job(vpu_job);
	job->irq_status = vpu->irq_status;
	if (job->irq_status & (1 << INT_JPEG_DONE)) {
		vpu->cur_job = NULL;
		vpu_write_relaxed(vpu, REG_JPEG_PIC_STATUS, vpu->irq_status);
		vpu_job_finish(vpu_job->instance, vpu_job);
		return OSAL_IRQ_WAKE_THREAD;
	}
	clear_bit(TASK_STATE_HANDLE, &vpu_job->state);
	if (job->irq_status & (1 << INT_JPEG_BIT_BUF_FULL)) {
		u64 stream_buf_start_addr = vpu_read_relaxed(vpu, REG_JPEG_BBC_BAS_ADDR);
		u64 stream_buf_wr_addr = vpu_read_relaxed(vpu, REG_JPEG_BBC_WR_PTR);
		u32 stream_buf_len = stream_buf_wr_addr - stream_buf_start_addr;

		vpu_log("jpeg buf full case\n");
		// save stream
		if (job->reserve_stream_en)
			vpu_save_overflow_stream(&job->save_ovfw_stream, stream_buf_len, stream_buf_start_addr);

		vpu_write_relaxed(vpu, REG_JPEG_BBC_CUR_POS, 0);
		vpu_write_relaxed(vpu, REG_JPEG_BBC_EXT_ADDR, stream_buf_start_addr);
		jpu_reset_bitstream_buffer(vpu, stream_buf_start_addr);
		vpu_write_relaxed(vpu, REG_JPEG_PIC_STATUS, 1 << INT_JPEG_BIT_BUF_FULL);
		vpu_write_relaxed(vpu, REG_JPEG_INTR_MASK, 0x0);
	} else if (job->irq_status & (1 << INT_JPEG_BIT_BUF_STOP)) {
		vpu_write_relaxed(vpu, REG_JPEG_PIC_STATUS, 1 << INT_JPEG_BIT_BUF_STOP);
		vpu_log("jpeg stop\n");
	} else if (job->irq_status & (1 << INT_JPEG_PARIAL_OVERFLOW)) {
		vpu_write_relaxed(vpu, REG_JPEG_PIC_STATUS, 1 << INT_JPEG_PARIAL_OVERFLOW);
		vpu_log("jpeg parial overflow\n");
	}
	job->irq_status = 0;
	return OSAL_IRQ_HANDLED;
}

static int jpu_finish(struct vpu_dev *vpu,
			 struct vpu_job *vpu_job)
{
	struct jpu_job *job = to_jpu_job(vpu_job);
	struct vpu_request *req;
	// u32 i, j;
	u32 i;
	u32 *reg;

	vpu_debug_enter();
	for (i = 0; i < job->r_req_cnt; i++) {
		// u32 off;
		req = &job->r_reqs[i];
		switch (req->class_type) {
		case JPU_CLASS_PIC_STATUS:
			reg = (u32 *)req->data;
			*reg = job->irq_status;
			break;
		case JPU_CLASS_BBC_WR_PTR:
			reg = (u32 *)req->data;
			*reg = vpu_read_relaxed(vpu, REG_JPEG_BBC_WR_PTR);
			break;
		case JPU_CLASS_RESET_BUF:
			osal_memcpy(req->data, &job->save_ovfw_stream, sizeof(struct stream_overflow_s));
			break;
		default:
			break;
		}
	}
	vpu_write_relaxed(vpu, REG_JPEG_BBC_FLUSH_CMD, 0x0);
	vpu_write_relaxed(vpu, REG_JPEG_INTR_MASK, 0x0);
	vpu_debug_leave();

	return 0;
}

static int jpu_result(struct vpu_dev *vpu, struct vpu_job *job,
		      struct vpu_job_msgs *msgs)
{
	return (vpu->irq_status & (1 << INT_JPEG_DONE)) ? 0 : 1;
}

static int jpu_free_job(struct vpu_instance *instance,
			 struct vpu_job *vpu_job)
{
	struct jpu_job *job = to_jpu_job(vpu_job);

	vpu_job_finalize(instance, vpu_job);
	jpu_clean_class_msg(job);
	return 0;
}

static int jpu_init_instance(struct vpu_instance *instance)
{
	struct jpu_job *job = NULL;
	u32 i = 0;

	if (!instance) {
		vpu_err("instance is null\n");
		return OSAL_EINVAL;
	}


	for (i = 0; i < MAX_TASK_CNT; i++) {
		job = osal_kzalloc(sizeof(*job), OSAL_GFP_KERNEL);
		if (!job)
			goto fail;
		instance->job[i] = job;
	}
	return 0;

fail:
	if (job) {
		jpu_clean_class_msg(job);
		osal_kfree(job);
	}
	for (i = 0 ; i < MAX_TASK_CNT; i++) {
		struct jpu_job *job = (struct jpu_job *)instance->job[i];
		if (job) {
			jpu_clean_class_msg(job);
			osal_kfree(job);
		}
	}
	return OSAL_EINVAL;
}

static int jpu_free_instance(struct vpu_instance *instance)
{
	if (instance) {
		u32 i = 0;
		for (i = 0 ; i < MAX_TASK_CNT; i++) {
			struct jpu_job *job = (struct jpu_job *)instance->job[i];
			if (job) {
				jpu_clean_class_msg(job);
				if (job->save_ovfw_stream.phy_addr) {
					osal_ion_free(job->save_ovfw_stream.phy_addr);
					job->save_ovfw_stream.phy_addr = 0;
				}
				osal_kfree(job);
			}
		}
	}
	return 0;
}

static struct vpu_hw_ops jpu_hw_ops = {
	.init = jpu_init,
	.clk_on = jpu_clk_on,
	.clk_off = jpu_clk_off,
	.set_freq = jpu_set_freq,
	.reset = jpu_reset,
};

static struct vpu_dev_ops jpu_dev_ops = {
	.alloc_job = jpu_alloc_job,
	.run = jpu_run,
	.irq = jpu_irq,
	.isr = jpu_isr,
	.finish = jpu_finish,
	.result = jpu_result,
	.free_job = jpu_free_job,
	.init_instance = jpu_init_instance,
	.free_instance = jpu_free_instance,
	.sbm_irq = venc_sbm_irq,
};

static const struct vpu_dev_var jpu_data = {
	.device_type = VPU_DEVICE_JPU,
	.hw_info = &jpu_hw_info.hw,
	.hw_ops = &jpu_hw_ops,
	.dev_ops = &jpu_dev_ops,
};

struct vpu_dev *jpu_probe(struct dev_info *jpu_io, struct vpu_manager *manager)
{

	int ret = 0;
	struct jpu_dev *enc = NULL;
	struct vpu_dev *vpu = NULL;

	vpu_log("jpu probing start\n");
	enc = osal_vzalloc(sizeof(*enc));
	if (!enc)
		return NULL;

	vpu = &enc->vpu;
	vpu->jobqueue_node = VPU_DEVICE_JPU;
    vpu->var = &jpu_data;
	vpu->irq = jpu_io->vpu_irq;
	vpu->reg_base = jpu_io->reg_base;
	/*
	 * Clock bundle (cv190x roles):
	 *   bus  = clk_axi_video_codec (shared with coda9 via CCF enable count)
	 *   core = clk_vc_src1 (private main) + clk_vc_src0 (shared with coda9)
	 *   apb  = clk_apb_jpeg (private)
	 * The platform glue fills combo_axi_clk / shared_src0 from the venc
	 * node's DT clocks; on chips where src0 is jpeg-private the glue just
	 * lists it once here and leaves coda9's bundle without it.
	 */
	vc_clk_bundle_init(&vpu->clk_bundle);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_BUS, jpu_io->combo_axi_clk);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_CORE, jpu_io->clk);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_CORE, jpu_io->shared_src0_clk);
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_APB, jpu_io->vpu_apb_clk);
	/* JPEG core gate: the register file sits behind it, so probe-time
	 * access (and every job) hangs without it once the VC clocks are no
	 * longer CLK_IS_CRITICAL.  Mandatory on cv190x. */
	vc_clk_bundle_add(&vpu->clk_bundle, VC_CLK_CORE, jpu_io->jpeg_clk);
	vpu->vpu_clk = jpu_io->clk;
	vpu->vpu_apb_clk = jpu_io->vpu_apb_clk;

	ret = vpu_dev_probe(vpu, manager);
	if (ret)
		return NULL;
	ret = osal_irq_request(vpu->irq,
					vpu_dev_handle_irq,
					NULL,
					"jpu_irq", vpu);
	if (ret) {
		vpu_log("register interrupter runtime failed\n");
		goto failed_get_irq;
	}
	enc->hw_info = to_jpu_info(vpu->var->hw_info);
	vpu_dev_register_manager(vpu, vpu->manager);

	jpu_sw_reset(vpu);

	vpu_log("probing finish\n");
	return vpu;

failed_get_irq:
	vpu_dev_remove(vpu);
	return NULL;
}

int jpu_remove(struct vpu_dev *vpu)
{
	struct jpu_dev *enc = to_jpu_dev(vpu);

	osal_irq_free(vpu->irq, vpu);
	vpu_dev_remove(&enc->vpu);
	osal_vfree(enc);
	return 0;
}
