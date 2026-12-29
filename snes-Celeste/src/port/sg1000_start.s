; How the SG-1000 starts the game (see sg1000.c), its interrupts, and the
; copying from the banks.
;
; Sega's mapper: banks 0 and 1 of the program stay at 0x0000 and 0x4000,
; and the cartridge's RAM is at 0x8000. The rooms are in bank 2 and are
; read at 0x4000 while they are copied; the graphics and the sound are in
; bank 3, copied to the RAM at the start.

        .module sg1000_start
        .globl  _main
        .globl  _sg1000_frameInterrupt
        .globl  s__INITIALIZER, l__INITIALIZER, s__INITIALIZED
        .globl  s__DATA, s__HEAP, s__GRAPHICS, l__GRAPHICS, l__SOUND

MAPPER_CONTROL = 0xFFFC
SLOT_1 = 0xFFFE
RAM_ON = 0x08                   ; the cartridge's RAM at 0x8000
CODE_BANK = 1
ROOMS_BANK = 2
COPIED_BANK = 3
WINDOW = 0x4000
VDP_STATUS = 0xBF
SOUND = 0x7F
tms_data == 0xBE                        ; for tms9918_draw.s
tms_control == 0xBF
STACK = 0xC3F0                  ; in the console's 1 KB, below the mapper's registers' mirror

        .area   _HEADER (ABS)
        .org    0x0000
        di
        im      1
        ld      sp, #STACK
        jp      start

        .org    0x0038
        push    af
        push    bc
        push    de
        push    hl
        push    iy
        in      a, (VDP_STATUS)         ; which lets the next interrupt come
        call    _sg1000_frameInterrupt
        pop     iy
        pop     hl
        pop     de
        pop     bc
        pop     af
        ei
        reti

        .org    0x0066                  ; the pause button
        retn

; The order of the parts: where each starts is given to the linker.
        .area   _CODE
        .area   _HOME
        .area   _INITIALIZER
        .area   _GSINIT
        .area   _GSFINAL
        .area   _ROOMS
        .area   _GRAPHICS
        .area   _SOUND
        .area   _DATA
        .area   _INITIALIZED
        .area   _BSEG
        .area   _BSS
        .area   _HEAP

        .area   _CODE
start:
        ld      a, #0x9F                ; the sound chip starts with a tone
        out     (SOUND), a
        ld      a, #0xBF
        out     (SOUND), a
        ld      a, #0xDF
        out     (SOUND), a
        ld      a, #0xFF
        out     (SOUND), a
        ld      a, #RAM_ON
        ld      (MAPPER_CONTROL), a
        xor     a
        ld      (MAPPER_CONTROL + 1), a
        inc     a
        ld      (SLOT_1), a
        ; The RAM to 0, then the graphics and the sound to theirs.
        ld      hl, #s__HEAP
        ld      de, #s__DATA
        or      a, a
        sbc     hl, de
        ld      c, l
        ld      b, h
        ld      l, e
        ld      h, d
        inc     de
        dec     bc
        ld      (hl), #0
        ldir
        ld      a, #COPIED_BANK
        ld      (SLOT_1), a
        ld      hl, #l__GRAPHICS
        ld      bc, #l__SOUND
        add     hl, bc
        ld      c, l
        ld      b, h
        ld      hl, #WINDOW
        ld      de, #s__GRAPHICS
        ldir
        ld      a, #CODE_BANK
        ld      (SLOT_1), a
        call    gsinit
        call    _main
1$:
        halt
        jr      1$

; void console_copyRoomData(void *destination, const void *source, uint16_t size)
; destination in HL, source in DE, size on the stack, which this takes off.
; Here, in bank 0, as bank 1 is not there while it runs.
        .globl  _console_copyRoomData
_console_copyRoomData:
        ex      de, hl
        pop     iy                      ; the return address
        pop     bc
        push    iy
        ld      a, b
        or      a, c
        ret     z
        di
        ld      a, #ROOMS_BANK
        ld      (SLOT_1), a
        ldir
        ld      a, #CODE_BANK
        ld      (SLOT_1), a
        ei
        ret

        .area   _GSINIT
gsinit:
        ld      bc, #l__INITIALIZER
        ld      a, b
        or      a, c
        jr      z, 2$
        ld      de, #s__INITIALIZED
        ld      hl, #s__INITIALIZER
        ldir
2$:
        .area   _GSFINAL
        ret
