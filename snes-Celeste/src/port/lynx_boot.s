; The first stage of the Atari Lynx boot loader.
;
; The console checks the signature of the first bytes of the cartridge and
; runs what they hold at 0x0200: this code. It reads the next part of block 0,
; the second stage in lynx_start.s, to 0xFB68 and runs it.
;
; This is not built with the game: python/lynxSign.py signs it into
; lynx_signed.s (make -f Makefile.lynx sign).

SECOND_STAGE   = 0xFB68
SECOND_SIZE    = 151      ; as far as 0xFBFF, under the hardware registers
CARTRIDGE      = 0xFCB2
SERIAL_CONTROL = 0xFD8C
PORT_DIRECTIONS = 0xFD8A
PORT_DATA      = 0xFD8B
MEMORY_MAP     = 0xFFF9

        .section .text, "ax"
        stz     MEMORY_MAP      ; see the hardware
        lda     #0x04
        sta     SERIAL_CONTROL  ; leave the link cable free
        lda     #0x1A
        sta     PORT_DIRECTIONS ; the cartridge address pins are outputs
        lda     #0x0B
        sta     PORT_DATA
        ldx     #0
next:
        lda     CARTRIDGE
        sta     SECOND_STAGE, x
        inx
        cpx     #SECOND_SIZE
        bne     next
        jmp     SECOND_STAGE
