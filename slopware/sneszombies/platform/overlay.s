; Mirror the resident code at $7E:8000. Overlay JSRs can call resident code
; at the same near addresses, with DBR remaining zero for data and hardware.
.section .text,"ax",@progbits
.global overlay_call
overlay_call:
 .byte 0x22,0,0x20,0x7e ; jsl $7e2000
 rts
.section .overlay.entry,"ax",@progbits
.global overlay_entry
overlay_entry:
 jsr overlay_main
 rtl

.section .text,"ax",@progbits
.global sram_read
sram_read:
 ldx #31
1:
 .byte 0xbf,0,0,0x70
 sta !save_buffer,x
 dex
 bpl 1b
 rts
.global sram_write
sram_write:
 ldx #31
2:
 lda !save_buffer,x
 .byte 0x9f,0,0,0x70
 dex
 bpl 2b
 rts
