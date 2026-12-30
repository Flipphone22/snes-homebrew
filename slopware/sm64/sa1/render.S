// The picture. game/render.c is the same in C and explains it; test/play.sh compares the two.
// D is $0200 here, the bank 0: the multiplier, I-RAM and the window at $6000 have 16 bit addresses.
// I-RAM: $0200 variables, $0300 the edges of the polygon being filled, $0400 clipping
#include "rommap.h"
#include "mariomodel.h"
#include "mariohead.h"
#define MARIO_SET (2*(MARIO_VERTS+2)+MARIO_TRIS+2)  /* sizeof(struct MarioSet) */
#define MA mos16(0x2251)
#define MB mos16(0x2253)
#define P0 mos16(0x2306)
#define P1 mos16(0x2307)
#define PH mos16(0x2308)
#define NEAR 64
#define MAXVERTS 2336
#define POLYS 2080      /* as in game/render.c */

#define list   <0x00
#define polyx  <0x04    /* 2 * polygon */
#define stamp  <0x06
#define camx   <0x08
#define camy   <0x0a
#define camz   <0x0c
#define m00    <0x0e
#define m02    <0x10
#define m10    <0x12
#define m11    <0x14
#define m12    <0x16
#define m20    <0x18
#define m21    <0x1a
#define m22    <0x1c
// pointers to a polygon's fields: 3 bytes each
#define pn     0x1e
#define pnx    0x21
#define pny    0x24
#define pnz    0x27
#define pv     0x2a     /* 4 of them */
#define pd     0x42
#define pmid   0x45     /* the third corner */
#define listy  <0x48
#define any    <0x4a
#define all    <0x4c
#define n2     <0x4e
#define tx     <0x50
#define ty     <0x52
#define tz     <0x54
#define tpx    <0x56
#define tpy    <0x58
#define savex  <0x5a
#define savey  <0x5c
#define t0     <0x5e
#define t1     <0x60
#define slope  <0x62
#define top    <0x64
#define bottom <0x66
#define color  <0x68
#define bm     <0x6a
#define back   <0x6c
#define dist   <0x6e
#define px     0x70     /* 17 words each */
#define py     0x92
#define row    0xb4
#define rj     <0xd6
#define plane  <0xd8
#define planes <0xda
#define ptr    0x02dc
#define zfar   <0xde    /* what moves is not beyond this */
#define firstm <0xe0    /* 2 * the first flat picture's number */
#define aend   <0xe2
#define acts   <0xe4    /* 2 * how many move; 0 while they are drawn */
#define ordi   <0xe6    /* 2 * which of them, the nearest last */
#define lati   <0xe8
#define mkp    0xea     /* 3 bytes: the table of the flat pictures */
#define mfend  <0xf4    /* while a mesh is drawn */
#define mface  <0xf6
#define mmesh  <0xf8
#define ax0    <0xf4    /* and before: a box */
#define ax1    <0xf6
#define ay0    <0xf8
#define ay1    <0xfa
#define laters <0xee
#define now    mos16(0x04cc)    /* the picture's number */
#define next   mos16(0x04ce)    /* what a polygon far outside is left alone until */
#define count  <0xf0
#define polyy  <0xf2

#define EDGES 0x0300
#define L0 0x5d         /* L(r) = L0 - r, R(r) = R0 + r: tools/genspans.py */
#define R0 0x60
#define qx 0x0400       /* what clipping makes, 17 words each */
#define qy 0x0422
#define qz 0x0444
#define OTHER 0x66      /* in space: two sets of these, OTHER bytes apart, that clip3 goes to and fro between. cx to cz are the second */
#define cx 0x0466
#define cy 0x0488
#define cz 0x04aa
#define cfrom <0x64      /* top, bottom, slope, rj: not in use before fill */
#define cto  <0x66
#define cend <0x62
#define dget 0x00d6

.section .mos.dbr.noinit.render,"aw",@nobits
.globl render_seen
.set render_verts, 0x43b700             // x, y, z: 8 bytes each
render_seen:  .zero (MAXVERTS+15+60)*8          // on the screen x, y; z; outcode, stamp
.globl render_skip, render_ground
render_ground: .zero 2                // twice how far the ground has textures; 0: nothing has
render_laying: .zero 2
render_skip:  .zero 2*POLYS+2             // by polygon: the picture in which it is its turn again
.globl render_mario_vars
render_mario_vars: .zero 90             // struct MarioDraw in game/render.c

.section .mos.far.noinit.mario,"aw",@nobits // bank 41
render_job: .zero 64                    // struct MarioJob in game/render.c, at 41C000: snes/defs.inc
render_sets: .zero 2*MARIO_SET             // struct MarioSet, two
render_head: .zero 64                   // .Lhead: the points of a line
.globl render_job, render_sets, render_head

.section .mos.dbr.bss.space,"aw",@nobits // where there is still room in that bank: link.ld
.globl render_space
render_space: .zero (MAXVERTS+15+60)*8          // the camera's x, y

.section .render,"ax",@progbits // a bank of its own
.macro OBJIN            // test/cost.sh: in and out of the objects' code, by the emulator's marks
#ifdef OBJCOST
  sep #32
  sta >0x0022F3
  rep #32
#endif
.endm
.macro OBJOUT
#ifdef OBJCOST
  sep #32
  sta >0x0022F2
  rep #32
#endif
.endm
#include "spans.S"

// Far branches: over a jump
.macro fcs to
  bcc .Lnear\@
  jmp \to
.Lnear\@:
.endm
.macro fcc to
  bcs .Lnear\@
  jmp \to
.Lnear\@:
.endm
.macro fmi to
  bpl .Lnear\@
  jmp \to
.Lnear\@:
.endm
.macro fpl to
  bmi .Lx\@
  jmp \to
.Lx\@:
.endm
.macro fne to
  beq .Lnear\@
  jmp \to
.Lnear\@:
.endm
.macro feq to
  bne .Lnear\@
  jmp \to
.Lnear\@:
.endm

.macro ASR4
  .rept 4
  cmp #mos16(0x8000)
  ror
  .endr
.endm
.macro SHR4
  lsr
  lsr
  lsr
  lsr
.endm
.macro SHL4
  asl
  asl
  asl
  asl
.endm


// ---------------------------------------------------------------- points
// tx, ty, tz to tpx, tpy: 1/16 pixels. z >= 64, x and y less than 2 z
.macro SHIFTED s
  lda tz
  .rept \s+1
  asl
  .endr
  tax
  lda >ROM_ZTABLE, x
  sta MA
  lda tx
  .rept \s
  asl
  .endr
  sta MB
  lda ty
  .rept \s
  asl
  .endr
  ldx PH
  sta MB
  txa
  clc
  adc #mos16(1024)
  sta tpx
  lda #mos16(736)
  sec
  sbc PH
  sta tpy
.endm

.macro PROJECT
  lda tz
  cmp #mos16(1024)
  bcs 2f
  cmp #mos16(256)
  bcs 1f
  SHIFTED 6
  bra 9f
1:
  SHIFTED 4
  bra 9f
2:
  cmp #mos16(4096)
  bcs 3f
  SHIFTED 2
  bra 9f
3:
  cmp #mos16(16384)
  bcc 4f
  lsr
  sta tz
  lda tx
  cmp #mos16(0x8000)
  ror
  sta tx
  lda ty
  cmp #mos16(0x8000)
  ror
  sta ty
4:
  SHIFTED 0
9:
.endm

// X: vertex * 8. Its place, and the outcode in A. Keeps X and Y
transform:
  stx savex
  sty savey
  lda >render_verts, x
  sec
  sbc camx
  asl
  sta MA
  ldy m00
  sty MB
  ldy m10
  lda PH
  sty MB
  sta tx
  ldy m20
  lda PH
  sty MB
  sta ty
  lda >render_verts+2, x
  ldy PH
  sty tz
  sec
  sbc camy
  asl
  sta MA
  ldy m11
  sty MB
  ldy m21
  lda PH
  sty MB
  clc
  adc ty
  sta ty
  lda >render_verts+4, x
  sec
  sbc camz
  asl
  tay
  lda PH
  clc
  adc tz
  sta tz
  sty MA
  ldy m02
  sty MB
  ldy m12
  lda PH
  sty MB
  sec                   // + 1: the products are rounded down
  adc tx
  sta tx
  ldy m22
  lda PH
  sty MB
  sec
  adc ty
  sta ty
  nop
  lda PH
  sec
  adc tz
  sta tz
transformed:            // X: its place, also in savex; savey; tx, ty, tz = A
  sta >render_seen+4, x
  lda ty
  sta >render_space+2, x
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  lsr
  cmp tz                // |y| >= 2 z; unsigned: z < 0 comes later
  fcs .Lwide
  lda tx
  sta >render_space, x
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  lsr
  cmp tz
  fcs .Lwide
  lda tz
  fmi .Lwide
  cmp #mos16(NEAR)
  fcc .Lwide
  PROJECT
  ldy #mos16(0)
  lda tpx
  bit #mos16(0xf800)
  bne .Lbeside
.Lbesides:
  lda tpy
  cmp #mos16(1472)
  bcs .Labove
.Laboves:
  ldx savex
  lda tpx
  sta >render_seen, x
  lda tpy
  sta >render_seen+2, x
  lda >render_seen+4, x
  cmp zfar
  bcs .Lseen
  tya
  ora #mos16(0x400)     // not beyond all that moves
  tay
.Lseen:
  tya
  ora stamp
  sta >render_seen+6, x
  tya
  ldy savey
  rts

.Lbeside:               // outside; far too?
  bmi 2f
  ldy #mos16(2)
  cmp #mos16(2048+256)
  bcc .Lbesides
  ldy #mos16(2*65)
  bra .Lbesides
2:
  ldy #mos16(1)
  cmp #mos16(-256)
  bcs .Lbesides
  ldy #mos16(65)
  bra .Lbesides
.Labove:
  bmi 2f
  cmp #mos16(1472+256)
  tya
  bcs 1f
  ora #mos16(8)
  bra 3f
1:
  ora #mos16(8*65)
  bra 3f
2:
  cmp #mos16(-256)
  tya
  bcc 1f
  ora #mos16(4)
  bra 3f
1:
  ora #mos16(4*65)
3:
  tay
  bra .Laboves

.macro OUTSIDE bit, v, minus // A: how far inside
  bpl 1f
  sta t1
  lda \v
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  .if \minus
  eor #mos16(0xffff)
  sec
  adc t1
  .else
  clc
  adc t1
  .endif
  clc
  adc #mos16(64)
  bmi 2f
  lda #mos16(\bit)
  bra 3f
2:
  lda #mos16(\bit*65)
3:
  tsb t0
1:
.endm
.Lwide:                 // near, or too far outside
  lda tx
  sta >render_space, x
  ldy #mos16(0x410)
  lda tz
  bmi 1f
  cmp #mos16(NEAR)
  bcc 1f
  ldy #mos16(0x420)
1:
  sty t0
  cmp #mos16(0x8000)
  ror
  tay                   // z / 2
  clc
  adc tx
  OUTSIDE 1, tx, 1
  tya
  sec
  sbc tx
  OUTSIDE 2, tx, 0
  lda tz
  sta MA
  lda #mos16(23552)
  sta MB
  nop
  nop
  lda PH                // z * 46 / 128
  tay
  sec
  sbc ty
  OUTSIDE 4, ty, 0
  tya
  clc
  adc ty
  OUTSIDE 8, ty, 1
  ldy t0
  jmp .Lseen

// ---------------------------------------------------------------- the list
#define marky  <0x86   /* actors.h */
.globl render_list
render_list:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  tsc
  sta mos16(EDGES+0xc2)
  stz laters
  lda >render_count
  asl
  sta acts
  beq 2f
  tay
1:
  dey
  dey
  tyx
  lda >render_order, x
  tax
  lda >render_actors+10, x      // x1, y1, x0, y0
  sta t0
  lda >render_actors+14, x
  sta t1
  lda >render_actors+12, x
  pha
  lda >render_actors+8, x
  tyx
  sta >act_left, x
  pla
  sta >act_top, x
  lda t0
  sta >act_right, x
  lda t1
  sta >act_bottom, x
  tya
  bne 1b
2:
  lda >render_zfar
  sta zfar
  lda >render_first_mark
  sta firstm
  lda >render_mark_table
  sta <mkp
  lda >render_mark_table+1
  sta <mkp+1
  lda >render_sheets    // the water's surface first: cell_list
  sta >render_laying
  ldy #mos16(0)
.Lnext:
  lda [0x00], y         // 2 * polygon
  cmp #mos16(0xffff)
  feq .Lend
  cmp #mos16(0xfffe)
  beq .Llaid
  iny
  iny
  sty listy
  tax
  lda >render_skip, x
  sec
  sbc now
  beq 1f
  bpl .Lnotnow
1:
  stx polyx
  txa                   // 20 bytes each
  asl
  sta t0
  asl
  asl
  adc t0
  tay
  jsr polygon
.Lskip:
  ldy listy
  bra .Lnext
.Llaid:
  iny
  iny
  lda #mos16(0)
  sta >render_laying
  bra .Lnext
.Lnotnow:               // or it is a flat picture
  cpx firstm
  bcc .Lskip
  txa
  sec
  sbc firstm
  asl
  tay
  sty marky
  clc
  adc #mos16(6)
  tay
  lda [mkp], y
  bpl .Lmembers         // nothing goes with it
  OBJIN
  ldy marky             // all of them are less than 400 from the first: is that far outside?
  lda [mkp], y
  tax
  lda >render_seen+6, x
  eor stamp
  cmp #mos16(4096)
  bcc 1f
  jsr transform
1:
  lda >render_seen+4, x
  cmp #mos16(-600)
  fmi .Lgroupout
  cmp #mos16(0x8000)
  ror
  clc
  adc #mos16(600)
  sta t0                // z / 2 + 600
  lda >render_space, x
  bpl 2f
  eor #mos16(0xffff)
  inc
2:
  cmp t0
  bcs .Lgroupout
  lda >render_seen+4, x // z * 3 / 8 + 600: a little more than half the picture's height
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  sta t1
  lda t0
  sec
  sbc t1
  sta t0
  lda >render_space+2, x
  bpl 2f
  eor #mos16(0xffff)
  inc
2:
  cmp t0
  bcs .Lgroupout
  OBJOUT
  lda marky
  lsr
  clc
  adc firstm
  tax
.Lmembers:
  ldy marky
.Lmember:
  sty marky
  lda >render_skip, x
  and #mos16(3)
  bne 1f
  OBJIN
  jsr mark
  OBJOUT
1:
  lda marky             // and those that go with it: bit 15 of their shape
  clc
  adc #mos16(6)
  tay
  lda [mkp], y
  fpl .Lskip
  dey
  dey
  tya
  lsr
  clc
  adc firstm
  tax
  bra .Lmember
.Lgroupout:
  OBJOUT
  brl .Lskip
.Lend:
  jsr actors_draw
2:
  sep #32
  lda #3
  sta mos16(0x2225)
  rep #32
  plb
  pld
  rtl

// ---------------------------------------------------------------- Mario
#define mv(n) render_mario_vars+n
#define v0    <0x7a
#define v1    <0x7c
#define v2    <0x7e
#define su    0x70      /* a triangle's corners, the first two again: x, y */
#define sv    0xb4
#define ua    <0xc0     /* from the top one on */
#define va    <0xc2
#define ub    <0xc4
#define vb    <0xc6
#define uc    <0xc8
#define vc    <0xca
#define sl    <0x80     /* the sides, and what a line adds */
#define sh    <0x82
#define sdl   <0x84
#define sdh   <0x86
#define sat   <0x88     /* the line's address */
#define scol  <0x8a
#define slines <0x8c
#define smore <0x8e
#define sbase <0x90
#define mk    0x70      /* while there is nothing to fill: what a unit makes, 9 words */
#define mlist <0xf4     /* and while there is */
#define mtri  <0xf6
#define mshades 0xf8
#define mshift <0xfc
#define mclip <0xfe
#define mset  <0xf2      /* polyy, listy and firstm are not in use then */
#define rowold <0xf8    /* over mshades */
#define mox   <0x48
#define moy   <0xe0
// all triangles, from the farthest on
.macro LISTS draw
.Ltriangle\@:
  ldx mlist
  lda >0x410000, x
  and #mos16(0xff)
  cmp #mos16(0xff)
  bne 1f
  jmp .Llisted\@
1:
  inx
  stx mlist
  sta mtri
  cmp #mos16(MARIO_TRIS-1)
  bne 1f
  jsr .Lhead
  jmp .Ltriangle\@
1:
  tay
  lda [mshades], y
  ldx mshift
  beq 2f
1:
  lsr
  lsr
  dex
  bne 1b
2:
  and #mos16(3)
  sta t0
  lda mtri
  asl
  asl
  asl
  adc >mlook            // no carry
  tax
  lda >ROM_MARIO_MODEL+6, x
  ora t0
  sep #32
  sta color
  sta color+1
  rep #32
  .irp i, 0, 1, 2
  ldx mtri
  lda >ROM_MARIO_MODEL+MARIO_TAIL+MARIO_TRIS*\i, x
  and #mos16(0xff)
  clc
  adc mset
  tax
  lda >0x410000, x
  and #mos16(0xff)
  clc
  adc mox
  sta <su+2*\i
  .if \i < 2
  sta <su+2*\i+6
  .endif
  lda >0x410000+MARIO_VERTS+2, x
  and #mos16(0xff)
  clc
  adc moy
  sta <sv+2*\i
  .if \i < 2
  sta <sv+2*\i+6
  .endif
  .endr
  jsr \draw
  jmp .Ltriangle\@
.Llisted\@:
.endm

mario_draw:
  stz mos16(0x0574)     // no texture
  lda >mv(48)
  beq .Lnoshadow
  sta mclip
  ldx #mos16(14)
1:
  lda >mv(50), x
  sta <px, x
  lda >mv(66), x
  sta <py, x
  dex
  dex
  bpl 1b
  lda #mos16(0xffff)
  sta color
  lda #mos16(16)
  sta n2
  jsr .Lput
.Lnoshadow:
  lda >mv(0)
  sta mclip
  lda >mv(42)
  sta <mshades
  lda >mv(44)
  sta <mshades+2
  lda >mv(46)
  and #mos16(3)
  sta mshift
  lda >mv(46)
  xba
  and #mos16(1)
  sta >mlook
1:
  lda >0x00010c         // MARIO_DONE: the other processor has made them, nearly always
  sec
  sbc >mv(88)
  bmi 1b
  lda >mv(82)
  sta mset
  clc
  adc #mos16(2*(MARIO_VERTS+2))
  sta mlist
  lda >mv(84)
  sta mox
  lda >mv(86)
  sta moy
  lda >mv(46)
  bit #mos16(0x200)     // seen through: dithered
  beq 1f
  lda #mos16(0xffff)
  sta mos16(0x0574)
  jsr .Loutside
  stz mos16(0x0574)
  rts
1:
  lda mclip
  cmp #mos16(2)
  fcs .Loutside
  pea 0x4141            // the pictures' bank
  plb
  plb
  lda bm
  xba
  asl
  asl
  asl
  asl
  asl
  sta sbase
  ldx #mos16(0x2e02)    // the other processor has worked out all rows: m_spans in snes/main.s
  lda #mos16(9)
  ldy mset
  cpy #mos16(0xc040)
  beq 1f
  ldx #mos16(0x6e02)
  lda #mos16(11)
1:
  tay
  dex
  dex
  lda mos16(0), x       // not (-2), x: that is in the next bank
  bne 1f
  jmp .Lnorows          // they did not fit
1:
  tya
  sep #32
  sta >0x002225
  rep #32
  lda moy
  asl
  asl
  asl
  asl
  asl
  asl
  asl
  clc
  adc mox
  clc
  adc sbase
  sta sbase
  tsc
  sta rowold
  lda #mos16(0x6e01)    // both are there now, for the stack to read
  tcs
.macro NEXTROW
  pla
  clc
  adc sbase
  tay
  plx
  lda color
  jmp (mos16(.Lspankinds), x)
.endm
  NEXTROW
.Lspancolor:
  pla
  sta color
  NEXTROW
.Lspanhead:
  tsc
  sta mlist
  lda rowold
  tcs
  jsr .Lhead
  lda mlist
  tcs
  NEXTROW
.Lspanend:
  lda rowold
  tcs
  pea 0
  plb
  plb
  rts
.Lspan1:
  sep #32
  sta mos16(0), y
  rep #32
  NEXTROW
.macro ROWFILL w
.Lspan\w:
  .set at, 0
  .rept \w/2
  sta mos16(at), y
  .set at, at+2
  .endr
  .if \w&1
  sta mos16(\w-2), y
  .endif
  NEXTROW
.endm
  .irp w, 2,3,4,5,6,7,8,9,10,11,12,13,14,15,16
  ROWFILL \w
  .endr
.Lspanwide:
  .set at, 0
  .rept 8
  sta mos16(at), y
  .set at, at+2
  .endr
  tya
  clc
  adc #mos16(16)
  tay
  txa
  sec
  sbc #mos16(32)
  tax
  lda color
  jmp (mos16(.Lspankinds), x)
.Lspankinds:
  .short mos16(.Lspancolor)
  .irp w, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16
  .short mos16(.Lspan\w)
  .endr
  .rept 239
  .short mos16(.Lspanwide)
  .endr
  .short mos16(.Lspanhead), mos16(.Lspanend)
.Lnorows:
  LISTS small
  pea 0
  plb
  plb
  rts
.Loutside:
  LISTS .Lgeneral
  rts

.Lgeneral:              // he may be partly outside
  .irp i, 0, 2, 4
  lda <su+\i
  SHL4
  sta <px+\i            // where su is, but not before it has been read
  .endr
  .irp i, 0, 2, 4
  lda <sv+\i
  SHL4
  sta <py+\i
  .endr
  lda #mos16(6)
  sta n2
.Lput:
  lda mclip
  cmp #mos16(2)
  bcs 1f
  jmp fill
1:
  lda #mos16(15)
  sta any
  jmp clip2


// ---------------------------------------------------------------- his head: a turned picture. draw_head in game/render.c
#define hy    <0x70
#define hn    <0x72
#define hx    <0x74
#define hvy   <0x76
#define huy   <0x78
#define hs    <0x7a
#define hvx   <0x7c
#define hux   <0x7e
#define hu    <0x80
#define hv    <0x82
#define hrow  <0x84
#define hpic  0x86      /* 3 bytes */
#define hwl   <0x8a
#define hwr   <0x8c
#define hr    <0x8e
#define hdst  <0xc0
.macro POINT            // the point at hu, hv: its number in the picture, and more above it
  lda hv
  and #mos16(0xff00)
  lsr
  lsr
  lsr
  lsr
  sta hrow
  lda hu
  xba
  and #mos16(255)
  clc
  adc hrow
.endm
.macro ALONG v, by
  lda \v
  clc
  adc \by
  sta \v
.endm
.macro BACK v, by
  lda \v
  sec
  sbc \by
  sta \v
.endm
.Lnohead:
  rts
.Lhead:
  ldx mset
  lda >0x410000+MARIO_VERTS-1, x
  and #mos16(255)
  clc
  adc mox
  cmp #mos16(128)
  bcs .Lnohead
  sta hx
  lda >0x410000+2*MARIO_VERTS+1, x
  and #mos16(255)
  clc
  adc moy
  sta hr
  cpx #mos16(0xc040)
  beq 1f
  ldx #mos16(16)
  bra 2f
1:
  ldx #mos16(0)
2:
  phb
  pea 0x4141
  plb
  plb
  lda >render_heads, x
  sta <hpic
  lda >render_heads+14, x
  sta <hpic+2
  lda >render_heads+4, x
  sta hux
  lda >render_heads+6, x
  sta hvx
  lda >render_heads+8, x
  sta huy
  lda >render_heads+10, x
  sta hvy
  lda >render_heads+2, x
  pha
  lda >render_heads+12, x
  asl
  asl
  asl
  asl
  asl
  sta hs
  tax
  lda >ROM_HEADS+HEAD_WIDTHS, x
  and #mos16(255)
  sta hn
  sta hy
  lda #mos16(128)       // the columns, to the right and to the left
  sta hu
  sta hv
  ldx #mos16(32)
1:
  POINT
  sep #32
  sta >render_head, x
  rep #32
  ALONG hu, hux
  ALONG hv, hvx
  inx
  dec hn
  bpl 1b
  lda #mos16(128)
  sta hu
  sta hv
  ldx #mos16(31)
1:
  dec hy
  bmi 1f
  BACK hu, hux
  BACK hv, hvx
  POINT
  sep #32
  sta >render_head, x
  rep #32
  dex
  bra 1b
1:
  ldx hs
  lda >ROM_HEADS+HEAD_WIDTHS+31, x
  and #mos16(255)
  sta hn
  eor #mos16(0xffff)
  inc
  sta hy                // the first row
  sta >0x2251
  lda huy
  sta >0x2253
  pla
  clc
  adc >0x2306
  sta hu
  lda hvy
  sta >0x2253
  lda #mos16(0x800)
  clc
  adc >0x2306
  sta hv
  asl hn
  inc hn
  lda hr
  clc
  adc hy
  sta hr
  xba                   // * 128
  and #mos16(0xff00)
  lsr
  sta hdst
  lda hr
  bpl 1f
  lda hdst
  ora #mos16(0x8000)
  sta hdst
1:
  lda bm
  xba
  asl
  asl
  asl
  asl
  asl
  clc
  adc hdst
  clc
  adc hx
  sec
  sbc #mos16(32)
  sta hdst
.Lheadrow:
  lda hr
  bne 1f
  lda hx                // what is left of the picture's first point is another bank's
  cmp #mos16(32)
  bcs 2f
  jmp .Lheadnext
1:
  cmp #mos16(92)
  bcc 2f
  jmp .Lheadnext
2:
  lda hy
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  clc
  adc hs
  tax
  lda >ROM_HEADS+HEAD_WIDTHS, x
  and #mos16(255)
  sta hwl
  sta hwr
  lda hx
  cmp hwl
  bcs 1f
  sta hwl
1:
  lda #mos16(127)
  sec
  sbc hx
  cmp hwr
  bcs 1f
  sta hwr
1:
  POINT
  and #mos16(255)
  sta hrow
  lda hwr
  asl
  tax
  lda >.Lrights, x
  pha
  lda hwl
  asl
  tax
  lda >.Llefts, x
  pha
  ldx hdst
  lda hrow
  sep #32
  rts                   // to the first point on the left, from there to the farthest on the right
.macro HEADPOINT i
.Lhead\i:
  lda hrow
  clc
  adc >render_head+\i
  tay
  lda [hpic], y
  beq 1f
  sta mos16(\i), x
1:
.endm
  .irp i, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
  HEADPOINT \i
  .endr
.Lheadmiddle:
  rts
  .irp i, 63,62,61,60,59,58,57,56,55,54,53,52,51,50,49,48,47,46,45,44,43,42,41,40,39,38,37,36,35,34,33,32
  HEADPOINT \i
  .endr
  rep #32
.Lheadnext:
  ALONG hdst, #mos16(128)
  ALONG hu, huy
  ALONG hv, hvy
  inc hr
  inc hy
  dec hn
  beq 1f
  jmp .Lheadrow
1:
  plb
  rts
.Llefts:
  .short mos16(.Lheadmiddle-1)
  .irp i, 31,30,29,28,27,26,25,24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0
  .short mos16(.Lhead\i-1)
  .endr
.Lrights:
  .irp i, 32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63
  .short mos16(.Lhead\i-1)
  .endr

// ---------------------------------------------------------------- a small triangle: whole pixels as corners
.macro EDGE up, vp, uq, vq, start, step
  lda \vq
  sec
  sbc \vp
  asl
  tax
  lda >.Lparts, x
  sta >0x2251
  lda \uq
  sec
  sbc \up
  asl
  sta >0x2253
  lda \up
  xba
  and #mos16(0xff00)
  ora #mos16(128)
  sta \start
  lda >0x2307
  sta \step
  cmp #mos16(0x8000)
  ror
  clc
  adc \start
  sta \start
.endm

small:
  ldx #mos16(0)         // the top
  lda <sv+2
  cmp <sv
  bcs 1f
  ldx #mos16(2)
  lda <sv+4
  cmp <sv+2
  bcs 2f
  ldx #mos16(4)
  bra 2f
1:
  lda <sv+4
  cmp <sv
  bcs 2f
  ldx #mos16(4)
2:
  .irp i, 0, 1, 2
  lda <su+2*\i, x
  sta <0xc0+4*\i
  lda <sv+2*\i, x
  sta <0xc2+4*\i
  .endr
  lda va
  xba
  and #mos16(0xff00)
  lsr
  clc
  adc sbase
  sta sat
  lda vb
  sec
  sbc va
  beq 1f
  sta slines
  EDGE ua, va, ub, vb, sl, sdl
1:
  lda vc
  sec
  sbc va
  bne 1f
  jmp .Lrightonly
1:
  sta smore
  EDGE ua, va, uc, vc, sh, sdh
  lda vb
  cmp va
  beq .Lleftnext
  cmp vc
  beq .Lboth
  bcs .Lrightfirst
.Lboth:                 // the left side changes first, or none
  jsr .Lrows
  lda vc
  cmp vb
  bne .Lleftnext
  rts
.Lleftnext:
  EDGE ub, vb, uc, vc, sl, sdl
  lda vc
  sec
  sbc vb
  sta slines
  bra .Lrows
.Lrightfirst:
  lda smore
  sta slines
  jsr .Lrows
.Lrightonly:
  lda vb
  sec
  sbc vc
  bne 1f
  rts                   // all three in one line: no rows, not 65536
1:
  sta slines
  EDGE uc, vc, ub, vb, sh, sdh
.Lrows:
  lda sl
  and #mos16(0xff00)
  sta t0
  lda sh
  and #mos16(0xff00)
  sec
  sbc t0
  beq .Lrow
  bmi .Lrow
  xba
  asl
  tax
  lda t0
  xba
  clc
  adc sat
  tay
  lda color
  jmp (mos16(.Lwidths), x)
.Lrow:
  lda sl
  clc
  adc sdl
  sta sl
  lda sh
  clc
  adc sdh
  sta sh
  lda sat
  clc
  adc #mos16(128)
  sta sat
  dec slines
  bne .Lrows
  rts
.Lw1:
  sep #32
  sta mos16(0), y
  rep #32
  bra .Lrow
.macro WIDTH w
.Lw\w:
  .set at, 0
  .rept \w/2
  sta mos16(at), y
  .set at, at+2
  .endr
  .if \w&1
  sta mos16(\w-2), y
  .endif
  jmp .Lrow
.endm
  .irp w, 2,3,4,5,6,7,8,9,10,11,12,13,14,15,16
  WIDTH \w
  .endr
.Lwidest:
  .set at, 0
  .rept 8
  sta mos16(at), y
  .set at, at+2
  .endr
  tya
  clc
  adc #mos16(16)
  tay
  txa
  sec
  sbc #mos16(32)
  tax
  lda color
  jmp (mos16(.Lwidths), x)
.Lwidths:
  .short 0
  .irp w, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16
  .short mos16(.Lw\w)
  .endr
  .rept 111
  .short mos16(.Lwidest)
  .endr
.Lparts:                // 32768 / n
  .short 32767, 32767
  .set n, 2
  .rept 126
  .short 32768/n
  .set n, n+1
  .endr

// ---------------------------------------------------------------- a polygon
.macro VERTEX i
.Lv\i:
  lda [pv+3*\i], y
  tax
  lda >render_seen+6, x
  eor stamp
  cmp #mos16(4096)
  bcc 1f
  jsr transform
1:
  tsb any
  and all
  sta all
  lda >render_seen, x
  sta <px+2*\i
  lda >render_seen+2, x
  sta <py+2*\i
.endm

.Lback:
  lda [pn], y
  bit #mos16(128)
  bne 1f
  rts
1:
  inc back
  bra .Lfacing

.Ldrop:
  rts

polygon:                // Y: polygon * 20
  sty polyy
  stz back
  lda [pnx], y          // which side of it is the camera on?
  sta MA
  lda camx
  sta MB
  lda [pny], y
  ldx PH
  sta MA
  lda camy
  sta MB
  stx t0
  lda [pnz], y
  ldx PH
  sta MA
  lda camz
  sta MB
  txa
  clc
  adc t0
  clc
  adc PH
  sec
  sbc [pd], y
  bmi .Lback
.Lfacing:
  stz any
  lda #mos16(0x3df)     // not OC_WIDE: with each corner far outside on another side it fills the screen
  sta all
  lda [pn], y
  and #mos16(15)
  asl
  tax
  stx n2
  jmp (mos16(.Lvtab), x)
.Lvtab:
  .short 0, 0, 0, mos16(.Lv2), mos16(.Lv3)
  VERTEX 3
  VERTEX 2
  VERTEX 1
  VERTEX 0
  lda all
  beq 1f
  and #mos16(0x3c0)
  beq 2f
  ldx polyx             // far outside
  lda next
  sta >render_skip, x
2:
  rts
1:
  lda acts
  beq 1f
  lda any
  bit #mos16(0x400)
  beq 1f
  jsr occluder
  fcs .Ldrop
1:
  lda any               // is it near enough for its texture? texture.h. What reaches behind the camera is
  bit #mos16(48)
  beq 2f
  lda >render_ground
  bne 3f
  bra 1f
2:
  lda >render_seen+4, x // X is still vertex 0
  sta t0
  lda [pmid], y
  tax
  lda >render_seen+4, x
  clc
  adc t0
  bvs 1f
  bmi 1f
  beq 1f
  cmp mos16(0x0576)
  bcc 3f
  cmp >render_ground    // what lies flat has it further away
  bcs 1f
  lda [pny], y
  clc
  adc #mos16(11585)
  cmp #mos16(23171)
  bcc 1f
3:
  tya
  clc
  adc #mos16(18)
  tay
  lda [pn], y
  sta mos16(0x0574)
  ldy polyy
  bra 4f
1:
  stz mos16(0x0574)
4:
  lda [pn], y
  bit #mos16(64)
  bne .Lwater
  bit #mos16(32)
  bne .Lunder
.Lnowater:
  xba
  sep #32
  sta color
  sta color+1
  cmp #240              // a sea of lava, without its texture: DEEP in game/render.c
  beq .Ldeep
.Lnotdeep:
  rep #32
  lda back
  bne .Lturn
.Lturned:
  lda any
  and #mos16(0x3ff)
  bne .Lclip
  jmp fill
.Lclip:
  bit #mos16(48)
  beq 1f
  jmp clip3
1:
  jmp clip2

.Lwater:                // from above, while it is clear: every other point, and no texture: dithered
  lda >render_laying
  beq 2f
  stz mos16(0x0574)
  bra 1f
2:
  lda back
  bne 1f
  lda >render_clear
  and #mos16(0xff)
  beq 1f
  lda #mos16(0xffff)
  sta mos16(0x0574)
1:
  lda [pn], y
  bra .Lnowater

.Lunder:                // seen through the water: plain
  lda >render_veil
  and #mos16(0xff)
  beq 1f
  stz mos16(0x0574)
1:
  lda [pn], y
  bra .Lnowater

.Ldeep:
  rep #32
  lda mos16(0x0574)
  bne .Lnotdeep
  rts

.Lturn:                 // seen from behind: the corners in the other order
  ldy #mos16(0)
  ldx n2
  dex
  dex
1:
  stx t0
  cpy t0
  bcs 2f
  lda <px, x
  sta t1
  lda mos16(0x0200+px), y
  sta <px, x
  lda t1
  sta mos16(0x0200+px), y
  lda <py, x
  sta t1
  lda mos16(0x0200+py), y
  sta <py, x
  lda t1
  sta mos16(0x0200+py), y
  iny
  iny
  dex
  dex
  bra 1b
2:
  ldy polyy
  bra .Lturned

// Is the polygon Y in front of something that moves? Then that comes first: carry, and it is put on the list for later
.Lanother:
  ldx ordi
  jmp .Lothers
occluder:
  lda any               // its box on the screen first: most of them are elsewhere
  bit #mos16(48)
  beq 2f
  lda #mos16(-16384)    // it reaches behind the camera: everywhere
  sta ax0
  sta ay0
  lda #mos16(16384)
  sta ax1
  sta ay1
  bra 9f
2:
  ldx n2
  lda <px-2, x
  sta ax0
  sta ax1
  lda <py-2, x
  sta ay0
  sta ay1
  dex
  dex
2:
  dex
  dex
  bmi 9f
  lda <px, x
  sec
  sbc ax0
  bpl 3f
  lda <px, x
  sta ax0
  bra 4f
3:
  lda ax1
  sec
  sbc <px, x
  bpl 4f
  lda <px, x
  sta ax1
4:
  lda <py, x
  sec
  sbc ay0
  bpl 3f
  lda <py, x
  sta ay0
  bra 2b
3:
  lda ay1
  sec
  sbc <py, x
  bpl 2b
  lda <py, x
  sta ay1
  bra 2b
9:
  ldx acts
  bra .Lothers
.Lothers:
  dex
  dex
  fmi .Lbehind
  lda >act_right, x
  cmp ax0
  bmi .Lothers
  lda ax1
  cmp >act_left, x
  bmi .Lothers
  lda >act_bottom, x
  cmp ay0
  bmi .Lothers
  lda ay1
  cmp >act_top, x
  bmi .Lothers
  stx ordi
  lda >render_order, x
  tax
  stx lati
  lda [pnx], y
  sta MA
  lda >render_actors+2, x
  sta MB
  nop
  nop
  lda PH
  sta t0
  lda [pny], y
  sta MA
  lda >render_actors+4, x
  sta MB
  nop
  lda t0
  clc
  adc PH
  sta t0
  lda [pnz], y
  sta MA
  lda >render_actors+6, x
  sta MB
  nop
  lda t0
  clc
  adc PH
  sec
  sbc [pd], y
  ldx back
  beq 1f
  eor #mos16(0xffff)
  inc
1:
  clc
  adc #mos16(12)
  bmi .Lputoff
  cmp #mos16(10)        // a mesh: 2 are enough
  fcs .Lanother
  ldx lati
  lda >render_actors, x
  cmp #mos16(4)
  fne .Lanother
.Lputoff:
  lda [pn], y           // water: he is seen through it
  bit #mos16(64)
  fne .Lanother
  and #mos16(15)
  sta t1
  ldx lati              // what is all below his feet does not hide him from above
  lda >render_actors, x
  beq 1f
  cmp #mos16(4)
  beq .Ldolater
  lda >render_actors+4, x
  bra 2f
1:
  lda >gPose+2
2:
  clc
  adc #mos16(4)
  sta t0
  sec
  sbc camy
  bmi 3f
  lda camy              // nor what is all below the eye, if he is above it
  sta t0
3:
  .irp i, 0, 1, 2
  lda [pv+3*\i], y
  tax
  lda t0
  sec
  sbc >render_verts+2, x
  bmi .Ldolater
  .endr
  lda t1
  cmp #mos16(4)
  bcc 1f
  lda [pv+9], y
  tax
  lda t0
  sec
  sbc >render_verts+2, x
  bmi .Ldolater
1:
  jmp .Lanother
.Ldolater:
  ldx laters
  cpx #mos16(256)
  bcs .Lbehind
  tya                   // 20 * its number; + 2: seen from behind
  ldy back
  beq 1f
  inc
  inc
1:
  sta >render_later, x
  lda ordi
  sta >render_after, x
  inx
  inx
  stx laters
  sec
  rts
.Lbehind:
  lda [pv], y           // vertex 0
  tax
  clc
  rts

// ---------------------------------------------------------------- clipping
// A: n, X: d, n <= d: n / d in 1/8192 to t1. Uses A, X
ratio:
  sta t0
  txa
  cmp #mos16(8192)
  bcc 2f
1:
  lsr
  lsr t0
  cmp #mos16(8192)
  bcs 1b
2:
  cmp #mos16(4096)
  bcs 4f
3:
  asl t0
  asl
  cmp #mos16(4096)
  bcc 3b
4:
  asl
  tax
  lda >ROM_ZTABLE, x
  sta MA
  lda t0
  asl
  asl
  sta MB
  nop
  nop
  lda PH
  sta t1
  rts

.macro DISTANCE upper, edge, p, x
  .if \upper
  lda #mos16(\edge)
  sec
  sbc <\p, x
  .else
  lda <\p, x
  .endif
.endm

// One side of the screen: p >= 0, or p <= edge
.macro SIDE p, q, op, oq, upper, edge
  ldx n2
  lda <px
  sta <px, x
  lda <py
  sta <py, x
  ldx #mos16(0)
  txy
  DISTANCE \upper, \edge, \p, x
1:
  sta dist
  asl
  bcs 5f
  lda <\p, x            // inside: stays
  sta mos16(\op), y
  lda <\q, x
  sta mos16(\oq), y
  iny
  iny
  inx
  inx
  DISTANCE \upper, \edge, \p, x
  bpl 8f
  sta t0
  sec                   // and out: from the inner corner, so that the neighbour finds the same point
  lda dist
  sbc t0
  stx savex
  tax
  lda dist
  jsr ratio
  ldx savex
  lda <\q, x
  sec
  sbc <\q-2, x
  asl
  asl
  sta MA
  lda t1
  sta MB
  nop
  nop
  lda PH
  asl
  clc
  adc <\q-2, x
  bra 7f
5:
  inx
  inx
  DISTANCE \upper, \edge, \p, x
  bmi 8f
  sta t0
  sec                   // in
  sbc dist
  stx savex
  tax
  lda t0
  jsr ratio
  ldx savex
  lda <\q-2, x
  sec
  sbc <\q, x
  asl
  asl
  sta MA
  lda t1
  sta MB
  nop
  nop
  lda PH
  asl
  clc
  adc <\q, x
7:
  sta mos16(\oq), y
  lda #mos16(\edge)
  sta mos16(\op), y
  iny
  iny
  DISTANCE \upper, \edge, \p, x
8:
  cpx n2
  beq 9f
  jmp 1b
9:
  sty n2
  tyx
  bne 3f
  rts                   // nothing left
2:
  lda mos16(qx), x
  sta <px, x
  lda mos16(qy), x
  sta <py, x
3:
  dex
  dex
  bpl 2b
.endm

clip2:
  lsr any
  fcc .Lc2
  SIDE px, py, qx, qy, 0, 0
.Lc2:
  lsr any
  fcc .Lc3
  SIDE px, py, qx, qy, 1, 2047
.Lc3:
  lsr any
  fcc .Lc4
  SIDE py, px, qy, qx, 0, 0
.Lc4:
  lsr any
  fcc .Lc5
  SIDE py, px, qy, qx, 1, 1471
.Lc5:
  lda n2
  cmp #mos16(6)
  bcs 1f
  rts
1:
  jmp fill

// How far corner X (in qx, qy, qz, or with OTHER added)  is inside of the plane; to A
.Ld0:                   // z / 2 + x
  lda mos16(qz), x
  cmp #mos16(0x8000)
  ror
  clc
  adc mos16(qx), x
  rts
.Ld1:
  lda mos16(qz), x
  cmp #mos16(0x8000)
  ror
  sec
  sbc mos16(qx), x
  rts
.Ld2:                   // z * 46 / 128 - y
  lda mos16(qz), x
  sta MA
  lda #mos16(23552)
  sta MB
  nop
  nop
  lda PH
  sec
  sbc mos16(qy), x
  rts
.Ld3:
  lda mos16(qz), x
  sta MA
  lda #mos16(23552)
  sta MB
  nop
  nop
  lda PH
  clc
  adc mos16(qy), x
  rts
.Ld4:
  lda mos16(qz), x
  sec
  sbc #mos16(NEAR)
  rts

distance:
  jmp (mos16(dget))
.Ldjump:
  .short mos16(.Ld0), mos16(.Ld1), mos16(.Ld2), mos16(.Ld3), mos16(.Ld4)

// one coordinate between the corners from and to (offsets of words): c = from + (to - from) * t1 / 8192
.macro BETWEEN c, o, from, to
  lda mos16(\c+\to), x
  sec
  sbc mos16(\c+\from), x
  sta MA
  lda t1
  sta MB
  nop
  nop
  lda P0
  sta t0
  lda PH
  asl t0
  rol
  asl t0
  rol
  asl t0
  rol
  clc
  adc mos16(\c+\from), x
  sta mos16(\o), y
.endm

clip3:
  lda any
  and #mos16(31)
  sta planes
  ldx #mos16(0)         // the corners in the camera's space
1:
  stx savex
  txa
  ldx back
  beq 2f
  eor #mos16(0xffff)    // n2 - 2 - x
  sec
  adc n2
  dec
  dec
2:
  clc
  adc polyy
  tay
  lda [pv], y
  tax
  lda >render_space, x
  sta tx
  lda >render_space+2, x
  sta ty
  lda >render_seen+4, x
  ldx savex
  sta mos16(cz), x
  lda tx
  sta mos16(cx), x
  lda ty
  sta mos16(cy), x
  inx
  inx
  cpx n2
  bne 1b

  lda #mos16(8)         // near, bottom, top, right, left
  sta plane
  lda #mos16(OTHER)
  sta cfrom
  stz cto
  clc
  adc n2
  sta cend
.Lplane:
  asl planes            // bit 4 first
  lda planes
  bit #mos16(32)
  bne 1f
  jmp .Lplaned
1:
  ldx plane
  lda >.Ldjump, x
  sta mos16(dget)
  ldy cfrom              // the first one again at the end
  ldx cend
  lda mos16(qx), y
  sta mos16(qx), x
  lda mos16(qy), y
  sta mos16(qy), x
  lda mos16(qz), y
  sta mos16(qz), x
  tyx
  ldy cto
  jsr distance
.Lcorner:
  sta dist
  asl
  fcs .Lout
  lda mos16(qx), x
  sta mos16(qx), y
  lda mos16(qy), x
  sta mos16(qy), y
  lda mos16(qz), x
  sta mos16(qz), y
  iny
  iny
  inx
  inx
  jsr distance
  bmi 1f
  jmp .Lcornered
1:
  pha
  sta t0
  lda dist
  sec
  sbc t0
  phx
  tax
  lda dist
  jsr ratio
  plx
  BETWEEN qx, qx, -2, 0
  BETWEEN qy, qy, -2, 0
  BETWEEN qz, qz, -2, 0
  iny
  iny
  pla
  jmp .Lcornered
.Lout:
  inx
  inx
  jsr distance
  fmi .Lcornered
  pha
  sta t0
  sec
  sbc dist
  phx
  tax
  lda t0
  jsr ratio
  plx
  BETWEEN qx, qx, 0, -2
  BETWEEN qy, qy, 0, -2
  BETWEEN qz, qz, 0, -2
  iny
  iny
  pla
.Lcornered:
  cpx cend
  beq 1f
  jmp .Lcorner
1:
  sty cend               // and now the other way
  tya
  ldx cto
  ldy cfrom
  stx cfrom
  sty cto
  sec
  sbc cfrom
  sta n2
  cmp #mos16(6)
  bcs .Lplaned
  rts
.Lplaned:
  dec plane
  dec plane
  bmi 1f
  jmp .Lplane
1:
  ldx cfrom
.Lproject:
  stx savex
  lda mos16(qx), x
  sta tx
  lda mos16(qy), x
  sta ty
  lda mos16(qz), x
  bmi 1f
  cmp #mos16(NEAR)
  bcs 2f
1:
  lda #mos16(NEAR)
2:
  sta tz
  PROJECT
  lda savex
  sec
  sbc cfrom
  tax
  lda tpx
  bpl 1f
  lda #mos16(0)
1:
  cmp #mos16(2048)
  bcc 1f
  lda #mos16(2047)
1:
  sta <px, x
  lda tpy
  bpl 1f
  lda #mos16(0)
1:
  cmp #mos16(1472)
  bcc 1f
  lda #mos16(1471)
1:
  sta <py, x
  ldx savex
  inx
  inx
  cpx cend
  beq 1f
  jmp .Lproject
1:                      // a little higher, GROW in game/render.c: no cracks beside neighbours that are not cut
  ldx n2
  dex
  dex
  lda <py, x
  sta t0
  sta t1
1:
  dex
  dex
  bmi 3f
  lda <py, x
  cmp t0
  bcs 2f
  sta t0
2:
  cmp t1
  bcc 1b
  sta t1
  bra 1b
3:
  lda t0
  clc
  adc t1
  lsr
  sta t0                // the middle
  ldx n2
1:
  dex
  dex
  bmi fill
  lda t0
  cmp <py, x
  lda <py, x
  bcs 2f                // upper half
  adc #mos16(2)
  cmp #mos16(1472)
  bcc 4f
  lda #mos16(1471)
  bra 4f
2:
  sbc #mos16(2)
  bcs 4f
  lda #mos16(0)
4:
  sta <py, x
  bra 1b

// ---------------------------------------------------------------- filling
fill:
  ldx n2
  lda <px
  sta <px, x
  lda <py
  sta <py, x
1:
  lda <py, x
  clc
  adc #mos16(7)
  SHR4
  sta <row, x
  dex
  dex
  bpl 1b
  lda #mos16(127)
  sta top
  stz bottom
  ldx #mos16(0)
.Ledge:
  lda <row+2, x
  sec
  sbc <row, x
  bne 1f
  inx
  inx
  cpx n2
  bne .Ledge
  jmp .Lspans
1:
  stx savex
  bcs .Lleft
  jmp .Lright

.Lleft:                 // down, A lines
  asl
  asl
  sta count             // 4 bytes of code for each
  lda <row, x
  cmp top
  bcs 1f
  sta top
1:
  lda <row+2, x
  cmp bottom
  bcc 1f
  sta bottom
1:
  eor #mos16(0xffff)    // where the last one is: L0 - row, the word before
  clc
  adc #mos16(EDGES-0x200+L0+1)
  sta rj
  lda <px+2, x
  sec
  sbc <px, x
  SHL4
  sta MA
  lda <py+2, x
  sec
  sbc <py, x
  cmp #mos16(17)
  bcc .Lleft1
  asl
  tax
  lda >ROM_DYTABLE, x
  sta MB
  ldx savex
  lda P0
  asl
  lda PH
  rol
  sta slope
  sta MA
  lda <py, x
  clc
  adc #mos16(7)
  eor #mos16(0xffff)
  and #mos16(15)
  SHL4
  sta MB
  lda <px, x
  SHL4
  clc
  adc P1
  clc
  adc #mos16(0x7f-0x100)
  ldx rj
  bra walk

.Lleft1:                // one line
  SHL4
  asl
  sta t0
  lda <py, x
  clc
  adc #mos16(7)
  eor #mos16(0xffff)
  and #mos16(15)
  ora t0
  asl
  tax
  lda >ROM_STEEP, x
  sta MB
  ldx savex
  lda <px, x
  SHL4
  sta t0
  lda P0
  asl
  lda PH
  rol
  clc
  adc t0
  clc
  adc #mos16(0x7f-0x100)
  ldx rj
  sep #32               // only this line: the next one may be done already
  xba
  sta <1, x
  rep #32
  bra .Ledged

.Lright1:
  SHL4
  asl
  sta t0
  lda <py, x
  clc
  adc #mos16(7)
  and #mos16(15)
  inc
  adc t0
  asl
  tax
  lda >ROM_STEEP, x
  sta MB
  ldx savex
  lda <px, x
  SHL4
  sta t0
  lda P0
  asl
  lda PH
  rol
  clc
  adc t0
  dec
  ldx rj
  sep #32               // only this line: the next one may be done already
  xba
  sta <1, x
  rep #32
.Ledged:
  ldx savex
  inx
  inx
  cpx n2
  feq .Lspans
  jmp .Ledge

.Lright:                // up, -A lines
  eor #mos16(0xffff)
  inc
  asl
  asl
  sta count
  lda <row+2, x
  clc
  adc #mos16(EDGES-0x200+R0-1)
  sta rj
  lda <px+2, x
  sec
  sbc <px, x
  SHL4
  sta MA
  lda <py, x
  sec
  sbc <py+2, x
  cmp #mos16(17)
  bcc .Lright1
  asl
  tax
  lda >ROM_DYTABLE, x
  sta MB
  ldx savex
  lda P0
  asl
  lda PH
  rol
  sta slope
  sta MA
  lda <py, x
  clc
  adc #mos16(7)
  and #mos16(15)
  inc
  SHL4
  sta MB
  lda <px, x
  SHL4
  clc
  adc P1
  dec
  ldx rj

// A: the edge in its first line, X: where its last line's word goes; upwards in memory from there
walk:
  tay
  lda #mos_ptr32_lo16(.Lwalked+4)
  sec
  sbc count
  sta mos16(ptr)
  lda slope
  bmi 1f
  tya
  clc
  jmp (mos16(ptr))
1:
  dec slope             // the carry that every addition leaves makes up for it
  tya
  sec
  jmp (mos16(ptr))
  .set .Li, 91
  .rept 91
  sta <.Li, x
  adc slope
  .set .Li, .Li-1
  .endr
.Lwalked:
  sep #32               // only this line: the next one may be done already
  xba
  sta <1, x
  rep #32
  jmp .Ledged

.Lspans:
  lda bottom            // the end: genspans.py
  cmp top
  beq 1f
  bcs 2f
1:
  rts
2:
  ldx mos16(0x0574)
  beq 1f
  cpx #mos16(0xffff)
  beq dithered
  jmp texture_spans
plain_spans:            // A: bottom
1:
  tax
  lda color
  cmp #mos16(240*257)
  beq 9f
  txa
  stz mos16(EDGES+R0), x
  eor #mos16(0xffff)
  clc
  adc #mos16(L0)
  tax
  lda #mos16(0x0200)
  sta mos16(EDGES), x
  ldy color
  lda top
  asl
  tax
  tsc
  sta mos16(EDGES+0xc4)
  sep #32
  lda bm
  sta mos16(0x2225)
  inc
  sta mos16(EDGES+0xc0)
  phy
  plb
  rep #32
  lda #mos16(EDGES)
  tcd
  sep #32
  jmp (mos16(span_entries), x)
9:
  rts

// A: bottom. The points whose x + y is even: fill()'s sHalf in game/render.c
#define dend   <0x50
#define dright <0x52    /* the line, and L0 less than that */
#define dleft  <0x54
#define dat    <0x56    /* the line's place in bank 41 */
#define dx0    <0x58
dithered:
  sta dend
  lda bm
  and #mos16(7)
  xba
  .rept 5
  asl
  .endr
  sta dat
  lda top
  sta dright
  xba
  lsr
  clc
  adc dat
  sta dat
  lda #mos16(L0)
  sec
  sbc top
  sta dleft
  phb
  pea 0x4141
  plb
  plb
.Ldline:
  ldx dleft
  lda >EDGES, x
  inc
  and #mos16(0xff)      // the first point
  sta dx0
  eor dright
  and #mos16(1)
  clc
  adc dx0
  sta dx0
  ldx dright
  lda >EDGES+R0, x      // the last one
  and #mos16(0xff)
  cmp #mos16(128)
  bcc 1f
3:
  jmp .Ldnext
1:
  sbc dx0               // carry clear: one less; + 1: how many are left, rounded up below
  inc
  bmi 3b
  lsr                   // points - 1
  sta <0xdc
  asl
  adc <0xdc             // 3 bytes of code for each
  eor #mos16(0xffff)
  clc
  adc #mos_ptr32_lo16(.Ldend-3+1)
  sta <0xdc             // ptr
  lda dat
  clc
  adc dx0
  tax
  sep #32
  lda color
  jmp (mos16(ptr))
  .set .Li, 126
  .rept 64
  sta mos16(.Li), x
  .set .Li, .Li-2
  .endr
.Ldend:
  rep #32
.Ldnext:
  lda dat
  clc
  adc #mos16(128)
  sta dat
  dec dleft
  lda dright
  inc
  sta dright
  cmp dend
  bcs 1f
  jmp .Ldline
1:
  plb
  rts

.globl spans_done
spans_done:
  rep #32
  lda <0xc4
  tcs
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  rts

#include "actors.h"
// ---------------------------------------------------------------- Mario's place: render_mario in game/render.c
#define pose(n) gPose+n
#define cam0  <0x82
#define cam1  <0x84
#define cam2  <0x86
#define oldm  <0x88      /* there was a set to draw */
#define mpends <0xbc
#define kk    <0x8a
#define radius <0x8c
#define rec   0x8e      /* 3 bytes */
#define sx_   <0x92
#define cx_   <0x94
#define sy_   <0x96
#define cy_   <0x98
#define sz_   <0x9a
#define cz_   <0x9c
#define sxsy  <0x9e
#define sxcy  <0xa0
#define wz    <0xa2
#define wx    <0xa4
#define wy    <0xa6
#define ww    <0xa8
#define atx   <0xaa
#define aty   <0xac
#define f0    <0xae
#define f1    <0xb0
#define f2    <0xb2
#define s1    <0xb4
#define s2    <0xb6
#define s3    <0xb8
#define s4    <0xba
.macro HI a, b
  lda \a
  sta MA
  lda \b
  sta MB
  nop
  nop
  lda PH
.endm
.macro Q15 a, b
  lda \a
  sta MA
  lda \b
  sta MB
  nop
  lda P0
  asl
  lda PH
  rol
.endm
.macro SINE angle, plus, to
  lda \angle
  .if \plus
  clc
  adc #mos16(\plus)
  .endif
  lsr
  lsr
  lsr
  and #mos16(0x1ffe)
  tax
  lda >ROM_SINES, x
  sta \to
.endm
.macro ADDTO v
  clc
  adc \v
  sta \v
.endm
// a row of the matrix into the job: factors without their signs; how each product joins the sum so far, which may be the other way round
.macro JOBROW i, from   // the factors of x, y or depth, and where to begin: corners() in game/render.c
  stz s3                // the sum
  .irp j, 0, 1, 2
  lda >mv(12+6*\i+2*\j)
  .if \i == 1           // down
  eor #mos16(0xffff)
  inc
  .endif
  .if \i == 2
  asl
  asl
  .endif
  sta >render_job+6*\i+2*\j
  clc
  adc s3
  sta s3
  .endr
  asl                   // the corners have 128 too much
  asl
  asl
  eor #mos16(0xffff)
  sec
  adc #mos16(\from)
  sta >render_job+18+2*\i
.endm
.macro TILTED at             // the axes from pitch, yaw, roll there
  SINE >\at, 0, sx_
  SINE >\at, 0x4000, cx_
  SINE >\at+4, 0, sz_
  SINE >\at+4, 0x4000, cz_
  Q15 sx_, sy_
  sta sxsy
  Q15 sx_, cy_
  sta sxcy
  Q15 cy_, cz_
  sta s1
  Q15 sxsy, sz_
  clc
  adc s1
  sta <0x70
  Q15 cx_, sz_
  sta <0x72
  Q15 sy_, cz_
  sta s1
  Q15 sxcy, sz_
  sec
  sbc s1
  sta <0x74
  Q15 cy_, sz_
  sta s1
  Q15 sxsy, cz_
  sec
  sbc s1
  sta <0x76
  Q15 cx_, cz_
  sta <0x78
  Q15 sxcy, cz_
  sta s1
  Q15 sy_, sz_
  clc
  adc s1
  sta <0x7a
  Q15 cx_, sy_
  sta <0x7c
  lda sx_
  eor #mos16(0xffff)
  inc
  sta <0x7e
  Q15 cx_, cy_
  sta <0x80
.endm
.section .mos.dbr.noinit.render
.globl render_heads, render_msets
render_heads: .zero 32        // struct Head in game/render.c, for each set
render_msets: .zero 16         // two sets of corners: the shades' place, the sun, his size then
mown: .zero 2           // his size now
.section .mos.dbr.bss,"aw",@nobits
mhave: .zero 2          // is there a set to draw
mlook: .zero 2          // 1: he is of metal: his colours are one byte further on
mpend: .zero 2          // is the other one on order
mcur:  .zero 2          // which one is drawn: 0 or 8
.section .render
.globl render_mario
render_mario:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  lda >mhave
  sta oldm
  lda >mpend
  sta mpends
  lda #mos16(0)
  sta >mhave
  sta >mpend
  sta >mv(0)
  lda >pose(18)
  and #mos16(255)
  fne .Lposed
.Lnowhere:
  plb
  pld
  rtl
.Lposed:
  lda >pose(14)
  asl
  tax
  lda >ROM_MARIO_MODEL+8*MARIO_TRIS, x
  clc
  adc >pose(16)
  sta s1
  lda >ROM_MARIO_MODEL+8*MARIO_TRIS+2*MARIO_ANIMS, x
  sta s2
  ldx s1
  lda >ROM_MARIO_MODEL+MARIO_WHICH, x
  and #mos16(255)
  asl
  adc s2
  tax
  lda >ROM_MARIO_MODEL+MARIO_LISTS, x
  tay                   // its place / 8, tools/poses.py
  asl
  sta <rec
  lda #mos16(0)
  rol
  asl <rec
  rol
  asl <rec
  rol
  sta <rec+2
  lda <rec
  clc
  adc #mos16(ROM_MARIO_FRAMES&0xffff)
  sta <rec
  lda <rec+2
  adc #mos16(ROM_MARIO_FRAMES>>16)
  sta <rec+2
  cpy #mos16(MARIO_PACKED)
  bcc 1f
  ora #mos16(0x8000)    // not whole: snes/main.s, m_packed
  sta >mv(40)
  lda <rec
  sta >mv(38)
  bra 2f
1:
  lda <rec
  clc
  adc #mos16(8)
  sta >mv(38)
  lda <rec+2
  adc #mos16(0)
  sta >mv(40)
2:
  lda <rec
  clc
  adc #mos16(8+3*MARIO_VERTS)
  sta >mv(42)
  lda <rec+2
  adc #mos16(0)
  sta >mv(44)
  ldy #mos16(6)
  lda [rec], y
  sta radius
  dey
  dey
  lda [rec], y
  sta f2
  dey
  dey
  lda [rec], y
  sta f1
  lda [rec]
  sta f0
  lda >pose(10)
  clc
  adc #mos16(0x2000)
  xba
  lsr
  lsr
  lsr
  lsr
  lsr
  lsr
  and #mos16(3)
  sta >mv(46)
  lda >pose(18)         // how he looks: the byte above
  and #mos16(0xff00)
  ora >mv(46)
  sta >mv(46)
  SINE >pose(10), 0, sy_
  SINE >pose(10), 0x4000, cy_
  lda >pose(8)
  ora >pose(12)
  bne .Ltilted
  lda cy_
  sta <0x70
  sta <0x80
  lda sy_
  sta <0x7c
  eor #mos16(0xffff)
  inc
  sta <0x74
  stz <0x72
  stz <0x76
  stz <0x7a
  stz <0x7e
  lda #mos16(32767)
  sta <0x78
  jmp .Lturning
.Ltilted:
  TILTED pose(8)
.Lturning:
  lda >pose(20)         // squashed, or he shrinks
  beq 1f
  .irp v, f0, f1, f2
  lda \v
  sta MA
  lda >pose(20)
  sta MB
  nop
  nop
  lda P1
  sta \v
  .endr
  .irp v, 0x76, 0x78, 0x7a
  Q15 <\v, >pose(22)
  sta <\v
  .endr
1:
  Q15 f0, <0x70
  sta s1
  Q15 f1, <0x76
  ADDTO s1
  Q15 f2, <0x7c
  clc
  adc s1
  clc
  adc >pose(0)
  sta >mv(2)
  sec
  sbc camx
  asl
  sta s2
  Q15 f0, <0x72
  sta s1
  Q15 f1, <0x78
  ADDTO s1
  Q15 f2, <0x7e
  clc
  adc s1
  clc
  adc >pose(2)
  sta >mv(4)
  sec
  sbc camy
  asl
  sta s3
  Q15 f0, <0x74
  sta s1
  Q15 f1, <0x7a
  ADDTO s1
  Q15 f2, <0x80
  clc
  adc s1
  clc
  adc >pose(4)
  sta >mv(6)
  sec
  sbc camz
  asl
  sta s4
  jsr .Lcamera
  jsr .Lonscreen
  fcs .Lnowhere
  lda >pose(20)
  beq 1f
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda P1
  sta kk
1:
  lda atx
  sta >mv(8)
  lda aty
  sta >mv(10)
  lda radius
  xba
  and #mos16(0xff00)
  lsr
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  clc
  adc #mos16(16)
  sta >mown
  sta s1
  lda >mcur
  ldx mpends
  beq 1f
  eor #mos16(8)         // what the last picture asked for
  sta >mcur
1:
  tax
  lda mpends
  ora oldm
  bne 1f
  sta >render_msets+6, x
1:
  lda >render_msets+6, x
  cmp s1
  bcc 1f
  sta s1
1:
  ldx #mos16(1)         // all of him on the screen?
  lda atx
  sec
  sbc s1
  sta >mv(30)
  bpl 1f
  ldx #mos16(2)
  bra 2f
1:
  cmp #mos16(2048)
  fcs .Lnowhere
2:
  lda atx
  clc
  adc s1
  sta >mv(32)
  fmi .Lnowhere
  cmp #mos16(2048)
  bcc 1f
  ldx #mos16(2)
1:
  lda aty
  sec
  sbc s1
  sta >mv(34)
  bpl 1f
  ldx #mos16(2)
  bra 2f
1:
  cmp #mos16(1472)
  fcs .Lnowhere
2:
  lda aty
  clc
  adc s1
  sta >mv(36)
  fmi .Lnowhere
  cmp #mos16(1472)
  bcc 1f
  ldx #mos16(2)
1:
  txa
  sta >mv(0)
  lda #mos16(1)
  sta >mhave
  lda mpends
  beq 1f
  jmp .Lwanted
1:
  HI <0x70, m00
  sta s1
  HI <0x74, m02
  clc
  adc s1
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  asl
  sta >mv(12)
  HI <0x70, m10
  sta s1
  HI <0x72, m11
  clc
  adc s1
  sta s1
  HI <0x74, m12
  clc
  adc s1
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  asl
  sta >mv(18)
  HI <0x70, m20
  sta s1
  HI <0x72, m21
  clc
  adc s1
  sta s1
  HI <0x74, m22
  clc
  adc s1
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  sta >mv(24)
  HI <0x76, m00
  sta s1
  HI <0x7a, m02
  clc
  adc s1
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  asl
  sta >mv(14)
  HI <0x76, m10
  sta s1
  HI <0x78, m11
  clc
  adc s1
  sta s1
  HI <0x7a, m12
  clc
  adc s1
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  asl
  sta >mv(20)
  HI <0x76, m20
  sta s1
  HI <0x78, m21
  clc
  adc s1
  sta s1
  HI <0x7a, m22
  clc
  adc s1
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  sta >mv(26)
  HI <0x7c, m00
  sta s1
  HI <0x80, m02
  clc
  adc s1
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  asl
  sta >mv(16)
  HI <0x7c, m10
  sta s1
  HI <0x7e, m11
  clc
  adc s1
  sta s1
  HI <0x80, m12
  clc
  adc s1
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  asl
  sta >mv(22)
  HI <0x7c, m20
  sta s1
  HI <0x7e, m21
  clc
  adc s1
  sta s1
  HI <0x80, m22
  clc
  adc s1
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  sta >mv(28)
  lda >mcur             // the other set; this one if there was none
  ldx oldm
  beq 1f
  eor #mos16(8)
1:
  tax
  lda >mv(40)
  bpl 2f
  lda #mos16(0xbfa0)    // the shades will be there: SHADES_OF in game/render.c
  cpx #mos16(0)
  beq 1f
  lda #mos16(0xc760)
1:
  sta >mv(42)
  lda #mos16(0x41)
  sta >mv(44)
2:
  lda oldm
  sta >mpend
  lda >mv(42)
  sta >render_msets, x
  lda >mv(44)
  sta >render_msets+2, x
  lda >mv(46)
  sta >render_msets+4, x
  lda >mown
  sta >render_msets+6, x
1:
  lda >0x00010c         // MARIO_DONE: the last ones are ready
  cmp >0x00012c
  bne 1b
  lda #mos16(0xc040)
  cpx #mos16(0)
  beq 1f
  lda #mos16(0xc040+MARIO_SET)
1:
  sta >render_job+56
  lda >mv(38)
  sta >render_job+48
  lda >mv(40)
  sta >render_job+50
  lda #mos16((ROM_MARIO_MODEL+MARIO_TAIL)&0xffff)
  sta >render_job+52
  lda #mos16((ROM_MARIO_MODEL+MARIO_TAIL)>>16)
  sta >render_job+54
  lda >mv(42)
  sta >render_job+58
  lda >mv(44)
  sta >render_job+60
  lda >mv(46)
  sta >render_job+62
  JOBROW 0, 2056*16
  JOBROW 1, 2056*16
  JOBROW 2, 174*64

// which picture of his head, and how it lies: head_view in game/render.c
.macro LOW a, b
  lda \a
  sta MA
  lda \b
  sta MB
  nop
  nop
  lda P0
.endm
.macro SEENFROM j, to
  LOW >mv(24), <0x70+6*\j
  sta s1
  LOW >mv(26), <0x72+6*\j
  ADDTO s1
  LOW >mv(28), <0x74+6*\j
  clc
  adc s1
  eor #mos16(0xffff)
  inc
  sta \to
.endm
  ldy #mos16(8+3*MARIO_VERTS+MARIO_TRIS)
  lda >mv(40)
  bpl 1f
  ldy #mos16(8)
1:
  ldx #mos16(0)
1:
  lda [rec], y
  and #mos16(255)
  eor #mos16(128)
  sec
  sbc #mos16(128)
  sta <0x70, x
  iny
  inx
  inx
  cpx #mos16(18)
  bne 1b
  SEENFROM 0, f0
  SEENFROM 1, f1
  SEENFROM 2, f2
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  sta s2
  sta s3
  lda f0
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  sta s1
  sta s4
  cmp s2
  bcc 1f
  sta s3                // the larger one, the smaller one
  lda s2
  sta s4
1:
  lsr s4
  lsr s4
  ldx #mos16(2)
  HI s3, #mos16(10945)
  cmp s4
  bcc 1f
  dex
  HI s3, #mos16(3259)
  cmp s4
  bcc 1f
  dex
1:
  stx s3
  lda s2
  cmp s1
  bcs 1f
  lda #mos16(4)
  sbc s3                // carry is clear: one less
  inc
  sta s3
1:
  lda f2
  bpl 1f
  lda #mos16(8)
  sec
  sbc s3
  sta s3
1:
  lda f1
  xba
  and #mos16(255)
  eor #mos16(128)
  tax
  lda >ROM_HEADS+HEAD_ROWS, x
  and #mos16(255)
  sta s4
  asl
  asl
  asl
  clc
  adc s4
  clc
  adc s3
  xba
  sta wz                // where the picture is
  lda s3
  asl
  tax
  lda >ROM_HEADS+HEAD_COS, x
  sta sx_
  lda >ROM_HEADS+HEAD_SIN, x
  ldy f0
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  sta cx_
  .irp j, 0, 2, 4
  LOW sx_, <0x70+\j
  sta s1
  LOW cx_, <0x7c+\j
  eor #mos16(0xffff)
  sec
  adc s1
  asl
  asl
  sta <0x96+\j
  .endr
  .irp i, 0, 1
  HI >mv(12+6*\i), <0x96
  sta s1
  HI >mv(14+6*\i), <0x98
  ADDTO s1
  HI >mv(16+6*\i), <0x9a
  clc
  adc s1
  .if \i == 1           // down: JOBROW
  eor #mos16(0xffff)
  inc
  .endif
  SHL4
  sta <0xb6+2*\i
  .endr
  lda >pose(20)
  beq 1f
  Q15 <0xb6, >pose(22)
  sta <0xb6
  Q15 <0xb8, >pose(22)
  sta <0xb8
  Q15 kk, >pose(22)
  sta kk
1:
  HI kk, #mos16(HEAD_SCALE)
  inc
  lsr
  cmp #mos16(7)
  bcs 1f
  lda #mos16(7)
1:
  cmp #mos16(64)
  bcc 1f
  lda #mos16(63)
1:
  sta s4
  asl
  tax
  lda >ROM_HEADS+HEAD_STEPS, x
  sta s1
  lda >mcur
  ldx oldm
  beq 1f
  eor #mos16(8)
1:
  asl
  tax
  lda s4
  sta >render_heads+12, x
  lda wz
  clc
  adc #mos16(ROM_HEADS&0xffff)
  sta >render_heads, x
  lda #mos16(ROM_HEADS>>16)
  sta >render_heads+14, x
  HI s2, s1
  asl
  sta s2
  HI s3, s1
  asl
  sta s3
  HI s3, #mos16(20644)
  eor #mos16(0xffff)
  inc
  sta >render_heads+6, x
  HI s2, #mos16(20644)
  sta >render_heads+10, x
  HI s2, #mos16(23593)
  ldy f0
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  sta >render_heads+4, x
  HI s3, #mos16(18063)
  ldy f0
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  sta >render_heads+8, x
  lda #mos16(0x800)
  ldy f0
  bpl 1f
  dec
1:
  sta >render_heads+2, x
  lda >0x00012c         // MARIO_REQ
  inc
  sta >0x00012c
.Lwanted:
  lda >mcur
  tax
  lda >render_msets, x
  sta >mv(42)
  lda >render_msets+2, x
  sta >mv(44)
  lda >render_msets+4, x
  sta >mv(46)
  lda #mos16(0xc040)
  cpx #mos16(0)
  beq 1f
  lda #mos16(0xc040+MARIO_SET)
1:
  sta >mv(82)
  lda >mpend
  cmp #mos16(1)         // carry: the one before
  lda >0x00012c
  bcc 1f
  dec
1:
  sta >mv(88)
  lda atx
  clc
  adc #mos16(8)
  ASR4
  sec
  sbc #mos16(128)
  sta >mv(84)
  lda aty
  clc
  adc #mos16(8)
  ASR4
  sec
  sbc #mos16(128)
  sta >mv(86)
.Lshadow:
  lda #mos16(0)
  sta >mv(48)
  lda >pose(2)
  sec
  sbc >pose(6)
  bpl 1f
  cmp #mos16(-100)
  fcc .Lnowhere
  lda #mos16(0)
1:
  cmp #mos16(1024)
  fcs .Lnowhere
  lsr
  lsr
  lsr
  lsr
  lsr
  eor #mos16(0xffff)
  clc
  adc #mos16(53)
  sta radius
  lda >pose(6)          // seen from above only
  sec
  sbc camy
  fpl .Lnowhere
  asl
  sta s3
  lda >pose(0)
  sec
  sbc camx
  asl
  sta s2
  lda >pose(4)
  sec
  sbc camz
  asl
  sta s4
  jsr .Lcamera
  jsr .Lonscreen
  fcs .Lnowhere
  lda radius
  xba
  and #mos16(0xff00)
  lsr
  sta MA
  lda kk
  sta MB
  nop
  nop
  lda PH
  sta s1
  Q15 s1, m00
  sta sx_
  Q15 s1, m02
  sta cx_
  Q15 s1, m10
  sta sy_
  Q15 s1, m12
  sta cy_
  lda #mos16(1)
  sta s2                // on the screen
  ldx #mos16(0)
.Lround:
  lda >.Lcircle, x
  sta s3
  lda >.Lcircle+4, x
  sta s4
  Q15 sx_, s3
  sta s1
  Q15 cx_, s4
  clc
  adc s1
  clc
  adc atx
  sta >mv(50), x
  cmp #mos16(2048)
  bcc 1f
  inc s2
1:
  Q15 sy_, s3
  sta s1
  Q15 cy_, s4
  clc
  adc s1
  eor #mos16(0xffff)
  sec
  adc aty
  sta >mv(66), x
  cmp #mos16(1472)
  bcc 1f
  inc s2
1:
  inx
  inx
  cpx #mos16(16)
  fne .Lround
  lda s2
  sta >mv(48)
  jmp .Lnowhere
.Lcircle:
  .short 32767, 23170, 0, -23170, -32767, -23170, 0, 23170, 32767, 23170

// s2, s3, s4 (2 * the distance to the camera) to cam0..2
.Lcamera:
  HI s2, m00
  sta s1
  HI s4, m02
  clc
  adc s1
  inc
  sta cam0
  HI s2, m10
  sta s1
  HI s3, m11
  clc
  adc s1
  sta s1
  HI s4, m12
  clc
  adc s1
  inc
  sta cam1
  HI s2, m20
  sta s1
  HI s3, m21
  clc
  adc s1
  sta s1
  HI s4, m22
  clc
  adc s1
  inc
  sta cam2
  rts

// atx, aty, kk: 2^20 / depth. Carry: not to be drawn
.Lonscreen:
  lda cam2
  cmp #mos16(160)
  bcc .Lnotthere
  cmp #mos16(16384)
  bcs .Lnotthere
  sec
  sbc cam0
  bmi .Lnotthere
  lda cam2
  clc
  adc cam0
  bmi .Lnotthere
  lda cam2
  sec
  sbc cam1
  bmi .Lnotthere
  lda cam2
  clc
  adc cam1
  bmi .Lnotthere
  ldy #mos16(7)
  lda cam2
1:
  cmp #mos16(8192)
  bcs 1f
  asl
  asl cam0
  asl cam1
  dey
  bra 1b
1:
  asl
  tax
  lda >ROM_ZTABLE, x
  sta MA
  tax
  lda cam0
  sta MB
  nop
  nop
  lda PH
  clc
  adc #mos16(1024)
  sta atx
  lda cam1
  sta MB
  lda #mos16(736)
  sec
  sbc PH
  sta aty
  txa
1:
  lsr
  dey
  bne 1b
  sta kk
  clc
  rts
.Lnotthere:
  sec
  rts

#include "texture.h"

// ---------------------------------------------------------------- render_turned: the axes of something with these angles, to bank 40
.section .mos.dbr.noinit.render
.globl render_turned, render_turned_in
render_turned_in: .zero 8       // pitch, yaw, roll as in gPose; where to
.section .render
render_turned:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  SINE >render_turned_in+2, 0, sy_
  SINE >render_turned_in+2, 0x4000, cy_
  TILTED render_turned_in
  lda >render_turned_in+6
  tax
  .irp i, 0, 1, 2, 3, 4, 5, 6, 7, 8
  lda <0x70+2*\i
  sta >0x400000+2*\i, x
  .endr
  plb
  pld
  rtl

// ---------------------------------------------------------------- render_shade_box: what is behind a dialogue's words: each colour becomes the table's
.section .mos.dbr.noinit.render
.globl render_shade_box, render_shade
render_shade: .zero 10        // where in bank 41, the table (24 bits, 32), width, lines: struct in game/render.h
.section .render
render_shade_box:
  phb
  phd
  lda #mos16(0x0200)
  tcd
  lda >render_shade+2
  sta <0x70
  lda >render_shade+4
  sta <0x72
  lda >render_shade+8
  sta <0x76
  lda >render_shade
  tax
  pea 0x4141
  plb
  plb
1:
  lda >render_shade+6
  sta <0x74
  phx
2:
  lda mos16(0), x             // two points at once
  sta <0x78
  and #mos16(0xFF)
  tay
  lda [0x70], y
  and #mos16(0xFF)
  sta <0x7A
  lda <0x79
  and #mos16(0xFF)
  tay
  lda [0x70], y
  xba
  and #mos16(0xFF00)
  ora <0x7A
  sta mos16(0), x
  inx
  inx
  dec <0x74
  dec <0x74
  bne 2b
  pla
  clc
  adc #mos16(128)
  tax
  dec <0x76
  bne 1b
  pld
  plb
  rtl
