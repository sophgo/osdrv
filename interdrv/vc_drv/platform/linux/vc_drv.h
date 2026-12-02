#ifndef __DRV_VC_DRV_H__
#define __DRV_VC_DRV_H__

#include <linux/fs.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/of_device.h>
#include <linux/poll.h>
#include <linux/io.h>
#include "vc_uapi.h"
#include "drv_venc.h"
#ifdef ENABLE_DEC
#include "drv_vdec.h"
#endif

#define DRV_VC_DRV_PLATFORM_DEVICE_NAME "vc_drv"
#define DRV_VC_DRV_CLASS_NAME "vc_drv"

typedef struct vc_drv_buffer_t {
	__u32 size;
	__u64 phys_addr;
	__u64 base; /* kernel logical address in use kernel */
	__u8 *virt_addr; /* virtual user space address */
#ifdef __arm__
	__u32 padding; /* padding for keeping same size of this structure */
#endif
} vc_drv_buffer_t;

struct vc_drv_ops {
	//    void    (*clk_get)(struct vc_drv_device *vdev);
};

struct vc_drv_pltfm_data {
	unsigned int quirks;
	unsigned int version;
};

struct vc_drv_device {
	struct device *dev;

	struct class *vc_class;

	dev_t venc_cdev_id;
	struct cdev *p_venc_cdev;
	int s_venc_major;

	dev_t vdec_cdev_id;
	struct cdev *p_vdec_cdev;
	int s_vdec_major;
	void *vpu_manager;
	osal_clk *vpu_axi_clk;
	osal_clk *vpu_combo_apb_clk;
	bool keep_vpu_clocks_on;
	bool vpu_axi_clk_prepared;
	bool vpu_combo_apb_clk_prepared;
	bool vpu_axi_clk_pinned;
	bool vpu_combo_apb_clk_pinned;

	vc_drv_buffer_t ctrl_register;
	vc_drv_buffer_t remap_register;

	const struct vc_drv_ops *pdata;

	// padding buffer
	uint64_t align_physical;
	void *align_virtual;
	uint32_t align_size;
};

typedef struct _venc_stream_ex_s {
	venc_stream_s *pst_stream;
	int s32_milli_sec;
} venc_stream_ex_s;

typedef struct _venc_user_data_s {
	unsigned char *pu8_data;
	unsigned int u32_len;
} venc_user_data_s;

typedef struct _video_frame_info_ex_s {
	video_frame_info_s *pst_frame;
	int s32_milli_sec;
} video_frame_info_ex_s;

typedef struct _user_frame_info_ex_s {
	user_frame_info_s *pst_user_frame;
	int s32_milli_sec;
} user_frame_info_ex_s;

#ifdef ENABLE_DEC
typedef struct _vdec_stream_ex_s {
	vdec_stream_s *pst_stream;
	int s32_milli_sec;
} vdec_stream_ex_s;
#endif

#endif /* __DRV_VC_DRV_H__ */
