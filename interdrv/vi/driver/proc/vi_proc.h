#ifndef __VI_PROC_H__
#define __VI_PROC_H__

#include "vi_defines.h"

int vi_proc_init(struct vi_dev *vdev, void *shm);
void vi_proc_remove(void);
int vi_create_proc(struct vi_dev *vdev);
void vi_destroy_proc(struct vi_dev *vdev);

#endif
