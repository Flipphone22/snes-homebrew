; Putting the room back where sprites were (see eraseSprites in atari.c),
; which the compiler makes about twice as slow. In RAM, as the rest of the
; frame interrupt.

BEHIND_HIGH = 0x10              ; the background is 0x1000 after the screen
LINE_BYTES  = 32

; void atari_erase(uint8_t *out, uint8_t width, uint8_t lines)
; out is in __rc2 and __rc3, width in A, lines in X.
        .section .ram_code.atari_erase, "ax"
        .global atari_erase
atari_erase:
        sec
        sbc     #1
        sta     __rc6                   ; the last byte of a line
        lda     __rc2
        sta     __rc4
        lda     __rc3
        clc
        adc     #BEHIND_HIGH
        sta     __rc5
line:
        ldy     __rc6
byte:
        lda     (__rc4), y
        sta     (__rc2), y
        dey
        bpl     byte
        lda     __rc2
        clc
        adc     #LINE_BYTES
        sta     __rc2
        sta     __rc4
        bcc     next
        inc     __rc3
        inc     __rc5
next:
        dex
        bne     line
        rts
