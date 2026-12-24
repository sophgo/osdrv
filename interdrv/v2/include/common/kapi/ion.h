#ifndef __ION_H__
#define __ION_H__

/* SoC/card capacity; must match vpuconfig.h (shared macro, identical defs). */
#ifdef PLATFORM_SOC
#define MAX_NUM_SOPHON_SOC		1
#else
#define MAX_NUM_SOPHON_PCIE_CARDS	32
#define MAX_NUM_SOPHON_CHIPS_PER_CARD	2
#define MAX_NUM_SOPHON_SOC		(MAX_NUM_SOPHON_PCIE_CARDS * MAX_NUM_SOPHON_CHIPS_PER_CARD)
#endif

#ifdef PLATFORM_PCIE
int32_t base_ion_free(int soc_idx, uint64_t phy_addr);
int32_t base_ion_alloc(int soc_idx, uint64_t *p_paddr, void **pp_vaddr, uint8_t *buf_name, uint32_t buf_len, bool is_cached);
#else
int32_t base_ion_free(uint64_t phy_addr);
int32_t base_ion_alloc(uint64_t *p_paddr, void **pp_vaddr, uint8_t *buf_name, uint32_t buf_len, bool is_cached);
#endif
int32_t base_ion_free2(uint64_t phy_addr, int32_t *size);
int32_t base_ion_cache_invalidate(uint64_t addr_p, void *addr_v, uint32_t len);
int32_t base_ion_cache_flush(uint64_t addr_p, void *addr_v, uint32_t len);
int32_t base_ion_dump(void);
int32_t base_ion_hash_init(void);

#ifdef __KERNEL__
void base_ion_cleanup_tgid(pid_t tgid);
#endif


#endif
