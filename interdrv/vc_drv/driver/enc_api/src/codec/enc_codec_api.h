/* SPDX-License-Identifier: GPL-2.0+ */
/*
 *Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */


#ifndef __ENC_CODEC_API_H__
#define __ENC_CODEC_API_H__

#include "hal_enc_task.h"
#include "vc_enc_cmd.h"
#include "vc_err.h"
#include "vc_packet.h"
/*
 * the reset wait for extension
 */
struct enc_codec_cfg_s {
	// input
	enum CODEC_TYPE coding;
	struct vc_enc_set_cfg_s *cfg;
};

struct enc_codec_api_s {
	char *name;
	enum CODEC_TYPE coding;
	unsigned int ctx_size;
	unsigned int flag;

	enum vc_ret_e (*init)(void *ctx, struct enc_codec_cfg_s *ctrl_cfg);
	enum vc_ret_e (*deinit)(void *ctx);

	enum vc_ret_e (*proc_cfg)(void *ctx, enum enc_cmd_e cmd, void *param);

	enum vc_ret_e (*code_hdr)(void *ctx, struct vc_packet_s *pkt);

	enum vc_ret_e (*start_one_frame)(void *ctx, struct hal_enc_task_s *task);
	enum vc_ret_e (*sw_enc_pskip)(void *ctx, struct hal_enc_task_s *task);

	enum vc_ret_e (*add_prefix)(void *ctx, struct vc_packet_s *pkt, int *length, unsigned char uuid[16],
			      const void *data, int size);

	void (*proc_debug)(void *seq_file, void *ctx, int chl_id);

	enum vc_ret_e (*reenc_slice_hdr)(void *ctx, struct hal_enc_task_s *task);
};

struct enc_codec_ctx_s;

#ifdef __cplusplus
extern "C" {
#endif

enum vc_ret_e enc_codec_init(struct enc_codec_ctx_s **ctx, struct enc_codec_cfg_s *cfg);
enum vc_ret_e enc_codec_deinit(struct enc_codec_ctx_s *ctx);

enum vc_ret_e enc_codec_proc_cfg(struct enc_codec_ctx_s *ctx, enum enc_cmd_e cmd, void *para);
enum vc_ret_e enc_codec_gen_hdr(struct enc_codec_ctx_s *ctx, struct vc_packet_s *pkt);

enum vc_ret_e enc_codec_oneframe(struct enc_codec_ctx_s *ctx, struct hal_enc_task_s *task);
enum vc_ret_e enc_codec_sw_enc_pskip(struct enc_codec_ctx_s *ctx, struct hal_enc_task_s *task);

enum vc_ret_e enc_codec_add_prefix(struct enc_codec_ctx_s *ctx, struct vc_packet_s *pkt,
			    int *length, unsigned char uuid[16],
			    const void *data, int size);
enum vc_ret_e enc_codec_reenc_slice_hdr(struct enc_codec_ctx_s *impl, struct hal_enc_task_s *task);

#ifdef __cplusplus
}
#endif


#endif /*__ENC_IMPL_API_H__*/
