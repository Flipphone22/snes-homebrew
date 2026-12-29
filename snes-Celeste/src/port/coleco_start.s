; How the ColecoVision starts the game (see coleco.c), its interrupt, and the
; copying from the banks.
;
; A 64 KB MegaCart: its last bank is at 0x8000, and the bank at 0xC000 is
; chosen by reading 0xFFC0 + its number. Bank 0 holds the rest of the
; program. The rooms (bank 1) and the graphics and the sound (bank 2) are
; copied at the start to the Super Game Module's RAM, at 0x2000 to 0x7FFF,
; which also holds the variables and the stack.
;
; The video chip's interrupt is the NMI, which cannot be held off, so while
; the chip is being written to it leaves its status for later.

        .module coleco_start
        .globl  _main
        .globl  _coleco_frameInterrupt
        .globl  s__INITIALIZER, l__INITIALIZER, s__INITIALIZED
        .globl  s__DATA, s__HEAP, s__ROOMS, l__ROOMS, s__GRAPHICS, l__GRAPHICS, l__SOUND

BANK_SELECT = 0xFFC0
CODE_BANK = 0
ROOMS_BANK = 1
COPIED_BANK = 2
WINDOW = 0xC000
SOUND = 0xFF
SGM_RAM = 0x53                  ; 1: the module's RAM at 0x2000 to 0x7FFF
VDP_STATUS = 0xBF
tms_data == 0xBE                ; for tms9918_draw.s
tms_control == 0xBF
NO_INTERRUPT = 0x80             ; for register 1: the screen off, and no interrupt
STACK = 0x8000

        .area   _HEADER (ABS)
        .org    0x8000
        .db     0x55, 0xAA              ; straight to the game, without the BIOS's title
        .dw     0, 0, 0, 0              ; the BIOS's sprite tables, buffer and controller map: none
        .dw     start
        .db     0xC9, 0, 0              ; RST 0x08 to 0x30: nothing
        .db     0xC9, 0, 0
        .db     0xC9, 0, 0
        .db     0xC9, 0, 0
        .db     0xC9, 0, 0
        .db     0xC9, 0, 0
        ei                              ; RST 0x38, the controllers' interrupt, which is off
        reti
        jp      nmi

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

        .area   _DATA
videoLocked:    .ds 1
statusLeft:     .ds 1           ; for when the video chip is let go

        .area   _CODE
start:
        di
        ld      a, #1
        out     (SGM_RAM), a
        ld      sp, #STACK
        ld      a, #0x9F                ; the sound chip starts with a tone
        out     (SOUND), a
        ld      a, #0xBF
        out     (SOUND), a
        ld      a, #0xDF
        out     (SOUND), a
        ld      a, #0xFF
        out     (SOUND), a
        in      a, (VDP_STATUS)
        ld      a, #NO_INTERRUPT
        out     (VDP_STATUS), a
        ld      a, #0x81
        out     (VDP_STATUS), a
        ; The RAM to 0, then the copies.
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
        ld      a, (BANK_SELECT + ROOMS_BANK)
        ld      hl, #WINDOW
        ld      de, #s__ROOMS
        ld      bc, #l__ROOMS
        ldir
        ld      a, (BANK_SELECT + COPIED_BANK)
        ld      hl, #l__GRAPHICS
        ld      bc, #l__SOUND
        add     hl, bc
        ld      c, l
        ld      b, h
        ld      hl, #WINDOW
        ld      de, #s__GRAPHICS
        ldir
        ld      a, (BANK_SELECT + CODE_BANK)
        call    gsinit
        call    _main
1$:
        jr      1$

nmi:
        push    af
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        ld      a, (videoLocked)
        or      a, a
        jr      z, 2$
        ld      a, #1
        ld      (statusLeft), a
        jr      3$
2$:
        in      a, (VDP_STATUS)         ; which lets the next interrupt come
3$:
        call    _coleco_frameInterrupt
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        retn

        .globl  _machine_lockVideo
_machine_lockVideo:
        ld      a, #1
        ld      (videoLocked), a
        ret

        .globl  _machine_unlockVideo
_machine_unlockVideo:
        xor     a, a
        ld      (videoLocked), a
        ld      a, (statusLeft)
        or      a, a
        ret     z
        xor     a, a
        ld      (statusLeft), a
        in      a, (VDP_STATUS)
        ret

; void console_copyRoomData(void *destination, const void *source, uint16_t size)
; destination in HL, source in DE, size on the stack, which this takes off.
        .globl  _console_copyRoomData
_console_copyRoomData:
        ex      de, hl
        pop     iy                      ; the return address
        pop     bc
        push    iy
        ld      a, b
        or      a, c
        ret     z
        ldir
        ret

        .area   _GSINIT
gsinit:
        ld      bc, #l__INITIALIZER
        ld      a, b
        or      a, c
        jr      z, 4$
        ld      de, #s__INITIALIZED
        ld      hl, #s__INITIALIZER
        ldir
4$:
        .area   _GSFINAL
        ret
