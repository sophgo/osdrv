#include <aos/cli.h>
#undef printk
#include <debug/dbg.h>
#include <string.h>
#include <stdio.h>
#include "base_ctx.h"
#include "comm_venc.h"
#ifdef ENABLE_DEC
#include "comm_vdec.h"
#include "drv_vdec.h"
#include "vdec.h"
#endif
#include "drv_venc.h"
#include "venc.h"
#include "vc_proc_comm.h"

extern unsigned int venc_log_lv;
extern uint32_t g_max_venc_chn_num;
extern uint32_t g_max_vdec_chn_num;
#ifdef ENABLE_DEC
extern vdec_context *vdec_handle;
#endif

static void vcodec_venc_proc_show(int32_t argc, char **argv)
{
	venc_proc_show(NULL, NULL);
}

static void vcodec_h264e_proc_show(int32_t argc, char **argv)
{
	h264e_proc_show(NULL, NULL);
}

static void vcodec_jpege_proc_show(int32_t argc, char **argv)
{
	jpege_proc_show(NULL, NULL);
}

static void vcodec_rc_proc_show(int32_t argc, char **argv)
{
	rc_proc_show(NULL, NULL);
}
#ifdef ENABLE_DEC
static void vcodec_vdec_proc_show(int32_t argc, char **argv)
{
	vdec_proc_show(NULL, NULL);
}
#endif
static void vcodec_codec_proc_show(int32_t argc, char **argv)
{
	codecinst_proc_show(NULL, NULL);
}

static void set_venc_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set venc_log_level, (%d) -> (%d).\n", venc_log_lv, level);
		venc_log_lv = level;
	} else {
		aos_debug_printf("venc_log_level = %d.\n", venc_log_lv);
	}
}
static void set_vdec_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set vdec_log_level, (%d) -> (%d).\n", vdec_log_lv, level);
		vdec_log_lv = level;
	} else {
		aos_debug_printf("vdec_log_level = %d.\n", vdec_log_lv);
	}
}
extern unsigned int vpu_dev_debug;
static void set_vpu_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set vpu_log_level, (%d) -> (%d).\n", vpu_dev_debug, level);
		vpu_dev_debug = level;
	} else {
		aos_debug_printf("vpu_log_level = %d.\n", vpu_dev_debug);
	}
}
extern unsigned int venc_codec_debug;
static void set_venc_codec_log_level(int32_t argc, char **argv)
{
	int level;

	if (argc >= 2) {
		level = atoi(argv[1]);
		aos_debug_printf("Set venc_codec_log_level, (%d) -> (%d).\n", venc_codec_debug, level);
		venc_codec_debug = level;
	} else {
		aos_debug_printf("venc_codec_log_level = %d.\n", venc_codec_debug);
	}
}

ALIOS_CLI_CMD_REGISTER(vcodec_venc_proc_show, proc_venc, venc info);
ALIOS_CLI_CMD_REGISTER(vcodec_h264e_proc_show, proc_h264e, h264 encode info);
ALIOS_CLI_CMD_REGISTER(vcodec_jpege_proc_show, proc_jpege, jpeg encode info);
ALIOS_CLI_CMD_REGISTER(vcodec_rc_proc_show, proc_rc, rc info);
ALIOS_CLI_CMD_REGISTER(vcodec_codec_proc_show, proc_codec, codec info);
ALIOS_CLI_CMD_REGISTER(set_venc_log_level, venc_log_lv, set venc_log_lv);
ALIOS_CLI_CMD_REGISTER(set_vdec_log_level, vdec_log_lv, set vdec_log_lv);
ALIOS_CLI_CMD_REGISTER(set_vpu_log_level, vpu_dev_debug, set vpu_dev_debug);
ALIOS_CLI_CMD_REGISTER(set_venc_codec_log_level, venc_codec_debug, set venc_codec_debug);
#ifdef ENABLE_DEC
ALIOS_CLI_CMD_REGISTER(vcodec_vdec_proc_show, proc_vdec, vdec info);
#endif
