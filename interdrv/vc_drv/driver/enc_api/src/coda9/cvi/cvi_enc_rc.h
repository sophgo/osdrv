#ifndef __CVI_ENC_RC_H__
#define __CVI_ENC_RC_H__

#include "../vpuapi/vpuapi.h"
#include "rcKernel/cvi_rc_kernel.h"
/* Include vc_cfg.h so the RC_MODE_CBR..RC_MODE_MAX enumerators are visible.
 * vc_cfg.h defines enum RC_MODE (guarded by ENC_CFG_H__); we alias RC_MODE to
 * it below. */
#include "vc_cfg.h"

/* RC_MODE is defined by vc_cfg.h (enum RC_MODE). Coda9 code uses the RC_MODE
 * typedef name; alias it to the common enum so both names refer to the same
 * type and the enumerators are defined exactly once. */
#ifndef RC_MODE_TYPEDEF_DEFINED
#define RC_MODE_TYPEDEF_DEFINED
typedef enum RC_MODE RC_MODE;
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifndef AVBR_MAX_BITRATE_WIN
#define AVBR_MAX_BITRATE_WIN 20
#endif
#ifndef MOT_LV_DEFAULT
#define MOT_LV_DEFAULT 32
#endif
#ifndef MOT_LOWER_THR
#define MOT_LOWER_THR 64
#endif
#ifndef MAX_MOTION_CHECK_WIN
#define MAX_MOTION_CHECK_WIN 5
#endif

typedef enum { STEADY = 0, UNSTABLE = 1, RECOVERY = 2 } eRcState;

typedef enum {
	E_BITRATE = 0,
	E_FRAMERATE = 1,
} eRcParam;

typedef struct _stRQModel_ {
	int picPelNum;
	int lastQ;
	float alpha;
	float beta;
	float alphaStep;
	float betaStep;
} stRQModel;

typedef struct _stRcInfo_ {
	int frameIdx;
	int numOfPixel;
	int rcEnable;
	int targetBitrate;
	int picAvgBit;
	int maximumBitrate; // VBR, AVBR
	int bitrateBuffer;
	int frameSkipBufThr;
	int frameSkipCnt;
	int contiSkipNum;
	int skipPicture;

	int convergStateBufThr;
	int ConvergenceState;
	int codec;
	int rcMode; // 0:CBR, 1:VBR, 2:AVBR, 5:QpMap, 6:UBR
	int picIMinQp;
	int picIMaxQp;
	int picPMinQp;
	int picPMaxQp;
	int picMinMaxQpClipRange;
	int lastPicQp;
	eRcState rcState;
	int framerate;
	// AVBR
	int bitrateChangePeriod;
	int periodMotionLv;
	int lastPeriodMotionLv;
	int periodMotionLvRaw;
	int lastMinPercent;
	int avbrContiSkipNum;
	int picMotionLvWindow[AVBR_MAX_BITRATE_WIN];
	int avbrLastPeriodBitrate;
	BOOL avbrChangeBrEn;
	BOOL isLastPicI;
	int avbrChangeValidCnt;
	int qDelta;
	int picDciLvWindow[AVBR_MAX_BITRATE_WIN];
	int periodDciLv;
	int lastPeriodDciLv;
	// maxIprop
	int maxIPicBit;
	stRQModel IntraRqMdl;
	BOOL isReEncodeIdr;
	int s32SuperFrmBitsThr;
	BOOL bTestUbrEn;
	int s32HrdBufLevel;

	stRcKernelInfo rcKerInfo;
	stRcKernelPicOut rcPicOut;
	bool cviRcEn;
	bool svcEnable;

	int lastMotionLevels[MAX_MOTION_CHECK_WIN];
	int resetCtuLevelRC;
} stRcInfo;

#ifdef __cplusplus
}
#endif /* __cplusplus */

void cviEncRc_Open(stRcInfo *pRcInfo, EncOpenParam *pEncOP);
void cviEncRc_RcKernelEstimatePic(stRcInfo *pRcInfo, EncParam *pEncParam, int frameIdx);
void cviEncRc_UpdatePicInfo(stRcInfo *pRcInfo, EncOutputInfo *pEncOutInfo);
void cviEncRc_UpdateFrameSkipSetting(stRcInfo *pRcInfo, int frmLostOpen,
				     int encFrmGaps, int frmLostBpsThr);
int cviEncRc_ChkFrameSkipByBitrate(stRcInfo *pRcInfo, int isIFrame);
BOOL cviEncRc_StateCheck(stRcInfo *pRcInfo, BOOL detect);
BOOL cviEnc_Avbr_PicCtrl(stRcInfo *pRcInfo, EncOpenParam *pEncOP, int frameIdx);
BOOL cviEncRc_Avbr_CheckFrameSkip(stRcInfo *pRcInfo, EncOpenParam *pEncOP,
				  int isIFrame);
int cviEncRc_Avbr_GetQpDelta(stRcInfo *pRcInfo, EncOpenParam *pEncOP);

int cviEncRc_GetParam(stRcInfo *pRcInfo, eRcParam eParam);
int cviEncRc_SetParam(stRcInfo *pRcInfo, EncOpenParam *pEncOP, eRcParam eParam);

#endif
