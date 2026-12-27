// P_CheckPosition: what a thing would touch at a place. Most of what is near in the blocks it does
// not touch, which this finds out by itself; the rest is for the C functions.
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306
#define BLOCKBUCKETS 256        // SA1_BUCKETS
// D = $0300 but for calls to C. None of these is touched by what goes on after such a call: what
// sees or moves another thing ends in P_CheckThings returning 0.
#define left   <0x10
#define right  <0x12
#define bottom <0x14
#define top    <0x16
#define radius <0x18    // in whole units
#define self   <0x1a    // the map thing that this is, or -1
#define boxed  <0x1c    // .Lnearbox is still in $0300
#define bx     <0x22    // the block
#define by     <0x24
#define block  <0x26    // its number
#define column <0x28
#define xh     <0x2a
#define yl     <0x2c
#define yh     <0x2e
#define ref    <0x30
#define index  <0x32
#define last   <0x34
#define p      <0x4c
#define rl     <0x50
#define lo     <0x52
#define hi     <0x54
#define dist   <0x56
// sa1_cp, which C has in bank $40, is for C
#define only   mos16(sa1_cp+34)    // just the things
#define passed mos16(sa1_cp+36)    // set if none was in the way
#define box    _g_tmbbox           // top, bottom, left, right
#define near(v) mos16(v)

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

.macro HALF             // arithmetically to the right
  cmp #mos16(32768)
  ror
.endm

.macro QUARTERS to      // A quarter units to the fixed_t \to
  stz lo
  cmp #mos16(32768)
  ror
  ror lo
  cmp #mos16(32768)
  ror
  ror lo
  tax
  lda lo
  sta near(\to)
  stx near(\to+2)
.endm

.macro BLOCKOF          // A >> 7, arithmetically
  asl
  xba
  and #mos16(255)
  bcc 91f
  ora #mos16(65280)
91:
.endm

.macro LESS b           // N set if A < the operand, both signed
  sec
  sbc \b
  bvc 90f
  eor #mos16(32768)
90:
.endm

// void A_Chase(mobj_t* actor): a monster's turn and step. X: its mobjext_t, the thing itself being 32 bytes behind.
// Nothing is changed before all is known that P_ChaseRest (p_enemy2.c), the whole of it in C, is for.
FN A_Chase
  lda <__rc2
  sec
  sbc #mos16(32)
  tax
  lda near(26), x       // movedir, threshold
  and #mos16(0xff00)
  bne .Lchaserest
  ldy near(20), x       // target
  beq .Lchaserest
  lda near(28), y
  and #mos16(4)         // MF_SHOOTABLE
  beq .Lchaserest
  lda near(60), x
  and #mos16(0x80)      // MF_JUSTATTACKED
  beq 1f
.Lchaserest:
  jmp >P_ChaseRest
1:
  phx
  lda near(46), x       // type
  and #mos16(255)
  sta >MA
  lda #mos16(46)        // of mobjinfo_t
  sta >MB
  ldy near(22), x       // movecount
  nop
  lda >P0
  tax
  lda >mobjinfo+34, x   // missilestate: not before movecount is 0
  beq 1f
  tya
  beq .Lchaserest1
  lda near(_g_gameskill)
  cmp #mos16(4)
  bcs .Lchaserest1
1:
  phx
  lda >mobjinfo+32, x   // meleestate
  beq .Lchase
  lda 3, s
  tax
  ldy near(20), x
  cpy near(_g_player)   // 60 units from one with the player's radius, which is 16
  bne 3f
  lda near(34), x
  sec
  sbc near(2), y
  bpl 1f
  eor #mos16(65535)
  inc
1:
  cmp #mos16(62)
  bcs .Lchase
  lda near(38), x
  sec
  sbc near(6), y
  bpl 1f
  eor #mos16(65535)
  inc
1:
  cmp #mos16(62)
  bcs .Lchase
3:
  jsr .Lchaser
  jsl P_CheckMeleeRange
  cmp #mos16(0)
  beq .Lchase
  jsr .Lchaser
  plx
.Lchaserest1:
  pla
  clc
  adc #mos16(32)
  sta <__rc2
  jmp >P_ChaseRest
.Lchase:
  lda 3, s
  tax
  lda near(24), x       // reactiontime
  beq 1f
  dec
  sta near(24), x
1:
  lda near(26), x       // turns towards movedir by 45 degrees
  cmp #mos16(8)
  beq .Lnewdir          // DI_NODIR; but first
  xba
  asl
  asl
  asl
  asl
  asl
  sta <__rc2
  stz near(56), x
  lda near(58), x
  and #mos16(0xe000)
  sta near(58), x
  sec
  sbc <__rc2
  beq 3f
  bmi 1f
  lda near(58), x
  sec
  sbc #mos16(0x2000)
  bra 2f
1:
  lda near(58), x
  clc
  adc #mos16(0x2000)
2:
  sta near(58), x
3:
  dec near(22), x
  bmi .Lnewdir2
  jsr .Lchaser
  jsl sa1_move
  cmp #mos16(0)
  beq .Lchaseblocked
  lda 3, s
  tax
  stz near(52), x       // z = P_FromQuarters(floorz)
  lda near(64), x
  cmp #mos16(0x8000)
  ror
  ror near(52), x
  cmp #mos16(0x8000)
  ror
  ror near(52), x
  sta near(54), x
  bra .Lchasesound
.Lchaseblocked:
  lda near(_g_numspechit)
  beq .Lnewdir2
  jsr .Lchaser
  jsl P_MoveOpens
  cmp #mos16(0)
  bne .Lchasesound
  bra .Lnewdir2
.Lnewdir:
  dec near(22), x
.Lnewdir2:
  jsr .Lchaser
  jsl P_NewChaseDir
.Lchasesound:
  plx
  lda >mobjinfo+45, x   // activesound
  and #mos16(255)
  beq 1f
  jsl P_Random
  cmp #mos16(3)
  bcs 1f
  lda 1, s
  clc
  adc #mos16(32)
  sta <__rc2
  lda #mos16(64)
  sta <__rc4
  jsl P_ActiveSound
1:
  plx
  rtl

// The thing as a C function's argument
.Lchaser:
  lda 5, s
  clc
  adc #mos16(32)
  sta <__rc2
  lda #mos16(64)
  sta <__rc4
  rts

// boolean sa1_move(mobj_t* actor): a step the way it goes, by P_TryMove. movedir: 0 east, 1 northeast, 2 north...
FN sa1_move
  lda <__rc2
  sec
  sbc #mos16(6)         // movedir, 6 before the thing itself
  tax
  lda near(20), x       // type
  and #mos16(255)
  sta >MA
  lda #mos16(46)        // of mobjinfo_t
  sta >MB
  txy
  nop
  lda >P0
  tax
  lda >mobjinfo, x      // speed, whole units
  tyx
  sta >MA
  sta <0x4a
  lda #mos16(23500)
  sta >MB
  lda near(8), x
  sta <0x4c             // x
  lda near(12), x
  sta <0x46             // y
  lda >P0
  asl
  sta <0x4e             // 47000 times the speed
  lda >P0+2
  rol
  sta <0x50
  lda near(0), x
  and #mos16(7)
  lsr
  bcs .Laslant
  beq .Least
  lsr                   // 1 north, 2 west, 3 south
  bcc .Lwest
  beq 1f
  lda <0x46
  sbc <0x4a             // carry set
  sta <0x46
  bra .Lstraight
1:
  lda <0x46
  clc
  adc <0x4a
  sta <0x46
  bra .Lstraight
.Lwest:
  sec
  lda <0x4c
  sbc <0x4a
  sta <0x4c
  bra .Lstraight
.Least:
  lda <0x4c
  clc
  adc <0x4a
  sta <0x4c
.Lstraight:
  ldy near(10), x
  lda near(6), x
  bra .Lgo
.Laslant:               // A: 0 for 1, 1 for 3, 2 for 5, 3 for 7
  cmp #mos16(2)
  bcs 1f
  tay
  clc                   // 1, 3: north
  lda near(10), x
  adc <0x4e
  sta <0x52
  lda <0x46
  adc <0x50
  bra 2f
1:
  eor #mos16(3)         // 5: 1, west; 7: 0, east
  tay
  sec
  lda near(10), x
  sbc <0x4e
  sta <0x52
  lda <0x46
  sbc <0x50
2:
  sta <0x46
  cpy #mos16(0)
  beq 3f
  sec                   // west
  lda near(6), x
  sbc <0x4e
  tay
  lda <0x4c
  sbc <0x50
  bra 4f
3:
  clc
  lda near(6), x
  adc <0x4e
  tay
  lda <0x4c
  adc <0x50
4:
  sta <0x4c
  tya
  ldy <0x52
.Lgo:
  ldx <0x4c
  jsl P_TryMove
  rtl

// boolean P_CheckPosition(mobj_t* thing, fixed_t x, fixed_t y)
FN P_CheckPosition
  sta near(tmx)
  stx near(tmx+2)
  sty near(tmy)
  lda <__rc6
  sta near(tmy+2)
  ldx <__rc2
  stx near(tmthing)
  lda #mos16(64)
  sta near(tmthing+2)
  phd
  lda #mos16(768)
  tcd
  lda near(14), x       // type
  and #mos16(255)
  asl
  adc #mos_ptr32_lo16(thingradii)
  tay
  lda near(30), x       // MF_CORPSE
  and #mos16(16)
  beq 1f
  lda near(36), x
  cmp #mos16(306)       // S_GIBS
  bne 1f
  lda #mos16(0)
  bra 2f
1:
  lda near(0), y
2:
  sta radius
  lda near(tmy)
  sta near(box)
  sta near(box+4)
  lda near(tmx)
  sta near(box+8)
  sta near(box+12)
  clc
  lda near(tmy+2)
  adc radius
  sta near(box+2)
  sec
  sbc <0xde
  sta top
  sec
  lda near(tmy+2)
  sbc radius
  sta near(box+6)
  sec
  sbc <0xde
  sta bottom
  sec
  lda near(tmx+2)
  sbc radius
  sta near(box+10)
  sec
  sbc <0xdc
  sta left
  clc
  lda near(tmx+2)
  adc radius
  sta near(box+14)
  sec
  sbc <0xdc
  sta right
  stz passed
  lda only
  beq 1f
  ldx near(tmthing)
  brl .Lonly
1:
  jsl sa1_pointattm
  sta near(sa1_tmss)    // for P_TryMove
  tay
  lda near(_g_subsecsector)
  sta p
  lda near(_g_subsecsector+2)
  sta p+2
  lda [p], y
  and #mos16(255)
  asl
  asl
  asl
  adc near(_g_sectors)
  tay
  lda near(0), y
  QUARTERS _g_tmfloorz
  sta near(_g_tmdropoffz)
  stx near(_g_tmdropoffz+2)
  lda near(2), y
  QUARTERS _g_tmceilingz
  stz near(_g_ceilingline)
  stz near(_g_ceilingline+2)
  pea mos16(0)
  pld
  jsl P_NextValidCount
  pea mos16(768)
  pld
  stz near(_g_numspechit)
  ldx near(tmthing)
.Lonly:
  lda near(28), x
  and #mos16(0x1000)    // MF_NOCLIP
  beq 1f
.Lpassed:
  inc passed
.Lyes:
  lda #mos16(1)
  ldx #mos16(0)
  pld
  rtl
1:

  // Things first. They are in the block of their middle, which may be MAXRADIUS away.
  lda right
  clc
  adc #mos16(32)
  BLOCKOF
  sta xh
  lda top
  clc
  adc #mos16(32)
  BLOCKOF
  sta yh
  lda bottom
  sec
  sbc #mos16(32)
  BLOCKOF
  sta yl
  lda left
  sec
  sbc #mos16(32)
  BLOCKOF
  jsr .Lfirst
  bcs .Llines
  jsr .Lplist
  ldx near(tmthing)
  lda near(30), x       // MF_INPLACE
  asl
  lda #mos16(65535)
  bcc 1f
  lda near(10), x       // sprev
1:
  sta self
.Lthings:
  lda block
.Lthingsof:
  asl
  tay
  and #mos16(2*BLOCKBUCKETS-1)
  adc near(_g_blocklinks)
  tax
  lda near(0), x
  sta ref
  tax
  lda [p], y
  iny
  iny
  cmp [p], y
  bne 1f
  cpx #mos16(0)
  beq .Lnextthings      // nothing in it, as in most
1:
  sta index
  lda [p], y
  sta last
  jsr .Lblock
  bcc .Lnextthings
  brl .Lno
.Lnextthings:           // as .Lnext has it
  lda by
  cmp yh
  bcs 1f
  inc
  sta by
  lda block
  adc near(_g_bmapwidth)
  sta block
  bra .Lthingsof
1:
  lda bx
  cmp xh
  bcs .Llines
  inc
  sta bx
  lda yl
  sta by
  lda column
  inc
  sta column
  sta block
  bra .Lthingsof

.Llines:
  lda only
  beq 1f
  brl .Lpassed
1:
  inc passed

  // No line may be near at all: tools/mkrom.py, clear
  lda radius
  cmp #mos16(21)
  bcs .Lsfar
  lda near(tmx+2)
  sec
  sbc <0xdc
  sta lo
  asl
  xba
  and #mos16(255)       // which byte of a row
  cmp near(sa1_clearw)
  bcs .Lsfar
  sta hi
  lda near(tmy+2)
  sec
  sbc <0xde
  lsr
  lsr
  lsr
  lsr
  cmp near(sa1_clearh)
  bcc 1f
.Lsfar:
  brl .Lsearch
1:
  sta >MA
  lda near(sa1_clearw)
  sta >MB
  lda near(sa1_clearat)
  sta p
  lda near(sa1_clearat+2)
  sta p+2
  lda hi
  adc #mos16(4)
  adc >P0
  tay
  lda lo
  lsr
  lsr
  lsr
  and #mos16(14)
  tax
  lda [p], y
  and >.Lbits, x
  beq .Lsearch
  brl .Lyes
.Lbits:
  .short 1, 2, 4, 8, 16, 32, 64, 128
.Lsearch:
  lda right
  BLOCKOF
  sta xh
  lda top
  BLOCKOF
  sta yh
  lda bottom
  BLOCKOF
  sta yl
  lda left
  BLOCKOF
  jsr .Lfirst
  bcc 1f
  brl .Lyes
1:
  jsr .Lnearbox         // PIT_CheckLine leaves it alone
.Lblocklines:
  lda block
  asl
  tay
  lda near(_g_blockmap)
  sta p
  lda near(_g_blockmap+2)
  sta p+2
  lda [p], y            // the list's place; it starts with a 0
  inc
  stz hi
  asl
  rol hi
  clc
  adc near(_g_blockmaplump)
  sta <0x00
  lda hi
  adc near(_g_blockmaplump+2)
  sta <0x02
  lda #mos16(1)
1:
  jsl sa1_nearline
  cmp #mos16(65535)
  beq 2f
  asl
  asl
  asl
  asl
  asl
  clc
  adc near(_g_maplines)
  pea mos16(0)
  pld
  sta <__rc2
  lda near(_g_maplines+2)
  adc #mos16(0)
  sta <__rc4
  jsl PIT_CheckLine     // leaves $0300 alone; a boolean has 16 bits (sa1.h)
  tax
  pea mos16(768)
  pld
  txa
  beq .Lno
  lda #mos16(0)
  bra 1b
2:
  jsr .Lnext
  bcc .Lblocklines
  brl .Lyes
.Lno:
  lda #mos16(0)
  tax
  pld
  rtl

// The blocks from column A and row yl to xh and yh, as far as they are on the map: the first one,
// or carry set if there is none
.Lfirst:
  cmp #mos16(0)
  bpl 1f
  lda #mos16(0)
1:
  sta bx
  lda xh
  bmi 2f
  cmp near(_g_bmapwidth)
  bcc 1f
  lda near(_g_bmapwidth)
  dec
  sta xh
1:
  cmp bx
  bcc 2f
  lda yl
  bpl 1f
  stz yl
1:
  lda yh
  bmi 2f
  cmp near(_g_bmapheight)
  bcc 1f
  lda near(_g_bmapheight)
  dec
  sta yh
1:
  cmp yl
  bcs 1f
2:
  sec
  rts
1:
  lda yl
  sta by
  sta >MA
  lda near(_g_bmapwidth)
  sta >MB
  clc
  lda bx
  nop
  adc >P0
  sta block
  sta column
  clc
  rts

// The next one; carry set after the last
.Lnext:
  lda by
  cmp yh
  bcs 1f
  inc
  sta by
  lda block
  adc near(_g_bmapwidth)
  sta block
  clc
  rts
1:
  lda bx
  cmp xh
  bcs 1f
  inc
  sta bx
  lda yl
  sta by
  lda column
  inc
  sta column
  sta block
1:
  rts

// Where the lists of the map's things are; C has used p and $0300
.Lplist:
  lda near(tlblockfirst)
  sta p
  lda near(tlblockfirst+2)
  sta p+2
  stz boxed
  rts

// _g_tmbbox in whole units, what it touches being strictly inside, for walk.S
.Lnearbox:
  lda near(box+10)
  sta <0x04
  lda near(box+12)
  cmp #mos16(1)
  lda near(box+14)
  adc #mos16(0)
  sta <0x06
  lda near(box)
  cmp #mos16(1)
  lda near(box+2)
  adc #mos16(0)
  sta <0x08
  lda near(box+6)
  sta <0x0a
  rts

// The things of a block: carry set if one of them is in the way
.Lblock:
  ldx ref
  bne 1f
  brl .Lplaced
1:
  lda bx
  xba
  lsr
  sta lo                // the block's place less the map's
  lda by
  xba
  lsr
  sta hi
.Lchain:
  lda near(2), x
  sec
  sbc <0xdc
  and #mos16(65408)
  cmp lo
  bne .Lskip
  lda near(6), x
  sec
  sbc <0xde
  and #mos16(65408)
  cmp hi
  beq 4f
.Lskip:
  lda near(16), x       // bnext
  tax
  bne .Lchain
  brl .Lplaced
4:
  lda near(14), x
  bit #mos16(0xc0)
  beq 1f
  bit #mos16(0x100)     // a corpse at rest
  bne .Lskip
  bit #mos16(0x80)
  bne .Ltouch
  and #mos16(0x3f)
  bra 2f
1:
  tay
  lda near(28), x       // not MF_SOLID, MF_SPECIAL or MF_SHOOTABLE
  and #mos16(7)
  beq .Lskip
  cpx near(tmthing)
  beq .Lskip
  tya
  and #mos16(255)
2:
  asl
  adc #mos_ptr32_lo16(thingradii)
  tay
  lda near(0), y
  clc
  adc radius
  sta dist
  sec                   // as far from it as both radii?
  lda near(0), x
  sbc near(tmx)
  sta rl
  lda near(2), x
  sbc near(tmx+2)
  bpl 1f
  clc
  adc dist
  bmi .Lskip
  bne 3f
  lda rl
  beq .Lskip
  bra 3f
1:
  cmp dist
  bcs .Lskip
3:
  sec
  lda near(4), x
  sbc near(tmy)
  sta rl
  lda near(6), x
  sbc near(tmy+2)
  bpl 1f
  clc
  adc dist
  bmi .Lskip
  bne .Ltouch
  lda rl
  beq .Lskip
  bra .Ltouch
1:
  cmp dist
  bcc .Ltouch
  brl .Lskip
.Ltouch:                // C goes on from here
  stx ref
.Lrest:
  lda ref
  sta near(sa1_cp+24)
  lda block
  sta near(sa1_cp+12)
  lda bx
  sta near(sa1_cp+8)
  lda by
  sta near(sa1_cp+10)
  lda index
  sta near(sa1_cp+26)
  lda self
  sta near(sa1_cp+32)
  pea mos16(0)
  pld
  jsl P_CheckThings
  pea mos16(768)
  pld
  pha
  jsr .Lplist
  pla
  eor #mos16(1)
  lsr
  rts
.Lplaced:               // the map's own things, where they were put
  stz ref
  lda index
  cmp last
  bcs 1f
  lda boxed
  bne 2f
  jsr .Lnearbox
  inc boxed
2:
  lda last
  sta <0x20
  lda index
3:
  jsl sa1_nearthing
  sta index
  cmp #mos16(65535)
  beq 1f
  lda <0x38         // its number, of sa1_nearthing
  cmp self
  bne .Lrest
  lda index             // itself is not in its way
  inc
  cmp last
  bcc 3b
1:
  clc
  rts

#undef p
#define p      <0x42    // D = 0
// boolean P_TryMove(mobj_t* thing, fixed_t x, fixed_t y)
#define SECBUCKETSMASK 15
#define hl    <0x46     // the thing's height; none of these is kept by calls
#define hh    <0x48
#define link  <0x4a
#define next  <0x4c
FN P_TryMove
  pei (__rc2)
  pha
  phx
  phy
  pei (__rc6)
  jsl P_CheckPosition
  tay
  bne 1f
.Lstays:
  tsc                   // solid wall or thing, or it does not fit
  clc
  adc #mos16(10)
  tcs
  lda #mos16(0)
  tax
  rtl
1:
  lda 9, s
  tax
  lda near(28), x
  and #mos16(0x1000)    // MF_NOCLIP
  beq 1f
  jmp .Lfits
1:
  lda near(14), x       // P_Height
  and #mos16(255)
  asl
  tay
  stz hl
  lda near(30), x
  and #mos16(16)        // MF_CORPSE
  bne 1f
  lda near(thingheights), y
  bra 2f
1:
  lda near(36), x
  cmp #mos16(306)       // S_GIBS
  bne 1f
  lda #mos16(0)
  bra 2f
1:
  lda near(thingheights), y
  lsr
  ror hl
  lsr
  ror hl
2:
  sta hh
  sec                   // does it fit?
  lda near(_g_tmceilingz)
  sbc near(_g_tmfloorz)
  tay
  lda near(_g_tmceilingz+2)
  sbc near(_g_tmfloorz+2)
  cpy hl
  sbc hh
  bvc 1f
  eor #mos16(32768)
1:
  bmi .Lstays
  sec                   // or would it have to go down first?
  lda near(_g_tmceilingz)
  sbc near(20), x
  tay
  lda near(_g_tmceilingz+2)
  sbc near(22), x
  cpy hl
  sbc hh
  bvc 1f
  eor #mos16(32768)
1:
  bmi .Lstays
  sec                   // too big a step up: more than 24
  lda near(_g_tmfloorz)
  sbc near(20), x
  tay
  lda near(_g_tmfloorz+2)
  sbc near(22), x
  cpy #mos16(1)
  sbc #mos16(24)
  bvc 1f
  eor #mos16(32768)
1:
  bmi 1f
  jmp .Lstays
1:
  lda near(28), x
  and #mos16(0x400)     // MF_DROPOFF
  bne .Lfits
  sec
  lda near(_g_tmfloorz)
  sbc near(_g_tmdropoffz)
  tay
  lda near(_g_tmfloorz+2)
  sbc near(_g_tmdropoffz+2)
  cpy #mos16(1)
  sbc #mos16(24)
  bvc 1f
  eor #mos16(32768)
1:
  bmi .Lfits
  jmp .Lstays

.Lfits:
  lda near(_g_tmfloorz) // to quarter units, which it is in
  asl
  sta hl
  lda near(_g_tmfloorz+2)
  rol
  asl hl
  rol
  sta near(32), x
  lda near(_g_tmceilingz)
  asl
  sta hl
  lda near(_g_tmceilingz+2)
  rol
  asl hl
  rol
  sta near(34), x
  lda near(0), x
  pha
  lda near(2), x
  pha
  lda near(4), x
  pha
  lda near(6), x
  pha
  lda near(30), x
  bpl .Llinked          // MF_INPLACE: it has no links yet
  stx <__rc2
  lda #mos16(64)
  sta <__rc4
  lda near(sa1_tmss)
  sta <__rc8
  lda 9, s
  sta <__rc6
  lda 11, s
  tay
  lda 13, s
  tax
  lda 15, s
  jsl P_MoveThing
  jmp .Lmoved
.Llinked:
  lda 15, s
  sta near(0), x
  lda 13, s
  sta near(2), x
  lda 11, s
  sta near(4), x
  lda 9, s
  sta near(6), x
  lda near(28), x
  and #mos16(8)         // MF_NOSECTOR
  beq 1f
  lda near(sa1_tmss)
  sta near(12), x
  jmp .Lsectordone
1:
  lda near(_g_subsecsector)
  sta p
  lda near(_g_subsecsector+2)
  sta p+2
  ldy near(sa1_tmss)
  tya
  sta near(12), x
  lda [p], y
  and #mos16(SECBUCKETSMASK)
  asl
  adc near(_g_secthings)
  cmp near(10), x
  beq .Lsectordone      // first in its list it would be so again
  sta link
  ldy near(10), x       // sprev
  lda near(8), x        // snext
  sta near(0), y
  beq 1f
  sta next
  tya
  ldy next
  sta near(10), y
1:
  ldy link
  lda near(0), y
  sta near(8), x
  beq 1f
  sta next
  txa
  clc
  adc #mos16(8)
  ldy next
  sta near(10), y
1:
  lda link
  sta near(10), x
  tay
  txa
  sta near(0), y
.Lsectordone:

  lda near(28), x
  and #mos16(16)        // MF_NOBLOCKMAP
  beq 1f
  jmp .Lmoved
1:
  stz link              // off the map
  lda near(2), x
  sec
  sbc >0x0003dc
  bmi 1f
  asl
  xba
  and #mos16(255)
  cmp near(_g_bmapwidth)
  bcs 1f
  sta next
  lda near(6), x
  sec
  sbc >0x0003de
  bmi 1f
  asl
  xba
  and #mos16(255)
  cmp near(_g_bmapheight)
  bcs 1f
  sta >MA
  lda near(_g_bmapwidth)
  sta >MB
  clc
  lda next
  nop
  adc >P0
  and #mos16(BLOCKBUCKETS-1)
  asl
  adc near(_g_blocklinks)
  sta link
1:
  lda near(18), x       // bprev
  cmp link
  bne 1f
  tay
  bne .Lmoved
1:
  tay
  beq 1f
  lda near(16), x       // bnext
  sta near(0), y
  beq 1f
  sta next
  tya
  ldy next
  sta near(18), y
1:
  ldy link
  bne 1f
  stz near(16), x
  stz near(18), x
  bra .Lmoved
1:
  lda near(0), y
  sta near(16), x
  beq 1f
  sta next
  txa
  clc
  adc #mos16(16)
  ldy next
  sta near(18), y
1:
  lda link
  sta near(18), x
  tay
  txa
  sta near(0), y

.Lmoved:                // the lines it touches that do something
  lda 17, s
  tax
  lda near(28), x
  and #mos16(0x1000)
  bne 2f
  lda near(_g_numspechit)
  bne 1f
  dec near(_g_numspechit)
  bra 2f
1:
  stx <__rc2
  lda #mos16(64)
  sta <__rc4
  lda 1, s
  sta <__rc6
  lda 3, s
  tay
  lda 5, s
  tax
  lda 7, s
  jsl P_CrossedLines
2:
  tsc
  clc
  adc #mos16(18)
  tcs
  lda #mos16(1)
  ldx #mos16(0)
  rtl
