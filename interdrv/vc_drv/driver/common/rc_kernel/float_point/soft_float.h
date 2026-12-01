/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2023 * Technologies Inc.
 *
 * author:
 *   <*@.com>
 *
 */
#ifndef __SOFTFLOAT__
#define __SOFTFLOAT__

#include "osal_types.h"

// exactly the same with IEEE 754 single-floating point binary representation

/*
 * -------------------------------------------------------------------------------
 * Software IEC/IEEE floating-point rounding mode.
 * -------------------------------------------------------------------------------
 */
//extern int8 float_rounding_mode;
enum {
	float_round_nearest_even = 0,
	float_round_to_zero      = 1,
	float_round_down         = 2,
	float_round_up           = 3
};

enum {
	float_flag_invalid   =  1,
	float_flag_divbyzero =  2,
	float_flag_overflow  =  4,
	float_flag_underflow =  8,
	float_flag_inexact   = 16
};

enum {
	float_tininess_after_rounding  = 0,
	float_tininess_before_rounding = 1
};

struct roundingData {
	char mode;
	char precision;
	signed char exception;
};

unsigned int float32_add(struct roundingData *roundData, unsigned int a, unsigned int b);
unsigned int float32_sub(struct roundingData *roundData, unsigned int a, unsigned int b);
unsigned int float32_mul(struct roundingData *roundData, unsigned int a, unsigned int b);
unsigned int float32_div(struct roundingData *roundData, unsigned int a, unsigned int b);

uint32_t float32_eq(unsigned int a, unsigned int b);
uint32_t float32_le(unsigned int a, unsigned int b);
uint32_t float32_lt(unsigned int a, unsigned int b);

int32_t float32_to_int32(struct roundingData *roundData, unsigned int a);
int32_t float32_to_frac_int(struct roundingData *roundData, unsigned int a, int frac_bit);
int32_t float32_to_int32_round_to_zero(unsigned int a);
unsigned int float32_round_to_int(struct roundingData *roundData, unsigned int a);
unsigned int int32_to_float32(struct roundingData *roundData, int32_t a);
unsigned int frac_int_to_float32(struct roundingData *roundData, int32_t a, int32_t frac_bit);
unsigned int float32_abs(unsigned int x);
unsigned int float32_sqrt(struct roundingData *roundData, unsigned int a);
unsigned int float32_exp(unsigned int x);
unsigned int float32_log(unsigned int x_32);
unsigned int float32_pow(unsigned int x_32, unsigned int y_32);
#endif
