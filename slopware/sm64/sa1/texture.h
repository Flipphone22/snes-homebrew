// Textures: texture(), texture_plane(), texture_lines() of game/render.c. Included by render.S.
// Their variables are the page $0500, where D is in here
#undef ww
#define TEX 0x0500
#define xr00 0x00       /* the camera's axes: from render_view, or a mesh's (mesh_draw) */
#define xr01 0x02
#define xr02 0x04
#define xr10 0x06
#define xr11 0x08
#define xr12 0x0a
#define xr20 0x0c
#define xr21 0x0e
#define xr22 0x10
#define den0 <0x12
#define den1 <0x14
#define den2 <0x16
#define su0  <0x18
#define su1  <0x1a
#define su2  <0x1c
#define sv0  <0x1e
#define sv1  <0x20
#define sv2  <0x22
#define side <0x24
#define atu  <0x26
#define atv  <0x28
#define used 0x2e       /* the texture, 3 bytes: the bank for good */
#define tu0  <0x2a      /* u and v for the point 0, 0 of the picture */
#define tv0  <0x2c
#define uu   <0x32
#define vv   <0x34
#define du   <0x36
#define dv   <0x38
#define step <0x3a
#define vec  0x3c
#define n    <0x3e
#define r    <0x40
#define l    <0x42
#define e    <0x44
#define yy   <0x46
#define deny <0x48
#define suy  <0x4a
#define svy  <0x4c
#define xx   <0x4e
#define olds <0x54
#define tcolor <0x56
#define tbottom <0x58
#define a0   <0x5a
#define a1   <0x5c
#define nx   0x5e
#define ny   0x60
#define nz   0x62
#define dhigh <0x64
#define tback <0x66
#define first <0x68
#define tbm  <0x6a
#define line <0x6c      /* its address in the window */
#define pmaps 0x70      /* 3 bytes, from render_level */
#define tflag 0x74      /* 0: plain; or 1 + the place of its map */
#define tlimit 0x76     /* from render_view: TEXTURE_DEPTH, 0 for no textures */
#define back_to 0x7a
#define ds   <0x9c
#define pu0  <0x9e
#define pu1  <0xa0
#define pv0  <0xa2
#define pv1  <0xa4
#define halved <0xa6
#define ax   <0xaa
#define ay   <0xac
#define aau  <0xae
#define aav  <0xb0
#define adxu <0xb2
#define adxv <0xb4
#define adyu <0xb6
#define adyv <0xb8
#define bw   <0xba      /* 1: the other way */
#define zz   <0x50
#define dd   <0xbe
#define tslots 0xc0     /* 3 bytes, from render_level: render_slots */
#define tmask <0xc4     /* the bits that say which texel */
#define tda  <0xc6
#define tdb  <0xc8
#define thismap <0x52
#define lastmap <0x6e   /* the polygon the sums are of: its tflag, + 0x8000 from behind; 0 from render_view */
#define tsmall <0xbc    /* from render_small: what fits into a smaller box is plain */
#define tfar <0xd4      /* from render_level: sFarthest */
#define tpend 0xd6      /* the lines above this one get the plain colour afterwards; 0: none */
#define ta   <0xd8
#define tb   <0xda
#define FINE 1536        /* in game/render.c too: fine_from */
#define cam(i) mos16(0x0208+2*(i))

// a * b, a may be in MA already
.macro BY a, b
  .ifnb \a
  lda \a
  sta MA
  .endif
  lda \b
  sta MB
  nop
  nop
  lda PH
.endm

// The products' sum: the multiplier adds up while $2250 is 2, and begins anew when that is written. X: 2
#define MC mos16(0x2250)
.macro SUM3 i0, i1, i2, r0, r1, r2
  stx MC
  lda \i0
  sta MA
  lda \r0
  sta MB
  .ifnb \r1
  lda \i1
  sta MA
  lda \r1
  sta MB
  .endif
  lda \i2
  sta MA
  lda \r2
  sta MB
  nop
  nop
  lda P0
  asl
.endm

// 1/4096 of the product less \lo, \hi, 16 bits of it
.macro P12LESS lo, hi
  sec
  lda P0
  sbc \lo
  sta a0
  lda PH
  sbc \hi
  asl
  asl
  asl
  asl
  sta a1
  lda a0
  xba
  lsr
  lsr
  lsr
  lsr
  and #mos16(15)
  ora a1
.endm

// A: den; the distance to A, 8 for a unit; MA: side
.macro AWAY
  bmi 1f
  cmp #mos16(4096)
  bcs 3f
  cmp #mos16(1024)
  bcs 2f
1:
  lda #mos16(1024)
2:
  asl
  asl
  asl
  tax
  lda >ROM_ZTABLE, x
  sta MB
  nop
  nop
  lda PH
  cmp #mos16(8192)
  bcc 1f
  lda #mos16(8191)
1:
  asl
  asl
  bra 4f
3:
  asl
  tax
  lda >ROM_ZTABLE, x
  sta MB
  nop
  nop
  lda PH
4:
.endm

.macro PACK u, v        // to a word: v >> 1's high half, u's
  lda \v
  lsr
  sta a0
  lda \u
  xba
  eor a0
  and #mos16(0xff)
  eor a0
.endm

// Two words of 1/65536 to what a pair of pixels adds to a place, rounded
.macro STEP u, v, to
  lda \u
  clc
  adc #mos16(128)
  xba
  and #mos16(0xff)
  bit #mos16(0x80)
  beq 7f
  ora #mos16(0xff00)
7:
  sta a0
  lda \v
  clc
  adc #mos16(256)
  lsr
  and #mos16(0x7f00)
  clc
  adc a0
  sta \to
.endm

// D: $0200. The polygon's lines, as .Lspans, with the texture that tflag tells
texture_spans:
  ldy polyy
  lda [pnx], y
  sta mos16(TEX+nx)
  lda [pny], y
  sta mos16(TEX+ny)
  lda [pnz], y
  sta mos16(TEX+nz)
  lda [pd], y
  inc
  sta mos16(TEX+0x64)
  lda back
  sta mos16(TEX+0x66)
  lda bottom
  sta mos16(TEX+0x58)
  lda color
  sta mos16(TEX+0x56)
  lda bm
  sta mos16(TEX+0x6a)
  ldx top
  lda #mos16(TEX)
  tcd
  stx r
  stx first
  tsc
  sta olds

  ldx mos16(0x0200+0x4e) // n2: the corners' words, and the first once more. From where to where do they go?
  lda mos16(0x0200+px-2), x
  sta <0x78
  sta <0xa8
  dex
  dex
1:
  lda mos16(0x0200+px-2), x
  cmp <0x78
  bpl 2f
  sta <0x78
  bra 3f
2:
  cmp <0xa8
  bmi 3f
  sta <0xa8
3:
  dex
  dex
  bne 1b
  lda <0xa8             // too small for it?
  sec
  sbc <0x78
  SHR4
  sta MA
  lda tbottom
  sec
  sbc r
  sta MB
  nop
  nop
  lda P0
  cmp tsmall
  bcs 1f
  jmp .Lnotexture
1:
  lda tback
  beq 1f
  lda #mos16(0x8000)
1:
  ora <tflag
  sta thismap
  cmp lastmap
  bne 1f
  jmp .Lknown
1:
  ldx #mos16(2)
  SUM3 cam(0), cam(1), cam(2), <nx, <ny, <nz // how far is the camera from its plane
  lda <tflag
  dec
  clc
  adc #mos16(18)
  tay
  sec
  lda P0
  sbc [pmaps], y
  sta a0
  lda PH
  sbc dhigh
  sta a1
  lda tback
  beq 1f
  sec
  lda #mos16(0)
  sbc a0
  sta a0
  lda #mos16(0)
  sbc a1
  sta a1
1:
  stz halved
  lda a1
  bpl 1f                // behind
.Lnotexture:
  stz MC
  stz <tflag
  lda #mos16(0x0200)
  tcd
  lda bottom
  jmp plain_spans
2:
  lsr a1
  ror a0
  inc halved
  lda a1
1:
  cmp #mos16(250)
  bcs 2b
  lda <0x5b             // the middle word, >> 1
  lsr
  sta side
  SUM3 <nx, <ny, <nz, <xr00, <xr01, <xr02
  lda PH
  rol
  sta den0
  SUM3 <nx, <ny, <nz, <xr10, <xr11, <xr12
  lda PH
  rol
  sta den1
  SUM3 <nx, <ny, <nz, <xr20, <xr21, <xr22
  lda PH
  rol
  sta den2
  lda tback
  bne 1f
  .irp i, 0x12, 0x14, 0x16
  lda <\i
  eor #mos16(0xffff)
  inc
  sta <\i
  .endr
1:
  ldx halved
  beq 1f
2:
  .irp i, 0x12, 0x14, 0x16
  lda <\i
  cmp #mos16(0x8000)
  ror
  sta <\i
  .endr
  dex
  bne 2b
1:
  lda <tflag            // the map
  dec
  tay
  .irp i, 0, 1, 2, 3, 4, 5, 6, 7, 8
  lda [pmaps], y
  sta <0x80+2*\i
  .if \i < 8
  iny
  iny
  .endif
  .endr
  ldx #mos16(2)
  SUM3 <0x80, <0x82, <0x84, <xr00, <xr01, <xr02
  sta a0
  lda PH
  rol
  asl a0
  rol
  sta su0
  SUM3 <0x80, <0x82, <0x84, <xr10, <xr11, <xr12
  sta a0
  lda PH
  rol
  asl a0
  rol
  sta su1
  SUM3 <0x80, <0x82, <0x84, <xr20, <xr21, <xr22
  sta a0
  lda PH
  rol
  asl a0
  rol
  sta su2
  SUM3 <0x86, <0x88, <0x8a, <xr00, <xr01, <xr02
  sta a0
  lda PH
  rol
  asl a0
  rol
  sta sv0
  SUM3 <0x86, <0x88, <0x8a, <xr10, <xr11, <xr12
  sta a0
  lda PH
  rol
  asl a0
  rol
  sta sv1
  SUM3 <0x86, <0x88, <0x8a, <xr20, <xr21, <xr22
  sta a0
  lda PH
  rol
  asl a0
  rol
  sta sv2
  SUM3 cam(0), cam(1), cam(2), <0x80, <0x82, <0x84
  sta a0                // >> 5
  lda PH
  rol
  asl a0
  rol
  asl a0
  rol
  sta a1
  lda <0x5b
  clc
  adc <0x8c
  sta atu
  SUM3 cam(0), cam(1), cam(2), <0x86, <0x88, <0x8a
  sta a0                // >> 5
  lda PH
  rol
  asl a0
  rol
  asl a0
  rol
  sta a1
  lda <0x5b
  clc
  adc <0x8e
  sta atv
  stz MC
  lda thismap
  sta lastmap
.Lknown:
  // is a part of it too far away? cut()
  stz <tpend
  lda den0
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  sta a0
  lda den1
  bpl 1f
  eor #mos16(0xffff)
  inc
1:
  lsr
  sta a1
  lda a0
  cmp a1
  bcc 1f
  jmp .Lnocut
1:
  BY side, tfar
  sta a0
  lda den2
  sec
  sbc a0
  sta a1
  lda den1
  sta MA
  .macro DENAT whichline     // den_at(), less the least
  lda \whichline
  asl
  eor #mos16(0xffff)
  clc
  adc #mos16(92)
  xba
  and #mos16(0xff00)
  sta MB
  clc
  lda a1
  nop
  adc PH
  .endm
  DENAT r
  sta ta
  DENAT tbottom
  sta tb
  eor ta
  bmi 1f                // both the same?
  lda tb
  bmi 77f
  jmp .Lnocut
77:
  jmp .Lnotexture
1:
  lda ta
  bpl 1f
  eor #mos16(0xffff)    // the upper part is far
  inc
  sta ta
  clc
  adc tb
  ldy #mos16(1)
  bra 2f
1:
  sec
  sbc tb
  ldy #mos16(0)
2:
  cmp #mos16(256)
  bcc 1f
  lsr ta
  lsr
  bra 2b
1:
  tax
  lda ta
  sta MA
  lda tbottom
  sec
  sbc r
  sta MB
  nop
  nop
  lda P0
  pha
  sep #32
  lda #1                // divide
  sta mos16(0x2250)
  rep #32
  pla
  sta MA
  stx MB
  nop
  nop
  nop
  lda P0
  clc
  adc r
  sta tb
  sep #32
  stz mos16(0x2250)
  rep #32
  lda <0xa8
  sec
  sbc <0x78
  SHR4
  sta MA
  tya
  bne 1f
  lda tb
  sec
  sbc r
  bra 2f
1:
  lda tbottom
  sec
  sbc tb
2:
  sta MB
  nop
  nop
  lda P0
  cmp tsmall
  bcs 1f
  jmp .Lnotexture
1:
  tya
  beq 1f
  lda tb
  sta <tpend
  sta r
  sta first
  bra .Lnocut
1:
  lda tb                // the lower part is drawn first: the end of the other goes over its edges
  cmp tbottom           // none: at the picture's end there is no line to begin with
  beq .Lnocut
  sta tbottom
  lda #mos16(0x0200)
  tcd
  lda top
  pha
  lda mos16(TEX+0xda)
  sta top
  lda bottom
  jsr plain_spans
  pla
  sta top
  lda #mos16(TEX)
  tcd
.Lnocut:
  // does one step do for all? texture_plane()
  lda tbottom
  clc
  adc r
  lsr
  sta ay
  tax
  eor #mos16(0xffff)
  clc
  adc #mos16(L0+1)
  tay
  lda mos16(EDGES), y
  and #mos16(0xff)
  sta a0
  lda mos16(EDGES+R0), x
  and #mos16(0xff)
  sta ax
  sec
  sbc a0
  and #mos16(0xff)
  tay
  lsr
  eor #mos16(0xffff)
  sec
  adc ax
  sta ax
  sec
  sbc #mos16(64)
  xba
  and #mos16(0xff00)
  asl
  sta xx
  txa
  asl
  eor #mos16(0xffff)
  clc
  adc #mos16(92)
  xba
  and #mos16(0xff00)
  sta yy
  sta MA
  BY , den1
  clc
  adc den2
  sta deny
  BY xx, den0
  clc
  adc deny
  sta dd
  BY yy, su1
  clc
  adc su2
  sta suy
  BY , sv1
  clc
  adc sv2
  sta svy
  BY xx, su0
  clc
  adc suy
  sta suy
  BY , sv0
  clc
  adc svy
  sta svy
  lda side
  sta MA
  lda dd
  AWAY
  sta MA
  lda suy
  sta MB
  nop
  nop
  lda P0
  sta pu0
  lda PH
  sta pu1
  lda P1
  clc
  adc atu
  sta aau
  lda svy
  sta MB
  nop
  nop
  lda P0
  sta pv0
  lda PH
  sta pv1
  lda P1
  clc
  adc atv
  sta aav
  .macro QUARTER a, down // >> 2 + \down
  lda \a
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  .if \down
  cmp #mos16(0x8000)
  ror
  .endif
  .endm
  .irp down, 0, 1       // 32 pixels to the right, 16 lines up; or the other way if that is nearer
  QUARTER <0x12+2*\down, \down
  bpl 1f
  eor #mos16(0xffff)
  sec
  adc dd
  sta ds
  .irp v, 0, 1
  QUARTER <0x18+6*\v+2*\down, \down
  eor #mos16(0xffff)
  sec
  adc <0x4a+2*\v
  sta <0x92+2*\v
  .endr
  ldx #mos16(1-\down)
  bra 2f
1:
  clc
  adc dd
  sta ds
  .irp v, 0, 1
  QUARTER <0x18+6*\v+2*\down, \down
  clc
  adc <0x4a+2*\v
  sta <0x92+2*\v
  .endr
  ldx #mos16(\down)
2:
  stx bw                // turn the result round?
  lda side
  sta MA
  lda ds
  AWAY
  sta MA
  .irp v, 0, 1
  lda <0x92+2*\v
  sta MB
  nop
  .if \v
  P12LESS pv0, pv1
  .else
  P12LESS pu0, pu1
  .endif
  .if \down == 0
  cmp #mos16(0x8000)
  ror
  .endif
  ldx bw
  beq 1f
  eor #mos16(0xffff)
  inc
1:
  sta <0xb2+4*\down+2*\v
  .endr
  .endr
  .irp down, 0, 1       // how fast do they change
  lda <0xb2+4*\down
  bpl 1f
  eor #mos16(0xffff)
1:
  sta <0xc6+2*\down
  lda <0xb4+4*\down
  bpl 1f
  eor #mos16(0xffff)
1:
  cmp <0xc6+2*\down
  bcc 1f
  sta <0xc6+2*\down
1:
  .endr
  lda tda
  cmp tdb
  bcs 1f
  lda tdb
1:
  ldy <0x90             // 8 x the texture
  ldx #mos16(0x7cf8)
  cmp #mos16(FINE)
  bcs 1f
  lda [tslots], y
  cmp #mos16(0xffff)
  bne 3f
  bra 2f
1:
  cmp #mos16(2*FINE)
  bcs 1f
2:
  iny
  iny
  ldx #mos16(0x78f0)
  bra 2f
1:
  cmp #mos16(4*FINE)
  bcs 1f
  iny
  iny
  iny
  iny
  ldx #mos16(0x70e0)
  bra 2f
1:
  cmp #mos16(8*FINE)
  bcc 1f
  jmp .Lnotexture
1:
  tya
  clc
  adc #mos16(6)
  tay
  ldx #mos16(0x60c0)
2:
  lda [tslots], y
3:
  stx tmask
  sta mos16(EDGES+0xca)
  stx mos16(EDGES+0xc8)

// ------------------------------------------------ the lines: texture_lines()
// What a pair of columns adds is the same in all lines. So a polygon has its own code, in I-RAM: 64 times "lda place, y; pha; pha" from
// $05DC on (render_level writes all but the places), entered where the line's length says; the last pair's is the first.
// Y is the line's first place, the data bank the textures'. The lines themselves are in bank 0, or the jumps would be long.
#define CODE_END 0x071c
#define COLUMNS 0x0720  /* by pair of columns: what it adds to the place of the polygon's first one */
#define tline <0xc6     /* the page $0300, behind the edges */
#define tmk   <0xc8
#define tbase <0xca
#define lft   <0xcc
#define after 0xce
#define tdown <0xd0
#define tu    <0xd2
#define tv    <0xd4
#define tu16  <0xd6
#define tv16  <0xd8
#define tolds <0xda
#define tbm1  <0xdc
#define TE(x) mos16(EDGES+x)
  lda <0x78             // clipping leaves a -1 here and there
  bmi 2f
  SHR4
  sec
  sbc #mos16(2)
  bpl 1f
2:
  lda #mos16(0)
1:
  and #mos16(0xfffe)
  sta <0x80             // 2 * the first pair
  lda <0xa8
  SHR4
  clc
  adc #mos16(2)
  cmp #mos16(128)
  bcc 1f
  lda #mos16(127)
1:
  sec                   // how many columns, less 1
  sbc <0x80
  sta <0x82
  lda adxu              // a pair's
  asl
  sta du
  lda adxv
  asl
  sta dv
  STEP du, dv, step
  lda adyu
  asl
  sta uu
  lda adyv
  asl
  sta vv
  STEP uu, vv, TE(0xd0)
  .irp i, 0, 2          // 16 lines'
  lda <0x32+\i
  asl
  asl
  asl
  sta TE(0xd6+\i)
  .endr
  .irp i, 0x36, 0x38    // 8 pairs'
  lda <\i
  asl
  asl
  asl
  sta <\i
  .endr
  lda first             // where the first line of its 16 begins
  and #mos16(0xfff0)
  sec
  sbc ay
  sta yy
  lda <0x80
  sec
  sbc ax
  sta xx
  lda tmask             // (0x100 - mask) << 7
  eor #mos16(0xffff)
  and #mos16(0xff)
  inc
  xba
  lsr
  sta zz
  .irp i, 0, 2
  lda xx
  sta MA
  lda <0xb2+\i
  sta MB
  lda <0xae+\i
  clc
  adc zz
  clc
  adc P0
  sta <0x32+\i
  lda yy
  sta MA
  lda <0xb6+\i
  sta MB
  lda <0x32+\i
  clc
  adc P0
  sta TE(0xd2+\i)
  .endr
  lda first             // and the first
  lsr
  and #mos16(7)
  sta MA
  lda TE(0xd0)
  sta MB
  PACK TE(0xd2), TE(0xd4)
  clc
  adc P0
  sta TE(0xc6)
  lda olds
  sta TE(0xda)

  ldy <0x80
  lda #mos16(0)
  sta mos16(COLUMNS), y
  stz uu
  stz vv
  clc
  .set .Lj, 1
  .rept 8
  .rept 8
  adc step
  sta mos16(COLUMNS+2*.Lj), y
  tax
  and tmask
  sta mos16(CODE_END+1-5*.Lj)
  txa
  .set .Lj, .Lj+1
  .endr
  .if .Lj < 64
  lda <0x82
  sec
  sbc #mos16(16)
  bcs 1f
  jmp .Lcolumned
1:
  sta <0x82
  lda uu
  clc
  adc du
  sta uu
  lda vv
  clc
  adc dv
  sta vv
  PACK uu, vv
  clc
  .endif
  .endr
.Lcolumned:
  sep #32
  lda tbm
  inc
  sta TE(0xdc)
  ldx first
  cpx #mos16(64)
  bcs 1f
  dec
1:
  sta mos16(0x2225)
  rep #32
  lda tbottom           // the line that ends it: 128 longer than nothing
  tax
  eor #mos16(0xffff)
  clc
  adc #mos16(L0)
  tay
  lda #mos16(0xff00)
  sta mos16(EDGES), y
  lda #mos16(0x80)
  sta mos16(EDGES+R0), x
  lda first
  asl
  tax
  lda #mos16(EDGES)
  tcd
  pea 0x4242
  plb
  plb
  jmp >texture_enter

.section .lines,"ax",@progbits
.globl texture_enter, texture_tail
texture_enter:
  jmp (mos16(.Ltexrows), x)
texture_tail:
  lda mos16(0), y       // the first pair, or one pixel
  pha
  bcc 1f
  pha
1:
  rep #32
  jmp (mos16(EDGES+after))
.Lfull:                 // the whole line; or inside out, from beyond the right edge to beyond the left one: a floor seen edge-on
  lda <lft
  bmi .Lempty
  jmp mos16(CODE_END-5*63)
.Lempty:
  rep #32
  jmp (mos16(EDGES+after))
.Lover:
  rep #32
  lda tolds
  tcs
  pea 0
  plb
  plb
  lda #mos16(0x0200)
  tcd
  stz mos16(TEX+0x74)
  jmp >texture_done
.macro ROW w
.Ltexrow\w:
  .if \w % 2 == 0
  .if \w % 16 == 0 && \w > 0
  .if \w == 64
  sep #32
  lda tbm1
  sta >0x002225
  rep #32
  .endif
  clc
  lda tu
  adc tu16
  sta tu
  clc
  lda tv
  adc tv16
  sta tv
  lsr
  sta lft
  lda tu
  xba
  eor lft
  and #mos16(0xff)
  eor lft
  sta tline
  .else
  lda tline
  clc
  adc tdown
  sta tline
  .endif
  .endif
.Ltexin\w:
  .if \w < 92
  lda #mos16(.Lnextrow\@)
  sta <after
  .endif
  lda <L0-\w
  inc
  and #mos16(0xff)
  sta lft
  and #mos16(0xfe)
  tax
  lda >COLUMNS, x
  clc
  adc tline
  and tmk
  ora tbase
  tay
  lda <R0+\w
  and #mos16(0xff)
  eor #mos16(0x6000+128*(\w%64))
  tcs
  sec
  sbc lft
  tax
  lsr
  txa
  and #mos16(0xfe)
  tax
  sep #32
  .if \w % 2
  jmp (mos16(.Loddtab), x)
  .else
  jmp (mos16(.Leventab), x)
  .endif
.Lnextrow\@:
.endm
  .irp i, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92
  ROW \i
  .endr
.Ltexrows:
  .short mos16(.Ltexin0)
  .short mos16(.Ltexin1)
  .short mos16(.Ltexin2)
  .short mos16(.Ltexin3)
  .short mos16(.Ltexin4)
  .short mos16(.Ltexin5)
  .short mos16(.Ltexin6)
  .short mos16(.Ltexin7)
  .short mos16(.Ltexin8)
  .short mos16(.Ltexin9)
  .short mos16(.Ltexin10)
  .short mos16(.Ltexin11)
  .short mos16(.Ltexin12)
  .short mos16(.Ltexin13)
  .short mos16(.Ltexin14)
  .short mos16(.Ltexin15)
  .short mos16(.Ltexin16)
  .short mos16(.Ltexin17)
  .short mos16(.Ltexin18)
  .short mos16(.Ltexin19)
  .short mos16(.Ltexin20)
  .short mos16(.Ltexin21)
  .short mos16(.Ltexin22)
  .short mos16(.Ltexin23)
  .short mos16(.Ltexin24)
  .short mos16(.Ltexin25)
  .short mos16(.Ltexin26)
  .short mos16(.Ltexin27)
  .short mos16(.Ltexin28)
  .short mos16(.Ltexin29)
  .short mos16(.Ltexin30)
  .short mos16(.Ltexin31)
  .short mos16(.Ltexin32)
  .short mos16(.Ltexin33)
  .short mos16(.Ltexin34)
  .short mos16(.Ltexin35)
  .short mos16(.Ltexin36)
  .short mos16(.Ltexin37)
  .short mos16(.Ltexin38)
  .short mos16(.Ltexin39)
  .short mos16(.Ltexin40)
  .short mos16(.Ltexin41)
  .short mos16(.Ltexin42)
  .short mos16(.Ltexin43)
  .short mos16(.Ltexin44)
  .short mos16(.Ltexin45)
  .short mos16(.Ltexin46)
  .short mos16(.Ltexin47)
  .short mos16(.Ltexin48)
  .short mos16(.Ltexin49)
  .short mos16(.Ltexin50)
  .short mos16(.Ltexin51)
  .short mos16(.Ltexin52)
  .short mos16(.Ltexin53)
  .short mos16(.Ltexin54)
  .short mos16(.Ltexin55)
  .short mos16(.Ltexin56)
  .short mos16(.Ltexin57)
  .short mos16(.Ltexin58)
  .short mos16(.Ltexin59)
  .short mos16(.Ltexin60)
  .short mos16(.Ltexin61)
  .short mos16(.Ltexin62)
  .short mos16(.Ltexin63)
  .short mos16(.Ltexin64)
  .short mos16(.Ltexin65)
  .short mos16(.Ltexin66)
  .short mos16(.Ltexin67)
  .short mos16(.Ltexin68)
  .short mos16(.Ltexin69)
  .short mos16(.Ltexin70)
  .short mos16(.Ltexin71)
  .short mos16(.Ltexin72)
  .short mos16(.Ltexin73)
  .short mos16(.Ltexin74)
  .short mos16(.Ltexin75)
  .short mos16(.Ltexin76)
  .short mos16(.Ltexin77)
  .short mos16(.Ltexin78)
  .short mos16(.Ltexin79)
  .short mos16(.Ltexin80)
  .short mos16(.Ltexin81)
  .short mos16(.Ltexin82)
  .short mos16(.Ltexin83)
  .short mos16(.Ltexin84)
  .short mos16(.Ltexin85)
  .short mos16(.Ltexin86)
  .short mos16(.Ltexin87)
  .short mos16(.Ltexin88)
  .short mos16(.Ltexin89)
  .short mos16(.Ltexin90)
  .short mos16(.Ltexin91)
.Leventab:
  .short mos16(CODE_END-5*0)
  .short mos16(CODE_END-5*1)
  .short mos16(CODE_END-5*2)
  .short mos16(CODE_END-5*3)
  .short mos16(CODE_END-5*4)
  .short mos16(CODE_END-5*5)
  .short mos16(CODE_END-5*6)
  .short mos16(CODE_END-5*7)
  .short mos16(CODE_END-5*8)
  .short mos16(CODE_END-5*9)
  .short mos16(CODE_END-5*10)
  .short mos16(CODE_END-5*11)
  .short mos16(CODE_END-5*12)
  .short mos16(CODE_END-5*13)
  .short mos16(CODE_END-5*14)
  .short mos16(CODE_END-5*15)
  .short mos16(CODE_END-5*16)
  .short mos16(CODE_END-5*17)
  .short mos16(CODE_END-5*18)
  .short mos16(CODE_END-5*19)
  .short mos16(CODE_END-5*20)
  .short mos16(CODE_END-5*21)
  .short mos16(CODE_END-5*22)
  .short mos16(CODE_END-5*23)
  .short mos16(CODE_END-5*24)
  .short mos16(CODE_END-5*25)
  .short mos16(CODE_END-5*26)
  .short mos16(CODE_END-5*27)
  .short mos16(CODE_END-5*28)
  .short mos16(CODE_END-5*29)
  .short mos16(CODE_END-5*30)
  .short mos16(CODE_END-5*31)
  .short mos16(CODE_END-5*32)
  .short mos16(CODE_END-5*33)
  .short mos16(CODE_END-5*34)
  .short mos16(CODE_END-5*35)
  .short mos16(CODE_END-5*36)
  .short mos16(CODE_END-5*37)
  .short mos16(CODE_END-5*38)
  .short mos16(CODE_END-5*39)
  .short mos16(CODE_END-5*40)
  .short mos16(CODE_END-5*41)
  .short mos16(CODE_END-5*42)
  .short mos16(CODE_END-5*43)
  .short mos16(CODE_END-5*44)
  .short mos16(CODE_END-5*45)
  .short mos16(CODE_END-5*46)
  .short mos16(CODE_END-5*47)
  .short mos16(CODE_END-5*48)
  .short mos16(CODE_END-5*49)
  .short mos16(CODE_END-5*50)
  .short mos16(CODE_END-5*51)
  .short mos16(CODE_END-5*52)
  .short mos16(CODE_END-5*53)
  .short mos16(CODE_END-5*54)
  .short mos16(CODE_END-5*55)
  .short mos16(CODE_END-5*56)
  .short mos16(CODE_END-5*57)
  .short mos16(CODE_END-5*58)
  .short mos16(CODE_END-5*59)
  .short mos16(CODE_END-5*60)
  .short mos16(CODE_END-5*61)
  .short mos16(CODE_END-5*62)
  .short mos16(.Lfull)
  .short mos16(.Lover)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
.Loddtab:
  .short mos16(.Lover)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(.Lempty)
  .short mos16(CODE_END-5*0)
  .short mos16(CODE_END-5*1)
  .short mos16(CODE_END-5*2)
  .short mos16(CODE_END-5*3)
  .short mos16(CODE_END-5*4)
  .short mos16(CODE_END-5*5)
  .short mos16(CODE_END-5*6)
  .short mos16(CODE_END-5*7)
  .short mos16(CODE_END-5*8)
  .short mos16(CODE_END-5*9)
  .short mos16(CODE_END-5*10)
  .short mos16(CODE_END-5*11)
  .short mos16(CODE_END-5*12)
  .short mos16(CODE_END-5*13)
  .short mos16(CODE_END-5*14)
  .short mos16(CODE_END-5*15)
  .short mos16(CODE_END-5*16)
  .short mos16(CODE_END-5*17)
  .short mos16(CODE_END-5*18)
  .short mos16(CODE_END-5*19)
  .short mos16(CODE_END-5*20)
  .short mos16(CODE_END-5*21)
  .short mos16(CODE_END-5*22)
  .short mos16(CODE_END-5*23)
  .short mos16(CODE_END-5*24)
  .short mos16(CODE_END-5*25)
  .short mos16(CODE_END-5*26)
  .short mos16(CODE_END-5*27)
  .short mos16(CODE_END-5*28)
  .short mos16(CODE_END-5*29)
  .short mos16(CODE_END-5*30)
  .short mos16(CODE_END-5*31)
  .short mos16(CODE_END-5*32)
  .short mos16(CODE_END-5*33)
  .short mos16(CODE_END-5*34)
  .short mos16(CODE_END-5*35)
  .short mos16(CODE_END-5*36)
  .short mos16(CODE_END-5*37)
  .short mos16(CODE_END-5*38)
  .short mos16(CODE_END-5*39)
  .short mos16(CODE_END-5*40)
  .short mos16(CODE_END-5*41)
  .short mos16(CODE_END-5*42)
  .short mos16(CODE_END-5*43)
  .short mos16(CODE_END-5*44)
  .short mos16(CODE_END-5*45)
  .short mos16(CODE_END-5*46)
  .short mos16(CODE_END-5*47)
  .short mos16(CODE_END-5*48)
  .short mos16(CODE_END-5*49)
  .short mos16(CODE_END-5*50)
  .short mos16(CODE_END-5*51)
  .short mos16(CODE_END-5*52)
  .short mos16(CODE_END-5*53)
  .short mos16(CODE_END-5*54)
  .short mos16(CODE_END-5*55)
  .short mos16(CODE_END-5*56)
  .short mos16(CODE_END-5*57)
  .short mos16(CODE_END-5*58)
  .short mos16(CODE_END-5*59)
  .short mos16(CODE_END-5*60)
  .short mos16(CODE_END-5*61)
  .short mos16(CODE_END-5*62)
  .short mos16(.Lfull)

.section .render,"ax",@progbits
.globl texture_done
texture_done:
  lda mos16(TEX+tpend)
  bne 1f
  rts
1:
  jmp plain_spans
