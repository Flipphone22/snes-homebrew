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

