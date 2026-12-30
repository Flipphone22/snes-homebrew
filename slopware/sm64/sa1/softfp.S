// IEEE single precision for the SA-1, round to nearest even, bit for bit what the N64 computes.
//   a: A low, X high; b: Y low, __rc2 high; results in A, X.
// $C0-$DB of the direct page are this file's. The bytes $C0, $C5 and $D4 are 0 from the start on
// (crt0.S) and never written: a word read at $C0 is a's low word << 8, one at $C2 the middle ones.
// The rare cases (denormals, infinities, overflow) go to slow_* in softslow.c.
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306
#define P1  0x002308
#define alo <0xc0       // a's mantissa << 8, low word
#define al  <0xc1
#define ahi <0xc2       // and high word, with the exponent's last bit for the hidden one
#define ah  <0xc3
#define blo <0xc5       // the same for b
#define bl  <0xc6
#define bhi <0xc7
#define bh  <0xc8
#define ex  <0xca
#define ma  <0xcc
#define w0  <0xce
#define w1  <0xd0
#define w1b <0xd1
#define w2  <0xd2
#define w2b <0xd3       // w2's high byte: 0 follows
#define mb  <0xd6
#define pw  <0xd8
#define ml  <0xda

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

.macro SLOW fn
  lda bh
  sta <__rc2
  ldy bl
  ldx ah
  lda al
  jmp >\fn
.endm

.section .text.__mulsf3,"0x20000006",@progbits
9:                      // in reach of the branches at the start
  jmp .Lmulspecial
.globl __mulsf3
__mulsf3:
  sta al
  stx ah
  sty bl
  lda <__rc2
  sta bh
  and #mos16(0x7f80)
  beq 9b
  cmp #mos16(0x7f80)
  beq 9b
  sta ex
  txa
  and #mos16(0x7f80)
  beq 9b
  cmp #mos16(0x7f80)
  beq 9b
  clc
  adc ex
  sta ex                // both exponents
  lda al                // mantissas with a signed low word
  sta >MA
  asl
  txa
  and #mos16(0x7f)
  ora #mos16(0x80)
  adc #mos16(0)
  sta ma
  tya
  sta >MB               // low * low
  asl
  lda bh
  and #mos16(0x7f)
  ora #mos16(0x80)
  adc #mos16(0)
  sta mb
  ldx #mos16(0)
  lda >P0
  sta w0
  lda >P1
  sta w1
  bpl 1f
  dex
1:
  lda mb
  sta >MB               // low * high
  clc
  lda w1
  adc >P0
  sta w1
  txa
  adc >P1
  sta w2
  lda ma
  sta >MA
  tya
  sta >MB               // high * low
  clc
  lda w1
  adc >P0
  sta w1
  lda w2
  adc >P1
  sta w2
  lda mb
  sta >MB               // high * high
  clc
  lda w2
  adc >P0
  bmi 3f
  asl w0                // below 2 ** 47
  rol w1
  rol
  sta w2
  sec
  lda ex
  sbc #mos16(0x4000)
  bcs 4f
9:
  jmp .Lmulspecial
3:
  sta w2
  sec
  lda ex
  sbc #mos16(0x3f80)
  bcc 9b
4:
  cmp #mos16(0x7f00)
  bcs 9b
  sta ex                // (exponent - 1) << 7: the hidden bit adds 1
  lda w1
  and #mos16(0xff)
  cmp #mos16(0x80)
  bcc 6f
  bne 5f
  lda w0
  bne 5f
  lda w1b               // a tie: to even
  lsr
  bcc 6f
5:
  lda w2b
  clc
  adc ex
  ldy w1b
  iny
  bne 1f
  inc
  bra 1f
6:
  lda w2b
  clc
  adc ex
  ldy w1b
1:
  tax
  lda ah
  eor bh
  bpl 2f
  txa
  ora #mos16(0x8000)
  tax
2:
  tya
  rtl
.Lmulspecial:
  lda ah                // 0 times something finite
  and #mos16(0x7f80)
  cmp #mos16(0x7f80)
  beq 2f
  lda bh
  and #mos16(0x7f80)
  cmp #mos16(0x7f80)
  beq 2f
  lda ah
  asl
  ora al
  beq 1f
  lda bh
  asl
  ora bl
  bne 2f
1:
  lda ah
  eor bh
  and #mos16(0x8000)
  tax
  lda #mos16(0)
  rtl
2:
  SLOW slow_mulsf3

FN __subsf3
.globl __addsf3
  pha
  lda <__rc2
  eor #mos16(0x8000)
  sta <__rc2
  pla
__addsf3:
  sta al
  stx ah
  txa
  and #mos16(0x7fff)
  sta ma
  lda <__rc2
  and #mos16(0x7fff)
  cmp ma
  bcc 2f                // |a| > |b|
  bne 1f
  cpy al
  bcc 2f
  beq 2f
1:                      // the larger one first
  sta ma
  lda al
  sty al
  tay
  lda <__rc2
  sta ah
  txa
  bra 3f
2:
  lda <__rc2
3:
  sta bh
  sty bl
  lda ma
  cmp #mos16(0x7f80)
  bcs .Laddslow
  and #mos16(0x7f80)
  sta ex
  lda bh
  and #mos16(0x7f80)
  beq .Laddzero
  sta mb
  sec
  lda ex
  sbc mb                // exponents' difference << 7
  cmp #mos16(26*128)
  bcs .Ladda
  asl
  xba
  tax                   // difference
  lda bh
  eor ah
  sta pw                // bit 15: a subtraction
  lda bhi
  ora #mos16(0x8000)
  cpx #mos16(2)
  bcs .Lshift
  ldy blo
  sty ml
  cpx #mos16(0)
  beq 1f
  lsr
  ror ml
1:
  jmp .Laligned
.Ladda:                 // b is too small to matter
  ldx ah
  lda al
  rtl
.Laddzero:              // b is 0 or a denormal
  lda bh
  asl
  ora bl
  bne .Laddslow
  lda ma                // so is a?
  cmp #mos16(0x80)
  bcs .Ladda
  ora al
  bne .Laddslow
  lda ah
  and bh
  tax
  lda #mos16(0)
  rtl
.Laddslow:
  SLOW slow_addsf3
.Lshift:                // b >> x, by a multiplication with 2 ** (16 - x)
  cpx #mos16(16)
  bcs 5f
  sta mb
  txa
  asl
  tax
  lda >powers16,x
  sta >MA
  sta w0
  lda blo
  sta >MB
  asl                   // its sign
  lda >P1
  bcc 4f
  clc
  adc w0
4:
  sta ml
  lda >P0
  beq 4f
  lda #mos16(1)         // bits below the last eight: enough to know there were some
  tsb ml
4:
  lda mb
  sta >MB
  nop
  lda >P0
  ora ml
  sta ml
  lda >P1
  clc
  adc w0
  bra .Laligned
5:
  ldy blo               // 16 or more: the high word moves down
  beq 6f
  ora #mos16(1)
6:
  cpx #mos16(16)
  beq 8f
7:
  lsr
  bcc 9f
  ora #mos16(1)
9:
  dex
  cpx #mos16(16)
  bne 7b
8:
  sta ml
  lda #mos16(0)
.Laligned:
  sta mb
  lda ahi
  ora #mos16(0x8000)
  bit pw
  bmi .Lsubtract
  tax
  clc
  lda alo
  adc ml
  sta w1
  txa
  adc mb
  sta w2
  bcs 1f
  jmp .Lround
1:
  ror w2
  ror w1
  bcc 1f
  lda #mos16(1)
  tsb w1
1:
  lda ex
  clc
  adc #mos16(0x80)
  sta ex
  cmp #mos16(0x7f80)
  bcs 1f
  jmp .Lround
1:
  lda ah                // infinity
  and #mos16(0x8000)
  ora #mos16(0x7f80)
  tax
  lda #mos16(0)
  rtl
.Lnothing:              // x - x = +0
  tax
  rtl
.Lsubtract:
  tax
  sec
  lda alo
  sbc ml
  sta w1
  txa
  sbc mb
.Lnormalize:            // A, w1: the mantissa; its flags are set
  bmi 5f
  bne 2f
  lda ex                // the high word is gone
  sec
  sbc #mos16(16*128)
  sta ex
  lda w1
  beq .Lnothing
  stz w1
  cmp #mos16(0)
  bmi 5f
2:
  cmp #mos16(0x100)
  bcs 3f
  sta w2
  lda ex                // eight bits at once
  sec
  sbc #mos16(8*128)
  sta ex
  lda w1
  and #mos16(0xff)
  xba
  tax
  lda w1b               // w1's high byte and w2's low one
  stx w1
  cmp #mos16(0)
  bmi 5f
3:
  ldx #mos16(0)
4:
  inx
  asl w1
  rol
  bpl 4b
  sta w2
  txa
  xba
  lsr
  eor #mos16(0xffff)
  sec
  adc ex
  sta ex
  bra 6f
5:
  sta w2
  lda ex
6:
  bmi .Lunder
  beq .Lunder
.Lround:                // w2, w1: the mantissa << 8, ex: the exponent, ah: the sign
  lda w1
  and #mos16(0xff)
  cmp #mos16(0x80)
  bcc 2f
  bne 1f
  lda w1b
  lsr
  bcc 2f
1:
  lda w2b
  ldy w1b
  iny
  bne 3f
  inc
  bra 3f
2:
  lda w2b
  ldy w1b
3:
  clc
  adc ex
  sec
  sbc #mos16(0x80)
  tax
  lda ah
  bpl 4f
  txa
  ora #mos16(0x8000)
  tax
4:
  tya
  rtl
.Lunder:                // a denormal
  SLOW slow_addsf3

// integers
.globl __floatunsisf, __floatsisf
__floatunsisf:
  stz ah
  cpx #mos16(0)
  bmi .Lwide
__floatsisf:
  stx ah
  cpx #mos16(0)
  beq 1f
  bpl .Lwide
  eor #mos16(0xffff)
  inc
  bne 2f
  txa                   // -65536 * n
  eor #mos16(0xffff)
  inc
  tax
  lda #mos16(0)
  bra .Lwide
2:
  cpx #mos16(-1)
  beq 3f
  tay
  txa
  eor #mos16(0xffff)
  tax
  tya
.Lwide:                 // the magnitude in X, A: as after a subtraction
  sta w1
  lda #mos16((31+127)*128)
  sta ex
  txa
  bra .Lnormalize
1:
  cmp #mos16(0)
  beq 9f
3:
  ldy #mos16((15+127)*128)
  cmp #mos16(256)
  bcs 4f
  xba
  ldy #mos16((7+127)*128)
4:
  cmp #mos16(0)
  bmi 6f
  sty ex
  ldx #mos16(0)
5:
  inx
  asl
  bpl 5b
  sta w2
  txa
  xba
  lsr
  eor #mos16(0xffff)
  sec
  adc ex
  tay
  lda w2
6:
  sta w2
  tya
  clc
  adc w2b
  sec
  sbc #mos16(0x80)
  ldx ah
  bpl 7f
  ora #mos16(0x8000)
7:
  tax
  lda w2
  xba
  and #mos16(0xff00)
  rtl
9:
  tax
  rtl

.section .rodata.powers16,"a",@progbits
.globl powers16
powers16:
  .short 0, 32768, 16384, 8192, 4096, 2048, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2, 1

// a / b, bit by bit
FN __divsf3
  sta al
  stx ah
  sty bl
  lda <__rc2
  sta bh
  txa
  and #mos16(0x7f80)
  beq 8f
  cmp #mos16(0x7f80)
  beq 9f
  sta ex
  lda bh
  and #mos16(0x7f80)
  beq 9f
  cmp #mos16(0x7f80)
  beq 9f
  sta mb
  clc
  lda ex
  adc #mos16(0x3f80-0x80)
  sec
  sbc mb
  sta ex                // exponent - 1, for a quotient from 1 on
  bmi 9f
  beq 9f
  cmp #mos16(0x7f00-0x80)
  bcs 9f
  lda ah
  and #mos16(0x7f)
  ora #mos16(0x80)
  sta ma                // the rest: ma, w0
  lda bh
  and #mos16(0x7f)
  ora #mos16(0x80)
  sta mb                // by mb, bl
  lda al
  sta w0
  cmp bl
  lda ma
  sbc mb
  bcs 7f
  asl w0                // below 1
  rol ma
  lda ex
  sec
  sbc #mos16(0x80)
  sta ex
  bra 7f
8:                      // 0 / something
  lda ah
  asl
  ora al
  bne 9f
  lda bh
  and #mos16(0x7f80)
  beq 9f
  cmp #mos16(0x7f80)
  beq 9f
  lda ah
  eor bh
  and #mos16(0x8000)
  tax
  lda #mos16(0)
  rtl
9:
  SLOW slow_divsf3
7:
  stz w1
  ldy #mos16(8)
  jsr .Lbits            // 8 bits, the first of them 1
  lda w1
  sta pw
  stz w1
  ldy #mos16(16)
  jsr .Lbits
  lda w0                // twice the rest against b; they cannot be the same
  cmp bl
  lda ma
  sbc mb
  bcc 4f
  inc w1
  bne 4f
  inc pw
4:
  clc
  lda pw
  adc ex
  sta ex
  lda ah
  eor bh
  and #mos16(0x8000)
  ora ex
  tax
  lda w1
  rtl
.Lbits:
  sec
  lda w0
  sbc bl
  tax
  lda ma
  sbc mb
  bcc 1f
  stx w0
  sta ma
1:
  rol w1
  asl w0
  rol ma
  dey
  bne .Lbits
  rts

// comparisons: < 0, 0 or > 0 in A and X. NaN does not come up.
FN __ltsf2
.globl __lesf2, __gtsf2, __gesf2, __cmpsf2
__lesf2:
__gtsf2:
__gesf2:
__cmpsf2:
  sta al
  txa
  eor <__rc2
  bmi 3f
  cpx <__rc2
  bne 1f
  cpy al
  beq 4f
  bcs 2f                // |a| < |b|
  bra 5f
1:
  bcc 2f
5:                      // |a| > |b|
  txa
  bmi 6f
7:
  ldx #mos16(0)
  lda #mos16(1)
  rtl
2:
  txa
  bmi 7b
6:
  lda #mos16(-1)
  tax
  rtl
3:                      // the signs differ: both may be 0
  stx ah
  tya
  ora al
  bne 8f
  txa
  ora <__rc2
  asl
  beq 4f
8:
  txa
  bmi 6b
  bra 7b
4:
  lda #mos16(0)
  tax
  rtl

FN __eqsf2
.globl __nesf2
__nesf2:
  sta al
  cpy al
  bne 1f
  cpx <__rc2
  beq 2f
  cmp #mos16(0)
  bne 1f
  txa
  ora <__rc2
  asl
  bne 1f
2:
  lda #mos16(0)
  tax
  rtl
1:
  ldx #mos16(0)
  lda #mos16(1)
  rtl

FN __unordsf2
  lda #mos16(0)
  tax
  rtl

// to an integer, towards 0
FN __fixsfsi
  sta al
  stx ah
  txa
  and #mos16(0x7f80)
  sec
  sbc #mos16(0x3f80)
  bcc 1f                // below 1
  cmp #mos16(14*128)
  bcs 2f
  asl                   // the exponent, 0 to 13
  xba
  asl
  tax
  lda >powers2,x
  sta >MA
  sta w0
  lda ahi
  ora #mos16(0x8000)
  sta >MB               // the upper 16 bits of the mantissa * 2 ** (e + 1)
  lda w0
  clc
  adc >P1
  ldx ah
  bmi 3f
  ldx #mos16(0)
  rtl
3:
  eor #mos16(0xffff)
  inc
  ldx #mos16(-1)
  rtl
1:
  lda #mos16(0)
  tax
  rtl
2:
  lda al
  ldx ah
  jmp >slow_fixsfsi

.section .rodata.powers2,"a",@progbits
.globl powers2
powers2:
  .short 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384
