#ifndef __VC_CTX_H__
#define __VC_CTX_H__

/*
 * Minimal vc_ctx.h for coda988 VDI compatibility.
 * This header provides the context and configuration structures needed
 * by vdi.c and the coda988 VPU layer.
 *
 * IMPORTANT: The vpu_instance_pool_t definition here must match what
 * vdi.h declares, since vdi.c directly accesses the pool fields.
 * We use the vdi.h definition as the authoritative source.
 */

#include "vc_cfg.h"
#include "osal.h"

#ifdef ENABLE_CODA988_ENC

/* Maximum number of VPU cores — vpuconfig.h defines 2 (SDK default),
 * vc_drv uses 1 core for coda988 encoder. Use #ifndef to avoid
 * redefinition error when vpuconfig.h is also included. */
#ifndef MAX_NUM_VPU_CORE
#define MAX_NUM_VPU_CORE 1
#endif

/* Maximum number of codec instances - must match vpuconfig.h */
#ifndef MAX_NUM_INSTANCE
#define MAX_NUM_INSTANCE 16
#endif

/* Maximum instance handle size - must be large enough for CodecInst.
 * vpuconfig.h defines 880 (SDK default). vc_drv needs 2048 for the
 * larger CodecInst structure used in the adapter. Allow vpuconfig.h
 * to override if it was already included. */
#ifndef MAX_INST_HANDLE_SIZE
#define MAX_INST_HANDLE_SIZE 2048
#endif

/* Command queue depth for pending interrupt handling */
#define COMMAND_QUEUE_DEPTH 4

/* BOOL type - coda988 uses BOOL throughout */
#ifndef BOOL
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#endif

/* PhysicalAddress type is defined by vputypes.h (the coda9 SDK's
 * authoritative definition). Don't redefine it here to avoid type
 * conflicts. vputypes.h defines PhysicalAddress as Uint64 (unsigned
 * long long) for RISC-V, which matches the %llu format strings used
 * throughout the coda9 code. */

/* Uint32 type for coda988 compatibility */
#ifndef Uint32
typedef unsigned int Uint32;
#endif

/* CodecInst is fully defined in vpuapifunc.h. This header should be
 * included AFTER vpuapifunc.h so the typedef is already available.
 * When used standalone (without vpuapifunc.h), we provide a minimal
 * forward-compatible definition. */
#ifndef _CODEC_INST_DEFINED_
typedef struct CodecInst {
	int instIndex;
	int inUse;
	unsigned long coreIdx;
	int codecType;
} CodecInst;
#define _CODEC_INST_DEFINED_
#endif

#endif /* ENABLE_CODA988_ENC */
#endif /* __VC_CTX_H__ */