; Players, projectiles and effects share a native small-sprite emitter.
.section .zp.bss,"aw",@nobits
mi_ptr: .zero 2
mi_i: .zero 2
mi_shown: .zero 2
mi_attr: .zero 2
obj_left: .zero 2
obj_top: .zero 2
obj_tile: .zero 2
obj_tmp: .zero 2
.section .rodata,"a",@progbits
object_high_bits: .byte 1,4,16,64
projectile_frames: .byte 32,16,22,32,50,32,32,40,32,51,32,46
grenade_arc: .byte 0,5,9,13,16,19,21,23,24,23,21,19,16,13,9,5,0,3,5,6,7,6,5,3,0,2,3,2,1,0,0,0
.section .text,"ax",@progbits
.global native_misc
native_misc:
 .byte 0x22
 .short .Lbridge_native_misc-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lbridge_native_misc:
 .byte 0x20
 .short .Lfar_native_misc-0x0b0000
 rtl
.section .render_helpers,"ax",@progbits
.Lfar_native_misc:
 rep #$30
 lda !g+4
 .byte 0x29,255,0
 tax
 .byte 0xbf,0,0x82,0x8b
 .byte 0x29,255,0
 .byte 0x85,obj_tmp
 lda !g+4
 xba
 .byte 0x29,255,0
 tax
 .byte 0xbf,0,0x83,0x8b
 .byte 0x29,255,0
 clc
 .byte 0x65,obj_tmp
 .byte 0xc9,96,0
 bcc .Lmi_phase
 sec
 .byte 0xe9,96,0
.Lmi_phase:
 sep #$20
 sta !enemy_start
 rep #$20
 lda !g+4
 lsr a
 lsr a
 lsr a
 .byte 0x29,1,0
 sep #$20
 sta !enemy_anim
 rep #$20
 .byte 0x64,mi_i
 .byte 0xa9
 .short g+1668
 .byte 0x85,mi_ptr
.Lmi_player:
 .byte 0xa4,mi_i
 lda !g+3259,y
 .byte 0x29,255,0
 tax
 lda !character_palettes,x
 .byte 0x29,255,0
 asl a
 xba
 .byte 0x09,0,0x30
 .byte 0x85,mi_attr
 .byte 0xa6,mi_ptr
 lda 5,x
 .byte 0x29,255,0
 bne .Lmi_living
 .byte 0xa9,63,0
 bra .Lmi_playerframe
.Lmi_living:
 lda 8,x
 .byte 0x29,255,0
 beq .Lmi_playerwalk
 lda !g+4
 .byte 0x29,3,0
 beq .Lmi_playernext
.Lmi_playerwalk:
 lda 4,x
 .byte 0x29,255,0
 asl a
 .byte 0x85,obj_tmp
 lda !enemy_start
 .byte 0x29,255,0
 tax
 .byte 0xbf,0x80,0x84,0x8b
 .byte 0x29,255,0
 .byte 0x05,obj_tmp
.Lmi_playerframe:
 .byte 0x20
 .short .Lmi_frame-0x0b0000
 .byte 0x20
 .short .Lmi_coords-0x0b0000
 .byte 0x20
 .short .Lmi_draw-0x0b0000
.Lmi_playernext:
 .byte 0xe6,mi_i
 .byte 0xa5,mi_i
 .byte 0xc9,2,0
 beq .Lmi_bullets
 lda !g+21
 .byte 0x29,255,0
 beq .Lmi_bullets
 .byte 0xa5,mi_ptr
 clc
 .byte 0x69,36,0
 .byte 0x85,mi_ptr
 .byte 0x4c
 .short .Lmi_player-0x0b0000
.Lmi_bullets:
 .byte 0x64,mi_i
 .byte 0xa9
 .short g+2796
 .byte 0x85,mi_ptr
.Lmi_bullet:
 .byte 0xa6,mi_ptr
 lda 6,x
 .byte 0x29,255,0
 bne .Lmi_bulletlive
 .byte 0x4c
 .short .Lmi_bulletnext-0x0b0000
.Lmi_bulletlive:
 .byte 0xa9,0,0x30
 .byte 0x85,mi_attr
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 bne .Lmi_bulletkind
 .byte 0xa9,0,0x32
 .byte 0x85,mi_attr
.Lmi_bulletkind:
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bne .Lmi_playerbullet
 .byte 0xa9,23,0
 .byte 0x4c
 .short .Lmi_bulletframe-0x0b0000
.Lmi_playerbullet:
 lda 7,x
 .byte 0x29,255,0
 .byte 0xc9,7,0
 beq .Lmi_directional
 .byte 0xc9,4,0
 bne .Lmi_notgrenade
 .byte 0x4c
 .short .Lmi_grenade-0x0b0000
.Lmi_notgrenade:
 .byte 0xc9,9,0
 bne .Lmi_notrail
 .byte 0x4c
 .short .Lmi_rail-0x0b0000
.Lmi_notrail:
 .byte 0xc9,0,0
 beq .Lmi_directional
 .byte 0xc9,1,0
 beq .Lmi_directional
 .byte 0xc9,2,0
 beq .Lmi_pellet
 .byte 0xa9,46,0
 .byte 0x4c
 .short .Lmi_bulletframe-0x0b0000
.Lmi_pellet:
 .byte 0xa9,22,0
 .byte 0x4c
 .short .Lmi_bulletframe-0x0b0000
.Lmi_directional:
 ; Four orientations keep projectiles legible without any extra OAM slots.
 tax
 lda !projectile_frames,x
 .byte 0x29,255,0
 .byte 0x85,obj_tmp
 .byte 0xa6,mi_ptr
 lda 4,x
 .byte 0x29,255,0
 beq .Lmi_projectilevertical
 lda 5,x
 .byte 0x29,255,0
 beq .Lmi_projectilehorizontal
 lda 4,x
 eor 5,x
 .byte 0x29,128,0
 beq .Lmi_projectiledown
 .byte 0xa9,3,0
 bra .Lmi_projectileorient
.Lmi_projectiledown:
 .byte 0xa9,2,0
 bra .Lmi_projectileorient
.Lmi_projectilevertical:
 .byte 0xa9,1,0
 bra .Lmi_projectileorient
.Lmi_projectilehorizontal:
 .byte 0xa9,0,0
.Lmi_projectileorient:
 clc
 .byte 0x65,obj_tmp
 .byte 0x85,obj_tmp
 lda 7,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 bne .Lmi_uzi_remapped
 .byte 0xa5,obj_tmp
 .byte 0xc9,18,0
 bcc .Lmi_uzi_remapped
 clc
 .byte 0x69,30,0
 .byte 0x85,obj_tmp
.Lmi_uzi_remapped:
 ; Reverse the rocket, including its integrated flame, with its velocity.
 lda 7,x
 .byte 0x29,255,0
 .byte 0xc9,7,0
 bne .Lmi_projectilefinish
 lda 4,x
 .byte 0x29,255,0
 beq .Lmi_projectileflipvertical
 .byte 0x29,128,0
 beq .Lmi_projectilefinish
 .byte 0xa5,mi_attr
 .byte 0x09,0,0xc0
 .byte 0x85,mi_attr
 bra .Lmi_projectilefinish
.Lmi_projectileflipvertical:
 lda 5,x
 .byte 0x29,128,0
 beq .Lmi_projectilefinish
 .byte 0xa5,mi_attr
 .byte 0x09,0,0x80
 .byte 0x85,mi_attr
.Lmi_projectilefinish:
 .byte 0xa5,obj_tmp
 .byte 0x4c
 .short .Lmi_bulletframe-0x0b0000
.Lmi_grenade:
 .byte 0xa9,50,0
 bra .Lmi_bulletframe
.Lmi_rail:
 lda 4,x
 .byte 0x29,255,0
 beq .Lmi_vertical
 lda 5,x
 .byte 0x29,255,0
 beq .Lmi_horizontal
 lda 4,x
 eor 5,x
 .byte 0x29,128,0
 beq .Lmi_diagonal
 .byte 0xa9,62,0
 bra .Lmi_bulletframe
.Lmi_diagonal:
 .byte 0xa9,61,0
 bra .Lmi_bulletframe
.Lmi_horizontal:
 .byte 0xa9,51,0
 bra .Lmi_bulletframe
.Lmi_vertical:
 .byte 0xa9,60,0
.Lmi_bulletframe:
 .byte 0x20
 .short .Lmi_frame-0x0b0000
 .byte 0x20
 .short .Lmi_coords-0x0b0000
 .byte 0xa6,mi_ptr
 lda 7,x
 .byte 0x29,255,0
 .byte 0xc9,4,0
 bne .Lmi_bulletdraw
 lda 9,x
 .byte 0x29,255,0
 .byte 0xc9,32,0
 bcs .Lmi_bulletdraw
 tax
 lda !grenade_arc,x
 .byte 0x29,255,0
.Lmi_arc:
 .byte 0x85,obj_tmp
 .byte 0xa5,obj_top
 .byte 0xc5,obj_tmp
 bcc .Lmi_bulletdraw
 .byte 0xe5,obj_tmp
 .byte 0x85,obj_top
.Lmi_bulletdraw:
 .byte 0x20
 .short .Lmi_draw-0x0b0000
.Lmi_bulletnext:
 .byte 0xe6,mi_i
 .byte 0xa5,mi_i
 .byte 0xc9,24,0
 beq .Lmi_effects
 .byte 0xa5,mi_ptr
 clc
 .byte 0x69,11,0
 .byte 0x85,mi_ptr
 .byte 0x4c
 .short .Lmi_bullet-0x0b0000
.Lmi_effects:
 .byte 0x64,mi_i
 .byte 0x64,mi_shown
 .byte 0xa9
 .short g+3060
 .byte 0x85,mi_ptr
.Lmi_effect:
 .byte 0xa6,mi_ptr
 lda 6,x
 .byte 0x29,255,0
 bne .Lmi_effectlive
 .byte 0x4c
 .short .Lmi_effectnext-0x0b0000
.Lmi_effectlive:
 lda 0,x
 sec
 sbc !g+32
 clc
 .byte 0x69,15,0
 .byte 0xc9,31,1
 bcc .Lmi_effectx
 .byte 0x4c
 .short .Lmi_effectnext-0x0b0000
.Lmi_effectx:
 lda 2,x
 sec
 sbc !g+34
 clc
 .byte 0x69,15,0
 .byte 0xc9,207,0
 bcc .Lmi_effecty
 .byte 0x4c
 .short .Lmi_effectnext-0x0b0000
.Lmi_effecty:
 lda 7,x
 .byte 0x29,255,0
 beq .Lmi_explosion
 .byte 0xa9,0,0x3a
 .byte 0x85,mi_attr
 lda 6,x
 .byte 0x29,255,0
 .byte 0x85,obj_tmp
 .byte 0xa9,16,0
 sec
 .byte 0xe5,obj_tmp
 lsr a
 lsr a
 clc
 .byte 0x69,56,0
 bra .Lmi_effectframe
.Lmi_explosion:
 .byte 0xa9,0,0x30
 .byte 0x85,mi_attr
 lda 6,x
 .byte 0x29,255,0
 .byte 0x85,obj_tmp
 .byte 0xa9,10,0
 sec
 .byte 0xe5,obj_tmp
 tax
 .byte 0xbf,0xe0,0x84,0x8b
 .byte 0x29,255,0
 clc
 .byte 0x69,52,0
.Lmi_effectframe:
 .byte 0x20
 .short .Lmi_frame-0x0b0000
 .byte 0x20
 .short .Lmi_coords-0x0b0000
 .byte 0xe6,mi_shown
 .byte 0x20
 .short .Lmi_draw-0x0b0000
.Lmi_effectnext:
 .byte 0xe6,mi_i
 .byte 0xa5,mi_i
 .byte 0xc9,24,0
 beq .Lmi_done
 .byte 0xa5,mi_shown
 .byte 0xc9,6,0
 beq .Lmi_done
 .byte 0xa5,mi_ptr
 clc
 .byte 0x69,8,0
 .byte 0x85,mi_ptr
 .byte 0x4c
 .short .Lmi_effect-0x0b0000
.Lmi_done:
 sep #$30
 rts
.Lmi_frame:
 asl a
 tax
 .byte 0xbf,0,0x84,0x8b
 .byte 0x05,mi_attr
 .byte 0x85,obj_tile
 rts
.Lmi_coords:
 .byte 0xa6,mi_ptr
 lda 0,x
 .byte 0x85,obj_left
 lda 2,x
 .byte 0x85,obj_top
 rts
.Lmi_draw:
 .byte 0xa5,obj_left
 sec
 sbc !g+32
 sec
 .byte 0xe9,8,0
 .byte 0x85,obj_left
 .byte 0xa5,obj_top
 sec
 sbc !g+34
 clc
 .byte 0x69,24,0
 .byte 0x85,obj_top
 ; Fall through to the common emitter.
.Lobj_emit:
 .byte 0xa5,obj_left
 clc
 .byte 0x69,31,0
 .byte 0xc9,31,1
 bcc .Lobj_x
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_x:
 .byte 0xa5,obj_top
 .byte 0xc9,208,0
 bcc .Lobj_yhigh
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_yhigh:
 .byte 0xc9,1,0
 bcs .Lobj_y
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_y:
 lda !sprites
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lobj_space
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_space:
 .byte 0xa5,obj_top
 lsr a
 lsr a
 lsr a
 tax
 sep #$20
 lda !scanline_tiles,x
 cmp #31
 bcc .Lobj_band0
 rep #$20
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_band0:
 lda !scanline_tiles+1,x
 cmp #31
 bcc .Lobj_band1
 rep #$20
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_band1:
 rep #$20
 .byte 0xa5,obj_top
 .byte 0x29,7,0
 beq .Lobj_two
 sep #$20
 lda !scanline_tiles+2,x
 cmp #31
 bcc .Lobj_band2
 rep #$20
 .byte 0x4c
 .short .Lobj_no-0x0b0000
.Lobj_band2:
 clc
 adc #2
 sta !scanline_tiles+2,x
 rep #$20
.Lobj_two:
 lda !scanline_tiles,x
 clc
 .byte 0x69,2,2
 sta !scanline_tiles,x
 lda !sprites
 .byte 0x29,255,0
 asl a
 asl a
 tax
 .byte 0xa5,obj_left
 .byte 0x29,255,0
 .byte 0x85,obj_tmp
 .byte 0xa5,obj_top
 xba
 .byte 0x05,obj_tmp
 sta !oam,x
 .byte 0xa5,obj_tile
 sta !oam+2,x
 .byte 0xa5,obj_left
 .byte 0x29,0,1
 beq .Lobj_written
 lda !sprites
 .byte 0x29,3,0
 tax
 sep #$20
 lda !object_high_bits,x
 .byte 0x85,obj_tmp
 rep #$20
 lda !sprites
 .byte 0x29,255,0
 lsr a
 lsr a
 tax
 sep #$20
 lda !oam+512,x
 .byte 0x05,obj_tmp
 sta !oam+512,x
.Lobj_written:
 sep #$20
 inc !sprites
 rep #$20
 .byte 0xa9,1,0
 rts
.Lobj_no:
 .byte 0xa9,0,0
 rts


.section .text,"ax",@progbits
; Same particle lifetime, signed movement, bounds and four-tick drag as C.
; Called from the WRAM simulation overlay; execute the pool in FastROM.
.section .text,"ax",@progbits
.global native_effects
native_effects:
 .byte 0x22
 .short .Lfx_far
 .byte 0x80
 rts
.Lfx_far:
 jsr .Lfx_run
 rtl
.Lfx_run:
 rep #$30
 stz !effect_cursor
 stz !shot_cursor
 .byte 0xa9
 .short g+3060
 .byte 0x85,mi_ptr
 .byte 0x64,mi_i
.Lfx_actor:
 .byte 0xa6,mi_ptr
 sep #$20
 lda 6,x
 bne .Lfx_live
 rep #$20
 jmp .Lfx_next
.Lfx_live:
 dec a
 sta 6,x
 lda 7,x
 bne .Lfx_blood
 rep #$20
 jmp .Lfx_next
.Lfx_blood:
 rep #$20
 lda 4,x
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lfx_positivex
 .byte 0x09,0,255
.Lfx_positivex:
 clc
 adc 0,x
 .byte 0xc9,0,2
 bcs .Lfx_boundx
 sta 0,x
.Lfx_boundx:
 lda 5,x
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lfx_positivey
 .byte 0x09,0,255
.Lfx_positivey:
 clc
 adc 2,x
 .byte 0xc9,128,1
 bcs .Lfx_boundy
 sta 2,x
.Lfx_boundy:
 lda !g+4
 .byte 0x29,3,0
 bne .Lfx_next
 sep #$20
 lda 4,x
 beq .Lfx_dragdone4
 bmi .Lfx_dragnegative4
 dec a
 bra .Lfx_dragstore4
.Lfx_dragnegative4:
 inc a
.Lfx_dragstore4:
 sta 4,x
.Lfx_dragdone4:
 lda 5,x
 beq .Lfx_dragdone5
 bmi .Lfx_dragnegative5
 dec a
 bra .Lfx_dragstore5
.Lfx_dragnegative5:
 inc a
.Lfx_dragstore5:
 sta 5,x
.Lfx_dragdone5:
 rep #$20
.Lfx_next:
 .byte 0xa5,mi_ptr
 clc
 .byte 0x69,8,0
 .byte 0x85,mi_ptr
 .byte 0xe6,mi_i
 .byte 0xa5,mi_i
 .byte 0xc9,24,0
 bcs .Lfx_done
 jmp .Lfx_actor
.Lfx_done:
 sep #$30
 rts

; Allocate the same first free particle slot in actor order.
.section .text,"ax",@progbits
.section .bss,"aw",@nobits
.global effect_cursor
effect_cursor: .zero 2
.section .text,"ax",@progbits
.global native_effect_spawn
native_effect_spawn:
 rep #$30
 ldx !effect_cursor
 bne .Lspawn_cursor
 .byte 0xa2
 .short g+3060
.Lspawn_cursor:
 .byte 0xe0
 .short g+3252
 bcs .Lspawn_full
.Lspawn_slot:
 sep #$20
 lda 6,x
 beq .Lspawn_free
 rep #$20
 txa
 clc
 .byte 0x69,8,0
 tax
 .byte 0xe0
 .short g+3252
 bcc .Lspawn_slot
.Lspawn_full:
 stx !effect_cursor
 sep #$30
 rts
.Lspawn_free:
 lda !particle_kind
 sta 7,x
 beq .Lspawn_explosion
 lda #16
 bra .Lspawn_life
.Lspawn_explosion:
 lda #10
.Lspawn_life:
 sta 6,x
 lda !particle_dx
 sta 4,x
 lda !particle_dy
 sta 5,x
 rep #$20
 lda !particle_x
 sta 0,x
 lda !particle_y
 sta 2,x
 txa
 clc
 .byte 0x69,8,0
 sta !effect_cursor
 sep #$30
 rts

; Increment the original three blood bitplanes, including saturated stains.
.section .rodata,"a",@progbits
particle_masks: .byte 1,2,4,8,16,32,64,128
.section .text,"ax",@progbits
.global native_stain
native_stain:
 rep #$30
 lda !particle_y
 .byte 0xc9,128,1
 bcc .Lstain_y
 jmp .Lstain_done
.Lstain_y:
 .byte 0x29,240,1
 asl a
 .byte 0x85,obj_tmp
 lda !particle_x
 .byte 0xc9,0,2
 bcc .Lstain_x
 jmp .Lstain_done
.Lstain_x:
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,obj_tmp
 sta !world_cell
 .byte 0x85,obj_tile
 .byte 0x29,7,0
 tax
 sep #$20
 lda !particle_masks,x
 .byte 0x85,obj_tmp
 eor #255
 .byte 0x85,obj_tmp+1
 rep #$20
 .byte 0xa5,obj_tile
 lsr a
 lsr a
 lsr a
 tax
 sep #$20
 lda !g+1572,x
 .byte 0x25,obj_tmp
 bne .Lstain_present
 lda !g+1572,x
 .byte 0x05,obj_tmp
 sta !g+1572,x
 lda !g+3594,x
 .byte 0x25,obj_tmp+1
 sta !g+3594,x
 lda !g+3690,x
 .byte 0x25,obj_tmp+1
 sta !g+3690,x
 bra .Lstain_dirty
.Lstain_present:
 lda !g+3594,x
 .byte 0x25,obj_tmp
 beq .Lstain_setlow
 lda !g+3690,x
 .byte 0x25,obj_tmp
 bne .Lstain_done
 lda !g+3594,x
 .byte 0x25,obj_tmp+1
 sta !g+3594,x
 lda !g+3690,x
 .byte 0x05,obj_tmp
 sta !g+3690,x
 bra .Lstain_dirty
.Lstain_setlow:
 lda !g+3594,x
 .byte 0x05,obj_tmp
 sta !g+3594,x
.Lstain_dirty:
 lda #1
 sta !g+30
 sep #$30
 jmp native_world_dirty
.Lstain_done:
 sep #$30
 rts
