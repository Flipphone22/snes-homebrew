/* SNES Celeste's llvm-mos native startup and LoROM approach, simplified to
 * one near-code bank and explicit DMA-only asset banks. */
__rc0 = 0;
INCLUDE imag-regs.ld
ASSERT(__rc31 == 0x1f, "Unexpected imaginary registers")
MEMORY {
  zp : ORIGIN = 0x20, LENGTH = 0xe0
  ram (rw) : ORIGIN = 0x200, LENGTH = 0x1b00
  code (rx) : ORIGIN = 0x8000, LENGTH = 0x7fc0
  header (rx) : ORIGIN = 0xffc0, LENGTH = 0x40
  graphics (r) : ORIGIN = 0x018000, LENGTH = 0x8000
  reserved (r) : ORIGIN = 0x028000, LENGTH = 0x8000
  audio_lo (r) : ORIGIN = 0x048000, LENGTH = 0x8000
  audio_hi (r) : ORIGIN = 0x058000, LENGTH = 0x8000
  spare (r) : ORIGIN = 0x068000, LENGTH = 0x10000
  lighting (r) : ORIGIN = 0x038000, LENGTH = 0x8000
}
REGION_ALIAS("c_writeable", ram)
REGION_ALIAS("c_readonly", code)
__stack = 0x200;
ENTRY(_start)
/* draw_view uses a fixed long address; retain its C-defined table through LTO. */
EXTERN(sprite_tiles)
EXTERN(terrain_tiles)
SECTIONS {
  INCLUDE c.ld
  .graphics : { KEEP(*(.graphics)) } > graphics
  .tile_lookup : { KEEP(*(.tile_lookup)) } > reserved
  ASSERT(ADDR(.tile_lookup) == 0x028000 && SIZEOF(.tile_lookup) == 512,
         "draw_view requires the 256-entry tile lookup at $028000")
  .terrain_lookup : { KEEP(*(.terrain_lookup)) } > reserved
  ASSERT(ADDR(.terrain_lookup) == 0x028200 && SIZEOF(.terrain_lookup) == 2048,
         "draw_view requires four regional tile lookups at $028200")
  .audio_lo : { KEEP(*(.audio_lo)) } > audio_lo
  .audio_hi : { KEEP(*(.audio_hi)) } > audio_hi
  .lighting : { KEEP(*(.lighting)) } > lighting
  .header 0xffc0 : {
    /* Exactly 21 ASCII title bytes. */
    BYTE(83) BYTE(78) BYTE(69) BYTE(83) BYTE(32) BYTE(68) BYTE(73) BYTE(71) BYTE(71) BYTE(89) BYTE(32) BYTE(71) BYTE(65) BYTE(77) BYTE(69) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32)
    BYTE(0x20) BYTE(0) BYTE(8) BYTE(0) BYTE(1) BYTE(0x33) BYTE(0)
    SHORT(0) SHORT(0)
    SHORT(0) SHORT(0) SHORT(IRQ) SHORT(IRQ) SHORT(IRQ) SHORT(NMI) SHORT(0) SHORT(IRQ)
    SHORT(0) SHORT(0) SHORT(IRQ) SHORT(0) SHORT(IRQ) SHORT(NMI) SHORT(_start) SHORT(IRQ)
  } > header
}
OUTPUT_FORMAT { FULL(code) FULL(header) FULL(graphics) FULL(reserved) FULL(lighting) FULL(audio_lo) FULL(audio_hi) FULL(spare) }
