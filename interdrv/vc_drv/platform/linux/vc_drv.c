#include <linux/version.h>
#include <linux/slab.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/clk.h>
#include "vc_drv.h"
#include "vc_cfg.h"
#include "osal.h"
#include "venc_cb.h"
#include "hal_lite_mmu.h"
#include "base_cb.h"
#include "base_ctx.h"
#include "vpu_dev.h"
#include "vpu_manager.h"
#include "drv_venc.h"
#ifdef ENABLE_CODA988_ENC
#include "coda9_enc_adapter.h"
#endif

extern unsigned int venc_log_lv;
extern unsigned int sbm_legacy_serial_wait;
extern unsigned int sbm_legacy_serial_wait_timeout_ms;
extern uint32_t vdec_log_lv;

#define VC_DRIVER_NAME			"vc_drv"
#define VC_DRV_IOCTL_DEBUG		0

#if VC_DRV_IOCTL_DEBUG
#define VC_DRV_IOCTL_TRACE(fmt, ...) pr_info("[VC_DRV] " fmt, ##__VA_ARGS__)
#else
#define VC_DRV_IOCTL_TRACE(fmt, ...) do { } while (0)
#endif

static const struct of_device_id cvi_vc_drv_match_table[] = {
	{ .compatible = "cvitek,vc_drv" },
	{},
};

static DEFINE_SPINLOCK(vc_spinlock);
MODULE_DEVICE_TABLE(of, cvi_vc_drv_match_table);

static int vc_drv_pin_prepared_clk(struct device *dev, osal_clk *clk,
				   const char *name, bool *pinned)
{
	int ret;

	if (!clk || !clk->clk)
		return -EINVAL;

	ret = clk_enable((struct clk *)clk->clk);
	if (ret) {
		dev_err(dev, "failed to keep %s enabled: %d\n", name, ret);
		return ret;
	}

	*pinned = true;
	dev_info(dev, "Palladium clock %s pinned on\n", name);
	return 0;
}

static void vc_drv_unpin_clk(osal_clk *clk, bool *pinned)
{
	if (!*pinned)
		return;

	clk_disable((struct clk *)clk->clk);
	*pinned = false;
}

static void vc_drv_release_clocks(osal_platform_device *pdev,
				  struct vc_drv_device *vdev)
{
	vc_drv_unpin_clk(vdev->vpu_combo_apb_clk,
			 &vdev->vpu_combo_apb_clk_pinned);
	vc_drv_unpin_clk(vdev->vpu_axi_clk, &vdev->vpu_axi_clk_pinned);

	if (vdev->vpu_combo_apb_clk_prepared) {
		osal_clk_unprepare(vdev->vpu_combo_apb_clk);
		vdev->vpu_combo_apb_clk_prepared = false;
	}
	if (vdev->vpu_axi_clk_prepared) {
		osal_clk_unprepare(vdev->vpu_axi_clk);
		vdev->vpu_axi_clk_prepared = false;
	}

	if (vdev->vpu_combo_apb_clk) {
		osal_platform_put_clk(pdev, vdev->vpu_combo_apb_clk);
		vdev->vpu_combo_apb_clk = NULL;
	}
	if (vdev->vpu_axi_clk) {
		osal_platform_put_clk(pdev, vdev->vpu_axi_clk);
		vdev->vpu_axi_clk = NULL;
	}
}

module_param(venc_log_lv, uint, 0644);
MODULE_PARM_DESC(venc_log_lv,
		 "VENC runtime log level: 1=error, 2=warn, 3=info, 4=debug");
module_param(sbm_legacy_serial_wait, uint, 0644);
MODULE_PARM_DESC(sbm_legacy_serial_wait,
	"Enable serial time-multiplexing for multiple VPSS legacy SBM routes");
module_param(sbm_legacy_serial_wait_timeout_ms, uint, 0644);
MODULE_PARM_DESC(sbm_legacy_serial_wait_timeout_ms,
	"Experimental VPSS legacy SBM serial wait timeout in ms");
module_param(vdec_log_lv, int, 0644);

uint32_t g_max_venc_chn_num = VENC_MAX_CHN_NUM;
module_param(g_max_venc_chn_num, uint, 0644);
#ifdef ENABLE_DEC
uint32_t g_max_vdec_chn_num = VDEC_MAX_CHN_NUM;
module_param(g_max_vdec_chn_num, uint, 0644);
#endif

struct drv_vc_chn_info {
	int channel_index;
	int is_encode;
	int is_jpeg;
	unsigned int ref_cnt;
	int is_channel_exist;
};

struct drv_vc_chn_info venc_chn_info[VENC_MAX_CHN_NUM];
struct drv_vc_chn_info vdec_chn_info[VDEC_MAX_CHN_NUM];

static uint32_t g_venc_chn_bit_map;
static uint8_t  g_jpeg_enc_chn_bit_map[JPEG_MAX_CHN_NUM] = {0};
#ifdef ENABLE_DEC
static uint64_t vdec_chn_bit_map;
static uint8_t  jpeg_dec_chn_bit_map[JPEG_MAX_CHN_NUM] = {0};
#endif
static uint32_t jpeg_chn_start = 64;

osal_wait g_vdec_wait_queue[VDEC_MAX_CHN_NUM];
static struct semaphore g_venc_sem_arry[VENC_MAX_CHN_NUM];
#ifdef ENABLE_DEC
static struct semaphore vdecSemArry[VDEC_MAX_CHN_NUM];
#endif

struct clk_ctrl_info {
	int core_idx;
	int enable;
};

#ifdef VC_DRIVER_TEST
extern int jpeg_dec_test(u_long arg);
extern int jpeg_enc_test(u_long arg);
#endif

int jpeg_platform_init(struct platform_device *pdev);
void jpeg_platform_exit(void);
int vpu_drv_platform_init(struct platform_device *pdev);
int vpu_drv_platform_exit(void);
extern void drv_venc_deinit(void);
extern int drv_venc_init(void);
extern int vdec_drv_init(void);
extern void vdec_drv_deinit(void);


extern int venc_proc_init(struct device *dev);
extern int venc_proc_deinit(void);

extern int codecinst_proc_init(struct device *dev);
extern int codecinst_proc_deinit(void);
extern int h264e_proc_init(struct device *dev);
extern int h264e_proc_deinit(void);
extern int jpege_proc_init(struct device *dev);
extern int jpege_proc_deinit(void);
extern int rc_proc_init(struct device *dev);
extern int rc_proc_deinit(void);

#ifdef ENABLE_DEC
extern int vdec_proc_init(struct device *dev);
extern int vdec_proc_deinit(void);
#endif


#if defined(CONFIG_PM)
int vpu_drv_suspend(struct platform_device *pdev, pm_message_t state);
int vpu_drv_resume(struct platform_device *pdev);
int jpeg_drv_suspend(struct platform_device *pdev, pm_message_t state);
int jpeg_drv_resume(struct platform_device *pdev);
#endif

static int _vc_drv_open(struct inode *inode, struct file *filp);
static long _vc_drv_venc_ioctl(struct file *filp, u_int cmd, u_long arg);
#ifdef ENABLE_DEC
static long _vc_drv_vdec_ioctl(struct file *filp, u_int cmd, u_long arg);
#endif
static int _vc_drv_venc_release(struct inode *inode, struct file *filp);
#ifdef ENABLE_DEC
static int _vc_drv_vdec_release(struct inode *inode, struct file *filp);
#endif
static unsigned int _vc_drv_poll(struct file *filp,
					struct poll_table_struct *wait);
#ifdef ENABLE_DEC
static unsigned int _vdec_drv_poll(struct file *filp,
					struct poll_table_struct *wait);
#endif

const struct file_operations _vc_drv_venc_fops = {
	.owner = THIS_MODULE,
	.open = _vc_drv_open,
	.unlocked_ioctl = _vc_drv_venc_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = _vc_drv_venc_ioctl,
#endif
	.release = _vc_drv_venc_release,
	.poll = _vc_drv_poll,
};
#ifdef ENABLE_DEC
const struct file_operations _vc_drv_vdec_fops = {
	.owner = THIS_MODULE,
	.open = _vc_drv_open,
	.unlocked_ioctl = _vc_drv_vdec_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = _vc_drv_vdec_ioctl,
#endif
	.poll = _vdec_drv_poll,
	.release = _vc_drv_vdec_release,
};
#endif
static int _vc_drv_open(struct inode *inode, struct file *filp)
{

	return 0;
}

static long _vc_drv_venc_ioctl(struct file *filp, u_int cmd, u_long arg)
{
	int ret = -1;
	unsigned long   flags;
	struct drv_vc_chn_info *p_chn_info = (struct drv_vc_chn_info *)filp->private_data;
	int minor = -1;
	int is_jpeg = 0, i = 0;

	if (p_chn_info)
		minor = p_chn_info->channel_index;
	VC_DRV_IOCTL_TRACE("venc ioctl cmd=0x%x minor=%d\n", cmd, minor);
	if (cmd == DRV_VC_VCODEC_SET_CHN) {
		CHECK_IOCTL_CMD(cmd, int);
		if (copy_from_user(&minor, (int *)arg, sizeof(int)) != 0) {
			pr_err("get chn fd failed.\n");
			return ret;
		}

		if (minor < 0 || minor >= VENC_MAX_CHN_NUM) {
			pr_err("invalid channel index %d.\n", minor);
			return -1;
		}
		spin_lock_irqsave(&vc_spinlock, flags);
		if (p_chn_info) {
			spin_unlock_irqrestore(&vc_spinlock, flags);
			pr_err("venc fd is already bound to channel %d.\n",
			       p_chn_info->channel_index);
			return -EBUSY;
		}
		p_chn_info = &venc_chn_info[minor];
		filp->private_data = p_chn_info;
		p_chn_info->ref_cnt++;
		p_chn_info->channel_index = minor;
		spin_unlock_irqrestore(&vc_spinlock, flags);
		return 0;
	} else if (cmd == DRV_VC_VCODEC_GET_CHN) {
		CHECK_IOCTL_CMD(cmd, int);
		if (copy_from_user(&is_jpeg, (int *)arg, sizeof(int)) != 0) {
			pr_err("get chn fd failed.\n");
			return ret;
		}
		spin_lock_irqsave(&vc_spinlock, flags);
		if (is_jpeg) {
			for (i = jpeg_chn_start; i < JPEG_MAX_CHN_NUM; i++) {
				if (g_jpeg_enc_chn_bit_map[i] == 0) {
					g_jpeg_enc_chn_bit_map[i] = 1;
					venc_chn_info[i].is_jpeg = true;
					spin_unlock_irqrestore(&vc_spinlock, flags);
					return i;
				}
			}
			spin_unlock_irqrestore(&vc_spinlock, flags);
			pr_err("get chn fd failed, not enough jpeg enc chn\n");
			return -1;
		}

		for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
			if (!(g_venc_chn_bit_map & (1 << i))) {
				g_venc_chn_bit_map |= (1 << i);
				venc_chn_info[i].is_jpeg = false;
				spin_unlock_irqrestore(&vc_spinlock, flags);
				return i;
			}
		}
		spin_unlock_irqrestore(&vc_spinlock, flags);
		pr_err("get chn fd failed, not enough venc chn\n");
		return -1;
	}

	if (!p_chn_info) {
		pr_err("venc ioctl 0x%x requires a bound channel.\n", cmd);
		return -ENODEV;
	}

	if (minor < 0 || minor >= VENC_MAX_CHN_NUM) {
		pr_err("invalid enc channel index %d.\n", minor);
		return -1;
	}

	if (down_interruptible(&g_venc_sem_arry[minor]))
		return ret;

	switch (cmd) {
	case DRV_VC_VENC_CREATE_CHN: {
		venc_chn_attr_s st_chn_attr;

		CHECK_IOCTL_CMD(cmd, st_chn_attr);
		if (copy_from_user(&st_chn_attr, (venc_chn_attr_s *)arg,
				   sizeof(venc_chn_attr_s)) != 0) {
			break;
		}

		ret = drv_venc_create_chn(minor, &st_chn_attr);
		if (ret != 0)
			pr_err("drv_venc_create_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = true;
	} break;
	case DRV_VC_VENC_DESTROY_CHN: {
		ret = drv_venc_destroy_chn(minor);
		if (ret != 0)
			pr_err("drv_venc_destroy_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = false;

	} break;
	case DRV_VC_VENC_RESET_CHN: {
		ret = drv_venc_reset_chn(minor);
		if (ret != 0)
			pr_err("drv_venc_reset_chn with %d\n", ret);
	} break;
	case DRV_VC_VENC_START_RECV_FRAME: {
		venc_recv_pic_param_s st_recv_param;

		CHECK_IOCTL_CMD(cmd, venc_recv_pic_param_s);
		if (copy_from_user(&st_recv_param, (venc_recv_pic_param_s *)arg,
				   sizeof(venc_recv_pic_param_s)) != 0) {
			break;
		}

		ret = drv_venc_start_recvframe(minor, &st_recv_param);
		if (ret != 0)
			pr_err("drv_venc_start_recvframe with %d\n", ret);
	} break;
	case DRV_VC_VENC_STOP_RECV_FRAME: {
		ret = drv_venc_stop_recvframe(minor);
		if (ret != 0)
			pr_err("drv_venc_stop_recvframe with %d\n", ret);
	} break;
	case DRV_VC_VENC_QUERY_STATUS: {
		venc_chn_status_s st_status;

		CHECK_IOCTL_CMD(cmd, venc_chn_status_s);
		if (copy_from_user(&st_status, (venc_chn_status_s *)arg,
				   sizeof(venc_chn_status_s)) != 0) {
			break;
		}

		ret = drv_venc_query_status(minor, &st_status);
		if (ret != 0) {
			pr_err("drv_venc_query_status with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_chn_status_s *)arg, &st_status,
				 sizeof(venc_chn_status_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_CHN_ATTR: {
		venc_chn_attr_s st_chn_attr;

		CHECK_IOCTL_CMD(cmd, venc_chn_attr_s);
		if (copy_from_user(&st_chn_attr, (venc_chn_attr_s *)arg,
				   sizeof(venc_chn_attr_s)) != 0) {
			break;
		}

		ret = drv_venc_set_chn_attr(minor, &st_chn_attr);
		if (ret != 0)
			pr_err("drv_venc_set_chn_attr with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_CHN_ATTR: {
		venc_chn_attr_s st_chn_attr;

		CHECK_IOCTL_CMD(cmd, venc_chn_attr_s);
		ret = drv_venc_get_chn_attr(minor, &st_chn_attr);
		if (ret != 0) {
			pr_err("drv_venc_get_chn_attr with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_chn_attr_s *)arg, &st_chn_attr,
				 sizeof(venc_chn_attr_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_GET_STREAM: {
		venc_stream_ex_s st_stream_ex;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		venc_stream_s st_stream;
		venc_pack_s *pUserPack = NULL;
		venc_pack_s *pKernelPack = NULL;
#endif
		CHECK_IOCTL_CMD(cmd, venc_stream_ex_s);
		if (copy_from_user(&st_stream_ex, (venc_stream_ex_s *)arg,
				   sizeof(venc_stream_ex_s)) != 0) {
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (!st_stream_ex.pst_stream) {
			ret = -EFAULT;
			break;
		}

		if (copy_from_user(&st_stream, st_stream_ex.pst_stream,
				   sizeof(venc_stream_s)) != 0) {
			ret = -EFAULT;
			break;
		}

		if (!st_stream.pst_pack) {
			ret = -EFAULT;
			break;
		}

		/*
		 * The caller owns the user-space pack array.  Keep its address
		 * only for the copy-out; drv_venc_get_stream() allocates the
		 * kernel pack array itself.
		 */
		pUserPack = st_stream.pst_pack;
		st_stream.pst_pack = NULL;

		ret = drv_venc_get_stream(minor, &st_stream,
					 st_stream_ex.s32_milli_sec);
#else
		ret = drv_venc_get_stream(minor, st_stream_ex.pst_stream,
					 st_stream_ex.s32_milli_sec);
#endif

		if (ret != 0) {
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
			if (st_stream.pst_pack) {
				vfree(st_stream.pst_pack);
				st_stream.pst_pack = NULL;
			}
#endif
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (st_stream.u32_pack_count > MAX_NUM_PACKS) {
			pr_err("drv_venc_get_stream returned invalid packs cnt:%d\n",
			       st_stream.u32_pack_count);
			drv_venc_release_stream(minor, &st_stream);
			ret = -EINVAL;
			goto get_stream_free_packs;
		}
		if (st_stream.u32_pack_count != 0 && !st_stream.pst_pack) {
			pr_err("drv_venc_get_stream returned packs without storage\n");
			ret = -EINVAL;
			goto get_stream_free_packs;
		}

		// copy kernel space packs to user space
		if (st_stream.pst_pack) {
			pKernelPack = st_stream.pst_pack;
			if (copy_to_user(pUserPack, st_stream.pst_pack,
					 sizeof(venc_pack_s) *
					 st_stream.u32_pack_count) != 0) {
				ret = -EFAULT;
				drv_venc_release_stream(minor, &st_stream);
				goto get_stream_free_packs;
			}
		}

		// restore user space pointer
		st_stream.pst_pack = pUserPack;
		if (copy_to_user(st_stream_ex.pst_stream, &st_stream,
					 sizeof(venc_stream_s)) != 0) {
			pr_err("%s %d failed\n", __func__, __LINE__);
			ret = -EFAULT;
			st_stream.pst_pack = pKernelPack;
			drv_venc_release_stream(minor, &st_stream);
			goto get_stream_free_packs;
		}
		st_stream.pst_pack = pKernelPack;
#endif

		if (copy_to_user((venc_stream_ex_s *)arg, &st_stream_ex,
					 sizeof(venc_stream_ex_s)) != 0) {
			pr_err("%s %d failed\n", __func__, __LINE__);
			ret = -EFAULT;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
			drv_venc_release_stream(minor, &st_stream);
#endif
		}
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
get_stream_free_packs:
		if (st_stream.pst_pack) {
			vfree(st_stream.pst_pack);
			st_stream.pst_pack = NULL;
		}
#endif
	} break;
	case DRV_VC_VENC_RELEASE_STREAM: {
		venc_stream_s st_stream;
		venc_pack_s *pst_pack = NULL;

		CHECK_IOCTL_CMD(cmd, venc_stream_s);
		if (copy_from_user(&st_stream, (venc_stream_s *)arg,
				   sizeof(venc_stream_s)) != 0) {
			break;
		}

		if (st_stream.u32_pack_count > 0 && st_stream.u32_pack_count <= MAX_NUM_PACKS) {
			if (!st_stream.pst_pack) {
				ret = -EFAULT;
				break;
			}

			pst_pack = vmalloc(sizeof(venc_pack_s) * st_stream.u32_pack_count);
			if (pst_pack == NULL) {
				ret = DRV_ERR_VENC_NOMEM;
				break;
			}

			if (copy_from_user(pst_pack, st_stream.pst_pack,
						sizeof(venc_pack_s) * st_stream.u32_pack_count) != 0) {
				vfree(pst_pack);
				pst_pack = NULL;
				ret = -EFAULT;
				break;
			}

			st_stream.pst_pack = pst_pack;
		} else {
			pr_err("CVI_VENC_ReleaseStream invalid packs cnt:%d\n",
				st_stream.u32_pack_count);
			ret = -EINVAL;
			break;
		}

		ret = drv_venc_release_stream(minor, &st_stream);
		if (ret != 0)
			pr_err("drv_venc_release_stream with %d\n", ret);

		if (pst_pack) {
			vfree(pst_pack);
			pst_pack = NULL;
		}
	} break;
	case DRV_VC_VENC_INSERT_USERDATA: {
		venc_user_data_s st_user_data;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		__u8 *p_user_data = NULL;
#endif
		CHECK_IOCTL_CMD(cmd, venc_user_data_s);
		if (copy_from_user(&st_user_data, (venc_user_data_s *)arg,
				   sizeof(venc_user_data_s)) != 0) {
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		p_user_data = vmalloc(st_user_data.u32_len);
		if (p_user_data == NULL) {
			ret = DRV_ERR_VENC_NOMEM;
			break;
		}

		if (copy_from_user(p_user_data, st_user_data.pu8_data,
				   st_user_data.u32_len) != 0) {
			vfree(p_user_data);
			break;
		}

		st_user_data.pu8_data = p_user_data;
#endif

		ret = drv_venc_insert_userdata(minor, st_user_data.pu8_data,
						 st_user_data.u32_len);
		if (ret != 0)
			pr_err("drv_venc_insert_userdata with %d\n", ret);

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (p_user_data)
			vfree(p_user_data);
#endif
	} break;
	case DRV_VC_VENC_SEND_FRAME: {
		video_frame_info_ex_s st_frm_ex;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		video_frame_info_s stFrame;
#endif
		CHECK_IOCTL_CMD(cmd, video_frame_info_ex_s);
		if (copy_from_user(&st_frm_ex, (video_frame_info_ex_s *)arg,
				   sizeof(video_frame_info_ex_s)) != 0) {
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (copy_from_user(&stFrame, st_frm_ex.pst_frame,
				   sizeof(video_frame_info_s)) != 0) {
			break;
		}
		st_frm_ex.pst_frame = &stFrame;
#endif
		ret = drv_venc_send_frame(minor, st_frm_ex.pst_frame,
				st_frm_ex.s32_milli_sec);


	} break;
	case DRV_VC_VENC_SEND_FRAMEEX: {
		user_frame_info_ex_s st_user_frm_ex;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		user_frame_info_s st_user_frameInfo;
#endif
		CHECK_IOCTL_CMD(cmd, user_frame_info_ex_s);
		if (copy_from_user(&st_user_frm_ex, (user_frame_info_ex_s *)arg,
				   sizeof(user_frame_info_ex_s)) != 0) {
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (copy_from_user(&st_user_frameInfo, st_user_frm_ex.pst_user_frame,
				   sizeof(user_frame_info_s)) != 0) {
			break;
		}
#endif

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		ret = drv_venc_send_frame_ex(minor, &st_user_frameInfo,
						  st_user_frm_ex.s32_milli_sec);
#else
		ret = drv_venc_send_frame_ex(minor, st_user_frm_ex.pst_user_frame,
						  st_user_frm_ex.s32_milli_sec);
#endif

	} break;
	case DRV_VC_VENC_REQUEST_IDR: {
		unsigned char req_idr;

		CHECK_IOCTL_CMD(cmd, unsigned char);
		if (copy_from_user(&req_idr, (unsigned char *)arg,
				   sizeof(unsigned char)) != 0) {
			break;
		}

		ret = drv_venc_request_idr(minor, req_idr);
		if (ret != 0)
			pr_err("drv_venc_request_idr with %d\n", ret);
	} break;
	case DRV_VC_VENC_ENABLE_IDR:{
		unsigned char idr_enable;

		CHECK_IOCTL_CMD(cmd, unsigned char);
		if (copy_from_user(&idr_enable, (unsigned char *)arg,
				   sizeof(unsigned char)) != 0) {
			break;
		}

		ret = drv_venc_enable_idr(minor, idr_enable);
		if (ret != 0)
			pr_err("drv_venc_enable_idr with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_ROI_ATTR: {
		venc_roi_attr_s st_roi_attr;

		CHECK_IOCTL_CMD(cmd, venc_roi_attr_s);
		if (copy_from_user(&st_roi_attr, (venc_roi_attr_s *)arg,
				   sizeof(venc_roi_attr_s)) != 0) {
			break;
		}

		ret = drv_venc_set_roi_attr(minor, &st_roi_attr);
		if (ret != 0)
			pr_err("drv_venc_set_roi_attr with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_ROI_ATTR: {
		venc_roi_attr_s st_roi_attr;

		CHECK_IOCTL_CMD(cmd, venc_roi_attr_s);
		if (copy_from_user(&st_roi_attr, (venc_roi_attr_s *)arg,
				   sizeof(venc_roi_attr_s)) != 0) {
			break;
		}

		ret = drv_venc_get_roi_attr(minor, st_roi_attr.u32_index,
						 &st_roi_attr);
		if (ret != 0) {
			pr_err("drv_venc_get_roi_attr with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_roi_attr_s *)arg, &st_roi_attr,
				 sizeof(venc_roi_attr_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H264_TRANS: {
		venc_h264_trans_s st_h264_trans;

		CHECK_IOCTL_CMD(cmd, venc_h264_trans_s);
		if (copy_from_user(&st_h264_trans, (venc_h264_trans_s *)arg,
				   sizeof(venc_h264_trans_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h264_trans(minor, &st_h264_trans);
		if (ret != 0)
			pr_err("drv_venc_set_h264_trans with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_TRANS: {
		venc_h264_trans_s st_h264_trans;

		CHECK_IOCTL_CMD(cmd, venc_h264_trans_s);
		ret = drv_venc_get_h264_trans(minor, &st_h264_trans);
		if (ret != 0) {
			pr_err("drv_venc_get_h264_trans with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h264_trans_s *)arg, &st_h264_trans,
				 sizeof(venc_h264_trans_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H265_PRED_UNIT: {
		venc_h265_pu_s st_h265_pred_unit;

		CHECK_IOCTL_CMD(cmd, venc_h265_pu_s);
		if (copy_from_user(&st_h265_pred_unit,
				   (venc_h265_pu_s *)arg,
				   sizeof(venc_h265_pu_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h265_predunit(minor, &st_h265_pred_unit);
		if (ret != 0)
			pr_err("drv_venc_set_h265_predunit with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_PRED_UNIT: {
		venc_h265_pu_s st_h265_pred_unit;

		CHECK_IOCTL_CMD(cmd, venc_h265_pu_s);
		ret = drv_venc_get_h265_predunit(minor, &st_h265_pred_unit);
		if (ret != 0) {
			pr_err("drv_venc_get_h265_predunit with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h265_pu_s *)arg, &st_h265_pred_unit,
				 sizeof(venc_h265_pu_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H264_ENTROPY: {
		venc_h264_entropy_s st_h264_entropy;

		CHECK_IOCTL_CMD(cmd, venc_h264_entropy_s);
		if (copy_from_user(&st_h264_entropy,
				   (venc_h264_entropy_s *)arg,
				   sizeof(venc_h264_entropy_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h264_entropy(minor, &st_h264_entropy);
		if (ret != 0)
			pr_err("drv_venc_set_h264_entropy with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_ENTROPY: {
		venc_h264_entropy_s st_h264_entropy;

		CHECK_IOCTL_CMD(cmd, venc_h264_entropy_s);
		ret = drv_venc_get_h264_entropy(minor, &st_h264_entropy);
		if (ret != 0) {
			pr_err("drv_venc_get_h264_entropy with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h264_entropy_s *)arg, &st_h264_entropy,
				 sizeof(venc_h264_entropy_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H264_VUI: {
		venc_h264_vui_s st_h264_vui;

		CHECK_IOCTL_CMD(cmd, venc_h264_vui_s);
		if (copy_from_user(&st_h264_vui, (venc_h264_vui_s *)arg,
				   sizeof(venc_h264_vui_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h264_vui(minor, &st_h264_vui);
		if (ret != 0)
			pr_err("drv_venc_set_h264_vui with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_VUI: {
		venc_h264_vui_s st_h264_vui;

		CHECK_IOCTL_CMD(cmd, venc_h264_vui_s);
		ret = drv_venc_get_h264_vui(minor, &st_h264_vui);
		if (ret != 0) {
			pr_err("drv_venc_get_h264_vui with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h264_vui_s *)arg, &st_h264_vui,
				 sizeof(venc_h264_vui_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H265_VUI: {
		venc_h265_vui_s st_h265_vui;

		CHECK_IOCTL_CMD(cmd, venc_h265_vui_s);
		if (copy_from_user(&st_h265_vui, (venc_h265_vui_s *)arg,
				   sizeof(venc_h265_vui_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h265_vui(minor, &st_h265_vui);
		if (ret != 0)
			pr_err("drv_venc_set_h265_vui with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_VUI: {
		venc_h265_vui_s st_h265_vui;

		CHECK_IOCTL_CMD(cmd, venc_h265_vui_s);
		ret = drv_venc_get_h265_vui(minor, &st_h265_vui);
		if (ret != 0) {
			pr_err("drv_venc_get_h265_vui with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h265_vui_s *)arg, &st_h265_vui,
				 sizeof(venc_h265_vui_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_JPEG_PARAM: {
		venc_jpeg_param_s st_jpeg_param;

		CHECK_IOCTL_CMD(cmd, venc_jpeg_param_s);
		if (copy_from_user(&st_jpeg_param, (venc_jpeg_param_s *)arg,
				   sizeof(venc_jpeg_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_jpeg_param(minor, &st_jpeg_param);
		if (ret != 0)
			pr_err("drv_venc_set_jpeg_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_JPEG_PARAM: {
		venc_jpeg_param_s st_jpeg_param;

		CHECK_IOCTL_CMD(cmd, venc_jpeg_param_s);
		ret = drv_venc_get_jpeg_param(minor, &st_jpeg_param);
		if (ret != 0) {
			pr_err("drv_venc_get_jpeg_param with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_jpeg_param_s *)arg, &st_jpeg_param,
				 sizeof(venc_jpeg_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_MJPEG_PARAM: {
		venc_mjpeg_param_s st_mjpeg_param;

		CHECK_IOCTL_CMD(cmd, venc_mjpeg_param_s);
		if (copy_from_user(&st_mjpeg_param, (venc_mjpeg_param_s *) arg,
			sizeof(venc_mjpeg_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_mjpeg_param(minor, &st_mjpeg_param);
		if (ret != 0) {
			pr_err("drv_venc_set_mjpeg_param with:%d\n", ret);
			break;
		}
	} break;

	case DRV_VC_VENC_GET_MJPEG_PARAM: {
		venc_mjpeg_param_s st_mjpeg_param;

		CHECK_IOCTL_CMD(cmd, venc_mjpeg_param_s);
		ret = drv_venc_get_mjpeg_param(minor, &st_mjpeg_param);
		if (ret != 0) {
			pr_err("drv_venc_get_mjpeg_param with:%d\n", ret);
			break;
		}

		if (copy_to_user((venc_mjpeg_param_s *)arg, &st_mjpeg_param,
				sizeof(venc_mjpeg_param_s)) != 0) {
			pr_err("drv_venc_get_mjpeg_param with:%d", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_GET_RC_PARAM: {
		venc_rc_param_s st_rc_param;

		CHECK_IOCTL_CMD(cmd, venc_rc_param_s);
		ret = drv_venc_get_rc_param(minor, &st_rc_param);
		if (ret != 0) {
			pr_err("drv_venc_get_rc_param with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_rc_param_s *)arg, &st_rc_param,
				 sizeof(venc_rc_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_RC_PARAM: {
		venc_rc_param_s st_rc_param;

		CHECK_IOCTL_CMD(cmd, venc_rc_param_s);
		if (copy_from_user(&st_rc_param, (venc_rc_param_s *)arg,
				   sizeof(venc_rc_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_rc_param(minor, &st_rc_param);
		if (ret != 0)
			pr_err("drv_venc_set_rc_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_REF_PARAM: {
		venc_ref_param_s st_ref_param;

		CHECK_IOCTL_CMD(cmd, venc_ref_param_s);
		if (copy_from_user(&st_ref_param, (venc_ref_param_s *)arg,
				   sizeof(venc_ref_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_ref_param(minor, &st_ref_param);
		if (ret != 0)
			pr_err("drv_venc_set_ref_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_REF_PARAM: {
		venc_ref_param_s st_ref_param;

		CHECK_IOCTL_CMD(cmd, venc_ref_param_s);
		ret = drv_venc_get_ref_param(minor, &st_ref_param);
		if (ret != 0) {
			pr_err("drv_venc_get_ref_param with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_ref_param_s *)arg, &st_ref_param,
				 sizeof(venc_ref_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H265_TRANS: {
		venc_h265_trans_s st_h265_trans;

		CHECK_IOCTL_CMD(cmd, venc_h265_trans_s);
		if (copy_from_user(&st_h265_trans, (venc_h265_trans_s *)arg,
				   sizeof(venc_h265_trans_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h265_trans(minor, &st_h265_trans);
		if (ret != 0)
			pr_err("drv_venc_set_h265_trans with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_TRANS: {
		venc_h265_trans_s st_h265_trans;

		CHECK_IOCTL_CMD(cmd, venc_h265_trans_s);
		ret = drv_venc_get_h265_trans(minor, &st_h265_trans);
		if (ret != 0) {
			pr_err("drv_venc_get_h265_trans with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h265_trans_s *)arg, &st_h265_trans,
				 sizeof(venc_h265_trans_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_FRAMELOST_STRATEGY: {
		venc_framelost_s st_frm_lost_param;

		CHECK_IOCTL_CMD(cmd, venc_framelost_s);
		if (copy_from_user(&st_frm_lost_param, (venc_framelost_s *)arg,
				   sizeof(venc_framelost_s)) != 0) {
			break;
		}

		ret = drv_venc_set_framelost_strategy(minor, &st_frm_lost_param);
		if (ret != 0) {
			pr_err("drv_venc_set_framelost_strategy with %d\n",
				   ret);
		}
	} break;
	case DRV_VC_VENC_GET_FRAMELOST_STRATEGY: {
		venc_framelost_s st_frm_lost_param;

		CHECK_IOCTL_CMD(cmd, venc_framelost_s);
		ret = drv_venc_get_framelost_strategy(minor, &st_frm_lost_param);
		if (ret != 0) {
			pr_err("drv_venc_get_framelost_strategy with %d\n",
				   ret);
			break;
		}

		if (copy_to_user((venc_framelost_s *)arg, &st_frm_lost_param,
				 sizeof(venc_framelost_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_SUPERFRAME_STRATEGY: {
		venc_superframe_cfg_s st_super_frm_param;

		CHECK_IOCTL_CMD(cmd, venc_superframe_cfg_s);
		if (copy_from_user(&st_super_frm_param,
				   (venc_superframe_cfg_s *)arg,
				   sizeof(venc_superframe_cfg_s)) != 0) {
			break;
		}

		ret =
			drv_venc_set_superframe_strategy(minor, &st_super_frm_param);
		if (ret != 0) {
			pr_err("drv_venc_set_superframe_strategy with %d\n",
				   ret);
		}
	} break;
	case DRV_VC_VENC_GET_SUPERFRAME_STRATEGY: {
		venc_superframe_cfg_s st_super_frm_param;

		CHECK_IOCTL_CMD(cmd, venc_superframe_cfg_s);
		ret =
			drv_venc_get_superframe_strategy(minor, &st_super_frm_param);
		if (ret != 0) {
			pr_err("drv_venc_get_superframe_strategy with %d\n",
				   ret);
			break;
		}

		if (copy_to_user((venc_superframe_cfg_s *)arg, &st_super_frm_param,
				 sizeof(venc_superframe_cfg_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_CHN_PARAM: {
		venc_chn_param_s st_chn_param;

		CHECK_IOCTL_CMD(cmd, venc_chn_param_s);
		if (copy_from_user(&st_chn_param, (venc_chn_param_s *)arg,
				   sizeof(venc_chn_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_chn_param(minor, &st_chn_param);
		if (ret != 0)
			pr_err("drv_venc_set_chn_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_CHN_PARAM: {
		venc_chn_param_s st_chn_param;

		CHECK_IOCTL_CMD(cmd, venc_chn_param_s);
		ret = drv_venc_get_chn_param(minor, &st_chn_param);
		if (ret != 0) {
			pr_err("drv_venc_get_chn_param with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_chn_param_s *)arg, &st_chn_param,
				 sizeof(venc_chn_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_MOD_PARAM: {
		venc_param_mod_s st_mod_param;

		CHECK_IOCTL_CMD(cmd, venc_param_mod_s);
		if (copy_from_user(&st_mod_param, (venc_param_mod_s *)arg,
				   sizeof(venc_param_mod_s)) != 0) {
			break;
		}
		ret = drv_venc_set_modparam(&st_mod_param);
		if (ret != 0)
			pr_err("drv_venc_set_modparam with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_MOD_PARAM: {
		venc_param_mod_s st_mod_param;

		CHECK_IOCTL_CMD(cmd, venc_param_mod_s);
		if (copy_from_user(&st_mod_param, (venc_param_mod_s *)arg,
				   sizeof(venc_param_mod_s)) != 0) {
			break;
		}

		ret = drv_venc_get_modparam(&st_mod_param);
		if (ret != 0) {
			pr_err("drv_venc_get_modparam with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_param_mod_s *)arg, &st_mod_param,
				 sizeof(venc_param_mod_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_ATTACH_VBPOOL: {
		venc_chn_pool_s st_pool;

		CHECK_IOCTL_CMD(cmd, venc_chn_pool_s);
		if (copy_from_user(&st_pool, (venc_chn_pool_s *)arg,
				   sizeof(venc_chn_pool_s)) != 0) {
			break;
		}

		ret = drv_venc_attach_vbpool(minor, &st_pool);
		if (ret != 0)
			pr_err("drv_venc_attach_vbpool with %d\n", ret);
	} break;
	case DRV_VC_VENC_DETACH_VBPOOL: {
		ret = drv_venc_detach_vbpool(minor);
		if (ret != 0)
			pr_err("drv_venc_detach_vbpool with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_CUPREDICTION: {
		venc_cu_prediction_s st_cu_prediction;

		CHECK_IOCTL_CMD(cmd, venc_cu_prediction_s);
		if (copy_from_user(&st_cu_prediction, (venc_cu_prediction_s *)arg,
				   sizeof(venc_cu_prediction_s)) != 0) {
			break;
		}

		ret = drv_venc_set_cu_prediction(minor, &st_cu_prediction);
		if (ret != 0)
			pr_err("drv_venc_set_cu_prediction with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_CUPREDICTION: {
		venc_cu_prediction_s st_cu_prediction;

		CHECK_IOCTL_CMD(cmd, venc_cu_prediction_s);
		ret = drv_venc_get_cu_prediction(minor, &st_cu_prediction);
		if (ret != 0) {
			pr_err("drv_venc_get_cu_prediction with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_cu_prediction_s *)arg, &st_cu_prediction,
				 sizeof(venc_cu_prediction_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_CALC_FRAME_PARAM: {
		venc_frame_param_s st_frame_param;

		CHECK_IOCTL_CMD(cmd, venc_frame_param_s);
		if (copy_from_user(&st_frame_param, (venc_frame_param_s *)arg,
				   sizeof(venc_frame_param_s)) != 0) {
			break;
		}

		ret = drv_venc_calc_frame_param(minor, &st_frame_param);
		if (ret != 0)
			pr_err("drv_venc_calc_frame_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_SET_FRAME_PARAM: {
		venc_frame_param_s st_frame_param;

		CHECK_IOCTL_CMD(cmd, venc_frame_param_s);
		if (copy_from_user(&st_frame_param, (venc_frame_param_s *)arg,
				   sizeof(venc_frame_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_frame_param(minor, &st_frame_param);
		if (ret != 0)
			pr_err("drv_venc_set_frame_param with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_FRAME_PARAM: {
		venc_frame_param_s st_frame_param;

		CHECK_IOCTL_CMD(cmd, venc_frame_param_s);
		ret = drv_venc_get_frame_param(minor, &st_frame_param);
		if (ret != 0) {
			pr_err("drv_venc_get_frame_param with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_frame_param_s *)arg, &st_frame_param,
				 sizeof(venc_frame_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H264_SLICE_SPLIT: {
		venc_h264_slice_split_s st_h264_split;

		CHECK_IOCTL_CMD(cmd, venc_h264_slice_split_s);
		if (copy_from_user(&st_h264_split, (venc_h264_slice_split_s *)arg,
				sizeof(venc_h264_slice_split_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h264_slicesplit(minor, &st_h264_split);
		if (ret != 0)
			pr_err("drv_venc_set_h264_slicesplit with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_SLICE_SPLIT: {
		venc_h264_slice_split_s st_h264_split;

		CHECK_IOCTL_CMD(cmd, venc_h264_slice_split_s);
		ret = drv_venc_get_h264_slicesplit(minor, &st_h264_split);
		if (ret != 0) {
			pr_err("drv_venc_get_h264_slicesplit with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h264_slice_split_s *)arg, &st_h264_split,
				 sizeof(venc_h264_slice_split_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H265_SLICE_SPLIT: {
		venc_h265_slice_split_s st_h265_split;

		CHECK_IOCTL_CMD(cmd, venc_h265_slice_split_s);
		if (copy_from_user(&st_h265_split, (venc_h265_slice_split_s *)arg,
				sizeof(venc_h265_slice_split_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h265_slicesplit(minor, &st_h265_split);
		if (ret != 0)
			pr_err("drv_venc_set_h265_slicesplit with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_SLICE_SPLIT: {
		venc_h265_slice_split_s st_h265_split;

		CHECK_IOCTL_CMD(cmd, venc_h265_slice_split_s);
		ret = drv_venc_get_h265_slicesplit(minor, &st_h265_split);
		if (ret != 0) {
			pr_err("drv_venc_get_h265_slicesplit with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h265_slice_split_s *)arg, &st_h265_split,
				 sizeof(venc_h265_slice_split_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H264_DBLK: {
		venc_h264_dblk_s st_h264_dblk;

		CHECK_IOCTL_CMD(cmd, venc_h264_dblk_s);
		if (copy_from_user(&st_h264_dblk, (venc_h264_dblk_s *)arg,
				   sizeof(venc_h264_dblk_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h264_dblk(minor, &st_h264_dblk);
		if (ret != 0)
			pr_err("drv_venc_set_h264_dblk with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H264_DBLK: {
		venc_h264_dblk_s st_h264_dblk;

		CHECK_IOCTL_CMD(cmd, venc_h264_dblk_s);
		ret = drv_venc_get_h264_dblk(minor, &st_h264_dblk);
		if (ret != 0) {
			pr_err("drv_venc_get_h264_dblk with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h264_dblk_s *)arg, &st_h264_dblk,
				 sizeof(venc_h264_dblk_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H265_DBLK: {
		venc_h265_dblk_s st_h265_dblk;

		CHECK_IOCTL_CMD(cmd, venc_h265_dblk_s);
		if (copy_from_user(&st_h265_dblk, (venc_h265_dblk_s *)arg,
				   sizeof(venc_h265_dblk_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h265_dblk(minor, &st_h265_dblk);
		if (ret != 0)
			pr_err("drv_venc_set_h265_dblk with %d\n", ret);
	} break;
	case DRV_VC_VENC_GET_H265_DBLK: {
		venc_h265_dblk_s st_h265_dblk;

		CHECK_IOCTL_CMD(cmd, venc_h265_dblk_s);
		ret = drv_venc_get_h265_dblk(minor, &st_h265_dblk);
		if (ret != 0) {
			pr_err("drv_venc_get_h265_dblk with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h265_dblk_s *)arg, &st_h265_dblk,
				 sizeof(venc_h265_dblk_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_H264_INTRA_PRED: {
		venc_h264_intra_pred_s st_h264_intra_pred;

		CHECK_IOCTL_CMD(cmd, venc_h264_intra_pred_s);
		if (copy_from_user(&st_h264_intra_pred, (venc_h264_intra_pred_s *)arg,
				sizeof(venc_h264_intra_pred_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h264_intrapred(minor, &st_h264_intra_pred);
		if (ret != 0) {
			pr_err("drv_venc_set_h264_intrapred with %d\n", ret);
			break;
		}
	} break;

	case DRV_VC_VENC_GET_H264_INTRA_PRED: {
		venc_h264_intra_pred_s st_h264_intra_pred;

		CHECK_IOCTL_CMD(cmd, venc_h264_intra_pred_s);
		ret = drv_venc_get_h264_intrapred(minor, &st_h264_intra_pred);
		if (ret != 0) {
			pr_err("drv_venc_get_h264_intrapred with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h264_intra_pred_s *)arg, &st_h264_intra_pred,
				 sizeof(venc_h264_intra_pred_s)) != 0) {
			ret = -1;
		}
	} break;

	case DRV_VC_VENC_SET_H265_SAO: {
		venc_h265_sao_s stH265Sao;

		CHECK_IOCTL_CMD(cmd, venc_h265_sao_s);
		if (copy_from_user(&stH265Sao, (venc_h265_sao_s *)arg,
				   sizeof(venc_h265_sao_s)) != 0) {
			break;
		}

		ret = drv_venc_set_h265_sao(minor, &stH265Sao);
		if (ret != 0)
			pr_err("drv_venc_set_h265_sao with %d\n", ret);

	} break;
	case DRV_VC_VENC_GET_H265_SAO: {
		venc_h265_sao_s stH265Sao;

		CHECK_IOCTL_CMD(cmd, venc_h265_sao_s);
		ret = drv_venc_get_h265_sao(minor, &stH265Sao);
		if (ret != 0) {
			pr_err("drv_venc_get_h265_sao with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_h265_sao_s *)arg, &stH265Sao,
				 sizeof(venc_h265_sao_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_ENABLE_SVC: {
		unsigned char enable_svc = 0;

		CHECK_IOCTL_CMD(cmd, unsigned char);
		if (copy_from_user(&enable_svc, (unsigned char *)arg,
		   sizeof(unsigned char)) != 0) {
			break;
		}
		ret = drv_venc_enable_svc(minor, enable_svc);
		if (ret != 0) {
			pr_err("DRV_VC_VENC_ENABLE_SVC with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_SET_SVC_PARAM: {
		venc_svc_param_s st_svc_param;

		CHECK_IOCTL_CMD(cmd, venc_svc_param_s);
		if (copy_from_user(&st_svc_param, (venc_svc_param_s *)arg,
		   sizeof(venc_svc_param_s)) != 0) {
			break;
		}

		ret = drv_venc_set_svc_param(minor, &st_svc_param);
		if (ret != 0) {
			pr_err("DRV_VC_VENC_SET_SVC_PARAM with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_GET_SVC_PARAM: {
		venc_svc_param_s st_svc_param;

		CHECK_IOCTL_CMD(cmd, venc_svc_param_s);
		ret = drv_venc_get_svc_param(minor, &st_svc_param);

		if (ret != 0) {
			pr_err("DRV_VC_VENC_GET_SVC_PARAM with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_svc_param_s *)arg, &st_svc_param,
		   sizeof(venc_svc_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VENC_SET_DEBREATH_EFFECT: {
		venc_debreatheffect_s st_debreath_effect;

		CHECK_IOCTL_CMD(cmd, venc_debreatheffect_s);
		if (copy_from_user(&st_debreath_effect, (venc_debreatheffect_s *)arg,
		   sizeof(venc_debreatheffect_s)) != 0) {
			break;
		}

		ret = drv_venc_set_debreatheffect(minor, &st_debreath_effect);
		if (ret != 0) {
			pr_err("DRV_VC_VENC_SET_DEBREATH_EFFECT with %d\n", ret);
			break;
		}
	} break;
	case DRV_VC_VENC_GET_DEBREATH_EFFECT: {
		venc_debreatheffect_s st_debreath_effect;

		CHECK_IOCTL_CMD(cmd, venc_debreatheffect_s);
		ret = drv_venc_get_debreatheffect(minor, &st_debreath_effect);

		if (ret != 0) {
			pr_err("DRV_VC_VENC_GET_DEBREATH_EFFECT with %d\n", ret);
			break;
		}

		if (copy_to_user((venc_debreatheffect_s *)arg, &st_debreath_effect,
		   sizeof(venc_debreatheffect_s)) != 0) {
			ret = -1;
		}
	} break;

#ifdef VC_DRIVER_TEST
	case DRV_VC_VENC_ENC_JPEG_TEST: {
		ret = jpeg_enc_test(arg);
	} break;
#endif
	default: {
		pr_err("venc un-handle cmd id: %x\n", cmd);
	} break;
	}

	up(&g_venc_sem_arry[minor]);
	return ret;
}
#ifdef ENABLE_DEC
static long _vc_drv_vdec_ioctl(struct file *filp, u_int cmd, u_long arg)
{
	int ret = -1;
	unsigned long   flags;
	struct drv_vc_chn_info *p_chn_info = (struct drv_vc_chn_info *)filp->private_data;
	int minor;
	int is_jpeg = 0, i = 0;

	if (p_chn_info)
		minor = p_chn_info->channel_index;
	if (cmd == DRV_VC_VCODEC_SET_CHN) {
		CHECK_IOCTL_CMD(cmd, int);
		if (copy_from_user(&minor, (int *)arg, sizeof(int)) != 0) {
			pr_err("get chn fd failed.\n");
			return ret;
		}

		if (minor < 0 || minor > VDEC_MAX_CHN_NUM) {
			pr_err("invalid channel index %d.\n", minor);
			return -1;
		}
		spin_lock_irqsave(&vc_spinlock, flags);
		if (!p_chn_info) {
			p_chn_info = &vdec_chn_info[minor];
			filp->private_data = &vdec_chn_info[minor];
		}
		p_chn_info->ref_cnt++;
		p_chn_info->channel_index = minor;
		spin_unlock_irqrestore(&vc_spinlock, flags);

		return 0;
	} else if (cmd == DRV_VC_VCODEC_GET_CHN) {
		CHECK_IOCTL_CMD(cmd, int);
		if (copy_from_user(&is_jpeg, (int *)arg, sizeof(int)) != 0) {
			pr_err("get chn fd failed.\n");
			return ret;
		}
		spin_lock_irqsave(&vc_spinlock, flags);
		if (is_jpeg) {
			for (i = jpeg_chn_start; i < JPEG_MAX_CHN_NUM; i++) {
				if (jpeg_dec_chn_bit_map[i] == 0) {
					jpeg_dec_chn_bit_map[i] = 1;
					vdec_chn_info[i].is_jpeg = true;
					spin_unlock_irqrestore(&vc_spinlock, flags);
					return i;
				}
			}
			spin_unlock_irqrestore(&vc_spinlock, flags);
			pr_err("get chn fd failed, not enough jpeg dec chn\n");
			return -1;
		}
		for (i = 0; i < VC_MAX_CHN_NUM*2; i++) {
			if (!(vdec_chn_bit_map & ((uint64_t)1 << i))) {
				vdec_chn_bit_map |= ((uint64_t)1 << i);
				vdec_chn_info[i].is_jpeg = false;
				spin_unlock_irqrestore(&vc_spinlock, flags);
				return i;
			}
		}
		spin_unlock_irqrestore(&vc_spinlock, flags);
		pr_err("get chn fd failed, not enough vdec chn\n");
		return -1;
	}

	if (minor < 0 || minor > VDEC_MAX_CHN_NUM) {
		pr_err("invalid dec channel index %d.\n", minor);
		return -1;
	}

	if (down_interruptible(&vdecSemArry[minor]))
		return ret;

	switch (cmd) {
	case DRV_VC_VDEC_CREATE_CHN: {
		vdec_chn_attr_s st_chn_attr;

		CHECK_IOCTL_CMD(cmd, vdec_chn_attr_s);
		if (copy_from_user(&st_chn_attr, (vdec_chn_attr_s *)arg,
				   sizeof(vdec_chn_attr_s)) != 0) {
			break;
		}

		ret = drv_vdec_create_chn(minor, &st_chn_attr);
		if (ret != 0)
			pr_err("drv_vdec_create_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = true;
	} break;
	case DRV_VC_VDEC_DESTROY_CHN: {
		ret = drv_vdec_destroy_chn(minor);
		if (ret != 0)
			pr_err("drv_vdec_destroy_chn with %d\n", ret);
		else if (p_chn_info)
			p_chn_info->is_channel_exist = false;
	} break;
	case DRV_VC_VDEC_GET_CHN_ATTR: {
		vdec_chn_attr_s st_chn_attr;

		CHECK_IOCTL_CMD(cmd, vdec_chn_attr_s);
		ret = drv_vdec_get_chn_attr(minor, &st_chn_attr);
		if (ret != 0) {
			pr_err("drv_vdec_get_chn_attr with %d\n", ret);
			break;
		}

		if (copy_to_user((vdec_chn_attr_s *)arg, &st_chn_attr,
				 sizeof(vdec_chn_attr_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VDEC_SET_CHN_ATTR: {
		vdec_chn_attr_s st_chn_attr;

		CHECK_IOCTL_CMD(cmd, vdec_chn_attr_s);
		if (copy_from_user(&st_chn_attr, (vdec_chn_attr_s *)arg,
				   sizeof(vdec_chn_attr_s)) != 0) {
			break;
		}

		ret = drv_vdec_set_chn_attr(minor, &st_chn_attr);
		if (ret != 0)
			pr_err("drv_vdec_set_chn_attr with %d\n", ret);
	} break;
	case DRV_VC_VDEC_START_RECV_STREAM: {
		ret = drv_vdec_start_recv_stream(minor);
		if (ret != 0)
			pr_err("drv_vdec_start_recv_stream with %d\n", ret);
	} break;
	case DRV_VC_VDEC_STOP_RECV_STREAM: {
		ret = drv_vdec_stop_recv_stream(minor);
		if (ret != 0)
			pr_err("drv_vdec_stop_recv_stream with %d\n", ret);
	} break;
	case DRV_VC_VDEC_QUERY_STATUS: {
		vdec_chn_status_s st_status;

		CHECK_IOCTL_CMD(cmd, vdec_chn_status_s);
		if (copy_from_user(&st_status, (vdec_chn_status_s *)arg,
				   sizeof(vdec_chn_status_s)) != 0) {
			break;
		}

		ret = drv_vdec_query_status(minor, &st_status);
		if (ret != 0) {
			pr_err("drv_vdec_query_status with %d\n", ret);
			break;
		}

		if (copy_to_user((vdec_chn_status_s *)arg, &st_status,
				 sizeof(vdec_chn_status_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VDEC_RESET_CHN: {
		ret = drv_vdec_reset_chn(minor);
		if (ret != 0)
			pr_err("drv_vdec_reset_chn with %d\n", ret);
	} break;
	case DRV_VC_VDEC_SET_CHN_PARAM: {
		vdec_chn_param_s st_chn_param;

		CHECK_IOCTL_CMD(cmd, vdec_chn_param_s);
		if (copy_from_user(&st_chn_param, (vdec_chn_param_s *)arg,
				   sizeof(vdec_chn_param_s)) != 0) {
			break;
		}

		ret = drv_vdec_set_chn_param(minor, &st_chn_param);
		if (ret != 0)
			pr_err("drv_vdec_set_chn_param with %d\n", ret);
	} break;
	case DRV_VC_VDEC_GET_CHN_PARAM: {
		vdec_chn_param_s st_chn_param;

		CHECK_IOCTL_CMD(cmd, vdec_chn_param_s);
		ret = drv_vdec_get_chn_param(minor, &st_chn_param);
		if (ret != 0) {
			pr_err("drv_vdec_get_chn_param with %d\n", ret);
			break;
		}

		if (copy_to_user((vdec_chn_param_s *)arg, &st_chn_param,
				 sizeof(vdec_chn_param_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VDEC_SEND_STREAM: {
		vdec_stream_ex_s st_stream_ex;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		vdec_stream_s st_stream;
		__u8 *pStreamData = NULL;
#endif

		CHECK_IOCTL_CMD(cmd, vdec_stream_ex_s);
		if (copy_from_user(&st_stream_ex, (vdec_stream_ex_s *)arg,
				   sizeof(vdec_stream_ex_s)) != 0) {
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (copy_from_user(&st_stream, st_stream_ex.pst_stream,
				   sizeof(vdec_stream_s)) != 0) {
			break;
		}
		st_stream_ex.pst_stream = &st_stream;

		if (st_stream.u32_len) {
			pStreamData = osal_vmalloc(st_stream.u32_len);
			if (pStreamData == NULL) {
				ret = DRV_ERR_VENC_NOMEM;
				break;
			}

			if (copy_from_user(pStreamData, st_stream.pu8_addr,
					   st_stream.u32_len) != 0) {
				vfree(pStreamData);
				break;
			}
		}
		st_stream.pu8_addr = pStreamData;
#endif

		ret = drv_vdec_send_stream(minor, st_stream_ex.pst_stream,
						 st_stream_ex.s32_milli_sec);
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (pStreamData)
			vfree(pStreamData);
#endif
	} break;
	case DRV_VC_VDEC_GET_FRAME: {
		video_frame_info_ex_s st_frm_infoEx;
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		video_frame_info_s st_frm_info;
		video_frame_info_s *pUserFrameInfo; // keep user space pointer on frame info
#endif

		CHECK_IOCTL_CMD(cmd, video_frame_info_ex_s);
		if (copy_from_user(&st_frm_infoEx, (video_frame_info_ex_s *)arg,
				   sizeof(video_frame_info_ex_s)) != 0) {
			break;
		}

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (copy_from_user(&st_frm_info, st_frm_infoEx.pst_frame,
				   sizeof(video_frame_info_s)) != 0) {
			break;
		}
		pUserFrameInfo = st_frm_infoEx.pst_frame;
		st_frm_infoEx.pst_frame = &st_frm_info; // replace user space pointer
#endif

		ret = drv_vdec_get_frame(minor, st_frm_infoEx.pst_frame,
					   st_frm_infoEx.s32_milli_sec);
		if (ret != 0)
			break;

#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
		if (copy_to_user(pUserFrameInfo, st_frm_infoEx.pst_frame,
				   sizeof(video_frame_info_s)) != 0) {
			break;
		}
		st_frm_infoEx.pst_frame = pUserFrameInfo; // restore user space pointer
#endif

		if (copy_to_user((video_frame_info_ex_s *)arg, &st_frm_infoEx,
				 sizeof(video_frame_info_ex_s)) != 0) {
			ret = -1;
		}
	} break;
	case DRV_VC_VDEC_RELEASE_FRAME: {
		video_frame_info_s st_frm_info;

		CHECK_IOCTL_CMD(cmd, video_frame_info_s);
		if (copy_from_user(&st_frm_info, (video_frame_info_s *)arg,
				   sizeof(video_frame_info_s)) != 0) {
			break;
		}

		ret = drv_vdec_release_frame(minor, &st_frm_info);
		if (ret != 0)
			pr_err("drv_vdec_release_frame with %d\n", ret);
	} break;
	case DRV_VC_VDEC_ATTACH_VBPOOL: {
		vdec_chn_pool_s st_pool;

		CHECK_IOCTL_CMD(cmd, vdec_chn_pool_s);
		if (copy_from_user(&st_pool, (vdec_chn_pool_s *)arg,
				   sizeof(vdec_chn_pool_s)) != 0) {
			break;
		}

		ret = drv_vdec_attach_vbpool(minor, &st_pool);
		if (ret != 0)
			pr_err("drv_vdec_attach_vbpool with %d\n", ret);
	} break;
	case DRV_VC_VDEC_DETACH_VBPOOL: {
		ret = drv_vdec_detach_vbpool(minor);
		if (ret != 0)
			pr_err("drv_vdec_detach_vbpool with %d\n", ret);
	} break;
	case DRV_VC_VDEC_SET_MOD_PARAM: {
		vdec_mod_param_s st_mod_param;

		CHECK_IOCTL_CMD(cmd, vdec_mod_param_s);
		if (copy_from_user(&st_mod_param, (vdec_mod_param_s *)arg,
				   sizeof(vdec_mod_param_s)) != 0) {
			break;
		}

		ret = drv_vdec_set_mod_param(&st_mod_param);
		if (ret != 0)
			pr_err("drv_vdec_set_mod_param with %d\n", ret);
	} break;
	case DRV_VC_VDEC_GET_MOD_PARAM: {
		vdec_mod_param_s st_mod_param;

		CHECK_IOCTL_CMD(cmd, vdec_mod_param_s);
		if (copy_from_user(&st_mod_param, (vdec_mod_param_s *)arg,
				   sizeof(vdec_mod_param_s)) != 0) {
			break;
		}

		ret = drv_vdec_get_mod_param(&st_mod_param);
		if (ret != 0) {
			pr_err("drv_vdec_get_mod_param with %d\n", ret);
			break;
		}

		if (copy_to_user((vdec_mod_param_s *)arg, &st_mod_param,
				 sizeof(vdec_mod_param_s)) != 0) {
			ret = -1;
		}
	} break;
#ifdef VC_DRIVER_TEST
	case DRV_VC_VDEC_DEC_JPEG_TEST: {
		ret = jpeg_dec_test(arg);
	} break;
#endif
	case DRV_VC_VDEC_FRAME_ADD_USER: {
		video_frame_info_s st_frm_info;

		CHECK_IOCTL_CMD(cmd, video_frame_info_s);
		if (copy_from_user(&st_frm_info, (video_frame_info_s *)arg,
			sizeof(video_frame_info_s)) != 0)
			break;

		ret = drv_vdec_frame_buffer_add_user(minor, &st_frm_info);

	} break;

	default: {
		pr_err("vdec un-handle cmd id: %x\n", cmd);
	} break;
	}

	up(&vdecSemArry[minor]);
	return ret;
}
#endif
extern int drv_venc_get_left_streamframes(int ve_chn);
int vdec_get_output_frame_count(vdec_chn vd_chn);

static unsigned int _vc_drv_poll(struct file *filp,
					struct poll_table_struct *wait)
{
	unsigned int mask = 0;
	unsigned int minor = -1;
	struct drv_vc_chn_info *p_chn_info = (struct drv_vc_chn_info *)filp->private_data;

	if (p_chn_info && p_chn_info->channel_index >= 0) {
		minor = p_chn_info->channel_index;
		poll_wait(filp, (wait_queue_head_t *)drv_venc_get_chn_wait(minor), wait);

		if (drv_venc_get_left_streamframes(minor) > 0)
			mask |= POLLIN | POLLRDNORM;
	}

	return mask;
}

#ifdef ENABLE_DEC
static unsigned int _vdec_drv_poll(struct file *filp,
					struct poll_table_struct *wait)
{
	unsigned int mask = 0;
	unsigned int minor = -1;
	struct drv_vc_chn_info *p_chn_info = (struct drv_vc_chn_info *)filp->private_data;

	if (p_chn_info && p_chn_info->channel_index >= 0) {
		minor = p_chn_info->channel_index;
		poll_wait(filp, (wait_queue_head_t *)g_vdec_wait_queue[minor].wait, wait);

		if (vdec_get_output_frame_count(minor) > 0)
			mask |= POLLIN | POLLRDNORM;
	}

	return mask;
}
#endif
static int _vc_drv_venc_release(struct inode *inode, struct file *filp)
{
	struct drv_vc_chn_info *p_chn_info = (struct drv_vc_chn_info *)filp->private_data;
	unsigned long   flags;

	if (p_chn_info && p_chn_info->channel_index >= 0) {
		spin_lock_irqsave(&vc_spinlock, flags);
		if (p_chn_info->ref_cnt == 0) {
			spin_unlock_irqrestore(&vc_spinlock, flags);
			pr_err("venc channel %d has an invalid zero ref count.\n",
			       p_chn_info->channel_index);
			filp->private_data = NULL;
			return -EINVAL;
		}
		p_chn_info->ref_cnt--;
		spin_unlock_irqrestore(&vc_spinlock, flags);
		if (!p_chn_info->ref_cnt) {
			if (p_chn_info->is_channel_exist) {
				drv_venc_stop_recvframe(p_chn_info->channel_index);
				drv_venc_destroy_chn(p_chn_info->channel_index);
				p_chn_info->is_channel_exist = false;
			}
			spin_lock_irqsave(&vc_spinlock, flags);
			if (p_chn_info->is_jpeg) {
				g_jpeg_enc_chn_bit_map[p_chn_info->channel_index] = 0;
				p_chn_info->is_jpeg = false;
			} else {
				g_venc_chn_bit_map &= ~(1<<p_chn_info->channel_index);
			}
			spin_unlock_irqrestore(&vc_spinlock, flags);
			filp->private_data = NULL;
		}
	}

	return 0;
}

#ifdef ENABLE_DEC
static int _vc_drv_vdec_release(struct inode *inode, struct file *filp)
{
	struct drv_vc_chn_info *p_chn_info = (struct drv_vc_chn_info *)filp->private_data;
	unsigned long   flags;

	if (p_chn_info && p_chn_info->channel_index >= 0) {
		spin_lock_irqsave(&vc_spinlock, flags);
		p_chn_info->ref_cnt--;
		spin_unlock_irqrestore(&vc_spinlock, flags);
		if (!p_chn_info->ref_cnt) {
			if (p_chn_info->is_channel_exist) {
				drv_vdec_destroy_chn(p_chn_info->channel_index);
				p_chn_info->is_channel_exist = false;
			}

			spin_lock_irqsave(&vc_spinlock, flags);
			if (p_chn_info->is_jpeg) {
				jpeg_dec_chn_bit_map[p_chn_info->channel_index] = 0;
				p_chn_info->is_jpeg = false;
			} else {
				vdec_chn_bit_map &= ~((uint64_t)1<<p_chn_info->channel_index);
			}
			spin_unlock_irqrestore(&vc_spinlock, flags);
			filp->private_data = NULL;
		}
	}

	return 0;
}
#endif

int venc_drv_cb(void *dev, cb_modules_id caller, u32 cmd, void *arg)
{
	int ret = 0;

	switch (cmd) {
	case VENC_CB_SET_SBM_INFO:
	{
		struct venc_sbm_info *pst_sbm = (struct venc_sbm_info *)arg;

		ret = drv_venc_set_sbm_info(pst_sbm->venc_chn, &pst_sbm->st_sbm_cfg, 20000);
		break;
	}

	case VENC_CB_SKIP_FRM:
	{
		struct venc_skip_frm_info *pst_skip_info = (struct venc_skip_frm_info *)arg;

		ret = drv_venc_cb_skip_frame(pst_skip_info->venc_chn, 100);
		break;
	}

	case VENC_CB_SNAP_JPG_FRM:
	{
		struct venc_snap_frm_info *pst_sanp_info = (struct venc_snap_frm_info *)arg;

		ret = drv_venc_cb_snap_jpg_frame(pst_sanp_info->venc_chn,
										pst_sanp_info->frm_cnt);
		break;
	}

	case VENC_CB_SWITCH_CHN:
	{
		struct venc_switch_chn *pst_swith_chn = (struct venc_switch_chn *)arg;
		ret = drv_venc_cb_switch_chn(pst_swith_chn->venc_chn,
				pst_swith_chn->snr_num,
				pst_swith_chn->frm_num);
		break;
	}

	case VENC_CB_GET_VPSS_SBM_POS:
	{
		struct venc_vpss_sbm_pos *pst_sbm_pos = (struct venc_vpss_sbm_pos *)arg;

		ret = drv_venc_cb_vpss_sbm_pos(pst_sbm_pos->y_pos, pst_sbm_pos->uv_pos);
		break;
	}

	case VENC_CB_PIPELINE_STOP:
	{
		struct venc_pipeline_stop_info *info = arg;

		ret = drv_venc_pipeline_stop(info->vpss_grp, info->vpss_chn,
			!!info->stop_vpss);
		break;
	}

	case VENC_CB_OVERFLOW_CHECK:
	{
		struct venc_reg_info *vc_info = (struct venc_reg_info *)arg;

		unsigned int reg_00 = vc_lite_mmu_read_reg(REG_SBM, 0x00);
		unsigned int reg_08 = vc_lite_mmu_read_reg(REG_SBM, 0x08);
		unsigned int reg_88 = vc_lite_mmu_read_reg(REG_SBM, 0x88);
		unsigned int reg_90 = vc_lite_mmu_read_reg(REG_SBM, 0x90);
		unsigned int reg_94 = vc_lite_mmu_read_reg(REG_SBM, 0x94);

		vc_info->enable = 1;
		vc_info->reg_00 = reg_00;
		vc_info->reg_08 = reg_08;
		vc_info->reg_88 = reg_88;
		vc_info->reg_90 = reg_90;
		vc_info->reg_94 = reg_94;

		pr_err("vc check reg_00=0x%x, reg_08=0x%x, reg_88=0x%x, reg_90=0x%x, reg_94=0x%x\n",
			reg_00, reg_08, reg_88, reg_90, reg_94);

		ret = 0;
		break;
	}
	default:
		break;
	}

	return ret;
}

static int venc_drv_register_cb(struct vc_drv_device *dev)
{
	struct base_m_cb_info reg_cb;

	reg_cb.module_id	= E_MODULE_VCODEC;
	reg_cb.dev		= (void *)dev;
	reg_cb.cb		= venc_drv_cb;

	return base_reg_module_cb(&reg_cb);
}

static int _vc_drv_register_cdev(struct vc_drv_device *vdev)
{
	int err = 0;
	int i = 0;
	struct device *dev_ret;

	if (g_max_venc_chn_num > VENC_MAX_CHN_NUM) {
		pr_warn("clamp max venc channels from %u to %u\n",
			g_max_venc_chn_num, VENC_MAX_CHN_NUM);
		g_max_venc_chn_num = VENC_MAX_CHN_NUM;
	}

	pr_info("VC_DRV_TRACE: _vc_drv_register_cdev enter\n");
	vdev->vc_class = class_create(THIS_MODULE, DRV_VC_DRV_CLASS_NAME);
	if (IS_ERR(vdev->vc_class)) {
		pr_err("create class failed\n");
		return PTR_ERR(vdev->vc_class);
	}
	pr_info("VC_DRV_TRACE: class_create ok, name=%s\n", DRV_VC_DRV_CLASS_NAME);

	/* get the major number of the character device */
	if ((alloc_chrdev_region(&vdev->venc_cdev_id, 0, 1,
				 VC_DRV_ENCODER_DEV_NAME)) < 0) {
		err = -EBUSY;
		pr_err("could not allocate major number\n");
		return err;
	}
	vdev->s_venc_major = MAJOR(vdev->venc_cdev_id);
	pr_info("VC_DRV_TRACE: alloc_chrdev_region ok, major=%d\n", vdev->s_venc_major);
	vdev->p_venc_cdev = vzalloc(sizeof(struct cdev));

	{
		dev_t subDevice;

		subDevice = MKDEV(vdev->s_venc_major, 0);

		/* initialize the device structure and register the device with the kernel */
		cdev_init(vdev->p_venc_cdev, &_vc_drv_venc_fops);
		vdev->p_venc_cdev->owner = THIS_MODULE;

		if ((cdev_add(vdev->p_venc_cdev, subDevice, 1)) < 0) {
			err = -EBUSY;
			pr_err("could not allocate chrdev\n");
			return err;
		}
		pr_info("VC_DRV_TRACE: cdev_add ok\n");

		dev_ret = device_create(vdev->vc_class, NULL, subDevice, NULL, "%s",
				  VC_DRV_ENCODER_DEV_NAME);
		if (IS_ERR(dev_ret)) {
			pr_err("VC_DRV_TRACE: device_create FAILED ret=%ld\n", PTR_ERR(dev_ret));
		} else {
			pr_info("VC_DRV_TRACE: device_create ok, name=%s\n", VC_DRV_ENCODER_DEV_NAME);
		}
		for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
			sema_init(&g_venc_sem_arry[i], 1);
		}
		memset(venc_chn_info, 0, sizeof(venc_chn_info));
		for (i = 0; i < VENC_MAX_CHN_NUM; i++)
			venc_chn_info[i].channel_index = -1;
	}
#ifdef ENABLE_DEC
	/* get the major number of the character device */
	if ((alloc_chrdev_region(&vdev->vdec_cdev_id, 0, 1,
				 VC_DRV_DECODER_DEV_NAME)) < 0) {
		err = -EBUSY;
		pr_err("could not allocate major number\n");
		return err;
	}
	vdev->s_vdec_major = MAJOR(vdev->vdec_cdev_id);
	vdev->p_vdec_cdev = vzalloc(sizeof(struct cdev));

	{
		dev_t subDevice;

		subDevice = MKDEV(vdev->s_vdec_major, 0);

		/* initialize the device structure and register the device with the kernel */
		cdev_init(vdev->p_vdec_cdev, &_vc_drv_vdec_fops);
		vdev->p_vdec_cdev->owner = THIS_MODULE;

		if ((cdev_add(vdev->p_vdec_cdev, subDevice, 1)) < 0) {
			err = -EBUSY;
			pr_err("could not allocate chrdev\n");
			return err;
		}

		device_create(vdev->vc_class, NULL, subDevice, NULL, "%s",
				  VC_DRV_DECODER_DEV_NAME);
		for (i = 0; i < VDEC_MAX_CHN_NUM; i++) {
			osal_wait_init(&g_vdec_wait_queue[i]);
			sema_init(&vdecSemArry[i], 1);
		}
		memset(vdec_chn_info, 0, sizeof(vdec_chn_info));
	}
#endif

	return err;
}

static int vc_drv_plat_probe(osal_platform_device *osal_pdev)
{
	int ret = 0;
	struct vc_drv_device *vdev;
	struct platform_device *pdev = osal_pdev ? osal_pdev->dev : NULL;
	struct device *dev;

	if (!pdev)
		return -EINVAL;
	dev = &pdev->dev;

	pr_info("VC_DRV_TRACE: vc_drv_plat_probe enter\n");
	vdev = devm_kzalloc(dev, sizeof(*vdev), GFP_KERNEL);
	if (!vdev)
		return -ENOMEM;

	vdev->dev = dev;
	osal_platform_set_drvdata(osal_pdev, vdev);
	vdev->keep_vpu_clocks_on = of_property_read_bool(dev->of_node,
							"cvitek,keep-vpu-clocks-on");
	ret = _vc_drv_register_cdev(vdev);
	if (ret < 0) {
		pr_err("_vc_drv_register_cdev fail\n");
		osal_platform_set_drvdata(osal_pdev, NULL);
		goto fail;
	}
	pr_info("VC_DRV_TRACE: _vc_drv_register_cdev ok, proceeding\n");

	vdev->vpu_axi_clk = osal_platform_get_clk_byname(osal_pdev,
								"clk_axi_video_codec");
	if (!vdev->vpu_axi_clk)
		pr_info("can't get vpu axi clk\n");

	if (vdev->vpu_axi_clk) {
		ret = clk_prepare((struct clk *)vdev->vpu_axi_clk->clk);
		if (ret) {
			pr_err("failed to prepare AXI_VIDEO_CODEC clock: %d\n", ret);
			goto fail_clocks;
		}
		vdev->vpu_axi_clk_prepared = true;
	}

	vdev->vpu_combo_apb_clk = osal_platform_get_clk_byname(osal_pdev,
									"clk_apb_h264c");
	if (!vdev->vpu_combo_apb_clk)
		pr_info("can't get vpu combo apb clk\n");

	if (vdev->vpu_combo_apb_clk) {
		ret = clk_prepare((struct clk *)vdev->vpu_combo_apb_clk->clk);
		if (ret) {
			pr_err("failed to prepare CFG_REG_VC clock: %d\n", ret);
			goto fail_clocks;
		}
		vdev->vpu_combo_apb_clk_prepared = true;
	}

	if (vdev->keep_vpu_clocks_on) {
		if (!vdev->vpu_axi_clk || !vdev->vpu_combo_apb_clk) {
			pr_err("Palladium requires AXI_VIDEO_CODEC and CFG_REG_VC clocks\n");
			ret = -ENODEV;
			goto fail_clocks;
		}

		ret = vc_drv_pin_prepared_clk(dev, vdev->vpu_axi_clk,
					      "clk_axi_video_codec",
					      &vdev->vpu_axi_clk_pinned);
		if (ret)
			goto fail_clocks;
		ret = vc_drv_pin_prepared_clk(dev,
					      vdev->vpu_combo_apb_clk,
					      "clk_apb_h264c(CFG_REG_VC)",
					      &vdev->vpu_combo_apb_clk_pinned);
		if (ret)
			goto fail_clocks;
	}

	ret = vpu_dev_register(osal_pdev);
	if (ret) {
		pr_err("vpu_dev_register fail\n");
		goto fail_clocks;
	}

	ret = drv_venc_init();
	ret = vdec_drv_init();
	venc_proc_init(dev);
	h264e_proc_init(dev);
	jpege_proc_init(dev);
	rc_proc_init(dev);
#ifdef ENABLE_DEC
	vdec_proc_init(dev);
#endif
	codecinst_proc_init(dev);
	venc_drv_register_cb(vdev);
	return ret;
fail_clocks:
	vc_drv_release_clocks(osal_pdev, vdev);
fail:
	osal_platform_set_drvdata(osal_pdev, NULL);
	return ret;
}

static int vc_drv_plat_remove(osal_platform_device *osal_pdev)
{
	int ret = 0;
	struct vc_drv_device *vdev;

	if (!osal_pdev || !osal_pdev->dev) {
		pr_err("invalid param\n");
		return -EINVAL;
	}
	vdev = osal_platform_get_drvdata(osal_pdev);
	if (!vdev) {
		pr_err("Can not get vc_drv drvdata\n");
		return -EINVAL;
	}

	if (vdev->s_venc_major > 0) {
		dev_t subDevice;

		subDevice = MKDEV(vdev->s_venc_major, 0);
		cdev_del(vdev->p_venc_cdev);
		device_destroy(vdev->vc_class, subDevice);
		vfree(vdev->p_venc_cdev);
		unregister_chrdev_region(vdev->s_venc_major, 1);
		vdev->s_venc_major = 0;
	}

#ifdef ENABLE_DEC
	if (vdev->s_vdec_major > 0) {
		dev_t subDevice;

		subDevice = MKDEV(vdev->s_vdec_major, 0);
		cdev_del(vdev->p_vdec_cdev);
		device_destroy(vdev->vc_class, subDevice);
		vfree(vdev->p_vdec_cdev);
		unregister_chrdev_region(vdev->s_vdec_major, 1);
		vdev->s_vdec_major = 0;

	}
#endif
	class_destroy(vdev->vc_class);
	//jpeg_platform_exit();
	//vpu_drv_platform_exit();
	drv_venc_deinit();
#ifdef ENABLE_CODA988_ENC
	coda9_enc_dev_deinit();
#endif
	//vdec_drv_deinit();
	vpu_dev_unregister();

	vc_drv_release_clocks(osal_pdev, vdev);

	osal_platform_set_drvdata(osal_pdev, NULL);

	venc_proc_deinit();
	h264e_proc_deinit();
	jpege_proc_deinit();
	rc_proc_deinit();
	#ifdef ENABLE_DEC
	vdec_proc_deinit();
	#endif
	codecinst_proc_deinit();

	return ret;
}

static int _vc_drv_suspend(void *private_data)
{
	(void)private_data;
	drv_venc_set_chn_suspend();
	vpu_manager_suspend();
	return 0;
}
static int _vc_drv_resume(void *private_data)
{
	(void)private_data;
	drv_venc_set_chn_resume();
	return 0;
}

static osal_pmops vc_drv_pmops = {
	.pm_suspend = _vc_drv_suspend,
	.pm_resume = _vc_drv_resume,
};

static osal_platform_driver vc_plat_driver = {
	.name = VC_DRIVER_NAME,
	.probe = vc_drv_plat_probe,
	.remove = vc_drv_plat_remove,
	.pmops = &vc_drv_pmops,
	.of_match_table = "cvitek,vc_drv",
};

MODULE_AUTHOR("vc sdk driver.");
MODULE_DESCRIPTION("vc sdk driver");
MODULE_LICENSE("GPL");

osal_module_platform_driver(vc_plat_driver);
