; Ordinary player bullets: native movement and spatial hit search. Complex
; weapons and multiplayer damage enter the unchanged C rules in slot order.
.section .zp.bss,"aw",@nobits
.global bp_x,bp_y,bp_enemy,bp_id,bp_x0,bp_x1,bp_cy,bp_y1
bp_ptr: .zero 2
bp_id: .zero 2
bp_live: .zero 2
bp_players: .zero 2
bp_steps: .zero 2
bp_cell: .zero 2
bp_x: .zero 2
bp_y: .zero 2
bp_x0: .zero 2
bp_x1: .zero 2
bp_y1: .zero 2
bp_cx: .zero 2
bp_cy: .zero 2
bp_enemy: .zero 2
.section .bss,"aw",@nobits
bp_source: .zero 2
bp_fixed_row: .zero 2
.section .text,"ax",@progbits
.global native_bullets
native_bullets:
 .byte 0x22
 .short .Lbp_far-0x0b0000
 .byte 0x8b
 rts
.Lbp_grid_callback:
 jsr native_enemy_grid
 rtl
.Lbp_event_callback:
 jsr game_bullet_event
 rtl
.section .bullet_native,"ax",@progbits
.Lbp_far:
 .byte 0x20
 .short .Lbp_run-0x0b0000
 rtl
.Lbp_run:
 rep #$30
 .byte 0x64,bp_live
 .byte 0x64,bp_players
 .byte 0xa2,0,0
.Lbp_scan:
 lda !g+2802,x
 .byte 0x29,255,0
 beq .Lbp_scannext
 .byte 0xe6,bp_live
 .byte 0xe6,bp_players
.Lbp_scannext:
 txa
 clc
 .byte 0x69,11,0
 tax
 .byte 0xe0,8,1
 bcc .Lbp_scan
 .byte 0xa5,bp_live
 bne .Lbp_have
 sep #$30
 rts
.Lbp_have:
 .byte 0xa5,bp_players
 beq .Lbp_begin
 sep #$30
 .byte 0x22
 .short .Lbp_grid_callback
 .byte 0x80
 rep #$30
.Lbp_begin:
 .byte 0x64,bp_id
 .byte 0xa9
 .short g+2796
 .byte 0x85,bp_ptr
.Lbp_bullet:
 .byte 0xa6,bp_ptr
 lda 6,x
 .byte 0x29,255,0
 bne .Lbp_active
 .byte 0x4c
 .short .Lbp_next-0x0b0000
.Lbp_active:
 .byte 0xa9,255,255
 sta !bp_source
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bne .Lbp_source_ready
 .byte 0xa5,bp_id
 asl a
 asl a
 .byte 0x85,bp_cell
 asl a
 clc
 .byte 0x65,bp_cell
 tax
 stx !bp_fixed_row
 lda !g+3287,x
 .byte 0x29,255,0
 sta !bp_source
 .byte 0xa6,bp_ptr
.Lbp_source_ready:
.Lbp_kind:
 lda 7,x
 .byte 0x29,255,0
 .byte 0x85,bp_live
 .byte 0xc9,3,0
 bcc .Lbp_owner
 .byte 0xc9,7,0
 beq .Lbp_owner
 .byte 0xc9,9,0
 beq .Lbp_owner
 .byte 0xc9,11,0
 beq .Lbp_owner
 .byte 0xc9,10,0
 beq .Lbp_owner
 .byte 0x4c
 .short .Lbp_slow-0x0b0000
.Lbp_owner:
.Lbp_fast:
 sep #$20
 dec 6,x
 inc 9,x
 lda 6,x
 rep #$20
 .byte 0x29,255,0
 bne .Lbp_twosteps
 .byte 0x4c
 .short .Lbp_finish-0x0b0000
.Lbp_twosteps:
 .byte 0xa9,2,0
 .byte 0x85,bp_steps
.Lbp_step:
 lda !bp_source
 .byte 0xc9,255,255
 beq .Lbp_integer_motion
 ldx !bp_fixed_row
 lda !g+3294,x
 .byte 0x29,255,0
 .byte 0xc9,0xd7,0
 beq .Lbp_fractional_motion
.Lbp_integer_motion:
 .byte 0xa6,bp_ptr
 lda 4,x
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lbp_dx
 .byte 0x09,0,255
.Lbp_dx:
 clc
 adc 0,x
 sta 0,x
 .byte 0x85,bp_x
 lda 5,x
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lbp_dy
 .byte 0x09,0,255
.Lbp_dy:
 clc
 adc 2,x
 sta 2,x
 .byte 0x85,bp_y
 .byte 0x4c
 .short .Lbp_moved-0x0b0000
.Lbp_fractional_motion:
 .byte 0xa4,bp_ptr
 lda !g+3288,x
 .byte 0x29,255,0
 clc
 adc !g+3290,x
 sep #$20
 sta !g+3288,x
 rep #$20
 xba
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lbp_fraction_x_positive
 .byte 0x09,0,255
.Lbp_fraction_x_positive:
 clc
 adc 0,y
 sta 0,y
 .byte 0x85,bp_x
 lda !g+3289,x
 .byte 0x29,255,0
 clc
 adc !g+3292,x
 sep #$20
 sta !g+3289,x
 rep #$20
 xba
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lbp_fraction_y_positive
 .byte 0x09,0,255
.Lbp_fraction_y_positive:
 clc
 adc 2,y
 sta 2,y
 .byte 0x85,bp_y
.Lbp_moved:
 .byte 0xc9,128,1
 bcc .Lbp_yvalid
 .byte 0x4c
 .short .Lbp_outside-0x0b0000
.Lbp_yvalid:
 .byte 0x29,240,1
 asl a
 .byte 0x85,bp_cell
 .byte 0xa5,bp_x
 .byte 0xc9,0,2
 bcc .Lbp_xvalid
 .byte 0x4c
 .short .Lbp_outside-0x0b0000
.Lbp_xvalid:
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,bp_cell
 .byte 0x85,bp_cell
 tax
 lda !g+36,x
 .byte 0x29,255,0
 beq .Lbp_search
 .byte 0xc9,4,0
 bcs .Lbp_search
 .byte 0xc9,1,0
 bne .Lbp_tile
 .byte 0x4c
 .short .Lbp_outside-0x0b0000
.Lbp_tile:
 .byte 0xa5,bp_cell
 sta !bullet_event_cell
 .byte 0xa9,1,0
 .byte 0x4c
 .short .Lbp_event-0x0b0000
.Lbp_search:
 .byte 0xa6,bp_ptr
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bcc .Lbp_search_enemies
 lda 9,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bcs .Lbp_search_enemies
 .byte 0x4c
 .short .Lbp_stepdone-0x0b0000
.Lbp_search_enemies:
 lda !pack_entities
 .byte 0x29,255,0
 beq .Lbp_small_search
 .byte 0x22
 .short native_pack_bullet_bounds-0x0c0000
 .byte 0x8c
 .byte 0x4c
 .short .Lbp_row-0x0b0000
.Lbp_small_search:
 .byte 0xa6,bp_x
 .byte 0xbf
 .short bullet_x_min-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 .byte 0x85,bp_x0
 .byte 0xbf
 .short bullet_x_max-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 .byte 0x85,bp_x1
 .byte 0xa6,bp_y
 .byte 0xbf
 .short bullet_y_min-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 .byte 0x85,bp_cy
 .byte 0xbf
 .short bullet_y_max-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 .byte 0x85,bp_y1
.Lbp_row:
 .byte 0xa5,bp_x0
 .byte 0x85,bp_cx
.Lbp_bin:
 .byte 0xa5,bp_cy
 asl a
 asl a
 asl a
 asl a
 clc
 .byte 0x65,bp_cx
 tax
 lda !enemy_head,x
 .byte 0x29,255,0
 .byte 0x85,bp_enemy
.Lbp_chain:
 .byte 0xa5,bp_enemy
 .byte 0xc9,255,0
 bne .Lbp_candidate
 .byte 0x4c
 .short .Lbp_nextbin-0x0b0000
.Lbp_candidate:
 cmp !bp_source
 bne .Lbp_not_source
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_not_source:
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 4,x
 .byte 0x29,255,0
 bne .Lbp_hpvalid
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_hpvalid:
 lda 5,x
 .byte 0x29,240,0
 beq .Lbp_one_body
 .byte 0x22
 .short native_pack_bullet_hit-0x0c0000
 .byte 0x8c
 bne .Lbp_pack_hit
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_pack_hit:
 .byte 0xa5,bp_live
 .byte 0xc9,9,0
 bne .Lbp_pack_ordinary
 sep #$30
 .byte 0x22
 .short .Lbp_pack_rail_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 bne .Lbp_pack_rail_new
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_pack_rail_new:
 .byte 0x20
 .short .Lbp_hit-0x0b0000
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_pack_ordinary:
 .byte 0x4c
 .short .Lbp_ordinary_hit-0x0b0000
.Lbp_one_body:
 lda 0,x
 sec
 .byte 0xe5,bp_x
 clc
 .byte 0x69,6,0
 .byte 0xc9,13,0
 bcc .Lbp_dxvalid
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_dxvalid:
 lda 2,x
 sec
 .byte 0xe5,bp_y
 clc
 .byte 0x69,7,0
 .byte 0xc9,15,0
 bcc .Lbp_dyvalid
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_dyvalid:
 .byte 0xa5,bp_live
 .byte 0xc9,9,0
 bne .Lbp_ordinary_hit
 ; Rail hit masks retain each shot's twelve-byte row across both steps.
 .byte 0xa5,bp_id
 asl a
 asl a
 .byte 0x85,bp_cell
 asl a
 clc
 .byte 0x65,bp_cell
 .byte 0x85,bp_cell
 .byte 0xa5,bp_enemy
 .byte 0x29,7,0
 tax
 lda !bp_rail_masks,x
 .byte 0x29,255,0
 .byte 0x85,bp_players
 .byte 0xa5,bp_enemy
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,bp_cell
 tax
 sep #$20
 lda !g+3287,x
 .byte 0x25,bp_players
 beq .Lbp_rail_new
 rep #$20
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_rail_new:
 lda !g+3287,x
 .byte 0x05,bp_players
 sta !g+3287,x
 rep #$20
 .byte 0x20
 .short .Lbp_hit-0x0b0000
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_ordinary_hit:
 .byte 0x20
 .short .Lbp_hit-0x0b0000
 .byte 0xa6,bp_ptr
 sep #$20
 stz 6,x
 rep #$20
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 beq .Lbp_hit_finish
 .byte 0x20
 .short .Lbp_check_players-0x0b0000
 beq .Lbp_hit_finish
 .byte 0xa9,5,0
 .byte 0x4c
 .short .Lbp_event-0x0b0000
.Lbp_hit_finish:
 .byte 0x4c
 .short .Lbp_finish-0x0b0000
.Lbp_nextenemy:
 .byte 0xa6,bp_enemy
 lda !enemy_next,x
 .byte 0x29,255,0
 .byte 0x85,bp_enemy
 .byte 0x4c
 .short .Lbp_chain-0x0b0000
.Lbp_nextbin:
 .byte 0xe6,bp_cx
 .byte 0xa5,bp_x1
 .byte 0xc5,bp_cx
 bcc .Lbp_nextrow
 .byte 0x4c
 .short .Lbp_bin-0x0b0000
.Lbp_nextrow:
 .byte 0xe6,bp_cy
 .byte 0xa5,bp_y1
 .byte 0xc5,bp_cy
 bcc .Lbp_stepdone
 .byte 0x4c
 .short .Lbp_row-0x0b0000
.Lbp_stepdone:
 .byte 0x20
 .short .Lbp_check_players-0x0b0000
 beq .Lbp_stepcontinue
 .byte 0xa9,5,0
 .byte 0x4c
 .short .Lbp_event-0x0b0000
.Lbp_stepcontinue:
 .byte 0xc6,bp_steps
 beq .Lbp_next
 .byte 0x4c
 .short .Lbp_step-0x0b0000
.Lbp_outside:
 .byte 0xa6,bp_ptr
 sep #$20
 stz 6,x
 rep #$20
 .byte 0x20
 .short .Lbp_check_players-0x0b0000
 beq .Lbp_finish
 .byte 0xa9,5,0
 bra .Lbp_event
.Lbp_finish:
 .byte 0xa5,bp_id
 cmp !shot_cursor
 bcs .Lbp_slot_released
 sta !shot_cursor
.Lbp_slot_released:
 .byte 0xa5,bp_live
 .byte 0xc9,7,0
 beq .Lbp_explode
 .byte 0xc9,11,0
 bne .Lbp_next
.Lbp_explode:
 .byte 0xa9,4,0
 bra .Lbp_event
.Lbp_slow:
 .byte 0xa9,0,0
.Lbp_event:
 sep #$20
 sta !bullet_event_kind
 .byte 0xa5,bp_id
 sta !bullet_event_index
 rep #$20
 .byte 0xa5,bp_ptr
 sta !bullet_event_ptr
 sep #$30
 .byte 0x22
 .short .Lbp_event_callback
 .byte 0x80
 rep #$30
 lda !bullet_event_kind
 .byte 0x29,255,0
 .byte 0xc9,3,0
 bne .Lbp_next
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_next:
 .byte 0xa5,bp_ptr
 clc
 .byte 0x69,11,0
 .byte 0x85,bp_ptr
 .byte 0xe6,bp_id
 .byte 0xa5,bp_id
 .byte 0xc9,24,0
 bcs .Lbp_done
 .byte 0x4c
 .short .Lbp_bullet-0x0b0000
.Lbp_done:
 sep #$30
 rts

.section .rodata,"a",@progbits
bp_rail_masks: .byte 1,2,4,8,16,32,64,128

.section .bullet_native,"ax",@progbits
.Lbp_check_players:
 .byte 0xa6,bp_ptr
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bcs .Lbp_enemy_shot
 lda !g+21
 .byte 0x29,255,0
 .byte 0xc9,2,0
 beq .Lbp_partner
 .byte 0xc9,1,0
 bne .Lbp_no_player
 lda !g+3256
 .byte 0x29,255,0
 beq .Lbp_no_player
.Lbp_partner:
 .byte 0xa6,bp_ptr
 lda 8,x
 .byte 0x29,1,0
 bne .Lbp_partner_zero
 .byte 0xa2
 .short g+1704
 bra .Lbp_player_target
.Lbp_partner_zero:
 .byte 0xa2
 .short g+1668
 bra .Lbp_player_target
.Lbp_enemy_shot:
 .byte 0xa2
 .short g+1668
 lda 5,x
 .byte 0x29,255,0
 beq .Lbp_enemy_second
 .byte 0x20
 .short .Lbp_player_target-0x0b0000
 bne .Lbp_player_return
.Lbp_enemy_second:
 .byte 0xa2
 .short g+1704
 lda 5,x
 .byte 0x29,255,0
 beq .Lbp_no_player
.Lbp_player_target:
 lda 0,x
 sec
 .byte 0xe5,bp_x
 clc
 .byte 0x69,6,0
 .byte 0xc9,13,0
 bcs .Lbp_no_player
 lda 2,x
 sec
 .byte 0xe5,bp_y
 clc
 .byte 0x69,7,0
 .byte 0xc9,15,0
 bcs .Lbp_no_player
 .byte 0xa9,1,0
.Lbp_player_return:
 rts
.Lbp_no_player:
 .byte 0xa9,0,0
 rts

.section .bullet_native,"ax",@progbits
.Lbp_hit:
 .byte 0xa5,bp_enemy
 sta !hit_index
 .byte 0xa6,bp_ptr
 lda 10,x
 .byte 0x29,255,0
 sta !hit_damage
 lda 8,x
 sep #$20
 sta !hit_owner
 rep #$20
 lda 4,x
 .byte 0x29,255,0
 beq .Lbp_hit_dx
 .byte 0xc9,128,0
 .byte 0xa9,1,0
 bcc .Lbp_hit_dx
 .byte 0xa9,255,0
.Lbp_hit_dx:
 sep #$20
 sta !hit_dx
 rep #$20
 lda 5,x
 .byte 0x29,255,0
 beq .Lbp_hit_dy
 .byte 0xc9,128,0
 .byte 0xa9,1,0
 bcc .Lbp_hit_dy
 .byte 0xa9,255,0
.Lbp_hit_dy:
 sep #$20
 sta !hit_dy
 rep #$20
 .byte 0xa5,bp_live
 tax
 .byte 0xbf
 .short .Lbp_weapon_kick-0x0b0000
 .byte 0x8b
.Lbp_hit_power:
 sep #$20
 sta !hit_power
 rep #$20
 .byte 0xa5,bp_enemy
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 5,x
 .byte 0x29,240,0
 beq .Lbp_hit_one
 sep #$30
 .byte 0x22
 .short .Lbp_pack_damage_callback
 .byte 0x80
 rep #$30
 rts
.Lbp_hit_one:
 .byte 0x22
 .short native_damage_far-0x0b0000
 .byte 0x8b
 rep #$30
 rts
.Lbp_weapon_kick: .byte 6,7,8,6,8,6,8,8,8,10,4,6

.section .text,"ax",@progbits
.Lbp_pack_damage_callback:
 jsr game_pack_damage_impl
 rtl
.Lbp_pack_rail_callback:
 jsr game_pack_rail_test_impl
 rtl
