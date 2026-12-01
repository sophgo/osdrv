#include "osal.h"
#include "osal_types.h"
#include "base_common.h"
#include "rgn_proc.h"
#include "rgn_debug.h"
#include "comm_video.h"
#include "comm_region.h"
#include "rgn_ctx.h"

#define GENERATE_STRING(STRING)	(#STRING),
#define RGN_PROC_NAME "rgn"

static const char *const MOD_STRING[] = FOREACH_MOD(GENERATE_STRING);
extern struct rgn_ctx rgn_prc_ctx[];

static void _pix_fmt_to_string(enum _pixel_format_e pix_fmt, char *str, int len)
{
	switch (pix_fmt) {
	case PIXEL_FORMAT_8BIT_MODE:
		osal_strncpy(str, "256LUT", len);
		break;
	case PIXEL_FORMAT_ARGB_1555:
		osal_strncpy(str, "ARGB_1555", len);
		break;
	case PIXEL_FORMAT_ARGB_4444:
		osal_strncpy(str, "ARGB_4444", len);
		break;
	case PIXEL_FORMAT_ARGB_8888:
		osal_strncpy(str, "ARGB_8888", len);
		break;
	default:
		osal_strncpy(str, "Unknown Fmt", len);
		break;
	}
}

static int rgn_proc_read(osal_proc_entry *entry)
{
	struct rgn_ctx *prgn_ctx = rgn_prc_ctx;
	int i;
	char c[32];

	if (!prgn_ctx) {
		osal_seq_printf(entry->seqfile, "rgn_prc_ctx = NULL\n");
		return -1;
	}

	osal_seq_printf(entry->seqfile, "\nModule: [RGN], Build Time[%s]\n", OSAL_UTS_VERSION);

	// Region status of overlay
	osal_seq_printf(entry->seqfile, "\n------REGION STATUS OF OVERLAY--------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%20s%10s%10s%10s%20s%20s%10s%10s%7s%12s\n",
		"Hdl", "Type", "Used", "PiFmt", "W", "H", "BgColor", "Phy", "Virt", "Stride", "CnvsNum",
		"Cmpr", "MaxNeedIon");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == OVERLAY_RGN && prgn_ctx[i].created) {
			osal_memset(c, 0, sizeof(c));
			_pix_fmt_to_string(prgn_ctx[i].region.unattr.overlay.pixel_format, c, sizeof(c));

			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%20s%10d%10d%10x%20llx%20lx%10d%10d%7s%12d\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				(prgn_ctx[i].used) ? "Y" : "N",
				c,
				prgn_ctx[i].region.unattr.overlay.size.width,
				prgn_ctx[i].region.unattr.overlay.size.height,
				prgn_ctx[i].region.unattr.overlay.bg_color,
				(unsigned long long)prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].phy_addr,
				(uintptr_t)prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].virt_addr,
				prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].stride,
				prgn_ctx[i].region.unattr.overlay.canvas_num,
				prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].compressed ? "Y" : "N",
				prgn_ctx[i].max_need_ion);
		}
	}

	// Region chn status of overlay
	osal_seq_printf(entry->seqfile, "\n------REGION CHN STATUS OF OVERLAY----------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s%10s%10s%10s\n",
		"Hdl", "Type", "Mod", "Dev", "Chn", "bShow", "X", "Y", "Layer");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == OVERLAY_RGN && prgn_ctx[i].created && prgn_ctx[i].used) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%10d%10d%10s%10d%10d%10d\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				MOD_STRING[prgn_ctx[i].chn.mod_id],
				prgn_ctx[i].chn.dev_id,
				prgn_ctx[i].chn.chn_id,
				(prgn_ctx[i].chn_attr.show) ? "Y" : "N",
				prgn_ctx[i].chn_attr.unchn_attr.overlay_chn.point.x,
				prgn_ctx[i].chn_attr.unchn_attr.overlay_chn.point.y,
				prgn_ctx[i].chn_attr.unchn_attr.overlay_chn.layer);
		}
	}

	// Region status of cover
	osal_seq_printf(entry->seqfile, "\n------REGION STATUS OF COVER----------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s\n", "Hdl", "Type", "Used");
	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == COVER_RGN && prgn_ctx[i].created) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s\n", "#", prgn_ctx[i].handle, prgn_ctx[i].region.type,
				(prgn_ctx[i].used) ? "Y" : "N");
		}
	}

	// Region chn status of rect cover
	osal_seq_printf(entry->seqfile, "\n------REGION CHN STATUS OF RECT COVER-------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s\n%10s%10s%10s%10s%10s%10s%10s\n\n",
		"Hdl", "Type", "Mod", "Dev", "Chn", "bShow",
		"X", "Y", "W", "H", "Color", "Layer", "CoorType");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == COVER_RGN && prgn_ctx[i].created && prgn_ctx[i].used
			&& prgn_ctx[i].chn_attr.unchn_attr.cover_chn.cover_type == AREA_RECT) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%10d%10d%10s\n%10d%10d%10d%10d%10X%10d%10s\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				MOD_STRING[prgn_ctx[i].chn.mod_id],
				prgn_ctx[i].chn.dev_id,
				prgn_ctx[i].chn.chn_id,
				(prgn_ctx[i].chn_attr.show) ? "Y" : "N",
				prgn_ctx[i].chn_attr.unchn_attr.cover_chn.rect.x,
				prgn_ctx[i].chn_attr.unchn_attr.cover_chn.rect.y,
				prgn_ctx[i].chn_attr.unchn_attr.cover_chn.rect.width,
				prgn_ctx[i].chn_attr.unchn_attr.cover_chn.rect.height,
				prgn_ctx[i].chn_attr.unchn_attr.cover_chn.color,
				prgn_ctx[i].chn_attr.unchn_attr.cover_chn.layer,
				(prgn_ctx[i].chn_attr.unchn_attr.cover_chn.coordinate == RGN_ABS_COOR) ?
					"ABS" : "RATIO");
		}
	}

	// Region status of coverex
	osal_seq_printf(entry->seqfile, "\n------REGION STATUS OF COVEREX--------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s\n", "Hdl", "Type", "Used");
	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == COVEREX_RGN && prgn_ctx[i].created) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s\n", "#", prgn_ctx[i].handle, prgn_ctx[i].region.type,
				(prgn_ctx[i].used) ? "Y" : "N");
		}
	}

	// Region chn status of rect coverex
	osal_seq_printf(entry->seqfile, "\n------REGION CHN STATUS OF RECT COVEREX-----------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s\n%10s%10s%10s%10s%10s%10s\n\n",
		"Hdl", "Type", "Mod", "Dev", "Chn", "bShow",
		"X", "Y", "W", "H", "Color", "Layer");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == COVEREX_RGN && prgn_ctx[i].created && prgn_ctx[i].used
			&& prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.cover_type == AREA_RECT) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%10d%10d%10s\n%10d%10d%10d%10d%10X%10d\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				MOD_STRING[prgn_ctx[i].chn.mod_id],
				prgn_ctx[i].chn.dev_id,
				prgn_ctx[i].chn.chn_id,
				(prgn_ctx[i].chn_attr.show) ? "Y" : "N",
				prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.rect.x,
				prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.rect.y,
				prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.rect.width,
				prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.rect.height,
				prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.color,
				prgn_ctx[i].chn_attr.unchn_attr.cover_ex_chn.layer);
		}
	}

	// Region status of overlayex
	osal_seq_printf(entry->seqfile, "\n------REGION STATUS OF OVERLAYEX------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%20s%10s%10s%10s%20s%20s%10s%10s\n",
		"Hdl", "Type", "Used", "PiFmt", "W", "H", "BgColor", "Phy", "Virt", "Stride", "CnvsNum");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == OVERLAYEX_RGN && prgn_ctx[i].created) {
			osal_memset(c, 0, sizeof(c));
			_pix_fmt_to_string(prgn_ctx[i].region.unattr.overlay_ex.pixel_format, c, sizeof(c));

			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%20s%10d%10d%10x%20llx%20lx%10d%10d\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				(prgn_ctx[i].used) ? "Y" : "N",
				c,
				prgn_ctx[i].region.unattr.overlay_ex.size.width,
				prgn_ctx[i].region.unattr.overlay_ex.size.height,
				prgn_ctx[i].region.unattr.overlay_ex.bg_color,
				(unsigned long long)prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].phy_addr,
				(uintptr_t)prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].virt_addr,
				prgn_ctx[i].canvas_info[prgn_ctx[i].canvas_idx].stride,
				prgn_ctx[i].region.unattr.overlay_ex.canvas_num);
		}
	}

	// Region chn status of overlayex
	osal_seq_printf(entry->seqfile, "\n------REGION CHN STATUS OF OVERLAYEX--------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s%10s%10s%10s\n",
		"Hdl", "Type", "Mod", "Dev", "Chn", "bShow", "X", "Y", "Layer");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == OVERLAYEX_RGN && prgn_ctx[i].created && prgn_ctx[i].used) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%10d%10d%10s%10d%10d%10d\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				MOD_STRING[prgn_ctx[i].chn.mod_id],
				prgn_ctx[i].chn.dev_id,
				prgn_ctx[i].chn.chn_id,
				(prgn_ctx[i].chn_attr.show) ? "Y" : "N",
				prgn_ctx[i].chn_attr.unchn_attr.overlay_ex_chn.point.x,
				prgn_ctx[i].chn_attr.unchn_attr.overlay_ex_chn.point.y,
				prgn_ctx[i].chn_attr.unchn_attr.overlay_ex_chn.layer);
		}
	}

	// Region status of mosaic
	osal_seq_printf(entry->seqfile, "\n------REGION STATUS OF MOSAIC--------------------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s\n", "Hdl", "Type", "Used");
	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == MOSAIC_RGN && prgn_ctx[i].created) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s\n", "#", prgn_ctx[i].handle, prgn_ctx[i].region.type,
				(prgn_ctx[i].used) ? "Y" : "N");
		}
	}

	// Region chn status of mosaic
	osal_seq_printf(entry->seqfile, "\n------REGION CHN STATUS OF MOSAIC-----------------------------------\n");
	osal_seq_printf(entry->seqfile, "%10s%10s%10s%10s%10s%10s\n%10s%10s%10s%10s%10s\n\n",
		"Hdl", "Type", "Mod", "Dev", "Chn", "bShow",
		"X", "Y", "W", "H", "BlkSize");

	for (i = 0; i < RGN_MAX_NUM; ++i) {
		if (prgn_ctx[i].region.type == MOSAIC_RGN && prgn_ctx[i].created && prgn_ctx[i].used) {
			osal_seq_printf(entry->seqfile, "%7s%3d%10d%10s%10d%10d%10s\n%10d%10d%10d%10d%10s\n",
				"#",
				prgn_ctx[i].handle,
				prgn_ctx[i].region.type,
				MOD_STRING[prgn_ctx[i].chn.mod_id],
				prgn_ctx[i].chn.dev_id,
				prgn_ctx[i].chn.chn_id,
				(prgn_ctx[i].chn_attr.show) ? "Y" : "N",
				prgn_ctx[i].chn_attr.unchn_attr.mosaic_chn.rect.x,
				prgn_ctx[i].chn_attr.unchn_attr.mosaic_chn.rect.y,
				prgn_ctx[i].chn_attr.unchn_attr.mosaic_chn.rect.width,
				prgn_ctx[i].chn_attr.unchn_attr.mosaic_chn.rect.height,
				(prgn_ctx[i].chn_attr.unchn_attr.mosaic_chn.blk_size) ? "16*16" : "8*8");
		}
	}

	return 0;
}

int rgn_proc_create(void)
{
	osal_proc_entry *entry;

	entry = osal_create_proc_entry(RGN_PROC_NAME, NULL);
	if (entry == NULL) {
		TRACE_RGN(RGN_ERR, "rgn proc creation failed\n");
		return -1;
	}

	entry->read = rgn_proc_read;

	TRACE_RGN(RGN_WARN, "rgn_proc_create done\n");
	return 0;
}

int rgn_proc_remove(void)
{
	osal_remove_proc_entry(RGN_PROC_NAME, NULL);

	return 0;
}
