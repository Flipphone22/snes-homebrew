// The title's head, drawn live: tools/head2.py explains the data, game/title.c calls. Two steps:
//   head_sums: every corner's place and light: sums of HEAD_PATTERNS (HEAD_LIGHTS) products, which the multiplier adds up itself
//   head_draw: the triangles that face us, by depth into heaps, then the heaps from the back to the front, their light even from corner to corner
#include "rommap.h"
#include "head.h"
#if HEAD_CORNERS > 400 || HEAD_FACES > 720
#error no room
#endif
#define AT_ (ROM_HEAD & 0xFFFF)
#define NUMBERS 0x000300        /* game/title.c puts them there: x, y, w, light */
#define X_ (render_space)       /* 16ths of a point */
#define Y_ (render_space+800)   /* 16ths, 512 lines more, so that it is never below 0 */
#define W_ (render_space+1600)
#define L_ (render_space+2400)  /* 64ths of a shade */
#define YL_ (render_space+3200) /* the first line whose middle is not above it */
#define RECIP (render_space+4000) /* 2^14 / w: game/title.c */
#define NEXT (render_space+7100)
#define R_ (render_space+9800)  /* what the red star's light adds, 1024 is all */
#define ADDED 0x0003F0           /* added to all sums of x, y, w; +10: there is red light: game/face.inc */
#define HEAPS (render_space+8560)
.section .render,"ax",@progbits
.macro SUM first, from, many    // of the corner x
  sep #32
  lda #2                        // the sum begins again
  sta <0x50
  rep #32
  .set k_, 0
  .rept \many
  lda mos16(AT_+2*HEAD_CORNERS*(\first+k_)), x
  sta <0x51
  lda >NUMBERS+2*(\from+k_)
  sta <0x53
  .set k_, k_+1
  .endr
  nop
  lda >0x002308
.endm
.macro TIMES                    // a times the corner's 1/w, the high half
  pha
  sep #32
  lda #0
  sta <0x50
  rep #32
  pla
  sta <0x51
  lda >0x0003FE
  sta <0x53
  nop
  nop
  lda >0x002308
.endm
.globl head_sums
head_sums:
  phb
  phd
  lda #mos16(0x2200)
  tcd
  sep #32
  lda #(ROM_HEAD >> 16)
  pha
  plb
  rep #32
  ldx #mos16(0)
1:
  SUM 0, 2*HEAD_PATTERNS, HEAD_PATTERNS
  clc
  adc >ADDED+4
  sta >W_, x
  phx
  and #mos16(0xFFFE)
  cmp #mos16(3072)
  bcc 2f
  lda #mos16(3070)
2:
  tax
  lda >RECIP, x
  plx
  sta >0x0003FE
  SUM 0, 0, HEAD_PATTERNS
  clc
  adc >ADDED
  TIMES
  clc
  adc #mos16(64*16)
  sta >X_, x
  SUM 0, HEAD_PATTERNS, HEAD_PATTERNS
  clc
  adc >ADDED+2
  TIMES
  eor #mos16(0xFFFF)
  sec
  adc #mos16((512+46)*16)
  sta >Y_, x
  clc
  adc #mos16(7)
  lsr a
  lsr a
  lsr a
  lsr a
  sta >YL_, x
  lda >0x0003FC                 // the light: every second time is enough
  beq 8f
  jmp 7f
8:
  SUM HEAD_PATTERNS, 3*HEAD_PATTERNS, HEAD_LIGHTS
  clc
  adc #mos16(90)
  bmi 3f
  cmp #mos16(64)
  bcs 4f
3:
  lda #mos16(64)
4:
  cmp #mos16(960)
  bcc 5f
  lda #mos16(959)
5:
  sta >L_, x
  lda >ADDED+10
  beq 7f
  SUM HEAD_PATTERNS+HEAD_LIGHTS, 3*HEAD_PATTERNS+HEAD_LIGHTS, HEAD_REDS
  sta >R_, x
7:
  inx
  inx
  cpx #mos16(2*HEAD_CORNERS)
  beq 6f
  jmp 1b
6:
  sep #32
  lda #0
  sta <0x50
  rep #32
  pld
  plb
  rtl

#define va <0x10                /* corners, by height */
#define vb <0x12
#define vc <0x14
#define ax_ <0x16
#define al_ <0x1a
#define dxb <0x1c               /* from a to b, to c */
#define dyb <0x1e
#define dlb <0x20
#define dxc <0x22
#define dyc <0x24
#define dlc <0x26
#define heap <0x28
#define face <0x2a
#define tint <0x2c              /* the colour's high byte */
#define y1_ <0x30                /* lines: where b is, to */
#define y2_ <0x32
#define xl_ <0x34                /* where the long side is, 256ths; what it moves by */
#define xlh <0x35
#define dl_ <0x36
#define xs_ <0x38                /* the short one */
#define xsh <0x39
#define ds_ <0x3a
#define li_ <0x3c                /* the light at the long side, with the colour */
#define di_ <0x3e
#define gx_ <0x40                /* what a point adds to it */
#define side <0x42              /* negative: the long side is right */
#define line <0x44
#define lp_ <0x46                /* the line's place in the picture */
#define t0_ <0x48
#define t1_ <0x4a
#define k0_ <0x4c               /* how far below a the first line's middle is */
#define area <0x4e
#define areah <0x50
#define num <0x52
#define numh <0x54
#define ya <0x56
#define yb <0x58
#define yc <0x5a
#define even <0x5c              /* not 0: one shade */
#define MA >0x002251
#define MB >0x002253
#define P0 >0x002306
#define P1 >0x002307
#define P2 >0x002308
.macro MODE n
  sep #32
  lda #\n
  sta >0x002250
  rep #32
.endm
.macro CROSS a, b, c, d, lo     // a*b - c*d, 32 bits to lo; its high half in a
  lda \a
  sta MA
  lda \b
  sta MB
  nop
  nop
  lda P0
  sta \lo
  lda P2
  sta \lo+2
  lda \c
  sta MA
  lda \d
  sta MB
  lda \lo
  sec
  sbc P0
  sta \lo
  lda \lo+2
  sbc P2
  sta \lo+2
.endm
.macro TIMES32
  asl a
  asl a
  asl a
  asl a
  asl a
.endm
.macro SLOPE dx, dy, to         // 32nds of a point a line; mode 1. dx within 64 points
  lda \dx
  TIMES32
  sta MA
  lda \dy
  sta MB
  nop
  nop
  lda P0
  sta \to
.endm
.macro BEGIN x, d, to           // x in 16ths + k0_ 16ths of a line further, and half a point less one: the high byte is the first point; d becomes 256ths. mode 0
  lda \d
  sta MA
  asl a
  asl a
  asl a
  sta \d
  lda k0_
  xba                           // k < 16: k * d / 2
  lsr a
  sta MB
  lda \x
  asl a
  asl a
  asl a
  asl a
  clc
  adc P1
  clc
  adc #mos16(127)
  sta \to
.endm
.macro FIRST y                  // k0_ of the line in a
  asl a
  asl a
  asl a
  asl a
  clc
  adc #mos16(8)
  sec
  sbc \y
  sta k0_
.endm
.globl head_draw
head_draw:                      // a: where in bank 41
  phb
  phd
  tax
  lda #mos16(0x0200)
  tcd
  stx <0x00
  pea 0x4040
  plb
  plb
  ldx #mos16(510)
  lda #mos16(0)
1:
  sta mos16(HEAPS), x
  dex
  dex
  bpl 1b
  ldx #mos16(8*HEAD_FACES-8)
2:
  lda >ROM_HEAD+HEAD_AT_FACES, x
  sta va
  tay
  lda mos16(X_), y
  sta ax_
  lda mos16(Y_), y
  sta ya
  lda >ROM_HEAD+HEAD_AT_FACES+4, x
  sta vc
  tay
  lda mos16(X_), y
  sec
  sbc ax_
  sta dxc
  lda mos16(Y_), y
  sec
  sbc ya
  sta dyc
  lda >ROM_HEAD+HEAD_AT_FACES+2, x
  tay
  lda mos16(X_), y
  sec
  sbc ax_
  sta MA
  lda dyc
  sta MB
  lda mos16(Y_), y
  sec
  sbc ya
  sta dyb
  lda P0
  sta num
  lda P2
  sta numh
  lda dxc
  sta MA
  lda dyb
  sta MB
  lda num
  cmp P0
  lda numh
  sbc P2
  bpl 9f                        // it is seen from behind
  lda mos16(W_), y
  ldy va
  clc
  adc mos16(W_), y
  ldy vc
  clc
  adc mos16(W_), y
  sta t0_
  lda >ROM_HEAD+HEAD_AT_FACES+6, x
  and #mos16(0xFF)
  asl a
  asl a
  asl a
  asl a
  clc
  adc t0_                       // 1920 for each corner is the middle of the head
  sec
  sbc #mos16(3*1920-2048+32*16)     // 32: tools/head2.py's for what is neither nearer nor farther
  bpl 3f
  lda #mos16(0)
3:
  cmp #mos16(4096)
  bcc 4f
  lda #mos16(4095)
4:
  lsr a
  lsr a
  lsr a
  and #mos16(0xFFFE)
  tay
  txa
  lsr a
  lsr a
  inc a
  inc a
  sta t1_
  lda mos16(HEAPS), y
  pha
  lda t1_
  sta mos16(HEAPS), y
  tay
  pla
  sta mos16(NEXT), y
9:
  txa
  sec
  sbc #mos16(8)
  tax
  bmi 5f
  jmp 2b
5:
  pea 0x4141                    // the picture's bank from here on
  plb
  plb
  ldx #mos16(510)               // the farthest
6:
  lda >HEAPS, x
  beq 8f
  stx heap
7:
  sta face
  jsr triangle
  ldx face
  lda >NEXT, x
  bne 7b
  ldx heap
8:
  dex
  dex
  bpl 6b
  pld
  plb
  rtl

.macro ORDER ha, hb, a, b       // the higher one first
  lda \ha
  cmp \hb
  bcc 1f
  beq 1f
  ldx \hb
  stx \ha
  sta \hb
  lda \a
  ldx \b
  stx \a
  sta \b
1:
.endm
triangle:                       // a: 2 + 2 * which
  dec a
  dec a
  asl a
  asl a
  tax
  lda >ROM_HEAD+HEAD_AT_FACES+6, x
  and #mos16(0xFF00)
  sta tint
  lda >ROM_HEAD+HEAD_AT_FACES+4, x
  sta vc
  lda >ROM_HEAD+HEAD_AT_FACES+2, x
  sta vb
  lda >ROM_HEAD+HEAD_AT_FACES, x
  sta va
  tax
  lda >Y_, x
  sta ya
  ldx vb
  lda >Y_, x
  sta yb
  ldx vc
  lda >Y_, x
  sta yc
  lda >ADDED+10
  beq 1f
  lda tint                      // skin and white have other shades in the red light
  cmp #mos16(0x0100)
  beq 2f
  cmp #mos16(0x3100)
  bne 1f
2:
  ldx va
  lda >R_, x
  ldx vb
  clc
  adc >R_, x
  ldx vc
  clc
  adc >R_, x
  bmi 1f
  ldx tint
  cpx #mos16(0x0100)
  bne 3f
  cmp #mos16(338)
  bcc 1f
  cmp #mos16(1014)
  lda #mos16(0x6100)
  bcc 4f
  lda #mos16(0x7100)
  bra 4f
3:
  cmp #mos16(614)
  bcc 1f
  lda #mos16(0x8100)
4:
  sta tint
1:
  ORDER ya, yb, va, vb
  ORDER yb, yc, vb, vc
  ORDER ya, yb, va, vb
  ldx vc
  lda >YL_, x
  cmp #mos16(513)
  bcs 1f
  rts
1:
  cmp #mos16(512+92)
  bcc 1f
  lda #mos16(512+92)
1:
  sta y2_
  ldx va
  lda >YL_, x
  cmp y2_
  bcc 1f
  rts
1:
  sta line
  FIRST ya
  lda >X_, x
  sta ax_
  ldx vb
  lda >X_, x
  sec
  sbc ax_
  sta dxb
  lda >YL_, x
  cmp y2_
  bcc 1f
  lda y2_
1:
  sta y1_
  ldx vc
  lda >X_, x
  sec
  sbc ax_
  sta dxc
  lda yb
  sec
  sbc ya
  sta dyb
  lda yc
  sec
  sbc ya
  sta dyc
  CROSS dxb, dyc, dxc, dyb, area
  sta side                      // 0 and more: b is right of the long side
  bpl 1f
  lda #mos16(0)
  sec
  sbc area
  sta area
  lda #mos16(0)
  sbc areah
  sta areah
1:
  // the light
  ldx va
  lda >L_, x
  sta al_
  ldx vb
  lda >L_, x
  sec
  sbc al_
  sta dlb
  ldx vc
  lda >L_, x
  sec
  sbc al_
  sta dlc
  lda tint
  cmp #mos16(0x5100)            // black
  beq 2f
  lda areah
  bne 1f
  lda area
  cmp #mos16(512*18)            // smaller than 18 points: one shade is enough
  bcc 2f
1:
  lda dlb                       // or if there is nearly none
  clc
  adc #mos16(32)
  cmp #mos16(65)
  bcs 3f
  lda dlc
  clc
  adc #mos16(32)
  cmp #mos16(65)
  bcs 3f
2:
  lda dlb
  clc
  adc dlc
  sta MA
  lda #mos16(85)                // a third
  sta MB
  lda al_
  clc
  adc P1
  asl a
  asl a
  clc
  adc tint
  xba
  sta li_                       // the colour in the low byte
  lda #mos16(1)
  sta even
  MODE 1
  jmp sides
3:
  stz even
  CROSS dlb, dyc, dlc, dyb, num
  // gx_ = num / area * 64, 256ths of a shade a point: both down until the area has 6 bits
  lda side
  bpl 1f
  lda #mos16(0)
  sec
  sbc num
  sta num
  lda #mos16(0)
  sbc numh
  sta numh
1:
  stz gx_
  lda num                       // 64 times: 256 times, and two back
  sta t0_
  lda numh
  xba
  and #mos16(0xFF00)
  sta numh
  lda t0_+1
  and #mos16(0xFF)
  ora numh
  sta numh
  lda t0_
  xba
  and #mos16(0xFF00)
  sta num
  .rept 2
  lda numh
  cmp #mos16(0x8000)
  ror numh
  ror num
  .endr
  lda areah
3:
  bne 4f
  lda area
  cmp #mos16(64)
  bcc 6f
4:
  lsr areah
  ror area
  lda numh
  cmp #mos16(0x8000)
  ror numh
  ror num
  lda areah
  bra 3b
6:
  MODE 1
  lda num                       // does it fit?
  asl a
  lda numh
  adc #mos16(0)
  bne 5f
  lda num
  sta MA
  lda area
  sta MB
  nop
  nop
  lda P0
  sta gx_
5:
  lda dlc
  TIMES32
  sta MA
  lda dyc
  sta MB
  nop
  nop
  lda P0
  asl a
  sta di_
sides:
  SLOPE dxc, dyc, dl_
  stz ds_
  lda dyb
  beq 1f
  SLOPE dxb, dyb, ds_
1:
  MODE 0
  BEGIN ax_, dl_, xl_
  lda even
  bne 1f
  lda di_
  sta MA
  lda k0_
  asl a
  asl a
  asl a
  asl a
  sta MB
  lda al_
  asl a
  asl a
  clc
  adc P1
  clc
  adc tint
  sta li_
1:
  lda line
  sec
  sbc #mos16(512)
  xba
  lsr a
  clc
  adc <0x00
  sta lp_
  lda y1_
  cmp line
  beq 2f
  BEGIN ax_, ds_, xs_
  lda y1_
  jsr lines
2:
  lda line
  cmp y2_
  bcc 2f
  rts
2:
  // from b to c
  lda yc
  sec
  sbc yb
  bne 2f
  rts
2:
  sta dyb
  ldx vb
  lda >X_, x
  sta ax_
  ldx vc
  lda >X_, x
  sec
  sbc ax_
  sta dxb
  MODE 1
  SLOPE dxb, dyb, ds_
  MODE 0
  lda line
  FIRST yb
  BEGIN ax_, ds_, xs_
  lda y2_
  jmp lines

lines:                          // to a, for mode 0
  sta t1_
  lda even
  beq shaded
1:                              // of one colour
  lda line
  cmp #mos16(512)
  bcc 7f
  lda side
  bmi 2f
  lda xlh
  and #mos16(0xFF)
  sta t0_
  lda xsh
  bra 3f
2:
  lda xsh
  and #mos16(0xFF)
  sta t0_
  lda xlh
3:
  and #mos16(0xFF)
  sec
  sbc t0_
  beq 7f
  bcc 7f
  tay
  lda t0_
  clc
  adc lp_
  tax
  sep #32
  lda li_
4:
  sta mos16(0), x
  inx
  dey
  bne 4b
  rep #32
7:
  lda xl_
  clc
  adc dl_
  sta xl_
  lda xs_
  clc
  adc ds_
  sta xs_
  lda lp_
  clc
  adc #mos16(128)
  sta lp_
  inc line
  lda line
  cmp t1_
  bcc 1b
  rts

shaded:
  lda line
  cmp #mos16(512)
  bcc 7f
  lda side
  bmi 4f
  lda xsh                       // xs_'s high byte: one behind the last point
  and #mos16(0xFF)
  sta t0_
  lda xlh
  and #mos16(0xFF)
  sec
  sbc t0_
  bcs 7f                        // no point
  eor #mos16(0xFFFF)
  tay
  sta MA                        // the light at the right end
  lda gx_
  sta MB
  lda t0_
  clc
  adc lp_
  dec a
  dec a
  tax
  lda li_
  clc
  adc P0
  bra 5f
4:
  lda xlh
  and #mos16(0xFF)
  sta t0_
  lda xsh
  and #mos16(0xFF)
  sec
  sbc t0_
  bcs 7f
  eor #mos16(0xFFFF)
  tay
  lda t0_
  clc
  adc lp_
  dec a
  dec a
  tax
  lda li_
5:                              // y: points but the last
  cpy #mos16(0)
  beq 8f
6:
  sta mos16(0), x               // its point has the high byte; the low one is under the next
  dex
  sec
  sbc gx_
  dey
  bne 6b
8:
  xba
  sep #32
  sta mos16(1), x
  rep #32
7:
  lda xl_
  clc
  adc dl_
  sta xl_
  lda xs_
  clc
  adc ds_
  sta xs_
  lda li_
  clc
  adc di_
  sta li_
  lda lp_
  clc
  adc #mos16(128)
  sta lp_
  inc line
  lda line
  cmp t1_
  bcs 9f
  jmp shaded
9:
  rts

// head_tiles: the same tile all over: head_tile_in's from and to
.globl head_tiles
head_tiles:
  phb
  phd
  lda #mos16(0x0200)
  tcd
  lda >head_tile_in
  sta <0x10
  lda >head_tile_in+2
  sta <0x12
  lda >head_tile_in+4
  tax
  lda #mos16(92)
  sta <0x14
  pea 0x4141
  plb
  plb
1:
  .irp k, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30
  ldy #mos16(\k)
  lda [0x10], y
  sta mos16(\k), x
  sta mos16(\k+32), x
  sta mos16(\k+64), x
  sta mos16(\k+96), x
  .endr
  lda <0x10
  clc
  adc #mos16(32)
  sta <0x10
  txa
  clc
  adc #mos16(128)
  tax
  dec <0x14
  beq 9f
  jmp 1b
9:
  pld
  plb
  rtl

// head_tile: a part of the background, 32 points wide. head_tile_in: from, 24 bits (32), to in bank 41, lines
.section .mos.dbr.noinit.render
.globl head_tile, head_tile_in
head_tile_in: .zero 8
.section .render
head_tile:
  phb
  phd
  lda #mos16(0x0200)
  tcd
  lda >head_tile_in
  sta <0x10
  lda >head_tile_in+2
  sta <0x12
  lda >head_tile_in+6
  sta <0x14
  lda >head_tile_in+4
  tax
  pea 0x4141
  plb
  plb
1:
  .irp k, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30
  ldy #mos16(\k)
  lda [0x10], y
  sta mos16(\k), x
  .endr
  lda <0x10
  clc
  adc #mos16(32)
  sta <0x10
  txa
  clc
  adc #mos16(128)
  tax
  dec <0x14
  beq 9f
  jmp 1b
9:
  pld
  plb
  rtl

// lz: tools/lz.py's. lz_in: from, 24 bits (32), to (24)
.section .mos.dbr.noinit.render
.globl lz, lz_in
lz_in: .zero 8
.section .text.lz,"0x20000006",@progbits      // the renderer's bank is full
#define STUB 0x0000dc           /* a block move in I-RAM, its banks are part of the instruction: made anew each time, as sa1/block.S does there. 5D2, where it was, reaches into sa1/texture.h: tfar */
#define token <0x14
#define many <0x16
#define gone <0x18
.macro MORE                     // a: 15 or less; 15: and what follows
  cmp #mos16(15)
  bne 2f
1:
  sta many
  lda [0x10], y
  iny
  and #mos16(0xFF)
  pha
  clc
  adc many
  sta many
  pla
  cmp #mos16(255)
  bne 3f
  lda many
  bra 1b
3:
  lda many
2:
.endm
lz:
  phb
  phd
  lda #mos16(0x0200)
  tcd
  pei (0x10)                    // the renderer's numbers are here (its camera's): render_looks comes between them and their use
  pei (0x12)
  pei (0x14)
  pei (0x16)
  pei (0x18)
  lda >lz_in
  sta <0x10
  lda >lz_in+2
  sta <0x12
  lda >lz_in+4
  tax
  sep #32
  lda #0x54                     // mvn
  sta >STUB
  lda #0x6b                     // rtl
  sta >STUB+3
  lda >lz_in+6
  sta >STUB+1
  sta >STUB+2
  pha
  plb
  rep #32
  ldy #mos16(0)
4:
  lda [0x10], y
  iny
  and #mos16(0xFF)
  sta token
  lsr a
  lsr a
  lsr a
  lsr a
  beq 6f
  MORE
  sta many
  sep #32
5:
  lda [0x10], y
  sta mos16(0), x
  iny
  inx
  rep #32
  dec many
  sep #32
  bne 5b
  rep #32
6:
  lda [0x10], y
  beq 7f
  iny
  iny
  sta gone
  lda token
  and #mos16(15)
  MORE
  clc
  adc #mos16(3)
  sta many
  phy
  txa
  txy
  sec
  sbc gone
  tax
  lda many
  jsl STUB
  tyx
  ply
  jmp 4b
7:
  pla
  sta <0x18
  pla
  sta <0x16
  pla
  sta <0x14
  pla
  sta <0x12
  pla
  sta <0x10
  pld
  plb
  rtl
