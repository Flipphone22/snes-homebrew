; Filter explosion candidates in native mode, preserving ascending actor
; callbacks and leaving damage, random numbers, gore and progression in C.
.section .text,"ax",@progbits
.global native_blast_enemies
native_blast_enemies:
 .byte 0x22
 .short .Lblast_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lblast_far:
 rep #$30
 sep #$20
 lda #1
 sta !pack_defer_split
 rep #$20
 .byte 0xa2,0,0
 .byte 0xa0,0,0
.Lblast_actor:
 lda !g+1745,x
 .byte 0x29,240,0
 beq .Lblast_one_body
 lda !blast_radius
 clc
 .byte 0x69,8,0
 sta !pack_blast_range
 bra .Lblast_body_test
.Lblast_one_body:
 lda !blast_radius
 sta !pack_blast_range
.Lblast_body_test:
 lda !g+1744,x
 .byte 0x29,255,0
 beq .Lblast_next
 lda !g+1740,x
 sec
 sbc !blast_x
 bpl .Lblast_dx
 eor #$ffff
 inc a
.Lblast_dx:
 cmp !pack_blast_range
 bcs .Lblast_next
 lda !g+1742,x
 sec
 sbc !blast_y
 bpl .Lblast_dy
 eor #$ffff
 inc a
.Lblast_dy:
 cmp !pack_blast_range
 bcs .Lblast_next
 tya
 sta !blast_index
 phx
 phy
 .byte 0x22
 .short .Lblast_hit-0x0b0000
 .byte 0x8b
 ply
 plx
.Lblast_next:
 txa
 clc
 .byte 0x69,11,0
 tax
 iny
 .byte 0xc0,96,0
 bcc .Lblast_actor
 sep #$30
 stz !pack_defer_split
 rtl

.section .bss,"aw",@nobits
blast_low_col: .zero 2
blast_high_col: .zero 2
blast_tile_width: .zero 2
blast_tile_rows: .zero 2
blast_tile_reach: .zero 2
.section .text,"ax",@progbits
.global native_blast_props
native_blast_props:
 .byte 0x22
 .short .Lprops_far-0x0b0000
 .byte 0x8b
 rts
.Lprops_callback:
 sep #$30
 jsr game_blast_prop
 rep #$30
 rtl
.section .render_helpers,"ax",@progbits
.Lprops_far:
 rep #$30
 lda !blast_radius
 clc
 .byte 0x69,15,0
 lsr a
 lsr a
 lsr a
 lsr a
 sta !blast_tile_reach
 lda !blast_x
 lsr a
 lsr a
 lsr a
 lsr a
 pha
 sec
 sbc !blast_tile_reach
 bpl .Lprops_low_x
 .byte 0xa9,0,0
.Lprops_low_x:
 sta !blast_low_col
 pla
 clc
 adc !blast_tile_reach
 .byte 0xc9,32,0
 bcc .Lprops_high_x
 .byte 0xa9,31,0
.Lprops_high_x:
 sec
 sbc !blast_low_col
 inc a
 sta !blast_tile_width
 lda !blast_y
 lsr a
 lsr a
 lsr a
 lsr a
 pha
 clc
 adc !blast_tile_reach
 .byte 0xc9,24,0
 bcc .Lprops_high_y
 .byte 0xa9,23,0
.Lprops_high_y:
 sta !blast_tile_rows
 pla
 sec
 sbc !blast_tile_reach
 bpl .Lprops_low_y
 .byte 0xa9,0,0
.Lprops_low_y:
 pha
 asl a
 asl a
 asl a
 asl a
 asl a
 clc
 adc !blast_low_col
 tay
 pla
 sta !blast_low_col
 lda !blast_tile_rows
 sec
 sbc !blast_low_col
 inc a
 sta !blast_tile_rows
.Lprops_row:
 ldx !blast_tile_width
.Lprops_cell:
 lda !g+36,y
 .byte 0x29,255,0
 .byte 0xc9,2,0
 beq .Lprops_hit
 .byte 0xc9,3,0
 beq .Lprops_hit
 .byte 0xc9,4,0
 beq .Lprops_hit
 .byte 0xc9,7,0
 bne .Lprops_next
.Lprops_hit:
 tya
 sta !blast_cell
 phx
 phy
 .byte 0x22
 .short .Lprops_callback
 .byte 0x80
 ply
 plx
.Lprops_next:
 iny
 dex
 bne .Lprops_cell
 dec !blast_tile_rows
 beq .Lprops_done
 tya
 clc
 .byte 0x69,32,0
 sec
 sbc !blast_tile_width
 tay
 bra .Lprops_row
.Lprops_done:
 sep #$30
 rtl

.section .render_helpers,"ax",@progbits
.Lblast_hit:
 lda !g+1745,x
 .byte 0x29,240,0
 beq .Lblast_hit_one
 tya
 sta !blast_index
 sep #$30
 .byte 0x22
 .short .Lblast_pack_callback
 .byte 0x80
 rep #$30
 rtl
.Lblast_hit_one:
 tya
 sta !hit_index
 lda !blast_damage
 .byte 0x29,255,0
 sta !hit_damage
 sep #$20
 lda !blast_owner
 sta !hit_owner
 lda #8
 sta !hit_power
 rep #$20
 lda !g+1740,x
 sec
 sbc !blast_x
 beq .Lblast_hit_dx
 .byte 0xa9,1,0
 bcs .Lblast_hit_dx
 .byte 0xa9,255,0
.Lblast_hit_dx:
 sep #$20
 sta !hit_dx
 rep #$20
 lda !g+1742,x
 sec
 sbc !blast_y
 beq .Lblast_hit_dy
 .byte 0xa9,1,0
 bcs .Lblast_hit_dy
 .byte 0xa9,255,0
.Lblast_hit_dy:
 sep #$20
 sta !hit_dy
 .byte 0x22
 .short native_damage_far-0x0b0000
 .byte 0x8b
 rep #$30
 rtl

.section .bss,"aw",@nobits
pack_blast_range: .zero 2
.section .text,"ax",@progbits
.Lblast_pack_callback:
 jsr game_pack_blast_impl
 rtl
