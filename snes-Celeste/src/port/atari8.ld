/* Atari 400, 800, XL and XE with 48K of RAM, and a 128K MegaCart: eight
 * banks of 16K at 0x8000, chosen by writing to 0xD500, which can turn the
 * cartridge off to show the RAM under it. Bank 0 starts the game, which
 * copies banks 1 and 2 to RAM at 0x4000 to 0xBFFF and runs from there.
 * Then bank 3 has the room's graphics, 4 those of sprites and the code that
 * draws them, 5 the rooms and 6 the sound.
 *
 * What runs while the cartridge is on (fixed) has to be below 0x8000, and so
 * do the constants it reads. As in llvm-mos's atari8-cart-megacart link.ld,
 * the bank number is in the addresses above their 16 bits. */

__rc0 = 0x80;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    ram : ORIGIN = 0x0480, LENGTH = 0x1800 - 0x0480
    lists : ORIGIN = 0x1800, LENGTH = 0x200   /* the display list, then the stack */
    loader : ORIGIN = 0x1A00, LENGTH = 0x100  /* the end of the stack, before there is one */
    players : ORIGIN = 0x1B00, LENGTH = 0x500 /* missiles, then players 0 to 3 */
    screen : ORIGIN = 0x2000, LENGTH = 0x2000 /* the room, then the room without sprites */
    program : ORIGIN = 0x4000, LENGTH = 0x8000 /* in RAM, from banks 1 and 2 */

    bank0 : ORIGIN = 0x01008000, LENGTH = 0x4000 - 6
    tail0 : ORIGIN = 0x0100BFFA, LENGTH = 6
    bank3 : ORIGIN = 0x01038000, LENGTH = 0x4000
    bank4 : ORIGIN = 0x01048000, LENGTH = 0x4000
    bank5 : ORIGIN = 0x01058000, LENGTH = 0x4000
    bank6 : ORIGIN = 0x01068000, LENGTH = 0x4000
    bank7 : ORIGIN = 0x01078000, LENGTH = 0x4000
}

REGION_ALIAS("c_readonly", program)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .start : { KEEP(*(.start)) } > bank0
    /* Copied to the stack's place, and run before the stack is needed. */
    .loader : { KEEP(*(.loader)) } > loader AT> bank0
    __loader_load = LOADADDR(.loader);
    __loader_size = SIZEOF(.loader);
    /* The first computers look for a second cartridge, at 0x8000, here. */
    .no_right_cartridge 0x01009FFC : { BYTE(0xFF) } > bank0

    .fixed : {
        KEEP(*(.fixed .fixed.*))
        *(.ram_code .ram_code.*)
        *(.text.__* .text.memset .text.memcpy) /* the compiler's helpers, which any code may call */
        *(.rodata.cst*)                         /* and constants it merged, which any code may read */
    } > program

    .bank3 : { *(.bank3 .bank3.*) } > bank3
    .bank4 : { *(.bank4 .bank4.*) } > bank4
    .bank5 : { *(.bank5 .bank5.*) } > bank5
    .bank6 : {
        *(.bank6 .bank6.*)
        /* The sound engine, from pico8_sound.c and pokey.c, which runs only here. */
        *(.text.sound_update* .text.startTrack* .text.stopTrack* .text.startPattern* .text.stopMusic*)
        *(.text.nextPattern* .text.quartersOf* .text.readVoice* .text.nextNote* .text.showVoices*)
        *(.text.console_setTone* .text.console_setNoise* .rodata.readVoice.* .rodata.showVoices.*)
        *(.rodata.noteDividers*)
    } > bank6

    .lists (NOLOAD) : { *(.lists) } > lists
    .players (NOLOAD) : { *(.players) } > players
    .screen (NOLOAD) : { *(.screen) } > screen

    /* As c.ld, but constants before code, so that they are below 0x8000. */
    INCLUDE zp.ld
    INCLUDE rodata.ld
    INCLUDE text.ld
    INCLUDE data.ld
    INCLUDE bss.ld
    INCLUDE noinit.ld

    .header : { KEEP(*(.header)) } > tail0
}

ASSERT(ADDR(.rodata) + SIZEOF(.rodata) <= 0x8000, "Constants are above 0x8000, where the cartridge hides them.")
__stack = ORIGIN(loader) + LENGTH(loader);
ASSERT(ADDR(.lists) + SIZEOF(.lists) + 512 <= __stack, "Less than 512 bytes are left for the stack.")
ASSERT(__loader_size <= 0x100, "The loader is more than a page.")

OUTPUT_FORMAT {
    FULL(bank0) FULL(tail0)
    FULL(program)
    FULL(bank3) FULL(bank4) FULL(bank5) FULL(bank6) FULL(bank7)
}
