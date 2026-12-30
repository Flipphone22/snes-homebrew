/* Optional assembly for the grounded floor check (--asm-hotspots builds only).
 * src/entity.c keeps the C implementation as the reference and as the path
 * for positions outside the range handled here.
 *
 * Native contract: JSL/RTL, M=X=16, D=0, DBR=$7E, entity pointer in RS1/RS2
 * (__rc2..__rc5), result in A. Offsets and types are pinned by
 * _Static_assert in src/entity.c.
 *
 * Range: x_next and y_next must be 0 <= value < 2^23 (under 16384 pixels).
 * Then every pixel sum below is exact in 16 bits and has the sign the C
 * 32-bit expression has. Anything else goes to C unchanged.
 */
.zeropage __rc2
.zeropage __rc3
.zeropage __rc4
.zeropage __rc5
.zeropage __rc6
.zeropage __rc7
.zeropage __rc8
.zeropage __rc9
.zeropage __rc10
.zeropage __rc11
.zeropage __rc12
.zeropage __rc13
.zeropage __rc14
.zeropage __rc15
.zeropage __rc16
.zeropage __rc17
.zeropage __rc18
.zeropage __rc19
.zeropage __rc20
.zeropage __rc21

/* uint8_t collide_stage_floor_grounded(Entity *e)
 * RC6 px, RC8 py, RC10 pxa1 (first block x), RC12 pxa2 (first block y),
 * RC14 result, RS8/RS9 stagePXA, RC20 scratch. */
.section .text.collide_stage_floor_grounded,"axB",@progbits
.globl collide_stage_floor_grounded
collide_stage_floor_grounded:
  /* Remembered result: same entity, slope setting, next position, map
   * generation, hit box and flags as a check that found flat ground and
   * changed nothing. */
  jsr .Lfg_slot
  lda mos24(cs_floor_cache),x
  cmp __rc2
  bne .Lfg_fresh
  ldy #mos16(41)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+4),x
  bne .Lfg_fresh
  ldy #mos16(45)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+8),x
  bne .Lfg_fresh
  ldy #mos16(43)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+6),x
  bne .Lfg_fresh
  ldy #mos16(47)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+10),x
  bne .Lfg_fresh
  lda mos_dbr7e16_word(stage_map_generation)
  cmp mos24(cs_floor_cache+12),x
  bne .Lfg_fresh
  ldy #mos16(68)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+14),x
  bne .Lfg_fresh
  ldy #mos16(70)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+16),x
  bne .Lfg_fresh
  ldy #mos16(18)
  lda [__rc2],y
  cmp mos24(cs_floor_cache+18),x
  bne .Lfg_fresh
  ldy #mos16(65)
  lda [__rc2],y
  and #mos16(255)
  xba
  sta __rc20
  lda __rc4
  and #mos16(255)
  ora __rc20
  cmp mos24(cs_floor_cache+2),x
  bne .Lfg_fresh
  lda #mos16(1)
  rtl
.Lfg_fresh:
  ldy #mos16(43)
  lda [__rc2],y
  and #mos16(0xff80)
  bne .Lfg_c
  ldy #mos16(47)
  lda [__rc2],y
  and #mos16(0xff80)
  beq .Lfg_asm
.Lfg_c:
  jsl collide_stage_floor_grounded_c
  rtl
.Lfg_asm:
  lda mos_dbr7e16_word(stagePXA)
  sta __rc16
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc18
  lda #mos16(0)
  sta __rc14
  ldy #mos16(42)
  lda [__rc2],y
  lsr a
  sta __rc6
  ldy #mos16(46)
  lda [__rc2],y
  lsr a
  sta __rc8
  /* block_y = (py + bottom + 1) >> 4 */
  ldy #mos16(71)
  lda [__rc2],y
  and #mos16(255)
  sec
  adc __rc8
  lsr a
  lsr a
  lsr a
  lsr a
  sta __rc12
  /* block_x1 = (px - left) >> 4, arithmetic: the difference may be negative */
  ldy #mos16(68)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc6
  cmp #mos16(0x8000)
  ror a
  cmp #mos16(0x8000)
  ror a
  cmp #mos16(0x8000)
  ror a
  cmp #mos16(0x8000)
  ror a
  sta __rc10
  ldx __rc12
  jsr .Lfg_type
  pha
  /* block_x2 = (px + right) >> 4 */
  ldy #mos16(70)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc6
  lsr a
  lsr a
  lsr a
  lsr a
  cmp __rc10
  bne .Lfg_second
  pla
  sta __rc10
  sta __rc12
  bra .Lfg_attributes
.Lfg_second:
  ldx __rc12
  jsr .Lfg_type
  sta __rc12
  pla
  sta __rc10
.Lfg_attributes:
  lda __rc10
  cmp #mos16(0x41)
  beq .Lfg_solid
  cmp #mos16(0x43)
  beq .Lfg_solid
  lda __rc12
  cmp #mos16(0x41)
  beq .Lfg_solid
  cmp #mos16(0x43)
  beq .Lfg_solid
  ldy #mos16(18)
  lda [__rc2],y
  and #mos16(2)
  bne .Lfg_slopes
  lda __rc10
  cmp #mos16(0x44)
  beq .Lfg_solid
  lda __rc12
  cmp #mos16(0x44)
  bne .Lfg_slopes
.Lfg_solid:
  /* Up to three pixels into the block: put the feet back on its top edge. */
  ldy #mos16(71)
  lda [__rc2],y
  and #mos16(255)
  sta __rc20
  clc
  adc __rc8
  tax
  and #mos16(15)
  cmp #mos16(4)
  bcs .Lfg_stand
  txa
  and #mos16(0xfff0)
  sec
  sbc __rc20
  /* y_next = (int32)value * 512 */
  asl a
  tax
  lda #mos16(0)
  bcc .Lfg_positive
  lda #mos16(0xff00)
.Lfg_positive:
  sta __rc20
  txa
  xba
  and #mos16(0x00ff)
  ora __rc20
  ldy #mos16(47)
  cmp [__rc2],y
  beq .Lfg_high_kept
  sta [__rc2],y
  lda #mos16(0x0100)
  sta __rc14
.Lfg_high_kept:
  txa
  xba
  and #mos16(0xff00)
  ldy #mos16(45)
  cmp [__rc2],y
  beq .Lfg_stand
  sta [__rc2],y
  lda #mos16(0x0100)
  sta __rc14
.Lfg_stand:
  /* Bit 0: standing on flat ground. Bit 8: y_next was changed. */
  lda __rc14
  ora #mos16(1)
  sta __rc14
.Lfg_slopes:
  ldy #mos16(65)
  lda [__rc2],y
  and #mos16(255)
  beq .Lfg_done
  /* The flat result waits on the stack while the slope check runs. */
  lda __rc14
  pha
  ldy #mos16(47)
  lda [__rc2],y
  and #mos16(0xff80)
  beq .Lfg_slope_asm
  jsl collide_stage_slope_grounded
  and #mos16(255)
  bra .Lfg_combine
.Lfg_slope_asm:
  jsr .Lsl_grounded
.Lfg_combine:
  beq .Lfg_flat
  pla
  lda #mos16(1)
  rtl
.Lfg_flat:
  pla
  bra .Lfg_finish
.Lfg_done:
  lda __rc14
.Lfg_finish:
  cmp #mos16(1)
  beq .Lfg_remember
  and #mos16(1)
  rtl
.Lfg_remember:
  jsr .Lfg_slot
  lda __rc2
  sta mos24(cs_floor_cache),x
  ldy #mos16(65)
  lda [__rc2],y
  and #mos16(255)
  xba
  sta __rc20
  lda __rc4
  and #mos16(255)
  ora __rc20
  sta mos24(cs_floor_cache+2),x
  ldy #mos16(41)
  lda [__rc2],y
  sta mos24(cs_floor_cache+4),x
  ldy #mos16(43)
  lda [__rc2],y
  sta mos24(cs_floor_cache+6),x
  ldy #mos16(45)
  lda [__rc2],y
  sta mos24(cs_floor_cache+8),x
  ldy #mos16(47)
  lda [__rc2],y
  sta mos24(cs_floor_cache+10),x
  lda mos_dbr7e16_word(stage_map_generation)
  sta mos24(cs_floor_cache+12),x
  ldy #mos16(68)
  lda [__rc2],y
  sta mos24(cs_floor_cache+14),x
  ldy #mos16(70)
  lda [__rc2],y
  sta mos24(cs_floor_cache+16),x
  ldy #mos16(18)
  lda [__rc2],y
  sta mos24(cs_floor_cache+18),x
  lda #mos16(1)
  rtl

/* X = offset of this entity's slot in cs_floor_cache: nine slots of twenty
 * bytes. Pool entities (bank $7F, 172 bytes apart) use slots 0..7 by address
 * bits 2..4, so eight neighbours never share one; everything else (the
 * player) has slot 8 to itself and cannot displace them.
 * Slot: +0 address, +2 bank and slope setting, +4 x_next, +8 y_next,
 * +12 map generation, +14 hit box, +18 flags. Uses RC20. */
.Lfg_slot:
  lda __rc4
  and #mos16(255)
  cmp #mos16(0x7f)
  beq .Lfg_slot_pool
  ldx #mos16(160)
  rts
.Lfg_slot_pool:
  lda __rc2
  and #mos16(0x001c)
  sta __rc20
  asl a
  asl a
  clc
  adc __rc20
  tax
  rts

/* A = block x, X = block y. Returns the PXA attribute in A, 0 outside the
 * stage: stage_get_block_type. Uses Y and RC20; RS8/RS9 must hold stagePXA. */
.Lfg_type:
  cmp mos_dbr7e16_word(stageWidth)
  bcs .Lfg_outside
  sta __rc20
  cpx mos_dbr7e16_word(stageHeight)
  bcs .Lfg_outside
  txa
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  clc
  adc __rc20
  tax
  lda mos_dbr7e16(stageBlocks),x
  and #mos16(255)
  tay
  lda [__rc16],y
  and #mos16(255)
  rts
.Lfg_outside:
  lda #mos16(0)
  rts

/* collide_stage_slope_grounded for an entity inside the range above.
 * Returns its result in A with Z set to match. RC6 pixel_x1, RC8 pixel_x2,
 * RC10 pxa1, RC12 pxa2, RC14 result.
 * Stack here: 1,s pixel_y; 3,s pixel_x3; 5,s queried row, later pxa3. */
.Lsl_grounded:
  lda #mos16(0)
  sta __rc14
  pha
  ldy #mos16(42)
  lda [__rc2],y
  lsr a
  pha
  ldy #mos16(68)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc 1,s
  inc a
  sta __rc6
  ldy #mos16(70)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc 1,s
  dec a
  sta __rc8
  /* If we are on flat ground and run up to a slope:
   * pixel_y = py + bottom - 1 */
  ldy #mos16(46)
  lda [__rc2],y
  lsr a
  sta __rc20
  ldy #mos16(71)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc20
  dec a
  pha
  lsr a
  lsr a
  lsr a
  lsr a
  sta 5,s
  jsr .Lsl_attributes
  jsr .Lsl_tests
  lda __rc14
  beq .Lsl_lower
  jmp .Lsl_return
.Lsl_lower:
  /* If we're already on a slope: the same tests two pixels lower. Query the
   * map again only when that crosses into the next row. */
  lda 1,s
  clc
  adc #mos16(2)
  sta 1,s
  lsr a
  lsr a
  lsr a
  lsr a
  cmp 5,s
  beq .Lsl_centre
  sta 5,s
  jsr .Lsl_attributes
.Lsl_centre:
  /* pxa3: the cell under the centre, two pixels lower still. */
  lda 1,s
  clc
  adc #mos16(2)
  eor 1,s
  and #mos16(0xfff0)
  bne .Lsl_centre_query
  lda 3,s
  eor __rc6
  and #mos16(0xfff0)
  bne .Lsl_centre_right
  lda __rc10
  bra .Lsl_centre_known
.Lsl_centre_right:
  lda 3,s
  eor __rc8
  and #mos16(0xfff0)
  bne .Lsl_centre_query
  lda __rc12
  bra .Lsl_centre_known
.Lsl_centre_query:
  lda 1,s
  clc
  adc #mos16(2)
  lsr a
  lsr a
  lsr a
  lsr a
  tax
  lda 3,s
  lsr a
  lsr a
  lsr a
  lsr a
  jsr .Lfg_type
.Lsl_centre_known:
  sta 5,s
  jsr .Lsl_tests
  lda __rc14
  bne .Lsl_return
  /* Extra check in the center */
  lda 5,s
  and #mos16(0x10)
  beq .Lsl_return
  lda 5,s
  and #mos16(15)
  cmp #mos16(4)
  bcc .Lsl_return
  lda 5,s
  and #mos16(3)
  asl a
  asl a
  asl a
  asl a
  sta __rc20
  lda 3,s
  and #mos16(15)
  ora __rc20
  tax
  lda mos24(heightmap),x
  and #mos16(255)
  sta __rc20
  lda 1,s
  clc
  adc #mos16(2)
  and #mos16(15)
  cmp __rc20
  bcc .Lsl_return
  /* e->y_next = e->y; e->y_speed = 0 */
  ldy #mos16(37)
  lda [__rc2],y
  ldy #mos16(45)
  sta [__rc2],y
  ldy #mos16(39)
  lda [__rc2],y
  ldy #mos16(47)
  sta [__rc2],y
  lda #mos16(0)
  ldy #mos16(59)
  sta [__rc2],y
  lda #mos16(1)
  sta __rc14
.Lsl_return:
  pla
  pla
  pla
  lda __rc14
  rts

/* pxa1 and pxa2 for the row at 7,s (5,s in the caller). */
.Lsl_attributes:
  lda 7,s
  tax
  lda __rc6
  lsr a
  lsr a
  lsr a
  lsr a
  jsr .Lfg_type
  sta __rc10
  sta __rc12
  lda __rc6
  eor __rc8
  and #mos16(0xfff0)
  beq .Lsl_attributes_done
  lda 7,s
  tax
  lda __rc8
  lsr a
  lsr a
  lsr a
  lsr a
  jsr .Lfg_type
  sta __rc12
.Lsl_attributes_done:
  rts

/* The two slope acceptance tests at pixel_y (3,s here; 1,s in the caller). */
.Lsl_tests:
  lda __rc10
  and #mos16(0x1e)
  cmp #mos16(0x14)
  bne .Lsl_test_right
  lda __rc10
  and #mos16(3)
  asl a
  asl a
  asl a
  asl a
  sta __rc20
  lda __rc6
  and #mos16(15)
  ora __rc20
  tax
  lda mos24(heightmap),x
  and #mos16(255)
  sta __rc20
  lda 3,s
  and #mos16(15)
  cmp __rc20
  bcc .Lsl_test_right
  jsr .Lsl_accept
.Lsl_test_right:
  lda __rc12
  and #mos16(0x1e)
  cmp #mos16(0x16)
  bne .Lsl_tests_done
  lda __rc12
  and #mos16(3)
  asl a
  asl a
  asl a
  asl a
  sta __rc20
  lda __rc8
  and #mos16(15)
  ora __rc20
  tax
  lda mos24(heightmap),x
  and #mos16(255)
  sta __rc20
  lda 3,s
  and #mos16(15)
  cmp __rc20
  bcc .Lsl_tests_done
  jsr .Lsl_accept
.Lsl_tests_done:
  rts

/* y_next = (uint16)((pixel_y & 0xFFF0) + 1 + height - bottom) * 512,
 * y_speed = 0, result = 1. Height in RC20; pixel_y at 5,s here. */
.Lsl_accept:
  lda 5,s
  and #mos16(0xfff0)
  sec
  adc __rc20
  sta __rc20
  ldy #mos16(71)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc20
  asl a
  tax
  lda #mos16(0)
  rol a
  xba
  sta __rc20
  txa
  xba
  and #mos16(0x00ff)
  ora __rc20
  ldy #mos16(47)
  sta [__rc2],y
  txa
  xba
  and #mos16(0xff00)
  ldy #mos16(45)
  sta [__rc2],y
  lda #mos16(0)
  ldy #mos16(59)
  sta [__rc2],y
  lda #mos16(1)
  sta __rc14
  rts

/* uint8_t cs_floor_clear_asm(Entity *e), cs_ceiling_clear_asm(Entity *e),
 * cs_leftwall_clear_asm(Entity *e), cs_rightwall_clear_asm(Entity *e):
 * leaves (they call no C, so the compiler's static-stack frames stay valid);
 * the C collide_stage_floor, _ceiling, _leftwall and _rightwall call them
 * first and run their own body when they return 0. For a pool entity (bank
 * $7F; never the player, whose checks play sounds) inside the range above,
 * read the cells the C reads first. 1: none is solid (0x41, 0x43, 0x44) nor,
 * for floor and ceiling, a slope (0x10), nor (floor check of an entity with
 * slopes) the centre cell two pixels lower: the C would return FALSE and
 * change nothing. Otherwise 0; nothing was written. (lp11b called the C from
 * here instead: the compiler could not see that call, and the C's static
 * frame overlapped its callers' locals; s056 lost its actors from update
 * 328.) Pixel sums are 16-bit like the C's uint16_t pixel variables, and the
 * block index is their logical shift.
 * RC6 px, RC8 py, RC10 pixel y or block x, RC12 first block of the row,
 * RC14 second block, RC16..RC18 stagePXA, RC20 first block. */
.set POOL, 0x7f0000

/* To \bad unless the entity is a pool entity with x_next and y_next in range;
 * X the entity, RC6 px, RC8 py, RC16 stagePXA. */
.macro CLEAR_BEGIN bad
  lda __rc4
  and #mos16(255)
  cmp #mos16(0x7f)
  bne 7f
  ldx __rc2
  lda POOL+43,x
  ora POOL+47,x
  and #mos16(0xff80)
  beq 8f
7:
  brl \bad
8:
  lda POOL+42,x
  lsr a
  sta __rc6
  lda POOL+46,x
  lsr a
  sta __rc8
  lda mos_dbr7e16_word(stagePXA)
  sta __rc16
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc18
.endm
/* A = 16 bits of pixels: to blocks. */
.macro TO_BLOCK
  lsr a
  lsr a
  lsr a
  lsr a
.endm
/* A = pixel y: RC12 the first block of its row. Rows outside the stage count as
 * empty, to \outside. */
.macro CLEAR_ROW outside
  TO_BLOCK
  cmp mos_dbr7e16_word(stageHeight)
  bcc 8f
  brl \outside
8:
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  sta __rc12
.endm
/* A = block x in row RC12, to \bad when it is in the way: its attribute has one
 * of the bits \bits and is one of the types above. Almost all have none. */
.macro CLEAR_CELL bits,bad
  cmp mos_dbr7e16_word(stageWidth)
  bcs 8f
  adc __rc12
  tax
  lda mos_dbr7e16(stageBlocks),x
  and #mos16(255)
  tay
  lda [__rc16],y
  bit #mos16(\bits)
  beq 8f
  jsr .Lcs_solid
  bcc 8f
  brl \bad
8:
.endm
/* Carry set when attribute A is one of those types. RC10 is 0x10 where slopes
 * count, else 0. */
.Lcs_solid:
  tax
  and __rc10
  bne 1f
  txa
  and #mos16(255)
  cmp #mos16(0x41)
  beq 1f
  cmp #mos16(0x43)
  beq 1f
  cmp #mos16(0x44)
  beq 1f
  clc
  rts
1:
  sec
  rts

.globl cs_floor_clear_asm
cs_floor_clear_asm:
  CLEAR_BEGIN .Lcf_far
  lda POOL+68,x                  /* pixel_x1 = px - left + 1 */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc6
  inc a
  TO_BLOCK
  sta __rc20
  lda POOL+70,x                  /* pixel_x2 = px + right - 1 */
  and #mos16(255)
  clc
  adc __rc6
  dec a
  TO_BLOCK
  sta __rc14
  lda POOL+71,x                  /* pixel_y = py + bottom */
  and #mos16(255)
  clc
  adc __rc8
  sta __rc8
  lda #mos16(0x10)
  sta __rc10
  lda __rc8
  CLEAR_ROW .Lcf_centre
  lda __rc20
  CLEAR_CELL 0x50,.Lcf_c
  lda __rc14
  cmp __rc20
  beq .Lcf_centre
  CLEAR_CELL 0x50,.Lcf_c
.Lcf_centre:
  /* With slopes the C also reads pxa3, the cell under the centre two pixels
   * lower, and acts on it only through its slope bit: it must be clear too. */
  ldx __rc2
  lda POOL+65,x                  /* enableSlopes */
  and #mos16(255)
  beq .Lcf_ok
  lda __rc8
  inc a
  inc a
  CLEAR_ROW .Lcf_ok
  lda __rc6
  TO_BLOCK
  CLEAR_CELL 0x50,.Lcf_c
.Lcf_ok:
  lda #mos16(1)
  rtl
.Lcf_far:
.Lcf_c:
  lda #mos16(0)
  rtl

.globl cs_ceiling_clear_asm
cs_ceiling_clear_asm:
  CLEAR_BEGIN .Lcc_c
  lda POOL+68,x                  /* pixel_x1 = px - left + 2 */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc6
  inc a
  inc a
  TO_BLOCK
  sta __rc20
  lda POOL+70,x                  /* pixel_x2 = px + right - 2 */
  and #mos16(255)
  clc
  adc __rc6
  dec a
  dec a
  TO_BLOCK
  sta __rc14
  lda #mos16(0x10)
  sta __rc10
  lda POOL+69,x                  /* pixel_y = py - top + 1 */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  inc a
  CLEAR_ROW .Lcc_ok
  lda __rc20
  CLEAR_CELL 0x50,.Lcc_c
  lda __rc14
  cmp __rc20
  beq .Lcc_ok
  CLEAR_CELL 0x50,.Lcc_c
.Lcc_ok:
  lda #mos16(1)
  rtl
.Lcc_c:
  lda #mos16(0)
  rtl

.globl cs_leftwall_clear_asm
cs_leftwall_clear_asm:
  CLEAR_BEGIN .Lcl_c
  lda POOL+70,x                  /* right */
  tay
  lda POOL+61,x                  /* dir */
  and #mos16(255)
  bne 1f
  lda POOL+68,x                  /* left */
  tay
1:
  tya
  and #mos16(255)
  eor #mos16(0xffff)             /* pixel_x = px - side */
  sec
  adc __rc6
  TO_BLOCK
  sta __rc20
  lda POOL+71,x                  /* block_y2 from py + bottom - 3 */
  and #mos16(255)
  clc
  adc __rc8
  sec
  sbc #mos16(3)
  sta __rc14
  stz __rc10
  lda POOL+69,x                  /* block_y1 from py - top + 3 */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  clc
  adc #mos16(3)
  sta __rc8
  CLEAR_ROW .Lcl_second
  lda __rc20
  CLEAR_CELL 0x40,.Lcl_c
.Lcl_second:
  lda __rc14
  eor __rc8
  and #mos16(0xfff0)
  beq .Lcl_ok                   /* the same block */
  lda __rc14
  CLEAR_ROW .Lcl_ok
  lda __rc20
  CLEAR_CELL 0x40,.Lcl_c
.Lcl_ok:
  lda #mos16(1)
  rtl
.Lcl_c:
  lda #mos16(0)
  rtl

.globl cs_rightwall_clear_asm
cs_rightwall_clear_asm:
  CLEAR_BEGIN .Lcr_c
  lda POOL+70,x                  /* right */
  tay
  lda POOL+61,x                  /* dir */
  and #mos16(255)
  beq 1f
  lda POOL+68,x                  /* left */
  tay
1:
  tya
  and #mos16(255)
  clc                            /* pixel_x = px + side */
  adc __rc6
  TO_BLOCK
  sta __rc20
  lda POOL+71,x                  /* block_y2 from py + bottom - 3 */
  and #mos16(255)
  clc
  adc __rc8
  sec
  sbc #mos16(3)
  sta __rc14
  stz __rc10
  lda POOL+69,x                  /* block_y1 from py - top + 3 */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  clc
  adc #mos16(3)
  sta __rc8
  CLEAR_ROW .Lcr_second
  lda __rc20
  CLEAR_CELL 0x40,.Lcr_c
.Lcr_second:
  lda __rc14
  eor __rc8
  and #mos16(0xfff0)
  beq .Lcr_ok                   /* the same block */
  lda __rc14
  CLEAR_ROW .Lcr_ok
  lda __rc20
  CLEAR_CELL 0x40,.Lcr_c
.Lcr_ok:
  lda #mos16(1)
  rtl
.Lcr_c:
  lda #mos16(0)
  rtl

/* uint8_t cs_bullet_next_hit_asm(Entity *e): the bullet test of
 * cs_entity_interact (src/entity.c), a leaf. From i = cs_bullet_scan.from to
 * count - 1: bullet k = active_bullets_idx[i] at playerBullet + 70 k, live
 * when ttl (offset 49) is nonzero, hit when
 *   bx + b.right >= ex - e.left && bx - b.left <= ex + e.right &&
 *   by + b.bottom >= ey - e.top && by - b.top <= ey + e.bottom
 * with bx/by = active_bullet_x/y[i] and ex/ey = cs_bullet_scan.ent_x/ent_y,
 * every sum 16-bit and every comparison signed, as the C's int arithmetic.
 * Returns i or 255. The entity's hit box is read on each call (a hit can
 * change it). RC6..RC12 entity bounds, RC14 i, RC16 bx, RC18 by, RC20 scratch. */
.section .text.cs_bullet_next_hit_asm,"axB",@progbits
.globl cs_bullet_next_hit_asm
cs_bullet_next_hit_asm:
  ldy #mos16(68)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc mos_dbr7e16_word(cs_bullet_scan+2)
  sta __rc6
  ldy #mos16(70)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc mos_dbr7e16_word(cs_bullet_scan+2)
  sta __rc8
  ldy #mos16(69)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc mos_dbr7e16_word(cs_bullet_scan+4)
  sta __rc10
  ldy #mos16(71)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc mos_dbr7e16_word(cs_bullet_scan+4)
  sta __rc12
  lda mos_dbr7e16_word(cs_bullet_scan)
  and #mos16(255)
  sta __rc14
.Lbh_loop:
  lda mos_dbr7e16_word(cs_bullet_scan)
  xba
  and #mos16(255)
  cmp __rc14
  beq .Lbh_none
  bcs .Lbh_body
.Lbh_none:
  lda #mos16(255)
  rtl
.Lbh_body:
  /* Y = 70 k */
  ldx __rc14
  lda mos_dbr7e16(active_bullets_idx),x
  and #mos16(255)
  sta __rc20
  asl a
  clc
  adc __rc20
  asl a
  sta __rc16
  lda __rc20
  xba
  lsr a
  lsr a
  clc
  adc __rc16
  tay
  lda mos_dbr7e16(playerBullet+49),y
  and #mos16(255)
  beq .Lbh_next
  txa
  asl a
  tax
  lda mos_dbr7e16_word(active_bullet_x),x
  sta __rc16
  lda mos_dbr7e16_word(active_bullet_y),x
  sta __rc18
  /* bx + b.right >= ex - e.left */
  lda mos_dbr7e16(playerBullet+12),y
  and #mos16(255)
  clc
  adc __rc16
  sec
  sbc __rc6
  bvc .Lbh_t1
  eor #mos16(0x8000)
.Lbh_t1:
  bmi .Lbh_next
  /* ex + e.right >= bx - b.left */
  lda mos_dbr7e16(playerBullet+10),y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc20
  lda __rc8
  sec
  sbc __rc20
  bvc .Lbh_t2
  eor #mos16(0x8000)
.Lbh_t2:
  bmi .Lbh_next
  /* by + b.bottom >= ey - e.top */
  lda mos_dbr7e16(playerBullet+13),y
  and #mos16(255)
  clc
  adc __rc18
  sec
  sbc __rc10
  bvc .Lbh_t3
  eor #mos16(0x8000)
.Lbh_t3:
  bmi .Lbh_next
  /* ey + e.bottom >= by - b.top */
  lda mos_dbr7e16(playerBullet+11),y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc18
  sta __rc20
  lda __rc12
  sec
  sbc __rc20
  bvc .Lbh_t4
  eor #mos16(0x8000)
.Lbh_t4:
  bmi .Lbh_next
  lda __rc14
  rtl
.Lbh_next:
  inc __rc14
  jmp .Lbh_loop

/* uint8_t cs_camera_update_asm(void)
 * camera_update (src/camera.c) for the usual update. The C calls it only when
 * camera.target is the player. When there is no shake, the view stays in the
 * same 8-pixel map tile on both axes (morphingColumn and morphingRow 0) and it
 * stays within 0x1FFF of the mark, it does everything the C does and returns
 * 1. Otherwise it returns 2 with the pan offsets set and the next position,
 * inside the stage, in cs_camera_next: the C goes on from there. In the
 * shelter case it changes nothing and returns 0. Every value is the C's int32
 * arithmetic in two 16-bit halves; "a < b" is the signed 32-bit test (low
 * CMP, high SBC, N xor V).
 * RC2/RC4 x_offset, RC6/RC8 y_offset, RC10/RC12 x_next, RC14/RC16 y_next,
 * RC18/RC20 scratch. */
.section .text.cs_camera_update_asm,"axB",@progbits
.globl cs_camera_update_asm
cs_camera_update_asm:
  lda mos24(stageID)
  cmp #mos16(18)                 /* rooms with bounds of their own */
  beq .Lcu_none
  cmp #mos16(31)
  bne .Lcu_edges
.Lcu_none:
  lda #mos16(0)
  rtl
.Lcu_edges:
  /* camera_apply_bounds: 8 pixels stay hidden at the stage's edges, 2 while
   * the camera shakes. */
  ldx #mos16(0x1000)
  lda mos24(cameraShake)
  beq 1f
  ldx #mos16(0x0400)
1:
  txa
  sta mos24(cs_camera_edge)
  clc
  adc #mos16(0xE000)
  sta mos24(cs_camera_edge+2)
  /* camera_update_player_offset: x */
  lda mos24(camera+16)
  sta __rc2
  lda mos24(camera+18)
  sta __rc4
  lda mos24(player+61)
  and #mos16(255)
  bne .Lcu_right
  lda __rc2
  sec
  sbc #mos16(0x200)
  sta __rc2
  lda __rc4
  sbc #mos16(0)
  sta __rc4
  /* x_offset < -0x6000 */
  lda __rc2
  cmp #mos16(0xA000)
  lda __rc4
  sbc #mos16(0xFFFF)
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_yo
  lda #mos16(0xA000)
  sta __rc2
  lda #mos16(0xFFFF)
  sta __rc4
  bra .Lcu_yo
.Lcu_right:
  lda __rc2
  clc
  adc #mos16(0x200)
  sta __rc2
  lda __rc4
  adc #mos16(0)
  sta __rc4
  /* 0x6000 < x_offset */
  lda #mos16(0x6000)
  cmp __rc2
  lda #mos16(0)
  sbc __rc4
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_yo
  lda #mos16(0x6000)
  sta __rc2
  stz __rc4
.Lcu_yo:
  /* camera_update_player_offset: y */
  lda mos24(camera+20)
  sta __rc6
  lda mos24(camera+22)
  sta __rc8
  lda mos24(controlsLocked)
  and #mos16(255)
  bne .Lcu_ydecay
  lda mos24(joystate)
  and #mos16(0x0800)
  beq .Lcu_ydown
  lda __rc6
  sec
  sbc #mos16(0x200)
  sta __rc6
  lda __rc8
  sbc #mos16(0)
  sta __rc8
  lda __rc6
  cmp #mos16(0xA000)
  lda __rc8
  sbc #mos16(0xFFFF)
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_next
  lda #mos16(0xA000)
  sta __rc6
  lda #mos16(0xFFFF)
  sta __rc8
  bra .Lcu_next
.Lcu_ydown:
  lda mos24(joystate)
  and #mos16(0x0400)
  beq .Lcu_ydecay
  lda __rc6
  clc
  adc #mos16(0x200)
  sta __rc6
  lda __rc8
  adc #mos16(0)
  sta __rc8
  lda #mos16(0x6000)
  cmp __rc6
  lda #mos16(0)
  sbc __rc8
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_next
  lda #mos16(0x6000)
  sta __rc6
  stz __rc8
  bra .Lcu_next
.Lcu_ydecay:
  /* y_offset > 0: -= 0x200; y_offset < 0: += 0x200 */
  lda __rc8
  bmi .Lcu_yneg
  ora __rc6
  beq .Lcu_next
  lda __rc6
  sec
  sbc #mos16(0x200)
  sta __rc6
  lda __rc8
  sbc #mos16(0)
  sta __rc8
  bra .Lcu_next
.Lcu_yneg:
  lda __rc6
  clc
  adc #mos16(0x200)
  sta __rc6
  lda __rc8
  adc #mos16(0)
  sta __rc8
.Lcu_next:
  /* x_next = x + (((floor(player.x) + x_offset) - x) >> 4), the step
   * clamped to +-0xFFF (camera_clamp_speed). */
  lda mos24(player+33)
  and #mos16(0xFE00)
  clc
  adc __rc2
  sta __rc18
  lda mos24(player+35)
  adc __rc4
  sta __rc20
  lda __rc18
  sec
  sbc mos24(camera)
  sta __rc18
  lda __rc20
  sbc mos24(camera+2)
  jsr .Lcu_step
  lda mos24(camera)
  clc
  adc __rc18
  sta __rc10
  lda mos24(camera+2)
  adc __rc20
  sta __rc12
  /* y_next likewise */
  lda mos24(player+37)
  and #mos16(0xFE00)
  clc
  adc __rc6
  sta __rc18
  lda mos24(player+39)
  adc __rc8
  sta __rc20
  lda __rc18
  sec
  sbc mos24(camera+4)
  sta __rc18
  lda __rc20
  sbc mos24(camera+6)
  jsr .Lcu_step
  lda mos24(camera+4)
  clc
  adc __rc18
  sta __rc14
  lda mos24(camera+6)
  adc __rc20
  sta __rc16
  /* camera_apply_bounds, here with 8: x_next < 0x11000 -> 0x11000, else
   * x_next > stageWidth*8192 - 0x11000 -> that. */
  lda __rc10
  cmp mos24(cs_camera_edge)
  lda __rc12
  sbc #mos16(1)
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_xhigh
  lda mos24(cs_camera_edge)
  sta __rc10
  lda #mos16(1)
  sta __rc12
  bra .Lcu_ybound
.Lcu_xhigh:
  lda mos24(stageWidth)
  lsr a
  lsr a
  lsr a
  sta __rc20
  lda mos24(stageWidth)
  and #mos16(7)
  xba
  asl a
  asl a
  asl a
  asl a
  asl a
  sec
  sbc mos24(cs_camera_edge)
  sta __rc18
  lda __rc20
  sbc #mos16(1)
  sta __rc20
  /* limit < x_next */
  lda __rc18
  cmp __rc10
  lda __rc20
  sbc __rc12
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_ybound
  lda __rc18
  sta __rc10
  lda __rc20
  sta __rc12
.Lcu_ybound:
  /* y_next < 0xF000 -> 0xF000, else y_next > stageHeight*8192 - 0xF000. */
  lda __rc14
  cmp mos24(cs_camera_edge+2)
  lda __rc16
  sbc #mos16(0)
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_yhigh
  lda mos24(cs_camera_edge+2)
  sta __rc14
  stz __rc16
  bra .Lcu_morph
.Lcu_yhigh:
  lda mos24(stageHeight)
  lsr a
  lsr a
  lsr a
  sta __rc20
  lda mos24(stageHeight)
  and #mos16(7)
  xba
  asl a
  asl a
  asl a
  asl a
  asl a
  sec
  sbc mos24(cs_camera_edge+2)
  sta __rc18
  lda __rc20
  sbc #mos16(0)
  sta __rc20
  lda __rc18
  cmp __rc14
  lda __rc20
  sbc __rc16
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_morph
  lda __rc18
  sta __rc14
  lda __rc20
  sta __rc16
.Lcu_morph:
  lda mos24(cameraShake)
  bne .Lcu_move
  /* morphingColumn = (int8)((x_next >> 12) - (x >> 12)) must be 0: bits
   * 12..19 equal. The same for rows. */
  lda __rc10
  eor mos24(camera)
  and #mos16(0xF000)
  bne .Lcu_move
  lda __rc12
  eor mos24(camera+2)
  and #mos16(0x000F)
  bne .Lcu_move
  lda __rc14
  eor mos24(camera+4)
  and #mos16(0xF000)
  bne .Lcu_move
  lda __rc16
  eor mos24(camera+6)
  and #mos16(0x000F)
  bne .Lcu_move
  /* abs(x_mark - x_next) <= 0x1FFF and abs(y_mark - y_next) <= 0x1FFF:
   * the difference + 0x1FFF is 0..0x3FFE. */
  lda mos24(camera+8)
  sec
  sbc __rc10
  sta __rc18
  lda mos24(camera+10)
  sbc __rc12
  sta __rc20
  lda __rc18
  clc
  adc #mos16(0x1FFF)
  sta __rc18
  lda __rc20
  adc #mos16(0)
  bne .Lcu_move
  lda __rc18
  cmp #mos16(0x3FFF)
  bcs .Lcu_move
  lda mos24(camera+12)
  sec
  sbc __rc14
  sta __rc18
  lda mos24(camera+14)
  sbc __rc16
  sta __rc20
  lda __rc18
  clc
  adc #mos16(0x1FFF)
  sta __rc18
  lda __rc20
  adc #mos16(0)
  bne .Lcu_move
  lda __rc18
  cmp #mos16(0x3FFF)
  bcc .Lcu_commit
.Lcu_move:
  jsr .Lcu_offsets
  lda __rc10
  sta mos24(cs_camera_next)
  lda __rc12
  sta mos24(cs_camera_next+2)
  lda __rc14
  sta mos24(cs_camera_next+4)
  lda __rc16
  sta mos24(cs_camera_next+6)
  lda #mos16(2)
  rtl
.Lcu_offsets:
  lda __rc2
  sta mos24(camera+16)
  lda __rc4
  sta mos24(camera+18)
  lda __rc6
  sta mos24(camera+20)
  lda __rc8
  sta mos24(camera+22)
  rts
.Lcu_commit:
  /* camera_update_culling, from the camera position before this update. */
  lda mos24(camera)
  sec
  sbc #mos16(0xC000)
  sta mos24(camera_xmin)
  lda mos24(camera+2)
  sbc #mos16(1)
  sta mos24(camera_xmin+2)
  lda mos24(camera+4)
  sec
  sbc #mos16(0xA000)
  sta mos24(camera_ymin)
  lda mos24(camera+6)
  sbc #mos16(1)
  sta mos24(camera_ymin+2)
  lda #mos16(0x4000)
  sta mos24(camera_xsize)
  lda #mos16(3)
  sta mos24(camera_xsize+2)
  sta mos24(camera_ysize+2)
  lda #mos16(0)
  sta mos24(camera_ysize)
  /* Offsets, position, morphing 0, shifted values. */
  jsr .Lcu_offsets
  lda __rc10
  sta mos24(camera)
  lda __rc12
  sta mos24(camera+2)
  lda __rc14
  sta mos24(camera+4)
  lda __rc16
  sta mos24(camera+6)
  sep #32
  lda #0
  sta mos24(morphingColumn)
  sta mos24(morphingRow)
  rep #32
  /* x_shifted = (int16)(x_next >> 9) - 128: bits 9..24. */
  lda __rc13
  lsr a
  lda __rc11
  ror a
  sec
  sbc #mos16(128)
  sta mos24(camera+24)
  lda __rc17
  lsr a
  lda __rc15
  ror a
  sec
  sbc #mos16(112)
  sta mos24(camera+26)
  lda #mos16(1)
  rtl
/* Step (A:RC18) >>= 4 arithmetic, then clamped to -0xFFF..0xFFF; the
 * result in RC18/RC20. */
.Lcu_step:
  cmp #mos16(0x8000)
  ror a
  ror __rc18
  cmp #mos16(0x8000)
  ror a
  ror __rc18
  cmp #mos16(0x8000)
  ror a
  ror __rc18
  cmp #mos16(0x8000)
  ror a
  ror __rc18
  sta __rc20
  /* step < -0xFFF */
  lda __rc18
  cmp #mos16(0xF001)
  lda __rc20
  sbc #mos16(0xFFFF)
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_step_high
  lda #mos16(0xF001)
  sta __rc18
  lda #mos16(0xFFFF)
  sta __rc20
  rts
.Lcu_step_high:
  /* 0xFFF < step */
  lda #mos16(0x0FFF)
  cmp __rc18
  lda #mos16(0)
  sbc __rc20
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lcu_step_done
  lda #mos16(0x0FFF)
  sta __rc18
  stz __rc20
.Lcu_step_done:
  rts

/* void cs_stage_column_asm(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size)
 * void cs_stage_row_asm(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size)
 * The 32 tiles of stage_draw_tile_column and the 64 of stage_draw_tile_row
 * (src/stage.c), with the same map entries and the same dirty-row queue.
 *
 * On entry x A, y X, size Y.
 *
 * RS1/RS2 pxa, RC6 tileset size, RC14 entry of the block's first tile,
 * RC20 tiles left. On the stack: 1 the entry bit that is fixed for the strip,
 * 3 the block RC14 was made for (runs of one block are common). */

/* A = block number: leave its map entry in RC14. */
.macro STRIP_ENTRY
  cmp 3,s
  beq .Lentry_done\@
  sta 3,s
  tay
  cmp __rc6
  bcc .Lentry_tile\@
  lda #mos16(0)
.Lentry_tile\@:
  asl
  asl
  ora 1,s
  sta __rc14
  lda [__rc2],y
  and #mos16(0xff)
  cmp #mos16(0x43)
  bne .Lentry_plain\@
  lda #mos16(0x2c00)    /* breakable: its own palette, in front */
  bra .Lentry_or\@
.Lentry_plain\@:
  and #mos16(0x40)
  beq .Lentry_done\@
  lda #mos16(0x2000)    /* foreground: in front */
.Lentry_or\@:
  ora __rc14
  sta __rc14
.Lentry_done\@:
.endm

/* Queue map row Y for upload unless it already is. Keeps X and Y. */
.macro STRIP_MARK
  sep #0x20
  lda mos_dbr7e16(snes_stage_dirty),y
  bne .Lmark_done\@
  inc
  sta mos_dbr7e16(snes_stage_dirty),y
  phx
  lda #0
  xba
  lda mos_dbr7e16(snes_stage_tail)
  tax
  tya
  sta mos_dbr7e16(snes_stage_rows),x
  txa
  inc
  and #63
  sta mos_dbr7e16(snes_stage_tail)
  inc mos_dbr7e16(snes_stage_pending)
  plx
.Lmark_done\@:
  rep #0x20
.endm

/* RC8 block x, RC10 y, RC12 byte offset of the map column, RC16 stage height
 * (0 when the column is outside). The caller queues the column. */
.section .text.cs_stage_column_asm,"axB",@progbits
.globl cs_stage_column_asm
cs_stage_column_asm:
  stx __rc10
  sty __rc6
  tax
  ldy #mos16(0xffff)
  phy
  and #mos16(1)
  pha
  txa
  and #mos16(32)
  beq .Lcol_half
  lda #mos16(0x800)
.Lcol_half:
  sta __rc12
  txa
  and #mos16(31)
  asl
  ora __rc12
  sta __rc12
  stz __rc16
  txa
  lsr
  sta __rc8
  cmp mos_dbr7e16_word(stageWidth)
  bcs .Lcol_outside
  lda mos_dbr7e16_word(stageHeight)
  sta __rc16
.Lcol_outside:
  lda #mos16(32)
  sta __rc20
.Lcol_block:
  lda __rc10
  lsr
  cmp __rc16
  bcs .Lcol_empty
  asl
  tax
  lda mos_dbr7e16_word(stageTable),x
  adc __rc8             /* carry clear: the row is below 32768 */
  tax
  lda mos_dbr7e16_word(stageBlocks),x
  and #mos16(0xff)
  bra .Lcol_entry
.Lcol_empty:
  lda #mos16(0)
.Lcol_entry:
  STRIP_ENTRY
  lda __rc10
  and #mos16(31)
  xba
  lsr
  lsr
  ora __rc12
  tax
  lda __rc10
  lsr
  lda __rc14
  bcs .Lcol_lower
  sta mos_dbr7e16_word(map_buffer_bg1),x
  inc __rc10
  dec __rc20
  beq .Lcol_done
  ora #mos16(2)
  sta mos_dbr7e16_word(map_buffer_bg1+64),x
  bra .Lcol_next
.Lcol_lower:
  ora #mos16(2)
  sta mos_dbr7e16_word(map_buffer_bg1),x
.Lcol_next:
  inc __rc10
  dec __rc20
  beq .Lcol_done
  brl .Lcol_block
.Lcol_done:
  pla
  pla
  rtl

/* (uint16_t offset): the 32 tiles of map_buffer_bg1 below word offset 0..31 or
 * 1024..1055, to the same place in the map at CS_VRAM_STAGE_MAP_WORD. */
.section .text.cs_stage_upload_column_asm,"axB",@progbits
.globl cs_stage_upload_column_asm
cs_stage_upload_column_asm:
  tay
  asl
  tax
  sep #0x20
  lda #0x81                      /* a word, then one row down */
  sta mos24(0x002115)
  rep #0x20
  tya
  clc
  adc #mos16(0x6000)
  sta mos24(0x002116)
.irp row,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
  lda mos_dbr7e16_word(map_buffer_bg1+64*\row),x
  sta mos24(0x002118)
.endr
  rtl

/* RC8 x, RC10 first block of the stage row, RC12 byte offset of the map row,
 * RC16 stage width (0 when the row is outside), RC18 map row. */
.section .text.cs_stage_row_asm,"axB",@progbits
.globl cs_stage_row_asm
cs_stage_row_asm:
  sta __rc8
  sty __rc6
  ldy #mos16(0xffff)
  phy
  txa
  and #mos16(1)
  asl
  pha
  txa
  and #mos16(31)
  sta __rc18
  xba
  lsr
  lsr
  sta __rc12
  stz __rc16
  txa
  lsr
  cmp mos_dbr7e16_word(stageHeight)
  bcs .Lrow_outside
  asl
  tax
  lda mos_dbr7e16_word(stageTable),x
  sta __rc10
  lda mos_dbr7e16_word(stageWidth)
  sta __rc16
.Lrow_outside:
  lda #mos16(64)
  sta __rc20
.Lrow_block:
  lda __rc8
  lsr
  cmp __rc16
  bcs .Lrow_empty
  adc __rc10
  tax
  lda mos_dbr7e16_word(stageBlocks),x
  and #mos16(0xff)
  bra .Lrow_entry
.Lrow_empty:
  lda #mos16(0)
.Lrow_entry:
  STRIP_ENTRY
  lda __rc8
  and #mos16(31)
  asl
  ora __rc12
  tax
  lda __rc8
  and #mos16(32)
  ora __rc18
  tay                   /* queue row */
  and #mos16(32)
  beq .Lrow_left_half
  txa
  ora #mos16(0x800)
  tax
.Lrow_left_half:
  lda __rc8
  lsr
  bcs .Lrow_right
  lda __rc14
  cmp mos_dbr7e16_word(map_buffer_bg1),x
  beq .Lrow_left_same
  sta mos_dbr7e16_word(map_buffer_bg1),x
  STRIP_MARK
.Lrow_left_same:
  inc __rc8
  dec __rc20
  beq .Lrow_done
  lda __rc14
  inc
  cmp mos_dbr7e16_word(map_buffer_bg1+2),x
  beq .Lrow_next
  sta mos_dbr7e16_word(map_buffer_bg1+2),x
  bra .Lrow_mark
.Lrow_right:
  lda __rc14
  inc
  cmp mos_dbr7e16_word(map_buffer_bg1),x
  beq .Lrow_next
  sta mos_dbr7e16_word(map_buffer_bg1),x
.Lrow_mark:
  STRIP_MARK
.Lrow_next:
  inc __rc8
  dec __rc20
  beq .Lrow_done
  brl .Lrow_block
.Lrow_done:
  pla
  pla
  rtl

/* void cs_stage_block_row_asm(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size)
 * A whole row of blocks, 64 tiles by 2, from the even tile x, y on, while the
 * screen is off and every map row is queued already: no comparing, no marks.
 * RC8 block x (signed), RC10 first block of the stage row, RC16 stage width (0
 * when the row is outside), RC18 byte offset in the map, RC20 blocks left. */
.section .text.cs_stage_block_row_asm,"axB",@progbits
.globl cs_stage_block_row_asm
cs_stage_block_row_asm:
  sta __rc8
  sty __rc6
  ldy #mos16(0xffff)             /* the stack of STRIP_ENTRY */
  phy
  iny
  phy
  txa
  and #mos16(31)
  xba
  lsr
  lsr
  sta __rc18
  lda __rc8
  and #mos16(31)
  asl
  tsb __rc18
  lda __rc8
  and #mos16(32)
  beq 1f
  lda #mos16(0x800)
  tsb __rc18
1:
  stz __rc16
  txa
  lsr
  cmp mos_dbr7e16_word(stageHeight)
  bcs 1f
  asl
  tax
  lda mos_dbr7e16_word(stageTable),x
  sta __rc10
  lda mos_dbr7e16_word(stageWidth)
  sta __rc16
1:
  lda __rc8
  cmp #mos16(0x8000)
  ror
  sta __rc8
  lda #mos16(32)
  sta __rc20
.Lblocks_next:
  lda __rc8
  cmp __rc16
  bcs 1f
  adc __rc10
  tax
  lda mos_dbr7e16_word(stageBlocks),x
  and #mos16(0xff)
  bra 2f
1:
  lda #mos16(0)
2:
  STRIP_ENTRY
  ldx __rc18
  lda __rc14
  sta mos_dbr7e16_word(map_buffer_bg1),x
  inc
  sta mos_dbr7e16_word(map_buffer_bg1+2),x
  inc
  sta mos_dbr7e16_word(map_buffer_bg1+64),x
  inc
  sta mos_dbr7e16_word(map_buffer_bg1+66),x
  inc __rc8
  txa
  clc
  adc #mos16(4)
  bit #mos16(63)
  bne 1f
  sec                            /* on to the other half of the map */
  sbc #mos16(64)
  eor #mos16(0x800)
1:
  sta __rc18
  dec __rc20
  bne .Lblocks_next
  pla
  pla
  rtl

/* uint8_t cs_unpack_blocks_asm(const uint8_t *in,uint16_t capacity)
 * decompress_slz (src/stage.c) into stageBlocks: a big-endian size, then
 * groups of eight tokens, first in bit 7. Token 0 is a byte, token 1 a copy:
 * 12 bits distance-3, 4 bits length-3. Returns 0 if the data is damaged.
 *
 * in RS1/RS2, capacity A. X offset in stageBlocks, Y in the input, RC12 the
 * size. RC14 the tokens left with a 1 behind the last. */
.section .text.cs_unpack_blocks_asm,"axB",@progbits
.globl cs_unpack_blocks_asm
cs_unpack_blocks_asm:
  sta __rc10
  lda [__rc2]
  xba
  sta __rc12
  dec a
  cmp __rc10
  bcs .Lunpack_size              /* 0, or more than fits */
  ldx #mos16(0)
  ldy #mos16(2)
  sep #0x20
  lda #0x80
  sta __rc14
.Lunpack_token:
  cpx __rc12
  bcs .Lunpack_done
  asl __rc14
  bne 1f
  lda [__rc2],y
  iny
  sec
  rol a
  sta __rc14
1:
  bcs .Lunpack_copy
  lda [__rc2],y
  iny
  sta mos_dbr7e16(stageBlocks),x
  inx
  bra .Lunpack_token
.Lunpack_copy:
  rep #0x20
  lda [__rc2],y
  iny
  iny
  sty __rc20
  stx __rc10
  xba
  tay
  and #mos16(15)
  adc #mos16(1)                  /* carry set: length-1 */
  sta __rc18
  sec
  adc __rc10
  cmp __rc12
  beq 1f
  bcs .Lunpack_bad
1:
  tya
  lsr a
  lsr a
  lsr a
  lsr a
  eor #mos16(0xffff)
  clc
  adc __rc10                     /* offset-distance-1 */
  bcc .Lunpack_bad
  sbc #mos16(2)
  bcc .Lunpack_bad
  adc #mos_ptr32_lo16(stageBlocks-1)      /* carry set */
  tax
  lda __rc10
  clc
  adc #mos_ptr32_lo16(stageBlocks)
  tay
  lda __rc18
  mvn #0x7e,#0x7e
  tya
  sec
  sbc #mos_ptr32_lo16(stageBlocks)
  tax
  ldy __rc20
  sep #0x20
  bra .Lunpack_token
.Lunpack_size:
  lda __rc12
  beq .Lunpack_done
.Lunpack_bad:
  rep #0x20
  lda #mos16(0)
  rtl
.Lunpack_done:
  rep #0x20
  lda #mos16(1)
  rtl

/* uint8_t cs_energy_fall_asm(Entity *e)
 * An update of an energy crystal (ai_energy) that falls through the open: no
 * wall, slope or edge of the map at its four points, the player not near, not
 * about to vanish, no sideways gravity. Returns 0, with nothing changed, for
 * every other one.
 * X the entity; RC6 pixel x, RC8 pixel y, RC10 x speed, RC12 y speed, RC14
 * animation, RC16..RC18 stagePXA, RC20 column. */
.section .text.cs_energy_fall_asm,"axB",@progbits
.set ENERGY, 0x7f0000            /* bank of the entity pool */
.set ENERGY_REACH, 7             /* collide_player: added to display_box.left */
.set ENERGY_LIMIT, 0x5ff

/* Column RC20 of the row whose start in stageBlocks is in A. Neither 0x41 nor
 * 0x43 nor a slope: air, or water without a slope. */
.macro ENERGY_OPEN
  clc
  adc __rc20
  tax
  lda mos_dbr7e16_word(stageBlocks),x
  and #mos16(255)
  tay
  lda [__rc16],y
  and #mos16(0x70)
  beq 1f
  cmp #mos16(0x60)
  bne .Lenergy_c
1:
.endm

.Lenergy_c_near:
  lda #mos16(0)
  rtl
.globl cs_energy_fall_asm
cs_energy_fall_asm:
  ldx __rc2
  lda mos24(ENERGY+64),x         /* left_gravity */
  and #mos16(255)
  bne .Lenergy_c_near
  lda mos24(ENERGY+29),x         /* timer */
  cmp #mos16(500)
  bcs .Lenergy_c_near
  sta __rc14
  lda mos24(ENERGY+36),x         /* x >> 9 */
  lsr a
  lda mos24(ENERGY+34),x
  ror a
  bmi .Lenergy_c_near
  sta __rc6
  lda mos24(ENERGY+40),x
  lsr a
  lda mos24(ENERGY+38),x
  ror a
  bmi .Lenergy_c_near
  sta __rc8
  /* Every other time: is the player near? */
  lda __rc14
  lsr a
  bcs 1f
  lda mos24(ENERGY+72),x         /* display_box.left */
  and #mos16(255)
  adc #mos16(ENERGY_REACH)
  sta __rc10
  asl a
  sta __rc12
  lda mos24(player+36)
  lsr a
  lda mos24(player+34)
  ror a
  clc
  adc __rc10
  sec
  sbc __rc6
  cmp __rc12
  bcs 1f
  lda mos24(player+40)
  lsr a
  lda mos24(player+38)
  ror a
  clc
  adc __rc10
  sec
  sbc __rc8
  cmp __rc12
  bcs 1f
.Lenergy_c_mid:
  lda #mos16(0)
  rtl
1:
  lda mos24(ENERGY+57),x         /* x_speed */
  sta __rc10
  clc
  adc #mos16(ENERGY_LIMIT)
  cmp #mos16(2*ENERGY_LIMIT+1)
  bcs .Lenergy_c_mid
  lda mos24(ENERGY+59),x         /* y_speed: gravity, then the limit */
  clc
  adc #mos16(0x2a)
  sta __rc12
  clc
  adc #mos16(ENERGY_LIMIT)
  cmp #mos16(2*ENERGY_LIMIT+1)
  bcc 2f
  lda __rc12
  bmi .Lenergy_c_mid
  lda #mos16(ENERGY_LIMIT)
  sta __rc12
2:
  lda mos_dbr7e16_word(stagePXA)
  sta __rc16
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc18
  lda mos24(ENERGY+73),x         /* display_box.top */
  and #mos16(255)
  sta __rc4
  /* The middle column, below and above. */
  lda __rc6
  lsr a
  lsr a
  lsr a
  lsr a
  sta __rc20
  lda __rc8
  clc
  adc __rc4
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos_dbr7e16_word(stageHeight)
  bcs .Lenergy_c
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  ENERGY_OPEN
  lda __rc8
  sec
  sbc __rc4
  bcc .Lenergy_c
  lsr a
  lsr a
  lsr a
  lsr a
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  ENERGY_OPEN
  bra 3f
.Lenergy_c:
  lda #mos16(0)
  rtl
3:
  /* The row of the middle, 4 pixels to the left and to the right. */
  lda __rc8
  beq .Lenergy_c
  dec a
  lsr a
  lsr a
  lsr a
  lsr a
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  sta __rc4
  lda __rc6
  clc
  adc #mos16(4)
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos_dbr7e16_word(stageWidth)
  bcs .Lenergy_c
  sta __rc20
  lda __rc4
  ENERGY_OPEN
  lda __rc6
  sec
  sbc #mos16(4)
  bcc .Lenergy_c
  lsr a
  lsr a
  lsr a
  lsr a
  cmp __rc20
  beq 4f                         /* the same block */
  sta __rc20
  lda __rc4
  ENERGY_OPEN
4:
  /* Open all around: count, animate, move. */
  ldx __rc2
  lda __rc14
  inc a
  sta mos24(ENERGY+29),x
  lda #mos16(0)
  sta mos24(ENERGY+31),x         /* timer2 */
  lda __rc12
  sta mos24(ENERGY+59),x
  bmi 5f
  clc
  adc mos24(ENERGY+37),x
  sta mos24(ENERGY+37),x
  bcc 6f
  lda mos24(ENERGY+39),x
  inc a
  sta mos24(ENERGY+39),x
  bra 6f
5:
  clc
  adc mos24(ENERGY+37),x
  sta mos24(ENERGY+37),x
  bcs 6f
  lda mos24(ENERGY+39),x
  dec a
  sta mos24(ENERGY+39),x
6:
  lda __rc10
  bmi 7f
  clc
  adc mos24(ENERGY+33),x
  sta mos24(ENERGY+33),x
  bcc 8f
  lda mos24(ENERGY+35),x
  inc a
  sta mos24(ENERGY+35),x
  bra 8f
7:
  clc
  adc mos24(ENERGY+33),x
  sta mos24(ENERGY+33),x
  bcs 8f
  lda mos24(ENERGY+35),x
  dec a
  sta mos24(ENERGY+35),x
8:
  sep #0x20
  lda mos24(ENERGY+84),x         /* animtime */
  inc a
  cmp #3
  bcc 9f
  lda mos24(ENERGY+82),x         /* frame */
  inc a
  cmp #6
  bcc 1f
  lda #0
1:
  sta mos24(ENERGY+82),x
  lda #0
9:
  sta mos24(ENERGY+84),x
  rep #0x20
  lda #mos16(1)
  rtl

/* The movements of src/entity.h, entity A in the pool's bank. */
.section .text.cs_entity_step_asm,"axB",@progbits
.set POOL, 0x7f0000

/* position to += speed, or to = position + speed */
.macro STEP_AXIS from,to,speed
  lda mos24(POOL+\speed),x
  bmi 1f
  clc
  adc mos24(POOL+\from),x
  sta mos24(POOL+\to),x
  .if \from==\to
  bcc 2f
  .endif
  lda mos24(POOL+\from+2),x
  adc #mos16(0)
  bra 3f
1:
  clc
  adc mos24(POOL+\from),x
  sta mos24(POOL+\to),x
  .if \from==\to
  bcs 2f
  .endif
  lda mos24(POOL+\from+2),x
  adc #mos16(0xffff)
3:
  sta mos24(POOL+\to+2),x
2:
.endm

.globl cs_entity_step_asm
cs_entity_step_asm:
  tax
  STEP_AXIS 33,33,57
.Lstep_y:
  STEP_AXIS 37,37,59
  rtl
.globl cs_entity_step_y_asm
cs_entity_step_y_asm:
  tax
  bra .Lstep_y
.globl cs_entity_step_x_asm
cs_entity_step_x_asm:
  tax
  STEP_AXIS 33,33,57
  rtl
.globl cs_entity_plan_step_asm
cs_entity_plan_step_asm:
  tax
  STEP_AXIS 33,41,57
  STEP_AXIS 37,45,59
  rtl
.globl cs_entity_take_step_asm
cs_entity_take_step_asm:
  tax
  lda mos24(POOL+41),x
  sta mos24(POOL+33),x
  lda mos24(POOL+43),x
  sta mos24(POOL+35),x
  lda mos24(POOL+45),x
  sta mos24(POOL+37),x
  lda mos24(POOL+47),x
  sta mos24(POOL+39),x
  rtl

/* The shared parts of the bullets, see src/weapon.c. Bullet A, in bank $7E. */
.section .text.cs_bullet_move_asm,"axB",@progbits
.set BULLET_SPRITE_Y, 0
.set BULLET_SPRITE_X, 8
.set BULLET_X, 34
.set BULLET_Y, 38
.set BULLET_X_SPEED, 42
.set BULLET_Y_SPEED, 44

.macro BULLET_AXIS at,speed
  ldx #mos16(0)
  lda \speed,y
  bpl 1f
  dex
1:
  clc
  adc \at,y
  sta \at,y
  txa
  adc \at+2,y
  sta \at+2,y
.endm
.globl cs_bullet_move_asm
cs_bullet_move_asm:
  tay
  BULLET_AXIS BULLET_X,BULLET_X_SPEED
  BULLET_AXIS BULLET_Y,BULLET_Y_SPEED
  rtl

/* centre X: sprite = (position - camera >> 9) + half the screen + 128 - centre */
.macro BULLET_SPRITE at,sprite,middle
  lda \at,y
  sec
  sbc mos_dbr7e16_word(camera+\at-BULLET_X)
  sta __rc2
  lda \at+2,y
  sbc mos_dbr7e16_word(camera+\at-BULLET_X+2)
  sta __rc4
  xba
  lsr a                          /* bit 24 */
  lda __rc3
  ror a
  clc
  adc #mos16(\middle+128)
  sec
  sbc __rc6
  sta \sprite,y
.endm
.globl cs_bullet_place_sprite_asm
cs_bullet_place_sprite_asm:
  tay
  stx __rc6
  BULLET_SPRITE BULLET_X,BULLET_SPRITE_X,128
  BULLET_SPRITE BULLET_Y,BULLET_SPRITE_Y,112
  rtl

.globl cs_bullet_block_asm
cs_bullet_block_asm:
  tay
  lda BULLET_X+3,y
  lsr a
  lda BULLET_X+1,y
  ror a
  bmi 9f                         /* off the map */
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos_dbr7e16_word(stageWidth)
  bcs 9f
  sta __rc2
  lda BULLET_Y+3,y
  lsr a
  lda BULLET_Y+1,y
  ror a
  bmi 9f
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos_dbr7e16_word(stageHeight)
  bcs 9f
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  clc
  adc __rc2
  tax
  lda mos_dbr7e16_word(stageBlocks),x
  and #mos16(255)
  tay
  lda mos_dbr7e16_word(stagePXA)
  sta __rc2
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc4
  lda [__rc2],y
  and #mos16(255)
  rtl
9:
  lda #mos16(0)
  rtl
