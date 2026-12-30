#include <stdio.h>
#include <stdlib.h>
/* sa1/fixed.S on the PC: 16.16 fixed point */
typedef long long s64; typedef unsigned long long u64; typedef int s32; typedef unsigned int u32;
long gFxOverflows, gFxMul, gFxDiv, gFxSqrt;
s32 fx_mul(s32 a, s32 b) { s64 r = (s64) a * b >> 16; gFxMul++; if (r != (s32) r) { if (!gFxOverflows++ || getenv("FXT")) fprintf(stderr, "overflow at %p: %d %d\n", __builtin_return_address(0), a, b); } return (s32) r; }
s32 fx_div(s32 a, s32 b) {
    u64 n = (u64) (a < 0 ? -(u32) a : (u32) a) << 16; u32 d = b < 0 ? -(u32) b : (u32) b; u64 q; gFxDiv++;
    if (!d || (q = n / d) > 0x7FFFFFFF) { gFxOverflows++; q = 0x7FFFFFFF; }
    return (a ^ b) < 0 ? -(s32) q : (s32) q;
}
s32 fx_sqrt(s32 v) {
    u64 n = (u64) (u32) v << 16, r = 0, b; gFxSqrt++;
    if (v <= 0) return 0;
    for (b = 1ull << 23; b; b >>= 1) if ((r + b) * (r + b) <= n) r += b;
    return (s32) r;
}
s32 fx_abs(s32 v) { return v < 0 ? -v : v; }
