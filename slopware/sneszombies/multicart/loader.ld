MEMORY {
 entry (rx) : ORIGIN = 0xfc60, LENGTH = 0x360
 boot (rx) : ORIGIN = 0x0fe000, LENGTH = 0x800
}
ENTRY(multicart_reset)
SECTIONS {
 .entry : { *(.entry) } >entry
 .boot : { *(.boot) } >boot
}
