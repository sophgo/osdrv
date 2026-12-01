
#include "drv_vdec.h"
#include "base_ctx.h"
#include "defines.h"
#include "jpeg_dec_api.h"
#include "comm_vdec.h"
#include "vc_err.h"
#include "osal.h"
#include "vdec.h"
#include "vc_cfg.h"
#include "comm_buffer.h"

uint32_t vdec_log_lv = DRV_VDEC_MASK_ERR;

#ifdef ENABLE_DEC
vdec_dbg_s vdec_dbg;
vdec_context *vdec_handle;
#ifdef USE_VB_POOL
extern int32_t vb_create_pool(struct vb_pool_cfg *config);
extern int32_t vb_get_config(struct vb_cfg *pst_vb_config);
extern vb_blk vb_get_block_with_id(vb_pool pool_id, uint32_t blk_size,
				   mod_id_e mod_id);
extern uint64_t vb_handle2phys_addr(vb_blk blk);
extern vb_blk vb_phys_addr2handle(uint64_t u64_phy_addr);
extern vb_pool vb_handle2pool_id(vb_blk blk);
extern int32_t vb_release_block(vb_blk blk);
extern int32_t vb_destroy_pool(vb_pool pool_id);
// TODO: need to refine:
#endif

// extern osal_wait g_vdec_wait_queue[];


static osal_mutex g_vdec_handle_mutex;

static uint64_t get_current_time(void)
{
	osal_timeval ts;

	osal_gettimeofday(&ts);
	return ts.tv_sec * 1000 + ts.tv_usec / 1000; // in ms
}

#if 0
static void change_vdec_mask(int frame_idx)
{
	vdec_dbg_s *p_dbg = &vdec_dbg;

	p_dbg->curr_mask = p_dbg->dbg_mask;
	if (p_dbg->start_fn >= 0) {
		if (frame_idx >= p_dbg->start_fn && frame_idx <= p_dbg->end_fn)
			p_dbg->curr_mask = p_dbg->dbg_mask;
		else
			p_dbg->curr_mask = DRV_VDEC_MASK_ERR;
	}

	DRV_VDEC_TRACE("curr_mask = 0x%X\n", p_dbg->curr_mask);
}
#endif


int drv_vdec_dual_os_chn_check(venc_chn vd_chn)
{
	(void ) vd_chn;
	// return get_chn_handle(ve_chn) == NULL ? DRV_ERR_VENC_INVALID_CHNID : 0;
	return 0;
}

static int check_vdec_chn_handle(vdec_chn vd_chn)
{
	if (vdec_handle == NULL) {
		DRV_VDEC_ERR("Call VDEC Destroy before Create chn:%d, failed\n", vd_chn);
		return DRV_ERR_VDEC_UNEXIST;
	}

	if (vdec_handle->chn_handle[vd_chn] == NULL) {
		DRV_VDEC_ERR("VDEC Chn #%d haven't created !\n", vd_chn);
		return DRV_ERR_VDEC_INVALID_CHNID;
	}

	return 0;
}

#ifdef H26X_DEC_ENABLE
static void h26x_set_output_format(struct dec_one_pic_cfg_s *pdopc,
					   pixel_format_e en_pixel_format)
{
	if (pdopc == NULL)
		return;

	switch (en_pixel_format) {
	case PIXEL_FORMAT_NV12:
		pdopc->cbcr_interleave = 1;
		pdopc->nv21 = 0;
		break;
	case PIXEL_FORMAT_NV21:
		pdopc->cbcr_interleave = 1;
		pdopc->nv21 = 1;
		break;
	default:
		pdopc->cbcr_interleave = 0;
		pdopc->nv21 = 0;
		break;
	}
}

static int h264_decode(void *p_handle, pixel_format_e en_pixel_format,
				   const vdec_stream_s *pst_stream,
				   int s32_milli_sec)
{
	struct dec_one_pic_cfg_s dopc, *pdopc = &dopc;
	int dec_status = 0;

	pdopc->bs_addr = pst_stream->pu8_addr;
	pdopc->bs_len = pst_stream->u32_len;
	pdopc->b_end_of_stream = pst_stream->b_end_of_stream;
	pdopc->pts = pst_stream->u64_pts;
	pdopc->dts = pst_stream->u64_dts;
	h26x_set_output_format(pdopc, en_pixel_format);

	dec_status = vdec_decode_frame(p_handle, pdopc, s32_milli_sec);

	return dec_status;
}

static int h265_decode(void *p_handle, pixel_format_e en_pixel_format,
				   const vdec_stream_s *pst_stream,
				   int s32_milli_sec)
{
	struct dec_one_pic_cfg_s dopc, *pdopc = &dopc;
	int dec_status = 0;

	pdopc->bs_addr = pst_stream->pu8_addr;
	pdopc->bs_len = pst_stream->u32_len;
	pdopc->b_end_of_stream = pst_stream->b_end_of_stream;
	pdopc->pts = pst_stream->u64_pts;
	pdopc->dts = pst_stream->u64_dts;
	h26x_set_output_format(pdopc, en_pixel_format);

	dec_status = vdec_decode_frame(p_handle, pdopc, s32_milli_sec);

	return dec_status;
}

static void set_video_frame_info(video_frame_info_s *pst_video_frame,
				 struct disp_frame_cfg_s *pdfc)
{
	video_frame_s *pst_vframe = &pst_video_frame->video_frame;

	pst_vframe->pixel_format =
		(pdfc->cbcr_interleave) ?
				  ((pdfc->nv21) ? PIXEL_FORMAT_NV21 : PIXEL_FORMAT_NV12) :
				  PIXEL_FORMAT_YUV_PLANAR_420;

	pst_vframe->viraddr[0] = pdfc->addr[0];
	pst_vframe->viraddr[1] = pdfc->addr[1];
	pst_vframe->viraddr[2] = pdfc->addr[2];

	pst_vframe->phyaddr[0] = pdfc->phy_addr[0];
	pst_vframe->phyaddr[1] = pdfc->phy_addr[1];
	pst_vframe->phyaddr[2] = pdfc->phy_addr[2];

	pst_vframe->width = pdfc->width;
	pst_vframe->height = pdfc->height;

	pst_vframe->stride[0] = pdfc->stride_y;
	pst_vframe->stride[1] = pdfc->stride_c;
	pst_vframe->stride[2] = pdfc->cbcr_interleave ? 0 : pdfc->stride_c;
	pst_vframe->length[0] = pdfc->length[0];
	pst_vframe->length[1] = pdfc->length[1];
	pst_vframe->length[2] = pdfc->length[2];

	if (pdfc->b_compress_frame) {
		pst_vframe->compress_mode = COMPRESS_MODE_FRAME;
		pst_vframe->ext_virt_addr = pdfc->addr[3];
		pst_vframe->ext_phy_addr = pdfc->phy_addr[3];
		pst_vframe->ext_length = pdfc->length[3];
	} else {
		pst_vframe->compress_mode = COMPRESS_MODE_NONE;
		pst_vframe->ext_virt_addr = 0;
		pst_vframe->ext_phy_addr = 0;
		pst_vframe->ext_length = 0;
	}

	pst_vframe->offset_top = 0;
	pst_vframe->offset_bottom = 0;
	pst_vframe->offset_left = 0;
	pst_vframe->offset_right = 0;
	pst_vframe->pts = pdfc->pts;
	pst_vframe->dts = pdfc->dts;
	pst_vframe->private_data = (void *)(uintptr_t)pdfc->index_frame_display;
	pst_vframe->endian = pdfc->endian;
	pst_vframe->interl_aced_frame = pdfc->interlaced_frame;
	pst_vframe->pic_type = pdfc->pic_type;
	pst_vframe->seqenceno = pdfc->seqence_no;
	pst_vframe->time_ref = pdfc->seqence_no;
}
#endif
static int set_video_chnattr_toproc(vdec_chn vd_chn,
					video_frame_info_s *ps_frame_info,
					uint64_t u64_dec_hw_time)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (ps_frame_info == NULL) {
		DRV_VDEC_ERR("ps_frame_info is NULL\n");
		return -2;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	osal_memcpy(&p_chn_handle->st_video_frame_info, ps_frame_info,
		   sizeof(video_frame_info_s));
	p_chn_handle->st_fps.hw_time = u64_dec_hw_time;

	return ret;
}

static int set_vdec_fps_toproc(vdec_chn vd_chn, unsigned char b_send_stream)
{
	int ret = 0;
	uint64_t u64_cur_time = get_current_time();
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if (b_send_stream) {
		if ((u64_cur_time - p_chn_handle->u64_last_send_stream_time_stamp) >
			SEC_TO_MS) {
			p_chn_handle->st_fps.in_fps =
				(unsigned int)((p_chn_handle->u32_send_stream_cnt *
					   SEC_TO_MS) /
					  ((unsigned int)(u64_cur_time -
							 p_chn_handle
								 ->u64_last_send_stream_time_stamp)));
			p_chn_handle->u64_last_send_stream_time_stamp = u64_cur_time;
			p_chn_handle->u32_send_stream_cnt = 0;
		}
	} else {
		if ((u64_cur_time - p_chn_handle->u64_last_get_frame_time_stamp) >
			SEC_TO_MS) {
			p_chn_handle->st_fps.out_fps =
				(unsigned int)((p_chn_handle->u32_get_frame_cnt *
					   SEC_TO_MS) /
					  ((unsigned int)(u64_cur_time -
							 p_chn_handle
								 ->u64_last_get_frame_time_stamp)));
			p_chn_handle->u64_last_get_frame_time_stamp = u64_cur_time;
			p_chn_handle->u32_get_frame_cnt = 0;
		}
	}

	return ret;
}


static inline int check_timeout_and_busy(int ret, int line)
{
	if (ret == 0)
		return ret;

	if ((ret == OSAL_ETIME) || (ret == OSAL_EBUSY)) {
		DRV_VDEC_TRACE("mutex timeout and retry\n");
		return  DRV_ERR_VDEC_BUSY;
	}

	DRV_VDEC_ERR("vdec mutex error[%d], line = %d\n", ret, line);
	return DRV_ERR_VDEC_ERR_VDEC_MUTEX;
}


static int vdec_mutex_unlock(osal_mutex *__mutex)
{
	osal_mutex_unlock(__mutex);
	return 0;
}

static int vdec_mutex_lock(osal_mutex *__restrict __mutex,
				  int s32_milli_sec, int *s32_cost_time)
{
	int ret_cost_time;
	int ret_check;
	uint64_t u64_start_time, u64_end_time;

	u64_start_time = get_current_time();
	if (s32_milli_sec < 0) {
		//block mode
		ret_check = osal_mutex_lock_interruptible(__mutex);
		u64_end_time = get_current_time();
		ret_cost_time = u64_end_time - u64_start_time;
	} else if (s32_milli_sec == 0) {
		//trylock
		if (osal_mutex_trylock(__mutex)) {
			ret_check = 0;
		} else {
			ret_check = OSAL_EBUSY;
		}
		ret_cost_time = 0;
	} else {
		//timelock
		int wait_cnt_ms = 1;

		while (osal_mutex_is_locked(__mutex)) {

			// osal_schedule();
			if (wait_cnt_ms >= s32_milli_sec) {
				break;
			}
			wait_cnt_ms++;
		}
		if (osal_mutex_trylock(__mutex)) {
			ret_check = 0;
		} else {
			ret_check = OSAL_EBUSY;
		}
		u64_end_time = get_current_time();
		ret_cost_time = u64_end_time - u64_start_time;
	}
	//calculate cost lock time

	//check the mutex validity
	if (ret_check != 0) {
		DRV_VDEC_ERR("mutex lock error[%d]\n", ret_check);
	}

	if (s32_cost_time != NULL)
		*s32_cost_time = ret_cost_time;
	return ret_check;
}

static int get_avail_fb(vdec_chn vd_chn, video_frame_info_s *video_frame_array)
{
	vdec_chn_context *p_chn_handle = NULL;
	int ret = check_vdec_chn_handle(vd_chn);
	int avail_fb_idx = -1;
	unsigned int i = 0;

	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return avail_fb_idx;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	for (i = 0; i < p_chn_handle->video_frame_array_num; i++) {
		if (video_frame_array[i].video_frame.frame_flag == 0) {
			avail_fb_idx = i;
			break;
		}
	}

	return avail_fb_idx;
}

static int insert_display_queue(unsigned int w_idx, int fb_idx,
					signed char *display_queue)
{
	if (display_queue[w_idx] != -1)
		return DRV_ERR_VDEC_ILLEGAL_PARAM;
	DRV_VDEC_INFO("insert_display_queue, w_idx %d, fb_idx %d\n", w_idx,
			  fb_idx);
	display_queue[w_idx] = fb_idx;

	return 0;
}

static int allocate_vdec_frame(vdec_chn_context *p_chn_handle, unsigned int idx)
{
	int ret = 0;

	vdec_chn_attr_s *pst_attr = &p_chn_handle->chn_attr;
	vdec_chn_param_s *pst_param = &p_chn_handle->chn_param;

	video_frame_s *pst_vframe = &(p_chn_handle->video_frame_array[idx].video_frame);
	vb_cal_config_s st_vb_cfg;
	pixel_format_e en_pixel_format =
		(pst_attr->en_type == PT_JPEG || pst_attr->en_type == PT_MJPEG) ?
				  pst_param->en_pixel_format :
				  PIXEL_FORMAT_YUV_PLANAR_420;

	DRV_VDEC_API("\n");

	osal_memset(&st_vb_cfg, 0, sizeof(st_vb_cfg));
	vdec_getpicbufferconfig(pst_attr->en_type, pst_attr->u32_pic_width,
				pst_attr->u32_pic_height, en_pixel_format,
				DATA_BITWIDTH_8, COMPRESS_MODE_NONE, &st_vb_cfg);

	pst_vframe->compress_mode = COMPRESS_MODE_NONE;
	pst_vframe->pixel_format = en_pixel_format;
	pst_vframe->video_format = VIDEO_FORMAT_LINEAR;
	pst_vframe->color_gamut = COLOR_GAMUT_BT709;
	pst_vframe->width = pst_attr->u32_pic_width;
	pst_vframe->height = pst_attr->u32_pic_height;
	pst_vframe->stride[0] = st_vb_cfg.main_stride;
	pst_vframe->stride[1] =
		(st_vb_cfg.plane_num > 1) ? st_vb_cfg.c_stride : 0;
	pst_vframe->stride[2] =
		(st_vb_cfg.plane_num > 2) ? st_vb_cfg.c_stride : 0;
	pst_vframe->time_ref = 0;
	pst_vframe->pts = 0;
	pst_vframe->dynamic_range = DYNAMIC_RANGE_SDR8;
	pst_vframe->frame_flag = 0;

	DRV_VDEC_DISP(
		"stride[0] = %d, stride[1] = %d, stride[2] = %d\n",
		pst_vframe->stride[0], pst_vframe->stride[1],
		pst_vframe->stride[2]);

	if (pst_vframe->width % DEFAULT_ALIGN) {
		DRV_VDEC_INFO("u32_width is not algined to %d\n", DEFAULT_ALIGN);
	}

	if (pst_attr->en_type == PT_JPEG || pst_attr->en_type == PT_MJPEG) {
		vb_pool h_pic_vb_pool = VB_INVALID_POOLID;
		vb_blk blk;

		if (vdec_handle->g_st_mod_param.en_vdec_vb_source != VB_SOURCE_USER) {
		#if 0
			blk = vb_get_block_with_id(VB_INVALID_POOLID, st_vb_cfg.vb_size, ID_VENC);
		#else
			return 0;
		#endif
		} else {
			h_pic_vb_pool = p_chn_handle->vb_pool.h_pic_vb_pool;
			blk = vb_get_block_with_id(
				h_pic_vb_pool, st_vb_cfg.vb_size, ID_VENC);
		}

		if (blk == VB_INVALID_HANDLE) {
			DRV_VDEC_ERR("Can't acquire vb block\n");
			return DRV_ERR_VDEC_NOMEM;
		}

		p_chn_handle->vb_blk[idx] = blk;

		DRV_VDEC_INFO("alloc size %d, %d x %d\n", st_vb_cfg.vb_size,
				  pst_attr->u32_pic_width, pst_attr->u32_pic_height);

		p_chn_handle->video_frame_array[idx].pool_id =
			vb_handle2pool_id(blk);

		pst_vframe->length[0] = st_vb_cfg.main_size;
		pst_vframe->phyaddr[0] = vb_handle2phys_addr(blk);

		if (st_vb_cfg.plane_num > 1) {
			pst_vframe->length[1] = st_vb_cfg.main_size;
			pst_vframe->phyaddr[1] = pst_vframe->phyaddr[0] +
						   ALIGN(st_vb_cfg.main_size,
							 st_vb_cfg.addr_align);
		} else {
			pst_vframe->length[1] = 0;
			pst_vframe->phyaddr[1] = 0;
			pst_vframe->viraddr[1] = NULL;
		}

		if (st_vb_cfg.plane_num > 2) {
			pst_vframe->length[2] = st_vb_cfg.main_size;
			pst_vframe->phyaddr[2] = pst_vframe->phyaddr[1] +
						   ALIGN(st_vb_cfg.main_size,
							 st_vb_cfg.addr_align);
		} else {
			pst_vframe->length[2] = 0;
			pst_vframe->phyaddr[2] = 0;
			pst_vframe->viraddr[2] = NULL;
		}

		DRV_VDEC_DISP("phy addr(%llx, %llx, %llx\n",
				  pst_vframe->phyaddr[0],
				  pst_vframe->phyaddr[1],
				  pst_vframe->phyaddr[2]);

		DRV_VDEC_DISP("vir addr(%p, %p, %p\n", pst_vframe->viraddr[0],
				  pst_vframe->viraddr[1],
				  pst_vframe->viraddr[2]);

		p_chn_handle->frm_array[idx].phy_addr = pst_vframe->phyaddr[0];
		p_chn_handle->frm_array[idx].size = st_vb_cfg.vb_size;
		p_chn_handle->frm_array[idx].virt_addr = pst_vframe->viraddr[0];
		p_chn_handle->frm_num++;
	}

	return ret;
}

int vdec_init_handle(void)
{
	int ret = 0;

	if (osal_mutex_lock(&g_vdec_handle_mutex) != 0) {
		DRV_VDEC_ERR("can not lock g_vdec_handle_mutex\n");
		return -1;
	}

	if (vdec_handle == NULL) {
		vdec_handle = osal_vzalloc(sizeof(vdec_context));

		if (vdec_handle == NULL) {
			osal_mutex_unlock(&g_vdec_handle_mutex);
			return DRV_ERR_VDEC_NOMEM;
		}

		osal_memset(vdec_handle, 0x00, sizeof(vdec_context));
		vdec_handle->g_st_mod_param.en_vdec_vb_source =
			VB_SOURCE_COMMON; // Default is VB_SOURCE_COMMON
		vdec_handle->g_st_mod_param.u32_mini_buf_mode = 0;
		vdec_handle->g_st_mod_param.u32_parallel_mode = 0;
		vdec_handle->g_st_mod_param.st_video_mod_param.u32_max_pic_height =
			2160;
		vdec_handle->g_st_mod_param.st_video_mod_param.u32_max_pic_width = 4096;
		vdec_handle->g_st_mod_param.st_video_mod_param.u32_max_slice_num = 200;
		vdec_handle->g_st_mod_param.st_picture_mod_param.u32_max_pic_height =
			8192;
		vdec_handle->g_st_mod_param.st_picture_mod_param.u32_max_pic_width =
			8192;
	}

	osal_mutex_unlock(&g_vdec_handle_mutex);

	return ret;
}


int vdec_drv_init(void)
{
	int ret = 0;

	osal_mutex_init(&g_vdec_handle_mutex);
	ret = vdec_init_handle();
	if (ret != 0) {
		DRV_VDEC_ERR("vdec_context\n");
		ret = DRV_ERR_VDEC_NOMEM;
	}
	return ret;
}

void vdec_drv_deinit(void)
{
	// int i = 0;

	if (vdec_handle)
		osal_vfree(vdec_handle);
	vdec_handle = NULL;
	osal_mutex_destroy(&g_vdec_handle_mutex);
	// for (i = 0; i < VDEC_MAX_CHN_NUM; i++) {
	// 	osal_wait_destroy(&g_vdec_wait_queue[i]);
	// }
}

#ifdef H26X_DEC_ENABLE
static int vdec_alloc_vbbuf(vdec_chn_context *p_chn_handle, void *arg)
{
	struct cb_host_alloc_fb_s *p_host_alloc_fb = (struct cb_host_alloc_fb_s *)arg;

	if (vdec_handle->g_st_mod_param.en_vdec_vb_source == VB_SOURCE_PRIVATE) {
		if (p_chn_handle->b_has_vb_pool == false) {

			struct vb_pool_cfg st_vb_pool_cfg;

			st_vb_pool_cfg.blk_size = p_host_alloc_fb->i_frm_buf_size;
			st_vb_pool_cfg.blk_cnt = p_host_alloc_fb->i_frm_buf_num;
			st_vb_pool_cfg.remap_mode = VB_REMAP_MODE_NONE;

			#ifdef USE_VB_POOL
			p_chn_handle->vb_pool.h_pic_vb_pool =
				vb_create_pool(&st_vb_pool_cfg);

			if (p_chn_handle->vb_pool.h_pic_vb_pool ==
				VB_INVALID_POOLID) {
				DRV_VDEC_ERR("DRV_VB_CreatePool failed !\n");
				return 0;
			}

			p_chn_handle->b_has_vb_pool = true;
				#endif

			DRV_VDEC_TRACE(
				"Create Private Pool: %d, blk_size=0x%x,  u32BlkCnt=%d\n",
				p_chn_handle->vb_pool.h_pic_vb_pool,
				st_vb_pool_cfg.blk_size, st_vb_pool_cfg.blk_cnt);
		}
	}

	if (p_chn_handle->b_has_vb_pool == false) {
		DRV_VDEC_ERR("p_chn_handle->b_has_vb_pool == false\n");
		return 0;
	}

	if (p_host_alloc_fb->i_frm_buf_num > MAX_VDEC_FRM_NUM) {
		DRV_VDEC_ERR("i_frm_buf_num > %d\n", MAX_VDEC_FRM_NUM);
		return 0;
	}

	#ifdef USE_VB_POOL
	for (j = 0; j < p_host_alloc_fb->i_frm_buf_num; j++) {
		uint64_t u64_phy_addr;

		p_chn_handle->vb_blk[j] =
			vb_get_block_with_id(p_chn_handle->vb_pool.h_pic_vb_pool,
						 p_host_alloc_fb->i_frm_buf_size,
						 ID_VENC);
		if (p_chn_handle->vb_blk[j] == VB_INVALID_HANDLE) {
			DRV_VDEC_ERR("DRV_VB_GetBlockwithID failed !\n");
			DRV_VDEC_ERR(
				"Frame isn't enough. Need %d frames, size 0x%x. Now only %d frames\n",
				p_host_alloc_fb->i_frm_buf_num,
				p_host_alloc_fb->i_frm_buf_size, j);
			return 0;
		}

		u64_phy_addr = vb_handle2phys_addr(p_chn_handle->vb_blk[j]);

		p_chn_handle->frm_array[j].phy_addr = u64_phy_addr;
		p_chn_handle->frm_array[j].size = p_host_alloc_fb->i_frm_buf_size;

		DRV_VDEC_TRACE(
			"DRV_VB_GetBlockwithID, VbBlk = %d, u64_phy_addr = 0x%llx, virt_addr = %p\n",
			(int)p_chn_handle->vb_blk[j], (long long)u64_phy_addr,
			p_chn_handle->frm_array[j].virt_addr);
	}
	#endif

	p_chn_handle->frm_num = p_host_alloc_fb->i_frm_buf_num;

	return 1;
}

static int vdec_free_vbbuf(vdec_chn_context *p_chn_handle)
{
	if (vdec_handle->g_st_mod_param.en_vdec_vb_source == VB_SOURCE_PRIVATE) {
		DRV_VDEC_ERR("not support VB_SOURCE_PRIVATE yet\n");
		return 0;
	}

	DRV_VDEC_TRACE("\n");
	#ifdef USE_VB_POOL
	if (p_chn_handle->chn_attr.en_type == PT_H264 ||
		p_chn_handle->chn_attr.en_type == PT_H265) {
		if (p_chn_handle->b_has_vb_pool == true) {
			unsigned int i = 0;
			vb_blk blk;

			for (i = 0; i < p_chn_handle->frm_num; i++) {
				blk = vb_phys_addr2handle(
					p_chn_handle->frm_array[i].phy_addr);

				if (blk != VB_INVALID_HANDLE) {
					vb_release_block(blk);
				}
			}
		} else {
			DRV_VDEC_ERR("b_has_vb_pool = false\n");
			return 0;
		}
	}
	#endif

	return 1;
}

static int vdec_get_dispq_count(vdec_chn_context *p_chn_handle)
{
	int s32_count = 0;

	unsigned int i = 0;

	for (i = 0; i < p_chn_handle->video_frame_array_num; i++) {
		video_frame_s *pst_cur_frame;

		pst_cur_frame = &p_chn_handle->video_frame_array[i].video_frame;

		if (pst_cur_frame->frame_flag == 1) {
			s32_count++;
		}
	}

	DRV_VDEC_TRACE("s32_count=%d\n", s32_count);

	return s32_count;
}

static int vdec_callback_func(unsigned int vd_chn, unsigned int cb_type,
					  void *arg)
{
	int ret = 0, s32_check = 0;
	vdec_chn_context *p_chn_handle = NULL;

	s32_check = check_vdec_chn_handle(vd_chn);
	if (s32_check != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	DRV_VDEC_TRACE("vd_chn = %d, cb_type= %d\n", vd_chn, cb_type);

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	switch (cb_type) {
	case DRV_H26X_DEC_CB_AllocFB:
		if (arg == NULL) {
			DRV_VDEC_ERR("arg == NULL\n");
			return ret;
		}

		if (vdec_alloc_vbbuf(p_chn_handle, arg) != 1) {
			return ret;
		}
		ret = 1;
		break;
	case DRV_H26X_DEC_CB_FreeFB:
		if (vdec_free_vbbuf(p_chn_handle) != 1) {
			return ret;
		}
		ret = 1;
		break;
	case DRV_H26X_DEC_CB_GET_DISPQ_COUNT:
		ret = vdec_get_dispq_count(p_chn_handle);
		break;
	default:
		DRV_VDEC_ERR("Unsupported cbType: %d\n", cb_type);
		break;
	}

	return ret;
}
#endif
#define VDEC_NO_FRAME_IDX 0xFFFFFFFF
unsigned char vdec_find_blkinfo(vdec_chn_context *p_chn_handle, uint64_t u64_phy_addr,
				   vb_blk *p_vb_bLK, unsigned int *p_frm_idx)
{
	unsigned int i = 0;

	if ((p_chn_handle == NULL) || (p_vb_bLK == NULL) || (p_frm_idx == NULL))
		return false;

	*p_vb_bLK = VB_INVALID_HANDLE;
	*p_frm_idx = VDEC_NO_FRAME_IDX;

	for (i = 0; i < p_chn_handle->frm_num; i++) {
		if ((p_chn_handle->frm_array[i].phy_addr <= u64_phy_addr) &&
			(p_chn_handle->frm_array[i].phy_addr +
			 p_chn_handle->frm_array[i].size) > u64_phy_addr) {
			*p_vb_bLK = p_chn_handle->vb_blk[i];
			*p_frm_idx = i;
			break;
		}
	}

	if (i == p_chn_handle->frm_num) {
		DRV_VDEC_ERR("Can't find BLK !\n");
		return false;
	}

	return true;
}

int vdec_find_frameidx(vdec_chn_context *p_chn_handle,
				   const video_frame_info_s *pst_frm_info)
{
	unsigned int i = 0;

	if ((p_chn_handle == NULL) || (pst_frm_info == NULL))
		return -1;

	for (i = 0; i < p_chn_handle->video_frame_array_num; i++) {
		video_frame_s *pst_cur_frame;

		pst_cur_frame = &p_chn_handle->video_frame_array[i].video_frame;

		if ((pst_cur_frame->frame_flag == 1) &&
			(pst_cur_frame->phyaddr[0] ==
			 pst_frm_info->video_frame.phyaddr[0]) &&
			(pst_cur_frame->phyaddr[1] ==
			 pst_frm_info->video_frame.phyaddr[1]) &&
			(pst_cur_frame->phyaddr[2] ==
			 pst_frm_info->video_frame.phyaddr[2])) {
			return i;
		}
	}

	return -1;
}
#if 0
static void get_debug_config_from_proc(void)
{
	extern proc_debug_config_t t_vdec_debug_config;
	proc_debug_config_t *pt_dec_proc_debug_level = &t_vdec_debug_config;
	vdec_dbg_s *p_dbg = &vdec_dbg;

	DRV_VDEC_TRACE("\n");

	if (pt_dec_proc_debug_level == NULL) {
		DRV_VDEC_ERR("pt_dec_proc_debug_level is NULL\n");
		return;
	}

	osal_memset(p_dbg, 0, sizeof(vdec_dbg_s));

	p_dbg->dbg_mask = pt_dec_proc_debug_level->u32_dbg_mask;
	if (p_dbg->dbg_mask == DRV_VDEC_NO_INPUT ||
		p_dbg->dbg_mask == DRV_VDEC_INPUT_ERR)
		p_dbg->dbg_mask = DRV_VDEC_MASK_ERR;
	else
		p_dbg->dbg_mask |= DRV_VDEC_MASK_ERR;

	p_dbg->curr_mask = p_dbg->dbg_mask;
	p_dbg->start_fn = pt_dec_proc_debug_level->u32_start_frm_idx;
	p_dbg->end_fn = pt_dec_proc_debug_level->u32_end_frm_idx;
	strcpy(p_dbg->dbg_dir, pt_dec_proc_debug_level->c_dump_path);

	change_vdec_mask(0);
}
#endif


static int free_vdec_frame(vdec_chn_attr_s *pst_attr,
				   video_frame_info_s *pst_video_frame)
{
	video_frame_s *pst_vframe = &pst_video_frame->video_frame;

	vb_blk blk;

	if (pst_attr->en_type == PT_JPEG || pst_attr->en_type == PT_MJPEG) {
		blk = vb_phys_addr2handle(pst_vframe->phyaddr[0]);
		if (blk != VB_INVALID_HANDLE) {
			vb_release_block(blk);
		}
	}

	return 0;
}

static void jpeg_set_frame_info(video_frame_s *p_video_frame,
					drv_frame_buf_s *p_frame_buf)
{
	int c_h_shift = 0; // chroma height shift
	UNUSED(c_h_shift);
	p_video_frame->width = p_frame_buf->width;
	p_video_frame->height = p_frame_buf->height;
	p_video_frame->stride[0] = p_frame_buf->stride_y;
	p_video_frame->stride[1] = p_frame_buf->stride_c;
	p_video_frame->stride[2] = p_frame_buf->stride_c;
	p_video_frame->offset_top = 0;
	p_video_frame->offset_bottom = 0;
	p_video_frame->offset_left = 0;
	p_video_frame->offset_right = 0;

	switch (p_frame_buf->format) {
	case JPEG_FORMAT_400:
		p_video_frame->pixel_format = PIXEL_FORMAT_YUV_400;
		p_video_frame->stride[2] = p_frame_buf->stride_c;
		break;
	case JPEG_FORMAT_422:
		if (p_frame_buf->packed_format == PACKED_FORMAT_422_YUYV) {
			p_video_frame->pixel_format = PIXEL_FORMAT_YUYV;
		} else if (p_frame_buf->packed_format == PACKED_FORMAT_422_UYVY) {
			p_video_frame->pixel_format = PIXEL_FORMAT_UYVY;
		} else if (p_frame_buf->packed_format == PACKED_FORMAT_422_YVYU) {
			p_video_frame->pixel_format = PIXEL_FORMAT_YVYU;
		} else if (p_frame_buf->packed_format == PACKED_FORMAT_422_VYUY) {
			p_video_frame->pixel_format = PIXEL_FORMAT_VYUY;
		} else if (p_frame_buf->packed_format == PACKED_FORMAT_NONE) {
			if (p_frame_buf->chroma_interleave == JPEG_CBCR_INTERLEAVE) {
				p_video_frame->pixel_format = PIXEL_FORMAT_NV16;
			} else if (p_frame_buf->chroma_interleave == JPEG_CRCB_INTERLEAVE) {
				p_video_frame->pixel_format = PIXEL_FORMAT_NV61;
			} else
				p_video_frame->pixel_format = PIXEL_FORMAT_YUV_PLANAR_422;
		}
		p_video_frame->stride[2] = p_frame_buf->stride_c;
		break;
	case JPEG_FORMAT_444:
		p_video_frame->pixel_format = PIXEL_FORMAT_YUV_PLANAR_444;
		p_video_frame->stride[2] = p_frame_buf->stride_c;
		break;
	case JPEG_FORMAT_420:
	default:
		c_h_shift = 1;
		if (p_frame_buf->chroma_interleave == JPEG_CBCR_INTERLEAVE) {
			p_video_frame->pixel_format = PIXEL_FORMAT_NV12;
			p_video_frame->stride[2] = 0;
		} else if (p_frame_buf->chroma_interleave ==
			   JPEG_CRCB_INTERLEAVE) {
			p_video_frame->pixel_format = PIXEL_FORMAT_NV21;
			p_video_frame->stride[2] = 0;
		} else { // DRV_CBCR_SEPARATED
			p_video_frame->pixel_format =
				PIXEL_FORMAT_YUV_PLANAR_420;
			p_video_frame->stride[2] = p_frame_buf->stride_c;
		}
		break;
	}

	p_video_frame->length[0] = p_frame_buf->vb_y.size;
	p_video_frame->length[1] = p_frame_buf->vb_cb.size;
	p_video_frame->length[2] = p_frame_buf->vb_cr.size;
	p_video_frame->phyaddr[0] = p_frame_buf->vb_y.phys_addr;
	p_video_frame->viraddr[0] = p_frame_buf->vb_y.virt_addr;
	p_video_frame->phyaddr[1] = p_frame_buf->vb_cb.phys_addr;
	p_video_frame->viraddr[1] = p_frame_buf->vb_cb.virt_addr;
	p_video_frame->phyaddr[2] = p_frame_buf->vb_cr.phys_addr;
	p_video_frame->viraddr[2] = p_frame_buf->vb_cr.virt_addr;
    p_video_frame->width = p_frame_buf->width;
    p_video_frame->height = p_frame_buf->height;
    p_video_frame->stride[0] = p_frame_buf->stride_y;
    p_video_frame->stride[1] = p_frame_buf->stride_c;
    p_video_frame->stride[2] = p_frame_buf->stride_c;

	DRV_VDEC_INFO(
		"jpeg dec fmt:%d %dx%d, stride_y %d, stride_c %d, sizeY %d, sizeC %d\n",
		p_video_frame->pixel_format,
		p_video_frame->width, p_video_frame->height,
		p_video_frame->stride[0], p_video_frame->stride[1],
		p_video_frame->length[0], p_video_frame->length[1]);
}

static int jpeg_decode(vdec_chn_context *p_chn_handle, const vdec_stream_s *pst_stream,
				   video_frame_info_s *pst_video_frame,
				   int s32_milli_sec, uint64_t *pu64_dec_hw_time)
{
	int ret = 0;

	drv_frame_buf_s frame_buf;



	#if 0
	// extern buffer
	if(pst_video_frame->video_frame.pixel_format == PIXEL_FORMAT_NV12){
		en_chroma_inter_leave = JPEG_CBCR_INTERLEAVE;
	} else if(pst_video_frame->video_frame.pixel_format == PIXEL_FORMAT_NV21) {
		en_chroma_inter_leave = JPEG_CRCB_INTERLEAVE;
	}
	#endif

	/* send jpeg data for decode or encode operator */
	ret = jpeg_dec_send_stream(p_chn_handle->p_handle, pst_stream->pu8_addr, pst_stream->u32_len);
	if (ret != 0) {
		if ((ret == VDEC_RET_TIMEOUT) && (s32_milli_sec >= 0)) {
			DRV_VDEC_TRACE("jpeg_dec_send_stream ret timeout\n");
			return DRV_ERR_VDEC_BUSY;

		} else {
			DRV_VDEC_ERR(
				"\nFailed to jpeg_dec_send_stream, ret = %d\n",
				ret);
			ret = DRV_ERR_VDEC_ERR_SEND_FAILED;
			goto FIND_ERROR;
		}
	}
	osal_memset(&frame_buf, 0, sizeof(drv_frame_buf_s));

	ret = jpeg_dec_get_frame(p_chn_handle->p_handle,
		(unsigned char *)&frame_buf, (unsigned long int *)pu64_dec_hw_time);
	if (ret != 0) {
		DRV_VDEC_ERR("\nFailed to jpeg_dec_get_frame, ret = %d\n", ret);
		ret = DRV_ERR_VDEC_ERR_GET_FAILED;
		goto FIND_ERROR;
	}
	jpeg_set_frame_info(&pst_video_frame->video_frame, &frame_buf);
	return 0;

FIND_ERROR:
	// jpeg_dec_release_frame(p_chn_handle->p_handle, (void *)frame_buf.phyaddr[0]);
	jpeg_dec_close(p_chn_handle->p_handle);
	return ret;
}


int vdec_get_output_frame_count(vdec_chn vd_chn)
{
	vdec_chn_context *p_chn_handle = NULL;
	int ret = 0;

	if (vdec_handle == NULL) {
		return -1;
	}

	if (vdec_handle->chn_handle[vd_chn] == NULL) {
		return -2;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if (p_chn_handle->chn_attr.en_type == PT_JPEG
		|| p_chn_handle->chn_attr.en_type == PT_MJPEG)
		ret = p_chn_handle->st_status.u32_left_pics;
#ifdef H26X_DEC_ENABLE
	else
		ret = vdec_get_display_frame_count(p_chn_handle->p_handle);
#endif
	return ret;
}
static int vdec_init(void)
{
	int ret = 0;

	DRV_VDEC_API("\n");

	// get_debug_config_from_proc();

	return ret;
}

#define MAX_VDEC_DISPLAYQ_NUM 3

int drv_vdec_create_chn(vdec_chn vd_chn, const vdec_chn_attr_s *pst_attr)
{
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("vd_chn = %d\n", vd_chn);
	vdec_init();
	vdec_handle->chn_handle[vd_chn] =
		osal_vzalloc(sizeof(vdec_chn_context));
	if (vdec_handle->chn_handle[vd_chn] == NULL) {
		DRV_VDEC_ERR("Allocate chn_handle memory failed !\n");
		return DRV_ERR_VDEC_NOMEM;
	}
	p_chn_handle = vdec_handle->chn_handle[vd_chn];
	p_chn_handle->vd_chn = vd_chn;

	osal_memcpy(&p_chn_handle->chn_attr, pst_attr, sizeof(vdec_chn_attr_s));
	p_chn_handle->video_frame_array_num = MAX_VDEC_DISPLAYQ_NUM;
	p_chn_handle->video_frame_array =
		osal_vzalloc(p_chn_handle->video_frame_array_num * sizeof(video_frame_info_s));

	if (p_chn_handle->video_frame_array == NULL) {
		DRV_VDEC_ERR("Allocate video_frame_array memory failed !\n");
		return DRV_ERR_VDEC_NOMEM;
	}
	DRV_VDEC_TRACE("u32_frame_buf_cnt = %d\n",
			   p_chn_handle->chn_attr.u32_frame_buf_cnt);
	DRV_VDEC_TRACE("video_frame_array_num = %d\n",
			   p_chn_handle->video_frame_array_num);

	osal_memset(p_chn_handle->display_queue, -1, DISPLAY_QUEUE_SIZE);

	osal_mutex_init(&p_chn_handle->display_queue_lock);
	osal_mutex_init(&p_chn_handle->jpd_lock);
	osal_mutex_init(&p_chn_handle->status_lock);
	osal_mutex_init(&p_chn_handle->chn_shm_mutex);


	return 0;
}

int drv_vdec_check_chn_is_working(vdec_chn vd_chn)
{
	if (vdec_handle == NULL || vdec_handle->chn_handle[vd_chn] == NULL) {
		DRV_VDEC_INFO("vd_chn: %d already destroyed.\n", vd_chn);
		return 0;
	}
	return 1;
}
int drv_vdec_destroy_chn(vdec_chn vd_chn)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	if (vdec_handle == NULL || vdec_handle->chn_handle[vd_chn] == NULL) {
		DRV_VDEC_INFO("vd_chn: %d already destroyed.\n", vd_chn);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if (p_chn_handle->chn_attr.en_type == PT_H264 ||
		p_chn_handle->chn_attr.en_type == PT_H265) {

	} else {
		// jpeg_dec_release_frame(p_chn_handle->p_handle, pst_vframe->phyaddr[0]);
		if (p_chn_handle->p_handle != NULL) {
			jpeg_dec_close(p_chn_handle->p_handle);
			jpeg_dec_deinit(p_chn_handle->p_handle);
			p_chn_handle->p_handle = NULL;
		}
	}

	osal_mutex_destroy(&p_chn_handle->display_queue_lock);
	osal_mutex_destroy(&p_chn_handle->status_lock);
	osal_mutex_destroy(&p_chn_handle->chn_shm_mutex);
	osal_mutex_destroy(&p_chn_handle->jpd_lock);

	if (p_chn_handle->video_frame_array) {
		osal_vfree(p_chn_handle->video_frame_array);
		p_chn_handle->video_frame_array = NULL;
	}

	if (vdec_handle->chn_handle[vd_chn]) {
		osal_vfree(vdec_handle->chn_handle[vd_chn]);
		vdec_handle->chn_handle[vd_chn] = NULL;
	}

	{
		vdec_chn i = 0;
		unsigned char b_free_vdec_handle = 1;
		UNUSED(b_free_vdec_handle);

		for (i = 0; i < VDEC_MAX_CHN_NUM; i++) {
			if (vdec_handle->chn_handle[i] != NULL) {
				b_free_vdec_handle = 0;
				break;
			}
		}

	}

	return ret;
}

int drv_vdec_set_chn_param(vdec_chn vd_chn, const vdec_chn_param_s *pst_param)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;
	enum packed_output_format_e en_packed_format = PACKED_FORMAT_NONE;
	enum cb_cr_interLeave_e en_chroma_inter_leave = JPEG_CBCR_SEPARATED;
	enum jpeg_frame_format_e e_out_format = JPEG_FORMAT_420;

	DRV_VDEC_API("\n");
	UNUSED(e_out_format);
	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	osal_memcpy(&p_chn_handle->chn_param, pst_param, sizeof(vdec_chn_param_s));

	if (p_chn_handle->chn_attr.en_type == PT_JPEG ||
		p_chn_handle->chn_attr.en_type == PT_MJPEG) {

		jpeg_dec_config_param_s dec_config;
		drv_jpg_config config;
		vdec_chn_param_s *pst_chn_param;
		osal_memset(&dec_config, 0, sizeof(jpeg_dec_config_param_s));
		osal_memset(&config, 0, sizeof(drv_jpg_config));
		pst_chn_param = &p_chn_handle->chn_param;

		if (pst_chn_param->en_pixel_format == PIXEL_FORMAT_NV12) {
			en_chroma_inter_leave = JPEG_CBCR_INTERLEAVE;
			e_out_format = JPEG_FORMAT_420;
		} else if (pst_chn_param->en_pixel_format == PIXEL_FORMAT_NV21) {
			en_chroma_inter_leave = JPEG_CRCB_INTERLEAVE;
			e_out_format = JPEG_FORMAT_420;
		} else if (pst_chn_param->en_pixel_format == PIXEL_FORMAT_NV16) {
			en_chroma_inter_leave = JPEG_CBCR_INTERLEAVE;
			e_out_format = JPEG_FORMAT_422;
		} else if (pst_chn_param->en_pixel_format == PIXEL_FORMAT_NV61) {
			en_chroma_inter_leave = JPEG_CRCB_INTERLEAVE;
			e_out_format = JPEG_FORMAT_422;
		} else {
			en_chroma_inter_leave = JPEG_CBCR_SEPARATED;
		}

		// 2'b00: Normal
		// 2'b10: CbCr interleave (e.g. NV12 in 4:2:0 or NV16 in 4:2:2)
		// 2'b11: CrCb interleave (e.g. NV21 in 4:2:0)
		osal_memset(&(config.u.dec), 0, sizeof(jpeg_dec_config_param_s));
		config.u.dec.dec_buf.packed_format = en_packed_format;
		config.u.dec.dec_buf.chroma_interleave = en_chroma_inter_leave;
		// ROI param
		config.u.dec.roi_enable = pst_chn_param->st_vdec_picture_param.s32_roi_enable;
		config.u.dec.roi_width = pst_chn_param->st_vdec_picture_param.s32_roi_width;
		config.u.dec.roi_height = pst_chn_param->st_vdec_picture_param.s32_roi_height;
		config.u.dec.roi_offset_x = pst_chn_param->st_vdec_picture_param.s32_roi_offset_x;
		config.u.dec.roi_offset_y = pst_chn_param->st_vdec_picture_param.s32_roi_offset_y;
		// Frame Partial Mode (DON'T SUPPORT)
		config.u.dec.use_partial_mode = 0;
		// Rotation Angle (0, 90, 180, 270)
		config.u.dec.rot_angle = pst_chn_param->st_vdec_picture_param.s32_rot_angle;
		// mirror direction (0-no mirror, 1-vertical, 2-horizontal,
		// 3-both)

		config.u.dec.mir_dir = pst_chn_param->st_vdec_picture_param.s32_mir_dir;
		config.u.dec.i_hor_scale_mode = pst_chn_param->st_vdec_picture_param.u32_hdown_sampling;
		config.u.dec.i_ver_scale_mode = pst_chn_param->st_vdec_picture_param.u32_vdown_sampling;
		// config.u.dec.i_data_len = read_len;

		config.s32_chn_num = p_chn_handle->vd_chn;
		config.u.dec.stream_buf_size = p_chn_handle->chn_attr.u32StreamBufSize;

		/* Open JPU Devices */
		p_chn_handle->p_handle = jpeg_dec_open(config);
		if (p_chn_handle->p_handle == NULL) {
			DRV_VDEC_ERR("Failed to jpeg_dec_open\n");
			return -1;
		}

	}
	return ret;
}

int drv_vdec_get_chn_param(vdec_chn vd_chn, vdec_chn_param_s *pst_param)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	osal_memcpy(pst_param, &p_chn_handle->chn_param, sizeof(vdec_chn_param_s));

	return ret;
}

int drv_vdec_send_stream(vdec_chn vd_chn, const vdec_stream_s *pst_stream,
				int s32_milli_sec)
{
	int ret = 0;
	int fb_idx = 0;
	video_frame_info_s *pst_video_frame;
	unsigned char b_get_disp_frm = 0;
	unsigned char b_flush_decode_q = 0;
	int s32_time_cost;
	int s32_time_out_ms = s32_milli_sec;
	uint64_t u64_dec_hw_time = 0;
	vdec_chn_context *p_chn_handle = NULL;
	UNUSED(b_flush_decode_q);
	UNUSED(b_get_disp_frm);

	DRV_VDEC_API("\n");
	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle,chn:%d ret:%d\n", vd_chn, ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if ((pst_stream->u32_len == 0) &&
		(p_chn_handle->chn_attr.en_type == PT_JPEG ||
		 p_chn_handle->chn_attr.en_type == PT_MJPEG))
		return 0;

	if ((pst_stream->u32_len == 0) && (pst_stream->b_end_of_stream == 0))
		return 0;

	if ((pst_stream->b_end_of_stream == 1) &&
		(p_chn_handle->chn_attr.en_type != PT_JPEG &&
		 p_chn_handle->chn_attr.en_type != PT_MJPEG)) {
		b_flush_decode_q = 1;
	}

	p_chn_handle->u32_send_stream_cnt++;
	ret = set_vdec_fps_toproc(vd_chn, 1);
	if (ret != 0) {
		DRV_VDEC_ERR("(chn %d) set_vdec_fps_toproc fail\n", vd_chn);
		return ret;
	}

	// get_debug_config_from_proc();
	while (1) {
		uint64_t start_time, endTime;

		b_get_disp_frm = 0;

		fb_idx = get_avail_fb(vd_chn, p_chn_handle->video_frame_array);
		if (fb_idx < 0) {
			DRV_VDEC_WARN("cannot get any fb in video_frame_array\n");
			return DRV_ERR_VDEC_BUF_FULL;
		}
		pst_video_frame = &p_chn_handle->video_frame_array[fb_idx];
		DRV_VDEC_INFO(
			"vd_chn = %d, addr %p, len %d, eof %d, eos %d\n",
			vd_chn, pst_stream->pu8_addr,
			pst_stream->u32_len, pst_stream->b_end_of_frame,
			pst_stream->b_end_of_stream);

		p_chn_handle->st_status.u32_left_stream_bytes += pst_stream->u32_len;

		start_time = get_current_time();

		if (p_chn_handle->chn_attr.en_type == PT_JPEG ||
			p_chn_handle->chn_attr.en_type == PT_MJPEG) {

			ret = jpeg_decode(p_chn_handle, pst_stream, pst_video_frame, s32_time_out_ms, &u64_dec_hw_time);
			if (ret != 0) {
				if (ret == DRV_ERR_VDEC_BUSY) {
					p_chn_handle->st_status.u32_left_stream_bytes -= pst_stream->u32_len;
					DRV_VDEC_TRACE(
						"jpeg timeout in nonblock mode[%d]\n",
						s32_time_out_ms);
					return ret;
				}
				DRV_VDEC_ERR("jpeg_decode error\n");
				goto ERR_DRV_VDEC_SEND_STREAM;
			}
			ret = set_video_chnattr_toproc(vd_chn, pst_video_frame,
							  u64_dec_hw_time);
			if (ret != 0) {
				DRV_VDEC_ERR("set_video_chnattr_toproc fail");
				return ret;
			}
			ret = vdec_mutex_lock(
				&p_chn_handle->display_queue_lock,
				VDEC_TIME_BLOCK_MODE, &s32_time_cost);
			ret = check_timeout_and_busy(ret, __LINE__);
			if (ret != 0) {
				return ret;
			}
			pst_video_frame->video_frame.frame_flag = 1;
			pst_video_frame->video_frame.pts = pst_stream->u64_pts;
			ret =
				insert_display_queue(p_chn_handle->w_idx, fb_idx,
							 p_chn_handle->display_queue);
			vdec_mutex_unlock(&p_chn_handle->display_queue_lock);
			if (ret != 0) {
				DRV_VDEC_ERR(
					"insert_display_queue fail, w_idx %d, fb_idx %d\n",
					p_chn_handle->w_idx, fb_idx);
				return ret;
			}

			p_chn_handle->w_idx++;
			if (p_chn_handle->w_idx == DISPLAY_QUEUE_SIZE)
				p_chn_handle->w_idx = 0;
			ret = vdec_mutex_lock(&p_chn_handle->status_lock,
							VDEC_TIME_BLOCK_MODE,
							&s32_time_cost);
			ret = check_timeout_and_busy(ret, __LINE__);
			if (ret != 0) {
				return ret;
			}
			p_chn_handle->st_status.u32_left_pics++;
			// osal_wait_wakeup(&g_vdec_wait_queue[vd_chn]);
			vdec_mutex_unlock(&p_chn_handle->status_lock);
		} else {
			DRV_VDEC_ERR("en_type = %d\n", p_chn_handle->chn_attr.en_type);
			ret = DRV_ERR_VDEC_NOT_SUPPORT;
			goto ERR_DRV_VDEC_SEND_STREAM;
		}

		p_chn_handle->st_status.u32_left_stream_bytes -= pst_stream->u32_len;

		endTime = get_current_time();

		p_chn_handle->total_dec_time += (endTime - start_time);
		DRV_VDEC_PERF(
			"SendStream timestamp = %llu , dec time = %llu ms, total = %llu ms\n",
			(unsigned long long)(start_time),
			(unsigned long long)(endTime - start_time),
			(unsigned long long)(p_chn_handle->total_dec_time));

		if ((pst_stream->b_end_of_stream == 1) &&
			(s32_milli_sec > 0)) {
			DRV_VDEC_TRACE(
				"force flush in EndOfStream in nonblock mode flush dec\n");
			s32_time_out_ms = -1;
		}

		if (ret == 0)
			break;
	}

ERR_DRV_VDEC_SEND_STREAM:
	// set_current_state(TASK_INTERRUPTIBLE);
	// schedule_timeout(usecs_to_jiffies(1000));
	return ret;
}



int drv_vdec_query_status(vdec_chn vd_chn, vdec_chn_status_s *pst_status)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	osal_memcpy(pst_status, &p_chn_handle->st_status, sizeof(vdec_chn_status_s));
	return ret;
}

int drv_vdec_reset_chn(vdec_chn vd_chn)
{
	int ret = 0;
#ifdef H26X_DEC_ENABLE
	vdec_chn_attr_s *pst_chn_attr;
	unsigned int u32_frame_buf_cnt;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	pst_chn_attr = &p_chn_handle->chn_attr;

	if (pst_chn_attr->en_type == PT_H264 || pst_chn_attr->en_type == PT_H265) {
		ret = vdec_reset(p_chn_handle->p_handle);
		if (ret < 0) {
			DRV_VDEC_ERR("vdec_reset, %d\n", ret);
			return DRV_ERR_VDEC_ERR_INVALID_RET;
		}

		if (p_chn_handle->video_frame_array != NULL) {
			u32_frame_buf_cnt = p_chn_handle->chn_attr.u32_frame_buf_cnt;
			osal_memset(p_chn_handle->video_frame_array, 0,
				   sizeof(video_frame_info_s) * u32_frame_buf_cnt);
		}
	}
#endif
	return ret;
}

int drv_vdec_start_recv_stream(vdec_chn vd_chn)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if (p_chn_handle->b_start_recv == 0) {
		unsigned int i = 0;

		//create VB buffer
		for (i = 0; i < p_chn_handle->chn_attr.u32_frame_buf_cnt; i++) {
			ret = allocate_vdec_frame(p_chn_handle, i);
			if (ret != 0) {
				DRV_VDEC_ERR("allocate_vdec_frame, %d\n",
						 ret);
				return ret;
			}
		}
	}

	p_chn_handle->b_start_recv = 1;
	return ret;
}

int drv_vdec_stop_recv_stream(vdec_chn vd_chn)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if (p_chn_handle->b_start_recv == 1) {
		if (p_chn_handle->chn_attr.en_type == PT_JPEG ||
			p_chn_handle->chn_attr.en_type == PT_MJPEG) {
			unsigned int i = 0;

			for (i = 0; i < p_chn_handle->chn_attr.u32_frame_buf_cnt;
				 i++) {
				ret = free_vdec_frame(
					&p_chn_handle->chn_attr,
					&p_chn_handle->video_frame_array[i]);
				if (ret != 0) {
					DRV_VDEC_ERR("free_vdec_frame, %ud\n",
							 ret);
					return ret;
				}
			}
		}
	}

	p_chn_handle->b_start_recv = 0;
	return ret;
}

int drv_vdec_get_frame(vdec_chn vd_chn, video_frame_info_s *pst_frm_info,
			  int s32_milli_sec)
{
	int ret = 0;
	int s32_time_cost;
	vdec_chn_context *p_chn_handle = NULL;
	int fb_idx;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];
	if (p_chn_handle->chn_attr.en_type == PT_JPEG
		|| p_chn_handle->chn_attr.en_type == PT_MJPEG) {
		ret = vdec_mutex_lock(&p_chn_handle->display_queue_lock,
						s32_milli_sec, &s32_time_cost);
		ret = check_timeout_and_busy(ret, __LINE__);
		if (ret != 0) {
			return ret;
		}
		if (p_chn_handle->st_status.u32_left_pics <= 0) {
			DRV_VDEC_WARN("u32_left_pics %d\n",
					 p_chn_handle->st_status.u32_left_pics);
			vdec_mutex_unlock(&p_chn_handle->display_queue_lock);
			return DRV_ERR_VDEC_BUF_EMPTY;
		}

		fb_idx = p_chn_handle->display_queue[p_chn_handle->r_idx];
		vdec_mutex_unlock(&p_chn_handle->display_queue_lock);
		if (fb_idx < 0) {
			DRV_VDEC_WARN("get display queue fail, r_idx %d, fb_idx %d\n",
					  p_chn_handle->r_idx, fb_idx);
			return DRV_ERR_VDEC_ERR_INVALID_RET;
		}

		p_chn_handle->u32_get_frame_cnt++;
		ret = set_vdec_fps_toproc(vd_chn, 0);
		if (ret != 0) {
			DRV_VDEC_ERR("(chn %d) set_vdec_fps_toproc fail\n", vd_chn);
			return ret;
		}

		osal_memcpy(pst_frm_info, &p_chn_handle->video_frame_array[fb_idx],
			   sizeof(video_frame_info_s));

		ret = vdec_mutex_lock(&p_chn_handle->status_lock,
						VDEC_TIME_BLOCK_MODE, &s32_time_cost);
		ret = check_timeout_and_busy(ret, __LINE__);
		if (ret != 0) {
			return ret;
		}
		p_chn_handle->st_status.u32_left_pics--;
		pst_frm_info->video_frame.time_ref = p_chn_handle->seq_num;
		p_chn_handle->seq_num += 2;
		p_chn_handle->display_queue[p_chn_handle->r_idx] = -1;
		p_chn_handle->r_idx++;
		if (p_chn_handle->r_idx == DISPLAY_QUEUE_SIZE)
			p_chn_handle->r_idx = 0;
		vdec_mutex_unlock(&p_chn_handle->status_lock);
	}
	return ret;
}

int drv_vdec_release_frame(vdec_chn vd_chn,
				  const video_frame_info_s *pst_frm_info)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle;
	int fb_idx = 0;
	video_frame_s *pst_vframe;

	DRV_VDEC_API("\n");
	UNUSED(fb_idx);
	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	if (p_chn_handle->chn_attr.en_type == PT_JPEG
		|| p_chn_handle->chn_attr.en_type == PT_MJPEG) {
		ret = vdec_mutex_lock(&p_chn_handle->display_queue_lock,
				VDEC_DEFAULT_MUTEX_MODE, NULL);
		ret = check_timeout_and_busy(ret, __LINE__);
		if (ret != 0) {
			return ret;
		}
		fb_idx = vdec_find_frameidx(p_chn_handle, pst_frm_info);
		if (fb_idx < 0) {
			DRV_VDEC_ERR("Can't find video frame in video_frame_array!\n");
			vdec_mutex_unlock(&p_chn_handle->display_queue_lock);
			return fb_idx;
		}
		pst_vframe = &p_chn_handle->video_frame_array[fb_idx].video_frame;
		// jpeg_dec_release_frame(p_chn_handle->p_handle, (void *)(uintptr_t)pst_vframe->phyaddr[0]);

		pst_vframe->frame_flag = 0;
		vdec_mutex_unlock(&p_chn_handle->display_queue_lock);
	}
	DRV_VDEC_INFO("release fb_idx %d\n", fb_idx);
	return 0;
}

int drv_vdec_set_chn_attr(vdec_chn vd_chn, const vdec_chn_attr_s *pst_attr)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	osal_memcpy(&p_chn_handle->chn_attr, pst_attr, sizeof(vdec_chn_attr_s));

	return ret;
}

int drv_vdec_get_chn_attr(vdec_chn vd_chn, vdec_chn_attr_s *pst_attr)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	osal_memcpy(pst_attr, &p_chn_handle->chn_attr, sizeof(vdec_chn_attr_s));

	return ret;
}

int drv_vdec_attach_vbpool(vdec_chn vd_chn, const vdec_chn_pool_s *pst_pool)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (pst_pool == NULL) {
		return DRV_ERR_VDEC_NULL_PTR;
	}

	if (vdec_handle->g_st_mod_param.en_vdec_vb_source != VB_SOURCE_USER) {
		DRV_VDEC_ERR("Not support en_vdec_vb_source:%d\n",
				 vdec_handle->g_st_mod_param.en_vdec_vb_source);
		return DRV_ERR_VDEC_NOT_SUPPORT;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];

	p_chn_handle->vb_pool = *pst_pool;
	p_chn_handle->b_has_vb_pool = true;
#ifdef H26X_DEC_ENABLE
	if (p_chn_handle->chn_attr.en_type == PT_H264 || p_chn_handle->chn_attr.en_type == PT_H265) {
		struct vb_info_s vb_info;

		vb_info.frame_buffer_vb_pool = pst_pool->h_pic_vb_pool;
		vb_info.vb_mode = vdec_handle->g_st_mod_param.en_vdec_vb_source;
		vdec_attach_vb(p_chn_handle->p_handle, vb_info);
	}
#endif
	return ret;
}

int drv_vdec_detach_vbpool(vdec_chn vd_chn)
{
	int ret = 0;
	vdec_chn_context *p_chn_handle = NULL;

	DRV_VDEC_API("\n");

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}

	if (vdec_handle->g_st_mod_param.en_vdec_vb_source != VB_SOURCE_USER) {
		DRV_VDEC_ERR("Invalid detachVb in ChnId[%d] VBSource:[%d]\n",
				 vd_chn, vdec_handle->g_st_mod_param.en_vdec_vb_source);
		return DRV_ERR_VDEC_NOT_SUPPORT;
	}

	p_chn_handle = vdec_handle->chn_handle[vd_chn];
	if (p_chn_handle->b_start_recv != 0) {
		DRV_VDEC_ERR("Cannot detach vdec vb before StopRecvStream\n");
		return DRV_ERR_VDEC_ERR_SEQ_OPER;
	}

	if (p_chn_handle->b_has_vb_pool == false) {
		DRV_VDEC_ERR("ChnId[%d] Null VB\n", vd_chn);
		return 0;

	} else {
		#ifdef USE_VB_POOL
		if (p_chn_handle->chn_attr.en_type == PT_H264 ||
			p_chn_handle->chn_attr.en_type == PT_H265) {
			DRV_VDEC_API("26x detach\n");
			if (p_chn_handle->b_has_vb_pool == true) {
				unsigned int i = 0;
				vb_blk blk;

				for (i = 0; i < p_chn_handle->frm_num; i++) {
					blk = vb_phys_addr2handle(
						p_chn_handle->frm_array[i].phy_addr);

					if (blk != VB_INVALID_HANDLE)
						vb_release_block(blk);
				}
			}
		}
		#endif
		p_chn_handle->b_has_vb_pool = false;
	}

	return 0;
}

int drv_vdec_set_mod_param(const vdec_mod_param_s *pst_mod_param)
{
	int ret = 0;

	if (pst_mod_param == NULL) {
		return DRV_ERR_VDEC_ILLEGAL_PARAM;
	}

	ret = vdec_mutex_lock(&g_vdec_handle_mutex,
					VDEC_DEFAULT_MUTEX_MODE, NULL);
	ret = check_timeout_and_busy(ret, __LINE__);
	if (ret != 0) {
		return ret;
	}
	osal_memcpy(&vdec_handle->g_st_mod_param, pst_mod_param,
		   sizeof(vdec_mod_param_s));
	vdec_mutex_unlock(&g_vdec_handle_mutex);

	return ret;
}

int drv_vdec_get_mod_param(vdec_mod_param_s *pst_mod_param)
{
	int ret = 0;

	if (pst_mod_param == NULL) {
		return DRV_ERR_VDEC_ILLEGAL_PARAM;
	}

	ret = vdec_mutex_lock(&g_vdec_handle_mutex,
					VDEC_DEFAULT_MUTEX_MODE, NULL);
	if (ret != 0) {
		if ((ret == OSAL_ETIME) || (ret == OSAL_EBUSY)) {
			DRV_VDEC_TRACE("mutex timeout and retry\n");
			return  DRV_ERR_VDEC_BUSY;
		}
		DRV_VDEC_ERR("vdec mutex error[%d]\n", ret);
		return DRV_ERR_VDEC_ERR_VDEC_MUTEX;
	}
	osal_memcpy(pst_mod_param, &vdec_handle->g_st_mod_param,
		   sizeof(vdec_mod_param_s));
	vdec_mutex_unlock(&g_vdec_handle_mutex);

	return ret;
}

int drv_vdec_frame_buffer_add_user(vdec_chn vd_chn, video_frame_info_s *pst_frm_info)
{

	int ret = 0;
#ifdef H26X_DEC_ENABLE
	vdec_chn_context *p_chn_handle;

	ret = check_vdec_chn_handle(vd_chn);
	if (ret != 0) {
		DRV_VDEC_ERR("check_chn_handle, %d\n", ret);
		return ret;
	}
	p_chn_handle = vdec_handle->chn_handle[vd_chn];
	return frame_bufer_add_user(p_chn_handle->p_handle, (uintptr_t)pst_frm_info->video_frame.private_data);
#endif
	return ret;
}
#endif
