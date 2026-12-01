/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef VPU_MANAGER_H__
#define VPU_MANAGER_H__
#include "osal_types.h"
#include "osal.h"

#define VPU_FLAGS_MULTI_MSG		(0x00000001)  /* Multiple messages flag */
#define VPU_FLAGS_LAST_MSG		(0x00000002)  /* Last message flag */

struct vpu_instance;
/**
 * VPU_DEVICE_TYPE - Hardware device types
 * @VPU_DEVICE_VEPU: Video encoder
 * @VPU_DEVICE_JPU: JPEG encoder
 * @VPU_DEVICE_BUTT: Terminator
 */
enum VPU_DEVICE_TYPE {
	VPU_DEVICE_VEPU	= 0, /* Video encoder */
	VPU_DEVICE_JPU = 1,  /* JPEG encoder */
	VPU_DEVICE_BUTT,
};

/**
 * VPU_CLIENT_TYPE - Client types
 * @VPU_CLIENT_VEPU: Video encoder client
 * @VPU_CLIENT_JPU_ENC: JPEG encoder client
 * @VPU_CLIENT_JPU_DEC: JPEG decoder client
 * @VPU_CLIENT_BUTT: Terminator
 */
enum VPU_CLIENT_TYPE {
	VPU_CLIENT_VEPU	= 0,    /* Video encoder */
	VPU_CLIENT_JPU_ENC = 1, /* JPEG encoder */
	VPU_CLIENT_JPU_DEC = 2, /* JPEG decoder */
	VPU_CLIENT_BUTT,
};


struct vpu_request {
	u32 cmd;             /* Command type */
	u32 flags;           /* Flags */
	u32 size;            /* Data size */
	u32 offset;          /* Offset */
	u32 class_type;      /* Class type */
	void  *data;         /* Data pointer */
};

struct dev_info {
	int vpu_irq;         /* VPU interrupt */
	void *reg_base;      /* Register base address */
	void *reg_top;       /* Top register address */
	int  sbm_irq;        /* SBM interrupt */
	void *sbm_reg_base;  /* SBM register base */
	void *mmu_reg_base;  /* MMU register base */
	osal_clk *clk;       /* Main clock (cv190x venc: clk_vc_src0) */
	osal_clk *vpu_apb_clk; /* APB clock */
	osal_clk *h264c_clk; /* H264/CODA core clock */
	/* Shared domain clocks, filled by platform glue from DT.  On cv190x
	 * both codecs list clk_axi_video_codec and clk_vc_src0, so the CCF
	 * enable count - not driver code - decides when they physically stop.
	 * On chips where src0 belongs to one codec only, glue leaves the
	 * other dev_info's shared_src0_clk NULL. */
	osal_clk *combo_axi_clk;   /* clk_axi_video_codec */
	osal_clk *shared_src0_clk; /* clk_vc_src0 when shared */
	/* JPEG core gate (clk_jpeg).  Mandatory for cv190x now that the VC
	 * clocks are no longer CLK_IS_CRITICAL: the JPEG register file sits
	 * behind this gate, so probe-time access hangs if it is not in the
	 * jpu bundle. */
	osal_clk *jpeg_clk;
	bool keep_clocks_on; /* Keep a Palladium clock reference for device life */
	bool clk_pinned;
	bool vpu_apb_clk_pinned;
	bool h264c_clk_pinned;
	void __iomem *pld_es_dump_virt; /* Optional reserved memory for PLD ES capture */
	u64 pld_es_dump_phys;
	u64 pld_es_dump_size;
	/* Optional board-provided Coda9 common buffer. */
	u64 coda9_common_phys;
	u64 coda9_common_size;
};

/**
 * VPU_DEV_COMMAND_TYPE - Command types for device communication
 */
enum VPU_DEV_COMMAND_TYPE {
	/* Register and data operations */
	VPU_CMD_SEND_BASE		    = 0,
	VPU_CMD_SET_REG_WRITE		= VPU_CMD_SEND_BASE + 0,  /* Write register */
	VPU_CMD_SET_DATA_WRITE		= VPU_CMD_SEND_BASE + 1,  /* Write data */
	VPU_CMD_SET_REG_READ		= VPU_CMD_SEND_BASE + 2,  /* Read register */
	VPU_CMD_SET_DATA_READ		= VPU_CMD_SEND_BASE + 3,  /* Read data */
	VPU_CMD_SEND_BUTT,

	/* Polling operations */
	VPU_CMD_POLL_BASE		    = 0x100,
	VPU_CMD_POLL_HW_FINISH		= VPU_CMD_POLL_BASE + 0,  /* Poll hardware done */
	VPU_CMD_POLL_BUTT,

	VPU_CMD_BUTT,
};

/* VPU manager APIs */
int vpu_manager_init(struct dev_info *vepu_io, struct dev_info *jpu_io);
int vpu_manager_remove(void);
struct vpu_instance *vpu_instance_create(int client_type);
int vpu_instance_register(struct vpu_instance *instance, void *fun, u32 chn_id);
int vpu_instance_destroy(struct vpu_instance *instance);
int vpu_instance_send_req(struct vpu_instance *instance, void *reqs);
u64 vpu_instance_get_share_buf(struct vpu_instance *instance);
int vpu_manager_suspend(void);
int vpu_manager_suspend_strict(void);
int vpu_manager_power_domain_suspend(void);
int vpu_manager_power_domain_resume(void);
bool sbm_combo_clk_available(void);
#endif /*VPU_MANAGER_H__*/
