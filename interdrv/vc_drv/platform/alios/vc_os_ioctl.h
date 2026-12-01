#ifndef __VC_IOCTL_H__
#define __VC_IOCTL_H__
int venc_ioctl(int ve_chn, unsigned int cmd,  void *arg);
int venc_ioctl_set_data_fifo_len(int ve_chn, unsigned int len);
int venc_ioctl_get_data_fifo_len(int ve_chn, unsigned int *p_len);
int venc_ioctl_get_data_fifo_addr(int ve_chn, unsigned long long *p_phy_addr);

int vdec_ioctl_get_data_fifo_addr(int vd_chn, unsigned long long *p_phy_addr);
int vdec_ioctl(int vd_chn, unsigned int cmd,  void *arg);

#endif
