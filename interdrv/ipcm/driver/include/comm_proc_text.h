/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 *
 * File Name: include/comm_proc_text.h
 * Description:
 *   Small-core proc text shared between cores. The big core sends
 *   MSG_CMD_SYS_GET_PROC_TEXT over the DUAL_OS cvi_msg channel
 *   (CVI_IPCMSG_MEDIA_PORT) with a proc_text_req_s and receives a
 *   proc_text_resp_s holding one chunk of the text the small-core
 *   `proc_xxx` command prints. The big core repeats the request with an
 *   increasing offset until the whole text has been fetched.
 */

#ifndef __COMM_PROC_TEXT_H__
#define __COMM_PROC_TEXT_H__

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/*
 * Wire ids of the request. cvi_msg_sys.c (small core) asserts at build time
 * that they match CVI_ID_SYS and MSG_CMD_SYS_GET_PROC_TEXT.
 */
#define PROC_TEXT_MSG_MOD_SYS  (2U << 24)   /* MODFD(CVI_ID_SYS, 0, 0) */
#define PROC_TEXT_MSG_CMD      18           /* MSG_CMD_SYS_GET_PROC_TEXT */

#define PROC_TEXT_NAME_MAX   16     /* small-core CLI command name, e.g. "proc_vpss" */
#define PROC_TEXT_CHUNK_MAX  3072   /* one ipcmsg is limited to 4096 bytes */
#define PROC_TEXT_BUF_MAX    (64 * 1024) /* small-core capture buffer, longer text is cut */

typedef struct _proc_text_req_s {
	char            name[PROC_TEXT_NAME_MAX];
	unsigned int    offset;         /* start offset in the captured text */
} proc_text_req_s;

typedef struct _proc_text_resp_s {
	unsigned int    total;          /* total length of the captured text */
	unsigned int    offset;         /* offset of this chunk */
	unsigned int    len;            /* valid bytes in data */
	unsigned int    truncated;      /* text was cut at PROC_TEXT_BUF_MAX */
	char            data[PROC_TEXT_CHUNK_MAX];
} proc_text_resp_s;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* __COMM_PROC_TEXT_H__ */
