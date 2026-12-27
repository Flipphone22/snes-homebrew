; Bulk text/fills avoid a C call for each tile-map word.
.section .zp.bss,"aw",@nobits
ui_ptr: .zero 2
upload_mask: .zero 2
upload_slot: .zero 2
upload_at: .zero 2
upload_band: .zero 2
upload_high: .zero 2
upload_source: .zero 2
.section .text,"ax",@progbits
.global native_oam
native_oam:
 rep #$20
 .byte 0xa9,0,0
 sta $2102
 .byte 0xa9,0,4
 sta $4300
 .byte 0xa9
 .short oam
 sta $4302
 .byte 0xa9,0x20,2
 sta $4305
 sep #$20
 stz $4304
 lda #1
 sta $420b
 rts
.global native_clusters
native_clusters:
 rep #$30
 lda !cluster_upload
 .byte 0x85,upload_mask
 .byte 0x64,upload_slot
 .byte 0xa9,1,0x18
 sta $4300
 .byte 0xa9,128,0
 sta $4305
 sep #$20
 lda #$7f
 sta $4304
 lda #$80
 sta $2115
 rep #$20
.Lupload_slot:
 .byte 0x46,upload_mask
 bcc .Lupload_next
 .byte 0xa5,upload_slot
 .byte 0x29,4,0
 xba
 asl a
 .byte 0x85,upload_high
 .byte 0xa5,upload_slot
 .byte 0x29,3,0
 xba
 lsr a
 .byte 0x05,upload_high
 .byte 0x85,upload_at
 .byte 0xa5,upload_slot
 .byte 0x29,8,0
 xba
 asl a
 .byte 0x05,upload_at
 .byte 0x85,upload_at
 .byte 0xa5,upload_slot
 xba
 asl a
 .byte 0x85,upload_source
 .byte 0xa9,4,0
 .byte 0x85,upload_band
.Lupload_band:
 .byte 0xa5,upload_source
 ora #$4000
 sta $4302
 .byte 0xa5,upload_at
 lsr a
 clc
 .byte 0x69,0,0x50
 sta $2116
 .byte 0xa9,128,0
 sta $4305
 sep #$20
 lda #1
 sta $420b
 rep #$20
 .byte 0xa5,upload_source
 clc
 .byte 0x69,128,0
 .byte 0x85,upload_source
 .byte 0xa5,upload_at
 clc
 .byte 0x69,0,2
 .byte 0x85,upload_at
 .byte 0xc6,upload_band
 bne .Lupload_band
.Lupload_next:
 .byte 0xe6,upload_slot
 .byte 0xa5,upload_mask
 bne .Lupload_slot
 stz !cluster_upload
 sep #$30
 rts
.global native_vram
native_vram:
 rep #$20
 lda !transfer_dest
 sta $2116
 lda !transfer_source
 sta $4302
 lda !transfer_size
 sta $4305
 sep #$20
 lda !transfer_bank
 sta $4304
 lda #$80
 sta $2115
 lda #1
 sta $4300
 lda #$18
 sta $4301
 lda #1
 sta $420b
 rts
.global native_ui_text
native_ui_text:
 rep #$30
 lda !ui_source
 .byte 0x85,ui_ptr
 lda !ui_address
 sta $2181
 ldx !ui_count
 .byte 0xa0,0,0
 sep #$20
 lda #1
 sta $2183
1:
 .byte 0xb1,ui_ptr
 beq 2f
 sta $2180
 lda !ui_attribute+1
 sta $2180
 iny
 dex
 bne 1b
2:
 sep #$30
 rts
.global native_ui_fill
native_ui_fill:
 rep #$30
 lda !ui_address
 sta $2181
 ldx !ui_count
 sep #$20
 lda #1
 sta $2183
3:
 lda !ui_attribute
 sta $2180
 lda !ui_attribute+1
 sta $2180
 dex
 bne 3b
 sep #$30
 rts
