; Native planar composition. All DBR and width changes are restored on return.
.section .text,"ax",@progbits
.global oam_hide
oam_hide:
 .byte 0x22
 .short .Lhide_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lhide_far:
 rep #$30
 .byte 0xa2,0xfc,1
 .byte 0xa9,0,0xf0
.Lhide:
 sta !oam-0,x
 sta !oam-4,x
 sta !oam-8,x
 sta !oam-12,x
 sta !oam-16,x
 sta !oam-20,x
 sta !oam-24,x
 sta !oam-28,x
 sta !oam-32,x
 sta !oam-36,x
 sta !oam-40,x
 sta !oam-44,x
 sta !oam-48,x
 sta !oam-52,x
 sta !oam-56,x
 sta !oam-60,x
 txa
 sec
 .byte 0xe9,64,0
 tax
 bmi .Lhide_done
 .byte 0xa9,0,0xf0
 bra .Lhide
.Lhide_done:
 .byte 0xa9,0,0
 sta !oam+512
 sta !oam+514
 sta !oam+516
 sta !oam+518
 sta !oam+520
 sta !oam+522
 sta !oam+524
 sta !oam+526
 sta !oam+528
 sta !oam+530
 sta !oam+532
 sta !oam+534
 sta !oam+536
 sta !oam+538
 sta !oam+540
 sta !oam+542
 sta !scanline_tiles+0
 sta !scanline_tiles+2
 sta !scanline_tiles+4
 sta !scanline_tiles+6
 sta !scanline_tiles+8
 sta !scanline_tiles+10
 sta !scanline_tiles+12
 sta !scanline_tiles+14
 sta !scanline_tiles+16
 sta !scanline_tiles+18
 sta !scanline_tiles+20
 sta !scanline_tiles+22
 sta !scanline_tiles+24
 sta !scanline_tiles+26
 sep #$30
 rtl

.section .text,"ax",@progbits
.global sprite_budget
sprite_budget:
 ldx !budget_top
.Lcheckbudget:
 lda !scanline_tiles,x
 clc
 adc !budget_cost
 cmp #33
 bcs .Lbudgetfull
 inx
 cpx !budget_bottom
 bcc .Lcheckbudget
 ldx !budget_top
.Lreserve:
 lda !scanline_tiles,x
 clc
 adc !budget_cost
 sta !scanline_tiles,x
 inx
 cpx !budget_bottom
 bcc .Lreserve
 lda #1
 rts
.Lbudgetfull:
 lda #0
 rts

.global draw_map_row
draw_map_row:
 rep #$30
 ldx !row_at
 .byte 0xa0,0,0
1:
 lda !render_row,y
 .byte 0x29,0xff,0
 asl a
 .byte 0xc9,0x10,0
 bcc 2f
 clc
 .byte 0x69,0x30,0 ; terrain y=32 starts at tile 64, not tile 32
2:
 ora !row_pal
 .byte 0x9f,0,0,0x7f
 inc a
 .byte 0x9f,2,0,0x7f
 clc
 .byte 0x69,0x0f,0
 .byte 0x9f,0x40,0,0x7f
 inc a
 .byte 0x9f,0x42,0,0x7f
 inx
 inx
 inx
 inx
 iny
 .byte 0xc0,0x10,0
 bne 3f
 txa
 clc
 .byte 0x69,0xc0,7
 tax
3:
 .byte 0xc0,0x20,0
 bne 1b
 sep #$30
 rts

.global ui_clear
ui_clear:
 rep #$30
 .byte 0xa2,0xfe,7
 .byte 0xa9,0,0
4:
 .byte 0x9f,0,0x10,0x7f
 dex
 dex
 bpl 4b
 sep #$30
 rts

.section .rodata,"a",@progbits
cluster_zero: .byte 0
.section .text,"ax",@progbits
.global cluster_clear
cluster_clear:
 ; A contiguous 512-byte cache slot can be cleared by fixed-source DMA.
 ; Source is ROM, destination is far WRAM; this is safe during active video.
 rep #$20
 lda !compose_dest
 clc
 .byte 0x69,0,0x40
 sta $2181
 sep #$20
 lda #1
 sta $2183
 rep #$20
 .byte 0xa9,8,0x80
 sta $4300
 .byte 0xa9
 .short cluster_zero
 sta $4302
 .byte 0xa9,0,2
 sta $4305
 sep #$20
 stz $4304
 lda #1
 sta $420b
 sep #$30
 rts

; Dispatch compiled sprites without touching C's imaginary registers.
.section .zp.bss,"aw",@nobits
stamp_target: .zero 2
.section .text,"ax",@progbits
.global cluster_blit
cluster_blit:
 rep #$30
 lda !compose_at
 .byte 0x29,14,0
 lsr a
 .byte 0x85,stamp_target
 lda !compose_src
 asl a
 asl a
 asl a
 .byte 0x05,stamp_target
 tax
 ldy !compose_at
 phb
 sep #$20
 lda #$7f
 pha
 plb
 rep #$20
 .byte 0x22
 .short .Lstamp_dispatch
 .byte 0x80
 plb
 sep #$30
 rts
.Lstamp_dispatch:
 ; Synthetic RTL enters the selected FastROM routine; its RTL returns to
 ; cluster_blit using the real JSL return frame already on the native stack.
 txa
 asl a
 tax
 .byte 0xbf,0,0x80,0x85
 .byte 0x85,stamp_target
 txa
 lsr a
 tax
 sep #$20
 .byte 0xbf,0,0x82,0x85
 pha
 rep #$20
 .byte 0xa5,stamp_target
 pha
 rtl
