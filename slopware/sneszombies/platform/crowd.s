; Incremental per-tile reservations and body separation. Only explicit resets
; rebuild the map. NMI uses channel 7, leaving this channel-0 WRAM clear safe.
.section .bss,"aw",@nobits
crowd_ptr: .zero 2
crowd_destination: .zero 2
.section .rodata,"a",@progbits
crowd_empty: .byte 255
.section .text,"ax",@progbits
.global native_crowd_begin,native_crowd_fits,native_crowd_move,native_crowd_claim,native_crowd_release
native_crowd_begin:
 .byte 0x22
 .short .Lcrowd_begin-0x0b0000
 .byte 0x8b
 sep #$30
 rts
native_crowd_fits:
 .byte 0x22
 .short .Lcrowd_fit-0x0b0000
 .byte 0x8b
 sep #$30
 rts
native_crowd_move:
 .byte 0x22
 .short .Lcrowd_move-0x0b0000
 .byte 0x8b
 sep #$30
 rts
native_crowd_claim:
 .byte 0x22
 .short .Lcrowd_claim-0x0b0000
 .byte 0x8b
 sep #$30
 rts
native_crowd_release:
 .byte 0x22
 .short .Lcrowd_release-0x0b0000
 .byte 0x8b
 sep #$30
 rts
.Lcrowd_repair:
 sep #$30
 lda #9
 sta !overlay_command
 jsr overlay_call
 rep #$30
 rtl
.Lcrowd_terrain:
 sep #$30
 jsr native_fits
 rep #$30
 .byte 0x29,255,0
 rtl
.section .render_helpers,"ax",@progbits
.Lcrowd_begin:
 rep #$30
 lda !crowd_stale
 .byte 0x29,255,0
 bne .Lcrowd_reset
 rtl
.Lcrowd_reset:
 .byte 0xa9,0,208
 sta $2181
 .byte 0xa9,8,128
 sta $4300
 .byte 0xa9
 .short crowd_empty
 sta $4302
 .byte 0xa9,128,11
 sta $4305
 sep #$20
 stz $4304
 lda #1
 sta $2183
 sta $420b
 stz !crowd_stale
 rep #$30
 .byte 0xa2,0,0
 .byte 0xa0,0,0
.Lcrowd_build:
 lda !g+1744,x
 .byte 0x29,255,0
 beq .Lcrowd_build_next
 tya
 sta !crowd_actor
 lda !g+1740,x
 sta !crowd_x
 lda !g+1742,x
 sta !crowd_y
 phx
 phy
 .byte 0x22
 .short .Lcrowd_fit-0x0b0000
 .byte 0x8b
 ply
 plx
 .byte 0x29,255,0
 bne .Lcrowd_build_claim
 phx
 phy
 .byte 0x22
 .short .Lcrowd_repair
 .byte 0x80
 ply
 plx
.Lcrowd_build_claim:
 phx
 phy
 .byte 0x22
 .short .Lcrowd_claim-0x0b0000
 .byte 0x8b
 ply
 plx
.Lcrowd_build_next:
 txa
 clc
 .byte 0x69,11,0
 tax
 iny
 .byte 0xc0,96,0
 bcc .Lcrowd_build
 rtl

.Lcrowd_actor_ptr:
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 stx !crowd_ptr
 rts
.Lcrowd_actor_cell:
 lda 0,x
 .byte 0xc9,0,2
 bcs .Lcrowd_bad_cell
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,route_cell
 lda 2,x
 .byte 0xc9,128,1
 bcs .Lcrowd_bad_cell
 .byte 0x29,240,1
 asl a
 clc
 .byte 0x65,route_cell
 tax
 .byte 0xa9,1,0
 rts
.Lcrowd_bad_cell:
 .byte 0xa9,0,0
 rts
.Lcrowd_claim_one:
 rep #$30
 .byte 0x20
 .short .Lcrowd_actor_ptr-0x0b0000
 .byte 0x20
 .short .Lcrowd_actor_cell-0x0b0000
 beq .Lcrowd_claim_done
 sep #$20
 lda !crowd_actor
 .byte 0x9f,0,208,127
 ldy !crowd_ptr
 lda 0,y
 .byte 0x9f,0,211,127
 lda 2,y
 .byte 0x9f,0,214,127
 rep #$20
 ; Timestamp actual moves/births for stable cluster allocation.
 lda !crowd_actor
 asl a
 tax
 lda !g+4
 .byte 0x9f,0,217,127
.Lcrowd_claim_done:
 rtl
.Lcrowd_release_one:
 rep #$30
 lda !crowd_stale
 .byte 0x29,255,0
 bne .Lcrowd_claim_done
 .byte 0x20
 .short .Lcrowd_actor_ptr-0x0b0000
 .byte 0x20
 .short .Lcrowd_actor_cell-0x0b0000
 beq .Lcrowd_claim_done
 .byte 0xbf,0,208,127
 .byte 0x29,255,0
 cmp !crowd_actor
 bne .Lcrowd_claim_done
 .byte 0xa9,255,0
 sep #$20
 .byte 0x9f,0,208,127
 rep #$20
 rtl

; Exact same tile and twelve-pixel clearance predicate as portable C.
.Lcrowd_fit_one:
 rep #$30
 lda !crowd_x
 .byte 0xc9,0,2
 bcc .Lcrowd_fit_x
 .byte 0x4c
 .short .Lcrowd_no-0x0b0000
.Lcrowd_fit_x:
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,route_cell
 lda !crowd_y
 .byte 0xc9,128,1
 bcc .Lcrowd_fit_y
 .byte 0x4c
 .short .Lcrowd_no-0x0b0000
.Lcrowd_fit_y:
 .byte 0x29,240,1
 asl a
 clc
 .byte 0x65,route_cell
 sta !crowd_destination
 tax
 .byte 0xbf,0,208,127
 .byte 0x29,255,0
 .byte 0xc9,255,0
 beq .Lcrowd_scan_bounds
 cmp !crowd_actor
 beq .Lcrowd_scan_bounds
 .byte 0x4c
 .short .Lcrowd_no-0x0b0000
.Lcrowd_scan_bounds:
 lda !crowd_actor
 asl a
 tax
 ; The blocker helper changes X but leaves the actor's cache offset in Y.
 .byte 0x9b
 .byte 0xbf,0,218,127
 .byte 0x20
 .short .Lcrowd_blocker-0x0b0000
 beq .Lcrowd_second_blocker
 .byte 0x4c
 .short .Lcrowd_no-0x0b0000
.Lcrowd_second_blocker:
 .byte 0xbb
 .byte 0xbf,192,218,127
 .byte 0x20
 .short .Lcrowd_blocker-0x0b0000
 beq .Lcrowd_scan_uncached
 .byte 0x4c
 .short .Lcrowd_no-0x0b0000
.Lcrowd_scan_uncached:
 ; Metadata stores low coordinate bytes per occupied tile. Neighboring tiles
 ; cannot differ by 256 pixels, so byte subtraction is an exact signed test.
 ldx !crowd_x
 sep #$20
 .byte 0xbf
 .short crowd_low_x-0x0b0000
 .byte 0x8b
 .byte 0x85,route_stepx
 .byte 0xbf
 .short crowd_width-0x0b0000
 .byte 0x8b
 .byte 0x85,route_stepy
 rep #$20
 lda !crowd_y
 tax
 sep #$20
 .byte 0xbf
 .short crowd_height-0x0b0000
 .byte 0x8b
 .byte 0x85,route_dist
 rep #$20
 lda !crowd_y
 asl a
 tax
 .byte 0xbf
 .short crowd_low_y-0x0b0000
 .byte 0x8b
 .byte 0x85,route_cell
 .byte 0xa5,route_stepx
 .byte 0x29,255,0
 clc
 .byte 0x65,route_cell
 tax
 ; Keep the row start in Y; X advances through the selected columns.
 .byte 0x9b
 sep #$20
.Lcrowd_row:
 .byte 0xa5,route_stepy
 .byte 0x85,route_dir
.Lcrowd_neighbor:
 .byte 0xbf,0,208,127
 cmp #255
 beq .Lcrowd_next_neighbor
 cmp !crowd_actor
 beq .Lcrowd_next_neighbor
 .byte 0x85,route_best
 .byte 0xbf,0,211,127
 sec
 sbc !crowd_x
 clc
 adc #11
 cmp #23
 bcs .Lcrowd_next_neighbor
 .byte 0xbf,0,214,127
 sec
 sbc !crowd_y
 clc
 adc #11
 cmp #23
 bcc .Lcrowd_remember
.Lcrowd_next_neighbor:
 inx
 .byte 0xc6,route_dir
 bne .Lcrowd_neighbor
 .byte 0xc6,route_dist
 beq .Lcrowd_yes8
 rep #$20
 tya
 clc
 .byte 0x69,32,0
 tay
 tax
 sep #$20
 bra .Lcrowd_row
.Lcrowd_yes8:
 rep #$20
 bra .Lcrowd_yes
.Lcrowd_remember:
 rep #$20
 .byte 0xa5,route_best
 .byte 0x29,255,0
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 .byte 0x85,route_best
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf,0,218,127
 .byte 0xc5,route_best
 beq .Lcrowd_remembered
 .byte 0x9f,192,218,127
 .byte 0xa5,route_best
 .byte 0x9f,0,218,127
.Lcrowd_remembered:
 bra .Lcrowd_no
.Lcrowd_yes:
 .byte 0xa9,1,0
 rtl
.Lcrowd_no:
 .byte 0xa9,0,0
 rtl

.global native_crowd_sim_move
native_crowd_sim_move:
 rep #$30
 .byte 0xa5,sim_id
 sta !crowd_actor
 .byte 0xa5,sim_oldx
 sta !crowd_old_x
 .byte 0xa5,sim_oldy
 sta !crowd_old_y
 .byte 0xa6,sim_ptr
 lda 0,x
 sta !crowd_x
 lda 2,x
 sta !crowd_y
 ; Simulation already supplied the actor pointer; avoid a second table lookup.
 stx !crowd_ptr
 bra .Lcrowd_move_loaded
.Lcrowd_move:
 rep #$30
 .byte 0x20
 .short .Lcrowd_actor_ptr-0x0b0000
.Lcrowd_move_loaded:
 lda !crowd_x
 cmp !crowd_old_x
 bne .Lcrowd_moving
 lda !crowd_y
 cmp !crowd_old_y
 bne .Lcrowd_moving
 .byte 0x4c
 .short .Lcrowd_move_done-0x0b0000
.Lcrowd_moving:
 .byte 0x22
 .short .Lcrowd_fit_loaded-0x0b0000
 .byte 0x8b
 bne .Lcrowd_accept
 lda !crowd_x
 cmp !crowd_old_x
 beq .Lcrowd_restore
 lda !crowd_y
 cmp !crowd_old_y
 beq .Lcrowd_restore
 lda !crowd_old_y
 sta !crowd_y
 ldx !crowd_ptr
 .byte 0x22
 .short .Lcrowd_fit_loaded-0x0b0000
 .byte 0x8b
 bne .Lcrowd_accept
 lda !crowd_old_x
 sta !crowd_x
 ldx !crowd_ptr
 lda 2,x
 sta !crowd_y
 sta !collision_y
 lda !crowd_x
 sta !collision_x
 sep #$20
 lda #1
 sta !collision_props
 rep #$20
 .byte 0x22
 .short .Lcrowd_terrain
 .byte 0x80
 beq .Lcrowd_restore
 ldx !crowd_ptr
 .byte 0x22
 .short .Lcrowd_fit_loaded-0x0b0000
 .byte 0x8b
 bne .Lcrowd_accept
.Lcrowd_restore:
 lda !crowd_old_x
 sta !crowd_x
 lda !crowd_old_y
 sta !crowd_y
 ldx !crowd_ptr
 sta 2,x
 lda !crowd_old_x
 sta 0,x
 .byte 0x4c
 .short .Lcrowd_move_done-0x0b0000
.Lcrowd_accept:
 ldx !crowd_ptr
 lda 5,x
 .byte 0x29,240,0
 beq .Lcrowd_accept_one
 sep #$30
 .byte 0x22
 .short .Lpack_commit_callback
 .byte 0x80
 rep #$30
 rtl
.Lcrowd_accept_one:
 ; Same-tile motion only republishes the coordinates; no tile is released.
 lda !crowd_old_x
 eor !crowd_x
 .byte 0x85,route_cell
 lda !crowd_old_y
 eor !crowd_y
 .byte 0x05,route_cell
 .byte 0x29,240,255
 beq .Lcrowd_reserve
 lda !crowd_old_y
 .byte 0xc9,128,1
 bcs .Lcrowd_reserve
 .byte 0x29,240,1
 asl a
 .byte 0x85,route_cell
 lda !crowd_old_x
 .byte 0xc9,0,2
 bcs .Lcrowd_reserve
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,route_cell
 .byte 0xc9,0,3
 bcs .Lcrowd_reserve
 tax
 .byte 0x85,route_best
 lda !crowd_destination
 .byte 0xc5,route_best
 beq .Lcrowd_reserve
 .byte 0xbf,0,208,127
 .byte 0x29,255,0
 cmp !crowd_actor
 bne .Lcrowd_reserve
 .byte 0xa9,255,0
 sep #$20
 .byte 0x9f,0,208,127
 rep #$20
.Lcrowd_reserve:
 ldx !crowd_ptr
 lda !crowd_x
 sta 0,x
 lda !crowd_y
 sta 2,x
 ldx !crowd_destination
 stx !steer_cell
 sep #$20
 lda !crowd_actor
 .byte 0x9f,0,208,127
 lda !crowd_x
 .byte 0x9f,0,211,127
 lda !crowd_y
 .byte 0x9f,0,214,127
 rep #$20
 lda !crowd_actor
 asl a
 tax
 lda !g+4
 .byte 0x9f,0,217,127
 rtl
.Lcrowd_move_done:
 ldx !crowd_ptr
 .byte 0x20
 .short .Lcrowd_actor_cell-0x0b0000
 beq .Lcrowd_cell_invalid
 stx !steer_cell
 rtl
.Lcrowd_cell_invalid:
 .byte 0xa9,255,255
 sta !steer_cell
 rtl


; A remembered blocker is only a shortcut to a fresh, exact AABB check.
; Dead/reused/moved actors require no epochs or neighborhood invalidation.
.Lcrowd_blocker:
 .byte 0xdf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 beq .Lcrowd_blocker_clear
 .byte 0xc9,255,255
 beq .Lcrowd_blocker_clear
 tax
 lda 4,x
 ; HP and type share a word: reject packs before keeping its HP byte.
 .byte 0x89,0,240
 bne .Lcrowd_blocker_clear
 .byte 0x29,255,0
 beq .Lcrowd_blocker_clear
 lda 0,x
 sec
 sbc !crowd_x
 clc
 .byte 0x69,11,0
 .byte 0xc9,23,0
 bcs .Lcrowd_blocker_clear
 lda 2,x
 sec
 sbc !crowd_y
 clc
 .byte 0x69,11,0
 .byte 0xc9,23,0
 bcs .Lcrowd_blocker_clear
.global native_crowd_cache_hit
native_crowd_cache_hit:
 .byte 0xa9,1,0
 rts
.Lcrowd_blocker_clear:
 .byte 0xa9,0,0
 rts

.section .text,"ax",@progbits
.global native_crowd_fits_one
native_crowd_fits_one:
 .byte 0x22
 .short .Lcrowd_fit_one-0x0b0000
 .byte 0x8b
 sep #$30
 rts
.Lpack_crowd_fits_callback:
 jsr game_pack_fits_impl
 rtl
.section .render_helpers,"ax",@progbits
.Lcrowd_fit:
 rep #$30
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
; Private movement entry: X already names the actor and M/X are 16-bit.
.Lcrowd_fit_loaded:
 lda 5,x
 .byte 0x29,240,0
 beq .Lcrowd_fits_ordinary
 .byte 0xc9,240,0
 bne .Lcrowd_fit_partial
 .byte 0x22
 .short native_pack_full_fit-0x0c0000
 .byte 0x8c
 rtl
.Lcrowd_fit_partial:
 sep #$30
 .byte 0x22
 .short .Lpack_crowd_fits_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 rtl
.Lcrowd_fits_ordinary:
 .byte 0x4c
 .short .Lcrowd_fit_one-0x0b0000

.section .text,"ax",@progbits
.global native_crowd_claim_one
native_crowd_claim_one:
 .byte 0x22
 .short .Lcrowd_claim_one-0x0b0000
 .byte 0x8b
 sep #$30
 rts
.Lpack_crowd_claim_callback:
 jsr game_pack_claim_impl
 rtl
.section .render_helpers,"ax",@progbits
.Lcrowd_claim:
 rep #$30
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 5,x
 .byte 0x29,240,0
 beq .Lcrowd_claim_ordinary
 sep #$30
 .byte 0x22
 .short .Lpack_crowd_claim_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 rtl
.Lcrowd_claim_ordinary:
 .byte 0x4c
 .short .Lcrowd_claim_one-0x0b0000

.section .text,"ax",@progbits
.global native_crowd_release_one
native_crowd_release_one:
 .byte 0x22
 .short .Lcrowd_release_one-0x0b0000
 .byte 0x8b
 sep #$30
 rts
.Lpack_crowd_release_callback:
 jsr game_pack_release_impl
 rtl
.section .render_helpers,"ax",@progbits
.Lcrowd_release:
 rep #$30
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 5,x
 .byte 0x29,240,0
 beq .Lcrowd_release_ordinary
 sep #$30
 .byte 0x22
 .short .Lpack_crowd_release_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 rtl
.Lcrowd_release_ordinary:
 .byte 0x4c
 .short .Lcrowd_release_one-0x0b0000

.section .text,"ax",@progbits
.Lpack_commit_callback:
 jsr game_pack_commit_impl
 rtl
