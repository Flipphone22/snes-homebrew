; Native-mode NMI, adapted from SNES Celeste. No C calls or imaginary-register
; changes: safe at every interrupted instruction, including 16-bit operations
; and the lighting block moves, which temporarily select a different DBR.
.section .text,"ax",@progbits
.global NMI
NMI:
    rep #$30
    pha
    phx
    phy
    phb
    sep #$20
    lda #0
    pha
    plb
    lda $4210
    rep #$20
    lda frame_count
    inc a
    sta frame_count
    plb
    ply
    plx
    pla
    rti
.global IRQ
IRQ:
    rti

; Bulk clearing in native 16-bit mode. LLVM-MOS calls with M=X=1; restore
; those widths on return. No imaginary registers, DBR or direct page changes.
.global clear_ui
clear_ui:
    lda ui_full_upload
    beq clear_hud
    rep #$30
    .byte 0xa2,0xfe,0x07 ; ldx #2046
    .byte 0xa9,0,0       ; lda #0
1:
    sta ui_map,x
    dex
    dex
    bpl 1b
    sep #$30
    rts

; Normal gameplay only displays rows 0..2, 7 and 24..27. Menu transitions
; still clear the entire map, so no hidden menu tiles can survive reopening.
clear_hud:
    rep #$30
    .byte 0xa9,0,0       ; lda #0
    .byte 0xa2,0xbe,0x00 ; ldx #190
6:
    sta ui_map,x
    dex
    dex
    bpl 6b
    .byte 0xa2,0x3e,0x00 ; ldx #62
7:
    sta ui_map+448,x
    dex
    dex
    bpl 7b
    .byte 0xa2,0xfe,0x00 ; ldx #254
8:
    sta ui_map+1536,x
    dex
    dex
    bpl 8b
    sep #$30
    rts

; Fill a UI rectangle using native word stores. Inputs are byte offset,
; width in tiles and height in rows; height is consumed. No DBR/DP changes.
.global fill_ui_panel
fill_ui_panel:
    rep #$30
    ldx ui_panel_at
4:
    phx
    ldy ui_panel_width
    .byte 0xa9,0x7f,0x30 ; lda #$307f (opaque panel tile)
5:
    sta ui_map,x
    inx
    inx
    dey
    bne 5b
    plx
    txa
    clc
    .byte 0x69,0x40,0x00 ; adc #64 (next tilemap row)
    tax
    dec ui_panel_height
    bne 4b
    sep #$30
    rts

; Stream one 16x16-cell viewport from the WRAM port. 256 sequential reads,
; avoiding three WRAM address writes for every cell in the lighting pass.
.global read_view
read_view:
    lda view_index
    sta $2181
    lda view_index+1
    sta $2182
    lda #1
    sta $2183
    ldx #0
2:
    lda $2180
    sta view_tiles,x
    inx
    bne 2b
    rts

; Expand 256 metatiles to a 32x32 hardware tilemap in the vertical ring.
; This hot loop uses the SNES CPU's native index and accumulator widths.
.global draw_view
draw_view:
    rep #$30
    lda view_index
    .byte 0x29,0xf0,0x00 ; and #$00f0
    asl a
    asl a
    asl a
    tax
    .byte 0xa0,0,0       ; ldy #0
9:
    phx
    tya
    lsr a
    lsr a
    lsr a
    tax
    lda view_regions,x
    sta view_region_offset
    plx
3:
    phx
    lda view_tiles,y
    .byte 0x29,0xff,0x00
    asl a
    clc
    adc view_region_offset
    tax
    ; Four world-ID lookup tables include their local ore/boulder backings.
    .byte 0xbf,0x00,0xd3,0x02 ; lda $028200,x (24-bit operand)
    plx
    sta bg_map,x
    inc a
    sta bg_map+2,x
    inc a
    sta bg_map+64,x
    inc a
    sta bg_map+66,x
    inx
    inx
    inx
    inx
    iny
    tya
    .byte 0x29,0x0f,0x00
    bne 3b
    txa
    clc
    .byte 0x69,0x40,0x00
    .byte 0x29,0xff,0x07
    tax
    .byte 0xc0,0,1       ; cpy #256
    bne 9b
    sep #$30
    rts
