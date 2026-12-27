// The game's busiest small loops
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306
#define P1  0x002308
#define t0  <0xf0
#define t1  <0xf2
#define t2  <0xf4
#define t3  <0xf6
#define t4  <0xf8
#define t5  <0xfa

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

.section .rodata.sa1_bits,"a",@progbits
.globl sa1_bits
sa1_bits:
  .byte 1, 2, 4, 8, 16, 32, 64, 128

// int16_t sa1_side(int16_t a, int16_t b, int16_t c, int16_t d): 0 if a * b < c * d, 2 if they
// are the same, otherwise 1
FN sa1_side
  sta >MA
  txa
  sta >MB
  tya
  tax
  nop
  lda >P0
  sta t0
  lda >P1
  sta t1
  txa
  sta >MA
  lda <__rc2
  sta >MB
  nop
  lda t1
  tax
  sec
  sbc >P1
  bne 1f
  lda t0                // the high words are the same
  cmp >P0
  beq 2f
  bcc 3f
  lda #mos16(1)
  rtl
2:
  lda #mos16(2)
  rtl
1:
  bvc 1f
  eor #mos16(32768)
1:
  bmi 3f
  lda #mos16(1)
  rtl
3:
  lda #mos16(0)
  rtl

// int16_t sa1_offview(int16_t x, int16_t y): whether R_ProjectSprite would surely not draw a thing
// there: it is behind the view, or beside it by more than any thing's picture reaches to a side
// (SPRITE_SIDE, tools/mkrom.py) and what is lost here in fractions. A map is below 8192 units wide.
#define SPRITE_SIDE 128
FN sa1_offview
  sec
  sbc mos16(viewx+2)
  asl
  asl
  sta >MA
  lda mos16(viewcos14)
  sta >MB
  txa
  sec
  sbc mos16(viewy+2)
  asl
  asl
  tax
  lda >P1
  sta t0                // the depth
  lda mos16(viewsin14)
  sta >MB
  nop
  nop
  nop
  lda >P1
  sta t1                // and to the right
  txa
  sta >MA
  lda mos16(viewsin14)
  sta >MB
  clc
  lda t0
  nop
  adc >P1
  sta t0
  bmi 1f
  lda mos16(viewcos14)
  sta >MB
  sec
  lda t1
  nop
  sbc >P1
  bpl 2f
  eor #mos16(65535)
  inc
2:
  sec
  sbc #mos16(SPRITE_SIDE+12)
  bcc 2f
  sec
  sbc t0
  bcc 2f
  lsr t0                // the depth's 32nd part, as the scale has rounded depth
  lsr t0
  lsr t0
  lsr t0
  lsr t0
  cmp t0
  bcc 2f
  beq 2f
1:
  lda #mos16(1)
  rtl
2:
  lda #mos16(0)
  rtl

// boolean sa1_rotate(zref_t thing): sa1_tz, how deep in the view it is, and sa1_tx, how far to the
// right; 0 if that is out of sight. As C has it, with the sum of FixedMul(place, viewcos) and
// FixedMul(place, viewsin). Both factors are taken as 65536 * high + low with a signed low half:
// then the high word of low * low is rounded down as it has to be, and cos and sin have a high half
// of -1, 0 or 1.
#undef xl
#define xl  <0x80
#define xh  <0x82
#define xr  <0x84
#define yl_ <0x86
#define yh_ <0x88
#define yr  <0x8a
#define ch  <0x8c
#define r0  <0x8e
#define r1  <0x90
#define s0  <0x92
#define s1  <0x94
#define v0  <0x96
.macro TIMES lo, hi, round      // r1:r0 = \hi:\lo * the factor whose low half is in MA, high in ch
  lda \lo
  sta >MB
  ldx \round
  ldy #mos16(0)
  lda >P1
  sta r0
  bpl 91f
  dey
91:
  txa
  sta >MB
  clc
  lda r0
  nop
  adc >P0
  sta r0
  tya
  adc >P1
  sta r1
  lda ch
  beq 93f
  bmi 92f
  clc
  lda r0
  adc \lo
  sta r0
  lda r1
  adc \hi
  sta r1
  bra 93f
92:
  sec
  lda r0
  sbc \lo
  sta r0
  lda r1
  sbc \hi
  sta r1
93:
.endm
.macro FACTOR v                 // to MA and ch
  lda mos16(\v)
  sta >MA
  asl
  lda mos16(\v+2)
  adc #mos16(0)
  sta ch
.endm
FN sa1_rotate
  tax
  phd
  lda #mos16(768)
  tcd
  sec
  lda mos16(0), x
  sbc mos16(viewx)
  sta xl
  lda mos16(2), x
  sbc mos16(viewx+2)
  sta xh
  lda xl
  asl
  lda xh
  adc #mos16(0)
  sta xr
  sec
  lda mos16(4), x
  sbc mos16(viewy)
  sta yl_
  lda mos16(6), x
  sbc mos16(viewy+2)
  sta yh_
  lda yl_
  asl
  lda yh_
  adc #mos16(0)
  sta yr
  FACTOR viewcos
  TIMES xl, xh, xr
  lda r0
  sta s0
  lda r1
  sta s1
  TIMES yl_, yh_, yr
  lda r0                        // y * cos, for later
  sta v0
  lda r1
  pha
  FACTOR viewsin
  TIMES yl_, yh_, yr
  pla
  sta yr
  clc
  lda s0
  adc r0
  sta mos16(sa1_tz)
  sta s0
  lda s1
  adc r1
  sta mos16(sa1_tz+2)
  sta s1
  cmp #mos16(4)                 // MINZ, MAXZ; unsigned, so nothing behind either
  bcc 2f
  cmp #mos16(1280)
  bcc 1f
  bne 2f
  lda s0
  beq 1f
2:
  jmp .Lout
1:
  TIMES xl, xh, xr
  sec
  lda r0
  sbc v0
  sta mos16(sa1_tx)
  tax
  lda r1
  sbc yr
  sta mos16(sa1_tx+2)
  bpl 1f                        // |tx| > tz * 4?
  eor #mos16(65535)
  tay
  txa
  eor #mos16(65535)
  inc
  tax
  bne 2f
  iny
2:
  tya
1:
  sta r1
  stx r0
  asl s0
  rol s1
  asl s0
  rol s1
  lda s0
  cmp r0
  lda s1
  sbc r1
  bcc .Lout
  pld
  lda #mos16(1)
  rtl
.Lout:
  pld
  lda #mos16(0)
  rtl

// void sa1_project(uint16_t thing, int16_t lightlevel): R_ProjectSprite
#define jfr    0x80     // the spriteframe_t, 18 bytes: 8 lumps, which are flipped, are there 8
#define jfrh   <0x82
#define jpt    0x84     // the picture
#define jpth   <0x86
#define jtl    <0x88    // tx, its low word signed
#define jth    <0x8a
#define jsh    <0x8c    // the scale's upper word, its low one signed
#define jxl    <0x8e
#define jx1    <0x90
#define jwl    <0x92    // the width on the screen
#define jwh    <0x94
#define jtab   <0x96    // the depth's place in the tables
#define jthing <0x98
#define jlight <0x9a
#define jbits  <0x9c
#define jrot   <0x9e
#define jflip  <0xe0
#define jlump  <0xe2
#define jwidth <0xe4
#define jtopo  <0xe6
#define jp     0xe8
#define jph    <0xea
#define jx2    <0xec
#define jil    <0xee
#define jih    <0xf0
#define ja     <0xf2
#define jb     <0xf4
#define jml    <0xf6
#define jmh    <0xf8
#define MODE   0x002250
#define near(v) mos16(v)
FN sa1_project
  phd
  pha
  lda #mos16(768)
  tcd
  pla
  sta jthing
  stx jlight
  jsl sa1_rotate
  cmp #mos16(0)
  bne .Linsight
  pld
  rtl
.Linsight:

  // The picture
  ldx jthing
  lda near(38), x               // the frame
  and #mos16(127)
  asl
  sta ja
  asl
  asl
  asl
  adc ja
  sta ja
  lda near(15), x               // the sprite, of 23 frames
  and #mos16(255)
  sta >MA
  lda #mos16(414)
  sta >MB
  clc
  lda ja
  nop
  adc >P0
  adc near(sprites)
  sta <jfr
  lda near(sprites+2)
  adc #mos16(0)
  sta jfrh
  stz jrot
  ldy #mos16(16)
  lda [jfr], y
  tay
  cmp #mos16(256)
  bcc 1f
  sty jbits
  lda near(2), x
  sta <0x60
  lda near(6), x
  sta <0x62
  jsl sa1_angle
  ldx jthing
  sec
  sbc near(26), x
  clc
  adc #mos16(0x9000)
  xba
  and #mos16(0xe0)
  lsr
  lsr
  lsr
  lsr
  lsr
  sta jrot
  ldy jbits
1:
  tya
  ldx jrot
  and >sa1_bits, x
  and #mos16(255)
  sta jflip
  txa
  asl
  tay
  lda [jfr], y
  sta jlump
  asl
  asl
  asl
  asl
  adc near(fileinfo)
  sta <jp
  lda near(fileinfo+2)
  adc #mos16(0)
  sta jph
  lda [jp]
  clc
  adc near(doom_iwad)
  sta <jpt
  ldy #mos16(2)
  lda [jp], y
  adc near(doom_iwad+2)
  sta jpth

  // Its edges
  ldy #mos16(6)
  lda [jpt], y
  sta jtopo
  lda [jpt]
  sta jwidth
  ldy #mos16(4)
  lda [jpt], y
  ldx jflip
  beq 1f
  eor #mos16(65535)
  sec
  adc jwidth
1:
  sta ja
  lda near(sa1_tx)
  sta jtl
  asl
  lda near(sa1_tx+2)
  adc #mos16(0)
  sec
  sbc ja
  sta jth
  lda near(sa1_tz+2)
  sec
  sbc #mos16(4)
  asl
  asl
  sta jtab
  tax
  lda >sa1_xscales, x
  sta >MA
  asl
  lda >sa1_xscales+2, x
  adc #mos16(0)
  sta jsh
  lda jtl
  sta >MB
  ldy #mos16(0)
  lda jth
  lda >P1
  sta jxl
  bpl 1f
  dey
1:
  lda jth
  sta >MB
  clc
  lda jxl
  nop
  adc >P0
  sta jxl
  tya
  adc >P1
  sta jx1
  lda jwidth
  sta >MB
  lda jsh
  tay
  lda >P0
  sta jwl
  lda >P1
  sta jwh
  tya
  beq 1f
  sta >MA                       // nearer than 80
  lda jtl
  sta >MB
  clc
  lda jxl
  nop
  adc >P0
  sta jxl
  lda jx1
  adc >P1
  sta jx1
  lda jth
  sta >MB
  clc
  lda jx1
  nop
  adc >P0
  sta jx1
  lda jwidth
  sta >MB
  clc
  lda jwh
  nop
  adc >P0
  sta jwh
1:
  lda jx1
  clc
  adc #mos16(27)
  sta jx1
  sec
  sbc #mos16(55)
  bpl .Lgone                    // off the right side
  clc
  lda jxl
  adc jwl
  lda jx1
  adc jwh
  dec
  sta jx2
  bmi .Lgone                    // off the left one
  cmp jx1                       // less than a column: this one
  bpl 1f
  lda jx1
  sta jx2
1:
  lda jwh                       // at most 5/8 of a column, 1 1/4 of 108
  bmi .Lgone
  bne 1f
  lda jwl
  cmp #mos16(0xa001)
  bcc .Lgone
1:
  lda near(num_vissprite)
  cmp #mos16(8)
  bcc 1f
.Lgone:
  pld
  rtl
1:
  inc near(num_vissprite)
  asl                           // 42 bytes each
  sta ja
  asl
  asl
  sta jb
  asl
  asl
  adc jb
  adc ja
  adc #mos_ptr32_lo16(vissprites)
  tay                           // Y stays there

  ldx jtab
  lda >sa1_yscales, x
  sta near(20), y
  lda >sa1_yscales+2, x
  sta near(22), y
  lda >sa1_iscales, x
  sta jil
  lda >sa1_iscales+2, x
  sta jih
  ldx jthing
  lda near(0), x
  sta near(4), y
  lda near(2), x
  sta near(6), y
  lda near(4), x
  sta near(8), y
  lda near(6), x
  sta near(10), y
  lda near(22), x
  sta near(14), y
  lda near(20), x
  sta near(12), y
  sec
  sbc near(viewz)
  sta near(28), y
  lda near(22), x
  sbc near(viewz+2)
  clc
  adc jtopo
  sta near(30), y
  lda jtopo
  sta near(36), y
  lda jlump
  sta near(34), y

  // tz / (144 << 7), which is (tz >> 8) / 72: from its upper bits, then from the rest and 4 more
  lda #mos16(1)
  sta >MODE
  lda near(sa1_tz+2)
  asl
  asl
  asl
  asl
  sta ja
  lda near(sa1_tz)
  xba
  and #mos16(255)
  sta jb
  lsr
  lsr
  lsr
  lsr
  ora ja
  sta >MA
  lda #mos16(72)
  sta >MB
  lda jb
  and #mos16(15)
  sta jb
  lda >P0
  asl
  asl
  asl
  asl
  sta ja
  lda >P1
  asl
  asl
  asl
  asl
  ora jb
  sta >MA
  lda #mos16(72)
  sta >MB
  clc
  lda ja
  nop
  nop
  adc >P0
  sta near(32), y
  lda #mos16(0)
  sta >MODE

  // Its columns, and where in the picture they start
  lda jx2
  cmp #mos16(54)
  bcc 1f
  lda #mos16(53)
1:
  sta near(2), y
  stz jml
  stz jmh
  lda jx1
  bpl 1f
  eor #mos16(65535)
  inc
  sta >MA
  sta ja
  lda jil
  sta >MB
  asl
  lda #mos16(0)
  bcc 2f
  lda ja
2:
  clc
  adc >P1
  sta jmh
  lda >P0
  sta jml
  lda jih
  sta >MB
  clc
  lda jmh
  nop
  adc >P0
  sta jmh
  lda #mos16(0)
1:
  sta near(0), y
  lda jflip
  bne 1f
  lda jml
  sta near(16), y
  lda jmh
  sta near(18), y
  lda jil
  sta near(24), y
  lda jih
  sta near(26), y
  bra 2f
1:
  lda #mos16(65535)
  sec
  sbc jml
  sta near(16), y
  lda jwidth
  dec
  sbc jmh
  sta near(18), y
  lda #mos16(0)
  sec
  sbc jil
  sta near(24), y
  lda #mos16(0)
  sbc jih
  sta near(26), y
2:

  // Its light
  lda near(30), x
  and #mos16(4)                 // MF_SHADOW
  beq 1f
  lda #mos16(0)
  sta near(38), y
  sta near(40), y
  pld
  rtl
1:
  lda near(fixedcolormap)
  ora near(fixedcolormap+2)
  beq 1f
  lda near(fixedcolormap)
  sta near(38), y
  lda near(fixedcolormap+2)
  sta near(40), y
  pld
  rtl
1:
  lda near(38), x
  and #mos16(128)               // FF_FULLBRIGHT
  beq 1f
  lda near(fullcolormap)
  sta near(38), y
  lda near(fullcolormap+2)
  sta near(40), y
  pld
  rtl
1:
  phy
  lda jlight
  pea mos16(0)
  pld
  jsl R_LoadColorMap
  ply
  lda <0x42
  sta near(38), y
  lda <0x44
  sta near(40), y
  pld
  rtl

// uint16_t sa1_inview(uint16_t k, uint16_t end): the map things of a sector that are at rest and
// that sa1_offview does not rule out: from place k in tllist on the first one, which goes to $0384,
// and returns the place after it, or 0
#define tlthings [0xc2]
#define inplace  [0xc5]
#define tllist   [0xcb]
#define iend  <0x80
#define ik    <0x82
#define it    <0x84
#define ibits <0x86
#define idx   <0x88
#define idy   <0x8a
#define ideep <0x8c
#define iside <0x8e
FN sa1_inview
  phd
  pha
  lda #mos16(768)
  tcd
  txa
  asl
  sta iend
  pla
  asl
  tay
.Linview:
  cpy iend
  bcc 1f
  pld
  lda #mos16(0)
  rtl
1:
  lda tllist, y
  sta it
  iny
  iny
  sty ik
  lsr
  lsr
  lsr
  tay
  lda inplace, y
  sta ibits
  lda it
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and ibits
  and #mos16(255)
  bne 1f
.Lnotinview:
  ldy ik
  bra .Linview
1:
  lda it                        // 14 bytes each
  asl
  asl
  asl
  sec
  sbc it
  asl
  tay
  lda tlthings, y
  sec
  sbc near(viewx+2)
  asl
  asl
  sta idx
  iny
  iny
  lda tlthings, y
  sec
  sbc near(viewy+2)
  asl
  asl
  sta idy
  lda near(viewcos14)
  sta >MA
  lda idx
  sta >MB
  nop
  nop
  nop
  lda >P1
  sta ideep
  lda idy
  sta >MB
  nop
  nop
  nop
  lda >P1
  sta iside
  lda near(viewsin14)
  sta >MA
  lda idy
  sta >MB
  clc
  lda ideep
  nop
  adc >P1
  sta ideep
  bmi .Loutofview
  lda idx
  sta >MB
  nop
  nop
  nop
  lda >P1
  sec
  sbc iside
  bpl 2f
  eor #mos16(65535)
  inc
2:
  sec
  sbc #mos16(SPRITE_SIDE+12)
  bcc 2f
  sec
  sbc ideep
  bcc 2f
  lsr ideep
  lsr ideep
  lsr ideep
  lsr ideep
  lsr ideep
  cmp ideep
  bcc 2f
  beq 2f
.Loutofview:
  ldy ik
  jmp .Linview
2:
  lda ik
  lsr
  pld
  rtl

// void sa1_addsprites(uint16_t sector, int16_t light): the things in a sector that has not been seen
// in this view yet to the vissprites
#define asec   near(sa1_adding)
#define alight near(sa1_adding+2)
#define athing near(sa1_adding+4)
#define aend   near(sa1_adding+6)
#define afloor near(sa1_adding+8)
#define afloorh near(sa1_adding+10)
#define mo     sa1_shown
#define MISC0  15       // MT_MISC0
// D = $0300 for these
#define hslot  <0x86
#define hinfo  <0x88
#define htype  <0x8a
#define hstate <0x8c
#define htics  <0x8e
FN sa1_addsprites
#ifdef NOSPR
  rtl
#endif
                        // sa1_project takes 8 in a view: no more to look at
  ldy near(num_vissprite)
  cpy #mos16(8)
  bcc 1f
  rtl
1:
  sta asec
  stx alight
  lsr
  lsr
  lsr
  clc
  adc near(_g_secbits)
  tay
  lda asec
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and #mos16(255)
  ora near(0), y
  sta near(0), y
  lda #mos16(64)        // CHECKED_ALL
  sta near(checkedn)
  lda asec
  and #mos16(15)        // SECBUCKETS
  asl
  adc near(_g_secthings)
  tax
  lda near(0), x
  beq .Lchaindone
.Lchained:
  tax
  stx athing
  lda near(_g_subsecsector)
  sta t0
  lda near(_g_subsecsector+2)
  sta t1
  ldy near(12), x
  lda [0xf0], y
  and #mos16(255)
  cmp asec
  bne .Lnextchained
  lda near(2), x         // every form has its place here
  tay
  lda near(6), x
  tax
  tya
  jsl sa1_offview
  cmp #mos16(0)
  bne .Lnextchained
  ldx athing
  lda near(14), x
  and #mos16(0xc0)
  bne .Lform
  txa
  ldx alight
  jsl sa1_project
.Lnextchained:
  lda near(num_vissprite)
  cmp #mos16(8)
  bcs .Lallofthem
  ldx athing
  lda near(8), x
  bne .Lchained
  bra .Lchaindone
.Lform:
  tay
  lda athing
  sta <__rc2
  lda #mos16(64)
  sta <__rc4
  lda alight
  cpy #mos16(0x40)
  bne 1f
  jsl R_ProjectRest
  bra .Lnextchained
1:
  jsl R_ProjectEffect
  bra .Lnextchained

.Lallofthem:
  rtl
.Lchaindone:            // and those that are where the map has put them
  lda asec
  asl
  asl
  asl
  adc near(_g_sectors)
  tax
  stz afloor
  lda near(0), x
  cmp #mos16(32768)
  ror
  ror afloor
  cmp #mos16(32768)
  ror
  ror afloor
  sta afloorh
  lda near(tlsectorfirst)
  sta t0
  lda near(tlsectorfirst+2)
  sta t1
  lda asec
  asl
  tay
  iny
  iny
  lda [0xf0], y
  sta aend
  dey
  dey
  lda [0xf0], y
.Lresting:
  ldx near(num_vissprite)
  cpx #mos16(8)
  bcs .Lallofthem
  ldx aend
  jsl sa1_inview        // its number to $84 of its direct page
  tay
  bne 1f
  rtl
1:
  sta athing
  phd
  lda #mos16(768)
  tcd
  lda it
  asl
  asl
  asl
  sec
  sbc it
  asl
  tay
  lda tlthings, y
  sta near(mo+2)
  iny
  iny
  lda tlthings, y
  sta near(mo+6)
  iny
  iny
  lda tlthings, y
  tax
  xba
  and #mos16(7)         // ANGLE45
  xba
  asl
  asl
  asl
  asl
  asl
  sta near(mo+26)
  txa
  and #mos16(255)
  sta htype
  sta >MA
  lda #mos16(46)        // of mobjinfo_t
  sta >MB
  tya
  sec
  adc near(skillgroup)
  adc near(skillgroup)
  inc
  tay
  lda >P0
  sta hinfo
  tax
  lda tlthings, y
  sta hslot
  lda >mobjinfo+26, x   // spawnstate
  sta hstate
  ldy htype
  cpy #mos16(MISC0)
  bcs .Lstatic
  lda hslot             // a monster asleep?
  asl
  adc near(loadrefs)
  tay
  lda near(0), y
  beq 1f
.Lother:
  lda it
  ldx alight
  phd
  pea mos16(0)
  pld
  jsl R_ShowOther
  pld
  pld
  lda athing
  jmp .Lresting
1:
  lda hslot
  clc
  adc near(sleeprec)
  tay
  lda near(0), y
  lsr
  lsr
  lsr
  lsr
  and #mos16(7)
  clc
  adc hstate
  sta hstate
  lda >mobjinfo+14, x
  sta near(mo+30)
  jmp .Lpicture
.Lstatic:               // what never thinks
  lda >mobjinfo+14, x
  ora #mos16(0x2000)     // MF_STATIC
  sta near(mo+30)
  lda hslot
  lsr
  lsr
  lsr
  clc
  adc near(staticmoved)
  tay
  lda hslot
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and near(0), y
  and #mos16(255)
  bne .Lother
  lda hstate
  asl
  adc hstate
  asl
  tax
  lda >states+2, x      // tics
  and #mos16(255)
  beq .Lpicture
  bit #mos16(128)
  bne .Lpicture
  lda hslot
  lsr
  php
  clc
  adc near(statictics)
  tay
  lda near(0), y
  plp
  bcc 1f
  lsr
  lsr
  lsr
  lsr
1:
  and #mos16(15)
  sta htics
  lda near(staticclock+2)
  bne .Lother2
  lda near(staticclock)
  sec
  sbc htics
  bcc .Lpicture
  bmi .Lother2
  tay
  lda htype             // cycles[type]
  asl
  adc htype
  asl
  tax
  lda >cycles+4, x      // at
  beq .Lother2
  lda #mos16(1)
  sta >MODE
  tya
  sta >MA
  lda >cycles+2, x      // period
  sta >MB
  lda >cycles+4, x
  dec
  clc
  adc >P1
  asl
  tax
  lda #mos16(0)
  sta >MODE
  lda >phases, x
  sta hstate
  bra .Lpicture
.Lother2:
  jmp .Lother
.Lpicture:
  lda hstate
  asl
  adc hstate
  asl
  tax
  lda >states, x        // sprite, frame
  tay
  xba
  and #mos16(255)
  sta near(mo+38)
  tya
  xba
  and #mos16(0xff00)
  ora htype
  sta near(mo+14)
  ldx hinfo
  lda >mobjinfo+12, x
  sta near(mo+28)
  lda afloor
  sta near(mo+20)
  lda afloorh
  sta near(mo+22)
  pld
  lda #mos_ptr32_lo16(mo)
  ldx alight
  jsl sa1_project
  lda athing
  jmp .Lresting
