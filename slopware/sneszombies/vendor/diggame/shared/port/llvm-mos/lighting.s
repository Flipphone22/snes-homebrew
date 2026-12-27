; Native loops keep the BG2 mask outside the compiler's near-addressed RAM.
.section .text,"ax",@progbits
.global light_clear
light_clear:
    rep #$30
    .byte 0xa2,0xfe,0x07
    lda light_dark
    .byte 0x09,0x00,0x14
1:
    sta $7f5000,x
    dex
    dex
    bpl 1b
    ldx light_day_bytes
    beq 3f
    .byte 0xa9,0x00,0x14
2:
    dex
    dex
    sta $7f5000,x
    bne 2b
3:
    sep #$30
    rts

; Compose in bank $7F with a private direct page. Restore both registers
; before returning to C; NMI uses only absolute addressing and preserves DBR.
.global light_stamp
light_stamp:
    rep #$30
    phd
    .byte 0xa9
    .word light_scratch
    tcd
    lda light_width
    sta $00
    lda light_height
    sta $02
    lda light_src_skip
    sta $04
    lda light_dst_skip
    sta $06
    lda light_dark
    sta $08
    lda light_equal
    sta $0a
    ldx light_src
    ldy light_dst
    phb
    sep #$20
    lda #$7f
    pha
    plb
    rep #$20
4:
    lda $00
    sta $0c
5:
    .byte 0xb9,0x00,0x00 ; lda $0000,y (absolute, not direct page)
    .byte 0x29,0xff,0x03
    beq 12f             ; fully lit destination cannot get brighter
    sta $0e
    .byte 0xbd,0x00,0x00 ; lda $0000,x
    sta $10
    .byte 0x29,0xff,0x03
    cmp $08
    beq 12f
    cmp $0e
    bcc 13f
    bne 12f
    lda $0a
    beq 12f
13:
    lda $10
    .byte 0x99,0x00,0x00 ; sta $0000,y
12:
    inx
    inx
    iny
    iny
    dec $0c
    bne 5b
    txa
    clc
    adc $04
    tax
    tya
    clc
    adc $06
    tay
    dec $02
    bne 4b
    plb
    pld
    sep #$30
    rts

.global light_copy
light_copy:
    rep #$30
    ldx light_src
    ldy light_dst
14:
    lda light_width
    asl a
    dec a
    phb
    .byte 0x54,0x7f,0x7f ; mvn $7f,$7f: copy clipped player rows into dark mask
    plb
    txa
    clc
    adc light_src_skip
    tax
    tya
    clc
    adc light_dst_skip
    tay
    dec light_height
    bne 14b
    sep #$30
    rts

.global light_cache_save
light_cache_save:
    rep #$30
    phb
    .byte 0xa2,0x00,0x50 ; ldx #$5000
    .byte 0xa0,0x00,0x20 ; ldy #$2000
    .byte 0xa9,0xff,0x07 ; lda #2047
    .byte 0x54,0x7e,0x7f ; mvn $7f,$7e (destination bank is first operand byte)
    plb
    sep #$30
    rts

.global light_cache_load
light_cache_load:
    rep #$30
    phb
    .byte 0xa2,0x00,0x20
    .byte 0xa0,0x00,0x50
    .byte 0xa9,0xff,0x07
    .byte 0x54,0x7f,0x7e ; mvn $7e,$7f
    plb
    sep #$30
    rts

.global light_cache_shift
light_cache_shift:
    rep #$30
    phb
    ldx light_src
    ldy light_dst
    lda light_cache_bytes
    dec a
    .byte 0x54,0x7f,0x7e
    plb
    sep #$30
    rts

.global light_unpack
light_unpack:
    rep #$30
    ldx light_rom_offset
    .byte 0xa0,0x00,0x60
7:
    lda $0a8000,x
    inx
    .byte 0x29,0xff,0x00
    sta light_rank
    .byte 0x29,0x7f,0x00
    inc a
    sta light_columns
    lda light_rank
    .byte 0x29,0x80,0x00
    beq 10f
    lda $0a8000,x
    inx
    inx
    sta light_entry
8:
    phx
    tyx
    lda light_entry
    sta $7f0000,x
    plx
    iny
    iny
    dec light_columns
    bne 8b
    bra 11f
10:
    lda $0a8000,x
    inx
    inx
    phx
    tyx
    sta $7f0000,x
    plx
    iny
    iny
    dec light_columns
    bne 10b
11:
    cpy light_end
    bne 7b
    sep #$30
    rts
.section .bss,"aw",@nobits
light_columns: .space 2
light_entry: .space 2
light_rank: .space 2

; A page-aligned private direct page keeps inner-loop scratch accesses cheap.
.p2align 8
light_scratch: .space 18
