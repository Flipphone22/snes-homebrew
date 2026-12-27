; First-free projectile allocation with the original life, flags, vector
; and rail-mask rules. Failed allocations leave every Game byte unchanged.
.section .bss,"aw",@nobits
shot_flags: .zero 2
shot_life: .zero 2
shot_damage: .zero 2
shot_vector: .zero 2
.global shot_cursor
shot_cursor: .zero 2
.section .text,"ax",@progbits
.global native_shot
native_shot:
 .byte 0x22
 .short .Lshot_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lshot_far:
 rep #$30
 lda !shot_cursor
 .byte 0xc9,24,0
 bcc .Lshot_cursor_valid
 sep #$30
 lda #0
 rtl
.Lshot_cursor_valid:
 tay
 asl a
 sta !shot_flags
 asl a
 asl a
 clc
 adc !shot_flags
 clc
 adc !shot_cursor
 clc
 .byte 0x69
 .short g+2796
 tax
.Lshot_find:
 lda 6,x
 .byte 0x29,255,0
 beq .Lshot_free
 txa
 clc
 .byte 0x69,11,0
 tax
 iny
 .byte 0xc0,24,0
 bcc .Lshot_find
 sty !shot_cursor
 sep #$30
 lda #0
 rtl
.Lshot_free:
 tya
 inc a
 sta !shot_cursor
 phx
 phy
 lda !shot_kind
 .byte 0x29,255,0
 .byte 0xc9,10,0
 bcs .Lshot_no_flags
 asl a
 tax
 lda !g+3267,x
 bra .Lshot_flags_ready
.Lshot_no_flags:
 .byte 0xa9,0,0
.Lshot_flags_ready:
 sta !shot_flags
 lda !shot_kind
 .byte 0x29,255,0
 tax
 .byte 0xbf
 .short .Lshot_lives-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 sta !shot_life
 .byte 0xbf
 .short .Lshot_damage_values-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 sta !shot_damage
 lda !shot_kind
 .byte 0x29,255,0
 .byte 0xc9,4,0
 beq .Lshot_damage_flags
 lda !shot_flags
 .byte 0x29,128,0
 beq .Lshot_long
 .byte 0xa9,100,0
 sta !shot_life
 bra .Lshot_damage_flags
.Lshot_long:
 lda !shot_flags
 .byte 0x29,64,0
 beq .Lshot_damage_flags
 lda !shot_life
 lsr a
 clc
 adc !shot_life
 sta !shot_life
.Lshot_damage_flags:
 lda !shot_flags
 .byte 0x29,8,0
 beq .Lshot_double
 lda !shot_damage
 asl a
 asl a
 bra .Lshot_damage_ready
.Lshot_double:
 lda !shot_flags
 .byte 0x29,4,0
 beq .Lshot_vector
 lda !shot_damage
 asl a
.Lshot_damage_ready:
 sta !shot_damage
.Lshot_vector:
 lda !shot_dir
 .byte 0x29,255,0
 asl a
 tax
 lda !shot_kind
 .byte 0x29,255,0
 .byte 0xc9,9,0
 beq .Lshot_rail_vector
 .byte 0xbf
 .short .Lshot_vectors3-0x0b0000
 .byte 0x8b
 bra .Lshot_vector_ready
.Lshot_rail_vector:
 .byte 0xbf
 .short .Lshot_vectors6-0x0b0000
 .byte 0x8b
.Lshot_vector_ready:
 sta !shot_vector
 ply
 plx
 lda !shot_x
 sta 0,x
 lda !shot_y
 sta 2,x
 lda !shot_vector
 sta 4,x
 lda !shot_kind
 .byte 0x29,255,0
 xba
 ora !shot_life
 sta 6,x
 lda !shot_owner
 .byte 0x29,255,0
 sta 8,x
 sep #$20
 lda !shot_damage
 sta 10,x
 rep #$20
 lda !shot_kind
 .byte 0x29,255,0
 .byte 0xc9,9,0
 bne .Lshot_return
 tya
 asl a
 asl a
 sta !shot_flags
 asl a
 clc
 adc !shot_flags
 tax
 .byte 0xa9,0,0
 sta !g+3287,x
 sta !g+3289,x
 sta !g+3291,x
 sta !g+3293,x
 sta !g+3295,x
 sta !g+3297,x
 phx
 phy
 sep #$30
 .byte 0x22
 .short .Lshot_pack_rail_callback
 .byte 0x80
 rep #$30
 ply
 plx
.Lshot_return:
 lda !shot_kind
 .byte 0x29,255,0
 .byte 0xc9,9,0
 beq .Lshot_source_done
 lda !shot_owner
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bne .Lshot_source_done
 tya
 asl a
 asl a
 sta !shot_flags
 asl a
 clc
 adc !shot_flags
 tax
 sep #$20
 lda !devil_source
 sta !g+3287,x
 stz !g+3294,x
 rep #$20
.Lshot_source_done:
 tya
 inc a
 sep #$30
 rtl
.Lshot_lives: .byte 22,22,18,22,90,22,22,60,22,16,22,8
.Lshot_damage_values: .byte 1,1,2,1,1,1,1,1,1,4,2,3
.Lshot_vectors3: .byte 0,253,3,253,3,0,3,3,0,3,253,3,253,0,253,253
.Lshot_vectors6: .byte 0,250,6,250,6,0,6,6,0,6,250,6,250,0,250,250

.section .text,"ax",@progbits
.global native_shot_release
native_shot_release:
 rep #$30
 lda !shot_release_id
 cmp !shot_cursor
 bcs .Lshot_release_done
 sta !shot_cursor
.Lshot_release_done:
 sep #$30
 rts

.section .text,"ax",@progbits
.Lshot_pack_rail_callback:
 jsr game_pack_rail_clear_impl
 rtl
