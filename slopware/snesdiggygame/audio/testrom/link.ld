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
  padding (r) : ORIGIN = 0x018000, LENGTH = 0x7f80
  /* Flat output storage, not a C-addressable span. Host DMA maps these bytes
   * through $01:FF80, $02:8000 and $03:8000 using explicit LoROM bank edges. */
  payload (r) : ORIGIN = 0x01ff80, LENGTH = 0x10080
}
REGION_ALIAS("c_writeable", ram)
REGION_ALIAS("c_readonly", code)
__stack = 0x200;
ENTRY(_start)
SECTIONS {
  INCLUDE c.ld
  .payload : { KEEP(*(.payload)) } > payload
  .header 0xffc0 : {
    /* Exactly 21 ASCII title bytes. */
    BYTE(68) BYTE(69) BYTE(69) BYTE(80) BYTE(32) BYTE(67) BYTE(79) BYTE(82) BYTE(69)
    BYTE(32) BYTE(83) BYTE(78) BYTE(69) BYTE(83)
    BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32) BYTE(32)
    BYTE(0x20) BYTE(0) BYTE(7) BYTE(0) BYTE(1) BYTE(0x33) BYTE(0)
    SHORT(0) SHORT(0)
    SHORT(0) SHORT(0) SHORT(IRQ) SHORT(IRQ) SHORT(IRQ) SHORT(NMI) SHORT(0) SHORT(IRQ)
    SHORT(0) SHORT(0) SHORT(IRQ) SHORT(0) SHORT(IRQ) SHORT(NMI) SHORT(_start) SHORT(IRQ)
  } > header
}
OUTPUT_FORMAT { FULL(code) FULL(header) FULL(padding) FULL(payload) }
