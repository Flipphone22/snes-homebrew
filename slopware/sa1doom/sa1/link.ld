/* The SA-1's memory. Bank $40 takes the place of the SNES's $7E for the compiler
 * (-mos-native-data-bank=0x40), and $00:6000-7FFF shows $40:6000-7FFF. */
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
  mos_dp_free_high (!a) : ORIGIN = 0x60, LENGTH = 0x7c   /* the rest: *.S */
  /* I-RAM: 0100 shared, 0200 queue, 0300 the column drawer, 0400-07FF hardware stack */
  boot (rx) : ORIGIN = 0x00f800, LENGTH = 0x700
  rom (rx) : ORIGIN = 0xf40000, LENGTH = 0x60000
  rom_low (r) : ORIGIN = 0xc08000, LENGTH = 0x8000
  rom_kb (rx) : ORIGIN = 0xfe0000, LENGTH = 0x10000
  recip (r) : ORIGIN = 0xff0000, LENGTH = 0x10000
  mos_native_bank0_frames (rw) : ORIGIN = 0x6000, LENGTH = 0x1800
  ram_zone (rw) : ORIGIN = 0x400002, LENGTH = 0x5ffe
  ram_dbr (rw) : ORIGIN = 0x408000, LENGTH = 0x8000
  ram (rw) : ORIGIN = 0x41f000, LENGTH = 0x1000   /* below: the views and their lists */
}
REGION_ALIAS("mos_native_globals_rom", rom)
__mos_native_rom_kb_window_start = 0xfe0000;
__mos_native_rom_kb_window_capacity = 0x10000;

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
  .text : { *(.text .text.*) } > rom
  .recip : { *(.recip) } > recip
  .scales : { *(.scales) } > rom_low
  .rodata : { *(.rodata .rodata.*) } > rom
  .mos.dbr.data : { *(.mos.dbr.data .mos.dbr.data.*) } > ram_dbr AT> rom
  .mos.dbr.bss (NOLOAD) : { *(.mos.dbr.bss .mos.dbr.bss.*) } > ram_dbr
  .mos.dbr.noinit (NOLOAD) : { *(.mos.dbr.noinit .mos.dbr.noinit.*) } > ram_zone
  .data : { *(.mos.far.data .mos.far.data.*) *(.data .data.*) } > ram AT> rom
  .bss (NOLOAD) : { *(.mos.far.bss .mos.far.bss.*) *(.bss .bss.*) *(COMMON) } > ram
  .noinit (NOLOAD) : { *(.mos.far.noinit .mos.far.noinit.*) *(.noinit .noinit.*) } > ram
  .native_init_tables : {
    __mos_native_copy_table_start = .;
    LONG(LOADADDR(.mos.dbr.data)) LONG(ADDR(.mos.dbr.data)) LONG(SIZEOF(.mos.dbr.data))
    LONG(LOADADDR(.data)) LONG(ADDR(.data)) LONG(SIZEOF(.data))
    __mos_native_copy_table_end = .;
    __mos_native_zero_table_start = .;
    LONG(ADDR(.mos.dbr.bss)) LONG(SIZEOF(.mos.dbr.bss))
    LONG(ADDR(.bss)) LONG(SIZEOF(.bss))
    __mos_native_zero_table_end = .;
  } > rom
}
INCLUDE native65816-snes-rom-bankfe.ld
