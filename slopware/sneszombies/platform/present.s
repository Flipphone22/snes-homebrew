; NMI owns DMA channel 7. No C registers, direct-page scratch, WRAM ports,
; hardware multiply/divide registers or channel-0 setup are touched here.
.section .bss,"aw",@nobits
nmi_rows: .zero 2
nmi_textures: .zero 2
nmi_slot: .zero 2
nmi_dest: .zero 2
nmi_source: .zero 2
nmi_bands: .zero 2
nmi_high: .zero 2
.section .render_helpers,"ax",@progbits
.global native_async_upload
native_async_upload:
 rep #$30
 lda !async_pending
 .byte 0x29,255,0
 bne .Lasync_work
 rtl
.Lasync_work:
 .byte 0xa9,8,0
 sta !nmi_rows
 .byte 0xa9,2,0
 sta !nmi_textures
 lda !async_hud
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bne .Lasync_limits_ready
 .byte 0xa9,6,0
 sta !nmi_rows
 .byte 0xa9,1,0
 sta !nmi_textures
.Lasync_limits_ready:
 .byte 0xa9,1,24
 sta $4370
 sep #$20
 lda #127
 sta $4374
 lda #128
 sta $2115
 rep #$20
 .byte 0xa2,0,0
 .byte 0xa0,1,0
.Lasync_row:
 tya
 and !async_bg_remaining
 beq .Lasync_nextrow
 stx $4372
 txa
 lsr a
 clc
 .byte 0x69,0,96
 sta $2116
 .byte 0xa9,128,0
 sta $4375
 sep #$20
 lda #128
 sta $420b
 rep #$20
 txa
 clc
 .byte 0x69,0,8
 sta $4372
 txa
 lsr a
 clc
 .byte 0x69,0,100
 sta $2116
 .byte 0xa9,128,0
 sta $4375
 sep #$20
 lda #128
 sta $420b
 rep #$20
 tya
 eor #$ffff
 and !async_bg_remaining
 sta !async_bg_remaining
 dec !nmi_rows
 beq .Lasync_rowsdone
.Lasync_nextrow:
 txa
 clc
 .byte 0x69,128,0
 tax
 tya
 asl a
 tay
 bne .Lasync_row
.Lasync_rowsdone:
 stz !nmi_slot
 .byte 0xa0,1,0
.Lasync_cluster:
 tya
 and !async_clusters_remaining
 bne .Lasync_cluster_work
 .byte 0x4c
 .short .Lasync_nextcluster-0x0b0000
.Lasync_cluster_work:
 lda !nmi_slot
 .byte 0x29,4,0
 xba
 asl a
 sta !nmi_high
 lda !nmi_slot
 .byte 0x29,3,0
 xba
 lsr a
 ora !nmi_high
 sta !nmi_dest
 lda !nmi_slot
 .byte 0x29,8,0
 xba
 asl a
 ora !nmi_dest
 sta !nmi_dest
 lda !nmi_slot
 xba
 asl a
 sta !nmi_source
 .byte 0xa9,4,0
 sta !nmi_bands
.Lasync_band:
 lda !nmi_source
 .byte 0x09,0,64
 sta $4372
 lda !nmi_dest
 lsr a
 clc
 .byte 0x69,0,80
 sta $2116
 .byte 0xa9,128,0
 sta $4375
 sep #$20
 lda #128
 sta $420b
 rep #$20
 lda !nmi_source
 clc
 .byte 0x69,128,0
 sta !nmi_source
 lda !nmi_dest
 clc
 .byte 0x69,0,2
 sta !nmi_dest
 dec !nmi_bands
 bne .Lasync_band
 tya
 eor #$ffff
 and !async_clusters_remaining
 sta !async_clusters_remaining
 dec !nmi_textures
 beq .Lasync_texturesdone
.Lasync_nextcluster:
 inc !nmi_slot
 tya
 asl a
 tay
 beq .Lasync_texturesdone
 .byte 0x4c
 .short .Lasync_cluster-0x0b0000
.Lasync_texturesdone:
 lda !async_bg_remaining
 ora !async_clusters_remaining
 beq .Lasync_finish
 rep #$30
 rtl
.Lasync_finish:
 lda !async_hud
 .byte 0x29,255,0
 beq .Lasync_oam
 .byte 0xc9,2,0
 bne .Lasync_partial_hud
 .byte 0xa9,0,104
 sta $2116
 .byte 0xa9,0,16
 sta $4372
 .byte 0xa9,0,8
 sta $4375
 sep #$20
 lda #128
 sta $420b
 rep #$20
 bra .Lasync_oam
.Lasync_partial_hud:
 .byte 0xa9,0,104
 sta $2116
 .byte 0xa9,0,16
 sta $4372
 .byte 0xa9,0,1
 sta $4375
 sep #$20
 lda #128
 sta $420b
 rep #$20
 .byte 0xa9,64,107
 sta $2116
 .byte 0xa9,128,22
 sta $4372
 .byte 0xa9,128,0
 sta $4375
 sep #$20
 lda #128
 sta $420b
 rep #$20
.Lasync_oam:
 .byte 0xa9,0,0
 sta $2102
 .byte 0xa9,0,4
 sta $4370
 .byte 0xa9
 .short oam
 sta $4372
 .byte 0xa9,32,2
 sta $4375
 sep #$20
 stz $4374
 lda #128
 sta $420b
 stz $212d
 stz $2130
 stz $2131
 rep #$20
 lda !async_camera_x
 sta !display_camera_x
 sep #$20
 sta $210d
 xba
 sta $210d
 rep #$20
 lda !async_camera_y
 sta !display_camera_y
 sec
 .byte 0xe9,33,0
 sep #$20
 sta $210e
 xba
 sta $210e
 lda #15
 sta $2100
 stz !async_pending
 rep #$30
 inc !presented_frames
 rtl
