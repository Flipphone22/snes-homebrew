; How the Atari 7800 starts the game.

INPUT_CONTROL = 0x01
MARIA_CONTROL = 0x3C
BANK_SELECT   = 0x8000      ; any write from 0x8000 to 0xBFFF
COPY_BANK     = 1           ; what goes in the cartridge RAM
CODE_BANK     = 2

; ---------------------------------------------------------------- for emulators

        .section .header, "a"
        .byte   3                       ; version of this header
        .ascii  "ATARI7800"
        .fill   7, 1, 0
.ifdef OLD_SITE
        .ascii  "Celeste Old Site"
        .fill   32 - 16, 1, 0
.else
        .ascii  "Celeste Classic"
        .fill   32 - 15, 1, 0
.endif
        .byte   0x00, 0x01, 0x00, 0x00  ; 64K, highest byte first
        .byte   0x00                    ; cartridge type, high byte
        .byte   0x46                    ; POKEY at 0x0450, RAM at 0x4000, banks of 16K
        .byte   1, 1                    ; joysticks
        .byte   0                       ; NTSC
        .fill   100 - 58, 1, 0
        .ascii  "ACTUAL CART DATA STARTS HERE"

; ---------------------------------------------------------------- signed

; The console checks these, so they stay put and jump to what moves.
        .section .jumps, "a"
startAddress:
        .short  start
frameAddress:
        .short  a7800_frameInterrupt

        .section .boot, "ax"
reset:
        jmp     (startAddress)
frame:
        jmp     (frameAddress)
nothing:
        rti

; ---------------------------------------------------------------- start

        .section .fixed, "ax"
start:
        sei
        cld
        lda     #0x07
        sta     INPUT_CONTROL   ; 7800 mode, the chip on, the console's own ROM out, until power off
        lda     #0x7F
        sta     MARIA_CONTROL   ; nothing drawn yet
        ldx     #0xFF
        txs

        ; Copy part of the program to the cartridge RAM, whole pages at a time.
        lda     #COPY_BANK
        sta     BANK_SELECT
        lda     #0
        sta     __rc2
        sta     __rc4
        lda     #0x80
        sta     __rc3
        lda     #0x40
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
        sta     BANK_SELECT
        jmp     _start

; ---------------------------------------------------------------- vectors

        .section .vectors, "a"
        .byte   0xFF, 0xF7              ; for the console's ROM: a 7800 game, signed from 0xF000
        .short  frame, reset, nothing
