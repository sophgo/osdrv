//------------------------------------------------------------------------------
// File: vdi_osal.c - AliOS RTOS version
//
// Copyright (c) 2006, Chips & Media.  All rights reserved.
//------------------------------------------------------------------------------
// AliOS RTOS adaptation: removed Linux-specific conditional compilation

#include <stdarg.h>
#include <stdio.h>
#include "vpuconfig.h"
/* kmalloc/kfree from vc_drv_compat.h */
/* linux/fs.h not needed on AliOS */

#include "../vdi_osal.h"
#include "module/osal_sys_ion.h"

static int max_log_level = ERR;

/* Memory operations, kmalloc, and rand are now provided by osal module.
 * See vdi_osal.h for the includes that make these available. */

void SetMaxLogLevel(int level)
{
	max_log_level = level;
}
int GetMaxLogLevel(void)
{
	return max_log_level;
}

void LogMsg(int level, const char *format, ...)
{
	va_list ptr;
	char logBuf[MAX_PRINT_LENGTH] = { 0 };

	if (level > max_log_level)
		return;

	va_start(ptr, format);
	vsnprintf(logBuf, MAX_PRINT_LENGTH, format, ptr);
	va_end(ptr);

	pr_err("%s", logBuf);
}

/* File operations are now provided by osal module via osal_klib_fopen etc.
 * See vdi_osal.h for the compatibility macros that map osal_fopen/fclose
 * etc. to the osal_klib equivalents. */

void *vdi_ion_alloc(int size)
{
	u64 u64PhysAddr;
	void *pVirtAddr;

	if (sys_ion_alloc_nofd(&u64PhysAddr, (void **)&pVirtAddr,
			  (unsigned char *)"vcodec_bistream_ion", size, true) != 0) {
		CVI_VC_ERR("[VDI] fail to allocate ion memory. size=%d\n",
			   size);
		return NULL;
	}
	CVI_VC_MEM("physaddr=%llx, virtaddr=%p, size=0x%x\n",
		u64PhysAddr, (void *)pVirtAddr, size);
	return (void *)phys_to_virt(u64PhysAddr);
}

void vdi_ion_free(void *p)
{
	PhysicalAddress u64PhysAddr = (PhysicalAddress)virt_to_phys(p);

	CVI_VC_MEM("physaddr=%llx, virtaddr=%p\n",
		u64PhysAddr, (void *)p);
	sys_ion_free_nofd((CVI_U64)u64PhysAddr);
}

//------------------------------------------------------------------------------
// math related api
//------------------------------------------------------------------------------
#ifndef I64
typedef long long I64;
#endif

static int fixDivRq(int a, int b, int n)
{
	I64 c;
	I64 a_36bit;
	I64 mask, signBit, signExt;
	int i;

	mask = 0x0F;
	mask <<= 32;
	mask |= 0x00FFFFFFFF;
	signBit = 0x08;
	signBit <<= 32;
	signExt = 0xFFFFFFF0;
	signExt <<= 32;

	a_36bit = (I64)a;

	for (i = 0; i < n; i++) {
		c = a_36bit - (b << 15);
		if (c >= 0)
			a_36bit = (c << 1) + 1;
		else
			a_36bit = a_36bit << 1;

		a_36bit = a_36bit & mask;
		if (a_36bit & signBit)
			a_36bit |= signExt;
	}

	a = (int)a_36bit;
	return a;
}

int math_div(int number, int denom)
{
	int c;
	c = fixDivRq(number, denom, 17);
	c = c & 0xFFFF;
	c = (c + 1) >> 1;
	return (c & 0xFFFF);
}

// AliOS RTOS: End of vdi_osal.c