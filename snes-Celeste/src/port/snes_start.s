; SNES: start-up, the frame interrupt, the cartridge's header and its sound data.

        .section .start, "ax"
        .global snes_reset
snes_reset:
        sei
        clc
        xce                             ; the 65816's own mode
        cld
        .byte   0x5C                    ; jump to _start, in the bank the program runs in
        .short  _start
        .byte   0xC0

        .global snes_frameInterrupt
snes_frameInterrupt:
        pha
        lda     0x4210                  ; tells the console that we have seen it
        inc     GLOBAL_FrameCount
        bne     1f
        inc     GLOBAL_FrameCount + 1
1:
        pla
snes_ignore:
        rti

; Runs before the rest of the C start-up.
        .section .init.050, "ax"
        .global snes_init
snes_init:
        ldx     #0xFF
        txs
        lda     #0x8F
        sta     0x2100                  ; screen off
        stz     0x4200                  ; no interrupts
        stz     0x420B
        stz     0x420C
        lda     #1
        sta     0x420D                  ; the cartridge can be read at full speed

        .section .header, "a"
.ifdef OLD_SITE
        .ascii  "CELESTE OLD SITE     "
.else
        .ascii  "CELESTE              "
.endif
        .byte   0x31                    ; HiROM, fast
        .byte   0                       ; nothing but ROM
        .byte   8                       ; 256K
        .byte   0                       ; no RAM
        .byte   1                       ; NTSC
        .byte   0
        .byte   0
        .short  0xFFFF, 0x0000          ; checksum, from python/snesRom.py

        ; Interrupts of the 65816's own mode, then those of its 6502 mode.
        .short  0, 0, snes_ignore, snes_ignore, snes_ignore, snes_frameInterrupt, 0, snes_ignore
        .short  0, 0, snes_ignore, 0, snes_ignore, snes_ignore, snes_reset, snes_ignore

        .section .sound, "a"
        .global snesSound
snesSound:
        .incbin "snes_sound.bin"
