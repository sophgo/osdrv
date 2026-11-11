#ifndef __VI_SYS_H__
#define __VI_SYS_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "reg_vi_sys.h"


#define VI_SYS_NORM_CLK_RATIO_MASK(CLK_NAME) VI_SYS_REG_NORM_DIV_##CLK_NAME##_MASK
#define VI_SYS_NORM_CLK_RATIO_OFFSET(CLK_NAME) VI_SYS_REG_NORM_DIV_##CLK_NAME##_OFFSET
#define VI_SYS_NORM_CLK_RATIO_CONFIG(CLK_NAME, RATIO) \
		vi_sys_reg_write_mask(VI_SYS_REG_NORM_DIV_##CLK_NAME, \
			VI_SYS_NORM_CLK_RATIO_MASK(CLK_NAME), \
			RATIO << VI_SYS_NORM_CLK_RATIO_OFFSET(CLK_NAME))

#define VI_SYS_UPDATE_CLK_RATIO_MASK(CLK_NAME) VI_SYS_REG_UPDATE_##CLK_NAME##_MASK
#define VI_SYS_UPDATE_CLK_RATIO_OFFSET(CLK_NAME) VI_SYS_REG_UPDATE_##CLK_NAME##_OFFSET
#define VI_SYS_UPDATE_CLK_RATIO(CLK_NAME) \
	vi_sys_reg_write_mask(VI_SYS_REG_UPDATE_##CLK_NAME, \
		VI_SYS_UPDATE_CLK_RATIO_MASK(CLK_NAME), \
		1 << VI_SYS_UPDATE_CLK_RATIO_OFFSET(CLK_NAME))

union vi_sys_reset {
	struct {
		u32 reg_rst_2de_top : 1;
		u32 reg_rst_isp_top : 1;
		u32 reg_rst_vpss0 : 1;
		u32 reg_rst_vpss1 : 1;
		u32 reg_rst_vpss2 : 1; //bit4
		u32 reg_rst_csi_mac0 : 1;
		u32 reg_rst_csi_mac1 : 1;
		u32 reg_rst_ldc_top : 1;
		u32 reg_rst_clk_bt_div : 1; //bit8
		u32 reg_rst_csi_mac2 : 1;
		u32 reg_rst_isp_top_apb : 1;
		u32 reg_rst_vpss0_apb : 1;
		u32 reg_rst_vpss1_apb : 1; //bit12
		u32 reg_rst_vpss2_apb : 1;
		u32 reg_rst_apb2sram_bridge_apb : 1;
		u32 reg_rst_ldc_top_apb : 1;
		u32 reg_rst_dsi_mac_apb : 1; //bit16
		u32 reg_rst_csi_mac0_apb : 1;
		u32 reg_rst_csi_mac1_apb : 1;
		u32 reg_rst_dsi_phy_apb : 1;
		u32 reg_rst_csi_phy0_apb : 1; //bit20
		u32 reg_rst_csi_phy1_apb : 1;
		u32 reg_rst_dsi_phy : 1;
		u32 reg_rst_csi_phy0 : 1;
		u32 reg_rst_csi_phy1 : 1; //bit24
		u32 reg_rst_csi_be : 1;
		u32 reg_rst_csi_mac2_apb : 1;
		u32 reg_rst_2de_top_apb : 1;
		u32 rsv_b28 : 4; //bit28
	} b;
	u32 raw;
};

union vi_sys_reserve {
	struct {
		u32 reg_clk_axi_isp_top_en : 1;
		u32 reg_vip_share_sram_en : 1;
		u32 reg_en_rev0 : 14;
		u32 reg_en_rev1 : 16;
	} b;
	u32 raw;
};

union vi_sys_intr {
	struct {
		u32 int_vpss0 : 1;
		u32 int_vpss1 : 1;
		u32 int_vpss2 : 1;
		u32 rsv_b3 : 13;
		u32 int_isp_top : 1; //bit16
		u32 int_twode : 1;
		u32 rsv_b18 : 6;
		u32 int_ldc_top : 1; //bit24
		u32 int_ive_top : 1;
		u32 rsv_b26 : 2;
		u32 int_csi_mac0 : 1; //bit28
		u32 int_csi_mac1 : 1;
		u32 int_csi_mac2 : 1;
		u32 rsv_b31 : 1;
	} b;
	u32 raw;
};

union vi_sys_mem_slp_cfg {
	struct {
		u32 mem_slp_cfg : 1;
		u32 mem_rma_cfg : 4;
		u32 mem_rmea_cfg : 1;
		u32 rsv_b6 : 4;
		u32 mem_rmb_cfg : 4;
		u32 mem_rmeb_cfg : 1;
		u32 rsv_b11 : 21;
	} b;
	u32 raw;
};

union vi_sys_lp_busy_en {
	struct {
		u32 reg_rt_isp_axi_busy_en : 1;
		u32 reg_rt_ldc_axi_busy_en : 1;
		u32 reg_rt_vpss_axi_busy_en : 1;
		u32 reg_rt_axi_force_busy_en : 1;
		u32 rsv_b4 : 28;
	} b;
	u32 raw;
};

union vi_sys_clk_lp {
	struct {
		u32 apb_clk_en_vpss0_top : 1;
		u32 apb_clk_en_vpss1_top : 1;
		u32 apb_clk_en_isp_top : 1;
		u32 apb_clk_en_ldc_top : 1;
		u32 apb_clk_en_2de_top : 1; //bit4
		u32 apb_clk_en_vip_sys : 1;
		u32 apb_clk_en_csi_phy0 : 1;
		u32 apb_clk_en_dsi_phy : 1;
		u32 apb_clk_en_csi_phy1 : 1; //bit8
		u32 apb_clk_en_csi_mac0 : 1;
		u32 apb_clk_en_csi_mac1 : 1;
		u32 vpss0_x2p_busy_en : 1;
		u32 isp_x2p_busy_en : 1; //bit12
		u32 ldc_x2p_busy_en : 1;
		u32 twode_x2p_busy_en : 1;
		u32 apb_auto_gating_en_vpss0_top : 1;
		u32 apb_auto_gating_en_vpss1_top : 1; //bit16
		u32 apb_auto_gating_en_isp_top : 1;
		u32 apb_auto_gating_en_ldc_top : 1;
		u32 apb_auto_gating_en_2de_top : 1;
		u32 apb_auto_gating_en_vip_sys : 1; //bit20
		u32 apb_auto_gating_en_csi_phy0 : 1;
		u32 vpss2_x2p_busy_en : 1;
		u32 apb_auto_gating_en_csi_phy1 : 1;
		u32 apb_auto_gating_en_csi_mac0 : 1; //bit24
		u32 apb_auto_gating_en_csi_mac1 : 1;
		u32 apb_clk_en_csi_mac2 : 1;
		u32 apb_auto_gating_en_csi_mac2 : 1;
		u32 vpss1_x2p_busy_en : 1; //bit28
		u32 reg_ldc_bypass_pclk_auto_gate : 1;
		u32 apb_clk_en_vpss2_top : 1;
		u32 apb_auto_gating_en_vpss2_top : 1;
	} b;
	u32 raw;
};

union vi_sys_clk_ctrl0 {
	struct {
		u32 clk_bt_src_sel : 2;
		u32 clk_lvds0_src_sel : 1;
		u32 clk_lvds1_src_sel : 1;
		u32 clk_disp_sel_bt_div1 : 1; //bit4
		u32 clk_disp_div_cnt : 3;
		u32 clk_dsi_mac_src_sel : 1; //bit8
		u32 rsv_b9 : 1;
		u32 clk_csi0_rx_src_sel : 1;
		u32 clk_csi1_rx_src_sel : 1;
		u32 pad_vi0_clk_src_sel : 1; //bit12
		u32 pad_vi1_clk_src_sel : 1;
		u32 pad_vi2_clk_src_sel : 1;
		u32 rsv_b15 : 1;
		u32 clk_disp_div_up_w1t : 1; //bit16
		u32 clk_csi2_rx_src_sel : 1;
		u32 clk_lvds2_src_sel : 1;
		u32 rsv_b19 : 13;
	} b;
	u32 raw;
};

union vi_sys_clk_ctrl1 {
	struct {
		u32 clk_vip_src_sel : 1;
		u32 clk_csi_mac0_src_sel : 2;
		u32 clk_csi_mac1_src_sel : 2;
		u32 clk_vpss0_src_sel : 1; //bit5
		u32 clk_vpss1_src_sel : 1;
		u32 clk_vpss2_src_sel : 1;
		u32 rsv_b8 : 4;
		u32 clk_csi_be_src_sel : 2; //bit13
		u32 clk_2de_src_sel : 2;
		u32 clk_isp_src_sel : 2; //bit17
		u32 rsv_b19 : 1;
		u32 clk_ldc_src_sel : 1; //bit20
		u32 clk_ive_src_sel : 2;
		u32 rsv_b23 : 1;
		u32 isp_clk_csi1_src_sel : 2; //bit25
		u32 clk_raw_src_sel : 2;
		u32 clk_osdc_src_sel : 2; //bit29
		u32 clk_csi_mac2_src_sel : 2;
		u32 rsv_b31 : 1;
	} b;
	u32 raw;
};

union vi_sys_reset1 {
	struct {
		u32 reg_rst_ive_top : 1;
		u32 reg_rst_isp_raw : 1;
		u32 reg_rst_osdc : 1;
		u32 rsv_b3 : 5;
		u32 reg_rst_ive_top_apb : 1; //bit8
		u32 rsv_b9 : 23;
	} b;
	u32 raw;
};

enum vi_sys_axi_bus {
	VI_SYS_AXI_BUS_VPSS0 = 0,
	VI_SYS_AXI_BUS_VPSS1,
	VI_SYS_AXI_BUS_VPSS2,
	VI_SYS_AXI_BUS_ISP_RAW,
	VI_SYS_AXI_BUS_ISP_YUV,
	VI_SYS_AXI_BUS_MAX,
};

/********************************************************************
 *   APIs to replace bmtest's standard APIs
 ********************************************************************/
int vi_sys_register_cmm_cb(unsigned long cmm, void *hdlr, void *cb);
int vi_sys_cmm_cb_i2c(unsigned int cmd, void *arg);
int vi_sys_cmm_cb_ssp(unsigned int cmd, void *arg);

void vi_sys_set_base_addr(void *base);
union vi_sys_clk_lp vi_sys_get_clk_lp(void);
void vi_sys_set_clk_lp(union vi_sys_clk_lp clk);
union vi_sys_clk_ctrl0 vi_sys_get_clk_ctrl0(void);
void vi_sys_set_clk_ctrl0(union vi_sys_clk_ctrl0 cfg);
union vi_sys_clk_ctrl1 vi_sys_get_clk_ctrl1(void);
void vi_sys_set_clk_ctrl1(union vi_sys_clk_ctrl1 cfg);
union vi_sys_reset vi_sys_get_reset(void);
void vi_sys_set_reset(union vi_sys_reset reset);
void vi_sys_toggle_reset(union vi_sys_reset mask);
union vi_sys_intr vi_sys_get_intr_status(void);
void vi_set_intr_mask(union vi_sys_intr mask);
unsigned int vi_sys_reg_read(uintptr_t addr);
void vi_sys_reg_write_mask(uintptr_t addr, u32 mask, u32 data);


#ifdef __cplusplus
}
#endif

#endif //__COMMON_VIP_H__