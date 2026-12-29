; How the Atari Lynx starts the game.
;
; The console checks the signature of the first 52 bytes of the cartridge
; (lynx_signed.s) and runs what they hold. That reads the next 151 bytes to
; 0xFB68 and jumps there: the second stage below, which reads the program to
; 0x0200 and starts it.

CARTRIDGE      = 0xFCB2 ; the next byte of the selected block
CARTRIDGE_CLOCK = 0xFD87
PORT_DATA      = 0xFD8B
PORT_IDLE      = 0x0B
ADDRESS_ZERO   = 0x08   ; the address bit that goes in with each clock
ADDRESS_ONE    = 0x0A

; ---------------------------------------------------------------- for emulators

        .section .header, "a"
        .ascii  "LYNX"
        .short  1024            ; bytes in a block of the cartridge
        .short  0               ; no second bank
        .short  1               ; version of this header
        .ascii  "Celeste"
        .fill   32 - 7, 1, 0
.ifdef OLD_SITE
        .ascii  "Old Site"
        .fill   16 - 8, 1, 0
.else
        .ascii  "Celeste Classic"
        .fill   16 - 15, 1, 0
.endif
        .byte   0               ; not turned on its side
        .fill   5, 1, 0

; ---------------------------------------------------------------- block 0 of the cartridge

; Runs at 0xFB68. Reads whole blocks, which may go past the end of the
; program; the variables there are cleared at start-up.
        .section .loader, "ax"
        lda     #0
        sta     0x00            ; where the next byte goes
        lda     #2
        sta     0x01
        lda     #__program_block
        sta     0x02            ; the next block
        lda     #__program_blocks
        sta     0x03            ; blocks still to read
nextBlock:
        lda     0x02
        jsr     selectBlock
        inc     0x02
        ldx     #4              ; pages of 256 bytes in a block
nextPage:
        ldy     #0
nextByte:
        lda     CARTRIDGE
        sta     (0x00), y
        iny
        bne     nextByte
        inc     0x01
        dex
        bne     nextPage
        dec     0x03
        bne     nextBlock
        jmp     0x0200

; The number of the block in A goes in one bit at a time, highest first.
selectBlock:
        sta     0x04
        ldy     #8
nextBit:
        lda     #ADDRESS_ZERO
        asl     0x04
        bcc     bitDone
        lda     #ADDRESS_ONE
bitDone:
        sta     PORT_DATA
        lda     #3
        sta     CARTRIDGE_CLOCK
        lda     #2
        sta     CARTRIDGE_CLOCK
        dey
        bne     nextBit
        lda     #PORT_IDLE
        sta     PORT_DATA
        rts

; ---------------------------------------------------------------- the program

        .section .entry, "ax"
        jmp     _start
