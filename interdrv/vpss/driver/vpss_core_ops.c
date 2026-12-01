/*
 * cv190x VPSS core hardware backend.
 *
 * Implements struct vpss_core_hw_ops on top of the per-core register layer
 * (vpss_reg.c). Every sclr_* call now takes uintptr_t reg_base (passed as
 * core->reg_base) — no global set_base_addr mapping.
 *
 * Complex logic (scale computation, CSC mode selection, border clamping,
 * privacy grid math, cmdq packing) lives here, not in vpss_reg.c.
 * vpss_reg.c is the pure register read/write layer.
 *
 * NOTE: vpss_tile_update and its helpers (_hw_tile_cal_size_by_input/output,
 * _hw_tile_cal_size, _hw_tile_set_cfg, _hw_tile_settings, _hw_sbm_set_tile_pos)
 * have been ported from the old vpss_ip_ctrl.c + scaler.c.
 * vpss_stitch_run remains a future porting target.
 */

#include "vpss_debug.h"
#include "vpss_core.h"
#include "vpss_reg.h"
#include "vpss_reg_addr.h"
#include "cmdq.h"
#include "comm_math.h"
#include "comm_video.h"
#include "vi_sys.h"

#undef BIT
#define BIT(nr)      ((1U) << (nr))

#define IS_4TAP(x) \
	((x == SCL_COEF_BICUBIC) || (x == SCL_COEF_BICUBIC_OPENCV))

static enum sclr_format user_fmt_to_hw(u32 fmt)
{
	switch (fmt) {
	case PIXEL_FORMAT_YUV_PLANAR_420:
		return SCL_FMT_YUV420;
	case PIXEL_FORMAT_YUV_PLANAR_422:
		return SCL_FMT_YUV422;
	case PIXEL_FORMAT_YUV_PLANAR_444:
		return SCL_FMT_RGB_PLANAR;
	case PIXEL_FORMAT_NV12:
		return SCL_FMT_NV12;
	case PIXEL_FORMAT_NV21:
		return SCL_FMT_NV21;
	case PIXEL_FORMAT_NV16:
		return SCL_FMT_YUV422SP1;
	case PIXEL_FORMAT_NV61:
		return SCL_FMT_YUV422SP2;
	case PIXEL_FORMAT_YUYV:
		return SCL_FMT_YUYV;
	case PIXEL_FORMAT_YVYU:
		return SCL_FMT_YVYU;
	case PIXEL_FORMAT_UYVY:
		return SCL_FMT_UYVY;
	case PIXEL_FORMAT_VYUY:
		return SCL_FMT_VYUY;
	case PIXEL_FORMAT_YUV_444:
		return SCL_FMT_RGB_PACKED;
	case PIXEL_FORMAT_RGB_888_PLANAR:
		return SCL_FMT_RGB_PLANAR;
	case PIXEL_FORMAT_BGR_888_PLANAR:
		return SCL_FMT_RGB_PLANAR;
	case PIXEL_FORMAT_RGB_888:
		return SCL_FMT_RGB_PACKED;
	case PIXEL_FORMAT_BGR_888:
		return SCL_FMT_BGR_PACKED;
	case PIXEL_FORMAT_YUV_400:
		return SCL_FMT_Y_ONLY;
	case PIXEL_FORMAT_HSV_888:
		return SCL_FMT_RGB_PACKED;
	case PIXEL_FORMAT_HSV_888_PLANAR:
		return SCL_FMT_RGB_PLANAR;
	case PIXEL_FORMAT_FP32_C1:
	case PIXEL_FORMAT_FP32_C3_PLANAR:
	case PIXEL_FORMAT_FP16_C1:
	case PIXEL_FORMAT_FP16_C3_PLANAR:
	case PIXEL_FORMAT_BF16_C1:
	case PIXEL_FORMAT_BF16_C3_PLANAR:
	case PIXEL_FORMAT_INT8_C1:
	case PIXEL_FORMAT_INT8_C3_PLANAR:
	case PIXEL_FORMAT_UINT8_C1:
	case PIXEL_FORMAT_UINT8_C3_PLANAR:
		return SCL_FMT_BF16;
	default:
		return SCL_FMT_YUV420;
	}

	return SCL_FMT_YUV420;
}

static enum sclr_odma_datatype user_fmt_to_datatype(u32 fmt)
{
	switch (fmt) {
	case PIXEL_FORMAT_FP32_C1:
	case PIXEL_FORMAT_FP32_C3_PLANAR:
		return SCL_DATATYPE_FP32;
	case PIXEL_FORMAT_FP16_C1:
	case PIXEL_FORMAT_FP16_C3_PLANAR:
		return SCL_DATATYPE_FP16;
	case PIXEL_FORMAT_BF16_C1:
	case PIXEL_FORMAT_BF16_C3_PLANAR:
		return SCL_DATATYPE_BF16;
	case PIXEL_FORMAT_INT8_C1:
	case PIXEL_FORMAT_INT8_C3_PLANAR:
		return SCL_DATATYPE_INT8;
	case PIXEL_FORMAT_UINT8_C1:
	case PIXEL_FORMAT_UINT8_C3_PLANAR:
		return SCL_DATATYPE_U8;
	default:
		return SCL_DATATYPE_DISABLE;
	}

	return SCL_DATATYPE_DISABLE;
}

/* ---- scale logic (moved from vpss_reg.c) ---- */

/**
 * _hw_calc_fac - Compute scale factors + resize cfg (pure, no register I/O).
 * Fills sc_cfg->fac and *resize_out. Returns false if src/crop/dst is invalid
 * (matching the original early-return in _hw_set_scale that skipped reg writes).
 * Shared by _hw_set_scale (commit) and _hw_build_scale_cfg (tile re-derive).
 */
static bool _hw_calc_fac(struct sclr_scale_cfg *sc_cfg,
			 union sclr_resize_cfg *resize_out)
{
	u64 fix_fac;
	struct sclr_fac_cfg fac;
	bool is_fac_over4 = false;
	union sclr_resize_cfg resize_cfg = {.raw = 0};

	fac.h_pos = 0;
	fac.v_pos = 0;

	if (sc_cfg->src.w == 0 || sc_cfg->src.h == 0)
		return false;
	if (sc_cfg->crop.w == 0 || sc_cfg->crop.h == 0)
		return false;
	if (sc_cfg->dst.w == 0 || sc_cfg->dst.h == 0)
		return false;

	if (IS_4TAP(sc_cfg->algorithm)) {
		// scale_x, 18.13
		fix_fac = (u64)(sc_cfg->crop.w) << 13;
		fac.h_fac = osal_div_u64(fix_fac, sc_cfg->dst.w);
		is_fac_over4 |= (fac.h_fac >= (4 << 13));
		// scale_y, 18.13
		fix_fac = (u64)(sc_cfg->crop.h) << 13;
		fac.v_fac = osal_div_u64(fix_fac, sc_cfg->dst.h);
		is_fac_over4 |= (fac.v_fac >= (4 << 13));
		// inlined sclr_set_scale_mode: h_mir/v_mir always 1 for non-tile BICUBIC
		// (matches old driver sclr_set_scale_mode writing 0x03)
		resize_cfg.b.h_mir = 1;
		resize_cfg.b.v_mir = 1;
		resize_cfg.b.cb_mode_en = is_fac_over4;
	} else {
		// scale_x, 8.23
		fix_fac = (u64)(sc_cfg->crop.w) << 23;
		fac.h_fac = osal_div_u64(fix_fac, sc_cfg->dst.w);
		// scale_y, 8.23
		fix_fac = (u64)(sc_cfg->crop.h) << 23;
		fac.v_fac = osal_div_u64(fix_fac, sc_cfg->dst.h);
		// inlined sclr_set_scale_mode: mir_enable=true, cb_enable=false
		resize_cfg.b.h_mir = 1;
		resize_cfg.b.v_mir = 1;
		resize_cfg.b.cb_mode_en = 0;
		resize_cfg.b.h_extend_en = 1;
		resize_cfg.b.v_extend_en = 1;
		if (sc_cfg->algorithm != SCL_COEF_NEAREST) {
			fac.h_pos = (fac.h_fac >= (1 << 23)) ? ((fac.h_fac - (1 << 23)) >> 1)
				: (((1 << 23) - fac.h_fac) >> 1);
			fac.v_pos = (fac.v_fac >= (1 << 23)) ? ((fac.v_fac - (1 << 23)) >> 1)
				: (((1 << 23) - fac.v_fac) >> 1);
			if (fac.h_fac < (1 << 23)) {
				resize_cfg.b.opencv_h_en = 1;
				fac.h_pos |= BIT(31);
				fac.h_pos = (fac.h_pos ^ 0x7fffffff) + 1;
			}
			if (fac.v_fac < (1 << 23)) {
				resize_cfg.b.opencv_v_en = 1;
				fac.v_pos |= BIT(31);
				fac.v_pos = (fac.v_pos ^ 0x7fffffff) + 1;
			}
			//lut round
			resize_cfg.b.lut_h_round_en = 1;
			resize_cfg.b.lut_v_round_en = 1;
		} else {
			fac.h_pos = 1 << 22;
			fac.v_pos = 1 << 22;
			resize_cfg.b.opencv_h_en = 1;
			fac.h_pos |= BIT(31);
			fac.h_pos = (fac.h_pos ^ 0x7fffffff) + 1;
			resize_cfg.b.opencv_v_en = 1;
			fac.v_pos |= BIT(31);
			fac.v_pos = (fac.v_pos ^ 0x7fffffff) + 1;
		}
	}
	*resize_out = resize_cfg;
	/* save computed scale factors for tile_cal_size_by_input/output */
	sc_cfg->fac = fac;
	return true;
}

static void _hw_set_scale(struct vpss_core *core, struct sclr_scale_cfg *sc_cfg)
{
	uintptr_t reg_base = core->reg_base;
	union sclr_resize_cfg resize_cfg = {.raw = 0};

	if (!_hw_calc_fac(sc_cfg, &resize_cfg))
		return;

	sclr_set_resize_cfg(reg_base, resize_cfg);
	sclr_set_scale_fac(reg_base, sc_cfg->fac.h_fac, sc_cfg->fac.v_fac);
	sclr_set_scale_phase(reg_base, sc_cfg->fac.h_pos, sc_cfg->fac.v_pos);
}

/* ---- CSC ctrl logic (moved from vpss_reg.c) ---- */

static void _hw_set_csc_ctrl(struct vpss_core *core, struct sclr_csc_cfg *cfg)
{
	uintptr_t reg_base = core->reg_base;
	u32 tmp = 0;

	if (cfg->datatype != SCL_DATATYPE_DISABLE) {
		tmp |= BIT(1);
	}

	if (cfg->mode == SCL_OUT_HSV) {
		tmp |= BIT(4);
		if (cfg->datatype != SCL_DATATYPE_DISABLE) {
			TRACE_VPSS(DBG_WARN, "hsv can not enable in fp32/fp16/bf16/int8\n");
		}
		if (cfg->hsv_round == SCL_HSV_ROUNDING_TOWARD_ZERO)
			tmp |= BIT(5);
		if (!cfg->work_on_border)
			tmp |= BIT(9);
		sclr_set_csc(reg_base, sclr_get_csc_mtrx(SCL_CSC_NONE));
	} else if (cfg->mode == SCL_OUT_QUANT) {
		tmp |= (cfg->quant_round << 2) | BIT(1) | BIT(0);
		if (!cfg->work_on_border)
			tmp |= BIT(8);
		if (cfg->quant_gain_mode == SCL_QUANT_GAIN_MODE_2)
			tmp |= BIT(11);
		if (cfg->datatype == SCL_DATATYPE_BF16)
			if (cfg->quant_border_type == SCL_QUANT_BORDER_TYPE_127)
				tmp |= BIT(10);
		sclr_set_quant(reg_base, &cfg->quant_form);
	} else if (cfg->mode == SCL_OUT_CONVERT_TO) {
		tmp |= BIT(11) | BIT(1) | BIT(0);
		sclr_set_csc(reg_base, sclr_get_csc_mtrx(SCL_CSC_DATATYPE));
		sclr_set_convert_to(reg_base, &cfg->convert_to_cfg);
	} else if (cfg->mode == SCL_OUT_CSC) {
		tmp |= BIT(0);
		if (!cfg->work_on_border)
			tmp |= BIT(8);
	} else {
		if (!cfg->work_on_border)
			tmp |= BIT(8);
	}

	sclr_csc_ctrl_write_en(reg_base, tmp);

	//yuv422/420 avg
	sclr_odma_write_yuv_avg(reg_base, true);

	sclr_odma_write_datatype(reg_base, cfg->datatype);
}

/* ---- ctrl helper logic (moved from vpss_reg.c) ---- */

/* clamp crop to src (pure); shared by commit and tile re-derive */
static void _hw_clamp_crop(struct sclr_scale_cfg *cfg)
{
	// if crop invalid, use src-size
	if (cfg->crop.w + cfg->crop.x > cfg->src.w) {
		cfg->crop.x = 0;
		cfg->crop.w = cfg->src.w;
	}
	if (cfg->crop.h + cfg->crop.y > cfg->src.h) {
		cfg->crop.y = 0;
		cfg->crop.h = cfg->src.h;
	}
}

static void _hw_ctrl_set_scale(struct vpss_core *core, struct sclr_scale_cfg *cfg)
{
	uintptr_t reg_base = core->reg_base;

	_hw_clamp_crop(cfg);

	sclr_set_input_size(reg_base, cfg->src);
	sclr_set_crop(reg_base, cfg->crop);
	sclr_set_output_size(reg_base, cfg->dst);
	_hw_set_scale(core, cfg);
}

static void _hw_core_set_cfg(struct vpss_core *core, struct sclr_core_cfg *cfg)
{
	_hw_ctrl_set_scale(core, &cfg->sc);
	sclr_update_coef(core->reg_base, cfg->sc.algorithm);
}

static int _hw_ctrl_set_output(struct vpss_core *core, struct sclr_csc_cfg *cfg,
				   enum sclr_format fmt)
{
	if (cfg->mode == SCL_OUT_CSC) {
		if ((cfg->csc_type < SCL_CSC_601_LIMIT_RGB2YUV) &&
			 (cfg->csc_type != SCL_CSC_NONE)) {
			TRACE_VPSS(DBG_ERR, "csc_type Invalid parameter\n");
			return OSAL_EINVAL;
		}
		if (!IS_YUV_FMT(fmt) && (fmt != SCL_FMT_RGB_PLANAR) && (fmt != SCL_FMT_RGB_PACKED)) {
			TRACE_VPSS(DBG_ERR, "format Invalid parameter\n");
			return OSAL_EINVAL;
		}
	} else {
		if (IS_YUV_FMT(fmt) && (fmt != SCL_FMT_Y_ONLY)) {
			TRACE_VPSS(DBG_ERR, "quant/hsv not support yuv format\n");
			return OSAL_EINVAL;
		}
	}

	_hw_set_csc_ctrl(core, cfg);
	return 0;
}

/* ---- privacy mask logic (moved from vpss_reg.c) ---- */

static void _hw_pri_set_cfg(struct vpss_core *core, struct sclr_privacy_cfg *cfg,
				u16 sc_dst_w, u16 sc_dst_h)
{
	uintptr_t reg_base = core->reg_base;
	u16 grid_line_per_frame, grid_num_per_line;
	u16 w, h;
	u16 pitch;

	osal_io_write(reg_base + REG_SCL_PRI_CFG, cfg->cfg.raw);

	if (cfg->cfg.b.fit_picture) {
		w = sc_dst_w;
		h = sc_dst_h;
	} else {
		osal_io_write(reg_base + REG_SCL_PRI_START, (cfg->start.y << 16) | cfg->start.x);
		osal_io_write(reg_base + REG_SCL_PRI_END, (cfg->end.y << 16) | cfg->end.x);
		w = cfg->end.x - cfg->start.x + 1;
		h = cfg->end.y - cfg->start.y + 1;
	}

	osal_io_write(reg_base + REG_SCL_PRI_ALPHA,
		   (cfg->map_cfg.alpha_factor << 8) | cfg->map_cfg.no_mask_idx);
	osal_io_write(reg_base + REG_SCL_PRI_MAP_ADDR_L, cfg->map_cfg.base);
	osal_io_write(reg_base + REG_SCL_PRI_MAP_ADDR_H, cfg->map_cfg.base >> 32);

	if (cfg->cfg.b.mode == 0) {
		u8 grid_shift = cfg->cfg.b.grid_size ? 4 : 3;

		grid_num_per_line = UPPER(w, grid_shift);
		grid_line_per_frame = UPPER(h, grid_shift);
		osal_io_write(reg_base + REG_SCL_PRI_GRID_CFG,
			   (grid_num_per_line << 16) | (grid_line_per_frame - 1));
		pitch = ALIGN(grid_num_per_line, 16);
	} else {
		osal_io_write(reg_base + REG_SCL_PRI_GRID_CFG,
			   (w << 16) | (h - 1));
		pitch = ALIGN(w, 16);
	}

	osal_io_write(reg_base + REG_SCL_PRI_MAP_AXI_CFG, (cfg->map_cfg.axi_burst << 16) | pitch);
}

/* ---- ip_ctrl helpers (ported from old vpss_ip_ctrl.c) ---- */

static u8 _gop_get_bpp(enum sclr_gop_format fmt)
{
	return (fmt == SCL_GOP_FMT_ARGB8888) ? 4 :
		(fmt == SCL_GOP_FMT_256LUT) ? 1 : 2;
}

static void _hw_set_y_ratio(struct vpss_core *core, u32 y_ratio, enum sclr_csc csc_type)
{
	int i;
	struct sclr_csc_matrix csc_matrix;
	struct sclr_csc_matrix *def_matrix = sclr_get_csc_mtrx(csc_type);

	csc_matrix = *def_matrix;
	for (i = 0; i < 3; i++)
		csc_matrix.coef[0][i] = (def_matrix->coef[0][i] * y_ratio) / YRATIO_SCALE;

	sclr_set_csc(core->reg_base, &csc_matrix);
}

static void _hw_set_border(struct vpss_core *core, const struct sc_border_param *param,
			       struct sclr_odma_cfg *odma_cfg)
{
	struct sclr_border_cfg cfg;
	uintptr_t reg_base = core->reg_base;
	struct vip_rect *dst_rect = &core->cfg.chn_cfg.dst_rect;

	if (param->enable) {
		/* full-size odma for border: keep addr/pitch, cover whole frame */
		odma_cfg->mem.start_x = 0;
		odma_cfg->mem.start_y = 0;
		odma_cfg->mem.width = odma_cfg->frame_size.w;
		odma_cfg->mem.height = odma_cfg->frame_size.h;
		sclr_odma_set_mem(reg_base, &odma_cfg->mem);

		TRACE_VPSS(DBG_DEBUG, "%15s%10s(%4d %4d)\n",
			"border enable", "offset", param->offset_x, param->offset_y);
	}

	cfg.cfg.b.enable = param->enable;
	cfg.cfg.b.bd_color_r = param->bg_color[0];
	cfg.cfg.b.bd_color_g = param->bg_color[1];
	cfg.cfg.b.bd_color_b = param->bg_color[2];
	cfg.start.x = param->offset_x;
	cfg.start.y = param->offset_y;

	if ((dst_rect->width + cfg.start.x) > odma_cfg->mem.width) {
		TRACE_VPSS(DBG_DEBUG, "[sc%d] sc_width(%d) + offset(%d) > odma_width(%d)\n",
			   core->id, dst_rect->width, cfg.start.x, odma_cfg->mem.width);
		cfg.start.x = odma_cfg->mem.width - dst_rect->width;
	}

	if ((dst_rect->height + cfg.start.y) > odma_cfg->mem.height) {
		TRACE_VPSS(DBG_DEBUG, "[sc%d] sc_height(%d) + offset(%d) > odma_height(%d)\n",
			   core->id, dst_rect->height, cfg.start.y, odma_cfg->mem.height);
		cfg.start.y = odma_cfg->mem.height - dst_rect->height;
	}

	sclr_border_set_cfg_raw(reg_base, &cfg);
}

static void _hw_set_border_vpp(struct vpss_core *core, u8 border_idx,
				   const struct sc_border_vpp_param *param)
{
	struct sclr_border_vpp_cfg border_cfg;

	osal_memset(&border_cfg, 0, sizeof(border_cfg));
	border_cfg.cfg.b.enable = param->enable;
	border_cfg.cfg.b.bd_color_r = param->bg_color[0];
	border_cfg.cfg.b.bd_color_g = param->bg_color[1];
	border_cfg.cfg.b.bd_color_b = param->bg_color[2];
	border_cfg.inside_start.x = param->inside.start_x;
	border_cfg.inside_start.y = param->inside.start_y;
	border_cfg.inside_end.x = param->inside.end_x;
	border_cfg.inside_end.y = param->inside.end_y;
	border_cfg.outside_start.x = param->outside.start_x;
	border_cfg.outside_start.y = param->outside.start_y;
	border_cfg.outside_end.x = param->outside.end_x;
	border_cfg.outside_end.y = param->outside.end_y;

	sclr_border_vpp_set_cfg(core->reg_base, border_idx, &border_cfg);
}

/*
 * Intersect [*start, *end) with the window [win_start, win_end) (win_end is
 * exclusive). Never grows the segment: a segment that does not overlap the
 * window reports false and must be dropped, because the border_vpp rects are
 * plain rectangles here, not lines with a thickness to preserve.
 */
static bool border_vpp_clip_line(s32 *start, s32 *end, s32 win_start, s32 win_end)
{
	if (*start < win_start)
		*start = win_start;
	if (*end > win_end)
		*end = win_end;
	return (*end > *start);
}

/*
 * Clip one border_vpp rect to a tile's output window [x_off, x_off+x_val) x
 * [y_off, y_off+y_val), rewrite it into tile-relative coordinates and program
 * it into slot @border_idx. Degenerate results disable the slot.
 *
 * The engine paints the ring between inside and outside, so the two rects are
 * not independent: inside must stay at least the border thickness within
 * outside on every side. Clipping them separately (or restoring a clipped
 * span) lets inside escape outside and the ring degenerates into a solid
 * block. Clip outside to the window, then re-derive inside from the clipped
 * rectangle, insetting it by the original thickness and collapsing it when the
 * window is smaller than the frame it cuts through.
 *
 * Window sizes differ per mode (online and offline split the frame into
 * different tile heights), so the math is kept window-agnostic: every edge is
 * clamped to the window, and both rectangle culling cases below are handled
 * explicitly.
 */
static void _hw_set_border_vpp_tile(struct vpss_core *core, u8 border_idx,
				    const struct sc_border_vpp_param *param,
				    u32 x_off, u32 x_val, u32 y_off, u32 y_val)
{
	struct sc_border_vpp_param p = *param;
	s32 out_x0 = p.outside.start_x, out_x1 = p.outside.end_x;
	s32 out_y0 = p.outside.start_y, out_y1 = p.outside.end_y;
	s32 in_x0, in_x1, in_y0, in_y1;

	if (!p.enable ||
	    !border_vpp_clip_line(&out_x0, &out_x1, x_off, x_off + x_val) ||
	    !border_vpp_clip_line(&out_y0, &out_y1, y_off, y_off + y_val)) {
		p.enable = false;
	} else {
		/* the window cuts only through the interior: every edge falls
		 * outside it, so there is no ring to paint on this tile */
		if (out_x0 >= p.inside.start_x && out_x1 <= p.inside.end_x &&
		    out_y0 >= p.inside.start_y && out_y1 <= p.inside.end_y) {
			p.enable = false;
			_hw_set_border_vpp(core, border_idx, &p);
			return;
		}
		in_x0 = p.inside.start_x;
		in_x1 = p.inside.end_x;
		in_y0 = p.inside.start_y;
		in_y1 = p.inside.end_y;
		if (in_x0 < out_x0)
			in_x0 = out_x0;
		if (in_x1 > out_x1)
			in_x1 = out_x1;
		if (in_y0 < out_y0)
			in_y0 = out_y0;
		if (in_y1 > out_y1)
			in_y1 = out_y1;
		/* the clamped hollow rectangle can invert when the window shows
		 * only a piece of the border band on that axis. Normalise it to an
		 * empty interval sitting on the outer edge so the whole clipped
		 * band is painted; a sliver of width 1 is kept, only a negative
		 * span is degenerate. */
		if (in_x1 <= in_x0)
			in_x0 = in_x1 = out_x0;
		if (in_y1 <= in_y0)
			in_y0 = in_y1 = out_y0;
		p.outside.start_x = out_x0 - x_off;
		p.outside.end_x = out_x1 - x_off;
		p.outside.start_y = out_y0 - y_off;
		p.outside.end_y = out_y1 - y_off;
		p.inside.start_x = in_x0 - x_off;
		p.inside.end_x = in_x1 - x_off;
		p.inside.start_y = in_y0 - y_off;
		p.inside.end_y = in_y1 - y_off;
	}

	_hw_set_border_vpp(core, border_idx, &p);
}

/*
 * Select up to SCL_MAX_BORDER_VPP rects for the current output window
 * (whole frame, or one tile): the first rects (in config order) that are
 * visible in the window win the slots; rects beyond the budget are skipped
 * for this window. Selection is per-window, so a rect skipped on one tile
 * can still be drawn on another.
 */
static u8 _hw_border_vpp_sel(const struct vpss_core *core, u8 *sel,
			     u32 x_off, u32 x_val, u32 y_off, u32 y_val)
{
	const struct sc_border_vpp_param *cfgs = core->cfg.chn_cfg.border_vpp_cfg;
	u8 n_sel = 0;
	u8 i;

	for (i = 0; i < VPSS_RECT_NUM; i++) {
		s32 out_x0, out_x1, out_y0, out_y1;

		if (!cfgs[i].enable)
			continue;
		out_x0 = cfgs[i].outside.start_x;
		out_x1 = cfgs[i].outside.end_x;
		out_y0 = cfgs[i].outside.start_y;
		out_y1 = cfgs[i].outside.end_y;
		if (!border_vpp_clip_line(&out_x0, &out_x1, x_off, x_off + x_val) ||
		    !border_vpp_clip_line(&out_y0, &out_y1, y_off, y_off + y_val)) {
			TRACE_VPSS(DBG_INFO, "vpss(%d) border_vpp rect(%d) out of window, skip.\n",
				   core->id, i);
			continue;
		}
		if (n_sel >= SCL_MAX_BORDER_VPP) {
			TRACE_VPSS(DBG_INFO, "vpss(%d) border_vpp rect(%d) over %d, drop.\n",
				   core->id, i, SCL_MAX_BORDER_VPP);
			continue;
		}
		sel[n_sel++] = i;
	}

	return n_sel;
}

/* program the selected rects into the HW slots, clipped to the window */
static void _hw_set_border_vpp_sel(struct vpss_core *core,
				   u32 x_off, u32 x_val, u32 y_off, u32 y_val)
{
	const struct sc_border_vpp_param *cfgs = core->cfg.chn_cfg.border_vpp_cfg;
	u8 sel[VPSS_RECT_NUM];
	u8 n_sel, i;

	n_sel = _hw_border_vpp_sel(core, sel, x_off, x_val, y_off, y_val);

	for (i = 0; i < SCL_MAX_BORDER_VPP; i++) {
		if (i < n_sel) {
			_hw_set_border_vpp_tile(core, i, &cfgs[sel[i]],
						x_off, x_val, y_off, y_val);
		} else {
			struct sc_border_vpp_param dis = {0};

			_hw_set_border_vpp(core, i, &dis);
		}
	}
}

static int _hw_set_convertto(struct vpss_core *core, const struct convertto_param *param,
			     struct sclr_odma_cfg *odma_cfg)
{
	if (!param->enable)
		return 0;

	if ((odma_cfg->fmt != SCL_FMT_RGB_PLANAR) &&
		(odma_cfg->fmt != SCL_FMT_BF16)) {
		TRACE_VPSS(DBG_ERR, "convertto only support rgb planar + bf16.\n");
		return -1;
	}
	osal_memcpy(odma_cfg->csc_cfg.convert_to_cfg.a_frac, param->a_frac, sizeof(param->a_frac));
	osal_memcpy(odma_cfg->csc_cfg.convert_to_cfg.b_frac, param->b_frac, sizeof(param->b_frac));

	odma_cfg->csc_cfg.mode = SCL_OUT_CONVERT_TO;
	odma_cfg->csc_cfg.work_on_border = false;

	_hw_ctrl_set_output(core, &odma_cfg->csc_cfg, odma_cfg->fmt);
	return 0;
}

static int _hw_set_quant(struct vpss_core *core, const struct sc_quant_param *param,
			struct sclr_odma_cfg *odma_cfg)
{
	if (!param->enable)
		return 0;

	osal_memcpy(odma_cfg->csc_cfg.quant_form.sc_frac, param->sc_frac, sizeof(param->sc_frac));
	osal_memcpy(odma_cfg->csc_cfg.quant_form.sub, param->sub, sizeof(param->sub));
	osal_memcpy(odma_cfg->csc_cfg.quant_form.sub_frac, param->sub_frac, sizeof(param->sub_frac));

	odma_cfg->csc_cfg.mode = SCL_OUT_QUANT;
	odma_cfg->csc_cfg.quant_round = (enum sclr_quant_rounding)param->rounding;
	odma_cfg->csc_cfg.work_on_border = false;

	_hw_ctrl_set_output(core, &odma_cfg->csc_cfg, odma_cfg->fmt);

	/* The old monolithic design reconfigured the img-in CSC to RGB2YUV here
	 * when the output was quantized YUV (so the scaler feeds YUV into the
	 * quant block). In the new layered design the img-in CSC is owned by
	 * img_update and not reachable from sc_update, so this workaround is
	 * intentionally dropped — quantized YUV output must be set up at the
	 * img layer instead. */
	return 0;
}

static void _hw_set_sb(struct vpss_core *core, const struct odma_sb_cfg *sb_cfg)
{
	uintptr_t reg_base = core->reg_base;
	struct sclr_odma_sb_cfg odma_sb_cfg;
	struct sclr_top_sb_cfg top_cfg;

	odma_sb_cfg.sb_cfg.raw = 0;

	/* sb_mode: 0: disable, 1: free-run mode, 2: frame-base mode */
	if (sb_cfg->sb_mode == 0) {
		odma_sb_cfg.sb_cfg.b.sb_mode = 0;
		sclr_odma_set_sb(reg_base, &odma_sb_cfg);
		return;
	}

	if (!core->support_sbm) {
		TRACE_VPSS(DBG_ERR, "Not support sbm for vpss%d\n", core->id);
		return;
	}

	/* top */
	top_cfg.ctrl.raw = 0;
	if (sb_cfg->sb_wr_ctrl_idx)
		top_cfg.ctrl.b.sb_wr_ctrl1 = 1;
	else
		top_cfg.ctrl.b.sb_wr_ctrl0 = 1;

	sclr_top_set_sb(reg_base, &top_cfg);

	/* odma */
	odma_sb_cfg.sb_cfg.b.sb_mode = sb_cfg->sb_mode;
	odma_sb_cfg.sb_cfg.b.sb_size = sb_cfg->sb_size;
	odma_sb_cfg.sb_cfg.b.sb_nb = sb_cfg->sb_nb - 1;
	odma_sb_cfg.sb_cfg.b.sb_full_nb = sb_cfg->sb_full_nb - 1;
	sclr_odma_set_sb(reg_base, &odma_sb_cfg);


	TRACE_VPSS(DBG_DEBUG, "%10s(%4d)%10s(%4d)%10s(%4d)%10s(%4d)%20s(%4d)\n",
		"sb_mode", sb_cfg->sb_mode, "sb_size", sb_cfg->sb_size,
		"sb_nb", sb_cfg->sb_nb, "sb_full_nb", sb_cfg->sb_full_nb,
		"sb_wr_ctrl_idx", sb_cfg->sb_wr_ctrl_idx);
}

static int _hw_set_gop_cfg(struct vpss_core *core, u8 layer,
			const struct sc_gop_cfg *cfg, struct sclr_size size)
{
	uintptr_t reg_base = core->reg_base;
	struct sclr_gop_cfg gop_cfg;
	struct sclr_gop_odec_cfg *odec_cfg = &gop_cfg.odec_cfg;
	const struct sc_gop_lut_cfg *lut_cfg = &cfg->lut_cfg;
	struct sclr_gop_ow_cfg *ow_cfg;
	struct sclr_gop_fb_cfg fb_cfg;
	u8 bpp = 0, ow_idx, i;
	u32 fb_num_tmp, pix_num;
	int ret = -1;

	osal_memset(&gop_cfg, 0, sizeof(gop_cfg));

	gop_cfg.gop_ctrl.raw &= ~0xfff;
	gop_cfg.gop_ctrl.b.hscl_en = cfg->hscale_x2;
	gop_cfg.gop_ctrl.b.vscl_en = cfg->vscale_x2;
	gop_cfg.gop_ctrl.b.colorkey_en = cfg->colorkey_en;
	gop_cfg.gop_ctrl.b.burst = 0xf;
	gop_cfg.colorkey = cfg->colorkey;

	if (lut_cfg->is_updated) {
		sclr_gop_setup_256LUT(reg_base, layer, lut_cfg->lut_length,
				      (u16 *)lut_cfg->lut_addr);
		TRACE_VPSS(DBG_DEBUG, "GOP update 256LUT.\n");
	}

	if (cfg->odec.enable) { /* odec enable */
		ow_idx = cfg->odec.attached_ow;
		ow_cfg = &gop_cfg.ow_cfg[ow_idx];
		gop_cfg.gop_ctrl.raw |= BIT(ow_idx);

		if (cfg->param[ow_idx].fmt >= SCL_GOP_FMT_MAX) {
			TRACE_VPSS(DBG_ERR, "GOP FMT Error\n");
		} else {
			ow_cfg->fmt = (enum sclr_gop_format)cfg->param[ow_idx].fmt;
		}
		ow_cfg->addr = cfg->param[ow_idx].phy_addr;
		ow_cfg->pitch = cfg->param[ow_idx].stride;
		ow_cfg->start.x = cfg->param[ow_idx].rect.left;
		ow_cfg->start.y = cfg->param[ow_idx].rect.top;
		ow_cfg->img_size.w = cfg->param[ow_idx].rect.width;
		ow_cfg->img_size.h = cfg->param[ow_idx].rect.height;
		ow_cfg->end.x = ow_cfg->start.x + ow_cfg->img_size.w;
		ow_cfg->end.y = ow_cfg->start.y + ow_cfg->img_size.h;

		/* while reg_odec_en=1, odec_stream_size = {reg_ow_dram_vsize,reg_ow_dram_hsize} */
		ow_cfg->mem_size.w = ALIGN(cfg->odec.bso_sz, 16) & 0x7fff;
		ow_cfg->mem_size.h = ALIGN(cfg->odec.bso_sz, 16) >> 15;

		/* set odec cfg */
		odec_cfg->odec_ctrl.b.odec_en = true;
		odec_cfg->odec_ctrl.b.odec_int_en = true;
		odec_cfg->odec_ctrl.b.odec_int_clr = true;
		odec_cfg->odec_ctrl.b.odec_attached_idx = ow_idx;

		sclr_gop_ow_set_cfg(reg_base, layer, ow_idx, ow_cfg);
		ret = 0;
		TRACE_VPSS(DBG_DEBUG, "gop%d odec:%10s(%4d)%10s(%4d)%10s(%4d)\n", layer,
				"enable", cfg->odec.enable,
				"attached_ow", cfg->odec.attached_ow,
				"bso_sz", cfg->odec.bso_sz);

		TRACE_VPSS(DBG_DEBUG,
			"ow%d:%11s(%4d)%10s(%4d %4d %4d %4d)%10s(%6d)%10s(0x%llx)\n", ow_idx,
			"fmt", cfg->param[ow_idx].fmt,
			"rect", cfg->param[ow_idx].rect.left, cfg->param[ow_idx].rect.top,
			   cfg->param[ow_idx].rect.width, cfg->param[ow_idx].rect.height,
			"stride", cfg->param[ow_idx].stride,
			"phy_addr", cfg->param[ow_idx].phy_addr);
	} else { /* normal gop w/o odec enabled */
		for (ow_idx = 0; ow_idx < cfg->num_of_gop; ++ow_idx) {
			ow_cfg = &gop_cfg.ow_cfg[ow_idx];
			gop_cfg.gop_ctrl.raw |= BIT(ow_idx);

			if (cfg->param[ow_idx].fmt >= SCL_GOP_FMT_MAX) {
				TRACE_VPSS(DBG_ERR, "GOP FMT Error\n");
			} else {
				bpp = _gop_get_bpp((enum sclr_gop_format)cfg->param[ow_idx].fmt);
				ow_cfg->fmt = (enum sclr_gop_format)cfg->param[ow_idx].fmt;
			}
			ow_cfg->addr = cfg->param[ow_idx].phy_addr;
			ow_cfg->pitch = cfg->param[ow_idx].stride;
			if (cfg->param[ow_idx].rect.left < 0) {
				ow_cfg->start.x = 0;
				ow_cfg->addr -= bpp * cfg->param[ow_idx].rect.left;
				ow_cfg->img_size.w
					= cfg->param[ow_idx].rect.width + cfg->param[ow_idx].rect.left;
			} else if ((cfg->param[ow_idx].rect.left + cfg->param[ow_idx].rect.width) > size.w) {
				ow_cfg->start.x = cfg->param[ow_idx].rect.left;
				ow_cfg->img_size.w = size.w - cfg->param[ow_idx].rect.left;
				ow_cfg->mem_size.w = cfg->param[ow_idx].stride;
			} else {
				ow_cfg->start.x = cfg->param[ow_idx].rect.left;
				ow_cfg->img_size.w = cfg->param[ow_idx].rect.width;
				ow_cfg->mem_size.w = cfg->param[ow_idx].stride;
			}

			if (cfg->param[ow_idx].rect.top < 0) {
				ow_cfg->start.y = 0;
				ow_cfg->addr -= ow_cfg->pitch * cfg->param[ow_idx].rect.top;
				ow_cfg->img_size.h
					= cfg->param[ow_idx].rect.height + cfg->param[ow_idx].rect.top;
			} else if ((cfg->param[ow_idx].rect.top + cfg->param[ow_idx].rect.height) > size.h) {
				ow_cfg->start.y = cfg->param[ow_idx].rect.top;
				ow_cfg->img_size.h = size.h - cfg->param[ow_idx].rect.top;
			} else {
				ow_cfg->start.y = cfg->param[ow_idx].rect.top;
				ow_cfg->img_size.h = cfg->param[ow_idx].rect.height;
			}

			ow_cfg->end.x = ow_cfg->start.x +
					(ow_cfg->img_size.w << gop_cfg.gop_ctrl.b.hscl_en) -
					gop_cfg.gop_ctrl.b.hscl_en;
			ow_cfg->end.y = ow_cfg->start.y +
					(ow_cfg->img_size.h << gop_cfg.gop_ctrl.b.vscl_en) -
					gop_cfg.gop_ctrl.b.vscl_en;
			ow_cfg->mem_size.w = ALIGN(ow_cfg->img_size.w * bpp, GOP_ALIGNMENT);
			ow_cfg->mem_size.h = ow_cfg->img_size.h;

			if (ow_cfg->fmt == SCL_GOP_FMT_FONT) {
				ow_cfg->mem_size.w = ALIGN((ow_cfg->img_size.w + 7) / 8, GOP_ALIGNMENT);
				gop_cfg.font_fg_color = 0xffff;
				gop_cfg.font_bg_color = 0x0;
				gop_cfg.font_fg_inv_color = 0xf000;
				gop_cfg.font_bg_inv_color = 0x0;

				for (i = 0; i < 2; i++) {
					if (cfg->invert_param[i].ow_idx == ow_idx) {
						if (cfg->invert_param[i].invert_color.inv_col_en) {
							fb_num_tmp = ow_cfg->img_size.w /
								cfg->invert_param[i].invert_color.
								inv_col_area.width;
							fb_cfg.fb_ctrl.b.enable = 1;
							fb_cfg.fb_ctrl.b.attach_ow = ow_idx;
							gop_cfg.fb_ctrl.b.hi_thr =
								cfg->invert_param[i].invert_color.lum_thresh >> 2;
							gop_cfg.fb_ctrl.b.lo_thr =
								(gop_cfg.fb_ctrl.b.hi_thr * 8 + 5) / 10;
							gop_cfg.fb_ctrl.b.lo_thr_inv =
								cfg->invert_param[i].invert_color.chg_mod;
							fb_cfg.fb_ctrl.b.fb_num = fb_num_tmp - 1;
							fb_cfg.fb_ctrl.b.width = ow_cfg->img_size.w / fb_num_tmp - 1;
							pix_num = (fb_cfg.fb_ctrl.b.width + 1) * ow_cfg->img_size.h;
							fb_cfg.fb_ctrl.b.sample_rate = (pix_num >> 3) >> 5;
							fb_cfg.fb_ctrl.b.pix_thr =
								(((pix_num >> 3) >> fb_cfg.fb_ctrl.b.sample_rate) *
								65 + 50) / 100;
							sclr_gop_fb_set_cfg(reg_base, layer, i, &fb_cfg);
						}
					}
				}
			}
			sclr_gop_ow_set_cfg(reg_base, layer, ow_idx, ow_cfg);
			ret = 0;

			TRACE_VPSS(DBG_DEBUG,
				"ow%d:%11s(%4d)%10s(%4d %4d %4d %4d)%10s(%6d)%10s(0x%llx)\n", ow_idx,
				"fmt", cfg->param[ow_idx].fmt,
				"rect", cfg->param[ow_idx].rect.left, cfg->param[ow_idx].rect.top,
				   cfg->param[ow_idx].rect.width, cfg->param[ow_idx].rect.height,
				"stride", cfg->param[ow_idx].stride,
				"phy_addr", cfg->param[ow_idx].phy_addr);
		}

		/* set odec enable to false */
		odec_cfg->odec_ctrl.b.odec_en = false;
	}
	sclr_gop_set_cfg(reg_base, layer, &gop_cfg);

	return ret;
}

/**
 * _hw_tile_set_gop_cfg - Reprogram GOP OWs for the current tile.
 *
 * The GOP OW start/end registers are interpreted relative to the scaler output
 * window, which in tile mode is the current tile (output_size is set to the
 * tile's dst by _hw_tile_set_cfg). User OW rects are in full-frame output
 * coordinates, so each OW is translated by the tile's output offset (h_off/v_off)
 * and then clipped against the tile's output size (h_val/v_val) — exactly the
 * left<0 / right-overflow clipping _hw_set_gop_cfg applies at frame level,
 * which also advances the DRAM address past the clipped-off top/left of the OSD
 * bitmap. OWs that fall entirely outside the tile are disabled (their enable bit
 * is cleared for this tile).
 *
 * When an OW straddles the h-tile boundary, the right-tile addr offset
 * (bpp * (boundary - ow_x)) must be DMA-aligned. A few-pixel shift is applied
 * to both tiles (ported from old vip _gop_tile_shift) so the offset becomes
 * aligned; without it the right-tile half shows rainbow garbage / column skew.
 *
 * Only the uncompressed-bitmap OW path is split here. odec (compressed
 * bitstream) OWs are not linearly clippable and keep the sc_update programming.
 */
static void _hw_tile_set_gop_cfg(struct vpss_core *core, u8 layer,
				 const struct sc_gop_cfg *cfg,
				 u16 h_off, u16 h_val, u16 v_off, u16 v_val,
				 u16 total_w)
{
	uintptr_t reg_base = core->reg_base;
	struct sclr_gop_cfg gop_cfg;
	struct sclr_gop_ow_cfg *ow_cfg;
	const struct sc_gop_param *param;
	struct sclr_gop_fb_cfg fb_cfg = {0};
	struct sclr_size size = {.w = h_val, .h = v_val};
	struct vip_rect r;
	u8 bpp = 0, ow_idx, i;
	u32 fb_num_tmp, pix_num;
	u32 disp_w, disp_h;
	/* GOP DMA addr must be 32-byte aligned (same as old VIP_ALIGNMENT on
	 * cv183x, and matching RGN canvas stride ALIGN(..., 32)). */
	const u16 dma_align = 32;

	/* odec bitstream is not linearly tile-clippable; keep sc_update cfg */
	if (cfg->odec.enable || cfg->num_of_gop == 0)
		return;

	osal_memset(&gop_cfg, 0, sizeof(gop_cfg));

	gop_cfg.gop_ctrl.raw &= ~0xfff;
	gop_cfg.gop_ctrl.b.hscl_en = cfg->hscale_x2;
	gop_cfg.gop_ctrl.b.vscl_en = cfg->vscale_x2;
	gop_cfg.gop_ctrl.b.colorkey_en = cfg->colorkey_en;
	gop_cfg.gop_ctrl.b.burst = 0xf;
	gop_cfg.colorkey = cfg->colorkey;

	for (ow_idx = 0; ow_idx < cfg->num_of_gop; ++ow_idx) {
		s32 ow_x, ow_y;
		u32 ow_w, ow_h;
		u16 boundary;

		param = &cfg->param[ow_idx];
		ow_cfg = &gop_cfg.ow_cfg[ow_idx];

		ow_x = (__s32)param->rect.left;
		ow_y = (__s32)param->rect.top;
		ow_w = param->rect.width;
		ow_h = param->rect.height;

		if (param->fmt >= SCL_GOP_FMT_MAX) {
			TRACE_VPSS(DBG_ERR, "GOP FMT Error\n");
		} else {
			bpp = _gop_get_bpp((enum sclr_gop_format)param->fmt);
			ow_cfg->fmt = (enum sclr_gop_format)param->fmt;
		}
		ow_cfg->addr = param->phy_addr;
		ow_cfg->pitch = param->stride;

		/* H-tile DMA-addr alignment WA (from old vip _gop_tile_shift).
		 * boundary is the left-tile's right edge (= right-tile's h_off). */
		boundary = (h_off == 0) ? h_val : h_off;
		if (bpp && (ow_x < (__s32)boundary) &&
		    (ow_x + (__s32)ow_w > (__s32)boundary)) {
			s16 byte_offset = (bpp * (boundary - ow_x)) & (dma_align - 1);
			s8 pixel_offset = 0;

			if (byte_offset) {
				if (byte_offset <= (dma_align - byte_offset)) {
					pixel_offset = byte_offset / bpp;
					if (ow_x + (__s32)ow_w + pixel_offset > (__s32)total_w)
						pixel_offset = -(s8)((dma_align - byte_offset) / bpp);
				} else {
					pixel_offset = -(s8)((dma_align - byte_offset) / bpp);
					if (ow_x + pixel_offset < 0)
						pixel_offset = byte_offset / bpp;
				}
				ow_x += pixel_offset;
				TRACE_VPSS(DBG_DEBUG,
					   "gop tile dma wa: ow=%d byte_off=%d pix_off=%d ow_x=%d\n",
					   ow_idx, byte_offset, pixel_offset, ow_x);
			}
		}

		/* translate to tile-relative output coords */
		r.left = ow_x - h_off;
		r.top = ow_y - v_off;
		r.width = ow_w;
		r.height = ow_h;

		/* skip OWs whose displayed footprint does not intersect this tile.
		 * hscl_en/vscl_en double the footprint, so account for it here. */
		disp_w = r.width << gop_cfg.gop_ctrl.b.hscl_en;
		disp_h = r.height << gop_cfg.gop_ctrl.b.vscl_en;
		if ((r.left + (__s32)disp_w) <= 0 || r.left >= (__s32)size.w ||
		    (r.top + (__s32)disp_h) <= 0 || r.top >= (__s32)size.h)
			continue;

		/* x clip against tile output width (mirrors _hw_set_gop_cfg) */
		if (r.left < 0) {
			ow_cfg->start.x = 0;
			ow_cfg->addr -= bpp * r.left;
			ow_cfg->img_size.w = r.width + r.left;
		} else if ((r.left + (__s32)r.width) > size.w) {
			ow_cfg->start.x = r.left;
			ow_cfg->img_size.w = size.w - r.left;
		} else {
			ow_cfg->start.x = r.left;
			ow_cfg->img_size.w = r.width;
		}

		/* y clip against tile output height */
		if (r.top < 0) {
			ow_cfg->start.y = 0;
			ow_cfg->addr -= ow_cfg->pitch * r.top;
			ow_cfg->img_size.h = r.height + r.top;
		} else if ((r.top + (__s32)r.height) > size.h) {
			ow_cfg->start.y = r.top;
			ow_cfg->img_size.h = size.h - r.top;
		} else {
			ow_cfg->start.y = r.top;
			ow_cfg->img_size.h = r.height;
		}

		/* OW is visible in this tile -> enable it */
		gop_cfg.gop_ctrl.raw |= BIT(ow_idx);

		ow_cfg->end.x = ow_cfg->start.x +
				(ow_cfg->img_size.w << gop_cfg.gop_ctrl.b.hscl_en) -
				gop_cfg.gop_ctrl.b.hscl_en;
		ow_cfg->end.y = ow_cfg->start.y +
				(ow_cfg->img_size.h << gop_cfg.gop_ctrl.b.vscl_en) -
				gop_cfg.gop_ctrl.b.vscl_en;
		ow_cfg->mem_size.w = ALIGN(ow_cfg->img_size.w * bpp, GOP_ALIGNMENT);
		ow_cfg->mem_size.h = ow_cfg->img_size.h;

		if (ow_cfg->fmt == SCL_GOP_FMT_FONT) {
			ow_cfg->mem_size.w = ALIGN((ow_cfg->img_size.w + 7) / 8, GOP_ALIGNMENT);
			gop_cfg.font_fg_color = 0xffff;
			gop_cfg.font_bg_color = 0x0;
			gop_cfg.font_fg_inv_color = 0xf000;
			gop_cfg.font_bg_inv_color = 0x0;

			for (i = 0; i < 2; i++) {
				if (cfg->invert_param[i].ow_idx == ow_idx) {
					if (cfg->invert_param[i].invert_color.inv_col_en) {
						fb_num_tmp = ow_cfg->img_size.w /
							cfg->invert_param[i].invert_color.
							inv_col_area.width;
						fb_cfg.fb_ctrl.b.enable = 1;
						fb_cfg.fb_ctrl.b.attach_ow = ow_idx;
						gop_cfg.fb_ctrl.b.hi_thr =
							cfg->invert_param[i].invert_color.lum_thresh >> 2;
						gop_cfg.fb_ctrl.b.lo_thr =
							(gop_cfg.fb_ctrl.b.hi_thr * 8 + 5) / 10;
						gop_cfg.fb_ctrl.b.lo_thr_inv =
							cfg->invert_param[i].invert_color.chg_mod;
						fb_cfg.fb_ctrl.b.fb_num = fb_num_tmp - 1;
						fb_cfg.fb_ctrl.b.width = ow_cfg->img_size.w / fb_num_tmp - 1;
						pix_num = (fb_cfg.fb_ctrl.b.width + 1) * ow_cfg->img_size.h;
						fb_cfg.fb_ctrl.b.sample_rate = (pix_num >> 3) >> 5;
						fb_cfg.fb_ctrl.b.pix_thr =
							(((pix_num >> 3) >> fb_cfg.fb_ctrl.b.sample_rate) *
							65 + 50) / 100;
						sclr_gop_fb_set_cfg(reg_base, layer, i, &fb_cfg);
					}
				}
			}
		}
		sclr_gop_ow_set_cfg(reg_base, layer, ow_idx, ow_cfg);
	}

	/* odec stays disabled in the tile path */
	gop_cfg.odec_cfg.odec_ctrl.b.odec_en = false;
	sclr_gop_set_cfg(reg_base, layer, &gop_cfg);
}

static void _hw_set_coverex(struct vpss_core *core, const struct sc_cover_param *cover_cfg)
{
	int i;
	struct sclr_cover_cfg sc_cover_cfg;
	uintptr_t reg_base = core->reg_base;

	for (i = 0; i < VPSS_COVER_NUM; i++) {
		if (cover_cfg[i].enable) {
			sc_cover_cfg.start.raw = 0;
			sc_cover_cfg.color.raw = 0;
			sc_cover_cfg.start.b.enable = 1;
			sc_cover_cfg.start.b.x = cover_cfg[i].rect.left;
			sc_cover_cfg.start.b.y = cover_cfg[i].rect.top;
			sc_cover_cfg.img_size.w = cover_cfg[i].rect.width;
			sc_cover_cfg.img_size.h = cover_cfg[i].rect.height;
			sc_cover_cfg.color.b.cover_color_r = (cover_cfg[i].color >> 16) & 0xff;
			sc_cover_cfg.color.b.cover_color_g = (cover_cfg[i].color >> 8) & 0xff;
			sc_cover_cfg.color.b.cover_color_b = cover_cfg[i].color & 0xff;
		} else {
			sc_cover_cfg.start.raw = 0;
		}
		sclr_cover_set_cfg(reg_base, i, &sc_cover_cfg);
	}
}

static void _hw_set_mosaic(struct vpss_core *core, const struct sc_mosaic_cfg *cfg)
{
	struct sclr_privacy_cfg mask_cfg = {0};

	if (cfg->enable) {
		mask_cfg.cfg.raw = 0;
		mask_cfg.cfg.b.enable = 1;
		mask_cfg.cfg.b.mode = 0;
		mask_cfg.cfg.b.grid_size = cfg->blk_size;
		mask_cfg.cfg.b.fit_picture = 0;
		mask_cfg.cfg.b.force_alpha = 0;
		mask_cfg.cfg.b.mask_rgb332 = 0;
		mask_cfg.map_cfg.alpha_factor = 256;
		mask_cfg.map_cfg.no_mask_idx = 0;
		mask_cfg.map_cfg.base = cfg->phy_addr;
		mask_cfg.map_cfg.axi_burst = 7;
		mask_cfg.start.x = cfg->start_x;
		mask_cfg.end.x = cfg->end_x - 1;
		mask_cfg.start.y = cfg->start_y;
		mask_cfg.end.y = cfg->end_y - 1;
	} else {
		mask_cfg.cfg.raw = 0;
	}
	_hw_pri_set_cfg(core, &mask_cfg, 0, 0);
}

static void _hw_set_intr_mode(uintptr_t reg_base, bool cmdq)
{
	union sclr_intr intr_mask;

	intr_mask.raw = 0;
	if (cmdq) {
		intr_mask.b.cmdq = true;
	} else {
		intr_mask.b.img_in_frame_end = true;
		intr_mask.b.scl_frame_end = true;
	}

	sclr_set_intr_mask(reg_base, intr_mask);
}

/* ---- lifecycle ---- */
static void vpss_hw_ip_init(struct vpss_core *core)
{
	union sclr_intr intr_mask;
	union sclr_rt_cfg rt_cfg;
	uintptr_t reg_base = core->reg_base;

	sclr_img_reg_shadow_sel(reg_base, false);

	rt_cfg.b.sc_d_rt = 0;
	rt_cfg.b.sc_v_rt = 0;
	rt_cfg.b.sc_rot_rt = 0;
	rt_cfg.b.img_d_rt = 0;
	rt_cfg.b.img_v_rt = 0;
	rt_cfg.b.img_d_sel = 1;

	sclr_rt_set_cfg(reg_base, rt_cfg);
	_hw_set_intr_mode(reg_base, false);
	sclr_reg_shadow_sel(reg_base, false);
	sclr_invalid_coef(reg_base);
	sclr_update_coef(reg_base, SCL_COEF_BICUBIC);
	sclr_set_bypass(reg_base, false, false, false, false);
	sclr_reg_force_up(reg_base);

	sclr_top_reg_done(reg_base);
	sclr_top_pg_late_clr(reg_base);

	intr_mask.raw = 0xffffffff;
	sclr_intr_ctrl(reg_base, intr_mask);
}

static void vpss_hw_reset(struct vpss_core *core, bool is_sbm, bool toggle)
{
	uintptr_t reg_base = core->reg_base;

	sclr_img_reset(reg_base);

	if (is_sbm)
		sclr_odma_clear_sb(reg_base);

	if (toggle) {
		union vi_sys_reset mask = {.raw = 0};

		if (core->id == 0)
			mask.b.reg_rst_vpss0 = 1;
		else if (core->id == 1)
			mask.b.reg_rst_vpss1 = 1;
		else if (core->id == 2)
			mask.b.reg_rst_vpss2 = 1;

		vi_sys_toggle_reset(mask);
	}
}

static void vpss_hw_clear_sbm(struct vpss_core *core)
{
	sclr_odma_clear_sb(core->reg_base);
}

/* ---- register-direct cfg commit ---- */

/*
 * _hw_build_img_cfg - Derive the img-in hw cfg from chip-agnostic cfg (pure).
 * No register I/O. Shared by vpss_hw_img_update (commit) and tile re-derive.
 * Note: the slave-mode sclr_img_set_src_mem() reg write stays in the caller.
 */
static void _hw_build_img_cfg(struct vpss_core *core,
			      const struct vpss_img_in_cfg *cfg,
			      struct sclr_img_cfg *img_cfg)
{
	enum sclr_format fmt;
	bool is_master = core->is_master;

	fmt = user_fmt_to_hw(cfg->pixelformat);

	if (cfg->online_from_isp) {
		img_cfg->src = is_master ? SCL_INPUT_ISP : SCL_INPUT_SHARE;
		img_cfg->fmt = SCL_FMT_YUV422;
		img_cfg->csc = SCL_CSC_601_LIMIT_YUV2RGB;
	} else {
		img_cfg->src = is_master ? SCL_INPUT_MEM : SCL_INPUT_SHARE;
		img_cfg->fmt = fmt;
		if (cfg->pixelformat == PIXEL_FORMAT_YUV_PLANAR_444
		    || cfg->pixelformat == PIXEL_FORMAT_YUV_444)
			img_cfg->csc = SCL_CSC_601_LIMIT_YUV2RGB;
		else if (IS_YUV_FMT(img_cfg->fmt))
			img_cfg->csc = (img_cfg->fmt == SCL_FMT_Y_ONLY)
					? SCL_CSC_NONE : SCL_CSC_601_LIMIT_YUV2RGB;
		else
			img_cfg->csc = SCL_CSC_NONE;
	}

	img_cfg->burst = 7;
	img_cfg->outstanding = 7;
	img_cfg->fifo_y = 128;
	img_cfg->fifo_c = (img_cfg->fmt == SCL_FMT_YUV420
			   || img_cfg->fmt == SCL_FMT_YUV422) ? 64 : 128;

	img_cfg->mem.addr0 = cfg->addr[0];
	img_cfg->mem.addr1 = cfg->addr[1];
	img_cfg->mem.addr2 = cfg->addr[2];
	img_cfg->mem.pitch_y = cfg->bytesperline[0];
	img_cfg->mem.pitch_c = cfg->bytesperline[1];
	img_cfg->mem.start_x = cfg->crop.left;
	img_cfg->mem.start_y = cfg->crop.top;
	img_cfg->mem.width = cfg->crop.width;
	img_cfg->mem.height = cfg->crop.height;
	img_cfg->dup2fancy_enable = false;

	if (!is_master) {
		img_cfg->fmt = SCL_FMT_RGB_PLANAR;
		img_cfg->csc = SCL_CSC_NONE;
		img_cfg->mem.pitch_y = ALIGN(img_cfg->mem.width, VPSS_IMG_IN_PITCH_ALIGN);
		img_cfg->mem.pitch_c = ALIGN(img_cfg->mem.width, VPSS_IMG_IN_PITCH_ALIGN);
		img_cfg->mem.start_x = 0;
		img_cfg->mem.start_y = 0;
	}
}

static void vpss_hw_img_update(struct vpss_core *core)
{
	uintptr_t reg_base = core->reg_base;
	struct vpss_img_in_cfg *cfg = &core->cfg.grp_cfg;
	struct sclr_img_cfg img_cfg = {0};

	_hw_build_img_cfg(core, cfg, &img_cfg);

	//work-around, 1 to n bugs
	if (!core->is_master)
		sclr_img_set_src_mem(reg_base);

	sclr_img_checksum_en(reg_base, true);
	sclr_img_set_cfg(reg_base, &img_cfg);

	if (img_cfg.csc != SCL_CSC_NONE)
		sclr_img_set_csc(reg_base, (struct sclr_csc_matrix *)&cfg->csc_cfg);


	TRACE_VPSS(DBG_DEBUG, "update img(%d) online_from_isp=%d, fmt=%d, csc=%d\n",
		core->id, cfg->online_from_isp, img_cfg.fmt, img_cfg.csc);

	TRACE_VPSS(DBG_DEBUG,
		"input: w(%d) h(%d) x(%d) y(%d) pitch_y(%d) pitch_c(%d) addr(0x%llx-0x%llx-0x%llx).\n",
		img_cfg.mem.width, img_cfg.mem.height,
		img_cfg.mem.start_x, img_cfg.mem.start_y,
		img_cfg.mem.pitch_y, img_cfg.mem.pitch_c,
		img_cfg.mem.addr0, img_cfg.mem.addr1,
		img_cfg.mem.addr2);
}

/*
 * _hw_build_odma_mem - Derive the odma output mem window (pure, incl. flip).
 * Shared by vpss_hw_sc_update (commit) and tile re-derive.
 */
static void _hw_build_odma_mem(const struct vpss_sc_cfg *cfg, struct sclr_mem *mem)
{
	enum sclr_flip_mode flip = (enum sclr_flip_mode)cfg->flip;

	mem->addr0 = cfg->addr[0];
	mem->addr1 = cfg->addr[1];
	mem->addr2 = cfg->addr[2];
	mem->pitch_y = cfg->bytesperline[0];
	mem->pitch_c = cfg->bytesperline[1];
	mem->width = cfg->dst_rect.width;
	mem->height = cfg->dst_rect.height;

	if ((flip == SCL_FLIP_HFLIP) || (flip == SCL_FLIP_HVFLIP))
		mem->start_x = cfg->dst_size.width - cfg->dst_rect.width - cfg->dst_rect.left;
	else
		mem->start_x = cfg->dst_rect.left;
	if ((flip == SCL_FLIP_VFLIP) || (flip == SCL_FLIP_HVFLIP))
		mem->start_y = cfg->dst_size.height - cfg->dst_rect.height - cfg->dst_rect.top;
	else
		mem->start_y = cfg->dst_rect.top;
}

/*
 * _hw_build_scale_cfg - Derive the scaler cfg incl. scale factors (pure).
 * No register I/O. Used by tile re-derive (mir/tile_enable stay 0 here,
 * matching the commit path in vpss_hw_sc_update; the tile path sets
 * tile_enable explicitly afterwards in vpss_hw_tile_update).
 */
static void _hw_build_scale_cfg(struct vpss_core *core,
				const struct vpss_sc_cfg *cfg,
				struct sclr_scale_cfg *sc)
{
	union sclr_resize_cfg resize_cfg = {.raw = 0};

	sc->src.w = cfg->src_size.width;
	sc->src.h = cfg->src_size.height;
	sc->crop.x = cfg->crop.left;
	sc->crop.y = cfg->crop.top;
	sc->crop.w = cfg->crop.width;
	sc->crop.h = cfg->crop.height;
	sc->dst.w = cfg->dst_rect.width;
	sc->dst.h = cfg->dst_rect.height;
	sc->algorithm = (enum sclr_algorithm)cfg->sc_coef;
	sc->h_tile_enable = 0;
	sc->v_tile_enable = 0;
	/* HW scaler always runs in mirror mode (_hw_calc_fac programs
	 * h_mir/v_mir=1 unconditionally); the tile phase math in
	 * _hw_tile_cal_size_by_input/output must use the same convention,
	 * otherwise every tile's src window shifts by one pixel. */
	sc->mir_enable = 1;

	_hw_clamp_crop(sc);
	_hw_calc_fac(sc, &resize_cfg);

	(void)core;
}

static void vpss_hw_sc_update(struct vpss_core *core)
{
	uintptr_t reg_base = core->reg_base;
	struct vpss_sc_cfg *cfg = &core->cfg.chn_cfg;
	enum sclr_format fmt;
	struct sclr_core_cfg core_cfg = {0};
	struct sclr_odma_cfg odma_cfg = {0};
	struct sclr_cir_cfg cir_cfg;
	enum sclr_flip_mode flip;
	bool cir_bypass = true, gop_bypass = true;
	u8 i;

	TRACE_VPSS(DBG_DEBUG, "-- sc%d --\n", core->id);
	TRACE_VPSS(DBG_DEBUG, "update buf 0x%llx-0x%llx-0x%llx\n",
		cfg->addr[0], cfg->addr[1], cfg->addr[2]);
	TRACE_VPSS(DBG_DEBUG, "%10s(%4d * %4d)%10s(%4d)\n", "src size",
		cfg->src_size.width, cfg->src_size.height,
		"sc coef", cfg->sc_coef);
	TRACE_VPSS(DBG_DEBUG, "%10s(%4d %4d %4d %4d)\n", "crop rect",
		cfg->crop.left, cfg->crop.top,
		cfg->crop.width, cfg->crop.height);
	TRACE_VPSS(DBG_DEBUG, "%10s(%4d %4d %4d %4d)\n", "dst_rect",
		cfg->dst_rect.left, cfg->dst_rect.top,
		cfg->dst_rect.width, cfg->dst_rect.height);
	TRACE_VPSS(DBG_DEBUG, "%10s(%4d)%10s(%4d)\n", "pitch_y", cfg->bytesperline[0],
		"pitch_c", cfg->bytesperline[1]);

	/* core config */
	core_cfg.sc.src.w = cfg->src_size.width;
	core_cfg.sc.src.h = cfg->src_size.height;
	core_cfg.sc.crop.x = cfg->crop.left;
	core_cfg.sc.crop.y = cfg->crop.top;
	core_cfg.sc.crop.w = cfg->crop.width;
	core_cfg.sc.crop.h = cfg->crop.height;
	core_cfg.sc.dst.w = cfg->dst_rect.width;
	core_cfg.sc.dst.h = cfg->dst_rect.height;
	core_cfg.sc.algorithm = (enum sclr_algorithm)cfg->sc_coef;
	core_cfg.sc.h_tile_enable = 0;
	core_cfg.sc.v_tile_enable = 0;
	/* keep SW state consistent with HW: scaler always runs mirror mode */
	core_cfg.sc.mir_enable = 1;
	_hw_core_set_cfg(core, &core_cfg);
	sclr_core_checksum_en(reg_base, true);

	/* odma config */
	fmt = user_fmt_to_hw(cfg->pixelformat);
	flip = (enum sclr_flip_mode)cfg->flip;
	odma_cfg.burst = false;
	odma_cfg.fmt = fmt;
	odma_cfg.flip = flip;
	odma_cfg.frame_size.w = cfg->dst_size.width;
	odma_cfg.frame_size.h = cfg->dst_size.height;
	_hw_build_odma_mem(cfg, &odma_cfg.mem);

	odma_cfg.csc_cfg.datatype = user_fmt_to_datatype(cfg->pixelformat);
	odma_cfg.csc_cfg.work_on_border = true;
	if ((cfg->pixelformat == PIXEL_FORMAT_HSV_888)
	    || (cfg->pixelformat == PIXEL_FORMAT_HSV_888_PLANAR))
		odma_cfg.csc_cfg.mode = SCL_OUT_HSV;
	else if ((cfg->pixelformat == PIXEL_FORMAT_YUV_PLANAR_444)
		 || (cfg->pixelformat == PIXEL_FORMAT_YUV_444)) {
		odma_cfg.csc_cfg.mode = SCL_OUT_CSC;
		odma_cfg.csc_cfg.csc_type = SCL_CSC_601_LIMIT_RGB2YUV;
	} else if (IS_YUV_FMT(fmt)) {
		odma_cfg.csc_cfg.mode = SCL_OUT_CSC;
		odma_cfg.csc_cfg.csc_type = (fmt == SCL_FMT_Y_ONLY)
					     ? SCL_CSC_NONE : SCL_CSC_601_LIMIT_RGB2YUV;
	} else {
		odma_cfg.csc_cfg.mode = SCL_OUT_DISABLE;
		odma_cfg.csc_cfg.csc_type = SCL_CSC_NONE;
	}
	sclr_odma_set_cfg(reg_base, &odma_cfg);

	/* CSC ctrl logic (was previously inside sclr_odma_set_cfg) */
	_hw_ctrl_set_output(core, &odma_cfg.csc_cfg, odma_cfg.fmt);

	if (odma_cfg.csc_cfg.mode == SCL_OUT_CSC)
		sclr_set_csc(reg_base, (struct sclr_csc_matrix *)&cfg->csc_cfg);

	/* y ratio */
	if ((odma_cfg.csc_cfg.mode == SCL_OUT_CSC) && (cfg->y_ratio != YRATIO_SCALE))
		_hw_set_y_ratio(core, cfg->y_ratio, odma_cfg.csc_cfg.csc_type);

	TRACE_VPSS(DBG_DEBUG, "%10s(%4d)%10s(%4d)%10s(%4d)\n", "fmt",
		odma_cfg.fmt, "csc mode", odma_cfg.csc_cfg.mode,
		"csc_type", odma_cfg.csc_cfg.csc_type);

	/* cir (mute) */
	if (cfg->mute_cfg.enable) {
		cir_bypass = false;
		cir_cfg.mode = SCL_CIR_SHAPE;
		cir_cfg.rect.x = 0;
		cir_cfg.rect.y = 0;
		cir_cfg.rect.w = cfg->dst_size.width;
		cir_cfg.rect.h = cfg->dst_size.height;
		cir_cfg.center.x = cfg->dst_size.width >> 1;
		cir_cfg.center.y = cfg->dst_size.height >> 1;
		cir_cfg.radius = MAX(cir_cfg.rect.w, cir_cfg.rect.h);
		cir_cfg.color_r = cfg->mute_cfg.color[0];
		cir_cfg.color_g = cfg->mute_cfg.color[1];
		cir_cfg.color_b = cfg->mute_cfg.color[2];
	} else {
		cir_cfg.mode = SCL_CIR_DISABLE;
	}
	sclr_cir_set_cfg(reg_base, &cir_cfg);

	/* border */
	_hw_set_border(core, &cfg->border_cfg, &odma_cfg);

	/* border_vpp: SBM output can't draw rects via the post-frame cmdq
	 * (the sb buffer is consumed by the vcodec, not by a linear frame the
	 * cmdq core could paint into), so draw them in-line with the HW
	 * border_vpp engine instead. Non-SBM channels keep the cmdq path; in
	 * tile mode the per-tile coordinates are (re)programmed by
	 * vpss_hw_tile_update. */
	if (cfg->sb_cfg.sb_mode)
		_hw_set_border_vpp_sel(core, 0, cfg->dst_size.width,
				       0, cfg->dst_size.height);

	/* convertto */
	_hw_set_convertto(core, &cfg->convert_to_cfg, &odma_cfg);

	/* quant */
	_hw_set_quant(core, &cfg->quant_cfg, &odma_cfg);

	/* sb */
	_hw_set_sb(core, &cfg->sb_cfg);

	/* gop */
	for (i = 0; i < VPSS_GOP_NUM; i++)
		if (_hw_set_gop_cfg(core, i, &cfg->gop_cfg[i], core_cfg.sc.dst) == 0)
			gop_bypass = false;

	/* coverex / mosaic */
	_hw_set_coverex(core, cfg->cover_cfg);
	_hw_set_mosaic(core, &cfg->mosaic_cfg);
	sclr_set_bypass(reg_base, false, gop_bypass, cir_bypass, false);
}

static void vpss_hw_top_update(struct vpss_core *core, bool is_share, bool sc_enable)
{
	_hw_set_intr_mode(core->reg_base, false);
	sclr_top_set_src_share(core->reg_base, is_share);
	sclr_top_set_cfg(core->reg_base, sc_enable);
}


/* ---- chain start primitives ---- */

static void vpss_hw_arm(struct vpss_core *core)
{
	sclr_img_slave_ready(core->reg_base);
	sclr_img_reset(core->reg_base);
}

static void vpss_hw_trigger(struct vpss_core *core)
{
	sclr_img_start(core->reg_base);
	TRACE_VPSS(DBG_NOTICE, "---img(%d) start---\n", core->id);
}


/* ---- cmdq mode ---- */

/* NOTE: cmdq register addr assumes cmdq instance == core->id (single-core cmdq). */

/*
 * The cmdq mappers below are pure serializers: all value derivation is
 * shared with the register-direct path (_hw_build_img_cfg /
 * _hw_build_odma_mem / _hw_calc_fac), so cmdq and direct can no longer
 * diverge on fmt/csc/scale/flip handling.
 */

static enum sclr_csc get_sc_csc(u32 pixelformat)
{
	enum sclr_format fmt = user_fmt_to_hw(pixelformat);

	if (pixelformat == PIXEL_FORMAT_YUV_PLANAR_444
	    || pixelformat == PIXEL_FORMAT_YUV_444)
		return SCL_CSC_601_LIMIT_RGB2YUV;
	else if (IS_YUV_FMT(fmt))
		return (fmt == SCL_FMT_Y_ONLY) ? SCL_CSC_NONE : SCL_CSC_601_LIMIT_RGB2YUV;
	else
		return SCL_CSC_NONE;
}

static int _map_img_to_cmdq(struct vpss_core *core, const struct vpss_img_in_cfg *cfg,
			    union cmdq_set *cmd_start, u16 cmd_idx)
{
	struct sclr_img_cfg img_cfg = {0};
	struct sclr_csc_matrix *mtrx;
	uintptr_t reg_base = core->reg_phys_base;
	bool csc_en;
	bool is_master_bak = core->is_master;

	/* derivation shared with the direct path: fmt/csc/src, mem window
	 * from the input crop, burst/outstanding/fifo per format */
	 core->is_master = true;
	_hw_build_img_cfg(core, cfg, &img_cfg);
	core->is_master = is_master_bak;

	mtrx = sclr_get_csc_mtrx(img_cfg.csc);
	csc_en = (img_cfg.csc == SCL_CSC_NONE) ? false : true;

	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_IMG_CFG,
			(csc_en << 12) | (img_cfg.burst << 8) | (img_cfg.fmt << 4) |
			 img_cfg.src);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_OFFSET,
			 (img_cfg.mem.start_y << 16) | img_cfg.mem.start_x);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_IMG_SIZE,
			 ((img_cfg.mem.height - 1) << 16) |
			 (img_cfg.mem.width - 1));
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_PITCH_Y, img_cfg.mem.pitch_y);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_PITCH_C, img_cfg.mem.pitch_c);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_ADDR0_L, img_cfg.mem.addr0);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_ADDR0_H,
			 img_cfg.mem.addr0 >> 32);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_ADDR1_L, img_cfg.mem.addr1);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_ADDR1_H,
			 img_cfg.mem.addr1 >> 32);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_ADDR2_L, img_cfg.mem.addr2);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			 reg_base + REG_SCL_IMG_ADDR2_H,
			 img_cfg.mem.addr2 >> 32);

	if (csc_en) {
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_COEF0,
				 (mtrx->coef[0][1] << 16) | mtrx->coef[0][0]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_COEF1, mtrx->coef[0][2]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_COEF2,
				 (mtrx->coef[1][1] << 16) | mtrx->coef[1][0]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_COEF3, mtrx->coef[1][2]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_COEF4,
				 (mtrx->coef[2][1] << 16) | mtrx->coef[2][0]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_COEF5, mtrx->coef[2][2]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_SUB,
				 (mtrx->sub[2] << 16) | (mtrx->sub[1] << 8)
				  | mtrx->sub[0]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_IMG_CSC_ADD,
				 (mtrx->add[2] << 16) | (mtrx->add[1] << 8)
				  | mtrx->add[0]);
	}

	/* fifo threshold fields only (mask 0xff00ff in the direct path);
	 * keep the upper bits of the original hardcoded value */
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_IMG_FIFO_THR,
			(0x10201020 & ~0xff00ff) | (img_cfg.fifo_c << 16) | img_cfg.fifo_y);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_IMG_OUTSTANDING, img_cfg.outstanding);
	/* match the direct path: dup2fancy disabled
	 * (sclr_img_dup2fancy_bypass(reg_base, false) writes BIT(0)) */
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_IMG_DUP2FANCY, BIT(0));

	return cmd_idx;
}

static int _map_sc_to_cmdq(struct vpss_core *core, const struct vpss_sc_cfg *chn,
			   union cmdq_set *cmd_start, u16 cmd_idx)
{
	struct sclr_mem mem;
	struct sclr_scale_cfg scale = {0};
	union sclr_resize_cfg resize_cfg = {.raw = 0};
	enum sclr_format fmt = user_fmt_to_hw(chn->pixelformat);
	enum sclr_csc csc = get_sc_csc(chn->pixelformat);
	enum sclr_flip_mode flip = (enum sclr_flip_mode)chn->flip;
	uintptr_t reg_base = core->reg_phys_base;
	u32 tmp, datatype_bits = 0, yuv_avg_bits = 0;

	scale.src.w     = chn->src_size.width;
	scale.src.h     = chn->src_size.height;
	scale.crop.w    = chn->crop.width;
	scale.crop.h    = chn->crop.height;
	scale.dst.w     = chn->dst_rect.width;
	scale.dst.h     = chn->dst_rect.height;
	scale.algorithm = (enum sclr_algorithm)chn->sc_coef;

	/* sc_bypass=0, gop/cir bypassed (gop/mute unsupported on cmdq),
	 * odma_bypass=0. Keep BIT(31) (force_clk_enable, set by
	 * sclr_top_reg_done): the cmdq packet does full register writes,
	 * dropping it would clear the bit the direct path leaves set. */
	tmp = BIT(31) | 0x04 | 0x20;

	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_CFG, tmp);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_SRC_SIZE,
			 ((scale.src.h - 1) << 16) | (scale.src.w - 1));
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_CROP_OFFSET,
			 0);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_CROP_SIZE,
			 ((scale.crop.h - 1) << 16) | (scale.crop.w - 1));
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_OUT_SIZE,
			 ((scale.dst.h - 1) << 16) | (scale.dst.w - 1));

	/* scale cfg: reuse the direct path's math (_hw_calc_fac) so the fixed
	 * point format (18.13 bicubic / 8.23 others), resize_cfg (mirror /
	 * cb_mode / opencv / lut-round) and the initial phase all match what
	 * _hw_set_scale programs per job. Without these the cmdq job inherits
	 * whatever the last direct job left in SC_CFG / SC_*_INI_PH. */
	if (_hw_calc_fac(&scale, &resize_cfg)) {
		cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_SC_CFG,
				 resize_cfg.raw);
		cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_SC_H_CFG,
				 scale.fac.h_fac);
		cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_SC_V_CFG,
				 scale.fac.v_fac);
		cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_SC_H_INI_PH,
				 scale.fac.h_pos);
		cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_SC_V_INI_PH,
				 scale.fac.v_pos);
	}

	/* odma mem window: derivation shared with the direct path
	 * (_hw_build_odma_mem recomputes the origin for flip) */
	_hw_build_odma_mem(chn, &mem);

	/* border: cover the whole frame (mirrors _hw_set_border) */
	if (chn->border_cfg.enable) {
		mem.start_x = 0;
		mem.start_y = 0;
		mem.width = chn->dst_size.width;
		mem.height = chn->dst_size.height;
	}

	/* datatype bits (mirrors sclr_odma_write_datatype) */
	switch (user_fmt_to_datatype(chn->pixelformat)) {
	case SCL_DATATYPE_BF16:
		datatype_bits = BIT(23);
		break;
	case SCL_DATATYPE_FP16:
		datatype_bits = BIT(24);
		break;
	case SCL_DATATYPE_FP32:
		datatype_bits = BIT(25);
		break;
	case SCL_DATATYPE_INT8:
		datatype_bits = BIT(26);
		break;
	case SCL_DATATYPE_U8:
		datatype_bits = BIT(27);
		break;
	default:
		break;
	}
	yuv_avg_bits = BIT(20) | BIT(21);

	// sc odma
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_CFG,
			 (flip << 16) | (fmt << 8) |
			 yuv_avg_bits | datatype_bits | BIT(1));
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_OFFSET_X,
			 mem.start_x);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_OFFSET_Y,
			 mem.start_y);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_WIDTH,
			 mem.width - 1);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_HEIGHT,
			 mem.height - 1);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_PITCH_Y,
			 mem.pitch_y);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_PITCH_C,
			 mem.pitch_c);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_ADDR0_L,
			 mem.addr0);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_ADDR0_H,
			 mem.addr0 >> 32);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_ADDR1_L,
			 mem.addr1);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_ADDR1_H,
			 mem.addr1 >> 32);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_ADDR2_L,
			 mem.addr2);
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_base + REG_SCL_ODMA_ADDR2_H,
			 mem.addr2 >> 32);

	// sc csc
	if (csc == SCL_CSC_NONE) {
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_EN, 0);
	} else {
		struct sclr_csc_matrix *mtrx = sclr_get_csc_mtrx(csc);

		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_EN, 1);

		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_COEF0,
				 (mtrx->coef[0][1] << 16) | mtrx->coef[0][0]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_COEF1,
				 (mtrx->coef[1][0] << 16) | mtrx->coef[0][2]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_COEF2,
				 (mtrx->coef[1][2] << 16) | mtrx->coef[1][1]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_COEF3,
				 (mtrx->coef[2][1] << 16) | mtrx->coef[2][0]);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_COEF4, mtrx->coef[2][2]);

		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_OFFSET,
				 (mtrx->add[2] << 16) | (mtrx->add[1] << 8) |
				 mtrx->add[0]);
		/* mirror sclr_set_csc: clear FRAC so a previous direct quant
		 * job's fractions can't leak into this frame */
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_FRAC0, 0);
		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				 reg_base + REG_SCL_CSC_FRAC1, 0);
	}

	return cmd_idx;
}

static int _map_border_to_cmdq(struct vpss_core *core, const struct vpss_sc_cfg *chn,
			       union cmdq_set *cmd_start, u16 cmd_idx)
{
	struct sclr_border_cfg border = {0};
	struct sclr_border_vpp_cfg vpp;
	uintptr_t reg_base = core->reg_phys_base;
	u8 i;

	border.cfg.b.enable = chn->border_cfg.enable;
	border.cfg.b.bd_color_r = chn->border_cfg.bg_color[0];
	border.cfg.b.bd_color_g = chn->border_cfg.bg_color[1];
	border.cfg.b.bd_color_b = chn->border_cfg.bg_color[2];

	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_BORDER_CFG, border.cfg.raw);
	if (chn->border_cfg.enable) {
		u16 start_x = chn->border_cfg.offset_x;
		u16 start_y = chn->border_cfg.offset_y;

		/* clamp the border origin inside the odma window, like
		 * _hw_set_border does (odma covers the full frame here) */
		if ((chn->dst_rect.width + start_x) > chn->dst_size.width)
			start_x = chn->dst_size.width - chn->dst_rect.width;
		if ((chn->dst_rect.height + start_y) > chn->dst_size.height)
			start_y = chn->dst_size.height - chn->dst_rect.height;

		cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_BORDER_OFFSET,
			(start_y << 16) | start_x);
	}

	//vpp border
	for (i = 0; i < SCL_MAX_BORDER_VPP; i++) {
		const struct sc_border_vpp_param *bp = &chn->border_vpp_cfg[i];

		osal_memset(&vpp, 0, sizeof(vpp));
		vpp.cfg.b.enable = bp->enable;
		vpp.cfg.b.bd_color_r = bp->bg_color[0];
		vpp.cfg.b.bd_color_g = bp->bg_color[1];
		vpp.cfg.b.bd_color_b = bp->bg_color[2];

		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_BORDER_VPP_CFG(i), vpp.cfg.raw);

		if (bp->enable) {
			cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_BORDER_VPP_INX(i),
				(bp->inside.end_x << 16) | bp->inside.start_x);
			cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_BORDER_VPP_INY(i),
				(bp->inside.end_y << 16) | bp->inside.start_y);
			cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_BORDER_VPP_OUTX(i),
				(bp->outside.end_x << 16) | bp->outside.start_x);
			cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_BORDER_VPP_OUTY(i),
				(bp->outside.end_y << 16) | bp->outside.start_y);
		}
	}
	return cmd_idx;
}

static int _map_cover_to_cmdq(struct vpss_core *core, const struct vpss_sc_cfg *chn,
			      union cmdq_set *cmd_start, u16 cmd_idx)
{
	struct sclr_cover_cfg cover;
	uintptr_t reg_base = core->reg_phys_base;
	u8 i;

	for (i = 0; i < SCL_MAX_COVER; i++) {
		const struct sc_cover_param *cp = &chn->cover_cfg[i];

		osal_memset(&cover, 0, sizeof(cover));
		if (cp->enable) {
			cover.start.b.enable = 1;
			cover.start.b.x = cp->rect.left;
			cover.start.b.y = cp->rect.top;
			/* split 0xRRGGBB the same way as _hw_set_coverex */
			cover.color.b.cover_color_r = (cp->color >> 16) & 0xff;
			cover.color.b.cover_color_g = (cp->color >> 8) & 0xff;
			cover.color.b.cover_color_b = cp->color & 0xff;
		}

		cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_COVER_CFG(i), cover.start.raw);

		if (cp->enable) {
			cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_COVER_SIZE(i),
				(cp->rect.height << 16) | cp->rect.width);
			cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_base + REG_SCL_COVER_COLOR(i),
				cover.color.raw);
		}
	}
	return cmd_idx;
}

static int _map_mosaic_to_cmdq(struct vpss_core *core, const struct vpss_sc_cfg *chn,
			       union cmdq_set *cmd_start, u16 cmd_idx)
{
	uintptr_t reg_base = core->reg_phys_base;

	/* Not support mosaic */
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_PRI_CFG, 0);

	return cmd_idx;
}

static int _map_sb_to_cmdq(struct vpss_core *core,
			   union cmdq_set *cmd_start, u16 cmd_idx)
{
	uintptr_t reg_base = core->reg_phys_base;

	/* cmdq jobs don't use SBM; force it off so a previous direct job's
	 * sb config can't leak into the cmdq frame */
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_ODMA_SB_CTRL, 0);
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_base + REG_SCL_TOP_SB_CBAR, 0);

	return cmd_idx;
}

static int _map_top_to_cmdq(struct vpss_core *core,
			    union cmdq_set *cmd_start, u16 cmd_idx)
{
	uintptr_t reg_phys = core->reg_phys_base;
	union sclr_top_cfg_01 cfg_01;

	cmdq_set_package(&cmd_start[cmd_idx++].reg,
			reg_phys + REG_SCL_TOP_CMDQ_STOP, 0x100ff);

	cfg_01.raw = 0;
	cfg_01.b.sc_enable = 1;
	cfg_01.b.qos_en = BIT(2) | BIT(4);

	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_phys + REG_SCL_TOP_CFG1,
				cfg_01.raw);

	//no share
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_phys + REG_SCL_TOP_SRC_SHARE, 0x0);
	//force_up
	cmdq_set_package(&cmd_start[cmd_idx++].reg, reg_phys + REG_SCL_TOP_SHD, 0x1);

	return cmd_idx;
}

static int vpss_hw_cmdq_add_task(struct vpss_core *core,
			      const struct vpss_core_cfg *cfg)
{
	u32 cmd_idx = core->cmd_cnt;
	union cmdq_set *cmd_start;
	u32 flag_num = 1; //0: sc_str_flag, 1:sc_stp_flag
	u32 buflen;
	uintptr_t reg_phys = core->reg_phys_base;
	u64 cmdq_phy_addr = core->cmdq_buf.cmdq_phy_addr;
	void *cmdq_vir_addr = core->cmdq_buf.cmdq_vir_addr;
	u32 cmdq_buf_size = core->cmdq_buf.cmdq_buf_size;

	if (cmd_idx == 0) {
		osal_ion_cache_invalidate(cmdq_phy_addr, cmdq_vir_addr, cmdq_buf_size);
		osal_memset(cmdq_vir_addr, 0, cmdq_buf_size);
		//vpss_hw_reset(core, false, true);
		//vpss_hw_ip_init(core);
	}

	//sc_coef carries forward from the previous time
	cmd_start = (union cmdq_set *)cmdq_vir_addr;
	cmd_idx = _map_img_to_cmdq(core, &cfg->grp_cfg, cmd_start, cmd_idx);
	cmd_idx = _map_sc_to_cmdq(core, &cfg->chn_cfg, cmd_start, cmd_idx);
	cmd_idx = _map_border_to_cmdq(core, &cfg->chn_cfg, cmd_start, cmd_idx);
	cmd_idx = _map_cover_to_cmdq(core, &cfg->chn_cfg, cmd_start, cmd_idx);
	cmd_idx = _map_mosaic_to_cmdq(core, &cfg->chn_cfg, cmd_start, cmd_idx);
	cmd_idx = _map_sb_to_cmdq(core, cmd_start, cmd_idx);
	cmd_idx = _map_top_to_cmdq(core, cmd_start, cmd_idx);

	// start sclr; keep the trig src consistent with the input
	// (mirrors sclr_img_set_trig: online/ISP trig, offline/SW trig)
	cmdq_set_package(&cmd_start[cmd_idx++].reg,
				reg_phys + REG_SCL_TOP_IMG_CTRL,
				BIT(1) | (cfg->grp_cfg.online_from_isp ? BIT(13) : 0));

	// wait end-inter(1)
	cmdq_set_wait(&cmd_start[cmd_idx++], /*is_timer*/false, flag_num, 0);

	buflen = sizeof(union cmdq_set) * cmd_idx;
	if (buflen > cmdq_buf_size) {
		TRACE_VPSS(DBG_ERR, "vpss(%d) cmdq buf size is too small, buflen(%d) > cmdq_buf_size(%d).\n",
			core->id, buflen, cmdq_buf_size);
		return -1;
	}
	core->cmd_cnt = cmd_idx;

	return 0;
}

static void vpss_hw_cmdq_kick(struct vpss_core *core)
{
	union cmdq_set *cmd_start;
	uintptr_t reg_base = core->reg_base;
	u64 cmdq_phy_addr = core->cmdq_buf.cmdq_phy_addr;
	void *cmdq_vir_addr = core->cmdq_buf.cmdq_vir_addr;
	u32 cmdq_buf_size = core->cmdq_buf.cmdq_buf_size;
	u32 cmd_idx = core->cmd_cnt;
	u32 buflen;

	if (cmd_idx == 0) {
        TRACE_VPSS(DBG_ERR, "vpss(%d) cmdq kick skipped: empty cmdq buf.\n", core->id);
        return;
    }

	cmd_start = (union cmdq_set *)cmdq_vir_addr;
	// clear intr
	cmdq_set_package(&cmd_start[cmd_idx++].reg, core->reg_phys_base + REG_SCL_TOP_INTR_STATUS,
			 0x1000ffff);

	cmd_start[cmd_idx-1].reg.intr_end = 1;
	cmd_start[cmd_idx-1].reg.intr_last = 1;

	buflen = sizeof(union cmdq_set) * cmd_idx;
	if (buflen > cmdq_buf_size) {
		TRACE_VPSS(DBG_ERR, "vpss(%d) cmdq buf size is too small, buflen(%d) > cmdq_buf_size(%d).\n",
			core->id, buflen, cmdq_buf_size);
	}
	core->cmd_cnt = cmd_idx;
	osal_ion_cache_flush(cmdq_phy_addr, cmdq_vir_addr, buflen);

	_hw_set_intr_mode(core->reg_base, true);
	sclr_cmdq_clr_flag(reg_base);
	cmdq_intr_ctrl(reg_base + REG_SCL_CMDQ_BASE, 0x02);
	cmdq_engine(reg_base + REG_SCL_CMDQ_BASE, (uintptr_t)cmdq_phy_addr,
			(core->reg_phys_base + REG_SCL_TOP_BASE) >> 22, true, false, core->cmd_cnt);

	TRACE_VPSS(DBG_INFO, "vpss(%d) cmdq kick, cmd_cnt(%d).\n", core->id, cmd_idx);
}

static void vpss_hw_cmdq_clear(struct vpss_core *core)
{
	sclr_cmdq_clr_intr(core->reg_base);
	cmdq_intr_ctrl(core->reg_base + REG_SCL_CMDQ_BASE, 0x0);
	core->cmd_cnt = 0;
}


/* ---- tile helpers (ported from old vpss_ip_ctrl.c + scaler.c) ---- */

/**
 * _hw_tile_cal_size_by_input - Compute per-tile phase/offset arrays by input size.
 * Ported from sclr_tile_cal_size_by_input (old scaler.c:2613).
 * Pure math — no register I/O.
 */
static void _hw_tile_cal_size_by_input(struct sclr_scale_cfg *sc_cfg,
					 bool is_h_tile, u8 tile_num, u16 *in_value)
{
	u8 i, n = 0;
	u16 odma_offset = 0;
	u16 tile_src_value, tile_out_value, src_len, src_index = 0;
	u32 sc_fac;
	u64 first_phase = 0, last_phase = 0;
	u16 first_pixel, last_pixel;
	u16 crop_pos, crop_value;
	u8 fix = IS_4TAP(sc_cfg->algorithm) ? 13 : 23;
	u64 phase_mask;
	struct sclr_tile_node *nodes;

	if ((tile_num > (is_h_tile ? VPSS_H_TILE_MAX_NUM : VPSS_V_TILE_MAX_NUM)) ||
	    (tile_num < 2)) {
		TRACE_VPSS(DBG_ERR, "tile_num:%d error.\n", tile_num);
		return;
	}

	if (is_h_tile) {
		sc_fac = sc_cfg->fac.h_fac;
		sc_cfg->h_tile.tile_num = tile_num;
		nodes = sc_cfg->h_tile.tiles;
		crop_pos = sc_cfg->crop.x;
		crop_value = sc_cfg->crop.w;
	} else {
		sc_fac = sc_cfg->fac.v_fac;
		sc_cfg->v_tile.tile_num = tile_num;
		nodes = sc_cfg->v_tile.tiles;
		crop_pos = sc_cfg->crop.y;
		crop_value = sc_cfg->crop.h;
	}

	phase_mask = (1ULL << fix) - 1;

	for (i = 0; i < tile_num; i++) {
		tile_src_value = in_value[i];
		if ((crop_pos >= (src_index + tile_src_value - 1)) ||
		    ((crop_pos + crop_value) <= src_index)) {
			nodes[i].src_value = 0;
			nodes[i].src_offset = 0;
			nodes[i].out_value = 0;
			nodes[i].out_offset = 0;
			nodes[i].ini_phase = 0;
			TRACE_VPSS(DBG_DEBUG, "---%s tile-%d skip---\n",
				   is_h_tile ? "h" : "v", i);
			/* src_index is the position of this tile's source window in
			 * the input frame, not of the valid tiles: it must advance
			 * even when the tile is skipped. Otherwise every tile after
			 * a skipped one compares the crop rect against a stale
			 * window starting at 0 and also skips -- e.g. h-tile 2 with
			 * crop(1529 575 116 22) entirely inside tile1's window
			 * [960,1919]: tile0 skips, tile1 then tests 1529 >= 959 and
			 * wrongly skips too, so no tile produces output and the job
			 * triggers the HW with the stale full-frame commit config
			 * (which exceeds the core width limit) -> HW hang.
			 * n and odma_offset must NOT advance here: skipped tiles
			 * own no output, and n==0 marks the first valid tile for
			 * the phase continuity below. */
			src_index += tile_src_value;
			continue;
		}
		if (crop_pos < src_index) {
			if ((crop_pos + crop_value) > (src_index + tile_src_value))
				src_len = tile_src_value;
			else
				src_len = crop_pos + crop_value - src_index;
		} else {
			if ((crop_pos + crop_value) > (src_index + tile_src_value))
				src_len = src_index + tile_src_value - crop_pos;
			else
				src_len = crop_value;
		}
		src_len = MAX(src_len, MAX((2 * sc_fac) >> fix, 2));
		tile_out_value = (((u64)src_len << fix) / sc_fac) & ~0x01;
		/* The per-tile even truncation above loses the odd remainder of
		 * every tile (e.g. dst 642 split in 2 -> 320+320 = 640, two
		 * columns short). The last tile owns the frame end: give it the
		 * remaining even output instead. dst.w/h are always even for
		 * tile jobs (YUV formats are even-clamped in
		 * _vpss_chn_hw_cfg_update; VPSS_H_TILE_MAX_NUM is 2, so an odd
		 * remainder can only come from an odd dst width/height). The
		 * image is still cropped if its own scaled remainder makes the
		 * tiles overshoot the frame. */
		if (i == tile_num - 1) {
			u32 tile_out = is_h_tile ? sc_cfg->dst.w : sc_cfg->dst.h;

			if (tile_out > odma_offset)
				tile_out_value = tile_out - odma_offset;
		}
		nodes[i].out_value = tile_out_value;

		first_phase = last_phase + (n == 0 ? 0 : sc_fac);
		first_pixel = (first_phase >> fix) + ((sc_cfg->mir_enable) ? 0 : 1);
		nodes[i].src_offset = first_pixel - ((first_phase & phase_mask) ? 1 : 0);
		nodes[i].ini_phase = first_phase & phase_mask;

		last_phase += (u64)(n == 0 ? tile_out_value - 1 : tile_out_value) * sc_fac;
		last_pixel = (last_phase >> fix) + ((sc_cfg->mir_enable) ? 0 : 1);
		nodes[i].src_value = last_pixel - first_pixel + 1
				      + ((last_phase & phase_mask) ? 1 : 0);
		nodes[i].out_offset = odma_offset;

		odma_offset += tile_out_value;
		src_index += tile_src_value;
		n++;

		TRACE_VPSS(DBG_DEBUG, "---%s tile-%d---\n", is_h_tile ? "h" : "v", i);
		TRACE_VPSS(DBG_DEBUG, "ini_phase:%d\n", nodes[i].ini_phase);
		TRACE_VPSS(DBG_DEBUG, "src_offset:%d src_value:%d\n",
			   nodes[i].src_offset, nodes[i].src_value);
		TRACE_VPSS(DBG_DEBUG, "out_offset:%d out_value:%d\n",
			   nodes[i].out_offset, nodes[i].out_value);
	}
}

/**
 * _hw_tile_cal_size_by_output - Compute per-tile phase/offset arrays by output size.
 * Ported from sclr_tile_cal_size_by_output (old scaler.c:2698).
 * Pure math — no register I/O.
 */
static void _hw_tile_cal_size_by_output(struct sclr_scale_cfg *sc_cfg,
					  bool is_h_tile, u8 tile_num, u16 *out_value)
{
	u8 i;
	u16 odma_offset = 0;
	u16 tile_out_value;
	u32 sc_fac;
	u64 first_phase = 0, last_phase = 0;
	u16 first_pixel, last_pixel;
	u8 fix = IS_4TAP(sc_cfg->algorithm) ? 13 : 23;
	u64 phase_mask;
	struct sclr_tile_node *nodes;

	if ((tile_num > (is_h_tile ? VPSS_H_TILE_MAX_NUM : VPSS_V_TILE_MAX_NUM)) ||
	    (tile_num < 2)) {
		TRACE_VPSS(DBG_ERR, "tile_num:%d error.\n", tile_num);
		return;
	}

	if (is_h_tile) {
		sc_fac = sc_cfg->fac.h_fac;
		sc_cfg->h_tile.tile_num = tile_num;
		nodes = sc_cfg->h_tile.tiles;
	} else {
		sc_fac = sc_cfg->fac.v_fac;
		sc_cfg->v_tile.tile_num = tile_num;
		nodes = sc_cfg->v_tile.tiles;
	}

	phase_mask = (1ULL << fix) - 1;

	for (i = 0; i < tile_num; i++) {
		tile_out_value = out_value[i];
		nodes[i].out_value = tile_out_value;

		first_phase = last_phase + (i == 0 ? 0 : sc_fac);
		first_pixel = (first_phase >> fix) + ((sc_cfg->mir_enable) ? 0 : 1);
		nodes[i].src_offset = first_pixel - ((first_phase & phase_mask) ? 1 : 0);
		nodes[i].ini_phase = first_phase & phase_mask;

		last_phase += (u64)(i == 0 ? tile_out_value - 1 : tile_out_value) * sc_fac;
		last_pixel = (last_phase >> fix) + ((sc_cfg->mir_enable) ? 0 : 1);
		nodes[i].src_value = last_pixel - first_pixel + 1
				      + ((last_phase & phase_mask) ? 1 : 0);
		nodes[i].out_offset = odma_offset;

		odma_offset += tile_out_value;

		TRACE_VPSS(DBG_DEBUG, "---%s tile-%d---\n", is_h_tile ? "h" : "v", i);
		TRACE_VPSS(DBG_DEBUG, "ini_phase:%d\n", nodes[i].ini_phase);
		TRACE_VPSS(DBG_DEBUG, "src_offset:%d src_value:%d\n",
			   nodes[i].src_offset, nodes[i].src_value);
		TRACE_VPSS(DBG_DEBUG, "out_offset:%d out_value:%d\n",
			   nodes[i].out_offset, nodes[i].out_value);
	}
}

/**
 * _hw_tile_cal_size - Orchestrate tile size computation (by_input or by_output).
 * Ported from vpss_tile_cal_szie (old vpss_ip_ctrl.c:489).
 */
static void _hw_tile_cal_size(struct sclr_scale_cfg *sc_cfg,
			       u8 h_tile_num, u8 v_tile_num,
			       struct vpss_tile_cfg *cfg)
{
	int i;
	u16 h_tile_list[VPSS_H_TILE_MAX_NUM];
	u16 v_tile_list[VPSS_V_TILE_MAX_NUM];

	if (h_tile_num > 1) {
		if (cfg->is_sbm) {
			for (i = 0; i < h_tile_num; i++)
				h_tile_list[i] = cfg->h_tile_node[i].out.end
						  - cfg->h_tile_node[i].out.start + 1;
			_hw_tile_cal_size_by_output(sc_cfg, true, h_tile_num, h_tile_list);
		} else {
			for (i = 0; i < h_tile_num; i++)
				h_tile_list[i] = cfg->h_tile_node[i].dst.end
						  - cfg->h_tile_node[i].dst.start + 1;
			_hw_tile_cal_size_by_input(sc_cfg, true, h_tile_num, h_tile_list);
		}
	}

	if (v_tile_num > 1) {
		if (cfg->is_sbm) {
			for (i = 0; i < v_tile_num; i++)
				v_tile_list[i] = cfg->v_tile_node[i].out.end
						  - cfg->v_tile_node[i].out.start + 1;
			_hw_tile_cal_size_by_output(sc_cfg, false, v_tile_num, v_tile_list);
		} else {
			for (i = 0; i < v_tile_num; i++)
				v_tile_list[i] = cfg->v_tile_node[i].dst.end
						  - cfg->v_tile_node[i].dst.start + 1;
			_hw_tile_cal_size_by_input(sc_cfg, false, v_tile_num, v_tile_list);
		}
	}
}

/**
 * _hw_tile_cal_size_save - Cache cal_size results into the job's tile_ctx.
 *
 * The per-tile geometry is a pure function of the job's crop/scale/tile
 * split — identical for every tile of the job. It is computed on the first
 * tile and cached here so the remaining tiles can reload it (the sc_cfg
 * itself is rebuilt from scratch on every vpss_hw_tile_update call).
 */
static void _hw_tile_cal_size_save(struct vpss_tile_cfg *cfg,
				   const struct sclr_scale_cfg *sc_cfg)
{
	u8 i;

	for (i = 0; i < sc_cfg->h_tile.tile_num; i++) {
		cfg->h_tile_calc[i].src_offset = sc_cfg->h_tile.tiles[i].src_offset;
		cfg->h_tile_calc[i].src_value  = sc_cfg->h_tile.tiles[i].src_value;
		cfg->h_tile_calc[i].out_offset = sc_cfg->h_tile.tiles[i].out_offset;
		cfg->h_tile_calc[i].out_value  = sc_cfg->h_tile.tiles[i].out_value;
		cfg->h_tile_calc[i].ini_phase  = sc_cfg->h_tile.tiles[i].ini_phase;
	}
	for (i = 0; i < sc_cfg->v_tile.tile_num; i++) {
		cfg->v_tile_calc[i].src_offset = sc_cfg->v_tile.tiles[i].src_offset;
		cfg->v_tile_calc[i].src_value  = sc_cfg->v_tile.tiles[i].src_value;
		cfg->v_tile_calc[i].out_offset = sc_cfg->v_tile.tiles[i].out_offset;
		cfg->v_tile_calc[i].out_value  = sc_cfg->v_tile.tiles[i].out_value;
		cfg->v_tile_calc[i].ini_phase  = sc_cfg->v_tile.tiles[i].ini_phase;
	}
}

/**
 * _hw_tile_cal_size_restore - Reload cached cal_size results into sc_cfg.
 */
static void _hw_tile_cal_size_restore(const struct vpss_tile_cfg *cfg,
				      struct sclr_scale_cfg *sc_cfg,
				      u8 h_tile_num, u8 v_tile_num)
{
	u8 i;

	if (sc_cfg->h_tile_enable) {
		sc_cfg->h_tile.tile_num = h_tile_num;
		for (i = 0; i < h_tile_num; i++) {
			sc_cfg->h_tile.tiles[i].src_offset = cfg->h_tile_calc[i].src_offset;
			sc_cfg->h_tile.tiles[i].src_value  = cfg->h_tile_calc[i].src_value;
			sc_cfg->h_tile.tiles[i].out_offset = cfg->h_tile_calc[i].out_offset;
			sc_cfg->h_tile.tiles[i].out_value  = cfg->h_tile_calc[i].out_value;
			sc_cfg->h_tile.tiles[i].ini_phase  = cfg->h_tile_calc[i].ini_phase;
		}
	}
	if (sc_cfg->v_tile_enable) {
		sc_cfg->v_tile.tile_num = v_tile_num;
		for (i = 0; i < v_tile_num; i++) {
			sc_cfg->v_tile.tiles[i].src_offset = cfg->v_tile_calc[i].src_offset;
			sc_cfg->v_tile.tiles[i].src_value  = cfg->v_tile_calc[i].src_value;
			sc_cfg->v_tile.tiles[i].out_offset = cfg->v_tile_calc[i].out_offset;
			sc_cfg->v_tile.tiles[i].out_value  = cfg->v_tile_calc[i].out_value;
			sc_cfg->v_tile.tiles[i].ini_phase  = cfg->v_tile_calc[i].ini_phase;
		}
	}
}

/**
 * _hw_tile_set_cfg - Adjust crop/output/odma for a specific tile position.
 * Ported from sclr_tile_set_cfg (old scaler.c:2752).
 *
 * When h_tile_enable/v_tile_enable is set (tile mode), adjusts crop/dst/odma
 * offsets and programs the per-tile initial phase; otherwise just reprograms
 * input_size, crop, output_size, and odma_mem for the tile's input window.
 */
static bool _hw_tile_set_cfg(struct vpss_core *core,
			      u8 x_pos, u8 y_pos,
			      struct sclr_line in_x, struct sclr_line in_y,
			      struct sclr_scale_cfg *sc_cfg,
			      struct sclr_odma_cfg *odma_cfg)
{
	uintptr_t reg_base = core->reg_base;
	struct sclr_size src;
	struct sclr_rect crop;
	struct sclr_size dst;
	struct sclr_tile_node *h_tile_node = NULL;
	struct sclr_tile_node *v_tile_node = NULL;
	enum sclr_flip_mode flip = odma_cfg->flip;

	if ((x_pos >= VPSS_H_TILE_MAX_NUM) || (y_pos >= VPSS_V_TILE_MAX_NUM)) {
		TRACE_VPSS(DBG_ERR, "pos error, x_pos=%d, y_pos=%d\n", x_pos, y_pos);
		return false;
	}

	crop = sc_cfg->crop;
	dst = sc_cfg->dst;
	src.w = in_x.end - in_x.start + 1;
	src.h = in_y.end - in_y.start + 1;

	if (sc_cfg->h_tile_enable) {
		h_tile_node = &sc_cfg->h_tile.tiles[x_pos];
		crop.x += h_tile_node->src_offset - in_x.start;
		crop.w = h_tile_node->src_value;
		dst.w = h_tile_node->out_value;
		/* SBM: no address offset */
		if (!odma_cfg->sb_cfg.sb_cfg.b.sb_mode)
			odma_cfg->mem.start_x = h_tile_node->out_offset;
		odma_cfg->mem.width = h_tile_node->out_value;
		sclr_set_scale_h_phase(reg_base, h_tile_node->ini_phase);
	}
	if (sc_cfg->v_tile_enable) {
		v_tile_node = &sc_cfg->v_tile.tiles[y_pos];
		crop.y += v_tile_node->src_offset - in_y.start;
		crop.h = v_tile_node->src_value;
		dst.h = v_tile_node->out_value;
		/* SBM: no address offset */
		if (!odma_cfg->sb_cfg.sb_cfg.b.sb_mode)
			odma_cfg->mem.start_y = v_tile_node->out_offset;
		odma_cfg->mem.height = v_tile_node->out_value;
		sclr_set_scale_v_phase(reg_base, v_tile_node->ini_phase);
	}

	/* Tile mode: mirror/flip/border need the odma output window adjusted
	 * (ported from old scaler.c:2656-2682 sclr_tile_cal_size):
	 * - flip: memory-mirror — the tile's window lands at the mirrored
	 *   position frame_size - out_offset - out_value. (First attempt used
	 *   frame_size - dst.w + out_offset which equals -out_offset for the
	 *   right tile; that only works when the tile split is perfectly
	 *   symmetric. Use the per-tile mirror instead.)
	 * - border: odma covers the whole frame (start 0/0), the tile starts
	 *   writing at the border offset; when combined with flip the offset
	 *   is mirrored too.
	 */

	if (!odma_cfg->sb_cfg.sb_cfg.b.sb_mode) {
		if (core->cfg.chn_cfg.border_cfg.enable) {
			u32 bd_x = core->cfg.chn_cfg.border_cfg.offset_x & ~0x01;
			u32 bd_y = core->cfg.chn_cfg.border_cfg.offset_y;
			u32 out_off_x = sc_cfg->h_tile_enable ? h_tile_node->out_offset : 0;
			u32 out_off_y = sc_cfg->v_tile_enable ? v_tile_node->out_offset : 0;

			/* match the in-frame clamping applied to the border
			 * offset registers (_hw_set_border / vpss_hw_tile_update) */
			if (core->cfg.chn_cfg.dst_rect.width + bd_x
					> odma_cfg->frame_size.w)
				bd_x = odma_cfg->frame_size.w
				       - core->cfg.chn_cfg.dst_rect.width;
			if (core->cfg.chn_cfg.dst_rect.height + bd_y
					> odma_cfg->frame_size.h)
				bd_y = odma_cfg->frame_size.h
				       - core->cfg.chn_cfg.dst_rect.height;

			/* Border register semantics (odma window vs image window):
			 * - normal mode: odma start is the image origin, odma
			 *   width/height == sc output size (the small rect).
			 * - border mode: odma start must be (0,0) and odma
			 *   width/height cover the whole frame (the big rect);
			 *   the image origin lives in the border offset regs.
			 * With tile+border only the first tile keeps border
			 * enabled (programmed by vpss_hw_tile_update); the other
			 * tiles run with border disabled and must fall back to
			 * normal-mode odma semantics -- the image rect shifted
			 * by the border offset. */
			if (x_pos == 0 && y_pos == 0) {
				odma_cfg->mem.start_x = 0;
				odma_cfg->mem.start_y = 0;
				odma_cfg->mem.width = odma_cfg->frame_size.w;
				odma_cfg->mem.height = odma_cfg->frame_size.h;
			} else {
				if ((flip == SCL_FLIP_HFLIP) || (flip == SCL_FLIP_HVFLIP))
					odma_cfg->mem.start_x = odma_cfg->frame_size.w
								- dst.w - bd_x - out_off_x;
				else
					odma_cfg->mem.start_x = bd_x + out_off_x;
				if ((flip == SCL_FLIP_VFLIP) || (flip == SCL_FLIP_HVFLIP))
					odma_cfg->mem.start_y = odma_cfg->frame_size.h
								- dst.h - bd_y - out_off_y;
				else
					odma_cfg->mem.start_y = bd_y + out_off_y;
			}
		} else {
			if (sc_cfg->h_tile_enable &&
			    ((flip == SCL_FLIP_HFLIP) || (flip == SCL_FLIP_HVFLIP)))
				odma_cfg->mem.start_x = odma_cfg->frame_size.w
							- h_tile_node->out_offset - h_tile_node->out_value;
			if (sc_cfg->v_tile_enable &&
			    ((flip == SCL_FLIP_VFLIP) || (flip == SCL_FLIP_HVFLIP)))
				odma_cfg->mem.start_y = odma_cfg->frame_size.h
							- v_tile_node->out_offset - v_tile_node->out_value;
		}
	} else {
		if (sc_cfg->h_tile_enable &&
			((flip == SCL_FLIP_HFLIP) || (flip == SCL_FLIP_HVFLIP)))
			odma_cfg->mem.start_x = odma_cfg->frame_size.w
					- h_tile_node->out_offset - h_tile_node->out_value;
	}

	if ((crop.w == 0) || (crop.h == 0)) {
		sclr_top_set_cfg(reg_base, false);
		return false;
	}

	/* The skip path above (or the commit path of a job whose channels are
	 * all disabled) leaves sc_enable cleared; re-enable it for this valid
	 * tile, otherwise the HW runs img-in without the scaler and never
	 * raises sc_frame_end -> the job hangs. */
	sclr_top_set_cfg(reg_base, true);

	sclr_set_input_size(reg_base, src);
	sclr_set_crop(reg_base, crop);
	sclr_set_output_size(reg_base, dst);
	sclr_odma_set_mem(reg_base, &odma_cfg->mem);

	TRACE_VPSS(DBG_DEBUG, "---vpss(%d)---\n", core->id);
	if (sc_cfg->h_tile_enable)
		TRACE_VPSS(DBG_DEBUG, "h_tile pos: %d\n", x_pos);
	if (sc_cfg->v_tile_enable)
		TRACE_VPSS(DBG_DEBUG, "v_tile pos: %d\n", y_pos);
	TRACE_VPSS(DBG_DEBUG, "crop(%d %d %d %d)\n", crop.x, crop.y, crop.w, crop.h);
	TRACE_VPSS(DBG_DEBUG, "dst(%d %d)\n", dst.w, dst.h);
	TRACE_VPSS(DBG_DEBUG, "odma(%d %d %d %d)\n",
		   odma_cfg->mem.start_x, odma_cfg->mem.start_y,
		   odma_cfg->mem.width, odma_cfg->mem.height);
	return true;
}

/**
 * _hw_tile_settings - Reprogram img-in memory window and adjust scaler for tile.
 * Ported from vpss_tile_settings (old vpss_ip_ctrl.c:471).
 *
 * This is the primary per-tile programming function:
 * 1. Copies the base img-in mem window (re-derived from core->cfg by the caller)
 * 2. Adjusts mem to the tile's input region (start_x/y, width/height)
 * 3. Calls sclr_img_set_mem to reprogram img-in
 * 4. Calls _hw_tile_set_cfg to adjust crop/output/odma if tile_enable is set
 */
static bool _hw_tile_settings(struct vpss_core *core,
			       u8 x_pos, u8 y_pos,
			       struct vpss_tile_node_info *h_tile_node,
			       struct vpss_tile_node_info *v_tile_node,
			       const struct sclr_mem *base_img_mem,
			       struct sclr_scale_cfg *sc,
			       struct sclr_odma_cfg *odma_cfg)
{
	uintptr_t reg_base = core->reg_base;
	struct sclr_mem mem;
	struct sclr_line in_x, in_y;

	/* Start from the original img-in mem window (re-derived from core->cfg) */
	mem = *base_img_mem;

	/* Only run the tile through the scaler when it actually produces
	 * output; a skipped tile must not touch the img-in window either.
	 * (The device layer already passes over tiles that EVERY enabled
	 * channel misses, so a skip here is the per-channel case: this
	 * channel's crop misses a tile that another channel needs. Writing
	 * the skipped tile's img window would corrupt the other channel's
	 * run, since the shared img-in registers are programmed per core
	 * from the committing channel's tile and a later core can clobber
	 * them before the HW is triggered.) */
	if ((sc->h_tile_enable && sc->h_tile.tiles[x_pos].out_value == 0) ||
	    (sc->v_tile_enable && sc->v_tile.tiles[y_pos].out_value == 0)) {
		sclr_top_set_cfg(reg_base, false);
		return false;
	}

	/* Window to the tile's input region */
	mem.width = h_tile_node->in.end - h_tile_node->in.start + 1;
	mem.start_x += h_tile_node->in.start;
	mem.height = v_tile_node->in.end - v_tile_node->in.start + 1;
	mem.start_y += v_tile_node->in.start;

	sclr_img_set_mem(reg_base, &mem);
	TRACE_VPSS(DBG_INFO, "img(%d) mem in(%d %d %d %d)\n",
		   core->id, mem.start_x, mem.start_y, mem.width, mem.height);

	in_x.start = h_tile_node->in.start;
	in_x.end = h_tile_node->in.end;
	in_y.start = v_tile_node->in.start;
	in_y.end = v_tile_node->in.end;

	return _hw_tile_set_cfg(core, x_pos, y_pos,
				in_x, in_y,
				sc, odma_cfg);
}

/**
 * _hw_sbm_set_tile_pos - Set SBM tile position flags in odma.
 * Ported from vpss_sbm_set_tile_pos (old vpss_ip_ctrl.c:459).
 */
static void _hw_sbm_set_tile_pos(struct vpss_core *core, u16 h,
				  bool is_left, bool is_first, bool is_last)
{
	uintptr_t reg_base = core->reg_base;
	struct sclr_odma_sb_cfg odma_sb_cfg;
	u16 line_cnt;

	sclr_odma_get_sb(reg_base, &odma_sb_cfg);

	line_cnt = odma_sb_cfg.sb_cfg.b.sb_size ? 128 : 64;

	odma_sb_cfg.sb_cfg.b.sb_tile_en = 1;
	odma_sb_cfg.sb_cfg.b.sb_tile_rewind_en =
		((line_cnt * odma_sb_cfg.sb_cfg.b.sb_nb) > h) ? 0 : 1;
	odma_sb_cfg.sb_cfg.b.sb_left_tile = is_left;
	odma_sb_cfg.sb_cfg.b.sb_first_tile = is_first;
	odma_sb_cfg.sb_cfg.b.sb_last_tile = is_last;
	sclr_odma_set_sb(reg_base, &odma_sb_cfg);
	TRACE_VPSS(DBG_DEBUG, "tile pos(is_left:%d is_first:%d is_last:%d)\n",
		is_left, is_first, is_last);
}

/* ---- tile ---- */

static int vpss_hw_tile_update(struct vpss_core *core,
				       u8 h_num, u8 v_num, u8 index,
				       struct vpss_tile_cfg *cfg)
{
	u8 x_pos = index % h_num;
	u8 y_pos = index / h_num;
	u8 i;
	u16 h_off, h_val, v_off, v_val;
	bool is_left, is_first, is_last;
	struct vpss_tile_node_info *h_tile_node, *v_tile_node;
	struct sclr_img_cfg img_cfg = {0};
	struct sclr_scale_cfg sc = {0};
	struct sclr_odma_cfg odma_cfg = {0};

	h_tile_node = &cfg->h_tile_node[x_pos];
	v_tile_node = &cfg->v_tile_node[y_pos];
	is_left = (x_pos == 0);
	is_first = (index == 0);
	is_last = (index == (h_num * v_num - 1));

	/* Re-derive the hw configs from chip-agnostic core->cfg (no caches).
	 * flip/frame_size are needed by the tile-mode flip/border odma
	 * coordinate adjustment in _hw_tile_set_cfg; sb_mode must also be
	 * carried over so _hw_tile_set_cfg can tell SBM (no address offset)
	 * from normal output -- leaving sb_cfg zeroed would misclassify an
	 * SBM job and corrupt the odma start address. */
	_hw_build_img_cfg(core, &core->cfg.grp_cfg, &img_cfg);
	_hw_build_scale_cfg(core, &core->cfg.chn_cfg, &sc);
	_hw_build_odma_mem(&core->cfg.chn_cfg, &odma_cfg.mem);
	odma_cfg.flip = (enum sclr_flip_mode)core->cfg.chn_cfg.flip;
	odma_cfg.frame_size.w = core->cfg.chn_cfg.dst_size.width;
	odma_cfg.frame_size.h = core->cfg.chn_cfg.dst_size.height;
	odma_cfg.sb_cfg.sb_cfg.raw = 0;
	odma_cfg.sb_cfg.sb_cfg.b.sb_mode = core->cfg.chn_cfg.sb_cfg.sb_mode;

	/* More than 2 vertical tiles are not supported for flipping.*/
	if (v_num > 2) {
		if (odma_cfg.flip == SCL_FLIP_VFLIP)
			odma_cfg.flip = SCL_FLIP_NO;
		else if (odma_cfg.flip == SCL_FLIP_HVFLIP)
			odma_cfg.flip = SCL_FLIP_HFLIP;
	}

	/* Tile mode: enable the per-tile crop/dst/odma adjustment in
	 * _hw_tile_set_cfg (_hw_build_scale_cfg leaves them 0 for the
	 * non-tile commit path). */
	sc.h_tile_enable = (h_num > 1);
	sc.v_tile_enable = (v_num > 1);

	/* cal_size results are identical for every tile of the job: compute
	 * on the first tile, cache in the job's tile_ctx, and reload for the
	 * remaining tiles (sc is rebuilt from scratch on every call). */
	if (!cfg->calc_valid) {
		_hw_tile_cal_size(&sc, h_num, v_num, cfg);
		_hw_tile_cal_size_save(cfg, &sc);
		cfg->calc_valid = 1;
	} else {
		_hw_tile_cal_size_restore(cfg, &sc, h_num, v_num);
	}

	if (!_hw_tile_settings(core, x_pos, y_pos, h_tile_node, v_tile_node,
			       &img_cfg.mem, &sc, &odma_cfg)) {
		TRACE_VPSS(DBG_INFO, "vpss(%d), No target output, tile[h:%d][v:%d] skip.\n",
			   core->id, x_pos, y_pos);
		return -1;
	}

	/* Tile+border: only the first tile keeps border enabled (its odma
	 * window covers the whole frame and the border engine paints the
	 * margins); every other tile must run with border explicitly disabled,
	 * otherwise the stale enable from the commit path would make the border
	 * engine paint over this tile's output and overflow its odma window.
	 * The commit-path border programming happens before the tile split, so
	 * it has to be redone here per tile. */
	if (core->cfg.chn_cfg.border_cfg.enable && !cfg->is_sbm) {
		const struct sc_border_param *bd = &core->cfg.chn_cfg.border_cfg;
		struct sclr_border_cfg bd_cfg;

		bd_cfg.cfg.raw = 0;
		bd_cfg.cfg.b.enable = (x_pos == 0 && y_pos == 0);
		bd_cfg.cfg.b.bd_color_r = bd->bg_color[0];
		bd_cfg.cfg.b.bd_color_g = bd->bg_color[1];
		bd_cfg.cfg.b.bd_color_b = bd->bg_color[2];
		bd_cfg.start.x = bd->offset_x & ~0x01;
		bd_cfg.start.y = bd->offset_y;
		/* keep the same in-frame clamping as the commit path
		 * (_hw_set_border) so tile[0] agrees with non-tile mode */
		if (core->cfg.chn_cfg.dst_rect.width + bd_cfg.start.x
				> core->cfg.chn_cfg.dst_size.width)
			bd_cfg.start.x = core->cfg.chn_cfg.dst_size.width
					 - core->cfg.chn_cfg.dst_rect.width;
		if (core->cfg.chn_cfg.dst_rect.height + bd_cfg.start.y
				> core->cfg.chn_cfg.dst_size.height)
			bd_cfg.start.y = core->cfg.chn_cfg.dst_size.height
					 - core->cfg.chn_cfg.dst_rect.height;
		sclr_border_set_cfg_raw(core->reg_base, &bd_cfg);

		TRACE_VPSS(DBG_DEBUG, "vpss(%d) tile[%d] border enable(%d) offset(%d %d)\n",
			   core->id, index, bd_cfg.cfg.b.enable,
			   bd_cfg.start.x, bd_cfg.start.y);
	}

	/* GOP OWs are positioned relative to the scaler output window, which is
	 * now the current tile (output_size was set to the tile's dst above).
	 * Reprogram each GOP layer so OWs are clipped/translated to this tile;
	 * OWs outside the tile are disabled. */
	if (sc.h_tile_enable) {
		h_off = sc.h_tile.tiles[x_pos].out_offset;
		h_val = sc.h_tile.tiles[x_pos].out_value;
	} else {
		h_off = 0;
		h_val = sc.dst.w;
	}
	if (sc.v_tile_enable) {
		v_off = sc.v_tile.tiles[y_pos].out_offset;
		v_val = sc.v_tile.tiles[y_pos].out_value;
	} else {
		v_off = 0;
		v_val = sc.dst.h;
	}
	for (i = 0; i < VPSS_GOP_NUM; i++)
		_hw_tile_set_gop_cfg(core, i, &core->cfg.chn_cfg.gop_cfg[i],
				     h_off, h_val, v_off, v_val, sc.dst.w);

	/* border_vpp: like the GOP OWs above, the rect coordinates are in
	 * full-frame output space and must be re-selected/clipped per tile.
	 * SBM output can't use the post-frame cmdq draw-rect path (the sb
	 * buffer is streamed to the vcodec, not kept as a linear frame the
	 * cmdq core could paint into), so sbm jobs draw rects in-line via
	 * the HW engine; non-sbm tile jobs keep the cmdq path and never
	 * reach this. */
	if (cfg->is_sbm)
		_hw_set_border_vpp_sel(core, h_off, h_val, v_off, v_val);

	if (cfg->is_sbm)
		_hw_sbm_set_tile_pos(core, v_val, is_left, is_first, is_last);

	TRACE_VPSS(DBG_INFO, "vpss(%d) tile[%d] update.\n", core->id, index);
	return 0;
}

/* ---- interrupt / status / debug ---- */

static void vpss_hw_intr_clear(struct vpss_core *core,
			       struct vpss_interrupter_status *st)
{
	uintptr_t reg_base = core->reg_base;
	union sclr_intr intr_status;

	intr_status = sclr_intr_status(reg_base);
	sclr_intr_clr(reg_base, intr_status);

	TRACE_VPSS(DBG_NOTICE, "vpss(%d), status(0x%x), sc_end(%d) img_end(%d) cmdq_end(%d).\n",
		core->id, intr_status.raw, intr_status.b.scl_frame_end,
		intr_status.b.img_in_frame_end, intr_status.b.cmdq_end);

	 if (intr_status.b.scl_frame_end == 1)
		st->sc_end = true;

	 if (intr_status.b.img_in_frame_end == 1)
		st->img_end = true;

	if (intr_status.b.cmdq_end == 1)
		st->cmdq_end = true;
}

static u32 vpss_hw_get_checksum(struct vpss_core *core)
{
	struct sclr_core_checksum_status sc_status;

	sclr_core_get_checksum_status(core->reg_base, &sc_status);
	return sc_status.axi_write_data;
}

static void vpss_hw_dump_status(struct vpss_core *core)
{
	TRACE_VPSS(DBG_NOTICE, "---vpss(%d) base addr(%lx)---\n", core->id, core->reg_phys_base);
	sclr_dump_top_register(core->reg_base);
	sclr_dump_img_in_register(core->reg_base);
	sclr_dump_core_register(core->reg_base);
	sclr_dump_odma_register(core->reg_base);
	sclr_dump_cmdq_register(core->reg_base);
}

static void vpss_hw_dump_error_status(struct vpss_core *core)
{
	TRACE_VPSS(DBG_NOTICE, "---vpss(%d)---\n", core->id);
	sclr_dump_register(core->reg_base);
}

static void vpss_hw_get_sbm_pos(struct vpss_core *core, int *y_pos, int *uv_pos)
{
	sclr_odma_get_sb_write_pos(core->reg_base, y_pos, uv_pos);
}


/* ---- region (gop) ---- */

static void vpss_hw_get_gop_addr(struct vpss_core *core, u8 layer, u8 ow_inst, u64 *addr)
{
	sclr_gop_ow_get_addr(core->reg_base, layer, ow_inst, addr);
}

static void vpss_hw_clr_gop_addr(struct vpss_core *core, u8 layer, u8 ow_inst)
{
	sclr_gop_ow_clr_addr(core->reg_base, layer, ow_inst);
}


/* ---- CSC utility (public, called by sdk_layer) ---- */

void vpss_get_csc_mtrx(enum vpss_csc csc, struct vpss_csc_matrix *mtrx)
{
	struct sclr_csc_matrix *sclr_mtrx;

	sclr_mtrx = sclr_get_csc_mtrx((enum sclr_csc)csc);
	osal_memcpy(mtrx, sclr_mtrx, sizeof(*mtrx));
}

/* ---- CSC utility (ops callback, delegates to public) ---- */

static void vpss_hw_get_csc_mtrx(enum vpss_csc csc, struct vpss_csc_matrix *mtrx)
{
	vpss_get_csc_mtrx(csc, mtrx);
}


/* ---- ops table ---- */

const struct vpss_core_hw_ops vpss_core_hw_ops = {
	.init                 = vpss_hw_ip_init,
	.reset                = vpss_hw_reset,
	.clear_sbm            = vpss_hw_clear_sbm,
	.img_update           = vpss_hw_img_update,
	.sc_update            = vpss_hw_sc_update,
	.top_update           = vpss_hw_top_update,
	.arm                  = vpss_hw_arm,
	.trigger              = vpss_hw_trigger,
	.cmdq_add_task        = vpss_hw_cmdq_add_task,
	.cmdq_kick            = vpss_hw_cmdq_kick,
	.cmdq_clear           = vpss_hw_cmdq_clear,
	.tile_update          = vpss_hw_tile_update,
	.intr_clear           = vpss_hw_intr_clear,
	.get_checksum         = vpss_hw_get_checksum,
	.dump_status          = vpss_hw_dump_status,
	.dump_error_status    = vpss_hw_dump_error_status,
	.get_sbm_pos          = vpss_hw_get_sbm_pos,
	.get_gop_addr         = vpss_hw_get_gop_addr,
	.clr_gop_addr         = vpss_hw_clr_gop_addr,
	.get_csc_mtrx         = vpss_hw_get_csc_mtrx,
};
