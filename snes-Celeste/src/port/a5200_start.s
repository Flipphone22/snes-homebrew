; How the Atari 5200 starts the game, and its interrupts (see atari.c).

BANK_SELECT = 0xBFD0            ; reading 0xBFD0 + 4 * bank chooses the bank
CODE_BANK   = 0
SOUND_BANK  = 1                 ; where the code for RAM is too
HPOSP2      = 0xC002
HPOSP3      = 0xC003
COLPF0      = 0xC016
COLPF1      = 0xC017
COLPF2      = 0xC018
WSYNC       = 0xD40A
NMIEN       = 0xD40E
ATRACT      = 0x04              ; the console's ROM dims the colours when it grows
ROWS        = 16
ADDR_RAM_CODE = 0x0300          ; the start of RAM, see a5200.ld

; ---------------------------------------------------------------- for the console's ROM

        .section .header, "a"
        .byte   0x40, 0x40, 0x63, 0x65, 0x6C, 0x65, 0x73, 0x74, 0x65, 0x40   ; "  celeste "
.ifdef OLD_SITE
        .byte   0x40, 0x6F, 0x6C, 0x64, 0x40, 0x73, 0x69, 0x74, 0x65, 0x40   ; " old site "
.else
        .byte   0x63, 0x6C, 0x61, 0x73, 0x73, 0x69, 0x63, 0x40, 0x40, 0x40   ; "classic   "
.endif
        .byte   0x63, 0x56              ; 2026: decade 12 after 1900, year 6
        .short  start

; ---------------------------------------------------------------- start

        .section .fixed, "ax"
start:
        sei
        cld
        lda     #0
        sta     NMIEN                   ; until console_init takes the interrupts
        ldx     #0xFF
        txs
        lda     BANK_SELECT + 4 * SOUND_BANK
        lda     #mos16lo(__ram_code_load)       ; whole pages: what is after it is set later
        sta     __rc2
        lda     #mos16hi(__ram_code_load)
        sta     __rc3
        lda     #mos16lo(ADDR_RAM_CODE)
        sta     __rc4
        lda     #mos16hi(ADDR_RAM_CODE)
        sta     __rc5
        ldx     #mos16hi(__ram_code_size + 255)
        ldy     #0
copy:
        lda     (__rc2), y
        sta     (__rc4), y
        iny
        bne     copy
        inc     __rc3
        inc     __rc5
        dex
        bne     copy
        lda     #CODE_BANK
        sta     atariBank
        lda     BANK_SELECT + 4 * CODE_BANK
        jmp     _start

; ---------------------------------------------------------------- interrupts

; One before each row of the room, then one at its end, which calls the
; frame interrupt. The console's ROM comes here without saving anything.
        .global atari_rowInterrupt
atari_rowInterrupt:
        pha
        txa
        pha
        tya
        pha
        ldx     atariRow
        cpx     #ROWS
        bcs     endOfRoom
        lda     atariCloudX, x          ; no cloud is on the last line of a row
        sta     HPOSP2
        clc
        adc     #32
        sta     HPOSP3
        lda     atariRowColours, x
        ldy     atariRowColours + ROWS, x
        sta     WSYNC                   ; changed between the lines
        sta     COLPF0
        sty     COLPF1
        lda     atariRowColours + 2 * ROWS, x
        sta     COLPF2
        inc     atariRow
        pla
        tay
        pla
        tax
        pla
        rti
endOfRoom:
        lda     atariBusy
        bne     late
        pla
        tay
        pla
        tax
        pla
        jmp     atari_frameInterrupt
late:                                   ; the last frame interrupt has not finished
        inc     GLOBAL_FrameCount
        bne     1f
        inc     GLOBAL_FrameCount + 1
1:
        pla
        tay
        pla
        tax
        pla
        rti

; After the console's ROM has done its part of the vertical blank, with the
; registers saved.
        .global atari_verticalInterrupt
atari_verticalInterrupt:
        lda     #0
        sta     atariRow
        sta     ATRACT
        pla
        tay
        pla
        tax
        pla
        rti
