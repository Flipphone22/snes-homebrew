__rc0 = 0;
INCLUDE imag-regs.ld
MEMORY {
 zp : ORIGIN = 0x20, LENGTH = 0xe0
 ram (rw) : ORIGIN = 0x200, LENGTH = 0x1b00
 code (rx) : ORIGIN = 0x2800, LENGTH = 0x7800
 constants (r) : ORIGIN = 0xf150, LENGTH = 0xb00
 code_store (r) : ORIGIN = 0x108000, LENGTH = 0x8000
 graphics (r) : ORIGIN = 0x028400, LENGTH = 0x4d00
 lookup (r) : ORIGIN = 0x02d100, LENGTH = 0xa00
 lighting (r) : ORIGIN = 0x0a8000, LENGTH = 0x8000
}
REGION_ALIAS("c_writeable",ram)
REGION_ALIAS("c_readonly",constants)
__stack = 0x200;
ENTRY(_start)
EXTERN(sprite_tiles terrain_tiles)
SECTIONS {
 INCLUDE zp.ld
 .text : { INCLUDE text-sections.ld } > code AT>code_store
 INCLUDE rodata.ld
 INCLUDE data.ld
 INCLUDE bss.ld
 INCLUDE noinit.ld
 .graphics : { KEEP(*(.graphics)) } >graphics
 .tile_lookup : { KEEP(*(.tile_lookup)) } >lookup
 .terrain_lookup : { KEEP(*(.terrain_lookup)) } >lookup
 .lighting : { KEEP(*(.lighting)) } >lighting
}
ASSERT(SIZEOF(.text)<=0x7800,"Diggy code exceeds available WRAM")
ASSERT(ADDR(.rodata)+SIZEOF(.rodata)+SIZEOF(.data)<=0xfc50,"Diggy constants exceed ROM padding")
