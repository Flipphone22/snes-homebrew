/* 16 x 16 bits: the SA-1 has a multiplier for it, which the compiler does not know of. The same numbers on the PC. */
#ifndef MUL_H
#define MUL_H
#if defined(ON_PC) || defined(NO_HW_MUL)
static inline s16 mul_hi(s16 a, s16 b) { return (s16) ((s32) a * b >> 16); }
static inline s16 mul_q15(s16 a, s16 b) { return (s16) ((s32) a * b >> 15); }
static inline s32 mul_q14(s16 a, s16 b) { return (s32) a * b >> 14; }
static inline s32 mul_32(s16 a, s16 b) { return (s32) a * b; }
static inline s16 mul_8(s16 a, s16 b) { return (s16) ((s32) a * b >> 8); }
#else
#define MUL_A (*(volatile s16 *) 0x002251)
#define MUL_B (*(volatile s16 *) 0x002253)      /* this one starts it: 5 cycles, so something is read for nothing first */
#define MUL_LO (*(volatile u16 *) 0x002306)
#define MUL_HI (*(volatile s16 *) 0x002308)
static inline __attribute__((always_inline)) s16 mul_hi(s16 a, s16 b) { MUL_A = a; MUL_B = b; (void) MUL_LO; return MUL_HI; }
static inline __attribute__((always_inline)) s16 mul_q15(s16 a, s16 b) { u16 l; MUL_A = a; MUL_B = b; (void) MUL_LO; l = MUL_LO; return MUL_HI << 1 | l >> 15; }
static inline __attribute__((always_inline)) s32 mul_q14(s16 a, s16 b) { u16 l; MUL_A = a; MUL_B = b; (void) MUL_LO; l = MUL_LO; return (s32) MUL_HI * 4 + (l >> 14); }
static inline __attribute__((always_inline)) s32 mul_32(s16 a, s16 b) { u16 l; MUL_A = a; MUL_B = b; (void) MUL_LO; l = MUL_LO; return (s32) ((u32) (u16) MUL_HI << 16 | l); }
static inline __attribute__((always_inline)) s16 mul_8(s16 a, s16 b) { MUL_A = a; MUL_B = b; (void) MUL_LO; return *(volatile s16 *) 0x002307; }
#endif
#endif
