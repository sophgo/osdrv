$(CHIP_ARCH_L)_base-objs += driver/base.o \
					driver/base_common.o \
					driver/bind.o \
					driver/callback.o \
					driver/vb.o \
					driver/vbq.o \
					driver/sys_proc.o \
					driver/vb_proc.o \
					driver/base_ctrl.o

ccflags-y += -I$(PWD)/driver/
ccflags-y += -I$(PWD)/../include/common/kapi