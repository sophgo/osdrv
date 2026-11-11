ccflags-y += -I$(PWD)/driver/
ccflags-y += -I$(PWD)/driver/proc/

$(CHIP_ARCH_L)_vi-objs += driver/vi_ioctl.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_sdk_layer.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_perf_chk.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_isp_buf_ctrl.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_raw_dump.o
$(CHIP_ARCH_L)_vi-objs += driver/vi.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_ext.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_core.o
$(CHIP_ARCH_L)_vi-objs += driver/vi_misc.o
$(CHIP_ARCH_L)_vi-objs += driver/proc/vi_proc.o
$(CHIP_ARCH_L)_vi-objs += driver/proc/vi_dbg_proc.o
