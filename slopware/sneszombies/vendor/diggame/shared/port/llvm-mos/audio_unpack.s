; Boot-only LZSS pages. A 1 KiB scratch page at $7F:3000 is outside the
; world ($0000..27FF), lighting map ($5000) and stamps ($6000..F93F).
.section .bss,"aw",@nobits
audio_lz_scratch: .zero 16
.section .text,"ax",@progbits
.global audio_decode_page,audio_copy_page
audio_decode_page:
 rep #$30
 phd
 .byte 0xa9
 .short audio_lz_scratch
 tcd
 lda !audio_lz_source
 .byte 0x85,0
 lda !audio_lz_size
 .byte 0x85,9
 .byte 0xa9,0,0x30
 .byte 0x85,3
 sep #$20
 lda !audio_lz_bank
 .byte 0x85,2
 lda #$7f
 .byte 0x85,5
 .byte 0x85,8
 .byte 0x64,12
.Lau_token:
 rep #$20
 .byte 0xa5,9
 bne .Lau_live
 pld
 sep #$30
 rts
.Lau_live:
 sep #$20
 .byte 0xa5,12
 bne .Lau_flags
 jsr .Lau_read
 .byte 0x85,11
 lda #8
 .byte 0x85,12
.Lau_flags:
 .byte 0x46,11
 bcc .Lau_match
 jsr .Lau_read
 jsr .Lau_write
 rep #$20
 .byte 0xc6,9
 sep #$20
 bra .Lau_next
.Lau_match:
 jsr .Lau_read
 .byte 0x85,13
 jsr .Lau_read
 pha
 and #15
 .byte 0x85,14
 rep #$20
 .byte 0xa5,3
 sec
 .byte 0xe5,13
 dec a
 .byte 0x85,6
 sep #$20
 pla
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 adc #3
 .byte 0x85,15
.Lau_copy:
 .byte 0xa7,6
 jsr .Lau_write
 .byte 0xe6,6
 bne .Lau_match_ready
 .byte 0xe6,7
.Lau_match_ready:
 rep #$20
 .byte 0xc6,9
 sep #$20
 .byte 0xc6,15
 bne .Lau_copy
.Lau_next:
 .byte 0xc6,12
 bra .Lau_token
.Lau_read:
 .byte 0xa7,0
 pha
 .byte 0xe6,0
 bne .Lau_read_ready
 .byte 0xe6,1
.Lau_read_ready:
 pla
 rts
.Lau_write:
 .byte 0x87,3
 .byte 0xe6,3
 bne .Lau_write_ready
 .byte 0xe6,4
.Lau_write_ready:
 rts
audio_copy_page:
 rep #$30
 phb
 ldx !audio_copy_source
 ldy !audio_copy_dest
 lda !audio_copy_size
 dec a
 .byte 0x54,0,0x7f
 plb
 sep #$30
 rts
