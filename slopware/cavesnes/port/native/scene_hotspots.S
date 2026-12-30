.zeropage __rc0
.zeropage __rc1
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
.section .text.cs_scene_copy_words_asm,"axB",@progbits
.globl cs_scene_copy_words_asm
/* Nonoverlapping graphics buffers, even byte count A16; dst RS1/2, src RS3/4.
 * Generic long addressing retains ROM/far-WRAM bank bits. No MMIO or WRAM
 * scratch, no alignment requirement, M=X=16 on entry and return. */
cs_scene_copy_words_asm:
  lsr a
  tax
  beq 2f
  ldy #mos16(0)
1:
  lda [__rc6],y
  sta [__rc2],y
  iny
  iny
  dex
  bne 1b
2:
  rtl

.section .text.cs_scene_equal_words_asm,"axB",@progbits
.globl cs_scene_equal_words_asm
/* Even byte count A16; two generic pointers RS1/2 and RS3/4. */
cs_scene_equal_words_asm:
  lsr a
  tax
  beq 2f
  ldy #mos16(0)
1:
  lda [__rc2],y
  cmp [__rc6],y
  bne 3f
  iny
  iny
  dex
  bne 1b
2:
  lda #mos16(1)
  rtl
3:
  lda #mos16(0)
  rtl

.section .text.cs_scene_clear_pair_asm,"axB",@progbits
.globl cs_scene_clear_pair_asm
/* (byte *a, byte *b, uint16_t even_count): RS1/2, RS3/4, A16.
 * Both arrays are WRAM, and the C call sites supply exactly28 or224 bytes. */
cs_scene_clear_pair_asm:
  tax
  beq 2f
  ldy #mos16(0)
  lda #mos16(0)
1:
  sta [__rc2],y
  sta [__rc6],y
  iny
  iny
  dex
  dex
  bne 1b
2:
  rtl

.section .text.cs_scene_scanline_add_asm,"axB",@progbits
.globl cs_scene_scanline_add_asm
/* (byte *objects, byte *tiles, uint16_t first, uint16_t exclusive_last, byte width):
 * pointers RS1/2, RS3/4; first A16, last X16, width RC10. */
cs_scene_scanline_add_asm:
  tay
  stx __rc12
  cpy __rc12
  bcs 2f
  sep #32
1:
  lda [__rc2],y
  inc a
  sta [__rc2],y
  cmp #33
  bcs 3f
  lda [__rc6],y
  clc
  adc __rc10
  sta [__rc6],y
  cmp #35
  bcs 3f
  iny
  cpy __rc12
  bcc 1b
2:
  rep #32
  lda #mos16(1)
  rtl
3:
  rep #32
  lda #mos16(0)
  rtl

/* Optional renderer primitives. Native DBR=$7E, D=0, M=X=16, JSL/RTL.
 * No extra WRAM, no MMIO, no gameplay changes. All scratch is caller-saved.
 * See scene_hotspots.py for the C signatures and enforced layout contract. */
.section .text.cs_scene_palette_equal_asm,"axB",@progbits
.globl cs_scene_palette_equal_asm
cs_scene_palette_equal_asm:
  tax
  ldy #mos16(2)
1:
  txa
  beq 3f
  lsr a
  tax
  bcc 2f
  lda [__rc2],y
  cmp [__rc6],y
  bne 4f
2:
  iny
  iny
  bra 1b
3:
  lda #mos16(1)
  rtl
4:
  lda #mos16(0)
  rtl

.section .text.cs_scene_part_visible_asm,"axB",@progbits
.globl cs_scene_part_visible_asm
cs_scene_part_visible_asm:
  ldy #mos16(4)
  lda [__rc6],y
  and #mos16(4)
  beq 1f
  lda #mos16(8)
  bra 2f
1:
  lda #mos16(16)
2:
  pha
  ldy #mos16(2)
  lda [__rc6],y
  and #mos16(255)
  sta __rc14
  ldy #mos16(11)
  lda [__rc2],y
  and #mos16(255)
  cmp __rc14
  beq 90f
  bcc 90f
  ldy #mos16(3)
  lda [__rc6],y
  and #mos16(255)
  sta __rc14
  ldy #mos16(12)
  lda [__rc2],y
  and #mos16(255)
  cmp __rc14
  beq 90f
  bcc 90f
  bra 3f
90:
  pla
  lda #mos16(0)
  rtl
3:
  ldy #mos16(2)
  lda [__rc6],y
  and #mos16(255)
  sta __rc14
  ldy #mos16(10)
  lda [__rc2],y
  and #mos16(1)
  beq 4f
  ldy #mos16(11)
  lda [__rc2],y
  and #mos16(255)
  sec
  sbc __rc14
  sec
  sbc 1,s
  bra 5f
4:
  lda __rc14
5:
  ldy #mos16(6)
  clc
  adc [__rc2],y
  tax
  ldy #mos16(3)
  lda [__rc6],y
  and #mos16(255)
  sta __rc14
  ldy #mos16(10)
  lda [__rc2],y
  and #mos16(2)
  beq 6f
  ldy #mos16(12)
  lda [__rc2],y
  and #mos16(255)
  sec
  sbc __rc14
  sec
  sbc 1,s
  bra 7f
6:
  lda __rc14
7:
  ldy #mos16(8)
  clc
  adc [__rc2],y
  tay
  txa
  sta [__rc10]
  phy
  /* Fourth generic pointer is wholly on the incoming software stack.
   * $7E:1000..17FF aliases its bank-zero WRAM storage. */
  ldy #mos16(0)
  lda (__rc0),y
  sta __rc14
  iny
  iny
  lda (__rc0),y
  sta __rc16
  pla
  sta [__rc14]
  tay
  lda 1,s
  sta __rc16
  clc
  adc #mos16(255)
  sta __rc14
  txa
  clc
  adc __rc16
  dec a
  cmp __rc14
  bcs 9f
  lda __rc16
  clc
  adc #mos16(223)
  sta __rc14
  tya
  clc
  adc __rc16
  dec a
  cmp __rc14
  bcs 9f
  pla
  lda #mos16(1)
  rtl
9:
  pla
  lda #mos16(0)
  rtl

.section .text.cs_scene_emit_asm,"axB",@progbits
.globl cs_scene_emit_asm
cs_scene_emit_asm:
  and #mos16(255)
  sta __rc10
  txa
  sta __rc6
  tya
  sta __rc8
  lda __rc10
  asl a
  asl a
  tax
  sep #32
  lda __rc6
  sta >cs_native_sprite_oam,x
  lda __rc8
  sta >cs_native_sprite_oam+1,x
  lda __rc2
  sta >cs_native_sprite_oam+2,x
  lda __rc3
  and #1
  ora __rc4
  sta >cs_native_sprite_oam+3,x
  rep #32
  lda #mos16(0)
  bit __rc6
  bpl 1f
  inc a
1:
  sta __rc12
  lda __rc5
  and #mos16(255)
  beq 2f
  lda __rc12
  ora #mos16(2)
  sta __rc12
2:
  lda __rc10
  and #mos16(3)
  asl a
  tay
  lda __rc12
3:
  cpy #mos16(0)
  beq 4f
  asl a
  dey
  bra 3b
4:
  sta __rc12
  lda __rc10
  lsr a
  lsr a
  tax
  sep #32
  lda >cs_native_sprite_oam+512,x
  ora __rc12
  sta >cs_native_sprite_oam+512,x
  rep #32
  rtl

.section .text.cs_scene_emit_parts_asm,"axB",@progbits
.globl cs_scene_emit_parts_asm
/* (ScenePart *parts, uint16_t first_id, uint16_t count): RS1/2, A16, X16.
 * parts always points into the scene array (bank $7E). Exact eleven-byte
 * layout checked by the overlay. All coordinates/tile/palette/priority/flip/
 * size bits have the same interpretation as C emit().
 * The caller clears the writable high-OAM suffix, retaining HUD prefix bits,
 * so only parts with a negative x or 16x16 size touch the high table.
 * X = part offset in the scene, Y = low OAM offset, RC8 = remaining, RC10/RC12 scratch.
 */
cs_scene_emit_parts_asm:
  cpx #mos16(0)
  bne 1f
  rtl
1:
  /* RC8 parts left, RC12 entries left in the current high-table byte,
   * RC14 id>>2 (that byte), RC16 its bits so far, Y low OAM offset, X part
   * offset. The four low bytes are stored as bytes. Each entry's two high
   * bits (bit 0 x negative, bit 1 16x16) are rotated in at the top of RC16,
   * so after the byte's last entry entry j sits at bits 2j; the byte is then
   * ORed into the high table (the caller cleared it, keeping the HUD
   * prefix's bits). A last partial byte is shifted down into place. */
  stx __rc8
  sta __rc10
  lsr a
  lsr a
  sta __rc14
  lda __rc10
  and #mos16(3)
  eor #mos16(0xffff)
  sec
  adc #mos16(4)
  sta __rc12
  stz __rc16
  lda __rc10
  asl a
  asl a
  tay
  lda __rc2
  sec
  sbc #mos_ptr32_lo16(scene)
  tax
  sep #32
2:
  lda mos_dbr7e16(scene+4),x
  sta mos_dbr7e16(cs_native_sprite_oam),y
  lda mos_dbr7e16(scene+6),x
  sta mos_dbr7e16(cs_native_sprite_oam+1),y
  lda mos_dbr7e16(scene+2),x
  sta mos_dbr7e16(cs_native_sprite_oam+2),y
  /* properties with tile bit 8 */
  lda mos_dbr7e16(scene+3),x
  and #1
  ora mos_dbr7e16(scene+8),x
  sta mos_dbr7e16(cs_native_sprite_oam+3),y
  /* x negative, then 16x16, into the top of RC16 */
  lda mos_dbr7e16(scene+5),x
  asl a
  ror __rc16
  lda mos_dbr7e16(scene+9),x
  lsr a
  ror __rc16
  dec __rc12
  bne 5f
  phx
  ldx __rc14
  lda __rc16
  ora mos_dbr7e16(cs_native_sprite_oam+512),x
  sta mos_dbr7e16(cs_native_sprite_oam+512),x
  plx
  inc __rc14
  stz __rc16
  lda #4
  sta __rc12
5:
  rep #32
  txa
  clc
  adc #mos16(11)
  tax
  sep #32
  iny
  iny
  iny
  iny
  dec __rc8
  bne 2b
  /* A partial last byte: down by two bits per entry not reached. */
  lda __rc12
  cmp #4
  beq 7f
  lda __rc16
6:
  lsr a
  lsr a
  dec __rc12
  bne 6b
  ldx __rc14
  ora mos_dbr7e16(cs_native_sprite_oam+512),x
  sta mos_dbr7e16(cs_native_sprite_oam+512),x
7:
  rep #32
  rtl

.section .rodata.cs_scene_emit_bits,"a",@progbits
.globl cs_scene_emit_bits
cs_scene_emit_bits:
  .byte 0,1,2,3, 0,4,8,12, 0,16,32,48, 0,64,128,192

/* uint8_t cs_scene_collect_group_asm(uint8_t start,uint8_t count,uint8_t priority)
 * collect_group(g,priority) of native_sprite_scene.c for jobs start..start+count-1
 * when there is no crossfade, flash or Core plan (the --asm-hotspots overlay
 * calls it only then; collect_group stays the C path for the rest): each job's
 * cached_first/cached_count, a FIXED job as one part, an asset job's visible
 * parts in frame order, appended as append_part does. Returns 0 as soon as
 * scene[] is full (that job's cached_count stays 0), else 1.
 * Start A, count RC2, priority RC3. Scratch: RC2..RC17, cs_scene_scratch. */
.section .text.cs_scene_collect_group_asm,"axB",@progbits
.globl cs_scene_collect_group_asm
cs_scene_collect_group_asm:
  and #mos16(255)
  sta __rc10                  /* j */
  lda __rc2
  and #mos16(255)
  clc
  adc __rc10
  sta __rc12                  /* end */
  lda __rc3
  and #mos16(255)
  sta __rc14                  /* priority */
.Lcg_job:
  lda __rc10
  cmp __rc12
  bcc .Lcg_job_open
  lda #mos16(1)
  rtl
.Lcg_job_open:
  /* job offset = j*14 */
  asl a
  sta __rc16
  asl a
  asl a
  asl a
  sec
  sbc __rc16
  sta __rc16
  /* cached_first[j] = scene_count; cached_count[j] = 0 */
  ldx __rc10
  sep #32
  lda mos_dbr7e16(scene_count)
  sta mos24(cached_first),x
  lda #0
  sta mos24(cached_count),x
  rep #32
  ldy __rc16
  lda mos_dbr7e16_word(jobs+11),y
  and #mos16(255)
  sta __rc6                   /* width */
  lda mos_dbr7e16_word(jobs+12),y
  and #mos16(255)
  sta __rc8                   /* height */
  lda mos_dbr7e16_word(jobs+10),y
  and #mos16(0x80)
  beq .Lcg_asset
  /* FIXED: one part of the job's own size at the job's position. */
  lda __rc6
  sta mos_dbr7e16_word(cs_scene_scratch+10)
  lda mos_dbr7e16_word(jobs+6),y
  sta mos_dbr7e16_word(cs_scene_scratch+0)
  lda mos_dbr7e16_word(jobs+8),y
  sta mos_dbr7e16_word(cs_scene_scratch+2)
  jsr .Lcg_visible
  bcc 5f
  brl .Lcg_job_done
5:
  lda #mos16(0xffff)
  sta mos_dbr7e16_word(cs_scene_scratch+4)
  ldy __rc16
  lda mos_dbr7e16_word(jobs+4),y
  sta mos_dbr7e16_word(cs_scene_scratch+6)
  lda mos_dbr7e16_word(jobs+10),y
  sta mos_dbr7e16_word(cs_scene_scratch+8)
  jsr .Lcg_append
  bcs 6f
  brl .Lcg_job_done
6:
  jmp .Lcg_full
.Lcg_asset:
  lda mos_dbr7e16_word(jobs+2),y
  asl a
  asl a
  tax
  lda mos24(cs_native_frames+2),x
  and #mos16(255)
  bne 7f
  brl .Lcg_job_done
7:
  sta mos_dbr7e16_word(cs_scene_scratch+16)
  lda mos24(cs_native_frames),x
  asl a
  clc
  adc mos24(cs_native_frames),x
  asl a
  tax
.Lcg_part:
  lda #mos16(16)
  sta mos_dbr7e16_word(cs_scene_scratch+10)
  lda mos24(cs_native_parts+4),x
  and #mos16(4)
  beq .Lcg_sized
  lda #mos16(8)
  sta mos_dbr7e16_word(cs_scene_scratch+10)
.Lcg_sized:
  /* part.x >= width or part.y >= height: not visible */
  lda mos24(cs_native_parts+2),x
  and #mos16(255)
  sta __rc2
  cmp __rc6
  bcs .Lcg_next
  lda mos24(cs_native_parts+3),x
  and #mos16(255)
  sta __rc4
  cmp __rc8
  bcs .Lcg_next
  ldy __rc16
  /* x = job.x + (flip&1 ? width-part.x-size : part.x) */
  lda mos_dbr7e16_word(jobs+10),y
  lsr a
  bcc .Lcg_x_plain
  lda __rc6
  sec
  sbc __rc2
  sec
  sbc mos_dbr7e16_word(cs_scene_scratch+10)
  bra .Lcg_x_ready
.Lcg_x_plain:
  lda __rc2
.Lcg_x_ready:
  clc
  adc mos_dbr7e16_word(jobs+6),y
  sta mos_dbr7e16_word(cs_scene_scratch+0)
  /* y = job.y + (flip&2 ? height-part.y-size : part.y) */
  lda mos_dbr7e16_word(jobs+10),y
  and #mos16(2)
  beq .Lcg_y_plain
  lda __rc8
  sec
  sbc __rc4
  sec
  sbc mos_dbr7e16_word(cs_scene_scratch+10)
  bra .Lcg_y_ready
.Lcg_y_plain:
  lda __rc4
.Lcg_y_ready:
  clc
  adc mos_dbr7e16_word(jobs+8),y
  sta mos_dbr7e16_word(cs_scene_scratch+2)
  jsr .Lcg_visible
  bcs .Lcg_next
  lda mos24(cs_native_parts),x
  sta mos_dbr7e16_word(cs_scene_scratch+4)
  lda #mos16(0xffff)
  sta mos_dbr7e16_word(cs_scene_scratch+6)
  ldy __rc16
  lda mos24(cs_native_parts+4),x
  eor mos_dbr7e16_word(jobs+10),y
  sta mos_dbr7e16_word(cs_scene_scratch+8)
  jsr .Lcg_append
  bcs .Lcg_full
.Lcg_next:
  txa
  clc
  adc #mos16(6)
  tax
  lda mos_dbr7e16_word(cs_scene_scratch+16)
  dec a
  sta mos_dbr7e16_word(cs_scene_scratch+16)
  beq .Lcg_job_done
  jmp .Lcg_part
.Lcg_job_done:
  /* cached_count[j] = scene_count - cached_first[j] */
  ldx __rc10
  sep #32
  lda mos_dbr7e16(scene_count)
  sec
  sbc mos24(cached_first),x
  sta mos24(cached_count),x
  rep #32
  inc __rc10
  jmp .Lcg_job
.Lcg_full:
  lda #mos16(0)
  rtl

/* visible(x,y,size) of scratch+0/+2/+10: carry clear when visible.
 * (uint16_t)(x+size-1) < 255+size && (uint16_t)(y+size-1) < 223+size */
.Lcg_visible:
  lda mos_dbr7e16_word(cs_scene_scratch+10)
  clc
  adc #mos16(255)
  sta mos_dbr7e16_word(cs_scene_scratch+12)
  lda mos_dbr7e16_word(cs_scene_scratch+0)
  clc
  adc mos_dbr7e16_word(cs_scene_scratch+10)
  dec a
  cmp mos_dbr7e16_word(cs_scene_scratch+12)
  bcs 1f
  lda mos_dbr7e16_word(cs_scene_scratch+10)
  clc
  adc #mos16(223)
  sta mos_dbr7e16_word(cs_scene_scratch+12)
  lda mos_dbr7e16_word(cs_scene_scratch+2)
  clc
  adc mos_dbr7e16_word(cs_scene_scratch+10)
  dec a
  cmp mos_dbr7e16_word(cs_scene_scratch+12)
1:
  rts

/* append_part without the crossfade: block scratch+4, tile +6, x +0, y +2,
 * size +10, flip +8 (low byte), job RC10, priority RC14. Carry set when
 * scene[] is full (nothing written). X is kept; Y changes. */
.Lcg_append:
  lda mos_dbr7e16(scene_count)
  and #mos16(255)
  cmp #mos16(128)
  bcc 1f
  rts
1:
  sta mos_dbr7e16_word(cs_scene_scratch+18)
  asl a
  asl a
  asl a
  clc
  adc mos_dbr7e16_word(cs_scene_scratch+18)
  adc mos_dbr7e16_word(cs_scene_scratch+18)
  adc mos_dbr7e16_word(cs_scene_scratch+18)
  tay
  lda mos_dbr7e16_word(cs_scene_scratch+4)
  sta mos_dbr7e16_word(scene),y
  lda mos_dbr7e16_word(cs_scene_scratch+6)
  sta mos_dbr7e16_word(scene+2),y
  lda mos_dbr7e16_word(cs_scene_scratch+0)
  sta mos_dbr7e16_word(scene+4),y
  lda mos_dbr7e16_word(cs_scene_scratch+2)
  sta mos_dbr7e16_word(scene+6),y
  /* Water in front: a water-covered job's priority 3 becomes 2. */
  lda __rc14
  sta mos_dbr7e16_word(cs_scene_scratch+14)
  sep #32
  inc mos_dbr7e16(scene_count)
  lda mos_dbr7e16(water_foreground)
  beq 2f
  lda __rc14
  cmp #3
  bne 2f
  phy
  ldy __rc16
  lda mos_dbr7e16(jobs+10),y
  ply
  and #0x40
  beq 2f
  lda #2
  sta mos_dbr7e16(cs_scene_scratch+14)
2:
  /* properties = (flip&3)<<6 | priority<<4 */
  lda mos_dbr7e16(cs_scene_scratch+14)
  asl a
  asl a
  asl a
  asl a
  sta mos_dbr7e16(cs_scene_scratch+12)
  lda mos_dbr7e16(cs_scene_scratch+8)
  and #3
  asl a
  asl a
  asl a
  asl a
  asl a
  asl a
  ora mos_dbr7e16(cs_scene_scratch+12)
  sta mos_dbr7e16(scene+8),y
  /* large = size==16; job = j */
  lda mos_dbr7e16(cs_scene_scratch+10)
  cmp #16
  beq 3f
  lda #0
  bra 4f
3:
  lda #1
4:
  sta mos_dbr7e16(scene+9),y
  lda __rc10
  sta mos_dbr7e16(scene+10),y
  rep #32
  clc
  rts

/* void cs_scene_add_bands_asm(uint8_t first,uint8_t end)
 * add_band(scene[p].y, scene[p].large?16:8) of native_sprite_scene.c for
 * p = first..end-1: the 8-line bands a part covers (from 0 for y<0, to 223)
 * widen trial_first/trial_last and count one object and size/8 tile
 * fetches each. Every part here passed visible(), so y+size-1 >= 0.
 * First A, end RC2. Scratch: RC2..RC17. */
.section .text.cs_scene_add_bands_asm,"axB",@progbits
.globl cs_scene_add_bands_asm
cs_scene_add_bands_asm:
  and #mos16(255)
  sta __rc10                  /* p */
  lda __rc2
  and #mos16(255)
  sta __rc12                  /* end */
.Lab_part:
  lda __rc10
  cmp __rc12
  bcc .Lab_body
  rtl
.Lab_body:
  /* Y = p*11 */
  sta __rc14
  asl a
  asl a
  asl a
  clc
  adc __rc14
  adc __rc14
  adc __rc14
  tay
  lda #mos16(16)
  sta __rc16                  /* size */
  lda #mos16(2)
  sta __rc6                   /* tiles per band */
  lda mos_dbr7e16_word(scene+9),y
  and #mos16(255)
  bne .Lab_sized
  lda #mos16(8)
  sta __rc16
  lda #mos16(1)
  sta __rc6
.Lab_sized:
  /* first band: y<0 ? 0 : y>>3 */
  lda mos_dbr7e16_word(scene+6),y
  sta __rc4
  bpl .Lab_first_pos
  lda #mos16(0)
  bra .Lab_first_ready
.Lab_first_pos:
  lsr a
  lsr a
  lsr a
.Lab_first_ready:
  sta __rc8
  /* last band: min(y+size-1, 223) >> 3 */
  lda __rc4
  clc
  adc __rc16
  dec a
  cmp #mos16(224)
  bcc .Lab_last_ready
  lda #mos16(223)
.Lab_last_ready:
  lsr a
  lsr a
  lsr a
  sta __rc2
  sep #32
  lda __rc8
  cmp mos_dbr7e16(trial_first)
  bcs 1f
  sta mos_dbr7e16(trial_first)
1:
  lda __rc2
  cmp mos_dbr7e16(trial_last)
  bcc 2f
  beq 2f
  sta mos_dbr7e16(trial_last)
2:
  ldx __rc8
3:
  inc mos_dbr7e16(trial_objects),x
  lda mos_dbr7e16(trial_tiles),x
  clc
  adc __rc6
  sta mos_dbr7e16(trial_tiles),x
  inx
  cpx __rc2
  bcc 3b
  beq 3b
  rep #32
  inc __rc10
  jmp .Lab_part

/* uint16_t cs_scene_large_count_asm(uint8_t first,uint8_t end)
 * The number of 16x16 parts (scene[p].large) in scene[first..end).
 * First A, end RC2. Scratch: RC2..RC5. */
.section .text.cs_scene_large_count_asm,"axB",@progbits
.globl cs_scene_large_count_asm
cs_scene_large_count_asm:
  and #mos16(255)
  sta __rc4
  lda __rc2
  and #mos16(255)
  sec
  sbc __rc4
  beq 3f
  bcc 3f
  tax                         /* parts left */
  lda __rc4                   /* Y = first*11 */
  asl a
  asl a
  asl a
  clc
  adc __rc4
  adc __rc4
  adc __rc4
  tay
  stz __rc2
1:
  lda mos_dbr7e16_word(scene+9),y
  and #mos16(255)
  clc
  adc __rc2
  sta __rc2
  tya
  clc
  adc #mos16(11)
  tay
  dex
  bne 1b
  lda __rc2
  rtl
3:
  lda #mos16(0)
  rtl

/* void cs_scene_set_palettes_asm(uint8_t first,uint8_t end)
 * scene[p].properties |= jobs[scene[p].job].palette<<1 for p in [first,end).
 * First A, end RC2. Scratch: RC2..RC7. */
.section .text.cs_scene_set_palettes_asm,"axB",@progbits
.globl cs_scene_set_palettes_asm
cs_scene_set_palettes_asm:
  and #mos16(255)
  sta __rc4
  lda __rc2
  and #mos16(255)
  sec
  sbc __rc4
  beq 3f
  bcc 3f
  sta __rc6                   /* parts left */
  lda __rc4
  asl a
  asl a
  asl a
  clc
  adc __rc4
  adc __rc4
  adc __rc4
  tay
1:
  /* X = job*14 */
  lda mos_dbr7e16_word(scene+10),y
  and #mos16(255)
  asl a
  sta __rc2
  asl a
  asl a
  asl a
  sec
  sbc __rc2
  tax
  sep #32
  lda mos_dbr7e16(jobs+13),x
  asl a
  ora mos_dbr7e16(scene+8),y
  sta mos_dbr7e16(scene+8),y
  rep #32
  tya
  clc
  adc #mos16(11)
  tay
  dec __rc6
  bne 1b
3:
  rtl
/* void cs_scene_pin_scene_asm(void)
 * The rebuild's pin pass of cs_native_sprite_prepare, right after
 * cs_obj_cache_begin() (so cells_dirty is set and the free-cell map is not
 * touched): for every canonical part (block below CS_OBJ_MASKED),
 * tile = cs_obj_cache_pin(block): resident[block]-1, or CS_OBJ_NO_TILE when
 * the block is out of range or not resident; a resident large block marks
 * its two plan rows (3<<(tile&7), bytes tile>>3 and +2), a small one its bit.
 * RC4 mask, RC6 parts left, RC8 large, RC10 block, RC12 tile, RC14 offset. */
.section .text.cs_scene_pin_scene_asm,"axB",@progbits
.globl cs_scene_pin_scene_asm
cs_scene_pin_scene_asm:
  lda mos_dbr7e16(scene_count)
  and #mos16(255)
  bne 1f
  rtl
1:
  sta __rc6
  stz __rc14
.Lps_part:
  ldy __rc14
  lda mos_dbr7e16_word(scene),y
  bmi .Lps_next
  cmp mos24(cs_native_block_count)
  bcs .Lps_none
  sta __rc10
  stz __rc8
  cmp mos24(cs_native_large_block_count)
  bcs 2f
  inc __rc8
2:
  asl a
  tax
  lda mos24(cs_obj_resident),x
  beq .Lps_none
  dec a
  sta mos_dbr7e16_word(scene+2),y
  sta __rc12
  and #mos16(7)
  tax
  sep #32
  lda mos24(cs_scene_bits),x
  sta __rc4
  lda __rc8
  beq 3f
  lda __rc4
  asl a
  ora __rc4
  sta __rc4
3:
  rep #32
  lda __rc12
  lsr a
  lsr a
  lsr a
  tax
  sep #32
  lda __rc4
  ora mos_dbr7e16(cs_obj_plan),x
  sta mos_dbr7e16(cs_obj_plan),x
  lda __rc8
  beq 4f
  lda __rc4
  ora mos_dbr7e16(cs_obj_plan+2),x
  sta mos_dbr7e16(cs_obj_plan+2),x
4:
  rep #32
  bra .Lps_next
.Lps_none:
  lda #mos16(0xffff)
  sta mos_dbr7e16_word(scene+2),y
.Lps_next:
  lda __rc14
  clc
  adc #mos16(11)
  sta __rc14
  dec __rc6
  bne .Lps_part
  rtl
/* uint8_t cs_scene_assign_palette_asm(uint16_t sprite)
 * assign_palette of native_sprite_scene.c: the first of the preferred slot
 * then slots 0..5 whose owner is the sprite's palette or whose colours
 * agree on every colour both use (compatible); an empty slot takes the
 * palette's 16 colours, a shared one only the colours this sprite uses
 * (owner 255); the slot's mask gains them and becomes the palette's
 * preferred slot. Returns slot+1, or 255 (and counts a failure).
 * Sprite A. RC4 bits, RC6 words, RC10 palette, RC12 mask, RC14 pass,
 * RC16 slot. Far palettes through X (long,x), hardware colours through Y. */
.section .text.cs_scene_assign_palette_asm,"axB",@progbits
.globl cs_scene_assign_palette_asm
cs_scene_assign_palette_asm:
  pha
  asl a
  asl a
  asl a
  tax
  lda mos24(cs_native_sprites+6),x
  and #mos16(255)
  sta __rc10
  pla
  asl a
  tax
  lda mos24(cs_native_used_colors),x
  sta __rc12
  stz __rc14
.Lap_pass:
  lda __rc14
  cmp #mos16(7)
  bcc 1f
  jmp .Lap_fail
1:
  cmp #mos16(0)
  bne 2f
  ldx __rc10
  lda mos_dbr7e16(palette_preferred),x
  and #mos16(255)
  bra 3f
2:
  dec a
3:
  sta __rc16
  cmp #mos16(6)
  bcc 4f
  jmp .Lap_next
4:
  /* compatible(slot,palette,mask) */
  tax
  lda mos_dbr7e16(palette_owner),x
  and #mos16(255)
  cmp __rc10
  beq .Lap_ok
  lda __rc16
  asl a
  tax
  lda mos_dbr7e16_word(palette_masks),x
  and __rc12
  lsr a
  sta __rc4
  jsr .Lap_colour_xy
.Lap_cmp:
  lda __rc4
  beq .Lap_ok
  lsr a
  sta __rc4
  bcc 5f
  lda mos24(cs_native_palettes),x
  cmp mos_dbr7e16_word(cs_native_sprite_colors),y
  beq 5f
  jmp .Lap_next
5:
  inx
  inx
  iny
  iny
  bra .Lap_cmp
.Lap_ok:
  lda __rc16
  asl a
  tax
  lda mos_dbr7e16_word(palette_masks),x
  bne .Lap_shared
  /* An empty slot takes all 16 colours of the palette. */
  jsr .Lap_colour_xy
  dex
  dex
  dey
  dey
  lda #mos16(16)
  sta __rc6
6:
  lda mos24(cs_native_palettes),x
  sta mos_dbr7e16_word(cs_native_sprite_colors),y
  inx
  inx
  iny
  iny
  dec __rc6
  bne 6b
  sep #32
  ldx __rc16
  lda __rc10
  sta mos_dbr7e16(palette_owner),x
  rep #32
  bra .Lap_mask
.Lap_shared:
  ldx __rc16
  lda mos_dbr7e16(palette_owner),x
  and #mos16(255)
  cmp __rc10
  beq .Lap_mask
  /* Another owner: copy only this sprite's colours; the slot is shared. */
  lda __rc12
  lsr a
  sta __rc4
  jsr .Lap_colour_xy
7:
  lda __rc4
  beq 9f
  lsr a
  sta __rc4
  bcc 8f
  lda mos24(cs_native_palettes),x
  sta mos_dbr7e16_word(cs_native_sprite_colors),y
8:
  inx
  inx
  iny
  iny
  bra 7b
9:
  sep #32
  ldx __rc16
  lda #255
  sta mos_dbr7e16(palette_owner),x
  rep #32
.Lap_mask:
  lda __rc16
  asl a
  tax
  lda mos_dbr7e16_word(palette_masks),x
  ora __rc12
  sta mos_dbr7e16_word(palette_masks),x
  sep #32
  ldx __rc10
  lda __rc16
  sta mos_dbr7e16(palette_preferred),x
  rep #32
  lda __rc16
  inc a
  rtl
.Lap_next:
  inc __rc14
  jmp .Lap_pass
.Lap_fail:
  lda mos_dbr7e16_word(cs_native_sprite_palette_failures)
  inc a
  sta mos_dbr7e16_word(cs_native_sprite_palette_failures)
  lda #mos16(255)
  rtl
/* X = palette*32+2 (colour 1 of the far palette), Y = slot*32+2. */
.Lap_colour_xy:
  lda __rc10
  asl a
  asl a
  asl a
  asl a
  asl a
  clc
  adc #mos16(2)
  tax
  lda __rc16
  asl a
  asl a
  asl a
  asl a
  asl a
  clc
  adc #mos16(2)
  tay
  rts
/* uint8_t cs_scene_exact_add_asm(uint8_t first,uint8_t end,uint8_t mode)
 * Running exact per-scanline counts of a rebuild (exact_objects/exact_tiles,
 * 224 lines): every line a part of scene[first..end) covers (y clipped to
 * 0..223) gains one object and size/8 tile fetches.
 * mode 2: clear both tables first, add, return 1 (the accepted prefix);
 * mode 0: add, return 1 (a group the 8-line bands admitted);
 * mode 1: add, then if any line those parts cover holds more than 32
 * objects or 34 tiles, take the parts out again and return 0, else 1.
 * All 224 lines are checked after the add, so this is scene_exact_fits'
 * verdict for the scene with the candidate group. First A, end RC2, mode RC3. RC2..RC17 scratch:
 * RC4 lowest line, RC6 highest line+1, RC8 sign (1 add, 0 remove). */
.section .text.cs_scene_exact_add_asm,"axB",@progbits
.globl cs_scene_exact_add_asm
cs_scene_exact_add_asm:
  and #mos16(255)
  sta __rc10                  /* first */
  lda __rc2
  and #mos16(255)
  sta __rc12                  /* end */
  lda __rc3
  and #mos16(255)
  sta __rc14                  /* mode */
  cmp #mos16(2)
  bne 2f
  ldx #mos16(222)
1:
  stz mos_dbr7e16_word(exact_objects),x
  stz mos_dbr7e16_word(exact_tiles),x
  dex
  dex
  bpl 1b
2:
  lda #mos16(1)
  sta __rc8
  jsr .Lea_parts
  lda __rc14
  cmp #mos16(1)
  beq 3f
  lda #mos16(1)
  rtl
3:
  /* Check every line, as scene_exact_fits' recount does: admitted parts
   * can already exceed a line (the reference then rejects every later
   * group), so the candidate's own lines are not enough (lp6: 512 drops
   * in the maze were lost). Counts only grow, so the end state decides. */
  sep #32
  ldx #mos16(0)
4:
  cpx #mos16(224)
  bcs 6f
  lda mos_dbr7e16(exact_objects),x
  cmp #33
  bcs 5f
  lda mos_dbr7e16(exact_tiles),x
  cmp #35
  bcs 5f
  inx
  bra 4b
5:
  rep #32
  stz __rc8
  jsr .Lea_parts
  lda #mos16(0)
  rtl
6:
  rep #32
  lda #mos16(1)
  rtl
/* Add (RC8=1) or remove (RC8=0) the lines of scene[RC10..RC12); RC4/RC6
 * receive the lowest line and the highest line+1 covered. */
.Lea_parts:
  lda #mos16(224)
  sta __rc4
  stz __rc6
  lda __rc10
  sta __rc16                  /* p */
.Lea_part:
  lda __rc16
  cmp __rc12
  bcc 1f
  rts
1:
  sta __rc2
  asl a
  asl a
  asl a
  clc
  adc __rc2
  adc __rc2
  adc __rc2
  tay
  /* size and tiles per line */
  lda #mos16(16)
  sta __rc2
  ldx #mos16(2)
  lda mos_dbr7e16_word(scene+9),y
  and #mos16(255)
  bne 2f
  lda #mos16(8)
  sta __rc2
  ldx #mos16(1)
2:
  sep #32
  txa
  /* Not RC17: that is the high byte of the part index RC16. */
  sta mos_dbr7e16(cs_scene_scratch)
  rep #32
  /* last = min(y+size, 224) as a signed value; first = max(y, 0) */
  lda mos_dbr7e16_word(scene+6),y
  clc
  adc __rc2
  bmi .Lea_next
  cmp #mos16(225)
  bcc 3f
  lda #mos16(224)
3:
  sta __rc2                   /* last (exclusive) */
  lda mos_dbr7e16_word(scene+6),y
  bpl 4f
  lda #mos16(0)
4:
  cmp __rc2
  bcs .Lea_next
  tax
  cmp __rc4
  bcs 5f
  sta __rc4
5:
  lda __rc2
  cmp __rc6
  bcc 6f
  sta __rc6
6:
  sep #32
  lda __rc8
  beq .Lea_remove
7:
  inc mos_dbr7e16(exact_objects),x
  lda mos_dbr7e16(exact_tiles),x
  clc
  adc mos_dbr7e16(cs_scene_scratch)
  sta mos_dbr7e16(exact_tiles),x
  inx
  cpx __rc2
  bcc 7b
  rep #32
  bra .Lea_next
.Lea_remove:
  dec mos_dbr7e16(exact_objects),x
  lda mos_dbr7e16(exact_tiles),x
  sec
  sbc mos_dbr7e16(cs_scene_scratch)
  sta mos_dbr7e16(exact_tiles),x
  inx
  cpx __rc2
  bcc .Lea_remove
  rep #32
.Lea_next:
  inc __rc16
  bra .Lea_part

/* uint8_t cs_scene_assign_group_asm(uint8_t start,uint8_t count)
 * The rebuild's palette loop of native_sprite_scene.c when no flash,
 * crossfade or Core plan applies: for j = start..start+count-1 whose job is
 * not FIXED, jobs[j].palette = assign_palette(jobs[j].sprite) (through
 * cs_scene_assign_palette_asm); stops after storing 255 and returns 255,
 * else returns 0. In C the loop around each call cost about 1,500 clocks a
 * job (Jenka's ending maze). Start A, count RC2. RC18 j, RC20 end; the
 * palette routine uses RC4..RC17, X and Y. */
.section .text.cs_scene_assign_group_asm,"axB",@progbits
.globl cs_scene_assign_group_asm
cs_scene_assign_group_asm:
  and #mos16(255)
  sta __rc18
  lda __rc2
  and #mos16(255)
  clc
  adc __rc18
  sta __rc20
.Lag_next:
  lda __rc18
  cmp __rc20
  bcc .Lag_job
  lda #mos16(0)
  rtl
.Lag_job:
  /* X = j * 14 */
  asl a
  sta __rc4
  asl a
  asl a
  asl a
  sec
  sbc __rc4
  tax
  lda mos_dbr7e16_word(jobs+10),x
  and #mos16(0x80)
  bne .Lag_skip
  lda mos_dbr7e16_word(jobs),x
  jsl cs_scene_assign_palette_asm
  and #mos16(255)
  sta __rc4
  lda __rc18
  asl a
  sta __rc6
  asl a
  asl a
  asl a
  sec
  sbc __rc6
  tax
  sep #32
  lda __rc4
  sta mos_dbr7e16(jobs+13),x
  rep #32
  lda __rc4
  cmp #mos16(255)
  bne .Lag_skip
  rtl
.Lag_skip:
  inc __rc18
  bra .Lag_next
/* uint16_t cs_scene_next_group_asm(uint16_t g,uint16_t priority)
 * The rebuild's group scan of native_sprite_scene.c: the first index from g
 * on (below group_count) whose groups[].priority byte equals priority, else
 * group_count. The C loop header cost about 850 clocks a group (52 groups
 * an update in Jenka's ending maze). G A, priority X. RC2 g, RC4 priority. */
.section .text.cs_scene_next_group_asm,"axB",@progbits
.globl cs_scene_next_group_asm
cs_scene_next_group_asm:
  sta __rc2
  stx __rc4
.Lng_loop:
  lda mos_dbr7e16(group_count)
  and #mos16(255)
  cmp __rc2
  beq .Lng_done
  bcc .Lng_done
  lda __rc2
  asl a
  clc
  adc __rc2
  tax
  lda mos_dbr7e16_word(groups+2),x
  and #mos16(255)
  cmp __rc4
  beq .Lng_done
  inc __rc2
  bra .Lng_loop
.Lng_done:
  lda __rc2
  rtl

/* uint16_t cs_scene_next_request_asm(uint16_t p)
 * The request pass of native_sprite_scene.c: the first part index from p on
 * (below scene_count) whose block is not CS_OBJ_NO_TILE and whose tile is
 * CS_OBJ_NO_TILE, else scene_count. P A. RC2 p, X part offset. */
.section .text.cs_scene_next_request_asm,"axB",@progbits
.globl cs_scene_next_request_asm
cs_scene_next_request_asm:
  sta __rc2
  /* X = p * 11 */
  asl a
  asl a
  clc
  adc __rc2
  asl a
  clc
  adc __rc2
  tax
.Lnr_loop:
  lda mos_dbr7e16(scene_count)
  and #mos16(255)
  cmp __rc2
  beq .Lnr_done
  bcc .Lnr_done
  lda mos_dbr7e16_word(scene),x
  cmp #mos16(0xffff)
  beq .Lnr_next
  lda mos_dbr7e16_word(scene+2),x
  cmp #mos16(0xffff)
  beq .Lnr_done
.Lnr_next:
  inc __rc2
  txa
  clc
  adc #mos16(11)
  tax
  bra .Lnr_loop
.Lnr_done:
  lda __rc2
  rtl

.section .text.cs_fill_words_asm,"axB",@progbits
.globl cs_fill_words_asm
/* (uint16_t address, uint16_t word, uint16_t count), src/native_fill.h: sixteen
 * words at a time, then the rest one by one. */
cs_fill_words_asm:
  stx __rc2                      /* word */
  tax
  tya
  and #mos16(15)
  sta __rc6                      /* words after the last sixteen */
  tya
  lsr a
  lsr a
  lsr a
  lsr a
  tay
  beq 2f
  lda __rc2
1:
.irp at,0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30
  sta 0x7e0000+\at,x
.endr
  txa
  clc
  adc #mos16(32)
  tax
  lda __rc2
  dey
  bne 1b
2:
  ldy __rc6
  beq 4f
  lda __rc2
3:
  sta 0x7e0000,x
  inx
  inx
  dey
  bne 3b
4:
  rtl

.section .text.cs_dialog_row_asm,"axB",@progbits
.globl cs_dialog_row_asm
/* (uint16_t from, uint16_t to), src/native_dialogue.c: map */
cs_dialog_row_asm:
  txy
  tax
.irp at,0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30,32,34,36,38,40,42,44,46,48,50
  lda mos24(cs_dialog_cells+\at),x
  sta mos_dbr7e16_word(scr_txt_font_map+\at),y
.endr
  rtl

.section .text.cs_dialog_fill_asm,"axB",@progbits
.globl cs_dialog_fill_asm
/* uint8_t (uint16_t group, uint16_t which, uint16_t line), src/native_dialogue.c:
 * fill_tiles. RC6 tiles to do, RC8 line, RC10 those that changed, RC12 the
 * tile's bit. */
cs_dialog_fill_asm:
  stx __rc6
  sty __rc8
  xba                            /* 128 bytes a group */
  lsr a
  tax
  stz __rc10
  lda #mos16(1)
  sta __rc12
1:
  lsr __rc6
  bcc 4f
  lda __rc8
.irp at,0,2,4,6,8,10,12,14
  cmp mos24(cs_dialog_pixels+\at),x
  bne 3f
.endr
  bra 4f
3:
.irp at,0,2,4,6,8,10,12,14
  sta mos24(cs_dialog_pixels+\at),x
.endr
  lda __rc12
  tsb __rc10
4:
  txa
  clc
  adc #mos16(16)
  tax
  asl __rc12
  lda __rc6
  bne 1b
  lda __rc10
  rtl

/* void (uint16_t group, uint16_t which), src/native_dialogue.c: rise. The
 * chosen tiles of a column take the ones two further down, the last two become
 * blank. RC6 tiles to do. Nothing is written before it is read. */
.section .text.cs_dialog_rise_asm,"axB",@progbits
.globl cs_dialog_rise_asm
cs_dialog_rise_asm:
  stx __rc6
  xba                            /* 128 bytes a column */
  lsr a
  tax
1:
  lsr __rc6
  bcc 7f
  txa
  and #mos16(0x60)
  cmp #mos16(0x60)               /* the last two of eight tiles */
  beq 5f
.irp at,0,2,4,6,8,10,12,14
  lda mos24(cs_dialog_pixels+\at+32),x
  sta mos24(cs_dialog_pixels+\at),x
.endr
  bra 7f
5:
  lda #mos16(0xff00)
.irp at,0,2,4,6,8,10,12,14
  sta mos24(cs_dialog_pixels+\at),x
.endr
7:
  txa
  clc
  adc #mos16(16)
  tax
  lda __rc6
  bne 1b
  rtl

/* uint16_t cs_dialog_glyph_asm(uint16_t place,uint16_t shift,
 *     const uint8_t *font,uint16_t rows)
 * Draws rows lines of a glyph in color 1 from byte place of the canvas on, its
 * bits shifted left by 1 to 8 over the two tile columns. Returns 1 when the left
 * column changed, 2 the right one, 3 both.
 * RC6 rows left, RC8 where to enter the shifts, RC10 changes, RC12 the shifted
 * line, RC14 one column's ink, RC16 the same in the other plane. */
.section .text.cs_dialog_glyph_asm,"axB",@progbits
.globl cs_dialog_glyph_asm
cs_dialog_glyph_asm:
  sty __rc6
  stx __rc8
  tax
  per .Lglyph_shifted-1
  pla
  sec
  sbc __rc8                      /* one byte for each shift */
  sta __rc8
  stz __rc10
  ldy #mos16(0)
.Lglyph_line:
  lda [__rc2],y
  and #mos16(0xff)
  beq .Lglyph_next
  pei (__rc8)
  rts                            /* to the shifts still wanted */
.rept 8
  asl
.endr
.Lglyph_shifted:
  sta __rc12
  and #mos16(0xff00)
  beq 1f
  sta __rc16
  xba
  ora mos24(cs_dialog_pixels),x
  ora __rc16
  eor __rc16
  cmp mos24(cs_dialog_pixels),x
  beq 1f
  sta mos24(cs_dialog_pixels),x
  lda #mos16(1)
  tsb __rc10
1:
  lda __rc12
  and #mos16(0xff)
  beq .Lglyph_next
  sta __rc14
  xba
  sta __rc16
  lda __rc14
  ora mos24(cs_dialog_pixels+128),x
  ora __rc16
  eor __rc16
  cmp mos24(cs_dialog_pixels+128),x
  beq .Lglyph_next
  sta mos24(cs_dialog_pixels+128),x
  lda #mos16(2)
  tsb __rc10
.Lglyph_next:
  inx
  inx
  iny
  dec __rc6
  bne .Lglyph_line
  lda __rc10
  rtl
