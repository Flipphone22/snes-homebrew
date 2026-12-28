/* Memory of the Atari Lynx, and the layout of its cartridge file.
 *
 * The cartridge is not in the address space: it is read a byte at a time.
 * Its first block of 1024 bytes starts the console (see lynx_start.s), then
 * come the rooms, and then the program, which is loaded to 0x200. */

__rc0 = 0x00;
INCLUDE imag-regs.ld

/* Two pictures of 160 x 102 pixels, 4 bits each. The upper one lies under the
 * hardware registers, which only the processor sees there. */
__screens = 0xC038;

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    ram (rw) : ORIGIN = 0x200, LENGTH = __screens - 0x200
    header : ORIGIN = 0x10000, LENGTH = 64
    start : ORIGIN = 0x20000, LENGTH = 1024
    loader : ORIGIN = 0xFB68, LENGTH = 151
    cartridge : ORIGIN = 0x30000, LENGTH = 10K
    rest : ORIGIN = 0x40000, LENGTH = 256K - 1K - 10K - (0xC038 - 0x200) /* the header says 256 blocks */
}

REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .header : { KEEP(*(.header)) } > header
    .start : { KEEP(*(.start)) } > start
    .loader : { KEEP(*(.loader)) } > loader AT> start
    .entry 0x200 : { KEEP(*(.entry)) } > ram
    INCLUDE c.ld
    /* Their addresses are their places among the rooms, from 0. Placed after
     * the program, which would otherwise be moved past these addresses. */
    .cartridge 0 : { *(.cartridge) } AT> cartridge
}

__stack = __screens;
ASSERT(__heap_start + 512 <= __stack, "Less than 512 bytes are left for the stack.")
__program_block = 1 + LENGTH(cartridge) / 1024;
__program_blocks = (__data_end - 0x200 + 1023) / 1024;
ASSERT(0x200 + __program_blocks * 1024 <= __screens, "The loader would write over the screens.")

OUTPUT_FORMAT {
    FULL(header)
    FULL(start)
    FULL(cartridge)
    FULL(ram)
    FULL(rest)
}
