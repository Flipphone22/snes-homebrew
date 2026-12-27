/* Native LoROM foundation adapted from snesdiggame; see licenses/. */
__rc0 = 0;
INCLUDE imag-regs.ld
MEMORY {
 zp : ORIGIN = 0x20, LENGTH = 0xe0
 ram (rw) : ORIGIN = 0x200, LENGTH = 0x1b00
 code (rx) : ORIGIN = 0x8000, LENGTH = 0x7fc0
 header (rx) : ORIGIN = 0xffc0, LENGTH = 0x40
 graphics (r) : ORIGIN = 0x018000, LENGTH = 0x8000
 audio (r) : ORIGIN = 0x028000, LENGTH = 0x8000
 spare (r) : ORIGIN = 0x038000, LENGTH = 0x8000
 overlay (rwx) : ORIGIN = 0x2000, LENGTH = 0x6000
 overlay_rom (r) : ORIGIN = 0x048000, LENGTH = 0x6000
 overlay_pad (r) : ORIGIN = 0x04e000, LENGTH = 0x2000
 stamps5 (rx) : ORIGIN = 0x058000, LENGTH = 0x8000
 stamps6 (rx) : ORIGIN = 0x068000, LENGTH = 0x8000
 stamps7 (rx) : ORIGIN = 0x078000, LENGTH = 0x8000
 stamps8 (rx) : ORIGIN = 0x088000, LENGTH = 0x8000
 stamps9 (rx) : ORIGIN = 0x098000, LENGTH = 0x8000
 stamps10 (rx) : ORIGIN = 0x0a8000, LENGTH = 0x8000
 collision_lut (rx) : ORIGIN = 0x0b8000, LENGTH = 0x8000
 enemy_batch (rx) : ORIGIN = 0x0c8000, LENGTH = 0x8000
 move13 (rx) : ORIGIN = 0x0d8000, LENGTH = 0x8000
 move14 (rx) : ORIGIN = 0x0e8000, LENGTH = 0x8000
 reserve_tail (r) : ORIGIN = 0x0f8000, LENGTH = 0x8000
}
REGION_ALIAS("c_writeable", ram)
REGION_ALIAS("c_readonly", code)
__stack = 0x200;
grid_cache_bias = 0xbc00 - g - 1740;
ENTRY(_start)
SECTIONS {
 INCLUDE c.ld
 .graphics : { KEEP(*(.graphics)) } > graphics
 .audio : { KEEP(*(.audio)) } > audio
 .chunky : { KEEP(*(.chunky)) } > spare
 .overlay : { KEEP(*(.overlay.entry)) KEEP(*(.overlay.text .overlay.text.*)) } > overlay AT> overlay_rom
 .stamp5 : { KEEP(*(.stamp5)) } > stamps5
 .stamp6 : { KEEP(*(.stamp6)) } > stamps6
 .stamp7 : { KEEP(*(.stamp7)) } > stamps7
 .stamp8 : { KEEP(*(.stamp8)) } > stamps8
 .stamp9 : { KEEP(*(.stamp9)) } > stamps9
 .stamp10 : { KEEP(*(.stamp10)) } > stamps10
 .collision_lut : { KEEP(*(.collision_lut)) } > collision_lut
 .flow_reset : { KEEP(*(.flow_reset)) } > collision_lut
 .actor_lut : { KEEP(*(.actor_lut)) } > collision_lut
 .render_helpers : { KEEP(*(.render_helpers)) } > collision_lut
 .bullet_native : { KEEP(*(.bullet_native)) } > collision_lut
 .enemy_batch : { KEEP(*(.enemy_batch)) } > enemy_batch
 .pack_native : { KEEP(*(.pack_native)) } > enemy_batch
 .move13 : { KEEP(*(.move13)) } > move13
 .move14 : { KEEP(*(.move14)) } > move14
 .sim_native : { KEEP(*(.sim_native)) } > enemy_batch
 .move15 : { KEEP(*(.move15)) } > reserve_tail
 .header 0xffc0 : {
  BYTE(83) BYTE(78) BYTE(69) BYTE(83) BYTE(32) BYTE(90) BYTE(79) BYTE(77) BYTE(66) BYTE(73) BYTE(69) BYTE(83) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32)
  BYTE(0x30) BYTE(0) BYTE(9) BYTE(0) BYTE(1) BYTE(0x33) BYTE(0)
  SHORT(0) SHORT(0)
  SHORT(0) SHORT(0) SHORT(IRQ) SHORT(IRQ) SHORT(IRQ) SHORT(NMI) SHORT(0) SHORT(IRQ)
  SHORT(0) SHORT(0) SHORT(IRQ) SHORT(0) SHORT(IRQ) SHORT(NMI) SHORT(_start) SHORT(IRQ)
 } > header
}
OUTPUT_FORMAT { FULL(code) FULL(header) FULL(graphics) FULL(audio) FULL(spare) FULL(overlay_rom) FULL(overlay_pad) FULL(stamps5) FULL(stamps6) FULL(stamps7) FULL(stamps8) FULL(stamps9) FULL(stamps10) FULL(collision_lut) FULL(enemy_batch) FULL(move13) FULL(move14) FULL(reserve_tail) }
