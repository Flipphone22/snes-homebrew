/* Atari 5200 with a 128K SuperCart: four banks of 32K at 0x4000, chosen by
 * reading 0xBFD0 + 4 * bank; bank 3 is there at power-on, and reading
 * 0xBFE0 to 0xBFFF chooses it again, so nothing runs from 0xBFC0 up.
 * Each bank starts with the same code (fixed), which may run whatever bank
 * is chosen. Then bank 0 has the program, 1 the sound, 2 the graphics and
 * 3 the rooms.
 *
 * As in llvm-mos's own atari5200-supercart link.ld, the bank number is in
 * the addresses above their 16 bits, which the processor does not see. */

__rc0 = 0x40;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    ram : ORIGIN = 0x0300, LENGTH = 0x1500
    lists : ORIGIN = 0x1800, LENGTH = 0x300   /* the display list, then the stack */
    players : ORIGIN = 0x1B00, LENGTH = 0x500 /* missiles, then players 0 to 3 */
    screen : ORIGIN = 0x2000, LENGTH = 0x2000 /* the room, then the room without sprites */

    fixed : ORIGIN = 0x4000, LENGTH = 0x7FC0
    bank0 : ORIGIN = 0x01004000, LENGTH = 0x7FC0 /* each after the fixed code */
    tail0 : ORIGIN = 0x0100BFC0, LENGTH = 0x40
    bank1 : ORIGIN = 0x01014000, LENGTH = 0x7FC0
    tail1 : ORIGIN = 0x0101BFC0, LENGTH = 0x40
    bank2 : ORIGIN = 0x01024000, LENGTH = 0x7FC0
    tail2 : ORIGIN = 0x0102BFC0, LENGTH = 0x40
    bank3 : ORIGIN = 0x01034000, LENGTH = 0x7FC0
    tail3 : ORIGIN = 0x0103BFC0, LENGTH = 0x40
}

REGION_ALIAS("c_readonly", bank0)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .fixed : {
        KEEP(*(.fixed .fixed.*))
        *(.text.__* .text.memset .text.memcpy) /* the compiler's helpers, which any code may call */
        *(.rodata.cst*)                         /* and constants it merged, which any code may read */
    } > fixed

    __fixed_size = SIZEOF(.fixed);
    .bank0 ORIGIN(bank0) + __fixed_size : { __bank0_start = .; *(.bank0 .bank0.*) } > bank0
    .bank1 ORIGIN(bank1) + __fixed_size : {
        *(.bank1 .bank1.*)
        /* The sound engine, from pico8_sound.c and pokey.c, which runs only here. */
        *(.text.sound_update* .text.startTrack* .text.stopTrack* .text.startPattern* .text.stopMusic*)
        *(.text.nextPattern* .text.quartersOf* .text.readVoice* .text.nextNote* .text.showVoices*)
        *(.text.console_setTone* .text.console_setNoise* .rodata.readVoice.* .rodata.showVoices.*)
        *(.rodata.noteDividers*)
    } > bank1
    /* Copied to RAM at start-up. */
    .ram_code : {
        *(.ram_code .ram_code.*)
        *(.text.moveHair) /* only in Old Site, whose program is larger */
    } > ram AT> bank1
    __ram_code_load = LOADADDR(.ram_code);
    __ram_code_size = SIZEOF(.ram_code);

    .bank2 ORIGIN(bank2) + __fixed_size : { *(.bank2 .bank2.*) } > bank2
    .bank3 ORIGIN(bank3) + __fixed_size : { *(.bank3 .bank3.*) } > bank3

    .lists (NOLOAD) : { *(.lists) } > lists
    .players (NOLOAD) : { *(.players) } > players
    .screen (NOLOAD) : { *(.screen) } > screen

    INCLUDE c.ld

    .header 0x0103BFE8 : { KEEP(*(.header)) } > tail3
}

__stack = ORIGIN(lists) + LENGTH(lists);
ASSERT(ADDR(.lists) + SIZEOF(.lists) + 512 <= __stack, "Less than 512 bytes are left for the stack.")

OUTPUT_FORMAT {
    FULL(fixed, 0, __fixed_size) FULL(bank0, __fixed_size) FULL(tail0)
    FULL(fixed, 0, __fixed_size) FULL(bank1, __fixed_size) FULL(tail1)
    FULL(fixed, 0, __fixed_size) FULL(bank2, __fixed_size) FULL(tail2)
    FULL(fixed, 0, __fixed_size) FULL(bank3, __fixed_size) FULL(tail3)
}
