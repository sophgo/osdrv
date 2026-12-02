#include "module/osal_sys_ion.h"
#include "module/osal_ion.h"

int sys_ion_alloc_nofd(u64 *p_paddr, void **pp_vaddr,
		       unsigned char *buf_name, unsigned int buf_len, bool is_cached)
{
	return osal_ion_alloc((unsigned long *)p_paddr, pp_vaddr, buf_name,
			      buf_len, is_cached);
}

int sys_ion_free_nofd(u64 phy_addr)
{
	int ret;

	/* osal_ion_free() returns the released byte count on success, while the
	 * Coda VDI interface uses the conventional zero-success return value. */
	ret = osal_ion_free((unsigned long)phy_addr);
	return ret < 0 ? ret : 0;
}

int sys_cache_invalidate(u64 addr_p, void *addr_v, unsigned int len)
{
	return osal_ion_cache_invalidate((unsigned long)addr_p, addr_v, len);
}

int sys_cache_flush(u64 addr_p, void *addr_v, unsigned int len)
{
	return osal_ion_cache_flush((unsigned long)addr_p, addr_v, len);
}
