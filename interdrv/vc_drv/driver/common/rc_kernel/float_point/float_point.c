#include "float_point.h"


int32_t FLOAT_TO_INT_MODE(unsigned int a, int mode)
{
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = mode;
	return float32_to_int32(&roundData, a);
#else
	return (int32_t)(a);
#endif
}

unsigned int FRAC_INT_TO_FLOAT(int32_t a, int frac_bit)
{
#if SOFT_FLOAT
	struct roundingData roundData;
	unsigned int out;

	if (a <= 0)
		return 0;
	roundData.mode = float_round_nearest_even;
	out = frac_int_to_float32(&roundData, a, frac_bit);

	return out;
#else
	return ((float32)a / (float32)(1 << frac_bit));
#endif
}

int32_t FLOAT_TO_FRAC_INT(unsigned int a, int frac_bit)
{
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	return float32_to_frac_int(&roundData, a, frac_bit);
#else
	return (int32_t)(a*((int32_t)1 << frac_bit));
#endif
}

unsigned int INT_TO_FLOAT(int32_t a)
{
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	return int32_to_float32(&roundData, a);
#else
	return (float32)a;
#endif
}

int32_t FLOAT_TO_INT(unsigned int a)
{
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	return float32_to_int32(&roundData, a);
#else
	return (int32_t)(a);// (a + 0.5);
#endif
}

unsigned int FLOAT_ADD(unsigned int a, unsigned int b)
{
	unsigned int c;
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	c = float32_add(&roundData, a, b);
#else
	c = a + b;
#endif

	return c;
}

unsigned int FLOAT_SUB(unsigned int a, unsigned int b)
{
	unsigned int c;
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	c = float32_sub(&roundData, a, b);
#else
	c = a - b;
#endif

	return c;
}

unsigned int FLOAT_MUL(unsigned int a, unsigned int b)
{
	unsigned int c;
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	c = float32_mul(&roundData, a, b);
#else
	c = a * b;
#endif

	return c;
}

unsigned int FLOAT_EXP(unsigned int a)
{
	unsigned int c;

#if SOFT_FLOAT
	c = float32_exp(a);
#else
	c = exp(a); // expf(a)
#endif

	return c;
}

unsigned int FLOAT_LOG(unsigned int a)
{
	unsigned int c;

#if SOFT_FLOAT
	c = float32_log(a);
#else
	c = log(a);//logf(a);
#endif

	return c;
}

unsigned int FLOAT_POW(unsigned int a, unsigned int b)
{
	unsigned int c;

#if SOFT_FLOAT
	c = float32_pow(a, b);
#else
	c = pow(a, b);//powf
#endif

	return c;
}

unsigned int FLOAT_DIV(unsigned int a, unsigned int b)
{
	unsigned int c;
#if SOFT_FLOAT
	struct roundingData roundData;

	roundData.mode = float_round_nearest_even;
	c = float32_div(&roundData, a, b);
#else
	c = a / b;
#endif

	return c;
}

uint32_t FLOAT_EQ(unsigned int a, unsigned int b)
{
#if SOFT_FLOAT
	return float32_eq(a, b);
#else
	return a == b;
#endif
}

uint32_t FLOAT_LE(unsigned int a, unsigned int b)
{
#if SOFT_FLOAT
	return float32_le(a, b);
#else
	return a <= b;
#endif
}

uint32_t FLOAT_LT(unsigned int a, unsigned int b)
{
#if SOFT_FLOAT
	return float32_lt(a, b);
#else
	return a < b;
#endif
}

uint32_t FLOAT_GT(unsigned int a, unsigned int b)
{
#if SOFT_FLOAT
	return float32_le(b, a);
#else
	return a > b;
#endif
}

uint32_t FLOAT_GE(unsigned int a, unsigned int b)
{
#if SOFT_FLOAT
	return float32_lt(b, a);
#else
	return a >= b;
#endif
}

unsigned int FLOAT_MIN(unsigned int a, unsigned int b)
{
	return (FLOAT_LT(a, b)) ? a : b;
}
unsigned int FLOAT_MAX(unsigned int a, unsigned int b)
{
	return (FLOAT_GT(a, b)) ? a : b;
}
unsigned int FLOAT_CLIP(unsigned int low, unsigned int high, unsigned int a)
{
	return FLOAT_MIN((FLOAT_MAX(low, a)), high);
}
