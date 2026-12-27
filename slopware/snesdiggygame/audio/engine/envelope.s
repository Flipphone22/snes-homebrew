.section .text.native_envelope,"ax",@progbits
.global native_envelope
native_envelope:
    ; uint8 arguments: voice A, instrument X, render rc2. Result A.
    ; Only caller-clobbered rc2..rc13, A/X/Y are used. No stack allocation.
    mov $0d,a
    mov $0c,x
    mov y,a
    mov a,native_released+y
    mov $07,a
    mov a,$0d
    asl a
    mov $03,a
    mov y,a
    mov a,native_env_tick+y
    mov $04,a
    inc y
    mov a,native_env_tick+y
    mov $05,a
    mov a,native_env_flags+x
    mov $06,a
    and a,#4
    beq .Lenv_read
    mov a,native_env_loop_end_hi+x
    cmp a,$05
    bne .Lenv_read
    mov a,native_env_loop_end_lo+x
    cmp a,$04
    bne .Lenv_read
    mov a,native_env_loop_start_lo+x
    mov $04,a
    mov a,native_env_loop_start_hi+x
    mov $05,a
.Lenv_read:
    mov $08,#0
    mov a,$02
    beq .Lenv_sustain
    clrc
    mov a,native_env_start_lo+x
    adc a,$04
    mov $0a,a
    mov a,native_env_start_hi+x
    adc a,$05
    mov $0b,a
    clrc
    mov a,$0a
    adc a,#<native_env_values
    mov $0a,a
    mov a,$0b
    adc a,#>native_env_values
    mov $0b,a
    mov y,#0
    mov a,[$0a]+y
    mov $08,a
.Lenv_sustain:
    mov a,$06
    and a,#2
    beq .Lenv_advance
    mov a,$07
    bne .Lenv_advance
    mov a,native_env_sustain_hi+x
    cmp a,$05
    bne .Lenv_advance
    mov a,native_env_sustain_lo+x
    cmp a,$04
    beq .Lenv_store
.Lenv_advance:
    mov a,$05
    cmp a,native_env_end_hi+x
    bcc .Lenv_increment
    bne .Lenv_store
    mov a,$04
    cmp a,native_env_end_lo+x
    bcs .Lenv_store
.Lenv_increment:
    inc $04
    bne .Lenv_store
    inc $05
.Lenv_store:
    mov y,$03
    mov a,$04
    mov native_env_tick+y,a
    inc y
    mov a,$05
    mov native_env_tick+y,a
    mov a,$07
    beq .Lenv_done
    mov a,native_fadeout_lo+x
    mov $0a,a
    mov a,native_fadeout_hi+x
    mov $0b,a
    mov y,$03
    setc
    mov a,native_fade+y
    sbc a,$0a
    mov $04,a
    inc y
    mov a,native_fade+y
    sbc a,$0b
    bcs .Lenv_fade_store
    mov a,#0
    mov $04,#0
.Lenv_fade_store:
    mov native_fade+y,a
    dec y
    mov a,$04
    mov native_fade+y,a
.Lenv_done:
    mov a,$08
    ret
