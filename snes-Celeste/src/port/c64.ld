/* Commodore 64, on an EasyFlash cartridge: banks of 16K at 0x8000, chosen by
 * writing to 0xDE00. The console starts with only the end of bank 0 there,
 * at 0xE000, which copies banks 1 to 3 to the RAM at 0x0800 to 0xBFFF; the
 * game runs from there, with the cartridge hidden. Bank 4 has the rooms,
 * which are copied out of it when needed.
 *
 * The screen is at 0xC000 to 0xC53F (the cells' colours, then Madeline's
 * sprites) and 0xE000 to 0xFF3F (the bitmap). What is too big for the rest
 * is in the RAM after the sprites and in the bitmap's first rows, and the
 * stack in its last ones: these rows are above and below the room, and in
 * one colour, so that what is in them does not show. The graphics of sprites
 * are in the RAM under the chips at 0xD000, copied there from bank 4 at the
 * start, and read only with the chips turned off.
 * As in llvm-mos's own cartridge link scripts, the bank number is in the
 * addresses above their 16 bits. */

__rc0 = 0x02; /* 0 and 1 are the processor's port */
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    loader : ORIGIN = 0x0100, LENGTH = 0x80 /* the bottom of the processor's stack */
    program : ORIGIN = 0x0200, LENGTH = 0xBE00
    after_sprites : ORIGIN = 0xC540, LENGTH = 0xD000 - 0xC540
    under_chips : ORIGIN = 0xD000, LENGTH = 0x1000
    above_room : ORIGIN = 0xE000, LENGTH = 4 * 320
    stack : ORIGIN = 0xF900, LENGTH = 0xFF40 - 0xF900

    roml0 : ORIGIN = 0x01008000, LENGTH = 0x2000
    romh0 : ORIGIN = 0x0100E000, LENGTH = 0x2000 - 6 /* where the console sees it at first */
    vectors0 : ORIGIN = 0x0100FFFA, LENGTH = 6
    fill3 : ORIGIN = 0x0103BE00, LENGTH = 0x200  /* the rest of bank 3, after the program */
    bank4 : ORIGIN = 0x01048000, LENGTH = 0x4000
}

REGION_ALIAS("c_readonly", program)
REGION_ALIAS("c_writeable", program)

SECTIONS {
    /* Copied to RAM by the start, and run before the program is there. */
    .loader : { KEEP(*(.loader)) } > loader AT> romh0
    __loader_load = LOADADDR(.loader);
    __loader_size = SIZEOF(.loader);
    .boot 0x0100FF00 : { KEEP(*(.boot)) } > romh0
    .vectors0 : { SHORT(c64_ignore) SHORT(c64_reset) SHORT(c64_ignore) } > vectors0

    /* What runs while the cartridge is there, below 0x8000 where it shows. */
    .low : { KEEP(*(.low .low.*)) } > program

    .bank4 : { *(.bank4 .bank4.*) } > bank4
    .under_chips : { *(.rodata.c64Sprites*) } > under_chips AT> bank4
    __under_chips_load = LOADADDR(.under_chips);
    __under_chips_pages = (SIZEOF(.under_chips) + 0xFF) / 0x100;
    .after_sprites (NOLOAD) : { *(.after_sprites .after_sprites.*) } > after_sprites
    .above_room (NOLOAD) : { *(.above_room .above_room.*) } > above_room

    INCLUDE c.ld
}

__program_start = ORIGIN(program);
__program_pages = (ADDR(.noinit) + SIZEOF(.noinit) - ORIGIN(program) + 0xFF) / 0x100;
__stack = ORIGIN(stack) + LENGTH(stack);
ASSERT(SIZEOF(.loader) <= LENGTH(loader), "The loader is too big.")
ASSERT(ADDR(.low) + SIZEOF(.low) <= 0x8000, "What runs with the cartridge there is above 0x8000.")

OUTPUT_FORMAT {
    FULL(roml0) FULL(romh0) FULL(vectors0)
    FULL(program) FULL(fill3)
    FULL(bank4)
}
