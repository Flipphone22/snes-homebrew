// Division. The SA-1 divides 15 by 16 bits; the rest is multiplication with a reciprocal from a
// table (tools/genrecip.py) that is never too large, and the remainder says what is missing.
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306
#define P1  0x002308
#define MODE 0x002250
#define al  <0xe0
#define ah  <0xe2
#define bl  <0xe4
#define bh  <0xe6
#define ql  <0xe8
#define qh  <0xea
#define rl  <0xec
#define rh  <0xee
#define pl  <0xf0
#define ph  <0xf2
#define pw  <0xf4
#define rt  <0xf6
#define dl  <0xf8
#define dh  <0xfa
#define tt  <0xfc
#define sg  <0xfe

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

// x * y, unsigned: the high word in A, the low one in P0
.macro UMUL x, y
  lda \x
  sta >MA
  lda \y
  sta >MB
  ldx \x
  bpl 91f
  lda \y
  bra 92f
91:
  lda #mos16(0)
92:
  ldx \y
  bpl 93f
  clc
  adc \x
93:
  clc
  adc >P1
.endm

// 2 ** (leading zeros) of the word at \x, not 0, to pw
.macro NORMAL x
  lda \x
  cmp #mos16(256)
  bcc 91f
  xba
  and #mos16(255)
  tax
  lda >powers,x
  and #mos16(255)
  bra 92f
91:
  tax
  lda >powers,x
  xba
  and #mos16(65280)
92:
  sta pw
.endm

// p = r * (65535 + rt) / 131072 or a little less
.macro ESTIMATE
  UMUL rl, rt
  sta tt
  UMUL rh, rt
  tay
  clc
  lda >P0
  adc tt
  sta pl
  tya
  adc #mos16(0)
  sta ph
  clc
  lda pl
  adc rl
  sta pl
  lda ph
  adc rh
  ror
  sta ph
  ror pl
  lda rh
  lsr
  sta tt
  clc                   // one more
  lda pl
  sbc tt
  sta pl
  bcs 94f
  dec ph
94:
.endm

.section .rodata.powers,"a",@progbits
.globl powers
powers:
  .byte 0, 128, 64, 64
  .fill 4, 1, 32
  .fill 8, 1, 16
  .fill 16, 1, 8
  .fill 32, 1, 4
  .fill 64, 1, 2
  .fill 128, 1, 1
  .byte 0

.section .recip,"a",@progbits
.globl recip
recip:
  .incbin "recip.bin"

// a / b: the quotient in q, the rest in r; all registers used
FN sa1_divide
  lda bh
  beq 1f
  jmp .Lwide
1:
  lda al
  sta rl
  lda ah
  sta rh
  stz ql
  stz qh
  bne 1f
  jmp .Lshort
1:
  lda bl
  cmp #mos16(2)
  bcs 1f
  lda al                // by 1 (or by 0)
  sta ql
  lda ah
  sta qh
  stz rl
  stz rh
  rtl
1:
  lda rh
  cmp bl
  bcc 1f
  ldx rh
  bmi .Llarge
  ldx #mos16(1)         // the quotient's upper word; what is left of a's is below b
  txa
  sta >MODE
  lda rh
  sta >MA
  lda bl
  sta >MB
  nop
  nop
  lda >P0
  sta qh
  lda >P1
  sta rh
  lda #mos16(0)
  sta >MODE
1:
  lda bl
  bmi 1f
  cmp #mos16(129)
  bcs 2f
  jmp .Lbytes
.Llarge:
  jmp .Lloop
1:
  sta pl
  lda rh
  sta ph
  bra 4f
2:
  NORMAL bl
  sta >MA
  lda bl
  sta >MB
  nop
  nop
  lda >P0
  sta pl                // b, normalised
  lda rh
  sta >MB
  nop
  nop
  lda >P0
  sta ph
  lda rl
  sta >MB
  bpl 3f
  lda ph
  clc
  adc pw
  sta ph
3:
  clc
  lda ph
  adc >P1
  sta ph                // and as much of a
4:
  lda pl
  dec
  asl
  tax
  lda >recip, x
  dec
  sta rt
  UMUL ph, rt
  clc
  adc ph
  sta ql                // right, or a little too small
  UMUL ql, bl
  sta tt
  sec
  lda rl
  sbc >P0
  sta rl
  lda rh
  sbc tt
  sta rh
5:
  lda rh
  bne 6f
  lda rl
  cmp bl
  bcc 7f
6:
  inc ql
  sec
  lda rl
  sbc bl
  sta rl
  bcs 5b
  dec rh
  bra 5b
7:
  rtl
.Lbytes:                // b is up to 128: a byte at a time
  lda #mos16(1)
  sta >MODE
  lda rl+1
  sta >MA
  lda bl
  sta >MB
  nop
  nop
  lda >P0
  xba
  sta ql
  lda >P1
  xba
  sta tt
  lda rl
  and #mos16(255)
  ora tt
  sta >MA
  lda bl
  sta >MB
  clc
  lda ql
  nop
  adc >P0
  sta ql
  lda >P1
  sta rl
  stz rh
  lda #mos16(0)
  sta >MODE
  rtl
.Lloop:
  NORMAL bl
  sta >MA
  lda bl
  sta >MB
  asl pw
  lda >P0
  asl
  tax
  lda >recip,x
  sta rt
.Lround:
  ESTIMATE
  UMUL pl, pw           // d = p * 2 ** (zeros + 1) >> 16
  sta tt
  UMUL ph, pw
  tay
  clc
  lda >P0
  adc tt
  sta dl
  tya
  adc #mos16(0)
  sta dh
  ora dl
  bne 1f
  inc dl                // r is larger than b here
1:
  clc
  lda ql
  adc dl
  sta ql
  lda qh
  adc dh
  sta qh
  UMUL dl, bl           // r -= d * b
  sta tt
  sec
  lda rl
  sbc >P0
  sta rl
  lda rh
  sbc tt
  sta rh
  lda dh
  beq 1f
  sta >MA
  lda bl
  sta >MB
  sec
  lda rh
  sbc >P0
  sta rh
1:
  lda rh
  beq .Lshort
  jmp .Lround
.Lshort:                // r has 16 bits: the SA-1 can
  lda rl
  cmp bl
  bcc .Ldone
  lda #mos16(1)
  sta >MODE
  lda rl
  bmi 2f
  sta >MA
  lda bl
  sta >MB
  clc
  lda ql
  nop
  adc >P0
  sta ql
  bcc 1f
  inc qh
1:
  lda >P1
  sta rl
  lda #mos16(0)
  sta >MODE
.Ldone:
  rtl
2:
  lsr                   // half of it, twice
  sta >MA
  lda bl
  sta >MB
  lsr rl                // the lowest bit
  nop
  lda >P0
  bcs 1f
  asl
  adc ql
  sta ql
  bcc 3f
  inc qh
3:
  lda >P1
  asl
  bra 4f
1:
  asl
  clc
  adc ql
  sta ql
  bcc 3f
  inc qh
3:
  lda >P1
  sec
  rol
4:
  sta rl
  bcs 5f
  cmp bl
  bcc 6f
5:
  sbc bl
  sta rl
  inc ql
  bne 6f
  inc qh
6:
  lda #mos16(0)
  sta >MODE
  rtl

.Lwide:                 // the quotient has 16 bits
  lda al
  sta rl
  lda ah
  sta rh
  stz ql
  stz qh
  lda al
  cmp bl
  lda ah
  sbc bh
  bcc .Ldone
  NORMAL bh
  UMUL bl, pw
  sta tt
  lda bh
  sta >MA
  lda pw
  sta >MB
  clc
  lda tt
  adc >P0
  asl
  tax
  lda >recip,x
  sta rt
  ESTIMATE
  asl pw
  bne 1f
  lda ph
  bra 2f
1:
  UMUL ph, pw
2:
  sta ql
  beq 3f
  UMUL ql, bl
  sta tt
  sec
  lda rl
  sbc >P0
  sta rl
  lda rh
  sbc tt
  sta rh
  lda ql
  sta >MA
  lda bh
  sta >MB
  sec
  lda rh
  sbc >P0
  sta rh
3:
  sec
  lda rl
  sbc bl
  tax
  lda rh
  sbc bh
  bcc 4f
  sta rh
  stx rl
  inc ql
  bra 3b
4:
  rtl

FN __udivsi3
  sta al
  stx ah
  sty bl
  lda <__rc2
  sta bh
  jsl sa1_divide
  ldx qh
  lda ql
  rtl

FN __umodsi3
  sta al
  stx ah
  sty bl
  lda <__rc2
  sta bh
  jsl sa1_divide
  ldx rh
  lda rl
  rtl

// |a| and |b| to a and b
FN sa1_magnitudes
  sta al
  stx ah
  cpx #mos16(0)
  bpl 1f
  sec
  lda #mos16(0)
  sbc al
  sta al
  lda #mos16(0)
  sbc ah
  sta ah
1:
  sty bl
  lda <__rc2
  sta bh
  bpl 1f
  sec
  lda #mos16(0)
  sbc bl
  sta bl
  lda #mos16(0)
  sbc bh
  sta bh
1:
  rtl

FN __divsi3
  pha
  txa
  eor <__rc2
  sta sg
  pla
  jsl sa1_magnitudes
  jsl sa1_divide
  lda sg
  bmi 1f
  ldx qh
  lda ql
  rtl
1:
  sec
  lda #mos16(0)
  sbc ql
  tay
  lda #mos16(0)
  sbc qh
  tax
  tya
  rtl

FN __modsi3
  stx sg
  jsl sa1_magnitudes
  jsl sa1_divide
  lda sg
  bmi 1f
  ldx rh
  lda rl
  rtl
1:
  sec
  lda #mos16(0)
  sbc rl
  tay
  lda #mos16(0)
  sbc rh
  tax
  tya
  rtl

// 16 bits: a in A, b in X
FN __udivhi3
  sta al
  stz ah
  stx bl
  stz bh
  jsl sa1_divide
  lda ql
  rtl

FN __umodhi3
  sta al
  stz ah
  stx bl
  stz bh
  jsl sa1_divide
  lda rl
  rtl

FN sa1_magnitudes16
  stz ah
  stz bh
  cmp #mos16(0)
  bpl 1f
  eor #mos16(65535)
  inc
1:
  sta al
  txa
  bpl 1f
  eor #mos16(65535)
  inc
1:
  sta bl
  rtl

FN __divhi3
  stx sg
  tay
  eor sg
  sta sg
  tya
  jsl sa1_magnitudes16
  jsl sa1_divide
  lda ql
  ldx sg
  bpl 1f
  eor #mos16(65535)
  inc
1:
  rtl

FN __modhi3
  sta sg
  jsl sa1_magnitudes16
  jsl sa1_divide
  lda rl
  ldx sg
  bpl 1f
  eor #mos16(65535)
  inc
1:
  rtl

// fixed_t FixedReciprocal(fixed_t v): 0xFFFFFFFF / v, but with only v's highest 16 bits; 0 for 0
FN FixedReciprocal
  cpx #mos16(0)
  bne FixedReciprocalBig
  jmp >FixedReciprocalSmall

.globl FixedReciprocalBig
FixedReciprocalBig:
  sta al
  stx ah
  NORMAL ah
  UMUL al, pw
  sta tt
  lda ah
  sta >MA
  lda pw
  sta >MB
  clc
  lda tt
  adc >P0
  dec                   // n - 1; n is at least 32768
  bmi 1f
  lda #mos16(65535)     // it is 32768
  bra 2f
1:
  asl
  tax
  lda >recip,x
  dec
2:
  sta rt                // (65536 + rt) * 2 ** zeros / 65536
  UMUL rt, pw
  clc
  adc pw
  ldx #mos16(0)
  rtl

// uint16_t sa1_slope(uint16_t n, uint16_t d): 2048 * n / d, n being less than d
// By a table of 2 ** 27 / d (tools/mkrom.py), below d = 2048 of less: n is as much larger there
#define SLOPES 0xf90000
FN sa1_slope
  sta al
  stx bl
  cpx #mos16(2048)
  bcc 5f
  txa
  asl
  bcc 1f
  jmp 3f
1:
  tax
  lda >SLOPES, x
  sta >MA
  asl
  lda al
  sta >MB
  bcs 1f                // the table's words are unsigned
  lda #mos16(0)
1:
  clc
  adc >P1
  sta ql
  lda al
.Lslopesure:            // the table's fraction, which is missing, adds less than n / 65536
  clc
  adc >P0
  bcs 1f
  lda ql
  rtl
1:
  lda ql                // right or one too small
  sta >MA
  lda bl
  sta >MB
  lda al                // the rest, 2048 * n - ql * d, in 16 bits
  xba
  asl
  asl
  asl
  and #mos16(63488)
  sec
  sbc >P0
  cmp bl
  lda ql
  adc #mos16(0)
  rtl
5:
  cpx #mos16(128)
  bcc 1f
  asl
  asl
  asl
  asl
  bra 2f
1:
  xba
  cpx #mos16(8)
  bcs 2f
  asl
  asl
  asl
2:
  sta tt
  txa
  asl
  tax
  lda >SLOPES, x
  sta >MA
  asl
  lda tt
  sta >MB
  bcs 1f
  lda #mos16(0)
1:
  clc
  adc >P1
  sta ql
  lda tt
  bra .Lslopesure
3:
  ldx #mos16(0)         // too large for the check below
  stz bh
  lda al
  xba
  asl
  asl
  asl
  and #mos16(63488)
  tay
  lda al
  lsr
  lsr
  lsr
  lsr
  lsr
  sta ah
  sty al
  jsl sa1_divide
  lda ql
  rtl

// uint32_t SA1_Reciprocal(uint16_t v): 0xFFFFFFFF / v
FN FixedReciprocalSmall
.globl SA1_Reciprocal
SA1_Reciprocal:
  cmp #mos16(32769)
  bcc 1f
  dec
  asl
  tax
  lda >recip,x
  dec
  ldx #mos16(1)
  rtl
1:
  tax
  bne 1f
  rtl
1:
  sta bl
  NORMAL bl
  sta >MA
  lda bl
  sta >MB
  nop
  nop
  lda >P0
  sta bh                // n
  dec
  bmi 1f
  lda pw                // a power of two
  asl
  dec
  tax
  lda #mos16(65535)
  rtl
1:
  asl
  tax
  lda >recip,x
  dec
  sta rt
  sta >MA
  lda bh
  sta >MB
  lda #mos16(65535)     // the rest, less than n
  sec
  sbc >P0
  sta rl
  UMUL rt, pw
  clc
  adc pw
  sta qh
  lda >P0
  sta ql
  lda rl
  cmp bl
  bcc 2f
  lda #mos16(1)
  sta >MODE
  lsr rl
  lda rl
  sta >MA
  lda bl
  sta >MB
  lda #mos16(0)
  rol                   // the lowest bit
  sta tt
  lda >P1
  asl
  ora tt
  cmp bl                // carry: once more
  lda >P0
  rol
  tax
  lda #mos16(0)
  sta >MODE
  txa
  clc
  adc ql
  sta ql
  bcc 2f
  inc qh
2:
  ldx qh
  lda ql
  rtl

// (a << 16) / b, rounded towards zero, for |a| >> 14 < |b|, so that the quotient has 30 bits:
// |a| / |b| gives the whole part, the rest r < |b| the other 16 bits
#define whole <__rc4
#define nl    <__rc6    // |b|, normalized
#define nh    <__rc8
#define ml    <__rc2    // r, as much shifted
#define mh    <__rc10
// fixed_t FixedDiv(fixed_t a, fixed_t b): that, or else the highest or lowest number
.section .text.FixedDiv,"0x20000006",@progbits
.Lsaturated:
  lda sg
  bmi 1f
  lda #mos16(0xffff)
  ldx #mos16(0x7fff)
  rtl
1:
  lda #mos16(0)
  ldx #mos16(0x8000)
  rtl
.globl FixedDiv
FixedDiv:
  pha
  txa
  eor <__rc2
  sta sg
  pla
  jsl sa1_magnitudes
  lda bh
  cmp #mos16(4)
  bcs 2f                // |a| >> 14 has no more than 18 bits
  lda ah
  asl
  rol
  rol
  and #mos16(3)
  cmp bh
  bcc 2f
  bne .Lsaturated
  lda al
  asl
  rol
  rol
  and #mos16(3)
  sta tt
  lda ah
  asl
  asl
  ora tt
  cmp bl
  bcs .Lsaturated
2:
  jsl sa1_divide
  lda ql
  sta whole
  lda bh
  bne 1f
  stz al                // r and b have 16 bits
  lda rl
  sta ah
  jsl sa1_divide
  jmp .Lsigned
1:
  cmp #mos16(256)
  bcs 2f
  xba                   // 8 bits at once
  sta bh
  lda bl
  xba
  tax
  and #mos16(255)
  ora bh
  sta bh
  txa
  and #mos16(65280)
  sta bl
  lda rh                // below b's, so it has 8 bits too
  xba
  sta rh
  lda rl
  xba
  tax
  and #mos16(255)
  ora rh
  sta rh
  txa
  and #mos16(65280)
  sta rl
2:
  lda bh
  bmi 4f
3:
  asl rl
  rol rh
  asl bl
  rol bh
  bpl 3b
4:
  lda bl
  sta nl
  lda rl
  sta ml
  sta al
  lda rh
  sta mh
  sta ah
  lda bh
  sta nh
  sta bl
  stz bh
  jsl sa1_divide        // by b's upper word: the quotient or up to 3 more
  lda qh
  beq 5f
  lda #mos16(65535)
  sta ql
5:
  UMUL ql, nl           // tt:dh:dl = (r << 16) - quotient * b
  sta tt
  sec
  lda #mos16(0)
  sbc >P0
  sta dl
  lda ml
  sbc tt
  sta dh
  lda mh
  sbc #mos16(0)
  sta mh
  UMUL ql, nh
  sta tt
  sec
  lda dh
  sbc >P0
  sta dh
  lda mh
  sbc tt
  bpl .Lsigned
  sta mh
6:
  dec ql
  clc
  lda dl
  adc nl
  sta dl
  lda dh
  adc nh
  sta dh
  lda mh
  adc #mos16(0)
  sta mh
  bmi 6b
.Lsigned:
  lda sg
  bmi 7f
  lda ql
  ldx whole
  rtl
7:
  sec
  lda #mos16(0)
  sbc ql
  tay
  lda #mos16(0)
  sbc whole
  tax
  tya
  rtl
