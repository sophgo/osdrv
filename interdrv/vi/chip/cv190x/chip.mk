ccflags-y += -I$(PWD)/chip/$(CHIP_ARCH_L)/inc/

CVI_VI_DEBUG ?= $(CONFIG_CVI_VI_DEBUG)

ifneq ($(filter 1 y m,$(CVI_VI_DEBUG)),)
ccflags-y += -DCONFIG_CVI_VI_DEBUG
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_debug.o
endif

$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_params.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_drv.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_dma_setup.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_subsys_ctrl.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_fe_ip_ctrl.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_raw_ip_ctrl.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_rgb_ip_ctrl.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_yuv_ip_ctrl.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_tun_ip_ctrl.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_tile_calc.o
$(CHIP_ARCH_L)_vi-objs += chip/$(CHIP_ARCH_L)/vi_tile_ctrl.o
