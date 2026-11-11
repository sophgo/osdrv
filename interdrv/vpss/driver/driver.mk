ccflags-y += -I$(PWD)/driver/

$(CHIP_ARCH_L)_vpss-objs += driver/vpss_driver.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_core.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_core_ops.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_init.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_ioctl.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_sdk_layer.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_task.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_device.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_device_ops.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_proc.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_rgn_ctrl.o
$(CHIP_ARCH_L)_vpss-objs += driver/vpss_reg.o
