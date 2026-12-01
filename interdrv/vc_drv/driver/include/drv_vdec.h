/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
 *
 * File Name: include/drv_vdec.h
 * Description:
 *   Common video decode definitions.
 */

#ifndef __DRV_VDEC_H__
#define __DRV_VDEC_H__


#include "osal_types.h"
#include "base_ctx.h"
#include "common.h"
#include "comm_video.h"
//#include "comm_vb.h"
#include "comm_vdec.h"
#include "vb.h"

#define MAX_DIR_STR_SIZE (255)

typedef struct _proc_debug_config_t {
	uint32_t u32_dbg_mask;
	uint32_t u32_start_frm_idx;
	uint32_t u32_end_frm_idx;
	char c_dump_path[MAX_DIR_STR_SIZE];
	uint32_t u32_no_data_timeout;
} proc_debug_config_t;

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

int drv_vdec_create_chn(vdec_chn vd_chn, const vdec_chn_attr_s *pst_attr);
int drv_vdec_destroy_chn(vdec_chn vd_chn);

int drv_vdec_get_chn_attr(vdec_chn vd_chn, vdec_chn_attr_s *pst_attr);
int drv_vdec_set_chn_attr(vdec_chn vd_chn, const vdec_chn_attr_s *pst_attr);

int drv_vdec_start_recv_stream(vdec_chn vd_chn);
int drv_vdec_stop_recv_stream(vdec_chn vd_chn);

int drv_vdec_query_status(vdec_chn vd_chn, vdec_chn_status_s *pst_status);

int drv_vdec_get_fd(vdec_chn vd_chn);
int drv_vdec_close_fd(vdec_chn vd_chn);

int drv_vdec_reset_chn(vdec_chn vd_chn);

int drv_vdec_set_chn_param(vdec_chn vd_chn, const vdec_chn_param_s *pst_param);
int drv_vdec_get_chn_param(vdec_chn vd_chn, vdec_chn_param_s *pst_param);

int drv_vdec_set_protocol_param(vdec_chn vd_chn,
				  const vdec_prtcl_param_s *pst_param);
int drv_vdec_get_protocol_param(vdec_chn vd_chn, vdec_prtcl_param_s *pst_param);

/* s32_milli_sec: -1 is block,0 is no block,other positive number is timeout */
int drv_vdec_send_stream(vdec_chn vd_chn, const vdec_stream_s *pst_stream,
				int s32_milli_sec);

int drv_vdec_get_frame(vdec_chn vd_chn, video_frame_info_s *pst_frm_info,
			  int s32_milli_sec);
int drv_vdec_release_frame(vdec_chn vd_chn,
				  const video_frame_info_s *pst_frm_info);

int drv_vdec_get_userdata(vdec_chn vd_chn, vdec_userdata_s *pst_user_data,
				 int s32_milli_sec);
int drv_vdec_release_userdata(vdec_chn vd_chn,
				 const vdec_userdata_s *pst_user_data);

int drv_vdec_set_user_pic(vdec_chn vd_chn,
				const video_frame_info_s *pst_usr_pic);
int drv_vdec_enable_user_pic(vdec_chn vd_chn, unsigned char b_instant);
int drv_vdec_disable_user_pic(vdec_chn vd_chn);

int drv_vdec_set_display_mode(vdec_chn vd_chn,
				video_display_mode_e en_display_mode);
int drv_vdec_get_display_mode(vdec_chn vd_chn,
				video_display_mode_e *p_en_display_mode);

int drv_vdec_set_rotation(vdec_chn vd_chn, rotation_e en_rotation);
int drv_vdec_get_rotation(vdec_chn vd_chn, rotation_e *pen_rotation);

int drv_vdec_attach_vbpool(vdec_chn vd_chn, const vdec_chn_pool_s *pst_pool);
int drv_vdec_detach_vbpool(vdec_chn vd_chn);

int drv_vdec_set_userdata_attr(vdec_chn vd_chn,
				 const vdec_user_data_attr_s *pst_user_dataAttr);
int drv_vdec_get_userdata_attr(vdec_chn vd_chn,
				 vdec_user_data_attr_s *pst_user_dataAttr);

int drv_vdec_set_mod_param(const vdec_mod_param_s *pst_mod_param);
int drv_vdec_get_mod_param(vdec_mod_param_s *pst_mod_param);
int drv_vdec_frame_buffer_add_user(vdec_chn vd_chn, video_frame_info_s *pst_frm_info);

int drv_vdec_check_chn_is_working(vdec_chn vd_chn);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef  __DRV_VDEC_H__ */
