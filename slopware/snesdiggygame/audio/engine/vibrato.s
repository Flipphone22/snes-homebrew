.section .text.native_vibrato,"ax",@progbits
.global native_vibrato
native_vibrato:
    ; voice A, instrument X, render rc2; signed period offset A/X.
    ; Caller-clobbered rc2..rc13 only. FT2 sweep and signed floor rounding.
    mov $03,a
    mov $04,x
    mov y,a
    mov a,native_vib_depth+x
    bne .Lvib_active
.Lvib_zero:
    mov a,#0
    mov x,#0
    ret
.Lvib_active:
    mov a,$03
    asl a
    mov $09,a
    mov y,a
    mov a,native_vib_amp+y
    mov $05,a
    inc y
    mov a,native_vib_amp+y
    mov $06,a
    mov y,$03
    mov a,native_vib_done+y
    bne .Lvib_phase
    mov a,native_vib_sweep_lo+x
    mov $07,a
    mov a,native_vib_sweep_hi+x
    mov $08,a
    mov a,native_released+y
    beq .Lvib_sweep
    mov $05,$07
    mov $06,$08
    bra .Lvib_phase
.Lvib_sweep:
    clrc
    mov a,$05
    adc a,$07
    mov $05,a
    mov a,$06
    adc a,$08
    mov $06,a
    mov a,native_vib_depth+x
    cmp a,$06
    bcs .Lvib_store_amp
    mov $06,a
    mov $05,#0
    mov a,#1
    mov native_vib_done+y,a
.Lvib_store_amp:
    mov y,$09
    mov a,$05
    mov native_vib_amp+y,a
    inc y
    mov a,$06
    mov native_vib_amp+y,a
.Lvib_phase:
    mov y,$03
    clrc
    mov a,native_vib_pos+y
    adc a,native_vib_rate+x
    mov native_vib_pos+y,a
    mov $07,a
    mov a,$02
    beq .Lvib_zero
    mov a,native_vib_type+x
    cmp a,#1
    beq .Lvib_square
    cmp a,#2
    beq .Lvib_saw
    cmp a,#3
    beq .Lvib_reverse
    mov y,$07
    mov a,native_sine+y
    bra .Lvib_wave
.Lvib_square:
    mov a,$07
    bmi .Lvib_positive_square
    mov a,#192
    bra .Lvib_wave
.Lvib_positive_square:
    mov a,#64
    bra .Lvib_wave
.Lvib_reverse:
    mov a,$07
    lsr a
    eor a,#255
    inc a
    bra .Lvib_saw_finish
.Lvib_saw:
    mov a,$07
    lsr a
.Lvib_saw_finish:
    clrc
    adc a,#64
    and a,#127
    setc
    sbc a,#64
.Lvib_wave:
    mov $08,#0
    cmp a,#128
    bcc .Lvib_abs
    mov $08,#1
    eor a,#255
    inc a
.Lvib_abs:
    mov $07,a
    mov y,$05
    mul ya
    mov $0a,a
    mov $0b,y
    mov a,$07
    mov y,$06
    mul ya
    clrc
    adc a,$0b
    bcc .Lvib_product
    inc y
.Lvib_product:
    ; YA = floor(abs(wave)*amp/256), rc10 retains discarded low byte.
    ; Divide YA by 64; for a negative wave round magnitude upward.
    mov $0b,y
    mov $0c,a
    and a,#63
    or a,$0a
    mov $0d,a
    mov a,$0c
    asl a
    rol $0b
    asl a
    mov a,$0b
    rol a
    mov x,#0
    mov $0c,a
    mov a,$08
    beq .Lvib_positive
    mov a,$0d
    beq .Lvib_negate
    inc $0c
.Lvib_negate:
    mov a,$0c
    beq .Lvib_positive
    eor a,#255
    inc a
    mov x,#255
    ret
.Lvib_positive:
    mov a,$0c
    ret
