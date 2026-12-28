// 16.16 fixed point as plain integer operations, for the consoles that use common.c.

#ifndef FIXEDPOINT_PLAIN_H
#define FIXEDPOINT_PLAIN_H

#include <stdint.h>

typedef int32_t fixed_t;

#define FIXED_ONE ((fixed_t)0x00010000)

// Only for constants: the compiler folds the multiply away.
#define FLOAT_TO_FIXED(x) ((fixed_t)((x) * 65536.0f))
#define INT_TO_FIXED(x) ((fixed_t)((uint32_t)(int32_t)(x) << 16))
#define FIXED_TO_INT(x) ((int16_t)((x) < 0 ? -((0x8000L - (x)) >> 16) : ((x) + 0x8000L) >> 16))

#define FIXED_ADD(a, b) ((a) + (b))
#define FIXED_SUB(a, b) ((a) - (b))
#define FIXED_ABS(x) ((x) < 0 ? -(x) : (x))
#define FIXED_SIGN(x) ((x) > 0 ? 1 : ((x) < 0 ? -1 : 0))
#define FIXED_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))

#define FIXED_MUL_HALF(x) ((x) >> 1)
#define FIXED_MUL_DASH_DIAG(x) ((x) - ((x) >> 3) - ((x) >> 6)) // x * ~0.86

#endif // FIXEDPOINT_PLAIN_H
