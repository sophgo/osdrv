#ifndef __CODA9_TYPE_MAP_H__
#define __CODA9_TYPE_MAP_H__

#include "vc_cfg.h"
#include "vputypes.h"

#ifdef ENABLE_CODA988_ENC

struct init_enc_cfg_s;
struct enc_one_pic_cfg_s;
struct venc_strm_info_s;

/* coda9_enc_adapter.h provides cviInitEncConfig (guarded against
 * cvi_h265_interface.h double-define) and cviVEncStreamInfo
 * forward declaration. cviEncOnePicCfg is duplicated here with
 * its own guard because it's not in the adapter header. */
#include "coda9_enc_adapter.h"

#ifndef _cviEncOnePicCfg_
#define _cviEncOnePicCfg_
typedef struct _cviEncOnePicCfg_ {
	void *addrY;
	void *addrCb;
	void *addrCr;
	PhysicalAddress phyAddrY;
	PhysicalAddress phyAddrCb;
	PhysicalAddress phyAddrCr;
	int stride;
	int cbcrInterleave;
	int nv21;
	int picMotionLevel;
	int picDciLv;
	unsigned char *picMotionMap;
	int picMotionMapSize;
	CVI_U64 u64Pts;
} cviEncOnePicCfg;
#endif

/* init_enc_cfg_s -> cviInitEncConfig */
void coda9_map_init_enc_cfg(const struct init_enc_cfg_s *vc_cfg, cviInitEncConfig *cvi_cfg);

/* enc_one_pic_cfg_s -> cviEncOnePicCfg */
void coda9_map_enc_one_pic_cfg(const struct enc_one_pic_cfg_s *vc_cfg, cviEncOnePicCfg *cvi_cfg);

/* cviVEncStreamInfo -> venc_strm_info_s */
void coda9_map_stream_info_to_vc(const cviVEncStreamInfo *cvi_info, struct venc_strm_info_s *vc_info);

/* vc_drv ioctl op -> coda988 ioctl op */
int coda9_map_ioctl_op(int vc_op);

#endif /* ENABLE_CODA988_ENC */
#endif /* __CODA9_TYPE_MAP_H__ */