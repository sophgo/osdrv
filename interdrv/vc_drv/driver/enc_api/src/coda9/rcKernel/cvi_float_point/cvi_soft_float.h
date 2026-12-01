
#ifndef __CVI_SOFTFLOAT__
#define __CVI_SOFTFLOAT__

#ifdef PLATFORM_ALIOS
#include "osal_types.h"
#include "cvi_type.h"
#else
#include <linux/types.h>
#include <linux/cvi_type.h>
#endif

/* The float_round_* / float_flag_* enums and struct roundingData are shared
 * verbatim with common/rc_kernel/float_point/soft_float.h. Include it so the
 * enum/struct are defined exactly once per compilation unit (whichever header
 * is seen first defines them; both share the __SOFTFLOAT__/__CVI_SOFTFLOAT__
 * guards below via the shared enums being inside the common guard). */
#ifndef __SOFTFLOAT__
#include "soft_float.h"
#endif

/* Coda9 wraps the IEEE-754 bits in an sw_float typedef; common code uses
 * plain unsigned int. They are the same underlying type. */
typedef unsigned int sw_float;

/* Coda9-specific cvi_float32_* API (operates on sw_float). */
sw_float cvi_float32_add(struct roundingData *roundData, sw_float a, sw_float b);
sw_float cvi_float32_sub(struct roundingData *roundData, sw_float a, sw_float b);
sw_float cvi_float32_mul(struct roundingData *roundData, sw_float a, sw_float b);
sw_float cvi_float32_div(struct roundingData *roundData, sw_float a, sw_float b);

CVI_U32 cvi_float32_eq(sw_float a, sw_float b);
CVI_U32 cvi_float32_le(sw_float a, sw_float b);
CVI_U32 cvi_float32_lt(sw_float a, sw_float b);

CVI_S32 cvi_float32_to_int32(struct roundingData *roundData, sw_float a);
CVI_S32 cvi_float32_to_frac_int(struct roundingData *roundData, sw_float a, int frac_bit);
CVI_S32 cvi_float32_to_int32_round_to_zero(sw_float a);
sw_float cvi_float32_round_to_int(struct roundingData *roundData, sw_float a);
sw_float cvi_int32_to_float32(struct roundingData *roundData, CVI_S32 a);
sw_float cvi_frac_int_to_float32(struct roundingData *roundData, CVI_S32 a, CVI_S32 frac_bit);
sw_float cvi_float32_abs(sw_float x);
sw_float cvi_float32_sqrt(struct roundingData *roundData, sw_float a);
sw_float cvi_float32_exp(sw_float x);
sw_float cvi_float32_log(sw_float x_32);
sw_float cvi_float32_pow(sw_float x_32, sw_float y_32);
#endif
