// Multiplication with the SA-1's unit: signed 16 x 16 = 32 bits, five cycles after the second
// factor's write. The first factor stays in place. $2250 is 0 but for the divisions in here.
//   a: A low, X high; b: Y low, __rc2/3 high. The result: A low, X high.
// $F0-$FF of the direct page are this file's and column.S's (link.ld).
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306
#define P1  0x002308
#define al  <0xf0
#define ah  <0xf2
#define bl  <0xf4
#define bh  <0xf6
#define lo  <0xf8
#define hi  <0xfa
.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

// bits 16 to 47 of the signed product, which is what the C version works out
FN FixedMulAngle
.globl FixedMul
FixedMul:
  sta al
  stx ah
  sty bl
  sta >MA
  tya
  sta >MB
  lda <__rc2
  sta bh
  lda >P1               // al * bl, unsigned, its high word
  ldx al
  bpl 1f
  clc
  adc bl
1:
  ldx bl
  bpl 1f
  clc
  adc al
1:
  sta lo
  ldy #mos16(0)                // the high word
  lda bh
  beq 2f
  sta >MB               // al, unsigned, * bh
  clc
  lda lo
  adc >P0
  sta lo
  lda >P1
  adc #mos16(0)
  ldx al
  bpl 1f
  clc
  adc bh
1:
  tay
2:
  lda ah
  beq 3f
  sta >MA               // ah * bl, unsigned
  lda bl
  sta >MB
  sty hi
  clc
  lda lo
  adc >P0
  sta lo
  lda hi
  adc >P1
  ldx bl
  bpl 1f
  clc
  adc ah
1:
  tay
  lda bh
  beq 3f
  sta >MB               // ah * bh, the low word
  sty hi
  clc
  lda hi
  adc >P0
  tay
3:
  tyx
  lda lo
  rtl

// b has 16 bits, unsigned; rounded towards zero
FN FixedMul3216
  sty bl
  cpx #mos16(0)
  bmi 4f
  jsl umul3216
  rtl
4:
  eor #mos16(65535)
  clc
  adc #mos16(1)
  tay
  txa
  eor #mos16(65535)
  adc #mos16(0)
  tax
  tya
  jsl umul3216
  eor #mos16(65535)
  clc
  adc #mos16(1)
  tay
  txa
  eor #mos16(65535)
  adc #mos16(0)
  tax
  tya
  rtl

umul3216:
  sta al
  stx ah
  sta >MA
  lda bl
  sta >MB
  tay                   // for its sign
  nop
  lda >P1
  cpy #mos16(0)
  bpl 1f
  clc
  adc al
1:
  ldy al
  bpl 1f
  clc
  adc bl
1:
  sta lo
  lda ah
  beq 3f
  sta >MA
  lda bl
  sta >MB
  clc
  lda lo
  adc >P0
  sta lo
  lda >P1
  adc #mos16(0)
  ldy bl
  bpl 1f
  clc
  adc ah
1:
  ldy ah
  bpl 1f
  clc
  adc bl
1:
  tax
  lda lo
  rtl
3:
  tax
  lda lo
  rtl

// 16 x 16 = 16 bits. The compiler counts on X, Y, C, V and the imaginary registers being kept.
FN __mulhi3
.globl __mos_snes_mul8_v1, __mos_snes_mul16x8lo_v1
__mos_snes_mul8_v1:
__mos_snes_mul16x8lo_v1:
  sta >MA
  txa
  sta >MB
  nop
  lda >P0
  rtl

// 16 x 16 = 32 bits, unsigned
FN __mos_snes_mul16x16_v1
.globl __mos_snes_mul16x8_v1
__mos_snes_mul16x8_v1:
  sta >MA
  tay
  txa
  sta >MB
  sty al
  cpy #mos16(0)
  bmi 1f
  cpx #mos16(0)
  bmi 2f
  lda >P1
  tax
  lda >P0
  rtl
1:
  clc                   // A is negative: + X
  adc >P1
  cpx #mos16(0)
  bpl 3f
  clc
  adc al
3:
  tax
  lda >P0
  rtl
2:
  lda >P1
  clc
  adc al
  tax
  lda >P0
  rtl

// A / X: the quotient in A, the rest in X; keeps Y, C and V
FN __mos_snes_div8_v1
.globl __snes_div8
__snes_div8:
  php
  sta al
  cpx #mos16(0)
  beq 2f
  cmp #mos16(0)
  bmi 2f                // the unit's dividend is signed
  lda #mos16(1)
  sta >0x002250
  lda al
  sta >MA
  txa
  sta >MB
  nop
  nop
  lda >P1
  tax
  lda >P0
  sta al
  lda #mos16(0)
  sta >0x002250
  lda al
  plp
  rtl
2:
  phy
  stx bl
  stz ah
  ldy #mos16(16)
1:
  asl al
  rol ah
  lda ah
  cmp bl
  bcc 3f
  sbc bl
  sta ah
  inc al
3:
  dey
  bne 1b
  ldx ah
  lda al
  ply
  plp
  rtl

// These are the SA-1's, so there is no owner of the SNES's multiplier to ask.
.globl __mos_native_snes_math_v1, __mos_native_snes_math_leaves_v1
.set __mos_native_snes_math_leaves_v1, 1
.set __mos_native_snes_math_v1, 1

FN __mulsi3
  sta al
  stx ah
  sty bl
  sta >MA
  tya
  sta >MB
  lda <__rc2
  sta bh
  lda >P0
  sta lo
  lda >P1
  ldx al
  bpl 1f
  clc
  adc bl
1:
  ldx bl
  bpl 1f
  clc
  adc al
1:
  sta hi
  lda bh
  beq 2f
  sta >MB
  clc
  lda hi
  adc >P0
  sta hi
2:
  lda ah
  beq 3f
  sta >MA
  lda bl
  sta >MB
  clc
  lda hi
  adc >P0
  tax
  lda lo
  rtl
3:
  ldx hi
  lda lo
  rtl

// Lines and traces, for p_maputl.c and p_sight.c: pointers are 16 bits, in bank $40
#define x0  <0xe0
#define x1  <0xe2
#define y0  <0xe4
#define y1  <0xe6
#define a0  <0xe8
#define a1  <0xea
#define b0  <0xec
#define b1  <0xee
#define r0  <0xf0
#define r1  <0xf2
#define s0  <0xf4
#define s1  <0xf6
#define v0  <0xf8
#define v1  <0xf9
#define v2  <0xfa
#define v3  <0xfb
#define v4  <0xfc
#define tt  <0xfe

// \phi:\plo += the factor in MA * A << 16 * ...: MB = A, 32 bits
.macro ADDP plo, phi
  sta >MB
  clc
  lda \plo
  nop
  adc >P0
  sta \plo
  lda \phi
  adc >P1
  sta \phi
.endm

// \pr1:\pr0 = \ph:\pl * MA >> 16
.macro BY16 pl, ph, pr0, pr1
  lda \pl
  sta >MB
  asl                   // the low word signed
  lda \ph
  adc #mos16(0)
  stz \pr1
  tay
  lda >P1
  sta \pr0
  bpl 1f
  dec \pr1
1:
  tya
  ADDP \pr0, \pr1
.endm

// int16_t sa1_copyside(fixed_t x, fixed_t y, uint16_t line): P_PointOnLineCopySide, not along an axis
FN sa1_copyside
  sta x0
  sty y0
  txa
  ldx <__rc4
  sec
  sbc mos16(0), x
  sta x1
  lda <__rc2
  sec
  sbc mos16(2), x
  sta y1
  lda mos16(10), x      // dx
  sta >MA
  BY16 y0, y1, r0, r1
  lda mos16(12), x
  sta >MA
  BY16 x0, x1, s0, s1
  lda r0
  cmp s0
  lda r1
  sbc s1
  bvc 1f
  eor #mos16(32768)
1:
  asl
  lda #mos16(0)
  rol
  eor #mos16(1)
  rtl

// \ph:\pl = the 32 bits at \pfrom >> 8, the low word signed
.macro SHR8 pl, ph, pfrom, pfrom1, pfrom2
  lda \pfrom2
  xba
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  ora #mos16(65280)
1:
  sta \ph
  lda \pfrom1
  sta \pl
  bpl 1f
  inc \ph
1:
.endm

// \pr1:\pr0 = a * b >> 16
.macro BY24 pa0, pa1, pb0, pb1, pr0, pr1
  stz \pr1
  lda \pa0
  sta >MA
  lda \pb0
  sta >MB
  nop
  nop
  lda >P1
  sta \pr0
  bpl 1f
  dec \pr1
1:
  lda \pb1
  ADDP \pr0, \pr1
  lda \pa1
  sta >MA
  lda \pb0
  ADDP \pr0, \pr1
  lda \pb1
  sta >MB
  clc
  lda \pr1
  nop
  adc >P0
  sta \pr1
.endm

// int16_t sa1_traceside(fixed_t x, fixed_t y): P_PointOnDivlineSide for _g_trace, not along an axis
FN sa1_traceside
  sec
  sbc mos16(_g_trace)
  sta x0
  txa
  sbc mos16(_g_trace+2)
  sta x1
  tya
  sec
  sbc mos16(_g_trace+4)
  sta y0
  lda <__rc2
  sbc mos16(_g_trace+6)
  sta y1
  eor x1
  eor mos16(_g_trace+10)
  eor mos16(_g_trace+14)
  bpl 2f
  lda mos16(_g_trace+14)
  eor x1
  asl
  lda #mos16(0)
  rol
  rtl
2:
  SHR8 a0, a1, y0, <0xe5, y1
  SHR8 b0, b1, 0, mos16(_g_trace+9), mos16(_g_trace+10)
  BY24 a0, a1, b0, b1, r0, r1
  SHR8 a0, a1, 0, mos16(_g_trace+13), mos16(_g_trace+14)
  SHR8 b0, b1, x0, <0xe1, x1
  BY24 a0, a1, b0, b1, s0, s1
  lda r0
  cmp s0
  lda r1
  sbc s1
  bvc 1f
  eor #mos16(32768)
1:
  asl
  lda #mos16(0)
  rol
  eor #mos16(1)
  rtl

// v = MA * the 32 bits at \pat of the trace, 48 bits
.macro BY48 pat
  lda mos16(\pat), y
  sta >MB
  asl
  lda mos16(\pat+2), y
  adc #mos16(0)
  sta tt
  stz v4
  lda >P0
  sta v0
  lda >P1
  sta v2
  bpl 1f
  dec v4
1:
  lda tt
  ADDP v2, v4
.endm

// r = or += MA * (the difference in v >> 8), the low 32 bits
.macro BYDIFF pfirst
  stz v4
  sta v2
  bpl 1f
  dec v4
1:
  lda v1
  sta >MB
  asl
  lda v3
  adc #mos16(0)
  sta tt
.if \pfirst
  lda >P0
  sta r0
  lda >P1
  sta r1
.else
  clc
  lda >P0
  adc r0
  sta r0
  lda >P1
  adc r1
  sta r1
.endif
  lda tt
  sta >MB
  clc
  lda r1
  nop
  adc >P0
  sta r1
.endm

// fixed_t sa1_crossing(uint16_t trace, uint16_t line): how far along the trace a line in whole units
// is, P_InterceptVector; its place may have fractions
FN sa1_crossing
  tay
  lda mos16(14), x      // (line->dy >> 8) * trace->dx - (line->dx >> 8) * trace->dy
  sta >MA
  BY48 8
  lda v1
  sta b0
  lda v3
  sta b1
  lda mos16(10), x
  sta >MA
  BY48 12
  sec
  lda b0
  sbc v1
  sta b0
  lda b1
  sbc v3
  sta b1
  ora b0
  bne 1f
  tax
  rtl
1:
  lda mos16(14), x      // (line->x - trace->x >> 8) * line->dy + (trace->y - line->y >> 8) * line->dx
  sta >MA
  sec
  lda mos16(0), x
  sbc mos16(0), y
  sta v0
  lda mos16(2), x
  sbc mos16(2), y
  BYDIFF 1
  lda mos16(10), x
  sta >MA
  sec
  lda mos16(4), y
  sbc mos16(4), x
  sta v0
  lda mos16(6), y
  sbc mos16(6), x
  BYDIFF 0
  lda b1
  sta <__rc2
  ldy b0
  ldx r1
  lda r0
  jmp >FixedDiv
