/*
 * Copyright Cvitek Technologies Inc.
 *
 * Created Time: May, 2020
 */

#ifndef __CVI_ENC_INTERNAL_H__
#define __CVI_ENC_INTERNAL_H__

#include "cvitest_internal.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define VC_FAB_MMU_CTRL			0x40
#define H265_MAP_REG_OFFSET		0x200
/* Address-remap page-table state toggles between exactly two logical FBs. */
#define CVI_ADDR_REMAP_LOGICAL_FB_COUNT	2

typedef struct _CviAddrRemapLayout {
	int mode;
	int numExtraLine;
	int pageSizeSel;
	int pageSizeInBit;
	int pageSize;
	int framebufStride;
	int frameBufSize;
	int compSize[AR_COMP_MAX];
	int compSizeInPage[AR_COMP_MAX];
	int extraSizeInPage[AR_COMP_MAX];
	int numFramePage[AR_COMP_MAX];
	int numVirPageInFbs[AR_COMP_MAX];
	int numPhyPageInFbs[AR_COMP_MAX];
	int frameEntries;
	int extraEntries;
	int totalEntries;
	int totalAllocSize;
} CviAddrRemapLayout;

// cvi_enc_internal.c
int cviCheckIdrPeriod(stTestEncoder *pTestEnc);
int cviEncode264Header(stTestEncoder *pTestEnc);
int cviEncode265Header(stTestEncoder *pTestEnc);
int cviInsertUserData(stTestEncoder *pTestEnc);
int cviPutEsInPack(stTestEncoder *pTestEnc, PhysicalAddress paBsBufStart,
		   PhysicalAddress paBsBufEnd, Uint32 esSize, Int32 cviNalType);
void cviPrintRc(stTestEncoder *pTestEnc);
int cviSetupPicConfig(stTestEncoder *pTestEnc);
int cviCalcAddrRemapLayout(stTestEncoder *pTestEnc,
			   CviAddrRemapLayout *layout);
int cviInitAddrRemap(stTestEncoder *pTestEnc);

// coda9.c / wave4.c
int cviInitAddrRemapFb(CodecInst *pCodecInst);
void cviSetApiMode(EncHandle pHandle, int cviApiMode);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif
