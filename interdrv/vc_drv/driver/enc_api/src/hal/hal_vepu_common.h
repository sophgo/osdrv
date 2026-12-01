/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */

#ifndef __HAL_VEPU_COMMON_H__
#define __HAL_VEPU_COMMON_H__

#include "osal_types.h"
#include "reg_vc_enc.h"
#include "reg_vc_hdr.h"
#include "reg_vc_mem.h"
#include "reg_vc_stat.h"
#include "reg_vc_mm.h"
#include "reg_vbd_sys.h"
#include "reg_vbc_sys.h"
#include "vc_rc_cfg.h"
#include "vc_cfg.h"
#include "vc_enc_cmd.h"
#include "rc_kernel/rc_kernel.h"
#include "hal_lite_mmu.h"
#include "vc_packet.h"
#include "hal_enc_task.h"

#define AI_TLB_IDX_MIN 5
#define AI_TLB_IDX_MAX 15
#define AI_CONF_SCALE  41
#define ISP_MOTION_QP -3
#define ISP_TRANS_QP  -7
#define CLIP_DQP_MIN -51
#define CLIP_DQP_MAX  51
#define AI_INVALID_IDX  (-1)
#define MADI_HIST_PREC          5
#define QP_NUM                  52
#define STAT_CU_IDX_TOTAL       19
#define MADI_BIN_PREC           6
#define LMS_LR_FRAC_BD          16
#define LMS_MAX_ERR_BD          21
#define RESI_MDL_FRAC_BD        15
#define CVI_HW_COST_WT_DEFAULT  0x10

#define ROW_AVG_BIT_BD          20
#define QP_NUM                  52
#define ROW_Q_LUT_SIZE          9
#define TC_LUT_SIZE             16
#define LUM_LUT_SIZE            5
#define RC_NORM_SCALE_BD        8
#define LAMBDA_FRAC_BIT         2
#define LC_LAMBDA_FRAC_BIT      7
#define CHROMA_WEIGHT_FRAC_BIT  5

#define PRG_TAB_IDX_QP_MAP_ROI  0
#define PRG_TAB_IDX_TCL_LLUT    4
#define PRG_TAB_IDX_QLLUT       5
#define PRG_TAB_IDX_SI_TAB      8
#define PRG_TAB_IDX_RATIO       9
#define PRG_TAB_IDX_MC_TAB      10
#define PRG_TAB_IDX_ROW_QP      12
#define PRG_TAB_IDX_BG_FG       13
#define PRG_TAB_IDX_DQP_TAB     14
#define PRG_TAB_IDX_OBJ_TAB     15

#define AI_SI_TAB_COUNT         8
#define AI_SI_TAB_BIN           16

#define QP_ROI_LIST_SIZE        8
#define MAX_DPB_NUM 17
#define LIST_NUM 2

#define BS_OVERFLOW_SAVE

#define CALFDOZER_REG_BASE          0x0B020000
#define CALFDOZER_REG_BASE_MM       0x0
#define CALFDOZER_REG_BASE_SYS      0x1000
#define CALFDOZER_REG_BASE_MEM      0x2000
#define CALFDOZER_REG_BASE_STAT     0x2400
#define CALFDOZER_REG_BASE_ENC      0x2C00
#define CALFDOZER_REG_BASE_HDR      0x6C00
#define CALFDOZER_REG_BASE_CMDQ     0x8000
#define CALFDOZER_REG_BASE_VBC      0x10000
#define CALFDOZER_REG_BASE_VBD      0x18000

#define ENC_MAX_SUPPORT_WIDTH 4096

struct VC_CMDQ_C {
	uint64_t h80_ddr_tsk0;
	uint32_t h88_tsk0_len;
};

struct cmdq_s;

enum VENC_CLASS_TYPE {
	VENC_CLASS_MM	  = 0,	/* mm */
	VENC_CLASS_MEM    = 1,	/* addr mem */
	VENC_CLASS_CMDQ	  = 2,	/* cmdq addr */
	VENC_CLASS_MMU	  = 3,	/* addr remap */
	VENC_CLASS_HDR	  = 4,	/* header cfg */
	VENC_CLASS_L2_DPB = 5,
	VENC_CLASS_L2_REF = 6,
	/*program data*/
	VENC_CLASS_ENC    = 7,	/* enc */
	VENC_CLASS_L2_TBL = 8,
	VENC_CLASS_SBM_EN = 9,

	/*result return*/
	VENC_CLASS_STAT    = 0x10,	/* stat */
	VENC_CLASS_L2_MADI = VENC_CLASS_STAT + 1,
	VENC_CLASS_L2_QP = VENC_CLASS_STAT + 2,
	VENC_CLASS_L2_CUINF = VENC_CLASS_STAT + 3,
	VENC_CLASS_L2_RDO = VENC_CLASS_STAT + 4,
	/*over flow process*/
	VENC_CLASS_OVERFLOW = VENC_CLASS_L2_RDO + 1,
	VENC_CLASS_BUTT = VENC_CLASS_OVERFLOW + 5,
};

struct cost_penalty_cfg_s {
	// CU pred cost penalty
	int   EnableCuCost;
	unsigned int  Inter32Cost;
	unsigned int  Inter16Cost;
	unsigned int  Inter8Cost;
	unsigned int  Intra32Cost;
	unsigned int  Intra16Cost;
	unsigned int  Intra8Cost;
	int  Inter32CostBias;
	int  Inter16CostBias;
	int  Inter8CostBias;
	int  Intra32CostBias;
	int  Intra16CostBias;
	int  Intra8CostBias;
	// Skip cost penalty
	unsigned int  Skip32Cost;
	unsigned int  Skip16Cost;
	unsigned int  Skip8Cost;
	int  Skip32CostBias;
	int  Skip16CostBias;
	int  Skip8CostBias;
	// Foreground Detection
	int EnableForeground;
	int EnableForegroundTc;
	int EnableForegroundDQp;
	int EnableForegroundHardTh;
	unsigned int ForegroundThGain;
	int ForegroundThBias;
	int ForegroundThOffset;
	int ForegroundDeltaQp;
	int BackgroundDeltaQp;
	unsigned int ForegroundSkipCost;
	unsigned int BackgroundSkipCost;
	unsigned int ForegroundIntraCost;
	unsigned int BackgroundIntraCost;
	unsigned int ForegroundInterCost;
	unsigned int BackgroundInterCost;
};

struct algo_cfg_s {
	//cfg for cvi encoder
	int DisablePfrmIntra;
	int DisablePfrmIntra4;
	struct cost_penalty_cfg_s cost_penalty_cfg;
	unsigned int I4TermRatio;

	//for avc
	int set_mvdx_limit;
	int set_mvdy_limit;
	int enable_smart_enc_ai;
	int ai_smooth_map;
	int enable_smart_enc_isp;
	int enable_smart_enc_isp_skipmap;
};

struct enc_setting_s {
	//ENC constrained MVD enable for IME to reduce candidates
	int enable_constrained_mvd;
	int mvd_thr_x;
	int mvd_thr_y;

	//ENC constrained MV enable for IME/FME
	int enable_constrained_mv;
	int mv_x_lbnd;
	int mv_x_ubnd;
	int mv_y_lbnd;
	int mv_y_ubnd;

	//ENC Constrained MV cand for Merge mode
	int enable_constrained_merge_cand;
	int merge_mv_thr_x;
	int merge_mv_thr_y;
};

struct rdo_est_cfg_s {
	int est_bit_frac_bd;
	int est_bit_prec;
	unsigned int last_pos_scale_init[2][2][4];
	unsigned int sigfic_scale_lr[2];
	unsigned int sigfic_scale_min;
	unsigned int sigfic_scale_max;
	unsigned int sigfic_bias_clip;
	unsigned int hw_entropy_bits[64][2];

	int sigfic_scale[2][2][4][2]; // [ch][md][td][bin]
	int sigfic_bias[2][2][4][2];  // [ch][md][td][bin]
};

struct cu_ctrl_cfg_s {
	int pic_term_i4_cnt;
	int pic_target_i4_term;
	int i4_madi_thr;
	int madi8_hist[1<<MADI_BIN_PREC];         // 256/4
	// [background/foreground/cu_weight][CU32/16/8][intra/inter/skip]
	int init_cost_wt[3][3][3];
	// [background/foreground/cu_weight][CU32/16/8][intra/inter/skip]
	int init_cost_bi[3][3][3];

	int *hw_cost[2][3]; // [is_foreground][CU32/16/8][intra/inter/skip]
	int *hw_bias[2][3]; // [is_foreground][CU32/16/8][intra/inter/skip]
};

struct motion_cfg_s {
	unsigned int mv_gain;
	unsigned int sad_gain;
};

struct hw_statistic_s {
	unsigned int frm_mse_sum;
	unsigned char frm_max_qp;
	unsigned char frm_min_qp;
	int frm_qp_sum;
	unsigned char frm_qp_hist_count;
	//int frm_qp_hist[QP_NUM];
	unsigned int frm_madi_sum;
	unsigned int frm_madp_sum;
	unsigned char frm_madi_hist_count;
	// int frm_madi_hist[(1 << MADI_HIST_PREC)];
	unsigned int frm_early_term;
	unsigned int frm_fg_cu16_cnt;
	unsigned int frm_bso_blen;
	unsigned int frm_hdr_sum;
	unsigned int frm_res_sum;
	unsigned int bit_err_accum;
	unsigned int blk_qp_accum;
	unsigned char cu_info_count;
	unsigned int cu_16x16_2_cand_count;
	unsigned int cu_16x16_2_cand_count_mod;
	unsigned int abs_hor;
	unsigned int abs_ver;
	//int cu_info[STAT_CU_IDX_TOTAL];
};

struct rc_enc_cfg_s {
	int8_t tc_thd[TC_LUT_SIZE];
	int8_t tcqp_dealt[TC_LUT_SIZE + 1];  // input: tc(madi), output: tc delta qp

	int8_t lum_thd[TC_LUT_SIZE];
	int8_t lumqp_dealt[TC_LUT_SIZE + 1];  // input: tc(madi), output: tc delta qp

};

struct hw_param_cfg_s {
	struct algo_cfg_s algo_cfg;
	struct enc_setting_s enc_setting_cfg;
	//QP_MAP_CFG g_qp_map_cfg;
	struct rdo_est_cfg_s rdo_cfg;
	struct cu_ctrl_cfg_s cu_ctrl_cfg;
	struct hw_statistic_s hw_stat;
	struct motion_cfg_s motion_cfg;
};

struct vc_vepu_reg_s {
	struct VC_HDR_C vc_hdr_reg;
	struct VC_MM_C vc_mm_reg;
	struct VC_ENC_C vc_enc_reg;
	struct VC_STAT_C vc_stat_reg;
	struct VC_MEM_C vc_mem_reg;
	struct VBC_SYS_C vbc_sys_reg;
	struct VC_CMDQ_C vc_cmdq_reg;
};

struct tab_offset_s {
	uint32_t *base;
	uint32_t offset;
	uint32_t size;
};

struct stream_overflow_s {
	unsigned char *stream;
	u64 phy_addr;
	unsigned int size;
	int capacity;
};

#define ENC_PRG_TAB 512
struct vc_table_reg_s {
	uint32_t enc_prg_tab[ENC_PRG_TAB];
	uint32_t ref_list_info[MAX_DPB_NUM * LIST_NUM * 4];
	uint32_t dpb_addr[MAX_DPB_NUM * LIST_NUM * 4];
	lite_mmu_reg mmu_reg;
};
void vepu_init_hw_cfg(struct vc_enc_hw_cfg_s *cfg, enum CODEC_TYPE type);
void vepu_update_hw_cfg(struct vc_enc_hw_cfg_s *usr_cfg, struct hw_param_cfg_s *cfg, int sbm_en);
void vepu_setup_hw_base_cfg(struct hw_param_cfg_s *hw_cfg,
		enum VC_CODEC_TYPE codec_type, int width, int height);
void setup_resi_model(enum VC_CODEC_TYPE codec_type,
		int symbol_mode, int poc, struct rdo_est_cfg_s *p_rdo_cfg);
void vepu_top_reg_init(struct vc_vepu_reg_s *reg);
void vepu_enc_tab_write(struct tab_offset_s *tab_ofst, struct vc_enc_hw_cfg_s *enc_hw_cfg,
			struct hw_param_cfg_s *cfg, struct enc_rc_task_s *rc_task,
			uint32_t rc_en, uint32_t is_avc);
void vepu_enc_roi_write(struct tab_offset_s *tab_ofst, struct enc_roi_cfg_s *cvi_roi,
			struct VC_ENC_C *enc_reg, uint32_t qp_mode);

int get_fix_point_mv_gain(struct motion_cfg_s *cfg);
int get_fix_point_sad_gain(struct motion_cfg_s *cfg);
int get_fix_point_fg_thr_gain(struct algo_cfg_s *cfg);
int get_fix_point_fg_thr_bias(struct algo_cfg_s *cfg);

void update_resi_model(struct rdo_est_cfg_s *rdo_cfg, struct VC_STAT_C *stat_reg, int is_avc);
void update_madi(struct cu_ctrl_cfg_s *cu_ctrl,
	struct hw_statistic_s *hw_stat, struct VC_STAT_C *stat_reg);
void update_stat(struct VC_STAT_C *stat_reg, struct hw_statistic_s *hw_stat);
void calc_i4_term_madi_thr(struct cu_ctrl_cfg_s *cu_ctrl, unsigned int termRatio,
			int total_cnt, int is_first_frame);
void vepu_set_pic_cost_weight(struct cu_ctrl_cfg_s *cu_ctrl, uint32_t is_i_slice, uint32_t is_fg_en);
void hal_set_stream_bs_reg(struct VC_MM_C *mm_reg, struct vc_packet_s *output);
void vepu_dump_reg(struct vc_vepu_reg_s *reg);
void vepu_dump_tab_data(struct vc_table_reg_s *reg, int enc_cnt, int dpb_cnt, int ref_cnt);
void trans_reg_to_cmdq_format(struct cmdq_s *cmdq_ctx, struct vc_vepu_reg_s *reg,
	struct vc_table_reg_s *tbl, int dpb_cnt, int ref_cnt);
int hal_proc_overflow_bs (struct stream_overflow_s *bs_ovf_ctx, int bs_len,
	struct hal_enc_task_s *task, struct VC_MM_C *mm_reg);
#endif /*__HAL_VEPU_COMMON_H__*/
