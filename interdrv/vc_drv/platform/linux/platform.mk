
PLATFORM_SOURCES = platform/linux/vc_drv_proc.c \
			platform/linux/vc_drv.c \
			platform/linux/vpu_dev.c

ccflags-y += -I$(PWD)/platform/linux/

PLATFORM_OBJS=$(patsubst %.c,%.o,$(PLATFORM_SOURCES))

$(CHIP_ARCH_L)_vc_drv-objs += $(PLATFORM_OBJS)