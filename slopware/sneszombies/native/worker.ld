/* LoROM worker map. The accepted SDK is copied locally; its compiler/runtime
 * stays unchanged. This arena is exclusive while the native worker runs. */
ENTRY(native_game_step)
__rc0 = 0x40;
INCLUDE imag-regs.ld
MEMORY {
 mos_dp_free_low (!a) : ORIGIN = 0, LENGTH = 0x40
 mos_dp_free_high (!a) : ORIGIN = 0x60, LENGTH = 0xa0
 mos_native_bank0_frames (rw) : ORIGIN = 0x1d00, LENGTH = 0x100
 worker (rx) : ORIGIN = 0x8a8000, LENGTH = 0x8000
 shim (rx) : ORIGIN = 0x80fc60, LENGTH = 0x360
 ram (rw) : ORIGIN = 0x7f6500, LENGTH = 0x1b00
}
REGION_ALIAS("mos_native_globals_rom",worker)
SECTIONS {
 .mos.native.bank0.frames (NOLOAD) : { *(.mos.native.bank0.frames) *(.mos.native.bank0.globals .mos.native.bank0.globals.*) } > mos_native_bank0_frames
 .mos.native.dp.claim 0 : { KEEP(*(.mos.native.dp.claim)) }
}
INCLUDE native65816-snes-near-globals.ld
INCLUDE shared.ld
SECTIONS {
 .shim : { KEEP(*(.shim)) } > shim
 .text : { *(.text .text.*) } > worker
 .rodata : { *(.rodata .rodata.*) } > worker
 .data : { *(.data .data.*) } > ram AT> worker
 .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) } > ram
 .noinit (NOLOAD) : { *(.noinit .noinit.*) } > ram
 .native_init_tables : {
 __mos_native_copy_table_start = .;
 LONG(LOADADDR(.data)) LONG(ADDR(.data)) LONG(SIZEOF(.data))
 __mos_native_copy_table_end = .;
 __mos_native_zero_table_start = .;
 LONG(ADDR(.bss)) LONG(SIZEOF(.bss))
 __mos_native_zero_table_end = .;
 } > worker
 .native_rel : { *(.rel.*) } > worker
 .native_rela : { *(.rela.*) } > worker
 .native_unmapped : { INPUT_SECTION_FLAGS(SHF_ALLOC) *(*) } > ram
}
ASSERT(SIZEOF(.native_unmapped)==0,"unmapped native section")
ASSERT(SIZEOF(.native_rel)+SIZEOF(.native_rela)==0,"dynamic relocations")
ASSERT(ADDR(.mos.native.bank0.frames)+SIZEOF(.mos.native.bank0.frames)<=0x1e00,"native frames overlap software stack")
ASSERT(SIZEOF(.mos.native.dp.claim)<=1,"multiple DP owners")
__mos_native_zero_globals_v1 = 1;
