include $(PWD)/../Makefile.interdrv.param
include $(PWD)/driver/driver.mk
include $(PWD)/platform/linux/platform.mk

ccflags-y +=-Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare

ccflags-y += $(INTRERDRV_FLAGS) -DENABLE_DEC

# Coda988 H264/H265 encoder support
# Enable via: make ENABLE_CODA988_ENC=1 (command line)
# Or via: CONFIG_VC_DRV_CODA988_ENC=y (Kconfig)
ifdef CONFIG_VC_DRV_CODA988_ENC
ENABLE_CODA988_ENC := 1
endif
ifdef ENABLE_CODA988_ENC
ccflags-y += -DENABLE_CODA988_ENC
endif


KBUILD_EXTRA_SYMBOLS += $(PWD)/../base/Module.symvers
KBUILD_EXTRA_SYMBOLS += $(PWD)/../osal/Module.symvers
KBUILD_EXTRA_SYMBOLS += $(PWD)/../sys/Module.symvers

obj-m += $(CHIP_ARCH_L)_vc_drv.o


all:
	$(MAKE)	ARCH=$(ARCH) -C $(KERNEL_DIR) M=$(PWD) modules

clean:
	@rm -f  *.o *~ core .depend .*.cmd *.ko *.mod *.mod.c
	@rm -rf .tmp_versions Module.symvers
	@find . -name \*.o* -type f -delete
