; How the MSX starts the game (see msx.c), its interrupt, and the copying
; from the banks.
;
; An ASCII16 cartridge of 64 KB: the bank at 0x4000 is chosen by writing its
; number to 0x6000, and the one at 0x8000 by writing to 0x7000. The program
; is in banks 0 and 1, at 0x4000 to 0xBFFF; the rooms are in bank 2, read at
; 0x8000 while they are copied, and the graphics and the sound in bank 3.

        .module msx_start
        .globl  _main
        .globl  _msx_frameInterrupt
        .globl  s__INITIALIZER, l__INITIALIZER, s__INITIALIZED
        .globl  s__DATA, s__HEAP

PAGE_2_BANK = 0x7000
CODE_BANK = 1
ROOMS_BANK = 2
ENASLT = 0x0024                 ; the BIOS's
RSLREG = 0x0138
EXPTBL = 0xFCC1                 ; for each slot, 0x80 if it is expanded
SLTTBL = 0xFCC5                 ; and the secondary slots chosen in it
KEY_CLICK = 0xF3DB
H_TIMI = 0xFD9F                 ; called by the BIOS's interrupt
JP = 0xC3
STACK = 0xF380                  ; below the BIOS's variables
tms_data == 0x98                ; for tms9918_draw.s
tms_control == 0x99

        .area   _HEADER (ABS)
        .org    0x4000
        .ascii  "AB"
        .dw     start
        .dw     0, 0, 0, 0, 0, 0

; The order of the parts: where each starts is given to the linker. What
; runs while another bank is at 0x8000 is in _CODE, which comes first.
        .area   _CODE
        .area   _HOME
        .area   _INITIALIZER
        .area   _GSINIT
        .area   _GSFINAL
        .area   _GAME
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
        di
        ld      sp, #STACK
        ; The cartridge's slot at 0x8000 as well as at 0x4000.
        call    RSLREG
        rrca
        rrca
        and     a, #3
        ld      c, a
        ld      b, #0
        ld      hl, #EXPTBL
        add     hl, bc
        ld      a, (hl)
        and     a, #0x80
        jr      z, 1$
        or      a, c
        ld      c, a
        ld      de, #SLTTBL - EXPTBL
        add     hl, de
        ld      a, (hl)
        and     a, #0x0C
        or      a, c
        ld      c, a
1$:
        ld      a, c
        ld      h, #0x80
        call    ENASLT
        di
        ld      a, #CODE_BANK
        ld      (PAGE_2_BANK), a
        ; The RAM to 0, then the interrupt to here.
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
        call    gsinit
        ld      a, #JP
        ld      (H_TIMI), a
        ld      hl, #_msx_frameInterrupt
        ld      (H_TIMI + 1), hl
        xor     a, a
        ld      (KEY_CLICK), a          ; the BIOS makes no sound for a key
        ei
        call    _main
2$:
        jr      2$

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
        di
        ld      a, #ROOMS_BANK
        ld      (PAGE_2_BANK), a
        ldir
        ld      a, #CODE_BANK
        ld      (PAGE_2_BANK), a
        ei
        ret

        .area   _GSINIT
gsinit:
        ld      bc, #l__INITIALIZER
        ld      a, b
        or      a, c
        jr      z, 3$
        ld      de, #s__INITIALIZED
        ld      hl, #s__INITIALIZER
        ldir
3$:
        .area   _GSFINAL
        ret
