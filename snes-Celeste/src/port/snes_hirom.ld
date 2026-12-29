/* SNES, on a HiROM cartridge of 256K. The program is one flat bank of 64K: it runs
 * at 0xC00000, and its upper half, with what it reads, is also at 0x008000,
 * next to the RAM and the hardware. The other banks are only read by DMA.
 *
 * The bank is in the addresses above their 16 bits, which the compiler does not see. */

__rc0 = 0x00;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    ram : ORIGIN = 0x0200, LENGTH = 0x1E00
    lower : ORIGIN = 0x01000000, LENGTH = 0x8000
    upper : ORIGIN = 0x8000, LENGTH = 0x7FC0
    header : ORIGIN = 0xFFC0, LENGTH = 0x40
    graphics : ORIGIN = 0x02010000, LENGTH = 0x10000
    sound : ORIGIN = 0x02020000, LENGTH = 0x10000
    spare : ORIGIN = 0x02030000, LENGTH = 0x10000
}

REGION_ALIAS("c_readonly", upper)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    /* The console starts here, before the program moves to 0xC00000. */
    .start : { KEEP(*(.start)) } > upper
    .header : { KEEP(*(.header)) } > header
    .graphics : { KEEP(*(.graphics)) } > graphics
    .sound : { KEEP(*(.sound)) } > sound

    .text : { INCLUDE text-sections.ld } > lower
    .rodata : { INCLUDE rodata-sections.ld } > upper
    .text_upper : { *(.text .text.*) } > upper

    INCLUDE zp.ld
    INCLUDE data.ld
    INCLUDE bss.ld
    INCLUDE noinit.ld
}

__stack = ORIGIN(ram) + LENGTH(ram);
ASSERT(__heap_start + 256 <= __stack, "Less than 256 bytes are left for the stack.")

OUTPUT_FORMAT {
    FULL(lower) FULL(upper) FULL(header)
    FULL(graphics) FULL(sound) FULL(spare)
}
