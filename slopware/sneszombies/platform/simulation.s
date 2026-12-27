; Ordinary enemy updates stay in native word mode. Exceptional combat events
; enter the same C rules used by the portable simulation, in actor order.
.section .zp.bss,"aw",@nobits
.global sim_ptr,sim_id,sim_oldx,sim_oldy,sim_target
sim_ptr: .zero 2
sim_id: .zero 2
sim_target: .zero 2
sim_distance: .zero 2
sim_temp: .zero 2
sim_oldx: .zero 2
sim_oldy: .zero 2
sim_group: .zero 2
sim_baseid: .zero 2
.section .bss,"aw",@nobits
target_axis: .zero 2
target_mid: .zero 2
target_first: .zero 2
target_second: .zero 2
.section .sim_native,"ax",@progbits
.Lsim_distance:
 .byte 0xa4,sim_ptr
 lda 0,x
 sec
 sbc 0,y
 bpl .Lsim_dx
 eor #$ffff
 inc a
.Lsim_dx:
 .byte 0x85,sim_temp
 lda 2,x
 sec
 sbc 2,y
 bpl .Lsim_dy
 eor #$ffff
 inc a
.Lsim_dy:
 clc
 .byte 0x65,sim_temp
 rts
.section .text,"ax",@progbits
.global native_enemy_simulate
native_enemy_simulate:
 ; The caller can be the WRAM overlay. Hop to the FastROM mirror once for
 ; the whole pool, including steering and exceptional combat callbacks.
 .byte 0x22
 .short .Lsim_far-0x0c0000
 .byte 0x8c
 rts
.section .sim_native,"ax",@progbits
.Lsim_far:
 ; Steering shares this FastROM bank; no resident/far round trip is needed.
 .byte 0x20
 .short native_route_worker-0x0c0000
 .byte 0x20
 .short .Lsim_targets-0x0c0000
 .byte 0x20
 .short .Lsim_run-0x0c0000
 stz !route_cache_on
 rtl
.Lsim_targets:
 rep #$30
 .byte 0xa9,4,0
 sta !target_axis
 .byte 0xa9
 .short g+1704
 sta !target_first
 lda !g+1673
 .byte 0x29,255,0
 beq .Lsim_targets_done
 .byte 0xa9
 .short g+1668
 sta !target_first
 lda !g+1709
 .byte 0x29,255,0
 beq .Lsim_targets_done
 .byte 0xa9,255,255
 sta !target_axis
 .byte 0xa2,0,0
 lda !g+1670
 cmp !g+1706
 beq .Lsim_targets_axis
 lda !g+1668
 cmp !g+1704
 bne .Lsim_targets_done
 .byte 0xa2,2,0
.Lsim_targets_axis:
 stx !target_axis
 lda !g+1668,x
 clc
 adc !g+1704,x
 sta !target_mid
 lda !g+1668,x
 cmp !g+1704,x
 bcc .Lsim_targets_order
 beq .Lsim_targets_order
 dec !target_mid
 .byte 0xa9
 .short g+1704
 sta !target_first
 .byte 0xa9
 .short g+1668
 sta !target_second
 bra .Lsim_targets_half
.Lsim_targets_order:
 .byte 0xa9
 .short g+1704
 sta !target_second
.Lsim_targets_half:
 lda !target_mid
 lsr a
 sta !target_mid
.Lsim_targets_done:
 sep #$30
 rts
.section .rodata,"a",@progbits
sim_phase_entries: .short .Lsim_phase0-1-0x0c0000,.Lsim_phase1-1-0x0c0000,.Lsim_phase2-1-0x0c0000,.Lsim_phase3-1-0x0c0000
break_probe_offsets: .short -32,-64,32,64,-1,-2,1,2
.section .sim_native,"ax",@progbits
.Lsim_run:
 rep #$30
 .byte 0xa9
 .short g+1740
 .byte 0x85,sim_group
 .byte 0x64,sim_baseid
 lda !g+4
 .byte 0x29,3,0
 asl a
 tax
 lda !sim_phase_entries,x
 pha
 rts
.Lsim_phase0:
 .byte 0xa6,sim_group
 txa
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip0_0:
 .byte 0xa6,sim_group
 lda 20,x
 beq .Lsim_skip0_1
 txa
 clc
 .byte 0x69,11,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,1,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip0_1:
 .byte 0xa6,sim_group
 lda 31,x
 beq .Lsim_skip0_2
 txa
 clc
 .byte 0x69,22,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,2,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip0_2:
 .byte 0xa6,sim_group
 lda 42,x
 beq .Lsim_skip0_3
 txa
 clc
 .byte 0x69,33,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,3,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip0_3:
 .byte 0xa5,sim_group
 clc
 .byte 0x69,44,0
 .byte 0x85,sim_group
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,4,0
 .byte 0x85,sim_baseid
 .byte 0xc9,96,0
 bcs .Lsim_donephase0
 .byte 0x4c
 .short .Lsim_phase0-0x0c0000
.Lsim_donephase0:
 sep #$30
 rts
.Lsim_phase1:
 .byte 0xa6,sim_group
 lda 9,x
 beq .Lsim_skip1_0
 txa
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip1_0:
 .byte 0xa6,sim_group
 lda 20,x
 beq .Lsim_skip1_1
 txa
 clc
 .byte 0x69,11,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,1,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip1_1:
 .byte 0xa6,sim_group
 lda 31,x
 beq .Lsim_skip1_2
 txa
 clc
 .byte 0x69,22,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,2,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip1_2:
 .byte 0xa6,sim_group
 txa
 clc
 .byte 0x69,33,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,3,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip1_3:
 .byte 0xa5,sim_group
 clc
 .byte 0x69,44,0
 .byte 0x85,sim_group
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,4,0
 .byte 0x85,sim_baseid
 .byte 0xc9,96,0
 bcs .Lsim_donephase1
 .byte 0x4c
 .short .Lsim_phase1-0x0c0000
.Lsim_donephase1:
 sep #$30
 rts
.Lsim_phase2:
 .byte 0xa6,sim_group
 lda 9,x
 beq .Lsim_skip2_0
 txa
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip2_0:
 .byte 0xa6,sim_group
 lda 20,x
 beq .Lsim_skip2_1
 txa
 clc
 .byte 0x69,11,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,1,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip2_1:
 .byte 0xa6,sim_group
 txa
 clc
 .byte 0x69,22,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,2,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip2_2:
 .byte 0xa6,sim_group
 lda 42,x
 beq .Lsim_skip2_3
 txa
 clc
 .byte 0x69,33,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,3,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip2_3:
 .byte 0xa5,sim_group
 clc
 .byte 0x69,44,0
 .byte 0x85,sim_group
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,4,0
 .byte 0x85,sim_baseid
 .byte 0xc9,96,0
 bcs .Lsim_donephase2
 .byte 0x4c
 .short .Lsim_phase2-0x0c0000
.Lsim_donephase2:
 sep #$30
 rts
.Lsim_phase3:
 .byte 0xa6,sim_group
 lda 9,x
 beq .Lsim_skip3_0
 txa
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip3_0:
 .byte 0xa6,sim_group
 txa
 clc
 .byte 0x69,11,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,1,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip3_1:
 .byte 0xa6,sim_group
 lda 31,x
 beq .Lsim_skip3_2
 txa
 clc
 .byte 0x69,22,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,2,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip3_2:
 .byte 0xa6,sim_group
 lda 42,x
 beq .Lsim_skip3_3
 txa
 clc
 .byte 0x69,33,0
 .byte 0x85,sim_ptr
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,3,0
 .byte 0x85,sim_id
 .byte 0x20
 .short .Lsim_actor-0x0c0000
.Lsim_skip3_3:
 .byte 0xa5,sim_group
 clc
 .byte 0x69,44,0
 .byte 0x85,sim_group
 .byte 0xa5,sim_baseid
 clc
 .byte 0x69,4,0
 .byte 0x85,sim_baseid
 .byte 0xc9,96,0
 bcs .Lsim_donephase3
 .byte 0x4c
 .short .Lsim_phase3-0x0c0000
.Lsim_donephase3:
 sep #$30
 rts
.Lsim_actor:
 .byte 0xa6,sim_ptr
 lda 4,x
 .byte 0x29,255,0
 bne .Lsim_live
 .byte 0x4c
 .short .Lsim_next-0x0c0000
.Lsim_live:
 lda 5,x
 .byte 0x29,240,0
 beq .Lsim_live_one
 lsr a
 lsr a
 lsr a
 lsr a
 sep #$20
 sta !pack_motion_mask
 rep #$20
 .byte 0x20
 .short .Lsim_shared-0x0c0000
 sep #$20
 stz !pack_motion_mask
 rep #$20
 rts
.Lsim_live_one:
 ; All actors share native flash, knockback and movement. Enter the
 ; exceptional rules only when an active, unstunned devil can shoot.
 lda 5,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 bne .Lsim_shared
 lda 9,x
 .byte 0x29,255,0
 bne .Lsim_shared
 lda !g+4
 clc
 .byte 0x65,sim_id
 .byte 0x29,3,0
 bne .Lsim_shared
 lda 6,x
 .byte 0x29,255,0
 .byte 0xc9,5,0
 bcs .Lsim_shared
 .byte 0x4c
 .short .Lsim_slow-0x0c0000
.Lsim_shared:
 lda 9,x
 bne .Lsim_visualstate
 .byte 0x4c
 .short .Lsim_normal-0x0c0000
.Lsim_visualstate:
 ; Flash and knockback retain their per-tick behavior for both types.
.Lsim_ordinary:
 lda 10,x
 .byte 0x29,255,0
 beq .Lsim_clean_flash
 phx
 .byte 0xa6,sim_id
 sep #$20
 lda #1
 sta !enemy_visual_dirty,x
 rep #$20
 plx
.Lsim_clean_flash:
 sep #$20
 lda 10,x
 beq .Lsim_noflash
 dec a
 sta 10,x
.Lsim_noflash:
 lda 9,x
 beq .Lsim_normal8
 dec a
 sta 9,x
 rep #$20
 lda 7,x
 bne .Lsim_stun_motion
 .byte 0x4c
 .short .Lsim_next-0x0c0000
.Lsim_stun_motion:
 .byte 0x4c
 .short .Lsim_knockback-0x0c0000
.Lsim_normal8:
 rep #$20
.Lsim_normal:
 lda !g+4
 clc
 .byte 0x65,sim_id
 .byte 0x29,3,0
 beq .Lsim_active
 .byte 0x4c
 .short .Lsim_next-0x0c0000
.Lsim_active:
.Lsim_target0:
 ; Cooldown changes even when an invulnerable player blocks the attack.
 ; Handle that common crowd case here, without entering C per attacker.
 sep #$20
 lda 6,x
 cmp #5
 bcs .Lsim_cool
 lda #4
 sec
.Lsim_cool:
 sbc #4
 sta 6,x
 rep #$20
 lda !target_axis
 .byte 0xc9,255,255
 beq .Lsim_targets_general
 .byte 0xc9,4,0
 beq .Lsim_target_first
 .byte 0xc9,2,0
 beq .Lsim_target_y
 lda 0,x
 bra .Lsim_target_compare
.Lsim_target_y:
 lda 2,x
.Lsim_target_compare:
 cmp !target_mid
 bcc .Lsim_target_first
 beq .Lsim_target_first
 lda !target_second
 bra .Lsim_target_store
.Lsim_target_first:
 lda !target_first
.Lsim_target_store:
 .byte 0x85,sim_target
 .byte 0x4c
 .short .Lsim_contact-0x0c0000
.Lsim_targets_general:
 .byte 0xa9
 .short g+1668
 .byte 0x85,sim_target
 lda !g+1673
 .byte 0x29,255,0
 beq .Lsim_target1
 lda !g+1709
 .byte 0x29,255,0
 beq .Lsim_contact
 .byte 0xa2
 .short g+1668
 .byte 0x20
 .short .Lsim_distance-0x0c0000
 .byte 0x85,sim_distance
 .byte 0xa2
 .short g+1704
 .byte 0x20
 .short .Lsim_distance-0x0c0000
 .byte 0xc5,sim_distance
 bcs .Lsim_contact
.Lsim_target1:
 .byte 0xa9
 .short g+1704
 .byte 0x85,sim_target
.Lsim_contact:
 .byte 0xa6,sim_ptr
 lda 5,x
 .byte 0x29,240,0
 beq .Lsim_contact_one
 sep #$30
 .byte 0x22
 .short .Lsim_pack_contact_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 beq .Lsim_pack_no_contact
 .byte 0xa6,sim_ptr
 .byte 0xa4,sim_target
 .byte 0x4c
 .short .Lsim_contact_range-0x0c0000
.Lsim_pack_no_contact:
 ; The C contact callback may clobber X; movement needs the actor pointer.
 .byte 0xa6,sim_ptr
 .byte 0x4c
 .short .Lsim_move-0x0c0000
.Lsim_contact_one:
 .byte 0xa6,sim_ptr
 .byte 0xa4,sim_target
 lda 0,x
 sec
 sbc 0,y
 clc
 .byte 0x69,10,0
 .byte 0xc9,21,0
 bcs .Lsim_move
 lda 2,x
 sec
 sbc 2,y
 clc
 .byte 0x69,9,0
 .byte 0xc9,19,0
 bcs .Lsim_move
.Lsim_contact_range:
 lda 8,y
 .byte 0x29,255,0
 beq .Lsim_hurt
 .byte 0x4c
 .short .Lsim_next-0x0c0000
.Lsim_hurt:
 .byte 0xa5,sim_target
 sta !steer_target
 .byte 0xa9,3,0
 .byte 0x4c
 .short .Lsim_event-0x0c0000
.Lsim_move:
 lda !enemy_base_speed
 .byte 0x29,255,0
 sep #$20
 sta !steer_speed
 lda 5,x
 cmp #1
 bne .Lsim_speed_ready
 lda !steer_speed
 asl a
 sta !steer_speed
.Lsim_speed_ready:
 rep #$20
 lda 0,x
 .byte 0x85,sim_oldx
 lda 2,x
 .byte 0x85,sim_oldy
 .byte 0xa5,sim_ptr
 sta !steer_enemy
 .byte 0xa5,sim_target
 sta !steer_target
 sep #$30
 .byte 0x20
 .short native_steer_worker-0x0c0000
 rep #$30
 .byte 0xa6,sim_ptr
 lda 0,x
 .byte 0xc5,sim_oldx
 bne .Lsim_changed
 lda 2,x
 .byte 0xc5,sim_oldy
 beq .Lsim_unchanged
.Lsim_changed:
 .byte 0x20
 .short .Lsim_grid_changed-0x0c0000
.Lsim_unchanged:
 lda !steer_wall
 .byte 0xc9,255,255
 beq .Lsim_mine
 .byte 0xa9,1,0
 .byte 0x4c
 .short .Lsim_event-0x0c0000
.Lsim_mine:
 .byte 0xa6,sim_ptr
 lda 0,x
 .byte 0xc5,sim_oldx
 bne .Lsim_blocked_done
 lda 2,x
 .byte 0xc5,sim_oldy
 bne .Lsim_blocked_done
 lda 6,x
 .byte 0x29,255,0
 bne .Lsim_blocked_done
 lda !g+4
 clc
 .byte 0x65,sim_id
 .byte 0x29,15,0
 bne .Lsim_blocked_done
 ; The C search can only affect these eight cardinal cells. Most blocked
 ; crowds have no nearby breakable prop: reject that case in native mode.
 lda !steer_cell
 .byte 0xc9,0,3
 bcs .Lsim_blocked_done
 .byte 0xa0,14,0
.Lsim_probe_prop:
 lda !break_probe_offsets,y
 clc
 adc !steer_cell
 .byte 0xc9,0,3
 bcs .Lsim_probe_next
 tax
 sep #$20
 lda !g+36,x
 cmp #2
 beq .Lsim_probe_found
 cmp #3
 beq .Lsim_probe_found
 rep #$20
.Lsim_probe_next:
 dey
 dey
 bpl .Lsim_probe_prop
 bra .Lsim_blocked_done
.Lsim_probe_found:
 rep #$20
 .byte 0xa9,4,0
 .byte 0x4c
 .short .Lsim_event-0x0c0000
.Lsim_blocked_done:
 .byte 0x4c
 .short .Lsim_next-0x0c0000
; Exact per-axis collision and drag for ordinary stunned actors.
.Lsim_knockback:

 .byte 0xa6,sim_ptr

 lda 0,x

 .byte 0x85,sim_oldx

 lda 2,x

 .byte 0x85,sim_oldy

 lda 7,x

 bne .Lsim_knock_motion

 .byte 0x4c
 .short .Lsim_next-0x0c0000

.Lsim_knock_motion:
 lda !pack_motion_mask
 .byte 0x29,255,0
 beq .Lsim_knock_one
 .byte 0x4c
 .short .Lsim_knocklegacy-0x0c0000
.Lsim_knock_one:

 lda 7,x

 .byte 0x29,255,0

 clc

 .byte 0x69,8,0

 .byte 0x29,255,0

 .byte 0xc9,17,0

 bcc .Lsim_knock_xrange

 .byte 0x4c
 .short .Lsim_knockslow-0x0c0000

.Lsim_knock_xrange:

 lda 8,x

 .byte 0x29,255,0

 clc

 .byte 0x69,8,0

 .byte 0x29,255,0

 .byte 0xc9,17,0

 bcc .Lsim_knock_yrange

 .byte 0x4c
 .short .Lsim_knockslow-0x0c0000

.Lsim_knock_yrange:

 lda 0,x

 .byte 0xc9,0,2

 bcc .Lsim_knock_xvalid

 .byte 0x4c
 .short .Lsim_knockslow-0x0c0000

.Lsim_knock_xvalid:

 lda 2,x

 .byte 0xc9,128,1

 bcc .Lsim_knock_yvalid

 .byte 0x4c
 .short .Lsim_knockslow-0x0c0000

.Lsim_knock_yvalid:

 .byte 0x29,240,1

 asl a

 .byte 0x85,sim_temp

 lda 0,x

 lsr a

 lsr a

 lsr a

 lsr a

 clc

 .byte 0x65,sim_temp

 asl a

 tax

 .byte 0xbf,0,0x80,0x7f

 cmp !collision_revision

 beq .Lsim_knock_cached

 .byte 0x4c
 .short .Lsim_knockslow-0x0c0000

.Lsim_knock_cached:

 .byte 0xbf,0,0x8c,0x7f

 beq .Lsim_knock_empty

 .byte 0x4c
 .short .Lsim_knockslow-0x0c0000

.Lsim_knock_empty:

.global knockback_open

knockback_open:

 .byte 0xa6,sim_ptr

 lda 7,x

 .byte 0x29,255,0

 beq .Lsim_open_xdone

 .byte 0xc9,128,0

 bcc .Lsim_open_xsigned

 .byte 0x09,0,255

.Lsim_open_xsigned:

 .byte 0x85,sim_temp

 clc

 adc 0,x

 sta 0,x

 .byte 0xa5,sim_temp

 bmi .Lsim_open_xnegative

 dec a

 bra .Lsim_open_xdrag

.Lsim_open_xnegative:

 inc a

.Lsim_open_xdrag:

 sep #$20

 sta 7,x

 rep #$20

.Lsim_open_xdone:

 lda 8,x

 .byte 0x29,255,0

 beq .Lsim_open_ydone

 .byte 0xc9,128,0

 bcc .Lsim_open_ysigned

 .byte 0x09,0,255

.Lsim_open_ysigned:

 .byte 0x85,sim_temp

 clc

 adc 2,x

 sta 2,x

 .byte 0xa5,sim_temp

 bmi .Lsim_open_ynegative

 dec a

 bra .Lsim_open_ydrag

.Lsim_open_ynegative:

 inc a

.Lsim_open_ydrag:

 sep #$20

 sta 8,x

 rep #$20

.Lsim_open_ydone:

 .byte 0x20
 .short .Lsim_grid_changed-0x0c0000

 .byte 0x4c
 .short .Lsim_next-0x0c0000

.Lsim_knockslow:
 .byte 0x22
 .short native_knock_cached-0x0b0000
 .byte 0x8b
 beq .Lsim_knocklegacy
 .byte 0xa6,sim_ptr
 .byte 0x20
 .short .Lsim_grid_changed-0x0c0000
 .byte 0x4c
 .short .Lsim_next-0x0c0000
.Lsim_knocklegacy:
 sep #$20
 lda #1
 sta !collision_props
 rep #$20
 .byte 0xa6,sim_ptr
 lda 7,x
 .byte 0x29,255,0
 bne .Lsim_knockx
 .byte 0x4c
 .short .Lsim_dragxdone-0x0c0000
.Lsim_knockx:
 .byte 0xc9,128,0
 bcc .Lsim_positivex
 .byte 0x09,0,255
.Lsim_positivex:
 .byte 0x85,sim_temp
 clc
 adc 0,x
 sta !collision_x
 lda 2,x
 sta !collision_y
 sep #$30
 .byte 0x22
 .short .Lsim_callback_native_fits
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 beq .Lsim_dragx
 .byte 0xa6,sim_ptr
 lda !collision_x
 sta 0,x
.Lsim_dragx:
 .byte 0xa6,sim_ptr
 .byte 0xa5,sim_temp
 bmi .Lsim_negdragx
 dec a
 bra .Lsim_storedragx
.Lsim_negdragx:
 inc a
.Lsim_storedragx:
 sep #$20
 sta 7,x
 rep #$20
.Lsim_dragxdone:
 .byte 0xa6,sim_ptr
 lda 8,x
 .byte 0x29,255,0
 bne .Lsim_knocky
 .byte 0x4c
 .short .Lsim_dragydone-0x0c0000
.Lsim_knocky:
 .byte 0xc9,128,0
 bcc .Lsim_positivey
 .byte 0x09,0,255
.Lsim_positivey:
 .byte 0x85,sim_temp
 clc
 adc 2,x
 sta !collision_y
 lda 0,x
 sta !collision_x
 sep #$30
 .byte 0x22
 .short .Lsim_callback_native_fits
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 beq .Lsim_dragy
 .byte 0xa6,sim_ptr
 lda !collision_y
 sta 2,x
.Lsim_dragy:
 .byte 0xa6,sim_ptr
 .byte 0xa5,sim_temp
 bmi .Lsim_negdragy
 dec a
 bra .Lsim_storedragy
.Lsim_negdragy:
 inc a
.Lsim_storedragy:
 sep #$20
 sta 8,x
 rep #$20
.Lsim_dragydone:
 .byte 0xa6,sim_ptr
 .byte 0x20
 .short .Lsim_grid_changed-0x0c0000
 .byte 0x4c
 .short .Lsim_next-0x0c0000
.Lsim_slow:
 .byte 0xa6,sim_ptr
 lda 0,x
 .byte 0x85,sim_oldx
 lda 2,x
 .byte 0x85,sim_oldy
 .byte 0xa6,sim_id
 sep #$20
 lda #1
 sta !enemy_visual_dirty,x
 rep #$20
 .byte 0xa9,0,0
.Lsim_event:
 sep #$20
 sta !enemy_event_kind
 .byte 0xa5,sim_id
 sta !enemy_event_index
 rep #$20
 .byte 0xa5,sim_ptr
 sta !enemy_event_actor
 sep #$30
 .byte 0x22
 .short .Lsim_callback_game_enemy_event
 .byte 0x80
 rep #$30
 lda !enemy_event_kind
 .byte 0x29,255,0
 bne .Lsim_next
 .byte 0xa6,sim_ptr
 .byte 0x20
 .short .Lsim_position_ready-0x0c0000
.Lsim_next:
 rts

.Lsim_grid_changed:
 lda 0,x
 .byte 0xc5,sim_oldx
 bne .Lsim_check_crowd
 lda 2,x
 .byte 0xc5,sim_oldy
 bne .Lsim_check_crowd
 rts
.Lsim_check_crowd:
 phx
 .byte 0x22
 .short native_crowd_sim_move-0x0b0000
 .byte 0x8b
 plx
.Lsim_position_ready:
 lda 0,x
 .byte 0xc5,sim_oldx
 bne .Lsim_mark_moved
 lda 2,x
 .byte 0xc5,sim_oldy
 beq .Lsim_pixels_unchanged
.Lsim_mark_moved:
 phx
 .byte 0xa6,sim_id
 sep #$20
 lda #1
 sta !enemy_visual_dirty,x
 rep #$20
 plx
.Lsim_pixels_unchanged:
 ; Within-bin motion leaves every spatial bullet candidate unchanged.
 lda 0,x
 .byte 0x45,sim_oldx
 .byte 0x85,sim_temp
 lda 2,x
 .byte 0x45,sim_oldy
 .byte 0x05,sim_temp
 .byte 0x29,224,255
 beq .Lsim_samebin
 .byte 0xa5,sim_id
 .byte 0x22
 .short .Lsim_callback_native_grid_move
 .byte 0x80
.Lsim_samebin:
 rts

.section .text,"ax",@progbits
.Lsim_callback_native_fits:
 jsr native_fits
 rtl
.Lsim_callback_game_enemy_event:
 jsr game_enemy_event
 rtl
.Lsim_callback_native_grid_move:
 jsr native_grid_move
 rtl

.section .text,"ax",@progbits
.Lsim_pack_contact_callback:
 jsr game_pack_contact_impl
 rtl
