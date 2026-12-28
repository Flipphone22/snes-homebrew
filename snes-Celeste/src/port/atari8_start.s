; How the Atari 400, 800, XL and XE start the game, and its interrupts (see
; atari.c and atari8.ld).

CARTRIDGE   = 0xD500            ; the bank, or CARTRIDGE_OFF
CARTRIDGE_OFF = 0x80
CODE_LOW    = 1                 ; the banks of the program, for 0x4000 and 0x8000
CODE_HIGH   = 2
PORTB       = 0xD301            ; on the XL and XE, bit 1 turns BASIC off
BASIC_OFF   = 0x02
HPOSP2      = 0xD002
HPOSP3      = 0xD003
COLPM0      = 0xD012            ; then the other players' colours, those of the playfield, the background
COLPF0      = 0xD016
COLPF1      = 0xD017
COLPF2      = 0xD018
POTGO       = 0xD20B
IRQEN       = 0xD20E
DMACTL      = 0xD400
DLISTL      = 0xD402
DLISTH      = 0xD403
WSYNC       = 0xD40A
NMIEN       = 0xD40E
SDMCTL      = 0x022F            ; the shadows of these, as atari.c writes them
SDLSTL      = 0x0230
PCOLR0      = 0x02C0            ; the same order as COLPM0 to the background's
POKMSK      = 0x10
ROWS        = 16
BUFFER      = 0x1900            ; a page for the loader, in the stack's place

; ---------------------------------------------------------------- for the computer's ROM

        .section .header, "a"
        .short  start
        .byte   0                       ; a cartridge is here
        .byte   0x04                    ; run it, without starting from disk first
        .short  init

; ---------------------------------------------------------------- start

        .section .start, "ax"
init:
        rts

start:
        sei
        cld
        lda     #0
        sta     NMIEN                   ; until console_init takes the interrupts
        sta     IRQEN
        sta     POKMSK
        ldx     #0xFF
        txs
        ldy     #0
1:
        lda     __loader_load, y
        sta     loader, y
        iny
        bne     1b
        jmp     loader

; From RAM, as it changes the bank: bank 1 to 0x4000, then bank 2 to 0x8000,
; a page at a time through BUFFER, as the RAM there is hidden while the
; cartridge is on.
        .section .loader, "ax"
loader:
        lda     PORTB                   ; or the XL's BASIC would be where the cartridge was
        ora     #BASIC_OFF
        sta     PORTB
        lda     #CODE_LOW
        sta     CARTRIDGE
        lda     #0x80
        sta     __rc3
        lda     #0x40
        sta     __rc5
        ldy     #0
        sty     __rc2
        sty     __rc4
        ldx     #0x40                   ; pages
2:
        lda     (__rc2), y
        sta     (__rc4), y
        iny
        bne     2b
        inc     __rc3
        inc     __rc5
        dex
        bne     2b
        lda     #0x80
        sta     __rc3
        sta     __rc5
        ldx     #0x40
3:
        lda     #CODE_HIGH
        sta     CARTRIDGE
4:
        lda     (__rc2), y
        sta     BUFFER, y
        iny
        bne     4b
        lda     #CARTRIDGE_OFF
        sta     CARTRIDGE
5:
        lda     BUFFER, y
        sta     (__rc4), y
        iny
        bne     5b
        inc     __rc3
        inc     __rc5
        dex
        bne     3b
        jmp     _start

; ---------------------------------------------------------------- interrupts

        .section .fixed, "ax"

; One before each row of the room, then one at its end, which calls the
; frame interrupt. The computer's ROM comes here without saving anything.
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

; In place of the ROM's own, which on the XL and XE stops the computer when
; the cartridge turns off. This does what the game needs of it: the shadows
; to the chips, and the paddles counted again. The registers are saved.
        .global atari_verticalInterrupt
atari_verticalInterrupt:
        lda     #0
        sta     atariRow
        lda     SDMCTL
        sta     DMACTL
        lda     SDLSTL
        sta     DLISTL
        lda     SDLSTL + 1
        sta     DLISTH
        ldx     #8
6:
        lda     PCOLR0, x
        sta     COLPM0, x
        dex
        bpl     6b
        sta     POTGO
        pla
        tay
        pla
        tax
        pla
        rti
