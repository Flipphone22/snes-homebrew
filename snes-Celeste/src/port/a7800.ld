/* Memory of the Atari 7800 with a SuperGame cartridge: 64K of ROM in four
 * banks of 16K, and 16K of RAM at 0x4000.
 *
 * Bank 3 is always at 0xC000. The others take turns at 0x8000, where bank 2,
 * more of the program, is except while rooms are read from bank 0. More of
 * the program runs from the cartridge RAM, copied there from bank 1 at
 * start-up (a7800_start.s). The program fills these places in turn. */

__rc0 = 0x40;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    lists_a : ORIGIN = 0x1800, LENGTH = 0x800  /* the console's own RAM, for the chip's lists */
    lists_b : ORIGIN = 0x2200, LENGTH = 0x600
    ram_code : ORIGIN = 0x4000, LENGTH = 0x3000
    ram : ORIGIN = 0x7000, LENGTH = 0x1000
    window : ORIGIN = 0x8000, LENGTH = 0x4000
    rooms : ORIGIN = 0x8000, LENGTH = 0x4000 /* bank 0, while it is at 0x8000 */
    fixed_a : ORIGIN = 0xC000, LENGTH = 0x2000
    gfx_sprites : ORIGIN = 0xE000, LENGTH = 0x800
    fixed_b : ORIGIN = 0xE800, LENGTH = 0x800
    gfx_tiles : ORIGIN = 0xF000, LENGTH = 0x800
    boot : ORIGIN = 0xF800, LENGTH = 0x780
    signature : ORIGIN = 0xFF80, LENGTH = 120
    vectors : ORIGIN = 0xFFF8, LENGTH = 8

    /* Places in the file that are not where the processor sees them. */
    header : ORIGIN = 0x100000, LENGTH = 128
    bank0 : ORIGIN = 0x110000, LENGTH = 0x4000
    bank1 : ORIGIN = 0x120000, LENGTH = 0x4000
}

REGION_ALIAS("c_readonly", fixed_b)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .header : { KEEP(*(.header)) } > header
    .vectors : { KEEP(*(.vectors)) } > vectors

    /* What the console's ROM checks (see python/a7800Sign.py): only the tiles and
     * a few jumps, so that the signature lasts until they change. */
    .boot : { KEEP(*(.boot)) } > boot
    .signature : { KEEP(*(.signature)) } > signature
    .gfx_sprites : { KEEP(*(.gfx_sprites)) } > gfx_sprites
    .gfx_tiles : { KEEP(*(.gfx_tiles)) } > gfx_tiles
    .lists_a (NOLOAD) : { *(.lists_a) } > lists_a
    .lists_b (NOLOAD) : { *(.lists_b) } > lists_b
    .cartridge : { *(.cartridge) } > rooms AT> bank0

    /* What must be there whichever bank is at 0x8000. */
    .jumps : { KEEP(*(.jumps)) } > fixed_a
    .fixed : { *(.fixed .fixed.*) } > fixed_a

    /* The largest pieces have places of their own: the linker moves code that does
     * not fit to the next place in order, and could not fit them in the small ones.
     * a7800_window.ld is in this folder for Classic, in src/oldsite for Old Site. */
    .text_large : { INCLUDE a7800_window.ld } > window
    .rodata_large : { *(.rodata.pico8Sounds) } > ram_code AT> bank1
    .text : { INCLUDE text-sections.ld } > fixed_a
    .text_window : { *(.text .text.*) } > window
    .rodata_window : { *(.rodata .rodata.*) } > window
    .text_ram : { *(.text .text.*) } > ram_code AT> bank1
    .rodata_ram : { *(.rodata .rodata.*) } > ram_code AT> bank1
    __ram_code_size = ADDR(.rodata_ram) + SIZEOF(.rodata_ram) - ORIGIN(ram_code);
    ASSERT(ADDR(.rodata_large) == ORIGIN(ram_code), "The code copied to RAM must start at its beginning.")
    .text_b : { *(.text .text.*) } > fixed_b
    .rodata_b : { *(.rodata .rodata.*) } > fixed_b

    INCLUDE zp.ld
    INCLUDE data.ld
    INCLUDE bss.ld
    INCLUDE noinit.ld
}

__stack = ORIGIN(ram) + LENGTH(ram);
ASSERT(ADDR(.jumps) == ORIGIN(fixed_a), "The signed jumps go through 0xC000.")
ASSERT(__heap_start + 256 <= __stack, "Less than 256 bytes are left for the stack.")

OUTPUT_FORMAT {
    FULL(header)
    FULL(bank0)
    FULL(bank1)
    FULL(window)
    FULL(fixed_a)
    FULL(gfx_sprites)
    FULL(fixed_b)
    FULL(gfx_tiles)
    FULL(boot)
    FULL(signature)
    FULL(vectors)
}
