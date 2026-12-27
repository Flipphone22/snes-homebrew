// Walks through the map: the BSP to a point, along a line of sight, and what is near in a block.
// The direct page is at $0300 meanwhile (as segs.S), where C puts the arguments. From $B0 to $DF
// are the pointers of the level (P_WalkLevel in p_maputl.c), at $A0 the view's place while drawing.
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306
#define P1  0x002308
#define DRAWSEG_BYTES 27
#define CHECKED 64     // r_draw.c
#define VIEWANGLETOXMAX 1048

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
  phd
  pha
  lda #mos16(768)
  tcd
  pla
.endm

.macro LESS b           // N set if A < the operand, both signed
  sec
  sbc \b
  bvc 90f
  eor #mos16(32768)
90:
  cmp #mos16(0)
.endm

#define nodes   <0xb0
#define node    <0x40

// The nodes lie in one bank (tools/mkrom.py), and the data bank register shows it while a node's
// fields are read; near() is for afterwards.
.macro NODEBANK
  pei (nodes+1)
  plb
  plb
.endm
.macro OWNBANK
  pea mos16(0x4040)
  plb
  plb
.endm
.macro NODEAT           // node A, which is no subsector, to its address; there are less than 2048
  asl
  asl
  asl
  asl
  asl
  adc nodes
.endm

// int16_t R_PointInSubsector(fixed_t x, fixed_t y): down to the subsector of x and y, from the node
// that has the whole block, which mkrom.py knows; every side as R_PointOnSide
#define xl  <0x00
#define xh  <0x02
#define yl  <0x04
#define yh  <0x06
#define ndx <0x08
#define ndy <0x0a
#define rx  <0x0c
#define ry  <0x0e
#define tl  <0x44
#define th  <0x46
#define ul  <0x48
#define uh  <0x4a

// v1:v0 (signed 32) = \h * \m + floor(\l * \m / 65536), \l unsigned
.macro MULHI h, l, m, v0, v1
  lda \m
  sta >MA
  lda \l
  sta >MB
  tax                   // N of the low word
  bpl 91f
  lda >P1
  clc
  adc \m
  bra 92f
91:
  nop
  lda >P1
92:
  sta \v0
  ldx #mos16(0)
  cmp #mos16(0)
  bpl 93f
  dex
93:
  stx \v1
  lda \h
  sta >MB
  clc
  lda \v0
  adc >P0
  sta \v0
  lda \v1
  adc >P1
  sta \v1
.endm

#define margin <0x3e
// The side rx, ry is on of the line ndx, ndy, by whole units: to \one or \zero if the fractions
// cannot matter, which are worth less than |ndx| + |ndy| + 1. Otherwise it goes on below.
.macro CROSS one, zero
  lda ry
  sta >MA
  lda ndx
  sta >MB
  bpl 91f
  eor #mos16(65535)
  inc
91:
  sta margin
  lda >P0
  sta tl
  lda >P1
  sta th
  lda rx
  sta >MA
  lda ndy
  sta >MB
  bpl 91f
  eor #mos16(65535)
  inc
91:
  sec
  adc margin
  sta margin
  sec
  lda tl
  sbc >P0
  sta tl
  lda th
  sbc >P1
  bmi 92f
  bne 94f
  lda margin
  cmp tl
  bcs 93f
94:
  jmp \one
92:
  cmp #mos16(65535)
  bne 94f
  lda tl
  adc margin
  bcs 93f
94:
  jmp \zero
93:
.endm

.section .text.R_PointInSubsector,"0x20000006",@progbits
// R_PointInSubsector at tmx, tmy, for move.S: D is 768 already
.globl sa1_pointattm
sa1_pointattm:
  phd
  lda mos16(tmx)
  sta xl
  lda mos16(tmx+2)
  sta xh
  tax
  lda mos16(tmy)
  sta yl
  lda mos16(tmy+2)
  sta yh
  bra .Lpointat
.globl R_PointInSubsector
R_PointInSubsector:
  phd
  pei (0x42)            // y's upper word
  pea mos16(768)
  pld
  sta xl
  stx xh
  sty yl
  pla
  sta yh
.Lpointat:
  phb
  sec
  sbc <0xde
  bmi .Lall
  asl
  asl
  xba
  and #mos16(255)
  cmp mos16(sa1_cellsh)
  bcs .Lall
  sta >MA
  lda mos16(sa1_cellsw)
  sta >MB
  txa
  sec
  sbc <0xdc
  bmi .Lall
  asl
  asl
  xba
  and #mos16(255)
  cmp mos16(sa1_cellsw)
  bcs .Lall
  adc >P0
  asl
  tay
  lda mos16(sa1_cellsat)
  sta ndx
  lda mos16(sa1_cellsat+2)
  sta ndy
  lda [0x08], y         // ndx
  bra 1f
.Lall:
  lda mos16(numnodes)
  dec
1:
  NODEBANK
  cmp #mos16(0)
  bmi .Lleaf
.Ldown:
  NODEAT
  tax
  lda mos16(4), x
  beq .Lvertical
  sta ndx
  lda mos16(6), x
  beq .Lhorizontal
  sta ndy
  lda xh
  sec
  sbc mos16(0), x
  sta rx
  lda yh
  sec
  sbc mos16(2), x
  sta ry
  eor rx
  eor ndx
  eor ndy
  bpl .Lslant
  lda ndy
  eor rx
  bmi .Lone
.Lzero:
  lda mos16(24), x
  bpl .Ldown
.Lleaf:
  and #mos16(32767)
  plb
  pld
  rtl
.Lone:
  lda mos16(26), x
  bpl .Ldown
  bra .Lleaf
.Lvertical:             // x <= node.x ? dy > 0 : dy < 0
  lda xh
  sec
  sbc mos16(0), x
  beq 3f
  bpl 2f
1:
  lda mos16(6), x
  bpl .Lone
  bra .Lzero
3:
  lda xl
  beq 1b
2:
  lda mos16(6), x
  bmi .Lone
  bra .Lzero
.Lhorizontal:           // y <= node.y ? dx < 0 : dx > 0
  lda yh
  sec
  sbc mos16(2), x
  beq 3f
  bpl 2f
1:
  lda ndx
  bmi .Lone
  bra .Lzero
3:
  lda yl
  beq 1b
2:
  lda ndx
  bpl .Lone
  bra .Lzero
.Lslant:
  CROSS .Lone, .Lzero
  stx node
  MULHI ry, yl, ndx, tl, th
  MULHI rx, xl, ndy, ul, uh
  ldx node
  lda tl                // side 1 if t >= u
  cmp ul
  lda th
  sbc uh
  bvc 1f
  eor #mos16(32768)
1:
  bmi 1f
  jmp .Lone
1:
  jmp .Lzero


// int16_t sa1_viewnext(int16_t node): R_RenderBSPNode's walk: down from the node, or for -2 on
// from the last subsector, to the next subsector to draw, or -1. The stack is at viewstack.
#define viewx  <0xa0
#define viewy  <0xa4
#define viewangle <0xa8
#define solid  <0xaa
#define viewstack <0xac
#define lastangle <0xae
#define which  <0x5c
#define m1     <0x60
#define m2     <0x62
#define dx     <0x64
#define dy     <0x66
#define octant <0x68
#define a1     <0x70
#define a2     <0x72
#define corner <0x74
#define n1     <0x20
#define n2     <0x22
#define child  <0x28
#define span   <0x78
#define CLIP   0x2008
.globl sa1_viewnext
sa1_viewnext:
  phd
  pha
  lda #mos16(768)
  tcd
  lda viewx
  sta xl
  lda viewx+2
  sta xh
  lda viewy
  sta yl
  lda viewy+2
  sta yh
  pla
  cmp #mos16(65534)
  bne 1f
  jmp .Lback
1:
  pha
  lda xh                // another one for wall.S?
  cmp mos16(sa1_spot+2)
  bne 1f
  lda yh
  cmp mos16(sa1_spot+4)
  bne 1f
  lda xl
  cmp mos16(sa1_spot+6)
  bne 1f
  lda yl
  cmp mos16(sa1_spot+8)
  beq 2f
1:
  lda xh
  sta mos16(sa1_spot+2)
  lda yh
  sta mos16(sa1_spot+4)
  lda xl
  sta mos16(sa1_spot+6)
  lda yl
  sta mos16(sa1_spot+8)
  inc mos16(sa1_spot)
  bne 2f
  ldx #mos16(0x7f8)     // all numbers have been used: 0 is none
1:
  stz mos16(sa1_walls+2), x
  txa
  sec
  sbc #mos16(8)
  tax
  bpl 1b
  inc mos16(sa1_spot)
2:
  lda xh                // a new place?
  cmp mos16(sa1_place+2)
  bne 1f
  lda yh
  cmp mos16(sa1_place+4)
  beq 2f
1:
  lda xh
  sta mos16(sa1_place+2)
  lda yh
  sta mos16(sa1_place+4)
  inc mos16(sa1_place)
  bne 2f
  ldx #mos16(0x7f8)     // all numbers have been used: 0 is none
1:
  stz mos16(sa1_angles+4), x
  txa
  sec
  sbc #mos16(8)
  tax
  bpl 1b
  inc mos16(sa1_place)
2:
  pla
.Lviewdown:
  cmp #mos16(0)
  bmi .Lviewleaf
  NODEBANK
.Lviewnode:
  NODEAT
  tay
  lda mos16(4), y
  beq .Lvertical2
  sta ndx
  lda mos16(6), y
  beq .Lhorizontal2
  sta ndy
  lda xh
  sec
  sbc mos16(0), y
  sta rx
  lda yh
  sec
  sbc mos16(2), y
  sta ry
  eor rx
  eor ndx
  eor ndy
  bpl .Lslant2
  lda ndy
  eor rx
  bmi .Lside1
.Lside0:                // the node's address and the side go to the stack
  tya
  ldx viewstack
  sta >0x400000, x
  inx
  inx
  stx viewstack
  lda mos16(24), y
  bpl .Lviewnode
  bra .Lviewleaf2
.Lside1:
  tya
  inc
  ldx viewstack
  sta >0x400000, x
  inx
  inx
  stx viewstack
  lda mos16(26), y
  bpl .Lviewnode
.Lviewleaf2:
  OWNBANK
  cmp #mos16(0)
.Lviewleaf:
  cmp #mos16(65535)
  bne 2f
  lda #mos16(0)
2:
  and #mos16(32767)
  pld
  rtl
.Lvertical2:
  lda xh
  sec
  sbc mos16(0), y
  beq 3f
  bpl 2f
1:
  lda mos16(6), y
  bpl .Lside1
  bra .Lside0
3:
  lda xl
  beq 1b
2:
  lda mos16(6), y
  bmi .Lside1
  bra .Lside0
.Lhorizontal2:
  lda yh
  sec
  sbc mos16(2), y
  beq 3f
  bpl 2f
1:
  lda ndx
  bmi .Lside1
  bra .Lside0
3:
  lda yl
  beq 1b
2:
  lda ndx
  bpl .Lside1
  bra .Lside0
.Lslant2:
  CROSS .Lside1, .Lside0
  MULHI ry, yl, ndx, tl, th
  MULHI rx, xl, ndy, ul, uh
  lda tl
  cmp ul
  lda th
  sbc uh
  bvc 1f
  eor #mos16(32768)
1:
  bmi 1f
  jmp .Lside1
1:
  jmp .Lside0

.Lback:
  ldx viewstack
  cpx #mos_ptr32_lo16(sa1_viewstack)
  bne 1f
  lda #mos16(65535)
  pld
  rtl
1:
  dex
  dex
  stx viewstack
  lda mos16(0), x
  tax
  NODEBANK
  lsr
  bcs 1f
  lda mos16(26), x      // side 0 is done
  sta child
  txa
  adc #mos16(16)
  bra 2f
1:
  lda mos16(23), x
  sta child
  txa
  clc
  adc #mos16(7)
2:
  tax
// R_CheckBBox of the box at X in the nodes' bank: top, bottom, left, right. Where the view is
// tells which two of its corners count.
.macro CORNERS px1, py1, px2, py2
  lda mos16(2*\px1), x
  sta m1
  lda mos16(2*\py1), x
  sta m2
  lda mos16(2*\px2), x
  sta n1
  lda mos16(2*\py2), x
  sta n2
.endm
.macro ABOVE to         // to there if the view is not below the top, or else on with N set if at the bottom or below it
  lda yh
  sec
  sbc mos16(0), x
  bpl \to
  lda yh
  sec
  sbc mos16(2), x
  bne 91f
  lda yl
  beq 92f
  lda #mos16(0)
  bra 91f
92:
  lda #mos16(32768)
91:
.endm
  lda xh
  sec
  sbc mos16(4), x
  bmi .Lboxleft
  bne 1f
  lda xl
  beq .Lboxleft
1:
  lda xh
  sec
  sbc mos16(6), x
  bmi .Lboxmid
  jmp .Lboxright

.Lboxleft:
  ABOVE 1f
  bmi 2f
  CORNERS 2, 0, 2, 1
  jmp .Lcorners2
1:
  CORNERS 3, 0, 2, 1
  jmp .Lcorners2
2:
  CORNERS 2, 0, 3, 1
  jmp .Lcorners2
.Lboxmid:
  ABOVE 1f
  bmi 2f
  OWNBANK               // inside
  jmp .Lseen
1:
  CORNERS 3, 0, 2, 0
  jmp .Lcorners2
2:
  CORNERS 2, 1, 3, 1
  jmp .Lcorners2
.Lboxright:
  ABOVE 1f
  bmi 2f
  CORNERS 3, 1, 3, 0
  jmp .Lcorners2
1:
  CORNERS 3, 1, 2, 0
  jmp .Lcorners2
2:
  CORNERS 2, 1, 3, 0
.Lcorners2:
  OWNBANK
  jsr .Langle
  sec
  sbc viewangle
  sta a1
  lda n1
  sta m1
  lda n2
  sta m2
  jsr .Langle
  sec
  sbc viewangle
  sta a2
  lda a1
  LESS a2
  bpl 2f
  lda a1                // one of them is behind
  cmp #mos16(32768)
  bcc 1f
  cmp #mos16(49152)
  bcs 1f
  lda #mos16(32767)
  sta a1
  bra 2f
1:
  lda #mos16(32768)
  sta a2
2:
  lda a2
  LESS #mos16(CLIP)
  bpl .Lunseen
  lda #mos16(65536-CLIP)
  LESS a1
  bpl .Lunseen
  lda a1
  LESS #mos16(CLIP)
  bmi 1f
  lda #mos16(CLIP)
  sta a1
1:
  lda #mos16(65536-CLIP)
  LESS a2
  bmi 1f
  lda #mos16(65536-CLIP)
  sta a2
1:
  lda a2
  jsr .Lcolumnof
  sta a2
  lda a1
  jsr .Lcolumnof
  cmp a2
  beq .Lunseen
  bcs .Lseen
  tay
  sep #32
1:                      // a solid column holds how many there are from it on, or fewer
  lda (solid), y        // and the high byte of A is 0
  beq 2f
  sty a1
  clc
  adc a1
  tay
  cpy a2
  bcc 1b
  rep #32
.Lunseen:
  jmp .Lback
2:
  rep #32
.Lseen:
  lda child
  jmp .Lviewdown

// viewangletox((A + ANG90) >> 3)
.Lcolumnof:
  clc
  adc #mos16(16384)
  lsr
  lsr
  lsr
  cmp #mos16(VIEWANGLETOXMAX)
  bcc 1f
  cmp #mos16(3073)
  bcs 2f
  sec
  sbc #mos16(VIEWANGLETOXMAX)
  tax
  lda >viewangletoxTable, x
  and #mos16(255)
  rts
1:
  lda #mos16(54)
  rts
2:
  lda #mos16(0)
  rts

// R_PointToAngle16(m1, m2). Corners and vertices come up again, in one view and, as long as the
// view turns or stands, in the next ones: sa1_angles has 256 times m1, m2, the place's number
// and the angle.
.Langle:
  lda m1
  asl
  asl
  adc m1
  adc m2
  and #mos16(0x7f8)
  tax
  lda mos16(sa1_angles), x
  cmp m1
  bne 1f
  lda mos16(sa1_angles+2), x
  cmp m2
  bne 1f
  lda mos16(sa1_angles+4), x
  cmp mos16(sa1_place)
  bne 1f
  lda mos16(sa1_angles+6), x
  rts
1:
  lda m1
  sta mos16(sa1_angles), x
  lda m2
  sta mos16(sa1_angles+2), x
  lda mos16(sa1_place)
  sta mos16(sa1_angles+4), x
  phx
  jsr .Langle2
  plx
  sta mos16(sa1_angles+6), x
  rts
.Langle2:
  stz octant
  lda m1
  sec
  sbc viewx+2
  bpl 1f
  eor #mos16(65535)
  inc
  ldx #mos16(16)
  stx octant
1:
  sta dx
  lda m2
  sec
  sbc viewy+2
  bpl 1f
  eor #mos16(65535)
  inc
  tax
  lda octant
  ora #mos16(8)
  sta octant
  txa
1:
  sta dy
  cmp dx
  bcs 1f
  ldx dx                // dx is larger
  jsl sa1_slope
  bra 3f
1:
  bne 1f
  cmp #mos16(0)
  beq 4f                // both 0
  lda #mos16(2048)
  bra 2f
1:
  tax
  lda dx
  jsl sa1_slope
2:
  tax
  lda octant
  ora #mos16(4)
  sta octant
  txa
3:
  asl
  asl
  tax
  lda >tantoangleTable+2, x
  ldx octant
  eor >octants+2, x
  clc                   // base + t or base - 1 - t
  adc >octants, x
4:
  rts

// The angle from the view's place to $60, $62, for play.S; the direct page is at $0300
.globl sa1_angle
sa1_angle:
  jsr .Langle2
  rtl

// int16_t sa1_cull(int16_t next): R_AddLine up to the columns, for the $5E segs after the one at
// $4C: goes on to one that has any, and returns the first in the low byte and the last + 1 in the
// high one, or -1; $5E then counts it and those after it. next: the seg before was in the same
// subsector.
#define togo <0x5e
#define seg <0x4c
.globl sa1_cull
sa1_cull:
  phd
  pha
  lda #mos16(768)
  tcd
  ldy #mos16(18)
  lda [seg], y
  sta m1
  ldy #mos16(20)
  lda [seg], y
  sta m2
  pla
  beq 1f
  ldy #mos16(4)
  lda [seg], y
  cmp m1
  bne 1f
  ldy #mos16(6)
  lda [seg], y
  cmp m2
  bne 1f
  lda lastangle
  bra 2f
1:
  jsr .Langle
2:
.Lcullfrom:
  sta a1
  ldy #mos16(22)
  lda [seg], y
  sta m1
  ldy #mos16(24)
  lda [seg], y
  sta m2
  jsr .Langle
  sta lastangle
  sta a2
  lda a1
  sec
  sbc a2
  bmi .Lculled
  sta span
  lda a1
  sec
  sbc viewangle
  tax
  clc
  adc #mos16(CLIP)
  cmp #mos16(2*CLIP+1)
  bcc 1f
  sbc #mos16(2*CLIP)
  cmp span
  bcs .Lculled
  ldx #mos16(CLIP)
1:
  txa
  jsr .Lcolumnof
  sta corner
  lda a2
  sec
  sbc viewangle
  sta a2
  lda #mos16(CLIP)
  sec
  sbc a2
  cmp #mos16(2*CLIP+1)
  bcc 1f
  sbc #mos16(2*CLIP)
  cmp span
  bcs .Lculled
  lda #mos16(65536-CLIP)
  sta a2
1:
  lda a2
  jsr .Lcolumnof
  cmp corner
  beq .Lculled
  bcc .Lculled
  xba
  ora corner
  pld
  rtl
.Lculled:
  dec togo
  beq 1f
  clc
  lda seg
  adc #mos16(18)
  sta seg
  bcc 2f
  inc seg+2
2:
  ldy #mos16(20)        // m1, m2 is still where the one before ended: does this one start there?
  lda [seg], y
  tax
  ldy #mos16(18)
  lda [seg], y
  cmp m1
  bne 2f
  cpx m2
  bne 2f
  lda lastangle
  bra 3f
2:
  sta m1
  stx m2
  jsr .Langle
3:
  jmp .Lcullfrom
1:
  lda #mos16(65535)
  pld
  rtl

.section .rodata.sa1_corners,"a",@progbits
// checkcoord: x and y of the first corner and of the second, as places in the box
.macro CORNER x1, y1, x2, y2
  .byte 2 * \x1, 2 * \y1, 2 * \x2, 2 * \y2
.endm
octants:                // x < 0: 16, y < 0: 8, |x| <= |y|: 4; the angle to add, what to flip
  .short 0, 0
  .short 16384, 65535
  .short 1, 65535
  .short 49152, 0
  .short 32768, 65535
  .short 16384, 0
  .short 32768, 0
  .short 49152, 65535

#undef xl
#undef xh
#undef yl
#undef yh
#undef ndx
#undef ndy
#undef rx
#undef ry
#undef m1
#undef m2
#undef solid
#undef seg

// int16_t sa1_sight(int16_t node): P_CrossBSPNode. Returns 0 if the one-sided line blocks, 3 if a
// closed one does, 1 if nothing does, and 2 for C to look at the slopes past line; sa1_sight(-2)
// then goes on.
#define sx    <0x00     // the trace's start in whole units, rounded down; fractions
#define sy    <0x02
#define sxf   <0x04
#define syf   <0x06
#define ex    <0x08     // its end, 8 on
#define ey    <0x0a
#define nx    <0x10
#define ny    <0x12
#define ndx   <0x14
#define ndy   <0x16
#define subs  <0xb3
#define segs  <0xb6
#define lines <0xb9
#define sectors <0xbc
#define bits  <0xbf
#define cx    <0x30     // its start, rounded up
#define cy    <0x32
#define sdx   <0x34
#define sdy   <0x36
#define line  <0x38
#define fb    <0x3a
#define count <0x3c
#define depth <0x3e
#define seg   <0x4c
#define lp    <0x50
#define ff    <0x54
#define fc    <0x56
#define bf    <0x58
#define bc    <0x5a
#define side  <0x5c
#define closed <0x5e
#define m1    <0x60
#define m2    <0x62
#define m3    <0x64
#define m4    <0x66
#define stack <0x80
#define opened <0xa0    // the view's place, which it sets anew
#define seen  <0xac

// The data bank is that of the nodes or, for the segs, that of the lines.
.macro LINEBANK
  pei (0xba)
  plb
  plb
.endm
FN sa1_sight
  cmp #mos16(65534)
  bne 1f
  LINEBANK
  jmp .Lnextseg
1:
  stz depth
  stz seen
.Lnode:
  cmp #mos16(0)
  bpl 1f
  jmp .Lsub
1:
  NODEBANK
.Lnode2:
  NODEAT
  tay
  lda mos16(4), y
  beq .Lupright
  sta ndx
  lda mos16(6), y
  beq .Llevel
  jmp .Lslanted

// Most divide straight along an axis. As .Ltrace has it, which decides what is just on one.
.Lupright:
  lda ex
  sec
  sbc mos16(0), y
  beq .Lslantedx
  sta m1
  lda sx
  sec
  sbc mos16(0), y
  beq .Lslantedx
  tax
  eor m1
  bmi 2f
  txa                   // both ends to one side
  eor mos16(6), y
  bmi .Lgo1
.Lgo0:
  lda mos16(24), y
  bpl .Lnode2
  bra .Lsub2
.Lgo1:
  lda mos16(26), y
  bpl .Lnode2
.Lsub2:
  jmp .Lsub
2:
  txa
  eor mos16(6), y
  bmi .Lboth1
.Lboth0:                // 0 first, 1 later
  lda mos16(26), y
  ldx depth
  sta stack, x
  inx
  inx
  stx depth
  bra .Lgo0
.Lboth1:
  lda mos16(24), y
  ldx depth
  sta stack, x
  inx
  inx
  stx depth
  bra .Lgo1
.Llevel:
  lda mos16(2), y
  cmp ex
  beq .Lslantedx
  cmp sx
  beq .Lslantedx
  lda ey
  sec
  sbc mos16(2), y
  beq .Lslantedx
  sta m1
  lda sy
  sec
  sbc mos16(2), y
  beq .Lslantedx
  tax
  eor m1
  bmi 2f
  txa
  eor ndx
  bmi .Lgo0
  bra .Lgo1
2:
  txa
  eor ndx
  bmi .Lboth0
  bra .Lboth1

.Lslantedx:
  lda mos16(4), y
  sta ndx
  lda mos16(6), y
.Lslanted:
  sta ndy
  lda mos16(0), y
  sta nx
  lda mos16(2), y
  sta ny
  sty node
  ldx #mos16(0)
  jsr .Ltrace
  and #mos16(1)
  sta side
  ldx #mos16(8)
  jsr .Ltrace
  ldy node
  cmp side
  bne 1f
  lsr
  bcs 2f
  jmp .Lgo0
2:
  jmp .Lgo1
1:
  lda side
  bne 2f
  jmp .Lboth0
2:
  jmp .Lboth1

#define SIGHTS 0xfe0000  // tools/mkrom.py: sights
.Lsub:
  cmp #mos16(65535)
  bne 1f
  lda #mos16(0)
1:
  asl                   // drops the subsector bit
  clc
  adc >sa1_sightat
  tax
  lda >SIGHTS, x
  tax
  LINEBANK
  bra .Ltest
.Lnextseg:
  ldx seg
.Ltest:                 // X: the rest of the subsector's list
  lda >SIGHTS, x
  bne .Lseg
  ldx depth
  beq .Lclear
  dex
  dex
  stx depth
  lda stack, x
  jmp .Lnode
.Lclear:
  OWNBANK
  lda #mos16(1)
  pld
  rtl

.Lseg:
  inx
  inx
  inx
  inx
  tay
  dey                   // Y: the line, in its bank
  lda mos16(10), y      // most lie along an axis. Is the whole trace clearly on one side of it?
  bne 1f
  lda sx
  sec
  sbc mos16(0), y
  beq 3f
  sta m1
  lda ex
  sec
  sbc mos16(0), y
  beq 3f
  eor m1
  bpl 5f
  jmp .Lupline
5:
  jmp .Ltest
1:
  lda mos16(12), y
  bne 3f
  lda mos16(2), y       // as Doom has it: sx, too
  cmp sx
  beq 3f
  cmp ex
  beq 3f
  lda sy
  sec
  sbc mos16(2), y
  beq 3f
  sta m1
  lda ey
  sec
  sbc mos16(2), y
  beq 3f
  eor m1
  bpl 5f
  jmp .Llevelline
5:
  jmp .Ltest
3:
  stx seg
  sty lp
                        // both ends of the line on one side of the trace?
  jsr .Lpoint
  sta side
  iny
  iny
  jsr .Lpoint
  cmp side
  bne 1f
  jmp .Lnextseg
1:
  ldy lp                // both ends of the trace on one side of the line?
  lda mos16(0), y
  sta nx
  lda mos16(2), y
  sta ny
  lda mos16(10), y
  sta ndx
  lda mos16(12), y
  sta ndy
  ldx #mos16(0)
  jsr .Ltrace
  sta side
  ldx #mos16(8)
  jsr .Ltrace
  cmp side
  bne 1f
  jmp .Lnextseg
1:
.Liscrossed:            // How open is it?
  stz closed
  ldy lp
  ldx seg
  lda mos16(28), y
  and #mos16(4)
  beq .Lcrossed           // one-sided
  lda >SIGHTS-2, x
  sta fb
  and #mos16(255)
  asl
  asl
  asl
  tay
  lda [sectors], y
  sta ff
  iny
  iny
  lda [sectors], y
  sta fc
  lda fb+1
  and #mos16(255)
  asl
  asl
  asl
  tay
  lda [sectors], y
  sta bf
  iny
  iny
  lda [sectors], y
  sta bc
  cmp fc
  bne 1f
  lda bf
  cmp ff
  bne 1f
  jmp .Lnextseg
1:
  lda #mos16(2)
  sta closed
  lda ff                // ff = the higher floor, fc = the lower ceiling
  LESS bf
  bpl 1f
  lda bf
  sta ff
1:
  lda bc
  LESS fc
  bpl 1f
  lda bc
  sta fc
1:
  lda ff
  LESS fc
  bmi .Lcrossed
  inc closed

.Lcrossed:
  lda closed
  cmp #mos16(2)
  bne 4f
  ldx seen              // an opening: not twice, for the sake of its divisions
2:
  dex
  dex
  bmi 3f
  lda opened, x
  cmp lp
  bne 2b
  jmp .Lnextseg
3:
  ldx seen
  cpx #mos16(12)
  bcs 3f
  lda lp
  sta opened, x
  inx
  inx
  stx seen
3:
  lda #mos16(2)
4:
  tax
  lda lp                // which it is, for C
  sec
  sbc lines
  lsr
  lsr
  lsr
  lsr
  lsr
  sta line
  OWNBANK
  txa
  pld
  rtl

// The line at Y goes along an axis, and the trace's ends are on different sides of it for sure, off it by a unit or more:
// only the line's ends are left to look at. They have one coordinate in common, and so one of the two products which
// .Lpoint compares.
.macro ENDS same, samestart, samestep, other, otherstart, otherstep
  stx seg
  sty lp
  lda mos16(\same), y
  sec
  sbc \samestart
  sta >MA
  lda \samestep
  sta >MB
  lda mos16(\other), y
  sec
  sbc \otherstart
  tax
  lda >P0
  sta tl
  lda >P1
  sta th
  lda \otherstep
  sta >MA
  txa
  sta >MB
  lda mos16(\other+4), y
  sec
  sbc \otherstart
  tax
  lda >P0
  sec
  sbc tl
  sta m1
  lda >P1
  sbc th
  sta m2                // on which side the first is
  ora m1
  beq 1f                // on the trace
  txa
  sta >MB
  sec
  nop
  nop
  lda >P0
  sbc tl
  sta m1
  lda >P1
  sbc th
  tax
  ora m1
  beq 1f
  txa
  eor m2
  bmi 1f
  jmp .Lnextseg
1:
  jmp .Liscrossed
.endm
.Lupline:
  ENDS 0, cx, sdy, 2, cy, sdx
.Llevelline:
  ENDS 2, cy, sdx, 0, cx, sdy

// The vertex at Y and the trace; leaves Y at its y
.Lpoint:
  lda mos16(0), y
  sec
  sbc cx
  sta m3
  iny
  iny
  lda mos16(0), y
  sec
  sbc cy
  beq 1f
  ldx m3
  beq 1f
  tax                   // if the two products have different signs, these will do. Neither factor here is 0, nor
  eor m3                // are both of the trace's: then not both products are
  eor sdx
  eor sdy
  bpl 2f
  txa
  eor sdx
  bmi .Lless
  lda #mos16(1)
  rts
2:
  txa
1:
  sta >MA
  lda sdx
  sta >MB
  ldx m3
  nop
  lda >P0
  sta tl
  lda >P1
  sta th
  txa
  sta >MA
  lda sdy
  sta >MB
.Lcompare:              // t and the product: 0 if less, 2 if equal, otherwise 1
  lda th
  sec
  sbc >P1
  bne 1f
  lda tl
  cmp >P0
  beq .Lon
  bcc .Lless
  lda #mos16(1)
  rts
1:
  bvc 1f
  eor #mos16(32768)
1:
  bmi .Lless
  lda #mos16(1)
  rts
.Lless:
  lda #mos16(0)
  rts
.Lon:
  lda #mos16(2)
  rts

// The trace's start (X = 0) or end (X = 8) and the line nx, ny, ndx, ndy
.Ltrace:
  lda ndx
  beq .Lup
  lda ndy
  beq .Lflat
  lda sy, x
  sec
  sbc ny
  sta >MA
  lda ndx
  sta >MB
  lda sx, x
  sec
  sbc nx
  tay
  lda >P0
  sta tl
  lda >P1
  sta th
  tya
  sta >MA
  lda ndy
  sta >MB
  bra .Lcompare
.Lup:
  lda sx, x
  cmp nx
  bne 1f
  lda sxf, x
  beq .Lon
  bra 2f
1:
  sec
  sbc nx
  bpl 2f
  lda ndy               // left: dy > 0
  beq .Lless
  bmi .Lless
  lda #mos16(1)
  rts
2:
  lda ndy               // right: dy < 0
  bpl .Lless
  lda #mos16(1)
  rts
.Lflat:
  lda sx, x             // as Doom has it
  cmp ny
  bne 1f
  lda sxf, x
  beq .Lon
1:
  lda sy, x
  cmp ny
  bne 1f
  lda syf, x
  beq 3f
  bra 2f
1:
  sec
  sbc ny
  bmi 3f
2:
  lda ndx               // above: dx > 0
  bmi .Lless
  lda #mos16(1)
  rts
3:
  lda ndx               // below: dx < 0
  bpl 4f
  lda #mos16(1)
  rts
4:
  lda #mos16(0)
  rts

// int16_t sa1_blocked(int16_t line): P_LineBlocks. 1 if the trace clearly crosses it
FN sa1_blocked
  asl
  asl
  asl
  asl
  asl
  clc
  adc lines
  sta lp
  lda lines+2
  adc #mos16(0)
  sta lp+2
  lda [lp]
  sta nx
  ldy #mos16(2)
  lda [lp], y
  sta ny
  ldy #mos16(10)
  lda [lp], y
  sta m4
  ldy #mos16(12)
  lda [lp], y
  sta m2
  sec                   // the trace's ends beside the line
  lda sx
  sbc nx
  sta m1
  sec
  lda sy
  sbc ny
  sta m3
  jsr .Lclearside
  beq .Lno
  sta side
  sec
  lda ex
  sbc nx
  sta m1
  sec
  lda ey
  sbc ny
  sta m3
  jsr .Lclearside
  eor side
  cmp #mos16(65534)     // 1 and -1
  bne .Lno
  sec                   // the line's ends beside the trace
  lda ex
  sbc sx
  sta m4
  sec
  lda ey
  sbc sy
  sta m2
  sec
  lda nx
  sbc sx
  sta m1
  sec
  lda ny
  sbc sy
  sta m3
  jsr .Lclearside
  beq .Lno
  sta side
  ldy #mos16(4)
  lda [lp], y
  sec
  sbc sx
  sta m1
  ldy #mos16(6)
  lda [lp], y
  sec
  sbc sy
  sta m3
  jsr .Lclearside
  eor side
  cmp #mos16(65534)
  bne .Lno
  lda #mos16(1)
  pld
  rtl
.Lno:
  lda #mos16(0)
  pld
  rtl

// P_ClearSide: m1, m3 the point's distance, m4, m2 the line's dx, dy
.Lclearside:
  lda m1
  sta >MA
  lda m2
  sta >MB
  bpl 1f
  eor #mos16(65535)
  inc
1:
  sta ul
  nop
  lda >P0
  sta tl
  lda >P1
  sta th
  lda m3
  sta >MA
  lda m4
  sta >MB
  bpl 1f
  eor #mos16(65535)
  inc
1:
  clc
  adc ul
  asl
  sta ul
  lda #mos16(0)
  rol
  sta uh                // the margin
  sec
  lda tl
  sbc >P0
  sta tl
  lda th
  sbc >P1
  sta th
  bmi 1f
  lda ul
  cmp tl
  lda uh
  sbc th
  bcs 2f
  lda #mos16(1)
  rts
1:
  clc                   // t + margin < 0?
  lda tl
  adc ul
  lda th
  adc uh
  bpl 2f
  lda #mos16(65535)
  rts
2:
  lda #mos16(0)
  rts

// int16_t sa1_nearline(int16_t first): the next line of the block's list whose box is touched and
// which is not checked yet, now it is; or -1. Doom's lists start with line 0, so it is first.
#undef box
#undef dx
#undef dy
#undef m1x
#define list   <0x00
#define left   <0x04
#define right  <0x06
#define top    <0x08
#define bottom <0x0a
FN sa1_nearline
  LINEBANK
  ldy #mos16(0)
  cmp #mos16(0)
  beq .Llist
  tya
  sta line
  bra .Lbox
.Lalready:
  rep #32
  ldy m1
.Llist:
  lda [list], y
  cmp #mos16(65535)
  beq .Lnoline
  iny
  iny
  sta line
  asl
  asl
  asl
  asl
  asl
.Lbox:
  clc
  adc lines
  tax
  lda mos16(22), x
  sec
  sbc right
  bpl .Llist
  lda bottom
  sec
  sbc mos16(18), x
  bpl .Llist
  lda mos16(20), x
  sec
  sbc top
  bpl .Llist
  lda left
  sec
  sbc mos16(24), x
  bpl .Llist
  sty m1
  lda line
  and #mos16(7)
  tax
  lda line
  lsr
  lsr
  lsr
  tay
  sep #32
  lda [bits], y
  and >sa1_bits, x
  bne .Lalready
  lda [bits], y
  ora >sa1_bits, x
  sta [bits], y
  rep #32
  OWNBANK
  ldx mos16(checkedn)   // for P_NextValidCount
  cpx #mos16(CHECKED)
  bcs 1f
  tya
  adc bits
  sta mos16(checkedat), x
  inx
  inx
  stx mos16(checkedn)
1:
  lda list              // where the list goes on
  clc
  adc m1
  sta list
  bcc 1f
  inc list+2
1:
  lda line
  pld
  rtl
.Lnoline:
  OWNBANK
  lda #mos16(65535)
  pld
  rtl

// int16_t sa1_nearthing(int16_t k): from the k-th thing of the list on, up to end, the next which
// is in place and touches the box; or -1
#define things  <0xc2
#define inplace <0xc5
#define radii   <0xc8
#define end     <0x20
#define tlist   <0xcb
FN sa1_nearthing
  asl
  tay
  lda end
  asl
  sta m1
  bra 2f
1:
  iny
  iny
2:
  cpy m1
  bcs .Lnone
  lda [tlist], y
  asl
  asl
  asl
  adc mos16(sa1_boxes)  // left, right, bottom, top; left is far to the right if it is not in place
  tax
  lda mos16(0), x
  sec
  sbc right
  bpl 1b
  lda left
  sec
  sbc mos16(2), x
  bpl 1b
  lda mos16(4), x
  sec
  sbc top
  bpl 1b
  lda bottom
  sec
  sbc mos16(6), x
  bpl 1b
  lda [tlist], y
  sta line
  tya
  lsr
  pld
  rtl
.Lnone:
  lda #mos16(65535)
  pld
  rtl

// What a trace crosses, for P_PathTraverse, which has put the trace here: dx and dy in whole units,
// its start rounded up, |dx| + |dy| + 4, and which corners of a thing count. Only what is surely not
// crossed is left out: with whole units each side's product is off by less than the sum of the
// numbers in it. The rest is for C.
#define tdx    <0x10
#define tdy    <0x12
#define tcx    <0x14
#define tcy    <0x16
#define tsum   <0x18
#define tdiag  <0x1a
#define plow   <0x68
#define phigh  <0x6a
#define pside  <0x6c
#define px     <0x6e
// The side of A, Y: 0 or 1; carry set if it is too near to say
.macro TRACESIDE
  sec
  sbc tcx
  sta px
  bpl 1f
  eor #mos16(65535)
  inc
1:
  clc
  adc tsum
  sta m3
  tya
  sec
  sbc tcy
  sta >MA
  bpl 1f
  eor #mos16(65535)
  inc
1:
  clc
  adc m3
  sta m3
  lda tdx
  sta >MB
  ldx px
  nop
  lda >P0
  sta plow
  lda >P1
  sta phigh
  txa
  sta >MA
  lda tdy
  sta >MB
  sec
  lda plow
  nop
  sbc >P0
  sta plow
  lda phigh
  sbc >P1
  bmi 2f
  bne 1f
  lda m3
  cmp plow
  bcs 4f
1:
  lda #mos16(1)
  clc
  bra 4f
2:
  cmp #mos16(65535)
  bne 3f
  lda plow
  adc m3                // carry set: one more
  bcs 4f
3:
  lda #mos16(0)
  clc
4:
.endm
.section .text.sa1_traceside,"0x20000006",@progbits
.Ltraceside:
  TRACESIDE
  rts

// int16_t sa1_crossline(int16_t first): as sa1_nearline, but lines the trace may cross
.globl sa1_crossline
sa1_crossline:
  phd
  pea mos16(768)
  pld
  cmp #mos16(0)
  beq .Lclist
  stz line
  bra .Lcline
.Lclist:
  lda [list]
  cmp #mos16(65535)
  bne 1f
  pld
  rtl
1:
  sta line
  clc
  lda list
  adc #mos16(2)
  sta list
  bcc .Lcline
  inc list+2
.Lcline:
  lda line
  and #mos16(7)
  tax
  lda line
  lsr
  lsr
  lsr
  tay
  sep #32
  lda [bits], y
  and >sa1_bits, x
  beq 1f
  rep #32
  bra .Lclist
1:
  lda [bits], y
  ora >sa1_bits, x
  sta [bits], y
  rep #32
  ldx mos16(checkedn)
  cpx #mos16(CHECKED)
  bcs 1f
  tya
  adc bits
  sta mos16(checkedat), x
  inx
  inx
  stx mos16(checkedn)
1:
  lda line
  asl
  asl
  asl
  asl
  asl
  clc
  adc lines
  sta lp
  lda lines+2
  adc #mos16(0)
  sta lp+2
  ldy #mos16(2)
  lda [lp], y
  tay
  lda [lp]
  jsr .Ltraceside
  bcs 2f
  sta pside
  ldy #mos16(6)
  lda [lp], y
  tax
  ldy #mos16(4)
  lda [lp], y
  txy
  jsr .Ltraceside
  bcs 2f
  cmp pside
  bne 1f
  brl .Lclist
1:
  lda line
  ldx #mos16(1)         // for sa1_crosslines: it does cross it
  pld
  rtl
2:
  lda line
  ldx #mos16(0)
  pld
  rtl

// int16_t sa1_crossblock(int16_t x, int16_t y, int16_t flags): P_CrossBlock for a trace that is not along an axis. 0 if there
// is no room for an intercept, 2 if there are things to look at, otherwise 1
.Lcbouter:
  lda #mos16(1)
  rtl
.globl sa1_crossblock
sa1_crossblock:
  cmp mos16(_g_bmapwidth)
  bcs .Lcbouter
  cpx mos16(_g_bmapheight)
  bcs .Lcbouter
  phy
  pha
  txa
  sta >0x002251
  lda mos16(_g_bmapwidth)
  sta >0x002253
  clc
  pla
  nop
  adc >0x002306
  pha                   // 1, s: the block, 3: the flags
  lda 3, s
  and #mos16(1)
  beq 1f
  lda mos16(_g_blockmap)
  sta <0x42
  lda mos16(_g_blockmap+2)
  sta <0x44
  lda 1, s
  asl
  tay
  lda [0x42], y         // the list's place; it starts with a 0
  inc
  stz <0x46
  asl
  rol <0x46
  clc
  adc mos16(_g_blockmaplump)
  sta >0x000300
  lda <0x46
  adc mos16(_g_blockmaplump+2)
  sta >0x000302
  jsl sa1_crosslines
  cmp #mos16(0)
  beq 3f
1:
  lda 3, s
  and #mos16(2)
  beq 2f
  lda mos16(_g_blocklinks)
  sta <0x42
  lda mos16(_g_blocklinks+2)
  sta <0x44
  lda 1, s
  and #mos16(255)       // SA1_BUCKETS
  asl
  tay
  lda [0x42], y
  bne 4f
  lda mos16(tlblockfirst)
  sta <0x42
  lda mos16(tlblockfirst+2)
  sta <0x44
  lda 1, s
  asl
  tay
  lda [0x42], y
  iny
  iny
  cmp [0x42], y
  bne 4f
2:
  lda #mos16(1)
3:
  plx
  plx
  rtl
4:
  lda #mos16(2)
  bra 3b

// int16_t sa1_crosslines(void): the lines of a block, from the list at $0300 on, that a long trace crosses which is not along
// an axis: PIT_AddLineIntercepts for each. 0 if there is no room for one
.globl sa1_crosslines
sa1_crosslines:
  lda #mos16(1)
1:
  jsl sa1_crossline
  cmp #mos16(65535)
  bne 2f
  lda #mos16(1)
  rtl
2:
  phx
  pea mos16(768)
  pld
  lda [lp]
  sta mos16(sa1_divl+2)
  ldy #mos16(2)
  lda [lp], y
  sta mos16(sa1_divl+6)
  ldy #mos16(10)
  lda [lp], y
  sta mos16(sa1_divl+10)
  iny
  iny
  lda [lp], y
  sta mos16(sa1_divl+14)
  plx
  bne 3f
  ldy #mos16(4)         // whether it does is still open
  lda [lp], y
  pha
  iny
  iny
  lda [lp], y
  pea mos16(0)
  pld
  sta <__rc2
  lda 1, s
  tax
  lda #mos16(0)
  tay
  jsl sa1_traceside
  sta 1, s
  lda mos16(sa1_divl+6)
  sta <__rc2
  ldx mos16(sa1_divl+2)
  lda #mos16(0)
  tay
  jsl sa1_traceside
  cmp 1, s
  beq 5f
  pla
3:
  pea mos16(0)
  pld
  ldx #mos_ptr32_lo16(sa1_divl)
  lda #mos_ptr32_lo16(_g_trace)
  jsl sa1_crossing
  cpx #mos16(0x8000)
  bcs 4f                // behind the start
  phx                   // 1, s: how far along the trace
  pha
  lda mos16(sa1_interceptp)
  tax
  sec
  sbc mos16(sa1_intercepts)
  cmp #mos16(1280)
  bcs 6f
  pla
  sta mos16(0), x
  pla
  sta mos16(2), x
  lda #mos16(1)
  sta mos16(4), x
  lda >0x000350         // lp
  sta mos16(6), x
  lda >0x000352
  sta mos16(8), x
  txa
  clc
  adc #mos16(10)
  sta mos16(sa1_interceptp)
4:
  lda #mos16(0)
  brl 1b
5:
  pla
  bra 4b
6:
  pla
  pla
  lda #mos16(0)
  rtl

// int16_t sa1_crossthing(int16_t k): as sa1_nearthing, but things the trace may cross
.globl sa1_crossthing
sa1_crossthing:
  phd
  pea mos16(768)
  pld
  bra 2f
1:
  lda count
  inc
2:
  sta count
  cmp end
  bcc 3f
  lda #mos16(65535)
  pld
  rtl
3:
  asl
  tay
  lda [tlist], y
  sta line
  and #mos16(7)
  tax
  lda line
  lsr
  lsr
  lsr
  tay
  lda [inplace], y
  and >sa1_bits, x
  and #mos16(255)
  beq 1b
  lda line              // * 14
  asl
  sta m1
  asl
  asl
  asl
  sec
  sbc m1
  sta m1
  clc
  adc #mos16(4)
  tay
  lda [things], y
  and #mos16(255)
  asl
  tay
  lda [radii], y
  sta m2
  ldy m1
  lda [things], y
  sta m4
  iny
  iny
  lda [things], y
  sta m1
  ldx tdiag             // the corner at x - r
  beq 3f
  clc
  adc m2
  bra 4f
3:
  sec
  sbc m2
4:
  tay
  lda m4
  sec
  sbc m2
  jsr .Ltraceside
  bcs 6f
  sta pside
  lda m1                // and the one at x + r
  ldx tdiag
  beq 3f
  sec
  sbc m2
  bra 4f
3:
  clc
  adc m2
4:
  tay
  lda m4
  clc
  adc m2
  jsr .Ltraceside
  bcs 6f
  cmp pside
  bne 6f
  brl 1b
6:
  lda count
  pld
  rtl

// zref_t sa1_inblock(zref_t mobj): from it on through bnext, the next whose place is in the block
// from bx, by (16 bits, less the map's origin); or 0
#define bx   <0x00
#define by   <0x02
#define ox   <0xdc
#define oy   <0xde
FN sa1_inblock
  bra 2f
1:
  lda mos16(16), x      // bnext; mobjs are in the data bank
2:
  tax
  beq 3f
  lda mos16(2), x
  sec
  sbc ox
  and #mos16(65408)
  cmp bx
  bne 1b
  lda mos16(6), x
  sec
  sbc oy
  and #mos16(65408)
  cmp by
  bne 1b
3:
  txa
  pld
  rtl

// uint16_t sa1_nextds(void): R_DrawSprite's way back through the drawsegs, from the one at $10 to
// the first at $14 (low word): clips the sprite by those before it, in columns $16 to $18. Stops at
// one that C has to look at, with $24 = 1 if it is behind the sprite and has a masked texture, or 2
// if it depends on the sprite's side of it; or returns 0. sa1_clipds() does so after clipping by
// the one at $10. $1C: the sprite's scale, $20: its bottom in quarter units, rounded down, $22: its
// top, rounded up.
#define ds     <0x10
#define first  <0x14
#define left2  <0x16
#define right2 <0x18
#define sscale <0x1c
#define sbottom <0x20
#define stop2  <0x22
#define kind2  <0x24
#define end2   <0x26
#define clips  <0x28
#define from2  <0x2a
#define silh   <0x2c
// uint16_t sa1_firstds(uint16_t vis): opens the sprite's columns in floorclip and ceilingclip, sets
// up what sa1_nextds needs and goes on there
FN sa1_firstds
  tax
  lda mos16(ds_p)
  sta ds
  lda #mos_ptr32_lo16(scratch)
  sta first
  lda mos16(20), x
  sta sscale
  lda mos16(22), x
  sta sscale+2
  lda mos16(12), x      // gz, rounded down to a quarter
  tay
  asl
  sta kind2
  lda mos16(14), x
  rol
  asl kind2
  rol
  sta sbottom
  tya                   // its top, rounded up
  clc
  adc #mos16(0x3fff)
  sta kind2
  lda mos16(14), x
  adc mos16(36), x
  asl kind2
  rol
  asl kind2
  rol
  sta stop2
  lda mos16(2), x
  sta right2
  lda mos16(0), x
  sta left2
  tax
  lda right2
  sec
  sbc left2
  inc
  beq 3f
  bmi 3f
  lsr
  tay
  bcc 1f
  sep #32
  lda #144
  sta mos16(floorclip), x
  lda #255
  sta mos16(ceilingclip), x
  rep #32
  inx
1:
  tya
  beq 3f
2:
  lda #mos16(0x9090)
  sta mos16(floorclip), x
  lda #mos16(0xffff)
  sta mos16(ceilingclip), x
  inx
  inx
  dey
  bne 2b
3:
  jmp >.Lnextds
FN sa1_nextds
.Lnextds:
  ldx ds
2:
  cpx first
  bne 1f
  stx ds
  lda #mos16(0)
  pld
  rtl
1:
  txa
  sec
  sbc #mos16(DRAWSEG_BYTES)
  tax
  lda mos16(24), x      // x1, x2
  tay
  and #mos16(255)
  dec
  cmp right2
  bpl 2b
  tya
  xba
  and #mos16(255)
  cmp left2
  bcc 2b
  stx ds
  lda mos16(26), x
  and #mos16(255)
  sta silh
  bne 1f
  lda mos16(22), x
  cmp #mos16(32768)
  beq .Lnextds
1:
  ldy #mos16(0)         // how many of its ends are nearer than the sprite?
  lda mos16(0), x
  cmp sscale
  lda mos16(2), x
  sbc sscale+2
  bcc 1f
  iny
1:
  lda mos16(4), x
  cmp sscale
  lda mos16(6), x
  sbc sscale+2
  bcc 1f
  iny
1:
  dey
  bmi .Lbehind
  beq .Lask
  bra .Lclipds
.Lbehind:
  lda mos16(22), x
  cmp #mos16(32768)
  beq .Lnextds
  lda #mos16(1)
  bra 1f
.Lask:
  lda #mos16(2)
1:
  sta kind2
  lda ds
  pld
  rtl

.globl sa1_clipds
sa1_clipds:
  phd
  lda #mos16(768)
  tcd
  ldx ds
.Lclipds:
  lda mos16(24), x
  tay
  and #mos16(255)
  cmp left2
  bcs 1f
  lda left2
1:
  sta from2
  tya
  xba
  and #mos16(255)
  cmp right2
  bcc 1f
  lda right2
1:
  inc
  sta end2
  lsr silh
  bcc .Lnosilbottom
  lda sbottom
  sec
  sbc mos16(14), x
  bvc 1f
  eor #mos16(32768)
1:
  cmp #mos16(0)
  bpl .Lnosilbottom
  lda mos16(20), x
  jsr .Lclipsat
  ldy from2
  sep #32
1:
  lda mos16(floorclip), y
  cmp #144
  bne 2f
  lda (clips), y
  sta mos16(floorclip), y
2:
  iny
  cpy end2
  bcc 1b
  rep #32
.Lnosilbottom:
  lsr silh
  bcc .Lnosiltop
  lda mos16(16), x
  LESS stop2
  bpl .Lnosiltop
  lda mos16(18), x
  jsr .Lclipsat
  ldy from2
  sep #32
1:
  lda mos16(ceilingclip), y
  inc
  bne 2f
  lda (clips), y
  sta mos16(ceilingclip), y
2:
  iny
  cpy end2
  bcc 1b
  rep #32
.Lnosiltop:
  jmp .Lnextds

.Lclipsat:              // R_Clip
  cmp #mos16(0x8001)
  beq 1f
  cmp #mos16(0x8002)
  beq 2f
  clc
  adc #mos_ptr32_lo16(openings)
  sta clips
  rts
1:
  lda #mos_ptr32_lo16(screenheightarray)
  sta clips
  rts
2:
  lda #mos_ptr32_lo16(negonearray)
  sta clips
  rts

// void sa1_edge(int16_t h, uint16_t at): a wall's edge at height h, in quarter units: stores
// CENTER - (h - viewz) * scale and -(h - viewz) * scalestep at $0000+at (R_StoreWallRange)
#define wlo <0xfc
#define whi <0xfe
.section .text.sa1_edge,"0x20000006",@progbits
.globl sa1_edge
sa1_edge:
  phx
  stz wlo
  cmp #mos16(32768)
  ror
  ror wlo
  cmp #mos16(32768)
  ror
  ror wlo
  sta whi
  lda wlo
  sec
  sbc >0x00037c
  sta wlo
  lda whi
  sbc >0x00037e
  sta whi
  lda >0x000306
  sta <__rc2
  lda >0x000304
  tay
  lda wlo
  ldx whi
  jsl FixedMul
  sta <0xf0
  stx <0xf2
  plx
  phx
  lda #mos16(0)
  sec
  sbc <0xf0
  sta >0x000000, x
  lda #mos16(72)
  sbc <0xf2
  sta >0x000002, x
  lda >0x00030a
  sta <__rc2
  lda >0x000308
  tay
  lda wlo
  ldx whi
  jsl FixedMul
  sta <0xf0
  stx <0xf2
  plx
  lda #mos16(0)
  sec
  sbc <0xf0
  sta >0x000004, x
  lda #mos16(0)
  sbc <0xf2
  sta >0x000006, x
  rtl

// void P_NextValidCount(void): no line and no sector is checked. checkedat says which bytes of the
// lines' bits are not 0 and checkedn is twice their number, or CHECKED if all have to be cleared.
.section .text.P_NextValidCount,"0x20000006",@progbits
.globl P_NextValidCount
P_NextValidCount:
  ldy mos16(checkedn)
  beq 2f
  cpy #mos16(CHECKED)
  bcs 3f
  sep #32
1:
  ldx mos16(checkedat-2), y
  stz mos16(0), x
  dey
  dey
  bne 1b
  rep #32
  sty mos16(checkedn)
2:
  rtl
3:
  stz mos16(checkedn)
  jmp >P_ClearChecked

// void sa1_zero(void* p, uint16_t bytes): zeroes memory in bank $40
.section .text.sa1_zero,"0x20000006",@progbits
.Lzodd:
  pha
  asl
  adc <__rc2
  tax
  sep #32
  stz mos16(0), x
  rep #32
  ldx <__rc2
  pla
  bra .Lzwords
.Lzbig:                 // 64 bytes at a time
  sbc #mos16(64)
  pha
  jsl .Lz64
  lda <__rc2
  clc
  adc #mos16(64)
  sta <__rc2
  pla
.globl sa1_zero
sa1_zero:
  ldx <__rc2            // the bank is $40, which DBR is
  cmp #mos16(65)
  bcs .Lzbig
  lsr
  bcs .Lzodd
.Lzwords:               // to the last so many stz
  sta <0x46
  asl
  adc <0x46
  eor #mos16(65535)
  clc
  adc #mos_ptr32_lo16(.Lzend)
  pha
  rts
.Lz64:
  .irp o, 62, 60, 58, 56, 54, 52, 50, 48, 46, 44, 42, 40, 38, 36, 34, 32, 30, 28, 26, 24, 22, 20, 18, 16, 14, 12, 10, 8, 6, 4, 2, 0
  stz mos16(\o), x
  .endr
.Lzend:
  rtl

// int16_t sa1_checksight(mobj_t* t1, mobj_t* t2): P_CheckSight, or 2 if P_SightAxis has to look. First sa1_see (think.S), and
// if that cannot tell, the walk through the nodes. Not FN: the direct page stays that of the C here. Of the lines it stops at, .Lsightthrough keeps the slopes to the target that are left.
.macro FIXEDOF q, to      // \to = \q, a height in quarters, as fixed_t
  stz <\to
  lda \q
  cmp #mos16(0x8000)
  ror
  ror <\to
  cmp #mos16(0x8000)
  ror
  ror <\to
  sta <\to+2
.endm
#define sightz  0
#define strace  4       // x, y, dx, dy
#define topsl   20
#define botsl   24
.section .text.sa1_checksight,"0x20000006",@progbits
.globl sa1_checksight
sa1_checksight:
  lda <__rc6
  pha
  lda <__rc2
  pha
  jsl sa1_see
  cmp #mos16(0)
  bne 1f
  plx
  ply
  rtl
1:
  lda 1, s              // 1, s: t1, 3: t2
  tax
  lda 3, s
  tay
  sec
  lda mos16(0), y
  sbc mos16(0), x
  sta mos16(sa1_los+strace+8)
  lda mos16(2), y
  sbc mos16(2), x
  sta mos16(sa1_los+strace+10)
  sta >0x000334
  ora mos16(sa1_los+strace+8)
  beq .Lsightaxis
  sec
  lda mos16(4), y
  sbc mos16(4), x
  sta mos16(sa1_los+strace+12)
  lda mos16(6), y
  sbc mos16(6), x
  sta mos16(sa1_los+strace+14)
  sta >0x000336
  ora mos16(sa1_los+strace+12)
  beq .Lsightaxis
  lda mos16(sa1_los+strace+10)
  ora mos16(sa1_los+strace+14)
  bne 1f
.Lsightaxis:                 // or not a whole unit: .Lpoint
  plx
  ply
  lda #mos16(2)
  rtl
1:
  lda mos16(0), x       // the start, rounded up
  sta mos16(sa1_los+strace)
  cmp #mos16(1)
  lda mos16(2), x
  sta mos16(sa1_los+strace+2)
  adc #mos16(0)
  sta >0x000330
  lda mos16(4), x
  sta mos16(sa1_los+strace+4)
  cmp #mos16(1)
  lda mos16(6), x
  sta mos16(sa1_los+strace+6)
  adc #mos16(0)
  sta >0x000332
  lda mos16(numnodes)
  dec
  jsl sa1_sight
  cmp #mos16(2)
  bne .Lsightend
  jsr .Lsightslopes
.Lsightgoes:
  jsr .Lsightthrough
  bpl .Lnosight          // nothing left between the slopes
  lda #mos16(0xfffe)
  jsl sa1_sight
  cmp #mos16(2)
  beq .Lsightgoes
.Lsightend:
  cmp #mos16(1)
  beq .Lsightdone
  cmp #mos16(0)
  bne .Lnosight          // a closed door
  lda mos16(_g_subsecsector)      // the line that is in the way: for sa1_see
  cmp mos16(blockersmap)
  bne 1f
  lda mos16(_g_subsecsector+2)
  cmp mos16(blockersmap+2)
  beq 3f
1:
  lda mos16(_g_subsecsector)
  sta mos16(blockersmap)
  lda mos16(_g_subsecsector+2)
  sta mos16(blockersmap+2)
  ldx #mos16(126)
2:
  stz mos16(blockers), x
  dex
  dex
  bpl 2b
3:
  lda 1, s
  tax
  lda mos16(6), x
  asl
  asl
  clc
  adc mos16(6), x
  asl
  clc
  adc mos16(6), x
  clc
  adc mos16(2), x
  lsr
  lsr
  lsr
  lsr
  and #mos16(126)
  tax
  lda >0x000338
  inc
  sta mos16(blockers), x
.Lnosight:
  lda #mos16(0)
.Lsightdone:
  plx
  ply
  rtl

// Where t1's eyes are, and the slopes from there to t2's top and bottom
.Lsightslopes:
  lda 3, s              // t1
  sta <__rc2
  lda #mos16(64)
  sta <__rc4
  jsl P_Height
  sta <0x42             // less a quarter
  stx <0x44
  sta <0x46
  stx <0x48
  lsr <0x48
  ror <0x46
  lsr <0x48
  ror <0x46
  sec
  lda <0x42
  sbc <0x46
  sta <0x42
  lda <0x44
  sbc <0x48
  sta <0x44
  lda 3, s
  tax
  clc
  lda mos16(20), x      // z
  adc <0x42
  sta mos16(sa1_los+sightz)
  lda mos16(22), x
  adc <0x44
  sta mos16(sa1_los+sightz+2)
  lda 5, s              // t2
  tax
  stx <__rc2
  sec
  lda mos16(20), x
  sbc mos16(sa1_los+sightz)
  sta mos16(sa1_los+botsl)
  lda mos16(22), x
  sbc mos16(sa1_los+sightz+2)
  sta mos16(sa1_los+botsl+2)
  lda #mos16(64)
  sta <__rc4
  jsl P_Height
  clc
  adc mos16(sa1_los+botsl)
  sta mos16(sa1_los+topsl)
  txa
  adc mos16(sa1_los+botsl+2)
  sta mos16(sa1_los+topsl+2)
  rts

// The line at $0338, with the sectors at $033a, front and back. N set if something is left between the slopes
.Lsightthrough:
  lda >0x000338
  asl
  asl
  asl
  asl
  asl
  clc
  adc mos16(_g_maplines)
  sta <0x4c
  lda mos16(_g_maplines+2)
  adc #mos16(0)
  sta <0x4e
  lda [0x4c]
  sta mos16(sa1_divl+2)
  ldy #mos16(2)
  lda [0x4c], y
  sta mos16(sa1_divl+6)
  ldy #mos16(10)
  lda [0x4c], y
  sta mos16(sa1_divl+10)
  iny
  iny
  lda [0x4c], y
  sta mos16(sa1_divl+14)
  ldx #mos_ptr32_lo16(sa1_divl)
  lda #mos_ptr32_lo16(sa1_los+strace)
  jsl sa1_crossing
  phx                   // 1, s: how far along the trace
  pha
  lda >0x00033a
  and #mos16(255)
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tax
  lda >0x00033b
  and #mos16(255)
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tay
  phx                   // 1, s: the front, 3: the back, 5: how far
  phy
  lda mos16(0), x       // the higher floor
  cmp mos16(0), y
  beq 5f
  sec
  sbc mos16(0), y
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl 2f
  tyx
2:
  FIXEDOF "mos16(0), x", 0x46
  jsr .Lslopeto
  lda mos16(sa1_los+botsl)        // higher than the bottom?
  cmp <0x46
  lda mos16(sa1_los+botsl+2)
  sbc <0x48
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl 5f
  lda <0x46
  sta mos16(sa1_los+botsl)
  lda <0x48
  sta mos16(sa1_los+botsl+2)
5:
  ply
  plx
  lda mos16(2), x       // the lower ceiling
  cmp mos16(2), y
  beq 5f
  phx
  phy
  sec
  sbc mos16(2), y
  bvc 1f
  eor #mos16(0x8000)
1:
  bmi 2f
  tyx
2:
  FIXEDOF "mos16(2), x", 0x46
  jsr .Lslopeto
  ply
  plx
  lda <0x46             // lower than the top?
  cmp mos16(sa1_los+topsl)
  lda <0x48
  sbc mos16(sa1_los+topsl+2)
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl 5f
  lda <0x46
  sta mos16(sa1_los+topsl)
  lda <0x48
  sta mos16(sa1_los+topsl+2)
5:
  pla
  pla
  lda mos16(sa1_los+botsl)
  cmp mos16(sa1_los+topsl)
  lda mos16(sa1_los+botsl+2)
  sbc mos16(sa1_los+topsl+2)
  bvc 1f
  eor #mos16(0x8000)
1:
  tax                   // N
  rts

// $46 = FixedDiv($46 - sightz, how far)
.Lslopeto:
  lda 9, s
  sta <__rc2
  lda 7, s
  tay
  lda <0x48
  sec
  tax
  lda <0x46
  sbc mos16(sa1_los+sightz)
  pha
  txa
  sbc mos16(sa1_los+sightz+2)
  tax
  pla
  jsl FixedDiv
  sta <0x46
  stx <0x48
  rts

.section .mos.dbr.bss.sa1_los,"aw",@nobits
sa1_los:
  .zero 28
sa1_divl:               // the line; its low words stay 0
  .zero 16

// void P_EffectMobj(const effectmobj_t* effect, mobj_t* mobj)
.section .text.P_EffectMobj,"0x20000006",@progbits
.globl P_EffectMobj
P_EffectMobj:
  ldy <__rc2
  ldx <__rc6
  lda mos16(14), y      // type
  and #mos16(0x3f)      // ~FORM_MASK
  sta <0x4a
  sta >0x002251
  lda #mos16(46)
  sta >0x002253
  lda mos16(0), y       // x, y, snext, sprev, subsector
  sta mos16(0), x
  lda mos16(2), y
  sta mos16(2), x
  lda mos16(4), y
  sta mos16(4), x
  lda mos16(6), y
  sta mos16(6), x
  lda mos16(8), y
  sta mos16(8), x
  lda mos16(10), y
  sta mos16(10), x
  lda mos16(12), y
  sta mos16(12), x
  stz mos16(16), x
  stz mos16(18), x
  lda mos16(16), y      // z
  sta mos16(20), x
  lda mos16(18), y
  sta mos16(22), x
  stz mos16(24), x
  stz mos16(26), x
  lda mos16(20), y      // floorz, ceilingz
  sta mos16(32), x
  lda mos16(22), y
  sta mos16(34), x
  lda mos16(14), y      // tics
  xba
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta mos16(40), x
  stz mos16(42), x
  lda mos16(24), y      // state
  sta mos16(36), x
  asl
  adc mos16(24), y
  asl
  txy
  tax
  lda >states, x        // sprite and frame
  tax
  xba
  and #mos16(255)
  sta mos16(38), y
  txa
  xba
  and #mos16(0xff00)
  ora <0x4a
  sta mos16(14), y
  lda >0x002306
  tax
  lda >mobjinfo+12, x   // flags
  sta mos16(28), y
  lda >mobjinfo+14, x
  sta mos16(30), y
  rtl

// int16_t sa1_effect(thinker_t* th): a tic of an effect that stays and has no action to take, otherwise 0 and nothing done
.section .text.sa1_effect,"0x20000006",@progbits
.Lnoeffect:
  lda #mos16(0)
  rtl
.globl sa1_effect
sa1_effect:
  lda <__rc2
  sec
  sbc #mos16(28)
  tax
  lda mos16(14), x      // tics
  and #mos16(0xff00)
  cmp #mos16(0x8000)
  bcs .Lnoeffect
  cmp #mos16(0x0100)
  bcc .Lnoeffect
  beq 1f
  sbc #mos16(0x0100)
  sta <0x46             // tics left, times 256
  lda mos16(24), x
  sta <0x48             // state
  bra 2f
1:
  txy
  lda mos16(24), x
  asl
  adc mos16(24), x
  asl
  tax
  lda >states+4, x
  beq .Lnoeffect
  sta <0x48
  asl
  adc <0x48
  asl
  tax
  lda >states+2, x      // tics and action
  beq .Lnoeffect
  cmp #mos16(0x0100)
  bcs .Lnoeffect
  xba
  sta <0x46
  tyx
2:
  FIXEDOF "mos16(20), x", 0x4a
  lda mos16(26), x
  and #mos16(255)
  bne 1f
  lda mos16(16), x
  cmp <0x4a
  bne 3f
  lda mos16(18), x
  cmp <0x4c
  bne 3f
  brl .Leffectstays
3:
  lda #mos16(0)
1:
  cmp #mos16(128)       // it moves up or down
  bcc 1f
  ora #mos16(0xff00)
1:
  sta <0x50             // momz
  clc
  adc mos16(18), x
  sta <0x54             // z
  lda mos16(16), x
  sta <0x52
  lda mos16(14), x
  and #mos16(0x3f)      // ~FORM_MASK
  sta >0x002251
  lda #mos16(46)
  sta >0x002253
  txy
  lda <0x4a             // at the floor?
  cmp <0x52
  lda >0x002306
  tax
  lda <0x4c
  sbc <0x54
  bvc 1f
  eor #mos16(0x8000)
1:
  bmi 2f
  lda <0x4a
  sta <0x52
  lda <0x4c
  sta <0x54
  lda <0x50
  bpl 3f
  stz <0x50
  bra 3f
2:
  lda >mobjinfo+12, x
  and #mos16(0x0200)    // MF_NOGRAVITY
  bne 3f
  lda <0x50
  bne 1f
  dec <0x50
1:
  dec <0x50
3:
  FIXEDOF "mos16(22), y", 0x4a
  sec
  lda <0x4a
  sbc >mobjinfo+8, x    // height
  sta <0x4a
  lda <0x4c
  sbc >mobjinfo+10, x
  sta <0x4c
  tyx
  lda <0x4a             // above the highest place?
  cmp <0x52
  lda <0x4c
  sbc <0x54
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl 2f
  lda <0x4a
  sta <0x52
  lda <0x4c
  sta <0x54
  lda <0x50
  bmi 2f
  stz <0x50
2:
  lda <0x52
  sta mos16(16), x
  lda <0x54
  sta mos16(18), x
  sep #32
  lda <0x50
  sta mos16(26), x
  rep #32
.Leffectstays:
  lda mos16(14), x
  and #mos16(255)
  ora <0x46
  sta mos16(14), x
  lda <0x48
  sta mos16(24), x
  lda #mos16(1)
  rtl

// void sa1_calcheight(void): P_CalcHeight for the player
#define pl(o) mos16(_g_player+(o))
.section .text.sa1_calcheight,"0x20000006",@progbits
.globl sa1_calcheight
sa1_calcheight:
  lda pl(0)
  sec
  sbc #mos16(32)        // mobjext_t
  tax
  lda mos16(10), x      // momx
  sta <__rc2
  ldy mos16(8), x
  tax
  tya
  jsl FixedMul
  phx
  pha
  lda pl(0)
  sec
  sbc #mos16(32)
  tax
  lda mos16(14), x      // momy
  sta <__rc2
  ldy mos16(12), x
  tax
  tya
  jsl FixedMul
  clc
  adc 1, s
  sta <0x42
  txa
  adc 3, s
  lsr
  ror <0x42
  lsr
  ror <0x42
  plx
  plx
  cmp #mos16(0x10)      // MAXBOB
  bcc 2f
  bne 1f
  ldx <0x42
  beq 2f
1:
  lda #mos16(0x10)
  stz <0x42
2:
  sta pl(27)            // bob
  lda <0x42
  sta pl(25)
  lda mos16(onground)
  bne 1f
  stz <0x46
  stz <0x48
  stz <0x4a
  lda #mos16(41)        // VIEWHEIGHT
  sta <0x4c
  brl .Lviewz
1:
  lda #mos16(1636)      // FINEANGLES / 20, times 4
  sta >0x002251
  lda mos16(_g_leveltime)
  sta >0x002253
  lda pl(27)
  lsr
  tay
  lda >0x002306
  and #mos16(0x7ffc)
  tax
  lda >finesineTable+2, x
  sta <__rc2
  phy
  lda >finesineTable, x
  tay
  plx
  lda pl(27)
  lsr
  lda pl(25)
  ror
  jsl FixedMulAngle
  sta <0x46
  stx <0x48
  clc
  lda pl(17)            // viewheight
  sta <0x4a
  adc pl(21)            // deltaviewheight
  tay
  lda pl(19)
  sta <0x4c
  ldx pl(4)             // PST_LIVE
  bne .Lviewz
  adc pl(23)
  sty <0x4a
  sta <0x4c
  bmi 3f
  cmp #mos16(41)
  bcc 2f
  bne 1f
  cpy #mos16(0)
  beq 4f
1:
  stz <0x4a             // no higher
  lda #mos16(41)
  sta <0x4c
  stz pl(21)
  stz pl(23)
  bra 6f
2:
  cmp #mos16(20)
  bcc 3f
  bne 4f
  cpy #mos16(0x8000)
  bcs 4f
3:
  lda #mos16(0x8000)    // no lower than half of it
  sta <0x4a
  lda #mos16(20)
  sta <0x4c
  lda pl(23)
  bmi 5f
  ora pl(21)
  bne 4f
5:
  lda #mos16(1)
  sta pl(21)
  stz pl(23)
4:
  lda pl(21)
  ora pl(23)
  beq 6f
  clc
  lda pl(21)
  adc #mos16(0x4000)
  sta pl(21)
  lda pl(23)
  adc #mos16(0)
  sta pl(23)
  ora pl(21)
  bne 6f
  inc
  sta pl(21)
6:
  lda <0x4a
  sta pl(17)
  lda <0x4c
  sta pl(19)
.Lviewz:
  ldx pl(0)
  clc
  lda mos16(20), x      // z
  adc <0x4a
  sta <0x4a
  lda mos16(22), x
  adc <0x4c
  sta <0x4c
  clc
  lda <0x4a
  adc <0x46
  sta <0x4a
  lda <0x4c
  adc <0x48
  sta <0x4c
  FIXEDOF "mos16(34), x", 0x46
  sec                   // 4 units under the ceiling at most
  sbc #mos16(4)
  sta <0x48
  lda <0x46
  cmp <0x4a
  lda <0x48
  sbc <0x4c
  bvc 1f
  eor #mos16(0x8000)
1:
  bmi 2f
  lda <0x4a
  ldx <0x4c
  bra 3f
2:
  lda <0x46
  ldx <0x48
3:
  sta pl(13)            // viewz
  stx pl(15)
  rtl

// boolean PIT_CheckLine(const line_t* ld): the box of the line and _g_tmbbox touch (sa1_nearline). Leaves $0300 alone.
#define cld <0x4c
#define box(o) mos16(_g_tmbbox+(o))   // top 0, bottom 4, left 8, right 12
.macro SIDEOF xo, yo
  lda #mos_ptr32_lo16(sa1_cl)
  sta <__rc4
  lda box(\yo+2)
  sta <__rc2
  ldx box(\xo+2)
  ldy box(\yo)
  lda box(\xo)
  jsl sa1_copyside
.endm
.macro SIGNOF            // N of the difference
  bvc 90f
  eor #mos16(0x8000)
90:
.endm
.section .text.PIT_CheckLine,"0x20000006",@progbits
.Lclmiss:
  lda #mos16(1)
  rtl
.globl PIT_CheckLine
PIT_CheckLine:
  lda <__rc2
  sta cld
  lda <__rc4
  sta cld+2
  lda [cld]
  sta mos16(sa1_cl)
  ldy #mos16(2)
  lda [cld], y
  sta mos16(sa1_cl+2)
  ldy #mos16(29)        // slopetype
  lda [cld], y
  and #mos16(255)
  cmp #mos16(1)
  beq .Lclupright
  bcs .Lclslanted
  lda #mos16(0)         // level: hit if the bottom is not above it and the top is
  cmp box(4)
  lda mos16(sa1_cl+2)
  sbc box(6)
  SIGNOF
  bmi .Lclmiss
  lda #mos16(0)
  cmp box(0)
  lda mos16(sa1_cl+2)
  sbc box(2)
  SIGNOF
  bpl .Lclmiss
  brl .Lclhit
.Lclupright:            // hit if the left is before it and the right is not
  sec
  lda box(10)
  sbc mos16(sa1_cl)
  SIGNOF
  bpl .Lclmiss
  sec
  lda box(14)
  sbc mos16(sa1_cl)
  SIGNOF
  bmi .Lclmiss
  brl .Lclhit
.Lclslanted:
  pha
  ldy #mos16(10)
  lda [cld], y
  sta mos16(sa1_cl+10)
  iny
  iny
  lda [cld], y
  sta mos16(sa1_cl+12)
  pla
  cmp #mos16(2)
  bne 1f
  SIDEOF 12, 4          // it rises
  pha
  SIDEOF 8, 0
  bra 2f
1:
  SIDEOF 8, 4
  pha
  SIDEOF 12, 0
2:
  cmp 1, s
  bne 1f
  pla
  brl .Lclmiss
1:
  pla
.Lclhit:
  ldy #mos16(16)        // sidenum[1]
  lda [cld], y
  cmp #mos16(65535)
  bne 1f
.Lclblocks:
  lda #mos16(0)
  rtl
1:
  asl
  asl
  asl
  adc #mos16(6)         // of mapsidedef_t
  pha
  ldx mos16(tmthing)
  lda mos16(30), x
  lsr                   // MF_MISSILE
  bcs 3f
  ldy #mos16(28)
  lda [cld], y
  lsr                   // ML_BLOCKING
  bcs 2f
  lsr                   // ML_BLOCKMONSTERS
  bcc 3f
  cpx mos16(_g_player)
  beq 3f
2:
  pla
  bra .Lclblocks
3:
  lda mos16(_g_mapsides)
  sta <0x46
  lda mos16(_g_mapsides+2)
  sta <0x48
  ldy #mos16(14)        // sidenum[0]
  lda [cld], y
  asl
  asl
  asl
  adc #mos16(6)
  tay
  lda [0x46], y
  and #mos16(255)
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tax                   // the front sector
  ply
  lda [0x46], y
  and #mos16(255)
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tay                   // the back
  phx
  phy
  sec                   // the lower ceiling
  lda mos16(2), x
  sbc mos16(2), y
  SIGNOF
  bmi 1f
  tyx
1:
  FIXEDOF "mos16(2), x", 0x46
  lda <0x46
  cmp mos16(_g_tmceilingz)
  lda <0x48
  sbc mos16(_g_tmceilingz+2)
  SIGNOF
  bpl 1f
  lda <0x46
  sta mos16(_g_tmceilingz)
  lda <0x48
  sta mos16(_g_tmceilingz+2)
  lda cld
  sta mos16(_g_ceilingline)
  lda cld+2
  sta mos16(_g_ceilingline+2)
1:
  ply
  plx
  sec                   // the higher floor to Y, the lower one to X
  lda mos16(0), y
  sbc mos16(0), x
  SIGNOF
  bpl 1f
  phx
  tyx
  ply
1:
  FIXEDOF "mos16(0), y", 0x46
  lda mos16(_g_tmfloorz)
  cmp <0x46
  lda mos16(_g_tmfloorz+2)
  sbc <0x48
  SIGNOF
  bpl 1f
  lda <0x46
  sta mos16(_g_tmfloorz)
  lda <0x48
  sta mos16(_g_tmfloorz+2)
1:
  FIXEDOF "mos16(0), x", 0x46
  lda <0x46
  cmp mos16(_g_tmdropoffz)
  lda <0x48
  sbc mos16(_g_tmdropoffz+2)
  SIGNOF
  bpl 1f
  lda <0x46
  sta mos16(_g_tmdropoffz)
  lda <0x48
  sta mos16(_g_tmdropoffz+2)
1:
  ldy #mos16(30)        // const_special
  lda [cld], y
  beq 2f
  ldy #mos16(8)         // lineno: LN_SPECIAL
  lda [cld], y
  tax
  lsr
  lsr
  lsr
  clc
  adc mos16(_g_linebytes)       // LB_CLEARED
  tay
  lda mos16(_g_linebits)
  sta <0x46
  lda mos16(_g_linebits+2)
  sta <0x48
  txa
  and #mos16(7)
  tax
  lda [0x46], y
  and >sa1_bits, x
  and #mos16(255)
  bne 2f
  lda mos16(_g_numspechit)
  cmp #mos16(4)
  bcs 2f
  tay
  asl
  asl
  tax
  lda cld
  sta mos16(_g_spechit), x
  lda cld+2
  sta mos16(_g_spechit+2), x
  iny
  sty mos16(_g_numspechit)
2:
  lda #mos16(1)
  rtl

.section .mos.dbr.bss.sa1_cl,"aw",@nobits
sa1_cl:                 // a line_t's first 14 bytes
  .zero 14

// int16_t sa1_checkthing(mobj_t* thing): PIT_CheckThing, or 2 if P_MeetThing has to look: at missiles, what is picked up and gibs
.section .text.sa1_checkthing,"0x20000006",@progbits
.Lctnone:
  lda #mos16(1)
  rtl
.Lctrest:
  lda #mos16(2)
  rtl
.globl sa1_checkthing
sa1_checkthing:
  ldy <__rc2
  lda mos16(28), y
  and #mos16(7)         // MF_SPECIAL, MF_SOLID, MF_SHOOTABLE
  beq .Lctnone
  lda mos16(30), y      // gibs have no radius
  ldx mos16(tmthing)
  ora mos16(30), x
  and #mos16(0x0010)    // MF_CORPSE
  bne .Lctrest
  lda mos16(30), x
  lsr                   // MF_MISSILE
  bcs .Lctrest
  lda mos16(14), x
  and #mos16(255)
  sta >0x002251
  lda #mos16(46)        // of mobjinfo_t
  sta >0x002253
  lda mos16(14), y
  and #mos16(255)
  tax
  lda >0x002306
  sta <0x46
  txa
  sta >0x002251
  lda #mos16(46)
  sta >0x002253
  ldx <0x46
  lda >mobjinfo+6, x    // radius, whole units
  sta <0x48
  lda >0x002306
  tax
  clc
  lda >mobjinfo+6, x
  adc <0x48
  sta <0x48
  sec
  lda mos16(0), y
  sbc mos16(tmx)
  tax
  lda mos16(2), y
  sbc mos16(tmx+2)
  bpl 1f
  eor #mos16(65535)     // -(h : l) is ~h : -l, or one more if l is 0
  cpx #mos16(1)
  bcs 1f
  inc
1:
  cmp <0x48
  bcs .Lctapart
  sec
  lda mos16(4), y
  sbc mos16(tmy)
  tax
  lda mos16(6), y
  sbc mos16(tmy+2)
  bpl 1f
  eor #mos16(65535)
  cpx #mos16(1)
  bcs 1f
  inc
1:
  cmp <0x48
  bcs .Lctapart
  cpy mos16(tmthing)    // itself
  beq .Lctapart
  ldx mos16(tmthing)
  lda mos16(30), y
  and mos16(30), x
  and #mos16(0xa800)    // both MF_STATIC and MF_INPLACE, or MF_REST: it may be a copy of itself
  bne .Lctmeet
  lda mos16(28), y
  lsr                   // MF_SPECIAL
  bcc 1f
  lda mos16(28), x
  and #mos16(0x0800)    // MF_PICKUP
  bne .Lctmeet
  lda mos16(28), y
  lsr
1:
  lsr                   // MF_SOLID
  lda #mos16(0)
  bcs 1f
  inc
1:
  rtl
.Lctmeet:
  lda #mos16(2)
  rtl
.Lctapart:
  lda #mos16(1)
  rtl

// int16_t sa1_moveplayer(void): P_MovePlayer but for the state, which is C's if this is not 0. A thrust of move * 2048 along
// an angle is move * sine >> 5, with sine = 65536 * (0 or -1) + 16 bits.
.macro THRUST at, momentum
  lda >finesineTable+\at, x
  sta >0x002253
  asl
  lda >finesineTable+\at+2, x
  adc #mos16(0)         // 1, 0 or -1: the high half, the low one being signed
  beq 1f
  bmi 2f
  clc
  lda >0x002308
  adc <0x4a
  bra 3f
2:
  sec
  lda >0x002308
  sbc <0x4a
  bra 3f
1:
  lda >0x002308
3:
  sta <0x52
  lda >0x002306
  asl
  rol <0x52
  asl
  rol <0x52
  asl
  rol <0x52
  sta <0x50
  lda <0x52             // >> 8
  xba
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta <0x54
  clc
  lda <0x51
  adc mos16(\momentum), y
  sta mos16(\momentum), y
  lda <0x54
  adc mos16(\momentum+2), y
  sta mos16(\momentum+2), y
.endm
.section .text.sa1_moveplayer,"0x20000006",@progbits
.globl sa1_moveplayer
sa1_moveplayer:
  ldx pl(0)
  clc
  lda pl(10)            // angleturn
  adc mos16(26), x
  sta mos16(26), x
  FIXEDOF "mos16(32), x", 0x46
  ldy #mos16(0)
  lda <0x46
  cmp mos16(20), x
  lda <0x48
  sbc mos16(22), x
  SIGNOF
  bmi 1f
  iny
1:
  sty mos16(onground)
  lda pl(8)             // forwardmove and sidemove
  beq 3f
  cpy #mos16(0)
  beq 2f
  and #mos16(255)
  beq 1f
  ldy mos16(26), x
  jsr .Lthrust
1:
  lda pl(9)
  and #mos16(255)
  beq 2f
  pha
  ldx pl(0)
  lda mos16(26), x
  sec
  sbc #mos16(0x4000)    // ANG90
  tay
  pla
  jsr .Lthrust
2:
  lda #mos16(1)
3:
  rtl
.Lthrust:               // A: the move, Y: the angle
  cmp #mos16(128)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta <0x4a
  sta >0x002251
  tya
  lsr
  and #mos16(0x7ffc)
  tax
  lda pl(0)
  sec
  sbc #mos16(32)        // mobjext_t
  tay
  THRUST 8192, 8        // the cosine, momx
  THRUST 0, 12
  rts

// int16_t sa1_movepsprites(void): P_MovePsprites up to a psprite whose tics have run out: 1 for the weapon, 2 for the flash,
// which is not looked at before the weapon's new state. 0 if there is none
.section .text.sa1_movepsprites,"0x20000006",@progbits
.globl sa1_movepsprites
sa1_movepsprites:
  .irp at, 123, 135
  lda pl(\at)
  ora pl(\at+2)
  beq 1f                // not active
  lda pl(\at+4)         // tics
  cmp #mos16(65535)
  beq 1f
  dec
  sta pl(\at+4)
  beq .Lpspends\at
1:
  .endr
  lda pl(129)           // the flash is where the weapon is: sx, sy
  sta pl(141)
  lda pl(131)
  sta pl(143)
  lda pl(133)
  sta pl(145)
  lda #mos16(0)
  rtl
.Lpspends123:
  lda #mos16(1)
  rtl
.Lpspends135:
  lda #mos16(2)
  rtl

// intercept_t* (its low word) sa1_nextintercept(uint16_t limit): the nearest one left below limit, the first of equals; with
// 65535, 0 if none is below 1.0,
// or 1 if one is at 65535 / 65536 or at 1.0, which C looks for itself. None is below 0.
.section .text.sa1_nextintercept,"0x20000006",@progbits
.globl sa1_nextintercept
sa1_nextintercept:
  sta <0x42
  lda mos16(sa1_interceptp)
  sta <0x44
  stz <0x46
  ldy #mos16(0)
  ldx mos16(sa1_intercepts)
  bra 3f
1:
  lda mos16(2), x
  bne 5f
  lda mos16(0), x
  cmp <0x42
  bcs 4f
  sta <0x42
  txy
2:
  txa
  clc
  adc #mos16(10)
  tax
3:
  cpx <0x44
  bcc 1b
  tya
  bne 9f
  lda <0x46
9:
  rtl
4:
  cmp #mos16(65535)
  bne 2b
  bra 6f
5:
  dec
  ora mos16(0), x
  bne 2b
6:
  lda #mos16(1)         // 1.0, or as good as
  sta <0x46
  bra 2b

// void sa1_restmobj(const restmobj_t* rest, restvisit_t* visit, int16_t state): P_RestMobj but for the flags
.section .text.sa1_restmobj,"0x20000006",@progbits
.globl sa1_restmobj
sa1_restmobj:
  ldy <0x46
  sta mos16(36), y
  sta <0x4a
  asl
  adc <0x4a
  asl
  tax
  lda >states, x        // sprite and frame
  sta <0x4a
  and #mos16(0xff00)
  xba
  sta mos16(38), y
  lda >states+2, x      // tics, signed
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta mos16(40), y
  ldx <0x42
  lda mos16(0), x
  sta mos16(0), y
  lda mos16(2), x
  sta mos16(2), y
  lda mos16(4), x
  sta mos16(4), y
  lda mos16(6), x
  sta mos16(6), y
  lda mos16(12), x
  sta mos16(12), y
  lda mos16(8), x
  sta mos16(8), y
  sta mos16(48), y
  lda mos16(10), x
  sta mos16(10), y
  sta mos16(50), y
  lda mos16(16), x
  sta mos16(16), y
  sta mos16(52), y
  lda mos16(18), x
  sta mos16(18), y
  sta mos16(54), y
  sep #32
  lda mos16(14), x
  and #63               // FORM_MASK off
  sta mos16(14), y
  lda <0x4a
  sta mos16(15), y
  rep #32
  lda #mos16(0)
  sta mos16(24), y      // angle
  sta mos16(26), y
  sta mos16(34), y      // ceilingz
  sta mos16(42), y
  txa
  sta mos16(44), y      // visit->rest
  lda <0x44
  sta mos16(46), y
  lda mos16(22), x
  sta mos16(32), y
  FIXEDOF "mos16(22), x", 0x4a
  lda <0x4a
  sta mos16(20), y
  lda <0x4c
  sta mos16(22), y
  rtl

// uint16_t sa1_findfree(uint16_t units, uint16_t first, uint16_t end): z_zone.c's smallest free block that fits, the first of
// equal ones, as its address in bank $40; 0 if there is none. Blocks from first up to end
.section .text.sa1_findfree,"0x20000006",@progbits
.globl sa1_findfree
sa1_findfree:
  sta <0x42
  sty <0x44
  lda #mos16(65535)
  sta <0x46
  stz <0x48
1:
  ldy mos16(0), x       // the size
  lda mos16(2), x       // prev, and the tag on top
  cmp #mos16(0x4000)
  bcs 2f
  tya
  cmp <0x42
  bcc 2f
  beq 4f
  cmp <0x46
  bcs 2f
  sta <0x46
  stx <0x48
2:
  stx <0x4a
  tya
  asl
  asl
  clc
  adc <0x4a
  tax
  cpx <0x44
  bne 1b
  lda <0x48
  rtl
4:
  txa
  rtl
