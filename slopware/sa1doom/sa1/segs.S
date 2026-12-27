// R_RenderSegLoop: a wall's columns. The direct page is at $0300 meanwhile, where C has put the
// fields of segloop_t (sa1.h); the window at $6000 shows the view, and the stack pointer goes
// there to draw.
#define MA   0x002251
#define MB   0x002253
#define P0   0x002306
#define P1   0x002308
#define BMAP 0x002225
#define ROWS 128        // of a wall in one piece: more than its texture has are drawn in two
// The list of columns the SNES draws, snes/main.s: 12 bytes each, downwards in bank $41. protocol.h
#define LIST_N    <0xd2
#define LIST_DONE <0xd4
#define LIST_P    <0xd6
#ifndef BACKLOG
#define BACKLOG 52
#endif
#define LIST_END  0x000116
#define LIN       <0xd8      // what makes an address in bank $41 of one in the window,
#define CENTER 72
#define HEIGHT 144     // and the bytes from one column to the next

#define x_        <0x00
#define stop      <0x02
#define scale     <0x04
#define scalestep <0x08
#define top       <0x0c
#define topstep   <0x10
#define bot       <0x14
#define botstep   <0x18
#define high      <0x1c
#define highstep  <0x20
#define low       <0x24
#define lowstep   <0x28
#define markceil  <0x2c
#define markfloor <0x2e
#define textured  <0x30
#define hasmid    <0x32
#define hastop    <0x34
#define hasbot    <0x36
#define masked    <0x38
#define ceilcolor <0x3a
#define floorcolor <0x3c
#define angle     <0x3e
#define distance  <0x40
#define offset    <0x42
#define texmid    0x44
#define textop    0x4e
#define texbot    0x58
#define colormap  <0x62
#define ceilclip  <0x66
#define floorclip <0x68
#define solid     <0x6a
#define maskedcol <0x6c
#define block     <0x6e
#define didsolid  <0x70
// this file's
#define yl        <0x80
#define yh        <0x82
#define cc        <0x84
#define fc        <0x86
#define y0        <0x88
#define y1        <0x8a
#define texcol    <0x8c
#define step      <0x8e
#define up        <0x90
#define base      <0x92
#define sp_       <0x94
#define source    <0x96
#define tanp      <0x9a
#define tmp       <0x9e
#define rows      <0x78     // count, in the high byte

// N set if A < the operand, both signed
.macro LESS b
  sec
  sbc \b
  bvc 90f
  eor #mos16(32768)
90:
.endm

.macro STEP32 v, by
  clc
  lda \v
  adc \by
  sta \v
  lda \v+2
  adc \by+2
  sta \v+2
.endm

// In the loops below: C is the column's ceilclip + 1, F its floorclip, L the wall's first row and H
// its last + 1, all of them clipped; Y is the column. As long as F is above 0, unsigned comparisons
// do. The stack pointer goes from one run of pixels to the next, and back only for calls.
#define L     <0x80
#define H     <0x82
#define C     <0x84
#define F     <0x86
#define base1 <0x72     // base - 1
#define real  <0x74     // the stack pointer
#define drawn <0x76     // texcol and step are this column's
#define count <0x78
#define bottom <0x7a    // the last row of a wall's part + 1
#define rettop <0x9a
#define retbot <0x9c
// while a run is drawn
#define n0     <0xe0
#define n1     <0xe2
#define l0     <0xe4
#define l1     <0xe6
#define fr     <0xe8    // the lowest pixel's place in the texture
// .Lquick
#define qstep  <0xea
#define qlast  <0xec    // the topmost pixel's place
#define qlo    <0xee    // the first row that is needed
#define qrow   <0xf0    // the lowest pixel's row in TEXELS
#define qd1    <0xf2    // the steps, by turns, in rows * 256
#define qd2    <0xfa
#define qops   0xf4     // one, the other, and the first again: words from the odd places on are the high byte of one and the low byte of the other
#define QOP0   0x03f7
#define QOP1   0x03f5
#define qfirst <0xfc
#define qrows  <0xfe
#define TEXELS 0x0400   // in I-RAM: 256 bytes below the stack, which needs 360
// the smallest step for .Lruns
#ifdef NOCLOSE
#define CLOSEST 86
#else
#define CLOSEST 6
#endif
#define LIGHTS 0xd000   // the light tables in bank 0's ROM: tools/mkrom.py
#define COLORMAPS 0x6880
#define LASTOF 0x000500 // in I-RAM: LIST_N after each column's last entry
#ifndef WALLMIN         // rows from which on a wall's run is worth the SNES's time
#define WALLMIN 3
#endif
#ifndef POSTMIN         // and a post's
#define POSTMIN 0
#endif
#ifndef BEHIND
#define BEHIND 90
#endif
#ifndef QUICK
#define QUICK 10
#define QUICKALL 24
#endif

// X / 2 pixels of the color \color from row \last - 1 up; X = 2 * count > 0, carry clear
.macro FLAT color, last
#ifdef NOPIX
  jmp .Lback\@
#endif
  lda \last
  adc base1
  tcs
  lda \color
  jmp (.Lpairs\@, x)
.subsection 1
.Lodd\@:
  sep #32
  pha
  rep #32
  jmp (.Lrest\@, x)
.Lpairs\@:
.set left, 0
.rept HEIGHT / 2 + 1
  .short .Lend\@ - left
  .short .Lodd\@
  .set left, left + 1
.endr
.Lrest\@:
.set left, 0
.rept HEIGHT / 2
  .short .Lend\@ - left
  .short .Lend\@ - left
  .set left, left + 1
.endr
.rept HEIGHT / 2
  pha
.endr
.Lend\@:
  jmp .Lback\@
.subsection 0
.Lback\@:
.endm

// A column's clips and the wall's rows
.macro ROWSOF
  lda (floorclip), y
  inc
  and #mos16(255)
  cmp #mos16(2)
  bcs 1f
  jmp .Lslow
1:
  dec
  sta F
  lda (ceilclip), y
  inc
  and #mos16(255)
  sta C
  lda bot+2
  bmi 1f
  cmp F
  bcs 2f
1:
  inc
  bra 3f
2:
  lda F
3:
  sta H
  lda top+2
  inc
  bmi 1f
  cmp C
  bcs 2f
1:
  lda C
2:
  sta L
.endm

.macro PLANES
  lda markceil
  beq .Lnoceil\@
  dec
  bne .Lsky\@
  lda L
  cmp F
  bcc 1f
  lda F
1:
  tax
  sec
  sbc C
  stx C
  beq .Lnoceil\@
  bmi .Lnoceil\@
  asl
  tax
  FLAT ceilcolor, C
  bra .Lnoceil\@
.Lsky\@:
  lda real
  tcs
  jsr .Lskyrun
.Lnoceil\@:
  lda markfloor
  beq .Lnofloor\@
  lda H
  bmi 1f
  cmp C
  bcs 2f
1:
  lda C
2:
  sta tmp
  lda F
  sec
  sbc tmp
  beq .Lflat0\@
  bmi .Lflat0\@
  asl
  tax
  FLAT floorcolor, F
.Lflat0\@:
  lda tmp
  sta F
.Lnofloor\@:
.endm

// The column's place in the texture and its step
.macro PLACE mult, keep   // mult: begins to multiply the row before bottom by step; keep: so that step is not lost
  tya
  asl
  tax
  lda >xtoviewangleTable, x
  clc
  adc angle
  lsr
  and #mos16(65532)     // >> 3 << 2
  tax
  lda distance          // offset - (distance * tangent >> 16)
  sta >MA
  lda >finetangentTable+2, x
  sta >MB
  lda >finetangentTable, x
  tax
  lda >P0
  sta tmp
  txa
  sta >MB
  bpl 1f                // the low half is unsigned
  lda tmp
  clc
  adc distance
  bra 2f
1:
  lda tmp
2:
  clc
  adc >P1
  eor #mos16(65535)
  sec
  adc offset
  sta texcol
.if \mult
  lda bottom
  sec
  sbc #mos16(CENTER+1)
  sta >MA
.endif
  STEPOF \mult, \keep
.endm

// step = 0xFFFFFFFF / scale >> 7, its low 16 bits: a table below scale 1.0 (tools/mkrom.py). Above,
// with the highest 16 bits of scale, it is 0xFFFFFFFF / n >> 7 - z for n = scale << z from 32768 on,
// which another table has.
#define STEPS 0xfa0000
.macro RECIP            // the low 16 bits of 0xFFFFFFFF / A; the next one is 1
  dec                   // for 32768 this is the last one in the table
  asl
  tax
  lda >recip, x
  dec
.endm
.macro STEPOF mult, keep
  lda scale+2
  beq .Lsimple\@
  jmp .Lbig\@
.Lsimple\@:
  lda scale
  asl
  tax
  bcs .Lupper\@
  lda >STEPS, x
  bra .Lhave\@
.Lupper\@:
  lda >STEPS+65536, x
.Lhave\@:
.if \mult
  sta >MB
.endif
.if \keep
  sta step
.endif
  eor #mos16(65535)
  inc
  sta up
.subsection 1
.Lbig\@:
  lsr
  bne .Lbigger\@
  lda scale
  ror
  RECIP
  xba
  and #mos16(255)
  ora #mos16(256)
  jmp .Lhave\@
.Lbigger\@:
  ldx real
  txs
  jsr .Lbiggest
  jmp .Lhave\@
.subsection 0
.endm

// A rows, more than 0, of the texture at \tex, up from the row before bottom. They go to the SNES's
// list, and on at \to with Y the column still, or if not, to \ret on the stack, where Y is lost.
// \given: 1 if PLACE has just begun to multiply the lowest row by step
.macro WALL tex, ret, to, given
#ifdef NOPIX
  jmp \to
#endif
  xba
  sta rows
  lda texcol
  and <\tex+4
  ldx <\tex+6
  beq 2f
1:
  lsr
  dex
  bne 1b
2:
  xba                   // << 7
  lsr
  clc
  adc <\tex
  sta source
  lda <\tex+2
  adc rows
  sta source+2          // the bank, and how many rows
.if \given == 0
  lda bottom            // the lowest pixel's row in the texture
  sec
  sbc #mos16(CENTER+1)
  sta >MA
  lda step
  sta >MB
  nop
.endif
  clc
  lda <\tex+8
  adc >P0
  sta fr
  lda rows
  cmp #mos16((ROWS+1) * 256)
  bcc .Lwhole\@
  jmp .Lsplitted\@
.subsection 1
.Lsplitted\@:
  lda real
  tcs
  sty x_
  jsr .Llowwall
  ldy x_
  lda rows
  jmp .Lwhole\@
.subsection 0
.Lwhole\@:               // is it worth it, and is there room?
  cmp #mos16(WALLMIN * 256)
  bcc 1f
  lda LIST_N           // and is the SNES not too far behind?
  sec
  sbc LIST_DONE
  cmp #mos16(BACKLOG)
  bcs 1f
  lda LIST_P
  cmp >LIST_END
  bne .Llist\@
1:
  sty x_
  lda \ret
  sta sp_
  lda base1
  clc
  adc bottom
  sta l0
  lda real
  sta l1
  lda rows
  jmp .Lquick
.Llist\@:
  sec
  sbc #mos16(12)
  tax
  sta LIST_P
  lda source+2
  sta >0x41000a, x
  lda source
  sta >0x410008, x
  lda up
  sta >0x410006, x
  lda fr
  sta >0x410004, x
  lda colormap
  sta >0x410002, x
  lda base1
  clc
  adc bottom
  adc LIN
  sta >0x410000, x
  tya
  asl
  tax
  lda LIST_N
  inc
  sta >LASTOF, x
  sta LIST_N
  jmp \to
.endm

.section .text.sa1_segs,"0x20000006",@progbits
.globl sa1_segs
sa1_segs:
  phd
  lda #mos16(768)
  tcd
  jsr .Lcolumnat
  dec
  sta base1             // the column's top in the window
  ldy x_
  stz didsolid
  lda top               // rows up from top are from (top - 1 >> 16) + 1 on
  bne 1f
  dec top+2
1:
  dec top
  lda low
  bne 1f
  dec low+2
1:
  dec low
  lda hasmid
  bne 2f
  lda hastop
  bne 1f
  lda hasbot
  bne .Lonlybot
  jmp .Ltwo00
.Lonlybot:
  jmp .Ltwo01
1:
  lda hasbot
  bne 1f
  jmp .Ltwo10
1:
  jmp .Ltwo11
2:
  tsc                   // as if there were two
  dec
  dec
  sta retbot
  sty high              // the first column; there is no upper texture
  pea mos16(0)
  pea mos16(.Lmiddrawn-1)
  tsc
  sta rettop
  sta real

// One-sided walls
.Lone:
  ROWSOF
  PLANES
  lda H
  sta bottom
  bmi 1f
  sec
  sbc L
  beq 1f
  bpl 2f
1:
  jmp .Lonedone
2:
  sta drawn
  PLACE 1, 0
  lda drawn
  WALL texmid, rettop, .Lonedone, 1
.Lmiddrawn:
  ldy x_
.Lonedone:
.Lonenext:
  iny
  cpy stop
  bcc 1f
  tya                   // nothing is to be seen behind any of them
  sec
  sbc high
  ldy high
  lsr
  bcc 2f
  sep #32
  lda #255
  sta (floorclip), y
  lda #HEIGHT
  sta (ceilclip), y
  rep #32
  iny
  cpy stop
  bcs 3f
2:
  lda #mos16(65535)
  sta (floorclip), y
  lda #mos16(HEIGHT * 257)
  sta (ceilclip), y
  iny
  iny
  cpy stop
  bcc 2b
3:
  jmp .Ldone
1:
  STEP32 scale, scalestep
  STEP32 top, topstep
  STEP32 bot, botstep
  lda base1
  clc
  adc #mos16(HEIGHT)
  sta base1
  jmp .Lone

// Others: with an upper texture or not, and a lower one. drawn: the column's place in the
// texture is known, if there may be two of them.
.macro TWOSIDED upper, lower
.Ltwo\upper\lower:
  pea mos16(.Lbotdrawn\upper\lower-1)      // where runs of pixels return to
  tsc
  sta retbot
  pea mos16(.Ltopdrawn\upper\lower-1)
  tsc
  sta rettop
  sta real
.Lcolumn\upper\lower:
  ROWSOF
  PLANES
.if \upper & \lower
  stz drawn
.endif
.if \upper
  ldx high+2
  STEP32 high, highstep
  txa
  bmi 2f
  inc
  cmp F
  bcc 1f
  lda F
1:
  cmp L
  beq 2f
  bcs 3f
2:
  jmp .Lceilonlyx\upper\lower
3:
  sta C
  sta bottom
  PLACE 1, \lower
.if \lower
  inc drawn
.endif
  lda C
  sec
  sbc L
  WALL textop, rettop, .Lbottomx\upper\lower, 1
.Ltopdrawn\upper\lower:
  ldy x_
  bra .Lbottomx\upper\lower
.else
.Ltopdrawn\upper\lower:
  lda markceil
  beq .Lbottomx\upper\lower
.endif
.Lceilonlyx\upper\lower:
  lda L
  sta C
.Lbottomx\upper\lower:
.if \lower
  lda low+2
  inc
  tax
  STEP32 low, lowstep
  txa
  bmi 1f
  cmp C
  bcs 2f
1:
  lda C
2:
  sta tmp
  lda H
  bmi 1f
  sec
  sbc tmp
  beq 1f
  bpl 2f
1:
  jmp .Lflooronlyx\upper\lower
2:
  sta count
  lda tmp
  sta F
  lda H
  sta bottom
.if \upper
  lda drawn
  beq .Lplacebotx\upper\lower
  jmp .Lhavebotx\upper\lower
.endif
.Lplacebotx\upper\lower:
.if \upper
  PLACE 0, 1
  inc drawn
.else
  PLACE 1, 0
.endif
.Lhavebotx\upper\lower:
  lda count
.if \upper
  WALL texbot, retbot, .Lsolidx\upper\lower, 0
.else
  WALL texbot, retbot, .Lsolidx\upper\lower, 1
.endif
.Lbotdrawn\upper\lower:
  ldy x_
  bra .Lsolidx\upper\lower
.else
.Lbotdrawn\upper\lower:
  lda markfloor
  beq .Lsolidx\upper\lower
.endif
.Lflooronlyx\upper\lower:
  lda H
  sta F
.Lsolidx\upper\lower:
  lda F                 // nothing left?
  bmi 1f
  cmp C
  beq 1f
  bcs 2f
1:
  lda markceil
  ora markfloor
  beq 2f
  sep #32
  lda #1
  sta (solid), y
  rep #32
  inc didsolid
2:
  lda masked
  bne 1f
  jmp .Lstorex\upper\lower
1:
.if \upper & \lower
  lda drawn
  beq .Lplacemaskedx\upper\lower
  jmp .Lhavemaskedx\upper\lower
.endif
.Lplacemaskedx\upper\lower:
  PLACE 0, 0
.Lhavemaskedx\upper\lower:
  lda texcol
  and #mos16(127)       // never NOCOLUMN
  sep #32
  sta (maskedcol), y
  rep #32
.Lstorex\upper\lower:
  sep #32
  lda F
  sta (floorclip), y
  lda C
  dec
  sta (ceilclip), y
  rep #32
.Ltwonextx\upper\lower:
  iny
  cpy stop
  bcc 1f
  jmp .Ldone
1:
.if \upper | \lower
  STEP32 scale, scalestep
.else
  lda textured
  beq 1f
  STEP32 scale, scalestep
1:
.endif
  STEP32 top, topstep
  STEP32 bot, botstep
  lda base1
  clc
  adc #mos16(HEIGHT)
  sta base1
  jmp .Lcolumn\upper\lower
.endm
  TWOSIDED 0, 0
  TWOSIDED 0, 1
  TWOSIDED 1, 0
  TWOSIDED 1, 1

.Ldone:
  sty x_
  sep #32
  lda #3
  sta >BMAP
  rep #32
  lda retbot            // past the places to return to
  clc
  adc #mos16(2)
  tcs
  pld
  rtl

// The sky from C to where the ceiling ends
.Lskyrun:
  sty x_
  lda L
  cmp F
  bcc 1f
  lda F
1:
  tax
  sec
  sbc C
  beq 1f
  bmi 1f
  lda C
  sta y0
  stx C
  dex
  stx y1
  jsr .Lcallsky
  ldy x_
  rts
1:
  stx C
  rts

// step for one from 2 on; A is half its whole part, the carry flag the rest of it
.Lbiggest:
  sta tmp
  lda scale
  ror
  sta y0
  ldx #mos16(0)
1:
  inx
  lsr tmp
  ror y0
  lda tmp
  bne 1b
  stx y1
  lda y0
  RECIP
  xba
  and #mos16(255)
  ora #mos16(256)
  ldx y1
2:
  lsr
  dex
  bne 2b
  rts

// A column whose floorclip is at the top: as Doom has it
.Lslow:
  lda real
  tcs
  sty x_
  lda base1
  inc
  sta base
.Lslowcolumn:
  ldy x_
  lda bot+2
  sta yh
  lda top+2
  inc
  sta yl
  lda (ceilclip), y
  and #mos16(255)
  inc
  and #mos16(255)
  dec
  sta cc
  lda (floorclip), y
  and #mos16(255)
  inc
  and #mos16(255)
  dec
  sta fc

  lda cc                // yl <= cc: yl = cc + 1
  LESS yl
  bmi 1f
  lda cc
  inc
  sta yl
1:
  lda markceil
  beq .Lnoceil
  lda yl
  dec
  sta y1
  LESS fc
  bmi 1f
  lda fc
  dec
  sta y1
1:
  lda cc
  inc
  sta y0
  lda y1
  sta cc
  sec
  sbc y0
  bmi .Lnoceil
  inc
  tax
  lda markceil
  lsr
  bcc .Lsky
  lda ceilcolor
  jsr .Lflat
  bra .Lnoceil
.Lsky:
  jsr .Lcallsky
.Lnoceil:

  lda yh                // yh >= fc: yh = fc - 1
  LESS fc
  bmi 1f
  lda fc
  dec
  sta yh
1:
  lda markfloor
  beq .Lnofloor
  lda fc
  dec
  sta y1
  lda yh
  LESS cc
  bmi 1f
  lda yh
  bra 2f
1:
  lda cc
2:
  inc
  sta fc
  sta y0
  lda y1
  sec
  sbc y0
  bmi .Lnofloor
  inc
  tax
  lda floorcolor
  jsr .Lflat
.Lnofloor:

  lda textured
  bne 1f
  jmp .Lplain
1:
  lda x_
  asl
  tax
  lda >xtoviewangleTable, x
  clc
  adc angle
  lsr
  and #mos16(65532)     // >> 3 << 2
  tax
  lda distance          // offset - (distance * tangent >> 16)
  sta >MA
  lda >finetangentTable+2, x
  sta >MB
  lda >finetangentTable, x
  tay
  lda >P0
  sta tmp
  tya
  sta >MB
  bpl 1f                // the low half is unsigned
  lda tmp
  clc
  adc distance
  sta tmp
1:
  clc
  lda tmp
  adc >P1
  eor #mos16(65535)
  sec
  adc offset
  sta texcol
  lda scale
  ldx scale+2
  jsl FixedReciprocal
  asl                   // >> 7
  xba
  and #mos16(255)
  sta step
  txa
  rol
  xba
  and #mos16(65280)
  ora step
  sta step
  eor #mos16(65535)
  inc
  sta up
.Lplain:

  lda hasmid
  beq .Ltwosided
  lda yl
  sta y0
  lda yh
  sta y1
  ldx #mos16(texmid)
  jsr .Lwall
  lda #mos16(HEIGHT)
  sta cc
  lda #mos16(65535)
  sta fc
  jmp .Lstep

.Ltwosided:
  lda hastop
  beq .Lnotop
  lda high+2
  sta y1
  STEP32 high, highstep
  lda y1
  LESS fc
  bmi 1f
  lda fc
  dec
  sta y1
1:
  lda y1
  LESS yl
  bmi .Lceilonly
  lda yl
  sta y0
  lda y1
  sta cc
  ldx #mos16(textop)
  jsr .Lwall
  bra .Lbottom
.Lnotop:
  lda markceil
  beq .Lbottom
.Lceilonly:
  lda yl
  dec
  sta cc
.Lbottom:
  lda hasbot
  beq .Lnobottom
  lda low+2
  inc
  sta y0
  STEP32 low, lowstep
  lda cc                // y0 <= cc: y0 = cc + 1
  LESS y0
  bmi 1f
  lda cc
  inc
  sta y0
1:
  lda yh
  LESS y0
  bmi .Lflooronly
  lda yh
  sta y1
  lda y0
  sta fc
  ldx #mos16(texbot)
  jsr .Lwall
  bra .Lsolid
.Lnobottom:
  lda markfloor
  beq .Lsolid
.Lflooronly:
  lda yh
  inc
  sta fc
.Lsolid:
  lda markceil
  ora markfloor
  beq 1f
  lda cc                // fc <= cc + 1
  inc
  LESS fc
  bmi 1f
  ldy x_
  sep #32
  lda #1
  sta (solid), y
  rep #32
  inc didsolid
1:
  lda masked
  beq .Lstep
  ldy x_
  lda texcol
  and #mos16(127)       // never NOCOLUMN
  sep #32
  sta (maskedcol), y
  rep #32

.Lstep:
  ldy x_
  sep #32
  lda fc
  sta (floorclip), y
  lda cc
  sta (ceilclip), y
  rep #32
  lda hasmid
  beq 1f
  jmp .Lonenext
1:
  lda hastop
  bne 2f
  lda hasbot
  bne 1f
  jmp .Ltwonextx00
1:
  jmp .Ltwonextx01
2:
  lda hasbot
  bne 1f
  jmp .Ltwonextx10
1:
  jmp .Ltwonextx11

// void sa1_sky(uint16_t x, uint16_t yl, uint16_t yh)
.Lcallsky:
#ifdef NOPIX
  rts
#endif
  phb
  sep #32
  lda #3
  sta >BMAP
  rep #32
  lda x_
  ldx y0
  ldy y1
  phd
  pea 0
  pld
  jsl sa1_sky
  pld
  lda block
  sep #32
  sta >BMAP
  rep #32
  plb
  lda mos16(fixedcolormap)      // R_DrawSky leaves its colormap to the rest of the wall
  ora mos16(fixedcolormap+2)
  bne 1f
  lda mos16(fullcolormap)
  sta colormap
  lda mos16(fullcolormap+2)
  sta colormap+2
1:
  rts

// The window at column x_ of the view whose first block is in block: A is its top's address
.Lcolumnat:
  lda block
  and #mos16(7)
  xba
  asl
  asl
  asl
  asl
  asl
  sec
  sbc #mos16(0x6000)
  sta LIN
  lda x_                // * HEIGHT
  asl
  asl
  asl
  asl
  sta tmp
  asl
  asl
  asl
  adc tmp
  adc #mos16(0x6000)
  pha
  jsr .Lhighin
  pla
  rts

.Lhighin:
  lda block
  sep #32
  sta >BMAP
  rep #32
  rts


// The lowest rows of a wall's run of more than ROWS: 16 at most. What is left of it is in rows, bottom, fr and source
.Llowwall:
  lda rows
  xba
  sta n0
  sec
  sbc #mos16(ROWS)
  sta n1
  lda base1
  clc
  adc bottom
  sta l0
  pea mos16(.Llowdrawn-1)
  tsc
  sta sp_
  lda n1
  asl
  tax
  lda up                // less than a texel a pixel, as mostly?
  cmp #mos16(65536-511)
  bcs .Lstrip
  lda l0
  tcs
  lda fr
  clc
  jmp (.Lentries, x)
.Llowdrawn:
  jsr .Lfurther
  lda n0
  xba
  sta rows
  lda source+2
  and #mos16(255)
  ora rows
  sta source+2
  lda bottom
  sec
  sbc n1
  sta bottom
  rts

// X / 2 = n1 pixels, 16 at most, of which several may be of one texel. A is the fraction << 7 (below it is the first
// row, which does no harm), Y the row and X the color.
#define wstep <0xea     // step << 7
#define wfrac <0xfc
#define wrow  <0xf0
.Lstrip:
  eor #mos16(65535)
  inc
  xba
  lsr
  bcc 1f
  ora #mos16(32768)
1:
  sta wstep
  lda l0
  tcs
  lda fr
  xba
  lsr
  bcc 1f
  ora #mos16(32768)
1:
  sta wfrac
  and #mos16(127)
  tay
  sep #16
  jmp (.Lstripat, x)
.Lstripat:
  .short 0
.set left, 1
.rept 16
  .short .Lstripend - 1 - 13 - (left - 1) * 25
  .set left, left + 1
.endr
.set left, 16
.rept 16
.if left < 16
  phx
  sbc wstep             // the carry is set
  bcs 2f
  sta wfrac
  dey
  bpl 1f
  ldy #127
1:
.endif
  lda [source], y       // a byte too many
  sty wrow
  tay
  lda [colormap], y
  tax
  ldy wrow
  lda wfrac
  sec
2:
  .set left, left - 1
.endr
  phx
.Lstripend:
  rep #16
  lda sp_
  tcs
  rts

// fr and n0 after n1 pixels
.Lfurther:
  lda n1
  sta >MA
  lda up
  sta >MB
  clc
  lda fr
  nop
  adc >P0
  sta fr
  lda n0
  sec
  sbc n1
  sta n0
  rts

// X pixels of the color A up from y1
.Lflat:
#ifdef NOPIX
  rts
#endif
  sta l1
  stx n0
  lda y1
  clc
  adc base
  tax
  tsc
  sta sp_
  txs
  lda n0
  and #mos16(65534)
  tax
  lda n0
  lsr
  lda l1
  bcc 1f
  sep #32
  pha
  rep #32
1:
  jmp (.Lpairs, x)
.Lpairs:
.set left, HEIGHT / 2
.rept HEIGHT / 2 + 1
  .short .Lpush + left
  .set left, left - 1
.endr
.Lpush:
.rept HEIGHT / 2
  pha
.endr
  lda sp_
  tcs
  rts

.Lwallout:
  rts
// The texture at X from y1 up to y0
.Lwall:
#ifdef NOPIX
  rts
#endif
  lda y1
  sec
  sbc y0
  bmi .Lwallout
  inc
  asl
  pha
  lda texcol
  and <0x04, x
  ldy <0x06, x
  beq 2f
1:
  lsr
  dey
  bne 1b
2:
  xba                   // << 7
  lsr
  clc
  adc <0x00, x
  sta source
  lda <0x02, x
  adc #mos16(0)
  sta source+2
  lda y1                // the lowest pixel's row in the texture
  sec
  sbc #mos16(CENTER)
  sta >MA
  lda step
  sta >MB
  clc
  lda <0x08, x
  plx
  adc >P0
  tay
.Lpixels:               // X / 2 pixels up from y1, the lowest at row Y
#ifdef NOPIX
  rts
#endif
  txa
  beq .Lwallout
  lsr
  sta n0
  sty fr
  sec
  sbc #mos16(ROWS)
  beq 1f
  bmi 1f
  sta n1                // more than its texture has: the lowest ones first
  lda y1
  clc
  adc base
  sta l0
  jsr .Lbehind
  bcs 2f
  lda l0
  adc LIN
  jsr .Lentry
  bra 3f
2:
  jsr .Ldirect
3:
  lda y1
  sec
  sbc n1
  sta y1
  jsr .Lfurther
1:
  lda n0
  sta n1
  lda y1
  clc
  adc base
  sta l0
  jsr .Lbehind
  bcs .Ldirect
  lda l0
  adc LIN
  jmp .Lentry
.Ldirect:               // n1 pixels up from l0
  pea mos16(.Lentered - 1)
  tsc
  sta sp_
  sta l1
  lda source+2
  and #mos16(255)
  sta source+2
  lda n1
  xba
  jmp .Lquick
.Lbehind:               // sets the carry if the SNES is too far behind
#if POSTMIN
  lda n1                // or if it is too few pixels for it
  cmp #mos16(POSTMIN)
  bcc 3f
#endif
  lda LIST_N
  sec
  sbc LIST_DONE
  cmp #mos16(BEHIND)
  bcc 1f
3:
  lda x_                // and past what it has for this column, which is behind?
  asl
  tax
2:
  lda LIST_DONE           // the SNES may be writing it
  cmp LIST_DONE
  bne 2b
  sec
  sbc >LASTOF, x
  bpl 1f
  clc
1:
.Lentered:
  rts
// n1 pixels for the SNES, the lowest at A in bank $41 and at fr in the texture
.Lentry:
#ifdef NOPIX
  rts
#endif
  sta l0
  lda LIST_P
  bit #mos16(255)       // another quarter of the list: are its 64 entries free?
  bne 2f
1:
  lda LIST_DONE           // the SNES may be writing it
  cmp LIST_DONE
  bne 1b
  sbc LIST_N           // the carry is set
  cmp #mos16(65536-192)
  bcs 3f
  cmp #mos16(0)         // none left at all
  bne 1b
3:
  lda LIST_P
  cmp >LIST_END
  bne 2f
  clc
  adc #mos16(256*12)
2:
  sec
  sbc #mos16(12)
  tax
  sta LIST_P
  lda n1
  sep #32
  sta source+3
  rep #32
  lda source+2
  sta >0x41000a, x
  lda source
  sta >0x410008, x
  lda up
  sta >0x410006, x
  lda fr
  sta >0x410004, x
  lda colormap
  sta >0x410002, x
  lda l0
  sta >0x410000, x
  lda x_
  asl
  tax
  lda LIST_N
  inc
  sta >LASTOF, x
  sta LIST_N
  rts
.Lunquick:
  lda qrows
  xba
  asl
  tax
  lda l0
  tcs
  lda fr
  clc
  jmp (.Lentries, x)

// A run of a wall, as .Lentries has it, by way of a copy of its texels in I-RAM. In the loop A is a
// row of these and in its high byte the fraction, which is one step ahead: what it borrows, the next
// subtraction takes from the row. A step has 9 bits of fraction; two by turns make up for the lowest.
.macro COPY             // A rows, more than 0, from row X on to TEXELS + Y; they are in the high byte of Y
  sta >0x002238
  txa
  clc
  adc source
  sta >0x002232         // the carry stays
  sep #32
  lda #32
  sta >0x00220b         // not done yet
  lda source+2
  adc #0
  rep #32
  and #mos16(255)
  sta qlo
  tya
  ora qlo
  sta >0x002234         // the bank, and where to
  lda #mos16(TEXELS / 256)
  sta >0x002236         // go
91:
  lda >0x002301
  and #mos16(32)
  beq 91b
.endm
.Lquick:                // A: the rows, in the high byte. l0: the lowest one's place, l1: a stack
  sta qrows
  cmp #mos16(QUICK * 256)
  bcc .Lunquick
  xba
  dec
  sta >MA
  lda up
  eor #mos16(65535)
  inc
  bmi .Lunquick
  sta qstep
  sta >MB
  lda fr
  sec
  nop
  sbc >P0
  sta qlast
  lda #mos16(0)
  sbc >P1
  bne 3f
  jmp .Lstraight
3:
  inc
  beq 3f
  jmp .Lunquick         // more than once around: here the row would wrap, and its borrow go to the fraction
3:
#ifndef NOAROUND
  lda qstep
  cmp #mos16(513)
  bcs 3f
  cmp #mos16(CLOSEST)
  bcc 3f
  jmp .Laround
3:
#endif
  lda qlast             // rows 0 to 127, and again from 128 on
  xba
  lsr
  and #mos16(127)
  tax
  xba
  tay
  txa
  eor #mos16(127)
  inc                   // 128 - A
  COPY
  lda fr
  xba
  lsr
  and #mos16(127)
  tay
  ora #mos16(128)
  sta qrow
  tya
  inc
  ldx #mos16(0)
  ldy #mos16(128 * 256)
  COPY
  bra .Lcopied
.Lstraight:
  lda qstep
  cmp #mos16(513)
  bcs 1f
  cmp #mos16(CLOSEST)
  bcc 1f
  jmp .Lruns
1:
  lda fr
  xba
  lsr
  and #mos16(127)
  sta qrow
  lda qlast
  xba
  lsr
  and #mos16(127)
  sta qlo
  lda qrow              // COPY from row qlo on to the same place, a byte at a time
  sec
  sbc qlo
  inc
  sta >0x002238
  lda qlo
  clc
  adc source
  sta >0x002232         // the carry stays
  sep #32
  lda #32
  sta >0x00220b         // not done yet
  lda source+2
  adc #0
  sta >0x002234
  lda qlo
  sta >0x002235
  lda #TEXELS / 256
  sta >0x002236         // go
1:
  lda >0x002301
  and #32
  beq 1b
  rep #32
.Lcopied:                // the two steps by turns: (the step + 1 if the fraction's lowest bit is set) / 2, and the rest
  lda qrows
  xba
  asl
  tax                   // 256 for 128 rows: 0
  and #mos16(2)
  bne 1f                // an odd number: the first of the steps is QOP0
  lda fr
  lsr
  sta qfirst
  lda qstep
  adc #mos16(0)
  lsr
  sta <qops+2
  lda qstep
  sec
  sbc <qops+2
  sta <qops
  sta <qops+4
  bra 2f
1:
  lda fr
  lsr
  sta qfirst
  lda qstep
  adc #mos16(0)
  lsr
  sta <qops
  sta <qops+4
  lda qstep
  sec
  sbc <qops
  sta <qops+2
2:
  sta qd1
  lda l0
  tcs
  lda colormap
  clc
  adc #mos16(LIGHTS - COLORMAPS)
  pha                   // for D, where pixels will be, as this:
  pea mos16(0)
  plb
  plb
  sep #48
  lda qfirst
  sec
  sbc qd1
  xba
  lda qrow
  rep #32
  pld
  jmp (.Lquickat, x)
.Lquickat:
  .short .Lquickrun
.set left, 127
.rept 127
  .short .Lquickrun + left * 10
  .set left, left - 1
.endr
.Lquickrun:
.set left, 127
.rept 128
  tay
  ldx mos16(TEXELS), y
  ldy <0x00, x
  phy
.if left > 0
.if left & 1
  sbc mos16(QOP1)
.else
  sbc mos16(QOP0)
.endif
.endif
  .set left, left - 1
.endr
.Lquickdone:
  rep #16
  lda #mos16(768)
  tcd
  lda mos16(0x03e6)     // l1
  tcs
  pea mos16(0x4040)
  plb
  plb
  lda sp_
  tcs
  rts

// The same for a step of up to one texel (512) and not below a 6th: a texel at a time, each of them for K or K + 1
// pixels, K = 512 / step. With u, below step, the rest of the first texel's fraction, a texel has K + 1 if
// u + 512 - K * step >= step, and u is then that less step. A has u + 256 - step, or for K = 1 that of 512, << 7, so
// that the carry tells. The texels are copied to TEXELS on, the topmost pixel's first: what is unrolled needs no index.
#define RREM   0x03f6   // 512 - K * step, as A has it
#define RFIX   0x03f8   // 256 - step or 512 - step, less 1 for the carry
#define rrem   <0xf6
#define rfix   <0xf8
#define RSTOP  0x03f2   // the stack pointer after the last pixel
#define rstop  <0xf2
#define RTEXEL 0x03f0   // the first texel's place
#define rtexel <0xf0
#define RMORE  0x03ee   // its pixels - 1
#define rmore  <0xee
#define RU     0x03fc
#define RKEEP  0x03f4   // .Lnear: where K pixels begin,
#define rkeep  <0xf4
#define ROTHER 0x03fa   // and as many as the first texel or the last has
#define rother <0xfa
#define ru     <0xfc
.macro RUNS k, texels
  // here A = step
.if \k == 1
  eor #mos16(65535)
  sec
  adc #mos16(512)
  xba                   // << 7; it is below 256
  lsr
  sta rrem
  dec
  sta rfix
  lda ru                // up to 511
  xba
  lsr
  bcc 1f
  ora #mos16(32768)
1:
  clc
  adc rrem
  sta ru
.else
.if \k == 2
  asl
.endif
.if \k == 3
  asl
  adc qstep
.endif
.if \k == 4
  asl
  asl
.endif
.if \k == 5
  asl
  asl
  adc qstep
.endif
  eor #mos16(65535)
  sec
  adc #mos16(512)
  sta rrem
  lda #mos16(255)
  sec
  sbc qstep
  sta rfix
  sec
  adc ru
  sta ru
.endif
  lda l0
  tcs
  lda colormap
  clc
  adc #mos16(LIGHTS - COLORMAPS)
  pha
  pea mos16(0)
  plb
  plb
  pld
.if \k == 1
  sep #16
.else
  sep #48
.endif
  ldx mos16(RTEXEL)
  lda mos16(TEXELS), x
  tax
  ldy <0x00, x
  ldx mos16(RMORE)
1:
  phy
  dex
  bpl 1b
  lda mos16(RTEXEL)
  asl
  tax
  lda mos16(RU)
  clc
  jmp (.Lrunat\k, x)
.Lrunat\k:
  .short 0
.set left, 0
.rept \texels
  .short .Lrunend\k - left * (12 + \k + 2)
  .set left, left + 1
.endr
.set left, \texels - 1
.rept \texels - 1
  ldx mos16(TEXELS + left)
  ldy <0x00, x
.rept \k
  phy
.endr
  adc mos16(RREM)
  bcc 1f
  phy
  adc mos16(RFIX)
1:
  .set left, left - 1
.endr
.Lrunend\k:
  jmp .Lrunlast
.endm
#ifndef NOAROUND
.Laround:               // from the texture's top on to its bottom: rows qlast to 127, and behind them 0 to fr
  lda qlast
  xba
  lsr
  and #mos16(127)
  tax
  eor #mos16(127)
  inc
  sta rtexel            // 128 - A
  ldy #mos16(0)
  COPY
  lda rtexel
  xba
  tay
  lda fr
  xba
  lsr
  and #mos16(127)
  tax
  clc
  adc rtexel
  sta rtexel
  txa
  inc
  ldx #mos16(0)
  COPY
  bra .Lrunscopied
#endif
.Lruns:
  lda qlast
  xba
  lsr
  and #mos16(127)
  sta qlo
  lda fr
  xba
  lsr
  and #mos16(127)
  sec
  sbc qlo
  sta rtexel            // at least 1 but for .Lnear: there are QUICK pixels or more
  inc
  sta >0x002238
  lda qlo
  clc
  adc source
  sta >0x002232         // the carry stays
  sep #32
  lda #32
  sta >0x00220b         // not done yet
  lda source+2
  adc #0
  sta >0x002234
  lda #0
  sta >0x002235
  lda #TEXELS / 256
  sta >0x002236         // go
1:
  lda >0x002301
  and #32
  beq 1b
  rep #32
.Lrunscopied:
  lda qrows
  xba
  eor #mos16(65535)
  sec
  adc l0
  sta rstop
  lda fr
  and #mos16(511)
  ldx #mos16(0)
1:
  cmp qstep
  bcc 2f
  sbc qstep
  inx
  bra 1b
2:
  sta ru
  stx rmore
  lda qstep
  cmp #mos16(257)
  bcc 1f
  jmp .Lruns1
1:
  cmp #mos16(171)
  bcc 1f
  jmp .Lruns2
1:
  cmp #mos16(129)
  bcc 1f
  jmp .Lruns3
1:
  cmp #mos16(103)
  bcc .Lruns5
  jmp .Lruns4
.Lruns5:
#ifndef NOCLOSE
  cmp #mos16(86)
  bcs 1f
  jmp .Lnear
1:
#endif
  RUNS 5, 28
#ifndef NOCLOSE
// Of a step below 86 K is 6 to 85, too many to have a loop for each: into a row of pushes, K from its end
.Lnear:
  asl
  tax
  lda >.Lneartab, x
  sta rrem              // only its low byte counts
  and #mos16(255)
  eor #mos16(65535)
  sec
  adc #mos_ptr32_lo16(.Lkeepend)
  sta rkeep
  lda rrem
  xba
  sta rrem
  lda #mos16(255)
  sec
  sbc qstep
  sta rfix
  sec
  adc ru
  sta ru
  lda rtexel
  bne 1f
  lda l0                // one texel for all of them
  sec
  sbc rstop
  bra 2f
1:
  lda rmore
  inc
2:
  eor #mos16(65535)
  sec
  adc #mos_ptr32_lo16(.Lotherend)
  sta rother
  lda l0
  tcs
  lda colormap
  clc
  adc #mos16(LIGHTS - COLORMAPS)
  pha
  pea mos16(0)
  plb
  plb
  pld
  sep #48
  ldx mos16(RTEXEL)
  ldy mos16(TEXELS), x
  tyx
  ldy <0x00, x
  lda mos16(RU)
  jmp (mos16(ROTHER))
.Lnearlast:
  ldx mos16(TEXELS)
  ldy <0x00, x
  rep #32
  tsc
  sec
  sbc mos16(RSTOP)
  eor #mos16(65535)
  sec
  adc #mos_ptr32_lo16(.Lotherend)
  sta mos16(ROTHER)
  sep #32
  jmp (mos16(ROTHER))
.rept 128
  phy
.endr
.Lotherend:
  clc
  ldx mos16(RTEXEL)
  bne .Lnearnext
  rep #32
  jmp .Lquickdone
.Lnearnext:
  dec mos16(RTEXEL)
  beq .Lnearlast2
  ldx mos16(RTEXEL)
  ldy mos16(TEXELS), x
  tyx
  ldy <0x00, x
  jmp (mos16(RKEEP))
.Lnearlast2:
  jmp .Lnearlast
.rept 85
  phy
.endr
.Lkeepend:
  adc mos16(RREM)
  bcc .Lnearnext
  phy
  adc mos16(RFIX)
  bra .Lnearnext
.Lneartab:             // K = 512 / step, and 256 times the rest
  .short 0, 0, 0, 0, 0, 0, 597, 329, 64, 2104, 563, 1582, 2090, 1319, 2084, 546
  .short 32, 542, 2076, 4634, 3097, 2072, 1559, 1558, 2069, 3092, 4627, 6674, 2066, 4881, 529, 4112
  .short 16, 4367, 527, 5646, 2062, 7949, 4621, 1293, 8204, 5132, 2060, 9995, 7179, 4363, 1547, 10762
  .short 8202, 5642, 3082, 522, 11273, 8969, 6665, 4361, 2057, 14344, 12296, 10248, 8200, 6152, 4104, 2056
  .short 8, 14599, 12807, 11015, 9223, 7431, 5639, 3847, 2055, 263, 17414, 15878, 14342, 12806, 11270, 9734
  .short 8198, 6662, 5126, 3590, 2054, 518
#endif
.Lruns4:
  RUNS 4, 34
.Lruns3:
  RUNS 3, 45
.Lruns2:
  RUNS 2, 66
.Lruns1:
  RUNS 1, 128
.Lrunlast:              // the last texel has what is left, 1 to K + 1
  ldx mos16(TEXELS)
  ldy <0x00, x
  rep #32
  tsc
  sec
  sbc mos16(RSTOP)
  asl
  tax
  jmp (.Llastat, x)
.Llastat:
.set left, 0
.rept 8
  .short .Llastend - left
  .set left, left + 1
.endr
.rept 7
  phy
.endr
.Llastend:
  jmp .Lquickdone
.Lentries:
.set left, ROWS
.rept ROWS + 1
  .short .Lrun + left * 20
  .set left, left - 1
.endr
.Lrun:
.rept ROWS
  tax                   // 7 bits of the texel's row, 9 bits of fraction
  xba
  lsr
  and #mos16(127)
  tay
  sep #32
  lda [source], y       // the high byte of A is 0
  tay
  lda [colormap], y
  pha
  rep #33               // and the carry flag
  txa
  adc up
.endr
  lda sp_
  tcs
  rts

// void sa1_masked(void): R_DrawMaskedColumn for the column at col whose posts build_assets.py packs.
// C has set x_, scale, step, colormap, block, cc, fc and these:
#define col    <0x72
#define sprtop <0x76
#define mid7   <0x7a    // the texture's middle >> 7, 32 bits
#define td     <0xa0
#define len    <0xa2
#define toplo  <0xa4     // sprtop + 65535
#define tophi  <0xa6
#define row0   <0xa8     // the row the patch's top is in
#define head   <0xaa     // the post's two bytes
#define frac   <0xac
// A = the first row not above the patch's row A, which is below 257: (sprtop + 65535 + scale * A) >> 16.
// scale's low half is signed. The row is what stays in MA, for its high half
.macro ROWAT
  sta >MA
  tax
  lda scale
  sta >MB
  clc
  lda toplo
  nop
  adc >P0
  lda >P1
  adc tophi
  ldy scale+2
  beq 93f
  dey
  beq 92f
  tax
  lda scale+2
  sta >MB
  txa
  clc
  nop
  nop
  adc >P0
  bra 93f
92:
  stx tmp
  clc
  adc tmp
93:
.endm

.globl sa1_masked
sa1_masked:
  phd
  lda #mos16(768)
  tcd
  jsr .Lopen
  jsr .Lsplit
  inc cc
  jsr .Lposts
.Lclose:
  sep #32
  lda #3
  sta >BMAP
  rep #32
  pld
  rtl

// void sa1_sprite(void): R_DrawVisSprite's columns from x_ on. Besides sa1_masked's, but for col,
// cc and fc:
#define patch  <0x40
#define across <0x14    // the patch's column, 16.16
#define acrossstep <0x18
#define width  <0x1c
#define cclip  <0x4e    // in bank $40
#define fclip  <0x50
// void sa1_sprite(uint16_t vis, uint16_t fclip, uint16_t cclip): R_DrawVisSprite
#define qa     <0x30
#define qb     <0x32
#define qtl    <0x34    // texturemid, its low word signed
#define qth    <0x36
#define qp     0x2a
#define qph    <0x2c
.globl sa1_sprite
sa1_sprite:
  phd
  pha
  lda #mos16(768)
  tcd
  pla
  stx fclip
  sty cclip
  pha
  sep #32
  lda mos16(viewing)
  rep #32
  bne 1f
  phd
  pea mos16(0)
  pld
  jsl sa1_view
  pld
1:
  lda mos16(viewbuffer)
  asl
  ora #mos16(8)
  sta block
  plx
  lda mos16(0), x
  sta x_
  lda mos16(16), x
  sta across
  lda mos16(18), x
  sta across+2
  lda mos16(24), x
  sta acrossstep
  lda mos16(26), x
  sta acrossstep+2
  lda mos16(32), x
  sta step
  lda mos16(38), x
  sta colormap
  lda mos16(40), x
  sta colormap+2
  lda mos16(30), x      // texturemid >> 7
  sta qth
  xba
  asl
  and #mos16(0xfe00)
  sta mid7
  lda mos16(28), x
  sta qtl
  asl
  xba
  and #mos16(255)
  bcc 1f
  ora #mos16(256)
1:
  ora mid7
  sta mid7
  lda qth
  asl
  xba
  and #mos16(255)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta mid7+2
  lda qtl
  bpl 1f
  inc qth
1:
  lda mos16(20), x      // the scale, its low word signed, too
  sta scale
  sta >MA
  asl
  lda mos16(22), x
  adc #mos16(0)
  sta scale+2
  jsr .Lsprtop
  lda mos16(34), x      // the picture
  asl
  asl
  asl
  asl
  clc
  adc mos16(fileinfo)
  sta <qp
  lda mos16(fileinfo+2)
  adc #mos16(0)
  sta qph
  lda [qp]
  clc
  adc mos16(doom_iwad)
  sta patch
  ldy #mos16(2)
  lda [qp], y
  adc mos16(doom_iwad+2)
  sta patch+2
  lda [patch]
  sta width
  jsr .Lopen
  jsr .Lsplitdone
  stz cc                // their high bytes stay 0
  stz fc
  bra .Lspritecolumn
.Lhidden8:
  rep #32
  bra .Lhiddencolumn
.Lspritecolumn:
  ldy x_
  cpy #mos16(54)
  bcs .Lspriteend
  sep #32
  lda (cclip), y
  inc
  sta cc                // the first row that is free
  lda (fclip), y
  cmp #255              // row -1
  beq .Lhidden8
  sta fc
  cmp cc
  rep #32
  beq .Lhiddencolumn
  bcc .Lhiddencolumn
  lda across+2
  asl
  asl
  adc #mos16(8)
  tay
  lda [patch], y
  clc
  adc patch
  sta col
  lda patch+2
  adc #mos16(0)
  sta col+2
  jsr .Lposts
.Lhiddencolumn:
  STEP32 across, acrossstep
  bmi .Lspriteend
  cmp width
  bcs .Lspriteend
  inc x_
  jsr .Lnextbase
  jmp .Lspritecolumn
.Lspriteend:
  jmp .Lclose

// void sa1_seen(void): R_RenderMaskedSegRange's columns, from x_ to stop. C has set patch, mid7,
// colormap, cclip, fclip and these. sa1_nextds keeps $10 to $2c meanwhile.
#define atscale  <0x44
#define atstep   <0x48
#define cmask    <0x4c
#define columns  <0x52  // maskedtexturecol
#define column   <0x54
#define NOCOLUMN 255
.globl sa1_seen
sa1_seen:
  phd
  lda #mos16(768)
  tcd
  lda qtl
  bpl 1f
  inc qth
1:
  jsr .Lopen
.Lseencolumn:
  ldy x_
  lda (columns), y
  and #mos16(255)
  cmp #mos16(NOCOLUMN)
  bne 1f
  jmp .Lseennext
1:
  and cmask
  sta column
  sep #32
  lda #NOCOLUMN
  sta (columns), y
  rep #32
  lda (cclip), y
  inc
  and #mos16(255)
  sta cc
  lda (fclip), y
  inc
  and #mos16(255)
  dec
  sta fc
  sec
  sbc cc
  beq 1f
  bpl 2f
1:
  jmp .Lseennext
2:
  ldx atscale
  lda atscale+2
  bne 3f
  txa
  asl
  tax
  bcs 1f
  lda >STEPS, x
  bra 4f
1:
  lda >STEPS+65536, x
  bra 4f
3:
  tay
  txa
  tyx
  jsl FixedReciprocal
  asl                   // >> 7
  xba
  and #mos16(255)
  sta step
  txa
  rol
  xba
  and #mos16(65280)
  ora step
4:
  sta step
  eor #mos16(65535)
  inc
  sta up
  lda atscale
  sta scale
  sta >MA
  asl
  lda atscale+2
  adc #mos16(0)
  sta scale+2
  jsr .Lsprtop
  jsr .Lsplitdone
  lda column
  asl
  asl
  adc #mos16(8)
  tay
  lda [patch], y
  clc
  adc patch
  sta col
  lda patch+2
  adc #mos16(0)
  sta col+2
  jsr .Lposts
.Lseennext:
  lda x_
  cmp stop
  bcs 1f
  inc x_
  STEP32 atscale, atstep
  jsr .Lnextbase
  jmp .Lseencolumn
1:
  jmp .Lclose

// scale's low word is in MA
.Lsprtop:
  lda qtl               // sprtop = CENTER - texturemid * scale
  sta >MB
  ldy #mos16(0)
  lda qth
  lda >P1
  sta qa
  bpl 1f
  dey
1:
  lda qth
  sta >MB
  clc
  lda qa
  nop
  adc >P0
  sta qa
  tya
  adc >P1
  sta qb
  lda scale+2
  beq 1f
  sta >MA
  lda qtl
  sta >MB
  clc
  lda qa
  nop
  adc >P0
  sta qa
  lda qb
  adc >P1
  sta qb
  lda qth
  sta >MB
  clc
  lda qb
  nop
  adc >P0
  sta qb
1:
  sec
  lda #mos16(0)
  sbc qa
  sta sprtop
  lda #mos16(CENTER)
  sbc qb
  sta sprtop+2
  rts

.Lopen:
  jsr .Lcolumnat
  sta base
  lda step
  eor #mos16(65535)
  inc
  sta up
  rts
// The next column's base
.Lnextbase:
  lda base
  clc
  adc #mos16(HEIGHT)
  sta base
  rts

// scale's low half signed, what ROWAT needs of sprtop, and the first row
.Lsplit:
  lda scale
  bpl 1f
  inc scale+2
1:
.Lsplitdone:
  lda sprtop
  clc
  adc #mos16(65535)
  sta toplo
  lda sprtop+2
  adc #mos16(0)
  sta tophi
  sta row0
  rts

.Lpostsend:
  rts
// ROWAT with scale's low word in MA already: its upper word, as the low one is signed, is 0 below 0.5 and 1 below 1.5
.macro ROWOF0
  sta >MB
  clc
  lda toplo
  nop
  adc >P0
  lda >P1
  adc tophi
.endm
.macro ROWOF1
  sta >MB
  sta tmp
  clc
  lda toplo
  adc >P0
  lda >P1
  adc tophi
  clc
  adc tmp
.endm
.Lpostsbelow:
  lda scale
  sta >MA
  lda [col]
  sta head
  and #mos16(255)
  cmp #mos16(255)
  bne 1f
  rts
1:
  sta td
  lda head+1
  and #mos16(255)
  cmp #mos16(129)
  bcc 1f
  and #mos16(127)
1:
  sta len
  clc
  adc td
  ROWOF0
  dec
  sta y1
  sec
  sbc cc
  bpl 1f
  jmp .Lnextpost
1:
  lda td
  bne 1f
  lda row0
  jmp .Lhavetop
1:
  ROWOF0
  jmp .Lhavetop
.Lposts:                // cc is the first free row, fc the one after the last
  ldy scale+2
  beq .Lpostsbelow
  dey
  bne .Lpost
  lda scale
  sta >MA
  lda [col]
  sta head
  and #mos16(255)
  cmp #mos16(255)
  bne 1f
  rts
1:
  sta td
  lda head+1
  and #mos16(255)
  cmp #mos16(129)
  bcc 1f
  and #mos16(127)
1:
  sta len
  clc
  adc td
  ROWOF1
  dec
  sta y1
  sec
  sbc cc
  bpl 1f
  jmp .Lnextpost
1:
  lda td
  bne 1f
  lda row0
  jmp .Lhavetop
1:
  ROWOF1
  jmp .Lhavetop
.Lpost:
  lda [col]
  sta head
  and #mos16(255)
  cmp #mos16(255)
  bne 1f
  jmp .Lpostsend
1:
  sta td
  lda head+1            // and a byte of nothing: the high byte goes
  and #mos16(255)
  cmp #mos16(129)       // the last one?
  bcc 1f
  and #mos16(127)
1:
  sta len
  clc
  adc td
  ROWAT
  dec
  sta y1
  sec
  sbc cc
  bpl 1f
  jmp .Lnextpost
1:
  lda td
  bne 1f
  lda row0              // as most columns start
  bra .Lhavetop
1:
  ROWAT
.Lhavetop:
  sta y0
  sec
  sbc fc
  bmi 1f
  rts                   // and so are the others below it
1:
  lda y0
  sec
  sbc cc
  bpl 1f
  lda cc
  sta y0
1:
  lda y1
  sec
  sbc fc
  bmi 1f
  lda fc
  dec
  sta y1
1:
  lda y1
  sec
  sbc y0
  bpl 1f
  jmp .Lnextpost
1:
  lda colormap+2        // none: a shadow's, for the SNES to darken
  bne .Ltexels
  lda y0                // R_DrawFuzzColumn: not the first and the last row
  bne 1f
  inc y0
1:
  lda y1
  cmp #mos16(HEIGHT-1)
  bcc 1f
  dec
1:
  sec
  sbc y0
  bmi .Lnofuzz
  inc
  sta n0
  stz source+2          // no texels. From the top down
  lda n0
  cmp #mos16(ROWS+1)
  bcc 1f
  lda #mos16(ROWS)
1:
  sta n1
  lda y0
  clc
  adc base
  adc LIN
  jsr .Lentry
  lda n0
  sec
  sbc n1
  beq .Lnofuzz
  sta n1
  lda y0
  clc
  adc #mos16(ROWS)
  adc base
  adc LIN
  stz source+2
  jsr .Lentry
.Lnofuzz:
  jmp .Lnextpost
.Ltexels:
  lda col
  clc
  adc #mos16(3)
  sta source
  lda col+2
  adc #mos16(0)
  sta source+2
  // 16 bits do: at y0 it is never less than a rounding error below 0, which is what the 32 are for
  lda td                // frac = mid7 - (td << 9) + (y0 - CENTER) * step
  xba
  asl
  eor #mos16(65535)
  sec
  adc mid7
  sta frac
  lda step
  sta >MA
  lda y0
  sec
  sbc #mos16(CENTER)
  sta >MB
  clc
  lda frac
  nop
  adc >P0
  cmp #mos16(0xfe00)
  bcs .Lexactly
  sta frac
  lda y1
  sbc y0                // and 1 less, as carry is clear
  inc
  sta >MB
  inc
  asl
  tax
  clc
  lda frac
  adc >P0
  tay
  jsr .Lpixels
  bra .Lnextpost
.Lexactly:
  lda td                // frac = mid7 - (td << 9) + (y0 - CENTER) * step
  xba
  asl
  eor #mos16(65535)
  sec
  adc mid7
  sta frac
  lda mid7+2
  sbc #mos16(0)
  sta frac+2
  lda step
  sta >MA
  lda y0
  sec
  sbc #mos16(CENTER)
  sta >MB
  tax
  clc
  lda frac
  nop
  adc >P0
  sta frac
  lda >P1
  adc frac+2
  sta frac+2
  lda step
  bpl 1f                // it is unsigned
  txa
  clc
  adc frac+2
  bra 2f
1:
  lda frac+2
2:
  bpl 1f
  stz frac              // not above the post
1:
  lda y1                // the lowest pixel's
  sec
  sbc y0
  sta >MB
  inc
  asl
  tax
  clc
  lda frac
  adc >P0
  tay
  jsr .Lpixels
.Lnextpost:
  lda head
  cmp #mos16(129*256)
  bcs .Lmaskeddone
  lda len
  clc
  adc #mos16(4)
  adc col
  sta col
  bcc 1f
  inc col+2
1:
  jmp .Lposts
.Lmaskeddone:
  rts
