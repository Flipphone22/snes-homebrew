; Expand world tiles directly, caching visible metatile IDs in far WRAM.
; Only changed 16-pixel rows are uploaded. Cache is indexed by ring-buffer row.
.section .zp.bss,"aw",@nobits
map_tile: .zero 2
map_col: .zero 2
map_row: .zero 2
map_left: .zero 2
map_blood: .zero 2
map_blood2: .zero 2
map_blood3: .zero 2
map_density: .zero 2
map_cache: .zero 2
map_changed: .zero 2
.section .rodata,"a",@progbits
map_row_bits: .short 1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768
terrain_bases: .short 0,2,4,6,8,10,12,14,64,66,68,70,72,74,76,78,128,130,132,134
blood_tiles: .byte 8,10,11,12,13,14,15,16
.section .text,"ax",@progbits
.global native_world
.global native_room_preview
native_room_preview:
 rep #$30
 .byte 0xa2,254,7
 .byte 0xa9,160,0
 ora !row_pal
.Lpreviewclear:
 .byte 0x9f,0,0,0x7f
 dex
 dex
 bpl .Lpreviewclear
 .byte 0xa2,0,0
 .byte 0xa0,128,0
.Lpreview:
 lda !g+36,x
 .byte 0x29,255,0
 clc
 .byte 0x69,160,0
 ora !row_pal
 phx
 tyx
 .byte 0x9f,0,0,0x7f
 plx
 iny
 iny
 inx
 .byte 0xe0,0,3
 bcc .Lpreview
 ; Preview pixels replace the expanded terrain ring. Invalidate its IDs
 ; as well as its row tags before the next gameplay expansion.
 jsr native_world_reset
 sep #$30
 rts
native_world:
 rep #$30
 lda !world_first
 .byte 0x29,0xff,0
 .byte 0x85,map_row
 asl a
 asl a
 asl a
 asl a
 asl a
 tax
 asl a
 asl a
 .byte 0x29,0xff,7
 sta !row_at
 ; Opaque gameplay exposes 176 pixels: at most twelve metatile rows.
 ; Translucent menus retain the full ring so their backing stays intact.
 lda !g+20
 .byte 0x29,253,0
 dec a
 bne .Lworld_fullring
 .byte 0xa9,12,0
 bra .Lworld_rowcount
.Lworld_fullring:
 .byte 0xa9,16,0
.Lworld_rowcount:
 .byte 0x85,map_left
.Lrow:
 phx
 lda !row_at
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 .byte 0x85,map_density
 tax
 lda !world_force
 .byte 0x29,255,0
 bne .Lrowwanted
 .byte 0xbf,0x40,0x2a,0x7f
 .byte 0x29,255,0
 .byte 0xc5,map_row
 bne .Lrowwanted
 .byte 0xa6,map_row
 .byte 0xbf,0,0x2a,0x7f
 .byte 0x29,255,0
 bne .Lrowwanted
 plx
 txa
 clc
 .byte 0x69,32,0
 tax
 jmp .Lnextrow
.Lrowwanted:
 .byte 0xa6,map_density
 .byte 0xa5,map_row
 sep #$20
 .byte 0x9f,0x40,0x2a,0x7f
 rep #$20
 .byte 0xa6,map_row
 sep #$20
 lda #0
 .byte 0x9f,0,0x2a,0x7f
 rep #$20
 plx
 ldy !row_at
 tya
 lsr a
 lsr a
 .byte 0x85,map_cache
 .byte 0x64,map_col
 .byte 0x64,map_changed
.Lcell:
 .byte 0xe0,0,3
 bcc .Linside
 .byte 0xa9,1,0
 .byte 0x85,map_tile
 jmp .Lcache
.Linside:
 .byte 0xa5,map_col
 .byte 0x29,7,0
 bne .Lbloodready
 phx
 txa
 lsr a
 lsr a
 lsr a
 tax
 lda !g+1572,x
 .byte 0x29,0xff,0
 .byte 0x85,map_blood
 lda !g+3594,x
 .byte 0x29,255,0
 .byte 0x85,map_blood2
 lda !g+3690,x
 .byte 0x29,255,0
 .byte 0x85,map_blood3
 plx
.Lbloodready:
 lda !g+36,x
 .byte 0x29,0xff,0
 .byte 0xc9,7,0
 bne .Ltype
 .byte 0xa9,9,0
.Ltype:
 .byte 0xc9,3,0
 bne .Lwall_ready
 lda !g+804,x
 .byte 0x29,127,0
 .byte 0xc9,13,0
 bcs .Lwall_fresh
 .byte 0xc9,9,0
 bcs .Lwall_light
 .byte 0xc9,5,0
 bcs .Lwall_medium
 .byte 0xa9,19,0
 bra .Lwall_ready
.Lwall_medium:
 .byte 0xa9,18,0
 bra .Lwall_ready
.Lwall_light:
 .byte 0xa9,17,0
 bra .Lwall_ready
.Lwall_fresh:
 .byte 0xa9,3,0
.Lwall_ready:
 .byte 0x85,map_tile
 .byte 0xa9,0,0
 .byte 0x46,map_blood3
 rol a
 .byte 0x46,map_blood2
 rol a
 asl a
 .byte 0x85,map_density
 .byte 0x46,map_blood
 bcc .Lportal
 .byte 0xa5,map_tile
 bne .Lportal
 phx
 .byte 0xa5,map_col
 .byte 0x45,map_row
 .byte 0x29,1,0
 .byte 0x05,map_density
 tax
 lda !blood_tiles,x
 .byte 0x29,255,0
 plx
 .byte 0x85,map_tile
.Lportal:
 .byte 0xa5,map_tile
 beq .Lfloor
 .byte 0xc9,8,0
 beq .Lfloor
 .byte 0xc9,10,0
 bcc .Lcache
 .byte 0xc9,17,0
 bcs .Lcache
.Lfloor:
 .byte 0xa5,map_row
 beq .Ltopgate
 .byte 0xc9,23,0
 beq .Ltopgate
 .byte 0xc9,11,0
 beq .Lsidegate
 .byte 0xc9,12,0
 bne .Lcache
.Lsidegate:
 .byte 0xa5,map_col
 beq .Lgate
 .byte 0xc9,31,0
 beq .Lgate
 bra .Lcache
.Ltopgate:
 .byte 0xa5,map_col
 .byte 0xc9,15,0
 beq .Lgate
 .byte 0xc9,16,0
 bne .Lcache
.Lgate:
 .byte 0xa9,7,0
 .byte 0x85,map_tile
.Lcache:
 phx
 .byte 0xa6,map_cache
 lda !world_force
 .byte 0x29,0xff,0
 bne .Lchanged
 .byte 0xbf,0,0x28,0x7f
 .byte 0x29,0xff,0
 .byte 0xc5,map_tile
 bne .Lchanged
 plx
 bra .Ladvance
.Lchanged:
 .byte 0xa5,map_tile
 sep #$20
 .byte 0x9f,0,0x28,0x7f
 rep #$20
 plx
 .byte 0xe6,map_changed
 .byte 0xa5,map_tile
 phx
 asl a
 tax
 lda !terrain_bases,x
 ora !row_pal
 ; Y is the background byte offset, X is the world cell. Preserve X.
 tyx
 .byte 0x9f,0,0,0x7f
 inc a
 .byte 0x9f,2,0,0x7f
 clc
 .byte 0x69,15,0
 .byte 0x9f,0x40,0,0x7f
 inc a
 .byte 0x9f,0x42,0,0x7f
 plx
.Ladvance:
 inx
 .byte 0xe6,map_cache
 iny
 iny
 iny
 iny
 .byte 0xe6,map_col
 .byte 0xa5,map_col
 .byte 0xc9,16,0
 bne .Lcolend
 tya
 clc
 .byte 0x69,0xc0,7
 tay
.Lcolend:
 .byte 0xa5,map_col
 .byte 0xc9,32,0
 beq .Lrowend
 jmp .Lcell
.Lrowend:
 .byte 0xa5,map_changed
 beq .Lnextrow
 lda !row_at
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 tay
 lda !map_row_bits,y
 ora !bg_rows
 sta !bg_rows
.Lnextrow:
 lda !row_at
 clc
 .byte 0x69,128,0
 .byte 0x29,0xff,7
 sta !row_at
 .byte 0xe6,map_row
 .byte 0xc6,map_left
 beq .Ldone
 jmp .Lrow
.Ldone:
 sep #$30
 rts

.global native_world_dirty
native_world_dirty:
 rep #$30
 lda !world_cell
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 tax
 sep #$20
 lda #1
 .byte 0x9f,0,0x2a,0x7f
 sep #$30
 rts
.global native_world_reset
native_world_reset:
 rep #$30
 .byte 0xa2,254,1
 .byte 0xa9,255,255
.Lworld_cache_clear:
 .byte 0x9f,0,0x28,0x7f
 dex
 dex
 bpl .Lworld_cache_clear
 .byte 0xa2,30,0
 .byte 0xa9,1,1
.Lworldflags:
 .byte 0x9f,0,0x2a,0x7f
 dex
 dex
 bpl .Lworldflags
 .byte 0xa2,14,0
 .byte 0xa9,255,255
.Lworldtags:
 .byte 0x9f,0x40,0x2a,0x7f
 dex
 dex
 bpl .Lworldtags
 sep #$30
 rts
