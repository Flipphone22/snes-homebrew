; Start-up code of the Neo Geo's sound program, for the Z80.
        .module start
        .globl  _main, _sound_handleCommand
        .globl  l__INITIALIZER, s__INITIALIZED, s__INITIALIZER, l__DATA, s__DATA

PORT_COMMAND    .equ 0x00
PORT_ALLOW_NMI  .equ 0x08
PORT_REPLY      .equ 0x0C

        .area   _HEADER (ABS)
        .org    0x0000
        di
        jp      start

        .org    0x0038
        reti

; The game or the BIOS has sent a command.
        .org    0x0066
        push    af
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        in      a, (PORT_COMMAND)
        cp      #1
        jp      z, make_way
        cp      #3
        jp      z, start
        push    af
        call    _sound_handleCommand
        pop     af
        or      #0x80
        out     (PORT_REPLY), a
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        retn

; The BIOS is about to change the ROM under us: wait in RAM.
make_way:
        di
        ld      sp, #0xFFFC
        ld      hl, #0xFFFD
        ld      (hl), #0xC3     ; jp 0xFFFD
        inc     hl
        ld      (hl), #0xFD
        inc     hl
        ld      (hl), #0xFF
        ld      a, #1
        out     (PORT_REPLY), a
        out     (PORT_ALLOW_NMI), a
        jp      0xFFFD

start:
        di
        im      1
        ld      sp, #0xFFFC
        ld      hl, #0xF800     ; clear the memory
        ld      de, #0xF801
        ld      bc, #0x07F0
        ld      (hl), #0
        ldir
        ld      bc, #l__INITIALIZER
        ld      a, b
        or      a, c
        jr      z, initialized
        ld      de, #s__INITIALIZED
        ld      hl, #s__INITIALIZER
        ldir
initialized:
        out     (PORT_ALLOW_NMI), a
        jp      _main

        .area   _CODE
        .area   _INITIALIZER
        .area   _DATA
        .area   _INITIALIZED
