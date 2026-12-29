; NES with common.c: the file's header, start-up and the frame interrupt.

        .section .header, "a"
        .ascii  "NES\032"
        .byte   8                       ; 128K of program
        .byte   0                       ; the tiles are in RAM
        .byte   0x40                    ; MMC3
        .byte   0x08                    ; NES 2.0
        .byte   0, 0
        .byte   7                       ; 8K of RAM
        .byte   7                       ; and 8K for tiles
        .byte   0, 0, 0, 0

; Only the last 8K are sure to be there at power-on. This also makes the 8K before them
; the program's, where the start-up is.
        .section .reset, "ax"
        .global nes_reset
nes_reset:
        sei
        lda     #0
        sta     0x8000
        jmp     _start

; Runs before the rest of the C start-up.
        .section .init.050, "ax"
        .global nes_init
nes_init:
        sei
        cld
        ldx     #0xFF
        txs
        lda     #0
        sta     0x2000                  ; no frame interrupt
        sta     0x2001                  ; screen off
        sta     0x4010
        sta     0xE000                  ; no interrupt from the cartridge
        lda     #0x40
        sta     0x4017                  ; or from the sound chip
        lda     #0x80
        sta     0xA001                  ; the cartridge's RAM
        lda     #1
        sta     0xA000                  ; the second tile map is below the first
        bit     0x2002
        ldx     #3                      ; the video chip takes two frames to start
1:
        bit     0x2002
        bpl     1b
        dex
        bne     1b
        ldx     #7                      ; the cartridge's banks start unknown
2:
        lda     startBanks,x
        stx     0x8000
        sta     0x8001
        dex
        bpl     2b

        .section .fixed.banks, "a"
startBanks:
        .byte   0, 2, 4, 5, 6, 7        ; the 8K for tiles, in order
        .byte   0, 1                    ; the program's bank 0 at 0x8000

; It may come again before the last one has finished; then it only counts the frame.
        .section .bss.nesBusy, "aw", @nobits
        .global nesBusy
nesBusy:                                ; the frame interrupt has not finished
        .byte   0

        .section .fixed.start, "ax"
        .global nes_frameStart
nes_frameStart:
        pha
        lda     nesBusy
        bne     late
        inc     nesBusy
        lda     #>finished              ; where the interrupt's own rti goes
        pha
        lda     #<finished
        pha
        php
        jmp     nes_frameInterrupt
finished:
        lda     #0
        sta     nesBusy
        pla
        rti
late:
        inc     GLOBAL_FrameCount
        bne     1f
        inc     GLOBAL_FrameCount + 1
1:
        pla
        .global nes_ignore
nes_ignore:
        rti
