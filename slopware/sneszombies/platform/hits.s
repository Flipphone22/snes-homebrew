; Nonlethal hit state, random blood velocity and exact particle ordering.
; Lethal hits return to the existing C kill/progression/drop rules.
.section .bss,"aw",@nobits
hit_actor: .zero 2
hit_seed: .zero 2
.section .text,"ax",@progbits
.global native_hit
native_hit:
 .byte 0x22
 .short .Lhit_far-0x0b0000
 .byte 0x8b
 rts
.Lhit_effect:
 sep #$30
 jsr native_effect_spawn
 rep #$30
 rtl
.Lhit_stain:
 sep #$30
 jsr native_stain
 rep #$30
 rtl
.section .render_helpers,"ax",@progbits
.Lhit_far:
 rep #$30
 lda !hit_index
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 stx !hit_actor
 lda 0,x
 sta !particle_x
 lda 2,x
 sta !particle_y
 lda !g+14
 sta !hit_seed
 .rept 7
 asl a
 .endr
 eor !hit_seed
 sta !hit_seed
 .rept 9
 lsr a
 .endr
 eor !hit_seed
 sta !hit_seed
 xba
 .byte 0x29,0,255
 eor !hit_seed
 sta !g+14
 sta $4204
 sep #$20
 lda #3
 sta $4206
 .rept 8
 nop
 .endr
 lda $4216
 sta !particle_dx
 lda !hit_dx
 asl a
 clc
 adc !particle_dx
 dec a
 sta !particle_dx
 lda !hit_dy
 asl a
 dec a
 sta !particle_dy
 lda #1
 sta !particle_kind
 rep #$20
 .byte 0x22
 .short .Lhit_effect
 .byte 0x80
 sep #$20
 lda !hit_dx
 eor #255
 inc a
 sta !particle_dx
 lda #1
 sta !particle_dy
 rep #$20
 .byte 0x22
 .short .Lhit_effect
 .byte 0x80
 .byte 0x22
 .short .Lhit_stain
 .byte 0x80
 ldx !hit_actor
 lda 4,x
 .byte 0x29,255,0
 cmp !hit_damage
 bcc .Lhit_kill
 beq .Lhit_kill
 sec
 sbc !hit_damage
 sep #$20
 sta 4,x
 lda !hit_dx
 beq .Lhit_power_ready
 lda !hit_dy
 beq .Lhit_power_ready
 lda !hit_power
 asl a
 clc
 adc !hit_power
 clc
 adc #2
 lsr a
 lsr a
 sta !hit_power
.Lhit_power_ready:
 lda !hit_dx
 sta $4202
 lda !hit_power
 sta $4203
 .rept 4
 nop
 .endr
 lda $4216
 sta 7,x
 lda !hit_dy
 sta $4202
 lda !hit_power
 sta $4203
 .rept 4
 nop
 .endr
 lda $4216
 sta 8,x
 lda !hit_power
 clc
 adc #12
 sta 9,x
 lda #4
 sta 10,x
 rep #$20
 .byte 0xa9,0,0
 sep #$30
 rtl
.Lhit_kill:
 .byte 0xa9,1,0
 sep #$30
 rtl

.section .text,"ax",@progbits
.global native_damage
native_damage:
 .byte 0x22
 .short native_damage_far-0x0b0000
 .byte 0x8b
 rts
.Ldamage_kill:
 sep #$30
 jsr game_finish_hit
 rep #$30
 rtl
.section .render_helpers,"ax",@progbits
.global native_damage_far
native_damage_far:
 rep #$30
 ldx !hit_index
 sep #$20
 lda #1
 sta !enemy_visual_dirty,x
 rep #$20
 txa
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 4,x
 .byte 0x29,255,0
 beq .Ldamage_done
 phx
 lda !g+24
 .byte 0x29,255,0
 tax
 .byte 0xbf
 .short recoil_scale-0x0b0000
 .byte 0x8b
 sep #$20
 sta $4202
 lda !hit_power
 sta $4203
 .rept 4
 nop
 .endr
 rep #$20
 lda $4216
 clc
 .byte 0x69,4,0
 lsr a
 lsr a
 lsr a
 sep #$20
 sta !hit_power
 rep #$20
 plx
 .byte 0x22
 .short .Lhit_far-0x0b0000
 .byte 0x8b
 rep #$30
 .byte 0x29,255,0
 beq .Ldamage_sound
 .byte 0x22
 .short .Ldamage_kill
 .byte 0x80
 bra .Ldamage_done
.Ldamage_sound:
 lda !g+31
 .byte 0x29,255,0
 tax
 .byte 0xbf
 .short .Ldamage_priority-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 .byte 0xc9,3,0
 bcs .Ldamage_done
 sep #$20
 lda #2
 sta !g+31
.Ldamage_done:
 sep #$30
 rtl
.Ldamage_priority: .byte 0,3,2,5,4,6,3,3,3,3,1,3,1,3

.section .render_helpers,"ax",@progbits
recoil_scale:
 .byte 8,8,8,8,8,8,8,8,8,8,7,7,7,7,7,7,7,7,7,7,6,6,6,6,6,6,6,6,6,6,5,5,5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4
