; How the C64 starts the game from an EasyFlash cartridge (see c64.c and
; c64.ld), and the copying from the cartridge.

CPU_DIRECTION = 0x00
CPU_PORT    = 0x01
CPU_OUTPUTS = 0x2F
CARTRIDGE_ON = 0x37             ; the cartridge at 0x8000, as well as the chips
ALL_RAM     = 0x35              ; but for the chips at 0xD000
NO_CHIPS    = 0x34
BANK        = 0xDE00
CONTROL     = 0xDE02
SIXTEEN_K   = 0x87              ; ROML at 0x8000, ROMH at 0xA000, and the light on
CODE_BANK   = 1                 ; the first of the program's
ROOMS_BANK  = 4
WINDOW      = 0x80              ; where the banks are, 0x8000 to 0xBFFF
WINDOW_END  = 0xC0
BUFFER      = 0xC000            ; where the screen's colours go later

; ---------------------------------------------------------------- start

; At the end of bank 0, where the console starts (EasyFlash's Ultimax mode:
; there is RAM only below 0x1000).
        .section .boot, "ax"
        .global c64_reset
c64_reset:
        sei
        cld
        ldx     #0xFF
        txs
        lda     #8                      ; the video chip also refreshes the RAM, once this is set
        sta     0xD016
        lda     #CPU_OUTPUTS
        sta     CPU_DIRECTION
        lda     #CARTRIDGE_ON
        sta     CPU_PORT
        ldx     #__loader_size - 1
1:
        lda     __loader_load, x
        sta     loader, x
        dex
        bpl     1b
        jmp     loader

; From RAM, as this bank stops being at 0xE000: banks 1 to 3 to 0x0200 up,
; a page at a time through BUFFER. Writes go to the flash chips too while
; the cartridge is there, so the RAM is written only with it hidden.
        .section .loader, "ax"
loader:
        lda     #SIXTEEN_K
        sta     CONTROL
        lda     #CODE_BANK
        sta     __rc6
        lda     #WINDOW
        sta     __rc3
        lda     #>__program_start
        sta     __rc5
        ldy     #0
        sty     __rc2
        sty     __rc4
        ldx     #__program_pages
2:
        lda     __rc6
        sta     BANK
        lda     #CARTRIDGE_ON
        sta     CPU_PORT
3:
        lda     (__rc2), y
        sta     BUFFER, y
        iny
        bne     3b
        lda     #ALL_RAM
        sta     CPU_PORT
4:
        lda     BUFFER, y
        sta     (__rc4), y
        iny
        bne     4b
        inc     __rc5
        inc     __rc3
        lda     __rc3
        cmp     #WINDOW_END
        bne     5f
        lda     #WINDOW
        sta     __rc3
        inc     __rc6
5:
        dex
        bne     2b
        jmp     _start

; ---------------------------------------------------------------- while running

VIC_INTERRUPTS = 0xD019
RASTER_INTERRUPT = 0x01

        .section .bss.c64Busy, "aw", @nobits
c64Busy:                                ; the frame interrupt has not finished
        .byte   0

; The frame interrupt (see c64.c), with interrupts on while it runs. One
; that comes before it has finished only counts the frame.
        .section .text.c64_frameStart, "ax"
        .global c64_frameStart
c64_frameStart:
        pha
        lda     #RASTER_INTERRUPT
        sta     VIC_INTERRUPTS
        lda     c64Busy
        bne     late
        inc     c64Busy
        lda     #>finished              ; where the interrupt's own rti goes,
        pha
        lda     #<finished
        pha
        php                             ; with interrupts off again
        cli
        jmp     c64_frameInterrupt
finished:
        lda     #0
        sta     c64Busy
        pla
        rti
late:
        inc     GLOBAL_FrameCount
        bne     1f
        inc     GLOBAL_FrameCount + 1
1:
        pla
        rti

        .section .low, "ax"

; For the interrupts the game does not use: the RESTORE key's, and those at
; the start.
        .global c64_ignore
c64_ignore:
        rti

; void console_copyRoomData(void *out, const void *in, uint16_t size)
; out in __rc2 and __rc3, in in __rc4 and __rc5, size in A and X. A page at
; a time through copyBuffer, as the loader does, with interrupts off, as
; they would come while the cartridge hides the RAM.
        .section .low.copyBuffer, "aw"
copyBuffer:
        .zero   256
        .section .low.console_copyRoomData, "ax"
        .global console_copyRoomData
console_copyRoomData:
        sta     __rc6
        stx     __rc7
        php
        sei
1:
        lda     __rc7                   ; a whole page
        beq     2f
        lda     #0
        beq     3f
2:
        lda     __rc6                   ; or the rest
        beq     6f
3:
        sta     __rc8                   ; how many, 0 for 256
        lda     #ROOMS_BANK
        sta     BANK
        lda     #CARTRIDGE_ON
        sta     CPU_PORT
        ldy     #0
4:
        lda     (__rc4), y
        sta     copyBuffer, y
        iny
        cpy     __rc8
        bne     4b
        lda     #ALL_RAM
        sta     CPU_PORT
        ldy     #0
5:
        lda     copyBuffer, y
        sta     (__rc2), y
        iny
        cpy     __rc8
        bne     5b
        lda     __rc8
        bne     6f
        inc     __rc3
        inc     __rc5
        dec     __rc7
        jmp     1b
6:
        plp
        rts

; void c64_copyUnderChips(uint8_t *buffer)
; The graphics that go under the chips (see c64.ld), a page at a time
; through buffer in __rc2 and __rc3, as the cartridge and that RAM are
; never there together.
        .section .low.c64_copyUnderChips, "ax"
        .global c64_copyUnderChips
c64_copyUnderChips:
        php
        sei
        lda     #<__under_chips_load
        sta     __rc4
        lda     #>__under_chips_load
        sta     __rc5
        lda     #0
        sta     __rc6
        lda     #0xD0
        sta     __rc7
        ldx     #__under_chips_pages
        ldy     #0
7:
        lda     #ROOMS_BANK
        sta     BANK
        lda     #CARTRIDGE_ON
        sta     CPU_PORT
8:
        lda     (__rc4), y
        sta     (__rc2), y
        iny
        bne     8b
        lda     #NO_CHIPS
        sta     CPU_PORT
9:
        lda     (__rc2), y
        sta     (__rc6), y
        iny
        bne     9b
        inc     __rc5
        inc     __rc7
        dex
        bne     7b
        lda     #ALL_RAM
        sta     CPU_PORT
        plp
        rts
