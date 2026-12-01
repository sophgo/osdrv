#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/uaccess.h>
#include <linux/platform_device.h>
#include <linux/version.h>
#include <generated/compile.h>
#include "base_ctx.h"
#include "comm_venc.h"
#ifdef ENABLE_DEC
#include "comm_vdec.h"
#include "drv_vdec.h"
#include "vdec.h"
#endif
#include "drv_venc.h"
#include "venc.h"
#include "vc_drv_proc.h"
#include "vc_proc_comm.h"

extern uint32_t g_max_venc_chn_num;
#ifdef ENABLE_DEC
extern vdec_context *vdec_handle;
extern uint32_t g_max_vdec_chn_num;
#endif

proc_debug_config_t t_venc_debug_config = { .u32_dbg_mask = 0x1, .u32_end_frm_idx = UINT_MAX };
proc_debug_config_t t_vdec_debug_config = { .u32_dbg_mask = 0x1, .u32_end_frm_idx = UINT_MAX };

static int linux_venc_proc_show(struct seq_file *m, void *v)
{
	return venc_proc_show((void*)m, v);
}

static int venc_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, linux_venc_proc_show, PDE_DATA(inode));
}

static ssize_t
vcodec_proc_write_helper(const char __user *user_buf, size_t count,
			 proc_debug_config_t *pt_debug_config,
			 char *pc_proc_inputdata, char *pc_dbg_prefix,
			 char *pc_dbg_start_frm_prefix, char *pc_dbg_end_frm_prefix,
			 char *pc_dbg_dir_prefix, char *pc_no_data_timeout_prefix)
{
	uint8_t u8_dgb_prefix_len;
	uint8_t u8_dgb_start_frm_prefix_len;
	uint8_t u8_dgb_end_frm_prefix_len;
	uint8_t u8_dgb_dir_prefix_len;
	uint8_t u8_no_data_timeout_prefix_len;

	if (!user_buf) {
		pr_err("no user buf input\n");
		return -EFAULT;
	}

	u8_dgb_prefix_len = strlen(pc_dbg_prefix);
	u8_dgb_start_frm_prefix_len = strlen(pc_dbg_start_frm_prefix);
	u8_dgb_end_frm_prefix_len = strlen(pc_dbg_end_frm_prefix);
	u8_dgb_dir_prefix_len = strlen(pc_dbg_dir_prefix);
	if (pc_no_data_timeout_prefix)
		u8_no_data_timeout_prefix_len = strlen(pc_no_data_timeout_prefix);

	if (copy_from_user(pc_proc_inputdata, user_buf, count)) {
		pr_err("copy_from_user fail\n");
		return -EFAULT;
	}

	if (strncmp(pc_proc_inputdata, pc_dbg_prefix, u8_dgb_prefix_len) == 0) {
		if (kstrtouint(pc_proc_inputdata + u8_dgb_prefix_len, 16,
				   &pt_debug_config->u32_dbg_mask) != 0) {
			pr_err("fail to set debug level: 0x%s\n",
				   pc_proc_inputdata + u8_dgb_prefix_len);
			return -EFAULT;
		}
	} else if (strncmp(pc_proc_inputdata, pc_dbg_start_frm_prefix,
			   u8_dgb_start_frm_prefix_len) == 0) {
		if (kstrtouint(pc_proc_inputdata + u8_dgb_start_frm_prefix_len, 10,
				   &pt_debug_config->u32_start_frm_idx) != 0) {
			pr_err("fail to set start frame index: 0x%s\n",
				   pc_proc_inputdata + u8_dgb_start_frm_prefix_len);
			return -EFAULT;
		}
	} else if (strncmp(pc_proc_inputdata, pc_dbg_end_frm_prefix,
			   u8_dgb_end_frm_prefix_len) == 0) {
		if (kstrtouint(pc_proc_inputdata + u8_dgb_end_frm_prefix_len, 10,
				   &pt_debug_config->u32_end_frm_idx) != 0) {
			pr_err("fail to set end frame index: 0x%s\n",
				   pc_proc_inputdata + u8_dgb_end_frm_prefix_len);
			return -EFAULT;
		}
	} else if (strncmp(pc_proc_inputdata, pc_dbg_dir_prefix,
			   u8_dgb_dir_prefix_len) == 0) {
		if (strcpy(pt_debug_config->c_dump_path,
			   pc_proc_inputdata + u8_dgb_dir_prefix_len) == NULL) {
			pr_err("fail to set debug folder: 0x%s\n",
				   pc_proc_inputdata + u8_dgb_dir_prefix_len);
			return -EFAULT;
		}
	} else if (pc_no_data_timeout_prefix &&
		   strncmp(pc_proc_inputdata, pc_no_data_timeout_prefix,
			   u8_no_data_timeout_prefix_len) == 0) {
		if (kstrtouint(pc_proc_inputdata + u8_no_data_timeout_prefix_len, 10,
				   &pt_debug_config->u32_no_data_timeout) != 0) {
			pr_err("fail to set no data threshold: 0x%s\n",
				   pc_proc_inputdata + u8_no_data_timeout_prefix_len);
			return -EFAULT;
		}
	} else {
		pr_err("can't handle user input %s\n", pc_proc_inputdata);
		return -EFAULT;
	}

	return count;
}

static ssize_t venc_proc_write(struct file *file, const char __user *user_buf,
				   size_t count, loff_t *ppos)
{
	/* debug_level list, please refer to: comm_venc.h
	 * DRV_VENC_MASK_ERR    0x1
	 * DRV_VENC_MASK_WARN    0x2
	 * DRV_VENC_MASK_INFO    0x4
	 * DRV_VENC_MASK_FLOW    0x8
	 * DRV_VENC_MASK_DBG    0x10
	 * DRV_VENC_MASK_BS        0x100
	 * DRV_VENC_MASK_SRC    0x200
	 * DRV_VENC_MASK_API    0x400
	 * DRV_VENC_MASK_SYNC    0x800
	 * DRV_VENC_MASK_PERF    0x1000
	 * DRV_VENC_MASK_CFG    0x2000
	 * DRV_VENC_MASK_FRC    0x4000
	 * DRV_VENC_MASK_BIND    0x8000
	 * DRV_VENC_MASK_TRACE    0x10000
	 * DRV_VENC_MASK_DUMP_YUV    0x100000
	 * DRV_VENC_MASK_DUMP_BS    0x200000
	 */
	char c_proc_inputdata[MAX_PROC_STR_SIZE] = { '\0' };
	char c_venc_dbg_prefix[] = "venc=0x"; // venc=debug_levle
	char c_venc_dbg_start_frm_prefix[] = "venc_sfn="; // venc_sfn=frame_idx_begin
	char c_venc_dbg_end_frm_prefix[] = "venc_efn="; // venc_efn=frame_idx_end
	char c_venc_dbg_dir_prefix[] =
		"venc_dir="; // venc_dir=your_preference_directory
	char c_venc_dbg_no_data_timeout_prefix[] =
		"venc_no_inputdata_timeout="; // venc_no_inputdata_timeout=timeout
	proc_debug_config_t *p_venc_debug_config =
		(proc_debug_config_t *)&t_venc_debug_config;

	return vcodec_proc_write_helper(user_buf, count, p_venc_debug_config,
					c_proc_inputdata, c_venc_dbg_prefix,
					c_venc_dbg_start_frm_prefix,
					c_venc_dbg_end_frm_prefix, c_venc_dbg_dir_prefix,
					c_venc_dbg_no_data_timeout_prefix);
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops venc_proc_fops = {
	.proc_open = venc_proc_open,
	.proc_read = seq_read,
	.proc_write = venc_proc_write,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations venc_proc_fops = {
	.owner = THIS_MODULE,
	.open = venc_proc_open,
	.read = seq_read,
	.write = venc_proc_write,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif

int venc_proc_init(struct device *dev)
{
	if (proc_create_data(VENC_PROC_NAME, VIDEO_PROC_PERMS,
				 VIDEO_PROC_PARENT, &venc_proc_fops, dev) == NULL) {
		dev_err(dev, "ERROR! /proc/%s create fail\n", VENC_PROC_NAME);
		remove_proc_entry(VENC_PROC_NAME, NULL);
		return -1;
	}
	return 0;
}

int venc_proc_deinit(void)
{
	remove_proc_entry(VENC_PROC_NAME, NULL);
	return 0;
}

static int linux_codecinst_proc_show(struct seq_file *m, void *v)
{
	return codecinst_proc_show((void*)m, v);
}
static int codecinst_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, linux_codecinst_proc_show, PDE_DATA(inode));
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops codecinst_proc_fops = {
	.proc_open = codecinst_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations codecinst_proc_fops = {
	.owner = THIS_MODULE,
	.open = codecinst_proc_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif


int codecinst_proc_init(struct device *dev)
{
	if (proc_create_data(CODEC_PROC_NAME, VIDEO_PROC_PERMS,
				 VIDEO_PROC_PARENT, &codecinst_proc_fops,
				 dev) == NULL) {
		dev_err(dev, "ERROR! /proc/%s create fail\n", CODEC_PROC_NAME);
		remove_proc_entry(CODEC_PROC_NAME, NULL);
		return -1;
	}
	return 0;
}

int codecinst_proc_deinit(void)
{
	remove_proc_entry(CODEC_PROC_NAME, NULL);
	return 0;
}

static int linux_h264e_proc_show(struct seq_file *m, void *v)
{
	return h264e_proc_show((void*)m, v);
}
static int h264e_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, linux_h264e_proc_show, PDE_DATA(inode));
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops h264e_proc_fops = {
	.proc_open = h264e_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations h264e_proc_fops = {
	.owner = THIS_MODULE,
	.open = h264e_proc_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif

int h264e_proc_init(struct device *dev)
{
	if (proc_create_data(H264E_PROC_NAME, VIDEO_PROC_PERMS,
				 VIDEO_PROC_PARENT, &h264e_proc_fops,
				 dev) == NULL) {
		dev_err(dev, "ERROR! /proc/%s create fail\n", H264E_PROC_NAME);
		remove_proc_entry(H264E_PROC_NAME, NULL);
		return -1;
	}
	return 0;
}

int h264e_proc_deinit(void)
{
	remove_proc_entry(H264E_PROC_NAME, NULL);
	return 0;
}

static int linux_jpege_proc_show(struct seq_file *m, void *v)
{
	return jpege_proc_show((void*)m, v);
}
static int jpege_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, linux_jpege_proc_show, PDE_DATA(inode));
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops jpege_proc_fops = {
	.proc_open = jpege_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations jpege_proc_fops = {
	.owner = THIS_MODULE,
	.open = jpege_proc_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif

int jpege_proc_init(struct device *dev)
{
	if (proc_create_data(JPEGE_PROC_NAME, VIDEO_PROC_PERMS,
				 VIDEO_PROC_PARENT, &jpege_proc_fops,
				 dev) == NULL) {
		dev_err(dev, "ERROR! /proc/%s create fail\n", JPEGE_PROC_NAME);
		remove_proc_entry(JPEGE_PROC_NAME, NULL);
		return -1;
	}
	return 0;
}

int jpege_proc_deinit(void)
{
	remove_proc_entry(JPEGE_PROC_NAME, NULL);
	return 0;
}

static int linux_rc_proc_show(struct seq_file *m, void *v)
{
	return rc_proc_show((void*)m, v);
}

static int rc_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, linux_rc_proc_show, PDE_DATA(inode));
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops rc_proc_fops = {
	.proc_open = rc_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations rc_proc_fops = {
	.owner = THIS_MODULE,
	.open = rc_proc_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif

int rc_proc_init(struct device *dev)
{
	if (proc_create_data(RC_PROC_NAME, VIDEO_PROC_PERMS, VIDEO_PROC_PARENT,
				 &rc_proc_fops, dev) == NULL) {
		dev_err(dev, "ERROR! /proc/%s create fail\n", RC_PROC_NAME);
		remove_proc_entry(RC_PROC_NAME, NULL);
		return -1;
	}
	return 0;
}

int rc_proc_deinit(void)
{
	remove_proc_entry(RC_PROC_NAME, NULL);
	return 0;
}
#ifdef ENABLE_DEC
static int linux_vdec_proc_show(struct seq_file *m, void *v)
{
	return vdec_proc_show((void*)m, v);
}
static int vdec_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, linux_vdec_proc_show, PDE_DATA(inode));
}

static ssize_t vdec_proc_write(struct file *file, const char __user *user_buf,
				   size_t count, loff_t *ppos)
{
	/* debug_level list, please refer to: comm_vdec.h
	 * DRV_VDEC_MASK_ERR    0x1
	 * DRV_VDEC_MASK_WARN    0x2
	 * DRV_VDEC_MASK_INFO    0x4
	 * DRV_VDEC_MASK_FLOW    0x8
	 * DRV_VDEC_MASK_DBG    0x10
	 * DRV_VDEC_MASK_BS        0x100
	 * DRV_VDEC_MASK_SRC    0x200
	 * DRV_VDEC_MASK_API    0x400
	 * DRV_VDEC_MASK_DISP    0x800
	 * DRV_VDEC_MASK_PERF    0x1000
	 * DRV_VDEC_MASK_CFG    0x2000
	 * DRV_VDEC_MASK_TRACE    0x4000
	 * DRV_VDEC_MASK_DUMP_YUV    0x10000
	 * DRV_VDEC_MASK_DUMP_BS    0x20000
	 */
	char c_proc_inputdata[MAX_PROC_STR_SIZE] = { '\0' };
	char c_vdec_dbg_prefix[] = "vdec=0x"; // vdec=debug_levle
	char c_vdec_dbg_start_frm_prefix[] = "vdec_sfn="; // vdec_sfn=frame_idx_begin
	char c_vdec_dbg_end_frm_prefix[] = "vdec_efn="; // vdec_efn=frame_idx_end
	char c_vdec_dbg_dir_prefix[] =
		"vdec_dir="; // vdec_dir=your_preference_directory
	proc_debug_config_t *p_vdec_debug_config =
		(proc_debug_config_t *)&t_vdec_debug_config;

	return vcodec_proc_write_helper(user_buf, count, p_vdec_debug_config,
					c_proc_inputdata, c_vdec_dbg_prefix,
					c_vdec_dbg_start_frm_prefix,
					c_vdec_dbg_end_frm_prefix, c_vdec_dbg_dir_prefix,
					NULL);
}

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
static const struct proc_ops vdec_proc_fops = {
	.proc_open = vdec_proc_open,
	.proc_read = seq_read,
	.proc_write = vdec_proc_write,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations vdec_proc_fops = {
	.owner = THIS_MODULE,
	.open = vdec_proc_open,
	.read = seq_read,
	.write = vdec_proc_write,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif

int vdec_proc_init(struct device *dev)
{
	if (proc_create_data(VDEC_PROC_NAME, VIDEO_PROC_PERMS,
				 VIDEO_PROC_PARENT, &vdec_proc_fops, dev) == NULL) {
		dev_err(dev, "ERROR! /proc/%s create fail\n", VDEC_PROC_NAME);
		remove_proc_entry(VDEC_PROC_NAME, NULL);
		return -1;
	}
	return 0;
}

int vdec_proc_deinit(void)
{
	remove_proc_entry(VDEC_PROC_NAME, NULL);
	return 0;
}
#endif
