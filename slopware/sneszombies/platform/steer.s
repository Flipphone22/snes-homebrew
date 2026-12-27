; Native flow steering/movement for one active enemy. Combat/state decisions
; remain in C. All inputs/outputs are globals, no compiler registers change.
.section .zp.bss,"aw",@nobits
.global route_cell,route_best,route_neighbor,route_dist,route_dir,route_x,route_y,route_stepx,route_stepy
route_cell: .zero 2
route_best: .zero 2
route_neighbor: .zero 2
route_dist: .zero 2
route_dir: .zero 2
route_dx: .zero 2
route_dy: .zero 2
route_x: .zero 2
route_y: .zero 2
route_stepx: .zero 2
route_stepy: .zero 2
.section .rodata,"a",@progbits
.section .bss,"aw",@nobits
.global route_cache_on,route_dirty,route_epoch
.global route_cell,route_stepx,route_stepy,route_dist,route_dir
route_cache_on: .zero 2
route_epoch: .zero 2
route_dirty: .zero 2
route_tick: .zero 2
.section .pack_native,"ax",@progbits
.global native_route_worker
native_route_worker:
.Lfar_native_route_begin:
 rep #$30
 lda !g+4
 cmp !route_tick
 bcs .Lroute_clock_valid
 stz !route_epoch
.Lroute_clock_valid:
 sta !route_tick
 lda !route_epoch
 beq .Lroute_resetcache
 ldx !route_dirty
 beq .Lroute_epochready
 inc a
 bne .Lroute_epochready
.Lroute_resetcache:
 .byte 0xa2,254,5
 .byte 0xa9,0,0
.Lroute_clearcache:
 .byte 0x9f,0,0xa4,0x7f
 dex
 dex
 bpl .Lroute_clearcache
 .byte 0xa9,1,0
.Lroute_epochready:
 sta !route_epoch
 stz !route_dirty
 .byte 0xa9,1,0
 sta !route_cache_on
 sep #$30
 rts

.global native_steer_worker
native_steer_worker:
.Lfar_native_steer:
 rep #$30
 stz !collision_open
 .byte 0xa9,255,255
 sta !steer_wall
 sta !steer_cell
 ldx !steer_enemy
 lda 0,x
 .byte 0xc9,0,2
 bcc .Lroute_xvalid
 .byte 0x4c
 .short .Lroute_done-0x0c0000
.Lroute_xvalid:
 .byte 0x85,route_x
 lda 2,x
 .byte 0xc9,128,1
 bcc .Lroute_valid
 .byte 0x4c
 .short .Lroute_done-0x0c0000
.Lroute_valid:
 .byte 0x85,route_y
 .byte 0x29,240,1
 asl a
 .byte 0x85,route_cell
 .byte 0xa5,route_x
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,route_cell
 .byte 0x85,route_cell
 .byte 0x85,route_best
 lda !route_cache_on
 beq .Lroute_uncached
 .byte 0xa5,route_cell
 asl a
 tax
 .byte 0xbf,0,0xa4,0x7f
 cmp !route_epoch
 bne .Lroute_uncached
 .byte 0xbf,0,0xaa,0x7f
 .byte 0x85,route_best
 .byte 0x4c
 .short .Lroute_choice-0x0c0000
.Lroute_uncached:
 .byte 0xa6,route_cell
 lda !flow,x
 .byte 0x29,255,0
 .byte 0x85,route_dist
 bne .Lroute_search
 .byte 0x4c
 .short .Lroute_after3-0x0c0000
.Lroute_search:
 .byte 0xa5,route_cell
 .byte 0xc9,32,0
 bcc .Lroute_after0
 sec
 .byte 0xe9,32,0
 tax
 sep #$20
 lda !flow,x
 .byte 0xc5,route_dist
 bcs .Lroute_skip0
 .byte 0x85,route_dist
 .byte 0x86,route_best
.Lroute_skip0:
 rep #$20
.Lroute_after0:
 .byte 0xa5,route_cell
 .byte 0xc9,224,2
 bcs .Lroute_after1
 clc
 .byte 0x69,32,0
 tax
 sep #$20
 lda !flow,x
 .byte 0xc5,route_dist
 bcs .Lroute_skip1
 .byte 0x85,route_dist
 .byte 0x86,route_best
.Lroute_skip1:
 rep #$20
.Lroute_after1:
 .byte 0xa5,route_cell
 .byte 0x29,31,0
 .byte 0xc9,0,0
 beq .Lroute_after2
 .byte 0xa5,route_cell
 sec
 .byte 0xe9,1,0
 tax
 sep #$20
 lda !flow,x
 .byte 0xc5,route_dist
 bcs .Lroute_skip2
 .byte 0x85,route_dist
 .byte 0x86,route_best
.Lroute_skip2:
 rep #$20
.Lroute_after2:
 .byte 0xa5,route_cell
 .byte 0x29,31,0
 .byte 0xc9,31,0
 beq .Lroute_after3
 .byte 0xa5,route_cell
 clc
 .byte 0x69,1,0
 tax
 sep #$20
 lda !flow,x
 .byte 0xc5,route_dist
 bcs .Lroute_skip3
 .byte 0x85,route_dist
 .byte 0x86,route_best
.Lroute_skip3:
 rep #$20
.Lroute_after3:
 lda !route_cache_on
 beq .Lroute_choice
 .byte 0xa5,route_cell
 asl a
 tax
 .byte 0xa5,route_best
 .byte 0x9f,0,0xaa,0x7f
 lda !route_epoch
 .byte 0x9f,0,0xa4,0x7f
.Lroute_choice:
 .byte 0xa5,route_best
 .byte 0xc5,route_cell
 beq .Lroute_direct
 .byte 0x29,31,0
 asl a
 asl a
 asl a
 asl a
 clc
 .byte 0x69,8,0
 sec
 .byte 0xe5,route_x
 .byte 0x85,route_dx
 .byte 0xa5,route_best
 .byte 0x29,224,3
 lsr a
 clc
 .byte 0x69,8,0
 sec
 .byte 0xe5,route_y
 .byte 0x85,route_dy
 bra .Lroute_signs
.Lroute_direct:
 ldx !steer_target
 lda 0,x
 sec
 .byte 0xe5,route_x
 .byte 0x85,route_dx
 lda 2,x
 sec
 .byte 0xe5,route_y
 .byte 0x85,route_dy
.Lroute_signs:
 lda !pack_motion_mask
 .byte 0x29,255,0
 bne .Lroute_slow_signs
 ; A valid empty 3x3 neighbourhood covers both the wall probe and the
 ; original four-corner footprint for movement speeds up to eight pixels.
 lda !steer_speed
 .byte 0x29,255,0
 .byte 0x85,route_neighbor
 .byte 0xc9,9,0
 bcs .Lroute_slow_signs
 .byte 0xa5,route_cell
 asl a
 tax
 .byte 0xbf,0,0x80,0x7f
 cmp !collision_revision
 bne .Lroute_slow_signs
 .byte 0xbf,0,0x8c,0x7f
 bne .Lroute_slow_signs
 .byte 0x4c
 .short .Lroute_open-0x0c0000
.Lroute_slow_signs:
 .byte 0xa5,route_dx
 beq .Lroute_xzero
 bmi .Lroute_xnegative
 lda !steer_speed
 .byte 0x29,255,0
 .byte 0x85,route_stepx
 clc
 .byte 0x69,4,0
 bra .Lroute_xahead
.Lroute_xnegative:
 lda !steer_speed
 .byte 0x29,255,0
 eor #$ffff
 inc a
 .byte 0x85,route_stepx
 sec
 .byte 0xe9,4,0
 bra .Lroute_xahead
.Lroute_xzero:
 .byte 0x64,route_stepx
 .byte 0xa9,0,0
.Lroute_xahead:
 clc
 .byte 0x65,route_x
 sta !collision_x
 .byte 0xa5,route_dy
 beq .Lroute_yzero
 bmi .Lroute_ynegative
 lda !steer_speed
 .byte 0x29,255,0
 .byte 0x85,route_stepy
 clc
 .byte 0x69,4,0
 bra .Lroute_yahead
.Lroute_ynegative:
 lda !steer_speed
 .byte 0x29,255,0
 eor #$ffff
 inc a
 .byte 0x85,route_stepy
 sec
 .byte 0xe9,4,0
 bra .Lroute_yahead
.Lroute_yzero:
 .byte 0x64,route_stepy
 .byte 0xa9,0,0
.Lroute_yahead:
 clc
 .byte 0x65,route_y
 sta !collision_y
 .byte 0xc9,128,1
 bcs .Lroute_move
 .byte 0x29,240,1
 asl a
 .byte 0x85,route_neighbor
 lda !collision_x
 .byte 0xc9,0,2
 bcs .Lroute_move
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,route_neighbor
 tax
 lda !g+36,x
 .byte 0x29,255,0
 .byte 0xc9,3,0
 beq .Lroute_prop_ahead
 .byte 0xc9,2,0
 bne .Lroute_move
.Lroute_prop_ahead:
 txa
 sta !steer_wall
 .byte 0x4c
 .short .Lroute_done-0x0c0000
.Lroute_move:
 lda !enemy_skip_diagonal
 .byte 0x29,255,0
 beq .Lroute_vector
 lda !route_cache_on
 beq .Lroute_vector
 .byte 0xa5,route_stepx
 beq .Lroute_vector
 .byte 0xa5,route_stepy
 beq .Lroute_vector
 .byte 0x4c
 .short .Lroute_result-0x0c0000
.Lroute_vector:
 lda !pack_motion_mask
 .byte 0x29,255,0
 bne .Lroute_legacy_move
 .byte 0xa5,route_stepx
 beq .Lroute_axis
 .byte 0xa5,route_stepy
 beq .Lroute_axis
 .byte 0x22
 .short native_vector_move-0x0b0000
 .byte 0x8b
 beq .Lroute_legacy_move
 .byte 0x4c
 .short .Lroute_result-0x0c0000
.Lroute_axis:
 .byte 0x22
 .short native_axis_move-0x0b0000
 .byte 0x8b
 beq .Lroute_legacy_move
 .byte 0x4c
 .short .Lroute_result-0x0c0000
.Lroute_legacy_move:
 sep #$20
 lda #1
 sta !collision_props
 rep #$20
 .byte 0xa5,route_stepx
 beq .Lroute_movey
 clc
 .byte 0x65,route_x
 sta !collision_x
 .byte 0xa5,route_y
 sta !collision_y
 sep #$30
 .byte 0x22
 .short .Lsteer_fits_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 beq .Lroute_movey
 lda !collision_x
 .byte 0x85,route_x
 ldx !steer_enemy
 sta 0,x
.Lroute_movey:
 .byte 0xa5,route_stepy
 beq .Lroute_slow_done
 clc
 .byte 0x65,route_y
 sta !collision_y
 .byte 0xa5,route_x
 sta !collision_x
 lda !collision_open
 beq .Lroute_testy
 lda !collision_y
 .byte 0xc9,3,0
 bcc .Lroute_slow_done
 .byte 0xc9,125,1
 bcs .Lroute_slow_done
 bra .Lroute_accepty
.Lroute_testy:
 sep #$30
 .byte 0x22
 .short .Lsteer_fits_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 beq .Lroute_slow_done
.Lroute_accepty:
 lda !collision_y
 .byte 0x85,route_y
 ldx !steer_enemy
 sta 2,x
.Lroute_slow_done:
 .byte 0x4c
 .short .Lroute_result-0x0c0000
.Lroute_open:
 lda !enemy_skip_diagonal
 .byte 0x29,255,0
 beq .Lroute_open_move
 lda !route_cache_on
 beq .Lroute_open_move
 .byte 0xa5,route_dx
 beq .Lroute_open_move
 .byte 0xa5,route_dy
 beq .Lroute_open_move
 .byte 0x4c
 .short .Lroute_result-0x0c0000
.Lroute_open_move:
 ldx !steer_enemy
 .byte 0xa5,route_dx
 beq .Lroute_openxdone
 bmi .Lroute_openxnegative
 .byte 0xa5,route_x
 clc
 .byte 0x65,route_neighbor
 bra .Lroute_openxstore
.Lroute_openxnegative:
 .byte 0xa5,route_x
 sec
 .byte 0xe5,route_neighbor
.Lroute_openxstore:
 .byte 0x85,route_x
 sta 0,x
.Lroute_openxdone:
 .byte 0xa5,route_dy
 beq .Lroute_openydone
 bmi .Lroute_openynegative
 .byte 0xa5,route_y
 clc
 .byte 0x65,route_neighbor
 bra .Lroute_openystore
.Lroute_openynegative:
 .byte 0xa5,route_y
 sec
 .byte 0xe5,route_neighbor
.Lroute_openystore:
 .byte 0x85,route_y
 sta 2,x
.Lroute_openydone:
.Lroute_result:
 .byte 0xa5,route_y
 .byte 0x29,240,1
 asl a
 .byte 0x85,route_cell
 .byte 0xa5,route_x
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,route_cell
 sta !steer_cell
.Lroute_done:
 sep #$30
 rts

.section .text,"ax",@progbits
.Lsteer_fits_callback:
 jsr native_fits
 rtl
.global native_route_begin
native_route_begin:
 .byte 0x22
 .short .Lbridge_native_route_begin-0x0c0000
 .byte 0x8c
 rts
.global native_steer
native_steer:
 .byte 0x22
 .short .Lbridge_native_steer-0x0c0000
 .byte 0x8c
 rts

.section .pack_native,"ax",@progbits
.Lbridge_native_route_begin:
 .byte 0x20
 .short .Lfar_native_route_begin-0x0c0000
 rtl
.Lbridge_native_steer:
 .byte 0x20
 .short .Lfar_native_steer-0x0c0000
 rtl
