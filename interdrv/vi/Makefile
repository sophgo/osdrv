include $(PWD)/../Makefile.interdrv.param
include $(PWD)/driver/driver.mk
include $(PWD)/chip/$(CHIP_ARCH_L)/chip.mk

ccflags-y += -I$(PWD)/chip/$(CHIP_ARCH_L)/ -I$(PWD)/common/ -I$(PWD)/chip/common/inc/

obj-m += $(CHIP_ARCH_L)_vi.o

ccflags-y +=-Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare
ifeq ($(SUBTYPE), fpga)
ccflags-y += -DCONFIG_FPGA
endif

KBUILD_EXTRA_SYMBOLS += $(PWD)/../osal/Module.symvers
KBUILD_EXTRA_SYMBOLS += $(PWD)/../base/Module.symvers
KBUILD_EXTRA_SYMBOLS += $(PWD)/../sys/Module.symvers

all:
	$(MAKE) ARCH=$(ARCH) -C $(KERNEL_DIR) M=$(PWD) modules

clean:
	@rm -f *.o .*.cmd modules.order Module.symvers *.ko *.mod *.mod.c
	@rm -rf .tmp_versions
	@find . -name \*.o* -type f -delete
