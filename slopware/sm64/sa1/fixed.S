// 16.16 fixed point, what tools/fixfloat.py makes of the game's floats. test/fixed_pc.c is the same in C.
//   a: A low, X high; b: Y low, __rc2 high; results in A, X
#define MA >0x002251
#define MB >0x002253
#define P0 >0x002306
#define P1 >0x002308
#define al <0xa0
#define ah <0xa2
#define bl <0xa4
#define bh <0xa6
#define r0 <0xa8
#define r1 <0xaa

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

// The low halves count as signed, the high ones are 1 more if they are negative. Then all four products
// are what the SA-1 multiplies.
FN fx_mul
  sta al
  sty bl
  sta MA
  asl
  txa
  adc #mos16(0)
  sta ah
  tya
  asl
  lda <__rc2
  adc #mos16(0)
  sta bh
  sta MB                // al * bh
  beq 1f                // |b| is less than a half: common
  nop
  lda P0
  sta r0
  lda P1
  sta r1
  tya
  beq 2f                // and b an integer too
  sta MB                // al * bl
  bra 3f
1:
  stz r0
  stz r1
  tya
  sta MB
  nop
  nop
3:
  ldx #mos16(0)
  lda P1
  bpl 4f
  dex
4:
  clc
  adc r0
  sta r0
  txa
  adc r1
  sta r1
2:
  lda ah
  beq 9f
  sta MA
  tya
  sta MB                // ah * bl
  lda bh
  tax
  clc
  lda P0
  adc r0
  sta r0
  lda P1
  adc r1
  sta r1
  txa
  sta MB                // ah * bh
  nop
  clc
  lda r1
  adc P0
  tax
  lda r0
  rtl
9:
  ldx r1
  lda r0
  rtl

FN fx_abs
  cpx #mos16(0x8000)
  bcc 1f
  eor #mos16(0xffff)
  clc
  adc #mos16(1)
  tay
  txa
  eor #mos16(0xffff)
  adc #mos16(0)
  tax
  tya
1:
  rtl

// The root of V (32 bits, from 2^30 on) to 24 bits: 16 from a table for the first 10 bits of V and one
// step of Newton's, 8 from the remainder
#define v0  <0xa0
#define v1  <0xa1
#define v2  <0xa2
#define d0  <0xa6       // V - root * root
#define d1  <0xa7
#define d2  <0xa8
#define rt  <0xaa
#define half <0xac
#define qq  <0xae
#define p0  <0xb0
#define p2  <0xb2
#define p3  <0xb3
#define rh  <0xb4       // 24 bits: rl, rh
#define rl  <0xb6
#define s0  <0xb8
.macro REST             // d = V - rt * rt
  lda rt
  sta MA
  sta MB
  sec
  lda v0
  sbc P0
  sta d0
  lda v2
  sbc P1
  sec
  sbc rt                // rt is not negative as the multiplier thinks
  sec
  sbc rt
  sta d2
.endm
.macro RECIPROCAL       // of rt, 15 bits
  lda rt
  asl
  tax
  lda >recip, x
  sec
  ror
  lsr
.endm

FN fx_sqrt
  cpx #mos16(0)
  bmi .Lzero
  bne 1f
  cmp #mos16(0)
  bne 1f
.Lzero:
  lda #mos16(0)
  tax
  rtl
1:
  stx v2
  ldx #mos16(0)         // shifted left by pairs of bits
  ldy v2
  bne 2f
  sta v2
  lda #mos16(0)
  ldx #mos16(8)
2:
  sta v0
  lda v2
3:
  bit #mos16(0xc000)
  bne 4f
  asl v0
  rol
  asl v0
  rol
  inx
  bra 3b
4:
  sta v2
  stx half
  lsr
  lsr
  lsr
  lsr
  lsr
  and #mos16(0xfffe)
  tax
  lda >.Lroots-512, x
  sta rt
  REST
  RECIPROCAL
  sta MA
  lda d1
  sta MB
  nop
  nop
  lda P1
  asl
  xba
  and #mos16(0xff)
  clc
  adc rt
  bcc 2f
  lda #mos16(0xffff)
2:
  sta rt
  REST
3:
  lda d2                // d from 0 to 2 rt
  bpl 4f
  dec rt
  lda rt
  asl
  tax
  lda #mos16(0)
  rol
  tay
  inx
  txa
  clc
  adc d0
  sta d0
  tya
  adc d2
  sta d2
  bra 3b
4:
  lda rt
  asl
  tax
  lda #mos16(0)
  rol
  tay
  cpx d0
  sbc d2
  bcs 5f
  inx                   // 2 rt + 1
  stx s0
  sec
  lda d0
  sbc s0
  sta d0
  sty s0
  lda d2
  sbc s0
  sta d2
  inc rt
  bra 4b
5:
  RECIPROCAL
  sta MA
  lda d2
  lsr
  lda d0
  ror
  lsr
  sta MB
  nop
  nop
  lda P1
  lsr
  lsr
  lsr
  lsr
  lsr
  sta qq
  sta MA                // rt * q * 512 + q * q
  lda rt
  sta MB
  nop
  nop
  lda P1
  clc
  adc qq
  tay                   // rt * q: Y high, X low
  lda P0
  tax
  xba
  and #mos16(0xff00)
  sta p0
  txa
  xba
  and #mos16(0xff)
  sta p2
  tya
  xba
  and #mos16(0xff00)
  ora p2
  sta p2
  asl p0
  rol p2
  lda qq
  sta MB
  nop
  nop
  lda P0
  clc
  adc p0
  sta p0
  lda P1
  adc p2
  sta p2
  sec                   // the remainder
  lda #mos16(0)
  sbc p0
  sta p0
  lda d0
  sbc p2
  sta p2
  lda rt
  xba
  tax
  and #mos16(0xff)
  sta rh
  txa
  and #mos16(0xff00)
  clc
  adc qq
  sta rl
  bcc 6f
  inc rh
6:
  lda p2
  bmi 8f
7:
  lda rl                // from 0 to 2 root
  asl
  tax
  lda rh
  rol
  tay
  cpx p0
  sbc p2
  bcs 10f
  inx
  stx s0
  sty qq
  sec
  lda p0
  sbc s0
  sta p0
  lda p2
  sbc qq
  sta p2
  inc rl
  bne 7b
  inc rh
  bra 7b
8:
  lda rl
  bne 1f
  dec rh
1:
  dec rl
  lda rl
  asl
  tax
  lda rh
  rol
  tay
  inx
  stx s0
  sty qq
  clc
  lda p0
  adc s0
  sta p0
  lda p2
  adc qq
  sta p2
  bmi 8b
10:
  lda rl
  ldx half
  beq 12f
11:
  lsr rh
  ror
  dex
  bne 11b
12:
  ldx rh
  rtl
.Lroots:
  .incbin "roots.bin"

// The quotient, rounded towards 0. The divisor is shifted to 2^29..2^30; then there are F more bits of
// a / divisor to find, 13 at a time by multiplication with its reciprocal, which is never too large
#define num <0xa0       // the rest
#define nu2 <0xa2
#define dl  <0xa8
#define dh  <0xaa
#define sgn <0xac
#define bits <0xae      // F
#define dhs <0xb0       // dh as fx_mul's high halves
#define rcp <0xb2
#define ql  <0xb4
#define qh  <0xb6
#define pw  <0xb8
#define dg  <0xba
#define bit0 <0xbc     // the divisor's low word, positive
.macro SCALE lo, hi     // times pw, a power of two: MA is pw
  lda \lo
  sta MB
  asl
  lda #mos16(0)
  bcc .Lp\@
  lda pw
.Lp\@:
  clc
  adc P1
  tay
  lda P0
  sta \lo
  lda \hi
  sta MB
  nop
  nop
  tya
  clc
  adc P0
  sta \hi
.endm

FN fx_div
  sta num
  sty dl
  txa
  eor <__rc2
  sta sgn
  txa
  bpl 1f
  eor #mos16(0xffff)
  tax
  lda num
  eor #mos16(0xffff)
  inc
  sta num
  bne 1f
  inx
1:
  stx nu2
  lda <__rc2
  bpl 2f
  eor #mos16(0xffff)
  tax
  tya
  eor #mos16(0xffff)
  inc
  sta dl
  bne 3f
  inx
3:
  txa
2:
  sta dh
  lda dl
  sta bit0
  lda dh
  ldx #mos16(16)
  tay
  bne 1f
  lda dl
  bne 2f
  jmp .Ltoobig
2:
  stz dl
  ldx #mos16(32)
1:
  cmp #mos16(0x4000)
  bcc 2f
  lsr
  ror dl
  dex
  bra 1b
2:
  cmp #mos16(0x2000)
  bcs 3f
  asl dl
  rol
  inx
  bra 2b
3:
  sta dh
  stx bits
  cpx #mos16(16)
  bcs 1f
  jmp .Lbitwise         // the divisor has lost bits
1:
  txa                   // might the quotient be too large?
  sec
  sbc #mos16(28)
  beq 2f
  bcc 2f
  tax
  lda dh
3:
  lsr
  dex
  bne 3b
  cmp nu2
  beq 4f
  bcs 2f
4:
  jmp .Lbitwise
2:
  lda dl
  asl
  lda dh
  adc #mos16(0)
  sta dhs
  lda dl                // its first 16 bits
  asl
  sta ql
  lda dh
  rol
  asl ql
  rol
  asl
  tax
  lda >recip, x
  sec
  ror
  lsr
  dec                   // the table is for 1 more than this
  sta rcp
  stz ql
  stz qh
1:                      // the whole part, up to 3
  lda num
  cmp dl
  lda nu2
  sbc dh
  bcc .Ldigit
  sta nu2
  lda num
  sec
  sbc dl
  sta num
  inc ql
  bra 1b

.Ldigit:
  lda num
  asl
  lda nu2
  rol
  sta MA
  lda rcp
  sta MB
  lda bits
  cmp #mos16(13)
  bcc 1f
  sbc #mos16(13)
  sta bits
  lda P1
  sta dg
  lda #mos16(8192)
  bra 3f
1:                      // the last one is shorter
  asl
  tax
  stz bits
  lda P1
  jmp (mos16(.Lshifts), x)
.Lshifts:
  .short mos16(.Ls0), mos16(.Ls1), mos16(.Ls2), mos16(.Ls3), mos16(.Ls4), mos16(.Ls5), mos16(.Ls6)
  .short mos16(.Ls7), mos16(.Ls8), mos16(.Ls9), mos16(.Ls10), mos16(.Ls11), mos16(.Ls12)
.Ls0:
  lsr
.Ls1:
  lsr
.Ls2:
  lsr
.Ls3:
  lsr
.Ls4:
  lsr
.Ls5:
  lsr
.Ls6:
  lsr
.Ls7:
  lsr
.Ls8:
  lsr
.Ls9:
  lsr
.Ls10:
  lsr
.Ls11:
  lsr
.Ls12:
  lsr
  sta dg
  lda >.Lpowers, x
3:
  sta pw
  sta MA
  SCALE num, nu2
  SCALE ql, qh
  lda dg                // the rest - digit * divisor
  sta MA
  lda dl
  sta MB
  sec
  lda num
  sbc P0
  sta num
  lda nu2
  sbc P1
  sta nu2
  lda dhs
  sta MB
  sec
  lda nu2
  sbc P0
  sta nu2
4:
  lda num
  cmp dl
  lda nu2
  sbc dh
  bcc 5f
  sta nu2
  lda num
  sec
  sbc dl
  sta num
  inc dg
  bra 4b
5:
  lda ql
  clc
  adc dg
  sta ql
  bcc 6f
  inc qh
6:
  lda bits
  beq 7f
  jmp .Ldigit
7:
  ldx qh
  lda ql
.Lsign:
  ldy sgn
  bpl 7f
  eor #mos16(0xffff)
  clc
  adc #mos16(1)
  tay
  txa
  eor #mos16(0xffff)
  adc #mos16(0)
  tax
  tya
7:
  rtl
.Lpowers:
  .short 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096
.Ltoobig:
  lda #mos16(0xffff)
  ldx #mos16(0x7fff)
  bra .Lsign

// Divisors from 16384 on, and quotients that may not fit: bit by bit
#define v0w <0xb0
#define v1w <0xb2
#define rel <0xb4
#define reh <0xb6
.Lbitwise:
  lda bits              // the divisor as it was
  sec
  sbc #mos16(16)
  beq 3f
  bcs 2f
  jmp .Lhuge
2:
  tax
1:
  lsr dh
  ror dl
  dex
  bne 1b
3:
.Lplain:
  stz rel
  stz reh
  stz v0w
  lda num
  sta v1w
  lda nu2
  sta s0
  ldy #mos16(48)
5:
  asl v0w
  rol v1w
  rol s0
  rol rel
  rol reh
  sec
  lda rel
  sbc dl
  tax
  lda reh
  sbc dh
  bcc 6f
  sta reh
  stx rel
  inc v0w
6:
  dey
  bne 5b
  lda s0
  bne .Ltoobig
  ldx v1w
  bmi .Ltoobig
  lda v0w
  bra .Lsign
.Lhuge:
  lda <__rc2            // the shift lost bits: take it from the start again
  bmi 1f
  sta dh
  bra 2f
1:
  eor #mos16(0xffff)
  ldx bit0
  bne 3f
  inc
3:
  sta dh
2:
  lda bit0
  sta dl
  bra .Lplain
