$(CHIP_ARCH_L)_base-objs += platform/linux/base.o \
				platform/linux/ion.o \
				platform/linux/reg.o \
				platform/linux/proc/log_proc.o \
				platform/linux/proc/sys_proc.o \
				platform/linux/proc/vb_proc.o \
				platform/linux/str_remoteproc.o

ccflags-y += -I$(PWD)/platform/linux
ccflags-y += -I$(PWD)/platform/linux/proc
ccflags-y += -I$(PWD)/../../../linux_5.10/drivers/soc/cvitek/rtos_cmdqu
