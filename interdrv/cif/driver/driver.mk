ccflags-y += -I$(PWD)/driver/

$(CHIP_ARCH_L)_mipi_rx-objs += driver/cif_comm.o
$(CHIP_ARCH_L)_mipi_rx-objs += driver/cif.o
$(CHIP_ARCH_L)_mipi_rx-objs += driver/cif_ioctl.o
$(CHIP_ARCH_L)_mipi_rx-objs += driver/driver_cif.o
