; Four independently hittable bodies share a steering entity and, while the
; formation is intact, one static 32x32 hardware sprite. No runtime texture
; composition or per-pixel VRAM upload is needed for these full packs.
.section .bss,"aw",@nobits
.global pack_draw_index,render_pack_members,pack_extra_oam
pack_draw_index: .zero 2
render_pack_members: .zero 2
pack_extra_oam: .zero 1
.section .text,"ax",@progbits
.global native_pack_draw
native_pack_draw:
 .byte 0x22
 .short .Lpack_draw-0x0c0000
 .byte 0x8c
 rts
.Lpack_budget_callback:
 jsr sprite_budget
 rtl
.Lpack_partial_callback:
 jsr game_draw_partial_pack_impl
 rtl
.global native_pack_claim,native_pack_release
.global native_pack_fits
native_pack_fits:
 .byte 0x22
 .short native_pack_full_fit-0x0c0000
 .byte 0x8c
 sep #$30
 rts
native_pack_claim:
 .byte 0x22
 .short .Lpack_claim-0x0c0000
 .byte 0x8c
 sep #$30
 rts
native_pack_release:
 .byte 0x22
 .short .Lpack_release-0x0c0000
 .byte 0x8c
 sep #$30
 rts
.section .pack_native,"ax",@progbits
.global native_pack_full_fit
native_pack_full_fit:
 rep #$30
 lda !crowd_x
 .byte 0xc9,8,0
 bcc .Lpack_fit_invalid
 .byte 0xc9,248,1
 bcs .Lpack_fit_invalid
 lda !crowd_y
 .byte 0xc9,8,0
 bcc .Lpack_fit_invalid
 .byte 0xc9,120,1
 bcc .Lpack_fit_centres
.Lpack_fit_invalid:
 .byte 0xa9,0,0
 rtl
.Lpack_fit_centres:
 sec
 .byte 0xe9,8,0
 .byte 0x29,240,1
 asl a
 .byte 0x85,route_cell
 lda !crowd_x
 sec
 .byte 0xe9,8,0
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,route_cell
 tax
 sep #$20
 .byte 0xbf,0,208,127
 cmp #255
 beq .Lpack_tile1
 cmp !crowd_actor
 beq .Lpack_tile1
 bra .Lpack_fit_no8
.Lpack_tile1:
 .byte 0xbf,1,208,127
 cmp #255
 beq .Lpack_tile2
 cmp !crowd_actor
 beq .Lpack_tile2
 bra .Lpack_fit_no8
.Lpack_tile2:
 .byte 0xbf,32,208,127
 cmp #255
 beq .Lpack_tile3
 cmp !crowd_actor
 beq .Lpack_tile3
 bra .Lpack_fit_no8
.Lpack_tile3:
 .byte 0xbf,33,208,127
 cmp #255
 beq .Lpack_tile_clear
 cmp !crowd_actor
 beq .Lpack_tile_clear
.Lpack_fit_no8:
 rep #$20
 .byte 0xa9,0,0
 rtl
.Lpack_tile_clear:
 rep #$20
 ; The union of the four 12px clearance boxes is exactly this 39px box.
 lda !crowd_x
 sec
 .byte 0xe9,19,0
 bpl .Lpack_scan_lowx
 .byte 0xa9,0,0
.Lpack_scan_lowx:
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,route_stepx
 lda !crowd_x
 clc
 .byte 0x69,19,0
 .byte 0xc9,0,2
 bcc .Lpack_scan_highx
 .byte 0xa9,255,1
.Lpack_scan_highx:
 lsr a
 lsr a
 lsr a
 lsr a
 sec
 .byte 0xe5,route_stepx
 inc a
 .byte 0x85,route_stepy
 lda !crowd_y
 sec
 .byte 0xe9,19,0
 bpl .Lpack_scan_lowy
 .byte 0xa9,0,0
.Lpack_scan_lowy:
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,route_cell
 lda !crowd_y
 clc
 .byte 0x69,19,0
 .byte 0xc9,128,1
 bcc .Lpack_scan_highy
 .byte 0xa9,127,1
.Lpack_scan_highy:
 lsr a
 lsr a
 lsr a
 lsr a
 sec
 .byte 0xe5,route_cell
 inc a
 .byte 0x85,route_dist
 .byte 0xa5,route_cell
 asl a
 asl a
 asl a
 asl a
 asl a
 clc
 .byte 0x65,route_stepx
 tax
 sep #$20
.Lpack_scan_row:
 .byte 0xa5,route_stepy
 .byte 0x85,route_dir
.Lpack_scan_tile:
 .byte 0xbf,0,208,127
 cmp #255
 beq .Lpack_scan_next
 cmp !crowd_actor
 beq .Lpack_scan_next
 .byte 0xbf,0,211,127
 sec
 sbc !crowd_x
 clc
 adc #19
 cmp #39
 bcs .Lpack_scan_next
 .byte 0xbf,0,214,127
 sec
 sbc !crowd_y
 clc
 adc #19
 cmp #39
 bcs .Lpack_scan_next
 rep #$20
 .byte 0xa9,0,0
 rtl
.Lpack_scan_next:
 inx
 .byte 0xc6,route_dir
 bne .Lpack_scan_tile
 .byte 0xc6,route_dist
 beq .Lpack_fit_yes8
 rep #$20
 txa
 clc
 .byte 0x69,32,0
 sec
 .byte 0xe5,route_stepy
 tax
 sep #$20
 bra .Lpack_scan_row
.Lpack_fit_yes8:
 rep #$20
 .byte 0xa9,1,0
 rtl
.Lpack_claim:
 rep #$30
 .byte 0x64,cp_count
 bra .Lpack_reserve
.Lpack_release:
 rep #$30
 .byte 0xa9,1,0
 .byte 0x85,cp_count
.Lpack_reserve:
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 0,x
 .byte 0x85,cp_minx
 lda 2,x
 .byte 0x85,cp_miny
 lda 5,x
 .byte 0x29,240,0
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,cp_phase
 .byte 0x64,cp_slot
.Lpack_reserve_member:
 .byte 0xa6,cp_slot
 .byte 0xbf
 .short .Lpack_member_bits-0x0c0000
 .byte 0x8c
 .byte 0x29,255,0
 .byte 0x25,cp_phase
 beq .Lpack_reserve_next
 .byte 0xa5,cp_slot
 asl a
 tax
 .byte 0xbf
 .short .Lpack_offsets_x-0x0c0000
 .byte 0x8c
 clc
 .byte 0x65,cp_minx
 .byte 0xc9,0,2
 bcs .Lpack_reserve_next
 .byte 0x85,cp_x
 .byte 0xbf
 .short .Lpack_offsets_y-0x0c0000
 .byte 0x8c
 clc
 .byte 0x65,cp_miny
 .byte 0xc9,128,1
 bcs .Lpack_reserve_next
 .byte 0x85,cp_y
 .byte 0x29,240,1
 asl a
 .byte 0x85,cp_candidate
 .byte 0xa5,cp_x
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,cp_candidate
 tax
 .byte 0xa5,cp_count
 bne .Lpack_clear_member
 sep #$20
 lda !crowd_actor
 .byte 0x9f,0,208,127
 .byte 0xa5,cp_x
 .byte 0x9f,0,211,127
 .byte 0xa5,cp_y
 .byte 0x9f,0,214,127
 rep #$20
 bra .Lpack_reserve_next
.Lpack_clear_member:
 .byte 0xbf,0,208,127
 .byte 0x29,255,0
 cmp !crowd_actor
 bne .Lpack_reserve_next
 sep #$20
 lda #255
 .byte 0x9f,0,208,127
 rep #$20
.Lpack_reserve_next:
 .byte 0xe6,cp_slot
 .byte 0xa5,cp_slot
 .byte 0xc9,4,0
 bcs .Lpack_reserve_finished
 .byte 0x4c
 .short .Lpack_reserve_member-0x0c0000
.Lpack_reserve_finished:
 .byte 0xa5,cp_count
 bne .Lpack_reserve_done
 lda !crowd_actor
 asl a
 tax
 lda !g+4
 .byte 0x9f,0,217,127
.Lpack_reserve_done:
 rtl
.global native_pack_bullet_bounds,native_pack_bullet_hit
native_pack_bullet_bounds:
 rep #$30
 .byte 0xa5,bp_x
 sec
 .byte 0xe9,14,0
 bpl .Lpack_xlow
 .byte 0xa9,0,0
.Lpack_xlow:
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,bp_x0
 .byte 0xa5,bp_x
 clc
 .byte 0x69,14,0
 .byte 0xc9,0,2
 bcc .Lpack_xhigh
 .byte 0xa9,255,1
.Lpack_xhigh:
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,bp_x1
 .byte 0xa5,bp_y
 sec
 .byte 0xe9,15,0
 bpl .Lpack_ylow
 .byte 0xa9,0,0
.Lpack_ylow:
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,bp_cy
 .byte 0xa5,bp_y
 clc
 .byte 0x69,15,0
 .byte 0xc9,128,1
 bcc .Lpack_yhigh
 .byte 0xa9,127,1
.Lpack_yhigh:
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,bp_y1
 rtl

; X is the entity pointer. Four hit rectangles do not overlap, so the
; projectile's quadrant selects at most one member before the exact test.
native_pack_bullet_hit:
 rep #$30
 .byte 0x86,cp_enemy
 lda 5,x
 .byte 0x29,240,0
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,cp_phase
 .byte 0xa5,bp_x
 cmp 0,x
 .byte 0xa9,0,0
 bcc .Lpack_left_member
 inc a
.Lpack_left_member:
 .byte 0x85,cp_slot
 .byte 0xa5,bp_y
 cmp 2,x
 bcc .Lpack_top_member
 .byte 0xa5,cp_slot
 .byte 0x09,2,0
 .byte 0x85,cp_slot
.Lpack_top_member:
 .byte 0xa6,cp_slot
 .byte 0xbf
 .short .Lpack_member_bits-0x0c0000
 .byte 0x8c
 .byte 0x29,255,0
 .byte 0x25,cp_phase
 beq .Lpack_bullet_miss
 .byte 0xa5,cp_slot
 asl a
 tax
 .byte 0xbf
 .short .Lpack_offsets_x-0x0c0000
 .byte 0x8c
 .byte 0x85,cp_x
 .byte 0xbf
 .short .Lpack_offsets_y-0x0c0000
 .byte 0x8c
 .byte 0x85,cp_y
 .byte 0xa4,cp_enemy
 .byte 0xa5,bp_x
 sec
 sbc 0,y
 sec
 .byte 0xe5,cp_x
 clc
 .byte 0x69,6,0
 .byte 0xc9,13,0
 bcs .Lpack_bullet_miss
 .byte 0xa5,bp_y
 sec
 sbc 2,y
 sec
 .byte 0xe5,cp_y
 clc
 .byte 0x69,7,0
 .byte 0xc9,15,0
 bcs .Lpack_bullet_miss
 sep #$20
 .byte 0xa5,cp_slot
 sta !pack_hit_member
 rep #$20
 .byte 0xa9,1,0
 rtl
.Lpack_bullet_miss:
 .byte 0xa9,0,0
 rtl
.Lpack_offsets_x: .short -8,8,-8,8
.Lpack_offsets_y: .short -8,-8,8,8
.Lpack_member_bits: .byte 1,2,4,8
.Lpack_big_bits: .byte 2,8,32,128
.Lpack_left_bits: .byte 1,4,16,64

.Lpack_draw:
 rep #$30
 stz !render_pack_members
 lda !pack_entities
 .byte 0x29,255,0
 bne .Lpack_draw_begin
 sep #$30
 rtl
.Lpack_draw_begin:
 ; Reserve one OAM entry per physical entity. Injured packs may spend only
 ; the remaining entries on additional members, preserving the 128 limit
 ; without duplicating an OAM-cap branch in all 96 fixed draw blocks.
 lda !sprites
 .byte 0x29,255,0
 .byte 0x85,cp_count
 .byte 0xa9,128,0
 sec
 .byte 0xe5,cp_count
 .byte 0x85,cp_count
 lda !render_alive
 .byte 0x29,255,0
 .byte 0x85,cp_phase
 .byte 0xa5,cp_count
 sec
 .byte 0xe5,cp_phase
 sep #$20
 sta !pack_extra_oam
 rep #$20
 .byte 0x64,cp_slot
 .byte 0x64,cp_ptr
.Lpack_draw_entity:
 .byte 0xa6,cp_ptr
 lda !g+1744,x
 .byte 0x29,255,0
 bne .Lpack_draw_alive
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_alive:
 lda !g+1745,x
 .byte 0x29,240,0
 bne .Lpack_draw_present
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_present:
 .byte 0xc9,240,0
 beq .Lpack_draw_full
 .byte 0xa5,cp_slot
 sta !pack_draw_index
 sep #$30
 .byte 0x22
 .short .Lpack_partial_callback
 .byte 0x80
 rep #$30
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_full:
 lda !g+1740,x
 sec
 sbc !g+32
 sec
 .byte 0xe9,16,0
 .byte 0x85,cp_minx
 clc
 .byte 0x69,31,0
 .byte 0xc9,31,1
 bcc .Lpack_draw_xvisible
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_xvisible:
 lda !g+1742,x
 sec
 sbc !g+34
 clc
 .byte 0x69,16,0
 .byte 0x85,cp_miny
 .byte 0xc9,208,0
 bcc .Lpack_draw_yhigh
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_yhigh:
 .byte 0xc9,1,0
 bcs .Lpack_draw_yvisible
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_yvisible:
 lda !sprites
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lpack_draw_space
 .byte 0x4c
 .short .Lpack_draw_done-0x0c0000
.Lpack_draw_space:
 .byte 0xa5,cp_miny
 lsr a
 lsr a
 lsr a
 sep #$20
 sta !budget_top
 lda #4
 sta !budget_cost
 rep #$20
 .byte 0xa5,cp_miny
 clc
 .byte 0x69,31,0
 .byte 0xc9,224,0
 bcc .Lpack_budget_bottom
 .byte 0xa9,223,0
.Lpack_budget_bottom:
 lsr a
 lsr a
 lsr a
 inc a
 sep #$20
 sta !budget_bottom
 sep #$30
 .byte 0x22
 .short .Lpack_budget_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 bne .Lpack_draw_allowed
 .byte 0x4c
 .short .Lpack_draw_next-0x0c0000
.Lpack_draw_allowed:
 lda !enemy_anim
 .byte 0x29,1,0
 beq .Lpack_frame_zero
 .byte 0xa9,108,52
 bra .Lpack_frame_ready
.Lpack_frame_zero:
 .byte 0xa9,68,52
.Lpack_frame_ready:
 .byte 0x85,cp_x
 lda !g+1673
 .byte 0x29,255,0
 beq .Lpack_target_second
 lda !g+1668
 bra .Lpack_target_ready
.Lpack_target_second:
 lda !g+1704
.Lpack_target_ready:
 .byte 0xa6,cp_ptr
 cmp !g+1740,x
 bcs .Lpack_facing_ready
 .byte 0xa5,cp_x
 .byte 0x09,0,64
 .byte 0x85,cp_x
.Lpack_facing_ready:
 lda !g+1750,x
 .byte 0x29,255,0
 beq .Lpack_palette_ready
 .byte 0xa5,cp_x
 .byte 0x29,255,241
 .byte 0x09,0,8
 .byte 0x85,cp_x
.Lpack_palette_ready:
 lda !sprites
 .byte 0x29,255,0
 asl a
 asl a
 tax
 .byte 0xa5,cp_miny
 xba
 sep #$20
 .byte 0xa5,cp_minx
 rep #$20
 sta !oam,x
 .byte 0xa5,cp_x
 sta !oam+2,x
 lda !sprites
 .byte 0x29,3,0
 tax
 .byte 0xbf
 .short .Lpack_big_bits-0x0c0000
 .byte 0x8c
 .byte 0x29,255,0
 .byte 0x85,cp_dirty
 .byte 0xa5,cp_minx
 .byte 0x29,0,1
 beq .Lpack_high_ready
 .byte 0xbf
 .short .Lpack_left_bits-0x0c0000
 .byte 0x8c
 .byte 0x29,255,0
 .byte 0x05,cp_dirty
 .byte 0x85,cp_dirty
.Lpack_high_ready:
 lda !sprites
 .byte 0x29,255,0
 lsr a
 lsr a
 tax
 sep #$20
 lda !oam+512,x
 .byte 0x05,cp_dirty
 sta !oam+512,x
 inc !sprites
 rep #$20
 lda !render_pack_members
 clc
 .byte 0x69,4,0
 sta !render_pack_members
.Lpack_draw_next:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x69,11,0
 .byte 0x85,cp_ptr
 .byte 0xe6,cp_slot
 .byte 0xa5,cp_slot
 .byte 0xc9,96,0
 bcs .Lpack_draw_done
 .byte 0x4c
 .short .Lpack_draw_entity-0x0c0000
.Lpack_draw_done:
 sep #$30
 rtl
