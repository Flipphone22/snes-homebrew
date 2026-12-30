// What of a list of surfaces may matter to a query, in integers: game/collision.c has the same in C and says what a record is,
// and does the exact rest. Its variables are at $80 in the direct page (struct Scan there).
#include "rommap.h"
#define MA >0x002251
#define MB >0x002253
#define P0 >0x002306
#define PH >0x002308
#define at    <0x84
#define base  <0x86
#define qx    <0x88
#define qy    <0x8a
#define qz    <0x8c
#define lo    <0x8e
#define hi    <0x90
#define limit <0x92
#define t0    <0x94
#define t1    <0x96
#define t2    <0x98
#define first <0x9a     // where the records start in their bank

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

// Which side of an edge of a wall's outline, a to b, is he on? t0, $d2: where he is
.macro WALLSIDE a, b, positive
  lda #mos16(2)
  sta >0x002250
  lda mos16(\a+2), x
  sec
  sbc <0xd2
  sta MA
  lda mos16(\b), x
  sec
  sbc mos16(\a), x
  sta MB
  lda t0
  sec
  sbc mos16(\a), x
  sta MA
  lda mos16(\b+2), x
  sec
  sbc mos16(\a+2), x
  sta MB
  nop
  nop
  nop
  lda PH
  .if \positive
  bmi 5f
  ora P0
  beq 5f
  jmp .Lwallout
  .else
  bpl 5f
  jmp .Lwallout
  .endif
5:
.endm
FN wall_next
  phb
  lda base
  pha
  plb
  plb
  ldy at
1:
  lda [0x80], y
  bne 2f
  jmp 9f
2:
  iny
  iny
  clc
  adc first
  tax
  lda lo                // y
  sec
  sbc mos16(6), x
  bmi 1b
  lda mos16(8), x
  sec
  sbc hi
  bmi 1b
  lda mos16(4), x       // the outline, with 2 to spare: SURFACE_FLAG_X_PROJECTION
  and #mos16(8)
  bne 2f
  lda qx
  bra 3f
2:
  lda qz
3:
  sta t0
  sec
  sbc mos16(10), x
  cmp #mos16(0x8000)
  bcc 4f
  cmp #mos16(-2)
  bcc 1b
4:
  lda mos16(12), x
  sec
  sbc t0
  cmp #mos16(0x8000)
  bcc 4f
  cmp #mos16(-2)
  bcc 8f
4:
  lda qx                // and the distance from its plane
  sta MA
  lda mos16(2), x
  sta MB
  lda qy
  nop
  pha
  lda PH
  sta t0
  pla
  sta MA
  lda mos16(14), x
  sta MB
  lda t0
  clc
  adc PH
  sta t0
  lda qz
  sta MA
  lda mos16(16), x
  sta MB
  lda t0
  clc
  adc PH
  sta t0
  lda mos16(20), x      // half of it, and 1
  cmp #mos16(0x8000)
  ror
  sec
  adc t0
  bpl 5f
  eor #mos16(0xffff)
  inc
5:
  cmp limit
  beq 6f
  bcc 6f
8:
  jmp 1b
6:
  lda mos16(4), x       // then exactly: is he before it, or beside? The same as in game/collision.c, wall()
  and #mos16(8)
  beq 7f
  lda <0xd4             // mirrored
  sta t0
  lda mos16(2), x       // -32768 is -1
  beq .Lwallpos
  bmi .Lwallpos
  jmp .Lwallneg
7:
  lda <0xd0
  sta t0
  lda mos16(16), x
  beq 7f
  bpl .Lwallpos
7:
  jmp .Lwallneg
.Lwallpos:
  WALLSIDE 22, 26, 1
  WALLSIDE 26, 30, 1
  WALLSIDE 30, 22, 1
  jmp .Lwallin
.Lwallout:
  lda #mos16(0)
  sta >0x002250
  jmp 1b
.Lwallneg:
  WALLSIDE 22, 26, 0
  WALLSIDE 26, 30, 0
  WALLSIDE 30, 22, 0
.Lwallin:
  lda #mos16(0)
  sta >0x002250
  txa
  sec
  sbc first
9:
  sty at
  plb
  rtl

// The sign of the cross product at one edge, corners at a and b; out: where to if it is negative (or positive)
.macro EDGE a, b, positive, out
  lda mos16(\a+2), x
  sec
  sbc qz
  sta MA
  lda mos16(\b), x
  sec
  sbc mos16(\a), x
  sta MB
  lda mos16(\a), x
  sec
  sbc qx
  tay
  lda P0
  sta t0
  lda PH
  sta t1
  tya
  sta MA
  lda mos16(\b+2), x
  sec
  sbc mos16(\a+2), x
  sta MB
  .if \positive
  lda t0
  sta t0
  lda P0
  cmp t0
  lda PH
  sbc t1
  .else
  lda t0
  nop
  cmp P0
  lda t1
  sbc PH
  .endif
  bpl .Lin\@
  jmp \out
.Lin\@:
.endm

.macro SCAN name, ceiling
FN \name
  phb
  lda base
  pha
  plb
  plb
  ldy at
.L\name:
  lda [0x80], y
  bne 1f
  jmp 9f
1:
  iny
  iny
  sta t2
  and #mos16(0xfffc)
  clc
  adc first
  tax
  .if \ceiling
  lda mos16(6), x       // all of it is lower than the query
  sec
  sbc limit
  .else
  lda limit             // or higher
  sec
  sbc mos16(6), x
  .endif
  bmi .L\name
  lda t2
  lsr
  bcc 1f
  jmp 8f                // it covers the whole square
1:
  sty at
  EDGE 20, 24, \ceiling, .Lnot\name
  EDGE 24, 28, \ceiling, .Lnot\name
  EDGE 28, 20, \ceiling, .Lnot\name
  ldy at
8:
  lda t2
9:
  sty at
  plb
  rtl
.Lnot\name:
  ldy at
  bra .L\name
.endm

SCAN floor_next, 0
SCAN ceil_next, 1

// ---------------------------------------------------------------- whole queries
// What the level is: game/collision.c, collision_level. Far pointers, 4 bytes each
.section .mos.dbr.noinit.scan,"aw",@nobits
.globl scan_level
scan_level: .zero 32
#define GRID    scan_level      /* floors, ceilings, walls */
#define LISTS   scan_level+12
#define WALLS   scan_level+16
#define SURFS   scan_level+20
#define LISTSW  scan_level+28
#define ptr     0x9c            /* 3 bytes */
#define __y     <0x8e           /* of a floor's query; lo is only the walls' */

// A coordinate as an integer, towards 0: low word in A, high word in X; to A. Out if it is outside of the level
.macro WHOLE to, out
  cmp #mos16(1)
  txa
  bcc 1f                // no fraction
  bpl 1f
  inc
1:
  sta \to
  clc
  adc #mos16(0x1fff)
  cmp #mos16(0x3fff)
  bcc 1f
  jmp \out
1:
.endm

// The list of the square of qx, qz: 0x80, at = 0. Out if there is none
.macro LIST grid, lists, records, out
  lda mos16(\grid)
  sta <ptr
  lda mos16(\grid+2)
  sta <ptr+2
  lda qz                // tools/squeeze.c, grid()
  clc
  adc #mos16(0x2000)
  lsr
  lsr
  lsr
  lsr
  lsr
  tax
  and #mos16(0x1e0)
  sta t2
  lda qx
  clc
  adc #mos16(0x2000)
  asl
  pha                   // bits 8, 9 are 9, 10 now
  xba
  lsr
  lsr
  and #mos16(0x1e)
  ora t2
  tay
  pla
  xba
  and #mos16(6)
  sta t2
  txa
  and #mos16(0x18)
  ora t2
  clc
  adc [ptr], y
  tay
  lda [ptr], y
  bne 1f
  jmp \out
1:
  clc
  adc mos16(\lists)
  sta <0x80
  lda mos16(\lists+2)
  adc #mos16(0)
  sta <0x82
  stz at
  lda mos16(\records)
  sta first
  lda mos16(\records+2)
  sep #32
  sta <0x86             // the bank, twice
  sta <0x87
  rep #32
.endm

.macro CLAMP            // A to -16000...16000
  clc
  adc #mos16(16000)
  bvs 2f
  bpl 1f
  lda #mos16(0)
1:
  cmp #mos16(32001)
  bcc 3f
2:
  lda #mos16(32000)
3:
  sec
  sbc #mos16(16000)
.endm

#define SHORT  160
#define SHORTY 320
.section .mos.dbr.noinit.scan
.globl scan_mario, scan_keys
scan_mario: .zero 2
scan_turn:  .zero 2
.globl sReach, sNear
sReach:     .zero 12            // game/objects.c's
sNear:      .zero 20
scan_keys:  .zero 16            // of two short lists: the square's list, x, z, y from which on
.section .mos.far.noinit.mario,"aw",@nobits
scan_short: .zero 256
.macro SHORTHIT i               // is that one for here?
  lda <0x80
  cmp >scan_keys+8*\i
  bne .Lnohit\@
  lda qx
  sec
  sbc >scan_keys+8*\i+2
  cmp #mos16(SHORT+1)
  bcs .Lnohit\@
  lda qz
  sec
  sbc >scan_keys+8*\i+4
  cmp #mos16(SHORT+1)
  bcs .Lnohit\@
  lda lo
  sec
  sbc >scan_keys+8*\i+6
  cmp #mos16(SHORTY)
  bcs .Lnohit\@
  jmp .Lshort
.Lnohit\@:
.endm

// u16 wall_first(const f32 *pos, f32 offset, f32 radius): the first wall that may matter, 0 if none does
FN wall_first
  sta t0
  stx t1
  sty limit
  ldy #mos16(2)
  lda [__rc2], y
  sta <0xd0             // rounded down: WALLSIDE
  tax
  lda [__rc2]
  WHOLE qx, 8f
  ldy #mos16(10)
  lda [__rc2], y
  sta <0xd4
  tax
  ldy #mos16(8)
  lda [__rc2], y
  WHOLE qz, 8f
  LIST GRID+8, LISTSW, WALLS, 8f
  ldy #mos16(4)
  lda [__rc2], y
  clc
  adc t0
  sta t0                // is there a fraction
  iny
  iny
  lda [__rc2], y
  adc t1
  sta t1
  sta <0xd2
  CLAMP
  sta lo
  sta qy
  lda t0
  cmp #mos16(1)
  lda t1
  adc #mos16(0)
  CLAMP
  sta hi
  lda <__rc6            // the radius, 200 at most
  cmp #mos16(200)
  bcc 1f
  lda #mos16(200)
1:
  lsr
  clc
  adc #mos16(6)
  sta limit
  cmp #mos16(32)
  bcs 7f
  lda >GRID+8
  cmp #mos16(ROM_ANYWHERE&0xffff)
  beq 7f                // a platform's
  ldx #mos16(0)
  SHORTHIT 0
  ldx #mos16(8)
  SHORTHIT 1
  lda >scan_mario
  beq 7f
  jmp .Lgather
7:
  jmp >wall_next
.Lshort:                // X: 8 * which. That list in the place of the square's
  txa
  xba
  lsr
  lsr
  lsr
  lsr                   // 128 bytes each
  clc
  adc #mos_ptr32_lo16(scan_short)
  sta <0x80
  lda #mos16(0x41)
  sta <0x82
  jmp >wall_next
// The walls of this square that may matter to a point up to SHORT/2 from here across, SHORTY/2 up or down, with a radius of 50 or less. As wall_next.
.Lgather:
  lda >scan_turn
  eor #mos16(8)
  and #mos16(8)
  sta >scan_turn
  tax
  lda <0x80
  sta >scan_keys, x
  lda qx
  sec
  sbc #mos16(SHORT/2)
  sta >scan_keys+2, x
  lda qz
  sec
  sbc #mos16(SHORT/2)
  sta >scan_keys+4, x
  lda lo
  sec
  sbc #mos16(SHORTY/2)
  sta >scan_keys+6, x
  txa
  xba
  lsr
  lsr
  lsr
  lsr
  sta t2                // where to
  phb
  lda base
  pha
  plb
  plb
  ldy #mos16(0)
1:
  lda [0x80], y
  bne 2f
  jmp .Lgathered
2:
  iny
  iny
  clc
  adc first
  tax
  lda lo
  clc
  adc #mos16(SHORTY/2+1)
  sec
  sbc mos16(6), x
  bmi 1b
  lda mos16(8), x
  clc
  adc #mos16(SHORTY/2+1)
  sec
  sbc hi
  bmi 1b
  lda mos16(4), x
  and #mos16(8)
  bne 2f
  lda qx
  bra 3f
2:
  lda qz
3:
  sta t0
  clc
  adc #mos16(SHORT/2+3)
  sec
  sbc mos16(10), x
  bmi 1b
  lda mos16(12), x
  clc
  adc #mos16(SHORT/2+3)
  sec
  sbc t0
  bpl 77f
  jmp 1b
77:
  lda qx
  sta MA
  lda mos16(2), x
  sta MB
  lda qy
  nop
  pha
  lda PH
  sta t0
  pla
  sta MA
  lda mos16(14), x
  sta MB
  lda t0
  clc
  adc PH
  sta t0
  lda qz
  sta MA
  lda mos16(16), x
  sta MB
  lda t0
  clc
  adc PH
  sta t0
  lda mos16(20), x
  cmp #mos16(0x8000)
  ror
  sec
  adc t0
  bpl 5f
  eor #mos16(0xffff)
  inc
5:
  cmp #mos16(32+SHORT*362/1024+6)
  bcc 77f
  jmp 1b
77:
  ldx t2
  txa
  and #mos16(127)
  cmp #mos16(126)
  beq .Lfull            // too many
  txa
  phy
  dey
  dey
  lda [0x80], y
  ply
  sta >scan_short, x
  inx
  inx
  stx t2
  jmp 1b
.Lfull:
  plb
  lda >scan_turn
  tax
  lda #mos16(0)
  sta >scan_keys+2, x   // nowhere near
  lda #mos16(0x7000)
  sta >scan_keys+4, x
  jmp >wall_next
.Lgathered:
  plb
  ldx t2
  lda #mos16(0)
  sta >scan_short, x
  lda >scan_turn
  tax
  jmp .Lshort
8:
  lda #mos16(0)
  rtl

// A 32-bit factor at [ptr], y times \v, added to t0, t1. y stays
.macro TIMES v
  lda \v
  sta MA
  lda [ptr], y
  sta MB
  asl                   // its low half counts as signed
  iny
  iny
  lda [ptr], y
  adc #mos16(0)
  tax
  clc
  lda P0
  adc t0
  sta t0
  lda PH
  adc t1
  sta t1
  txa
  sta MB
  clc
  lda t1
  nop
  adc P0
  sta t1
.endm

// u16 floor_at(f32 x, f32 y, f32 z), ceil_at: the word of the list, 0 if there is none; its height in t0, t1
.macro AT name, grid, next, ceiling
FN \name
  sty t0
  WHOLE qx, 8f
  lda t0
  cmp #mos16(1)
  lda <__rc2
  bcc 1f
  bpl 1f
  inc
1:
  sta __y
  ldx <__rc6
  lda <__rc4
  WHOLE qz, 8f
  LIST \grid, LISTS, SURFS, 8f
  lda __y
  .if \ceiling
  sec
  sbc #mos16(78)
  .else
  clc
  adc #mos16(78)
  .endif
  CLAMP
  sta limit
2:
  jsl \next
  tax
  bne 1f
  rtl
1:
  pha
  lda first             // the last 12 bytes of its record
  sta <ptr
  lda base
  sta <ptr+2
  txa
  and #mos16(0xfffc)
  clc
  adc #mos16(32)
  tay
  clc
  adc #mos16(8)
  pha
  stz t0
  stz t1
  TIMES qx
  iny
  iny
  TIMES qz
  ply
  clc
  lda [ptr], y
  adc t0
  sta t0
  iny
  iny
  lda [ptr], y
  adc t1
  sta t1
  .if \ceiling           // y > height + 78: not this one
  clc
  adc #mos16(78)
  sec
  sbc __y
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl 7f
  .else                 // y < height - 78
  sec
  sbc #mos16(78)
  sta t2
  lda __y
  sec
  sbc t2
  beq 5f
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl 7f
  bra 6f
5:
  lda t0
  beq 7f
  .endif
6:
  pla
  jmp 2b
7:
  pla
  rtl
8:
  lda #mos16(0)
  rtl
.endm

AT floor_at, GRID, floor_next, 0
AT ceil_at, GRID+4, ceil_next, 1

// game/collision.c, leaning(): the faces of a shape that leans, from at on, t1 of them left. Which one's plane is within hi of the point and nearer
// than lo? Its address, or 0. $80, $82: how far off, times up, the other way round. t0: 0 floors, -1 ceilings
FN lean_next
  ldx at
1:
  dec t1
  bpl 77f
  jmp 9f
77:
  lda mos16(8), x       // up
  eor t0
  cmp limit
  bmi 2f
  lda #mos16(2)         // the sum of products
  sta >0x002250
  lda mos16(2), x
  sta MA
  lda qx
  sta MB
  lda mos16(4), x
  sta MA
  lda qy
  sta MB
  lda mos16(6), x
  sta MA
  lda qz
  sta MB
  nop
  nop
  nop
  lda P0
  clc
  adc mos16(14), x
  sta <0x80
  lda PH
  adc mos16(16), x
  sta <0x82
  lda #mos16(0)
  sta >0x002250
  lda mos16(8), x
  sta MA
  lda hi
  sta MB
  nop
  lda <0x80
  clc
  adc P0
  lda <0x82
  adc PH
  bmi 2f
  lda lo
  sta MB
  nop
  lda <0x80
  clc
  adc P0
  lda <0x82
  adc PH
  bmi 3f
2:
  txa
  clc
  adc #mos16(20)
  tax
  bra 1b
3:
  txa
  clc
  adc #mos16(20)
  sta at
  txa
  rtl
9:
  lda #mos16(0)
  rtl

// struct Seek in game/objects.h
#define kx <0xc0
#define ky <0xc2
#define kz <0xc4
#define kleft <0xc6
#define kat <0xc8
FN near_next
  ldx kat
1:
  dec kleft
  bmi 9f
  lda kx
  sec
  sbc mos16(0), x
  cmp mos16(2), x
  bcs 2f
  lda kz
  sec
  sbc mos16(8), x
  cmp mos16(10), x
  bcs 2f
  lda ky
  sec
  sbc mos16(4), x
  cmp mos16(6), x
  bcs 2f
  txa
  rtl
2:
  txa
  clc
  adc #mos16(16)
  tax
  bra 1b
9:
  stz kleft
  lda #mos16(0)
  rtl

FN thing_next
  lda kleft
  asl
  sta kleft
  lda kat
  asl
  tax
1:
  cpx kleft
  bcs 9f
  lda kx
  sec
  sbc >gThings, x
  cmp >gThings+40, x
  bcs 2f
  lda kz
  sec
  sbc >gThings+80, x
  cmp >gThings+40, x
  bcs 2f
  txa
  lsr
  rtl
2:
  inx
  inx
  bra 1b
9:
  lda #mos16(0xffff)
  rtl

FN lean_local
  ldx kat
  .irp j, 0, 1, 2
  lda #mos16(2)
  sta >0x002250
  lda mos16(6*\j), x
  sta MA
  lda kx
  sta MB
  lda mos16(6*\j+2), x
  sta MA
  lda ky
  sta MB
  lda mos16(6*\j+4), x
  sta MA
  lda kz
  sta MB
  nop
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  inc
  sta <0x88+2*\j
  .endr
  lda #mos16(0)
  sta >0x002250
  rtl

// A: a face that lean_next gave. Its corners are at kx, ky (far); is the point between them, seen along the face's normal? kz: how far up the face is
.macro LEANEDGE a, b
  lda #mos16(2)
  sta >0x002250
  lda mos16(\b), x
  sec
  sbc mos16(\a), x
  sta MA
  lda <0x82
  sec
  sbc mos16(\a), y
  sta MB
  lda mos16(\b), y
  sec
  sbc mos16(\a), y
  sta MA
  lda mos16(\a), x
  sec
  sbc <0x80
  sta MB
  nop
  nop
  nop
  lda P0
  clc
  adc #mos16(200)
  lda PH
  adc #mos16(0)
  bpl 1f
  lda #mos16(2)
  bra 2f
1:
  lda P0
  cmp #mos16(201)
  lda PH
  sbc #mos16(0)
  bmi 3f
  lda #mos16(1)
2:
  tsb kleft
3:
.endm
.macro LEANQ row, p, to        // where the vertical through the point meets the face, along one axis
  lda mos16(6*\row+2), x
  sta MA
  lda kz
  sta MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  clc
  adc \p
  sta \to
.endm
FN lean_in
  tax
  lda #mos16(0)
  sec
  sbc <0x80
  sta <0xc4
  lda #mos16(0)
  sbc <0x82
  cmp #mos16(0x8000)
  ror
  sta <0xc6
  ror <0xc4
  cmp #mos16(0x8000)
  ror
  sta <0xc6
  ror <0xc4
  lda <0xc5
  sta MA
  lda mos16(18), x
  sta MB
  lda mos16(12), x
  pha
  lda PH
  sta kz
  lda mos16(10), x
  pha
  ldx kat
  tay
  bne 1f
  LEANQ 0, qx, <0x80
  bra 2f
1:
  LEANQ 1, qy, <0x80
2:
  lda 3, s
  lsr
  bcc 1f
  LEANQ 1, qy, <0x82
  bra 2f
1:
  LEANQ 2, qz, <0x82
2:
  pla
  asl
  clc
  adc kx
  tax
  pla
  asl
  clc
  adc kx
  tay
  phb
  sep #32
  lda ky
  pha
  rep #32
  plb
  stz kleft
  LEANEDGE 4, 10          // before a platform's record: its distance, all its corners
  LEANEDGE 10, 16
  LEANEDGE 16, 4
  lda #mos16(0)
  sta >0x002250
  plb
  lda kleft
  cmp #mos16(3)
  lda #mos16(0)
  bcs 1f
  inc
1:
  rtl

// The first face over (below) the point: best of all that lean_next gives, whose heights are lo in the end. The mesh is at first in bank ky
#define best <0xca
FN lean_find
  stz best
1:
  jsl lean_next
  tax
  bne 2f
  lda best
  rtl
2:
  pha
  lda mos16(18), x      // 2^26 / up
  bne 7f
  lda mos16(8), x
  bpl 3f
  eor #mos16(0xffff)
  inc
3:
  ldy #mos16(6)         // up is 2099 to 16384
4:
  dey
  asl
  bpl 4b
  phx
  and #mos16(0x7fff)
  asl
  tax
  lda >recip, x
  plx
  sec                   // and 65536
5:
  ror
  clc
  dey
  bne 5b
  ldy mos16(8), x
  bpl 6f
  eor #mos16(0xffff)
  inc
6:
  sta mos16(18), x
7:
  lda mos16(0), x
  clc
  adc first
  sta kx
  txa
  jsl lean_in
  tax
  bne 8f
  pla
  bra 1b
8:
  lda t0                // the next one must be nearer by 1
  asl
  lda kz
  bcs 9f
  adc #mos16(2)
9:
  dec
  sta lo
  pla
  sta best
  bra 1b

// up of the faces from kat on, kleft of them, when the shape's vertical is kx, ky, kz
FN lean_up
  ldx kat
1:
  dec kleft
  bmi 9f
  lda #mos16(2)
  sta >0x002250
  lda mos16(2), x
  sta MA
  lda kx
  sta MB
  lda mos16(4), x
  sta MA
  lda ky
  sta MB
  lda mos16(6), x
  sta MA
  lda kz
  sta MB
  stz mos16(18), x
  nop
  lda P0
  asl
  lda PH
  rol
  sta mos16(8), x
  txa
  clc
  adc #mos16(20)
  tax
  bra 1b
9:
  lda #mos16(0)
  sta >0x002250
  rtl

// game/objects.c's rows are 16 bytes: kind, param, x, y, z...
FN row_next
  phb
  sep #32
  lda <0xce
  pha
  rep #32
  plb
1:
  dec kleft
  bmi 9f
  lda kat
  inc
  cmp <0xca
  bcc 2f
  lda #mos16(0)
2:
  sta kat
  asl
  asl
  asl
  asl
  adc <0xcc
  tax
  lda mos16(2), x
  clc
  adc kx
  cmp #mos16(6001)
  bcs 3f
  lda mos16(6), x
  clc
  adc kz
  cmp #mos16(6001)
  bcc 4f
3:
  lda mos16(0), x
  and #mos16(0xff)
  cmp #mos16(10)        // WARP
  bne 1b
4:
  lda kat
  plb
  rtl
9:
  lda #mos16(0xffff)
  plb
  rtl

FN reach_next
  ldy #mos16(0xffff)    // the best one
  lda #mos16(20000)     // NOWHERE
  sta kx
  ldx #mos16(0)
  lda kat
  sta kz
1:
  lsr kz
  bcs 2f
  lda mos16(sReach), x
  cmp kx                // signed: -12000 to 20000
  bpl 2f
  sta kx
  txy
2:
  inx
  inx
  cpx #mos16(12)
  bne 1b
  tya
  bmi 9f
  lsr
  tax
  tay
  lda #mos16(1)
3:
  dey
  bmi 4f
  asl
  bra 3b
4:
  tsb kat
  txa
9:
  rtl

FN rooms_show
  ldy #mos16(0)
1:
  lda [0xca], y
  asl
  tax
  cpx kat
  bcs 3f
  lda kz                // a polygon
2:
  sta >render_skip, x
  iny
  iny
  dec kleft
  bne 1b
  rtl
3:
  lda >render_skip, x   // a flat picture
  and kx
  ora ky
  bra 2b

// ---------------------------------------------------------------- the decomp's questions, when only the level can answer them: nearly always.
// If so not 0 (the height: t0, t1), else what was asked is kept in scan_args for the whole answer in game/collision.c. In C this cost 500 cycles more: the compiler
// saves half its registers first. (Assembly must not call C: what variables may share a place depends on who calls whom, and the compiler does not see that)
.section .mos.dbr.bss.scanfound,"aw",@nobits
.globl scan_found, scan_args
scan_found: .zero 2             // the first wall; FFFF: not looked for yet
scan_args:  .zero 16            // floor_easy, ceil_easy: x, y, z, which; walls_easy: offset, radius, pos
// To out if x: X, y: __rc2, z: __rc6 are not in the box round all that is not the level's
.macro APART kind, out
  lda >gNears+2*\kind
  beq \out
  txa
  sec
  sbc >gNearAll+16*\kind
  cmp >gNearAll+16*\kind+2
  bcs \out
  lda <__rc2
  sec
  sbc >gNearAll+16*\kind+4
  cmp >gNearAll+16*\kind+6
  bcs \out
  lda <__rc6
  sec
  sbc >gNearAll+16*\kind+8
  cmp >gNearAll+16*\kind+10
  bcs \out
.endm
// u16 floor_easy(f32 x, f32 y, f32 z, struct Surface **which)
FN floor_easy
  pha
  APART 0, 1f
.Lwhole:
  pla
.Lasked:
  sta >scan_args
  txa
  sta >scan_args+2
  tya
  sta >scan_args+4
  lda <__rc2
  sta >scan_args+6
  lda <__rc4
  sta >scan_args+8
  lda <__rc6
  sta >scan_args+10
  lda <__rc8
  sta >scan_args+12
  lda <__rc10
  sta >scan_args+14
  lda #mos16(0)
  rtl
1:
  lda 1, s
  phx
  phy
  jsl floor_at
  tax
  beq 2f
  and #mos16(0xfffc)
  clc
  adc >SURFS
  sta <ptr
  lda >SURFS+2
  adc #mos16(0)
  sta <ptr+2
  lda [ptr]
  cmp #mos16(0x12)      // SURFACE_INTANGIBLE
  beq 2f
  ldy #mos16(2)
  lda <ptr+2
  sta [__rc8], y
  lda <ptr
  sta [__rc8]
  ply
  plx
  pla
  lda #mos16(1)
  rtl
2:
  ply
  plx
  bra .Lwhole
FN ceil_easy
  pha
  APART 1, 1f
  pla
  jmp >.Lasked
1:
  pla
  jsl ceil_at
  ldy #mos16(2)
  tax
  beq 2f
  and #mos16(0xfffc)
  clc
  adc >SURFS
  sta [__rc8]
  lda >SURFS+2
  adc #mos16(0)
  sta [__rc8], y
  lda #mos16(1)
  rtl
2:
  sta [__rc8]
  sta [__rc8], y
  sta t0
  lda #mos16(20000)     // CELL_HEIGHT_LIMIT
  sta t1
  rtl
// u16 walls_easy(Vec3f pos, f32 offset, f32 radius): is there none
FN walls_easy
  pha
  lda >gNears+4
  beq 1f
  phy
  ldy #mos16(2)
  lda [__rc2], y
  sec
  sbc >gNearAll+32
  cmp >gNearAll+34
  bcs 3f
  ldy #mos16(10)
  lda [__rc2], y
  sec
  sbc >gNearAll+40
  cmp >gNearAll+42
  bcs 3f
  ldy #mos16(4)
  lda 3, s
  clc
  adc [__rc2], y
  iny
  iny
  txa
  adc [__rc2], y
  sec
  sbc >gNearAll+36
  cmp >gNearAll+38
  bcs 3f
  ply
  lda #mos16(0xffff)
  bra .Lwallwhole
3:
  ply
1:
  lda 1, s
  phx
  phy
  jsl wall_first
  ply
  plx
  cmp #mos16(0)
  bne .Lwallwhole
  pla
  lda #mos16(1)
  rtl
.Lwallwhole:
  sta >scan_found
  pla
  sta >scan_args
  txa
  sta >scan_args+2
  tya
  sta >scan_args+4
  lda <__rc6
  sta >scan_args+6
  lda <__rc2
  sta >scan_args+8
  lda <__rc4
  sta >scan_args+10
  lda #mos16(0)
  rtl

// A step of a school of fish: game/people.inc has the same in C, and says what is at $a0
#define fmy   <0xa0
#define ftop  <0xa2
#define flo   <0xa4
#define frange <0xa6
#define ffar  <0xa8
#define fleft <0xaa
#define fphase <0xac
#define fat   <0xae
#define fi4   <0xb2
#define fy    <0xb4
#define fdy   <0xb6
#define fd    <0xb8
#define fby   <0xba
#define fx    <0xbc
FN fish_go
  lda fleft
  bne 1f
  rtl
1:
  phb
  sep #0x20
  lda <0xb0             // their bank
  pha
  plb
  rep #0x20
  ldx fat
  stz fi4
.Lfish:
  lda mos16(10), x      // it flees: faster
  bit #mos16(1024)
  beq 2f
  lda fi4
  and #mos16(31)
  clc
  adc #mos16(104)
  sta fby
  lda mos16(7), x
  and #mos16(255)
  cmp fby
  bcs 2f
  adc #mos16(4)
  sep #0x20
  sta mos16(7), x
  rep #0x20
2:
  lda mos16(2), x
  sta fy
  sec
  sbc fmy
  sta fdy
  lda fy
  sec
  sbc ftop
  bmi 3f
  lda ftop              // at the top
  ldy fdy
  bmi 8f
  cpy #mos16(301)
  bcc 8f
  dec
  bra 8f
3:
  lda fy
  sec
  sbc flo
  cmp frange
  bcs 9f
  ldy #mos16(2)         // how fast: 2 near him, 4, 10 in the aquarium if it is far from where it wants to be
  lda fdy
  bpl 4f
  eor #mos16(0xffff)
  inc
4:
  cmp #mos16(500)
  bcc 5f
  ldy #mos16(4)
5:
  sty fby
  lda fdy
  sec
  sbc mos16(8), x
  sta fd
  bpl 6f
  eor #mos16(0xffff)
  inc
6:
  cmp ffar
  bcc 7f
  beq 7f
  ldy #mos16(10)
  sty fby
7:
  cmp fby               // |d|
  bcc 71f
  beq 71f
  lda fd
  bmi 72f
  lda fy
  sec
  sbc fby
  bra 8f
72:
  lda fy
  clc
  adc fby
  bra 8f
71:
  lda fy
  sec
  sbc fd
8:
  sta mos16(2), x
9:
  lda mos16(7), x       // ahead
  and #mos16(255)
  sta MA
  lda mos16(6), x
  and #mos16(255)
  asl
  asl
  asl
  asl
  asl
  stx fx
  tax
  tay
  lda >ROM_SINES, x
  sta MB
  tya
  clc
  adc #mos16(2048)
  and #mos16(0x1fff)
  tax
  lda fphase
  and #mos16(3)
  clc
  adc PH
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  tay
  lda >ROM_SINES, x
  sta MB
  ldx fx
  tya
  clc
  adc mos16(0), x
  sta mos16(0), x
  lda fphase
  inc
  sta fphase
  inc
  and #mos16(3)
  clc
  adc PH
  cmp #mos16(0x8000)
  ror
  cmp #mos16(0x8000)
  ror
  clc
  adc mos16(4), x
  sta mos16(4), x
  lda fi4
  clc
  adc #mos16(4)
  sta fi4
  txa
  clc
  adc #mos16(12)
  tax
  dec fleft
  beq 1f
  jmp mos16(.Lfish)
1:
  plb
  rtl

// game/render.c, rock(): the ship's corners. $a0: the angle's sine, cosine, where they were at rest (bank 43): two words each
FN rock_go
  phb
  pea 0x4343
  plb
  plb
  ldx #mos16(0)
  ldy #mos16(0)
1:
  lda <0xa2
  sta MA
  lda (0xa4), y
  sta MB
  iny
  iny
  nop
  lda P0
  asl
  lda PH
  rol
  clc
  adc #mos16(820)
  sta <0xa6
  lda (0xa4), y
  sta MB                // MA stays
  sta <0xaa
  nop
  lda P0
  asl
  lda PH
  rol
  clc
  adc #mos16(2375)
  sta <0xa8
  lda <0xa0
  sta MA
  lda <0xaa
  sta MB
  dey
  dey
  nop
  lda P0
  asl
  lda PH
  rol
  eor #mos16(0xffff)
  sec
  adc <0xa6
  sta mos16(0xb702+8*ROM_SHIP_FROM), x
  lda (0xa4), y
  sta MB
  nop
  nop
  lda P0
  asl
  lda PH
  rol
  clc
  adc <0xa8
  sta mos16(0xb704+8*ROM_SHIP_FROM), x
  lda #mos16(0)
  sta >render_seen+8*ROM_SHIP_FROM+6, x
  tya
  clc
  adc #mos16(4)
  tay
  txa
  clc
  adc #mos16(8)
  tax
  cpx #mos16(8*ROM_SHIP_CORNERS)
  beq 2f
  jmp 1b
2:
  plb
  rtl
