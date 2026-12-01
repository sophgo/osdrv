#ifndef __OSAL_SYS_ION_H__
#define __OSAL_SYS_ION_H__

#ifndef PLATFORM_ALIOS
#include <linux/types.h>
#else
#include "osal_types.h"
#endif

int sys_ion_alloc_nofd(u64 *p_paddr, void **pp_vaddr,
		       unsigned char *buf_name, unsigned int buf_len, bool is_cached);
int sys_ion_free_nofd(u64 phy_addr);
int sys_cache_invalidate(u64 addr_p, void *addr_v, unsigned int len);
int sys_cache_flush(u64 addr_p, void *addr_v, unsigned int len);

#endif
