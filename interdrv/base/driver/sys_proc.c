#include "osal.h"
#include "common.h"
#include "comm_sys.h"
#include "base_ctx.h"
#include "base_common.h"
#include "base_debug.h"

#define SYS_PROC_NAME  "sys"

extern bind_node_s bind_nodes[BIND_NODE_MAXNUM];


static bool _is_first_level_bind_node(bind_node_s *node)
{
	int i, j;
	bind_node_s *bindnodes;

	bindnodes = bind_nodes;
	for (i = 0; i < BIND_NODE_MAXNUM; ++i) {
		if ((bindnodes[i].used) && (bindnodes[i].dsts.num != 0)
			&& !CHN_MATCH(&bindnodes[i].src, &node->src)) {
			for (j = 0; j < bindnodes[i].dsts.num; ++j) {
				if (CHN_MATCH(&bindnodes[i].dsts.mmf_chn[j], &node->src))
					return false;
			}
		}
	}

	return true;
}

static bind_node_s *_find_next_bind_node(const mmf_chn_s *pstSrcChn)
{
	int i;
	bind_node_s *bindnodes;

	bindnodes = bind_nodes;
	for (i = 0; i < BIND_NODE_MAXNUM; ++i) {
		if ((bindnodes[i].used) && CHN_MATCH(pstSrcChn, &bindnodes[i].src)
			&& (bindnodes[i].dsts.num != 0)) {
			return &bindnodes[i];
		}
	}

	return NULL;
}

static int sys_proc_read(osal_proc_entry *entry)
{
	int i, j, k;
	bind_node_s *bindnodes, *nextbindnode;
	mmf_chn_s *first, *second, *third;

	bindnodes = bind_nodes;
	osal_seq_printf(entry->seqfile, "\nModule: [SYS], Build Time[%s]\n", OSAL_UTS_VERSION);
	osal_seq_printf(entry->seqfile, "-----BIND RELATION TABLE------------------------------------------------------"
		"-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%-10s%-10s%-10s%-10s%-10s%-10s%-10s%-10s%-10s\n",
		"1stMod", "1stDev", "1stChn", "2ndMod", "2ndDev", "2ndChn", "3rdMod", "3rdDev", "3rdChn");

	for (i = 0; i < BIND_NODE_MAXNUM; ++i) {
		if ((bindnodes[i].used) && (bindnodes[i].dsts.num != 0)
			&& (_is_first_level_bind_node(&bindnodes[i]))) {

			first = &bindnodes[i].src;

			for (j = 0; j < bindnodes[i].dsts.num; ++j) {
				second = &bindnodes[i].dsts.mmf_chn[j];

				nextbindnode = _find_next_bind_node(second);
				if (nextbindnode != NULL) {
					for (k = 0; k < nextbindnode->dsts.num; ++k) {
						third = &nextbindnode->dsts.mmf_chn[k];
						osal_seq_printf(entry->seqfile, "%-10s%-10d%-10d%-10s%-10d%-10d%-10s%-10d%-10d\n",
							sys_get_modname(first->mod_id), first->dev_id, first->chn_id,
							sys_get_modname(second->mod_id), second->dev_id, second->chn_id,
							sys_get_modname(third->mod_id), third->dev_id, third->chn_id);
					}
				} else {
					osal_seq_printf(entry->seqfile, "%-10s%-10d%-10d%-10s%-10d%-10d%-10s%-10d%-10d\n",
						sys_get_modname(first->mod_id), first->dev_id, first->chn_id,
						sys_get_modname(second->mod_id), second->dev_id, second->chn_id,
						"null", 0, 0);
				}
			}
		}
	}
	osal_seq_printf(entry->seqfile, "\n-------------------------------------------------------------------------------"
		"----------------------------------------------------\n");
	return 0;
}

int sys_proc_create(void)
{
	osal_proc_entry *entry;

	entry = osal_create_proc_entry(SYS_PROC_NAME, NULL);
	if (entry == NULL) {
		return -1;
	}
	entry->read = sys_proc_read;
	return 0;
}

int sys_proc_remove(void)
{
	osal_remove_proc_entry(SYS_PROC_NAME, NULL);
	return 0;
}
