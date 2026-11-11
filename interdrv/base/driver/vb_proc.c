#include "osal.h"
#include "base_common.h"
#include "comm_math.h"
#include "vb.h"

#define VB_PROC_NAME  "vb"


static int32_t _get_vb_mod_ids(struct vb_pool_ctx *pool, uint32_t blk_idx, uint64_t *modids)
{
	uint64_t phyaddr;
	vb_blk blk;
	struct vb_s *vb;

	phyaddr = pool->mem_base_align + (blk_idx * pool->blk_size);
	blk = vb_phys_addr2handle(phyaddr);
	if (blk == VB_INVALID_HANDLE)
		return -1;

	vb = (struct vb_s *)(uintptr_t)blk;
	*modids = osal_atomic_read(&vb->mod_ids);

	return 0;
}

int vb_proc_read(osal_proc_entry *entry)
{
	uint32_t i, j, k, n;
	uint32_t mod_sum[ID_BUTT];
	int32_t ret;
	uint64_t modids;
	struct vb_pool_ctx *pool_ctx = NULL;
	uint32_t show_cnt;
	uint32_t max_pool_cnt, max_blk_cnt;
	uint32_t show_mod_ids[] = {ID_VI, ID_VPSS, ID_VO, ID_RGN, ID_GDC,
		ID_VENC, ID_VDEC, ID_USER};

	show_cnt = (uint32_t)sizeof(show_mod_ids) / (uint32_t)sizeof(show_mod_ids[0]);
	ret = vb_get_pool_info(&pool_ctx, &max_pool_cnt, &max_blk_cnt);
	if (ret != 0) {
		osal_seq_printf(entry->seqfile, "vb_pool has not inited yet\n");
		return 0;
	}


	osal_seq_printf(entry->seqfile, "\nModule: [VB], Build Time[%s]\n", OSAL_UTS_VERSION);
	osal_seq_printf(entry->seqfile, "-----VB PUB CONFIG---------------------------------------"
		"----------------------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s(%3d), %10s(%3d)\n", "MaxPoolCnt", max_pool_cnt, "MaxBlkCnt", max_blk_cnt);

	osal_seq_printf(entry->seqfile, "\n-----COMMON POOL CONFIG----------------------------------"
		"----------------------------------------------------------\n");
	for (i = 0; i < max_pool_cnt; ++i) {
		if (pool_ctx[i].membase != 0) {
			osal_seq_printf(entry->seqfile, "%10s(%3d)\t%10s(%12d)\t%10s(%3d)\n"
				, "PoolId", i, "Size", pool_ctx[i].blk_size, "Count", pool_ctx[i].blk_cnt);
		}
	}

	osal_seq_printf(entry->seqfile, "\n-------------------------------------------------------------------------------"
		"----------------------------------------------------\n");
	for (i = 0; i < max_pool_cnt; ++i) {
		if (pool_ctx[i].membase != 0) {
			osal_mutex_lock(&pool_ctx[i].lock);
			osal_seq_printf(entry->seqfile, "%-10s: %s\n", "PoolName", pool_ctx[i].pool_name);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "PoolId", pool_ctx[i].poolid);
			osal_seq_printf(entry->seqfile, "%-10s: 0x%llx\n", "PhysAddr", (unsigned long long)pool_ctx[i].membase);
			osal_seq_printf(entry->seqfile, "%-10s: 0x%lx\n", "VirtAddr", (uintptr_t)pool_ctx[i].vmembase);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "IsComm", pool_ctx[i].is_comm_pool);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "Owner", pool_ctx[i].ownerid);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "BlkSz", pool_ctx[i].blk_size);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "BlkCnt", pool_ctx[i].blk_cnt);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "Free", pool_ctx[i].free_blk_cnt);
			osal_seq_printf(entry->seqfile, "%-10s: %d\n", "MinFree", pool_ctx[i].min_free_blk_cnt);
			osal_seq_printf(entry->seqfile, "\n");

			osal_memset(mod_sum, 0, sizeof(mod_sum));
			osal_seq_printf(entry->seqfile, "BLK");
			for (k = 0; k < show_cnt; k++)
				osal_seq_printf(entry->seqfile, "\t%s", sys_get_modname(show_mod_ids[k]));

			for (j = 0; j < pool_ctx[i].blk_cnt; ++j) {
				osal_seq_printf(entry->seqfile, "\n%s%d", "#", j);
				if (_get_vb_mod_ids(&pool_ctx[i], j, &modids) != 0) {
					for (k = 0; k < show_cnt; ++k)
						osal_seq_printf(entry->seqfile, "\te");
					continue;
				}

				for (k = 0; k < show_cnt; ++k) {
					n = show_mod_ids[k];
					if (modids & BIT(n)) {
						osal_seq_printf(entry->seqfile, "\t1");
						mod_sum[n]++;
					} else
						osal_seq_printf(entry->seqfile, "\t0");
				}
			}

			osal_seq_printf(entry->seqfile, "\nSum");
			for (k = 0; k < show_cnt; ++k) {
				n = show_mod_ids[k];
				osal_seq_printf(entry->seqfile, "\t%d", mod_sum[n]);
			}

			osal_mutex_unlock(&pool_ctx[i].lock);
			osal_seq_printf(entry->seqfile, "\n-------------------------------------------------------------------------------"
				"----------------------------------------------------\n");
		}
	}
	return 0;
}

int vb_proc_create(void)
{
	osal_proc_entry *entry;

	entry = osal_create_proc_entry(VB_PROC_NAME, NULL);
	if (entry == NULL) {
		return -1;
	}
	entry->read = vb_proc_read;
	return 0;
}

int vb_proc_remove(void)
{
	osal_remove_proc_entry(VB_PROC_NAME, NULL);
	return 0;
}