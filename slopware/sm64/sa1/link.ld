/* The SA-1's memory. Bank $40 takes the place of the SNES's $7E for the compiler
 * (-mos-native-data-bank=0x40), and $00:6000-7FFF shows $40:6000-7FFF.
 * $41: three pictures of 11776 bytes at 0000, 4000 and 8000, with tables of the renderer behind each. */
ENTRY(__mos_native_reset)
EXTERN(__mos_native_start __mos_native_initialize_memory __mos_native_dbr7e_abi_v1)
__rc0 = 0x40;
INCLUDE imag-regs.ld
__mos_native_dma_disabled = 1;
__mos_native_no_sram_build = 1;
__mos_native_sram_probe = 0;
__mos_native_sram_skip = 0;

MEMORY {
  mos_dp_free_low (!a) : ORIGIN = 0x00, LENGTH = 0x40
  mos_dp_free_high (!a) : ORIGIN = 0x60, LENGTH = 0x20   /* the rest: *.S */
  boot (rx) : ORIGIN = 0x00f800, LENGTH = 0x700
  lines (rx) : ORIGIN = 0x00b000, LENGTH = 0x3000   /* snes/main.s before it, its font behind it */
  rom (rx) : ORIGIN = 0xf20000, LENGTH = 0xAC000   /* the numbers here: tools/pack.py too. With -DSCRIPT from F24000 on: build.sh */
  tables (r) : ORIGIN = 0xf17000, LENGTH = 0x9000
  render (rx) : ORIGIN = 0xfd0000, LENGTH = 0xF000
  rom_kb (rx) : ORIGIN = 0xfe0000, LENGTH = 0x2800
  recip (r) : ORIGIN = 0xff0000, LENGTH = 0x10000
  mos_native_bank0_frames (rw) : ORIGIN = 0x6000, LENGTH = 0x1800
  ram_zone (rw) : ORIGIN = 0x400002, LENGTH = 0x5ffe
  ram_dbr (rw) : ORIGIN = 0x408000, LENGTH = 0x8000
  tail (rw) : ORIGIN = 0x41b000, LENGTH = 0xC00     /* behind the third picture: game/menu.c; then the saved files: game/save.inc */
  ram (rw) : ORIGIN = 0x41c000, LENGTH = 0x600      /* behind it render_slots of game/render.h, 200; the rest, 42 and 43: the level's, tools/squeeze.c */
}
REGION_ALIAS("mos_native_globals_rom", rom)
__mos_native_rom_kb_window_start = 0xfe0000;
__mos_native_rom_kb_window_capacity = 0x10000;
INCLUDE data.ld   /* where tools/mkrom.py puts the levels, animations and tables */

SECTIONS {
  .mos.native.bank0.frames (NOLOAD) : {
    *(.mos.native.bank0.frames)
    *(.mos.native.bank0.globals .mos.native.bank0.globals.*)
  } > mos_native_bank0_frames
  .mos.native.dp.claim 0 : { KEEP(*(.mos.native.dp.claim)) }
}
INCLUDE native65816-snes-near-globals.ld
INCLUDE native65816-snes-memory.ld
SECTIONS {
  .bootstrap : {
    KEEP(*(.text.__mos_native_reset))
    KEEP(*(.text.__mos_native_fatal*))
  } > boot
  /* none may go over the end of a bank: so tools/order.py packs them, or tens of KB are left empty */
  .text : { INCLUDE order.ld   /* tools/order.py */
    *(.text .text.*) } > rom
  .lines : { KEEP(*(.lines)) } > lines
  .render : { KEEP(*(.render)) } > render
  .recip : { *(.recip) } > recip
  .rodata : { *(.rodata .rodata.*) } > tables
  .mos.dbr.data : { *(.mos.dbr.data .mos.dbr.data.*) } > ram_dbr AT> tables
  .mos.dbr.bss (NOLOAD) : { *(.mos.dbr.bss .mos.dbr.bss.*) } > ram_dbr
  .mos.dbr.noinit (NOLOAD) : { *(.mos.dbr.noinit .mos.dbr.noinit.*) } > ram_zone
  .menu (NOLOAD) : { *(.mos.far.noinit.menu) } > tail
  .data : { *(.mos.far.data .mos.far.data.*) *(.data .data.*) } > ram AT> tables
  .bss (NOLOAD) : { *(.mos.far.bss .mos.far.bss.*) *(.bss .bss.*) *(COMMON) } > ram
  .noinit (NOLOAD) : { *(.mos.far.noinit.mario) *(.mos.far.noinit .mos.far.noinit.*) *(.noinit .noinit.*) } > ram
  .native_init_tables : {
    __mos_native_copy_table_start = .;
    LONG(LOADADDR(.mos.dbr.data)) LONG(ADDR(.mos.dbr.data)) LONG(SIZEOF(.mos.dbr.data))
    LONG(LOADADDR(.data)) LONG(ADDR(.data)) LONG(SIZEOF(.data))
    __mos_native_copy_table_end = .;
    __mos_native_zero_table_start = .;
    LONG(ADDR(.mos.dbr.bss)) LONG(SIZEOF(.mos.dbr.bss))
    LONG(ADDR(.bss)) LONG(SIZEOF(.bss))
    __mos_native_zero_table_end = .;
  } > tables
}
INCLUDE native65816-snes-rom-bankfe.ld
ASSERT(DEFINED(render_job) ? render_job == 0x41c000 : 1, "snes/defs.inc: JOB has moved")
