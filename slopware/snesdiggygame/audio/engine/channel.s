.section .text.native_channel,"ax",@progbits
.global native_channel
.global native_silent
native_silent:
    ; voice A, instrument X. All helpers use only rc2..rc13; keep their
    ; inputs in caller-clobbered rc14/15 without spilling the software stack.
    mov $0e,a
    mov $0f,x
    mov $02,#0
    call native_envelope
    mov x,$0f
    mov a,native_vib_depth+x
    beq .Lsilent_clear
    mov a,$0e
    mov $02,#0
    call native_vibrato
.Lsilent_clear:
    mov y,$0e
    mov a,#0
    mov native_left+y,a
    mov native_right+y,a
    ret
native_channel:
    mov $0e,a
    mov $0f,x
    mov y,#2
    mov native_stage,y
    mov $02,#1
    call native_envelope
    mov x,a
    mov a,$0e
    call native_mix
    mov a,#3
    mov native_stage,a
    mov $10,#0
    mov $11,#0
    mov x,$0f
    mov a,native_vib_depth+x
    beq .Lchannel_period
    mov a,$0e
    mov $02,#1
    call native_vibrato
    mov $10,a
    mov $11,x
.Lchannel_period:
    mov a,$0e
    asl a
    mov y,a
    clrc
    mov a,native_period+y
    adc a,$10
    mov $10,a
    inc y
    mov a,native_period+y
    adc a,$11
    mov $11,a
    mov y,$0e
    mov a,native_fx+y
    cmp a,#4
    bne .Lchannel_clamp
    mov a,$0e
    asl a
    mov y,a
    clrc
    mov a,native_manual_offset+y
    adc a,$10
    mov $10,a
    inc y
    mov a,native_manual_offset+y
    adc a,$11
    mov $11,a
.Lchannel_clamp:
    mov x,$0f
    mov a,native_vib_depth+x
    beq .Lchannel_pitch
    mov a,$11
    cmp a,#30
    bcc .Lchannel_pitch
    mov $10,#0
    mov $11,#30
.Lchannel_pitch:
    mov a,#4
    mov native_stage,a
    mov a,$0e
    asl a
    mov y,a
    mov a,$10
    cmp a,native_render_period+y
    bne .Lchannel_new_pitch
    inc y
    mov a,$11
    cmp a,native_render_period+y
    beq .Lchannel_done
    dec y
.Lchannel_new_pitch:
    mov a,$10
    mov native_render_period+y,a
    inc y
    mov a,$11
    mov native_render_period+y,a
    mov a,$10
    mov x,$11
    call native_pitch
    mov $02,a
    mov a,$0e
    asl a
    mov y,a
    mov a,$02
    mov native_output_pitch+y,a
    inc y
    mov a,x
    mov native_output_pitch+y,a
.Lchannel_done:
    ret
