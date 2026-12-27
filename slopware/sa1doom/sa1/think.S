// P_RunThinkers: the things that are awake, and between them, in the map's order, those asleep,
// each a byte in sleeprec: 0 for one awake, otherwise its tics in the low 4 bits, how far its
// state is from the spawn state in the next 3, and MF_LOOKLATE.
#define MA  0x002251
#define MB  0x002253
#define P0  0x002306

// D = 0
#define th     <0x56    // the thinker
#define next   <0x58    // the next sleeper's byte
#define limit  <0x5a    // the thinker's own byte, or the end
#define first  <0x5c
#define end    <0x5e
// D = $0300
#define rec    <0x00
#define group  0x02     // the thing's sector, and in the high byte its group for P_Apart
#define spot   <0x04    // the thing's place in tlthings
#define kind   <0x06    // its type and angle
#define spawn  <0x08
#define state  <0x0a
#define moved  <0x0c    // the next state, from the spawn state
#define tics   <0x0e    // and its tics, and its action
#define late   <0x10
#define subs   <0x12    // _g_subsecsector
#define sector <0x16
#define ddx    <0x18
#define ddy    <0x1a
#define far_   <0x1c
#define tmp    <0x1e
#define reject <0x20
#define known  <0x24    // its place in sleepnext
#define things <0xc2    // tlthings
#define slots  <0xce    // for each sleeper its thing's type * 16, place in tlthings, sector and group: sleepers() in tools/mkrom.py
#define TH_MOBJ 1
#define TH_REMOVETHING 4
#define AC_LOOK 20
#define THINGS  32      // mobjext_t's mo

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

// void sa1_thinkers(void)
FN sa1_thinkers
  pei (th)
  pei (next)
  pei (limit)
  pei (first)
  pei (end)
  lda mos16(sleeprec)
  sta first
  sta next
  clc
  adc mos16(numthinking)
  sta end
  stz mos16(_g_runlast)
  lda #mos16(64)
  sta mos16(_g_runnext+2)
  ldx mos16(_g_thinkerclasscap+2)
.Lthink:                // the end of the list has type 0, so nothing to do
  stx th
  lda mos16(4), x
  and #mos16(255)
  cmp #mos16(TH_MOBJ)
  bne 3f
  lda mos16(28), x      // loadthing
  beq .Lnothing
  lda mos16(THINGS+30), x
  and #mos16(0x200)     // MF_RESPAWNED
  bne .Lnothing
  lda mos16(30), x      // slot
  clc
  adc first
  cmp next              // no sleeper before it, as for most: straight to its own turn
  beq 2f
  bcs 1f
.Lturn:
  sta mos16(_g_runlast)
  lda mos16(2), x
  sta mos16(_g_runnext)
  jmp .Lthing
2:
  cmp end
  beq 1f
  inc next
  bra .Lturn
3:
  cmp #mos16(8)
  bcs .Lquick
  cmp #mos16(TH_REMOVETHING)
  bne .Lnothing
  lda mos16(28), x      // of a thing that goes: as above, but its own turn does not come here
  beq .Lnothing
  lda mos16(THINGS+30), x
  and #mos16(0x200)
  bne .Lnothing
  lda mos16(30), x
  clc
  adc first
  bra 1f
.Lquick:                // a light with all sleepers done: these leave the list alone
  cmp #mos16(11)
  bcs .Lnothing
  ldy next
  cpy end
  bne .Lnothing
  ldy mos16(2), x
  sty mos16(_g_runnext)
  brl .Llights
.Lnothing:
  lda end
1:
  sta limit

.Lsleepers:
  ldx next
  cpx limit
  bcc 1f
  brl .Lawake
1:
  sep #32
.Leight:
  rep #32
  txa
  clc
  adc #mos16(8)
  cmp limit
  sep #32
  bcs 2f
  lda mos16(0), x
  beq 3f
  dec
  bit #15
  beq .Ldueat0
  sta mos16(0), x
3:
  lda mos16(1), x
  beq 3f
  dec
  bit #15
  beq .Ldueat1
  sta mos16(1), x
3:
  lda mos16(2), x
  beq 3f
  dec
  bit #15
  beq .Ldueat2
  sta mos16(2), x
3:
  lda mos16(3), x
  beq 3f
  dec
  bit #15
  beq .Ldueat3
  sta mos16(3), x
3:
  lda mos16(4), x
  beq 3f
  dec
  bit #15
  beq .Ldueat4
  sta mos16(4), x
3:
  lda mos16(5), x
  beq 3f
  dec
  bit #15
  beq .Ldueat5
  sta mos16(5), x
3:
  lda mos16(6), x
  beq 3f
  dec
  bit #15
  beq .Ldueat6
  sta mos16(6), x
3:
  lda mos16(7), x
  beq 3f
  dec
  bit #15
  beq .Ldueat7
  sta mos16(7), x
3:
  rep #32
  txa
  adc #mos16(8)         // carry clear: below limit
  tax
  sep #32
  bra .Leight
.Ldueat7:
  inx
.Ldueat6:
  inx
.Ldueat5:
  inx
.Ldueat4:
  inx
.Ldueat3:
  inx
.Ldueat2:
  inx
.Ldueat1:
  inx
.Ldueat0:
.Ldue1:
  brl .Ldue
2:
  lda mos16(0), x
  beq 3f
  dec
  bit #15               // its tics are at least 1
  beq .Ldue1
  sta mos16(0), x
3:
  inx
  cpx limit
  bcs 4f
  lda mos16(0), x
  beq 3f
  dec
  bit #15
  beq .Ldue1
  sta mos16(0), x
3:
  inx
  cpx limit
  bcc 2b
4:
  rep #32
  stx next
.Lawake:
  ldx th
  cpx #mos_ptr32_lo16(_g_thinkerclasscap)
  bne 1f
  brl .Ldone
1:
  lda next
  cmp limit
  bne 1f
  cmp end
  beq 1f
  inc next
1:
  lda limit
  sta mos16(_g_runlast)
  lda mos16(2), x
  sta mos16(_g_runnext)
  lda mos16(4), x
  and #mos16(255)
  beq .Lnext
  cmp #mos16(TH_MOBJ)
  bne .Lother
.Lthing:
  lda mos16(8), x       // momentum; P_MobjThinker for a thing at rest on the floor
  ora mos16(10), x
  ora mos16(12), x
  ora mos16(14), x
  ora mos16(16), x
  ora mos16(18), x
  bne .Lslow
  lda mos16(THINGS+20), x
  bne .Lslow
  lda mos16(THINGS+22), x
  asl
  asl
  cmp mos16(THINGS+32), x // floorz
  bne .Lslow
  lda mos16(THINGS+40), x // tics
  cmp #mos16(65535)
  beq .Lslow
  dec
  sta mos16(THINGS+40), x
  bne .Lcheck           // still what it was
  jsr .Lthat
  jsl P_MobjNextState
  bra 1f
.Lslow:
  brl .Lmoves
.Lstays:
  jsr .Lthat
  jsl P_MobjStays
1:
.Lwent:
  ldx th
  lda mos16(4), x
  and #mos16(255)
  cmp #mos16(TH_MOBJ)
  bne .Lnext
.Lcheck:                // P_SleepIfUnchanged's cheap half
  lda mos16(THINGS+30), x
  bpl .Lnext            // MF_INPLACE
  lda mos16(20), x      // target
  bne .Lnext
  lda mos16(28), x      // loadthing
  beq .Lnext
  jsr .Lthat
  jsl P_SleepIfUnchanged
.Lnext:
  ldx mos16(_g_runnext)
  jmp .Lthink
.Lother:
  cmp #mos16(8)         // TH_FLASH, TH_STROBE, TH_GLOW: most only count
  bcc .Lcall
  brl .Llights
.Lcall:
  asl
  asl
  tax
  lda >thinkers, x
  sta <0x52
  lda >thinkers+2, x
  sta <0x54
  jsr .Lthat
  jsl __mos_native_call_indirect
  ldx th
  lda mos16(4), x
  and #mos16(255)
  cmp #mos16(TH_MOBJ)
  beq .Lcheck
  bra .Lnext
.Ldone:
  stz mos16(_g_runnext)
  stz mos16(_g_runnext+2)
  pla
  sta end
  pla
  sta first
  pla
  sta limit
  pla
  sta next
  pla
  sta th
  rtl

// The thinker as a C function's argument
.Lthat:
  lda th
  sta <__rc2
  lda #mos16(64)
  sta <__rc4
  rts

.Ldue:                  // its state ends
  rep #32
  stx next
  jsr .Lsleepon
  bcs 1f
  inc next
  bra .Lsleepers
1:
  lda th
  sta mos16(_g_runnext)
  lda next
  sta mos16(_g_runlast)
  sec
  sbc first
  jsl P_SleeperTurn
  inc next
  ldx mos16(_g_runnext)
  cpx th
  bne 1f
  brl .Lsleepers
1:
  brl .Lthink           // it woke another one

// TH_FLASH and TH_STROBE count, TH_GLOW
.Llights:
  cmp #mos16(10)
  beq .Lglow
  bcc 1f
  brl .Lcall
1:
  sep #32
  lda mos16(14), x      // count
  dec
  beq 2f
  sta mos16(14), x
  rep #32
  brl .Lnext
2:
  rep #32
  lda mos16(4), x
  and #mos16(255)
  brl .Lcall
.Lglow:                 // T_Glow
  ldy mos16(8), x       // its sector
  sep #32
  lda mos16(14), x      // direction
  bmi 2f
  rep #32
  lda mos16(6), y       // lightlevel
  and #mos16(255)
  clc
  adc #mos16(8)
  cmp mos16(12), x      // not above the highest: turns
  bcs 3f
1:
  sep #32
  sta mos16(6), y
  rep #32
  brl .Lnext
2:
  rep #32
  lda mos16(6), y
  and #mos16(255)
  sec
  sbc #mos16(8)
  bmi 4f
  cmp mos16(6), x
  beq 4f
  bcs 1b
4:
  sep #32
  lda #1
  bra 5f
3:
  sep #32
  lda #255
5:
  sta mos16(14), x
  rep #32
  brl .Lnext

// P_MobjThinker for any other
.Lits:                  // its thing as a C function's argument
  lda th
  clc
  adc #mos16(THINGS)
  sta <__rc2
  lda #mos16(64)
  sta <__rc4
  rts
.Lmoves:
  lda mos16(8), x
  ora mos16(10), x
  ora mos16(12), x
  ora mos16(14), x
  beq 1f
  jsr .Lits
  jsl P_XYMovement
  ldx th
  lda mos16(4), x
  and #mos16(255)
  cmp #mos16(TH_MOBJ)
  bne .Lgone
1:
  lda mos16(16), x      // momz
  ora mos16(18), x
  bne 2f
  lda mos16(THINGS+32), x // floorz, in quarters: is z the same?
  tay
  cmp #mos16(32768)
  ror
  cmp #mos16(32768)
  ror
  cmp mos16(THINGS+22), x
  bne 2f
  tya
  and #mos16(3)
  lsr
  ror
  ror
  cmp mos16(THINGS+20), x
  beq 3f
2:
  jsr .Lits
  jsl P_ZMovement
  ldx th
  lda mos16(4), x
  and #mos16(255)
  cmp #mos16(TH_MOBJ)
  bne .Lgone
3:
  lda mos16(THINGS+40), x // tics
  cmp #mos16(65535)
  beq 4f
  dec
  sta mos16(THINGS+40), x
  beq 5f
  brl .Lcheck
5:
  jsr .Lthat
  jsl P_MobjNextState
  brl .Lwent
4:
  brl .Lstays
.Lgone:
  brl .Lnext

// The turn of the sleeper at X, whose state ends now. Nearly always it does not notice the player
// and goes on in its next state. If not, or if there is anything else to it, carry is set, and
// nothing has changed.
.Lwake:
  lda #mos16(0)
  tcd
  sec
  rts
.Lkind:                 // its type and angle; Y stays
  phy
  lda spot
  clc
  adc #mos16(4)
  tay
  lda [things], y
  ply
  rts
.Lsleepon:
  lda #mos16(768)
  tcd
  lda mos16(0), x
  and #mos16(255)
  sta rec
  and #mos16(128)
  sta late
  txa
  sec
  sbc mos16(sleeprec)
  asl
  asl
  asl
  tay
  lda rec
  lsr
  lsr
  lsr
  and #mos16(14)
  ora [slots], y
  tax
  lda mos16(sleepnext), x // what comes next, if it was here before
  beq 1f
  sta tics
  bpl 2f
  brl .Llooks
2:
  brl .Lgoeson
1:
  stx known
  iny
  iny
  lda [slots], y
  sta spot
  dey
  dey
  jsr .Lkind
  and #mos16(255)
  sta >MA
  lda #mos16(46)        // of mobjinfo_t
  sta >MB
  nop
  nop
  lda >P0
  tax
  lda >mobjinfo+26, x   // spawnstate
  sta spawn
  lda rec
  lsr
  lsr
  lsr
  lsr
  and #mos16(7)
  clc
  adc spawn
  sta state
  asl
  adc state
  asl
  tax
  lda >states+4, x      // nextstate
  beq .Lwake3
  sta state
  sec
  sbc spawn
  cmp #mos16(8)
  bcs .Lwake3
  sta moved
  lda state
  asl
  adc state
  asl
  tax
  lda >states+2, x      // tics, action
  sta tics
  and #mos16(255)
  beq .Lwake3
  cmp #mos16(16)
  bcs .Lwake3
  lda moved             // tics | moved << 4 | 0x4000, or 0x8000 if it looks
  asl
  asl
  asl
  asl
  ora #mos16(0x4000)
  sta tmp
  lda tics
  xba
  and #mos16(255)
  beq 1f
  cmp #mos16(AC_LOOK)
  bne .Lwake3
  lda #mos16(0xc000)
1:
  ora tmp
  sta tmp
  lda tics
  and #mos16(15)
  ora tmp
  sta tics
  ldx known
  sta mos16(sleepnext), x
  bmi .Llooks
  brl .Lgoeson
.Lwake3:
  brl .Lwake
.Llooks:                // Y: still the slot's entry
  iny
  iny
  lda [slots], y
  sta spot
  iny
  iny
  lda [slots], y
  sta <group
  and #mos16(255)
  sta sector
  lda mos16(_g_soundtarget)
  beq 1f
  lda sector
  lsr
  lsr
  lsr
  clc
  adc mos16(sa1_heard)
  tax
  lda mos16(0), x
  sta tmp
  lda sector
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and tmp
  and #mos16(255)
  bne .Lwake2
1:
  lda late
  beq 1f
  stz late
.Lgoeson:
  lda late
  ora tics
  tay
  lda #mos16(0)
  tcd
  ldx next
  tya
  sep #32
  sta mos16(0), x
  rep #32
  clc
  rts
.Lwake2:
  brl .Lwake
1:
  lda mos16(_g_player+29) // health
  beq .Lgoeson
  bmi .Lgoeson
  // Do one-sided lines always hide them from each other? P_Apart. Straight along an axis and at an odd place, as
  // P_OddTrace has it, C looks.
  ldx mos16(_g_player)
  lda mos16(12), x
  cmp mos16(sa1_rowof)
  beq 1f
  lda mos16(sa1_groups)
  sta subs
  lda mos16(sa1_groups+2)
  sta subs+2
  lda mos16(12), x
  jsr .Lrow
1:
  lda <group+1
  and #mos16(255)
  tax
  lsr
  lsr
  lsr
  tay
  txa
  and #mos16(7)
  tax
  lda mos16(apartrow), y
  and >sa1_bits, x
  and #mos16(255)
  beq .Lnotapart
  ldy spot
  ldx mos16(_g_player)
  lda [things], y       // the same x or y, but for fractions?
  cmp mos16(2), x
  beq .Lnotapart
  sta tmp               // x
  iny
  iny
  lda [things], y
  cmp mos16(6), x
  beq .Lnotapart
  sec                   // is x as a height between the two?
  sbc tmp
  beq 2f
  sta ddy
  lda mos16(6), x
  sec
  sbc tmp
  beq 2f
  eor ddy
  bmi 2f
  brl .Lgoeson
2:
  lda mos16(sa1_odd)
  sta subs
  lda mos16(sa1_odd+2)
  sta subs+2
  lda tmp
  and #mos16(1023)
  lsr
  lsr
  lsr
  tay
  lda tmp
  and #mos16(7)
  tax
  lda [subs], y
  and >sa1_bits, x
  and #mos16(255)
  bne .Lnotapart
  brl .Lgoeson
.Lnotapart:
  lda mos16(_g_subsecsector)
  sta subs
  lda mos16(_g_subsecsector+2)
  sta subs+2
  lda sector
  sta >MA
  lda mos16(_g_numsectors)
  sta >MB
  ldx mos16(_g_player)  // mo
  ldy mos16(12), x
  lda [subs], y
  and #mos16(255)
  clc
  adc >P0
  sta tmp
  lsr
  lsr
  lsr
  tay
  lda mos16(_g_rejectmatrix)
  sta reject
  lda mos16(_g_rejectmatrix+2)
  sta reject+2
  lda tmp
  and #mos16(7)
  tax
  lda [reject], y
  and >sa1_bits, x
  and #mos16(255)
  beq 1f
  brl .Lgoeson
1:
  // The player may be in view. Well behind the monster's back is not.
  ldy spot
  ldx mos16(_g_player)
  lda mos16(2), x
  sec
  sbc [things], y
  sta ddx
  bpl 1f
  eor #mos16(65535)
  inc
1:
  sta far_
  iny
  iny
  lda mos16(6), x
  sec
  sbc [things], y
  sta ddy
  bpl 1f
  eor #mos16(65535)
  inc
1:
  cmp far_
  bcc 1f
  sta far_
1:
  lda far_
  cmp #mos16(80)
  bcc .Lask
  jsr .Lkind            // how far it is before the monster
  xba
  and #mos16(7)
  asl
  tax
  jmp (.Lfacing, x)
.Lfacing:
  .short .Least, .Lnortheast, .Lnorth, .Lnorthwest, .Lwest, .Lsouthwest, .Lsouth, .Lsoutheast
.Least:
  lda ddx
  bra 2f
.Lnortheast:
  lda ddx
  clc
  adc ddy
  bra 2f
.Lnorth:
  lda ddy
  bra 2f
.Lnorthwest:
  lda ddy
  sec
  sbc ddx
  bra 2f
.Lwest:
  lda #mos16(0)
  sec
  sbc ddx
  bra 2f
.Lsouthwest:
  lda #mos16(0)
  sec
  sbc ddx
  sec
  sbc ddy
  bra 2f
.Lsouth:
  lda #mos16(0)
  sec
  sbc ddy
  bra 2f
.Lsoutheast:
  lda ddx
  sec
  sbc ddy
2:
  bpl .Lfront
  eor #mos16(65535)
  sta tmp
  lda far_
  lsr
  lsr
  lsr
  lsr
  lsr
  clc
  adc #mos16(4)
  cmp tmp
  bcs .Lask
  brl .Lgoeson
.Lask:
  pei (tics)
  pei (spot)
  pei (sector)
  lda ddy               // the angle to the player: ddx and ddy are whole units, as the monster's place is
  sta >0x000042
  ldx mos16(_g_player)
  ldy mos16(4), x
  lda mos16(0), x
  pha
  ldx ddx
  lda #mos16(0)
  tcd
  pla
  jsl R_PointToAngle3
  tay
  lda #mos16(768)
  tcd
  sty tmp
  stx ddx
  lda 3, s              // less the monster's
  tax
  clc
  adc #mos16(4)
  tay
  lda [things], y       // type and angle
  pha                   // now 1, s: these, 3: the sector, 5: the place, 7: the tics
  and #mos16(0x700)
  asl
  asl
  asl
  asl
  asl
  sta ddy
  lda ddx
  sec
  sbc ddy
  cmp #mos16(0x4000)
  bcc .Lahead
  bne 1f
  lda tmp
  beq .Lahead
  lda #mos16(0x4000)
1:
  cmp #mos16(0xc000)
  bcs .Lahead
  pla
  pla
  pla
  bra .Lbehind
.Lfront:                // well before its front is ahead, as well behind its back is not
  sta tmp
  lda far_
  lsr
  lsr
  lsr
  lsr
  lsr
  clc
  adc #mos16(4)
  cmp tmp
  bcs .Lask
  pei (tics)
  pei (spot)
  pei (sector)
  lda spot
  tax
  clc
  adc #mos16(4)
  tay
  lda [things], y
  pha
.Lahead:                // sa1_sleeper: P_SleeperSees
  txy
  lda [things], y
  sta mos16(sa1_sleeper+2)
  iny
  iny
  lda [things], y
  sta mos16(sa1_sleeper+6)
  tya
  clc
  adc #mos16(10)
  tay
  lda [things], y
  sta mos16(sa1_sleeper+12)
  pla
  and #mos16(255)
  sta >MA
  sep #32
  sta mos16(sa1_sleeper+14)
  rep #32
  lda #mos16(46)        // of mobjinfo_t
  sta >MB
  pla
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tay
  lda >P0
  tax
  lda >mobjinfo+12, x   // flags
  sta mos16(sa1_sleeper+28)
  lda >mobjinfo+14, x
  sta mos16(sa1_sleeper+30)
  lda mos16(2), y       // no sector moves now
  sta mos16(sa1_sleeper+34)
  lda mos16(0), y
  sta mos16(sa1_sleeper+32)
  stz mos16(sa1_sleeper+20)
  cmp #mos16(0x8000)
  ror
  ror mos16(sa1_sleeper+20)
  cmp #mos16(0x8000)
  ror
  ror mos16(sa1_sleeper+20)
  sta mos16(sa1_sleeper+22)
  pla
  lda #mos16(0)
  tcd
  lda #mos_ptr32_lo16(sa1_sleeper)
  sta <__rc2
  lda mos16(_g_player)
  sta <__rc6
  lda #mos16(64)
  sta <__rc4
  sta <__rc8
  jsl P_CheckSight
  bra .Lasked
.Lbehind:
  lda mos16(tlslotthing)
  sta subs
  lda mos16(tlslotthing+2)
  sta subs+2
  lda >0x000058
  sec
  sbc mos16(sleeprec)
  asl
  tay
  lda [subs], y
  tax
  lda #mos16(0)
  tcd
  txa
  jsl P_SleeperSees
.Lasked:
  tax
  lda #mos16(768)
  tcd
  pla
  sta tics
  stz late
  cpx #mos16(0)
  beq 1f
  brl .Lwake
1:
  brl .Lgoeson

// int16_t sa1_see(mobj_t* t1, mobj_t* t2): 0 if t1 cannot see t2 for certain. First as P_Apart and P_OddTrace have it,
// then REJECT, then the line which was last in the way. Leaves the trace at $0300 for walk.S
#define one   <0x26
#define two   <0x28
.globl sa1_see
sa1_see:
  ldx <__rc2
  ldy <0x46             // t2
  lda #mos16(768)
  tcd
  stx one
  sty two
  lda mos16(sa1_groups)
  sta subs
  lda mos16(sa1_groups+2)
  sta subs+2
  lda mos16(12), y
  cmp mos16(sa1_rowof)
  beq 1f
  jsr .Lrow
1:
  ldx one
  ldy mos16(12), x
  lda [subs], y
  and #mos16(255)
  tax
  lsr
  lsr
  lsr
  tay
  txa
  and #mos16(7)
  tax
  lda mos16(apartrow), y
  and >sa1_bits, x
  and #mos16(255)
  bne 1f
  brl .Lmaybe
1:
  ldx one
  ldy two
  lda mos16(2), x       // the same x or y?
  sta tmp
  cmp mos16(2), y
  bne 1f
  lda mos16(0), x
  cmp mos16(0), y
  beq .Lmaybe
1:
  lda mos16(6), x
  cmp mos16(6), y
  bne 1f
  lda mos16(4), x
  cmp mos16(4), y
  beq .Lmaybe
1:
  lda mos16(0), x
  bne .Lhidden
  lda mos16(6), x       // is x as a height between the two?
  sec
  sbc tmp
  beq 2f
  sta ddy
  lda mos16(6), y
  sec
  sbc tmp
  beq 2f
  eor ddy
  bpl .Lhidden
2:
  lda mos16(sa1_odd)
  sta subs
  lda mos16(sa1_odd+2)
  sta subs+2
  lda tmp
  and #mos16(1023)
  lsr
  lsr
  lsr
  tay
  lda tmp
  and #mos16(7)
  tax
  lda [subs], y
  and >sa1_bits, x
  and #mos16(255)
  bne .Lmaybe
.Lhidden:
  lda #mos16(0)
  tcd
.Lhidden0:
  lda #mos16(0)
  rtl
.Lmaybe:
  lda mos16(_g_subsecsector)
  sta subs
  lda mos16(_g_subsecsector+2)
  sta subs+2
  ldx one
  ldy mos16(12), x
  lda [subs], y
  and #mos16(255)
  sta >MA
  lda mos16(_g_numsectors)
  sta >MB
  ldx two
  ldy mos16(12), x
  lda [subs], y
  and #mos16(255)
  clc
  adc >P0
  sta tmp
  lsr
  lsr
  lsr
  tay
  lda mos16(_g_rejectmatrix)
  sta reject
  lda mos16(_g_rejectmatrix+2)
  sta reject+2
  lda tmp
  and #mos16(7)
  tax
  lda [reject], y
  and >sa1_bits, x
  and #mos16(255)
  beq 1f
  brl .Lhidden
1:
  ldx two               // the trace, for walk.S
  lda mos16(2), x
  sta <0x08
  lda mos16(6), x
  sta <0x0a
  lda mos16(0), x
  sta <0x0c
  lda mos16(4), x
  sta <0x0e
  ldx one
  lda mos16(0), x
  sta <0x04
  lda mos16(4), x
  sta <0x06
  lda mos16(2), x
  sta <0x00
  lda mos16(6), x
  sta <0x02
  ldx subs
  cpx mos16(blockersmap)
  bne .Lon
  ldx subs+2
  cpx mos16(blockersmap+2)
  bne .Lon
  asl                   // the last blocker for (x + 11 y) >> 5, of 64
  asl
  adc <0x02
  asl
  clc
  adc <0x02
  clc
  adc <0x00
  lsr
  lsr
  lsr
  lsr
  and #mos16(126)
  tax
  ldy mos16(blockers), x
  beq .Lon
  lda #mos16(0)
  tcd
  dey
  tya
  jsl sa1_blocked
  cmp #mos16(0)
  beq .Lon
  brl .Lhidden0
.Lon:
  lda #mos16(0)
  tcd
  inc
  rtl

// The player is in another subsector, A: its group's row of sa1_apart, which is the same as the column. subs: sa1_groups
.Lrow:
  sta mos16(sa1_rowof)
  tay
  lda [subs], y
  and #mos16(255)
  sta tmp
  asl
  asl
  asl
  adc tmp
  asl                   // 18 bytes each
  clc
  adc mos16(sa1_apart)
  sta reject
  lda mos16(sa1_apart+2)
  sta reject+2
  ldy #mos16(16)
1:
  lda [reject], y
  sta mos16(apartrow), y
  dey
  dey
  bpl 1b
  rts

.section .mos.dbr.bss.apartrow,"aw",@nobits
.balign 2
.globl sa1_rowof
sa1_rowof:
  .zero 2
apartrow:
  .zero 20

// void sa1_sort(void): R_SortVisSprites, an insertion sort as Doom's
#define SCALE 20
FN sa1_sort
  lda mos16(num_vissprite)
  beq .Lsorted
  asl
  sta <0x42
  ldx #mos16(0)
  lda #mos_ptr32_lo16(vissprites)
  clc
1:
  sta mos16(sa1_order), x
  adc #mos16(42)
  inx
  inx
  cpx <0x42
  bcc 1b
  ldx #mos16(2)
2:
  cpx <0x42
  bcs .Lsorted
  stx <0x44
  lda mos16(sa1_order), x
  sta <0x46
  tay
  lda mos16(SCALE), y
  sta <0x48
  lda mos16(SCALE+2), y
  sta <0x4a
3:
  ldy mos16(sa1_order-2), x
  lda mos16(SCALE), y
  cmp <0x48
  lda mos16(SCALE+2), y
  sbc <0x4a
  bcs 4f                // not smaller: it stays
  tya
  sta mos16(sa1_order), x
  dex
  dex
  bne 3b
4:
  lda <0x46
  sta mos16(sa1_order), x
  ldx <0x44
  inx
  inx
  bra 2b
.Lsorted:
  rtl

.section .mos.dbr.bss.sa1_order,"aw",@nobits
.balign 2
.globl sa1_order
sa1_order:
  .zero 16

// void sa1_clear(void): the view's clipping, for 54 columns
FN sa1_clear
  lda #mos16(0x9090)    // 144 twice
.set .Lat, 0
.rept 27
  sta mos16(floorclip+.Lat)
  stz mos16(solidcol+.Lat)
.set .Lat, .Lat+2
.endr
  lda #mos16(0xffff)
.set .Lat, 0
.rept 27
  sta mos16(ceilingclip+.Lat)
.set .Lat, .Lat+2
.endr
  rtl

// void sa1_friction(mobjext_t* ext): momx and momy times 0xe800 / 65536, as FixedMul32OrigFriction
.macro FRICTION at      // the low word is unsigned; 0x7400 is, doubled
  lda #mos16(0x7400)
  sta >MA
  lda mos16(\at), x
  sta >MB
  asl                   // carry: it counts as 65536 less
  lda #mos16(0)
  bcc 91f
  lda #mos16(0x7400)
91:
  clc
  nop
  adc >P0+2
  sta <0x46
  lda >P0
  asl
  rol <0x46             // up to 0xe7ff
  lda mos16(\at+2), x
  sta >MB
  nop
  nop
  nop
  lda >P0
  asl
  tay
  lda >P0+2
  rol
  sta <0x48
  tya
  clc
  adc <0x46
  sta mos16(\at), x
  lda <0x48
  adc #mos16(0)
  sta mos16(\at+2), x
.endm
FN sa1_friction
  ldx <__rc2
  FRICTION 8
  FRICTION 12
  rtl

// int16_t sa1_xymove(mobj_t* mobj): P_XYMovement as it nearly always goes: one step, which is free, then friction.
// Returns 0 if that was all, 1 if nothing is done as it is fast, 2 if the step was blocked, 3 if the slowing down is left
FN sa1_xymove
  lda <__rc2
  sec
  sbc #mos16(THINGS)
  tax
  lda mos16(8), x       // momx, momy
  ora mos16(10), x
  ora mos16(12), x
  ora mos16(14), x
  bne 1f
  rtl
1:
  lda mos16(10), x      // from -30 to below 15 there is nothing to limit or to halve
  clc
  adc #mos16(30)
  cmp #mos16(45)
  bcs .Lfast
  lda mos16(14), x
  clc
  adc #mos16(30)
  cmp #mos16(45)
  bcc 1f
.Lfast:
  lda #mos16(1)
  rtl
1:
  phx
  lda #mos16(64)
  sta <__rc4
  clc
  lda mos16(12), x
  adc mos16(THINGS+4), x
  tay
  lda mos16(14), x
  adc mos16(THINGS+6), x
  sta <__rc6
  clc
  lda mos16(8), x
  adc mos16(THINGS), x
  pha
  lda mos16(10), x
  adc mos16(THINGS+2), x
  tax
  pla
  jsl P_TryMove
  plx
  cmp #mos16(0)
  bne 1f
  lda #mos16(2)
  rtl
1:
  lda mos16(THINGS+30), x // MF_MISSILE
  lsr
  bcs .Lflies
  stz <0x46             // above its floor, which is in quarters?
  lda mos16(THINGS+32), x
  cmp #mos16(32768)
  ror
  ror <0x46
  cmp #mos16(32768)
  ror
  ror <0x46
  tay
  lda <0x46
  cmp mos16(THINGS+20), x
  tya
  sbc mos16(THINGS+22), x
  bvc 1f
  eor #mos16(32768)
1:
  bpl 1f
.Lflies:
  lda #mos16(0)
  rtl
1:
  lda mos16(THINGS+30), x // MF_CORPSE
  and #mos16(16)
  bne .Lrest
  clc                   // below STOPSPEED both ways?
  lda mos16(8), x
  adc #mos16(0x0fff)
  tay
  lda mos16(10), x
  adc #mos16(0)
  bne 1f
  cpy #mos16(0x1fff)
  bcs 1f
  lda mos16(12), x
  adc #mos16(0x0fff)
  tay
  lda mos16(14), x
  adc #mos16(0)
  bne 1f
  cpy #mos16(0x1fff)
  bcs 1f
.Lrest:
  lda #mos16(3)
  rtl
1:
  FRICTION 8
  FRICTION 12
  lda #mos16(0)
  rtl

// int16_t sa1_fullblock(int16_t b, int16_t n, const int16_t* tlblockfirst): of n blocks upwards from b the first with
// anything in its lists, and in sa1_left how many are left with it; or -1
FN sa1_fullblock
  stx <0x46
  asl
  sta <0x48             // b * 2
  lda mos16(_g_bmapwidth)
  asl
  sta <0x4a
  ldy <0x48
1:
  tya
  and #mos16(510)       // SA1_BUCKETS is 256
  clc
  adc mos16(_g_blocklinks)
  tax
  lda mos16(0), x
  bne 2f
  lda [<0x42], y
  iny
  iny
  cmp [<0x42], y
  bne 2f
  lda <0x48
  clc
  adc <0x4a
  sta <0x48
  tay
  dec <0x46
  bne 1b
  lda #mos16(65535)
  rtl
2:
  lda <0x46
  sta mos16(sa1_left)
  lda <0x48
  lsr
  rtl

// int16_t sa1_widgets(void): whether any widget of the status bar has something else to show, ST_NeedUpdate
FN sa1_widgets
  ldx #mos16(38)
1:
  ldy mos16(sa1_shows), x
  lda mos16(0), y
  ldy mos16(sa1_showed), x
  cmp mos16(0), y
  bne 2f
  dex
  dex
  bpl 1b
  lda #mos16(0)
  rtl
2:
  lda #mos16(1)
  rtl

// boolean sa1_newstate(mobj_t* mobj, uint16_t state): P_SetMobjState but for nightmare
FN sa1_newstate
  ldx <__rc2
  phx
.Lnewstate:
  pha                   // 1, s: the state, 3, s: the thing
  cmp #mos16(0)
  beq .Lnostate
  asl
  adc 1, s
  asl
  tax
  lda 3, s
  tay
  lda 1, s
  sta mos16(36), y
  lda >states+2, x      // tics, signed, and action
  pha
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta mos16(40), y
  lda >states, x        // sprite and frame
  tax
  xba
  and #mos16(255)
  sta mos16(38), y
  txa
  sep #32
  sta mos16(15), y
  rep #32
  pla
  and #mos16(0xff00)
  beq 1f
  xba
  asl
  asl
  tax
  lda >stateactions, x
  sta <0x52
  lda >stateactions+2, x
  sta <0x54
  sty <__rc2
  lda #mos16(64)
  sta <__rc4
  jsl __mos_native_call_indirect
  lda 3, s
  tay
1:
  lda mos16(40), y
  bne .Lhasstate
  pla
  sta <__rc2
  asl
  adc <__rc2
  asl
  tax
  lda >states+4, x      // nextstate
  bra .Lnewstate
.Lhasstate:
  pla
  pla
  lda #mos16(1)
  rtl
.Lnostate:
  lda 3, s
  tax
  stz mos16(36), x
  stx <__rc2
  lda #mos16(64)
  sta <__rc4
  jsl P_RemoveMobj
  pla
  pla
  lda #mos16(0)
  rtl

// uint8_t sa1_setstate(mobj_t* mobj, uint16_t state): the state's number, tics, sprite and frame; returns its action
FN sa1_setstate
  ldy <__rc2
  sta mos16(36), y
  asl
  adc mos16(36), y
  asl
  tax
  lda >states+2, x      // tics, signed, and action
  pha
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  ora #mos16(0xff00)
1:
  sta mos16(40), y
  lda >states, x        // sprite and frame
  tax
  xba
  and #mos16(255)
  sta mos16(38), y
  txa
  sep #32
  sta mos16(15), y
  rep #32
  pla
  xba
  and #mos16(255)
  rtl

// int16_t sa1_change(int16_t k): the block's things in place from k in tllist up to $0320, whose sector or another moves:
// each is marked in changed. As P_StaysSettled begins: if it is as it spawned, is no corpse, fits in its sector, and all
// that it touches leaves it on its floor and below its ceiling, it is done with. Returns the next that is not, or -1
FN sa1_change
  phd
  pha
  lda #mos16(768)
  tcd
  lda mos16(_g_subsecsector)
  sta <0x00
  lda mos16(_g_subsecsector+2)
  sta <0x02
  lda mos16(touched)
  sta <0x08
  lda mos16(touched+2)
  sta <0x0a
  lda <0x20
  asl
  sta <0x12
  pla
  asl
  sta <0x10
.Lchange:
  ldy <0x10
  cpy <0x12
  bcc 1f
  lda #mos16(65535)
  pld
  rtl
1:
  lda [0xcb], y
  sta <0x14
  iny
  iny
  sty <0x10
  lsr
  lsr
  lsr
  sta <0x18
  tay
  lda <0x14
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and #mos16(255)
  sta <0x16
  and [0xc5], y         // in place?
  beq .Lchange
  tya
  clc
  adc mos16(changed)
  tax
  lda <0x16
  sep #32
  ora mos16(0), x
  sta mos16(0), x
  rep #32
  lda <0x14
  asl
  asl
  asl
  sec
  sbc <0x14
  asl
  sta <0x1a             // its place in tlthings
  clc
  adc #mos16(4)
  tay
  lda [0xc2], y
  and #mos16(255)
  sta <0x1c             // type
  sta >MA
  lda #mos16(46)
  sta >MB
  lda <0x1a
  clc
  adc mos16(skillgroup)
  adc mos16(skillgroup)
  adc #mos16(6)
  tay
  lda >P0
  tax
  lda >mobjinfo+14, x
  and #mos16(16)        // MF_CORPSE
  bne 3f
  lda [0xc2], y         // slot
  ldx <0x1c
  cpx #mos16(15)
  bcs 1f
  asl
  adc mos16(loadrefs)
  tax
  lda mos16(0), x
  beq 2f
3:
  brl .Lforc
1:
  sta <0x1e
  and #mos16(7)
  tax
  lda >sa1_bits, x
  and #mos16(255)
  tay
  lda <0x1e
  lsr
  lsr
  lsr
  clc
  adc mos16(staticmoved)
  tax
  tya
  and mos16(0), x
  bne .Lforc
2:
  lda <0x1a
  clc
  adc #mos16(12)
  tay
  lda [0xc2], y
  tay
  lda [0x00], y         // its sector
  and #mos16(255)
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tax
  lda <0x1c
  asl
  tay
  lda mos16(thingheights), y
  asl
  asl
  sta <0x1e
  lda mos16(0), x
  sta <0x04
  lda mos16(2), x
  sta <0x06
  sec
  sbc <0x04
  sec
  sbc <0x1e
  bmi .Lforc
  ldy <0x14
  lda [0x08], y
  and #mos16(255)
  beq .Ldonewith
  asl
  adc mos16(numloadthings)
  dec
  dec
  tay
  lda [0x08], y
  tay
1:
  lda [0x08], y
  and #mos16(255)
  cmp #mos16(255)
  beq .Ldonewith
  iny
  asl
  asl
  asl
  adc mos16(_g_sectors)
  tax
  lda <0x04
  sec
  sbc mos16(0), x
  bmi .Lforc
  lda mos16(2), x
  sec
  sbc <0x06
  bpl 1b
.Lforc:
  lda <0x10
  lsr
  dec
  pld
  rtl
.Ldonewith:
  lda <0x18
  clc
  adc mos16(settled)
  tax
  lda <0x16
  eor #mos16(255)
  sep #32
  and mos16(0), x
  sta mos16(0), x
  rep #32
  brl .Lchange

// For each type that sleeps (below MT_MISC0) and state from its spawn state: what follows, 0 until known
.section .mos.dbr.bss.sleepnext,"aw",@nobits
.balign 2
sleepnext:
  .zero 256
