// In render.S: what moves, and flat pictures. game/render.c has the same in C (polygon, mark, flat, draw_mesh, render_place).
.section .mos.dbr.noinit.objects,"aw",@nobits
.globl render_actors, render_order, render_count, render_zfar, render_first_mark, render_mark_table, render_meshes
render_actors: .zero 32*13      // struct Actor: kind, x, y, z, box, depth, cx, cy, w, h, shape, off, mesh
render_order:  .zero 26         // 32 * actor, the farthest first
speck_at: .zero 2
ffade: .zero 2
speck_end: .zero 2
render_count:  .zero 2
act_right: .zero 26             // their boxes, in this order: occluder
act_left: .zero 26
act_bottom: .zero 26
act_top: .zero 26
render_zfar:   .zero 2
render_first_mark: .zero 2      // 2 * the first number that is not a polygon but a flat picture
render_mark_table: .zero 4      // 4 bytes for each: its corner, its shape
render_meshes: .zero 44*6       // struct MeshDraw: 9 words, its place, the camera, corners, faces, 0; where they are
#define mesh_axes 0x413EC0      /* 28 bytes behind game/clock.inc's KEPT, while a mesh with textures of its own is drawn: the level's xr, pmaps */
#define TEX 0x0500      /* as in texture.h, which comes later */
#define pmaps 0x70
#define tlimit 0x76
.globl render_mesh_in, render_old, render_rows
render_rows: .zero 10            // game/render.c
render_old: .zero 4
render_mesh_in: .zero 18        // dx, dy, dz, twice what they are; the turn's address in bank 40, where to, 0: not turned, 1: only its yaw, 2
.section .mos.far.noinit.mario,"aw",@nobits // bank 41
render_later:  .zero 256        // 20 * a polygon, or 1 + 2 * a flat picture, that come after
render_after:  .zero 256        // the actor (ordi) here
mesh_save:     .zero 68
.section .render

.globl render_forget
render_forget:
  lda >render_old
  tax
1:
  lda #mos16(0)
  .irp i, 0, 1, 2, 3, 4, 5, 6, 7
  sta >render_seen+6+8*\i, x
  .endr
  txa
  clc
  adc #mos16(64)
  tax
  cmp >render_old+2
  bcc 1b
  rtl

#define ACT(n) render_actors+n
#define SIZES  ROM_SHAPES   /* struct Size: game/render.c */
#define sw     <0x70
#define sh     <0x72
#define scx    <0x74
#define sbot   <0x76
#define shp    <0x78
#define soff   <0x7a
#define bx0    <0x7c
#define bx1    <0x7e
#define by0    <0x80
#define mvert  <0x82
#define mz0    <0x84
#define marky  <0x86   /* actors.h */
#define ftop   <0x88
#define fbot   <0x8a
#define fstep  <0x8c
#define fv     <0x8e
#define fcol   <0x90
#define fline  <0x92
#define fk     <0x94
#define fleft  <0x96    /* so many lines to the window's end */
#define fsp    <0xb2
#define rowbits <0x98   /* which bits of a line are its row, twice */
#define fshp   <0x9a
#define ftab   <0xc0    /* 3 bytes, else a polygon's: where the rows' places are */

// ---------------------------------------------------------------- the level's flat pictures. Y: 4 * its number
.Lnomark:
  rts
mark:
  sty marky
  lda [mkp], y
  tax
  iny
  iny
  lda [mkp], y
  and #mos16(0x7fff)
  sta shp
  and #mos16(0xfffe)
  cmp #mos16(64)        // SHAPE_FLAME, SHAPE_BLUEFLAME: which of their pictures now
  bne 1f
  phx
  lda shp
  and #mos16(1)
  asl
  tax
  lda >render_flames, x
  sta shp
  plx
1:
  lda >render_seen+6, x
  eor stamp
  cmp #mos16(4096)
  bcc 1f
  jsr transform
1:
  bit #mos16(48)
  bne .Lnomark
  lda >render_seen+4, x
  sta tz
  sta mz0
  stx mvert
  lda shp
  asl
  asl
  asl
  tax
  lda >SIZES+2, x
  sta ty
  cmp tz                // so near that it would fill the screen
  bcs .Lnomark
  lda >SIZES+4, x
  lsr
  lda >SIZES, x
  bcc 2f
  sta MA                // it turns
  lda >render_spin
  sta MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
2:
  sta tx
  PROJECT
  lda tpx
  sec
  sbc #mos16(1024)
  sta sw
  lda #mos16(736)
  sec
  sbc tpy
  sta sh
  ldx mvert
  lda >render_seen, x
  sta scx
  clc
  adc sw
  bpl 77f
  jmp .Lnomark
77:
  sta bx1
  lda scx
  sec
  sbc sw
  sta bx0
  bmi 1f
  cmp #mos16(2048)
  bcc 77f
  jmp .Lnomark
77:
1:
  lda >render_seen+2, x
  fmi .Lnomark2
  sta sbot
  sec
  sbc sh
  sta by0
  bmi 1f
  cmp #mos16(1472)
  fcs .Lnomark2
1:
  stz soff
  ldy acts              // is one of those that move behind it
  bne 1f
  jmp flat
1:
  lda #mos16(0xfffe)    // what waits may be the ground it stands on, or beyond it: it waits too, if nothing that moves is in front of it
  sta ftop
  stz fv
.Lwaiting:
  ldx fv
  cpx laters
  bne 1f
  jmp .Lwaited
1:
  lda >render_later, x
  bit #mos16(1)
  bne 1f                // a flat picture
  tay
  and #mos16(2)
  sta fcol
  lda >render_after, x
  sec
  sbc ftop
  bmi 1f
  bne 2f
1:
  jmp .Lnotthat
2:
  tya
  and #mos16(0xfffd)
  tay
  ldx mvert
  lda [pnx], y
  sta MA
  lda >render_verts, x
  sta MB
  nop
  nop
  lda PH
  sta fline
  lda [pny], y
  sta MA
  lda >render_verts+2, x
  sta MB
  nop
  lda fline
  clc
  adc PH
  sta fline
  lda [pnz], y
  sta MA
  lda >render_verts+4, x
  sta MB
  nop
  lda fline
  clc
  adc PH
  sec
  sbc [pd], y
  ldx fcol
  beq 1f
  eor #mos16(0xffff)
  inc
1:
  clc
  adc #mos16(12)
  bpl 1f
  jmp .Lnotthat
1:
  lda #mos16(15)        // beside it, all of its corners on one side?
  sta fcol
  .irp i, 0, 1, 2, 3
  .if \i == 3
  lda [pn], y
  and #mos16(15)
  cmp #mos16(4)
  bcs 1f
  jmp .Lnotthat
1:
  .endif
  lda [pv+3*\i], y
  tax
  lda >render_seen+6, x
  bit #mos16(48)
  beq 1f
  jmp .Lthat
1:
  stz fk
  lda >render_seen, x
  sec
  sbc bx0
  bpl 1f
  lda #mos16(1)
  tsb fk
1:
  lda bx1
  sec
  sbc >render_seen, x
  bpl 1f
  lda #mos16(2)
  tsb fk
1:
  lda >render_seen+2, x
  sec
  sbc by0
  bpl 1f
  lda #mos16(4)
  tsb fk
1:
  lda sbot
  sec
  sbc >render_seen+2, x
  bpl 1f
  lda #mos16(8)
  tsb fk
1:
  lda fk
  and fcol
  sta fcol
  bne 1f
  jmp .Lthat
1:
  .endr
  bra .Lnotthat
.Lthat:
  ldx fv
  lda >render_after, x
  sta ftop
.Lnotthat:
  inc fv
  inc fv
  jmp .Lwaiting
.Lwaited:
  ldy acts
3:
  dey
  dey
  bpl 1f
  ldy ftop
  fpl .Lwait
  jmp flat
1:
  tyx
  lda >render_order, x
  tax
  lda >ACT(10), x
  sec
  sbc bx0
  bmi 3b
  lda bx1
  sec
  sbc >ACT(8), x
  bmi 3b
  lda >ACT(14), x
  sec
  sbc by0
  bmi 3b
  lda sbot
  sec
  sbc >ACT(12), x
  bmi 3b
  lda mz0
  sec
  sbc >ACT(16), x
  fmi .Lbefore
  lda ftop
  bmi 3b
  cpy ftop
  beq 1f
  bcs 3b
1:
  lda >ACT(0), x
  cmp #mos16(4)
  bne 1f
  lda >ACT(22), x       // a mesh fills only the middle of its box
  lsr
  sta fbot
  clc
  adc >ACT(18), x
  sec
  sbc bx0
  fmi 3b
  lda bx1
  clc
  adc fbot
  sec
  sbc >ACT(18), x
  fmi 3b
  lda fbot
  clc
  adc >ACT(20), x
  sec
  sbc by0
  fmi 3b
  lda sbot
  clc
  adc fbot
  sec
  sbc >ACT(20), x
  fmi 3b
1:
  lda #mos16(0xfffe)
  sta ftop
  jmp 3b
.Lbefore:
  lda ftop
  bmi .Lwait
  cpy ftop
  bcs .Lwait
  tay
.Lwait:
  ldx laters
  cpx #mos16(256)
  fcs flat
  lda marky
  lsr
  inc
  sta >render_later, x
  tya
  sta >render_after, x
  inx
  inx
  stx laters
.Lnomark2:
  rts

#define frest  <0xae
#define frun   <0x9c    /* how many lines have the same row */
#define sxa    <0x9e    /* a run: its first pixel, how many, its colour */
#define sptra  <0xa0
#define sodda  <0xa2    /* .Lrun's */
#define soddb  <0xa8
#define scola  <0xaa
#define frows  <0x78    /* 3 bytes, over shp and soff: where the rows are */
#define fmir   <0x7c    /* over bx0: drawn mirrored */
#define fxa    <0xa4    /* where the next one begins, perhaps beside the screen */
#define fbase  <0xa8    /* over soddb: the address of the picture's middle in this line */
#define fat    <0xa0    /* over sptra: the last pixel of a run in a line */
.macro GETRUN            // the next run: its colour twice in scola, 0: no more; where it ends: into the multiplier
  lda [frows], y
  iny
  iny
  tax
  and #mos16(0xff00)
  sta MB
  sep #32
  txa
  sta scola
  sta scola+1
  rep #32
.endm
.macro PUSHED away      // A + 1 pixels of scola up to fat, S, in frun lines
  ldx frun
  stx fk
  ldx scola
  lsr
  bcc 2f
  eor #mos16(0xffff)
  clc
  adc #mos_ptr32_lo16(4f)
  sta sodda
  jmp (mos16(0x02a2))
2:
  eor #mos16(0xffff)
  sec
  adc #mos_ptr32_lo16(3f)
  sta sodda
  jmp (mos16(0x02a2))
  .rept 64
  phx
  .endr
3:                      // one more
  sep #32               // through A: an 8-bit X would cut Y too
  lda scola
  pha
  rep #32
  dec fk
  bne 6f
  jmp \away
6:
  lda fat
  clc
  adc #mos16(128)
  sta fat
  tcs
  jmp (mos16(0x02a2))
  .rept 64
  phx
  .endr
4:
  dec fk
  bne 6b
  jmp \away
.endm
// A picture of tools/cutouts.py: its middle scx, its lower end sbot, half its width sw, its height sh, 1/16 pixels
flat:
  lda sbot
  clc
  adc #mos16(8)
  ASR4
  sta fbot
  lda sbot
  sec
  sbc sh
  clc
  adc #mos16(8)
  ASR4
  sta ftop
  lda fbot
  sec
  sbc ftop
  beq 1f
  bpl 2f
1:
  lda fbot
  dec
  sta ftop
  lda #mos16(1)
2:
  tay
  sep #32
  lda #1                // divide
  sta mos16(0x2250)
  rep #32
  lda #mos16(8192)
  sta MA
  sty MB
  nop
  nop
  nop
  lda P0
  sta fstep
  lsr
  sta fv
  sep #32
  stz mos16(0x2250)
  rep #32
  lda soff              // its lower end is in the ground
  beq 3f
  sta MA
  sty MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  eor #mos16(0xffff)
  sec
  adc fbot
  sta fbot
3:
  lda ftop
  bpl 3f
  eor #mos16(0xffff)
  inc
  sta MA
  lda fstep
  sta MB
  nop
  nop
  lda P0
  clc
  adc fv
  sta fv
  stz ftop
3:
  lda fbot
  bpl 77f
  jmp .Lnomark2
77:
  cmp #mos16(92)
  bcc 1f
  lda #mos16(92)
1:
  sec
  sbc ftop
  bne 77f
  jmp .Lnomark2
77:
  bpl 77f
  jmp .Lnomark2
77:
  sta fbot              // so many lines
  lda scx
  ASR4
  sta fcol
  lda shp               // where its rows are, and whether it is mirrored; 8000: only every other line of it, 4000: one in 4
  and #mos16(0xc000)
  beq 1f
  bmi 2f
  lda #mos16(0x180)
  bra 1f
2:
  lda #mos16(0x80)
1:
  sta >ffade
  lda shp
  asl
  asl
  asl
  tax
  lda >SIZES+4, x
  and #mos16(2)
  sta fmir
  lda >SIZES+6, x       // 64, 32 and 32 bytes for the three sizes
  pha
  lda >SIZES+4, x       // bits 2 on: 4 * its part; the high byte: struct Size's low
  and #mos16(0xfc)
  tax
  lda >shape_parts, x
  sta frows
  lda >shape_parts+2, x
  sta frows+2
  lda >shape_rows, x
  sta ftab
  lda >shape_rows+2, x
  sta ftab+2
  pla
  ldy #mos16(0x3e)      // 32 rows: all counted twice, so that a line's high byte is 2 * its row; 16 rows are half as many
  sty rowbits
  ldy #mos16(0x1ff)
  clc
  ldx fstep             // up to 20 lines, 10
  cpx #mos16(410)
  bcs 2f
  asl fstep
  asl fv
  bra 1f
2:
  adc #mos16(63)
  ldy #mos16(0x1e)
  sty rowbits
  ldy #mos16(0x1ff)
  cpx #mos16(820)
  bcc 1f
  adc #mos16(31)
  ldy #mos16(0x0e)      // 8 rows: half of that again
  sty rowbits
  ldy #mos16(0x1ff)
  lsr fstep
  lsr fv
1:
  sta fshp
  sty frest
  lda ftop              // the picture's block of 8 KB in the window
  cmp #mos16(64)
  lda bm
  adc #mos16(0)
  sep #32
  sta mos16(0x2225)
  rep #32
  lda ftop
  and #mos16(63)
  sta t1
  eor #mos16(0xffff)
  sec
  adc #mos16(64)
  sta fleft
  lda t1
  xba
  lsr
  clc
  adc #mos16(0x6000)
  sta fline
  lda sw                // the multiplier keeps it
  ldx fmir
  beq 1f
  eor #mos16(0xffff)
  inc
1:
  sta MA
  lda sw                // all of it on the screen, as nearly always: a shorter way, with the addresses instead of columns
  ASR4
  sta sxa
  lda fcol
  clc
  sbc sxa
  bmi .Lline
  lda fcol
  clc
  adc sxa
  cmp #mos16(127)
  bcs .Lline
  lda fmir
  ora #mos16(0x8000)
  sta fmir
  tsx
  stx fsp
.Lfaded:                // one line, or none
  lda fv
  clc
  adc fstep
  ldx #mos16(1)
  ldy fbot
  dey
  sta t0                // not on the stack: it is in the picture now, where the last line was pushed
  lda fline
  and >ffade
  beq 1f
  stx frun
  sty fbot
  lda t0
  sta fv
  jmp .Lplayed
1:
  lda t0
  jmp .Lrowknown
.Lline:
  lda >ffade
  bne .Lfaded
  lda fv                // how many lines have this row
  ora frest
  sta t0
  lda fv
  ldx #mos16(0)
  ldy fbot
1:
  inx
  clc
  adc fstep
  dey
  beq 1f
  cpx fleft             // the window ends: the same row again
  beq 1f
  cmp t0
  bcc 1b
  beq 1b
1:
.Lrowknown:
  stx frun
  sty fbot
  ldy fv
  sta fv
  tya
  xba
  and rowbits
  clc
  adc fshp
  tay
  lda [ftab], y
  bne 77f
  jmp .Lplayed
77:
  tay
  lda [frows], y        // bytes: where it begins, and for each run its colour and where it ends, 16: half the width; 0
  xba
  and #mos16(0xff00)
  sta MB
  iny
  lda fmir
  bne 1f
  jmp 77f
1:
  bmi .Linside
  jmp .Lmirrored
.Linside:
  asl
  lda fline
  adc fcol              // no carry: asl's was set, so one is taken off
  dec
  sta fbase
  clc
  adc PH                // where the first begins, mirrored: its last pixel
  sta fxa
  lda fmir
  lsr
  lsr                   // mirrored
  bcc .Lfnext
  jmp .Lfmnext
.Lfdone:
  jmp .Lplayed
.Lfhole:
  inx
  stx fxa
.Lfnext:
  GETRUN
  beq .Lfdone
  lda fbase
  clc
  adc PH
  tax                   // its last pixel
  lda scola
  cmp #mos16(0x0101)
  beq .Lfhole
  txa
  sec
  sbc fxa
  bmi .Lfhole                // nothing
  txs
  stx fat
  inx
  stx fxa
  PUSHED .Lfnext
.Lfmdone:
  jmp .Lplayed
.Lfmhole:
  dex
  stx fxa
.Lfmnext:
  GETRUN
  beq .Lfmdone
  lda fbase
  clc
  adc PH
  tax                   // its first pixel
  lda scola
  cmp #mos16(0x0101)
  beq .Lfmhole
  stx sxa
  lda fxa
  tcs
  sta fat
  sec
  sbc sxa
  bmi .Lfmhole
  dex
  stx fxa
  PUSHED .Lfmnext
77:
  lda fcol
  clc
  adc PH
  sta fxa
.Lnextrun:
  lda [frows], y
  iny
  iny
  tax
  and #mos16(0xff00)
  sta MB
  sep #32
  txa
  sta scola             // twice
  sta scola+1
  rep #32
  beq .Lplayed
  lda fcol
  sec
  adc PH
  tax                   // its end
  lda scola
  cmp #mos16(0x0101)
  beq .Lhole
  lda fxa
  bpl 1f
  lda #mos16(0)
1:
  sta sxa
  txa
  bmi .Lhole
  cmp #mos16(129)
  bcc 1f
  lda #mos16(128)
1:
  sec
  sbc sxa
  beq .Lhole
  bcc .Lhole
  sta sptra
  stx fxa
  phy
  jsr .Lrun
  ply
  bra .Lnextrun
.Lhole:
  stx fxa
  bra .Lnextrun
.Lplayed:
  lda frun
  xba
  lsr
  clc
  adc fline
  sta fline
  lda fbot
  bne 77f
  lda fmir
  bpl 1f
  ldx fsp
  txs
1:
  rts
77:
  lda fleft
  sec
  sbc frun
  sta fleft
  bne 77f
  lda #mos16(64)
  sta fleft
  lda #mos16(0x6000)
  sta fline
  lda bm
  inc
  sep #32
  sta mos16(0x2225)
  rep #32
77:
  jmp .Lline
.Lmirrored:             // the same from the right to the left: fxa is where the run ends
  lda fcol
  sec
  adc PH
  sta fxa
.Lnextleft:
  lda [frows], y
  iny
  iny
  tax
  and #mos16(0xff00)
  sta MB
  sep #32
  txa
  sta scola
  sta scola+1
  rep #32
  bne 77f
  jmp .Lplayed
77:
  lda fcol
  clc
  adc PH
  tax                   // where it begins
  lda scola
  cmp #mos16(0x0101)
  beq 3f
  txa
  bpl 1f
  lda #mos16(0)
1:
  sta sxa
  lda fxa
  bmi 3f
  cmp #mos16(129)
  bcc 1f
  lda #mos16(128)
1:
  sec
  sbc sxa
  beq 3f
  bcc 3f
  sta sptra
  stx fxa
  phy
  jsr .Lrun
  ply
  bra .Lnextleft
3:
  stx fxa
  bra .Lnextleft

.Lrun:                  // frun lines from fline on: sptra pixels of scola from sxa on. The stack writes them
  lda sptra
  bne 77f
  rts
77:
  tsx
  stx fsp
  ldx frun
  stx fk
  lsr
  bcc 2f
  beq 4f
  eor #mos16(0xffff)
  clc
  adc #mos_ptr32_lo16(.Lpushedodd+1)
  bra 3f
2:
  eor #mos16(0xffff)
  clc
  adc #mos_ptr32_lo16(.Lpushed+1)
3:
  sta sodda
  lda sptra
  clc
  adc #mos16(128)
  sta soddb
  lda fline
  clc
  adc sxa
  clc
  adc sptra
  dec
  ldx scola
  tcs
  jmp (mos16(0x02a2))   // sodda
4:                      // one pixel
  lda sxa
  clc
  adc fline
  tax
1:
  sep #32
  lda scola
  sta mos16(0), x
  rep #32
  txa
  clc
  adc #mos16(128)
  tax
  dec fk
  bne 1b
  rts
  .rept 64
  phx
  .endr
.Lpushedodd:            // one more, half on the last
  sep #32
  pla
  rep #32
  phx
  bra .Lpushed
  .rept 64
  phx
  .endr
.Lpushed:
  tsc                   // back to where it began, and a line down
  clc
  adc soddb
  dec fk
  beq 3f
  tcs
  jmp (mos16(0x02a2))
3:
  lda fsp
  tcs
  rts

  .pushsection .text.shape_parts, "0x20000006", @progbits
shape_parts: .long ROM_SHAPES, ROM_SHAPES1_, ROM_SHAPES2_, ROM_SHAPES3_, ROM_HERE19, ROM_HERE4, ROM_HERE13, ROM_HERE23, ROM_SHAPESOVER_, ROM_SHAPESBLACK_ - 2     // tools/cutouts.py; the same in game/render.c, flat
shape_rows: .long ROM_SHAPES, ROM_SHAPES, ROM_SHAPES, ROM_SHAPES, ROM_SHAPES, ROM_SHAPES, ROM_SHAPES, ROM_SHAPES, ROM_SHAPESOVER_, ROM_SHAPES
  .popsection

// ---------------------------------------------------------------- after the list: what moves, and what was in front of it
actors_draw:
  lda acts
  bne 1f
  rts
1:
  sta aend
  stz acts
  stz ordi
.Lactor:
  ldx ordi
  lda >render_order, x
  tax
  lda >ACT(0), x
  bne 1f
  jsr mario_draw
  bra .Lcovered
1:
  cmp #mos16(4)
  bne 1f
  OBJIN
  jsr mesh_draw
  OBJOUT
  bra .Lcovered
1:
  cmp #mos16(6)                 // a heap of small ones: struct Speck
  bne 1f
  lda >ACT(28), x
  sta >speck_end
  lda >ACT(26), x
.Lspeck:
  sta >speck_at
  tax
  lda >0x413f00, x
  sta scx
  lda >0x413f02, x
  sta sbot
  lda >0x413f04, x
  sta sw
  lda >0x413f06, x
  sta sh
  lda >0x413f08, x
  sta shp
  stz soff
  OBJIN
  jsr flat
  OBJOUT
  lda >speck_at
  clc
  adc #mos16(10)
  cmp >speck_end
  bcc .Lspeck
  bra .Lcovered
1:
  lda >ACT(18), x
  sta scx
  lda >ACT(20), x
  sta sbot
  lda >ACT(22), x
  sta sw
  lda >ACT(24), x
  sta sh
  lda >ACT(26), x
  sta shp
  lda >ACT(28), x
  sta soff
  OBJIN
  jsr flat
  OBJOUT
.Lcovered:
  ldx #mos16(0)
1:
  cpx laters
  beq 4f
  lda >render_after, x
  cmp ordi
  bne 3f
  stx lati
  lda >render_later, x
  bit #mos16(1)
  bne 2f
  and #mos16(0xfffd)
  tay
  jsr polygon
  ldx lati
  bra 3f
2:
  lsr
  asl
  asl
  tay
  OBJIN
  jsr mark
  OBJOUT
  ldx lati
3:
  inx
  inx
  bra 1b
4:
  ldx ordi
  inx
  inx
  stx ordi
  cpx aend
  beq 77f
  jmp .Lactor
77:
  rts

// ---------------------------------------------------------------- a mesh. X: the actor
#define mk0   0x70      /* struct MeshDraw's first 12 words */
#define mt0   0x82
#define mvp   0x88      /* its corners */
#define mleft <0x8c
.macro MK n
  ldx <mk0+2*\n
.endm
mesh_draw:
  lda >ACT(30), x
  tax
  stx mmesh
  .set .Li, 0
  .rept 12
  lda >render_meshes+.Li, x
  sta <mk0+.Li
  .set .Li, .Li+2
  .endr
  lda >render_meshes+36, x
  sta <mvp
  lda >render_meshes+38, x
  sta <mvp+2
  lda >render_meshes+30, x
  sta mleft
  ldx #mos16((MAXVERTS+15)*8)
  ldy #mos16(0)
.Lmvertex:
  stx savex
  lda [mvp], y
  asl
  sta MA
  MK 0
  stx MB
  MK 3
  lda PH
  stx MB
  clc
  adc <mt0
  sta tx
  MK 6
  lda PH
  stx MB
  clc
  adc <mt0+2
  sta ty
  iny
  iny
  lda PH
  clc
  adc <mt0+4
  sta tz
  lda [mvp], y
  asl
  sta MA
  MK 1
  stx MB
  MK 4
  lda PH
  stx MB
  clc
  adc tx
  sta tx
  MK 7
  lda PH
  stx MB
  clc
  adc ty
  sta ty
  iny
  iny
  lda PH
  clc
  adc tz
  sta tz
  lda [mvp], y
  asl
  sta MA
  MK 2
  stx MB
  MK 5
  lda PH
  stx MB
  sec
  adc tx
  sta tx
  MK 8
  lda PH
  stx MB
  sec
  adc ty
  sta ty
  iny
  iny
  iny
  iny
  lda PH
  sec
  adc tz
  sta tz
  sty savey
  ldx savex
  jsr transformed
  txa
  clc
  adc #mos16(8)
  tax
  dec mleft
  beq 77f
  jmp .Lmvertex
77:

  ldx #mos16(66)        // its faces are like the level's polygons: other pointers, and the camera in its space
1:
  lda <0x04, x
  sta >mesh_save, x
  dex
  dex
  bpl 1b
  ldx mmesh
  .irp i, 0, 2, 4
  lda >render_meshes+24+\i, x
  sta <0x08+\i
  .endr
  lda #mos16(2*POLYS)   // nobody's
  sta polyx
  lda >render_meshes+32, x
  asl                   // 20 bytes each
  asl
  sta mfend
  asl
  asl
  clc
  adc mfend
  sta mfend
  lda >render_meshes+42, x
  sta t0
  lda >render_meshes+40, x
  .irp i, 0, 1, 2, 3, 4, 5, 6, 7
  sta <pn+3*\i
  inc
  inc
  .endr
  sta <pd
  sec
  sbc #mos16(4)         // the third corner, as in the levels
  sta <pmid
  sep #32
  lda t0
  .irp i, 0, 1, 2, 3, 4, 5, 6, 7
  sta <pn+3*\i+2
  .endr
  sta <pd+2
  sta <pmid+2
  rep #32
  ldx mmesh
  lda >render_meshes+34, x
  bne 3f
  brl 1f
3:
  .irp i, 0, 2, 4, 6, 8, 10, 12, 14, 16         // it has textures of its own: the camera's axes as they are from it, its maps
  lda mos16(TEX+\i)
  sta >mesh_axes+\i
  .endr
  lda mos16(TEX+pmaps)
  sta >mesh_axes+18
  lda mos16(TEX+pmaps+2)
  sta >mesh_axes+20
  lda mos16(TEX+tlimit)
  sta >mesh_axes+22
  cmp >render_rows+6
  bcs 2f
  lda >render_rows+6
  sta mos16(TEX+tlimit)
2:
  lda >render_ground
  sta >mesh_axes+24
  cmp >render_rows+6
  bcs 2f
  lda >render_rows+6
  sta >render_ground
2:
  lda mos16(TEX+0xd4)   // tfar
  sta >mesh_axes+26
  cmp >render_rows+8
  bcc 2f
  lda >render_rows+8
2:
  sta mos16(TEX+0xd4)
  .irp i, 0, 1, 2
  .irp j, 0, 1, 2
  lda >render_meshes+6*\i+2*\j, x
  sta MA
  lda >render_rows+2*\i
  sta MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  sta mos16(TEX+6*\i+2*\j)
  .endr
  .endr
  lda >render_meshes+40, x
  sta mos16(TEX+pmaps)
  lda >render_meshes+42, x
  sta mos16(TEX+pmaps+2)
  stz mos16(TEX+0x6e)   // lastmap
1:
  ldy #mos16(0)
1:
  cpy mfend
  beq 2f
  sty mface
  jsr polygon
  lda mface
  clc
  adc #mos16(20)
  tay
  bra 1b
2:
  ldx mmesh
  lda >render_meshes+34, x
  bne 3f
  brl 1f
3:
  .irp i, 0, 2, 4, 6, 8, 10, 12, 14, 16
  lda >mesh_axes+\i
  sta mos16(TEX+\i)
  .endr
  lda >mesh_axes+18
  sta mos16(TEX+pmaps)
  lda >mesh_axes+20
  sta mos16(TEX+pmaps+2)
  lda >mesh_axes+22
  sta mos16(TEX+tlimit)
  lda >mesh_axes+24
  sta >render_ground
  lda >mesh_axes+26
  sta mos16(TEX+0xd4)
  stz mos16(TEX+0x6e)
1:
  ldx #mos16(66)
1:
  lda >mesh_save, x
  sta <0x04, x
  dex
  dex
  bpl 1b
  rts

// ---------------------------------------------------------------- render_mesh_matrix: a mesh's corners to the camera's space: k = M * turn, t, c
#define min(n) render_mesh_in+n
.macro CAMW i, l        // the camera's word: m01 is 0 and has no place
  .if \i == 0
  lda <0x0e+\l
  .else
  lda <0x0c+6*\i+2*\l
  .endif
.endm
.macro MTURN j, l       // the turn's word j, l with the camera's three
  lda >0x400000+6*\j+2*\l, x
  sta MA
  .irp i, 0, 1, 2
  .if \i + 3 * \l != 3
  CAMW \i, \l
  sta MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  .if \l != 0
  clc
  adc <0x70+6*\i+2*\j
  .endif
  sta <0x70+6*\i+2*\j
  .endif
  .endr
.endm
.macro MCAM j, l        // hi(d, turn)
  lda >0x400000+6*\j+2*\l, x
  sta MA
  lda >min(2*\l)
  sta MB
  nop
  nop
  lda PH
.endm
.macro HALFNEG k, to
  lda >min(\k)
  cmp #mos16(0x8000)
  ror
  eor #mos16(0xffff)
  inc
  sta <\to
.endm
// the actor render_count: a mesh's middle in the world, and how large it is
.macro MIDDLE l, j, first // the mesh's middle, turned
  ldy #mos16(36+2*\j)
  lda [0x90], y
  sta MA
  lda >0x400000+6*\j+2*\l, x
  sta MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  .if \first
  clc
  adc >min(2*\l)
  .else
  clc
  adc <0x70+2*\l
  .endif
  sta <0x70+2*\l
.endm
.macro MIDPLAIN l
  ldy #mos16(36+2*\l)
  lda [0x90], y
  clc
  adc >min(2*\l)
  sta <0x70+2*\l
.endm
.globl render_mesh_middle
render_mesh_middle:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  lda >min(12)
  sta <0x90
  lda >min(14)
  sta <0x92
  lda >min(6)
  tax
  lda >min(10)
  bne 1f
  MIDPLAIN 0
  MIDPLAIN 1
  MIDPLAIN 2
  jmp .Lmiddled
1:
  cmp #mos16(1)
  beq 77f
  jmp .Lmiddlefull
77:
  MIDDLE 0, 0, 1
  MIDDLE 0, 2, 0
  MIDPLAIN 1
  MIDDLE 2, 0, 1
  MIDDLE 2, 2, 0
  jmp .Lmiddled
.Lmiddlefull:
  .irp l, 0, 1, 2
  MIDDLE \l, 0, 1
  MIDDLE \l, 1, 0
  MIDDLE \l, 2, 0
  .endr
.Lmiddled:
  lda >render_count
  asl
  asl
  asl
  asl
  asl
  tax
  .irp l, 0, 1, 2
  lda <0x70+2*\l
  sta >ACT(2+2*\l), x
  .endr
  ldy #mos16(42)
  lda [0x90], y
  sta >ACT(22), x
  sta >ACT(24), x
  lda #mos16(4)
  sta >ACT(0), x
  plb
  pld
  rtl
.globl render_mesh_matrix
render_mesh_matrix:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  .irp i, 0, 1, 2       // from the camera, twice
  lda >min(2*\i)
  sec
  sbc <0x08+2*\i
  asl
  sta >min(2*\i)
  .endr
  .irp i, 0, 1, 2       // t
  lda >min(0)
  sta MA
  CAMW \i, 0
  sta MB
  nop
  nop
  lda PH
  sta <0x82+2*\i
  .if \i
  lda >min(2)
  sta MA
  CAMW \i, 1
  sta MB
  nop
  nop
  lda PH
  clc
  adc <0x82+2*\i
  sta <0x82+2*\i
  .endif
  lda >min(4)
  sta MA
  CAMW \i, 2
  sta MB
  nop
  nop
  lda PH
  sec
  adc <0x82+2*\i
  sta <0x82+2*\i
  .endr
  lda >min(6)
  tax
  lda >min(10)
  bne 1f
  lda <0x0e
  sta <0x70
  stz <0x72
  lda <0x10
  sta <0x74
  .irp i, 0, 1, 2, 3, 4, 5
  lda <0x12+2*\i
  sta <0x76+2*\i
  .endr
  HALFNEG 0, 0x88
  HALFNEG 2, 0x8a
  HALFNEG 4, 0x8c
  jmp .Lmmdone
1:
  cmp #mos16(1)
  beq 1f
  jmp .Lmmfull
1:
  MTURN 0, 0
  MTURN 0, 2
  MTURN 2, 0
  MTURN 2, 2
  stz <0x72
  lda <0x14
  sta <0x78
  lda <0x1a
  sta <0x7e
  .irp j, 0, 2
  MCAM \j, 0
  sta <0x88+2*\j
  MCAM \j, 2
  sec
  adc <0x88+2*\j
  eor #mos16(0xffff)
  inc
  sta <0x88+2*\j
  .endr
  HALFNEG 2, 0x8a
  jmp .Lmmdone
.Lmmfull:
  .irp j, 0, 1, 2
  MTURN \j, 0
  MTURN \j, 1
  MTURN \j, 2
  MCAM \j, 0
  sta <0x88+2*\j
  MCAM \j, 1
  clc
  adc <0x88+2*\j
  sta <0x88+2*\j
  MCAM \j, 2
  sec
  adc <0x88+2*\j
  eor #mos16(0xffff)
  inc
  sta <0x88+2*\j
  .endr
.Lmmdone:
  lda >min(12)
  sta <0x90
  lda >min(14)
  sta <0x92
  lda >min(16)          // 0, or where the numbers for afar are
  tay
  lda [0x90], y
  sta <0x8e
  iny
  iny
  lda [0x90], y
  sta t0
  lda >min(8)
  tax
  lda t0
  sta >render_meshes+32, x
  ldy #mos16(6)         // has it maps of its own?
  lda [0x90], y
  and #mos16(0xff00)
  sta >render_meshes+34, x
  ldy #mos16(8)
  lda [0x90], y
  clc
  adc <0x90
  sta >render_meshes+36, x
  lda <0x92
  adc #mos16(0)
  sta >render_meshes+38, x
  iny
  iny
  lda [0x90], y
  clc
  adc <0x90
  sta >render_meshes+40, x
  lda <0x92
  adc #mos16(0)
  sta >render_meshes+42, x
  .set .Li, 0
  .rept 16
  lda <0x70+.Li
  sta >render_meshes+.Li, x
  .set .Li, .Li+2
  .endr
  plb
  pld
  rtl

// ---------------------------------------------------------------- render_place: the actor render_count, from x, y, z and w, h
.macro ROWOF x, z, to   // hi(dx) and hi(dz) with these, + 1
  lda bx0
  sta MA
  lda \x
  sta MB
  nop
  nop
  lda PH
  sta \to
  lda by0
  sta MA
  lda \z
  sta MB
  nop
  nop
  lda PH
  sec
  adc \to
  sta \to
.endm
.macro WITHY m, to
  lda bx1
  sta MA
  lda \m
  sta MB
  nop
  nop
  lda PH
  clc
  adc \to
  sta \to
.endm
.macro TOOBIG v         // half of |v| >= z
  lda \v
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  lsr
  cmp mz0
  bcs .Lnowhere_
.endm
.globl render_place
render_place:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  lda >render_count
  asl
  asl
  asl
  asl
  asl
  tax
  stx mvert
  .irp i, 0, 1, 2
  lda >ACT(2+2*\i), x
  sec
  sbc <0x08+2*\i
  asl
  .if \i == 0
  sta bx0
  .elseif \i == 1
  sta bx1
  .else
  sta by0
  .endif
  .endr
  ROWOF m00, m02, tx
  ROWOF m10, m12, ty
  ROWOF m20, m22, tz
  WITHY m11, ty
  WITHY m21, tz
  sta >ACT(16), x
  sta mz0
  bmi .Lnowhere_
  cmp #mos16(NEAR)
  bcc .Lnowhere_
  TOOBIG tx
  TOOBIG ty
  lda >ACT(22), x
  lsr
  cmp mz0
  bcs .Lnowhere_
  lda >ACT(24), x
  lsr
  cmp mz0
  bcs .Lnowhere_
  bra 2f
.Lnowhere_:
  lda tx
  sta >ACT(18), x
  lda ty
  sta >ACT(20), x
.Lnowhere2:
  lda #mos16(0xffff)
  sta >ACT(0), x
  plb
  pld
  rtl
2:
  PROJECT
  ldx mvert
  lda tpx
  sta >ACT(18), x
  sta scx
  lda tpy
  sta >ACT(20), x
  sta sbot
  sta >ACT(14), x
  lda >ACT(22), x
  sta tx
  lda >ACT(24), x
  sta ty
  lda mz0
  sta tz
  PROJECT
  ldx mvert
  lda #mos16(736)
  sec
  sbc tpy
  sta >ACT(24), x
  sta sh
  lda tpx
  sec
  sbc #mos16(1024)
  sta >ACT(22), x
  sta sw
  clc
  adc scx
  sta >ACT(10), x
  bpl 77f
  jmp .Lnowhere2
77:
  lda scx
  sec
  sbc sw
  sta >ACT(8), x
  bmi 1f
  cmp #mos16(2048)
  bcc 77f
  jmp .Lnowhere2
77:
1:
  lda sbot
  sec
  sbc sh
  sta >ACT(12), x
  bmi 1f
  cmp #mos16(1472)
  bcc 77f
  jmp .Lnowhere2
77:
1:
  lda >ACT(0), x
  cmp #mos16(2)
  bne 1f
  lda sbot
  bpl 77f
  jmp .Lnowhere2
77:
1:
  plb
  pld
  rtl

// ---------------------------------------------------------------- speck_place: a small picture, straight into the list in bank 41. The same as render_place for a flat
// picture whose size is the shape's; struct SpeckIn in game/render.c is at $a0. A: 0 if it is not on the screen
#define SPIN(n) mos16(0x00a0+n)
.globl speck_place
speck_place:
  phd
  phb
  lda #mos16(0x0200)
  tcd
  pea 0
  plb
  plb
  .irp i, 0, 1, 2
  lda SPIN(2*\i)
  sec
  sbc <0x08+2*\i
  asl
  .if \i == 0
  sta bx0
  .elseif \i == 1
  sta bx1
  .else
  sta by0
  .endif
  .endr
  ROWOF m20, m22, tz
  WITHY m21, tz
  sta mz0
  bmi .Lnospeck_
  cmp #mos16(NEAR)
  bcs 1f
.Lnospeck_:
  jmp .Lnospeck
1:
  ROWOF m00, m02, tx
  lda tx
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  lsr
  cmp mz0
  bcs .Lnospeck_
  ROWOF m10, m12, ty
  WITHY m11, ty
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  lsr
  cmp mz0
  bcs .Lnospeck_
  lda SPIN(6)
  asl
  asl
  asl
  tax
  lda SPIN(8)
  sta MA
  lda >SIZES, x
  sta MB
  nop
  nop
  lda >0x002307
  sta sw
  lda >SIZES+2, x
  sta MB
  nop
  nop
  lda >0x002307
  tay
  lda SPIN(12)
  cmp #mos16(256)
  beq 1f
  sta MA
  tya
  sta MB
  nop
  nop
  lda >0x002307
  tay
1:
  sty sh
  tya
  lsr
  cmp mz0
  bcs 3f
  lda sw
  lsr
  cmp mz0
  bcc 2f
3:
  jmp .Lnospeck
2:
  PROJECT
  lda tpx
  sta scx
  lda tpy
  sta sbot
  bpl 1f
  jmp .Lnospeck
1:
  lda sw
  sta tx
  lda sh
  sta ty
  lda mz0
  sta tz
  PROJECT
  lda #mos16(736)
  sec
  sbc tpy
  sta sh
  lda tpx
  sec
  sbc #mos16(1024)
  sta sw
  clc
  adc scx
  bpl 1f
  jmp .Lnospeck
1:
  sta tx                // the right end
  lda scx
  sec
  sbc sw
  bmi 1f
  cmp #mos16(2048)
  bcs .Lnospeck
1:
  sta ty                // the left one
  lda sbot
  sec
  sbc sh
  bmi 1f
  cmp #mos16(1472)
  bcs .Lnospeck
1:
  sec                   // the heap's box, signed
  sbc >render_heap+4
  bpl 1f
  clc
  adc >render_heap+4
  sta >render_heap+4
1:
  lda ty
  sec
  sbc >render_heap
  bpl 1f
  lda ty
  sta >render_heap
1:
  lda tx                // neither is less than 0
  cmp >render_heap+2
  bmi 1f
  sta >render_heap+2
1:
  lda sbot
  cmp >render_heap+6
  bmi 1f
  sta >render_heap+6
1:
  ldx SPIN(10)
  lda scx
  sta >0x410000, x
  lda sbot
  sta >0x410002, x
  lda sw
  sta >0x410004, x
  lda sh
  sta >0x410006, x
  lda SPIN(6)
  ora SPIN(14)
  sta >0x410008, x
  plb
  pld
  lda #mos16(1)
  rtl
.Lnospeck:
  plb
  pld
  lda #mos16(0)
  rtl
