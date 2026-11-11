#ifndef __VPSS_REG_H__
#define __VPSS_REG_H__

#include "vpss_reg_types.h"
#include "osal.h"

/*
 * cv190x VPSS register read/write layer (rewrite of old scaler.c/scaler.h).
 *
 * Pure register I/O: every function takes uintptr_t reg_base (per-core
 * register window). No data caching, no complex logic. Logic is in
 * vpss_core_ops.c which calls these helpers with core->reg_base.
 */

/* ---- prototypes (all take uintptr_t reg_base) ---- */

/* top */
void sclr_reg_force_up(uintptr_t reg_base);
void sclr_top_set_cfg(uintptr_t reg_base, bool sc_enable);
void sclr_rt_set_cfg(uintptr_t reg_base, union sclr_rt_cfg cfg);
union sclr_rt_cfg sclr_rt_get_cfg(uintptr_t reg_base);
void sclr_top_reg_done(uintptr_t reg_base);
u8 sclr_top_pg_late_get_bus(uintptr_t reg_base);
void sclr_top_pg_late_clr(uintptr_t reg_base);
void sclr_top_set_sb(uintptr_t reg_base, struct sclr_top_sb_cfg *cfg);
void sclr_top_set_src_share(uintptr_t reg_base, bool is_share);

/* scaler core */
void sclr_update_coef(uintptr_t reg_base, enum sclr_algorithm coef);
void sclr_invalid_coef(uintptr_t reg_base);
void sclr_set_bypass(uintptr_t reg_base, bool sc_bypass, bool gop_bypass,
		     bool cir_bypass, bool odma_bypass);
void sclr_reg_shadow_sel(uintptr_t reg_base, bool read_shadow);
struct sclr_status sclr_get_status(uintptr_t reg_base);
void sclr_set_input_size(uintptr_t reg_base, struct sclr_size src_rect);
void sclr_set_crop(uintptr_t reg_base, struct sclr_rect crop_rect);
void sclr_set_output_size(uintptr_t reg_base, struct sclr_size size);
void sclr_set_scale_mir(uintptr_t reg_base, bool h_enable, bool v_enable);
void sclr_set_scale_fac(uintptr_t reg_base, u32 h_fac, u32 v_fac);
void sclr_set_scale_phase(uintptr_t reg_base, u32 h_ph, u32 v_ph);
void sclr_set_scale_h_phase(uintptr_t reg_base, u32 h_ph);
void sclr_set_scale_v_phase(uintptr_t reg_base, u32 v_ph);
void sclr_set_cb_mode(uintptr_t reg_base, bool cb_enable);
void sclr_set_resize_cfg(uintptr_t reg_base, union sclr_resize_cfg resize_cfg);
void sclr_core_checksum_en(uintptr_t reg_base, bool enable);
void sclr_core_get_checksum_status(uintptr_t reg_base, struct sclr_core_checksum_status *status);

/* interrupt */
union sclr_intr sclr_get_intr_mask(uintptr_t reg_base);
void sclr_set_intr_mask(uintptr_t reg_base, union sclr_intr intr_mask);
void sclr_intr_ctrl(uintptr_t reg_base, union sclr_intr intr_mask);
void sclr_intr_clr(uintptr_t reg_base, union sclr_intr intr_mask);
union sclr_intr sclr_intr_status(uintptr_t reg_base);

/* img */
void sclr_img_set_cfg(uintptr_t reg_base, struct sclr_img_cfg *cfg);
void sclr_img_set_trig(uintptr_t reg_base, enum sclr_img_trig_src trig_src);
void sclr_img_reg_shadow_sel(uintptr_t reg_base, bool read_shadow);
bool sclr_img_reg_shadow_mask(uintptr_t reg_base, bool mask);
void sclr_img_reset(uintptr_t reg_base);
void sclr_img_start(uintptr_t reg_base);
void sclr_img_slave_ready(uintptr_t reg_base);
void sclr_img_set_src_mem(uintptr_t reg_base);
void sclr_img_set_fmt(uintptr_t reg_base, enum sclr_format fmt);
void sclr_img_set_mem(uintptr_t reg_base, struct sclr_mem *mem);
void sclr_img_set_addr(uintptr_t reg_base, u64 addr0, u64 addr1, u64 addr2);
void sclr_img_csc_en(uintptr_t reg_base, bool enable);
void sclr_img_set_csc(uintptr_t reg_base, struct sclr_csc_matrix *cfg);
union sclr_img_dbg_status sclr_img_get_dbg_status(uintptr_t reg_base, bool clr);
void sclr_img_checksum_en(uintptr_t reg_base, bool enable);
void sclr_img_get_checksum_status(uintptr_t reg_base, struct sclr_img_checksum_status *status);
void sclr_img_dup2fancy_bypass(uintptr_t reg_base, bool enable);

/* cir / border / cover */
void sclr_cir_set_cfg(uintptr_t reg_base, struct sclr_cir_cfg *cfg);
void sclr_border_set_cfg_raw(uintptr_t reg_base, struct sclr_border_cfg *cfg);
void sclr_border_vpp_set_cfg(uintptr_t reg_base, u8 border_idx, struct sclr_border_vpp_cfg *cfg);
void sclr_cover_set_cfg(uintptr_t reg_base, u8 cover_w_inst, struct sclr_cover_cfg *cover_cfg);

/* odma */
void sclr_odma_set_cfg(uintptr_t reg_base, struct sclr_odma_cfg *cfg);
void sclr_odma_set_fmt(uintptr_t reg_base, enum sclr_format fmt);
void sclr_odma_set_mem(uintptr_t reg_base, struct sclr_mem *mem);
void sclr_odma_set_addr(uintptr_t reg_base, u64 addr0, u64 addr1, u64 addr2);
union sclr_odma_dbg_status sclr_odma_get_dbg_status(uintptr_t reg_base);
void sclr_odma_set_sb(uintptr_t reg_base, struct sclr_odma_sb_cfg *cfg);
void sclr_odma_get_sb(uintptr_t reg_base, struct sclr_odma_sb_cfg *cfg);
void sclr_odma_get_sb_write_pos(uintptr_t reg_base, int *y_pos, int *uv_pos);
void sclr_odma_clear_sb(uintptr_t reg_base);

/* csc */
void sclr_csc_ctrl_write_en(uintptr_t reg_base, u32 val);
void sclr_odma_write_yuv_avg(uintptr_t reg_base, bool enable);
void sclr_odma_write_datatype(uintptr_t reg_base, enum sclr_odma_datatype datatype);
void sclr_set_csc(uintptr_t reg_base, struct sclr_csc_matrix *cfg);
void sclr_set_quant(uintptr_t reg_base, struct sclr_quant_formula *cfg);
void sclr_set_convert_to(uintptr_t reg_base, struct sclr_convertto_formula *cfg);
void sclr_get_csc(uintptr_t reg_base, struct sclr_csc_matrix *cfg);
struct sclr_csc_matrix *sclr_get_csc_mtrx(enum sclr_csc csc);

/* gop */
void sclr_gop_set_cfg(uintptr_t reg_base, u8 layer, struct sclr_gop_cfg *cfg);
int sclr_gop_setup_256LUT(uintptr_t reg_base, u8 layer, u16 length, u16 *data);
int sclr_gop_update_256LUT(uintptr_t reg_base, u8 layer, u8 index, u16 data);
int sclr_gop_setup_16LUT(uintptr_t reg_base, u8 layer, u8 length, u16 *data);
int sclr_gop_update_16LUT(uintptr_t reg_base, u8 layer, u8 index, u16 data);
void sclr_gop_ow_set_cfg(uintptr_t reg_base, u8 layer, u8 ow_inst, struct sclr_gop_ow_cfg *ow_cfg);
void sclr_gop_ow_get_addr(uintptr_t reg_base, u8 layer, u8 ow_inst, u64 *addr);
void sclr_gop_ow_clr_addr(uintptr_t reg_base, u8 layer, u8 ow_inst);
void sclr_gop_fb_set_cfg(uintptr_t reg_base, u8 layer, u8 fb_inst, struct sclr_gop_fb_cfg *fb_cfg);
u32 sclr_gop_fb_get_record(uintptr_t reg_base, u8 layer, u8 fb_inst);

/* cmdq */
void sclr_cmdq_clr_flag(uintptr_t reg_base);
void sclr_cmdq_clr_intr(uintptr_t reg_base);

/* dump / debug */
void sclr_dump_top_register(uintptr_t reg_base);
void sclr_dump_img_in_register(uintptr_t reg_base);
void sclr_dump_core_register(uintptr_t reg_base);
void sclr_dump_odma_register(uintptr_t reg_base);
void sclr_dump_cmdq_register(uintptr_t reg_base);
void sclr_dump_register(uintptr_t reg_base);

#endif /* __VPSS_REG_H__ */
