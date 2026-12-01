#include "osal.h"
#include "cif.h"
#include "cif_comm.h"
#include "comm_errno.h"
#ifdef __KERNEL__
#include <linux/kernel.h>
#else
#include <stdio.h>
#endif

#define MIPI_IF
/* #define DVP_IF */       /* TTL disabled */
/* #define BT601_IF */      /* BT disabled */
/* #define BT656_IF */      /* BT disabled */

/* #define SUBLVDS_IF */    /* SUBLVDS disabled */
/* #define HISPI_IF */    /* HiSPi disabled */
/* #define BT1120_IF */     /* BT disabled */
/* #define CUSTOM0_IF */    /* TTL CUSTOM disabled */
/* #define BT_DEMUX_IF */   /* BT DEMUX disabled */

enum {
	LANE_SKEW_CROSS_CLK,
	LANE_SKEW_CROSS_DATA_NEAR,
	LANE_SKEW_CROSS_DATA_FAR,
	LANE_SKEW_CLK,
	LANE_SKEW_DATA,
	LANE_SKEW_NUM,
};

int snsr_mclk[MAX_CAM_CLK_NUM] = {CAMPLL_FREQ_NONE, CAMPLL_FREQ_NONE,};
extern struct cif_dev *g_cif_pdev;

static int lane_phase[LANE_SKEW_NUM] = {0x00, 0x03, 0x08, 0x00, 0x03};

static int bypass_mac_clk;

const struct sync_code_s default_sync_code = {
	.norm_bk_sav = 0xAB0,
	.norm_bk_eav = 0xB60,
	.norm_sav = 0x800,
	.norm_eav = 0x9D0,
	.n0_bk_sav = 0x2B0,
	.n0_bk_eav = 0x360,
	.n1_bk_sav = 0x6B0,
	.n1_bk_eav = 0x760,
};

static void cif_dump_dev_attr(struct cif_dev *dev,
			      struct combo_dev_attr_s *attr)
{
	int i;
	TRACE_CIF(DBG_DEBUG, "devno = %d, input_mode = %s, mac_clk = %s\n",
		attr->devno,
		_to_string_input_mode(attr->input_mode),
		_to_string_mac_clk(attr->mac_clk));
	TRACE_CIF(DBG_DEBUG, "mclk%d = %s\n",
		attr->mclk.cam, _to_string_mclk(attr->mclk.freq));
	TRACE_CIF(DBG_DEBUG, "width = %d, height = %d\n",
		attr->img_size.width, attr->img_size.height);
	switch (attr->input_mode) {
	case INPUT_MODE_MIPI: {

		TRACE_CIF(DBG_DEBUG, "raw_data_type = %s\n",
			_to_string_raw_data_type(attr->mipi_attr.raw_data_type));

		for (i = 0; i < MIPI_LANE_NUM + 1; i++) {
			TRACE_CIF(DBG_DEBUG, "lane_id[%d] = %d, pn_swap = %s\n", i,
				attr->mipi_attr.lane_id[i],
				attr->mipi_attr.pn_swap[i] ? "True" : "False");
		}
		TRACE_CIF(DBG_DEBUG, "wdr_mode = %s\n",
			_to_string_mipi_wdr_mode(attr->mipi_attr.wdr_mode));
		for (i = 0; i < WDR_VC_NUM; i++) {
			TRACE_CIF(DBG_DEBUG, "data_type[%d] = 0x%x\n",
				i, attr->mipi_attr.data_type[i]);
		}
	}
	break;
	case INPUT_MODE_SUBLVDS:
	case INPUT_MODE_HISPI: {
		int j;

		TRACE_CIF(DBG_DEBUG, "wdr_mode = %s\n",
			_to_string_wdr_mode(attr->lvds_attr.wdr_mode));
		TRACE_CIF(DBG_DEBUG, "sync_mode = %s\n",
			_to_string_lvds_sync_mode(attr->lvds_attr.sync_mode));
		TRACE_CIF(DBG_DEBUG, "raw_data_type = %s\n",
			_to_string_raw_data_type(attr->lvds_attr.raw_data_type));
		TRACE_CIF(DBG_DEBUG, "data_endian = %s\n",
			_to_string_bit_endian(attr->lvds_attr.data_endian));
		TRACE_CIF(DBG_DEBUG, "sync_code_endian = %s\n",
			_to_string_bit_endian(attr->lvds_attr.sync_code_endian));
		for (i = 0; i < MIPI_LANE_NUM + 1; i++) {
			TRACE_CIF(DBG_DEBUG, "lane_id[%d] = %d, pn_swap = %s ", i,
				attr->lvds_attr.lane_id[i],
				attr->lvds_attr.pn_swap[i] ? "True" : "False");
		}
		TRACE_CIF(DBG_DEBUG, "sync code = {\n");
		for (i = 0; i < MIPI_LANE_NUM; i++) {
			TRACE_CIF(DBG_DEBUG, "\t{\n");
			for (j = 0; j < WDR_VC_NUM+1; j++) {
				TRACE_CIF(DBG_DEBUG,
					"\t\t{ %3x, %3x, %3x, %3x },\n",
					attr->lvds_attr.sync_code[i][j][0],
					attr->lvds_attr.sync_code[i][j][1],
					attr->lvds_attr.sync_code[i][j][2],
					attr->lvds_attr.sync_code[i][j][3]);
			}
			TRACE_CIF(DBG_DEBUG, "\t},\n");
		}
		TRACE_CIF(DBG_DEBUG, "}\n");
		TRACE_CIF(DBG_DEBUG, "vsync_type = %s\n",
			_to_string_lvds_vsync_type(attr->lvds_attr.vsync_type.sync_type));
		TRACE_CIF(DBG_DEBUG, "fid = %s\n",
			_to_string_lvds_fid_type(attr->lvds_attr.fid_type.fid));

	}
	break;
	case INPUT_MODE_CMOS:
		break;
	case INPUT_MODE_BT1120:
		break;
	default:
		break;
	}
}

#define LANE_IS_PORT1(x)	((x > 2) ? 1 : 0)
#define IS_SAME_PORT(x, y)	(!((LANE_IS_PORT1(x))^(LANE_IS_PORT1(y))))

#define PAD_CTRL_PU		BIT(2)
#define PAD_CTRL_PD		BIT(3)
#define PSD_CTRL_OFFSET(n)	((5 - n) * 8)

#ifdef MIPI_IF
static int _cif_set_attr_mipi(struct cif_dev *dev,
			      struct cif_ctx *ctx,
			      struct mipi_dev_attr_s *attr,
				  uint32_t devno)
{
	struct combo_dev_attr_s *combo =
		container_of(attr, struct combo_dev_attr_s, mipi_attr);
	struct cif_param *param = ctx->cur_config;
	struct param_csi *csi = &param->cfg.csi;
	struct mipi_demux_info_s *info = &attr->demux;
	uint32_t tbl = 0x1F;
	int i, j = 0, clk_port = 0;
	uint32_t value;

	param->type = CIF_TYPE_CSI;
	/* config the bit mode. */
	switch (attr->raw_data_type) {
	case RAW_DATA_8BIT:
		csi->fmt = CSI_RAW_8;
		csi->decode_type = 0x2A;
		break;
	case RAW_DATA_10BIT:
		csi->fmt = CSI_RAW_10;
		csi->decode_type = 0x2B;
		break;
	case RAW_DATA_12BIT:
		csi->fmt = CSI_RAW_12;
		csi->decode_type = 0x2C;
		break;
	case YUV422_8BIT:
		csi->fmt = CSI_YUV422_8B;
		csi->decode_type = 0x1E;
		break;
	case YUV422_10BIT:
		csi->fmt = CSI_YUV422_10B;
		csi->decode_type = 0x1F;
		break;
	default:
		return OSAL_EINVAL;
	}
	/* config the lane id */
	for (i = 0; i < CIF_LANE_NUM; i++) {
		if (attr->lane_id[i] < 0)
			continue;
		if (attr->lane_id[i] >= CIF_PHY_LANE_NUM)
			return OSAL_EINVAL;
		if (!i) {
			clk_port = LANE_IS_PORT1(attr->lane_id[i]);
		} else {
			if (LANE_IS_PORT1(attr->lane_id[i]) != clk_port) {
				clk_port = -1;
			}
		}
		cif_set_lane_id(ctx, i, attr->lane_id[i], attr->pn_swap[i]);
		/* clear pad ctrl pu/pd */
		if (dev->pad_ctrl) {
			value = osal_reg_read32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]));
			value &= ~(PAD_CTRL_PU | PAD_CTRL_PD);
			osal_reg_write32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]), value);
			value = osal_reg_read32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]) + 4);
			value &= ~(PAD_CTRL_PU | PAD_CTRL_PD);
			osal_reg_write32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]) + 4, value);
		}
		tbl &= ~(1<<attr->lane_id[i]);
		j++;
	}
	csi->lane_num = j - 1;
	while (ffs(tbl)) {
		uint32_t idx = (uint32_t)ffs(tbl) - 1;

		cif_set_lane_id(ctx, j++, idx, 0);
		tbl &= ~(1 << idx);
	}
	/* config  clock buffer direction.
	 * 1. When clock is between 0~2 and 1c4d, direction is P0->P1.
	 * 2. When clock is between 3~5 and 1c4d, direction is P1->P0.
	 * 3. When clock and data is between 0~2 and 1c2d, direction bit is freerun.
	 * 4. When clock is between 0~2 but data is not, direction is P0->P1.
	 * 5. When clock and data is between 3~5 and 1c2d and mac1 is used, direction bit is freerun.
	 * 6. When clock is between 3~5 but data is not, direction is P1->P0.
	 */
	if (csi->lane_num == 4) {
		if (LANE_IS_PORT1(attr->lane_id[0]))
			cif_set_clk_dir(ctx, CIF_CLK_P12P0);
		else
			cif_set_clk_dir(ctx, CIF_CLK_P02P1);

		for (i = 0; (i < csi->lane_num + 1); i++) {
			if (!i) {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_CLK]);
			} else if (IS_SAME_PORT(attr->lane_id[0], attr->lane_id[i])) {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_DATA_NEAR]);
			} else {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_DATA_FAR]);
			}
		}
	} else if (csi->lane_num > 0) {
		if (ctx->mac_num || !clk_port) {
			cif_set_clk_dir(ctx, CIF_CLK_FREERUN);
		} else {
			if (LANE_IS_PORT1(attr->lane_id[0])) {
				cif_set_clk_dir(ctx, CIF_CLK_P12P0);
			} else {
				cif_set_clk_dir(ctx, CIF_CLK_P02P1);
			}
		}
		/* if clk and data are in the same port.*/
		if (clk_port > 0) {
			for (i = 0; i < (csi->lane_num + 1); i++) {
				if (!i) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CLK]);
				} else {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_DATA]);
				}
			}
		} else {
			for (i = 0; i < (csi->lane_num + 1); i++) {
				if (!i) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_CLK]);
				} else if (IS_SAME_PORT(attr->lane_id[0], attr->lane_id[i])) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_DATA_NEAR]);
				} else {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_DATA_FAR]);
				}
			}
		}
	} else
		return OSAL_EINVAL;

	/* config the dphy seting. */
	if (attr->dphy.enable)
		cif_set_hs_settle(ctx, attr->dphy.hs_settle);
	/* config the wdr mode. */
	switch (attr->wdr_mode) {
	case MIPI_WDR_MODE_NONE:
		break;
	case MIPI_WDR_MODE_DT:
		csi->hdr_mode = CSI_HDR_MODE_DT;
		for (i = 0; i < MAX_WDR_FRAME_NUM; i++)
			csi->data_type[i] = attr->data_type[i];
		break;
	case MIPI_WDR_MODE_MANUAL:
		param->hdr_manual = combo->wdr_manu.manual_en;
		param->hdr_shift = combo->wdr_manu.l2s_distance;
		param->hdr_vsize = combo->wdr_manu.lsef_length;
		param->hdr_rm_padding = combo->wdr_manu.discard_padding_lines;
		cif_hdr_manual_config(ctx, param, !!combo->wdr_manu.update);
		break;
	case MIPI_WDR_MODE_VC:
		csi->hdr_mode = CSI_HDR_MODE_VC;
		break;
	case MIPI_WDR_MODE_DOL:
		csi->hdr_mode = CSI_HDR_MODE_DOL;
		break;
	default:
		return OSAL_EINVAL;
	}
	/* config vc mapping */
	if (info->demux_en) {
		for (i = 0; i < MIPI_DEMUX_NUM; i++) {
			csi->vc_mapping[i] = info->vc_mapping[i];
		}
	} else {
		for (i = 0; i < MIPI_DEMUX_NUM; i++) {
			csi->vc_mapping[i] = i;
		}
	}

	param->hdr_en = (attr->wdr_mode != MIPI_WDR_MODE_NONE);
	cif_streaming(ctx, 1, param->hdr_en);

	return 0;
}
#endif //MIPI_IF

#ifdef SUBLVDS_IF
static int _cif_set_lvds_vsync_type(struct cif_ctx *ctx,
				    struct lvds_dev_attr_s *attr,
				    struct param_sublvds *sublvds)
{
	struct combo_dev_attr_s *combo =
		container_of(attr, struct combo_dev_attr_s, lvds_attr);
	struct lvds_vsync_type_s *type = &attr->vsync_type;
	struct link *link = container_of(ctx, struct link, cif_ctx);

	switch (type->sync_type) {
	case LVDS_VSYNC_NORMAL:
		sublvds->hdr_mode = CIF_SLVDS_HDR_PAT1;
		/* [TODO] use other api to set the fp */
		link->distance_fp = 15;
		cif_set_lvds_vsync_gen(ctx, 15);
		break;
	case LVDS_VSYNC_HCONNECT:
		sublvds->hdr_mode = CIF_SLVDS_HDR_PAT2;
		/* [TODO] use other api to set the fp */
		link->distance_fp = 1;
		cif_set_lvds_vsync_gen(ctx, 1);
		sublvds->hdr_hblank[0] = type->hblank1;
		sublvds->hdr_hblank[1] = type->hblank2;
		sublvds->h_size = combo->img_size.width;
		/* [TODO] use other api to strip the info line*/
		/* strip the top info line. */
		cif_crop_info_line(ctx, 1, 1);
		break;
	default:
		return OSAL_EINVAL;
	}

	return 0;
}

static int _cif_set_attr_sublvds(struct cif_dev *dev,
				 struct cif_ctx *ctx,
				 struct lvds_dev_attr_s *attr,
				 uint32_t devno)
{
	struct cif_param *param = ctx->cur_config;
	struct link *link = container_of(ctx, struct link, cif_ctx);
	struct param_sublvds *sublvds = &param->cfg.sublvds;
	struct sublvds_sync_code *sc;
	uint32_t tbl = 0x1FF;
	int i, j = 0, clk_port = 0;
	int rc = 0;
	uint32_t value;

	param->type = CIF_TYPE_SUBLVDS;
	/* config the bit mode. */
	switch (attr->raw_data_type) {
	case RAW_DATA_8BIT:
		sublvds->fmt = CIF_SLVDS_8_BIT;
		break;
	case RAW_DATA_10BIT:
		sublvds->fmt = CIF_SLVDS_10_BIT;
		break;
	case RAW_DATA_12BIT:
		sublvds->fmt = CIF_SLVDS_12_BIT;
		break;
	default:
		return OSAL_EINVAL;
	}
	/* config the endian. */
	if (attr->data_endian == LVDS_ENDIAN_BIG &&
	    attr->sync_code_endian == LVDS_ENDIAN_BIG) {
		sublvds->endian = CIF_SLVDS_ENDIAN_MSB;
		sublvds->wrap_endian = CIF_SLVDS_ENDIAN_MSB;

	} else if (attr->data_endian == LVDS_ENDIAN_LITTLE &&
		   attr->sync_code_endian == LVDS_ENDIAN_BIG) {
		sublvds->endian = CIF_SLVDS_ENDIAN_LSB;
		sublvds->wrap_endian = CIF_SLVDS_ENDIAN_MSB;

	} else if (attr->data_endian == LVDS_ENDIAN_BIG &&
		   attr->sync_code_endian == LVDS_ENDIAN_LITTLE) {
		sublvds->endian = CIF_SLVDS_ENDIAN_LSB;
		sublvds->wrap_endian = CIF_SLVDS_ENDIAN_LSB;
	} else {
		sublvds->endian = CIF_SLVDS_ENDIAN_MSB;
		sublvds->wrap_endian = CIF_SLVDS_ENDIAN_LSB;
	}
	/* check the sync mode. */
	if (attr->sync_mode != LVDS_SYNC_MODE_SAV)
		return OSAL_EINVAL;
	/* config the lane id*/
	for (i = 0; i < CIF_LANE_NUM; i++) {
		if (attr->lane_id[i] < 0) {
			continue;
		}
		if (attr->lane_id[i] >= CIF_PHY_LANE_NUM) {
			return OSAL_EINVAL;
		}
		if (!i) {
			clk_port = LANE_IS_PORT1(attr->lane_id[i]);
		} else {
			if (LANE_IS_PORT1(attr->lane_id[i]) != clk_port)
				clk_port = -1;
		}
		cif_set_lane_id(ctx, i, attr->lane_id[i], attr->pn_swap[i]);
		/* clear pad ctrl pu/pd */
		if (dev->pad_ctrl) {
			value = osal_reg_read32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]));
			value &= ~(PAD_CTRL_PU | PAD_CTRL_PD);
			osal_reg_write32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]), value);
			value = osal_reg_read32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]) + 4);
			value &= ~(PAD_CTRL_PU | PAD_CTRL_PD);
			osal_reg_write32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]) + 4, value);
		}
		tbl &= ~(1<<attr->lane_id[i]);
		j++;
	}
	sublvds->lane_num = j - 1;
	while (ffs(tbl)) {
		uint32_t idx = (uint32_t)ffs(tbl) - 1;

		cif_set_lane_id(ctx, j++, idx, 0);
		tbl &= ~(1 << idx);
	}

	/* config  clock buffer direction.
	 * 1. When clock is between 0~2 and 1c4d, direction is P0->P1.
	 * 2. When clock is between 3~5 and 1c4d, direction is P1->P0.
	 * 3. When clock and data is between 0~2 and 1c2d, direction bit is freerun.
	 * 4. When clock is between 0~2 but data is not, direction is P0->P1.
	 * 5. When clock and data is between 3~5 and 1c2d and mac1 is used, direction bit is freerun.
	 * 6. When clock is between 3~5 but data is not, direction is P1->P0.
	 */
	if (sublvds->lane_num == 4) {
		if (LANE_IS_PORT1(attr->lane_id[0]))
			cif_set_clk_dir(ctx, CIF_CLK_P12P0);
		else
			cif_set_clk_dir(ctx, CIF_CLK_P02P1);
		for (i = 0; (i < sublvds->lane_num + 1); i++) {
			if (!i) {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_CLK]);
			} else if (IS_SAME_PORT(attr->lane_id[0], attr->lane_id[i])) {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_DATA_NEAR]);
			} else {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_DATA_FAR]);
			}
		}
	} else if (sublvds->lane_num > 0) {
		if (ctx->mac_num || !clk_port) {
			cif_set_clk_dir(ctx, CIF_CLK_FREERUN);
		} else {
			if (LANE_IS_PORT1(attr->lane_id[0]))
				cif_set_clk_dir(ctx, CIF_CLK_P12P0);
			else
				cif_set_clk_dir(ctx, CIF_CLK_P02P1);
		}
		/* if clk and data are in the same port.*/
		if (clk_port > 0) {
			for (i = 0; i < (sublvds->lane_num + 1); i++) {
				if (!i) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CLK]);
				} else {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_DATA]);
				}
			}
		} else {
			for (i = 0; i < (sublvds->lane_num + 1); i++) {
				if (!i) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_CLK]);
				} else if (IS_SAME_PORT(attr->lane_id[0], attr->lane_id[i])) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_DATA_NEAR]);
				} else {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_DATA_FAR]);
				}
			}
		}
	} else
		return OSAL_EINVAL;

	/* config the sync code */
	osal_memcpy(&sublvds->sync_code, &default_sync_code,
	       sizeof(default_sync_code));
	sc = &sublvds->sync_code.slvds;
	sc->n0_lef_sav = attr->sync_code[0][0][0];
	sc->n0_lef_eav = attr->sync_code[0][0][1];
	sc->n1_lef_sav = attr->sync_code[0][0][2];
	sc->n1_lef_eav = attr->sync_code[0][0][3];
	sc->n0_sef_sav = attr->sync_code[0][1][0];
	sc->n0_sef_eav = attr->sync_code[0][1][1];
	sc->n1_sef_sav = attr->sync_code[0][1][2];
	sc->n1_sef_eav = attr->sync_code[0][1][3];
	sc->n0_lsef_sav = attr->sync_code[0][2][0];
	sc->n0_lsef_eav = attr->sync_code[0][2][1];
	sc->n1_lsef_sav = attr->sync_code[0][2][2];
	sc->n1_lsef_eav = attr->sync_code[0][2][3];

	/* config the wdr */
	switch (attr->wdr_mode) {
	case CIF_WDR_MODE_NONE:
		/* [TODO] use other api to set the fp */
		link->distance_fp = 6;
		cif_set_lvds_vsync_gen(ctx, 6);
		break;
	case CIF_WDR_MODE_DOL_2F:
	case CIF_WDR_MODE_DOL_3F:
		/* [TODO] 3 exposure hdr hw is not ready. */
		/* config th Vsync type */
		rc = _cif_set_lvds_vsync_type(ctx, attr, sublvds);
		if (rc < 0)
			return rc;
		break;
	default:
		return OSAL_EINVAL;
	}
	param->hdr_en = (attr->wdr_mode != CIF_WDR_MODE_NONE);
	/* [TODO] config the fid type. */
	cif_streaming(ctx, 1, attr->wdr_mode != CIF_WDR_MODE_NONE);

	return 0;
}
#endif // SUBLVDS_IF

#ifdef HISPI_IF
static int _cif_set_hispi_vsync_type(struct cif_ctx *ctx,
				     struct lvds_dev_attr_s *attr,
				     struct cif_param *param)
{
	struct combo_dev_attr_s *combo =
		container_of(attr, struct combo_dev_attr_s, lvds_attr);
	struct lvds_vsync_type_s *type = &attr->vsync_type;

	switch (type->sync_type) {
	case LVDS_VSYNC_NORMAL:
		break;
	case LVDS_VSYNC_SHARE:
		param->hdr_manual = combo->wdr_manu.manual_en;
		param->hdr_shift = combo->wdr_manu.l2s_distance;
		param->hdr_vsize = combo->wdr_manu.lsef_length;
		param->hdr_rm_padding = combo->wdr_manu.discard_padding_lines;
		cif_hdr_manual_config(ctx, param, !!combo->wdr_manu.update);
		break;
	default:
		return OSAL_EINVAL;
	}

	return 0;
}

static int _cif_set_attr_hispi(struct cif_dev *dev,
			       struct cif_ctx *ctx,
			       struct lvds_dev_attr_s *attr,
				   uint32_t devno)
{
	struct combo_dev_attr_s *combo =
		container_of(attr, struct combo_dev_attr_s, lvds_attr);
	struct cif_param *param = ctx->cur_config;
	struct param_hispi *hispi = &param->cfg.hispi;
	struct hispi_sync_code *sc;
	uint32_t tbl = 0x1FF;
	int i, j = 0, clk_port = 0;
	int rc = 0;
	uint32_t value;

	param->type = CIF_TYPE_HISPI;
	/* config the bit mode. */
	switch (attr->raw_data_type) {
	case RAW_DATA_8BIT:
		hispi->fmt = CIF_SLVDS_8_BIT;
		break;
	case RAW_DATA_10BIT:
		hispi->fmt = CIF_SLVDS_10_BIT;
		break;
	case RAW_DATA_12BIT:
		hispi->fmt = CIF_SLVDS_12_BIT;
		break;
	default:
		return OSAL_EINVAL;
	}
	/* config the endian. */
	if (attr->data_endian == LVDS_ENDIAN_BIG &&
	    attr->sync_code_endian == LVDS_ENDIAN_BIG) {
		hispi->endian = CIF_SLVDS_ENDIAN_MSB;
		hispi->wrap_endian = CIF_SLVDS_ENDIAN_MSB;
	} else if (attr->data_endian == LVDS_ENDIAN_LITTLE &&
		   attr->sync_code_endian == LVDS_ENDIAN_BIG) {
		hispi->endian = CIF_SLVDS_ENDIAN_LSB;
		hispi->wrap_endian = CIF_SLVDS_ENDIAN_MSB;
	} else if (attr->data_endian == LVDS_ENDIAN_BIG &&
		   attr->sync_code_endian == LVDS_ENDIAN_LITTLE) {
		hispi->endian = CIF_SLVDS_ENDIAN_LSB;
		hispi->wrap_endian = CIF_SLVDS_ENDIAN_LSB;
	} else {
		hispi->endian = CIF_SLVDS_ENDIAN_MSB;
		hispi->wrap_endian = CIF_SLVDS_ENDIAN_LSB;
	}
	/* check the sync mode. */
	if (attr->sync_mode == LVDS_SYNC_MODE_SOF) {
		hispi->mode = CIF_HISPI_MODE_PKT_SP;
	} else if (attr->sync_mode == LVDS_SYNC_MODE_SAV) {
		hispi->mode = CIF_HISPI_MODE_STREAM_SP;
		hispi->h_size = combo->img_size.width;
	} else {
		return OSAL_EINVAL;
	}
	/* config the lane id*/
	for (i = 0; i < CIF_LANE_NUM; i++) {
		if (attr->lane_id[i] < 0)
			continue;
		if (attr->lane_id[i] >= CIF_PHY_LANE_NUM)
			return OSAL_EINVAL;
		if (!i) {
			clk_port = LANE_IS_PORT1(attr->lane_id[i]);
		} else {
			if (LANE_IS_PORT1(attr->lane_id[i]) != clk_port)
				clk_port = -1;
		}
		cif_set_lane_id(ctx, i, attr->lane_id[i], attr->pn_swap[i]);
		/* clear pad ctrl pu/pd */
		if (dev->pad_ctrl) {
			value = osal_reg_read32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]));
			value &= ~(PAD_CTRL_PU | PAD_CTRL_PD);
			osal_reg_write32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]), value);
			value = osal_reg_read32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]) + 4);
			value &= ~(PAD_CTRL_PU | PAD_CTRL_PD);
			osal_reg_write32(dev->pad_ctrl + PSD_CTRL_OFFSET(attr->lane_id[i]) + 4, value);
		}
		tbl &= ~(1<<attr->lane_id[i]);
		j++;
	}
	hispi->lane_num = j - 1;
	while (ffs(tbl)) {
		uint32_t idx = (uint32_t)ffs(tbl) - 1;

		cif_set_lane_id(ctx, j++, idx, 0);
		tbl &= ~(1 << idx);
	}
	/* config  clock buffer direction.
	 * 1. When clock is between 0~2 and 1c4d, direction is P0->P1.
	 * 2. When clock is between 3~5 and 1c4d, direction is P1->P0.
	 * 3. When clock and data is between 0~2 and 1c2d, direction bit is freerun.
	 * 4. When clock is between 0~2 but data is not, direction is P0->P1.
	 * 5. When clock and data is between 3~5 and 1c2d and mac1 is used, direction bit is freerun.
	 * 6. When clock is between 3~5 but data is not, direction is P1->P0.
	 */
	if (hispi->lane_num == 4) {
		if (LANE_IS_PORT1(attr->lane_id[0]))
			cif_set_clk_dir(ctx, CIF_CLK_P12P0);
		else
			cif_set_clk_dir(ctx, CIF_CLK_P02P1);
		for (i = 0; (i < hispi->lane_num + 1); i++) {
			if (!i) {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_CLK]);
			} else if (IS_SAME_PORT(attr->lane_id[0], attr->lane_id[i])) {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_DATA_NEAR]);
			} else {
				cif_set_lane_deskew(ctx, attr->lane_id[i],
						lane_phase[LANE_SKEW_CROSS_DATA_FAR]);
			}
		}
	} else if (hispi->lane_num > 0) {
		if (ctx->mac_num || !clk_port) {
			cif_set_clk_dir(ctx, CIF_CLK_FREERUN);
		} else {
			if (LANE_IS_PORT1(attr->lane_id[0]))
				cif_set_clk_dir(ctx, CIF_CLK_P12P0);
			else
				cif_set_clk_dir(ctx, CIF_CLK_P02P1);
		}
		/* if clk and data are in the same port.*/
		if (clk_port > 0) {
			for (i = 0; i < (hispi->lane_num + 1); i++) {
				if (!i) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CLK]);
				} else {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_DATA]);
				}
			}
		} else {
			for (i = 0; i < (hispi->lane_num + 1); i++) {
				if (!i) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_CLK]);
				} else if (IS_SAME_PORT(attr->lane_id[0], attr->lane_id[i])) {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_DATA_NEAR]);
				} else {
					cif_set_lane_deskew(ctx, attr->lane_id[i],
							lane_phase[LANE_SKEW_CROSS_DATA_FAR]);
				}
			}
		}
	} else
		return OSAL_EINVAL;

	/* config the sync code */
	osal_memcpy(&hispi->sync_code, &default_sync_code,
	       sizeof(default_sync_code));
	sc = &hispi->sync_code.hispi;
	sc->t1_sol = attr->sync_code[0][0][0];
	sc->t1_eol = attr->sync_code[0][0][1];
	sc->t1_sof = attr->sync_code[0][0][2];
	sc->t1_eof = attr->sync_code[0][0][3];
	sc->t2_sol = attr->sync_code[0][1][0];
	sc->t2_eol = attr->sync_code[0][1][1];
	sc->t2_sof = attr->sync_code[0][1][2];
	sc->t2_eof = attr->sync_code[0][1][3];
	sc->vsync_gen = sc->t1_sof;

	/* config the wdr */
	switch (attr->wdr_mode) {
	case CIF_WDR_MODE_NONE:
	case CIF_WDR_MODE_2F:
	case CIF_WDR_MODE_3F: /* [TODO] 3 exposure hdr hw is not ready. */
		break;
	default:
		return OSAL_EINVAL;
	}
	/* config th Vsync type */
	rc = _cif_set_hispi_vsync_type(ctx, attr, param);
	if (rc < 0)
		return rc;

	param->hdr_en = (attr->wdr_mode != CIF_WDR_MODE_NONE);
	/* [TODO] config the fid type. */
	cif_streaming(ctx, 1, attr->wdr_mode != CIF_WDR_MODE_NONE);

	return 0;
}
#endif // HISPI_IF

#ifdef DVP_IF
#ifndef FPGA_TESTING
static void cif_config_pinmux(enum ttl_src_e vi, uint32_t pad)
{
	if (vi == TTL_VI_SRC_VI0) {
		switch (pad) {
		case 0:
			osal_pinmux_config(PAD_MIPIRX4P, VI0_D_0);
			break;
		case 1:
			osal_pinmux_config(PAD_MIPIRX3N, VI0_D_1);
			break;
		case 2:
			osal_pinmux_config(PAD_MIPIRX3P, VI0_D_2);
			break;
		case 3:
			osal_pinmux_config(PAD_MIPIRX2N, VI0_D_3);
			break;
		case 4:
			osal_pinmux_config(PAD_MIPIRX2P, VI0_D_4);
			break;
		case 5:
			osal_pinmux_config(PAD_MIPIRX1N, VI0_D_5);
			break;
		case 6:
			osal_pinmux_config(PAD_MIPIRX1P, VI0_D_6);
			break;
		case 7:
			osal_pinmux_config(PAD_MIPIRX0N, VI0_D_7);
			break;
		case 8:
			osal_pinmux_config(PAD_MIPIRX0P, VI0_D_8);
			break;
		case 9:
			osal_pinmux_config(PAD_MIPI_TXM0, VI0_D_9);
			break;
		case 10:
			osal_pinmux_config(PAD_MIPI_TXP0, VI0_D_10);
			break;
		case 11:
			osal_pinmux_config(PAD_MIPI_TXM1, VI0_D_11);
			break;
		case 12:
			osal_pinmux_config(PAD_MIPI_TXP1, VI0_D_12);
			break;
		case 13:
			osal_pinmux_config(PAD_MIPI_TXM2, VI0_D_13);
			break;
		case 14:
			osal_pinmux_config(PAD_MIPI_TXP2, VI0_D_14);
			break;
		case 15:
			osal_pinmux_config(PAD_MIPI_TXM4, VI0_D_15);
			break;
		case 16:
			osal_pinmux_config(PAD_MIPI_TXP4, VI0_D_16);
			break;
		case 17:
			osal_pinmux_config(PAD_MIPI_TXM3, VI0_D_17);
			break;
		case 18:
			osal_pinmux_config(PAD_MIPI_TXP3, VI0_D_18);
			break;
		default:
			break;
		}
	} else if (vi == TTL_VI_SRC_VI1) {
		switch (pad) {
		case 0:
			osal_pinmux_config(VIVO_D0, VI1_D_0);
			break;
		case 1:
			osal_pinmux_config(VIVO_D1, VI1_D_1);
			break;
		case 2:
			osal_pinmux_config(VIVO_D2, VI1_D_2);
			break;
		case 3:
			osal_pinmux_config(VIVO_D3, VI1_D_3);
			break;
		case 4:
			osal_pinmux_config(VIVO_D4, VI1_D_4);
			break;
		case 5:
			osal_pinmux_config(VIVO_D5, VI1_D_5);
			break;
		case 6:
			osal_pinmux_config(VIVO_D6, VI1_D_6);
			break;
		case 7:
			osal_pinmux_config(VIVO_D7, VI1_D_7);
			break;
		case 8:
			osal_pinmux_config(VIVO_D8, VI1_D_8);
			break;
		case 9:
			osal_pinmux_config(VIVO_D9, VI1_D_9);
			break;
		case 10:
			osal_pinmux_config(VIVO_D10, VI1_D_10);
			break;
		default:
			break;
		}
	} else if (vi == TTL_VI_SRC_VI2) {
		switch (pad) {
		case 0:
			osal_pinmux_config(VIVO_D0, VI2_D_0);
			break;
		case 1:
			osal_pinmux_config(VIVO_D1, VI2_D_1);
			break;
		case 2:
			osal_pinmux_config(VIVO_D2, VI2_D_2);
			break;
		case 3:
			osal_pinmux_config(VIVO_D3, VI2_D_3);
			break;
		case 4:
			osal_pinmux_config(VIVO_D4, VI2_D_4);
			break;
		case 5:
			osal_pinmux_config(VIVO_D5, VI2_D_5);
			break;
		case 6:
			osal_pinmux_config(VIVO_D6, VI2_D_6);
			break;
		case 7:
			osal_pinmux_config(VIVO_D7, VI2_D_7);
			break;
		default:
			break;
		}
	}
}

#endif//FPGA_TESTING

static int _cif_set_attr_cmos(struct cif_dev *dev,
			      struct cif_ctx *ctx,
			      struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_ttl *ttl = &param->cfg.ttl;
	enum ttl_src_e vi = attr->ttl_attr.vi;
	int i;

	if (vi == TTL_VI_SRC_VI2)
		return OSAL_EINVAL;

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->ttl_attr.func[i] < 0)
			continue;
		if (attr->ttl_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;
		cif_set_ttl_pinmux(ctx, (enum ttl_vi_from_e)vi, i, attr->ttl_attr.func[i]);
#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->ttl_attr.func[i]);
#endif
	}
#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		osal_pinmux_config(PAD_MIPIRX4N, VI0_CLK);
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif
	switch (attr->ttl_attr.raw_data_type) {
	case RAW_DATA_8BIT:
		ttl->sensor_fmt = TTL_SENSOR_8_BIT;
		break;
	case RAW_DATA_10BIT:
		ttl->sensor_fmt = TTL_SENSOR_10_BIT;
		break;
	case RAW_DATA_12BIT:
		ttl->sensor_fmt = TTL_SENSOR_12_BIT;
		break;
	default:
		return OSAL_EINVAL;
	}

	switch (attr->ttl_attr.ttl_fmt) {
	case TTL_SYNC_PAT:
		ttl->fmt = TTL_SYNC_PAT_SENSOR;
		break;
	case TTL_VHS_11B:
		ttl->fmt = TTL_VHS_SENSOR;
		break;
	case TTL_VDE_11B:
		ttl->fmt = TTL_VDE_SENSOR;
		break;
	case TTL_VSDE_11B:
		ttl->fmt = TTL_VSDE_SENSOR;
		break;
	default:
		return OSAL_EINVAL;
	}

	param->type = CIF_TYPE_TTL;
	ttl->vi_from = (enum ttl_vi_from_e)vi;
	ttl->vi_sel = VI_RAW;

	cif_streaming(ctx, 1, 0);

	return 0;
}
#endif // DVP_IF

#ifdef BT1120_IF
static int _cif_set_attr_bt1120(struct cif_dev *dev,
				struct cif_ctx *ctx,
				struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_ttl *ttl = &param->cfg.ttl;
	struct link *link = container_of(ctx, struct link, cif_ctx);
	enum ttl_src_e vi = attr->ttl_attr.vi;
	int i;

	if (vi == TTL_VI_SRC_VI2)
		return OSAL_EINVAL;

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->ttl_attr.func[i] < 0)
			continue;
		if (attr->ttl_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;
		cif_set_ttl_pinmux(ctx, (enum ttl_vi_from_e)vi, i, attr->ttl_attr.func[i]);
#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->ttl_attr.func[i]);
#endif
	}
#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		osal_pinmux_config(PAD_MIPIRX4N, VI0_CLK);
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif
	param->type = CIF_TYPE_TTL;
	ttl->fmt = TTL_SYNC_PAT_17B_BT1120;
	ttl->width = attr->img_size.width - 1;
	ttl->height = attr->img_size.height - 1;
	ttl->sensor_fmt = TTL_SENSOR_12_BIT;
	ttl->clk_inv = link->clk_edge;
	ttl->vi_sel = VI_BT1120;
	ttl->v_bp = (!attr->ttl_attr.v_bp) ? 9 : attr->ttl_attr.v_bp;
	ttl->h_bp = (!attr->ttl_attr.h_bp) ? 8 : attr->ttl_attr.h_bp;

	cif_streaming(ctx, 1, 0);

	return 0;
}
#endif // BT1120_IF

#ifdef BT601_IF
static int _cif_set_attr_bt601(struct cif_dev *dev,
				       struct cif_ctx *ctx,
				       struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_ttl *ttl = &param->cfg.ttl;
	struct link *link = container_of(ctx, struct link, cif_ctx);
	enum ttl_src_e vi = attr->ttl_attr.vi;
	int i;

	if (vi == TTL_VI_SRC_VI2)
		return OSAL_EINVAL;

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->ttl_attr.func[i] < 0)
			continue;
		if (attr->ttl_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;
		cif_set_ttl_pinmux(ctx, (enum ttl_vi_from_e)vi, i, attr->ttl_attr.func[i]);
#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->ttl_attr.func[i]);
#endif
	}
#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		osal_pinmux_config(PAD_MIPIRX4N, VI0_CLK);
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif
	switch (attr->ttl_attr.raw_data_type) {
	case RAW_DATA_8BIT:
		ttl->sensor_fmt = TTL_SENSOR_8_BIT;
		break;
	case RAW_DATA_10BIT:
		ttl->sensor_fmt = TTL_SENSOR_10_BIT;
		break;
	case RAW_DATA_12BIT:
		ttl->sensor_fmt = TTL_SENSOR_12_BIT;
		break;
	default:
		return OSAL_EINVAL;
	}

	switch (attr->ttl_attr.ttl_fmt) {
	case TTL_VHS_11B:
		ttl->fmt = TTL_VHS_11B_BT601;
		break;
	case TTL_VHS_19B:
		ttl->fmt = TTL_VHS_19B_BT601;
		break;
	case TTL_VDE_11B:
		ttl->fmt = TTL_VDE_11B_BT601;
		break;
	case TTL_VDE_19B:
		ttl->fmt = TTL_VDE_19B_BT601;
		break;
	case TTL_VSDE_11B:
		ttl->fmt = TTL_VSDE_11B_BT601;
		break;
	case TTL_VSDE_19B:
		ttl->fmt = TTL_VSDE_19B_BT601;
		break;
	default:
		return OSAL_EINVAL;
	}

	param->type = CIF_TYPE_TTL;
	ttl->vi_from = (enum ttl_vi_from_e)vi;
	ttl->width = attr->img_size.width - 1;
	ttl->height = attr->img_size.height - 1;
	ttl->clk_inv = link->clk_edge;
	ttl->vi_sel = VI_BT601;
	ttl->v_bp = (!attr->ttl_attr.v_bp) ? 0x23 : attr->ttl_attr.v_bp;
	ttl->h_bp = (!attr->ttl_attr.h_bp) ? 0xbf : attr->ttl_attr.h_bp;

	cif_streaming(ctx, 1, 0);

	return 0;
}
#endif // BT601_IF

#ifdef BT_DEMUX_IF
static int _cif_set_attr_bt_demux(struct cif_dev *dev,
					struct cif_ctx *ctx,
					struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_btdemux *btdemux = &param->cfg.btdemux;
	struct link *link = container_of(ctx, struct link, cif_ctx);
	struct bt_demux_attr_s *info = &attr->bt_demux_attr;
#ifndef FPGA_TESTING
	enum ttl_src_e vi = info->vi;
#endif
	int i;

#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		TRACE_CIF(DBG_ERR, "BT_DEMUX can not use VI0\n");
		return OSAL_EINVAL;
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->bt_demux_attr.func[i] < 0)
			continue;
		if (attr->bt_demux_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;

#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->bt_demux_attr.func[i]);
#endif
	}
	param->type = CIF_TYPE_BT_DMUX;
	btdemux->fmt = TTL_SYNC_PAT_9B_BT656;
	btdemux->width = attr->img_size.width - 1;
	btdemux->height = attr->img_size.height - 1;
	btdemux->clk_inv = link->clk_edge;
	btdemux->v_fp = (!info->v_fp) ? 0x0f : info->v_fp;
	btdemux->h_fp = (!info->h_fp) ? 0x0f : info->h_fp;
	btdemux->sync_code_part_a[0] = info->sync_code_part_a[0];
	btdemux->sync_code_part_a[1] = info->sync_code_part_a[1];
	btdemux->sync_code_part_a[2] = info->sync_code_part_a[2];
	for (i = 0; i < BT_DEMUX_NUM; i++) {
		btdemux->sync_code_part_b[i].sav_vld = info->sync_code_part_b[i].sav_vld;
		btdemux->sync_code_part_b[i].sav_blk = info->sync_code_part_b[i].sav_blk;
		btdemux->sync_code_part_b[i].eav_vld = info->sync_code_part_b[i].eav_vld;
		btdemux->sync_code_part_b[i].eav_blk = info->sync_code_part_b[i].eav_blk;
	}
	btdemux->demux = (enum cif_btdmux_mode_e)info->mode;
	btdemux->yc_exchg = info->yc_exchg;

	cif_streaming(ctx, 1, 0);

	return 0;
}
#endif // BT_DEMUX_IF

#ifdef BT656_IF
static int _cif_set_attr_bt656_9b(struct cif_dev *dev,
				  struct cif_ctx *ctx,
				  struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_ttl *ttl = &param->cfg.ttl;
	struct link *link = container_of(ctx, struct link, cif_ctx);
	enum ttl_src_e vi = attr->ttl_attr.vi;
	int i;

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->ttl_attr.func[i] < 0)
			continue;
		if (attr->ttl_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;
		cif_set_ttl_pinmux(ctx, (enum ttl_vi_from_e)vi, i, attr->ttl_attr.func[i]);
#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->ttl_attr.func[i]);
#endif
	}
#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		osal_pinmux_config(PAD_MIPIRX4N, VI0_CLK);
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif
	param->type = CIF_TYPE_TTL;
	ttl->vi_from = (enum ttl_vi_from_e)vi;
	ttl->fmt_out = TTL_BT_FMT_OUT_CBYCRY;
	ttl->fmt = TTL_SYNC_PAT_9B_BT656;
	ttl->width = attr->img_size.width - 1;
	ttl->height = attr->img_size.height - 1;
	ttl->sensor_fmt = TTL_SENSOR_12_BIT;
	ttl->clk_inv = link->clk_edge;
	ttl->vi_sel = VI_BT656;
	ttl->v_bp = (!attr->ttl_attr.v_bp) ? 0xf : attr->ttl_attr.v_bp;
	ttl->h_bp = (!attr->ttl_attr.h_bp) ? 0xf : attr->ttl_attr.h_bp;

	cif_streaming(ctx, 1, 0);

	return 0;
}

static int _cif_set_attr_bt656_9b_ddr(struct cif_dev *dev,
				  struct cif_ctx *ctx,
				  struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_ttl *ttl = &param->cfg.ttl;
	struct link *link = container_of(ctx, struct link, cif_ctx);
	enum ttl_src_e vi = attr->ttl_attr.vi;
	int i;

#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		TRACE_CIF(DBG_ERR, "BT_656_DDR can not use VI0\n");
		return OSAL_EINVAL;
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->ttl_attr.func[i] < 0)
			continue;
		if (attr->ttl_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;

#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->ttl_attr.func[i]);
#endif
	}
	param->type = CIF_TYPE_TTL;
	ttl->vi_from = (enum ttl_vi_from_e)vi;
	ttl->fmt_out = TTL_BT_FMT_OUT_CBYCRY;
	ttl->fmt = TTL_SYNC_PAT_9B_BT656;
	ttl->width = attr->img_size.width - 1;
	ttl->height = attr->img_size.height - 1;
	ttl->sensor_fmt = TTL_SENSOR_12_BIT;
	ttl->clk_inv = link->clk_edge;
	ttl->vi_sel = VI_BT656;
	ttl->v_bp = (!attr->ttl_attr.v_bp) ? 0xf : attr->ttl_attr.v_bp;
	ttl->h_bp = (!attr->ttl_attr.h_bp) ? 0xf : attr->ttl_attr.h_bp;

	cif_streaming(ctx, 1, 0);

	return 0;
}
#endif // BT656_IF

#ifdef	CUSTOM0_IF
static int _cif_set_attr_custom0(struct cif_dev *dev,
				struct cif_ctx *ctx,
				struct combo_dev_attr_s *attr)
{
	struct cif_param *param = ctx->cur_config;
	struct param_ttl *ttl = &param->cfg.ttl;
	enum ttl_src_e vi = attr->ttl_attr.vi;
	int i;

	if (vi == TTL_VI_SRC_VI2)
		return OSAL_EINVAL;

	/* config the pinmux */
	for (i = 0; i < VI_FUNC_NUM; i++) {
		if (attr->ttl_attr.func[i] < 0)
			continue;
		if (attr->ttl_attr.func[i] >= MAX_PAD_NUM)
			return OSAL_EINVAL;
		cif_set_ttl_pinmux(ctx, (enum ttl_vi_from_e)vi, i, attr->ttl_attr.func[i]);
#ifndef FPGA_TESTING
		cif_config_pinmux(vi, attr->ttl_attr.func[i]);
#endif
	}
#ifndef FPGA_TESTING
	if (vi == TTL_VI_SRC_VI0) {
		osal_pinmux_config(PAD_MIPIRX4N, VI0_CLK);
	} else if (vi == TTL_VI_SRC_VI1) {
		osal_pinmux_config(VIVO_CLK, VI1_CLK);
	} else {
		osal_pinmux_config(VIVO_CLK, VI2_CLK);
	}
#endif
	param->type = CIF_TYPE_TTL;
	ttl->vi_from = (enum ttl_vi_from_e)vi;
	ttl->fmt_out = TTL_BT_FMT_OUT_CBYCRY;
	ttl->fmt = TTL_CUSTOM_0;
	ttl->width = attr->img_size.width - 1;
	ttl->height = attr->img_size.height - 1;
	ttl->sensor_fmt = TTL_SENSOR_12_BIT;
	ttl->vi_sel = VI_BT601;
	ttl->v_bp = (!attr->ttl_attr.v_bp) ? 4095 : attr->ttl_attr.v_bp;
	ttl->h_bp = (!attr->ttl_attr.h_bp) ? 4 : attr->ttl_attr.h_bp;

	cif_streaming(ctx, 1, 0);

	return 0;
}
#endif // CUSTOM0_IF

/*
 * 1. Precondition: the mac_max = 400M by default, can be adjust by ioctl (app).
 * 2. If mac_max is below 400M, the vip_sys_2 is 400M (parent: mipimpll).
 * 3. If mac_max = 500M, the vip_sys_2 is 500M. (parent: fpll, 1835 OD case)
 * 4. If mac_max = 600M, the vip_sys_2 is 600M. (parent: mipimpll 1838 case)
 * 5. Return error in the others.
 */
static inline unsigned int _cif_mac_enum_to_value(enum rx_mac_clk_e mac_clk)
{
	unsigned int val;

	switch (mac_clk) {
	case RX_MAC_CLK_150M:
		val = 150;
		break;
	case RX_MAC_CLK_200M:
		val = 200;
		break;
	case RX_MAC_CLK_300M:
		val = 300;
		break;
	case RX_MAC_CLK_500M:
		val = 500;
		break;
	case RX_MAC_CLK_600M:
		val = 600;
		break;
	case RX_MAC_CLK_900M:
		val = 900;
		break;
	case RX_MAC_CLK_400M:
	default:
		val = 400;
		break;
	}
	return val;
}

static int _cif_set_mac_clk(struct cif_dev *cdev, uint32_t devno,
		enum rx_mac_clk_e mac_clk)
{
	struct link *link = &cdev->link[devno];
	struct cif_ctx *ctx;
	u32 addr, data, mask, tmp = 0;
	u32 clk_val = _cif_mac_enum_to_value(mac_clk);

	link->mac_clk = mac_clk;
	ctx = &cdev->link[devno].cif_ctx;

#ifdef FPGA_TESTING
	// FPGA don't set mac spped.
	return 0;
#endif
	/* select the source to vip_sys0 */
	switch (ctx->mac_num) {
	case CIF_MAC_1:
		addr = VI_SYS_CLK_CSI_MAC1_SRC_SEL;
		mask = VI_SYS_CLK_CSI_MAC1_SRC_SEL_MASK;
		data = 0x0 << VI_SYS_CLK_CSI_MAC1_SRC_SEL_OFFSET;
		break;
	case CIF_MAC_0:
	default:
		addr = VI_SYS_CLK_CSI_MAC0_SRC_SEL;
		mask = VI_SYS_CLK_CSI_MAC0_SRC_SEL_MASK;
		data = 0x0 << VI_SYS_CLK_CSI_MAC0_SRC_SEL_OFFSET;
		break;
	}
	vi_sys_reg_write_mask(addr, mask, data);

	if (bypass_mac_clk)
		return 0;

	{
	/* Phobos3 max MAC clock limit */
	switch (ctx->mac_num) {
	case CIF_MAC_0:
		clk_val = clk_val > MAC0_MAX_CLK ? MAC0_MAX_CLK : clk_val;
		break;
	case CIF_MAC_1:
		clk_val = clk_val > MAC1_MAX_CLK ? MAC1_MAX_CLK : clk_val;
		break;
	default:
		clk_val = MAC1_MAX_CLK;
		break;
	}

	switch (ctx->mac_num) {
	case CIF_MAC_0:
		/* target = source * (1 + ratio) / 32, ratio <= 0x1F */
		/* ratio = target * 32 / source -1*/
		tmp = clk_val * 32 / MAC0_MAX_CLK;
		/* roundup */
		if ((clk_val * 32) % MAC0_MAX_CLK)
			tmp++;
		tmp--;
		if (clk_val >= MAC0_MAX_CLK) {
			tmp = 31;
		}
		break;
	case CIF_MAC_1:
		/* target = source * (1 + ratio) / 32, ratio <= 0x1F */
		/* ratio = target * 32 / source -1*/
		tmp = clk_val * 32 / MAC1_MAX_CLK;
		/* roundup */
		if ((clk_val * 32) % MAC1_MAX_CLK)
			tmp++;
		tmp--;
		if (clk_val >= MAC1_MAX_CLK) {
			tmp = 31;
		}
		break;
	default:
		break;
	}

	switch (ctx->mac_num) {
	case CIF_MAC_1:
		VI_SYS_NORM_CLK_RATIO_CONFIG(VAL_CSI_MAC1, tmp);
		VI_SYS_NORM_CLK_RATIO_CONFIG(EN_CSI_MAC1, 1);
		VI_SYS_UPDATE_CLK_RATIO(SEL_CSI_MAC1);
		break;
	case CIF_MAC_0:
	default:
		VI_SYS_NORM_CLK_RATIO_CONFIG(VAL_CSI_MAC0, tmp);
		VI_SYS_NORM_CLK_RATIO_CONFIG(EN_CSI_MAC0, 1);
		VI_SYS_UPDATE_CLK_RATIO(SEL_CSI_MAC0);
		break;
	}

	//clk_set_rate(clk_get_parent(cdev->vip_sys2.clk_o), cdev->max_mac_clk * 1000000UL);
	TRACE_CIF(DBG_DEBUG, "ratio %d, set rate %dM\n", tmp, (tmp + 1) * cdev->max_mac_clk / 32);
	osal_udelay(5);
	}

	return 0;
}

static inline int cif_set_mac_clk(struct cif_dev *dev, uint32_t devno,
		enum rx_mac_clk_e mac_clk)
{
	return _cif_set_mac_clk(dev, devno, mac_clk);
}

static int cif_check_dev_attr(struct cif_dev *dev,
		struct combo_dev_attr_s *attr)
{
	int rc = 0;

	if (attr->devno >= CIF_MAX_CSI_NUM) {
		TRACE_CIF(DBG_DEBUG, "invalid devno %d\n", attr->devno);
		return OSAL_EINVAL;
	}

	if (attr->img_size.width == 0 || attr->img_size.height == 0 ||
		attr->img_size.max_width == 0 || attr->img_size.max_height == 0 ||
		attr->img_size.width != attr->img_size.max_width ||
		attr->img_size.height != attr->img_size.max_height) {
		TRACE_CIF(DBG_DEBUG, "invalid image size %dx%d, max_size %dx%d\n",
			attr->img_size.width, attr->img_size.height,
			attr->img_size.max_width, attr->img_size.max_height);
		return OSAL_EINVAL;
	}

	if ((attr->img_size.start_x + attr->img_size.active_w > attr->img_size.max_width) ||
		(attr->img_size.start_y + attr->img_size.active_h > attr->img_size.max_height)) {
		TRACE_CIF(DBG_DEBUG, "invalid image size x:y:w:h(%d:%d:%d:%d)\n",
			attr->img_size.start_x, attr->img_size.start_y,
			attr->img_size.width, attr->img_size.height);
		return OSAL_EINVAL;
	}

	return rc;
}

int cif_set_dev_attr(struct cif_dev *dev, struct combo_dev_attr_s *attr)
{
	enum input_mode_e input_mode = attr->input_mode;
	struct cif_ctx *ctx;
	struct cif_param *param;
	struct combo_dev_attr_s *rx_attr;
	int rc = 0;

	/* force the btdmux to devno 0*/
#ifdef FPGA_TESTING
	if (input_mode == INPUT_MODE_BT_DEMUX) {
		attr->devno = CIF_MAC_VI_0;
	}
#endif

	rc = cif_check_dev_attr(dev, attr);
	if (rc < 0) {
		TRACE_CIF(DBG_ERR, "check attr fail %d\n", rc);
		return rc;
	}

	ctx = &dev->link[attr->devno].cif_ctx;
	param = &dev->link[attr->devno].param;
	rx_attr = &dev->link[attr->devno].attr;

	cif_dump_dev_attr(dev, attr);

	osal_memset(param, 0, sizeof(*param));
	ctx->cur_config = param;
	ctx->phy_mode = attr->cif_mode;
	osal_memcpy(rx_attr, attr, sizeof(*rx_attr));

#ifndef FPGA_TESTING
	//TODO need check this config
	/* Setting for serial interface. */
	if (input_mode == INPUT_MODE_MIPI ||
	    input_mode == INPUT_MODE_SUBLVDS ||
	    input_mode == INPUT_MODE_HISPI) {
		//struct clk_edge_s clk_edge;

		/* set the default clock edge. */
		//clk_edge.devno = attr->devno;
		//clk_edge.edge = CLK_DOWN_EDGE;
		//cif_set_output_clk_edge(dev, &clk_edge);
	}
#endif
	/* set mac clk */
	if (attr->devno < CIF_MAC_VI_0) {
		rc = cif_set_mac_clk(dev, attr->devno, attr->mac_clk);
		if (rc < 0)
			return rc;
	}

	/* decide the mclk */
	if (!attr->mclk.cam)
		snsr_mclk[0] = attr->mclk.freq;
	else if (attr->mclk.cam == 1)
		snsr_mclk[1] = attr->mclk.freq;
	else if (attr->mclk.cam == 2)
		snsr_mclk[2] = attr->mclk.freq;

	switch (input_mode) {
#ifdef MIPI_IF
	case INPUT_MODE_MIPI:
		rc = _cif_set_attr_mipi(dev, ctx, &rx_attr->mipi_attr, attr->devno);
		break;
#endif
#ifdef SUBLVDS_IF
	case INPUT_MODE_SUBLVDS:
		rc = _cif_set_attr_sublvds(dev, ctx, &rx_attr->lvds_attr, attr->devno);
		break;
#endif
#ifdef HISPI_IF
	case INPUT_MODE_HISPI:
		rc = _cif_set_attr_hispi(dev, ctx, &rx_attr->lvds_attr, attr->devno);
		break;
#endif
#ifdef DVP_IF
	case INPUT_MODE_CMOS:
		rc = _cif_set_attr_cmos(dev, ctx, rx_attr);
		break;
#endif
#ifdef BT1120_IF
	case INPUT_MODE_BT1120:
		rc = _cif_set_attr_bt1120(dev, ctx, rx_attr);
		break;
#endif
#ifdef BT601_IF
	case INPUT_MODE_BT601:
		rc = _cif_set_attr_bt601(dev, ctx, rx_attr);
		break;
#endif
#ifdef BT656_IF
	case INPUT_MODE_BT656_9B:
		rc = _cif_set_attr_bt656_9b(dev, ctx, rx_attr);
		break;
	case INPUT_MODE_BT656_9B_DDR:
		rc = _cif_set_attr_bt656_9b_ddr(dev, ctx, rx_attr);
		break;
#endif
#ifdef CUSTOM0_IF
	case INPUT_MODE_CUSTOM_0:
		rc = _cif_set_attr_custom0(dev, ctx, rx_attr);
		break;
#endif
#ifdef BT_DEMUX_IF
	case INPUT_MODE_BT_DEMUX:
		rc = _cif_set_attr_bt_demux(dev, ctx, rx_attr);
		break;
#endif
	default:
		return OSAL_EINVAL;
	}
	if (rc < 0) {
		TRACE_CIF(DBG_ERR, "set attr fail %d\n", rc);
		return rc;
	}

	dev->link[attr->devno].is_on = 1;
	/* unmask the interrupts */
	if (attr->devno < CIF_MAX_CSI_NUM)
		cif_unmask_csi_int_sts(ctx, 0x1F);

	return 0;
}

int cif_set_output_clk_edge(struct cif_dev *dev, struct clk_edge_s *clk_edge)
{
	struct cif_ctx *ctx = &dev->link[clk_edge->devno].cif_ctx;
	enum phy_lane_id_e phy_id;

	dev->link[clk_edge->devno].clk_edge = clk_edge->edge;

	for (phy_id = CIF_PHY_LANE_0; phy_id < CIF_PHY_LANE_NUM; phy_id++) {
		cif_set_clk_edge(ctx, phy_id,
				 (clk_edge->edge == CLK_UP_EDGE)
				 ? CIF_CLK_RISING : CIF_CLK_FALLING);
	}

	return 0;
}

int cif_reset_mipi(struct cif_dev *dev, uint32_t devno)
{
	union vi_sys_reset mask;
	struct link *link = &dev->link[devno];
	uint8_t i = 0;
	bool all_links_off = true;
	mask.raw = 0;

	/* mask the interrupts */
	if (link->is_on)
		cif_mask_csi_int_sts(&link->cif_ctx, 0x1F);

	/* reset phy */
	// no support hw reset

	/* sw reset mac by vip register */
	switch (devno) {
	case 0:
		mask.b.reg_rst_csi_mac0 = 1;
		mask.b.reg_rst_csi_mac0_apb = 1;
		break;
	case 1:
		mask.b.reg_rst_csi_mac1 = 1;
		mask.b.reg_rst_csi_mac1_apb = 1;
		break;
	default:
		break;
	}

	/* Only reset csi_phy0 if all links are off */
	for (i = 0; i < MAX_LINK_NUM; i++) {
		if (dev->link[i].is_on) {
			all_links_off = false;
			break;
		}
	}
	if (all_links_off) {
		mask.b.reg_rst_csi_phy0 = 1;
		mask.b.reg_rst_csi_phy0_apb = 1;
	}

	vi_sys_toggle_reset(mask);
	/* reset parameters. */
	cif_reset_param(link);

	return 0;
}

int cif_set_crop_top(struct cif_dev *dev, struct crop_top_s *crop)
{
	struct cif_ctx *ctx = &dev->link[crop->devno].cif_ctx;

	dev->link[crop->devno].crop_top = crop->crop_top;
	/* strip the top info line. */
	cif_crop_info_line(ctx, crop->crop_top, crop->update);

	return 0;
}

int cif_set_windowing(struct cif_dev *dev, struct cif_crop_win_s *win)
{
	struct cif_ctx *ctx = &dev->link[win->devno].cif_ctx;
	struct cif_crop_s crop;

	crop.x = win->x;
	crop.y = win->y;
	crop.w = win->w;
	crop.h = win->h;
	crop.enable = win->enable;

	cif_set_crop(ctx, &crop);

	return 0;
}

int cif_set_wdr_manual(struct cif_dev *dev, struct manual_wdr_s *manual)
{
	struct cif_ctx *ctx = &dev->link[manual->devno].cif_ctx;
	struct cif_param *param = &dev->link[manual->devno].param;

	param->hdr_manual = manual->attr.manual_en;
	param->hdr_shift = manual->attr.l2s_distance;
	param->hdr_vsize = manual->attr.lsef_length;
	param->hdr_rm_padding = manual->attr.discard_padding_lines;

	cif_hdr_manual_config(ctx, param, !!manual->attr.update);

	return 0;
}

int cif_get_cif_attr(struct cif_dev *dev, struct cif_attr_s *cif_attr)
{
	struct cif_param *param = &dev->link[cif_attr->devno].param;
	struct combo_dev_attr_s *rx_attr = &dev->link[cif_attr->devno].attr;

	if (param->type == CIF_TYPE_CSI && param->hdr_en) {
		struct param_csi *csi = &param->cfg.csi;

		cif_attr->stagger_vsync = (csi->hdr_mode == CSI_HDR_MODE_VC);
	} else
		cif_attr->stagger_vsync = 0;

	osal_memcpy(&cif_attr->img_size, &rx_attr->img_size, sizeof(struct img_size_s));

	return 0;
}

int cif_set_lvds_fp_vs(struct cif_dev *dev, struct vsync_gen_s *vs)
{
	struct cif_ctx *ctx = &dev->link[vs->devno].cif_ctx;

	dev->link[vs->devno].distance_fp = vs->distance_fp;
	cif_set_lvds_vsync_gen(ctx, vs->distance_fp);

	return 0;
}

 /*
 src_sel =
	0: 1300M --- cam0_pll_clk_src
	1: 1188M --- disppll_clk_src
	2: 1200M --- mpll_clk_src
	3: 300M --- mipimpll_d3_clk_src
 */
 const struct cam_pll_s cam_pll_setting[CAMPLL_FREQ_NUM] = {
	[CAMPLL_FREQ_37P125M] = {
		.div_val_sel = 1,
		.src_sel = 1,
		.div_val = 32,
	},
	[CAMPLL_FREQ_25M] = {
		.div_val_sel = 1,
		.src_sel = 0,
		.div_val = 52,
	},
	[CAMPLL_FREQ_27M] = {
		.div_val_sel = 1,
		.src_sel = 1,
		.div_val = 44,
	},
	[CAMPLL_FREQ_24M] = {
		.div_val_sel = 1,
		.src_sel = 2,
		.div_val = 50
	},
	[CAMPLL_FREQ_26M] = {
		.div_val_sel = 1,
		.src_sel = 0,
		.div_val = 50,
	},
};

int _cif_enable_snsr_clk(struct cif_dev *cdev, uint32_t devno, uint8_t on)
{
#ifndef FPGA_TESTING
	u32 clk_div;

	if (!cdev->mclk_gen_base) {
		TRACE_CIF(DBG_ERR, "mclk_gen_base not mapped, skip snsr clk\n");
		return 0;
	}

	if (snsr_mclk[0] > CAMPLL_FREQ_NONE && snsr_mclk[0] < CAMPLL_FREQ_NUM) {
		if (on) {
			if (!cdev->clk_cam[0].is_on) {
				TRACE_CIF(DBG_INFO, "start set snsr_mclk[0]\n");

				clk_div = osal_io_read((unsigned long)cdev->mclk_gen_base + CIF_MCLK_GROUP0_PLL);
				write_value_range(&clk_div, 16, 21, cam_pll_setting[snsr_mclk[0]].div_val);
				write_value_range(&clk_div, 8, 9, cam_pll_setting[snsr_mclk[0]].src_sel);
				write_value_range(&clk_div, 0, 0, cam_pll_setting[snsr_mclk[0]].div_val_sel);
				write_value_range(&clk_div, 4, 4, 0);
				osal_io_write((unsigned long)cdev->mclk_gen_base + CIF_MCLK_GROUP0_PLL, clk_div);
				cdev->clk_cam[0].is_on = 1;
			}
		} else {
			if (cdev->clk_cam[0].is_on) {
				cdev->clk_cam[0].is_on = 0;
			}
		}
	}

	if (snsr_mclk[1] > CAMPLL_FREQ_NONE && snsr_mclk[1] < CAMPLL_FREQ_NUM) {
		TRACE_CIF(DBG_INFO, "start set snsr_mclk[1]\n");
		if (on) {
			if (!cdev->clk_cam[1].is_on) {
				TRACE_CIF(DBG_INFO, "start set snsr_mclk[1]\n");
				clk_div = osal_io_read((unsigned long)cdev->mclk_gen_base + CIF_MCLK_GROUP1_PLL);
				write_value_range(&clk_div, 16, 21, cam_pll_setting[snsr_mclk[1]].div_val);
				write_value_range(&clk_div, 8, 9, cam_pll_setting[snsr_mclk[1]].src_sel);
				write_value_range(&clk_div, 0, 0, cam_pll_setting[snsr_mclk[1]].div_val_sel);
				write_value_range(&clk_div, 4, 4, 0);
				osal_io_write((unsigned long)cdev->mclk_gen_base + CIF_MCLK_GROUP1_PLL, clk_div);
				cdev->clk_cam[1].is_on = 1;
			}
		} else {
			if (cdev->clk_cam[1].is_on) {
				cdev->clk_cam[1].is_on = 0;
			}
		}
	}

	if (snsr_mclk[2] > CAMPLL_FREQ_NONE && snsr_mclk[2] < CAMPLL_FREQ_NUM) {
		TRACE_CIF(DBG_INFO, "start set snsr_mclk[2]\n");
		if (on) {
			if (!cdev->clk_cam[2].is_on) {
				TRACE_CIF(DBG_INFO, "start set snsr_mclk[2]\n");
				clk_div = osal_io_read((unsigned long)cdev->mclk_gen_base + CIF_MCLK_GROUP2_PLL);
				write_value_range(&clk_div, 16, 21, cam_pll_setting[snsr_mclk[2]].div_val);
				write_value_range(&clk_div, 8, 9, cam_pll_setting[snsr_mclk[2]].src_sel);
				write_value_range(&clk_div, 0, 0, cam_pll_setting[snsr_mclk[2]].div_val_sel);
				write_value_range(&clk_div, 4, 4, 0);
				osal_io_write((unsigned long)cdev->mclk_gen_base + CIF_MCLK_GROUP2_PLL, clk_div);
				cdev->clk_cam[2].is_on = 1;
			}
		} else {
			if (cdev->clk_cam[2].is_on) {
				cdev->clk_cam[2].is_on = 0;
			}
		}
	}

#endif
	return 0;
}

int cif_enable_snsr_clk(struct cif_dev *dev, uint32_t devno, uint8_t on)
{
	return _cif_enable_snsr_clk(dev, devno, on);
}

int cif_reset_snsr_gpio(struct cif_dev *dev, sns_rst_config *sns_rst_config, uint8_t on)
{
	struct link *link;
	int reset;
	int ret = 0;

	if (sns_rst_config->devno >= MAX_LINK_NUM)
		return OSAL_EINVAL;

	if (sns_rst_config->gpio_pin == (unsigned int)-1)
		return 0;

	link = &dev->link[sns_rst_config->devno];

	link->snsr_rst_pol = sns_rst_config->gpio_active ? 0 : OF_GPIO_ACTIVE_LOW;
	reset = (link->snsr_rst_pol == OF_GPIO_ACTIVE_LOW) ? 0 : 1;

	TRACE_CIF(DBG_INFO, "config rst GPIO port[%d] pin [%d]\n",
				sns_rst_config->gpio_port, sns_rst_config->gpio_pin);

	ret = osal_gpio_init(&link->snsr_rst_gpio, sns_rst_config->gpio_port);
	if (ret != OSAL_SUCCESS) {
		osal_printf("sensor reset gpio init failed\r\n");
		return -1;
	}
	ret = osal_gpio_dir(&link->snsr_rst_gpio, 1 << sns_rst_config->gpio_pin, 1);
	if (ret != OSAL_SUCCESS) {
		TRACE_CIF(DBG_INFO, "osal_gpio_dir failed\r\n");
		return -1;
	}
	if (on)
		osal_gpio_write(&link->snsr_rst_gpio, 1 << sns_rst_config->gpio_pin, reset);
	else
		osal_gpio_write(&link->snsr_rst_gpio, 1 << sns_rst_config->gpio_pin, !reset);

	return 0;
}

int cif_reset_lvds(struct cif_dev *dev, unsigned int devno)
{
	return 0;
}

int cif_bt_fmt_out(struct cif_dev *dev, struct bt_fmt_out_s *fmt_out)
{
	struct cif_ctx *ctx = &dev->link[fmt_out->devno].cif_ctx;

	dev->link[fmt_out->devno].bt_fmt_out = (enum ttl_bt_fmt_out)fmt_out->fmt_out;
	cif_set_bt_fmt_out(ctx, (enum ttl_bt_fmt_out)fmt_out->fmt_out);

	return 0;
}

static void cif_show_dev_attr(void *seqfile, struct combo_dev_attr_s *attr)
{
	int i;
	char buf[32] = {0};
	char buf2[32] = {0};
	char *ptr;
	struct mipi_dev_attr_s *mipi;

	osal_seq_printf(seqfile, "%8s%10s%10s%10s%10s%12s%16s\n",
		"Devno", "WorkMode", "DataType", "WDRMode",
		"SyncMode", "DataEndian", "SyncCodeEndian");

	osal_seq_printf(seqfile, "%8d%10s", attr->devno,
		_to_string_input_mode(attr->input_mode));

	switch (attr->input_mode) {
	case INPUT_MODE_MIPI: {
		mipi = &attr->mipi_attr;
		ptr = buf;

		osal_seq_printf(seqfile, "%10s%10s%10s%12s%16s\n",
			_to_string_raw_data_type(mipi->raw_data_type),
			_to_string_mipi_wdr_mode(mipi->wdr_mode),
			"N/A", "N/A", "N/A");

		osal_seq_printf(seqfile, "%17s%28s\n", "LinkId", "PN Swap");
		for (i = 0; i < CIF_LANE_NUM; i++) {
			osal_snprintf(ptr, sizeof(buf) - (ptr - buf), "%2d,", mipi->lane_id[i]);
			ptr += 3;
		}
		*(ptr - 1) = '\0';
		ptr = buf2;
		for (i = 0; i < CIF_LANE_NUM; i++) {
			osal_snprintf(ptr, sizeof(buf2) - (ptr - buf2), "%2d,", mipi->pn_swap[i]);
			ptr += 3;
		}
		*(ptr - 1) = '\0';
		osal_seq_printf(seqfile, "%15s%30s\n", buf, buf2);

	}
	break;
	case INPUT_MODE_SUBLVDS:
	case INPUT_MODE_HISPI: {
		struct lvds_dev_attr_s *lvds = &attr->lvds_attr;
		char *ptr = buf;

		osal_seq_printf(seqfile, "%10s%10s%10s%12s%16s\n",
			_to_string_raw_data_type(lvds->raw_data_type),
			_to_string_wdr_mode(lvds->wdr_mode),
			_to_string_lvds_sync_mode(lvds->sync_mode),
			_to_string_bit_endian(lvds->data_endian),
			_to_string_bit_endian(lvds->sync_code_endian));

		osal_seq_printf(seqfile, "%17s%28s\n", "LinkId", "PN Swap");
		for (i = 0; i < CIF_LANE_NUM; i++) {
			osal_snprintf(ptr, sizeof(buf) - (ptr - buf), "%2d,", lvds->lane_id[i]);
			ptr += 3;
		}
		*(ptr - 1) = '\0';
		ptr = buf2;
		for (i = 0; i < CIF_LANE_NUM; i++) {
			osal_snprintf(ptr, sizeof(buf2) - (ptr - buf2), "%2d,", lvds->pn_swap[i]);
			ptr += 3;
		}
		*(ptr - 1) = '\0';
		osal_seq_printf(seqfile, "%15s%30s\n", buf, buf2);
	}
	break;
	case INPUT_MODE_CMOS:
	case INPUT_MODE_BT1120:
		osal_seq_printf(seqfile, "%10s%10s%15s%10s%12s%16s\n",
			"N/A", "N/A", "N/A", "N/A", "N/A", "N/A");
		break;
	default:
		break;
	}
}

static void cif_show_mipi_sts(void *seqfile, struct link *link)
{
	struct csi_status *sts = &link->sts_csi;

	osal_seq_printf(seqfile, "%6s%7s%7s%7s%6s%9s%9s\n",
		   "Devno", "EccErr", "CrcErr", "HdrErr", "WcErr", "fifofull", "decode");
	osal_seq_printf(seqfile, "%6d%7d%7d%7d%6d%9d%9s\n",
		   link->attr.devno,
		   sts->errcnt_ecc, sts->errcnt_crc, sts->errcnt_hdr,
		   sts->errcnt_wc, sts->fifo_full,
		   _to_string_csi_decode(cif_get_csi_decode_fmt(&link->cif_ctx)));
}

static void cif_show_phy_sts(void *seqfile, struct link *link)
{
	union mipi_phy_state state;

	cif_get_csi_phy_state(&link->cif_ctx, &state);

	osal_seq_printf(seqfile, "%11s%9s%9s%9s%9s%9s%9s\n",
		   "Physical:", "D0", "D1", "D2", "D3", "D4", "D5");
	osal_seq_printf(seqfile, "%11s%9x%9x%9x%9x%9x%9x\n",
		   " ",
		   cif_get_lane_data(&link->cif_ctx, CIF_PHY_LANE_0),
		   cif_get_lane_data(&link->cif_ctx, CIF_PHY_LANE_1),
		   cif_get_lane_data(&link->cif_ctx, CIF_PHY_LANE_2),
		   cif_get_lane_data(&link->cif_ctx, CIF_PHY_LANE_3),
		   cif_get_lane_data(&link->cif_ctx, CIF_PHY_LANE_4),
		   cif_get_lane_data(&link->cif_ctx, CIF_PHY_LANE_5));

	osal_seq_printf(seqfile, "%11s%9s%9s%9s%9s%9s%9s%9s%9s%9s\n",
		   "Digital:", "D0", "D1", "D2", "D3", "CK_HS", "CK_ULPS", "CK_STOP", "CK_ERR", "Deskew");
	osal_seq_printf(seqfile, "%11s%9s%9s%9s%9s%9d%9d%9d%9d%9s\n",
		   " ",
		   _to_string_dlane_state(state.bits.d0_datahs_state),
		   _to_string_dlane_state(state.bits.d1_datahs_state),
		   _to_string_dlane_state(state.bits.d2_datahs_state),
		   _to_string_dlane_state(state.bits.d3_datahs_state),
		   link->cif_ctx.mac_num ? state.bits.p1_clk_hs_state : state.bits.clk_hs_state,
		   link->cif_ctx.mac_num ? state.bits.p1_clk_ulps_state : state.bits.clk_ulps_state,
		   link->cif_ctx.mac_num ? state.bits.p1_clk_stop_state : state.bits.clk_stop_state,
		   link->cif_ctx.mac_num ? state.bits.p1_clk_err_state : state.bits.clk_err_state,
		   _to_string_deskew_state(link->cif_ctx.mac_num ?
			   state.bits.p1_deskew_state : state.bits.deskew_state));
}

int proc_cif_show(osal_proc_entry *entry)
{
	struct cif_dev *dev = g_cif_pdev;
	int i;
	void *seqfile = entry ? entry->seqfile : NULL;

	osal_seq_printf(seqfile, "\n------------Combo DEV ATTR--------------\n");
	for (i = 0; i < MAX_LINK_NUM; i++)
		if (dev->link[i].is_on)
			cif_show_dev_attr(seqfile, &dev->link[i].attr);

	osal_seq_printf(seqfile, "\n------------MIPI info-------------------\n");
	for (i = 0; i < MAX_LINK_NUM; i++)
		if (dev->link[i].is_on) {
			cif_show_mipi_sts(seqfile, &dev->link[i]);
			cif_show_phy_sts(seqfile, &dev->link[i]);
		}
	return 0;
}
