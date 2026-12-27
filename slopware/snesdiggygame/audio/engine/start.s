.section .text.start,"ax",@progbits
.global _start
_start:
    clrp
    mov x,#$ef
    mov sp,x
    mov $00,#$f0
    mov $01,#$fd
    jmp main
.global audio_mul8
audio_mul8:
    ; llvm-mos SPC ABI: first 16-bit argument A/X, second at rc2/rc3.
    ; Return a 16-bit result in A/X. Only 8-bit input operands are supported.
    mov y,$02
    mul ya
    mov $02,y
    mov x,$02
    ret
.global audio_scale64
audio_scale64:
    ; Rounded (low8(a)*low8(b)+32)/64, with a result bounded to 255.
    mov y,$02
    mul ya
    clrc
    adc a,#32
    bcc .Lscale64_no_carry
    inc y
.Lscale64_no_carry:
    mov $02,y
    asl a
    rol $02
    asl a
    mov a,$02
    rol a
    ret
.global audio_scale128
audio_scale128:
    ; Rounded (low8(a)*low8(b)+64)/128, with a result bounded to 255.
    mov y,$02
    mul ya
    clrc
    adc a,#64
    bcc .Lscale128_no_carry
    inc y
.Lscale128_no_carry:
    asl a
    mov a,y
    rol a
    ret
