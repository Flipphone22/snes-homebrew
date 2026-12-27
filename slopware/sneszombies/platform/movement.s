; Two cached-mask tests preserve the original X-then-Y footprint decisions.
; No collision dimensions, per-axis order or movement speeds are changed.
.section .render_helpers,"ax",@progbits
.global native_vector_move,native_vector_accept
native_vector_move:
 lda !steer_speed
 .byte 0x29,255,0
 sec
 .byte 0xe9,1,0
 .byte 0xc9,10,0
 bcc .Lvector_speed
 .byte 0x4c
 .short .Lvector_no-0x0b0000
.Lvector_speed:
 asl a
 asl a
 .byte 0x85,route_dir
 .byte 0xa5,route_stepx
 beq .Lvector_x_zero
 bmi .Lvector_x_negative
 .byte 0xa9,2,0
 bra .Lvector_x_ready
.Lvector_x_zero:
 .byte 0xa9,1,0
 bra .Lvector_x_ready
.Lvector_x_negative:
 .byte 0xa9,0,0
.Lvector_x_ready:
 .byte 0x85,route_best
 .byte 0xa5,route_stepy
 beq .Lvector_y_zero
 bmi .Lvector_y_negative
 .byte 0xa9,6,0
 bra .Lvector_y_ready
.Lvector_y_zero:
 .byte 0xa9,3,0
 bra .Lvector_y_ready
.Lvector_y_negative:
 .byte 0xa9,0,0
.Lvector_y_ready:
 clc
 .byte 0x65,route_best
 tax
 .byte 0xbf
 .short .Lvector_directions-0x0b0000
 .byte 0x8b
 .byte 0x29,255,0
 .byte 0xc9,255,0
 bne .Lvector_direction
 .byte 0x4c
 .short .Lvector_no-0x0b0000
.Lvector_direction:
 clc
 .byte 0x65,route_dir
 .byte 0x85,route_dir
 ; Obtain the live terrain mask before reusing the route scratch pointer.
 .byte 0xa5,route_cell
 asl a
 tax
 .byte 0xbf,0,0x80,0x7f
 cmp !collision_revision
 beq .Lvector_cached
 .byte 0x4c
 .short .Lvector_no-0x0b0000
.Lvector_cached:
 .byte 0xbf,0,0x8c,0x7f
 .byte 0x85,route_best
 .byte 0xa5,route_dir
 asl a
 clc
 .byte 0x65,route_dir
 tax
 .byte 0xbf
 .short vector_groups-0x0b0000
 .byte 0x8b
 .byte 0x85,route_neighbor
 .byte 0xbf
 .short vector_groups+2-0x0b0000
 .byte 0x8b
 .byte 0x85,route_dist
 .byte 0xa5,route_y
 .byte 0x29,15,0
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,route_dir
 .byte 0xa5,route_x
 .byte 0x29,15,0
 .byte 0x05,route_dir
 asl a
 tay
 .byte 0xb7,route_neighbor
 .byte 0x25,route_best
 bne .Lvector_x_blocked
 .byte 0xa5,route_x
 clc
 .byte 0x65,route_stepx
 .byte 0x85,route_x
 tya
 clc
 .byte 0x69,0,2
 tay
 bra .Lvector_y
.Lvector_x_blocked:
 tya
 clc
 .byte 0x69,0,4
 tay
.Lvector_y:
 .byte 0xb7,route_neighbor
 .byte 0x25,route_best
 bne .Lvector_store
 .byte 0xa5,route_y
 clc
 .byte 0x65,route_stepy
 .byte 0x85,route_y
.Lvector_store:
native_vector_accept:
 ldx !steer_enemy
 .byte 0xa5,route_x
 sta 0,x
 .byte 0xa5,route_y
 sta 2,x
 .byte 0xa9,1,0
 rtl
.Lvector_no:
 .byte 0xa9,0,0
 rtl
.Lvector_directions: .byte 0,255,1,255,255,255,2,255,3

; Cardinal movement needs one footprint test, using the same live terrain mask.
.global native_axis_move,native_axis_accept
native_axis_move:
 .byte 0xa5,route_stepx
 beq .Laxis_y
 .byte 0xa0,0,0
 bra .Laxis_delta
.Laxis_y:
 .byte 0xa5,route_stepy
 .byte 0xa0,24,0
.Laxis_delta:
 .byte 0xc9,0,0
 beq .Laxis_yes
 clc
 .byte 0x69,12,0
 .byte 0xc9,25,0
 bcs .Laxis_no
 .byte 0xc9,12,0
 bcc .Laxis_negative
 dec a
.Laxis_negative:
 .byte 0x85,route_dir
 tya
 clc
 .byte 0x65,route_dir
 .byte 0x85,route_dir
 .byte 0xa5,route_cell
 asl a
 tax
 .byte 0xbf,0,0x80,0x7f
 cmp !collision_revision
 bne .Laxis_no
 .byte 0xbf,0,0x8c,0x7f
 .byte 0x85,route_best
 .byte 0xa5,route_dir
 asl a
 clc
 .byte 0x65,route_dir
 tax
 .byte 0xbf
 .short axis_groups-0x0b0000
 .byte 0x8b
 .byte 0x85,route_neighbor
 .byte 0xbf
 .short axis_groups+2-0x0b0000
 .byte 0x8b
 .byte 0x85,route_dist
 .byte 0xa5,route_y
 .byte 0x29,15,0
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,route_dir
 .byte 0xa5,route_x
 .byte 0x29,15,0
 .byte 0x05,route_dir
 asl a
 tay
 .byte 0xb7,route_neighbor
 .byte 0x25,route_best
 bne .Laxis_yes
native_axis_accept:
 .byte 0xa5,route_x
 clc
 .byte 0x65,route_stepx
 .byte 0x85,route_x
 .byte 0xa5,route_y
 clc
 .byte 0x65,route_stepy
 .byte 0x85,route_y
 ldx !steer_enemy
 .byte 0xa5,route_x
 sta 0,x
 .byte 0xa5,route_y
 sta 2,x
.Laxis_yes:
 .byte 0xa9,1,0
 rtl
.Laxis_no:
 .byte 0xa9,0,0
 rtl

; Ordinary recoil uses equal diagonal components or a single axis. Reuse the
; exact movement selectors and leave unusual injected velocities to native_fits.
.global native_knock_cached
native_knock_cached:
 .byte 0xa6,sim_ptr
 stx !steer_enemy
 lda 0,x
 .byte 0xc9,0,2
 bcc .Lknock_x_valid
 .byte 0x4c
 .short .Lknock_no-0x0b0000
.Lknock_x_valid:
 .byte 0x85,route_x
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,route_cell
 lda 2,x
 .byte 0xc9,128,1
 bcs .Lknock_no
 .byte 0x85,route_y
 .byte 0x29,240,1
 asl a
 clc
 .byte 0x65,route_cell
 .byte 0x85,route_cell
 lda 7,x
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lknock_x_signed
 .byte 0x09,0,255
.Lknock_x_signed:
 .byte 0x85,route_stepx
 bpl .Lknock_x_abs
 eor #$ffff
 inc a
.Lknock_x_abs:
 .byte 0x85,route_dir
 lda 8,x
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lknock_y_signed
 .byte 0x09,0,255
.Lknock_y_signed:
 .byte 0x85,route_stepy
 bpl .Lknock_y_abs
 eor #$ffff
 inc a
.Lknock_y_abs:
 beq .Lknock_axis
 .byte 0xa4,route_dir
 beq .Lknock_axis
 .byte 0xc5,route_dir
 bne .Lknock_no
 .byte 0xc9,11,0
 bcs .Lknock_no
 sep #$20
 sta !steer_speed
 rep #$20
 .byte 0x22
 .short native_vector_move-0x0b0000
 .byte 0x8b
 bra .Lknock_result
.Lknock_axis:
 .byte 0x22
 .short native_axis_move-0x0b0000
 .byte 0x8b
.Lknock_result:
 beq .Lknock_no
 .byte 0xa6,sim_ptr
 sep #$20
 lda 7,x
 beq .Lknock_drag_y
 bmi .Lknock_drag_x_negative
 dec a
 bra .Lknock_drag_x_store
.Lknock_drag_x_negative:
 inc a
.Lknock_drag_x_store:
 sta 7,x
.Lknock_drag_y:
 lda 8,x
 beq .Lknock_drag_done
 bmi .Lknock_drag_y_negative
 dec a
 bra .Lknock_drag_y_store
.Lknock_drag_y_negative:
 inc a
.Lknock_drag_y_store:
 sta 8,x
.Lknock_drag_done:
 rep #$20
 .byte 0xa9,1,0
 rtl
.Lknock_no:
 .byte 0xa9,0,0
 rtl

.section .text,"ax",@progbits
.global native_camera
native_camera:
 .byte 0x22
 .short .Lcamera_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lcamera_far:
 rep #$30
 .byte 0xa2
 .short g+1668
 lda !g+1673
 .byte 0x29,255,0
 bne .Lcamera_selected
 lda !g+1709
 .byte 0x29,255,0
 beq .Lcamera_selected
 .byte 0xa2
 .short g+1704
.Lcamera_selected:
 lda 0,x
 .byte 0x85,route_x
 lda 2,x
 .byte 0x85,route_y
 lda !g+21
 .byte 0x29,255,0
 beq .Lcamera_clamp
 lda !g+1673
 .byte 0x29,255,0
 beq .Lcamera_clamp
 lda !g+1709
 .byte 0x29,255,0
 beq .Lcamera_clamp
 lda !g+1668
 clc
 adc !g+1704
 lsr a
 .byte 0x85,route_x
 lda !g+1670
 clc
 adc !g+1706
 lsr a
 .byte 0x85,route_y
.Lcamera_clamp:
 .byte 0xa5,route_x
 sec
 .byte 0xe9,128,0
 bpl .Lcamera_x_positive
 .byte 0xa9,0,0
.Lcamera_x_positive:
 .byte 0xc9,1,1
 bcc .Lcamera_x_ready
 .byte 0xa9,0,1
.Lcamera_x_ready:
 sta !g+32
 .byte 0xa5,route_y
 sec
 .byte 0xe9,88,0
 bpl .Lcamera_y_positive
 .byte 0xa9,0,0
.Lcamera_y_positive:
 .byte 0xc9,209,0
 bcc .Lcamera_y_ready
 .byte 0xa9,208,0
.Lcamera_y_ready:
 sta !g+34
 sep #$30
 rtl
