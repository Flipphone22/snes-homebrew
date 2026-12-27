.section .text.native_pitch,"ax",@progbits
.global native_pitch
native_pitch:
    ; Linear period A/X (0..7680), DSP pitch A/X. Caller-clobbered rc2..rc11.
    ; Lookup at quarter-semitone resolution and rounded linear interpolation.
    mov $02,a
    mov $03,x
    mov $04,a
    mov $05,x
    lsr $05
    ror $04
    lsr $05
    ror $04
    lsr $05
    ror $04
    mov a,$04
    and a,#254
    mov $04,a
    clrc
    adc a,#<native_pitch_table
    mov $06,a
    mov a,$05
    adc a,#>native_pitch_table
    mov $07,a
    mov y,#0
    mov a,[$06]+y
    mov $08,a
    inc y
    mov a,[$06]+y
    mov $09,a
    mov a,$02
    and a,#15
    beq .Lpitch_done
    mov $0a,a
    mov a,$03
    cmp a,#30
    bcs .Lpitch_done
    lsr $05
    ror $04
    clrc
    mov a,$04
    adc a,#<native_pitch_delta
    mov $06,a
    mov a,$05
    adc a,#>native_pitch_delta
    mov $07,a
    mov y,#0
    mov a,[$06]+y
    mov y,$0a
    mul ya
    clrc
    adc a,#8
    bcc .Lpitch_round
    inc y
.Lpitch_round:
    mov $0a,y
    xcn a
    and a,#15
    mov $0b,a
    mov a,$0a
    xcn a
    or a,$0b
    mov $0a,a
    setc
    mov a,$08
    sbc a,$0a
    mov $08,a
    mov a,$09
    sbc a,#0
    mov $09,a
.Lpitch_done:
    mov a,$08
    mov x,$09
    ret
