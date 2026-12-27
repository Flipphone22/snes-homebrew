// R_StoreWallRange: the columns from start to stop of the wall curseg. Works out what sa1_segs
// (segs.S) draws and leaves a drawseg for the sprites. As in segs.S the direct page is at $0300,
// with the fields of segloop_t (sa1.h) and, until sa1_segs, this file's; what math.S and div.S
// use is there too, __rc2 being where the field offset is.
#define MA   0x002251
#define MB   0x002253
#define P0   0x002306
#define P1   0x002308
#define MODE 0x002250
#define near(v) mos16(v)
#define VIEWWIDTH 54
#define DRAWSEG_BYTES 27
#define CLIP_NONE   mos16(0x8000)
#define CLIP_SCREEN mos16(0x8001)
#define CLIP_NEGONE mos16(0x8002)
#define SIL_NEVER   mos16(0x8000)
#define SIL_ALWAYS  mos16(0x7fff)

#define x_        <0x00
#define stop_     <0x02
#define scale     <0x04
#define scalestep <0x08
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
#define rc2       <0x42
#define offset    <0x42
#define texmid    mos16(0x44)
#define textop    mos16(0x4e)
#define texbot    mos16(0x58)
#define colormap  <0x62
#define ceilclip  <0x66
#define flclip    <0x68
#define solid     <0x6a
#define maskedcol <0x6c
#define block     <0x6e
#define didsolid  <0x70
// this file's
#define fsky      <0x70
#define start     <0x72
#define stop      <0x74
#define n         <0x76
#define hyp       <0x78
#define offang    <0x7a
#define ffloor    <0x80
#define fceil     <0x82
#define fpics     <0x84
#define flight    <0x86
#define top       <0x88
#define bfloor    <0x8a
#define bceil     <0x8c
#define bpics     <0x8e
#define blight    <0x90
#define sidetop   <0x92
#define sidebot   <0x94
#define sidemid   <0x96
#define siderow   <0x98
#define sideoff   <0x9a
#define p         <0x9c
#define texh      <0x9e         // with p's upper word done
// before the sectors
#define dxl       <0x80
#define dxh       <0x82
#define dyl       <0x84
#define dyh       <0x86
#define numl      <0x80
#define numh      <0x82
#define dstep     <0x84
// not kept by calls
#define al        <0xe0         // sa1_divide's
#define ah        <0xe2
#define bl        <0xe4
#define bh        <0xe6
#define ql        <0xe8
#define pwr       <0xea
#define quot      <0xe8
#define t1        <0xf0
#define t2        <0xf2
#define wlo       <0xfc         // kept by FixedMul
#define whi       <0xfe

#define scaleh    <0xf4         // the upper halves of scale and scalestep if the lower ones are signed
#define steph     <0xf6

// \to = \const - (whi:wlo * \by >> 16); wlo and \by has a signed low word, \byh is its upper one so
.macro EDGE by, byh, to, const
  lda \by
  sta >MA
  lda wlo
  sta >MB
  ldy #mos16(0)
  lda whi
  lda >P1
  sta t1
  bpl 91f
  dey
91:
  lda whi
  sta >MB
  clc
  lda t1
  nop
  adc >P0
  sta t1
  tya
  adc >P1
  sta t2
  lda \byh
  beq 92f
  sta >MA
  lda wlo
  sta >MB
  clc
  lda t1
  nop
  adc >P0
  sta t1
  lda t2
  adc >P1
  sta t2
  lda whi
  sta >MB
  clc
  lda t2
  nop
  adc >P0
  sta t2
92:
  sec
  lda #mos16(0)
  sbc t1
  sta <\to, x
  lda #mos16(\const)
  sbc t2
  sta <\to+2, x
.endm

.macro LESS b           // N set if A < the operand, both signed
  sec
  sbc \b
  bvc 90f
  eor #mos16(32768)
90:
.endm

// hyp * the 32 bits \h:A >> 16
.macro HYPMUL
  sty t1                // the high word, 0 or -1
  tay
  lda hyp
  sta >MA
  tya
  sta >MB
  clc
  bpl 91f
  lda hyp               // the low one is unsigned
  bra 92f
91:
  lda #mos16(0)
92:
  adc >P1
  ldy t1
  beq 93f
  sec
  sbc hyp
93:
.endm

.section .text.R_StoreWallRange,"0x20000006",@progbits
.globl R_StoreWallRange
R_StoreWallRange:
  phd
  pha
  lda #mos16(768)
  tcd
  pla
  sta start
  stx stop
  lda near(ds_p)
  cmp #mos_ptr32_lo16(scratch+1728)     // MAX_DRAWSEGS
  bne 1f
.Lout:
  pld
  rtl
1:

  // The side
  jsr .Lside
  tay
  and #mos16(255)
  sta sideoff
  tya
  xba
  jsr .Lsigned
  sta sidetop
  txa
  jsr .Lsigned
  sta sidebot
  txa
  xba
  jsr .Lsigned
  sta sidemid

  lda near(curseg+14)   // the automap knows it now
  tay
  and #mos16(7)
  tax
  tya
  lsr
  lsr
  lsr
  clc
  adc near(_g_linebits)
  tay
  sep #32
  lda near(0), y
  ora >sa1_bits, x
  sta near(0), y
  rep #32

  lda stop
  sec
  sbc start
  inc
  sta n
  asl
  clc
  adc near(lastopening)
  sec
  sbc #mos_ptr32_lo16(openings)
  cmp #mos16(2049)      // MAX_OPENINGS + 1
  bcc 1f
  pld
  rtl
1:

  // Its distance and where the view's foot is on it: known if it was drawn from here before.
  // sa1_walls has 256 times the seg, sa1_spot, and these two.
  lda near(curline)
  asl
  asl
  and #mos16(0x7f8)
  tax
  lda near(sa1_walls), x
  cmp near(curline)
  bne 1f
  lda near(sa1_walls+2), x
  cmp near(sa1_spot)
  bne 1f
  lda near(sa1_walls+4), x
  sta distance
  lda near(sa1_walls+6), x
  sta offang
  jmp .Lknownwall
1:

  // R_PointToDist for its first vertex
  lda #mos16(0)
  sec
  sbc near(viewx)
  sta dxl
  lda near(curseg)
  sbc near(viewx+2)
  bpl 1f
  eor #mos16(65535)
  tax
  lda dxl
  eor #mos16(65535)
  inc
  sta dxl
  bne 2f
  inx
2:
  txa
1:
  sta dxh
  lda #mos16(0)
  sec
  sbc near(viewy)
  sta dyl
  lda near(curseg+2)
  sbc near(viewy+2)
  bpl 1f
  eor #mos16(65535)
  tax
  lda dyl
  eor #mos16(65535)
  inc
  sta dyl
  bne 2f
  inx
2:
  txa
1:
  sta dyh
  cmp dxh               // the larger one to dx
  bne 1f
  lda dyl
  cmp dxl
1:
  bcc 1f
  ldx dxl
  lda dyl
  sta dxl
  stx dyl
  ldx dxh
  lda dyh
  sta dxh
  stx dyh
1:
  lda dxl
  ora dxh
  sta hyp
  bne 1f
  jmp .Lhaveshyp        // the viewer is there
1:
  lda dxl
  ldx dxh
  beq 1f
  jsl FixedReciprocalBig
  tay
  lda dyl
  ldx dyh
  jsl FixedMul3216
  bra 2f
1:
  jsl FixedReciprocalSmall
  tay
  stx rc2
  lda dyl
  ldx dyh
  jsl FixedMul
2:
  stx t1                // >> 6 << 2: the cosine's place
  lsr t1
  ror
  lsr
  lsr
  lsr
  lsr
  and #mos16(65534)
  tax
  // dx / cosine, as dx * (1 + cosinv / 65536) unless what that leaves out could matter
  lda >cosinv, x
  sta >MA
  tay
  lda dxl
  sta >MB
  bpl 1f
  tya
  clc
  adc >P1
  bra 2f
1:
  nop
  nop
  lda >P1
2:
  ldy dxh
  clc
  adc dxl
  sta bl
  bcc 1f
  iny
1:
  lda dxh
  sta >MB
  clc
  lda bl
  nop
  adc >P0
  sta bl
  tya
  adc >P1
  sta hyp
  lda bl
  clc
  adc dxh
  bcs 1f
  adc #mos16(3)
  bcc .Lhaveshyp
1:
  txa
  asl
  tax
  lda >finesineTable+8192, x
  sta bl
  stz bh
  lda dxl
  sta al
  lda dxh
  sta ah
  jsl sa1_divide
  lda ql
  sta hyp
.Lhaveshyp:

  lda near(curseg+10)
  sec
  sbc near(rw_angle1)
  cmp #mos16(0x4001)
  bcc 1f
  cmp #mos16(0xc000)
  bcs 1f
  lda #mos16(0x4000)
1:
  sta offang
  lsr
  and #mos16(65532)
  tax
  lda >finesineTable+8194, x
  tay
  lda >finesineTable+8192, x
  HYPMUL
  sta distance
  lda offang            // rw_offset
  lsr
  and #mos16(65532)
  tax
  lda >finesineTable+2, x
  eor #mos16(65535)     // the sine is never 0
  tay
  lda >finesineTable, x
  eor #mos16(65535)
  inc
  HYPMUL
  sta offang
  lda near(curline)
  asl
  asl
  and #mos16(0x7f8)
  tax
  lda near(curline)
  sta near(sa1_walls), x
  lda near(sa1_spot)
  sta near(sa1_walls+2), x
  lda distance
  sta near(sa1_walls+4), x
  lda offang
  sta near(sa1_walls+6), x
.Lknownwall:

  // The drawseg and its scales
  ldx near(ds_p)
  lda stop
  xba
  ora start
  sta near(24), x
  lda near(curline)     // its number: / 18
  sec
  sbc near(_g_segs)
  lsr
  sta >MA
  lda #mos16(36409)
  sta >MB
  lda #CLIP_NONE
  sta near(22), x
  lda >P0
  sta near(12), x
  lda start
  sta x_
  jsr .Lscaleof
  sta scale
  stx scale+2
  txa
  ldx near(ds_p)
  sta near(2), x
  sta near(6), x
  lda scale
  sta near(0), x
  sta near(4), x
  lda stop
  inc
  sta stop_
  stz scalestep
  stz scalestep+2
  dec
  sec
  sbc start
  bne 1f
  jmp .Lnostep
1:
  sta dstep
  lda stop
  jsr .Lscaleof
  tay
  txa
  ldx near(ds_p)
  sta near(6), x
  tya
  sta near(4), x
  sec                   // / (stop - start), towards zero
  sbc scale
  sta numl
  lda near(6), x
  sbc scale+2
  sta numh
  sta t2
  bpl 1f
  eor #mos16(65535)
  tay
  lda numl
  eor #mos16(65535)
  inc
  sta numl
  bne 2f
  iny
2:
  tya
1:                      // at most 64 << 16; the upper 16 bits of 24 first
  xba
  and #mos16(65280)
  sta t1
  lda numl
  xba
  and #mos16(255)
  ora t1
  tay
  lda #mos16(1)
  sta >MODE
  tya
  sta >MA
  lda dstep
  sta >MB
  lda numl
  and #mos16(255)
  sta t1
  lda >P0
  tay
  lda >P1
  xba
  ora t1
  sta >MA
  lda dstep
  sta >MB
  tya
  xba
  sta t1                // the quotient's upper bytes
  and #mos16(65280)
  ora >P0
  tay
  lda #mos16(0)
  sta >MODE
  lda t1
  and #mos16(255)
  bit t2
  bpl 1f
  eor #mos16(65535)
  tax
  tya
  eor #mos16(65535)
  inc
  tay
  bne 2f
  inx
2:
  txa
1:
  sta scalestep+2
  sty scalestep
.Lnostep:
  ldx near(ds_p)
  lda scalestep
  sta near(8), x
  lda scalestep+2
  sta near(10), x
  lda scalestep
  asl
  lda scalestep+2
  adc #mos16(0)
  sta steph
  lda scale
  asl
  lda scale+2
  adc #mos16(0)
  sta scaleh

  // The sectors
  stz hasmid
  stz hastop
  stz hasbot
  stz masked
  lda #mos16(1)
  sta markceil
  sta markfloor
  ldx near(frontsector)
  lda near(0), x
  sta ffloor
  lda near(2), x
  sta fceil
  sta top
  lda near(4), x
  sta fpics
  lda near(6), x
  and #mos16(255)
  sta flight
  lda fpics+1
  eor >skyflatnum
  and #mos16(255)
  sta fsky              // 0 if it is
  ldx near(backsector)
  bne .Ltwosided

  lda sidemid
  jsr .Ltranslate
  sta hasmid
  cmp #mos16(0)
  beq .Lclosed
  tay
  lda near(maplineflags)
  and #mos16(16)        // ML_DONTPEGBOTTOM
  beq 1f
  lda sidemid
  jsr .Ltexheight
  clc
  adc ffloor
  bra 2f
1:
  lda fceil
2:
  ldx #texmid
  jsr .Ltexture
.Lclosed:
  ldx near(ds_p)
  sep #32
  lda #3
  sta near(26), x
  rep #32
  lda #CLIP_SCREEN
  sta near(18), x
  lda #CLIP_NEGONE
  sta near(20), x
  lda #SIL_ALWAYS
  sta near(14), x
  lda #SIL_NEVER
  sta near(16), x
  lda near(backsector)
  beq 1f
  jmp .Lback
1:
  jmp .Lparts

.Ltwosided:
  lda near(0), x
  sta bfloor
  lda near(2), x
  sta bceil
  lda near(4), x
  sta bpics
  lda near(6), x
  and #mos16(255)
  sta blight
  lda near(curseg+14)
  tay
  and #mos16(7)
  tax
  tya
  lsr
  lsr
  lsr
  clc
  adc near(lineclosed)
  tay
  lda near(0), y
  and >sa1_bits, x
  and #mos16(255)
  bne .Lclosed
  ldx near(ds_p)
  lda #CLIP_NONE
  sta near(18), x
  sta near(20), x
  ldy #mos16(0)         // the silhouette
  lda bfloor
  LESS ffloor
  bpl 1f
  lda ffloor
  bra 2f
1:
  lda near(viewq)
  LESS bfloor
  bpl 3f
  lda #SIL_ALWAYS
2:
  sta near(14), x
  iny
3:
  lda fceil
  LESS bceil
  bpl 1f
  lda fceil
  bra 2f
1:
  lda bceil
  LESS near(viewqup)
  bpl 3f
  lda #SIL_NEVER
2:
  sta near(16), x
  iny
  iny
3:
  tya
  sep #32
  sta near(26), x
  rep #32

.Lback:
  lda fsky
  bne 1f
  lda bpics+1
  eor >skyflatnum
  and #mos16(255)
  bne 1f
  lda bceil             // height changes in outdoor areas
  sta top
1:
  lda ffloor
  LESS bceil
  bpl .Lmarked          // a closed door
  lda bfloor
  LESS fceil
  bpl .Lmarked
  lda blight
  cmp flight
  bne .Lmarked
  lda bfloor
  cmp ffloor
  bne 1f
  lda bpics
  eor fpics
  and #mos16(255)
  bne 1f
  stz markfloor
1:
  lda bceil
  cmp top
  bne .Lmarked
  lda bpics+1
  eor fpics+1
  and #mos16(255)
  bne .Lmarked
  stz markceil
.Lmarked:

  lda bceil
  LESS top
  bpl .Lnoupper
  lda sidetop
  jsr .Ltranslate
  sta hastop
  cmp #mos16(0)
  beq .Lnoupper
  tay
  lda near(maplineflags)
  and #mos16(8)         // ML_DONTPEGTOP
  beq 1f
  lda top
  bra 2f
1:
  lda sidetop
  jsr .Ltexheight
  clc
  adc bceil
2:
  ldx #textop
  jsr .Ltexture
  lda bceil
  ldx #mos16(0x1c)
  jsr .Ledge
.Lnoupper:
  lda ffloor
  LESS bfloor
  bpl .Lnolower
  lda sidebot
  jsr .Ltranslate
  sta hasbot
  cmp #mos16(0)
  beq .Lnolower
  tay
  lda near(maplineflags)
  and #mos16(16)
  beq 1f
  lda top
  bra 2f
1:
  lda bfloor
2:
  ldx #texbot
  jsr .Ltexture
  lda bfloor
  ldx #mos16(0x24)
  jsr .Ledge
.Lnolower:
  lda sidemid
  beq .Lparts
  inc masked
  inc near(sa1_seethrough)
  ldx near(ds_p)
  lda near(lastopening)
  tay
  sec
  sbc start
  sta maskedcol
  sec
  sbc #mos_ptr32_lo16(openings)
  sta near(22), x
  tya
  clc
  adc n
  sta near(lastopening)

.Lparts:
  lda top
  ldx #mos16(0x0c)
  jsr .Ledge
  lda ffloor
  ldx #mos16(0x14)
  jsr .Ledge

  lda hasmid
  ora hastop
  ora hasbot
  ora masked
  sta textured
  bne 1f
  jmp .Luntextured
1:
  lda offang            // rw_offset
  clc
  adc sideoff
  clc
  adc near(curseg+8)
  sta offset
  lda #mos16(0x4000)
  clc
  adc near(viewangle16)
  sec
  sbc near(curseg+10)
  sta angle
  lda near(fixedcolormap)       // R_LoadColorMap
  ora near(fixedcolormap+2)
  beq 1f
  lda near(fixedcolormap)
  sta colormap
  lda near(fixedcolormap+2)
  sta colormap+2
  bra .Luntextured
1:
  ldy #mos16(0)
  lda near(curseg+2)
  cmp near(curseg+6)
  bne 1f
  ldy #mos16(65520)
  bra 2f
1:
  lda near(curseg)
  cmp near(curseg+4)
  bne 2f
  ldy #mos16(16)
2:
  tya
  clc
  adc flight
  clc
  adc near(sa1_viewlight)
  asl
  tax
  lda >lightat, x
  clc
  adc near(fullcolormap)
  sta colormap
  lda near(fullcolormap+2)
  adc #mos16(0)
  sta colormap+2
.Luntextured:

  lda near(floorplane_color)
  tax
  and #mos16(255)
  sta t1
  xba
  ora t1
  sta floorcolor
  inx                   // a plane on the wrong side of the view is invisible
  beq 1f
  lda ffloor
  LESS near(viewqup)
  bmi 2f
1:
  stz markfloor
2:
  lda near(ceilingplane_color)
  tax
  and #mos16(255)
  sta t1
  xba
  ora t1
  sta ceilcolor
  inx
  beq 1f
  lda fsky
  beq 3f
  lda near(viewq)
  LESS fceil
  bmi 3f
1:
  stz markceil
  bra 2f
3:
  inx
  bne 2f
  asl markceil          // 2: the sky
2:
  lda #mos_ptr32_lo16(ceilingclip)
  sta ceilclip
  lda #mos_ptr32_lo16(floorclip)
  sta flclip
  lda #mos_ptr32_lo16(solidcol)
  sta solid
  sep #32
  lda near(viewing)
  rep #32
  bne 1f
  phd
  pea mos16(0)
  pld
  jsl sa1_view
  pld
1:
  lda near(viewbuffer)
  asl
  ora #mos16(8)
  sta block
  jsl sa1_segs

  // If a column was made solid by this wall, full clipping information it must be
  ldx near(ds_p)
  ldy near(backsector)
  beq 2f
  lda didsolid
  beq 2f
  lda near(26), x
  lsr
  bcs 1f
  lda near(0), y
  sta near(14), x
1:
  lda near(26), x
  and #mos16(2)
  bne 1f
  lda near(2), y
  sta near(16), x
1:
  sep #32
  lda #3
  sta near(26), x
  rep #32
2:
  lda near(24), x
  and #mos16(255)
  sta start
  lda stop_
  sec
  sbc start
  sta n
  lda near(18), x
  cmp #CLIP_NONE
  bne .Lhavetop
  lda near(26), x
  and #mos16(2)
  ora masked
  beq .Lhavetop
  lda start
  clc
  adc #mos_ptr32_lo16(ceilingclip)
  jsr .Lsave
  sta near(18), x
.Lhavetop:
  lda near(20), x
  cmp #CLIP_NONE
  bne .Lhavebot
  lda near(26), x
  and #mos16(1)
  ora masked
  beq .Lhavebot
  lda start
  clc
  adc #mos_ptr32_lo16(floorclip)
  jsr .Lsave
  sta near(20), x
.Lhavebot:
  lda masked
  beq .Lunmasked
  lda near(26), x
  and #mos16(2)
  bne 1f
  lda #SIL_NEVER
  sta near(16), x
1:
  lda near(26), x
  lsr
  bcs 1f
  lda #SIL_ALWAYS
  sta near(14), x
1:
  sep #32
  lda #3
  sta near(26), x
  rep #32
.Lunmasked:
  txa
  clc
  adc #mos16(DRAWSEG_BYTES)
  sta near(ds_p)
  pld
  rtl

// n clips from A on to the openings; their place there less start. X stays
.Lsave:
  phx
  tax
  ldy near(lastopening)
  phy
  lda n
  dec
  .byte 0x54, 0x40, 0x40        // mvn $40, $40
  sty near(lastopening)
  pla
  sec
  sbc #mos_ptr32_lo16(openings)
  sec
  sbc start
  plx
  rts

// P_GetSide(curseg.sidenum): A: offset, top; X: bottom, mid; siderow
.Lside:
  lda near(curseg+12)
  stz p+2
  asl
  rol p+2
  asl
  rol p+2
  asl
  rol p+2
  clc
  adc near(_g_mapsides)
  sta p
  lda p+2
  adc near(_g_mapsides+2)
  sta p+2
  ldy #mos16(6)
  lda [p], y
  xba
  and #mos16(255)
  beq 1f
  asl                   // one that has changed
  asl
  adc near(_g_sides)
  sec
  sbc #mos16(4)
  tax
  ldy #mos16(2)         // the row is the map's
  lda [p], y
  and #mos16(255)
  sta siderow
  lda near(0), x
  tay
  lda near(2), x
  tax
  tya
  rts
1:
  ldy #mos16(4)         // bottom, mid
  lda [p], y
  tax
  ldy #mos16(2)         // row, top
  lda [p], y
  tay
  and #mos16(255)
  sta siderow
  tya
  and #mos16(65280)
  sta sidetop
  lda [p]
  and #mos16(255)
  ora sidetop
  rts

// The low byte of A with its sign
.Lsigned:
  and #mos16(255)
  eor #mos16(128)
  sec
  sbc #mos16(128)
  rts

// R_GetTextureTranslation
.Ltranslate:
  tay
  sec
  sbc near(animated_texture_basepic)
  cmp #mos16(3)
  bcc 1f
  tya
  rts
1:
  tya
  phd
  pea mos16(0)
  pld
  jsl R_GetTextureTranslation
  pld
  rts

// Four times the height of texture A; Y stays
.Ltexheight:
  asl
  clc
  adc near(textureheight)
  sta p
  lda near(textureheight+2)
  adc #mos16(0)
  sta p+2
  lda [p]
  asl
  asl
  rts

// The segtex_t at X for texture Y, whose top is at height A in quarter units
.Ltexture:
  sta >MA               // / 4
  lda #mos16(16384)
  sta >MB
  lda siderow
  bne 2f
  sec
  lda >P0
  sbc near(viewz)
  sta wlo
  lda >P1
  sbc near(viewz+2)
  bra 1f
2:
  nop
  lda >P0
  sta wlo
  lda >P1
  sta whi
  tya                   // % the texture's height
  jsr .Ltexheight
  lsr
  lsr
  sta t1
  lda #mos16(1)
  sta >MODE
  lda siderow
  sta >MA
  lda t1
  sta >MB
  clc
  lda whi
  nop
  adc >P1
  sta whi
  lda #mos16(0)
  sta >MODE
  lda wlo
  sec
  sbc near(viewz)
  sta wlo
  lda whi
  sbc near(viewz+2)
1:
  asl wlo               // >> 7
  rol
  xba
  and #mos16(65280)
  sta whi
  lda wlo
  xba
  and #mos16(255)
  ora whi
  sta <0x08, x
  tya                   // its entry
  asl
  asl
  asl
  clc
  adc #mos16(8)
  adc near(texcols)
  sta p
  lda near(texcols+2)
  adc #mos16(0)
  sta p+2
  lda [p]
  clc
  adc near(texcols)
  sta <0x00, x
  ldy #mos16(2)
  lda [p], y
  adc near(texcols+2)
  sta <0x02, x
  ldy #mos16(4)
  lda [p], y
  sta <0x04, x
  ldy #mos16(6)
  lda [p], y
  and #mos16(255)
  sta <0x06, x
  rts

// The wall's edge at height A in quarter units, to X: CENTER - (h - viewz) * scale and
// -(h - viewz) * scalestep
.Ledge:
  sta >MA               // / 4
  lda #mos16(16384)
  sta >MB
  sec
  nop
  nop
  lda >P0
  sbc near(viewz)
  sta wlo
  lda >P1
  sbc near(viewz+2)
  bit wlo
  bpl 1f
  inc
1:
  sta whi
  EDGE scale, scaleh, 0x00, 72
  lda scalestep
  ora steph
  beq 1f
  EDGE scalestep, steph, 0x04, 0
  rts
1:
  stz <0x04, x
  stz <0x06, x
  rts

// R_ScaleFromGlobalAngle(A): the wall's scale in column A
.Lscaleof:
  asl
  tax
  lda >xtoviewangleTable, x
  clc
  adc #mos16(0x4000)
  tay
  clc
  adc near(viewangle16)
  sec
  sbc near(curseg+10)
  lsr
  and #mos16(65532)
  tax
  lda #mos16(144)        // num = 58 * its sine
  sta >MA
  lda >finesineTable, x
  sta >MB
  asl                   // its sign: the low word is unsigned
  lda >P0
  sta numl
  lda >P1
  bcc 1f
  clc
  adc #mos16(144)
1:
  sta numh
  lda >finesineTable+2, x
  beq 1f
  lda numh
  sec
  sbc #mos16(144)
  sta numh
1:
  tya                   // den = distance * the other
  lsr
  and #mos16(65532)
  tax
  lda distance
  sta >MA
  lda >finesineTable, x
  sta >MB
  asl
  lda >P0
  tay
  lda >P1
  bcc 1f
  clc
  adc distance
  cmp #mos16(0)
1:
  bmi 2f                // the viewer is on the wall
  cmp #mos16(2)         // den > num >> 16
  bcs 3f
  cmp #mos16(0)
  bne 1f
  jmp .Lnarrow
1:
  jmp .Lrare
2:
  jmp .Lmax
4:
  jmp .Lmin
3:
  // FixedReciprocalBig and FixedMul3216, with den's leading zeros below 15 and num not negative
  sta ah
  tax
  sty al
  lda numh
  bmi 4b
  cpx #mos16(256)
  bcc 1f
  txa
  xba
  and #mos16(255)
  tax
  lda >powers, x
  and #mos16(255)
  bra 2f
1:
  lda >powers, x
  xba
  and #mos16(65280)
2:
  sta pwr               // 2 ** zeros
  sta >MA
  lda al
  sta >MB
  asl
  lda #mos16(0)
  bcc 1f
  lda pwr
1:
  clc
  adc >P1
  sta t1
  lda ah
  sta >MB
  clc
  lda t1
  nop
  adc >P0
  dec                   // n - 1; n is at least 32768
  bpl .Lpower
  asl
  tax
  lda >recip, x
  dec
  sta >MB               // * 2 ** zeros
  asl
  lda pwr
  bcc 1f
  asl                   // pwr is below 32768
1:
  clc
  adc >P1
  sta quot              // below 32768, too
  sta >MA
  lda numl
  sta >MB
  asl
  lda #mos16(0)
  bcc 1f
  lda quot
1:
  clc
  adc >P1
  sta t1
  lda numh
  sta >MB
  clc
  lda t1
  nop
  adc >P0
  tay
  lda >P1
  adc #mos16(0)
  tax
  tya
  jmp .Lclamp
.Lpower:
  lda ah
  ldy al
.Lrare:
  tax
  tya
  jsl FixedReciprocalBig
  tay
  lda numl
  ldx numh
  jsl FixedMul3216
  bra .Lclamp
.Lnarrow:
  lda numh
  bmi 1f
  cpy numh
  bcc .Lmax
  beq .Lmax
1:
  tya
  jsl FixedReciprocalSmall
  tay
  stx rc2
  lda numl
  ldx numh
  jsl FixedMul
.Lclamp:
  cpx #mos16(64)
  bcc 1f                // below 64
  txy
  bmi .Lmin
.Lmax:
  lda #mos16(0)
  ldx #mos16(64)
  rts
1:
  cpx #mos16(0)
  bne 1f
  cmp #mos16(256)
  bcs 1f
.Lmin:
  lda #mos16(256)
  ldx #mos16(0)
1:
  rts

// void sa1_subsectors(int16_t num): R_Subsector for num and for all that follow in the view
#define light <0x76
#define secnum <0x78
.globl sa1_subsectors
sa1_subsectors:
  phd
  pha
  lda #mos16(768)
  tcd
  pla
.Lsubsector:
  cmp #mos16(65535)
  bne 1f
  pld
  rtl
1:
  pha
  tay
  lda near(_g_subsecsector)
  sta p
  lda near(_g_subsecsector+2)
  sta p+2
  lda [p], y
  and #mos16(255)
  sta secnum
  asl
  asl
  asl
  clc
  adc near(_g_sectors)
  sta near(frontsector)
  tax
  lda #mos16(64)
  sta near(frontsector+2)
  lda near(6), x
  and #mos16(255)
  sta light
  jsl R_LoadColorMap    // to $42 of this direct page
  ldx near(frontsector)
  lda near(0), x        // a floor above the view, or a ceiling below, is invisible
  LESS near(viewqup)
  bpl 1f
  lda near(4), x
  jsr .Lplanecolor
  bra 2f
1:
  lda #mos16(65535)
2:
  sta near(floorplane_color)
  lda near(5), x
  and #mos16(255)
  cmp #mos16(0xfe)
  bne 1f
  lda #mos16(65534)     // the sky
  bra 2f
1:
  tay
  lda near(viewq)
  sec
  sbc near(2), x
  bvc 1f
  eor #mos16(32768)
1:
  bpl 1f
  tya
  jsr .Lplanecolor
  bra 2f
1:
  lda #mos16(65535)
2:
  sta near(ceilingplane_color)

  lda secnum            // its things, once in a view
  lsr
  lsr
  lsr
  clc
  adc near(_g_secbits)
  tay
  lda secnum
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and near(0), y
  and #mos16(255)
  bne 1f
  ldx light
  lda secnum
  phd
  pea mos16(0)
  pld
  jsl sa1_addsprites
  pld
1:
  pla
  asl
  asl
  tay
  lda [<0xb3], y         // how many segs, and the first
  sta <0x5e
  iny
  iny
  lda [<0xb3], y
  sta >MA
  lda #mos16(18)
  sta >MB
  clc
  lda <0xb6
  adc >P0
  tax
  lda <0xb8            // the bank, and the next one's lowest byte
  and #mos16(255)
  adc >P1
  tay
  txa
  sec
  sbc #mos16(18)
  sta <0x4c
  tya
  sbc #mos16(0)
  sta <0x4e
  jsl sa1_lines
  lda #mos16(65534)
  jsl sa1_viewnext
  jmp .Lsubsector

// R_GetPlaneColor of the picture in A's low byte
.Lplanecolor:
  and #mos16(255)
  cmp #mos16(0xfd)
  bcc 2f
  bne 1f
  lda near(nukage)
  bra 2f
1:                      // -2 and -1, as the C has it
  tay
  lda <0x42
  sec
  sbc #mos16(256)
  sta p
  lda <0x44
  sbc #mos16(0)
  sta p+2
  lda [p], y
  and #mos16(255)
  rts
2:
  tay
  lda [<0x42], y
  and #mos16(255)
  rts

// void sa1_lines(void): the rest of R_Subsector: the $5E segs after the one at $4C, as far as they
// are in view (sa1_cull): R_AddLine, R_RecalcLineFlags, R_ClipWallSegment
#define lseg   near(curline)
#define lsegh  near(curline+2)
#define ltogo  near(sa1_ln+8)
#define first  near(sa1_ln+12)
#define last   near(sa1_ln+16)
#define to     near(sa1_ln+20)
#define closed near(sa1_ln+24)
#define bits   <0x72
#define at     <0x74
.macro COPYSEG from
  ldy #mos16(\from)
  lda [p], y
  sta near(curseg+\from)
.endm
.globl sa1_lines
sa1_lines:
  phd
  lda #mos16(768)
  tcd
  lda <0x5e
  beq .Lnomore
  lda #mos16(0)
.Lline:
  jsl sa1_cull
  cmp #mos16(65535)
  bne 1f
.Lnomore:
  stz near(curline)     // R_LoadColorMap looks at it
  stz near(curline+2)
  pld
  rtl
1:
  tax
  and #mos16(255)
  sta first
  txa
  xba
  and #mos16(255)
  sta last
  lda <0x5e
  sta ltogo
  clc
  lda <0x4c
  adc #mos16(18)
  sta p
  sta lseg
  lda <0x4e
  adc #mos16(0)
  sta p+2
  sta lsegh
  ldx first             // nothing open: nothing to do
  sep #32
1:
  lda near(solidcol), x // the high byte of A is 0
  beq 1f
  stx at
  clc
  adc at
  tax
  cpx last
  bcc 1b
  jmp .Lnextline
1:
  rep #32
  stx first
  lda [p]
  sta near(curseg)
  COPYSEG 2
  COPYSEG 4
  COPYSEG 6
  COPYSEG 8
  COPYSEG 10
  COPYSEG 12
  COPYSEG 14
  COPYSEG 16
  xba                   // the back sector
  and #mos16(255)
  cmp #mos16(255)
  bne 1f
  stz near(backsector)
  stz near(backsector+2)
  bra 2f
1:
  asl
  asl
  asl
  adc near(_g_sectors)
  sta near(backsector)
  lda #mos16(64)
  sta near(backsector+2)
2:
  lda >0x000370
  sta near(rw_angle1)
  lda near(curseg+14)
  tax
  asl
  asl
  asl
  asl
  asl
  adc #mos16(28)
  tay
  txa
  and #mos16(7)
  tax
  sep #32
  lda [<0xb9], y         // _g_maplines: P_WalkLevel
  sta near(maplineflags)
  lda >sa1_bits, x
  sta bits
  rep #32
  stz bits+1
  lda near(curseg+14)
  lsr
  lsr
  lsr
  sta at
  clc
  adc near(linedone)
  tax
  lda near(0), x
  and bits
  bne .Lknown
  sep #32
  lda near(0), x
  ora bits
  sta near(0), x
  rep #32
  jsr .Lflagsof         // Y: to be left out?
  cpy #mos16(0)
  beq 1f
  brl .Lnextline
.Lknown:
  lda at
  clc
  adc near(lineignore)
  tax
  lda near(0), x
  and bits
  beq 2f
  brl .Lnextline
2:
  lda at
  clc
  adc near(lineclosed)
  tax
  lda near(0), x
  and bits
  sta closed
1:
  ldx first             // what is not solid of it
  sep #32
.Lsolidones:
  cpx last
  bcs .Lnextline
  lda near(solidcol), x // so many are solid from here on; the high byte of A is 0
  beq 1f
  stx at
  clc
  adc at
  tax
  bra .Lsolidones
1:
  stx first
  rep #32
2:                      // two at a time; the first one is free
  lda near(solidcol), x
  bne 4f
  inx
  inx
  cpx last
  bcc 2b
  ldx last
  bra 3f
4:
  and #mos16(255)
  bne 3f
  inx
3:
  stx to
  dex
  lda first
  jsl R_StoreWallRange
  lda closed
  beq 2f
  ldx to
  lda #mos16(0)
  cpx #mos16(54)
  bcs 1f
  lda near(solidcol), x
  and #mos16(255)
1:
  clc
  adc to
  sec
  sbc first
  ldx first             // from this down, two at a time: one too many is what is there already
  sta at
  dec
  xba
  ora at
1:
  sta near(solidcol), x
  sec
  sbc #mos16(0x0202)
  inx
  inx
  cpx to
  bcc 1b
  lda #mos16(0)          // for its high byte
2:
  sep #32
  ldx to
  bra .Lsolidones

.Lnextline:
  rep #32
  dec ltogo
  bne 1f
  jmp .Lnomore
1:
  lda lseg
  sta <0x4c
  lda lsegh
  sta <0x4e
  lda ltogo
  sta <0x5e
  lda #mos16(1)
  jmp .Lline

// R_RecalcLineFlags
.Lflagsof:
  lda near(maplineflags)
  and #mos16(4)         // ML_TWOSIDED
  bne 1f
  jmp .Lisclosed
1:
  ldx near(frontsector)
  ldy near(backsector)
  lda near(0), x
  sta ffloor
  lda near(2), x
  sta fceil
  lda near(0), y
  sta bfloor
  lda near(2), y
  sta bceil
  lda ffloor
  LESS bceil
  bmi 1f
  jmp .Lisclosed
1:
  lda bfloor
  LESS fceil
  bmi 1f
  jmp .Lisclosed
1:
  lda bfloor
  LESS bceil
  bmi .Lisopen
  // the back is shut; but not where a texture is missing
  jsr .Lside
  and #mos16(65280)
  bne 1f
  lda bceil
  LESS fceil
  bmi .Lisopen
1:
  txa
  and #mos16(255)
  bne 1f
  lda ffloor
  LESS bfloor
  bmi .Lisopen
1:
  ldx near(frontsector) // and not between two skies
  lda near(5), x
  eor >skyflatnum
  and #mos16(255)
  bne .Lisclosed
  ldx near(backsector)
  lda near(5), x
  eor >skyflatnum
  and #mos16(255)
  bne .Lisclosed
.Lisopen:
  lda bceil             // is there anything to see?
  cmp fceil
  bne .Lisnormal
  lda bfloor
  cmp ffloor
  bne .Lisnormal
  ldx near(frontsector)
  ldy near(backsector)
  lda near(4), x
  cmp near(4), y
  bne .Lisnormal
  lda near(6), x
  eor near(6), y
  and #mos16(255)
  bne .Lisnormal
  jsr .Lside
  txa
  and #mos16(65280)
  bne .Lisnormal
  ldy bits
  bra 1f
.Lisnormal:
  ldy #mos16(0)
1:
  ldx #mos16(0)
  bra 1f
.Lisclosed:
  ldx bits
  ldy #mos16(0)
1:                      // X: the bit in lineclosed, Y: in lineignore; mostly as they were
  stx closed
  sty ffloor
  lda at
  clc
  adc near(lineignore)
  tax
  lda near(0), x
  and bits
  cmp ffloor
  beq 1f
  sep #32
  lda near(0), x
  eor bits
  sta near(0), x
  rep #32
1:
  lda at
  clc
  adc near(lineclosed)
  tax
  lda near(0), x
  and bits
  cmp closed
  beq 1f
  sep #32
  lda near(0), x
  eor bits
  sta near(0), x
  rep #32
1:
  rts

// const uint8_t* R_LoadColorMap(int16_t light)
.section .text.R_LoadColorMap,"0x20000006",@progbits
.globl R_LoadColorMap
R_LoadColorMap:
  ldx near(fixedcolormap+2)     // in ROM, if there is one
  beq 1f
  stx <0x44
  lda near(fixedcolormap)
  sta <0x42
  rtl
1:
  sta <0x42
  lda near(curline)
  ora near(curline+2)
  beq 2f
  lda near(curseg+2)
  cmp near(curseg+6)
  bne 1f
  lda <0x42
  sec
  sbc #mos16(16)
  sta <0x42
  bra 2f
1:
  lda near(curseg)
  cmp near(curseg+4)
  bne 2f
  lda <0x42
  clc
  adc #mos16(16)
  sta <0x42
2:
  lda <0x42
  clc
  adc near(sa1_viewlight)
  asl
  tax
  lda >lightat, x
  clc
  adc near(fullcolormap)
  sta <0x42
  lda near(fullcolormap+2)
  adc #mos16(0)
  sta <0x44
  rtl

// R_LoadColorMap: 256 * the light table for a light of -16 on
.section .rodata.sa1_lightat,"a",@progbits
lightat:
  .short 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936
  .short 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936
  .short 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936, 7936
  .short 7936, 7936, 7936, 7936, 7936, 7680, 7680, 7680, 7680, 7424, 7424, 7424, 7424, 7168, 7168, 7168
  .short 7168, 6912, 6912, 6912, 6912, 6656, 6656, 6656, 6656, 6400, 6400, 6400, 6400, 6144, 6144, 6144
  .short 6144, 5888, 5888, 5888, 5888, 5632, 5632, 5632, 5632, 5376, 5376, 5376, 5376, 5120, 5120, 5120
  .short 5120, 4864, 4864, 4864, 4864, 4608, 4608, 4608, 4608, 4352, 4352, 4352, 4352, 4096, 4096, 4096
  .short 4096, 3840, 3840, 3840, 3840, 3584, 3584, 3584, 3584, 3328, 3328, 3328, 3328, 3072, 3072, 3072
  .short 3072, 2816, 2816, 2816, 2816, 2560, 2560, 2560, 2560, 2304, 2304, 2304, 2304, 2048, 2048, 2048
  .short 2048, 1792, 1792, 1792, 1792, 1536, 1536, 1536, 1536, 1280, 1280, 1280, 1280, 1024, 1024, 1024
  .short 1024, 768, 768, 768, 768, 512, 512, 512, 512, 256, 256, 256, 256, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .short 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0

// 65536 * (65536 / cosine - 1), for the angles up to 45 degrees
.section .rodata.sa1_cosinv,"a",@progbits
cosinv:
  .short 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 5
  .short 6, 6, 7, 8, 9, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20
  .short 21, 22, 23, 25, 26, 28, 29, 31, 32, 34, 35, 37, 39, 40, 42, 44
  .short 46, 48, 50, 52, 54, 56, 58, 60, 62, 64, 66, 69, 71, 73, 76, 78
  .short 81, 83, 86, 88, 91, 94, 96, 99, 102, 105, 107, 110, 113, 116, 119, 122
  .short 125, 128, 132, 135, 138, 141, 145, 148, 151, 155, 158, 162, 165, 169, 173, 176
  .short 180, 184, 187, 191, 195, 199, 203, 207, 211, 215, 219, 223, 227, 231, 236, 240
  .short 244, 249, 253, 258, 263, 267, 272, 277, 281, 286, 291, 295, 300, 305, 310, 315
  .short 320, 325, 330, 335, 340, 345, 350, 355, 360, 367, 372, 377, 383, 388, 394, 399
  .short 405, 410, 416, 421, 427, 433, 439, 445, 451, 457, 463, 469, 475, 481, 487, 493
  .short 499, 506, 512, 519, 525, 532, 538, 545, 551, 558, 564, 571, 578, 585, 592, 598
  .short 605, 612, 619, 626, 634, 640, 647, 655, 662, 669, 676, 684, 691, 699, 706, 713
  .short 721, 729, 736, 744, 751, 759, 767, 775, 783, 791, 798, 806, 815, 823, 831, 839
  .short 847, 856, 864, 872, 880, 888, 897, 906, 914, 922, 932, 940, 949, 957, 966, 975
  .short 984, 992, 1002, 1011, 1019, 1028, 1038, 1047, 1056, 1066, 1075, 1084, 1093, 1103, 1112, 1121
  .short 1131, 1141, 1150, 1160, 1169, 1179, 1189, 1199, 1208, 1219, 1228, 1238, 1249, 1258, 1269, 1279
  .short 1289, 1300, 1309, 1320, 1330, 1340, 1351, 1361, 1372, 1383, 1394, 1404, 1414, 1426, 1436, 1447
  .short 1458, 1469, 1480, 1491, 1502, 1513, 1524, 1536, 1546, 1558, 1569, 1581, 1592, 1603, 1614, 1626
  .short 1637, 1649, 1662, 1673, 1685, 1696, 1708, 1721, 1732, 1744, 1756, 1768, 1780, 1792, 1805, 1817
  .short 1829, 1841, 1854, 1866, 1879, 1891, 1903, 1916, 1929, 1941, 1954, 1967, 1980, 1992, 2005, 2018
  .short 2032, 2044, 2057, 2071, 2084, 2097, 2110, 2123, 2137, 2150, 2164, 2176, 2190, 2204, 2218, 2231
  .short 2245, 2259, 2273, 2287, 2301, 2314, 2328, 2342, 2356, 2370, 2384, 2399, 2413, 2427, 2441, 2456
  .short 2470, 2485, 2499, 2514, 2528, 2544, 2558, 2573, 2588, 2603, 2617, 2632, 2647, 2662, 2678, 2693
  .short 2708, 2723, 2738, 2754, 2769, 2784, 2800, 2816, 2831, 2846, 2862, 2878, 2894, 2909, 2926, 2941
  .short 2957, 2973, 2989, 3005, 3021, 3037, 3053, 3070, 3086, 3103, 3119, 3136, 3152, 3169, 3185, 3202
  .short 3218, 3235, 3252, 3269, 3285, 3303, 3320, 3337, 3354, 3372, 3388, 3406, 3422, 3440, 3458, 3474
  .short 3492, 3510, 3528, 3546, 3563, 3580, 3598, 3617, 3635, 3652, 3670, 3688, 3706, 3724, 3743, 3761
  .short 3779, 3798, 3815, 3835, 3852, 3872, 3889, 3909, 3927, 3946, 3965, 3984, 4002, 4021, 4040, 4059
  .short 4079, 4098, 4117, 4136, 4155, 4175, 4194, 4213, 4233, 4253, 4272, 4292, 4312, 4331, 4352, 4371
  .short 4391, 4411, 4431, 4452, 4471, 4492, 4512, 4532, 4552, 4573, 4593, 4614, 4635, 4655, 4676, 4697
  .short 4717, 4738, 4759, 4779, 4801, 4822, 4843, 4865, 4885, 4906, 4928, 4949, 4971, 4992, 5014, 5036
  .short 5057, 5079, 5101, 5122, 5144, 5166, 5188, 5210, 5232, 5255, 5277, 5299, 5321, 5343, 5366, 5389
  .short 5411, 5434, 5456, 5479, 5502, 5524, 5548, 5570, 5593, 5616, 5639, 5663, 5685, 5709, 5733, 5756
  .short 5779, 5803, 5826, 5850, 5874, 5897, 5921, 5945, 5969, 5993, 6016, 6042, 6065, 6089, 6113, 6138
  .short 6162, 6186, 6211, 6235, 6260, 6284, 6310, 6335, 6359, 6384, 6410, 6434, 6459, 6484, 6510, 6535
  .short 6561, 6586, 6611, 6637, 6662, 6688, 6713, 6739, 6764, 6791, 6817, 6842, 6869, 6895, 6921, 6948
  .short 6973, 7000, 7026, 7053, 7080, 7106, 7133, 7160, 7187, 7213, 7240, 7267, 7294, 7321, 7349, 7376
  .short 7403, 7430, 7458, 7485, 7513, 7541, 7568, 7595, 7624, 7652, 7679, 7708, 7735, 7764, 7791, 7820
  .short 7848, 7877, 7906, 7933, 7962, 7991, 8020, 8049, 8077, 8106, 8135, 8164, 8193, 8222, 8251, 8282
  .short 8311, 8340, 8369, 8399, 8429, 8459, 8488, 8518, 8548, 8579, 8608, 8639, 8668, 8699, 8728, 8759
  .short 8790, 8820, 8851, 8882, 8913, 8944, 8975, 9006, 9037, 9068, 9099, 9130, 9161, 9192, 9224, 9255
  .short 9286, 9319, 9350, 9381, 9414, 9445, 9478, 9510, 9542, 9574, 9607, 9638, 9671, 9704, 9736, 9769
  .short 9802, 9835, 9868, 9900, 9933, 9966, 9999, 10033, 10066, 10099, 10132, 10167, 10200, 10234, 10267, 10302
  .short 10336, 10369, 10404, 10438, 10471, 10506, 10540, 10575, 10610, 10644, 10679, 10713, 10748, 10783, 10818, 10852
  .short 10888, 10923, 10959, 10994, 11029, 11065, 11100, 11136, 11172, 11207, 11244, 11280, 11316, 11352, 11389, 11425
  .short 11460, 11498, 11534, 11571, 11607, 11644, 11681, 11718, 11754, 11792, 11829, 11866, 11903, 11941, 11979, 12017
  .short 12054, 12092, 12130, 12167, 12206, 12244, 12282, 12320, 12358, 12397, 12435, 12474, 12513, 12551, 12591, 12629
  .short 12668, 12707, 12746, 12786, 12825, 12865, 12903, 12943, 12984, 13022, 13063, 13103, 13143, 13184, 13223, 13263
  .short 13304, 13344, 13385, 13425, 13466, 13507, 13549, 13590, 13630, 13671, 13712, 13755, 13796, 13837, 13879, 13920
  .short 13962, 14004, 14046, 14088, 14131, 14173, 14216, 14257, 14300, 14343, 14386, 14428, 14471, 14514, 14558, 14601
  .short 14644, 14688, 14731, 14775, 14818, 14862, 14906, 14949, 14993, 15038, 15082, 15126, 15172, 15216, 15260, 15305
  .short 15350, 15395, 15440, 15485, 15530, 15576, 15620, 15666, 15712, 15758, 15803, 15849, 15895, 15942, 15988, 16035
  .short 16080, 16126, 16173, 16219, 16268, 16314, 16361, 16408, 16455, 16502, 16551, 16598, 16645, 16694, 16741, 16788
  .short 16837, 16885, 16934, 16981, 17030, 17078, 17127, 17177, 17225, 17274, 17324, 17373, 17421, 17471, 17521, 17570
  .short 17620, 17670, 17720, 17770, 17820, 17871, 17921, 17971, 18022, 18074, 18124, 18175, 18225, 18278, 18328, 18379
  .short 18432, 18483, 18535, 18586, 18639, 18690, 18743, 18796, 18847, 18900, 18954, 19005, 19058, 19112, 19165, 19219
  .short 19271, 19324, 19378, 19432, 19485, 19539, 19593, 19647, 19703, 19757, 19811, 19866, 19920, 19976, 20031, 20085
  .short 20142, 20197, 20251, 20308, 20363, 20420, 20475, 20532, 20588, 20644, 20701, 20758, 20814, 20871, 20928, 20986
  .short 21042, 21099, 21157, 21215, 21273, 21331, 21389, 21447, 21505, 21563, 21621, 21682, 21740, 21799, 21857, 21916
  .short 21977, 22035, 22094, 22155, 22214, 22275, 22335, 22396, 22455, 22517, 22576, 22638, 22699, 22759, 22821, 22883
  .short 22943, 23005, 23067, 23129, 23191, 23254, 23316, 23379, 23440, 23502, 23567, 23630, 23693, 23756, 23819, 23882
  .short 23946, 24011, 24075, 24138, 24204, 24268, 24331, 24397, 24461, 24527, 24592, 24658, 24722, 24789, 24853, 24920
  .short 24987, 25052, 25119, 25186, 25251, 25318, 25385, 25453, 25520, 25588, 25656, 25723, 25791, 25859, 25928, 25996
  .short 26064, 26132, 26201, 26270, 26340, 26409, 26478, 26547, 26618, 26688, 26757, 26828, 26898, 26970, 27039, 27111
  .short 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181, 27181
