.section .text.native_output,"ax",@progbits
.global native_render_all
native_render_all:
    ; Six slots, one active logical context. rc11..13 retain the loop/candidate
    ; across native_output (rc2..10). No callee-saved register or stack scratch.
    mov $0b,#0
.Lrender_slot:
    mov x,$0b
    mov a,slot_context+x
    cmp a,native_context
    beq .Lrender_owned
    jmp .Lrender_next
.Lrender_owned:
    mov a,slot_wait+x
    beq .Lrender_select
    jmp .Lrender_next
.Lrender_select:
    mov a,slot_gain+x
    or a,slot_goal+x
    bne .Lrender_active
    jmp .Lrender_next
.Lrender_active:
    mov a,#5
    mov native_stage,a
    mov a,slot_source_a+x
    mov $0c,a
    mov a,slot_source_b+x
    mov $0d,a
    cmp a,#255
    beq .Lrender_selected
    mov a,native_ticks
    and a,#1
    beq .Lrender_test_gain
    mov $0c,$0d
.Lrender_test_gain:
    mov y,$0c
    mov a,native_left+y
    or a,native_right+y
    bne .Lrender_selected
    mov a,$0c
    cmp a,slot_source_a+x
    beq .Lrender_other_b
    mov a,slot_source_a+x
    mov $0c,a
    bra .Lrender_selected
.Lrender_other_b:
    mov $0c,$0d
.Lrender_selected:
    mov y,$0c
    cmp y,#255
    bne .Lrender_test_inst
    jmp .Lrender_off
.Lrender_test_inst:
    mov a,native_inst+y
    bne .Lrender_test_fresh
    jmp .Lrender_off
.Lrender_test_fresh:
    mov a,slot_fresh+x
    beq .Lrender_key
    mov a,native_fresh+y
    bne .Lrender_acquire
    mov a,$0d
    cmp a,#255
    bne .Lrender_fresh_other
    jmp .Lrender_next
.Lrender_fresh_other:
    mov a,$0c
    cmp a,slot_source_a+x
    beq .Lrender_fresh_b
    mov a,slot_source_a+x
    mov $0c,a
    bra .Lrender_fresh_check
.Lrender_fresh_b:
    mov $0c,$0d
.Lrender_fresh_check:
    mov y,$0c
    mov a,native_fresh+y
    bne .Lrender_acquire
    jmp .Lrender_next
.Lrender_acquire:
    mov a,#0
    mov slot_fresh+x,a
    mov a,voice_masks+x
    or a,native_fading
    mov native_fading,a
.Lrender_key:
    mov $02,#0
    mov a,active+x
    beq .Lrender_key_on
    mov a,native_dsp_inst+x
    cmp a,native_inst+y
    bne .Lrender_key_on
    mov a,native_owner+x
    cmp a,$0c
    bne .Lrender_output
    mov a,native_pending+y
    beq .Lrender_output
.Lrender_key_on:
    mov $02,#1
.Lrender_output:
    mov a,$0c
    mov native_owner+x,a
    mov a,#0
    mov native_pending+y,a
    inc a
    mov active+x,a
    mov a,$0b
    mov x,$0c
    call native_output
    bra .Lrender_next
.Lrender_off:
    mov a,#255
    mov native_owner+x,a
    mov a,#0
    mov active+x,a
    mov slot_left+x,a
    mov slot_right+x,a
    mov a,$0b
    xcn a
    mov $f2,a
    mov $f3,#0
    inc $f2
    mov $f3,#0
    or a,#5
    mov $f2,a
    mov $f3,#0
    or a,#2
    mov $f2,a
    mov $f3,#0
.Lrender_next:
    inc $0b
    mov a,$0b
    cmp a,#6
    beq .Lrender_done
    jmp .Lrender_slot
.Lrender_done:
    ret

.global native_output
native_output:
    ; slot A, logical voice X, key-on rc2. Selection/ownership remain in C.
    ; Caller-clobbered rc2..rc10 only; MUL helpers change rc2 and A/X/Y.
    mov $03,a
    mov $04,x
    mov $05,$02
    xcn a
    mov $06,a
    or a,#2
    mov $f2,a
    mov a,x
    asl a
    mov y,a
    mov a,native_output_pitch+y
    mov $f3,a
    inc $f2
    inc y
    mov a,native_output_pitch+y
    mov $f3,a
    mov x,$03
    mov a,voice_masks+x
    mov $07,a
    and a,mute
    bne .Loutput_muted
    mov a,music_gain
    beq .Loutput_muted
    mov x,$04
    mov a,native_left+x
    mov y,a
    mov a,music_levels+y
    mov $08,a
    mov a,native_right+x
    mov y,a
    mov a,music_levels+y
    mov $09,a
    bra .Loutput_gain
.Loutput_muted:
    mov $08,#0
    mov $09,#0
.Loutput_gain:
    mov y,$03
    mov a,$08
    mov slot_left+y,a
    mov a,$09
    mov slot_right+y,a
    mov a,slot_gain+y
    cmp a,#64
    beq .Loutput_volume
    mov $0a,a
    mov $02,a
    mov a,$08
    call audio_scale64
    mov $08,a
    mov $02,$0a
    mov a,$09
    call audio_scale64
    mov $09,a
.Loutput_volume:
    mov $f2,$06
    mov $f3,$08
    inc $f2
    mov $f3,$09
    mov a,$05
    beq .Loutput_done
    mov x,$04
    mov a,native_inst+x
    mov y,$03
    mov native_dsp_inst+y,a
    mov $08,a
    mov a,$06
    or a,#4
    mov $f2,a
    mov $f3,$08
    inc $f2
    mov $f3,#0
    mov a,$06
    or a,#7
    mov $f2,a
    mov $f3,#127
    mov $f2,#$5c
    mov $f3,#0
    mov $f2,#$4c
    mov $f3,$07
    inc note_count
    mov y,$03
    mov a,native_keyons+y
    inc a
    mov native_keyons+y,a
.Loutput_done:
    ret
.section .text.native_fade_volume,"ax",@progbits
.global native_fade_volume
native_fade_volume:
    ; Slot A, cached bus gains times its 0..64 depth gain. Clobbers rc2..7.
    mov x,a
    xcn a
    mov $06,a
    mov a,slot_gain+x
    mov $07,a
    mov a,slot_left+x
    mov $04,a
    mov a,slot_right+x
    mov $05,a
    or a,$04
    beq .Lfade_volume_done
    mov a,$06
    mov $f2,a
    mov a,$04
    mov y,$07
    mul ya
    clrc
    adc a,#32
    bcc .Lfade_left_carry
    inc y
.Lfade_left_carry:
    mov $02,y
    asl a
    rol $02
    asl a
    mov a,$02
    rol a
    mov $f3,a
    inc $f2
    mov a,$05
    mov y,$07
    mul ya
    clrc
    adc a,#32
    bcc .Lfade_right_carry
    inc y
.Lfade_right_carry:
    mov $02,y
    asl a
    rol $02
    asl a
    mov a,$02
    rol a
    mov $f3,a
.Lfade_volume_done:
    ret

.section .text.native_drain_tick,"ax",@progbits
.global native_drain_tick
native_drain_tick:
    ; Depth drain: every target is its existing context at gain zero. No
    ; ownership change is possible here; depth_tick retires contexts only
    ; after all six gains reach zero. rc8/9 survive native_fade_volume.
    ; Clobbers rc2..9. Fresh-note/reuse waits cannot delay a downward ramp.
    mov a,#1
    mov native_fade_busy,a
    mov $08,#0
    mov $09,#0
.Ldrain_slot:
    mov x,$08
    mov a,slot_gain+x
    beq .Ldrain_next
    dec a
    mov slot_gain+x,a
    mov a,$08
    call native_fade_volume
    mov x,$08
    mov a,slot_gain+x
    beq .Ldrain_next
    mov a,voice_masks+x
    or a,$09
    mov $09,a
.Ldrain_next:
    inc $08
    mov a,$08
    cmp a,#6
    bne .Ldrain_slot
    mov a,$09
    mov native_fading,a
    mov a,#0
    mov native_fade_busy,a
    ret

.section .text.native_fade_tick,"ax",@progbits
.global native_fade_tick
native_fade_tick:
    ; Preflight before changing any gain. Reuse/fresh-note work falls back to
    ; native_fade_slow; ordinary ramps use only rc2..9 (caller-clobbered).
    mov a,native_fading
    bne .Lfade_preflight
    ret
.Lfade_preflight:
    mov $08,a
    mov a,#1
    mov native_fade_busy,a
    mov x,#0
.Lfade_check_slot:
    lsr $08
    bcc .Lfade_check_next
    mov a,slot_wait+x
    or a,slot_fresh+x
    bne .Lfade_slow
    mov a,slot_target+x
    cmp a,slot_context+x
    bne .Lfade_slow
.Lfade_check_next:
    inc x
    cmp x,#6
    bne .Lfade_check_slot
    bra .Lfade_fast
.Lfade_slow:
    jmp native_fade_slow
.Lfade_fast:
    mov $08,#0
    mov $09,#0
.Lfade_fast_slot:
    mov x,$08
    mov a,voice_masks+x
    and a,native_fading
    beq .Lfade_fast_next
    mov a,slot_gain+x
    cmp a,slot_goal+x
    beq .Lfade_fast_next
    bcc .Lfade_fast_up
    dec a
    bra .Lfade_fast_store
.Lfade_fast_up:
    inc a
.Lfade_fast_store:
    mov slot_gain+x,a
    bne .Lfade_fast_volume
    mov a,#1
    mov native_needed_dirty,a
.Lfade_fast_volume:
    mov a,$08
    call native_fade_volume
    mov x,$08
    mov a,slot_gain+x
    cmp a,slot_goal+x
    beq .Lfade_fast_next
    mov a,voice_masks+x
    or a,$09
    mov $09,a
.Lfade_fast_next:
    inc $08
    mov a,$08
    cmp a,#6
    bne .Lfade_fast_slot
    mov a,$09
    mov native_fading,a
    mov a,#0
    mov native_fade_busy,a
    ret
