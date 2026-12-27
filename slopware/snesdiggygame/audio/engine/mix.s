.section .text.native_mix,"ax",@progbits
.global native_mix
native_mix:
    ; voice A, envelope X. Same staged rounding as the FT2-derived C mixer.
    ; Caller-clobbered rc2..rc6 only; scale helpers clobber rc2 and A/X/Y.
    mov $03,a
    mov $02,x
    mov y,a
    mov a,native_vol+y
    cmp x,#64
    beq .Lmix_scaled
    call audio_scale64
.Lmix_scaled:
    mov $05,a
    cmp a,#0
    beq .Lmix_zero
    mov y,$03
    mov a,native_released+y
    beq .Lmix_global
    mov a,$03
    asl a
    inc a
    mov y,a
    mov a,native_fade+y
    mov $02,a
    mov a,$05
    call audio_scale128
    mov $05,a
.Lmix_global:
    mov a,native_global_volume
    cmp a,#64
    beq .Lmix_pan
    mov $02,a
    mov a,$05
    call audio_scale64
    mov $05,a
.Lmix_pan:
    mov y,$03
    mov a,native_pan+y
    ; FT2 square-root pan, normalized so centered gain stays unchanged.
    ; Keep the frequent centered path at its original cost.
    cmp a,#128
    beq .Lmix_center
    mov $06,a
    cmp a,#0
    beq .Lmix_full_left
    eor a,#255
    inc a
    mov y,a
    mov a,native_pan_factors+y
    bra .Lmix_left_factor
.Lmix_full_left:
    mov a,#181
.Lmix_left_factor:
    mov $02,a
    mov a,$05
    call audio_scale128
    mov y,$03
    mov native_left+y,a
    mov y,$06
    mov a,native_pan_factors+y
    mov $02,a
    mov a,$05
    call audio_scale128
    mov y,$03
    mov native_right+y,a
    ret
.Lmix_center:
    mov a,$05
    mov native_left+y,a
    mov native_right+y,a
    ret
.Lmix_zero:
    mov y,$03
    mov native_left+y,a
    mov native_right+y,a
    ret

.section .rodata.native_pan_factors,"a",@progbits
.global native_pan_factors
native_pan_factors:
    .byte 0,11,16,20,23,25,28,30,32,34,36,38,39,41,42,44
    .byte 45,47,48,49,51,52,53,54,55,57,58,59,60,61,62,63
    .byte 64,65,66,67,68,69,70,71,72,72,73,74,75,76,77,78
    .byte 78,79,80,81,82,82,83,84,85,85,86,87,88,88,89,90
    .byte 91,91,92,93,93,94,95,95,96,97,97,98,99,99,100,101
    .byte 101,102,102,103,104,104,105,106,106,107,107,108,109,109,110,110
    .byte 111,111,112,113,113,114,114,115,115,116,116,117,118,118,119,119
    .byte 120,120,121,121,122,122,123,123,124,124,125,125,126,126,127,127
    .byte 128,128,129,129,130,130,131,131,132,132,133,133,134,134,135,135
    .byte 136,136,137,137,138,138,139,139,139,140,140,141,141,142,142,143
    .byte 143,144,144,144,145,145,146,146,147,147,148,148,148,149,149,150
    .byte 150,151,151,151,152,152,153,153,153,154,154,155,155,156,156,156
    .byte 157,157,158,158,158,159,159,160,160,160,161,161,162,162,162,163
    .byte 163,164,164,164,165,165,166,166,166,167,167,167,168,168,169,169
    .byte 169,170,170,170,171,171,172,172,172,173,173,173,174,174,175,175
    .byte 175,176,176,176,177,177,177,178,178,179,179,179,180,180,180,181
