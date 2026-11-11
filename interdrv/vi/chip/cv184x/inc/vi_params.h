#ifndef __VI_PARAMS_H__
#define __VI_PARAMS_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "osal_def.h"
#include "vi_ctx_comm.h"

/*
 * ISP tuning LUT data – definitions live in vi_params.c.
 * Only extern declarations are provided here so the header can be safely
 * included from multiple translation units.
 */

extern const u16 dci_map_lut[];
extern const u16 dci_map_lut_50[];
extern const u16 lscr_lut[32];
extern const struct isp_ccm_cfg ccm_hw_cfg;
extern const u16 gamma_data[];
extern const u16 ygamma_data[];
extern const u16 ycur_data[];
extern const u16 ltm_d_lut[];
extern const u16 ltm_b_lut[];
extern const u16 ltm_g_lut[];
extern const u16 c_lut_r_lut[];
extern const u16 c_lut_g_lut[];
extern const u16 c_lut_b_lut[];
extern int burst_i2c_en;
extern int clk_dynamic_en;
extern int tile_en;
extern int line_spliter_en;
extern int tuning_dis[3];
#ifdef PORTING_TEST
extern int vi_ip_test_case;
#endif

#if defined(__cplusplus)
}
#endif
#endif /* __VI_PARAMS_H__ */
