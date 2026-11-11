$(CHIP_ARCH_L)_sys-objs += driver/sys.o \
				driver/sys_ctrl.o

ccflags-y += -I$(PWD)/driver/
