ccflags-y += -I$(PWD)/driver/

$(CHIP_ARCH_L)_rgn-objs += driver/rgn_main.o
$(CHIP_ARCH_L)_rgn-objs += driver/rgn.o
$(CHIP_ARCH_L)_rgn-objs += driver/rgn_proc.o
