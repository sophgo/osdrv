//------------------------------------------------------------------------------
// File: vdi_osal.c
//
// Copyright (c) 2006, Chips & Media.  All rights reserved.
//------------------------------------------------------------------------------

#ifdef PLATFORM_ALIOS
#include <stdarg.h>
#include <stdio.h>
#endif

#include "vpuconfig.h"
#include "vdi_osal.h"
#include "module/osal_sys_ion.h"

static int max_log_level = ERR;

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

void *vdi_ion_alloc(int size)
{
	u64 phys_addr;
	void *virt_addr;

	if (sys_ion_alloc_nofd(&phys_addr, &virt_addr,
			       (unsigned char *)"vcodec_bistream_ion", size, true) != 0) {
		CVI_VC_ERR("[VDI] fail to allocate ion memory. size=%d\n", size);
		return NULL;
	}
	CVI_VC_MEM("physaddr=%llx, virtaddr=%p, size=0x%x\n",
		phys_addr, virt_addr, size);
	return (void *)phys_to_virt(phys_addr);
}

void vdi_ion_free(void *ptr)
{
	u64 phys_addr = (u64)virt_to_phys(ptr);

	CVI_VC_MEM("physaddr=%llx, virtaddr=%p\n", phys_addr, ptr);
	sys_ion_free_nofd(phys_addr);
}

static int fixDivRq(int a, int b, int n)
{
	typedef long long I64;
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

	return (int)a_36bit;
}

int math_div(int number, int denom)
{
	int c = fixDivRq(number, denom, 17);

	c &= 0xFFFF;
	c = (c + 1) >> 1;
	return c & 0xFFFF;
}
