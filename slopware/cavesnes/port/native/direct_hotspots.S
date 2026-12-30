/* Direct sprite placement (--asm-hotspots and --asm-gameplay builds).
 *
 * A submitted sprite is recorded as a draw job, as in the C renderer, and its
 * visible parts go at once to a staging copy of OAM in priority order. When
 * nothing speaks against it, cs_native_sprite_prepare only copies the staging
 * table to the OAM buffer. Otherwise cs_direct_open is cleared and the C
 * renderer builds the scene from the jobs (src/native_sprite_direct.c).
 *
 * The staging tables lie over scene[], which only the C renderer uses:
 *   STAGE        x, y, tile, attributes of each object, as in OAM
 *   STAGE_HIGH   a word per object: bit 0 x negative, bit 1 16x16, from bit 7
 *                its sprite (0: a fixed object, which has its palette);
 *                the next word is the block of an object without art
 *   STAGE_WANTED offsets of the objects without art
 * and the starts of the jobs' objects, kept while scanlines overflow, over
 * groups[].
 *
 * Native contract: JSL/RTL, M=X=16 on entry and return, D=0, DBR=$7E.
 * __rc22..__rc31 are callee-saved and not used. No routine here calls C.
 * _Static_assert in src/native_sprite_direct.c pins every structure offset. */
.zeropage __rc2
.zeropage __rc3
.zeropage __rc4
.zeropage __rc5
.zeropage __rc6
.zeropage __rc8
.zeropage __rc10
.zeropage __rc12
.zeropage __rc14
.zeropage __rc16
.zeropage __rc18
.zeropage __rc20

.set STAGE, scene
.set STAGE_HIGH, scene+512
.set STAGE_WANTED, scene+1024
.set STARTS, groups              /* first staged object of each job */
.set REPEAT, groups+256          /* the same as a byte, for REPEATABLE jobs */
.set REPEATABLE, 0x40            /* beside the group mark, see .Lentity_repeat */
.set ENTITY, 0x7f0000            /* bank of the entity pool */

/* DrawJob */
.set JOB_SPRITE, 0
.set JOB_FRAME, 2
.set JOB_KEY, 4
.set JOB_X, 6
.set JOB_Y, 8
.set JOB_FLIP, 10                /* flip, width */
.set JOB_WIDTH, 11               /* width, height */
.set JOB_HEIGHT, 12              /* height, group mark */
.set JOB_SIZE, 14

.section .text.cs_direct,"axB",@progbits

/* An actor by its type and frame. JOB_KEY remembers them (bit 15, frame below
 * 64 in bits 9..14, type in bits 0..8): the same actor in the same place of
 * the list needs no table lookup. When the art is one object and the actor
 * drawn before was the same kind (droplets, bricks, shots), cs_direct_memo has
 * everything but the position. */
.set BRICK, 271                  /* OBJ_IRONH_BRICK */
.set MEMO_KEY, cs_direct_memo
.set MEMO_SPRITE, cs_direct_memo+2
.set MEMO_FRAME, cs_direct_memo+4
.set MEMO_FLIP, cs_direct_memo+6         /* job flip, width */
.set MEMO_HEIGHT, cs_direct_memo+8       /* job height, group mark */
.set MEMO_MAX_X, cs_direct_memo+10       /* wholly visible below these */
.set MEMO_MAX_Y, cs_direct_memo+12
.set MEMO_OFFSET, cs_direct_memo+14      /* of the object, x | y<<8 */
.set MEMO_OBJECT, cs_direct_memo+16      /* tile and attributes */
.set MEMO_HIGH, cs_direct_memo+18
.set MEMO_TILES, cs_direct_memo+20
.set MEMO_NEXT, cs_direct_memo+22        /* the key drawn last */
.set MEMO_OFF_X, cs_direct_memo+24       /* off screen from 256 (224) to here */
.set MEMO_OFF_Y, cs_direct_memo+26

.Lentity_c8:
  rep #32
.Lentity_c:
  lda #mos16(ENTITY>>16)
  sta __rc4
  lda __rc6
  ldx __rc8
  jsl cs_native_sprite_entity_c
  rtl
/* void cs_native_sprite_entity(const Entity *e,int16_t x,int16_t y)
 * e RS1/RS2, x A, y X. */
.globl cs_native_sprite_entity
cs_native_sprite_entity:
  sta __rc6
  stx __rc8
  ldx __rc2
  /* continues in cs_direct_actor */

/* cs_direct_actor: entity X, screen position RC6, RC8. */
.globl cs_direct_actor
cs_direct_actor:
  ldy mos_dbr7e16_word(cs_direct_job)
  lda ENTITY+82,x                /* frame */
  and #mos16(255)
  cmp #mos16(64)
  bcc .Lneari8848_0_92
  brl .Lentity_checked_lookup
.Lneari8848_0_92:
  xba
  asl a
  ora ENTITY+24,x                /* type */
  ora #mos16(0x8000)
  cmp mos_dbr7e16_word(MEMO_KEY)
  beq .Lneari8848_0_98
  brl .Lentity_other
.Lneari8848_0_98:
  /* A change of priority or a new scene empties the memo. */
  sta __rc10
  lda ENTITY+96,x                /* vertical flip an AI sets */
  and #mos16(0x1000)
  beq .Lneari8848_0_103
  brl .Lentity_same_job
.Lneari8848_0_103:
  lda ENTITY+61,x                /* dir */
  lsr a
  bcc .Lneari8848_0_106
  brl .Lentity_same_job
.Lneari8848_0_106:
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc6
  cmp mos_dbr7e16_word(MEMO_MAX_X)
  bcc .Lneard9153_0_126
  brl .Lentity_side
.Lneard9153_0_126:
  sta __rc12
  lda ENTITY+73,x                /* display_box.top */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  cmp mos_dbr7e16_word(MEMO_MAX_Y)
  bcc .Lneard9153_0_134
  brl .Lentity_below
.Lneard9153_0_134:
  cpy #mos16(128*JOB_SIZE)
  bcc .Lneard9153_0_136
  brl .Lentity_same_job
.Lneard9153_0_136:
/* Another of the memo's kind, wholly visible: x RC12, y A, job Y, key RC10. */
.globl cs_direct_same_kind
cs_direct_same_kind:
  sta mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora __rc12
  clc
  adc mos_dbr7e16_word(MEMO_OFFSET)
  sta __rc14
  lda __rc12
  sta mos_dbr7e16_word(jobs+JOB_X),y
  lda mos_dbr7e16_word(MEMO_FLIP)
  sta mos_dbr7e16_word(jobs+JOB_FLIP),y
  lda mos_dbr7e16_word(MEMO_HEIGHT)
  sta mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  lda __rc10
  cmp mos_dbr7e16_word(jobs+JOB_KEY),y
  beq 1f
  sta mos_dbr7e16_word(jobs+JOB_KEY),y
  lda mos_dbr7e16_word(MEMO_SPRITE)
  sta mos_dbr7e16_word(jobs+JOB_SPRITE),y
  lda mos_dbr7e16_word(MEMO_FRAME)
  sta mos_dbr7e16_word(jobs+JOB_FRAME),y
1:
  inc mos_dbr7e16_word(job_count)
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  ldy mos_dbr7e16_word(cs_direct_next)
  cpy #mos16(512)
  bcs .Lentity_full
  lda __rc14
  sta mos_dbr7e16_word(STAGE),y
  lda mos_dbr7e16_word(MEMO_OBJECT)
  sta mos_dbr7e16_word(STAGE+2),y
  lda mos_dbr7e16_word(MEMO_HIGH)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  tya
  adc #mos16(4)
  sta mos_dbr7e16_word(cs_direct_next)
  lda mos_dbr7e16_word(cs_direct_tiles)
  adc mos_dbr7e16_word(MEMO_TILES)
  sta mos_dbr7e16_word(cs_direct_tiles)
  rtl
.Lentity_full:
  sep #32
  stz mos_dbr7e16(cs_direct_open)
  rep #32
  stz mos_dbr7e16_word(MEMO_KEY)
  rtl

/* Partly visible, or off screen: then there is no job. */
.Lentity_side:
  cmp #mos16(256)
  bcc .Lentity_same_job
  cmp mos_dbr7e16_word(MEMO_OFF_X)
  bcs .Lentity_same_job
  rtl
.Lentity_below:
  cmp #mos16(224)
  bcc .Lentity_same_job
  cmp mos_dbr7e16_word(MEMO_OFF_Y)
  bcs .Lentity_same_job
  rtl
.Lentity_checked_lookup:
  lda #mos16(0)
.Lentity_other:
  sta __rc10
.Lentity_same_job:
  stx __rc2
  sep #32
  /* While the finished scene waits for its VBlank nothing is collected. */
  lda mos_dbr7e16(cs_native_sprite_phase)
  beq .Lentity_collect
  rep #32
  rtl
.Lentity_collect:
  lda mos_dbr7e16(cs_credits_infirmary)
  beq .Lneari8848_0_182
  brl .Lentity_c8
.Lneari8848_0_182:
  rep #32
  cpy #mos16(128*JOB_SIZE)
  bcc .Lneari8848_0_185
  brl .Lentity_c
.Lneari8848_0_185:
  lda __rc10
  beq .Lentity_go_lookup
  cmp mos_dbr7e16_word(jobs+JOB_KEY),y
  beq 1f
.Lentity_go_lookup:
.Lrepeat_not_x:
.Lrepeat_not:
  brl .Lentity_kind
1:
/* This slot had the same actor in the last scene. If its objects were staged
 * from this very place on, whole, and with the same flip, they are still there
 * with the right art and colors, and only move by what the actor moved.
 * RC12 x, RC14 y, RC16 the distance, both ways in one word. */
.Lentity_repeat:
  ldx mos_dbr7e16_word(job_count)
  cpx mos_dbr7e16_word(cs_direct_repeat_jobs)
  bcs .Lrepeat_not_x
  lda mos_dbr7e16(REPEAT),x
  and #mos16(255)
  asl a
  asl a
  cmp mos_dbr7e16_word(cs_direct_next)
  bne .Lrepeat_not_x
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  xba
  and #mos16(REPEATABLE+3)
  sta __rc12
  lda mos_dbr7e16(priority2)
  and #mos16(255)
  ora #mos16(REPEATABLE)
  cmp __rc12
  bne .Lrepeat_not
  lda mos_dbr7e16(priority2)
  eor mos_dbr7e16(cs_direct_level)
  and #mos16(255)
  bne .Lrepeat_not
  lda mos_dbr7e16(cs_direct_open)
  and #mos16(255)
  beq .Lrepeat_not
  ldx __rc2
  lda ENTITY+96,x                /* vertical flip */
  and #mos16(0x1000)
  bne .Lrepeat_not
  lda mos_dbr7e16_word(jobs+JOB_FLIP),y
  sta __rc16
  xba
  and #mos16(255)
  sta __rc14                     /* width */
  lda ENTITY+61,x                /* dir */
  eor __rc16
  lsr a
  bcs .Lrepeat_not
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  sta __rc12
  lda __rc16
  lsr a
  bcs 1f
  lda __rc6
  sec
  sbc __rc12
  bmi .Lrepeat_not
  bra 2f
1:
  lda __rc6
  clc
  adc __rc12
  sec
  sbc __rc14
  bpl .Lneare4794_0_300
  brl .Lrepeat_not
.Lneare4794_0_300:
  cmp #mos16(8)                  /* as for .Lplace_mirrored */
  bcs .Lneare4794_0_302
  brl .Lrepeat_not
.Lneare4794_0_302:
2:
  sta __rc12
  clc
  adc __rc14
  cmp #mos16(257)
  bcc .Lneare4794_0_308
  brl .Lrepeat_not
.Lneare4794_0_308:
  lda ENTITY+73,x                /* display_box.top */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  bpl .Lneare4794_0_314
  brl .Lrepeat_not
.Lneare4794_0_314:
  sta __rc14
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  and #mos16(255)
  clc
  adc __rc14
  cmp #mos16(225)
  bcc .Lneare4794_0_321
  brl .Lrepeat_not
.Lneare4794_0_321:
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  cmp #mos16(1)
  bne 1f
  lda __rc10                     /* two of a kind: the memo is faster still */
  cmp mos_dbr7e16_word(MEMO_NEXT)
  bne .Lneare4794_0_332
  brl .Lrepeat_not_x
.Lneare4794_0_332:
  lda #mos16(1)
1:
  sta __rc4
  lda mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora mos_dbr7e16_word(jobs+JOB_X),y
  sta __rc16
  lda __rc14
  sta mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora __rc12
  sec
  sbc __rc16
  sta __rc16
  lda __rc12
  sta mos_dbr7e16_word(jobs+JOB_X),y
  lda mos24(cs_native_frames+3),x
  and #mos16(255)
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  lda mos_dbr7e16_word(cs_direct_starts_kept)
  beq 1f
  lda mos_dbr7e16_word(job_count)
  asl a
  tax
  lda mos_dbr7e16_word(cs_direct_next)
  sta mos_dbr7e16_word(STARTS),x
1:
  inc mos_dbr7e16_word(job_count)
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  lda __rc10
  sta mos_dbr7e16_word(MEMO_NEXT)
  ldx mos_dbr7e16_word(cs_direct_next)
  lda __rc16
  bne 1f
  asl __rc4
  asl __rc4
  txa
  clc
  adc __rc4
  sta mos_dbr7e16_word(cs_direct_next)
  rtl
1:
  lda mos_dbr7e16_word(STAGE),x
  clc
  adc __rc16
  sta mos_dbr7e16_word(STAGE),x
  inx
  inx
  inx
  inx
  dec __rc4
  bne 1b
  stx mos_dbr7e16_word(cs_direct_next)
  rtl
/* The kinds of actors placed lately, from this scene or earlier ones: 32
 * entries of 64 bytes in cs_modal_work, by type, frame and direction. An
 * entry has the staged objects of one that was wholly visible, less its
 * position and the tile numbers, so another one needs neither the art tables
 * nor its parts. cs_direct_kinds is 0 while the table must not be used;
 * changes of palettes or sheets empty it.
 * Entry X: fields as below, then each part's position, high word, block*2 and
 * attributes. A mirrored actor needs x >= 8, as for .Lplace_mirrored; its
 * key has bit 15 clear. One seen off the screen only has the limits. */
.set KIND_KEY, cs_modal_work
.set KIND_SPRITE, cs_modal_work+2
.set KIND_FRAME, cs_modal_work+4
.set KIND_FLIP, cs_modal_work+6          /* job flip, width */
.set KIND_HEIGHT, cs_modal_work+8        /* job height, group mark, REPEATABLE */
.set KIND_MIN_X, cs_modal_work+10        /* 0, mirrored 8 */
.set KIND_BACK, cs_modal_work+12         /* mirrored: width and that 8 */
.set KIND_MAX_X, cs_modal_work+14        /* wholly visible below, from KIND_MIN_X */
.set KIND_MAX_Y, cs_modal_work+16
.set KIND_TILES, cs_modal_work+18
.set KIND_BYTES, cs_modal_work+20        /* 4 per part */
.set KIND_JOB_KEY, cs_modal_work+22
.set KIND_PARTS, cs_modal_work+24
.set KIND_MAX_PARTS, 5
.set KIND_LIMITS_ONLY, 0x8000            /* KIND_BYTES without parts */

/* Actor RC2, job Y, key RC10 or 0, screen position RC6, RC8.
 * RC12 x, RC14 y, RC16 the kind's key, then both in a word, RC18 the entry. */
.Lentity_kind:
  ldx __rc2
  stz mos_dbr7e16_word(cs_direct_kind_key)
  lda mos_dbr7e16(cs_direct_kinds)
  and #mos16(255)
  beq .Lkind_go_new
  lda ENTITY+96,x                /* vertical flip */
  and #mos16(0x1000)
  bne .Lkind_go_new
  lda __rc10
  bne 2f
  /* Ironhead's small bricks: frame 255, the art chosen by animtime. */
  lda ENTITY+24,x
  cmp #mos16(BRICK)
  bne .Lkind_go_new
  lda ENTITY+82,x
  and #mos16(255)
  cmp #mos16(255)
  bne .Lkind_go_new
  lda ENTITY+84,x
  and #mos16(3)
  ora #mos16(60)
  xba
  asl a
  ora #mos16(0x8000+BRICK)
  bra 2f
.Lkind_go_new:
  brl .Lkind_new
2:
  sta __rc16
  xba                            /* type and frame*2 choose the entry */
  clc
  adc __rc16
  sta __rc18
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  sta __rc12
  lda ENTITY+61,x                /* dir */
  lsr a
  lda __rc6
  bcs 3f
  sbc __rc12                     /* carry clear: one less */
  inc a
  bra 4f
3:
  clc
  adc __rc12
  sta __rc12
  lda __rc16
  and #mos16(0x7fff)
  sta __rc16
  lda __rc18
  adc #mos16(11)
  bra 5f
4:
  sta __rc12
  lda __rc18
5:
  and #mos16(31)
  xba
  lsr a
  lsr a
  sta __rc18
  lda ENTITY+73,x                /* display_box.top */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  sta __rc14
  ldx __rc18
  lda __rc16
  cmp mos24(KIND_KEY),x
  bne .Lkind_other
  lda __rc14
  cmp mos24(KIND_MAX_Y),x
  bcs .Lkind_y
  lda __rc12
  sec
  sbc mos24(KIND_BACK),x
  cmp mos24(KIND_MAX_X),x
  bcs .Lkind_x
  adc mos24(KIND_MIN_X),x
  sta __rc12
  lda mos_dbr7e16_word(cs_direct_next)
  adc mos24(KIND_BYTES),x
  cmp #mos16(513)
  bcs .Lkind_again
  sep #32
  lda mos_dbr7e16(cs_direct_level)
  cmp mos_dbr7e16(priority2)
  bne 1f
  lda mos_dbr7e16(cs_direct_open)
  bne .Lkind_place
1:
  rep #32
  brl .Lkind_new
.Lkind_y:
  /* Partly visible, or off screen: then there is no job. */
  cmp #mos16(224)
  bcc 1b
  sbc mos24(KIND_MAX_Y),x        /* 225 - height */
  cmp #mos16(0x10000-224)
  bcs 1b
  rtl
.Lkind_x:
  clc
  adc mos24(KIND_MIN_X),x
  cmp #mos16(256)
  bcc 1b
  sbc mos24(KIND_MIN_X),x
  sec
  sbc mos24(KIND_MAX_X),x        /* 257 - width - KIND_MIN_X */
  cmp #mos16(0x10000-256)
  bcs 1b
  rtl
.Lkind_again:
  lda __rc16
.Lkind_other:
  sta mos_dbr7e16_word(cs_direct_kind_key)
  stx mos_dbr7e16_word(cs_direct_kind_at)
  brl .Lkind_new
.Lkind_no_art:
  ply
  brl .Lkind_new
/* Stages part n of kind X (also RC18), position RC16, at Y + 4n. */
.macro KIND_PART n
  lda mos24(KIND_PARTS+8*\n),x
  clc
  adc __rc16
  sta mos_dbr7e16_word(STAGE+4*\n),y
  lda mos24(KIND_PARTS+8*\n+2),x
  sta mos_dbr7e16_word(STAGE_HIGH+4*\n),y
  lda mos24(KIND_PARTS+8*\n+4),x
  tax
  lda mos24(cs_obj_resident),x
  bne 1f
  brl .Lkind_no_art
1:
  dec a
  ldx __rc18
  ora mos24(KIND_PARTS+8*\n+6),x
  sta mos_dbr7e16_word(STAGE+4*\n+2),y
.endm
.Lkind_place:
  rep #32
  lda __rc14
  xba
  ora __rc12
  sta __rc16
  lda mos24(KIND_BYTES),x
  sta __rc4
  phy
  ldy mos_dbr7e16_word(cs_direct_next)
  /* Straight through the parts from the last to the first. */
  cmp #mos16(8)
  bcs 1f
  brl .Lkind_part1
1:
  bne 1f
  brl .Lkind_part2
1:
  cmp #mos16(16)
  bcc .Lkind_part3
  beq .Lkind_part4
  KIND_PART 4
.Lkind_part4:
  KIND_PART 3
.Lkind_part3:
  KIND_PART 2
.Lkind_part2:
  KIND_PART 1
.Lkind_part1:
  KIND_PART 0
  tya
  clc
  adc __rc4
  tay
  /* Every part has its art: now the job. */
  ldx mos_dbr7e16_word(job_count)
  lda mos_dbr7e16_word(cs_direct_next)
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
  lda mos_dbr7e16_word(cs_direct_next)
  sta mos_dbr7e16_word(STARTS),x
1:
  inc mos_dbr7e16_word(job_count)
  sty mos_dbr7e16_word(cs_direct_next)
  ply
  ldx __rc18
  lda __rc12
  sta mos_dbr7e16_word(jobs+JOB_X),y
  lda __rc14
  sta mos_dbr7e16_word(jobs+JOB_Y),y
  lda mos24(KIND_FLIP),x
  sta mos_dbr7e16_word(jobs+JOB_FLIP),y
  lda mos24(KIND_HEIGHT),x
  sta mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  lda __rc10
  beq 1f
  cmp mos_dbr7e16_word(jobs+JOB_KEY),y
  beq 2f
1:
  lda mos24(KIND_JOB_KEY),x
  sta mos_dbr7e16_word(jobs+JOB_KEY),y
  lda mos24(KIND_SPRITE),x
  sta mos_dbr7e16_word(jobs+JOB_SPRITE),y
  lda mos24(KIND_FRAME),x
  sta mos_dbr7e16_word(jobs+JOB_FRAME),y
2:
  lda mos24(KIND_TILES),x
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  /* As for .Lremember, but only when there is something to remember. */
  lda __rc10
  cmp #mos16(0x8000+73)
  beq 1f
  cmp mos_dbr7e16_word(MEMO_NEXT)
  beq 1f
  sta mos_dbr7e16_word(MEMO_NEXT)
  rtl
1:
  cmp mos_dbr7e16_word(MEMO_KEY)
  beq 2f
  sta mos_dbr7e16_word(MEMO_NEXT)
  lda mos24(KIND_BYTES),x
  cmp #mos16(4)
  bne 2f
  lda mos24(KIND_KEY),x
  bpl 2f                         /* mirrored */
  stz __rc18
  stz __rc20
  lda __rc10
  brl .Lremember
2:
  rtl
.Lkind_new:
  ldx __rc2
  lda __rc10
  beq 1f
  cmp mos_dbr7e16_word(jobs+JOB_KEY),y
  bne 1f
  brl .Lentity_recorded
1:
  brl .Lentity_lookup

/* Remember the actor just placed, job Y, wholly visible, its first object
 * RC4, as kind cs_direct_kind_key. Preserves X, Y, RC18, RC20. */
.Lrecord_not:
  ply
  plx
  rts
.Lkind_record:
  phx
  phy
  lda mos_dbr7e16_word(cs_direct_next)
  lsr a
  lsr a
  sec
  sbc __rc4
  sta __rc12
  dec a
  cmp #mos16(KIND_MAX_PARTS)
  bcs .Lrecord_not
  ldx mos_dbr7e16_word(jobs+JOB_SPRITE),y
  lda mos24(cs_direct_slots),x
  and #mos16(255)
  beq .Lrecord_not               /* its palette is not known yet */
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  cmp __rc12
  bne .Lrecord_not
  lda mos24(cs_native_frames),x
  sta __rc14
  asl a
  adc __rc14
  asl a
  sta __rc14
  lda mos24(cs_native_frames+3),x
  and #mos16(255)
  pha
  lda mos_dbr7e16_word(jobs+JOB_WIDTH),y
  jsr .Lkind_limits
  pla
  bcs .Lrecord_not
  sta mos24(KIND_TILES),x
  lda mos_dbr7e16_word(jobs+JOB_SPRITE),y
  sta mos24(KIND_SPRITE),x
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  sta mos24(KIND_FRAME),x
  lda mos_dbr7e16_word(jobs+JOB_KEY),y
  sta mos24(KIND_JOB_KEY),x
  lda mos_dbr7e16_word(jobs+JOB_FLIP),y
  sta mos24(KIND_FLIP),x
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  ora #mos16(REPEATABLE<<8)
  sta mos24(KIND_HEIGHT),x
  lda __rc12
  asl a
  asl a
  sta mos24(KIND_BYTES),x
  lda mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora mos_dbr7e16_word(jobs+JOB_X),y
  sta __rc16
  lda __rc4
  asl a
  asl a
  tay
.Lrecord_part:
  lda mos_dbr7e16_word(STAGE),y
  sec
  sbc __rc16
  sta mos24(KIND_PARTS),x
  lda mos_dbr7e16_word(STAGE_HIGH),y
  sta mos24(KIND_PARTS+2),x
  lda mos_dbr7e16_word(STAGE+2),y
  and #mos16(0xfe00)
  sta mos24(KIND_PARTS+6),x
  stx __rc2
  ldx __rc14
  lda mos24(cs_native_parts),x
  asl a
  ldx __rc2
  sta mos24(KIND_PARTS+4),x
  txa
  clc
  adc #mos16(8)
  tax
  lda __rc14
  adc #mos16(6)
  sta __rc14
  iny
  iny
  iny
  iny
  dec __rc12
  bne .Lrecord_part
  ply
  plx
  rts

/* The entry X=cs_direct_kind_at for an actor of size A (width, height), with
 * KIND_LIMITS_ONLY. Carry set: too big, nothing done. Changes A, X, RC2. */
.Lkind_limits:
  sta __rc2
  and #mos16(255)
  cmp #mos16(240)
  bcs 9f
  lda __rc2
  cmp #mos16(224<<8)
  bcs 9f
  ldx mos_dbr7e16_word(cs_direct_kind_at)
  xba
  and #mos16(255)
  eor #mos16(0xffff)
  adc #mos16(226)
  sta mos24(KIND_MAX_Y),x        /* 225 - height */
  lda #mos16(KIND_LIMITS_ONLY)
  sta mos24(KIND_BYTES),x
  lda __rc2
  and #mos16(255)
  sta __rc2
  lda mos_dbr7e16_word(cs_direct_kind_key)
  sta mos24(KIND_KEY),x
  bpl 1f
  lda #mos16(0)
  sta mos24(KIND_MIN_X),x
  sta mos24(KIND_BACK),x
  lda #mos16(257)
  bra 2f
1:
  lda #mos16(8)
  sta mos24(KIND_MIN_X),x
  clc
  adc __rc2
  sta mos24(KIND_BACK),x
  lda #mos16(249)
2:
  sec
  sbc __rc2
  sta mos24(KIND_MAX_X),x
  clc
9:
  rts

/* From .Lentity_lookup: off the screen, size RC20. RC12 is negative for art
 * the type and frame do not tell, but the small bricks' key does. */
.Lkind_off_screen:
  lda mos_dbr7e16_word(cs_direct_kind_key)
  beq 2f
  ldx __rc12
  bpl 1f
  and #mos16(511)
  cmp #mos16(BRICK)
  bne 2f
1:
  lda __rc20
  jsr .Lkind_limits
2:
  rtl

.Lentity_recorded:
  lda mos_dbr7e16_word(jobs+JOB_SPRITE),y
  sta __rc14
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  sta __rc16
.Lentity_known:
  lda mos_dbr7e16_word(jobs+JOB_WIDTH),y
  sta __rc12
  and #mos16(255)
  sta __rc10
  lda __rc12
  xba
  and #mos16(255)
  sta __rc12
  /* flip: direction, and the vertical flip an AI sets in the attributes */
  lda ENTITY+96,x
  and #mos16(0x1000)
  beq 1f
  lda #mos16(2)
1:
  sta __rc18
  lda ENTITY+73,x                /* display_box.top */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  sta __rc8
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  sta __rc4
  lda ENTITY+61,x                /* dir */
  lsr a
  bcs 2f
  lda __rc6
  sec
  sbc __rc4
  sta __rc6
  bra 3f
2:
  lda ENTITY+82,x                /* the small bricks (255) never flip */
  and #mos16(255)
  cmp #mos16(255)
  beq .Lentity_unflipped
  inc __rc18
.Lentity_unflipped:
  lda __rc6
  clc
  adc __rc4
  sec
  sbc __rc10
  sta __rc6
3:
  /* A group of its own at the actors' priority. */
  lda mos_dbr7e16(priority2)
  and #mos16(255)
  sep #32
  cmp mos_dbr7e16(cs_direct_level)
  beq 4f
  bcc 5f
  stz mos_dbr7e16(cs_direct_open)
  bra 4f
5:
  sta mos_dbr7e16(cs_direct_level)
4:
  ora #0x80
  sta mos_dbr7e16(cs_direct_mark)
  stz mos_dbr7e16(group_world)
  asl a
  asl a
  asl a
  asl a
  xba
  lda #0
  rep #32
  sta mos_dbr7e16_word(cs_direct_attributes)
  lda mos_dbr7e16_word(jobs+JOB_KEY),y
  phy
  pha
  lda mos_dbr7e16_word(cs_direct_next)
  pha
  jsr .Lplace
  pla
  lsr a
  lsr a
  sta __rc4                      /* number of its first staged object */
  plx
  ply
  /* Whole, staged, and to be known by its key: .Lentity_repeat may use it. */
  cpx #mos16(0x8000)
  bcs 1f
  /* A small brick has no such key, but is a kind. */
  lda mos_dbr7e16_word(cs_direct_kind_key)
  and #mos16(511)
  cmp #mos16(BRICK)
  bne 3f
1:
  cpy mos_dbr7e16_word(cs_direct_job)
  beq 3f
  lda __rc20
  bne 3f
  lda __rc18
  beq 2f
  cmp #mos16(1)
  bne 3f
  lda __rc6
  cmp #mos16(8)
  bcc 3f
2:
  lda mos_dbr7e16_word(cs_direct_open)
  and #mos16(255)
  beq 3f
  phx
  ldx mos_dbr7e16_word(job_count)
  sep #32
  lda __rc4
  sta mos_dbr7e16(REPEAT-1),x
  lda mos_dbr7e16(jobs+JOB_HEIGHT+1),y
  ora #REPEATABLE
  sta mos_dbr7e16(jobs+JOB_HEIGHT+1),y
  rep #32
  plx
  lda mos_dbr7e16_word(cs_direct_kind_key)
  beq 3f
  jsr .Lkind_record
3:
  txa
  /* The second of a kind in a row fills the memo. */
  cmp mos_dbr7e16_word(MEMO_NEXT)
  beq .Lremember
  sta mos_dbr7e16_word(MEMO_NEXT)
  cmp #mos16(0x8000+73)          /* water droplets come in crowds */
  beq .Lremember
  rtl
.Lremember:
  cpy mos_dbr7e16_word(cs_direct_job)
  beq 1f                         /* off screen: no job; keep the memo */
  stz mos_dbr7e16_word(MEMO_KEY)
  sta __rc10
  cmp #mos16(0x8000)             /* a key, not frame 64 or later */
  bcc 1f
  lda __rc18
  ora __rc20                     /* flipped or clipped */
  ora mos_dbr7e16_word(cs_direct_starts_kept)
  bne 1f
  lda mos_dbr7e16_word(cs_direct_open)
  and #mos16(255)
  bne 2f
1:
  rtl
2:
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  sta mos_dbr7e16_word(MEMO_FRAME)
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  cmp #mos16(1)
  beq .Lneard9153_0_328
  brl .Lremember_not
.Lneard9153_0_328:
  /* The object just placed, if it was visible and has its art. */
  lda mos24(cs_native_frames),x
  sta __rc12
  asl a
  adc __rc12
  asl a
  tax
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lremember_not
  ldx mos_dbr7e16_word(cs_direct_next)
  dex
  dex
  dex
  dex
  lda mos_dbr7e16_word(STAGE+2),x
  sta mos_dbr7e16_word(MEMO_OBJECT)
  lda mos_dbr7e16_word(STAGE_HIGH),x
  sta mos_dbr7e16_word(MEMO_HIGH)
  and #mos16(2)
  lsr a
  inc a
  sta mos_dbr7e16_word(MEMO_TILES)
  lda mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora mos_dbr7e16_word(jobs+JOB_X),y
  sta __rc12
  lda mos_dbr7e16_word(STAGE),x
  sec
  sbc __rc12
  sta mos_dbr7e16_word(MEMO_OFFSET)
  lda mos_dbr7e16_word(jobs+JOB_SPRITE),y
  sta mos_dbr7e16_word(MEMO_SPRITE)
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  and #mos16(0xffff-(REPEATABLE<<8))
  sta mos_dbr7e16_word(MEMO_HEIGHT)
  and #mos16(255)
  eor #mos16(0xffff)
  clc
  adc #mos16(226)                /* 225 - height */
  sta mos_dbr7e16_word(MEMO_MAX_Y)
  clc
  adc #mos16(0x10000-224)        /* 1 - height */
  sta mos_dbr7e16_word(MEMO_OFF_Y)
  lda mos_dbr7e16_word(jobs+JOB_FLIP),y
  sta mos_dbr7e16_word(MEMO_FLIP)
  xba
  and #mos16(255)
  eor #mos16(0xffff)
  clc
  adc #mos16(258)                /* 257 - width */
  sta mos_dbr7e16_word(MEMO_MAX_X)
  clc
  adc #mos16(0x10000-256)        /* 1 - width */
  sta mos_dbr7e16_word(MEMO_OFF_X)
  lda __rc10
  sta mos_dbr7e16_word(MEMO_KEY)
.Lremember_not:
  rtl

/* The art of an actor by its type and frame, as cs_native_npc_frame finds it. */
.Lentity_lookup:
  lda ENTITY+24,x
  cmp #mos16(409)
  bcc .Lnear0_161
  brl .Lentity_c
.Lnear0_161:
  sta __rc12
  lda ENTITY+82,x
  and #mos16(255)
  sta __rc14
  ldx __rc12
  lda mos24(cs_native_npc_visible),x
  and #mos16(255)
  bne 1f
  rtl
1:
  lda mos24(cs_native_npc_sheets),x
  and #mos16(255)
  cmp #mos16(92)
  bne .Lnear0_173
  brl .Lentity_c
.Lnear0_173:
  lda mos24(cs_native_entity_special),x
  and #mos16(255)
  beq .Lentity_plain
  cmp #mos16(1)
  bne 1f
  cpx #mos16(BRICK)
  beq .Lentity_brick
  brl .Lentity_c
.Lentity_brick:
  /* Ironhead's small bricks: frame 255, the art chosen by animtime. */
  lda __rc14
  cmp #mos16(255)
  bne .Lentity_plain
  ldx __rc2
  lda ENTITY+84,x                /* animtime */
  and #mos16(3)
  sta __rc14
  lda #mos16(0x8000)
  sta __rc12
  lda mos24(cs_native_brick_sprite)
  brl .Lentity_sprite
1:
  /* 2: only plain without NPC_OPTION2. Not to be recognized by type. */
  ldx __rc2
  lda ENTITY+18,x
  and #mos16(0x1000)
  beq 1f
  brl .Lentity_c
1:
  ldx __rc12
  lda #mos16(0x8000)
  sta __rc12                     /* gets the key 1, like frames above 63 */
.Lentity_plain:
  txa
  asl a
  tax
  lda mos24(cs_native_npc_sprites),x
  beq .Lentity_sheet
  cmp mos24(cs_native_boomflash_sprite)
  bne .Lnear0_183
  brl .Lentity_c
.Lnear0_183:
.Lentity_sprite:
  sta __rc10
  asl a
  asl a
  asl a
  tax
  lda mos24(cs_native_sprites+2),x
  and #mos16(255)
  cmp __rc14
  beq .Lentity_drop
  bcc .Lentity_drop
  lda mos24(cs_native_sprites),x
  clc
  adc __rc14
  bra .Lentity_found
.Lentity_drop:
  /* The job slot no longer describes one actor. */
  lda #mos16(0)
  sta mos_dbr7e16_word(jobs+JOB_KEY),y
  brl .Lentity_c
.Lentity_sheet:
  txa
  lsr a
  tax
  lda mos24(cs_native_npc_sheets),x
  and #mos16(255)
  cmp mos24(cs_native_sheet_count)
  bcs .Lentity_drop
  asl a
  asl a
  asl a
  tax
  lda mos_dbr7e16_word(cs_native_sheets),x
  beq .Lentity_drop
  cmp mos24(cs_native_boomflash_sprite)
  beq .Lentity_drop
  sta __rc10
  lda mos_dbr7e16_word(cs_native_sheets+2),x
  and #mos16(255)
  cmp __rc14
  beq .Lentity_drop
  bcc .Lentity_drop
  lda mos_dbr7e16_word(cs_native_sheets+4),x
  sta __rc16
  lda mos_dbr7e16_word(cs_native_sheets+6),x
  sta __rc18
  lda __rc10
  asl a
  asl a
  asl a
  tax
  phy
  lda __rc14
  asl a
  tay
  lda [__rc16],y
  ply
  clc
  adc mos24(cs_native_sprites),x
.Lentity_found:
  sta __rc16
  lda mos24(cs_native_sprites+4),x
  sta __rc20                     /* width, height */
  /* Off screen, by the box .Lplace would test: leave the slot as it is, or the
   * next actor could not repeat its objects. */
  ldx __rc2
  lda ENTITY+73,x                /* display_box.top */
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc8
  bmi 4f
  cmp #mos16(224)
  bcc 5f
  brl .Lkind_off_screen
4:
  sta __rc4
  lda __rc20
  xba
  and #mos16(255)
  clc
  adc __rc4
  beq 9f
  bmi 9f
5:
  lda ENTITY+72,x                /* display_box.left */
  and #mos16(255)
  sta __rc4
  lda ENTITY+61,x                /* dir */
  lsr a
  bcs 6f
  lda __rc6
  sec
  sbc __rc4
  bra 7f
6:
  lda __rc20
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  adc __rc6
  clc
  adc __rc4
7:
  bmi 7f
  cmp #mos16(256)
  bcc 8f
9:
  brl .Lkind_off_screen
7:
  sta __rc4
  lda __rc20
  and #mos16(255)
  clc
  adc __rc4
  beq 9b
  bmi 9b
8:
  lda __rc10
  sta mos_dbr7e16_word(jobs+JOB_SPRITE),y
  lda __rc16
  sta mos_dbr7e16_word(jobs+JOB_FRAME),y
  lda __rc20
  sta mos_dbr7e16_word(jobs+JOB_WIDTH),y
  lda __rc12
  bmi 3f
  lda __rc14
  cmp #mos16(64)
  bcc 1f
3:
  lda #mos16(1)
  bra 2f
1:
  xba
  asl a
  ora #mos16(0x8000)
  ora __rc12
2:
  sta mos_dbr7e16_word(jobs+JOB_KEY),y
  /* The slot may stay unused, if this actor is off screen: what is staged
   * belongs to the actor before it, not to this key. */
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  and #mos16(255)
  sta mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  lda __rc10
  sta __rc14
  ldx __rc2
  brl .Lentity_known

/* void cs_direct_effect(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t world)
 * sprite A, frame X, x Y, y RC2/3, world RC4: one sprite in a group of its own
 * at priority 3, below foreground water when world is set. */
.globl cs_direct_effect
cs_direct_effect:
  pha
  sep #32
  lda #3
  cmp mos_dbr7e16(cs_direct_level)
  beq 1f
  stz mos_dbr7e16(cs_direct_open)
1:
  lda #0x83
  sta mos_dbr7e16(cs_direct_mark)
  lda __rc4
  sta mos_dbr7e16(group_world)
  beq 2f
  lda mos_dbr7e16(water_foreground)
  beq 2f
  lda #0x20
  bra 3f
2:
  lda #0x30
3:
  xba
  lda #0
  stz __rc4
  stz __rc5
  stz __rc6
  rep #32
  sta mos_dbr7e16_word(cs_direct_attributes)
  pla
  /* continues in cs_direct_frame */

/* void cs_direct_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,
 *                      uint8_t flip,uint8_t width,uint8_t height)
 * sprite A, frame X, x Y, y RC2/3, flip RC4, width RC5, height RC6. A sprite
 * of the open group; the caller vouches for sprite and frame. Zero width and
 * height mean the sprite's own size. */
.globl cs_direct_frame
cs_direct_frame:
  sta __rc14
  stx __rc16
  sty __rc8
  sep #32
  lda mos_dbr7e16(cs_native_sprite_phase)
  beq 1f
  rep #32
  rtl
1:
  lda mos_dbr7e16(job_count)     /* 128 at most */
  bpl 1f
  lda #1
  sta mos_dbr7e16(group_failed)
  stz mos_dbr7e16(cs_direct_open)
  rep #32
  rtl
1:
  rep #32
  lda __rc6
  and #mos16(255)
  sta __rc12                     /* height */
  tyx
  lda __rc2
  sta __rc8                      /* y */
  stx __rc6                      /* x */
  lda __rc4
  and #mos16(255)
  sta __rc18                     /* flip */
  lda __rc4
  xba
  and #mos16(255)
  sta __rc10                     /* width */
  ldy mos_dbr7e16_word(cs_direct_job)
  lda __rc14
  sta mos_dbr7e16_word(jobs+JOB_SPRITE),y
  asl a
  asl a
  asl a
  tax
  lda __rc16
  sta mos_dbr7e16_word(jobs+JOB_FRAME),y
  lda #mos16(1)
  sta mos_dbr7e16_word(jobs+JOB_KEY),y
  lda __rc10
  bne 1f
  lda mos24(cs_native_sprites+4),x
  and #mos16(255)
  sta __rc10
1:
  lda __rc12
  bne 1f
  lda mos24(cs_native_sprites+5),x
  and #mos16(255)
  sta __rc12
1:
  jsr .Lplace
  rtl

/* One sprite after another of the same small art: puffs of smoke, the digits of
 * a damage number. Each frame is empty or one part as large as the sprite, at
 * its corner.
 *
 * SAME_SPRITE: sprite A, kept in RC14. RC18 gets its attributes, 0 when only
 * cs_direct_frame may draw it now; RC20 its bits in STAGE_HIGH. */
.macro SAME_SPRITE
  sta __rc14
  tax
  lda mos24(cs_direct_slots),x
  and #mos16(255)
  beq 2f
  xba
  ora mos_dbr7e16_word(cs_direct_attributes)
  tay
  lda mos_dbr7e16(cs_native_sprite_phase)
  and #mos16(255)
  bne 1f
  lda mos_dbr7e16(cs_direct_open)
  and #mos16(255)
  bne 3f
1:
  lda #mos16(0)
2:
  tay
3:
  sty __rc18
  txa                            /* sprite << 7 */
  lsr a
  xba
  bcc 4f
  ora #mos16(0x80)
4:
  sta __rc20
.endm

/* Places frame RC16 at RC6, RC8. RC12: height and group mark. Goes to other,
 * with nothing changed, when it is not wholly visible, its art is not there or
 * a table is full. Uses RC4. */
.macro PLACE_SAME size,world,other
  lda __rc18
  beq 9f
  lda __rc6
  cmp #mos16(257-\size)
  bcs 9f
  lda __rc8
  cmp #mos16(225-\size)
  bcs 9f
  ldy mos_dbr7e16_word(cs_direct_next)
  cpy #mos16(512)
  bcs 9f
  lda __rc16
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  beq 9f                         /* an empty picture */
  lda mos24(cs_native_frames),x
  sta __rc4
  asl a
  adc __rc4
  asl a
  tax                            /* part */
  lda mos24(cs_native_parts+4),x
  and #mos16(0xc000)
  eor __rc18
  sta __rc4
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  bne 8f
9:
  brl \other
8:
  dec a
  ora __rc4
  sta mos_dbr7e16_word(STAGE+2),y
  lda __rc8
  xba
  ora __rc6
  sta mos_dbr7e16_word(STAGE),y
  lda __rc20
  .if \size==16
  ora #mos16(2)
  .endif
  sta mos_dbr7e16_word(STAGE_HIGH),y
  lda mos_dbr7e16_word(cs_direct_starts_kept)
  beq 1f
  lda mos_dbr7e16(job_count)
  and #mos16(255)
  asl a
  tax
  tya
  sta mos_dbr7e16_word(STARTS),x
1:
  tya
  clc
  adc #mos16(4)
  sta mos_dbr7e16_word(cs_direct_next)
  ldx mos_dbr7e16_word(cs_direct_job)
  lda __rc14
  sta mos_dbr7e16_word(jobs+JOB_SPRITE),x
  lda __rc16
  sta mos_dbr7e16_word(jobs+JOB_FRAME),x
  lda #mos16(1)
  sta mos_dbr7e16_word(jobs+JOB_KEY),x
  lda __rc6
  sta mos_dbr7e16_word(jobs+JOB_X),x
  lda __rc8
  sta mos_dbr7e16_word(jobs+JOB_Y),x
  lda #mos16(\size*256+\world)
  sta mos_dbr7e16_word(jobs+JOB_FLIP),x
  lda __rc12
  sta mos_dbr7e16_word(jobs+JOB_HEIGHT),x
  txa
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  inc mos_dbr7e16_word(cs_direct_tiles)
  .if \size==16
  inc mos_dbr7e16_word(cs_direct_tiles)
  .endif
  sep #32
  inc mos_dbr7e16(job_count)
  rep #32
.endm

/* uint16_t cs_direct_row(uint16_t count,uint16_t first,uint16_t sprite,
 *                        int16_t x,int16_t y,const uint8_t *pictures)
 * count A, first X, sprite Y, x RC2, y RC4, pictures RC6: the 8x8 frames
 * first+pictures[0], first+pictures[1].. side by side, in the open group. Returns
 * how many it has placed; the caller draws the rest one by one. */
.globl cs_direct_row
cs_direct_row:
  phx                            /* 3,s first */
  pha                            /* 1,s count */
  ldx __rc6
  lda __rc2
  sta __rc6
  lda __rc4
  sta __rc8
  stx __rc2
  stz __rc10
  lda mos_dbr7e16(cs_direct_mark)
  and #mos16(255)
  xba
  ora #mos16(8)
  sta __rc12
  tya
  SAME_SPRITE
.Lrow_next:
  ldy __rc10
  lda (__rc2),y
  and #mos16(255)
  clc
  adc 3,s
  sta __rc16
  PLACE_SAME 8,0,.Lrow_done
  lda __rc12                     /* only the first opens the group */
  and #mos16(0x7fff)
  sta __rc12
  lda __rc6
  clc
  adc #mos16(8)
  sta __rc6
  inc __rc10
  lda __rc10
  cmp 1,s
  bcs .Lrow_done
  brl .Lrow_next
.Lrow_done:
  sep #32
  lda __rc12+1
  sta mos_dbr7e16(cs_direct_mark)
  rep #32
  pla
  plx
  lda __rc10
  rtl

/* The smoke puffs of src/effect.c, whose C loop does the same. */
.set PUFF_ATTR, 6
.set PUFF_TTL, 11
.set PUFF_TIMER, 12
.set PUFF_X, 14
.set PUFF_Y, 16
.set PUFF_SIZE, 21
.set MOTION_X, 0
.set MOTION_Y, 4
.set MOTION_X_SPEED, 8
.set MOTION_Y_SPEED, 10
.set MOTION_SIZE, 12
.set SMOKE_WORLD, 0x40           /* CS_NATIVE_GROUP_WORLD_EFFECT */
.zeropage __rc22
.zeropage __rc24
.zeropage __rc26
.zeropage __rc28
.zeropage __rc30

/* One axis of the puff with motion X=RC24: speed*20/21, a step, and the new
 * position in pixels (32-bit sub-pixels >> 9). */
.macro SMOKE_AXIS at,speed,pixel
  lda mos_dbr7e16_word(smokeMotion+\speed),x
  bmi 1f
  tax
  lda mos24(smoke_drag),x
  and #mos16(255)
  eor #mos16(0xffff)
  sec
  ldx __rc24
  adc mos_dbr7e16_word(smokeMotion+\speed),x
  sta mos_dbr7e16_word(smokeMotion+\speed),x
  clc
  adc mos_dbr7e16_word(smokeMotion+\at),x
  sta mos_dbr7e16_word(smokeMotion+\at),x
  bcc 2f
  inc mos_dbr7e16_word(smokeMotion+\at+2),x
  bra 2f
1:
  eor #mos16(0xffff)
  inc a
  tax
  lda mos24(smoke_drag),x
  and #mos16(255)
  ldx __rc24
  clc
  adc mos_dbr7e16_word(smokeMotion+\speed),x
  sta mos_dbr7e16_word(smokeMotion+\speed),x
  beq 2f
  clc
  adc mos_dbr7e16_word(smokeMotion+\at),x
  sta mos_dbr7e16_word(smokeMotion+\at),x
  bcs 2f
  dec mos_dbr7e16_word(smokeMotion+\at+2),x
2:
  lda mos_dbr7e16_word(smokeMotion+\at+3),x
  lsr a
  lda mos_dbr7e16_word(smokeMotion+\at+1),x
  ror a
  sta \pixel
.endm

/* void cs_smoke_update_asm(uint16_t end,int16_t left,int16_t top,uint16_t sprite)
 * end A: slots in use, left X, top Y: the camera's position less a puff's
 * centre, sprite RC2. */
.globl cs_smoke_update_asm
cs_smoke_update_asm:
  sta __rc4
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
  lda __rc2
  pha                            /* 1,s sprite */
  lda __rc4
  sta __rc30                     /* slots left */
  stx __rc26
  sty __rc28
  stz __rc22                     /* puff */
  stz __rc24                     /* motion */
  sep #32
  lda #3
  cmp mos_dbr7e16(cs_direct_level)
  beq 1f
  stz mos_dbr7e16(cs_direct_open)
1:
  lda #SMOKE_WORLD
  sta mos_dbr7e16(group_world)
  lda mos_dbr7e16(water_foreground)
  beq 1f
  lda #0x20
  bra 2f
1:
  lda #0x30
2:
  xba
  lda #0
  rep #32
  sta mos_dbr7e16_word(cs_direct_attributes)
  lda 1,s
  SAME_SPRITE
.Lsmoke_puff:
  ldx __rc22
  lda mos_dbr7e16_word(effSmoke+PUFF_TTL),x
  and #mos16(255)
  bne 1f
  brl .Lsmoke_next
1:
  dec mos_dbr7e16_word(effSmoke+PUFF_TTL),x      /* the low byte, not 0 */
  ldx __rc24
  SMOKE_AXIS MOTION_X,MOTION_X_SPEED,__rc6
  SMOKE_AXIS MOTION_Y,MOTION_Y_SPEED,__rc8
  ldx __rc22
  lda __rc6
  sta mos_dbr7e16_word(effSmoke+PUFF_X),x
  sec
  sbc __rc26
  sta __rc6
  lda __rc8
  sta mos_dbr7e16_word(effSmoke+PUFF_Y),x
  sec
  sbc __rc28
  sta __rc8
  /* The next of the seven pictures every fifth time, gone after the last. */
  lda mos_dbr7e16_word(effSmoke+PUFF_TIMER),x
  and #mos16(255)
  cmp #mos16(4)
  bcs 2f
  inc mos_dbr7e16_word(effSmoke+PUFF_TIMER),x
  bra 3f
2:
  sep #32
  stz mos_dbr7e16(effSmoke+PUFF_TIMER),x
  rep #32
  lda mos_dbr7e16_word(effSmoke+PUFF_ATTR),x
  clc
  adc #mos16(4)
  sta mos_dbr7e16_word(effSmoke+PUFF_ATTR),x
  and #mos16(0x3ff)
  cmp #mos16(6*4+1)
  bcc 3f
  sep #32
  stz mos_dbr7e16(effSmoke+PUFF_TTL),x
  rep #32
  brl .Lsmoke_next
3:
  lda mos_dbr7e16_word(effSmoke+PUFF_ATTR),x
  and #mos16(0x7ff)
  lsr a
  lsr a
  sta __rc16
  lda 1,s
  asl a
  asl a
  asl a
  tax
  lda mos24(cs_native_sprites),x
  clc
  adc __rc16
  sta __rc16
  lda #mos16(0x8310)             /* a group of its own */
  sta __rc12
  PLACE_SAME 16,SMOKE_WORLD,.Lsmoke_other
.Lsmoke_next:
  dec __rc30
  beq .Lsmoke_done
  lda __rc22
  clc
  adc #mos16(PUFF_SIZE)
  sta __rc22
  lda __rc24
  clc
  adc #mos16(MOTION_SIZE)
  sta __rc24
  brl .Lsmoke_puff
.Lsmoke_done:
  sep #32
  lda #3
  sta mos_dbr7e16(cs_direct_mark)
  rep #32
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
.Lsmoke_other:
  sep #32
  lda #0x83
  sta mos_dbr7e16(cs_direct_mark)
  rep #32
  ldx __rc16
  ldy __rc6
  lda __rc8
  sta __rc2
  stz __rc4
  stz __rc6
  lda 1,s
  jsl cs_direct_frame
  lda 1,s
  SAME_SPRITE
  brl .Lsmoke_next

/* uint8_t cs_direct_retile(uint16_t sprite,uint16_t frame,uint16_t job)
 * sprite A, frame X, job Y: another picture for a job that keeps its place, for
 * the HUD, where job and object numbers agree. The job is unflipped and wholly
 * visible, the frame has one part. Returns 0, with nothing changed, when the
 * sprite has no palette slot yet or the art is not loaded: cs_direct_frame. */
.Lretile_none:
  lda #mos16(0)
  rtl
.globl cs_direct_retile
cs_direct_retile:
  sta __rc14
  stx __rc16
  sty __rc4
  tax
  lda mos24(cs_direct_slots),x
  and #mos16(255)
  beq .Lretile_none
  xba
  ora mos_dbr7e16_word(cs_direct_attributes)
  sta __rc2
  txa                            /* sprite << 7 */
  lsr a
  xba
  bcc 1f
  ora #mos16(0x80)
1:
  sta __rc6
  lda __rc16
  asl a
  asl a
  tax
  lda mos24(cs_native_frames),x
  sta __rc8
  asl a
  adc __rc8
  asl a
  sta __rc8                      /* part */
  tax
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lretile_none
  dec a
  sta __rc10
  ldx __rc8
  lda mos24(cs_native_parts+4),x
  and #mos16(0xc000)
  eor __rc2
  ora __rc10
  sta __rc10                     /* attributes */
  lda mos24(cs_native_parts+5),x
  and #mos16(2)
  ora __rc6
  sta __rc6                      /* size and sprite */
  lda __rc4
  asl a
  sta __rc12
  asl a
  asl a
  asl a
  sec
  sbc __rc12
  tay                            /* job * JOB_SIZE */
  lda __rc14
  sta mos_dbr7e16_word(jobs+JOB_SPRITE),y
  lda __rc16
  sta mos_dbr7e16_word(jobs+JOB_FRAME),y
  lda mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora mos_dbr7e16_word(jobs+JOB_X),y
  clc
  adc mos24(cs_native_parts+2),x
  tax
  lda __rc12
  asl a
  tay                            /* job * 4 */
  txa
  sta mos_dbr7e16_word(STAGE),y
  lda __rc10
  sta mos_dbr7e16_word(STAGE+2),y
  lda __rc6
  sta mos_dbr7e16_word(STAGE_HIGH),y
  lda #mos16(1)
  rtl

/* .Lplace for a box that is not wholly visible. */
.Lplace_edge:
  lda __rc10
  clc
  adc #mos16(255)
  sta __rc20
  lda __rc6
  clc
  adc __rc10
  dec a
  cmp __rc20
  bcs .Lplace_none
  lda __rc12
  clc
  adc #mos16(223)
  sta __rc20
  lda __rc8
  clc
  adc __rc12
  dec a
  cmp __rc20
  bcs .Lplace_none
  inx
  brl .Lplace_job
.Lplace_none:
  rts

/* Records job slot Y (sprite, frame, key already stored) and places its parts.
 * RC6 x, RC8 y, RC10 width, RC12 height, RC14 sprite, RC16 frame, RC18 flip.
 * A box wholly off screen leaves no job, as in the C renderer. */
.Lplace:
  ldx #mos16(0)                  /* X: nonzero when parts may be clipped */
  lda __rc6
  bmi .Lplace_edge
  clc
  adc __rc10
  cmp #mos16(257)
  bcs .Lplace_edge
  lda __rc8
  bmi .Lplace_edge
  clc
  adc __rc12
  cmp #mos16(225)
  bcs .Lplace_edge
/* One unflipped part whose art and palette are there, as most smoke, shots and
 * energy: the general way below, in one piece. Nothing is changed before all
 * of that is known. RC2, RC4 and RC20 are free here. */
  lda __rc18
  bne .Lplace_not_single
  lda __rc16
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  cmp #mos16(1)
  bne .Lplace_not_single
  lda mos_dbr7e16(cs_direct_open)
  and #mos16(255)
  beq .Lplace_not_single
  lda mos_dbr7e16_word(cs_direct_next)
  cmp #mos16(512)
  bcs .Lplace_not_single
  lda mos24(cs_native_frames),x
  sta __rc2
  asl a
  adc __rc2
  asl a
  sta __rc2                      /* part */
  tax
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lplace_not_single
  dec a
  sta __rc4
  ldx __rc14
  lda mos24(cs_direct_slots),x
  and #mos16(255)
  bne .Lplace_single
.Lplace_not_single:
  ldx #mos16(0)
  brl .Lplace_job
.Lplace_single:
  xba
  ora mos_dbr7e16_word(cs_direct_attributes)
  sta __rc20
  lda mos_dbr7e16_word(cs_direct_starts_kept)
  beq 1f
  lda mos_dbr7e16_word(job_count)
  asl a
  tax
  lda mos_dbr7e16_word(cs_direct_next)
  sta mos_dbr7e16_word(STARTS),x
1:
  ldx __rc2
  lda mos24(cs_native_parts+4),x
  and #mos16(0xc000)
  eor __rc20
  ora __rc4
  sta __rc4                      /* tile and attributes */
  lda __rc8
  sta mos_dbr7e16_word(jobs+JOB_Y),y
  xba
  ora __rc6
  clc
  adc mos24(cs_native_parts+2),x
  sta __rc20                     /* position */
  lda mos24(cs_native_parts+5),x
  and #mos16(2)
  sta __rc2                      /* size */
  lsr a                          /* carry clear */
  sec
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  lda __rc14                     /* sprite << 7 */
  lsr a
  xba
  bcc 1f
  ora #mos16(0x80)
1:
  ora __rc2
  ldx mos_dbr7e16_word(cs_direct_next)
  sta mos_dbr7e16_word(STAGE_HIGH),x
  lda __rc20
  sta mos_dbr7e16_word(STAGE),x
  lda __rc4
  sta mos_dbr7e16_word(STAGE+2),x
  txa
  clc
  adc #mos16(4)
  sta mos_dbr7e16_word(cs_direct_next)
  lda __rc6
  sta mos_dbr7e16_word(jobs+JOB_X),y
  sep #32
  lda mos_dbr7e16(group_world)
  sta mos_dbr7e16(jobs+JOB_FLIP),y
  lda __rc10
  sta mos_dbr7e16(jobs+JOB_WIDTH),y
  lda __rc12
  sta mos_dbr7e16(jobs+JOB_HEIGHT),y
  lda mos_dbr7e16(cs_direct_mark)
  sta mos_dbr7e16(jobs+JOB_HEIGHT+1),y
  and #0x7f
  sta mos_dbr7e16(cs_direct_mark)
  inc mos_dbr7e16(job_count)
  rep #32
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  stz __rc20                     /* wholly visible */
  rts
.Lplace_job:
  stx __rc20
  /* No parts, no job. */
  lda __rc16
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  bne .Lplace_parts
  rts
.Lplace_parts:
  sta __rc4
  lda __rc6
  sta mos_dbr7e16_word(jobs+JOB_X),y
  lda __rc8
  sta mos_dbr7e16_word(jobs+JOB_Y),y
  sep #32
  lda __rc18
  ora mos_dbr7e16(group_world)
  sta mos_dbr7e16(jobs+JOB_FLIP),y
  lda __rc10
  sta mos_dbr7e16(jobs+JOB_WIDTH),y
  lda __rc12
  sta mos_dbr7e16(jobs+JOB_HEIGHT),y
  lda mos_dbr7e16(cs_direct_mark)
  sta mos_dbr7e16(jobs+JOB_HEIGHT+1),y
  and #0x7f
  sta mos_dbr7e16(cs_direct_mark)
  inc mos_dbr7e16(job_count)
  lda mos_dbr7e16(cs_direct_open)
  rep #32
  beq .Lplace_closed
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  lda mos_dbr7e16_word(cs_direct_starts_kept)
  beq 1f
  phx
  lda mos_dbr7e16_word(job_count)
  asl a
  tax
  lda mos_dbr7e16_word(cs_direct_next)
  sta mos_dbr7e16_word(STARTS-2),x
  plx
1:
  /* RC2 attributes with the palette slot of this sprite */
  stx __rc2
  ldx __rc14
  lda mos24(cs_direct_slots),x
  and #mos16(255)
  bne 1f
  jsr .Lfind_slot
1:
  xba
  ora mos_dbr7e16_word(cs_direct_attributes)
  ldx __rc2
  sta __rc2
  lda __rc14                     /* sprite << 7 */
  lsr a
  xba
  bcc 1f
  ora #mos16(0x80)
1:
  sta mos_dbr7e16_word(cs_direct_sprite_bits)
  /* Room for every part? (RC4 parts) */
  lda __rc4
  asl a
  asl a
  adc mos_dbr7e16_word(cs_direct_next)
  cmp #mos16(513)
  bcc 1f
.Lplace_close:
  sep #32
  stz mos_dbr7e16(cs_direct_open)
  rep #32
  rts
.Lplace_closed:
  tya
  clc
  adc #mos16(JOB_SIZE)
  sta mos_dbr7e16_word(cs_direct_job)
  rts
1:
  lda mos24(cs_native_frames),x
  sta __rc14
  asl a
  adc __rc14
  asl a
  ldy mos_dbr7e16_word(cs_direct_next)
  sta __rc14
  lda __rc18
  ora __rc20
  beq 2f
  cmp #mos16(1)
  beq .Lplace_mirrored
  brl .Lplace_general
2:
  lda mos24(cs_native_frames+3),x
  and #mos16(255)
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  /* Wholly visible and unflipped: x and y are added in one word. */
  lda __rc8
  xba
  ora __rc6
  sta __rc10
  ldx __rc14
.Lplain_part:
  lda mos24(cs_native_parts+2),x
  clc
  adc __rc10
  sta mos_dbr7e16_word(STAGE),y
  lda mos24(cs_native_parts+5),x
  and #mos16(2)
  ora mos_dbr7e16_word(cs_direct_sprite_bits)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  lda mos24(cs_native_parts+4),x
  and #mos16(0xc000)
  eor __rc2
  sta __rc12
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lplain_wanted
  dec a
  ora __rc12
  sta mos_dbr7e16_word(STAGE+2),y
.Lplain_next:
  iny
  iny
  iny
  iny
  dec __rc4
  beq .Lplain_done
  lda __rc14
  clc
  adc #mos16(6)
  sta __rc14
  tax
  brl .Lplain_part
.Lplain_done:
  sty mos_dbr7e16_word(cs_direct_next)
  rts
.Lplain_wanted:
  jsr .Lwanted
  bra .Lplain_next

/* Mirrored and wholly visible, X the frame*4. In the sprite's own size every
 * part lies inside the box (two sprites have parts up to 6 pixels wider, so
 * not at the left edge): then x' = right - size - part x is on screen, and
 * x' and y' come from one addition again. The low bytes add up to x'+256:
 * their carry is taken off the y part. RC10, RC16: for 16x16 and 8x8. */
.Lplace_not_mirrored:
  brl .Lplace_general
.Lplace_mirrored:
  lda __rc20                     /* clipped, not mirrored */
  bne .Lplace_not_mirrored
  lda __rc6
  cmp #mos16(8)
  bcc .Lplace_not_mirrored
  phx
  phy
  ldy mos_dbr7e16_word(cs_direct_job)
  lda mos_dbr7e16_word(jobs+JOB_SPRITE-JOB_SIZE),y
  asl a
  asl a
  asl a
  tax
  lda mos24(cs_native_sprites+4),x
  cmp mos_dbr7e16_word(jobs+JOB_WIDTH-JOB_SIZE),y
  beq 1f
  ply
  plx
  bra .Lplace_not_mirrored
1:
  ply
  plx
  lda mos24(cs_native_frames+3),x
  and #mos16(255)
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  lda __rc2
  eor #mos16(0x4000)
  sta __rc2
  lda __rc6
  clc
  adc __rc10
  sec
  sbc #mos16(255+16)
  and #mos16(255)
  sta __rc10
  lda __rc8
  dec a
  xba
  and #mos16(0xff00)
  ora __rc10
  sta __rc10
  clc
  adc #mos16(8)                  /* right+1-8 is 256 at most: no carry */
  sta __rc16
  ldx __rc14
.Lmirrored_part:
  lda mos24(cs_native_parts+5),x
  and #mos16(2)
  beq 1f
  ora mos_dbr7e16_word(cs_direct_sprite_bits)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  lda mos24(cs_native_parts+2),x
  eor #mos16(255)
  clc
  adc __rc10
  bra 2f
1:
  lda mos_dbr7e16_word(cs_direct_sprite_bits)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  lda mos24(cs_native_parts+2),x
  eor #mos16(255)
  clc
  adc __rc16
2:
  sta mos_dbr7e16_word(STAGE),y
  lda mos24(cs_native_parts+4),x
  and #mos16(0xc000)
  eor __rc2
  sta __rc12
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lmirrored_wanted
  dec a
  ora __rc12
  sta mos_dbr7e16_word(STAGE+2),y
.Lmirrored_next:
  iny
  iny
  iny
  iny
  dec __rc4
  beq .Lmirrored_done
  lda __rc14
  clc
  adc #mos16(6)
  sta __rc14
  tax
  brl .Lmirrored_part
.Lmirrored_done:
  sty mos_dbr7e16_word(cs_direct_next)
  rts
.Lmirrored_wanted:
  jsr .Lwanted
  bra .Lmirrored_next

/* Object Y has no tile for the block at X/2; RC12 its attributes. */
.Lwanted:
  lda __rc12
  sta mos_dbr7e16_word(STAGE+2),y
  txa
  lsr a
  sta mos_dbr7e16_word(STAGE_HIGH+2),y
  ldx mos_dbr7e16_word(cs_direct_wanted)
  tya
  sta mos_dbr7e16_word(STAGE_WANTED),x
  inx
  inx
  stx mos_dbr7e16_word(cs_direct_wanted)
  rts

/* Flipped, clipped or cropped parts. RC2 attributes, RC4 parts left, RC6 x,
 * RC8 y, RC10 width, RC12 height, RC14 part, RC16 part size, RC18 flip bits
 * shifted out one by one, RC20 nonzero to test each part's visibility.
 * cs_scene_scratch: 0 part x, 2 part y. */
.Lplace_general:
  /* A job's flip inverts the part's own flip bits. */
  lda __rc18
  lsr a
  ror a
  ror a
  and #mos16(0xc000)
  eor __rc2
  sta __rc2
.Lgeneral_part:
  ldx __rc14
  lda mos24(cs_native_parts+4),x
  and #mos16(4)
  beq 1f
  lda #mos16(8)
  bra 2f
1:
  lda #mos16(16)
2:
  sta __rc16
  lda mos24(cs_native_parts+2),x
  and #mos16(255)
  cmp __rc10
  bcs .Lgeneral_skip
  sta mos_dbr7e16_word(cs_scene_scratch)
  lda mos24(cs_native_parts+3),x
  and #mos16(255)
  cmp __rc12
  bcs .Lgeneral_skip
  sta mos_dbr7e16_word(cs_scene_scratch+2)
  lda __rc18
  lsr a
  bcc 3f
  lda __rc10
  sec
  sbc mos_dbr7e16_word(cs_scene_scratch)
  sec
  sbc __rc16
  sta mos_dbr7e16_word(cs_scene_scratch)
  lda __rc18
  lsr a
3:
  lsr a
  bcc 4f
  lda __rc12
  sec
  sbc mos_dbr7e16_word(cs_scene_scratch+2)
  sec
  sbc __rc16
  sta mos_dbr7e16_word(cs_scene_scratch+2)
4:
  lda __rc6
  clc
  adc mos_dbr7e16_word(cs_scene_scratch)
  sta mos_dbr7e16_word(cs_scene_scratch)
  lda __rc8
  clc
  adc mos_dbr7e16_word(cs_scene_scratch+2)
  sta mos_dbr7e16_word(cs_scene_scratch+2)
  lda __rc20
  beq 5f
  /* -size < x < 256 and -size < y < 224 */
  lda mos_dbr7e16_word(cs_scene_scratch)
  bpl 6f
  clc
  adc __rc16
  dec a
  bmi .Lgeneral_skip
  bra 7f
6:
  cmp #mos16(256)
  bcs .Lgeneral_skip
7:
  lda mos_dbr7e16_word(cs_scene_scratch+2)
  bpl 8f
  clc
  adc __rc16
  dec a
  bmi .Lgeneral_skip
  bra 5f
.Lgeneral_skip:
  bra .Lgeneral_next
8:
  cmp #mos16(224)
  bcs .Lgeneral_skip
5:
  sep #32
  lda mos_dbr7e16(cs_scene_scratch)
  xba
  lda mos_dbr7e16(cs_scene_scratch+2)
  xba
  rep #32
  sta mos_dbr7e16_word(STAGE),y
  lda mos_dbr7e16_word(cs_scene_scratch)
  asl a                          /* carry: x negative */
  lda mos24(cs_native_parts+5),x
  and #mos16(2)
  adc #mos16(0)
  ora mos_dbr7e16_word(cs_direct_sprite_bits)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  lda __rc16
  lsr a
  lsr a
  lsr a
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  lda mos24(cs_native_parts+4),x
  and #mos16(0xc000)
  eor __rc2
  pha
  lda mos24(cs_native_parts),x
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lgeneral_wanted
  dec a
  ora 1,s
  sta mos_dbr7e16_word(STAGE+2),y
  pla
.Lgeneral_placed:
  iny
  iny
  iny
  iny
.Lgeneral_next:
  lda __rc14
  clc
  adc #mos16(6)
  sta __rc14
  dec __rc4
  beq 9f
  brl .Lgeneral_part
9:
  sty mos_dbr7e16_word(cs_direct_next)
  rts
.Lgeneral_wanted:
  lda __rc12
  tax
  pla
  sta __rc12
  phx
  ldx __rc14
  lda mos24(cs_native_parts),x
  asl a
  tax
  jsr .Lwanted
  pla
  sta __rc12
  bra .Lgeneral_placed

/* The palette slot whose colours now in the hardware include every colour of
 * sprite RC14, as resident_palette_slot in C: the preferred slot, then all
 * six. Returns slot*2 (and remembers it), or 0: cs_direct_recolor gives the
 * object its palette then. Preserves RC2..RC20. */
.Lfind_slot:
  lda __rc14
  asl a
  tax
  lda mos24(cs_native_used_colors),x
  lsr a
  sta mos_dbr7e16_word(cs_scene_scratch)       /* colours from index 1 */
  txa
  asl a
  asl a
  tax
  lda mos24(cs_native_sprites+6),x
  and #mos16(255)
  tax
  asl a
  asl a
  asl a
  asl a
  asl a
  sta mos_dbr7e16_word(cs_scene_scratch+2)     /* the sprite's palette */
  lda mos_dbr7e16(palette_preferred),x
  and #mos16(255)
  cmp #mos16(6)
  bcs 1f
  jsr .Lslot_matches
  bcs .Lslot_found
1:
  lda #mos16(0)
2:
  jsr .Lslot_matches
  bcs .Lslot_found
  lda mos_dbr7e16_word(cs_scene_scratch+4)
  inc a
  cmp #mos16(6)
  bcc 2b
  lda __rc14
  sta mos_dbr7e16_word(cs_direct_uncolored)
  lda #mos16(0)
  rts
.Lslot_found:
  lda mos_dbr7e16_word(cs_scene_scratch+4)
  inc a
  asl a
  ldx __rc14
  sep #32
  sta mos24(cs_direct_slots),x
  rep #32
  and #mos16(255)
  rts
/* Slot A: carry set when every wanted colour is there. */
.Lslot_matches:
  sta mos_dbr7e16_word(cs_scene_scratch+4)
  asl a
  asl a
  asl a
  asl a
  asl a
  tay
  ldx mos_dbr7e16_word(cs_scene_scratch+2)
  lda mos_dbr7e16_word(cs_scene_scratch)
1:
  beq 3f
  inx
  inx
  iny
  iny
  lsr a
  bcc 1b
  pha
  lda mos_dbr7e16_word(cs_native_sprite_colors),y
  cmp mos24(cs_native_palettes),x
  bne 2f
  pla
  bra 1b
2:
  pla
  clc
  rts
3:
  sec
  rts

/* void cs_direct_fixed(int16_t x,int16_t y,uint16_t tile,uint8_t flip,uint8_t palette,uint8_t size)
 * x A, y X, tile Y, flip RC2, palette RC3, size RC4: the one part of the fixed
 * job the caller has recorded, with cs_direct_attributes set. */
.globl cs_direct_fixed
cs_direct_fixed:
  sta __rc6
  stx __rc8
  sty __rc12
  lda __rc4
  and #mos16(255)
  sta __rc10
  lda __rc2
  and #mos16(3)
  lsr a
  ror a
  ror a
  ora __rc12
  ora mos_dbr7e16_word(cs_direct_attributes)
  sta __rc12
  lda __rc2
  and #mos16(0xff00)
  asl a
  ora __rc12
  sta __rc12
  lda __rc10
  clc
  adc #mos16(255)
  sta __rc14
  lda __rc6
  clc
  adc __rc10
  dec a
  cmp __rc14
  bcs 9f
  lda __rc10
  clc
  adc #mos16(223)
  sta __rc14
  lda __rc8
  clc
  adc __rc10
  dec a
  cmp __rc14
  bcs 9f
  ldy mos_dbr7e16_word(cs_direct_next)
  cpy #mos16(512)
  bcc 1f
  sep #32
  stz mos_dbr7e16(cs_direct_open)
  rep #32
  rtl
1:
  sep #32
  lda __rc8
  xba
  lda __rc6
  rep #32
  sta mos_dbr7e16_word(STAGE),y
  lda __rc12
  sta mos_dbr7e16_word(STAGE+2),y
  lda __rc10
  lsr a
  lsr a
  lsr a
  tax                            /* 1 or 2 */
  clc
  adc mos_dbr7e16_word(cs_direct_tiles)
  sta mos_dbr7e16_word(cs_direct_tiles)
  lda __rc6
  asl a
  txa
  and #mos16(2)
  adc #mos16(0)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  iny
  iny
  iny
  iny
  sty mos_dbr7e16_word(cs_direct_next)
9:
  rtl

/* void cs_direct_replay(uint16_t job,uint16_t count)
 * job A: offset of the first of count X recorded asset jobs. Places them again
 * in the open group, until one cannot be placed; recording them once more
 * changes nothing. */
.globl cs_direct_replay
cs_direct_replay:
.Lreplay_job:
  phx
  tay
  sta mos_dbr7e16_word(cs_direct_job)
  lda mos_dbr7e16_word(jobs+JOB_SPRITE),y
  sta __rc14
  lda mos_dbr7e16_word(jobs+JOB_FRAME),y
  sta __rc16
  lda mos_dbr7e16_word(jobs+JOB_X),y
  sta __rc6
  lda mos_dbr7e16_word(jobs+JOB_Y),y
  sta __rc8
  lda mos_dbr7e16_word(jobs+JOB_FLIP),y
  and #mos16(3)
  sta __rc18
  lda mos_dbr7e16_word(jobs+JOB_WIDTH),y
  and #mos16(255)
  sta __rc10
  lda mos_dbr7e16_word(jobs+JOB_HEIGHT),y
  and #mos16(255)
  sta __rc12
  sep #32
  lda mos_dbr7e16(jobs+JOB_FLIP),y
  and #0x60
  sta mos_dbr7e16(group_world)
  lda mos_dbr7e16(jobs+JOB_HEIGHT+1),y
  and #0xff-REPEATABLE
  sta mos_dbr7e16(cs_direct_mark)
  rep #32
  jsr .Lplace
  plx
  lda mos_dbr7e16_word(cs_direct_open)
  and #mos16(255)
  beq 1f
  lda mos_dbr7e16_word(cs_direct_job)
  dex
  bne .Lreplay_job
1:
  rtl

/* uint8_t cs_direct_sprites(void)
 * Lists the sprites of the staged objects in exact_objects, one word for each
 * run of the same. Returns their number, 0 when there are more than fit. */
.globl cs_direct_sprites
cs_direct_sprites:
  ldx #mos16(0)
  ldy #mos16(0)
  stz __rc2
  bra 4f
1:
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(0xff80)
  beq 3f
  cmp __rc2
  beq 3f
  sta __rc2
  jsr .Lsprite_number
  phx
  tax
  lda mos24(cs_direct_slots),x
  lsr a
  bcs 6f                         /* listed already */
  sep #32
  lda mos24(cs_direct_slots),x
  ora #1
  sta mos24(cs_direct_slots),x
  rep #32
  txa
  plx
  cpx #mos16(224)
  bcs 5f
  sta mos_dbr7e16_word(exact_objects),x
  inx
  inx
3:
  iny
  iny
  iny
  iny
4:
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc 1b
  txa
  lsr a
  rtl
5:
  lda #mos16(0)
  rtl
6:
  plx
  bra 3b
.Lsprite_number:
  asl a
  xba
  and #mos16(255)
  bcc 1f
  ora #mos16(0x100)
1:
  rts

/* void cs_direct_recolor(void)
 * Gives every staged object the palette cs_direct_slots has for its sprite. */
.globl cs_direct_recolor
cs_direct_recolor:
  ldy #mos16(0)
  stz __rc2
  bra 4f
1:
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(0xff80)
  beq 3f
  cmp __rc2
  beq 2f
  sta __rc2
  jsr .Lsprite_number
  tax
  lda mos24(cs_direct_slots),x
  and #mos16(255)
  xba
  sta __rc4
2:
  lda mos_dbr7e16_word(STAGE+2),y
  and #mos16(0xf1ff)
  ora __rc4
  sta mos_dbr7e16_word(STAGE+2),y
3:
  iny
  iny
  iny
  iny
4:
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc 1b
  rtl

/* Counting line by line, for scenes that are over a limit. exact_objects and
 * exact_tiles hold the count of each line plus LINE_OBJECTS or LINE_TILES, so
 * that bit 7 is set from 33 objects or 35 tiles on. */
.set LINE_OBJECTS, 128-33
.set LINE_TILES, 128-35

/* void cs_direct_lines_begin(void)
 * No objects on the lines that count. After cs_direct_bands_fit or cs_direct_tops_fit
 * returned 0: leaves trial_objects nonzero only for the bands over a limit.
 * Mostly that is one band with too many tiles: then cs_direct_one_band is its
 * first line-15 with bit 8 set, and the tiles on its 8 lines are counted in
 * the first bytes of exact_tiles. */
.globl cs_direct_lines_begin
cs_direct_lines_begin:
  stz mos_dbr7e16_word(cs_direct_one_band)
  stz __rc4                      /* bands over a limit */
  ldx #mos16(27)
  sep #32
1:
  lda mos_dbr7e16(trial_objects),x
  cmp #33
  bcs 2f
  lda mos_dbr7e16(trial_tiles),x
  cmp #35
  bcs 2f
  stz mos_dbr7e16(trial_objects),x
  dex
  bpl 1b
  bra 3f
2:                               /* no objects yet on the band's 8 lines */
  rep #32
  inc __rc4
  stx __rc6
  phx
  txa
  asl a
  asl a
  asl a
  tax
  lda #mos16(LINE_OBJECTS*0x101)
  sta mos_dbr7e16_word(exact_objects+0),x
  sta mos_dbr7e16_word(exact_objects+2),x
  sta mos_dbr7e16_word(exact_objects+4),x
  sta mos_dbr7e16_word(exact_objects+6),x
  lda #mos16(LINE_TILES*0x101)
  sta mos_dbr7e16_word(exact_tiles+0),x
  sta mos_dbr7e16_word(exact_tiles+2),x
  sta mos_dbr7e16_word(exact_tiles+4),x
  sta mos_dbr7e16_word(exact_tiles+6),x
  plx
  sep #32
  dex
  bpl 1b
3:
  rep #32
  lda __rc4
  cmp #mos16(1)
  bne 4f
  ldx __rc6
  lda mos_dbr7e16_word(trial_objects),x
  and #mos16(255)
  cmp #mos16(33)
  bcs 4f
  txa
  asl a
  asl a
  asl a
  sbc #mos16(14)                 /* carry clear: 15 less */
  and #mos16(255)
  ora #mos16(0x100)
  sta mos_dbr7e16_word(cs_direct_one_band)
  lda #mos16(LINE_TILES*0x101)
  sta mos_dbr7e16_word(exact_tiles)
  sta mos_dbr7e16_word(exact_tiles+2)
  sta mos_dbr7e16_word(exact_tiles+4)
  sta mos_dbr7e16_word(exact_tiles+6)
4:
  rtl

/* uint8_t cs_direct_lines_add(uint16_t from,uint16_t check)
 * from A, check X. Counts the staged objects from that offset on, on the lines
 * of the bands over a limit (no other line can be). With check: if a line is
 * then over a limit, takes them out again and returns 0. */
.globl cs_direct_lines_add
cs_direct_lines_add:
  sta __rc10
  stx __rc12
  lda mos_dbr7e16_word(cs_direct_one_band)
  bne .Lone_band
  stz __rc14
  stz __rc16
  jsr .Lcount_lines
  lda __rc12
  beq 1f
  lda __rc14
  beq 1f
  inc __rc16
  jsr .Lcount_lines
  lda #mos16(0)
  rtl
1:
  lda #mos16(1)
  rtl

/* The same for a single band, A its first line-15 (bit 8 set). RC6, RC8, RC14,
 * RC16: tiles on two lines each; written back unless that is too many. */
.Lone_band:
  sta __rc4
  lda mos_dbr7e16_word(exact_tiles)
  sta __rc6
  lda mos_dbr7e16_word(exact_tiles+2)
  sta __rc8
  lda mos_dbr7e16_word(exact_tiles+4)
  sta __rc14
  lda mos_dbr7e16_word(exact_tiles+6)
  sta __rc16
  ldy __rc10
  sep #32
.Lone_next:
  /* Four at a time; the carry is set before each subtraction. */
  cpy mos_dbr7e16_word(cs_direct_next)
  bcs .Lone_counted
  sec
  lda mos_dbr7e16(STAGE+1),y
  sbc __rc4
  cmp #23
  bcc .Lone_hit
  lda mos_dbr7e16(STAGE+5),y
  sbc __rc4
  cmp #23
  bcc .Lone_hit_1
  lda mos_dbr7e16(STAGE+9),y
  sbc __rc4
  cmp #23
  bcc .Lone_hit_2
  lda mos_dbr7e16(STAGE+13),y
  sbc __rc4
  cmp #23
  bcc .Lone_hit_3
  rep #32
  tya
  adc #mos16(15)
  tay
  sep #32
  bra .Lone_next
.Lone_counted:
  rep #32
  lda __rc6
  sta mos_dbr7e16_word(exact_tiles)
  lda __rc8
  sta mos_dbr7e16_word(exact_tiles+2)
  lda __rc14
  sta mos_dbr7e16_word(exact_tiles+4)
  lda __rc16
  sta mos_dbr7e16_word(exact_tiles+6)
  lda #mos16(1)
  rtl
.Lone_hit_3:
  iny
  iny
  iny
  iny
.Lone_hit_2:
  iny
  iny
  iny
  iny
.Lone_hit_1:
  iny
  iny
  iny
  iny
  cpy mos_dbr7e16_word(cs_direct_next)
  bcs .Lone_counted
.Lone_hit:
  rep #32
  and #mos16(255)
  asl a
  asl a
  asl a
  tax
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(2)
  beq 1f
  txa
  adc #mos16(23*8)
  tax
1:
  lda mos24(.Lband_tiles),x      /* carry clear, and no byte overflows */
  adc __rc6
  sta __rc6
  lda mos24(.Lband_tiles+2),x
  adc __rc8
  sta __rc8
  lda mos24(.Lband_tiles+4),x
  adc __rc14
  sta __rc14
  lda mos24(.Lband_tiles+6),x
  adc __rc16
  sta __rc16
  ora __rc14
  ora __rc8
  ora __rc6
  and #mos16(0x8080)
  beq 1f
  lda __rc12
  beq 1f
  lda #mos16(0)
  rtl
1:
  iny
  iny
  iny
  iny
  sep #32
  bra .Lone_next
/* Tiles an object puts on each of a band's 8 lines, by its top line from 15
 * lines above the band on: 8x8, then 16x16. */
.Lband_tiles:
  .set wide, 1
  .rept 2
  .set top, 0
  .rept 23
  .set line, 15
  .rept 8
  .if (line >= top) & (line < top+8*wide)
  .byte wide
  .else
  .byte 0
  .endif
  .set line, line+1
  .endr
  .set top, top+1
  .endr
  .set wide, 2
  .endr

/* RC10 from, RC16 nonzero to subtract; RC14 becomes nonzero at a limit.
 * RC4 tiles for two lines, RC6 end line, RC8 line, RC18 end within the band. */
.Lcount_lines:
  ldy __rc10
  brl .Lcount_next
.Lcount_part:
  lda mos_dbr7e16(STAGE+1),y
  and #mos16(255)
  cmp #mos16(224)
  bcs .Lcount_top_edge
  sta __rc8
  lsr a
  lsr a
  lsr a
  tax
  lda mos_dbr7e16_word(trial_objects),x
  ora mos_dbr7e16_word(trial_objects+1),x
  bne .Lcount_near
.Lcount_done:
  iny
  iny
  iny
  iny
.Lcount_next:
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc .Lcount_part
  rts
.Lcount_top_edge:
  ora #mos16(0xff00)
  sta __rc8
.Lcount_near:
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(2)
  beq 1f
  lda #mos16(0x101)
1:
  clc
  adc #mos16(0x101)
  sta __rc4                      /* 0x101 or 0x202 */
  and #mos16(3)
  asl a
  asl a
  asl a
  adc __rc8
  cmp #mos16(225)
  bcc 2f
  lda #mos16(224)
2:
  sta __rc6
  ldx __rc8
  bpl .Lcount_band
  ldx #mos16(0)
.Lcount_band:
  cpx __rc6
  bcs .Lcount_done
  stx __rc8
  txa
  ora #mos16(7)
  inc a
  sta __rc18                     /* the band's end */
  txa
  lsr a
  lsr a
  lsr a
  tax
  lda mos_dbr7e16(trial_objects),x
  and #mos16(255)
  bne 3f
  ldx __rc18
  bra .Lcount_band
3:
  lda __rc18
  cmp __rc6
  bcc 4f
  lda __rc6
  sta __rc18
4:
  ldx __rc8
  sec
  sbc __rc8
  lsr a                          /* carry: an odd number of lines */
  lda __rc16
  bne .Lcount_out
  bcc 5f
  lda mos_dbr7e16_word(exact_objects),x
  clc
  adc #mos16(1)
  sta mos_dbr7e16_word(exact_objects),x
  and #mos16(0x80)
  tsb __rc14
  lda __rc4
  and #mos16(3)
  adc mos_dbr7e16_word(exact_tiles),x
  sta mos_dbr7e16_word(exact_tiles),x
  and #mos16(0x80)
  tsb __rc14
  inx
5:
  cpx __rc18
  bcs .Lcount_band
6:                               /* two lines at a time, carry clear */
  lda mos_dbr7e16_word(exact_objects),x
  adc #mos16(0x101)
  sta mos_dbr7e16_word(exact_objects),x
  and #mos16(0x8080)
  bne 8f
7:
  lda mos_dbr7e16_word(exact_tiles),x
  adc __rc4
  sta mos_dbr7e16_word(exact_tiles),x
  and #mos16(0x8080)
  bne 9f
  inx
  inx
  cpx __rc18
  bcc 6b
  brl .Lcount_band
8:
  sta __rc14
  bra 7b
9:
  sta __rc14
  inx
  inx
  cpx __rc18
  bcc 6b
  brl .Lcount_band
.Lcount_out:
  bcc 5f
  lda mos_dbr7e16_word(exact_objects),x
  dec a
  sta mos_dbr7e16_word(exact_objects),x
  lda __rc4
  and #mos16(3)
  sta __rc20
  lda mos_dbr7e16_word(exact_tiles),x
  sec
  sbc __rc20
  sta mos_dbr7e16_word(exact_tiles),x
  inx
  bra 5f
6:
  lda mos_dbr7e16_word(exact_objects),x
  sec
  sbc #mos16(0x101)
  sta mos_dbr7e16_word(exact_objects),x
  lda mos_dbr7e16_word(exact_tiles),x
  sbc __rc4
  sta mos_dbr7e16_word(exact_tiles),x
  inx
  inx
5:
  cpx __rc18
  bcc 6b
  brl .Lcount_band

/* void cs_direct_publish(uint16_t from,uint16_t shown)
 * from A: the first changed object's offset, a multiple of 4; shown X: the end
 * of the objects in the OAM buffer. Copies the staging table, packs the high
 * table and parks the objects no longer used on line 240. */
.globl cs_direct_publish
cs_direct_publish:
  sta __rc2
  stx __rc4
  /* Whole high-table bytes: clear the staged high words up to the next one. */
  ldy mos_dbr7e16_word(cs_direct_next)
1:
  tya
  and #mos16(15)
  beq 2f
  lda #mos16(0)
  sta mos_dbr7e16_word(STAGE_HIGH),y
  iny
  iny
  iny
  iny
  bra 1b
2:
  sty __rc6
  lda __rc2
  and #mos16(0xfff0)
  tay
  lsr a
  lsr a
  lsr a
  lsr a
  tax
  cpy __rc6
  bcs 4f
3:
  lda mos_dbr7e16_word(STAGE_HIGH+12),y
  asl a
  asl a
  ora mos_dbr7e16_word(STAGE_HIGH+8),y
  asl a
  asl a
  ora mos_dbr7e16_word(STAGE_HIGH+4),y
  asl a
  asl a
  sta __rc8
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(3)
  ora __rc8
  sep #32
  sta mos_dbr7e16(cs_native_sprite_oam+512),x
  rep #32
  inx
  tya
  clc
  adc #mos16(16)
  tay
  cpy __rc6
  bcc 3b
4:
  /* Low table, from the end down: pushed on a stack in the OAM buffer, from a
   * direct page in the staged objects. A push is two bytes of code as well as of
   * data, so a part of up to 256 bytes enters the pushes that far from their end.
   * An interrupt would write below this stack, on objects that are kept.
   * RC6 bytes still to go after this part, RC8 where to enter, RC10 the stack. */
  lda mos_dbr7e16_word(cs_direct_next)
  sec
  sbc __rc2
  beq 5f
  bcs .Lpublish_low
5:
  brl .Lpublish_park
.Lpublish_low:
  pha
  lda __rc2
  clc
  adc #mos_ptr32_lo16(STAGE)
  tay
  lda mos_dbr7e16_word(cs_direct_next)
  clc
  adc #mos_ptr32_lo16(cs_native_sprite_oam)
  tax
  dex
  pla
  php
  sei
  sta __rc6
  tsc
  sta __rc10
  txs
  lda __rc6
.Lpublish_part:
  ldx #mos16(0)
  cmp #mos16(257)
  bcc 1f
  sbc #mos16(256)
  ldx #mos16(256)
1:
  stx __rc6
  eor #mos16(0xffff)
  sec
  adc #mos_ptr32_lo16(.Lpublish_pushed)
  sta __rc8
  tya
  clc
  adc __rc6
  tcd
  jmp (__rc8)
.set at, 256
.rept 128
.set at, at-2
  pei (at)
.endr
.Lpublish_pushed:
  lda #mos16(0)
  tcd
  lda __rc6
  beq 1f
  brl .Lpublish_part
1:
  lda __rc10
  tcs
  plp
.Lpublish_park:
  ldx mos_dbr7e16_word(cs_direct_next)
  cpx __rc4
  bcs 7f
  sep #32
  lda #240
6:
  sta mos_dbr7e16(cs_native_sprite_oam+1),x
  inx
  inx
  inx
  inx
  cpx __rc4
  bcc 6b
  rep #32
7:
  rtl

/* void cs_direct_pin_shown(uint16_t end) and void cs_direct_pin_staged(void)
 * The tiles of the objects on screen (up to offset end, in A), and of the staged ones that have art,
 * into the allocator's bitmaps (one bit per tile). */
.globl cs_direct_pin_shown
cs_direct_pin_shown:
  sta __rc6
  ldx #mos16(62)
1:
  stz mos_dbr7e16_word(cs_obj_gpu),x
  dex
  dex
  bpl 1b
  ldy #mos16(0)
  bra 5f
2:
  lda mos_dbr7e16_word(cs_native_sprite_oam),y
  and #mos16(0xff00)
  cmp #mos16(0xf000)
  beq 4f
  /* size bit: high table byte y/16, bit 1 of its pair (y/4)&3 */
  tya
  lsr a
  lsr a
  sta __rc4
  lsr a
  lsr a
  tax
  lda mos_dbr7e16(cs_native_sprite_oam+512),x
  sta __rc2
  lda __rc4
  and #mos16(3)
  tax
  lda mos24(cs_direct_size_bits),x
  and __rc2
  and #mos16(255)
  cmp #mos16(1)                  /* carry: 16x16 */
  lda mos_dbr7e16_word(cs_native_sprite_oam+2),y
  jsr .Ltile_bits
  ora mos_dbr7e16_word(cs_obj_gpu),x
  sta mos_dbr7e16_word(cs_obj_gpu),x
  bcc 4f
  lda __rc2
  ora mos_dbr7e16_word(cs_obj_gpu+2),x
  sta mos_dbr7e16_word(cs_obj_gpu+2),x
4:
  iny
  iny
  iny
  iny
5:
  cpy __rc6
  bcc 2b
  rtl

.globl cs_direct_pin_staged
cs_direct_pin_staged:
  ldx #mos16(62)
1:
  stz mos_dbr7e16_word(cs_obj_plan),x
  dex
  dex
  bpl 1b
  ldy #mos16(0)
  bra 5f
2:
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(2)
  cmp #mos16(1)                  /* carry: 16x16 */
  lda mos_dbr7e16_word(STAGE+2),y
  jsr .Ltile_bits
  ora mos_dbr7e16_word(cs_obj_plan),x
  sta mos_dbr7e16_word(cs_obj_plan),x
  bcc 3f
  lda __rc2
  ora mos_dbr7e16_word(cs_obj_plan+2),x
  sta mos_dbr7e16_word(cs_obj_plan+2),x
3:
  iny
  iny
  iny
  iny
5:
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc 2b
  rtl

/* Tile (A bits 0..8), carry set for 16x16: X bitmap byte, A and RC2 the bits
 * from that byte on. Keeps the carry. A 16x16 object has an even column, so
 * its bits stay in the byte; the byte after is written back as it was. */
.Ltile_bits:
  and #mos16(511)
  sta __rc2
  and #mos16(7)
  bcc 1f
  ora #mos16(8)
1:
  tax
  lda mos24(cs_direct_pin_bits),x
  and #mos16(255)
  pha
  lda __rc2
  php
  lsr a
  lsr a
  lsr a
  plp
  tax
  pla
  sta __rc2
  rts

/* The 16x16 cells of tile memory in use, one byte each at bits 1..8 of the
 * cell's first tile (bit 5 of the tile is 0, so 8 bytes of every 16). They lie
 * behind the first CELLS_USED_WANTED entries of STAGE_WANTED. */
.set CELLS_USED, STAGE_WANTED+136

/* void cs_direct_mark_cells(uint16_t end)
 * Marks the cells of the objects on screen (up to offset end, in A) and of the
 * staged ones. An object without art yet marks cell 0, which is reserved. */
.globl cs_direct_mark_cells
cs_direct_mark_cells:
  sta __rc6
  ldx #mos16(60)
1:
  stz mos_dbr7e16_word(CELLS_USED),x
  stz mos_dbr7e16_word(CELLS_USED+62),x
  stz mos_dbr7e16_word(CELLS_USED+124),x
  stz mos_dbr7e16_word(CELLS_USED+186),x
  dex
  dex
  bpl 1b
  ldy #mos16(0)
  bra 3f
2:
  lda mos_dbr7e16_word(cs_native_sprite_oam+2),y
  and #mos16(0x1ee)
  lsr a
  tax
  sep #32
  lda #1
  sta mos_dbr7e16(CELLS_USED),x
  rep #32
  iny
  iny
  iny
  iny
3:
  cpy __rc6
  bcc 2b
  ldy #mos16(0)
  bra 5f
4:
  lda mos_dbr7e16_word(STAGE+2),y
  and #mos16(0x1ee)
  lsr a
  tax
  sep #32
  lda #1
  sta mos_dbr7e16(CELLS_USED),x
  rep #32
  iny
  iny
  iny
  iny
5:
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc 4b
  rtl

/* uint16_t cs_direct_unused_cell(void)
 * The first tile of the next cell, in turn, that is neither marked nor
 * reserved; marks it. 0xffff: there is none. */
.globl cs_direct_unused_cell
cs_direct_unused_cell:
  ldy #mos16(128)
  lda mos_dbr7e16_word(cs_direct_cell_cursor)
1:
  inc a                          /* next cell, over the 8 unused bytes */
  bit #mos16(8)
  beq 2f
  clc
  adc #mos16(8)
  and #mos16(255)
2:
  tax
  lda mos_dbr7e16(CELLS_USED),x
  and #mos16(255)
  bne 3f
  phx                            /* reserved cells have all four tiles so */
  txa
  and #mos16(3)
  asl a
  tax
  lda mos24(cs_scene_bits),x
  and #mos16(255)
  sta __rc4
  lda 1,s
  lsr a
  lsr a
  tax
  lda mos_dbr7e16(cs_obj_reserved),x
  plx
  and __rc4
  beq 4f
3:
  txa
  dey
  bne 1b
  lda #mos16(0xffff)
  rtl
4:
  stx mos_dbr7e16_word(cs_direct_cell_cursor)
  sep #32
  lda #1
  sta mos_dbr7e16(CELLS_USED),x
  rep #32
  txa
  asl a
  rtl

/* uint8_t cs_direct_areas_fit(uint16_t from)
 * A quick look before cs_direct_tops_fit: 1 when no line can be over a limit,
 * 0 when that needs a closer count. An object in areas of 16 lines covers
 * lines of the area of its top and the next one only, so two neighbours hold
 * all objects a line can have. hud_area_tiles counts what is before from.
 * 32 tiles are never more than 32 objects. For up to 255 tiles in all. */
.set SMALL_AREAS, exact_objects  /* 16 counters each, by area of the top, from -1 */
.set LARGE_AREAS, exact_objects+16
.globl cs_direct_areas_fit
cs_direct_areas_fit:
  tay
  .set at, 0
  .rept 16
  stz mos_dbr7e16_word(exact_objects+at)
  .set at, at+2
  .endr
  lda #mos16(0)                  /* the index has a zero upper byte */
  sep #32
  cpy mos_dbr7e16_word(cs_direct_next)
  bcs 4f
1:
  lda mos_dbr7e16(STAGE+1),y
  tax
  lda mos24(cs_direct_top_areas),x
  tax
  lda mos_dbr7e16(STAGE_HIGH),y
  and #2
  bne 3f
  inc mos_dbr7e16(SMALL_AREAS),x
2:
  iny
  iny
  iny
  iny
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc 1b
  bra 4f
3:
  inc mos_dbr7e16(LARGE_AREAS),x
  bra 2b
4:
  rep #32
  stz __rc12
  ldx #mos16(12)                 /* two areas at a time */
5:
  lda mos_dbr7e16_word(LARGE_AREAS+1),x
  clc
  adc mos_dbr7e16_word(LARGE_AREAS),x
  asl a
  adc mos_dbr7e16_word(SMALL_AREAS+1),x
  adc mos_dbr7e16_word(SMALL_AREAS),x
  adc mos24(hud_area_tiles),x
  sta __rc8
  adc #mos16((128-33)*0x101)
  ora __rc8
  ora __rc12
  sta __rc12
  dex
  dex
  bpl 5b
  and #mos16(0x8080)
  bne 6f
  lda #mos16(1)
  rtl
6:
  lda #mos16(0)
  rtl

/* uint8_t cs_direct_tops_fit(uint16_t from)
 * cs_direct_bands_fit for up to 255 tiles, where from (A) is the end of the HUD
 * and hud_band_objects and hud_band_tiles count what is before it. Counts the
 * objects by the band of their top, which gives those in every band: one whose
 * top is a band's first line shows in one band (16x16: two), any other in one
 * more. Adds up two bands at a time. */
.set TOPS, exact_objects         /* four tables by band of the top, from -2 */
.set EVEN_TOPS, TOPS             /* 8x8 at a band's first line */
.set ODD_TOPS, TOPS+36
.set LARGE_EVEN_TOPS, TOPS+72    /* 16x16 */
.set LARGE_ODD_TOPS, TOPS+108
.globl cs_direct_tops_fit
cs_direct_tops_fit:
  tay
  .set at, 0
  .rept 72
  stz mos_dbr7e16_word(TOPS+at)
  .set at, at+2
  .endr
  /* Four objects at a time while there are that many. */
  lda mos_dbr7e16_word(cs_direct_next)
  sec
  sbc #mos16(15)
  bcs 1f
  lda #mos16(0)
1:
  sta __rc4                      /* below it: four are left */
  lda #mos16(0)
  sep #32
  bra .Ltops_next
.Ltops_four:
  lda mos_dbr7e16(STAGE+1),y
  tax
  lda mos24(cs_direct_top_bands),x
  tax
  lda mos_dbr7e16(STAGE_HIGH+0),y
  and #2
  bne .Ltops_large_0
  inc mos_dbr7e16(EVEN_TOPS),x
.Ltops_counted_0:
  lda mos_dbr7e16(STAGE+5),y
  tax
  lda mos24(cs_direct_top_bands),x
  tax
  lda mos_dbr7e16(STAGE_HIGH+4),y
  and #2
  bne .Ltops_large_1
  inc mos_dbr7e16(EVEN_TOPS),x
.Ltops_counted_1:
  lda mos_dbr7e16(STAGE+9),y
  tax
  lda mos24(cs_direct_top_bands),x
  tax
  lda mos_dbr7e16(STAGE_HIGH+8),y
  and #2
  bne .Ltops_large_2
  inc mos_dbr7e16(EVEN_TOPS),x
.Ltops_counted_2:
  lda mos_dbr7e16(STAGE+13),y
  tax
  lda mos24(cs_direct_top_bands),x
  tax
  lda mos_dbr7e16(STAGE_HIGH+12),y
  and #2
  bne .Ltops_large_3
  inc mos_dbr7e16(EVEN_TOPS),x
.Ltops_counted_3:
  rep #32
  tya
  clc
  adc #mos16(16)
  tay
  lda #mos16(0)
  sep #32
.Ltops_next:
  cpy __rc4
  bcc .Ltops_four
  cpy mos_dbr7e16_word(cs_direct_next)
  bcs 5f
2:
  lda mos_dbr7e16(STAGE+1),y
  tax
  lda mos24(cs_direct_top_bands),x
  tax
  lda mos_dbr7e16(STAGE_HIGH),y
  and #2
  bne 3f
  inc mos_dbr7e16(EVEN_TOPS),x
  bra 4f
3:
  inc mos_dbr7e16(LARGE_EVEN_TOPS),x
4:
  iny
  iny
  iny
  iny
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc 2b
  bra 5f
.Ltops_large_0:
  inc mos_dbr7e16(LARGE_EVEN_TOPS),x
  bra .Ltops_counted_0
.Ltops_large_1:
  inc mos_dbr7e16(LARGE_EVEN_TOPS),x
  bra .Ltops_counted_1
.Ltops_large_2:
  inc mos_dbr7e16(LARGE_EVEN_TOPS),x
  bra .Ltops_counted_2
.Ltops_large_3:
  inc mos_dbr7e16(LARGE_EVEN_TOPS),x
  bra .Ltops_counted_3
5:
  rep #32
  stz __rc12
  .set at, 26
  .rept 14
  lda mos_dbr7e16_word(LARGE_EVEN_TOPS+2+at)
  clc
  adc mos_dbr7e16_word(LARGE_EVEN_TOPS+1+at)
  adc mos_dbr7e16_word(LARGE_ODD_TOPS+2+at)
  adc mos_dbr7e16_word(LARGE_ODD_TOPS+1+at)
  adc mos_dbr7e16_word(LARGE_ODD_TOPS+at)
  sta __rc6
  adc mos_dbr7e16_word(EVEN_TOPS+2+at)
  adc mos_dbr7e16_word(ODD_TOPS+2+at)
  adc mos_dbr7e16_word(ODD_TOPS+1+at)
  sta __rc4
  adc mos_dbr7e16_word(hud_band_objects+at)
  sta mos_dbr7e16_word(trial_objects+at)
  adc #mos16((128-33)*0x101)
  ora __rc12
  sta __rc12
  lda __rc4
  clc
  adc __rc6
  adc mos_dbr7e16_word(hud_band_tiles+at)
  sta mos_dbr7e16_word(trial_tiles+at)
  /* A carry from the lower band can only report the upper one too soon. */
  adc #mos16((128-35)*0x101)
  ora mos_dbr7e16_word(trial_tiles+at)
  ora __rc12
  sta __rc12
  .set at, at-2
  .endr
  and #mos16(0x8080)
  beq 7f
  brl .Lcheck_bands
7:
  lda #mos16(1)
  rtl

/* void cs_direct_shift(uint16_t to,uint16_t from,uint16_t end)
 * to A, from X, end Y: moves staged objects down in the table. */
.globl cs_direct_shift
cs_direct_shift:
  sty __rc2
  tay
1:
  lda mos_dbr7e16_word(STAGE),x
  sta mos_dbr7e16_word(STAGE),y
  lda mos_dbr7e16_word(STAGE+2),x
  sta mos_dbr7e16_word(STAGE+2),y
  lda mos_dbr7e16_word(STAGE_HIGH),x
  sta mos_dbr7e16_word(STAGE_HIGH),y
  inx
  inx
  inx
  inx
  iny
  iny
  iny
  iny
  cpx __rc2
  bcc 1b
  rtl

/* uint8_t cs_direct_bands_fit(uint16_t from)
 * from A: offset of the first staged object not yet in trial_objects and
 * trial_tiles (28 bands of 8 lines). Adds the rest. Returns 1 when no line
 * holds more than 32 objects or 34 tiles. An 8-line band overestimates: the
 * lines of each band over a limit are counted one by one, and trial_objects
 * and trial_tiles are left over a limit only where a line is. */
.globl cs_direct_bands_fit
cs_direct_bands_fit:
  tay
  lda #mos16(0)                  /* the high half of A stays 0 for TAX */
  sep #32
  bra .Lbands_test
/* From line 208 on the last bands or the top edge need care. */
.Lbands_edge:
  rep #32
  lda mos_dbr7e16_word(STAGE_HIGH),y
  and #mos16(2)
  sta __rc4                      /* 2 for 16x16 */
  lda mos_dbr7e16(STAGE+1),y
  and #mos16(255)
  cmp #mos16(224)
  bcc 2f
  ora #mos16(0xff00)             /* above the top edge */
2:
  sta __rc2
  clc
  adc #mos16(7)
  ldx __rc4
  beq 3f
  clc
  adc #mos16(8)
3:
  cmp #mos16(224)
  bcc 4f
  lda #mos16(223)
4:
  lsr a
  lsr a
  lsr a
  sta __rc6                      /* last band */
  lda __rc2
  bpl 6f
  lda #mos16(0)
6:
  lsr a
  lsr a
  lsr a
  tax
  sep #32
7:
  inc mos_dbr7e16(trial_objects),x
  inc mos_dbr7e16(trial_tiles),x
  lda __rc4
  beq 8f
  inc mos_dbr7e16(trial_tiles),x
8:
  cpx __rc6
  inx
  bcc 7b
  bra .Lbands_next
.Lbands_large:                   /* two bands of two tiles, or three */
  inc mos_dbr7e16(trial_objects),x
  inc mos_dbr7e16(trial_objects+1),x
  clc
  lda mos_dbr7e16(trial_tiles),x
  adc #2
  sta mos_dbr7e16(trial_tiles),x
  lda mos_dbr7e16(trial_tiles+1),x
  adc #2
  sta mos_dbr7e16(trial_tiles+1),x
  lda mos_dbr7e16(STAGE+1),y
  and #7
  beq .Lbands_next
  inc mos_dbr7e16(trial_objects+2),x
  lda mos_dbr7e16(trial_tiles+2),x
  adc #2
  sta mos_dbr7e16(trial_tiles+2),x
  bra .Lbands_next
.Lbands_object:
  lda mos_dbr7e16(STAGE+1),y
  cmp #208
  bcc 1f
  brl .Lbands_edge
1:
  lsr a
  lsr a
  lsr a
  tax
  lda mos_dbr7e16(STAGE_HIGH),y
  and #2                         /* 16x16 */
  bne .Lbands_large
  inc mos_dbr7e16(trial_objects),x
  inc mos_dbr7e16(trial_tiles),x
  lda mos_dbr7e16(STAGE+1),y
  and #7
  beq .Lbands_next
  inc mos_dbr7e16(trial_objects+1),x
  inc mos_dbr7e16(trial_tiles+1),x
.Lbands_next:
  iny
  iny
  iny
  iny
.Lbands_test:
  cpy mos_dbr7e16_word(cs_direct_next)
  bcc .Lbands_object
  rep #32
.Lcheck_bands:
  /* A band under both limits, or whose lines are, no longer counts. */
  stz __rc12
  ldx #mos16(27)
  sep #32
1:
  lda mos_dbr7e16(trial_objects),x
  cmp #33
  bcs 3f
  lda mos_dbr7e16(trial_tiles),x
  cmp #35
  bcs 3f
2:
  dex
  bpl 1b
  rep #32
  lda __rc12
  eor #mos16(1)
  rtl
3:
  rep #32
  phx
  txa
  jsr .Lband_lines_fit
  plx
  sep #32
  bcs 4f
  lda #1
  sta __rc12
  bra 2b
4:
  stz mos_dbr7e16(trial_objects),x
  stz mos_dbr7e16(trial_tiles),x
  bra 2b

/* Band A: carry set when each of its 8 lines holds at most 32 objects and 34
 * tiles. SMALL_TOPS and LARGE_TOPS count the 8x8 and 16x16 objects by their
 * top line, 0 being 15 lines above the band. Line n of the band shows the small
 * ones with tops n+8..n+15 and the large ones with tops n..n+15. */
.set SMALL_TOPS, exact_objects
.set LARGE_TOPS, exact_tiles
.Lband_lines_fit:
  asl a
  asl a
  asl a
  sec
  sbc #mos16(15)
  sta __rc10
  stz mos_dbr7e16_word(SMALL_TOPS+0)
  stz mos_dbr7e16_word(SMALL_TOPS+2)
  stz mos_dbr7e16_word(SMALL_TOPS+4)
  stz mos_dbr7e16_word(SMALL_TOPS+6)
  stz mos_dbr7e16_word(SMALL_TOPS+8)
  stz mos_dbr7e16_word(SMALL_TOPS+10)
  stz mos_dbr7e16_word(SMALL_TOPS+12)
  stz mos_dbr7e16_word(SMALL_TOPS+14)
  stz mos_dbr7e16_word(SMALL_TOPS+16)
  stz mos_dbr7e16_word(SMALL_TOPS+18)
  stz mos_dbr7e16_word(SMALL_TOPS+20)
  stz mos_dbr7e16_word(SMALL_TOPS+22)
  stz mos_dbr7e16_word(LARGE_TOPS+0)
  stz mos_dbr7e16_word(LARGE_TOPS+2)
  stz mos_dbr7e16_word(LARGE_TOPS+4)
  stz mos_dbr7e16_word(LARGE_TOPS+6)
  stz mos_dbr7e16_word(LARGE_TOPS+8)
  stz mos_dbr7e16_word(LARGE_TOPS+10)
  stz mos_dbr7e16_word(LARGE_TOPS+12)
  stz mos_dbr7e16_word(LARGE_TOPS+14)
  stz mos_dbr7e16_word(LARGE_TOPS+16)
  stz mos_dbr7e16_word(LARGE_TOPS+18)
  stz mos_dbr7e16_word(LARGE_TOPS+20)
  stz mos_dbr7e16_word(LARGE_TOPS+22)
  ldy #mos16(0)
  lda #mos16(0)                  /* the high byte stays 0 for tax */
  sep #32
.Lband_next:
  /* Four at a time; the carry is set before each subtraction. */
  cpy mos_dbr7e16_word(cs_direct_next)
  bcs .Lband_counted
  sec
  lda mos_dbr7e16(STAGE+1),y
  sbc __rc10
  cmp #23
  bcc .Lband_hit
  lda mos_dbr7e16(STAGE+5),y
  sbc __rc10
  cmp #23
  bcc .Lband_hit_1
  lda mos_dbr7e16(STAGE+9),y
  sbc __rc10
  cmp #23
  bcc .Lband_hit_2
  lda mos_dbr7e16(STAGE+13),y
  sbc __rc10
  cmp #23
  bcc .Lband_hit_3
  rep #32
  tya
  adc #mos16(15)
  tay
  lda #mos16(0)
  sep #32
  bra .Lband_next
.Lband_hit_3:
  iny
  iny
  iny
  iny
.Lband_hit_2:
  iny
  iny
  iny
  iny
.Lband_hit_1:
  iny
  iny
  iny
  iny
  cpy mos_dbr7e16_word(cs_direct_next)
  bcs .Lband_counted
.Lband_hit:
  tax
  lda mos_dbr7e16(STAGE_HIGH),y
  and #2
  bne 1f
  inc mos_dbr7e16(SMALL_TOPS),x
  bra 2f
1:
  inc mos_dbr7e16(LARGE_TOPS),x
2:
  iny
  iny
  iny
  iny
  bra .Lband_next
.Lband_counted:
  lda mos_dbr7e16(SMALL_TOPS+8)
  clc
  adc mos_dbr7e16(SMALL_TOPS+9)
  adc mos_dbr7e16(SMALL_TOPS+10)
  adc mos_dbr7e16(SMALL_TOPS+11)
  adc mos_dbr7e16(SMALL_TOPS+12)
  adc mos_dbr7e16(SMALL_TOPS+13)
  adc mos_dbr7e16(SMALL_TOPS+14)
  adc mos_dbr7e16(SMALL_TOPS+15)
  sta __rc4
  lda mos_dbr7e16(LARGE_TOPS)
  adc mos_dbr7e16(LARGE_TOPS+1)
  adc mos_dbr7e16(LARGE_TOPS+2)
  adc mos_dbr7e16(LARGE_TOPS+3)
  adc mos_dbr7e16(LARGE_TOPS+4)
  adc mos_dbr7e16(LARGE_TOPS+5)
  adc mos_dbr7e16(LARGE_TOPS+6)
  adc mos_dbr7e16(LARGE_TOPS+7)
  adc mos_dbr7e16(LARGE_TOPS+8)
  adc mos_dbr7e16(LARGE_TOPS+9)
  adc mos_dbr7e16(LARGE_TOPS+10)
  adc mos_dbr7e16(LARGE_TOPS+11)
  adc mos_dbr7e16(LARGE_TOPS+12)
  adc mos_dbr7e16(LARGE_TOPS+13)
  adc mos_dbr7e16(LARGE_TOPS+14)
  adc mos_dbr7e16(LARGE_TOPS+15)
  sta __rc6
  ldx #mos16(0)
1:
  lda __rc4
  clc
  adc __rc6
  cmp #33                        /* objects */
  bcs 2f
  adc __rc6
  cmp #35                        /* tiles */
  bcs 2f
  inx
  cpx #mos16(8)
  bcs 3f                         /* carry set: fits */
  lda __rc4
  adc mos_dbr7e16(SMALL_TOPS+15),x
  sec
  sbc mos_dbr7e16(SMALL_TOPS+7),x
  sta __rc4
  lda __rc6
  clc
  adc mos_dbr7e16(LARGE_TOPS+15),x
  sec
  sbc mos_dbr7e16(LARGE_TOPS-1),x
  sta __rc6
  bra 1b
2:
  clc
3:
  rep #32
  rts

.section .rodata.cs_direct_tables,"a",@progbits
cs_direct_size_bits:
  .byte 0x02,0x08,0x20,0x80
cs_direct_top_bands:             /* TOPS index by the top line: 240 is line -16 */
  .set line, 0
  .rept 256
  .if line & 7
  .byte (((line+16)&255)>>3)+36
  .else
  .byte ((line+16)&255)>>3
  .endif
  .set line, line+1
  .endr
cs_direct_top_areas:             /* area by the top line: 240 is line -16 */
  .set line, 0
  .rept 256
  .byte ((line+16)&255)>>4
  .set line, line+1
  .endr
cs_direct_pin_bits:              /* by column, for 8x8 and for 16x16 */
  .byte 0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80
  .byte 0x03,0x06,0x0c,0x18,0x30,0x60,0xc0,0x80
.globl cs_scene_bits             /* also used by scene_hotspots.S */
cs_scene_bits:
  .byte 0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80
