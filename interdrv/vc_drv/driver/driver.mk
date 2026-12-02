DRIVER_PATH = driver
COMMON_PATH = driver/common
BKE_VENC_DRV_PATH = driver/enc_api
VDEC_DRV_PATH = driver/dec_api

VC_DRV_INC := -I$(PWD)/$(DRIVER_PATH)/	\
		-I$(PWD)/$(DRIVER_PATH)/include	\
		-I$(PWD)/$(COMMON_PATH)/	\
		-I$(PWD)/$(COMMON_PATH)/rc_kernel/float_point \
		-I$(PWD)/$(VDEC_DRV_PATH)/ \
		-I$(PWD)/$(DRIVER_PATH)/vpu_manager/ \


BKE_VEPU_INC :=  -I$(PWD)/$(BKE_VENC_DRV_PATH)/src/base/ \
 		-I$(PWD)/$(BKE_VENC_DRV_PATH)/src/codec \
		-I$(PWD)/$(BKE_VENC_DRV_PATH)/src/hal/ \
		-I$(PWD)/$(BKE_VENC_DRV_PATH)/src/include/ \
		-I$(PWD)/$(BKE_VENC_DRV_PATH)/src/rc/ \
		-I$(PWD)/$(BKE_VENC_DRV_PATH)/src/ \
		-I$(PWD)/$(BKE_VENC_DRV_PATH)/include

VC_DRV_SOURCE = $(COMMON_PATH)/rc_kernel/rc_kernel.c \
			$(COMMON_PATH)/rc_kernel/float_point/float_point.c \
			$(COMMON_PATH)/rc_kernel/float_point/soft_float.c \
			$(COMMON_PATH)/datastructure.c \
			$(COMMON_PATH)/vc_proc_comm.c \
			$(DRIVER_PATH)/enc_ctx.c \
			$(DRIVER_PATH)/venc.c \
			$(DRIVER_PATH)/vdec.c \
			$(DRIVER_PATH)/vpu_manager/vpu_manager.c \
			$(DRIVER_PATH)/vpu_manager/vpu_common.c \
			$(DRIVER_PATH)/vpu_manager/vepu.c \
			$(DRIVER_PATH)/vpu_manager/jpu.c

# These are infrastructure implementations shared by VDEC, JPU and SBM.  They
# are intentionally separate from BKE_VENC_SOURCES so a Coda-only image does
# not lose buffer, device or SBM support.
BKE_SHARED_SOURCES = $(BKE_VENC_DRV_PATH)/src/base/vc_buffer.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_mem.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_device.c \
			$(BKE_VENC_DRV_PATH)/src/hal/hal_lite_mmu.c

VDEC_SOURCES = $(VDEC_DRV_PATH)/hal_jpegd_reg.c \
			$(VDEC_DRV_PATH)/dec.c \
			$(VDEC_DRV_PATH)/dec_impl.c \
			$(VDEC_DRV_PATH)/jpeg_dec_api.c \
			$(VDEC_DRV_PATH)/dec_hal_api.c


VC_DRV_DEFINES = -DUSE_KERNEL_MODE -DBIND_MODE -DUSE_VB_POOL -DJPU_ENABLE -DENABLE_DEC

# Coda988 encoder support
VC_DRV_DEFINES += -DENABLE_CODA988_ENC
VC_DRV_DEFINES += -DCVI_H26X_USE_ION_FW_BUFFER -DCVI_H26X_USE_ION_MEM
VC_DRV_DEFINES += -DUSE_VMALLOC_FOR_INSTANCE_POOL_MEMORY
# The Xuantie bare-metal toolchain used by this tree does not predefine
# __linux, but the imported Coda9 VDI sources gate their kernel implementation
# on it. Keep the guard enabled so vdi.c/vdi_osal.c do not compile as empty TUs.
VC_DRV_DEFINES += -D__linux

CODA9_PATH = driver/enc_api/src/coda9

CODA9_INC := -I$(PWD)/$(CODA9_PATH)/ \
		-I$(PWD)/$(CODA9_PATH)/cvi/ \
		-I$(PWD)/$(CODA9_PATH)/include/ \
		-I$(PWD)/$(CODA9_PATH)/sample/ \
		-I$(PWD)/$(CODA9_PATH)/sample/helper/ \
		-I$(PWD)/$(CODA9_PATH)/sample/helper/misc/ \
		-I$(PWD)/$(CODA9_PATH)/sample/helper/bitstream/ \
		-I$(PWD)/$(CODA9_PATH)/rcKernel/ \
		-I$(PWD)/$(CODA9_PATH)/rcKernel/cvi_float_point/ \
		-I$(PWD)/$(CODA9_PATH)/vdi/ \
		-I$(PWD)/$(CODA9_PATH)/vdi/linux/ \
		-I$(PWD)/$(CODA9_PATH)/vdi/driver/ \
		-I$(PWD)/$(CODA9_PATH)/vpuapi/ \
		-I$(PWD)/$(CODA9_PATH)/vpuapi/coda9/ \
		-I$(PWD)/$(CODA9_PATH)/vpuapi/coda9/980_roi_rc_lib/ \
		-I$(PWD)/$(CODA9_PATH)/vpuapi/wave/ \
		-I$(PWD)/$(CODA9_PATH)/vpuapi/wave/common/ \
		-I$(PWD)/$(CODA9_PATH)/vpuapi/wave/wave4/ \
			-I$(srctree)/drivers/soc/cvitek/include/common/uapi/

CODA9_SOURCES = $(CODA9_PATH)/coda9_enc_adapter.c \
		$(CODA9_PATH)/coda9_sbm.c \
		$(CODA9_PATH)/coda9_type_map.c \
		$(CODA9_PATH)/coda9_vpu_bridge.c \
		$(CODA9_PATH)/cvi/cvi_enc_internal.c \
		$(CODA9_PATH)/cvi/cvi_enc_rc.c \
		$(CODA9_PATH)/cvi/cvi_vcodec_lib.c \
		$(CODA9_PATH)/rcKernel/cvi_rc_kernel.c \
		$(CODA9_PATH)/rcKernel/cvi_float_point/cvi_float_point.c \
		$(CODA9_PATH)/rcKernel/cvi_float_point/cvi_soft_float.c \
		$(CODA9_PATH)/sample/main_enc_cvitest.c \
		$(CODA9_PATH)/sample/helper/main_helper.c \
		$(CODA9_PATH)/sample/helper/misc/datastructure.c \
		$(CODA9_PATH)/sample/helper/misc/pbu.c \
		$(CODA9_PATH)/sample/helper/misc/platform.c \
		$(CODA9_PATH)/sample/helper/misc/cnm_video_helper.c \
		$(CODA9_PATH)/sample/helper/yuv/yuvfeeder.c \
		$(CODA9_PATH)/sample/helper/yuv/yuvAddrfeeder.c \
		$(CODA9_PATH)/sample/helper/bitstream/bitstreamreader.c \
		$(CODA9_PATH)/vdi/vdi.c \
		$(CODA9_PATH)/vdi/linux/vdi_osal.c \
		$(CODA9_PATH)/vdi/linux/osal_sys_ion_shim.c \
		$(CODA9_PATH)/vdi/mm.c \
		$(CODA9_PATH)/vpuapi/vpuapi.c \
		$(CODA9_PATH)/vpuapi/vpuapifunc.c \
		$(CODA9_PATH)/vpuapi/product.c \
		$(CODA9_PATH)/vpuapi/wave/common/common.c \
		$(CODA9_PATH)/vpuapi/coda9/coda9.c

CODA9_OBJS = $(patsubst %.c,%.o,$(CODA9_SOURCES))

# The BKE encoder backend, used here only for JPEG encode.  Video encode
# (H264/H265) goes through the Coda988 adapter instead.
#
# The h264e/h265e BKE video-codec TUs are conditionally compiled: they are
# listed in BKE_VENC_H264X_SOURCES and only built when
# ENABLE_BKE_H264X_ENC=y. When disabled (the default), their dispatch entries
# are guarded out by !ENABLE_BKE_H264X_ENC in enc_codec_api.c / enc.c /
# vc_rc.c / enc_hal_api.c, so no undefined references are produced.
#
# vc_buffer/vc_mem/vc_device/hal_lite_mmu are shared with VDEC/JPU and live in
# BKE_SHARED_SOURCES; dec helpers live in VDEC_SOURCES.
BKE_VENC_SOURCES = $(BKE_VENC_DRV_PATH)/src/enc.c \
			$(BKE_VENC_DRV_PATH)/src/enc_impl.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_bitwrite.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_log.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_packet.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_ring_buf.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_enc_ref_preset.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_enc_ref.c \
			$(BKE_VENC_DRV_PATH)/src/base/vc_enc_ref_vdpb.c \
			$(BKE_VENC_DRV_PATH)/src/codec/enc_codec_api.c \
			$(BKE_VENC_DRV_PATH)/src/codec/jpege_codec.c \
			$(BKE_VENC_DRV_PATH)/src/hal/enc_hal_api.c \
			$(BKE_VENC_DRV_PATH)/src/hal/hal_jpege_reg.c \
			$(BKE_VENC_DRV_PATH)/src/hal/hal_hw_bufs.c \
			$(BKE_VENC_DRV_PATH)/src/hal/hal_vepu_common.c \
			$(BKE_VENC_DRV_PATH)/src/rc/cvi_rc_model.c \
			$(BKE_VENC_DRV_PATH)/src/rc/jpege_rc.c \
			$(BKE_VENC_DRV_PATH)/src/rc/vc_rc.c

# h264e/h265e BKE video-codec TUs.  Only compiled when
# ENABLE_BKE_H264X_ENC=y; disabled by default since video encode uses Coda988.
BKE_VENC_H264X_SOURCES = $(BKE_VENC_DRV_PATH)/src/codec/h2645_dpb.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h264e_codec.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h264e_ps.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h264e_slice.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h264e_dpb.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h265e_codec.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h265e_ps.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h265e_dpb.c \
			$(BKE_VENC_DRV_PATH)/src/codec/h265e_slice.c \
			$(BKE_VENC_DRV_PATH)/src/hal/hal_h264e_reg.c \
			$(BKE_VENC_DRV_PATH)/src/hal/hal_h265e_reg.c \
			$(BKE_VENC_DRV_PATH)/src/rc/h264e_rc.c \
			$(BKE_VENC_DRV_PATH)/src/rc/h265e_rc.c

# Default: BKE h264/h265 video encode off (Coda988 is used). Set =y to also
# build the legacy BKE h264/h265 backend; the dispatch entries in
# enc_codec_api.c / enc.c / vc_rc.c / enc_hal_api.c are guarded by the same
# ENABLE_BKE_H264X_ENC define, which is added below in lock.
ENABLE_BKE_H264X_ENC ?= n

ifeq ($(ENABLE_BKE_H264X_ENC),y)
BKE_VENC_SOURCES += $(BKE_VENC_H264X_SOURCES)
# Keep the C dispatch in sync: enable the h264/h265 codec/rc/hal entries
# guarded by ENABLE_BKE_H264X_ENC in enc_codec_api.c / enc.c / vc_rc.c /
# enc_hal_api.c.
VC_DRV_DEFINES += -DENABLE_BKE_H264X_ENC
endif

ccflags-y += $(VC_DRV_INC) $(VC_DRV_DEFINES) $(BKE_VEPU_INC) $(CODA9_INC)

VC_DRV_OBJS=$(patsubst %.c,%.o,$(VC_DRV_SOURCE))
BKE_VENC_OBJS=$(patsubst %.c,%.o,$(BKE_VENC_SOURCES))
BKE_SHARED_OBJS=$(patsubst %.c,%.o,$(BKE_SHARED_SOURCES))
VDEC_OBJS=$(patsubst %.c,%.o,$(VDEC_SOURCES))

$(CHIP_ARCH_L)_vc_drv-objs += $(VC_DRV_OBJS)
$(CHIP_ARCH_L)_vc_drv-objs += $(BKE_VENC_OBJS)
$(CHIP_ARCH_L)_vc_drv-objs += $(BKE_SHARED_OBJS)
$(CHIP_ARCH_L)_vc_drv-objs += $(VDEC_OBJS)
$(CHIP_ARCH_L)_vc_drv-objs += $(CODA9_OBJS)
