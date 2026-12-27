.include "meta.inc"
.section .entry,"ax",@progbits
.global multicart_reset,multicart_nmi
multicart_reset:
 .byte 0x5c
 .short collection_start-0x0f0000
 .byte 0x8f
multicart_nmi:
 ; Launch selects a permanent 24-bit target in reserved low WRAM. Dispatch
 ; without touching A, P, DBR or the stack on every gameplay interrupt.
 .byte 0xdc,0x0a,0x1d
.section .boot,"ax",@progbits
.global collection_start,dig_code_ready
collection_start:
 sei
 clc
 xce
 cld
 rep #$30
 .byte 0xa9,0xff,0x1f
 tcs
 .byte 0xa9,0,0
 tcd
 sep #$20
 pha
 plb
 stz $4200
 stz $420c
 stz $1d00
 stz $1d01
 stz $1d04
 stz $1d02
 stz $1d03
 lda #$80
 sta $2100
 lda #1
 sta $420d
 ; Reset video registers before displaying the shared 2bpp font.
 .byte 0xa2,1,0
.Lppu_clear:
 stz $2100,x
 inx
 .byte 0xe0,0x34,0
 bcc .Lppu_clear
 lda #9
 sta $2105
 lda #$68
 sta $2109
 lda #7
 sta $210c
 lda #$80
 sta $2115
 rep #$20
 .byte 0xa9,0,0x70
 sta $2116
 .byte 0xa9,1,0x18
 sta $4300
 .byte 0xa9,0,0xb8
 sta $4302
 .byte 0xa9,0,0x20
 sta $4305
 sep #$20
 lda #1
 sta $4304
 sta $420b
 stz $2121
 rep #$20
 .byte 0xa9,0,0x22
 sta $4300
 .byte 0xa9,0,0xd8
 sta $4302
 .byte 0xa9,0,2
 sta $4305
 sep #$20
 lda #1
 sta $420b
 rep #$20
 .byte 0xa9,0,0x68
 sta $2116
 .byte 0xa9,0x7f,0x30
 .byte 0xa2,0,4
.Lmap_clear:
 sta $2118
 dex
 bne .Lmap_clear
 ; Four static lines and the movable selection marker.
 .byte 0xa9,0xc8,0x68
 sta $2116
 .byte 0xa9
 .short menu_title-0x0f0000
 sta $f0
 sep #$20
 lda #$8f
 sta $f2
 .byte 0x20
 .short print_text-0x0f0000
 rep #$20
 .byte 0xa9,0x88,0x69
 sta $2116
 .byte 0xa9
 .short menu_zombies-0x0f0000
 sta $f0
 sep #$20
 .byte 0x20
 .short print_text-0x0f0000
 rep #$20
 .byte 0xa9,0xe8,0x69
 sta $2116
 .byte 0xa9
 .short menu_diggy-0x0f0000
 sta $f0
 sep #$20
 .byte 0x20
 .short print_text-0x0f0000
 rep #$20
 .byte 0xa9,0xc7,0x6a
 sta $2116
 .byte 0xa9
 .short menu_footer-0x0f0000
 sta $f0
 sep #$20
 .byte 0x20
 .short print_text-0x0f0000
 .byte 0x20
 .short draw_cursor-0x0f0000
 stz $2111
 stz $2111
 lda #$ff
 sta $2112
 sta $2112
 lda #4
 sta $212c
 lda #1
 sta $4200
 lda #15
 sta $2100
.Lmenu_active:
 lda $4212
 bmi .Lmenu_active
.Lmenu_vblank:
 lda $4212
 bpl .Lmenu_vblank
.Lmenu_joy:
 lda $4212
 and #1
 bne .Lmenu_joy
 rep #$20
 lda $4218
 sta $1d06
 lda $1d02
 eor #$ffff
 and $1d06
 sta $1d08
 lda $1d06
 sta $1d02
 lda $1d08
 .byte 0x29,0,0x0c
 beq .Lmenu_confirm
 sep #$20
 lda $1d00
 eor #1
 sta $1d00
 .byte 0x20
 .short draw_cursor-0x0f0000
 rep #$20
.Lmenu_confirm:
 lda $1d08
 .byte 0x29,0x80,0x10
 beq .Lmenu_continue
 sep #$20
 lda $1d00
 beq .Llaunch_zombies
 rep #$20
 .byte 0xa9
 .short DIG_NMI
 sta $1d0a
 sep #$20
 lda #$7e
 sta $1d0c
 lda #2
 sta $1d01
 .byte 0x20
 .short unpack_diggy-0x0f0000
 dig_code_ready:
 .byte 0x5c
 .short DIG_ENTRY
 .byte 0x7e
.Llaunch_zombies:
 rep #$20
 .byte 0xa9
 .short ZOMBIE_NMI
 sta $1d0a
 sep #$20
 stz $1d0c
 lda #1
 sta $1d01
 stz $1d04
 .byte 0x5c
 .short ZOMBIE_ENTRY
 .byte 0
.Lmenu_continue:
 sep #$20
 .byte 0x4c
 .short .Lmenu_active-0x0f0000
print_text:
 .byte 0xa0,0,0
.Lprint:
 .byte 0xb7,0xf0
 beq .Lprint_done
 sta $2118
 lda #$30
 sta $2119
 iny
 bra .Lprint
.Lprint_done:
 rts
draw_cursor:
 rep #$20
 .byte 0xa9,0x86,0x69
 sta $2116
 sep #$20
 lda $1d00
 beq .Lcursor_z
 lda #32
 bra .Lcursor_first
.Lcursor_z:
 lda #62
.Lcursor_first:
 sta $2118
 lda #$30
 sta $2119
 rep #$20
 .byte 0xa9,0xe6,0x69
 sta $2116
 sep #$20
 lda $1d00
 beq .Lcursor_blank
 lda #62
 bra .Lcursor_second
.Lcursor_blank:
 lda #32
.Lcursor_second:
 sta $2118
 lda #$30
 sta $2119
 rts
unpack_diggy:
 rep #$20
 .byte 0xa9
 .short DIG_HUFF_OFFSET
 sta $f0
 .byte 0xa9
 .short DIG_LZ_BYTES
 sta $f9
 sep #$20
 lda #DIG_HUFF_BANK
 sta $f2
 .byte 0x20
 .short prepare_huffman-0x0f0000
 .byte 0x20
 .short huffman_decode-0x0f0000
 rep #$20
 .byte 0xa9
 .short DIG_CODE_BYTES
 sta $f9
 .byte 0xa9
 .short DIG_ENTRY
 sta $f3
 sep #$20
 .byte 0x20
 .short prepare_lzss-0x0f0000
 .byte 0x20
 .short lzss_decode-0x0f0000
 ; JMP (table,X) reads its table from the program bank, while ordinary
 ; constants use DBR=0. Mirror the same immutable bytes for both paths.
 rep #$20
 .byte 0xa9
 .short DIG_CONST_OFFSET
 sta $2181
 .byte 0xa9,0,0x80
 sta $4300
 .byte 0xa9
 .short DIG_CONST_OFFSET
 sta $4302
 .byte 0xa9
 .short DIG_CONST_BYTES
 sta $4305
 sep #$20
 stz $2183
 stz $4304
 lda #1
 sta $420b
 rts
prepare_huffman:
 rep #$20
 .byte 0xa9,0,0x60
 sta $f3
 .byte 0xa9
 .short TREE_OFFSET
 sta $f6
 sep #$20
 lda #$7f
 sta $f5
 lda #TREE_BANK
 sta $f8
 stz $fb
 rts
prepare_lzss:
 rep #$20
 .byte 0xa9,0,0x60
 sta $f0
 sep #$20
 lda #$7f
 sta $f2
 lda #$7e
 sta $f5
 stz $fc
 rts
read_source:
 .byte 0xa7,0xf0
 pha
 inc $f0
 bne .Lsource_done
 inc $f1
 bne .Lsource_done
 lda $f2
 cmp #DIG_HUFF_BANK
 bne .Lsource_next_bank
 lda #<DIG_HUFF_TAIL_OFFSET
 sta $f0
 lda #>DIG_HUFF_TAIL_OFFSET
 sta $f1
 lda #DIG_HUFF_TAIL_BANK
 sta $f2
 bra .Lsource_done
.Lsource_next_bank:
 lda #$80
 sta $f1
 inc $f2
.Lsource_done:
 pla
 rts
write_output:
 .byte 0x87,0xf3
 inc $f3
 bne .Loutput_done
 inc $f4
 bne .Loutput_done
 inc $f5
.Loutput_done:
 rts
huffman_decode:
 rep #$20
.Lhuffman_symbol:
 lda $f9
 beq .Lhuffman_done
 .byte 0xa0,0,0
.Lhuffman_bit:
 sep #$20
 lda $fb
 bne .Lhuffman_have
 .byte 0x20
 .short read_source-0x0f0000
 sta $fc
 lda #$80
 sta $fb
.Lhuffman_have:
 lda $fc
 and $fb
 beq .Lhuffman_zero
 lsr $fb
 iny
 iny
 bra .Lhuffman_child
.Lhuffman_zero:
 lsr $fb
.Lhuffman_child:
 rep #$20
 .byte 0xb7,0xf6
 bmi .Lhuffman_leaf
 asl a
 asl a
 tay
 bra .Lhuffman_bit
.Lhuffman_leaf:
 sep #$20
 .byte 0x20
 .short write_output-0x0f0000
 rep #$20
 dec $f9
 bra .Lhuffman_symbol
.Lhuffman_done:
 sep #$20
 rts
lzss_decode:
.Llz_token:
 rep #$20
 lda $f9
 bne .Llz_live
 sep #$20
 rts
.Llz_live:
 sep #$20
 lda $fc
 bne .Llz_flags
 .byte 0x20
 .short read_source-0x0f0000
 sta $fb
 lda #8
 sta $fc
.Llz_flags:
 lsr $fb
 bcc .Llz_match
 .byte 0x20
 .short read_source-0x0f0000
 .byte 0x20
 .short write_output-0x0f0000
 rep #$20
 dec $f9
 sep #$20
 bra .Llz_next
.Llz_match:
 .byte 0x20
 .short read_source-0x0f0000
 sta $fd
 .byte 0x20
 .short read_source-0x0f0000
 pha
 and #15
 sta $fe
 rep #$20
 lda $f3
 sec
 sbc $fd
 dec a
 sta $f6
 sep #$20
 lda $f5
 sta $f8
 pla
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 adc #3
 sta $ff
.Llz_copy:
 .byte 0xa7,0xf6
 .byte 0x20
 .short write_output-0x0f0000
 inc $f6
 bne .Llz_back_ready
 inc $f7
.Llz_back_ready:
 rep #$20
 dec $f9
 sep #$20
 dec $ff
 bne .Llz_copy
.Llz_next:
 dec $fc
 .byte 0x4c
 .short .Llz_token-0x0f0000
menu_title: .asciz "SNES COLLECTION"
menu_zombies: .asciz "SNES ZOMBIES"
menu_diggy: .asciz "SNES DIGGY GAME"
menu_footer: .asciz "UP/DOWN  A/START"
