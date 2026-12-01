/*
 * Copyright Cvitek Technologies Inc.
 *
 * Created Time: May, 2020
 */
#ifndef PLATFORM_ALIOS
#include <linux/string.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/of_device.h>
#include <linux/poll.h>
#include <linux/io.h>
#include <linux/types.h>
#include <linux/version.h>
#include <linux/delay.h>
#include <linux/dma-buf.h>
#include <asm/cacheflush.h>
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
#include <linux/dma-map-ops.h>
#endif
#else
#include <stdio.h>
#include <string.h>
#endif
#include "coda9_vpu_bridge.h"
#include "cvi_enc_internal.h"
#include "main_enc_cvitest.h"

#include "cvi_vcodec_lib.h"
#include "module_common.h"
#include "vdi.h"


#define ROUND_UP_N_BIT(val, bit)	((((val) + (1 << (bit)) - 1) >> (bit)) << (bit))

static unsigned int coda9_addr_remap_page_size;
static unsigned int coda9_addr_remap_frame_entries;
static unsigned int coda9_addr_remap_extra_entries;
static unsigned int coda9_addr_remap_total_entries;
module_param_named(coda9_addr_remap_page_size,
		   coda9_addr_remap_page_size, uint, 0444);
module_param_named(coda9_addr_remap_frame_entries,
		   coda9_addr_remap_frame_entries, uint, 0444);
module_param_named(coda9_addr_remap_extra_entries,
		   coda9_addr_remap_extra_entries, uint, 0444);
module_param_named(coda9_addr_remap_total_entries,
		   coda9_addr_remap_total_entries, uint, 0444);

static int cviInitPageTable(stTestEncoder *pTestEnc, int comp, Uint32 startAddr);
static int cviConfigPageTable(CodecInst *pCodecInst);
static int cviFindWriteEntry(CodecInst *pCodecInst, int comp);
static int cviConfigPageTableEntry(CodecInst *pCodecInst, int comp);
#ifndef G_TEST
static void cviPrintPageTable(CodecInst *pCodecInst);
#endif

#ifdef SUPPORT_DONT_READ_STREAM
static int updateBitstream(vpu_buffer_t *vb, Int32 size)
{
	int status = TRUE;

	if (size > vb->size) {
		CVI_VC_ERR("bitstream buffer is not enough, size = 0x%X, bitstream size = 0x%X!\n",
			   size, vb->size);
		return FALSE;
	}

	{
		unsigned char *ptr;
		int len, idx;

		ptr = (unsigned char *)(vb->phys_addr + size);
		len = size;
		size = (size + 16) & 0xfffffff0;
		len = size - len;

		for (idx = 0; idx < len; idx++, ptr++)
			*ptr = 0x0;
	}

	vb->phys_addr += size;
	vb->size -= size;

	CVI_VC_BS("vb, phys_addr = 0x%llX, size = 0x%X\n",
		  (unsigned long long)vb->phys_addr, vb->size);
	return status;
}
#endif

static int cviEncode265HeaderByType(stTestEncoder *pTestEnc,
				    HevcHeaderType enType)
{
	int ret = TRUE;
	enum NAL_TYPE nal_type;
	int nalIdx = 0;
#if CACHE_ENCODE_HEADER
	stPack *pPack;
	stStreamPack *psp = &pTestEnc->streamPack;
	Uint8 *pSpsBuf = NULL;
#endif

	switch (enType) {
	case CODEOPT_ENC_VPS:
		nal_type = NAL_VPS;
		nalIdx = 0;
		CVI_VC_FLOW("VPS\n");
		break;
	case CODEOPT_ENC_SPS:
		nal_type = NAL_SPS;
		nalIdx = 1;
		CVI_VC_FLOW("SPS\n");
		break;
	case CODEOPT_ENC_PPS:
		nal_type = NAL_PPS;
		nalIdx = 2;
		CVI_VC_FLOW("PPS\n");
	break;
	default:
		CVI_VC_ERR("unknown H265 header type %d\n", enType);
		return FALSE;
	}

	do {
		if (pTestEnc->encOP.ringBufferEnable == TRUE) {
			VPU_EncSetWrPtr(pTestEnc->handle,
					pTestEnc->encOP.bitstreamBuffer, 1);
		} else {
			pTestEnc->encHeaderParam.buf =
				pTestEnc->encOP.bitstreamBuffer;
			pTestEnc->encHeaderParam.size =
				pTestEnc->encOP.bitstreamBufferSize;
		}

	#if CACHE_ENCODE_HEADER
		if (pTestEnc->bEncHeader == 1) {
			MUTEX_LOCK(&psp->packMutex);
			if (psp->totalPacks >= MAX_NUM_PACKS) {
				CVI_VC_ERR("hevc cache header droped, type:%d, totalpacks:%d\n",
					nal_type, psp->totalPacks);
				MUTEX_UNLOCK(&psp->packMutex);
				return TRUE;
			}

			pPack = &psp->pack[psp->totalPacks];
			pPack->len = pTestEnc->headerBackup[nalIdx].size;
			pPack->addr = pTestEnc->headerBackup[nalIdx].pBuf;
			pPack->u64PhyAddr = pTestEnc->headerBackup[nalIdx].buf;
			pPack->cviNalType = nal_type;
			pPack->need_free = 0;
			pPack->u64PTS = pTestEnc->u64Pts;

			// sps maybe realloc mem for vui info later
			if (enType == CODEOPT_ENC_SPS) {
				pSpsBuf = (Uint8 *)osal_kmalloc(pPack->len, OSAL_GFP_KERNEL);
				memcpy(pSpsBuf, pPack->addr, pPack->len);
				pPack->addr = pSpsBuf;
				pPack->u64PhyAddr = virt_to_phys(pSpsBuf);
				pPack->need_free = 1;
			}

			psp->totalPacks++;
			MUTEX_UNLOCK(&psp->packMutex);
			return TRUE;
		}
	#endif

		pTestEnc->encHeaderParam.headerType = enType;
		ret = VPU_EncGiveCommand(pTestEnc->handle, ENC_PUT_VIDEO_HEADER,
					 &pTestEnc->encHeaderParam);
		if (ret != RETCODE_SUCCESS) {
			CVI_VC_ERR(
				"VPU_EncGiveCommand(ENC_PUT_VIDEO_HEADER) for H265 header type %d failed. Error 0x%x\n",
				enType, ret);
			ret = FALSE;
			break;
		}

		if (pTestEnc->encHeaderParam.size == 0) {
			CVI_VC_ERR("encHeaderParam.size=0\n");
			ret = FALSE;
			break;
		}

#ifdef SUPPORT_DONT_READ_STREAM
		ret = updateBitstream(&pTestEnc->vbStream[0],
				      pTestEnc->encHeaderParam.size);
#else
		if (pTestEnc->encConfig.cviApiMode == API_MODE_SDK) {
		ret = cviPutEsInPack(
			pTestEnc, pTestEnc->encHeaderParam.buf,
			pTestEnc->encHeaderParam.buf + pTestEnc->encHeaderParam.size,
			pTestEnc->encHeaderParam.size, nal_type);
		}
#ifdef VC_DRIVER_TEST
		else {
			ret = BitstreamReader_Act(
				pTestEnc->bsReader,
				pTestEnc->encHeaderParam.buf,
				pTestEnc->encOP.bitstreamBufferSize,
				pTestEnc->encHeaderParam.size,
				pTestEnc->comparatorBitStream);
		}
#endif

#if CACHE_ENCODE_HEADER
		if (pTestEnc->bEncHeader == 0) {
			pPack = &psp->pack[nalIdx];
			pTestEnc->headerBackup[nalIdx].size = pPack->len;
			pTestEnc->headerBackup[nalIdx].pBuf = (Uint8 *)osal_kmalloc(pPack->len, OSAL_GFP_KERNEL);
			pTestEnc->headerBackup[nalIdx].buf = virt_to_phys(pTestEnc->headerBackup[nalIdx].pBuf);
			memcpy(pTestEnc->headerBackup[nalIdx].pBuf, pPack->addr, pPack->len);
		}
#endif

		CVI_VC_BS("encHeaderParam.buf = 0x%llX, size = 0x%zx\n",
			  pTestEnc->encHeaderParam.buf,
			  pTestEnc->encHeaderParam.size);
#endif
	} while (0);

#if CACHE_ENCODE_HEADER
	if (enType == CODEOPT_ENC_PPS)
		pTestEnc->bEncHeader = 1;
#endif

	return ret;
}

int cviCheckIdrPeriod(stTestEncoder *pTestEnc)
{
	EncOpenParam *pEncOP = &pTestEnc->encOP;
	EncParam *pEncParam = &pTestEnc->encParam;
	int isIframe, nthIframe;

	CVI_VC_TRACE("gopSize = %d, frameIdx = %d\n", pEncOP->gopSize,
		     pTestEnc->frameIdx);

	if (pTestEnc->frameIdx == 0) {
		pEncParam->is_i_period = TRUE;
		return TRUE;
	} else if (pEncOP->gopSize == 0) {
		pEncParam->is_i_period = FALSE;
		return FALSE;
	}
	isIframe = ((pTestEnc->frameIdx % pEncOP->gopSize) == 0);
	nthIframe = (pTestEnc->frameIdx / pEncOP->gopSize);

	CVI_VC_RC(
		"gopSize = %d, idrInterval = %d, isIframe = %d, nthIframe = %d\n",
		pEncOP->gopSize, pEncOP->idrInterval, isIframe, nthIframe);

	pEncParam->is_i_period = isIframe;
	if (isIframe) {
		if (pEncOP->idrInterval) {
			if ((nthIframe % pEncOP->idrInterval) == 0) {
				CVI_VC_TRACE("IDR_DIAG: cviCheckIdrPeriod frame=%u gop=%u idrInterval=%u nthI=%u -> IDR TRUE\n",
					pTestEnc->frameIdx, pEncOP->gopSize, pEncOP->idrInterval, nthIframe);
				return TRUE;
			}
		} else {
			return FALSE;
		}
	}
	return FALSE;
}

#if CACHE_ENCODE_HEADER && !defined(SUPPORT_DONT_READ_STREAM)
static void cviBackupEncodeHeader(stTestEncoder *pTestEnc, int cacheIdx)
{
	stStreamPack *psp = &pTestEnc->streamPack;
	int totalPaks = psp->totalPacks;
	stPack *pPack = NULL;

	if (totalPaks >= 1) {
		pPack = &psp->pack[totalPaks-1];
		pTestEnc->headerBackup[cacheIdx].size = pPack->len;
		pTestEnc->headerBackup[cacheIdx].pBuf = (Uint8 *)osal_kmalloc(pPack->len, OSAL_GFP_KERNEL);
		pTestEnc->headerBackup[cacheIdx].buf = virt_to_phys(pTestEnc->headerBackup[cacheIdx].pBuf);
		memcpy(pTestEnc->headerBackup[cacheIdx].pBuf, pPack->addr, pPack->len);
	}
}
#endif

int cviEncode264Header(stTestEncoder *pTestEnc)
{
	EncOpenParam *pEncOP = &pTestEnc->encOP;
	int ret = TRUE;
	int i;
#if CACHE_ENCODE_HEADER && !defined(SUPPORT_DONT_READ_STREAM)
	int cacheIdx = 0;	// 0: sei; 1:sps; 2:sps mvc; 3:pps; 4:pps mvc
	int nalType;
	stStreamPack *psp = &pTestEnc->streamPack;
	stPack *pPack = NULL;
	Uint8 *pSpsBuf = NULL;

	if (pTestEnc->bEncHeader == 1) {
		for (cacheIdx = 0; cacheIdx < 8; ++cacheIdx) {
			if (pTestEnc->headerBackup[cacheIdx].size) {
				switch (cacheIdx) {
				case 0:
					nalType = NAL_SEI;
					break;
				case 1:
				case 2:
					nalType = NAL_SPS;
					break;
				case 3:
				case 4:
					nalType = NAL_PPS;
					break;
				default:
					CVI_VC_ERR("unknown H264 header type %d\n", cacheIdx);
					continue;
				}

				MUTEX_LOCK(&psp->packMutex);
				if (psp->totalPacks >= MAX_NUM_PACKS) {
					CVI_VC_ERR("avc cache header droped, type:%d, totalpacks:%d\n",
						nalType, psp->totalPacks);
					MUTEX_UNLOCK(&psp->packMutex);
					return TRUE;
				}

				pPack = &psp->pack[psp->totalPacks];
				pPack->len = pTestEnc->headerBackup[cacheIdx].size;
				pPack->addr = pTestEnc->headerBackup[cacheIdx].pBuf;
				pPack->u64PhyAddr = pTestEnc->headerBackup[cacheIdx].buf;
				pPack->cviNalType = nalType;
				pPack->need_free = 0;
				pPack->u64PTS = pTestEnc->u64Pts;
				pPack->bUsed = CVI_TRUE;

				// sps maybe realloc mem for vui info later
				if (nalType == NAL_SPS) {
					pSpsBuf = (Uint8 *)osal_kmalloc(pPack->len, OSAL_GFP_KERNEL);
					memcpy(pSpsBuf, pPack->addr, pPack->len);
					pPack->addr = pSpsBuf;
					pPack->u64PhyAddr = virt_to_phys(pSpsBuf);
					pPack->need_free = 1;
				}

				psp->totalPacks++;
				MUTEX_UNLOCK(&psp->packMutex);
			}
		}
		return TRUE;
	}
#endif
	CVI_VC_TRACE("CODA9_HEADER_FLOW: enter api=%d ring=%d mvc=%d svc=%d pps=%d\n",
		pTestEnc->encConfig.cviApiMode, pEncOP->ringBufferEnable,
		pEncOP->EncStdParam.avcParam.mvcExtension,
		pEncOP->EncStdParam.avcParam.svcExtension,
		pEncOP->EncStdParam.avcParam.ppsNum);

	do {
		pTestEnc->encHeaderParam.zeroPaddingEnable = 0;

		if (pEncOP->EncStdParam.avcParam.mvcExtension &&
		    pEncOP->EncStdParam.avcParam.parasetRefreshEn)
			break;

		if (pTestEnc->handle->CodecInfo->encInfo.max_temporal_id) {
			pTestEnc->encHeaderParam.headerType = SVC_RBSP_SEI;
			if (pEncOP->ringBufferEnable == FALSE) {
				pTestEnc->encHeaderParam.buf =
					pTestEnc->vbStream[0].phys_addr;
			}
			pTestEnc->encHeaderParam.size =
				pTestEnc->vbStream[0].size;

			ret = VPU_EncGiveCommand(
				     pTestEnc->handle, ENC_PUT_VIDEO_HEADER,
				     &pTestEnc->encHeaderParam);
			if (ret == RETCODE_SUCCESS) {
				ret = TRUE;
			} else {
				CVI_VC_ERR(
					"VPU_EncGiveCommand ( ENC_PUT_VIDEO_HEADER ) for SPS_RBSP failed Error code is 0x%x\n",
					ret);
				ret = FALSE;
				break;
			}

			if (pEncOP->ringBufferEnable == FALSE) {
#ifdef SUPPORT_DONT_READ_STREAM
				CVI_VC_TRACE("CODA9_HEADER_FLOW: SVC-SEI advance buffer size=0x%zx\n",
					pTestEnc->encHeaderParam.size);
				ret = updateBitstream(&pTestEnc->vbStream[0],
						      pTestEnc->encHeaderParam.size);
#else
				if (pTestEnc->encConfig.cviApiMode == API_MODE_SDK) {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before SVC-SEI pack size=0x%zx\n",
						pTestEnc->encHeaderParam.size);
					ret = cviPutEsInPack(
						pTestEnc,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						NAL_SEI);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after SVC-SEI pack ret=%d\n",
						ret);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before SVC-SEI backup\n");
					cviBackupEncodeHeader(pTestEnc, 0);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after SVC-SEI backup\n");
				}
			#ifdef VC_DRIVER_TEST
				else {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before SVC-SEI reader\n");
					ret = BitstreamReader_Act(
						pTestEnc->bsReader,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						0,
						pTestEnc->comparatorBitStream);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after SVC-SEI reader ret=%d\n",
						ret);
				}
#endif
				if (ret == FALSE) {
					CVI_VC_ERR("\n");
					break;
				}
#endif
			}
		}

		CVI_VC_FLOW("SPS\n");
		pTestEnc->encHeaderParam.headerType = SPS_RBSP;
		if (pEncOP->ringBufferEnable == FALSE) {
			pTestEnc->encHeaderParam.buf =
				pTestEnc->vbStream[0].phys_addr;
		}
		pTestEnc->encHeaderParam.size = pTestEnc->vbStream[0].size;

		ret = VPU_EncGiveCommand(
			     pTestEnc->handle, ENC_PUT_VIDEO_HEADER,
			     &pTestEnc->encHeaderParam);
		CVI_VC_TRACE("CODA9_HEADER_FLOW: SPS command returned ret=%d size=0x%zx\n",
			ret, pTestEnc->encHeaderParam.size);
		if (ret == RETCODE_SUCCESS) {
			ret = TRUE;
		} else {
			CVI_VC_ERR(
				"VPU_EncGiveCommand ( ENC_PUT_VIDEO_HEADER ) for SPS_RBSP failed Error code is 0x%x\n",
				ret);
			ret = FALSE;
			break;
		}

		CVI_VC_TRACE("CODA9_HEADER_FLOW: SPS post api=%d ring=%d reader=%p\n",
			pTestEnc->encConfig.cviApiMode,
			pEncOP->ringBufferEnable, pTestEnc->bsReader);
		if (pEncOP->ringBufferEnable == FALSE) {
#ifdef SUPPORT_DONT_READ_STREAM
			CVI_VC_TRACE("CODA9_HEADER_FLOW: advance buffer after SPS size=0x%zx base=0x%llx\n",
				pTestEnc->encHeaderParam.size,
				(unsigned long long)pTestEnc->vbStream[0].phys_addr);
			ret = updateBitstream(&pTestEnc->vbStream[0],
					      pTestEnc->encHeaderParam.size);
			CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS buffer advance ret=%d base=0x%llx remaining=0x%x\n",
				ret,
				(unsigned long long)pTestEnc->vbStream[0].phys_addr,
				pTestEnc->vbStream[0].size);
#else
			if (pTestEnc->encConfig.cviApiMode == API_MODE_SDK) {
				CVI_VC_TRACE("CODA9_HEADER_FLOW: before SPS pack size=0x%zx\n",
					pTestEnc->encHeaderParam.size);
				ret = cviPutEsInPack(
					pTestEnc, pTestEnc->encHeaderParam.buf,
					pTestEnc->encHeaderParam.buf,
					pTestEnc->encHeaderParam.size, NAL_SPS);
				CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS pack ret=%d\n", ret);
				CVI_VC_TRACE("CODA9_HEADER_FLOW: before SPS backup\n");
				cviBackupEncodeHeader(pTestEnc, 1);
				CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS backup\n");
			}
		#ifdef VC_DRIVER_TEST
			else {
				CVI_VC_TRACE("CODA9_HEADER_FLOW: before SPS BitstreamReader_Act buf=0x%llx size=0x%zx\n",
					(unsigned long long)pTestEnc->encHeaderParam.buf,
					pTestEnc->encHeaderParam.size);
				ret = BitstreamReader_Act(
					pTestEnc->bsReader,
					pTestEnc->encHeaderParam.buf,
					pTestEnc->encHeaderParam.size, 0,
					pTestEnc->comparatorBitStream);
				CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS BitstreamReader_Act ret=%d\n",
					ret);
			}
		#endif
			if (ret == FALSE) {
				CVI_VC_ERR("\n");
				break;
			}
#endif
		} else {
			CVI_VC_TRACE("CODA9_HEADER_FLOW: SPS reader skipped ringbuffer=1\n");
		}
		CVI_VC_TRACE("CODA9_HEADER_FLOW: SPS post-processing complete\n");

		if (pEncOP->EncStdParam.avcParam.mvcExtension == TRUE) {
			if (pEncOP->ringBufferEnable == 0)
				pTestEnc->encHeaderParam.buf =
					pTestEnc->vbStream[0].phys_addr;

			pTestEnc->encHeaderParam.headerType = SPS_RBSP_MVC;
			pTestEnc->encHeaderParam.size =
				pTestEnc->vbStream[0].size;
			ret = VPU_EncGiveCommand(pTestEnc->handle,
						 ENC_PUT_VIDEO_HEADER,
						 &pTestEnc->encHeaderParam);
			if (ret == RETCODE_SUCCESS) {
				CVI_VC_TRACE("CODA9_HEADER_FLOW: SPS MVC command done size=0x%zx\n",
					pTestEnc->encHeaderParam.size);
				ret = TRUE;
			} else {
				CVI_VC_ERR(
					"VPU_EncGiveCommand ( ENC_PUT_VIDEO_HEADER ) for SPS_RBSP_MVC failed Error code is 0x%x\n",
					ret);
				ret = FALSE;
				break;
			}
			if (pEncOP->ringBufferEnable == FALSE) {
#ifdef SUPPORT_DONT_READ_STREAM
				ret = updateBitstream(&pTestEnc->vbStream[0],
						      pTestEnc->encHeaderParam.size);
#else
				if (pTestEnc->encConfig.cviApiMode == API_MODE_SDK) {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before SPS MVC pack\n");
					ret = cviPutEsInPack(
						pTestEnc,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						NAL_SPS);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS MVC pack ret=%d\n",
						ret);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before SPS MVC backup\n");
					cviBackupEncodeHeader(pTestEnc, 2);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS MVC backup\n");
				}
			#ifdef VC_DRIVER_TEST
				else {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before SPS MVC reader\n");
					ret = BitstreamReader_Act(
						pTestEnc->bsReader,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						0,
						pTestEnc->comparatorBitStream);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after SPS MVC reader ret=%d\n",
						ret);
				}
			#endif
				if (ret == FALSE) {
					CVI_VC_ERR("\n");
					break;
				}
#endif
			}
		}

		CVI_VC_FLOW("PPS, ppsNum = %d\n",
			    pEncOP->EncStdParam.avcParam.ppsNum);
		CVI_VC_TRACE("CODA9_HEADER_FLOW: entering PPS loop count=%d\n",
			pEncOP->EncStdParam.avcParam.ppsNum);
		pTestEnc->encHeaderParam.headerType = PPS_RBSP;
		for (i = 0; i < pEncOP->EncStdParam.avcParam.ppsNum; i++) {
			if (pEncOP->ringBufferEnable == FALSE) {
				pTestEnc->encHeaderParam.buf =
					pTestEnc->vbStream[0].phys_addr;
				pTestEnc->encHeaderParam.pBuf =
					(BYTE *)pTestEnc->vbStream[0].virt_addr;
			}
			pTestEnc->encHeaderParam.size =
				pTestEnc->vbStream[0].size;
			CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS command index=%d buf=0x%llx size=0x%zx\n",
				i, (unsigned long long)pTestEnc->encHeaderParam.buf,
				pTestEnc->encHeaderParam.size);
			ret = VPU_EncGiveCommand(pTestEnc->handle,
						 ENC_PUT_VIDEO_HEADER,
						 &pTestEnc->encHeaderParam);
			CVI_VC_TRACE("CODA9_HEADER_FLOW: PPS command returned index=%d ret=%d size=0x%zx\n",
				i, ret, pTestEnc->encHeaderParam.size);
			if (ret == RETCODE_SUCCESS) {
				ret = TRUE;
			} else {
				CVI_VC_ERR(
					"VPU_EncGiveCommand ( ENC_PUT_VIDEO_HEADER ) for PPS_RBSP failed Error code is 0x%x\n",
					ret);
				ret = FALSE;
				break;
			}
			if (pEncOP->ringBufferEnable == FALSE) {
#ifdef SUPPORT_DONT_READ_STREAM
				ret = updateBitstream(&pTestEnc->vbStream[0],
						      pTestEnc->encHeaderParam.size);
#else
				if (pTestEnc->encConfig.cviApiMode ==
				    API_MODE_SDK) {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS pack index=%d size=0x%zx\n",
						i, pTestEnc->encHeaderParam.size);
					ret = cviPutEsInPack(
						pTestEnc,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						NAL_PPS);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after PPS pack index=%d ret=%d\n",
						i, ret);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS backup index=%d\n", i);
					cviBackupEncodeHeader(pTestEnc, 3);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after PPS backup index=%d\n", i);
				}
			#ifdef VC_DRIVER_TEST
				else {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS reader index=%d\n", i);
					ret = BitstreamReader_Act(
						pTestEnc->bsReader,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						0,
						pTestEnc->comparatorBitStream);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after PPS reader index=%d ret=%d\n",
						i, ret);
				}
			#endif
				if (ret == FALSE) {
					CVI_VC_ERR("\n");
					break;
				}
#endif
			}
		}

		CVI_VC_TRACE("\n");

		if (pEncOP->EncStdParam.avcParam.mvcExtension) {
			pTestEnc->encHeaderParam.headerType = PPS_RBSP_MVC;
			pTestEnc->encHeaderParam.size =
				pTestEnc->vbStream[0].size;
			ret = VPU_EncGiveCommand(
				     pTestEnc->handle, ENC_PUT_VIDEO_HEADER,
				     &pTestEnc->encHeaderParam);
			if (ret == RETCODE_SUCCESS) {
				CVI_VC_TRACE("CODA9_HEADER_FLOW: PPS MVC command done size=0x%zx\n",
					pTestEnc->encHeaderParam.size);
				ret = TRUE;
			} else {
				CVI_VC_ERR(
					"VPU_EncGiveCommand ( ENC_PUT_VIDEO_HEADER ) for PPS_RBSP_MVC failed Error code is 0x%x\n",
					ret);
				ret = FALSE;
				break;
			}
			if (pEncOP->ringBufferEnable == FALSE) {
#ifdef SUPPORT_DONT_READ_STREAM
				ret = updateBitstream(&pTestEnc->vbStream[0],
						      pTestEnc->encHeaderParam.size);
#else
				if (pTestEnc->encConfig.cviApiMode ==
				    API_MODE_SDK) {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS MVC pack\n");
					ret = cviPutEsInPack(
						pTestEnc,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						NAL_PPS);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after PPS MVC pack ret=%d\n",
						ret);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS MVC backup\n");
					cviBackupEncodeHeader(pTestEnc, 4);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after PPS MVC backup\n");
				}
			#ifdef VC_DRIVER_TEST
				else {
					CVI_VC_TRACE("CODA9_HEADER_FLOW: before PPS MVC reader\n");
					ret = BitstreamReader_Act(
						pTestEnc->bsReader,
						pTestEnc->encHeaderParam.buf,
						pTestEnc->encHeaderParam.size,
						0,
						pTestEnc->comparatorBitStream);
					CVI_VC_TRACE("CODA9_HEADER_FLOW: after PPS MVC reader ret=%d\n",
						ret);
				}
			#endif
				if (ret == FALSE) {
					CVI_VC_ERR("\n");
					break;
				}
#endif
			}
		}

		CVI_VC_TRACE("\n");

	} while (0);

#if CACHE_ENCODE_HEADER && !defined(SUPPORT_DONT_READ_STREAM)
	if (pTestEnc->bEncHeader == 0) {
		pTestEnc->bEncHeader = 1;
	}
#endif
	CVI_VC_TRACE("\n");

	CVI_VC_TRACE("CODA9_HEADER_FLOW: cviEncode264Header returning ret=%d\n",
		ret);
	return ret;
}

int cviEncode265Header(stTestEncoder *pTestEnc)
{
	int ret = TRUE;

	do {
		ret = cviEncode265HeaderByType(pTestEnc, CODEOPT_ENC_VPS);
		if (ret == FALSE)
			break;

		ret = cviEncode265HeaderByType(pTestEnc, CODEOPT_ENC_SPS);
		if (ret == FALSE)
			break;

		ret = cviEncode265HeaderByType(pTestEnc, CODEOPT_ENC_PPS);
		if (ret == FALSE)
			break;
	} while (0);

	CVI_VC_TRACE("\n");

	return ret;
}

static int cviInsertOneUserDataSegment(stStreamPack *psp, Uint8 *pUserData,
				       Uint32 userDataLen)
{
	stPack *pPack;
	Uint8 *pBuffer;

	MUTEX_LOCK(&psp->packMutex);
	if (psp->totalPacks >= MAX_NUM_PACKS) {
		CVI_VC_ERR("totalPacks (%d) >= MAX_NUM_PACKS\n",
			   psp->totalPacks);
		MUTEX_UNLOCK(&psp->packMutex);
		return FALSE;
	}
	MUTEX_UNLOCK(&psp->packMutex);

	pBuffer = (Uint8 *)osal_kmalloc(userDataLen, OSAL_GFP_KERNEL);
	if (pBuffer == NULL) {
		CVI_VC_ERR("out of memory\n");
		return FALSE;
	}

	memcpy(pBuffer, pUserData, userDataLen);

	MUTEX_LOCK(&psp->packMutex);
	pPack = &psp->pack[psp->totalPacks++];
	pPack->addr = pBuffer;
	pPack->len = userDataLen;
	pPack->cviNalType = NAL_SEI;
	pPack->need_free = TRUE;
	pPack->u64PhyAddr = virt_to_phys(pBuffer);
	/* The adapter only forwards packs marked valid (see cviPutEsInPack);
	 * without this the SEI user-data pack is silently skipped in
	 * coda9_enc_dev_get_stream() and never reaches the output queue. */
	pPack->bUsed = CVI_TRUE;
	vdi_flush_ion_cache(pPack->u64PhyAddr, pBuffer, userDataLen);
	MUTEX_UNLOCK(&psp->packMutex);

	return TRUE;
}

int cviInsertUserData(stTestEncoder *pTestEnc)
{
	int ret = TRUE;
	TestEncConfig *pEncCfg = &pTestEnc->encConfig;
	UserDataList *userdataNode = NULL;
	UserDataList *n;

	list_for_each_entry_safe(userdataNode, n, &pEncCfg->userdataList, list) {
		if (userdataNode->userDataBuf != NULL && userdataNode->userDataLen != 0) {
			if (!cviInsertOneUserDataSegment(&pTestEnc->streamPack,
							 userdataNode->userDataBuf,
							 userdataNode->userDataLen)) {
				CVI_VC_ERR("failed to insert user data\n");
				ret = FALSE;
			}
			osal_free(userdataNode->userDataBuf);
			list_del(&userdataNode->list);
			osal_free(userdataNode);
			return ret;
		}
	}

	return ret;
}

static int cviConcatePartialEsBuffer(stTestEncoder *pTestEnc, stPack *pPack,
				     Uint8 *esBuf, Int32 esCopiedSize)
{
	Uint8 *pu8ResultBitStream =
		vdi_ion_alloc(esCopiedSize + pTestEnc->u32PreStreamLen);

	if (!pu8ResultBitStream) {
		CVI_VC_ERR("can not allocate memory for result bitStream\n");
		osal_free(pTestEnc->pu8PreStream);
		pTestEnc->pu8PreStream = NULL;
		pTestEnc->u32PreStreamLen = 0;
		return FALSE;
	}

	CVI_VC_INFO("u32PreStreamLen 0x%x\n", pTestEnc->u32PreStreamLen);

	memcpy(pu8ResultBitStream, pTestEnc->pu8PreStream,
	       pTestEnc->u32PreStreamLen);
	memcpy(pu8ResultBitStream + pTestEnc->u32PreStreamLen, esBuf,
	       esCopiedSize);

	if (pPack->need_free) {
		if (pPack->cviNalType >= NAL_I && pPack->cviNalType <= NAL_IDR) {
			vdi_ion_free(esBuf);
		} else {
			osal_kfree(esBuf);
		}
		esBuf = NULL;
	}

	pPack->addr = pu8ResultBitStream;
	pPack->len = esCopiedSize + pTestEnc->u32PreStreamLen;
	pPack->u64PhyAddr = virt_to_phys(pu8ResultBitStream);
	vdi_flush_ion_cache(pPack->u64PhyAddr, pPack->addr, pPack->len);
	pPack->need_free = TRUE;

	osal_free(pTestEnc->pu8PreStream);
	pTestEnc->pu8PreStream = NULL;
	pTestEnc->u32PreStreamLen = 0;

	return TRUE;
}

int cviPutEsInPack(stTestEncoder *pTestEnc, PhysicalAddress paBsBufStart,
		   PhysicalAddress paBsBufEnd, Uint32 esSize, Int32 cviNalType)
{
	stStreamPack *psp = &pTestEnc->streamPack;
	stPack *pPack;
	Int32 esCopiedSize = 0;
	Uint8 *esBuf = NULL;
	int esBufValidSize, ret;
	BOOL bSkipCopy = FALSE;
	CVI_VC_TRACE("CODA9_PACK: enter nal=%d start=0x%llx end=0x%llx esSize=0x%x total=%d mutex=%p\n",
		cviNalType, (unsigned long long)paBsBufStart,
		(unsigned long long)paBsBufEnd, esSize, psp->totalPacks,
		&psp->packMutex);

#if defined(CVI_H26X_USE_ION_MEM)
	if (!vdi_get_is_single_es_buf(pTestEnc->encConfig.coreIdx)) {
		if (cviNalType >= NAL_I && cviNalType <= NAL_IDR)
			bSkipCopy = TRUE;
	}
#endif

	CVI_VC_TRACE("CODA9_PACK: before cviCopyStreamToBuf nal=%d skip=%d\n",
		cviNalType, bSkipCopy);
	ret = cviCopyStreamToBuf(pTestEnc->bsReader, &esCopiedSize, &esBuf,
				 esSize, &esBufValidSize, paBsBufStart,
				 paBsBufEnd, &bSkipCopy, cviNalType);
	CVI_VC_TRACE("CODA9_PACK: after cviCopyStreamToBuf ret=%d copied=0x%x valid=0x%x buf=%p skip=%d\n",
		ret, esCopiedSize, esBufValidSize, esBuf, bSkipCopy);

	if (ret < 0) {
		CVI_VC_ERR("cviCopyStreamToBuf, ret = %d\n", ret);
		return FALSE;
	}

	CVI_VC_TRACE("CODA9_PACK: before pack mutex total=%d\n", psp->totalPacks);
	MUTEX_LOCK(&psp->packMutex);
	CVI_VC_TRACE("CODA9_PACK: after pack mutex total=%d\n", psp->totalPacks);
	if (psp->totalPacks >= MAX_NUM_PACKS) {
		CVI_VC_TRACE("CODA9_PACK: full total=%d max=%d\n",
			psp->totalPacks, MAX_NUM_PACKS);
		CVI_VENC_DEBUG("[WARN]totalPacks (%d) >= MAX_NUM_PACKS,drop this packet\n",
			   psp->totalPacks);
		if (!bSkipCopy) {
			if (esBuf && !bSkipCopy) {
				if (cviNalType >= NAL_I && cviNalType <= NAL_IDR) {
					vdi_ion_free(esBuf);
				} else {
					osal_kfree(esBuf);
				}
			}
		}

		if (esBufValidSize > 0) {
			CVI_VC_TRACE("CODA9_PACK: full path before bitstream update copied=0x%x\n",
				esCopiedSize);
			ret = VPU_EncUpdateBitstreamBuffer(pTestEnc->handle,
							   esCopiedSize);
			CVI_VC_TRACE("CODA9_PACK: full path after bitstream update ret=%d\n",
				ret);
			if (ret != RETCODE_SUCCESS) {
				CVI_VC_ERR("VPU_EncUpdateBitstreamBuffer, 0x%x\n", ret);
				MUTEX_UNLOCK(&psp->packMutex);
				return FALSE;
			}
		}

		if (cviNalType == NAL_I || cviNalType == NAL_IDR) {
			pTestEnc->encParam.idr_request = TRUE;
		}

		psp->dropCnt++;
		psp->seq++;
		CVI_VC_TRACE("CODA9_PACK: full path before unlock\n");
		MUTEX_UNLOCK(&psp->packMutex);
		CVI_VC_TRACE("CODA9_PACK: full path return\n");
		return TRUE;
	}

	pPack = &psp->pack[psp->totalPacks];
	pPack->addr = esBuf;
	pPack->len = esCopiedSize;
	pPack->cviNalType = cviNalType;
	pPack->need_free = !bSkipCopy;
	pPack->u64PTS = pTestEnc->u64Pts;
	if (pPack->need_free) {
		pPack->u64PhyAddr = virt_to_phys(esBuf);
		vdi_flush_ion_cache(pPack->u64PhyAddr, pPack->addr, pPack->len);
	} else {
		CodecInst *pCodecInst = (CodecInst *)pTestEnc->handle;
		EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;

		pPack->u64PhyAddr = vdi_remap_memory_address(
			pTestEnc->coreIdx, pEncInfo->streamRdPtr);
	}
	if (pPack->cviNalType <= NAL_NONE || pPack->cviNalType >= NAL_MAX) {
		CVI_VC_ERR("cviNalType = %d\n", cviNalType);
		MUTEX_UNLOCK(&psp->packMutex);
		return FALSE;
	}

	/* The adapter only forwards packs marked valid, and release clears it. */
	pPack->bUsed = CVI_TRUE;
	psp->totalPacks++;
	CVI_VC_TRACE("CODA9_PACK: stored idx=%d addr=%p len=%d phy=0x%llx need_free=%d\n",
		psp->totalPacks - 1, pPack->addr, pPack->len,
		(unsigned long long)pPack->u64PhyAddr, pPack->need_free);
	if (pTestEnc->pu8PreStream) {
		CVI_VC_TRACE("CODA9_PACK: before concatenate prestream=%p len=%u\n",
			pTestEnc->pu8PreStream, pTestEnc->u32PreStreamLen);
		if (cviConcatePartialEsBuffer(pTestEnc, pPack, esBuf,
					      esCopiedSize) != TRUE) {
			CVI_VC_ERR("cviConcatePartialEsBuffer failed %d,drop this packet\n", ret);
		}
		CVI_VC_TRACE("CODA9_PACK: after concatenate\n");
	}
	CVI_VC_TRACE("CODA9_PACK: before pack mutex unlock\n");
	MUTEX_UNLOCK(&psp->packMutex);
	CVI_VC_TRACE("CODA9_PACK: after pack mutex unlock\n");

	CVI_VC_BS("pack[%d] addr = %p, len = 0x%x, cviNalType = %d\n",
		  psp->totalPacks, pPack->addr, pPack->len, pPack->cviNalType);



	if (esBufValidSize > 0) {
		CVI_VC_TRACE("CODA9_PACK: before bitstream update copied=0x%x\n",
			esCopiedSize);
		ret = VPU_EncUpdateBitstreamBuffer(pTestEnc->handle,
						   esCopiedSize);
		CVI_VC_TRACE("CODA9_PACK: after bitstream update ret=%d\n", ret);
		if (ret != RETCODE_SUCCESS) {
			CVI_VC_ERR("VPU_EncUpdateBitstreamBuffer, 0x%x\n", ret);
			return FALSE;
		}
	}

	CVI_VC_TRACE("CODA9_PACK: return success total=%d\n", psp->totalPacks);
	return TRUE;
}

void cviPrintRc(stTestEncoder *pTestEnc)
{
	EncOpenParam *pEncOP = &pTestEnc->encOP;

	UNUSED(pEncOP);
	CVI_VC_RC("-------------------\n");
	CVI_VC_RC("gopPreset = %d, LongTermPeriod = %d, LongTermDeltaQp = %d\n",
		  pEncOP->gopPreset, pEncOP->LongTermPeriod,
		  pEncOP->LongTermDeltaQp);
	CVI_VC_RC("HvsQpScaleDiv2 = %d, EnHvsQp = %d, EnRowLevelRc = %d\n",
		  pEncOP->HvsQpScaleDiv2, pEncOP->EnHvsQp,
		  pEncOP->EnRowLevelRc);
	CVI_VC_RC("RcInitialQp = %d, enAutoFrmSkip = %d, vbvThreshold = %d\n",
		  pEncOP->RcInitialQp, pEncOP->enAutoFrmSkip,
		  pEncOP->vbvThreshold);
	CVI_VC_RC(
		"rcWeightFactor = %d, coda9RoiEnable = %d, RoiPicAvgQp = %d\n",
		pEncOP->rcWeightFactor, pEncOP->coda9RoiEnable,
		pEncOP->RoiPicAvgQp);
}

int cviCalcAddrRemapLayout(stTestEncoder *pTestEnc,
			   CviAddrRemapLayout *layout)
{
	TestEncConfig *pEncCfg = &pTestEnc->encConfig;
	EncOpenParam *pEncOP = &pTestEnc->encOP;
	int numExtraLine;
	int productId;
	int comp;

	CVI_VC_TRACE("CODA9_ADDR_REMAP_CALC: srcFormat=%d cbcrInterleave=%d "
		"packedFormat=%d frame=%dx%d stride=%d mapType=%d "
		"pageSizeSel=%d extraLine=%d\n",
		pEncOP->srcFormat, pEncOP->cbcrInterleave,
		pEncOP->packedFormat, pTestEnc->framebufWidth,
		pTestEnc->framebufHeight,
		CalcStride(pTestEnc->framebufWidth,
			   pTestEnc->framebufHeight,
			   pEncOP->srcFormat,
			   pEncOP->cbcrInterleave,
			   (TiledMapType)(pEncCfg->mapType & 0x0f),
			   FALSE, FALSE),
		pEncCfg->mapType & 0x0f,
		AR_PAGE_256KB, cviVcodecGetEnv("ARExtraLine"));

	if (!pEncOP->cbcrInterleave) {
		CVI_VC_ERR("addr remap unsupported for non-interleaved input: "
			   "srcFormat=%d packedFormat=%d frame=%dx%d mapType=%d\n",
			   pEncOP->srcFormat, pEncOP->packedFormat,
			   pTestEnc->framebufWidth, pTestEnc->framebufHeight,
			   pEncCfg->mapType & 0x0f);
		return TE_ERR_ENC_OPEN;
	}

	memset(layout, 0, sizeof(*layout));

	numExtraLine = cviVcodecGetEnv("ARExtraLine");
	if (numExtraLine < 0) {
		pr_err("CODA9_ADDR_REMAP_CONFIG: invalid ARExtraLine=%u\n",
		       (unsigned int)numExtraLine);
		return TE_ERR_ENC_OPEN;
	}

	layout->mode = cviVcodecGetEnv("ARMode");
	layout->numExtraLine = numExtraLine;
	layout->pageSizeSel = AR_PAGE_256KB;
	layout->framebufStride =
		CalcStride(pTestEnc->framebufWidth,
			   pTestEnc->framebufHeight,
			   pEncOP->srcFormat,
			   pEncOP->cbcrInterleave,
			   (TiledMapType)(pEncCfg->mapType & 0x0f),
			   FALSE, FALSE);
	layout->frameBufSize = VPU_GetFrameBufSize(
		pEncCfg->coreIdx, layout->framebufStride,
		pTestEnc->framebufHeight,
		(TiledMapType)(pEncCfg->mapType & 0x0f),
		pEncOP->srcFormat, pEncOP->cbcrInterleave, NULL);

	productId = ProductVpuGetId(pEncCfg->coreIdx);
	layout->compSize[AR_COMP_LUMA] =
		CalcLumaSize(productId, layout->framebufStride,
			     pTestEnc->framebufHeight,
			     pEncOP->cbcrInterleave,
			     (TiledMapType)(pEncCfg->mapType & 0x0f), NULL);
	layout->compSize[AR_COMP_CHROMA] =
		CalcChromaSize(productId, layout->framebufStride,
			       pTestEnc->framebufHeight, pEncOP->srcFormat,
			       pEncOP->cbcrInterleave,
			       (TiledMapType)(pEncCfg->mapType & 0x0f), NULL);
	/* CalcChromaSize returns one chroma plane; remap uses interleaved UV. */
	layout->compSize[AR_COMP_CHROMA] <<= 1;

	do {
		layout->pageSizeInBit =
			layout->pageSizeSel + AR_PAGE_SIZE_OFFSET;
		layout->pageSize = 1 << layout->pageSizeInBit;

		layout->extraSizeInPage[AR_COMP_LUMA] =
			ROUND_UP_N_BIT(layout->framebufStride *
				       layout->numExtraLine,
				       layout->pageSizeInBit);
		layout->extraSizeInPage[AR_COMP_CHROMA] =
			ROUND_UP_N_BIT(
				layout->extraSizeInPage[AR_COMP_LUMA] >> 1,
				layout->pageSizeInBit);

		if (pEncOP->bitstreamFormat == STD_AVC)
			layout->extraSizeInPage[AR_COMP_LUMA] = 0;

		layout->frameEntries = 0;
		layout->totalEntries = 0;
		layout->totalAllocSize = 0;

		for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
			layout->compSizeInPage[comp] =
				ROUND_UP_N_BIT(layout->compSize[comp],
					       layout->pageSizeInBit);
			layout->numFramePage[comp] =
				layout->compSizeInPage[comp] >>
				layout->pageSizeInBit;
			layout->compSizeInPage[comp] +=
				layout->extraSizeInPage[comp];
			layout->numVirPageInFbs[comp] =
				layout->compSizeInPage[comp] >>
				layout->pageSizeInBit;

			if (layout->mode == AR_MODE_ORIG)
				layout->compSizeInPage[comp] +=
					layout->pageSize;

			layout->numPhyPageInFbs[comp] =
				layout->compSizeInPage[comp] >>
				layout->pageSizeInBit;
			layout->totalAllocSize += layout->compSizeInPage[comp];
			layout->frameEntries += layout->numFramePage[comp];
			layout->totalEntries += layout->numVirPageInFbs[comp];
		}

		layout->extraEntries =
			layout->totalEntries - layout->frameEntries;
		if (layout->totalEntries <= AR_MAX_NUM_PAGE_TABLE_ENTRY)
			return 0;
	} while (++layout->pageSizeSel <= AR_PAGE_1024KB);

	CVI_VC_ERR("addr remap needs more than %d page-table entries: "
		   "pageSize=0x%x frameEntries=%d extraEntries=%d "
		   "totalEntries=%d allocSize=0x%x\n",
		   AR_MAX_NUM_PAGE_TABLE_ENTRY, layout->pageSize,
		   layout->frameEntries, layout->extraEntries,
		   layout->totalEntries, layout->totalAllocSize);
	return TE_ERR_ENC_OPEN;
}

int cviInitAddrRemap(stTestEncoder *pTestEnc)
{
	TestEncConfig *pEncCfg = &pTestEnc->encConfig;
	CodecInst *pCodecInst = (CodecInst *) pTestEnc->handle;
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	AddrRemap *par = &pEncInfo->addrRemap;
	CviAddrRemapLayout layout;
	int coreIdx = pEncCfg->coreIdx;
	char ionName[MAX_VPU_ION_BUFFER_NAME];
	int ret = 0;
	int comp;

	if (pTestEnc->regFrameBufCount != CVI_ADDR_REMAP_LOGICAL_FB_COUNT) {
		CVI_VC_ERR("addr remap requires %d logical frame buffers, got %d\n",
			CVI_ADDR_REMAP_LOGICAL_FB_COUNT, pTestEnc->regFrameBufCount);
		return TE_ERR_ENC_OPEN;
	}

	ret = cviCalcAddrRemapLayout(pTestEnc, &layout);
	if (ret != 0)
		return ret;

	par->mode = layout.mode;
	par->numExtraLine = layout.numExtraLine;
	par->pageSizeSel = layout.pageSizeSel;
	par->mmuEnable = AR_MMU_BIT30;
	par->pageSizeInBit = layout.pageSizeInBit;
	par->pageSize = layout.pageSize;
	par->lastWriteFb = 1;
	memset(par->u32ReadPhyAddr, 0, sizeof(par->u32ReadPhyAddr));

	CVI_VC_CFG("mode = %d, pageSize = 0x%X, numExtraLine = %d\n",
			par->mode, par->pageSize, par->numExtraLine);

	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		vpu_buffer_t *pvbRecFb = &pTestEnc->vbReconFrameBuf[comp];

		CVI_VC_AR("comp = %d\n", comp);

		pvbRecFb->size = layout.compSizeInPage[comp];
		par->numFramePage[comp] = layout.numFramePage[comp];
		par->numVirPageInFbs[comp] = layout.numVirPageInFbs[comp];
		par->numPhyPageInFbs[comp] = layout.numPhyPageInFbs[comp];

		CVI_VC_AR("compSize = 0x%X, compSizeInPage = 0x%X, extraSizeInPage = 0x%X\n",
				layout.compSize[comp], layout.compSizeInPage[comp],
				layout.extraSizeInPage[comp]);
		CVI_VC_AR("numPhyPageInFbs = 0x%X, numVirPageInFbs = 0x%X\n",
				par->numPhyPageInFbs[comp], par->numVirPageInFbs[comp]);

	}

	coda9_addr_remap_page_size = par->pageSize;
	coda9_addr_remap_frame_entries =
		par->numFramePage[AR_COMP_LUMA] + par->numFramePage[AR_COMP_CHROMA];
	coda9_addr_remap_total_entries =
		par->numVirPageInFbs[AR_COMP_LUMA] + par->numVirPageInFbs[AR_COMP_CHROMA];
	coda9_addr_remap_extra_entries = coda9_addr_remap_total_entries -
		coda9_addr_remap_frame_entries;
	CVI_VC_TRACE("CODA9_ADDR_REMAP: logical_fbs=%u page=0x%x luma_pool=0x%x chroma_pool=0x%x physical_pool_total=0x%x frame_entries=%u extra_entries=%u total_entries=%u extra_lines=%u\n",
		CVI_ADDR_REMAP_LOGICAL_FB_COUNT, coda9_addr_remap_page_size,
		layout.compSizeInPage[AR_COMP_LUMA],
		layout.compSizeInPage[AR_COMP_CHROMA], layout.totalAllocSize,
		coda9_addr_remap_frame_entries,
		coda9_addr_remap_extra_entries, coda9_addr_remap_total_entries,
		par->numExtraLine);

	/* Each physical allocation is a component page pool, not a recon frame. */
	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		vpu_buffer_t *pvbRecFb = &pTestEnc->vbReconFrameBuf[comp];

		memset(ionName, 0, MAX_VPU_ION_BUFFER_NAME);
		snprintf(ionName, sizeof(ionName), "VENC_%d_%sPagePool",
			pCodecInst->s32ChnNum,
			comp == AR_COMP_LUMA ? "Luma" : "Chroma");

		if (VDI_ALLOCATE_MEMORY(coreIdx, pvbRecFb, 0, ionName) < 0) {
			CVI_VC_ERR("fail to allocate addr-remap page pool, comp = %d\n",
				comp);
			return TE_ERR_ENC_OPEN;
		}
		CVI_VC_TRACE("CODA9_ADDR_REMAP_POOL: chn=%d comp=%s phy=0x%llx virt=%p size=0x%x end=0x%llx\n",
			pCodecInst->s32ChnNum,
			comp == AR_COMP_LUMA ? "luma" : "chroma",
			(unsigned long long)pvbRecFb->phys_addr, pvbRecFb->virt_addr,
			pvbRecFb->size,
			(unsigned long long)pvbRecFb->phys_addr + pvbRecFb->size);
	}

	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		vpu_buffer_t *pvbRecFb = &pTestEnc->vbReconFrameBuf[comp];
		FrameBuffer *pfb = &pTestEnc->fbRecon[comp];

		pfb->size = pvbRecFb->size;
		pfb->bufCb = (PhysicalAddress) - 1;
		pfb->bufCr = (PhysicalAddress) - 1;
		pfb->updateFbInfo = TRUE;

		if (par->mode == AR_MODE_ORIG) {
			pfb->bufY = ROUND_UP_N_BIT(pvbRecFb->phys_addr, par->pageSizeInBit);
		} else {
			pfb->bufY = pvbRecFb->phys_addr;
		}

		CVI_VC_AR("fbRecon[%d], bufY = 0x%llX, bufCb = 0x%llX, bufCr = 0x%llX\n",
				comp, pfb->bufY, pfb->bufCb, pfb->bufCr);
		CVI_VC_AR("vbReconFrameBuf[%d], phys_addr = 0x%llX\n",
				comp, pvbRecFb->phys_addr);

		ret = cviInitPageTable(pTestEnc, comp, pfb->bufY);
		if (ret != 0) {
			CVI_VC_ERR("cviInitPageTable\n");
			return ret;
		}
	}

	return ret;
}

static int cviInitPageTable(stTestEncoder *pTestEnc, int comp, Uint32 startAddr)
{
	CodecInst *pCodecInst = (CodecInst *) pTestEnc->handle;
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	AddrRemap *par = &pEncInfo->addrRemap;
	Uint32 currAddr = startAddr;
	int ret = 0;
	Int32 i, j;

	CVI_VC_AR("PageTable[%d]\n", comp);
	CVI_VC_AR("numPhyPageInFbs = %d\n", par->numPhyPageInFbs[comp]);

	for (i = 0; i < par->numVirPageInFbs[comp]; i++) {
		PageEntry *pEntry = &par->pageTable[comp][i];

		pEntry->phyAddr = currAddr;
		pEntry->flag = pTestEnc->regFrameBufCount;

		CVI_VC_AR("[%d] phyAddr = 0x%X, flag = 0x%X\n", i, pEntry->phyAddr, pEntry->flag);

		currAddr += par->pageSize;
	}

	if (pTestEnc->regFrameBufCount > AR_MAX_FB_NUM) {
		CVI_VC_ERR("PageTable[%d]\n", comp);
		return -1;
	}

	for (i = 0; i < pTestEnc->regFrameBufCount; i++) {
		for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
			for (j = 0; j < par->numFramePage[comp]; j++) {
				par->fbPageIndex[i][comp][j] = j;
			}
		}
	}

	return ret;
}

static int cviApplyAddrRemapCtrl(CodecInst *pCodecInst)
{
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	AddrRemap *par = &pEncInfo->addrRemap;
	Uint32 val, mask, reg;
	unsigned int shift;

	val = (par->mmuEnable & 0x3) |
	      ((par->mode & 0x1) << 3) |
	      ((par->pageSizeSel & 0x3) << 4);
	mask = 0x3f;
	shift = pCodecInst->productId == PRODUCT_ID_420L ? 16 : 0;

	reg = CtrlReadReg(pCodecInst->coreIdx, VC_FAB_MMU_CTRL);
	reg &= ~(mask << shift);
	reg |= val << shift;
	CtrlWriteReg(pCodecInst->coreIdx, VC_FAB_MMU_CTRL, reg);

	reg = CtrlReadReg(pCodecInst->coreIdx, VC_FAB_MMU_CTRL);
	if (((reg >> shift) & mask) != val) {
		CVI_VC_ERR("addr remap control verification failed: "
			   "VC_FAB_MMU_CTRL=0x%08x expected_ctrl=0x%x\n",
			   reg, val);
		return RETCODE_FAILURE;
	}

	CVI_VC_AR("VC CTRL Reg 0x%x = 0x%x\n", VC_FAB_MMU_CTRL, reg);
	CVI_VC_TRACE("CODA9_REMAP[frame_ctrl]: VC_FAB_MMU_CTRL=0x%08x chn=%d "
		"mmu=%u mode=%u pageSize=0x%x\n",
		reg, pCodecInst->s32ChnNum, par->mmuEnable, par->mode,
		par->pageSize);

	return RETCODE_SUCCESS;
}

int cviInitAddrRemapFb(CodecInst *pCodecInst)
{
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	AddrRemap *par = &pEncInfo->addrRemap;
	Uint32 val;
	int ret;
	int i;

	if (pEncInfo->numFrameBuffers != CVI_ADDR_REMAP_LOGICAL_FB_COUNT) {
		CVI_VC_ERR("addr remap requires %d logical frame buffers, got %d\n",
			CVI_ADDR_REMAP_LOGICAL_FB_COUNT, pEncInfo->numFrameBuffers);
		return RETCODE_INVALID_PARAM;
	}

	ret = cviApplyAddrRemapCtrl(pCodecInst);
	if (ret != RETCODE_SUCCESS)
		return ret;

	CVI_VC_TRACE("CODA9_REMAP[framebuf_register]: logical_fbs=%u\n",
		CVI_ADDR_REMAP_LOGICAL_FB_COUNT);

	// Setup recon frame YUV virtual address
	val = 1 << (AR_MMU_ENABLE_OFFSET - par->mmuEnable);

	for (i = 0; i < pEncInfo->numFrameBuffers; i++) {
		FrameBuffer *pFb = &pEncInfo->frameBufPool[i];

		pFb->bufY = val;
		val += (par->numFramePage[AR_COMP_LUMA] << par->pageSizeInBit);

		pFb->bufCb = val;
		val += (par->numFramePage[AR_COMP_CHROMA] << par->pageSizeInBit);

		CVI_VC_AR("frameBufPool[%d]  bufY = 0x%llX, bufCb = 0x%llX\n",
			i, pFb->bufY, pFb->bufCb);
	}

	return RETCODE_SUCCESS;
}

int cviSetupPicConfig(stTestEncoder *pTestEnc)
{
	EncOpenParam *pEncOP = &pTestEnc->encOP;
	EncParam *pEncParam = &pTestEnc->encParam;
	stRcInfo *pRcInfo;
	CodecInst *pCodecInst;
	EncInfo *pEncInfo;
	AddrRemap *par;
	int ret = 0;

	pCodecInst = pTestEnc->handle;
	pEncInfo = &pCodecInst->CodecInfo->encInfo;
	par = &pEncInfo->addrRemap;

	pRcInfo = &pCodecInst->rcInfo;

	pRcInfo->frameIdx = pTestEnc->frameIdx;

	if (pEncInfo->cviRcEn)
		cviEncRc_RcKernelEstimatePic(pRcInfo, pEncParam, pEncInfo->frameIdx);

	if (pEncInfo->addrRemapEn) {
		if (pEncOP->bitstreamFormat == STD_HEVC) {
			if (pEncParam->is_idr_frame)
				par->lastWriteFb = 1;
		}

		ret = cviConfigPageTable(pCodecInst);
		if (ret < 0) {
			CVI_VC_ERR("cviConfigPageTable, %d\n", ret);
			return ret;
		}

#ifndef G_TEST
		cviPrintPageTable(pCodecInst);
#endif
	}

	return ret;
}

static int cviConfigPageTable(CodecInst *pCodecInst)
{
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	AddrRemap *par = &pEncInfo->addrRemap;
	int comp;
	int ret = 0;

	CVI_VC_AR("frameIdx = %d, lastWriteFb = %d\n", pEncInfo->frameIdx, par->lastWriteFb);

	ret = cviApplyAddrRemapCtrl(pCodecInst);
	if (ret != RETCODE_SUCCESS)
		return ret;

	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		ret = cviFindWriteEntry(pCodecInst, comp);
		if (ret < 0) {
			CVI_VC_ERR("cviFindWriteEntry, comp = %d\n", comp);
			return -1;
		}

		ret = cviConfigPageTableEntry(pCodecInst, comp);
	}

	par->lastWriteFb = (par->lastWriteFb + 1) & 0x1;

	return ret;
}

static int cviFindWriteEntry(CodecInst *pCodecInst, int comp)
{
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	AddrRemap *par = &pEncInfo->addrRemap;
	int currWriteFb = (par->lastWriteFb + 1) & 0x1;
	int foundPage, currPage;
	int j;

	// find from unused pages
	currPage = 0;
	for (j = 0; j < par->numVirPageInFbs[comp]; j++) {
		if (par->pageTable[comp][j].flag != par->lastWriteFb) {
			foundPage = j;

			par->fbPageIndex[currWriteFb][comp][currPage] = foundPage;
			par->pageTable[comp][foundPage].flag = currWriteFb;

			currPage++;

			if (currPage >= par->numFramePage[comp]) {
				CVI_VC_AR("find finished, currPage = %d\n", currPage);
				return 0;
			}
		}
	}

	// find from the last written Frame Buffer
	for (j = 0; j < par->numVirPageInFbs[comp]; j++) {
		foundPage = par->fbPageIndex[par->lastWriteFb][comp][j];

		par->fbPageIndex[currWriteFb][comp][currPage] = foundPage;
		par->pageTable[comp][foundPage].flag = currWriteFb;

		currPage++;

		if (currPage >= par->numFramePage[comp]) {
			CVI_VC_AR("top of lastWriteFb, currPage = %d\n", currPage);
			return 0;
		}
	}

	CVI_VC_ERR("currPage = %d, not enough free page\n", currPage);

	return -1;
}

static int cviConfigPageTableEntry(CodecInst *pCodecInst, int comp)
{
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	EncOpenParam *pOpenParam = &pEncInfo->openParam;
	AddrRemap *par = &pEncInfo->addrRemap;
	int regStartAddr;
	int currWriteFb = (par->lastWriteFb + 1) & 0x1;
	int i;

	CVI_VC_AR("chn:%d PageTable[%d]\n", pCodecInst->s32ChnNum, comp);

	if (par->u32ReadPhyAddr[comp][0]) {
		regStartAddr = (par->lastWriteFb & 0x1) *
			(par->numFramePage[AR_COMP_LUMA] + par->numFramePage[AR_COMP_CHROMA]);
		regStartAddr += comp * par->numFramePage[AR_COMP_LUMA];
		regStartAddr <<= 2;
		if (pOpenParam->bitstreamFormat == STD_HEVC)
			regStartAddr += H265_MAP_REG_OFFSET;
		for (i = 0; i < par->numFramePage[comp]; i++) {
			RemapWriteReg(pCodecInst->coreIdx, regStartAddr, par->u32ReadPhyAddr[comp][i]);
			CVI_VC_AR("[%d] last write, regStartAddr = 0x%X, phyAddr = 0x%X\n",
				i, regStartAddr, par->u32ReadPhyAddr[comp][i]);
			regStartAddr += 4;
		}
	}

	regStartAddr = currWriteFb *
		(par->numFramePage[AR_COMP_LUMA] + par->numFramePage[AR_COMP_CHROMA]);
	regStartAddr += comp * par->numFramePage[AR_COMP_LUMA];
	regStartAddr <<= 2;

	if (pOpenParam->bitstreamFormat == STD_HEVC)
		regStartAddr += H265_MAP_REG_OFFSET;

	for (i = 0; i < par->numFramePage[comp]; i++) {
		int newEntry = par->fbPageIndex[currWriteFb][comp][i];
		int phyAddr = par->pageTable[comp][newEntry].phyAddr;

		if (newEntry >= AR_MAX_NUM_PAGE_TABLE_ENTRY) {
			CVI_VC_ERR("comp = %d, i = %d\n", comp, i);
			return -1;
		}

		CVI_VC_AR("[%d] page idx = %d, regStartAddr = 0x%X, phyAddr = 0x%X\n",
				i, newEntry, regStartAddr, phyAddr);

		RemapWriteReg(pCodecInst->coreIdx, regStartAddr, phyAddr);
		par->u32ReadPhyAddr[comp][i] = phyAddr;

		regStartAddr += 4;
	}

	return 0;
}

#ifndef G_TEST
static void cviPrintPageTable(CodecInst *pCodecInst)
{
	EncInfo *pEncInfo = &pCodecInst->CodecInfo->encInfo;
	EncOpenParam *pOpenParam = &pEncInfo->openParam;
	AddrRemap *par = &pEncInfo->addrRemap;
	PageEntry *pEntry;

	int comp, i, val, addr;
	int fb;

	if ((vcodec_mask & CVI_MASK_AR) == 0)
		return;

	UNUSED(pEntry);
	CVI_VC_AR("PageTable -------------------------------------\n");

	for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
		CVI_VC_AR("PageTable[%d]\n", comp);
		CVI_VC_AR("numPhyPageInFbs = %d\n", par->numPhyPageInFbs[comp]);

		for (i = 0; i < par->numVirPageInFbs[comp]; i++) {
			pEntry = &par->pageTable[comp][i];
			CVI_VC_AR("[%d] phyAddr = 0x%X, flag = 0x%X\n", i, pEntry->phyAddr, pEntry->flag);
		}
	}

	CVI_VC_AR("Addr Remap registers --------------------------\n");

	addr = (pOpenParam->bitstreamFormat == STD_HEVC) ? H265_MAP_REG_OFFSET : 0;

	for (fb = 0; fb < 2; fb++) {
		CVI_VC_AR("fb = %d\n", fb);

		for (comp = AR_COMP_LUMA; comp < AR_COMP_MAX; comp++) {
			CVI_VC_AR("comp = %d\n", comp);

			for (i = 0; i < par->numFramePage[comp]; i++) {

				val = RemapReadReg(pCodecInst->coreIdx, addr);
				CVI_VC_AR("addr = 0x%X, val = 0x%X\n", addr, val);
				addr += 4;
			}
		}
	}
}
#endif

void cviSetApiMode(EncHandle pHandle, int cviApiMode)
{
	((CodecInst *)pHandle)->cviApiMode = cviApiMode;
}
