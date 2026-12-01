/*
 * Pure register read/write layer. Every function takes uintptr_t reg_base
 * (per-core register window). No data caching, no complex logic.
 */

#include "vpss_debug.h"
#include "vpss_reg.h"
#include "vpss_reg_addr.h"
#include "osal.h"
#include "cmdq.h"

#undef BIT
#define BIT(nr)      ((1U) << (nr))

/* cmdq engine register offsets (mirror sys/chip/cv190x/cmdq.c) */
#define REG_CMDQ_INT_EVENT	0x00
#define REG_CMDQ_INT_EN		0x04
#define REG_CMDQ_DMA_ADDR_L	0x08
#define REG_CMDQ_DMA_ADDR_H	0x0C
#define REG_CMDQ_DMA_CNT	0x10
#define REG_CMDQ_DMA_CONFIG	0x14
#define REG_CMDQ_DMA_PARA	0x18
#define REG_CMDQ_JOB_CTL	0x1C
#define REG_CMDQ_STATUS		0x20
#define REG_CMDQ_APB_PARA	0x24
#define REG_CMDQ_DEBUG		0x28
#define REG_CMDQ_DUMMY		0x3c

/****************************************************************************
 * Initial info
 ****************************************************************************/
#define DEFINE_CSC_COEF0(a, b, c) \
		.coef[0][0] = a, .coef[0][1] = b, .coef[0][2] = c,
#define DEFINE_CSC_COEF1(a, b, c) \
		.coef[1][0] = a, .coef[1][1] = b, .coef[1][2] = c,
#define DEFINE_CSC_COEF2(a, b, c) \
		.coef[2][0] = a, .coef[2][1] = b, .coef[2][2] = c,

static struct sclr_csc_matrix csc_mtrx[SCL_CSC_MAX] = {
	// none
	{
		DEFINE_CSC_COEF0(BIT(10),	0,		0)
		DEFINE_CSC_COEF1(0,		BIT(10),	0)
		DEFINE_CSC_COEF2(0,		0,		BIT(10))
		.sub[0] = 0,   .sub[1] = 0,   .sub[2] = 0,
		.add[0] = 0,   .add[1] = 0,   .add[2] = 0
	},
	// yuv2rgb
	// 601 Limited
	//  R = Y               + 1.402* Pr     //
	//  G = Y - 0.344 * Pb  - 0.792* Pr         //
	//  B = Y + 1.772 * Pb                          //
	{
		DEFINE_CSC_COEF0(BIT(10),	0,		1436)
		DEFINE_CSC_COEF1(BIT(10),	BIT(13) | 352,	BIT(13) | 731)
		DEFINE_CSC_COEF2(BIT(10),	1815,		0)
		.sub[0] = 0,   .sub[1] = 128, .sub[2] = 128,
		.add[0] = 0,   .add[1] = 0,   .add[2] = 0
	},
	// 601 Full
	//  R = 1.164 *(Y - 16)                     + 1.596 *(Cr - 128)                     //
	//  G = 1.164 *(Y - 16) - 0.392 *(Cb - 128) - 0.812 *(Cr - 128) //
	//  B = 1.164 *(Y - 16) + 2.016 *(Cb - 128)                     //
	{
		DEFINE_CSC_COEF0(1192,	0,		1634)
		DEFINE_CSC_COEF1(1192,	BIT(13) | 401,	BIT(13) | 833)
		DEFINE_CSC_COEF2(1192,	2065,		0)
		.sub[0] = 16,  .sub[1] = 128, .sub[2] = 128,
		.add[0] = 0,   .add[1] = 0,   .add[2] = 0
	},
	// 709 Limited
	// R = Y                   + 1.540(Cr – 128)
	// G = Y - 0.183(Cb – 128) – 0.459(Cr – 128)
	// B = Y + 1.816(Cb – 128)
	{
		DEFINE_CSC_COEF0(BIT(10),	0,		1577)
		DEFINE_CSC_COEF1(BIT(10),	BIT(13) | 187,	BIT(13) | 470)
		DEFINE_CSC_COEF2(BIT(10),	1860,		0)
		.sub[0] = 0,   .sub[1] = 128, .sub[2] = 128,
		.add[0] = 0,   .add[1] = 0,   .add[2] = 0
	},
	// 709 Full
	//  R = 1.164 *(Y - 16)                     + 1.792 *(Cr - 128)                     //
	//  G = 1.164 *(Y - 16) - 0.213 *(Cb - 128) - 0.534 *(Cr - 128) //
	//  B = 1.164 *(Y - 16) + 2.114 *(Cb - 128)                     //
	{
		DEFINE_CSC_COEF0(1192,	0,		1836)
		DEFINE_CSC_COEF1(1192,	BIT(13) | 218,	BIT(13) | 547)
		DEFINE_CSC_COEF2(1192,	2166,		0)
		.sub[0] = 16,  .sub[1] = 128, .sub[2] = 128,
		.add[0] = 0,   .add[1] = 0,   .add[2] = 0
	},
	// rgb2yuv
	// 601 Limited
	//  Y = 0.299 * R + 0.587 * G + 0.114 * B       //
	// Pb =-0.169 * R - 0.331 * G + 0.500 * B		//
	// Pr = 0.500 * R - 0.419 * G - 0.081 * B       //
	{
		DEFINE_CSC_COEF0(306,		601,		117)
		DEFINE_CSC_COEF1(BIT(13)|173,	BIT(13)|339,	512)
		DEFINE_CSC_COEF2(512,		BIT(13)|429,	BIT(13)|83)
		.sub[0] = 0,   .sub[1] = 0,   .sub[2] = 0,
		.add[0] = 0,   .add[1] = 128, .add[2] = 128
	},
	// 601 Full
	//	Y = 16	+ 0.257 * R + 0.504 * g + 0.098 * b //
	// Cb = 128 - 0.148 * R - 0.291 * g + 0.439 * b //
	// Cr = 128 + 0.439 * R - 0.368 * g - 0.071 * b //
	{
		DEFINE_CSC_COEF0(263,		516,		100)
		DEFINE_CSC_COEF1(BIT(13)|152,	BIT(13)|298,	450)
		DEFINE_CSC_COEF2(450,		BIT(13)|377,	BIT(13)|73)
		.sub[0] = 0,   .sub[1] = 0,   .sub[2] = 0,
		.add[0] = 16,  .add[1] = 128, .add[2] = 128
	},
	// 709 Limited
	//   Y =       0.2126   0.7152   0.0722
	//  Cb = 128 - 0.1146  -0.3854   0.5000
	//  Cr = 128 + 0.5000  -0.4542  -0.0468
	{
		DEFINE_CSC_COEF0(218,		732,		74)
		DEFINE_CSC_COEF1(BIT(13)|117,	BIT(13)|395,	512)
		DEFINE_CSC_COEF2(512,		BIT(13)|465,	BIT(13)|48)
		.sub[0] = 0,   .sub[1] = 0,   .sub[2] = 0,
		.add[0] = 0,   .add[1] = 128, .add[2] = 128
	},
	// 709 Full
	//  Y = 16  + 0.183 * R + 0.614 * g + 0.062 * b //
	// Cb = 128 - 0.101 * R - 0.339 * g + 0.439 * b //
	// Cr = 128 + 0.439 * R - 0.399 * g - 0.040 * b //
	{
		DEFINE_CSC_COEF0(187,		629,		63)
		DEFINE_CSC_COEF1(BIT(13)|103,	BIT(13)|347,	450)
		DEFINE_CSC_COEF2(450,		BIT(13)|408,	BIT(13)|41)
		.sub[0] = 0,   .sub[1] = 0,   .sub[2] = 0,
		.add[0] = 16,  .add[1] = 128, .add[2] = 128
	},
	{
		DEFINE_CSC_COEF0(BIT(12),	0,		0)
		DEFINE_CSC_COEF1(0,		BIT(12),	0)
		DEFINE_CSC_COEF2(0,		0,		BIT(12))
		.sub[0] = 0,   .sub[1] = 0,   .sub[2] = 0,
		.add[0] = 0,   .add[1] = 0,   .add[2] = 0
	},
};

static int scl_coef_bicubic[128][4] = {
	{-4,	1024,	4,	0},
	{-8,	1024,	8,	0},
	{-12,	1024,	12, 0},
	{-16,	1024,	16, 0},
	{-19,	1023,	20, 0},
	{-23,	1023,	25, -1},
	{-26,	1022,	29, -1},
	{-30,	1022,	33, -1},
	{-34,	1022,	37, -1},
	{-37,	1021,	42, -2},
	{-40,	1020,	46, -2},
	{-44,	1020,	50, -2},
	{-47,	1019,	55, -3},
	{-50,	1018,	59, -3},
	{-53,	1017,	63, -3},
	{-56,	1016,	68, -4},
	{-59,	1015,	72, -4},
	{-62,	1014,	77, -5},
	{-65,	1013,	81, -5},
	{-68,	1012,	86, -6},
	{-71,	1011,	90, -6},
	{-74,	1010,	95, -7},
	{-76,	1008,	100,	-8},
	{-79,	1007,	104,	-8},
	{-81,	1005,	109,	-9},
	{-84,	1004,	113,	-9},
	{-86,	1002,	118,	-10},
	{-89,	1001,	123,	-11},
	{-91,	999,	128,	-12},
	{-94,	998,	132,	-12},
	{-96,	996,	137,	-13},
	{-98,	994,	142,	-14},
	{-100,	992,	147,	-15},
	{-102,	990,	152,	-16},
	{-104,	988,	157,	-17},
	{-106,	986,	161,	-17},
	{-108,	984,	166,	-18},
	{-110,	982,	171,	-19},
	{-112,	980,	176,	-20},
	{-114,	978,	181,	-21},
	{-116,	976,	186,	-22},
	{-117,	973,	191,	-23},
	{-119,	971,	196,	-24},
	{-121,	969,	201,	-25},
	{-122,	966,	206,	-26},
	{-124,	964,	211,	-27},
	{-125,	961,	216,	-28},
	{-127,	959,	221,	-29},
	{-128,	956,	226,	-30},
	{-130,	954,	231,	-31},
	{-131,	951,	237,	-33},
	{-132,	948,	242,	-34},
	{-133,	945,	247,	-35},
	{-134,	942,	252,	-36},
	{-136,	940,	257,	-37},
	{-137,	937,	262,	-38},
	{-138,	934,	267,	-39},
	{-139,	931,	273,	-41},
	{-140,	928,	278,	-42},
	{-141,	925,	283,	-43},
	{-142,	922,	288,	-44},
	{-142,	918,	294,	-46},
	{-143,	915,	299,	-47},
	{-144,	912,	304,	-48},
	{-145,	909,	309,	-49},
	{-145,	905,	315,	-51},
	{-146,	902,	320,	-52},
	{-147,	899,	325,	-53},
	{-147,	895,	330,	-54},
	{-148,	892,	336,	-56},
	{-148,	888,	341,	-57},
	{-149,	885,	346,	-58},
	{-149,	881,	352,	-60},
	{-150,	878,	357,	-61},
	{-150,	874,	362,	-62},
	{-150,	870,	367,	-63},
	{-151,	867,	373,	-65},
	{-151,	863,	378,	-66},
	{-151,	859,	383,	-67},
	{-151,	855,	389,	-69},
	{-151,	851,	394,	-70},
	{-152,	848,	399,	-71},
	{-152,	844,	405,	-73},
	{-152,	840,	410,	-74},
	{-152,	836,	415,	-75},
	{-152,	832,	421,	-77},
	{-152,	828,	426,	-78},
	{-152,	824,	431,	-79},
	{-151,	819,	437,	-81},
	{-151,	815,	442,	-82},
	{-151,	811,	447,	-83},
	{-151,	807,	453,	-85},
	{-151,	803,	458,	-86},
	{-151,	799,	463,	-87},
	{-150,	794,	469,	-89},
	{-150,	790,	474,	-90},
	{-150,	786,	479,	-91},
	{-149,	781,	485,	-93},
	{-149,	777,	490,	-94},
	{-149,	773,	495,	-95},
	{-148,	768,	501,	-97},
	{-148,	764,	506,	-98},
	{-147,	759,	511,	-99},
	{-147,	755,	516,	-100},
	{-146,	750,	522,	-102},
	{-146,	746,	527,	-103},
	{-145,	741,	532,	-104},
	{-144,	736,	537,	-105},
	{-144,	732,	543,	-107},
	{-143,	727,	548,	-108},
	{-142,	722,	553,	-109},
	{-142,	718,	558,	-110},
	{-141,	713,	563,	-111},
	{-140,	708,	569,	-113},
	{-140,	704,	574,	-114},
	{-139,	699,	579,	-115},
	{-138,	694,	584,	-116},
	{-137,	689,	589,	-117},
	{-136,	684,	594,	-118},
	{-135,	679,	600,	-120},
	{-135,	675,	605,	-121},
	{-134,	670,	610,	-122},
	{-133,	665,	615,	-123},
	{-132,	660,	620,	-124},
	{-131,	655,	625,	-125},
	{-130,	650,	630,	-126},
	{-129,	645,	635,	-127},
	{-128,	640,	640,	-128},
};

static int scl_coef_bicubic_opencv[128][4] = {
	{-3, 1024, 3, 0},
	{-6, 1024, 6, 0},
	{-9, 1024, 9, 0},
	{-12, 1023, 12, 0},
	{-14, 1023, 16, 0},
	{-17, 1023, 19, 0},
	{-20, 1022, 22, -1},
	{-23, 1022, 25, -1},
	{-25, 1021, 29, -1},
	{-28, 1021, 32, -1},
	{-30, 1020, 36, -1},
	{-33, 1019, 39, -2},
	{-35, 1018, 43, -2},
	{-38, 1017, 46, -2},
	{-40, 1016, 50, -2},
	{-42, 1015, 54, -3},
	{-44, 1014, 57, -3},
	{-47, 1013, 61, -4},
	{-49, 1012, 65, -4},
	{-51, 1011, 69, -4},
	{-53, 1009, 73, -5},
	{-55, 1008, 77, -5},
	{-57, 1006, 80, -6},
	{-59, 1005, 84, -6},
	{-61, 1003, 88, -7},
	{-63, 1002, 93, -7},
	{-65, 1000, 97, -8},
	{-67, 998, 101, -8},
	{-68, 996, 105, -9},
	{-70, 994, 109, -9},
	{-72, 992, 113, -10},
	{-74, 990, 118, -10},
	{-75, 988, 122, -11},
	{-77, 986, 126, -12},
	{-78, 984, 130, -12},
	{-80, 982, 135, -13},
	{-81, 980, 139, -14},
	{-83, 977, 144, -14},
	{-84, 975, 148, -15},
	{-85, 973, 153, -16},
	{-87, 970, 157, -17},
	{-88, 968, 162, -17},
	{-89, 965, 166, -18},
	{-91, 962, 171, -19},
	{-92, 960, 176, -20},
	{-93, 957, 180, -20},
	{-94, 954, 185, -21},
	{-95, 951, 190, -22},
	{-96, 949, 194, -23},
	{-97, 946, 199, -24},
	{-98, 943, 204, -24},
	{-99, 940, 209, -25},
	{-100, 937, 213, -26},
	{-101, 933, 218, -27},
	{-102, 930, 223, -28},
	{-103, 927, 228, -29},
	{-103, 924, 233, -30},
	{-104, 921, 238, -30},
	{-105, 917, 243, -31},
	{-106, 914, 248, -32},
	{-106, 911, 253, -33},
	{-107, 907, 258, -34},
	{-107, 904, 263, -35},
	{-108, 900, 268, -36},
	{-109, 896, 273, -37},
	{-109, 893, 278, -38},
	{-110, 889, 283, -39},
	{-110, 885, 288, -40},
	{-110, 882, 294, -41},
	{-111, 878, 299, -42},
	{-111, 874, 304, -43},
	{-112, 870, 309, -44},
	{-112, 866, 314, -45},
	{-112, 862, 319, -46},
	{-112, 858, 325, -47},
	{-113, 854, 330, -48},
	{-113, 850, 335, -49},
	{-113, 846, 340, -50},
	{-113, 842, 346, -51},
	{-113, 838, 351, -52},
	{-114, 834, 356, -53},
	{-114, 830, 362, -54},
	{-114, 825, 367, -55},
	{-114, 821, 372, -56},
	{-114, 817, 377, -57},
	{-114, 813, 383, -58},
	{-114, 808, 388, -59},
	{-114, 804, 394, -60},
	{-114, 799, 399, -61},
	{-114, 795, 404, -62},
	{-113, 790, 410, -63},
	{-113, 786, 415, -64},
	{-113, 781, 420, -65},
	{-113, 777, 426, -66},
	{-113, 772, 431, -67},
	{-112, 768, 436, -68},
	{-112, 763, 442, -68},
	{-112, 758, 447, -69},
	{-112, 753, 453, -70},
	{-111, 749, 458, -71},
	{-111, 744, 463, -72},
	{-111, 739, 469, -73},
	{-110, 734, 474, -74},
	{-110, 730, 480, -75},
	{-110, 725, 485, -76},
	{-109, 720, 490, -77},
	{-109, 715, 496, -78},
	{-108, 710, 501, -79},
	{-108, 705, 507, -80},
	{-107, 700, 512, -81},
	{-107, 695, 517, -82},
	{-106, 690, 523, -83},
	{-106, 685, 528, -84},
	{-105, 680, 534, -84},
	{-105, 675, 539, -85},
	{-104, 670, 544, -86},
	{-103, 665, 550, -87},
	{-103, 660, 555, -88},
	{-102, 655, 560, -89},
	{-102, 650, 566, -90},
	{-101, 644, 571, -90},
	{-100, 639, 576, -91},
	{-100, 634, 582, -92},
	{-99, 629, 587, -93},
	{-98, 624, 592, -94},
	{-97, 618, 597, -94},
	{-97, 613, 603, -95},
	{-96, 608, 608, -96},
};

/****************************************************************************
 * Interfaces
 ****************************************************************************/
/**
 * sclr_reg_force_up - trigger reg update by sw.
 *
 */
void sclr_reg_force_up(uintptr_t reg_base)
{
	osal_io_write_mask(reg_base + REG_SCL_TOP_SHD, BIT(0), BIT(0));
}

/**
 * sclr_top_set_cfg - set scl-top's configurations.
 *
 * @param cfg: scl-top's settings.
 */
void sclr_top_set_cfg(uintptr_t reg_base, bool sc_enable)
{
	union sclr_top_cfg_01 cfg_01;
	u8 qos_en = 0;

	cfg_01.raw = 0;
	cfg_01.b.sc_enable = sc_enable;
	cfg_01.b.sc_debug_en = 1;
	qos_en = BIT(2); //img_in
	if (sc_enable)
		qos_en |= BIT(4);

	cfg_01.b.qos_en = qos_en;
	osal_io_write(reg_base + REG_SCL_TOP_CFG1, cfg_01.raw);
	sclr_top_reg_done(reg_base);
}

/**
 * sclr_rt_set_cfg - configure sc's channels real-time.
 *
 * @param cfg: sc's channels real-time settings.
 */
void sclr_rt_set_cfg(uintptr_t reg_base, union sclr_rt_cfg cfg)
{
	osal_io_write(reg_base + REG_SCL_TOP_AXI, cfg.raw);
}

union sclr_rt_cfg sclr_rt_get_cfg(uintptr_t reg_base)
{
	union sclr_rt_cfg cfg;

	cfg.raw = osal_io_read(reg_base + REG_SCL_TOP_AXI);
	return cfg;
}

/**
 * sclr_top_reg_done - to mark all sc-reg valid for update.
 *
 */
void sclr_top_reg_done(uintptr_t reg_base)
{
	osal_io_write_mask(reg_base + REG_SCL_TOP_CFG0, BIT(31), BIT(31));
	osal_io_write_mask(reg_base + REG_SCL_IMG_CFG, BIT(31), BIT(31));
	osal_io_write_mask(reg_base + REG_SCL_CFG, BIT(31), BIT(31)); // clk apb enable

	osal_io_write_mask(reg_base + REG_SCL_TOP_CFG0, BIT(0), BIT(0));
}

u8 sclr_top_pg_late_get_bus(uintptr_t reg_base)
{
	return (osal_io_read(reg_base + REG_SCL_TOP_PG) >> 8) & 0xff;
}

void sclr_top_pg_late_clr(uintptr_t reg_base)
{
	osal_io_write_mask(reg_base + REG_SCL_TOP_PG, 0x0f0000, 0x80000);
}

void sclr_top_set_sb(uintptr_t reg_base, struct sclr_top_sb_cfg *cfg)
{
	osal_io_write(reg_base + REG_SCL_TOP_SB_CBAR, cfg->ctrl.raw);
}

void sclr_top_set_src_share(uintptr_t reg_base, bool is_share)
{
	u32 val = is_share ? 0x1 : 0x0;

	osal_io_write(reg_base + REG_SCL_TOP_SRC_SHARE, val);
}

/**
 * sclr_update_coef - setup sclr's scaling coef
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 */
void sclr_update_coef(uintptr_t reg_base, enum sclr_algorithm coef)
{
	u8 i = 0;
	u32 old_coef = osal_io_read(reg_base + REG_SCL_TOP_DUMMY);

	if (old_coef == coef)
		return;

	if (coef == SCL_COEF_BICUBIC) {
		for (i = 0; i < 128; ++i) {
			osal_io_write(reg_base + REG_SCL_COEF1,
				(scl_coef_bicubic[i][1] << 16) |
				(scl_coef_bicubic[i][0] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF2,
				(scl_coef_bicubic[i][3] << 16) |
				(scl_coef_bicubic[i][2] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF0, (0x5 << 8) | i);
		}
	} else if (coef == SCL_COEF_NEAREST) {
		int nearest_coef[4] = {0, 1024, 0, 0};

		for (i = 0; i < 128; ++i) {
			osal_io_write(reg_base + REG_SCL_COEF1,
				   (nearest_coef[1] << 16) |
				   (nearest_coef[0] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF2,
				   (nearest_coef[3] << 16) |
				   (nearest_coef[2] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF0, (0x5 << 8) | i);
		}
	} else if (coef == SCL_COEF_BILINEAR) {
		int bilinear_coef[4] = {0, 1024, 0, 0};

		for (i = 0; i < 128; ++i) {
			bilinear_coef[1] -= 4;
			bilinear_coef[2] += 4;

			osal_io_write(reg_base + REG_SCL_COEF1,
				   (bilinear_coef[1] << 16) |
				   (bilinear_coef[0] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF2,
				   (bilinear_coef[3] << 16) |
				   (bilinear_coef[2] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF0, (0x5 << 8) | i);
		}
	} else if (coef == SCL_COEF_BICUBIC_OPENCV) {
		for (i = 0; i < 128; ++i) {
			osal_io_write(reg_base + REG_SCL_COEF1,
				(scl_coef_bicubic_opencv[i][1] << 16) |
				(scl_coef_bicubic_opencv[i][0] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF2,
				(scl_coef_bicubic_opencv[i][3] << 16) |
				(scl_coef_bicubic_opencv[i][2] & 0x0fff));
			osal_io_write(reg_base + REG_SCL_COEF0, (0x5 << 8) | i);
		}
	}

	osal_io_write(reg_base + REG_SCL_TOP_DUMMY, coef);
	TRACE_VPSS(DBG_DEBUG, "vpss reg_base(%lx) update coef(%d).\n", reg_base, coef);
}

void sclr_invalid_coef(uintptr_t reg_base)
{
	osal_io_write(reg_base + REG_SCL_TOP_DUMMY, 0xffff);
}

/**
 * sclr_set_bypass - set scl's configurations.
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param sc_bypass: if bypass scaling-engine.
 * @param gop_bypass: if bypass gop-engine.
 * @param cir_bypass: if bypass circle-engine.
 * @param odma_bypass: if bypass odma-engine.
 */
void sclr_set_bypass(uintptr_t reg_base, bool sc_bypass, bool gop_bypass,
		  bool cir_bypass, bool odma_bypass)
{
	union sclr_wrap_reg0 wrap_reg0;
	union sclr_wrap_reg0 mask;

	mask.raw = 0;
	mask.sc_bypass = 1;
	mask.gop_bypass = 1;
	mask.cir_bypass = 1;
	mask.odma_bypass = 1;

	wrap_reg0.raw = 0;
	wrap_reg0.sc_bypass = sc_bypass;
	wrap_reg0.gop_bypass = gop_bypass;
	wrap_reg0.cir_bypass = cir_bypass;
	wrap_reg0.odma_bypass = odma_bypass;

	osal_io_write_mask(reg_base + REG_SCL_CFG, mask.raw, wrap_reg0.raw);
}

/**
 * sclr_reg_shadow_sel - control the read reg-bank.
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param read_shadow: true(shadow); false(working)
 */
void sclr_reg_shadow_sel(uintptr_t reg_base, bool read_shadow)
{
	osal_io_write(reg_base + REG_SCL_SHD, (read_shadow ? 0x0 : 0x2));
}

struct sclr_status sclr_get_status(uintptr_t reg_base)
{
	struct sclr_status status;

	u32 tmp = osal_io_read(reg_base + REG_SCL_STATUS);

	osal_memcpy(&status, &tmp, sizeof(status));

	return status;
}

/**
 * sclr_set_input_size - update scl's input-size.
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param src_rect: size of input-src
 */
void sclr_set_input_size(uintptr_t reg_base, struct sclr_size src_rect)
{
	osal_io_write(reg_base + REG_SCL_SRC_SIZE,
		   ((src_rect.h - 1) << 16) | (src_rect.w - 1));
}

/**
 * sclr_set_crop - update scl's crop-size/position.
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param crop_rect: to specify pos/size of crop
 */
void sclr_set_crop(uintptr_t reg_base, struct sclr_rect crop_rect)
{
	osal_io_write(reg_base + REG_SCL_CROP_OFFSET,
		   (crop_rect.y << 16) | crop_rect.x);
	osal_io_write(reg_base + REG_SCL_CROP_SIZE,
		   ((crop_rect.h - 1) << 16) | (crop_rect.w - 1));
}

/**
 * sclr_set_output_size - update scl's output-size.
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param src_rect: size of output-src
 */
void sclr_set_output_size(uintptr_t reg_base, struct sclr_size size)
{
	osal_io_write(reg_base + REG_SCL_OUT_SIZE,
		   ((size.h - 1) << 16) | (size.w - 1));
}

void sclr_set_scale_mir(uintptr_t reg_base, bool h_enable, bool v_enable)
{
	u32 tmp = 0;

	if (h_enable)
		tmp |= BIT(0);
	if (v_enable)
		tmp |= BIT(1);

	// enable cb_mode of scaling, since it only works on fac > 4
	osal_io_write_mask(reg_base + REG_SCL_SC_CFG, 0x3, tmp);
}

void sclr_set_scale_fac(uintptr_t reg_base, u32 h_fac, u32 v_fac)
{
	osal_io_write_mask(reg_base + REG_SCL_SC_H_CFG, 0x7fffffff, h_fac);
	osal_io_write_mask(reg_base + REG_SCL_SC_V_CFG, 0x7fffffff, v_fac);
}

/**
 * sclr_set_scale_phase - Used in tile mode to decide the phase of first data in scaling.
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param h_ph: initial horizontal phase
 * @param v_ph: initial vertical phase
 */
void sclr_set_scale_phase(uintptr_t reg_base, u32 h_ph, u32 v_ph)
{
	osal_io_write(reg_base + REG_SCL_SC_H_INI_PH, h_ph);
	osal_io_write(reg_base + REG_SCL_SC_V_INI_PH, v_ph);
}

/**
 * sclr_set_scale_h_phase - Set initial horizontal phase for per-tile scaling.
 * Used by tile_set_cfg to adjust phase continuity across horizontal tiles.
 */
void sclr_set_scale_h_phase(uintptr_t reg_base, u32 h_ph)
{
	osal_io_write(reg_base + REG_SCL_SC_H_INI_PH, h_ph);
}

/**
 * sclr_set_scale_v_phase - Set initial vertical phase for per-tile scaling.
 * Used by tile_set_cfg to adjust phase continuity across vertical tiles.
 */
void sclr_set_scale_v_phase(uintptr_t reg_base, u32 v_ph)
{
	osal_io_write(reg_base + REG_SCL_SC_V_INI_PH, v_ph);
}


/**
 * sclr_set_cb_mode - control sclr's scaling coef.
 *
 * @param inst: 0~2
 * @param cb_enable: cb mode or not. cb only work if scaling smaller than 1/4.
 *					 In cb mode, use it's own coeff rather than ones update by sclr_update_coef().
 */
void sclr_set_cb_mode(uintptr_t reg_base, bool cb_enable)
{
	u32 tmp = 0;
	u32 mask = BIT(4);

	tmp = cb_enable ? BIT(4) : 0x0;
	// enable cb_mode of scaling, since it only works on fac > 4
	osal_io_write_mask(reg_base + REG_SCL_SC_CFG, mask, tmp);
}

void sclr_set_resize_cfg(uintptr_t reg_base, union sclr_resize_cfg resize_cfg)
{
	osal_io_write(reg_base + REG_SCL_SC_CFG, resize_cfg.raw);
}

union sclr_intr sclr_get_intr_mask(uintptr_t reg_base)
{
	union sclr_intr intr_mask;

	intr_mask.raw = osal_io_read(reg_base + REG_SCL_TOP_INTR_MASK);
	return intr_mask;
}

/**
 * sclr_set_intr_mask - sclr's interrupt mask. Only enable ones will be
 *			integrated to vip_subsys.  check 'union sclr_intr'
 *			for each bit mask.
 *
 * @param intr_mask: On/Off ctrl of the interrupt.
 */
void sclr_set_intr_mask(uintptr_t reg_base, union sclr_intr intr_mask)
{
	osal_io_write(reg_base + REG_SCL_TOP_INTR_MASK, intr_mask.raw);
}

/**
 * sclr_intr_ctrl - sclr's interrupt on(1)/off(0)
 *					check 'union sclr_intr' for each bit mask
 *
 * @param intr_mask: On/Off ctrl of the interrupt.
 */
void sclr_intr_ctrl(uintptr_t reg_base, union sclr_intr intr_mask)
{
	osal_io_write(reg_base + REG_SCL_TOP_INTR_ENABLE, intr_mask.raw);
}

/**
 * sclr_intr_clr - clear sclr's interrupt
 *				   check 'union sclr_intr' for each bit mask
 *
 * @param intr_mask: On/Off ctrl of the interrupt.
 */
void sclr_intr_clr(uintptr_t reg_base, union sclr_intr intr_mask)
{
	osal_io_write(reg_base + REG_SCL_TOP_INTR_STATUS, intr_mask.raw);
}

/**
 * sclr_intr_status - sclr's interrupt status
 *					  check 'union sclr_intr' for each bit mask
 *
 * @return: The interrupt's status
 */
union sclr_intr sclr_intr_status(uintptr_t reg_base)
{
	union sclr_intr status;

	status.raw = (osal_io_read(reg_base + REG_SCL_TOP_INTR_STATUS) & 0xffffffff);
	return status;
}

/****************************************************************************
 * SCALER IMG
 ****************************************************************************/
/**
 * sclr_img_set_cfg - set img's configurations.
 *
 * @param img_inst: (0~1), the instance of img-in which want to be configured.
 * @param cfg: img's settings.
 */
void sclr_img_set_cfg(uintptr_t reg_base, struct sclr_img_cfg *cfg)
{
	enum sclr_format in_fmt = cfg->fmt;
	bool csc_en = (cfg->csc == SCL_CSC_NONE) ? false : true;

	osal_io_write(reg_base + REG_SCL_IMG_CFG,
		   (csc_en << 12) | (cfg->burst << 8) |
		   (in_fmt << 4) | cfg->src);

	osal_io_write_mask(reg_base + REG_SCL_IMG_FIFO_THR, 0xff00ff, ((cfg->fifo_c) << 16 | (cfg->fifo_y)));
	osal_io_write_mask(reg_base + REG_SCL_IMG_OUTSTANDING, 0xf, cfg->outstanding);

	sclr_img_set_mem(reg_base, &cfg->mem);

	if (cfg->src == SCL_INPUT_ISP)
		sclr_img_set_trig(reg_base, SCL_IMG_TRIG_SRC_ISP);
	else if (cfg->src == SCL_INPUT_MEM)
		sclr_img_set_trig(reg_base, SCL_IMG_TRIG_SRC_SW);
	else if (cfg->src == SCL_INPUT_SHARE)
		sclr_img_set_trig(reg_base, SCL_IMG_TRIG_SRC_ISP);

	if (cfg->csc == SCL_CSC_NONE) {
		sclr_img_csc_en(reg_base, false);
	} else {
		sclr_img_csc_en(reg_base, true);
		sclr_img_set_csc(reg_base, &csc_mtrx[cfg->csc]);
	}

	sclr_img_dup2fancy_bypass(reg_base, cfg->dup2fancy_enable);
}

/**
 * sclr_img_set_trig - set img's src of job_start.
 *
 * @param inst: (0~1), the instance of img-in which want to be configured.
 * @param trig_src: img's src of job_start.
 */
void sclr_img_set_trig(uintptr_t reg_base, enum sclr_img_trig_src trig_src)
{
	u32 mask = BIT(13) | BIT(9);
	u32 val = 0;

	switch (trig_src) {
	case SCL_IMG_TRIG_SRC_SW:
		break;
	case SCL_IMG_TRIG_SRC_DISP:
		val = BIT(9);
		break;
	case SCL_IMG_TRIG_SRC_ISP:
		val = BIT(13);
		break;
	default:
		return;
	}
	osal_io_write_mask(reg_base + REG_SCL_TOP_IMG_CTRL, mask, val);
}


/**
 * sclr_img_reg_shadow_sel - control scl_img's the read reg-bank.
 *
 * @param read_shadow: true(shadow); false(working)
 */
void sclr_img_reg_shadow_sel(uintptr_t reg_base, bool read_shadow)
{
	osal_io_write(reg_base + REG_SCL_IMG_SHD, (read_shadow ? 0x0 : 0x4));
}

/**
 * sclr_img_reg_shadow_mask - reg won't be update by sw/hw until unmask.
 *
 * @param mask: true(mask); false(unmask)
 * @return: mask status before this modification.
 */
bool sclr_img_reg_shadow_mask(uintptr_t reg_base, bool mask)
{
	bool is_masked = (osal_io_read(reg_base + REG_SCL_IMG_SHD) & BIT(1));

	if (is_masked != mask)
		osal_io_write_mask(reg_base + REG_SCL_IMG_SHD, BIT(1),
				(mask ? 0x0 : BIT(1)));

	return is_masked;
}

void sclr_img_reset(uintptr_t reg_base)
{
	osal_io_write(reg_base + REG_SCL_IMG_DBG, 0xfffff); // img reset
}

void sclr_img_start(uintptr_t reg_base)
{
	osal_io_write_mask(reg_base + REG_SCL_TOP_IMG_CTRL, BIT(1), BIT(1)); // sc start
}

void sclr_img_slave_ready(uintptr_t reg_base)
{
	sclr_reg_force_up(reg_base);
}

//work-around
void sclr_img_set_src_mem(uintptr_t reg_base)
{
	osal_io_write_mask(reg_base + REG_SCL_IMG_CFG, 0x3, 0x3);
	sclr_reg_force_up(reg_base);
}

/**
 * sclr_img_set_fmt - set scl_img's input data format
 *
 * @param inst: 0~1
 * @param fmt: scl_img's input format
 */
void sclr_img_set_fmt(uintptr_t reg_base, enum sclr_format fmt)
{
	osal_io_write_mask(reg_base + REG_SCL_IMG_CFG, 0x000000f0, fmt << 4);
}

/**
 * sclr_img_set_mem - setup img's mem settings. Only work if img from mem.
 *
 * @param mem: mem settings for img
 */
void sclr_img_set_mem(uintptr_t reg_base, struct sclr_mem *mem)
{
	osal_io_write(reg_base + REG_SCL_IMG_OFFSET,
		   (mem->start_y << 16) | mem->start_x);
	osal_io_write(reg_base + REG_SCL_IMG_SIZE,
		   ((mem->height - 1) << 16) | (mem->width - 1));
	osal_io_write(reg_base + REG_SCL_IMG_PITCH_Y, mem->pitch_y);
	osal_io_write(reg_base + REG_SCL_IMG_PITCH_C, mem->pitch_c);

	sclr_img_set_addr(reg_base, mem->addr0, mem->addr1, mem->addr2);
}

/**
 * sclr_img_set_addr - setup img's mem address. Only work if img from mem.
 *
 * @param addr0: address of planar0
 * @param addr1: address of planar1
 * @param addr2: address of planar2
 */
void sclr_img_set_addr(uintptr_t reg_base, u64 addr0, u64 addr1, u64 addr2)
{
	osal_io_write(reg_base + REG_SCL_IMG_ADDR0_L, addr0);
	osal_io_write(reg_base + REG_SCL_IMG_ADDR0_H, addr0 >> 32);
	osal_io_write(reg_base + REG_SCL_IMG_ADDR1_L, addr1);
	osal_io_write(reg_base + REG_SCL_IMG_ADDR1_H, addr1 >> 32);
	osal_io_write(reg_base + REG_SCL_IMG_ADDR2_L, addr2);
	osal_io_write(reg_base + REG_SCL_IMG_ADDR2_H, addr2 >> 32);
}

void sclr_img_csc_en(uintptr_t reg_base, bool enable)
{
	osal_io_write_mask(reg_base + REG_SCL_IMG_CFG, BIT(12),
			enable ? BIT(12) : 0);
}

/**
 * sclr_img_set_csc - configure scl-img's input CSC's coefficient/offset
 *
 * @param inst: (0~1)
 * @param cfg: The settings for CSC
 */
void sclr_img_set_csc(uintptr_t reg_base, struct sclr_csc_matrix *cfg)
{
	osal_io_write(reg_base + REG_SCL_IMG_CSC_COEF0,
		   (cfg->coef[0][1] << 16) | cfg->coef[0][0]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_COEF1,
		   cfg->coef[0][2]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_COEF2,
		   (cfg->coef[1][1] << 16) | cfg->coef[1][0]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_COEF3, cfg->coef[1][2]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_COEF4,
		   (cfg->coef[2][1] << 16) | cfg->coef[2][0]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_COEF5, cfg->coef[2][2]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_SUB,
		   (cfg->sub[2] << 16) | (cfg->sub[1] << 8) | cfg->sub[0]);
	osal_io_write(reg_base + REG_SCL_IMG_CSC_ADD,
		   (cfg->add[2] << 16) | (cfg->add[1] << 8) | cfg->add[0]);
}

union sclr_img_dbg_status sclr_img_get_dbg_status(uintptr_t reg_base, bool clr)
{
	union sclr_img_dbg_status status;

	status.raw = osal_io_read(reg_base + REG_SCL_IMG_DBG);

	if (clr) {
		status.b.err_fwr_clr = 1;
		status.b.err_erd_clr = 1;
		status.b.ip_clr = 1;
		status.b.ip_int_clr = 1;
		osal_io_write(reg_base + REG_SCL_IMG_DBG, status.raw);
	}

	return status;
}

void sclr_img_checksum_en(uintptr_t reg_base, bool enable)
{
	osal_io_write_mask(reg_base + REG_SCL_IMG_CHECKSUM0, BIT(31),
					enable ? BIT(31) : 0);
}

void sclr_img_get_checksum_status(uintptr_t reg_base, struct sclr_img_checksum_status *status)
{
	status->checksum_base.raw = osal_io_read(reg_base + REG_SCL_IMG_CHECKSUM0);
	status->axi_read_data = osal_io_read(reg_base + REG_SCL_IMG_CHECKSUM1);
}

/**
 * sclr_img_dup2fancy_bypass - dup2fancy bypass
 *
 */
void sclr_img_dup2fancy_bypass(uintptr_t reg_base, bool enable)
{
	//default 0: enable dup2fancy   1: disable dup2fancy
	osal_io_write_mask(reg_base + REG_SCL_IMG_DUP2FANCY, BIT(0),
					enable ? 0 : BIT(0));
}

/****************************************************************************
 * SCALER CIRCLE
 ****************************************************************************/
/**
 * sclr_cir_set_cfg - configure scl-circle
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param cfg: cir's settings.
 */
void sclr_cir_set_cfg(uintptr_t reg_base, struct sclr_cir_cfg *cfg)
{
	if (cfg->mode == SCL_CIR_DISABLE) {
		osal_io_write_mask(reg_base + REG_SCL_CFG, 0x20, 0x20);
	} else {
		osal_io_write(reg_base + REG_SCL_CIR_CFG,
			   (cfg->line_width << 8) | cfg->mode);
		osal_io_write(reg_base + REG_SCL_CIR_CENTER_X,
			   cfg->center.x);
		osal_io_write(reg_base + REG_SCL_CIR_CENTER_Y,
			   cfg->center.y);
		osal_io_write(reg_base + REG_SCL_CIR_RADIUS, cfg->radius);
		osal_io_write(reg_base + REG_SCL_CIR_SIZE,
			   ((cfg->rect.h - 1) << 16) | (cfg->rect.w - 1));
		osal_io_write(reg_base + REG_SCL_CIR_OFFSET,
			   (cfg->rect.y << 16) | cfg->rect.x);
		osal_io_write(reg_base + REG_SCL_CIR_COLOR,
			   (cfg->color_b << 16) | (cfg->color_g << 8) |
			   cfg->color_r);

		osal_io_write_mask(reg_base + REG_SCL_CFG, 0x20, 0x00);
	}
}

/****************************************************************************
 * SCALER BORDER
 ****************************************************************************/
/**
 * sclr_border_set_cfg_raw - write border config registers (thin helper).
 */
void sclr_border_set_cfg_raw(uintptr_t reg_base, struct sclr_border_cfg *cfg)
{
	osal_io_write(reg_base + REG_SCL_BORDER_CFG, cfg->cfg.raw);
	osal_io_write(reg_base + REG_SCL_BORDER_OFFSET,
		   (cfg->start.y << 16) | cfg->start.x);
}

/****************************************************************************
 * SCALER VPP BORDER
 ****************************************************************************/
void sclr_border_vpp_set_cfg(uintptr_t reg_base, u8 border_idx, struct sclr_border_vpp_cfg *cfg)
{
	if (cfg->inside_start.x > cfg->inside_end.x || cfg->inside_start.y > cfg->inside_end.y) {
		TRACE_VPSS(DBG_WARN, "[sc] border_idx(%d), inside(%d %d %d %d)\n", border_idx,
				cfg->inside_start.x, cfg->inside_start.y, cfg->inside_end.x, cfg->inside_end.y);
	}
	if (cfg->outside_start.x > cfg->outside_end.x || cfg->outside_start.y > cfg->outside_end.y) {
		TRACE_VPSS(DBG_WARN, "[sc] idx(%d), outside(%d %d %d %d)\n", border_idx,
				cfg->outside_start.x, cfg->outside_start.y, cfg->outside_end.x, cfg->outside_end.y);
	}
	osal_io_write(reg_base + REG_SCL_BORDER_VPP_CFG(border_idx), cfg->cfg.raw);
	osal_io_write(reg_base + REG_SCL_BORDER_VPP_INX(border_idx),
		   (cfg->inside_end.x << 16) | cfg->inside_start.x);
	osal_io_write(reg_base + REG_SCL_BORDER_VPP_INY(border_idx),
		   (cfg->inside_end.y << 16) | cfg->inside_start.y);
	osal_io_write(reg_base + REG_SCL_BORDER_VPP_OUTX(border_idx),
		   (cfg->outside_end.x << 16) | cfg->outside_start.x);
	osal_io_write(reg_base + REG_SCL_BORDER_VPP_OUTY(border_idx),
		   (cfg->outside_end.y << 16) | cfg->outside_start.y);
}

/****************************************************************************
 * SCALER ODMA
 ****************************************************************************/
/**
 * sclr_odma_set_cfg - configure scaler's odma
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param burst: dma's burst length
 * @param fmt: dma's format
 */
void sclr_odma_set_cfg(uintptr_t reg_base, struct sclr_odma_cfg *cfg)
{
	enum sclr_format odma_fmt = cfg->fmt;

	osal_io_write(reg_base + REG_SCL_ODMA_CFG,
		   (cfg->flip << 16) |	(odma_fmt << 8) | cfg->burst | BIT(1));

	sclr_odma_set_mem(reg_base, &cfg->mem);
}


/**
 * sclr_odma_set_fmt - set scl_odma's output data format
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param fmt: scl_odma's output format
 */
void sclr_odma_set_fmt(uintptr_t reg_base, enum sclr_format fmt)
{
	u32 tmp = fmt << 8;

	if (fmt == SCL_FMT_BF16)
		tmp |= BIT(23);
	osal_io_write_mask(reg_base + REG_SCL_ODMA_CFG, 0x0080ff00, tmp);
}

/**
 * sclr_odma_set_mem - setup odma's mem settings.
 *
 * @param mem: mem settings for odma
 */
void sclr_odma_set_mem(uintptr_t reg_base, struct sclr_mem *mem)
{
	osal_io_write(reg_base + REG_SCL_ODMA_OFFSET_X, mem->start_x);
	osal_io_write(reg_base + REG_SCL_ODMA_OFFSET_Y, mem->start_y);
	osal_io_write(reg_base + REG_SCL_ODMA_WIDTH, mem->width - 1);
	osal_io_write(reg_base + REG_SCL_ODMA_HEIGHT, mem->height - 1);
	osal_io_write(reg_base + REG_SCL_ODMA_PITCH_Y, mem->pitch_y);
	osal_io_write(reg_base + REG_SCL_ODMA_PITCH_C, mem->pitch_c);

	sclr_odma_set_addr(reg_base, mem->addr0, mem->addr1, mem->addr2);
}

/**
 * sclr_odma_set_addr - setup odma's mem address.
 *
 * @param addr0: address of planar0
 * @param addr1: address of planar1
 * @param addr2: address of planar2
 */
void sclr_odma_set_addr(uintptr_t reg_base, u64 addr0, u64 addr1, u64 addr2)
{
	osal_io_write(reg_base + REG_SCL_ODMA_ADDR0_L, addr0);
	osal_io_write(reg_base + REG_SCL_ODMA_ADDR0_H, addr0 >> 32);
	osal_io_write(reg_base + REG_SCL_ODMA_ADDR1_L, addr1);
	osal_io_write(reg_base + REG_SCL_ODMA_ADDR1_H, addr1 >> 32);
	osal_io_write(reg_base + REG_SCL_ODMA_ADDR2_L, addr2);
	osal_io_write(reg_base + REG_SCL_ODMA_ADDR2_H, addr2 >> 32);
}

union sclr_odma_dbg_status sclr_odma_get_dbg_status(uintptr_t reg_base)
{
	union sclr_odma_dbg_status status;

	status.raw = osal_io_read(reg_base + REG_SCL_ODMA_DBG);

	return status;
}

void sclr_odma_set_sb(uintptr_t reg_base, struct sclr_odma_sb_cfg *cfg)
{
	osal_io_write(reg_base + REG_SCL_ODMA_SB_CTRL, cfg->sb_cfg.raw);
}

void sclr_odma_get_sb(uintptr_t reg_base, struct sclr_odma_sb_cfg *cfg)
{
	cfg->sb_cfg.raw = osal_io_read(reg_base + REG_SCL_ODMA_SB_CTRL);
}

void sclr_odma_clear_sb(uintptr_t reg_base)
{
	struct sclr_odma_sb_cfg cfg;

	cfg.sb_cfg.raw = 0;
	cfg.sb_cfg.b.sb_set_str = 1;
	cfg.sb_cfg.b.sb_sw_clr = 1;

	osal_io_write(reg_base + REG_SCL_ODMA_SB_CTRL, cfg.sb_cfg.raw);
}

/**
 * sclr_csc_ctrl_write_en - write CSC enable bits
 *
 * @param val: value to write to REG_SCL_CSC_EN (masked to 0x00000fff)
 */
void sclr_csc_ctrl_write_en(uintptr_t reg_base, u32 val)
{
	osal_io_write_mask(reg_base + REG_SCL_CSC_EN, 0x00000fff, val);
}

/**
 * sclr_odma_write_yuv_avg - enable/disable yuv422/420 averaging
 *
 * @param enable: true enables averaging, false disables
 */
void sclr_odma_write_yuv_avg(uintptr_t reg_base, bool enable)
{
	if (enable)
		osal_io_write_mask(reg_base + REG_SCL_ODMA_CFG, 0x300000, BIT(20) | BIT(21));
	else
		osal_io_write_mask(reg_base + REG_SCL_ODMA_CFG, 0x300000, 0);
}

/**
 * sclr_odma_write_datatype - write datatype bits to ODMA config
 *
 * @param datatype: enum mapping to BIT position in REG_SCL_ODMA_CFG
 */
void sclr_odma_write_datatype(uintptr_t reg_base, enum sclr_odma_datatype datatype)
{
	u32 val = 0;

	switch (datatype) {
	case SCL_DATATYPE_BF16:
		val = BIT(23);
		break;
	case SCL_DATATYPE_FP16:
		val = BIT(24);
		break;
	case SCL_DATATYPE_FP32:
		val = BIT(25);
		break;
	case SCL_DATATYPE_INT8:
		val = BIT(26);
		break;
	case SCL_DATATYPE_U8:
		val = BIT(27);
		break;
	default:
		break;
	}

	if (val)
		osal_io_write_mask(reg_base + REG_SCL_ODMA_CFG, 0x0F800000, val);
}

/**
 * sclr_set_csc - configure scl's output CSC's coefficient/offset
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param cfg: The settings for CSC
 */
void sclr_set_csc(uintptr_t reg_base, struct sclr_csc_matrix *cfg)
{
	osal_io_write(reg_base + REG_SCL_CSC_COEF0,
		   (cfg->coef[0][1] << 16) | cfg->coef[0][0]);
	osal_io_write(reg_base + REG_SCL_CSC_COEF1,
		   (cfg->coef[1][0] << 16) | cfg->coef[0][2]);
	osal_io_write(reg_base + REG_SCL_CSC_COEF2,
		   (cfg->coef[1][2] << 16) | cfg->coef[1][1]);
	osal_io_write(reg_base + REG_SCL_CSC_COEF3,
		   (cfg->coef[2][1] << 16) | cfg->coef[2][0]);
	osal_io_write(reg_base + REG_SCL_CSC_COEF4, cfg->coef[2][2]);

	osal_io_write(reg_base + REG_SCL_CSC_OFFSET,
		   (cfg->add[2] << 16) | (cfg->add[1] << 8) | cfg->add[0]);
	osal_io_write(reg_base + REG_SCL_CSC_FRAC0, 0);
	osal_io_write(reg_base + REG_SCL_CSC_FRAC1, 0);
}

/**
 * sclr_set_quant - set quantization by csc module
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param cfg: The settings of quantization
 */
void sclr_set_quant(uintptr_t reg_base, struct sclr_quant_formula *cfg)
{
	osal_io_write(reg_base + REG_SCL_CSC_COEF0, cfg->sc_frac[0]);
	osal_io_write(reg_base + REG_SCL_CSC_COEF1, 0);
	osal_io_write(reg_base + REG_SCL_CSC_COEF2, cfg->sc_frac[1]);
	osal_io_write(reg_base + REG_SCL_CSC_COEF3, 0);
	osal_io_write(reg_base + REG_SCL_CSC_COEF4, cfg->sc_frac[2]);

	osal_io_write(reg_base + REG_SCL_CSC_OFFSET, (cfg->sub[2] << 16) | (cfg->sub[1] << 8) | cfg->sub[0]);
	osal_io_write(reg_base + REG_SCL_CSC_FRAC0, (cfg->sub_frac[1] << 16) | cfg->sub_frac[0]);
	osal_io_write(reg_base + REG_SCL_CSC_FRAC1, cfg->sub_frac[2]);
}

void sclr_set_convert_to(uintptr_t reg_base, struct sclr_convertto_formula *cfg)
{
	osal_io_write_mask(reg_base + REG_SCL_ODMA_CFG, BIT(28), BIT(28));
	osal_io_write(reg_base + REG_SCL_CONVERT_TO_A0, cfg->a_frac[0]);
	osal_io_write(reg_base + REG_SCL_CONVERT_TO_A1, cfg->a_frac[1]);
	osal_io_write(reg_base + REG_SCL_CONVERT_TO_A2, cfg->a_frac[2]);
	osal_io_write(reg_base + REG_SCL_CONVERT_TO_B0, cfg->b_frac[0]);
	osal_io_write(reg_base + REG_SCL_CONVERT_TO_B1, cfg->b_frac[1]);
	osal_io_write(reg_base + REG_SCL_CONVERT_TO_B2, cfg->b_frac[2]);
}

/**
 * sclr_get_csc - get current CSC's coefficient/offset
 *
 * @param inst: (0~3), the instance of scaler which want to be configured.
 * @param cfg: The settings of CSC
 */
void sclr_get_csc(uintptr_t reg_base, struct sclr_csc_matrix *cfg)
{
	u32 tmp;

	tmp = osal_io_read(reg_base + REG_SCL_CSC_COEF0);
	cfg->coef[0][0] = tmp;
	cfg->coef[0][1] = tmp >> 16;
	tmp = osal_io_read(reg_base + REG_SCL_CSC_COEF1);
	cfg->coef[0][2] = tmp;
	cfg->coef[1][0] = tmp >> 16;
	tmp = osal_io_read(reg_base + REG_SCL_CSC_COEF2);
	cfg->coef[1][1] = tmp;
	cfg->coef[1][2] = tmp >> 16;
	tmp = osal_io_read(reg_base + REG_SCL_CSC_COEF3);
	cfg->coef[2][0] = tmp;
	cfg->coef[2][1] = tmp >> 16;
	tmp = osal_io_read(reg_base + REG_SCL_CSC_COEF4);
	cfg->coef[2][2] = tmp;

	tmp = osal_io_read(reg_base + REG_SCL_CSC_OFFSET);
	cfg->add[0] = tmp;
	cfg->add[1] = tmp >> 8;
	cfg->add[2] = tmp >> 16;
	osal_memset(cfg->sub, 0, sizeof(cfg->sub));
}

void sclr_core_checksum_en(uintptr_t reg_base, bool enable)
{
	osal_io_write_mask(reg_base + REG_SCL_CHECKSUM0, BIT(31),
					enable ? BIT(31) : 0);
}

void sclr_core_get_checksum_status(uintptr_t reg_base, struct sclr_core_checksum_status *status)
{
	status->checksum_base.raw = osal_io_read(reg_base + REG_SCL_CHECKSUM0);
	status->axi_read_gop0_data = osal_io_read(reg_base + REG_SCL_CHECKSUM1);
	status->axi_read_gop1_data = osal_io_read(reg_base + REG_SCL_CHECKSUM2);
	status->axi_write_data = osal_io_read(reg_base + REG_SCL_CHECKSUM3);
}

/****************************************************************************
 * SCALER GOP
 ****************************************************************************/
/**
 * sclr_gop_set_cfg - configure gop
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param cfg: gop's settings
 */
void sclr_gop_set_cfg(uintptr_t reg_base, u8 layer, struct sclr_gop_cfg *cfg)
{
	if (layer == 0) {
		osal_io_write(reg_base + REG_SCL_GOP0_CFG, cfg->gop_ctrl.raw);
		osal_io_write(reg_base + REG_SCL_GOP0_FONTCOLOR,
			   (cfg->font_fg_color << 16) | cfg->font_bg_color);
		osal_io_write(reg_base + REG_SCL_GOP0_FONTCOLOR_INV,
			   (cfg->font_fg_inv_color << 16) | cfg->font_bg_inv_color);
		if (cfg->gop_ctrl.b.colorkey_en)
			osal_io_write(reg_base + REG_SCL_GOP0_COLORKEY, cfg->colorkey);
		osal_io_write(reg_base + REG_SCL_GOP0_FONTBOX_CTRL, cfg->fb_ctrl.raw);

		osal_io_write(reg_base + REG_SCL_GOP0_DEC_CTRL, cfg->odec_cfg.odec_ctrl.raw);
	} else if (layer == 1) {
		osal_io_write(reg_base + REG_SCL_GOP1_CFG, cfg->gop_ctrl.raw);
		osal_io_write(reg_base + REG_SCL_GOP1_FONTCOLOR,
			   (cfg->font_fg_color << 16) | cfg->font_bg_color);
		osal_io_write(reg_base + REG_SCL_GOP1_FONTCOLOR_INV,
			   (cfg->font_fg_inv_color << 16) | cfg->font_bg_inv_color);
		if (cfg->gop_ctrl.b.colorkey_en)
			osal_io_write(reg_base + REG_SCL_GOP1_COLORKEY, cfg->colorkey);
		osal_io_write(reg_base + REG_SCL_GOP1_FONTBOX_CTRL, cfg->fb_ctrl.raw);

		osal_io_write(reg_base + REG_SCL_GOP1_DEC_CTRL, cfg->odec_cfg.odec_ctrl.raw);

	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
		return;
	}
}

/**
 * sclr_gop_setup 256LUT - setup gop's Look-up table
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param length: update 256LUT-table for index 0 ~ length.
 *		There should be smaller than 256 instances.
 * @param data: values of 256LUT-table. There should be 256 instances.
 */
int sclr_gop_setup_256LUT(uintptr_t reg_base, u8 layer, u16 length, u16 *data)
{
	u16 i = 0;

	if (length > 256)
		return -1;

	if (layer == 0) {
		for (i = 0; i < length; ++i) {
			osal_io_write(reg_base + REG_SCL_GOP0_256LUT0,
				   (i << 16) | *(data + i));
			osal_io_write(reg_base + REG_SCL_GOP0_256LUT1, ~BIT(16));
			osal_io_write(reg_base + REG_SCL_GOP0_256LUT1, BIT(16));
		}
	} else if (layer == 1) {
		for (i = 0; i < length; ++i) {
			osal_io_write(reg_base + REG_SCL_GOP1_256LUT0,
				   (i << 16) | *(data + i));
			osal_io_write(reg_base + REG_SCL_GOP1_256LUT1, ~BIT(16));
			osal_io_write(reg_base + REG_SCL_GOP1_256LUT1, BIT(16));
		}
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
	}

	return 0;
}

/**
 * sclr_gop_update_256LUT - update gop's Look-up table by index.
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param index: start address of 256LUT-table. There should be 256 instances.
 * @param data: value of 256LUT-table.
 */
int sclr_gop_update_256LUT(uintptr_t reg_base, u8 layer, u8 index, u16 data)
{
	if (layer == 0) {
		osal_io_write(reg_base + REG_SCL_GOP0_256LUT0,
			   (index << 16) | data);
		osal_io_write(reg_base + REG_SCL_GOP0_256LUT1, ~BIT(16));
		osal_io_write(reg_base + REG_SCL_GOP0_256LUT1, BIT(16));
	} else if (layer == 1) {
		osal_io_write(reg_base + REG_SCL_GOP1_256LUT0,
			   (index << 16) | data);
		osal_io_write(reg_base + REG_SCL_GOP1_256LUT1, ~BIT(16));
		osal_io_write(reg_base + REG_SCL_GOP1_256LUT1, BIT(16));
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
	}

	return 0;
}

/**
 * sclr_gop_setup 16LUT - setup gop's Look-up table
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param length: update 16LUT-table for index 0 ~ length.
 *		There should be smaller than 16 instances.
 * @param data: values of 16LUT-table. There should be 16 instances.
 */
int sclr_gop_setup_16LUT(uintptr_t reg_base, u8 layer, u8 length, u16 *data)
{
	u16 i = 0;

	if (layer == 0) {
		for (i = 0; i < length; i += 2) {
			osal_io_write(reg_base + REG_SCL_GOP0_16LUT(i),
				   ((*(data + i + 1) << 16) | (*(data + i))));
		}
	} else if (layer == 1) {
		for (i = 0; i <= length; i += 2) {
			osal_io_write(reg_base + REG_SCL_GOP1_16LUT(i),
				   ((*(data + i + 1) << 16) | (*(data + i))));
		}
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
	}

	return 0;
}

/**
 * sclr_gop_update_16LUT - update gop's Look-up table by index.
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param index: start address of 16LUT-table. There should be 16 instances.
 * @param data: value of 16LUT-table.
 */
int sclr_gop_update_16LUT(uintptr_t reg_base, u8 layer, u8 index, u16 data)
{
	u16 tmp;

	if (index > 15)
		return -1;

	if (layer == 0) {
		if (index % 2 == 0) {
			tmp = osal_io_read(reg_base + REG_SCL_GOP0_16LUT(index + 1));
			osal_io_write(reg_base + REG_SCL_GOP0_16LUT(index),
				   ((tmp << 16) | data));
		} else {
			tmp = osal_io_read(reg_base + REG_SCL_GOP0_16LUT(index - 1));
			osal_io_write(reg_base + REG_SCL_GOP0_16LUT(index - 1),
				   ((data << 16) | tmp));
		}
	} else if (layer == 1) {
		if (index % 2 == 0) {
			tmp = osal_io_read(reg_base + REG_SCL_GOP1_16LUT(index + 1));
			osal_io_write(reg_base + REG_SCL_GOP1_16LUT(index),
				   ((tmp << 16) | data));
		} else {
			tmp = osal_io_read(reg_base + REG_SCL_GOP1_16LUT(index - 1));
			osal_io_write(reg_base + REG_SCL_GOP1_16LUT(index - 1),
				   ((data << 16) | tmp));
		}
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
	}

	return 0;
}

/**
 * sclr_gop_ow_set_cfg - set gop's osd-window configurations.
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param ow_inst: (0~7), the instance of ow which want to be configured.
 * @param cfg: ow's settings.
 */
void sclr_gop_ow_set_cfg(uintptr_t reg_base, u8 layer, u8 ow_inst, struct sclr_gop_ow_cfg *ow_cfg)
{
	//OW Format
	//4'b0000: ARGB8888
	//4'b0100: ARGB4444
	//4'b0101: ARGB1555
	//4'b1000: 256LUT-ARGB4444
	//4'b1010: 16-LUT-ARGB4444
	//4'b1100: Font-base"
	static const u8 reg_map_fmt[SCL_GOP_FMT_MAX] = {0, 0x4, 0x5, 0x8, 0xa, 0xc};

	if (ow_inst >= SCL_MAX_GOP_OW_INST)
		return;

	if (layer == 0) {
		osal_io_write(reg_base + REG_SCL_GOP0_FMT(ow_inst),
			   reg_map_fmt[ow_cfg->fmt]);
		osal_io_write(reg_base + REG_SCL_GOP0_H_RANGE(ow_inst),
			   (ow_cfg->end.x << 16) | ow_cfg->start.x);
		osal_io_write(reg_base + REG_SCL_GOP0_V_RANGE(ow_inst),
			   (ow_cfg->end.y << 16) | ow_cfg->start.y);
		osal_io_write(reg_base + REG_SCL_GOP0_ADDR_L(ow_inst),
			   ow_cfg->addr);
		osal_io_write(reg_base + REG_SCL_GOP0_ADDR_H(ow_inst),
			   ow_cfg->addr >> 32);
		osal_io_write(reg_base + REG_SCL_GOP0_CROP_PITCH(ow_inst),
			   (ow_cfg->crop_pixels << 16) | ow_cfg->pitch);
		osal_io_write(reg_base + REG_SCL_GOP0_SIZE(ow_inst),
			   (ow_cfg->mem_size.h << 16) | ow_cfg->mem_size.w);
	} else if (layer == 1) {
		osal_io_write(reg_base + REG_SCL_GOP1_FMT(ow_inst),
			   reg_map_fmt[ow_cfg->fmt]);
		osal_io_write(reg_base + REG_SCL_GOP1_H_RANGE(ow_inst),
			   (ow_cfg->end.x << 16) | ow_cfg->start.x);
		osal_io_write(reg_base + REG_SCL_GOP1_V_RANGE(ow_inst),
			   (ow_cfg->end.y << 16) | ow_cfg->start.y);
		osal_io_write(reg_base + REG_SCL_GOP1_ADDR_L(ow_inst),
			   ow_cfg->addr);
		osal_io_write(reg_base + REG_SCL_GOP1_ADDR_H(ow_inst),
			   ow_cfg->addr >> 32);
		osal_io_write(reg_base + REG_SCL_GOP1_CROP_PITCH(ow_inst),
			   (ow_cfg->crop_pixels << 16) | ow_cfg->pitch);
		osal_io_write(reg_base + REG_SCL_GOP1_SIZE(ow_inst),
			   (ow_cfg->mem_size.h << 16) | ow_cfg->mem_size.w);
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
		return;
	}
}

/**
 * sclr_gop_ow_get_addr - get gop's osd-window DRAM addr.
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param ow_inst: (0~7), the instance of ow which want to be configured.
 * @param addr: ow's DRAM address.
 */
void sclr_gop_ow_get_addr(uintptr_t reg_base, u8 layer, u8 ow_inst, u64 *addr)
{
	if (ow_inst >= SCL_MAX_GOP_OW_INST)
		return;

	if (layer == 0) {
		*addr = osal_io_read(reg_base + REG_SCL_GOP0_ADDR_L(ow_inst)) |
			((u64)osal_io_read(reg_base + REG_SCL_GOP0_ADDR_H(ow_inst)) << 32);
	} else if (layer == 1) {
		*addr = osal_io_read(reg_base + REG_SCL_GOP1_ADDR_L(ow_inst)) |
			((u64)osal_io_read(reg_base + REG_SCL_GOP1_ADDR_H(ow_inst)) << 32);
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
		return;
	}
}

/**
 * sclr_gop_ow_clr_addr - clear GOP's OSD-window DRAM address
 *
 * Clears/invalidates the DRAM address associated with a specific OSD window
 * (OW) of a GOP scaler instance and layer. After this call the specified OW
 * will no longer reference the previously configured DRAM address until a new
 * address is programmed.
 *
 * @param inst: (0~3) the GOP scaler instance to configure.
 *              0..3 correspond to scaler instances on the SCL block.
 * @param layer: (0~1) layer index: 0 => layer0 (gop0), 1 => layer1 (gop1).
 * @param ow_inst: (0~7) the OSD-window instance to clear.
 */
void sclr_gop_ow_clr_addr(uintptr_t reg_base, u8 layer, u8 ow_inst)
{
	if (ow_inst >= SCL_MAX_GOP_OW_INST)
		return;

	if (layer == 0) {
		osal_io_write(reg_base + REG_SCL_GOP0_ADDR_L(ow_inst), 0x0);
		osal_io_write(reg_base + REG_SCL_GOP0_ADDR_H(ow_inst), 0x0);
	} else if (layer == 1) {
		osal_io_write(reg_base + REG_SCL_GOP1_ADDR_L(ow_inst), 0x0);
		osal_io_write(reg_base + REG_SCL_GOP1_ADDR_H(ow_inst), 0x0);
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
		return;
	}
}

/**
 * sclr_gop_fb_set_cfg - setup fontbox
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param fb_inst: (0~1), the instance of ow which want to be configured.
 * @param cfg: fontbox configuration
 */
void sclr_gop_fb_set_cfg(uintptr_t reg_base, u8 layer, u8 fb_inst, struct sclr_gop_fb_cfg *fb_cfg)
{
	if (fb_inst >= SCL_MAX_GOP_FB_INST)
		return;

	if (fb_cfg->fb_ctrl.b.sample_rate > 3)
		fb_cfg->fb_ctrl.b.sample_rate = 3;
	if (fb_cfg->fb_ctrl.b.pix_thr > 31)
		fb_cfg->fb_ctrl.b.pix_thr = 31;

	if (layer == 0) {
		osal_io_write(reg_base + REG_SCL_GOP0_FONTBOX_CFG(fb_inst), fb_cfg->fb_ctrl.raw);
		osal_io_write(reg_base + REG_SCL_GOP0_FONTBOX_INIT(fb_inst), fb_cfg->init_st);
	} else if (layer == 1) {
		osal_io_write(reg_base + REG_SCL_GOP1_FONTBOX_CFG(fb_inst), fb_cfg->fb_ctrl.raw);
		osal_io_write(reg_base + REG_SCL_GOP1_FONTBOX_INIT(fb_inst), fb_cfg->init_st);
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
	}
}

/**
 * sclr_gop_fb_get_record - get fontbox's record
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param layer: (0~1) 0 is layer 0(gop0). 1 is layer 1(gop1).
 * @param fb_inst: (0~1), the instance of ow which want to be configured.
 * @return: fontbox's record
 */
u32 sclr_gop_fb_get_record(uintptr_t reg_base, u8 layer, u8 fb_inst)
{
	u32 value = -1;

	if (layer == 0) {
		value = osal_io_read(reg_base + REG_SCL_GOP0_FONTBOX_REC(fb_inst));
	} else if (layer == 1) {
		value = osal_io_read(reg_base + REG_SCL_GOP1_FONTBOX_REC(fb_inst));
	} else {
		TRACE_VPSS(DBG_WARN, "only 0 or 1 layer, no such layer(%d).\n", layer);
	}

	return value;
}

/**
 * sclr_cover_set_cfg - setup cover
 *
 * @param inst: (0~3), the instance of gop which want to be configured.
 *		0~3 is on scl, 4 is on disp.
 * @param cover_cfg: cover_cfg configuration
 */
void sclr_cover_set_cfg(uintptr_t reg_base, u8 cover_w_inst, struct sclr_cover_cfg *cover_cfg)
{
	osal_io_write(reg_base + REG_SCL_COVER_CFG(cover_w_inst), cover_cfg->start.raw);
	osal_io_write(reg_base + REG_SCL_COVER_SIZE(cover_w_inst),
		   (cover_cfg->img_size.h << 16) | cover_cfg->img_size.w);
	osal_io_write(reg_base + REG_SCL_COVER_COLOR(cover_w_inst), cover_cfg->color.raw);
}

/****************************************************************************
 * cmdq
 ****************************************************************************/
 void sclr_cmdq_clr_flag(uintptr_t reg_base)
 {
	osal_io_write(reg_base + REG_SCL_TOP_CMDQ_START, 0x18000);
	osal_io_write(reg_base + REG_SCL_TOP_CMDQ_STOP, 0x18000);
	osal_io_write_mask(reg_base + REG_SCL_IMG_DBG, 0x00040000, BIT(18)); //sw reset IP
 }


void sclr_cmdq_clr_intr(uintptr_t reg_base)
{
	u8 cmdq_intr_stat = cmdq_intr_status(reg_base + REG_SCL_CMDQ_BASE);

	cmdq_intr_clr(reg_base + REG_SCL_CMDQ_BASE, cmdq_intr_stat);
}

/****************************************************************************
 * DUMP / DEBUG
 ****************************************************************************/
void sclr_dump_top_register(uintptr_t reg_base)
{
	u32 val;

	TRACE_VPSS(DBG_ERR, "---top register---\n");
	val = osal_io_read(reg_base + REG_SCL_TOP_CFG1);
	TRACE_VPSS(DBG_DEBUG, "\t sc_en=%d, fbd_en=%d, dma_qos_en=0x%x\n",
		(val >> 1) & 0x1, (val >> 5) & 0x1, (val >> 16) & 0xff);

	val = osal_io_read(reg_base + REG_SCL_TOP_INTR_STATUS);
	TRACE_VPSS(DBG_DEBUG, "\t interrupter status=0x%x, img_in satrt=%d, img_in end=%d, sc end=%d\n",
		val, (val >> 4) & 0x1, (val >> 5) & 0x1, (val >> 7) & 0x1);

	val = osal_io_read(reg_base + REG_SCL_TOP_IMG_CTRL);
	TRACE_VPSS(DBG_DEBUG, "\t trig_by_isp=%d trig_by_disp=%d\n",
		(val >> 13) & 0x1, (val >> 9) & 0x1);

	val = osal_io_read(reg_base + REG_SCL_TOP_SRC_SHARE);
	TRACE_VPSS(DBG_DEBUG, "\t share=%d\n", val & 0x1);

}

void sclr_dump_img_in_register(uintptr_t reg_base)
{
	u32 val, val2;
	union sclr_img_dbg_status status;

	TRACE_VPSS(DBG_ERR, "---img_in register---\n");
	val = osal_io_read(reg_base + REG_SCL_IMG_CFG);
	TRACE_VPSS(DBG_DEBUG, "\t source=%d, fmt=%d, csc_en=%d\n",
		val & 0x3, (val >> 4) & 0xf, (val >> 12) & 0x1);

	val = osal_io_read(reg_base + REG_SCL_IMG_OFFSET);
	val2 = osal_io_read(reg_base + REG_SCL_IMG_SIZE);
	TRACE_VPSS(DBG_DEBUG, "\t crop(%d %d %d %d)\n",
		val & 0xffff, (val >> 16) & 0xffff, val2 & 0xffff, (val2 >> 16) & 0xffff);

	val = osal_io_read(reg_base + REG_SCL_IMG_PITCH_Y);
	val2 = osal_io_read(reg_base + REG_SCL_IMG_PITCH_C);
	TRACE_VPSS(DBG_DEBUG, "\t pitch_y=%d pitch_c=%d\n",
		val & 0xfffffff, val2 & 0xfffffff);

	val = osal_io_read(reg_base + REG_SCL_IMG_ADDR0_L);
	val2 = osal_io_read(reg_base + REG_SCL_IMG_ADDR0_H);
	TRACE_VPSS(DBG_DEBUG, "\t Y: addr_h=0x%x addr_l=0x%x\n",
		val2 & 0xff, val);

	val = osal_io_read(reg_base + REG_SCL_IMG_ADDR1_L);
	val2 = osal_io_read(reg_base + REG_SCL_IMG_ADDR1_H);
	TRACE_VPSS(DBG_DEBUG, "\t U: addr_h=0x%x addr_l=0x%x\n",
		val2 & 0xff, val);

	val = osal_io_read(reg_base + REG_SCL_IMG_ADDR2_L);
	val2 = osal_io_read(reg_base + REG_SCL_IMG_ADDR2_H);
	TRACE_VPSS(DBG_DEBUG, "\t V: addr_h=0x%x addr_l=0x%x\n",
		val2 & 0xff, val);

	status = sclr_img_get_dbg_status(reg_base, true);

	TRACE_VPSS(DBG_DEBUG, "\t err_fwr_yuv(%d%d%d err_erd_yuv(%d%d%d)"
							"lb_full_yuv(%d%d%d) lb_empty_yuv(%d%d%d)\n"
		  , status.b.err_fwr_y, status.b.err_fwr_u,  status.b.err_fwr_v, status.b.err_erd_y
		  , status.b.err_erd_u, status.b.err_erd_v, status.b.lb_full_y, status.b.lb_full_u
		  , status.b.lb_full_v, status.b.lb_empty_y, status.b.lb_empty_u, status.b.lb_empty_v);
	TRACE_VPSS(DBG_DEBUG, "\t ip idle(%d) ip int(%d)\n", status.b.ip_idle, status.b.ip_int);

}

void sclr_dump_core_register(uintptr_t reg_base)
{
	u32 val, val2;
	struct sclr_status status;

	TRACE_VPSS(DBG_ERR, "---core register---\n");
	val = osal_io_read(reg_base + REG_SCL_CFG);
	TRACE_VPSS(DBG_DEBUG, "\t bypass: sc_core(%d) vgop(%d) cir(%d) dma(%d)\n",
		(val >> 1) & 0x1, (val >> 2) & 0x1, (val >> 5) & 0x1, (val >> 6) & 0x1);

	val = osal_io_read(reg_base + REG_SCL_SRC_SIZE);
	TRACE_VPSS(DBG_DEBUG, "\t src_w=%d src_h=%d\n",
		val & 0x3fff, (val >> 16) & 0x3fff);

	val = osal_io_read(reg_base + REG_SCL_CROP_OFFSET);
	val2 = osal_io_read(reg_base + REG_SCL_CROP_SIZE);
	TRACE_VPSS(DBG_DEBUG, "\t crop(%d %d %d %d)\n",
		val & 0x3fff, (val >> 16) & 0x3fff, val2 & 0x3fff, (val2 >> 16) & 0x3fff);

	val = osal_io_read(reg_base + REG_SCL_OUT_SIZE);
	TRACE_VPSS(DBG_DEBUG, "\t out_w=%d out_h=%d\n",
		val & 0x3fff, (val >> 16) & 0x3fff);

	status = sclr_get_status(reg_base);

	TRACE_VPSS(DBG_DEBUG, "\t crop(%d) hscale(%d) vscale(%d) gop(%d) dma(%d)\n",
		status.crop_idle, status.hscale_idle, status.vscale_idle, status.gop_idle, status.wdma_idle);
}

void sclr_dump_odma_register(uintptr_t reg_base)
{
	u32 val, val2;

	TRACE_VPSS(DBG_ERR, "---odma register---\n");
	osal_io_write(reg_base + REG_SCL_ODMA_LATCH_LINE_CNT, 0x1);
	val = osal_io_read(reg_base + REG_SCL_ODMA_LATCH_LINE_CNT);
	TRACE_VPSS(DBG_INFO, "\t sc latch line count=%d\n", val >> 8);

	val = osal_io_read(reg_base + REG_SCL_ODMA_CFG);
	TRACE_VPSS(DBG_DEBUG, "\t fmt=%d hflip=%d vflip=%d\n",
		(val >> 8) & 0xf, (val >> 16) & 0x1, (val >> 17) & 0x1);
	TRACE_VPSS(DBG_DEBUG, "\t bf16_en=%d fp16_en=%d fp32_en=%d int8_en=%d uint8_en=%d convert_en=%d\n",
		(val >> 23) & 0x1, (val >> 24) & 0x1, (val >> 25) & 0x1,
		(val >> 26) & 0x1, (val >> 27) & 0x1, (val >> 28) & 0x1);

	val = osal_io_read(reg_base + REG_SCL_ODMA_ADDR0_L);
	val2 = osal_io_read(reg_base + REG_SCL_ODMA_ADDR0_H);
	TRACE_VPSS(DBG_DEBUG, "\t Y: addr_h=0x%x addr_l=0x%x\n",
		val2 & 0xff, val);

	val = osal_io_read(reg_base + REG_SCL_ODMA_ADDR1_L);
	val2 = osal_io_read(reg_base + REG_SCL_ODMA_ADDR1_H);
	TRACE_VPSS(DBG_DEBUG, "\t U: addr_h=0x%x addr_l=0x%x\n",
		val2 & 0xff, val);

	val = osal_io_read(reg_base + REG_SCL_ODMA_ADDR2_L);
	val2 = osal_io_read(reg_base + REG_SCL_ODMA_ADDR2_H);
	TRACE_VPSS(DBG_DEBUG, "\t V: addr_h=0x%x addr_l=0x%x\n",
		val2 & 0xff, val);

	val = osal_io_read(reg_base + REG_SCL_ODMA_PITCH_Y);
	val2 = osal_io_read(reg_base + REG_SCL_ODMA_PITCH_C);
	TRACE_VPSS(DBG_DEBUG, "\t pitch_y=%d pitch_c=%d\n",
		val & 0xfffffff, val2 & 0xfffffff);

	TRACE_VPSS(DBG_DEBUG, "\t odma x=%d y=%d w=%d h=%d\n",
		osal_io_read(reg_base + REG_SCL_ODMA_OFFSET_X),
		osal_io_read(reg_base + REG_SCL_ODMA_OFFSET_Y),
		osal_io_read(reg_base + REG_SCL_ODMA_WIDTH),
		osal_io_read(reg_base + REG_SCL_ODMA_HEIGHT));

	TRACE_VPSS(DBG_DEBUG, "\t sb_ctrl=%x sb_c_stat=%x sb_y_stat=%x\n",
		osal_io_read(reg_base + REG_SCL_ODMA_SB_CTRL),
		osal_io_read(reg_base + REG_SCL_ODMA_SB_C_STAT),
		osal_io_read(reg_base + REG_SCL_ODMA_SB_Y_STAT));
}

void sclr_dump_cmdq_register(uintptr_t reg_base)
{
	u32 val, val2;
	uintptr_t cmdq_base = reg_base + REG_SCL_CMDQ_BASE;

	TRACE_VPSS(DBG_ERR, "---cmdq register---\n");

	val = osal_io_read(cmdq_base + REG_CMDQ_INT_EVENT);
	val2 = osal_io_read(cmdq_base + REG_CMDQ_INT_EN);
	TRACE_VPSS(DBG_DEBUG, "\t int_event=0x%x(intr=%d end=%d wait=%d), int_en=0x%x\n",
		val, val & 0x1, (val >> 1) & 0x1, (val >> 2) & 0x1, val2);

	val = osal_io_read(cmdq_base + REG_CMDQ_DMA_ADDR_L);
	val2 = osal_io_read(cmdq_base + REG_CMDQ_DMA_ADDR_H);
	TRACE_VPSS(DBG_DEBUG, "\t dma_addr=0x%x_%08x\n", val2, val);

	val = osal_io_read(cmdq_base + REG_CMDQ_DMA_CNT);
	val2 = osal_io_read(cmdq_base + REG_CMDQ_DMA_CONFIG);
	TRACE_VPSS(DBG_DEBUG, "\t dma_cnt=%d(bytes) cmd_num=%d, dma_config=0x%x(adma=%d)\n",
		val, val >> 3, val2, (val2 >> 1) & 0x1);

	val = osal_io_read(cmdq_base + REG_CMDQ_DMA_PARA);
	val2 = osal_io_read(cmdq_base + REG_CMDQ_APB_PARA);
	TRACE_VPSS(DBG_DEBUG, "\t dma_para=0x%x, apb_para=0x%x\n", val, val2);

	val = osal_io_read(cmdq_base + REG_CMDQ_JOB_CTL);
	TRACE_VPSS(DBG_DEBUG, "\t job_ctl=0x%x(start=%d sw_restart=%d hw_restart=%d)\n",
		val, val & 0x1, (val >> 1) & 0x1, (val >> 2) & 0x1);

	val = osal_io_read(cmdq_base + REG_CMDQ_STATUS);
	val2 = osal_io_read(cmdq_base + REG_CMDQ_DEBUG);
	TRACE_VPSS(DBG_DEBUG, "\t status=0x%x, debug=0x%x\n", val, val2);

	val = osal_io_read(cmdq_base + REG_CMDQ_DUMMY);
	TRACE_VPSS(DBG_DEBUG, "\t dummy=0x%x\n", val);
}

void sclr_dump_register(uintptr_t reg_base)
{
	int i;

	TRACE_VPSS(DBG_ERR, "---dump vpss register---\n");
	TRACE_VPSS(DBG_ERR, "---sc top register---\n");
	for (i = 0; i <= 0xf4; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_TOP_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_TOP_BASE + i + 0x4));
	}
	TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
		(unsigned int)(0x104), (unsigned int)osal_io_read(reg_base + REG_SCL_TOP_BASE + 0x104),
		(unsigned int)(0x108), (unsigned int)osal_io_read(reg_base + REG_SCL_TOP_BASE + 0x108));
	for (i = 0x220; i <= 0x22c; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_TOP_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_TOP_BASE + i + 0x4));
	}

	TRACE_VPSS(DBG_ERR, "---sc img register---\n");
	for (i = 0; i <= 0x9c; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_IMG_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_IMG_BASE + i + 0x4));
	}

	TRACE_VPSS(DBG_ERR, "---sc core register---\n");
	for (i = 0; i <= 0x28; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}
	for (i = 0x40; i <= 0x4c; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}
	for (i = 0x80; i <= 0x9c; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}
	for (i = 0x118; i <= 0x14c; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}
	for (i = 0x200; i <= 0x218; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}
	for (i = 0x280; i <= 0x2ac; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}
	for (i = 0x300; i <= 0x370; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_CORE_BASE + i + 0x4));
	}

	TRACE_VPSS(DBG_ERR, "---sc odma register---\n");
	for (i = 0; i <= 0x5c; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_ODMA_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_ODMA_BASE + i + 0x4));
	}
	for (i = 0x100; i <= 0x138; i += 8) {
		TRACE_VPSS(DBG_ERR, "addr:0x%x 0x%x  addr:0x%x 0x%x\n",
			(unsigned int)(i), (unsigned int)osal_io_read(reg_base + REG_SCL_ODMA_BASE + i),
			(unsigned int)(i + 0x4), (unsigned int)osal_io_read(reg_base + REG_SCL_ODMA_BASE + i + 0x4));
	}
}

void sclr_odma_get_sb_write_pos(uintptr_t reg_base, int *y_pos, int *uv_pos)
{
	*uv_pos = (osal_io_read(reg_base + REG_SCL_ODMA_SB_C_STAT) & 0x1f);
	*y_pos = (osal_io_read(reg_base + REG_SCL_ODMA_SB_Y_STAT) & 0x1f);
	TRACE_VPSS(DBG_DEBUG, "sb write pos: y_pos=%d uv_pos=%d\n", *y_pos, *uv_pos);
}

struct sclr_csc_matrix *sclr_get_csc_mtrx(enum sclr_csc csc)
{
	if (csc < SCL_CSC_MAX)
		return &csc_mtrx[csc];

	return &csc_mtrx[SCL_CSC_601_LIMIT_RGB2YUV];
}
