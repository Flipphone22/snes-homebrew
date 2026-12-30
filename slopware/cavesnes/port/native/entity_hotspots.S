/* Optional assembly for the per-entity update loop and the ordinary actor
 * sprite submission (--asm-hotspots builds only; the C in src/entity.c and
 * src/native_sprite_entities.c stays the reference and the default).
 *
 * Native contract: JSL/RTL, M=X=16 on entry and return, D=0, DBR=$7E.
 * Pointers are four bytes in RS1/RS2 (__rc2..__rc5). __rc22..__rc31 are
 * callee-saved. Every structure offset and constant used here is pinned by
 * _Static_assert in src/entity.c and src/native_sprite_scene.c.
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
.zeropage __rc22
.zeropage __rc23
.zeropage __rc24
.zeropage __rc25
.zeropage __rc26
.zeropage __rc27
.zeropage __rc28
.zeropage __rc29
.zeropage __rc30
.zeropage __rc31

.set ENTITY, 0x7f0000            /* bank of the entity pool */
.set DROPLET, 73                 /* OBJ_WATER_DROPLET */
.set PLAYER_REACH, 17            /* more than any player hit box side */
.set FISH, 197                   /* OBJ_IRONH_FISHY */
.set BRICK, 271                  /* OBJ_IRONH_BRICK */

/* The draw jobs and staging tables of direct_hotspots.S. */
.set STAGE, scene
.set STAGE_HIGH, scene+512
.set STARTS, groups              /* first staged object of each job */
.set REPEAT, groups+256          /* the same as a byte, for REPEATABLE jobs */
.set JOB_SPRITE, 0
.set JOB_FRAME, 2
.set JOB_KEY, 4
.set JOB_X, 6
.set JOB_Y, 8
.set JOB_FLIP, 10
.set JOB_HEIGHT, 12
.set JOB_SIZE, 14
.set MEMO_FLIP, cs_direct_memo+6
.set MEMO_HEIGHT, cs_direct_memo+8
.set MEMO_MAX_X, cs_direct_memo+10
.set MEMO_MAX_Y, cs_direct_memo+12
.set MEMO_OFFSET, cs_direct_memo+14
.set MEMO_OBJECT, cs_direct_memo+16
.set MEMO_HIGH, cs_direct_memo+18
.set MEMO_TILES, cs_direct_memo+20

/* The AI of a water droplet, entity X (src/ai/basic.c keeps the C):
 *   y_speed += 0x20, at most 0x5FF; x += x_speed; y += y_speed;
 *   after ten updates, delete on water or on a solid block that is no slope.
 * Goes to \alive, or falls through when it is to be deleted. \blocks holds
 * stagePXA. Changes A, X, Y and RC6. */
.macro droplet_ai blocks,alive
  lda ENTITY+59,x                /* y_speed */
  clc
  adc #mos16(0x20)
  bmi 3f
  cmp #mos16(0x600)
  bcc 2f
  lda #mos16(0x5ff)
2:
  sta ENTITY+59,x
  clc
  adc ENTITY+37,x
  sta ENTITY+37,x
  bcc 5f
  lda ENTITY+39,x
  inc a
  bra 4f
3:
  sta ENTITY+59,x
  clc
  adc ENTITY+37,x
  sta ENTITY+37,x
  bcs 5f
  lda ENTITY+39,x
  dec a
4:
  sta ENTITY+39,x
5:
  lda ENTITY+57,x                /* x_speed */
  bmi 6f
  clc
  adc ENTITY+33,x
  sta ENTITY+33,x
  bcc 8f
  lda ENTITY+35,x
  inc a
  bra 7f
6:
  clc
  adc ENTITY+33,x
  sta ENTITY+33,x
  bcs 8f
  lda ENTITY+35,x
  dec a
7:
  sta ENTITY+35,x
8:
  lda ENTITY+29,x                /* timer */
  inc a
  sta ENTITY+29,x
  cmp #mos16(11)
  bcc \alive
  droplet_block \blocks,\alive
.endm
/* Falls through when a droplet ends in the block it is in, else to alive. */
.macro droplet_block blocks,alive
  /* stage_get_block_type(x >> 13, y >> 13) from bits 8..23 of each: off the
   * map to the left or top they exceed any stage size, as the full value. */
  lda ENTITY+34,x
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos_dbr7e16_word(stageWidth)
  bcs \alive
  sta __rc6
  lda ENTITY+38,x
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos_dbr7e16_word(stageHeight)
  bcs \alive
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  clc
  adc __rc6
  tax
  lda mos_dbr7e16(stageBlocks),x
  and #mos16(255)
  tay
  lda [\blocks],y
  bit #mos16(0x20)
  bne 9f
  and #mos16(0x11)
  cmp #mos16(1)
  bne \alive
9:
.endm

/* void entities_update(uint8_t draw)
 * The list walk, culling, AI dispatch and drawing decision of the C loop.
 * Bullet hits, solid reactions, contact damage and damage numbers stay in C
 * (cs_entity_interact), entered only for entities that can need them.
 * RS11/RS12 = entity, RS13 = next entity, RS15 = active count.
 * Stack: 1,s entity y pixel; 3,s entity x pixel; 5,s draw flag. */
/* The B in every section's flags: the linker keeps the section in one 64 KiB
 * bank, as it does for compiled functions. Without it a long routine can run
 * over the end of its bank, where the program counter wraps. */
.section .text.entities_update,"axB",@progbits
.globl entities_update
entities_update:
  and #mos16(255)
  tax
  lda __rc22
  pha
  lda __rc24
  pha
  lda __rc26
  pha
  lda __rc28
  pha
  lda __rc30
  pha
  phx
  pha
  pha
  jsl cs_entities_begin
  lda #mos16(0)
  sta __rc30
  lda mos_dbr7e16_word(entityList)
  sta __rc22
  lda #mos16(ENTITY>>16)
  sta __rc24
  /* The on-screen area in units of 256, one unit smaller on each side. */
  lda mos_dbr7e16_word(camera_xmin+1)
  inc a
  sta mos_dbr7e16_word(cs_entity_view)
  lda mos_dbr7e16_word(camera_xsize+1)
  dec a
  sta mos_dbr7e16_word(cs_entity_view+2)
  lda mos_dbr7e16_word(camera_ymin+1)
  inc a
  sta mos_dbr7e16_word(cs_entity_view+4)
  lda mos_dbr7e16_word(camera_ysize+1)
  dec a
  sta mos_dbr7e16_word(cs_entity_view+6)
  lda mos24(cs_droplet_map)
  sta mos24(cs_droplet_map+2)
  lda mos_dbr7e16_word(stage_map_generation)
  sta mos24(cs_droplet_map)
  lda mos_dbr7e16_word(cs_droplet_box)
  clc
  adc mos_dbr7e16_word(cam_x_int)
  sta mos_dbr7e16_word(cs_droplet_origin)
  lda mos_dbr7e16_word(cs_droplet_box+2)
  clc
  adc mos_dbr7e16_word(cam_y_int)
  sta mos_dbr7e16_word(cs_droplet_origin+2)
.Leu_loop:
  ldx __rc22
  bne .Leu_body
  jmp .Leu_done
.Leu_body:
  /* Audio checkpoints: bounded pumps near the start of the update. */
  lda __rc30
  cmp #mos16(4)
  bcs .Leu_walk
  jsl cs_entity_poll
  ldx __rc22
.Leu_walk:
  /* cs_present_poll, entered only inside VBlank. */
  lda mos24(0x004212)
  bit #mos16(0x80)
  beq .Lneari8848_0_102
  brl .Leu_blank
.Lneari8848_0_102:
  stx mos_dbr7e16_word(cs_present_blank_open)
.Leu_presented:
  lda ENTITY,x                   /* next */
  sta __rc26
  lda ENTITY+26,x                /* alwaysActive */
  and #mos16(255)
  bne .Leu_active
  /* entity_on_screen. Most are well inside by bits 8..23 of the position. */
  lda ENTITY+34,x
  sec
  sbc mos_dbr7e16_word(cs_entity_view)
  cmp mos_dbr7e16_word(cs_entity_view+2)
  bcc .Lneari8848_0_115
  brl .Leu_edge
.Lneari8848_0_115:
  lda ENTITY+38,x
  sec
  sbc mos_dbr7e16_word(cs_entity_view+4)
  cmp mos_dbr7e16_word(cs_entity_view+6)
  bcc .Lneari8848_0_120
  brl .Leu_edge
.Lneari8848_0_120:
.Leu_active:
  inc __rc30
  /* npc_info[type].onFrame(e) */
  stx __rc2
  lda __rc24
  sta __rc4
  lda ENTITY+24,x
  cmp #mos16(DROPLET)
  bne .Leu_not_droplet
  brl .Leu_droplet
.Leu_not_droplet:
  cmp #mos16(FISH)
  beq 1f
  cmp #mos16(PRESS)
  beq 2f
  cmp #mos16(BRICK)
  bne .Leu_dispatch
1:
  brl .Leu_swarm
2:
  brl .Leu_press
.Leu_dispatch:
  asl a
  asl a
  asl a
  asl a
  asl a
  tax
  lda mos24(npc_info+12),x
  cmp #mos_ptr32_lo16(ai_null)
  bne .Leu_call
  jmp .Leu_idle
.Leu_call:
  sta __rc18
  lda mos24(npc_info+14),x
  sta __rc20
  jsl __mos_native_call_indirect
.Leu_called:
  ldx __rc22
  lda ENTITY+27,x                /* state */
  cmp #mos16(998)
  bcc .Lneari8848_0_142
  brl .Leu_state
.Lneari8848_0_142:
.Leu_alive:
  /* Shootable, solid, harmful or showing damage: the C reactions. */
  lda ENTITY+18,x
  and #mos16(0x61)
  beq .Lneari8848_0_147
  brl .Leu_interact
.Lneari8848_0_147:
  lda ENTITY+14,x
  and #mos16(255)
  beq .Lneari8848_0_150
  brl .Leu_interact
.Lneari8848_0_150:
  lda ENTITY+76,x
  beq .Lneari8848_0_152
  brl .Leu_interact
.Lneari8848_0_152:
  lda 5,s
  beq .Leu_front
  lda ENTITY+80,x                /* hidden */
  and #mos16(255)
  bne .Leu_front
  /* Triggers, doors and the like have no art. */
  lda ENTITY+24,x
  tax
  cpx #mos16(409)
  bcs 1f
  lda mos24(cs_native_npc_visible),x
  and #mos16(255)
  beq .Leu_front
1:
  ldx __rc22
  lda ENTITY+36,x
  lsr a
  lda ENTITY+34,x
  ror a
  sta __rc6
  lda ENTITY+40,x
  lsr a
  lda ENTITY+38,x
  ror a
.Leu_place:
  /* A in world pixels, RC6 x: to the screen, x with the shake offset. */
  sec
  sbc mos_dbr7e16_word(cam_y_int)
  sta __rc8
  lda ENTITY+79,x
  and #mos16(255)
  beq .Leu_offset
  cmp #mos16(128)
  bcc .Leu_offset
  ora #mos16(0xff00)
.Leu_offset:
  clc
  adc __rc6
  sec
  sbc mos_dbr7e16_word(cam_x_int)
  sta __rc6
  cmp #mos16(256)
  bcs .Leu_outside
  lda __rc8
  cmp #mos16(224)
  bcs .Leu_outside
.Leu_draw:
  jsl cs_direct_actor
.Leu_front:
  lda mos_dbr7e16(moveMeToFront)
  and #mos16(255)
  beq .Lneara2400_0_207
  brl .Leu_move
.Lneara2400_0_207:
.Leu_next:
  lda __rc26
  sta __rc22
  jmp .Leu_loop

/* Its position is off the screen: is all of its art? That lies within the
 * larger of its type's reach and its display box. RC10 that, RC12 the limit. */
.Leu_outside:
  lda ENTITY+24,x
  tax
  cpx #mos16(409)
  bcs .Leu_outside_draw
  lda mos24(cs_native_npc_visible),x
  ldx __rc22
  and #mos16(255)
  sta __rc10
  cmp #mos16(255)
  beq .Leu_outside_draw
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  cmp __rc10
  bcc 1f
  sta __rc10
1:
  lda ENTITY+73,x                /* display_box.top */
  and #mos16(255)
  cmp __rc10
  bcc 1f
  sta __rc10
1:
  lda __rc10
  asl a
  adc #mos16(256)
  sta __rc12
  lda __rc6
  clc
  adc __rc10
  cmp __rc12
  bcs .Leu_outside_next
  lda __rc12
  sbc #mos16(31)                 /* carry clear: 32 lines less */
  sta __rc12
  lda __rc8
  clc
  adc __rc10
  cmp __rc12
  bcs .Leu_outside_next
.Leu_outside_draw:
  ldx __rc22
  jmp .Leu_draw
.Leu_outside_next:
  jmp .Leu_front

/* The presses that hang from the ceiling (ai_prox_press_vert), of which a dozen
 * can wait side by side. One that waits or has landed, away from the player and
 * all bullets, does nothing but show; if it is wholly on the screen its objects
 * are those of the one before it, moved. A run of them in the list stays in this
 * loop, and anything else goes the general way.
 * RC2, RC4 screen position of the last one, RC8 its job, RC10 its first staged
 * object, RC12 bytes of those, RC14 presses until the next poll, RC16 its tiles,
 * RC18 the player's x in pixels, RC28 the flags all of a run have. */
.set PRESS, 246                  /* OBJ_PROXIMITY_PRESS_VERT */
.set PRESS_WAITING, 0x8060       /* event, special solid, shootable */
.set PRESS_LANDED, 0x8021        /* event, solid, shootable */
.set PRESS_LEFT, 8               /* its display box, as in the NPC table */
.set PRESS_RIGHT, 8
.set PRESS_HALF, 12
.set PRESS_SIDE, 9               /* its hit box, the larger of both states */
.set PRESS_TOP, 13
.set PRESS_BOTTOM, 12
.set PRESS_ART, 24               /* cs_native_npc_visible */
/* Goes to \other unless press X is still and out of reach. RC6 its x. */
.macro press_waits other
  lda ENTITY+76,x                /* damage shown */
  ora ENTITY+61,x                /* dir, odir */
  ora ENTITY+79,x                /* shake, hidden */
  bne 8f
  lda ENTITY+82,x                /* frame */
  and #mos16(255)
  bne 8f
  lda ENTITY+18,x
  cmp __rc28
  bne 8f
  lda ENTITY+27,x                /* state */
  beq 1f
  cmp #mos16(2)
  bne 8f
1:
  lda ENTITY+36,x
  lsr a
  lda ENTITY+34,x
  ror a
  sta __rc6
  lda __rc18
  sec
  sbc __rc6
  clc
  adc #mos16(2*PRESS_SIDE+PLAYER_REACH)
  cmp #mos16(2*(2*PRESS_SIDE+PLAYER_REACH))
  bcc 7f
  lda mos_dbr7e16(active_bullet_count)
  and #mos16(255)
  beq 9f
  lda __rc6                      /* beside all bullets, as in .Liq */
  clc
  sbc #mos16(PRESS_SIDE)
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+2)
  bpl 9f
  lda __rc6
  clc
  adc #mos16(PRESS_SIDE)
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds)
  bmi 9f
7:
  jsr .Leu_press_look
  bcc 9f
8:
  brl \other
9:
.endm
/* The screen position to RC6 and A; to \hidden if nothing of it is on the
 * screen, as at .Leu_outside, and to \other if a part is. */
.macro press_shows other,hidden
  lda __rc6
  sec
  sbc mos_dbr7e16_word(cam_x_int)
  sta __rc6
  sbc #mos16(PRESS_LEFT)
  cmp #mos16(257-PRESS_LEFT-PRESS_RIGHT)
  bcs 6f
  lda ENTITY+40,x
  lsr a
  lda ENTITY+38,x
  ror a
  sec
  sbc mos_dbr7e16_word(cam_y_int)
  sec
  sbc #mos16(PRESS_HALF)
  cmp #mos16(225-2*PRESS_HALF)
  bcc 9f
  clc
  adc #mos16(PRESS_HALF+PRESS_ART)
  cmp #mos16(224+2*PRESS_ART)
  bra 7f
6:
  lda __rc6
  clc
  adc #mos16(PRESS_ART)
  cmp #mos16(256+2*PRESS_ART)
7:
  bcc 8f
  brl \hidden
8:
  brl \other
9:
  adc #mos16(PRESS_HALF)         /* carry clear */
.endm
/* Press X is beside the player or a bullet: carry clear if it is above or below
 * them, and too far to the side to fall. RC6 its x. Keeps all but A. */
.Leu_press_look:
  lda ENTITY+40,x
  lsr a
  lda ENTITY+38,x
  ror a
  pha
  lda __rc18
  sec
  sbc __rc6
  clc
  adc #mos16(2*PRESS_SIDE+PLAYER_REACH)
  cmp #mos16(2*(2*PRESS_SIDE+PLAYER_REACH))
  bcs 2f
  lda ENTITY+27,x                /* state */
  bne 1f
  lda mos24(player+36)           /* x, which the AI looks at: 8 pixels */
  lsr a
  lda mos24(player+34)
  ror a
  sec
  sbc __rc6
  clc
  adc #mos16(10)
  cmp #mos16(21)
  bcc 9f
1:
  lda mos24(player+48)           /* y_next */
  lsr a
  lda mos24(player+46)
  ror a
  sec
  sbc 1,s
  clc
  adc #mos16(PRESS_TOP+PRESS_BOTTOM+PLAYER_REACH)
  cmp #mos16(2*(PRESS_TOP+PRESS_BOTTOM+PLAYER_REACH))
  bcc 9f
2:
  lda mos_dbr7e16(active_bullet_count)
  and #mos16(255)
  beq 8f
  lda __rc6
  clc
  sbc #mos16(PRESS_SIDE)
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+2)
  bpl 8f
  lda __rc6
  clc
  adc #mos16(PRESS_SIDE)
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds)
  bmi 8f
  lda 1,s
  clc
  sbc #mos16(PRESS_TOP)
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+6)
  bpl 8f
  lda 1,s
  clc
  adc #mos16(PRESS_BOTTOM)
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+4)
  bmi 8f
9:
  pla
  sec
  rts
8:
  pla
  clc
  rts
/* Special solid: the player moves as planned, see .Liq_untouched. */
.Leu_press_pass:
  lda __rc28
  and #mos16(0x40)
  beq 1f
  lda mos24(player+41)
  sta mos24(player+33)
  lda mos24(player+43)
  sta mos24(player+35)
  lda mos24(player+45)
  sta mos24(player+37)
  lda mos24(player+47)
  sta mos24(player+39)
1:
  rts
.Leu_press_hidden:
  jsr .Leu_press_pass
  jmp .Leu_next
.Leu_press_other:
  ldx __rc22
  lda ENTITY+24,x
  jmp .Leu_dispatch
.Leu_press:
  lda 5,s
  beq .Leu_press_other
  lda mos_dbr7e16(active_bullets_stale)
  and #mos16(255)
  bne .Leu_press_other
  lda mos24(player+36)           /* x */
  lsr a
  lda mos24(player+34)
  ror a
  sta __rc6
  lda mos24(player+44)           /* x_next */
  lsr a
  lda mos24(player+42)
  ror a
  sta __rc18
  sec                            /* the AI looks at x: nearly the same */
  sbc __rc6
  clc
  adc #mos16(16)
  cmp #mos16(32)
  bcs .Leu_press_other
  ldx __rc22
  lda ENTITY+18,x
  sta __rc28
  cmp #mos16(PRESS_WAITING)
  beq 1f
  cmp #mos16(PRESS_LANDED)
  bne .Leu_press_other
1:
  press_waits .Leu_press_other
  press_shows .Leu_press_other,.Leu_press_hidden
  sta __rc8
  jsr .Leu_press_pass
  /* The first of a run is drawn as any other actor. */
  lda __rc18
  pha
  lda __rc6
  pha
  lda __rc8
  pha
  lda mos_dbr7e16_word(cs_direct_wanted)
  pha
  lda mos_dbr7e16_word(cs_direct_tiles)
  pha
  lda mos_dbr7e16_word(cs_direct_next)
  pha
  lda mos_dbr7e16_word(cs_direct_job)
  pha
  jsl cs_direct_actor
  pla
  sta __rc8
  pla
  sta __rc10
  lda mos_dbr7e16_word(cs_direct_next)
  sec
  sbc __rc10
  sta __rc12
  pla
  eor #mos16(0xffff)
  sec
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta __rc16
  pla
  sta __rc14
  pla
  sta __rc4
  pla
  sta __rc2
  pla
  sta __rc18
  /* Is it a pattern for the next: drawn, with all its art and colors? */
  lda __rc12
  beq .Leu_press_end
  lda __rc14
  cmp mos_dbr7e16_word(cs_direct_wanted)
  bne .Leu_press_end
  lda __rc8
  clc
  adc #mos16(JOB_SIZE)
  cmp mos_dbr7e16_word(cs_direct_job)
  bne .Leu_press_end
  lda mos_dbr7e16(cs_direct_uncolored)
  ora mos_dbr7e16(moveMeToFront)
  and #mos16(255)
  bne .Leu_press_end
  lda mos_dbr7e16(cs_direct_open)
  and #mos16(255)
  beq .Leu_press_end
  lda mos_dbr7e16(cs_native_sprite_phase)
  and #mos16(255)
  bne .Leu_press_end
  lda __rc30                     /* the general loop does the first polls */
  cmp #mos16(4)
  bcc .Leu_press_end
  lda #mos16(4)
  sta __rc14
  bra .Leu_press_next
.Leu_press_end:
  jmp .Leu_front
.Leu_press_next:
  ldx __rc26
  beq .Leu_press_end
  lda ENTITY+24,x
  cmp #mos16(PRESS)
  bne .Leu_press_end
  dec __rc14
  bne 1f
  lda mos24(0x004212)
  bit #mos16(0x80)
  bne .Leu_press_end
  stx mos_dbr7e16_word(cs_present_blank_open)
  lda #mos16(4)
  sta __rc14
1:
  press_waits .Leu_press_stop
  press_shows .Leu_press_stop,.Leu_press_away
  pha
  lda __rc8
  cmp #mos16(127*JOB_SIZE)
  bcs .Leu_press_full
  lda mos_dbr7e16_word(cs_direct_next)
  adc __rc12
  cmp #mos16(513)
  bcc .Leu_press_place
.Leu_press_full:
  pla
.Leu_press_stop:
  jmp .Leu_front
.Leu_press_away:
  /* Not to be put to sleep? As at .Leu_presented. */
  lda ENTITY+26,x                /* alwaysActive */
  and #mos16(255)
  bne 1f
  lda ENTITY+34,x
  sec
  sbc mos_dbr7e16_word(cs_entity_view)
  cmp mos_dbr7e16_word(cs_entity_view+2)
  bcs .Leu_press_stop
  lda ENTITY+38,x
  sec
  sbc mos_dbr7e16_word(cs_entity_view+4)
  cmp mos_dbr7e16_word(cs_entity_view+6)
  bcs .Leu_press_stop
1:
  lda ENTITY,x                   /* next */
  sta __rc26
  inc __rc30
  brl .Leu_press_next
.Leu_press_place:
  stx __rc22
  lda ENTITY,x                   /* next */
  sta __rc26
  inc __rc30
  /* The job, from the one before it. */
  ldy __rc8
  lda __rc6
  sec
  sbc __rc2                      /* how far to the side */
  sta __rc20
  clc
  adc mos_dbr7e16_word(jobs+JOB_X),y
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_X),y
  lda __rc6
  sta __rc2
  pla
  tax
  sec
  sbc __rc4                      /* and how far down */
  stx __rc4
  tax
  clc
  adc mos_dbr7e16_word(jobs+JOB_Y),y
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_Y),y
  txa
  xba
  and #mos16(0xff00)
  clc
  adc __rc20
  sta __rc20                     /* both, for the objects */
  lda mos_dbr7e16_word(jobs+JOB_FLIP),y
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_FLIP),y
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_HEIGHT),y
  lda mos_dbr7e16_word(jobs+JOB_KEY),y
  cmp mos_dbr7e16_word(jobs+JOB_SIZE+JOB_KEY),y
  beq 1f
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_KEY),y
  lda mos_dbr7e16_word(jobs+JOB_SPRITE),y
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_SPRITE),y
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  sta mos_dbr7e16_word(jobs+JOB_SIZE+JOB_FRAME),y
1:
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta __rc8
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  /* Where its objects begin. */
  ldy mos_dbr7e16_word(cs_direct_next)
  ldx mos_dbr7e16_word(job_count)
  tya
  lsr a
  lsr a
  sep #32
  sta mos_dbr7e16(REPEAT),x
  rep #32
  lda mos_dbr7e16_word(cs_direct_starts_kept)
  beq 1f
  txa
  asl a
  tax
  tya
  sta mos_dbr7e16_word(STARTS),x
1:
  inc mos_dbr7e16_word(job_count)
  ldx __rc10
  sty __rc10
2:
  lda mos_dbr7e16_word(STAGE),x
  clc
  adc __rc20
  sta mos_dbr7e16_word(STAGE),y
  lda mos_dbr7e16_word(STAGE+2),x
  sta mos_dbr7e16_word(STAGE+2),y
  lda mos_dbr7e16_word(STAGE_HIGH),x
  sta mos_dbr7e16_word(STAGE_HIGH),y
  iny
  iny
  iny
  iny
  inx
  inx
  inx
  inx
  cpx __rc10
  bcc 2b
  sty mos_dbr7e16_word(cs_direct_next)
  lda mos_dbr7e16_word(cs_direct_tiles)
  clc
  adc __rc16
  sta mos_dbr7e16_word(cs_direct_tiles)
  brl .Leu_press_next

/* No AI, as the walls of Ironhead's arena, of which there are 24. Without art
 * and with nothing to react to, only the view can end such an object: a run of
 * one type in the list stays in this loop. X the type * 32.
 * RC6 type, RC14 objects until the next poll. */
.set MOTION_WALL, 196            /* OBJ_MOTION_WALL */
.Leu_idle_other:
  lda mos24(npc_info+12),x
  jmp .Leu_call
.Leu_idle_done:
  stx __rc22
  lda ENTITY,x                   /* next */
  sta __rc26
.Leu_idle_not:
  jmp .Leu_called
.Leu_idle:
  lda mos24(npc_info+14),x
  cmp #mos_ptr32_hi16(ai_null)
  bne .Leu_idle_other
  ldx __rc22
  lda ENTITY+24,x
  sta __rc6
  tax
  cpx #mos16(409)
  bcs .Leu_idle_not
  lda mos24(cs_native_npc_visible),x
  and #mos16(255)
  bne .Leu_idle_not
  lda mos_dbr7e16(moveMeToFront)
  and #mos16(255)
  bne .Leu_idle_not
  cpx #mos16(MOTION_WALL)
  bne .Leu_idle_run
  brl .Leu_wall
.Leu_idle_run:
  lda #mos16(4)
  sta __rc14
  ldx __rc22
.Leu_idle_this:
  lda ENTITY+27,x                /* state */
  ora ENTITY+76,x                /* damage shown */
  bne .Leu_idle_done
  lda ENTITY+18,x                /* flags, as at .Leu_alive */
  and #mos16(0x61)
  bne .Leu_idle_done
  lda ENTITY+14,x                /* attack */
  and #mos16(255)
  bne .Leu_idle_done
  lda ENTITY,x                   /* next */
  sta __rc22
  tax
  beq .Leu_idle_end
  lda ENTITY+24,x
  cmp __rc6
  bne .Leu_idle_end
  /* The general loop does the polls. */
  dec __rc14
  beq .Leu_idle_end
  lda __rc30
  cmp #mos16(4)
  bcc .Leu_idle_end
  lda ENTITY+26,x                /* alwaysActive */
  and #mos16(255)
  bne 1f
  lda ENTITY+34,x                /* well inside the view, as at .Leu_presented */
  sec
  sbc mos_dbr7e16_word(cs_entity_view)
  cmp mos_dbr7e16_word(cs_entity_view+2)
  bcs .Leu_idle_end
  lda ENTITY+38,x
  sec
  sbc mos_dbr7e16_word(cs_entity_view+4)
  cmp mos_dbr7e16_word(cs_entity_view+6)
  bcs .Leu_idle_end
1:
  inc __rc30
  bra .Leu_idle_this
.Leu_idle_end:
  jmp .Leu_loop
/* A row of motion walls that is known and in view: go on behind it. */
.Leu_wall:
  lda __rc30
  cmp #mos16(4)
  bcc 5f
  lda mos24(cs_wall_row)
  bne 1f
  lda __rc22
  sta __rc2
  lda __rc24
  sta __rc4
  jsl cs_find_wall_row
  lda #mos16(MOTION_WALL)
  sta __rc6
  lda mos24(cs_wall_row)
1:
  cmp __rc22
  bne 5f
  .irp at, 6,8
  lda mos24(cs_wall_row+\at)
  sec
  sbc mos_dbr7e16_word(cs_entity_view)
  cmp mos_dbr7e16_word(cs_entity_view+2)
  bcs 5f
  .endr
  .irp at, 10,12
  lda mos24(cs_wall_row+\at)
  sec
  sbc mos_dbr7e16_word(cs_entity_view+4)
  cmp mos_dbr7e16_word(cs_entity_view+6)
  bcs 5f
  .endr
  lda mos24(cs_wall_row+4)
  clc
  adc __rc30
  sta __rc30
  lda mos24(cs_wall_row+2)
  tax
  lda ENTITY,x                   /* next */
  sta __rc22
  jmp .Leu_loop
5:
  jmp .Leu_idle_run

/* Water droplets, of which a room can have 80: nothing hits or stops them, so
 * after the AI only the drawing is left. A run of them in the list stays in
 * this loop. Once one was drawn the usual way, cs_direct_memo has all but the
 * position of the others, as for cs_direct_same_kind. Their jobs are not written:
 * cs_droplet_runs says which they are, see fill_droplet_jobs.
 * Y droplet, X next staged object, DBR $7F (the droplets) between .Leu_run_ai
 * and .Leu_run_close.
 * RC2 scratch, RC4 not 0: a block was replaced since the
 * last update, RC8 tile and attributes, RC12 x on the screen, RC14 droplets until
 * the next poll, counted in RC30 ahead, RC16 stagePXA, RC20 the first staged
 * object, RC22 the end of those there is room for, RC24 their high word, RC26, RC28
 * the camera less the display box. */
.set DROPLET_KEY, 0x8000+DROPLET
.set DROPLET_RUNS, 8             /* cs_droplet_runs: bytes used, memo, runs */
.set RUNS_MEMO, cs_droplet_runs+2
.set RUNS, cs_droplet_runs+12
.Leu_droplet:
  lda 5,s
  beq 1f
  lda mos_dbr7e16_word(cs_droplet_box)
  bne .Leu_droplet_drawn
1:
  brl .Leu_droplet_plain
.Leu_droplet_drawn:
  lda mos_dbr7e16_word(stagePXA)
  sta __rc16
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc18
  lda mos_dbr7e16_word(cs_direct_memo)
  cmp #mos16(DROPLET_KEY)
  beq 1f
  lda mos24(cs_droplet_memo)
  bne 5f
  brl .Leu_droplet_no_room       /* no memo: draw this one the usual way */
5:
  /* Another actor's memo took its place: bring it back. */
  .irp at, 0,2,4,6,8,10,12,14,16,18,20,24,26
  lda mos24(cs_droplet_memo+\at)
  sta mos_dbr7e16_word(cs_direct_memo+\at)
  .endr
  bra 3f
1:
  lda mos24(cs_droplet_memo)
  bne 3f
  .irp at, 0,2,4,6,8,10,12,14,16,18,20,24,26
  lda mos_dbr7e16_word(cs_direct_memo+\at)
  sta mos24(cs_droplet_memo+\at)
  .endr
3:
  /* One object of 8x8 pixels that fills the frame, as the droplet is. */
  lda mos_dbr7e16_word(MEMO_OFFSET)
  bne .Leu_droplet_no_room
  lda mos_dbr7e16_word(MEMO_MAX_X)
  cmp #mos16(257-8)
  bne .Leu_droplet_no_room
  lda mos_dbr7e16_word(MEMO_MAX_Y)
  cmp #mos16(225-8)
  bne .Leu_droplet_no_room
  lda mos_dbr7e16_word(cs_droplet_runs)
  beq 4f
  cmp #mos16(DROPLET_RUNS*6)
  bcs .Leu_droplet_no_room
  lda mos_dbr7e16_word(MEMO_FLIP)
  cmp mos_dbr7e16_word(RUNS_MEMO+6)
  bne .Leu_droplet_no_room
  lda mos_dbr7e16_word(MEMO_HEIGHT)
  cmp mos_dbr7e16_word(RUNS_MEMO+8)
  bne .Leu_droplet_no_room
4:
  /* 128 objects and 128 jobs at most. */
  lda #mos16(128)
  sec
  sbc mos_dbr7e16_word(job_count)
  asl a
  asl a
  clc
  adc mos_dbr7e16_word(cs_direct_next)
  cmp #mos16(513)
  bcc 5f
  lda #mos16(512)
  bra 5f
.Leu_droplet_no_room:
  lda mos_dbr7e16_word(cs_direct_next)
5:
  ldy __rc22
  sta __rc22
  lda mos_dbr7e16_word(MEMO_OBJECT)
  sta __rc8
  lda mos_dbr7e16_word(MEMO_HIGH)
  sta __rc24
  lda mos_dbr7e16_word(cs_droplet_origin)
  sta __rc26
  lda mos_dbr7e16_word(cs_droplet_origin+2)
  sta __rc28
  lda #mos16(1)
  sta __rc14
  lda mos_dbr7e16_word(stage_map_generation)
  sec
  sbc mos24(cs_droplet_map+2)
  sta __rc4
  ldx mos_dbr7e16_word(cs_direct_next)
  stx __rc20
  sep #0x20
  lda #0x7f
  pha
  plb
  rep #0x20
  brl .Leu_run_ai
.Leu_droplet_plain:
  jsl ai_water_droplet
  ldx __rc22
  lda ENTITY+27,x                /* state */
  cmp #mos16(998)
  bcc 1f
  brl .Leu_state
1:
  brl .Leu_droplet_first
.Leu_run_delete:
  jsr .Leu_run_leave
  lda #mos16(999)
  sta ENTITY+27,x
  jmp .Leu_delete
.Leu_run_ai:
  /* droplet_ai, but one that was looked at before is only tested when it comes
   * to another block or one was replaced (RC4). A speed is far below a block,
   * so bits 13..15 of the low word tell; its timer stays at 11 then. RC6. */
  lda 59,y                       /* y_speed */
  clc
  adc #mos16(0x20)
  bmi 2f
  cmp #mos16(0x600)
  bcc 1f
  lda #mos16(0x5ff)
1:
  sta 59,y
  clc
  adc 37,y
  sta __rc2
  eor 37,y
  sta __rc6
  lda __rc2
  sta 37,y
  bcc 4f
  lda 39,y
  inc a
  bra 3f
2:
  sta 59,y
  clc
  adc 37,y
  sta __rc2
  eor 37,y
  sta __rc6
  lda __rc2
  sta 37,y
  bcs 4f
  lda 39,y
  dec a
3:
  sta 39,y
4:
  lda 57,y                       /* x_speed */
  bmi 5f
  clc
  adc 33,y
  sta __rc2
  eor 33,y
  tsb __rc6
  lda __rc2
  sta 33,y
  bcc 7f
  lda 35,y
  inc a
  bra 6f
5:
  clc
  adc 33,y
  sta __rc2
  eor 33,y
  tsb __rc6
  lda __rc2
  sta 33,y
  bcs 7f
  lda 35,y
  dec a
6:
  sta 35,y
7:
  lda 29,y                       /* timer */
  cmp #mos16(11)
  bcs .Leu_run_old
  /* The first look at the blocks is the eleventh update's. */
  inc a
  sta 29,y
  cmp #mos16(11)
  bcc .Leu_run_same
.Leu_run_look:
  brl .Leu_run_block
.Leu_run_side_near:
  brl .Leu_run_side
.Leu_run_first_near:
  brl .Leu_run_first
.Leu_run_odd_near:
  brl .Leu_run_odd
.Leu_run_old:
  lda __rc6
  and #mos16(0xe000)
  ora __rc4
  bne .Leu_run_look
.Leu_run_same:
  /* Of what the drawing depends on, a script can change the state and the
   * direction; frame, offset, hidden and flags stay as they were created. */
  lda 61,y                       /* dir, odir */
  ora 27,y                       /* state */
  bne .Leu_run_odd_near
  /* Wholly on the screen? */
  lda 34,y                       /* bits 8..23; to pixels */
  cmp #mos16(0x8000)
  ror a
  sec
  sbc __rc26
  cmp #mos16(257-8)
  bcs .Leu_run_side_near
  sta __rc12
  lda 38,y
  cmp #mos16(0x8000)
  ror a
  sec
  sbc __rc28
  cmp #mos16(225-8)
  bcs .Leu_run_side_near
  cpx __rc22
  bcs .Leu_run_first_near
  xba
  ora __rc12
  sta mos24(STAGE),x
  lda __rc8
  sta mos24(STAGE+2),x
  lda __rc24
.Leu_run_drawn:
  sta mos24(STAGE_HIGH),x
  inx
  inx
  inx
  inx
.Leu_run_next:
  lda 0,y                        /* next */
  tay
  beq .Leu_run_end
  lda 24,y
  cmp #mos16(DROPLET)            /* always active, see onspawn_persistent */
  bne .Leu_run_end
  dec __rc14
  beq .Leu_run_poll
  brl .Leu_run_ai
.Leu_run_poll:
  /* The general loop does the polls; every fourth droplet asks for them. */
  lda __rc30
  cmp #mos16(4)
  bcc .Leu_run_stop
  lda mos24(0x004212)
  bit #mos16(0x80)
  bne .Leu_run_blank
  tya                            /* not 0 */
  sta mos24(cs_present_blank_open)
.Leu_run_four:
  lda #mos16(4)
  sta __rc14
  clc
  adc __rc30
  sta __rc30
  brl .Leu_run_ai
.Leu_run_blank:                  /* as .Leu_blank */
  lda mos24(cs_present_late)
  and #mos16(255)
  beq .Leu_run_four
  lda mos24(cs_present_blank_open)
  beq .Leu_run_four
.Leu_run_stop:
  inc __rc14
.Leu_run_end:
  sty __rc26
  jsr .Leu_run_close
  jmp .Leu_next
.Leu_run_side:
  /* Not wholly visible: partly, or not at all? In part it only wraps around:
   * bit 8 of x goes to the high table. */
  lda 34,y
  cmp #mos16(0x8000)
  ror a
  sec
  sbc __rc26
  sta __rc12
  clc
  adc #mos16(7)
  cmp #mos16(256+7)
  bcs .Leu_run_next
  lda 38,y
  cmp #mos16(0x8000)
  ror a
  sec
  sbc __rc28
  sta __rc6
  clc
  adc #mos16(7)
  cmp #mos16(224+7)
  bcs .Leu_run_next
  cpx __rc22
  bcs .Leu_run_first
  sep #0x20
  lda __rc6
  xba
  lda __rc12
  rep #0x20
  sta mos24(STAGE),x
  lda __rc8
  sta mos24(STAGE+2),x
  lda __rc12
  asl a                          /* carry: x negative */
  lda __rc24
  adc #mos16(0)
  brl .Leu_run_drawn
.Leu_run_block:
  /* Does it end in the block it is in? As droplet_block. */
  lda 34,y
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos24(stageWidth)
  bcs 8f
  sta __rc6
  lda 38,y
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp mos24(stageHeight)
  bcs 8f
  stx __rc10
  sty __rc2
  asl a
  tax
  lda mos24(stageTable),x
  clc
  adc __rc6
  tax
  lda mos24(stageBlocks),x
  and #mos16(255)
  tay
  lda [__rc16],y
  ldx __rc10
  ldy __rc2
  bit #mos16(0x20)
  bne 9f
  and #mos16(0x11)
  cmp #mos16(1)
  beq 9f
8:
  brl .Leu_run_same
9:
  brl .Leu_run_delete
.Leu_run_first:
  jsr .Leu_run_leave
  brl .Leu_droplet_first
.Leu_run_odd:
  jsr .Leu_run_leave
  lda ENTITY+27,x                /* state */
  cmp #mos16(998)
  bcs 1f
  brl .Leu_droplet_first
1:
  brl .Leu_state
/* Ends the run at droplet Y, which the general code goes on with, in X. */
.Leu_run_leave:
  sty __rc22
  lda 0,y
  sta __rc26
  jsr .Leu_run_close
  ldx __rc22
  rts
/* Counts the droplets drawn and notes which they are. */
.Leu_run_close:
  sep #0x20
  lda #0x7e
  pha
  plb
  rep #0x20
  lda #mos16(ENTITY>>16)
  sta __rc24
  txa
  sec
  sbc __rc20
  beq 1f
  lsr a
  lsr a
  sta __rc2
  stx mos_dbr7e16_word(cs_direct_next)
  ldx mos_dbr7e16_word(cs_droplet_runs)
  bne 3f
  .irp at, 0,2,4,6,8
  lda mos_dbr7e16_word(cs_direct_memo+\at)
  sta mos_dbr7e16_word(RUNS_MEMO+\at)
  .endr
3:
  lda mos_dbr7e16_word(job_count)
  sta mos_dbr7e16_word(RUNS),x
  clc
  adc __rc2
  sta mos_dbr7e16_word(job_count)
  lda __rc20
  sta mos_dbr7e16_word(RUNS+2),x
  lda __rc2
  sta mos_dbr7e16_word(RUNS+4),x
  asl a                          /* JOB_SIZE each */
  sta __rc6
  asl a
  asl a
  asl a
  sec
  sbc __rc6
  clc
  adc mos_dbr7e16_word(cs_direct_job)
  sta mos_dbr7e16_word(cs_direct_job)
  txa
  clc
  adc #mos16(6)
  sta mos_dbr7e16_word(cs_droplet_runs)
  lda mos_dbr7e16_word(MEMO_TILES) /* 1 or 2 */
  lsr a
  lda __rc2
  bcs 2f
  asl a
2:
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
1:
  lda __rc30                     /* less those counted ahead */
  sec
  sbc __rc14
  inc a
  sta __rc30
  rts
.Leu_droplet_first:
  lda ENTITY+72,x                /* display_box, the same for all */
  and #mos16(255)
  sta mos_dbr7e16_word(cs_droplet_box)
  lda ENTITY+73,x
  and #mos16(255)
  sta mos_dbr7e16_word(cs_droplet_box+2)
  jmp .Leu_alive

/* Ironhead's fish and small bricks, of which there are twenty at a time: a run
 * of them in the list stays in this loop as long as nothing happens to them
 * but flying and being drawn whole. The rest goes to the general code: to
 * .Leu_dispatch before anything was changed, to .Leu_alive after the AI (when
 * it may be hit, or touch the player), to .Leu_place for another way to draw.
 * Both have hit boxes of 6 and display boxes of 8 pixels on every side.
 * RC6, RC8 the pixel position; RC10 cs_direct_next, RC12 cs_direct_job, both
 * written back at the end of a run; RC14 objects until the next poll (RC30
 * counts that far ahead); RC16..RC18 stagePXA; RC20 nonzero when blocks were
 * replaced; 1,s and 3,s the player's pixel position, far away while nothing
 * can hurt. A fish keeps the area it is known to swim freely in, as pixels:
 * left, width, top, height in x_mark and y_mark. */
.set FREE_AREA, 49               /* x_mark, y_mark */
.set KIND_KEY, cs_modal_work     /* the table of direct_hotspots.S */
.set KIND_SPRITE, cs_modal_work+2
.set KIND_FRAME, cs_modal_work+4
.set KIND_FLIP, cs_modal_work+6
.set KIND_HEIGHT, cs_modal_work+8
.set KIND_MAX_X, cs_modal_work+14
.set KIND_MAX_Y, cs_modal_work+16
.set KIND_TILES, cs_modal_work+18
.set KIND_BYTES, cs_modal_work+20
.set KIND_JOB_KEY, cs_modal_work+22
.set KIND_PART, cs_modal_work+24

/* The coordinate at \position moves by the speed at \speed. */
.macro SWARM_MOVE position,speed
  lda ENTITY+\speed,x
  bmi 7f
  clc
  adc ENTITY+\position,x
  sta ENTITY+\position,x
  bcc 9f
  lda ENTITY+\position+2,x
  inc a
  bra 8f
7:
  clc
  adc ENTITY+\position,x
  sta ENTITY+\position,x
  bcs 9f
  lda ENTITY+\position+2,x
  dec a
8:
  sta ENTITY+\position+2,x
9:
.endm
/* A = the coordinate at \position in pixels. */
.macro SWARM_PIXEL position
  lda ENTITY+\position+1,x
  cmp #mos16(0x8000)
  ror a
.endm
/* To .Lsw_alive when the player is less than \reach pixels away both ways. */
.macro SWARM_CONTACT reach
  lda 3,s
  sec
  sbc __rc6
  clc
  adc #mos16(\reach)
  cmp #mos16(2*(\reach))
  bcs 9f
  lda 1,s
  sec
  sbc __rc8
  clc
  adc #mos16(\reach)
  cmp #mos16(2*(\reach))
  bcs 9f
  brl .Lsw_alive
9:
.endm

.Lsw_not:
  ldx __rc22
  stx __rc2
  lda __rc24
  sta __rc4
  lda ENTITY+24,x
  brl .Leu_dispatch
.Leu_swarm:
  lda 5,s
  beq .Lsw_not
  sep #32
  lda mos_dbr7e16(cs_direct_level)
  eor mos_dbr7e16(priority2)
  ora mos_dbr7e16(cs_native_sprite_phase)
  ora mos_dbr7e16(cs_credits_infirmary)
  ora mos_dbr7e16(active_bullets_stale)
  rep #32
  bne .Lsw_not
  lda mos_dbr7e16(cs_direct_kinds)
  and #mos16(255)
  beq .Lsw_not
  lda mos_dbr7e16(cs_direct_open)
  and #mos16(255)
  beq .Lsw_not
  lda mos24(player+36)
  lsr a
  lda mos24(player+34)
  ror a
  sta 3,s
  lda mos24(player+40)
  lsr a
  lda mos24(player+38)
  ror a
  sta 1,s
  sep #32
  lda mos_dbr7e16(playerIFrames)
  ora mos_dbr7e16(tscState)
  rep #32
  beq 1f
  lda #mos16(0x4000)             /* no pixel position comes near this one */
  sta 3,s
1:
  lda mos_dbr7e16_word(cs_direct_next)
  sta __rc10
  lda mos_dbr7e16_word(cs_direct_job)
  sta __rc12
  lda #mos16(1)
  sta __rc14
  lda mos_dbr7e16_word(stagePXA)
  sta __rc16
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc18
  lda mos_dbr7e16_word(stage_map_generation)
  sec
  sbc mos24(cs_droplet_map+2)
  sta __rc20
.Lsw_object:
  ldx __rc22
  lda ENTITY+24,x
  cmp #mos16(FISH)
  beq .Lsw_fish
  brl .Lsw_brick
.Lsw_general:
  jsr .Lsw_close
  bra .Lsw_not

.Lsw_fish:
  lda ENTITY+27,x                /* state */
  cmp #mos16(20)
  beq 1f
  cmp #mos16(10)
  bne .Lsw_general
1:
  lda ENTITY+84,x                /* animtime: 0 to 5, a puffer's 0 or 1 */
  and #mos16(255)
  cmp #mos16(6)
  bcs .Lsw_general
  SWARM_MOVE 33,57
  SWARM_MOVE 37,59
  SWARM_PIXEL 33
  sta __rc6
  SWARM_PIXEL 37
  sta __rc8
  sec
  sbc ENTITY+FREE_AREA+4,x
  cmp ENTITY+FREE_AREA+6,x
  bcs 1f
  lda __rc6
  sec
  sbc ENTITY+FREE_AREA,x
  cmp ENTITY+FREE_AREA+2,x
  bcs 1f
  lda __rc20
  beq .Lsw_free
1:
  jsr .Lsw_look
  bcc .Lsw_free
  /* Something is near: take the step back and leave it to the full test. */
  lda ENTITY+57,x
  jsr .Lsw_negated
  clc
  adc ENTITY+33,x
  sta ENTITY+33,x
  lda ENTITY+35,x
  adc __rc2
  sta ENTITY+35,x
  lda ENTITY+59,x
  jsr .Lsw_negated
  clc
  adc ENTITY+37,x
  sta ENTITY+37,x
  lda ENTITY+39,x
  adc __rc2
  sta ENTITY+39,x
  brl .Lsw_general
.Lsw_free:
  lda ENTITY+27,x
  cmp #mos16(20)
  sep #32
  beq 4f
  /* Frames 0 and 1, three updates each; a puffer once it has turned left. */
  lda ENTITY+84,x
  beq 1f
  cmp #3
  bne 2f
  lda #1
1:
  sta ENTITY+82,x
  lda ENTITY+84,x
2:
  inc a
  cmp #6
  bcc 3f
  lda #0
3:
  sta ENTITY+84,x
  lda ENTITY+58,x                /* x_speed */
  bpl 5f
  lda #3
  sta ENTITY+14,x                /* attack */
  lda #0
  sta ENTITY+84,x
  rep #32
  lda #mos16(20)
  sta ENTITY+27,x
  bra 5f
4:
  /* Frames 2 and 3 in turn. */
  lda ENTITY+84,x
  ora #2
  sta ENTITY+82,x
  eor #3
  sta ENTITY+84,x
5:
  rep #32
  lda ENTITY+57,x
  sec
  sbc #mos16(12)
  sta ENTITY+57,x
  bpl 1f
  /* Gone when half a screen left of the camera: not while on the screen. */
  lda __rc6
  clc
  sbc mos_dbr7e16_word(cam_x_int)
  bpl 1f
  lda ENTITY+33,x
  cmp mos_dbr7e16_word(camera)
  lda ENTITY+35,x
  sbc mos_dbr7e16_word(camera+2)
  inc a
  bpl 1f
  jsr .Lsw_close
  ldx __rc22
  lda #mos16(999)
  sta ENTITY+27,x
  jmp .Leu_delete
1:
  lda ENTITY+76,x                /* damage_value; xoff, hidden */
  ora ENTITY+79,x
  bne .Lsw_alive
  lda ENTITY+18,x                /* flags: shootable, and not solid */
  and #mos16(0x61)
  cmp #mos16(0x20)
  bne .Lsw_alive
  /* No bullet can hit outside of the bounds of all of them. */
  lda mos_dbr7e16(active_bullet_count)
  and #mos16(255)
  beq 2f
  lda __rc6
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+2)
  bmi 1f
  cmp #mos16(7)
  bcs 2f
1:
  lda mos_dbr7e16_word(cs_bullet_bounds)
  sec
  sbc __rc6
  bmi 1f
  cmp #mos16(7)
  bcs 2f
1:
  lda __rc8
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+6)
  bmi 1f
  cmp #mos16(7)
  bcs 2f
1:
  lda mos_dbr7e16_word(cs_bullet_bounds+4)
  sec
  sbc __rc8
  bmi .Lsw_alive
  cmp #mos16(7)
  bcc .Lsw_alive
2:
  SWARM_CONTACT 6+6+PLAYER_REACH
  lda ENTITY+82,x                /* frame */
  and #mos16(63)
  xba
  asl a
  ora #mos16(0x8000+FISH)
  brl .Lsw_draw
.Lsw_alive:
  jsr .Lsw_close
  ldx __rc22
  jmp .Leu_alive

.Lsw_brick:
  /* Under way, small, and not about to turn or to leave the stage? */
  lda ENTITY+27,x                /* state */
  beq .Lsw_brick_general
  lda ENTITY+82,x                /* frame */
  and #mos16(255)
  cmp #mos16(255)
  bne .Lsw_brick_general
  SWARM_PIXEL 37
  sec
  sbc #mos16(17)
  cmp #mos16(239-8-17)
  bcs .Lsw_brick_general
  lda mos_dbr7e16_word(stageWidth)
  asl a
  asl a
  asl a
  asl a
  sta __rc2
  SWARM_PIXEL 33
  cmp __rc2
  bcc 1f
.Lsw_brick_general:
  brl .Lsw_general
1:
  SWARM_MOVE 33,57
  SWARM_MOVE 37,59
  SWARM_PIXEL 33
  sta __rc6
  SWARM_PIXEL 37
  sta __rc8
  lda ENTITY+76,x
  ora ENTITY+79,x
  bne 1f
  lda ENTITY+18,x                /* neither shootable nor solid */
  and #mos16(0x61)
  beq 2f
1:
  brl .Lsw_alive
2:
  SWARM_CONTACT 8+8+PLAYER_REACH
  lda ENTITY+84,x                /* animtime: which of the four */
  and #mos16(3)
  ora #mos16(60)
  xba
  asl a
  ora #mos16(0x8000+BRICK)
  bra .Lsw_draw

.Lsw_place:
  jsr .Lsw_close
  ldx __rc22
  lda __rc8
  jmp .Leu_place
.Lsw_side:
  /* Off the screen: no job. */
  cmp #mos16(256)
  bcc .Lsw_place
  cmp #mos16(0x10000-32)
  bcs .Lsw_place
  brl .Lsw_next

/* An object of one part, as .Lkind_place does it; A its key. RC2 the entry,
 * RC4 and RC28 the corner on the screen. */
.Lsw_draw:
  tay
  lda ENTITY+61,x                /* mirrored */
  lsr a
  bcs .Lsw_place
  lda ENTITY+96,x
  and #mos16(0x1000)
  bne .Lsw_place
  tya
  sta __rc2
  xba
  clc
  adc __rc2
  and #mos16(31)
  xba
  lsr a
  lsr a
  sta __rc2
  tax
  tya
  cmp mos24(KIND_KEY),x
  bne .Lsw_place
  lda __rc8
  sec
  sbc mos_dbr7e16_word(cam_y_int)
  sec
  sbc #mos16(8)
  cmp mos24(KIND_MAX_Y),x
  bcs .Lsw_place
  sta __rc28
  lda __rc6
  sec
  sbc mos_dbr7e16_word(cam_x_int)
  sec
  sbc #mos16(8)
  cmp mos24(KIND_MAX_X),x
  bcs .Lsw_side
  sta __rc4
  lda mos24(KIND_BYTES),x
  cmp #mos16(4)
  bne .Lsw_place_too
  ldy __rc10
  cpy #mos16(512)
  bcs .Lsw_place_too
  lda __rc12
  cmp #mos16(128*JOB_SIZE)
  bcs .Lsw_place_too
  lda mos24(KIND_PART+4),x       /* its art */
  tax
  lda mos24(cs_obj_resident),x
  beq .Lsw_place_too
  dec a
  ldx __rc2
  ora mos24(KIND_PART+6),x
  sta mos_dbr7e16_word(STAGE+2),y
  lda __rc28
  xba
  ora __rc4
  clc
  adc mos24(KIND_PART),x
  sta mos_dbr7e16_word(STAGE),y
  lda mos24(KIND_PART+2),x
  sta mos_dbr7e16_word(STAGE_HIGH),y
  brl .Lsw_staged
.Lsw_place_too:
  brl .Lsw_place
.Lsw_staged:
  tya
  lsr a
  lsr a
  ldx mos_dbr7e16_word(job_count)
  sep #32
  sta mos_dbr7e16(groups+256),x  /* REPEAT */
  rep #32
  lda mos_dbr7e16_word(cs_direct_starts_kept)
  beq 1f
  txa
  asl a
  tax
  tya
  sta mos_dbr7e16_word(groups),x /* STARTS */
1:
  inc mos_dbr7e16_word(job_count)
  tya
  clc
  adc #mos16(4)
  sta __rc10
  ldx __rc2
  ldy __rc12
  lda __rc4
  sta mos_dbr7e16_word(jobs+JOB_X),y
  lda __rc28
  sta mos_dbr7e16_word(jobs+JOB_Y),y
  lda mos24(KIND_FLIP),x
  sta mos_dbr7e16_word(jobs+JOB_FLIP),y
  lda mos24(KIND_HEIGHT),x
  sta mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  lda mos24(KIND_JOB_KEY),x
  sta mos_dbr7e16_word(jobs+JOB_KEY),y
  lda mos24(KIND_SPRITE),x
  sta mos_dbr7e16_word(jobs),y
  lda mos24(KIND_FRAME),x
  sta mos_dbr7e16_word(jobs+2),y
  lda mos24(KIND_TILES),x
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta __rc12
.Lsw_next:
  ldx __rc26
  beq .Lsw_end
  lda ENTITY+24,x
  cmp #mos16(FISH)
  beq 1f
  cmp #mos16(BRICK)
  bne .Lsw_end
1:
  lda ENTITY+26,x                /* alwaysActive, as they are made */
  and #mos16(255)
  beq .Lsw_end
  dec __rc14
  bne .Lsw_go
  lda __rc30
  cmp #mos16(4)
  bcc .Lsw_stop
  lda mos24(0x004212)
  bit #mos16(0x80)
  bne .Lsw_blank
  stx mos_dbr7e16_word(cs_present_blank_open)
.Lsw_four:
  lda #mos16(4)
  sta __rc14
  clc
  adc __rc30
  sta __rc30
.Lsw_go:
  stx __rc22
  lda ENTITY,x                   /* next */
  sta __rc26
  brl .Lsw_object
.Lsw_blank:                      /* as .Leu_blank */
  lda mos_dbr7e16_word(cs_present_late)
  and #mos16(255)
  beq .Lsw_four
  lda mos_dbr7e16_word(cs_present_blank_open)
  beq .Lsw_four
.Lsw_stop:
  inc __rc14
.Lsw_end:
  jsr .Lsw_close
  jmp .Leu_next
.Lsw_close:
  lda __rc10
  sta mos_dbr7e16_word(cs_direct_next)
  lda __rc12
  sta mos_dbr7e16_word(cs_direct_job)
  lda __rc30                     /* less those counted ahead */
  sec
  sbc __rc14
  inc a
  sta __rc30
  rts
/* A = -A, its sign in RC2. */
.Lsw_negated:
  stz __rc2
  eor #mos16(0xffff)
  inc a
  bpl 1f
  dec __rc2
1:
  rts

/* Is every block of the four columns and three rows around fish X (RC6, RC8)
 * open, that is, air or water? Two of the columns lie ahead of it. The full test
 * looks up to 5 pixels to both sides, 5 above and 8 below, so inside of that
 * margin it would find nothing: carry clear, and the area is kept. Else carry
 * set. Keeps X. RC2 the first block, RC4 rows, RC28 the row's first block. */
.Lsw_look:
  lda ENTITY+68,x                /* hit_box */
  eor ENTITY+70,x
  bne .Lsw_look_no
  lda ENTITY+68,x
  cmp #mos16(0x0606)
  bne .Lsw_look_no
  lda __rc6
  lsr a
  lsr a
  lsr a
  lsr a
  and #mos16(0x0fff)
  dec a
  sta __rc2
  lda ENTITY+58,x
  and #mos16(0x80)               /* x_speed: to the left */
  beq 1f
  dec __rc2
1:
  lda __rc2
  bmi .Lsw_look_no
  clc
  adc #mos16(4)
  cmp mos_dbr7e16_word(stageWidth)
  bcs .Lsw_look_no
  lda __rc8
  bmi .Lsw_look_no
  lsr a
  lsr a
  lsr a
  lsr a
  beq .Lsw_look_no
  inc a
  cmp mos_dbr7e16_word(stageHeight)
  bcs .Lsw_look_no
  dec a
  dec a
  sta __rc28
  asl a
  tax
  lda mos_dbr7e16_word(stageTable),x
  clc
  adc __rc2
  tax
  lda #mos16(3)
  sta __rc4
  bra 2f
.Lsw_look_no:
  ldx __rc22
  sec
  rts
2:
  .irp at, 0,1,2,3
  lda mos_dbr7e16(stageBlocks+\at),x
  and #mos16(255)
  tay
  lda [__rc16],y
  and #mos16(0x70)
  beq 1f
  cmp #mos16(0x60)               /* only water */
  bne .Lsw_look_no
1:
  .endr
  txa
  clc
  adc mos_dbr7e16_word(stageWidth)
  tax
  dec __rc4
  bne 2b
  ldx __rc22
  lda __rc2
  asl a
  asl a
  asl a
  asl a
  adc #mos16(5)
  sta ENTITY+FREE_AREA,x
  lda #mos16(4*16-5-5)
  sta ENTITY+FREE_AREA+2,x
  lda __rc28
  asl a
  asl a
  asl a
  asl a
  adc #mos16(5)
  sta ENTITY+FREE_AREA+4,x
  lda #mos16(3*16-5-8)
  sta ENTITY+FREE_AREA+6,x
  clc
  rts

.Leu_blank:
  /* Only a waiting frame, in a VBlank that has shown none, needs the poll. */
  lda mos_dbr7e16_word(cs_present_late)
  and #mos16(255)
  beq 1f
  lda mos_dbr7e16_word(cs_present_blank_open)
  beq 1f
  jsl cs_present_poll
  ldx __rc22
1:
  jmp .Leu_presented
.Leu_edge:
  lda ENTITY+33,x
  sec
  sbc mos_dbr7e16_word(camera_xmin)
  sta __rc6
  lda ENTITY+35,x
  sbc mos_dbr7e16_word(camera_xmin+2)
  cmp mos_dbr7e16_word(camera_xsize+2)
  bcc .Leu_row
  bne .Leu_off
  lda __rc6
  cmp mos_dbr7e16_word(camera_xsize)
  bcs .Leu_off
.Leu_row:
  lda ENTITY+37,x
  sec
  sbc mos_dbr7e16_word(camera_ymin)
  sta __rc6
  lda ENTITY+39,x
  sbc mos_dbr7e16_word(camera_ymin+2)
  cmp mos_dbr7e16_word(camera_ysize+2)
  bcc .Leu_inside
  bne .Leu_off
  lda __rc6
  cmp mos_dbr7e16_word(camera_ysize)
  bcs .Leu_off
.Leu_inside:
  jmp .Leu_active
.Leu_off:
  jsr .Leu_this
  jsl entity_deactivate
  bra .Leu_next
.Leu_move:
  jsr .Leu_this
  jsl cs_entity_front
  bra .Leu_next
.Leu_state:
  beq .Leu_destroy
  cmp #mos16(999)
  beq .Leu_delete
  jmp .Leu_alive
.Leu_delete:
  jsr .Leu_this
  jsl entity_delete
  bra .Leu_next
.Leu_destroy:
  jsr .Leu_this
  jsl entity_destroy
  bra .Leu_next
.Leu_this:
  lda __rc22
  sta __rc2
  lda __rc24
  sta __rc4
  rts
.Leu_interact:
  /* The pixel position before any reaction is the one drawn. */
  lda ENTITY+36,x
  lsr a
  lda ENTITY+34,x
  ror a
  sta 3,s
  lda ENTITY+40,x
  lsr a
  lda ENTITY+38,x
  ror a
  sta 1,s
  sta __rc8
  lda 3,s
  sta __rc6
  jsl cs_entity_interact_quick
  bcs .Leu_reacted
  jsr .Leu_this
  jsl cs_entity_interact
  and #mos16(255)
  beq .Leu_reacted
  cmp #mos16(2)
  beq .Leu_return
  bra .Leu_next
.Leu_reacted:
  ldx __rc22
  lda 5,s
  bne .Lneari8848_0_277
  brl .Leu_front
.Lneari8848_0_277:
  lda ENTITY+80,x
  and #mos16(255)
  beq .Lneari8848_0_280
  brl .Leu_front
.Lneari8848_0_280:
  lda 3,s
  sta __rc6
  lda 1,s
  jmp .Leu_place
.Leu_done:
  lda __rc30
  sta mos_dbr7e16_word(entity_active_count)
.Leu_return:
  pla
  pla
  pla
  pla
  sta __rc30
  pla
  sta __rc28
  pla
  sta __rc26
  pla
  sta __rc24
  pla
  sta __rc22
  rtl

/* cs_entity_interact_quick: carry set when cs_entity_interact(e)
 * (src/entity.c) would return 0 having changed nothing but cs_bullet_scan and,
 * for a special solid, the player's position, which this then sets as the C
 * does; the loop then draws. Carry clear: run the C. By then this has changed
 * only the scan, and player.hit_box to the soft box and back to the hard one.
 * Handled: no damage countdown; no bullet hitting; solid and not touching the
 * player (no contact damage then); otherwise no contact damage possible, or
 * the player's soft box not overlapping. Entity X and in RS11/RS12 (the loop's
 * __rc22/__rc24). Calls only assembly leaves. Layout asserted in the C. */
.section .text.cs_entity_interact_quick,"axB",@progbits
.Liq_c_near:
  clc
  rtl
/* Entity X, its pixel position RC6, RC8. */
cs_entity_interact_quick:
  lda ENTITY+76,x                /* damage_value */
  bne .Liq_c_near
  lda ENTITY+18,x                /* flags */
  sta __rc16
  bit #mos16(0x20)
  beq .Liq_solid
  /* Shootable: a bullet can only hit inside the bounds of all of them. */
  lda mos_dbr7e16(active_bullets_stale)
  and #mos16(255)
  bne .Liq_c_near
  lda mos_dbr7e16(active_bullet_count)
  and #mos16(255)
  beq .Liq_solid
  lda ENTITY+68,x                /* x - left > right edge: apart */
  and #mos16(255)
  sta __rc10
  lda __rc6
  clc                            /* one less, for > */
  sbc __rc10
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+2)
  bpl .Liq_solid
  lda ENTITY+70,x                /* x + right < left edge */
  and #mos16(255)
  clc
  adc __rc6
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds)
  bmi .Liq_solid
  lda ENTITY+69,x
  and #mos16(255)
  sta __rc10
  lda __rc8
  clc
  sbc __rc10
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+6)
  bpl .Liq_solid
  lda ENTITY+71,x
  and #mos16(255)
  clc
  adc __rc8
  sec
  sbc mos_dbr7e16_word(cs_bullet_bounds+4)
  bmi .Liq_solid
  jsr .Liq_bullets
  bne .Liq_c_near
.Liq_solid:
  lda __rc16
  and #mos16(0x41)
  bne .Lneare1254_0_391
  brl .Liq_attack
.Lneare1254_0_391:
  /* Solid: entity_react_to_collision(&player,e) is all zero when its first
   * test fails; collided is then false and no contact damage follows. Most are
   * too far away for any test: more than both widths and a little. */
  lda ENTITY+70,x
  and #mos16(255)
  sta __rc10
  lda ENTITY+68,x
  and #mos16(255)
  clc
  adc __rc10
  adc #mos16(PLAYER_REACH)
  sta __rc10
  lda mos24(player+44)           /* x_next */
  lsr a
  lda mos24(player+42)
  ror a
  sec
  sbc __rc6
  clc
  adc __rc10
  asl __rc10
  cmp __rc10
  bcs .Liq_untouched
  lda ENTITY+71,x
  and #mos16(255)
  sta __rc10
  lda ENTITY+69,x
  and #mos16(255)
  clc
  adc __rc10
  adc #mos16(PLAYER_REACH)
  sta __rc10
  lda mos24(player+48)           /* y_next */
  lsr a
  lda mos24(player+46)
  ror a
  sec
  sbc __rc8
  clc
  adc __rc10
  asl __rc10
  cmp __rc10
  bcs .Liq_untouched
  lda #mos_ptr32_lo16(player)
  sta __rc2
  lda #mos_ptr32_hi16(player)
  sta __rc4
  lda __rc22
  sta __rc6
  lda __rc24
  sta __rc8
  lda __rc16
  pha
  jsl cs_entity_touch_asm
  tax
  pla
  sta __rc16
  txa
  and #mos16(255)
  bne .Liq_c_near2
.Liq_untouched:
  lda __rc16
  and #mos16(0x40)
  beq 1f
  /* Special solid: the player moves as planned, now rather than later. */
  lda mos24(player+41)
  sta mos24(player+33)
  lda mos24(player+43)
  sta mos24(player+35)
  lda mos24(player+45)
  sta mos24(player+37)
  lda mos24(player+47)
  sta mos24(player+39)
1:
  sec
  rtl
.Liq_c_near2:
  clc
  rtl
.Liq_attack:
  lda ENTITY+14,x
  and #mos16(255)
  beq .Liq_safe
  sep #32
  lda mos_dbr7e16(playerIFrames)
  ora mos_dbr7e16(tscState)
  rep #32
  bne .Liq_safe
  lda ENTITY+70,x
  and #mos16(255)
  sta __rc10
  lda ENTITY+68,x
  and #mos16(255)
  clc
  adc __rc10
  adc #mos16(PLAYER_REACH)
  sta __rc10
  lda mos24(player+36)           /* x */
  lsr a
  lda mos24(player+34)
  ror a
  sec
  sbc __rc6
  clc
  adc __rc10
  asl __rc10
  cmp __rc10
  bcs .Liq_safe
  lda ENTITY+71,x
  and #mos16(255)
  sta __rc10
  lda ENTITY+69,x
  and #mos16(255)
  clc
  adc __rc10
  adc #mos16(PLAYER_REACH)
  sta __rc10
  lda mos24(player+40)           /* y */
  lsr a
  lda mos24(player+38)
  ror a
  sec
  sbc __rc8
  clc
  adc __rc10
  asl __rc10
  cmp __rc10
  bcc .Liq_overlap
.Liq_safe:
  sec
  rtl
.Liq_overlap:
  /* entity_overlapping(&player,e) with the soft box, the hard box after. */
  lda mos24(player+68)
  cmp mos24(cs_player_boxes+4)
  bne .Liq_c
  lda mos24(player+70)
  cmp mos24(cs_player_boxes+6)
  bne .Liq_c
  lda mos24(cs_player_boxes)
  sta mos24(player+68)
  lda mos24(cs_player_boxes+2)
  sta mos24(player+70)
  lda #mos_ptr32_lo16(player)
  sta __rc2
  lda #mos_ptr32_hi16(player)
  sta __rc4
  lda __rc22
  sta __rc6
  lda __rc24
  sta __rc8
  jsl cs_entity_overlap_asm
  tax
  lda mos24(cs_player_boxes+4)
  sta mos24(player+68)
  lda mos24(cs_player_boxes+6)
  sta mos24(player+70)
  txa
  and #mos16(255)
  bne .Liq_c
.Liq_none:
  sec
  rtl
.Liq_c:
  clc
  rtl
/* The exact test against every bullet: Z set when none hits. Keeps X and
 * RC6, RC8, RC16. */
.Liq_bullets:
  lda __rc6
  pha
  sec
  sbc mos_dbr7e16_word(cam_x_int)
  sta mos_dbr7e16_word(cs_bullet_scan+2)
  lda __rc8
  pha
  sec
  sbc mos_dbr7e16_word(cam_y_int)
  sta mos_dbr7e16_word(cs_bullet_scan+4)
  lda __rc16
  pha
  lda mos_dbr7e16(active_bullet_count)
  and #mos16(255)
  xba
  sta mos_dbr7e16_word(cs_bullet_scan)
  stx __rc2
  lda __rc24
  sta __rc4
  jsl cs_bullet_next_hit_asm
  tay
  pla
  sta __rc16
  pla
  sta __rc8
  pla
  sta __rc6
  ldx __rc22
  tya
  and #mos16(255)
  cmp #mos16(255)
  rts

/* void cs_fade_blocks_asm(void)  (src/native_fade.c)
 * The wipe's block loop on scr_txt_font_map: block (x,y), x 0..15, y 0..13,
 * writes cells 2x and 2x+1 of map rows 2y and 2y+1 (byte offsets 128y+4x,
 * +2, +64, +66) with tile, tile+1, tile+2, tile+3, where tile =
 * tiles[p] and p = count-(col[x]+rows[y]), at least 0 and at most 15. (No
 * activation is negative or above 28, so signed tests do.) Block rows
 * win_first..win_last write only x 0 and 15 (the dialogue window covers the
 * rest). In band mode (the map holds the step before) only p 1..15 changes a
 * block. The C builds cs_fade_table; tiles already carry the 0x3c00 attribute
 * and are multiples of 4 below 1024, so +1..+3 change only the character
 * number. cs_fade_table: col[16] at 0, rows[14] at 32, tiles[16] at 60, count
 * at 92, win_first at 94, win_last at 96, band at 98 (16-bit, asserted in the
 * C). Calls no C. X map offset; RC6 2y, RC8 count-rows[y], RC10 2x, RC12 2x
 * step, RC14 map step, RC16 map offset of the row. */
.section .text.cs_fade_blocks_asm,"axB",@progbits
.globl cs_fade_blocks_asm
cs_fade_blocks_asm:
  stz __rc16
  ldy #mos16(0)
.Lfb_row:
  sty __rc6
  lda mos_dbr7e16_word(cs_fade_table+92)
  sec
  sbc mos_dbr7e16_word(cs_fade_table+32),y
  sta __rc8
  ldx #mos16(2)
  tya
  lsr a
  cmp mos_dbr7e16_word(cs_fade_table+94)
  bcc 1f
  cmp mos_dbr7e16_word(cs_fade_table+96)
  beq 2f
  bcs 1f
2:
  ldx #mos16(30)
1:
  stx __rc12
  txa
  asl a
  sta __rc14
  ldx __rc16
  ldy #mos16(0)
.Lfb_block:
  sty __rc10
  lda __rc8
  sec
  sbc mos_dbr7e16_word(cs_fade_table),y
  beq .Lfb_low
  bmi .Lfb_low
  cmp #mos16(16)
  bcs .Lfb_high
  asl a
.Lfb_write:
  tay
  lda mos_dbr7e16_word(cs_fade_table+60),y
  sta mos_dbr7e16_word(scr_txt_font_map),x
  inc a
  sta mos_dbr7e16_word(scr_txt_font_map+2),x
  inc a
  sta mos_dbr7e16_word(scr_txt_font_map+64),x
  inc a
  sta mos_dbr7e16_word(scr_txt_font_map+66),x
.Lfb_next:
  txa
  clc
  adc __rc14
  tax
  lda __rc10
  clc
  adc __rc12
  tay
  cpy #mos16(32)
  bcc .Lfb_block
  lda __rc16
  clc
  adc #mos16(128)
  sta __rc16
  ldy __rc6
  iny
  iny
  cpy #mos16(28)
  bcc .Lfb_row
  rtl
.Lfb_low:
  lda mos_dbr7e16_word(cs_fade_table+98)
  bne .Lfb_next
  lda #mos16(0)
  bra .Lfb_write
.Lfb_high:
  lda mos_dbr7e16_word(cs_fade_table+98)
  bne .Lfb_next
  lda #mos16(30)
  bra .Lfb_write

/* uint8_t cs_entity_touch_asm(const Entity *a,const Entity *b)
 * The first test of entity_react_to_collision (src/entity.c): 1 when the box
 * around a's next position overlaps the box around b's position, by the C's
 * 16-bit truncated pixel values and signed comparisons, else 0. The C
 * computes eight 32-bit shifts before this test, which almost every call
 * fails (the prisons' solid blocks: about 5k clocks a call). Calls no C.
 * a RS1/RS2, b RS3/RS4. Entity offsets (asserted in the C): x 0x21, y 0x25,
 * x_next 0x29, y_next 0x2d, dir 0x3d, hit_box 0x44 (left, top, right,
 * bottom). A pixel value is bits 9..24 of the 32-bit position.
 * RC10 a's pixel, RC12 a1, RC14 a2, RC16 b's pixel, RC18 b1, RC20 b2. */
.section .text.cs_entity_touch_asm,"axB",@progbits
.globl cs_entity_touch_asm
cs_entity_touch_asm:
  ldy #mos16(0x2c)
  lda [__rc2],y
  lsr a
  ldy #mos16(0x2a)
  lda [__rc2],y
  ror a
  sta __rc10
  ldy #mos16(0x3d)
  lda [__rc2],y
  and #mos16(255)
  beq 1f
  /* Facing right: a1 = x - right, a2 = x + left. */
  ldy #mos16(0x46)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc10
  sta __rc12
  ldy #mos16(0x44)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc10
  sta __rc14
  bra 2f
1:
  ldy #mos16(0x44)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc10
  sta __rc12
  ldy #mos16(0x46)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc10
  sta __rc14
2:
  ldy #mos16(0x24)
  lda [__rc6],y
  lsr a
  ldy #mos16(0x22)
  lda [__rc6],y
  ror a
  sta __rc16
  ldy #mos16(0x3d)
  lda [__rc6],y
  and #mos16(255)
  beq 3f
  ldy #mos16(0x46)
  lda [__rc6],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc18
  ldy #mos16(0x44)
  lda [__rc6],y
  and #mos16(255)
  clc
  adc __rc16
  sta __rc20
  bra 4f
3:
  ldy #mos16(0x44)
  lda [__rc6],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc18
  ldy #mos16(0x46)
  lda [__rc6],y
  and #mos16(255)
  clc
  adc __rc16
  sta __rc20
4:
  /* a1 < b2 and b1 < a2, signed. */
  lda __rc12
  sec
  sbc __rc20
  bvc 5f
  eor #mos16(0x8000)
5:
  bpl .Let_apart
  lda __rc18
  sec
  sbc __rc14
  bvc 6f
  eor #mos16(0x8000)
6:
  bpl .Let_apart
  /* y: a1 = y_next - top, a2 = y_next + bottom; b likewise from y. */
  ldy #mos16(0x30)
  lda [__rc2],y
  lsr a
  ldy #mos16(0x2e)
  lda [__rc2],y
  ror a
  sta __rc10
  ldy #mos16(0x45)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc10
  sta __rc12
  ldy #mos16(0x47)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc10
  sta __rc14
  ldy #mos16(0x28)
  lda [__rc6],y
  lsr a
  ldy #mos16(0x26)
  lda [__rc6],y
  ror a
  sta __rc16
  ldy #mos16(0x45)
  lda [__rc6],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc18
  ldy #mos16(0x47)
  lda [__rc6],y
  and #mos16(255)
  clc
  adc __rc16
  sta __rc20
  lda __rc12
  sec
  sbc __rc20
  bvc 7f
  eor #mos16(0x8000)
7:
  bpl .Let_apart
  lda __rc18
  sec
  sbc __rc14
  bvc 8f
  eor #mos16(0x8000)
8:
  bpl .Let_apart
  lda #mos16(1)
  rtl
.Let_apart:
  lda #mos16(0)
  rtl

/* uint8_t cs_entity_overlap_asm(const Entity *a,const Entity *b)
 * entity_overlapping (src/entity.c), whole: both boxes around the current
 * positions, a facing right (dir) taking left before and right after its
 * x, the other way round when not; 0 when (ax-a1) >= (bx+b2), when
 * (ax+a2) <= (bx-b1), when (ay-top) >= (by+bottom) or when (ay+bottom) <=
 * (by-top), in 16-bit sums and signed comparisons; else 1. Calls no C.
 * a RS1/RS2, b RS3/RS4; offsets as cs_entity_touch_asm.
 * RC10 a's pixel, RC12 a's low edge, RC14 a's high edge, RC16 b's pixel,
 * RC18 b's low edge, RC20 b's high edge. */
.section .text.cs_entity_overlap_asm,"axB",@progbits
.globl cs_entity_overlap_asm
cs_entity_overlap_asm:
  ldy #mos16(0x24)
  lda [__rc2],y
  lsr a
  ldy #mos16(0x22)
  lda [__rc2],y
  ror a
  sta __rc10
  ldy #mos16(0x3d)
  lda [__rc2],y
  and #mos16(255)
  beq 1f
  /* dir: low = x - left, high = x + right. */
  ldy #mos16(0x44)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc10
  sta __rc12
  ldy #mos16(0x46)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc10
  sta __rc14
  bra 2f
1:
  ldy #mos16(0x46)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc10
  sta __rc12
  ldy #mos16(0x44)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc10
  sta __rc14
2:
  ldy #mos16(0x24)
  lda [__rc6],y
  lsr a
  ldy #mos16(0x22)
  lda [__rc6],y
  ror a
  sta __rc16
  ldy #mos16(0x3d)
  lda [__rc6],y
  and #mos16(255)
  beq 3f
  ldy #mos16(0x44)
  lda [__rc6],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc18
  ldy #mos16(0x46)
  lda [__rc6],y
  and #mos16(255)
  clc
  adc __rc16
  sta __rc20
  bra 4f
3:
  ldy #mos16(0x46)
  lda [__rc6],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc18
  ldy #mos16(0x44)
  lda [__rc6],y
  and #mos16(255)
  clc
  adc __rc16
  sta __rc20
4:
  /* Apart when a's low edge >= b's high edge or b's low edge >= a's high. */
  lda __rc12
  sec
  sbc __rc20
  bvc 5f
  eor #mos16(0x8000)
5:
  bpl .Leo_apart
  lda __rc18
  sec
  sbc __rc14
  bvc 6f
  eor #mos16(0x8000)
6:
  bpl .Leo_apart
  ldy #mos16(0x28)
  lda [__rc2],y
  lsr a
  ldy #mos16(0x26)
  lda [__rc2],y
  ror a
  sta __rc10
  ldy #mos16(0x45)
  lda [__rc2],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc10
  sta __rc12
  ldy #mos16(0x47)
  lda [__rc2],y
  and #mos16(255)
  clc
  adc __rc10
  sta __rc14
  ldy #mos16(0x28)
  lda [__rc6],y
  lsr a
  ldy #mos16(0x26)
  lda [__rc6],y
  ror a
  sta __rc16
  ldy #mos16(0x45)
  lda [__rc6],y
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc16
  sta __rc18
  ldy #mos16(0x47)
  lda [__rc6],y
  and #mos16(255)
  clc
  adc __rc16
  sta __rc20
  lda __rc12
  sec
  sbc __rc20
  bvc 7f
  eor #mos16(0x8000)
7:
  bpl .Leo_apart
  lda __rc18
  sec
  sbc __rc14
  bvc 8f
  eor #mos16(0x8000)
8:
  bpl .Leo_apart
  lda #mos16(1)
  rtl
.Leo_apart:
  lda #mos16(0)
  rtl

/* void cs_entity_clear_asm(Entity *e): 170 zero bytes at e (RS1/RS2).
 * DBR is the pointer's bank for 85 STZ abs,X (opcode $9E) word stores. */
.section .text.cs_entity_clear_asm,"axB",@progbits
.globl cs_entity_clear_asm
cs_entity_clear_asm:
  phb
  sep #32
  lda __rc4
  pha
  plb
  rep #32
  ldx __rc2
  .byte 0x9e,0,0
  .byte 0x9e,2,0
  .byte 0x9e,4,0
  .byte 0x9e,6,0
  .byte 0x9e,8,0
  .byte 0x9e,10,0
  .byte 0x9e,12,0
  .byte 0x9e,14,0
  .byte 0x9e,16,0
  .byte 0x9e,18,0
  .byte 0x9e,20,0
  .byte 0x9e,22,0
  .byte 0x9e,24,0
  .byte 0x9e,26,0
  .byte 0x9e,28,0
  .byte 0x9e,30,0
  .byte 0x9e,32,0
  .byte 0x9e,34,0
  .byte 0x9e,36,0
  .byte 0x9e,38,0
  .byte 0x9e,40,0
  .byte 0x9e,42,0
  .byte 0x9e,44,0
  .byte 0x9e,46,0
  .byte 0x9e,48,0
  .byte 0x9e,50,0
  .byte 0x9e,52,0
  .byte 0x9e,54,0
  .byte 0x9e,56,0
  .byte 0x9e,58,0
  .byte 0x9e,60,0
  .byte 0x9e,62,0
  .byte 0x9e,64,0
  .byte 0x9e,66,0
  .byte 0x9e,68,0
  .byte 0x9e,70,0
  .byte 0x9e,72,0
  .byte 0x9e,74,0
  .byte 0x9e,76,0
  .byte 0x9e,78,0
  .byte 0x9e,80,0
  .byte 0x9e,82,0
  .byte 0x9e,84,0
  .byte 0x9e,86,0
  .byte 0x9e,88,0
  .byte 0x9e,90,0
  .byte 0x9e,92,0
  .byte 0x9e,94,0
  .byte 0x9e,96,0
  .byte 0x9e,98,0
  .byte 0x9e,100,0
  .byte 0x9e,102,0
  .byte 0x9e,104,0
  .byte 0x9e,106,0
  .byte 0x9e,108,0
  .byte 0x9e,110,0
  .byte 0x9e,112,0
  .byte 0x9e,114,0
  .byte 0x9e,116,0
  .byte 0x9e,118,0
  .byte 0x9e,120,0
  .byte 0x9e,122,0
  .byte 0x9e,124,0
  .byte 0x9e,126,0
  .byte 0x9e,128,0
  .byte 0x9e,130,0
  .byte 0x9e,132,0
  .byte 0x9e,134,0
  .byte 0x9e,136,0
  .byte 0x9e,138,0
  .byte 0x9e,140,0
  .byte 0x9e,142,0
  .byte 0x9e,144,0
  .byte 0x9e,146,0
  .byte 0x9e,148,0
  .byte 0x9e,150,0
  .byte 0x9e,152,0
  .byte 0x9e,154,0
  .byte 0x9e,156,0
  .byte 0x9e,158,0
  .byte 0x9e,160,0
  .byte 0x9e,162,0
  .byte 0x9e,164,0
  .byte 0x9e,166,0
  .byte 0x9e,168,0
  plb
  rtl

/* void ai_water_droplet(Entity *e)  (src/ai/basic.c keeps the C) */
.section .text.ai_water_droplet,"axB",@progbits
.globl ai_water_droplet
ai_water_droplet:
  ldx __rc2
  lda mos_dbr7e16_word(stagePXA)
  sta __rc8
  lda mos_dbr7e16_word(stagePXA+2)
  sta __rc10
  droplet_ai __rc8,.Lwd_done
  ldx __rc2
  lda #mos16(999)
  sta ENTITY+27,x
.Lwd_done:
  rtl

/* uint8_t cs_ironh_fishy_asm(Entity *e): ai_ironh_fishy (src/ai/ironhead.c) for
 * a fish that is under way (state 10) or a puffer (state 20) with nothing
 * above or below it to bounce off. Returns 0, having changed nothing the C
 * does not set again, for any other. */
.section .text.cs_ironh_fishy_asm,"axB",@progbits
.globl cs_ironh_fishy_asm
cs_ironh_fishy_asm:
  ldx __rc2
  lda ENTITY+27,x                /* state */
  cmp #mos16(10)
  beq 2f
  cmp #mos16(20)
  bne .Lif_far_c
  lda ENTITY+84,x                /* animtime 0 or 1 */
  and #mos16(0xfe)
  bne .Lif_far_c
  bra 1f
2:
  lda ENTITY+84,x                /* animtime 0 to 5 */
  and #mos16(255)
  cmp #mos16(6)
  bcc 1f
.Lif_far_c:
  lda #mos16(0)
  rtl
1:
  /* The next position, 32-bit. */
  ldy #mos16(0)
  lda ENTITY+57,x                /* x_speed */
  bpl 1f
  dey
1:
  sty __rc10
  clc
  adc ENTITY+33,x
  sta ENTITY+41,x
  lda ENTITY+35,x
  adc __rc10
  sta ENTITY+43,x
  ldy #mos16(0)
  lda ENTITY+59,x                /* y_speed */
  bpl 1f
  dey
1:
  sty __rc10
  clc
  adc ENTITY+37,x
  sta ENTITY+45,x
  lda ENTITY+39,x
  adc __rc10
  sta ENTITY+47,x
  lda ENTITY+59,x
  beq .Lif_free
  bmi .Lif_up
  jsl cs_floor_clear_asm
  bra .Lif_checked
.Lif_up:
  jsl cs_ceiling_clear_asm
.Lif_checked:
  and #mos16(255)
  bne .Lnearh3207_0_1387
  brl .Lif_c
.Lnearh3207_0_1387:
.Lif_free:
  ldx __rc2
  lda ENTITY+27,x                /* the checks used every scratch register */
  cmp #mos16(20)
  sep #32
  beq 4f
  /* Frames 0 and 1, three updates each; a puffer once it has turned left. */
  lda ENTITY+84,x
  beq 1f
  cmp #3
  bne 2f
  lda #1
1:
  sta ENTITY+82,x
  lda ENTITY+84,x
2:
  inc a
  cmp #6
  bcc 3f
  lda #0
3:
  sta ENTITY+84,x
  lda ENTITY+58,x                /* x_speed */
  bpl 5f
  lda #3
  sta ENTITY+14,x                /* attack */
  lda #0
  sta ENTITY+84,x
  rep #32
  lda #mos16(20)
  sta ENTITY+27,x
  bra 5f
4:
  /* Frames 2 and 3 in turn. */
  lda ENTITY+84,x
  ora #2
  sta ENTITY+82,x
  eor #3
  sta ENTITY+84,x
5:
  rep #32
  lda ENTITY+45,x
  sta ENTITY+37,x
  lda ENTITY+47,x
  sta ENTITY+39,x
  lda ENTITY+41,x
  sta ENTITY+33,x
  lda ENTITY+43,x
  sta ENTITY+35,x
  lda ENTITY+57,x
  sec
  sbc #mos16(12)
  sta ENTITY+57,x
  bpl .Lif_done
  /* Gone when half a screen left of the camera: x - camera.x + 0x10000 < 0. */
  lda ENTITY+33,x
  cmp mos_dbr7e16_word(camera)
  lda ENTITY+35,x
  sbc mos_dbr7e16_word(camera+2)
  inc a
  bpl .Lif_done
  lda #mos16(999)
  sta ENTITY+27,x
.Lif_done:
  lda #mos16(1)
  rtl
.Lif_c:
  lda #mos16(0)
  rtl

/* uint8_t cs_ironh_brick_asm(Entity *e): the flight of ai_ironh_brick once it
 * is set up (state not 0). Returns 0 before that. */
.section .text.cs_ironh_brick_asm,"axB",@progbits
.globl cs_ironh_brick_asm
cs_ironh_brick_asm:
  ldx __rc2
  lda ENTITY+27,x                /* state */
  bne 1f
  rtl
1:
  /* Turn at pixel 16 going up, with the lower edge at 239 going down. */
  lda ENTITY+59,x                /* y_speed */
  beq .Lib_turned
  bpl .Lib_down
  lda #mos16(16*512)
  cmp ENTITY+37,x
  lda #mos16(0)
  sbc ENTITY+39,x
  bvc 1f
  eor #mos16(0x8000)
1:
  bpl .Lib_turn                  /* y <= 16 pixels */
  bra .Lib_turned
.Lib_down:
  lda ENTITY+71,x                /* hit_box.bottom */
  and #mos16(255)
  xba
  asl a
  clc
  adc ENTITY+37,x
  tay
  lda ENTITY+39,x
  adc #mos16(0)
  cpy #mos16((239*512)&0xffff)
  sbc #mos16((239*512)>>16)
  bmi .Lib_turned
.Lib_turn:
  lda ENTITY+59,x
  eor #mos16(0xffff)
  inc a
  sta ENTITY+59,x
.Lib_turned:
  /* Off the stage: going left beyond -0x2000, or right of its edge. */
  lda ENTITY+57,x                /* x_speed */
  bpl .Lib_right_edge
  lda ENTITY+33,x
  cmp #mos16(0xe000)
  lda ENTITY+35,x
  sbc #mos16(0xffff)
  bmi .Lib_gone
.Lib_right_edge:
  lda mos_dbr7e16_word(stageWidth)
  /* width * 16 * 512 = width << 13 */
  lsr a
  lsr a
  lsr a
  sta __rc12
  lda mos_dbr7e16_word(stageWidth)
  and #mos16(7)
  xba
  asl a
  asl a
  asl a
  asl a
  asl a
  cmp ENTITY+33,x
  lda __rc12
  sbc ENTITY+35,x
  bpl .Lib_move                  /* x <= edge */
.Lib_gone:
  lda #mos16(999)
  sta ENTITY+27,x
.Lib_move:
  ldy #mos16(0)
  lda ENTITY+57,x
  bpl 1f
  dey
1:
  sty __rc10
  clc
  adc ENTITY+33,x
  sta ENTITY+33,x
  lda ENTITY+35,x
  adc __rc10
  sta ENTITY+35,x
  ldy #mos16(0)
  lda ENTITY+59,x
  bpl 1f
  dey
1:
  sty __rc10
  clc
  adc ENTITY+37,x
  sta ENTITY+37,x
  lda ENTITY+39,x
  adc __rc10
  sta ENTITY+39,x
  /* The small brick keeps its raw sprite position too. */
  lda ENTITY+82,x
  and #mos16(255)
  cmp #mos16(255)
  bne .Lib_done
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  sta __rc12
  lda ENTITY+34,x
  cmp #mos16(0x8000)
  ror a
  clc
  adc #mos16(0x80)
  sec
  sbc mos_dbr7e16_word(camera+24)
  sec
  sbc __rc12
  sta ENTITY+98,x
  lda ENTITY+73,x
  and #mos16(255)
  sta __rc12
  lda ENTITY+38,x
  cmp #mos16(0x8000)
  ror a
  clc
  adc #mos16(0x80)
  sec
  sbc mos_dbr7e16_word(camera+26)
  sec
  sbc __rc12
  sta ENTITY+90,x
.Lib_done:
  lda #mos16(1)
  rtl

/* uint16_t cs_entity_seek_id_asm(const Entity *e,uint16_t id)
 * and the same for event and type (src/entity.c): the first entity of the list
 * from e on with that number, as its address in the pool's bank, or 0. */
.macro ENTITY_SEEK name,offset
.section .text.\name,"axB",@progbits
.globl \name
\name:
  sta __rc6
  lda __rc2
  bra 2f
1:
  lda ENTITY+\offset,x
  cmp __rc6
  beq 3f
  lda ENTITY,x                   /* next */
2:
  tax
  bne 1b
3:
  txa
  rtl
.endm
  ENTITY_SEEK cs_entity_seek_id_asm,20
  ENTITY_SEEK cs_entity_seek_event_asm,22
  ENTITY_SEEK cs_entity_seek_type_asm,24

/* uint16_t cs_entity_seek_near_asm(const Entity *e,uint16_t left,uint16_t top)
 * The first entity from e on that may be inside the camera's cutoff rectangle,
 * or 0. Positions are compared by their bits 8..23, which cover every stage:
 * one step too generous, so the caller tests the entity it gets exactly. */
.section .text.cs_entity_seek_near_asm,"axB",@progbits
.globl cs_entity_seek_near_asm
cs_entity_seek_near_asm:
  sta __rc6
  stx __rc8
  lda __rc2
  bra .Lsn_test
.Lsn_near:
  lda ENTITY+38,x                /* y */
  sec
  sbc __rc8
  cmp #mos16(0x302)
  bcc .Lsn_done
.Lsn_next:
  lda ENTITY,x                   /* next */
.Lsn_test:
  tax
  beq .Lsn_done
  lda ENTITY+34,x                /* x */
  sec
  sbc __rc6
  cmp #mos16(0x342)
  bcs .Lsn_next
  bra .Lsn_near
.Lsn_done:
  txa
  rtl

/* void cs_bullets_place_asm(void)
 * For the bullets of active_bullets_idx: their place on the screen, and in
 * cs_bullet_bounds the world pixels all of them cover (left, right, top,
 * bottom; empty without a bullet).
 * RC2 position, RC4 one side, RC6..RC12 the bounds, RC14 index*2, RC16 its end. */
.macro BULLET_AXIS position,near,far,screen,camera,low,high
  lda mos_dbr7e16_word(playerBullet+\position+3),x
  lsr a
  lda mos_dbr7e16_word(playerBullet+\position+1),x
  ror a
  sta __rc2
  sec
  sbc mos_dbr7e16_word(\camera)
  sta mos_dbr7e16_word(\screen),y
  lda mos_dbr7e16_word(playerBullet+\near),x
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc2
  sta __rc4
  sec
  sbc \low
  bpl 2f
  lda __rc4
  sta \low
2:
  lda mos_dbr7e16_word(playerBullet+\far),x
  and #mos16(255)
  clc
  adc __rc2
  sta __rc4
  sec
  sbc \high
  bmi 3f
  lda __rc4
  sta \high
3:
.endm
.section .text.cs_bullets_place_asm,"axB",@progbits
.globl cs_bullets_place_asm
cs_bullets_place_asm:
  lda #mos16(0x3fff)
  sta __rc6
  sta __rc10
  lda #mos16(0xc000)
  sta __rc8
  sta __rc12
  stz __rc14
  lda mos_dbr7e16_word(active_bullet_count)
  and #mos16(255)
  asl a
  sta __rc16
  bne 1f
  brl 4f
1:
  lda __rc14
  tay
  lsr a
  tax
  lda mos_dbr7e16_word(active_bullets_idx),x
  and #mos16(255)
  asl a
  tax
  lda mos24(.Lbullet_offsets),x
  tax
  BULLET_AXIS 34,10,12,active_bullet_x,cam_x_int,__rc6,__rc8
  BULLET_AXIS 38,11,13,active_bullet_y,cam_y_int,__rc10,__rc12
  iny
  iny
  sty __rc14
  cpy __rc16
  bcs 4f
  brl 1b
4:
  lda __rc6
  sta mos_dbr7e16_word(cs_bullet_bounds)
  lda __rc8
  sta mos_dbr7e16_word(cs_bullet_bounds+2)
  lda __rc10
  sta mos_dbr7e16_word(cs_bullet_bounds+4)
  lda __rc12
  sta mos_dbr7e16_word(cs_bullet_bounds+6)
  rtl
.Lbullet_offsets:                /* sizeof(Bullet) apart */
  .set at, 0
  .rept 10
  .2byte at*70
  .set at, at+1
  .endr

/* void cs_obj_copy_large_asm(uint16_t to,const uint8_t *from)
 * void cs_obj_copy_small_asm(uint16_t to,const uint8_t *from)
 * (src/native_obj_cache.c) Sprite art to bank $7E: 64 bytes to `to` and the
 * next 64 to `to`+512, or 32 bytes. The art is aligned to its size, so it
 * never crosses a bank. A to, RC2..RC4 from. */
.macro COPY_ART from,to,words
  .set at, 0
  .rept \words
  lda mos16(\from+at),y
  sta mos24(0x7e0000+\to+at),x
  .set at, at+2
  .endr
.endm
.macro ART_BANK
  tax
  ldy __rc2
  phb
  sep #0x20
  lda __rc4
  pha
  plb
  rep #0x20
.endm
.section .text.cs_obj_copy_large_asm,"axB",@progbits
.globl cs_obj_copy_large_asm
cs_obj_copy_large_asm:
  ART_BANK
  COPY_ART 0,0,32
  COPY_ART 64,512,32
  plb
  rtl
.section .text.cs_obj_copy_small_asm,"axB",@progbits
.globl cs_obj_copy_small_asm
cs_obj_copy_small_asm:
  ART_BANK
  COPY_ART 0,0,16
  plb
  rtl

/* void cs_fade_rows_asm(void), void cs_fade_columns_asm(void)
 * cs_fade_blocks_asm without a dialogue window, for a wipe that moves up or
 * down (every block of a row is the same, col[] is 0) or sideways (every block
 * of a column, rows[] is 0). RC6 2y or 2x. */
.macro FADE_TILE activation
  lda mos_dbr7e16_word(cs_fade_table+92)
  sec
  sbc mos_dbr7e16_word(cs_fade_table+\activation),y
  beq 1f
  bmi 1f
  cmp #mos16(16)
  bcc 3f
  lda mos_dbr7e16_word(cs_fade_table+98)
  beq 7f
  brl 5f
7:
  lda #mos16(15)
  bra 3f
1:
  lda mos_dbr7e16_word(cs_fade_table+98)
  beq 8f
  brl 5f
8:
  lda #mos16(0)
3:
  asl a
  tay
  lda mos_dbr7e16_word(cs_fade_table+60),y
.endm
.macro FADE_FILL first,step,count
  .set at, \first
  .rept \count
  sta mos_dbr7e16_word(scr_txt_font_map+at),x
  .set at, at+\step
  .endr
.endm
.section .text.cs_fade_rows_asm,"axB",@progbits
.globl cs_fade_rows_asm
cs_fade_rows_asm:
  ldx #mos16(0)
  ldy #mos16(0)
4:
  sty __rc6
  FADE_TILE 32
  FADE_FILL 0,4,16
  inc a
  FADE_FILL 2,4,16
  inc a
  FADE_FILL 64,4,16
  inc a
  FADE_FILL 66,4,16
5:
  txa
  clc
  adc #mos16(128)
  tax
  ldy __rc6
  iny
  iny
  cpy #mos16(28)
  bcs 6f
  brl 4b
6:
  rtl
.section .text.cs_fade_columns_asm,"axB",@progbits
.globl cs_fade_columns_asm
cs_fade_columns_asm:
  ldx #mos16(0)
  ldy #mos16(0)
4:
  sty __rc6
  FADE_TILE 0
  FADE_FILL 0,128,14
  inc a
  FADE_FILL 2,128,14
  inc a
  FADE_FILL 64,128,14
  inc a
  FADE_FILL 66,128,14
5:
  inx
  inx
  inx
  inx
  ldy __rc6
  iny
  iny
  cpy #mos16(32)
  bcs 6f
  brl 4b
6:
  rtl
