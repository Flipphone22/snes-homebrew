; Sleep until an interrupt when far enough from the VBlank edge. Keep
; polling on lines 224/225 so an NMI between the frame test and WAI cannot
; turn into an unintended extra frame. Preserve A, flags and index widths.
.section .bss,"aw",@nobits
.global idle_scanline
idle_scanline: .zero 2
.section .text,"ax",@progbits
.global native_idle
native_idle:
 php
 rep #$20
 pha
 sep #$20
 lda $213f
 lda $2137
 lda $213d
 sta !idle_scanline
 lda $213d
 and #1
 sta !idle_scanline+1
 rep #$20
 lda !idle_scanline
 .byte 0xc9,224,0
 bcc .Lidle_sleep
 .byte 0xc9,226,0
 bcc .Lidle_done
.Lidle_sleep:
.global native_idle_wait
native_idle_wait:
 .byte 0xcb
.Lidle_done:
 pla
 plp
 rts
