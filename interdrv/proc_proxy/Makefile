include $(PWD)/../Makefile.interdrv.param

obj-m := cvi_proc_proxy.o

ccflags-y += -I$(PWD)/../ipcm/driver/include

# ipcmsg_kern_* are exported by cvi_ipcm.ko
KBUILD_EXTRA_SYMBOLS += $(PWD)/../ipcm/ipcm_out/Module.symvers

all:
ifeq ($(KERNEL_DIR),)
	$(error Please set KERNEL_DIR global variable!!)
endif
	$(MAKE) ARCH=$(ARCH) -C $(KERNEL_DIR) M=$(PWD) modules

clean:
	@rm -f *.o .*.cmd modules.order Module.symvers *.ko *.mod *.mod.c
	@rm -rf .tmp_versions
	@find . -name \*.o* -type f -delete
