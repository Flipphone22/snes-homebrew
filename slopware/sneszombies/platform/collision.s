; Exact four-corner collision through revisioned 3x3 occupancy masks. Solid
; terrain changes invalidate masks; each queried cell is rebuilt only once.
.section .zp.bss,"aw",@nobits
cc_cell: .zero 2
cc_mask: .zero 2
cc_offset: .zero 2
cc_count: .zero 2
cc_props: .zero 2
cc_stone: .zero 2
cc_neighbor: .zero 2
.global collision_open
collision_open: .zero 2
.section .rodata,"a",@progbits
cc_neighbors: .short -33,-32,-31,-1,0,1,31,32,33
.section .text,"ax",@progbits
.global native_fits
native_fits:
 rep #$30
 lda !pack_motion_mask
 .byte 0x29,255,0
 beq .Lcc_one
 .byte 0xc9,15,0
 beq .Lcc_full_pack
 sep #$30
 jmp game_pack_terrain_impl
.Lcc_full_pack:
 lda !collision_x
 .byte 0xc9,12,0
 bcc .Lcc_pack_blocked
 .byte 0xc9,244,1
 bcs .Lcc_pack_blocked
 lda !collision_y
 .byte 0xc9,11,0
 bcc .Lcc_pack_blocked
 .byte 0xc9,117,1
 bcs .Lcc_pack_blocked
 stz !collision_open
 jmp .Lcc_yhigh
.Lcc_pack_blocked:
 jmp .Lcc_blocked
.global native_fits_one
native_fits_one:
 rep #$30
.Lcc_one:
 stz !collision_open
 lda !collision_x
 .byte 0xc9,4,0
 bcs .Lcc_xlow
 jmp .Lcc_blocked
.Lcc_xlow:
 .byte 0xc9,252,1
 bcc .Lcc_xhigh
 jmp .Lcc_blocked
.Lcc_xhigh:
 lda !collision_y
 .byte 0xc9,3,0
 bcs .Lcc_ylow
 jmp .Lcc_blocked
.Lcc_ylow:
 .byte 0xc9,125,1
 bcc .Lcc_yhigh
 jmp .Lcc_blocked
.Lcc_yhigh:
 .byte 0x29,240,1
 asl a
 .byte 0x85,cc_cell
 lda !collision_x
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,cc_cell
 .byte 0x85,cc_cell
 asl a
 tax
 .byte 0xbf,0,0x80,0x7f
 cmp !collision_revision
 beq .Lcc_cached
 jsr .Lcc_build
 .byte 0xa5,cc_cell
 asl a
 tax
.Lcc_cached:
 lda !collision_props
 .byte 0x29,255,0
 beq .Lcc_stoneonly
 .byte 0xbf,0,0x8c,0x7f
 bra .Lcc_selector
.Lcc_stoneonly:
 .byte 0xbf,0,0x86,0x7f
.Lcc_selector:
 bne .Lcc_masked
 lda !pack_motion_mask
 .byte 0x29,255,0
 bne .Lcc_free
 inc !collision_open
 bra .Lcc_free
.Lcc_masked:
 .byte 0x85,cc_mask
 lda !collision_y
 .byte 0x29,15,0
 asl a
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,cc_offset
 lda !collision_x
 .byte 0x29,15,0
 asl a
 .byte 0x05,cc_offset
 tax
 lda !pack_motion_mask
 .byte 0x29,255,0
 .byte 0xc9,15,0
 bne .Lcc_one_selector
 .byte 0xbf
 .short pack_collision_selectors-0x0c0000
 .byte 0x8c
 bra .Lcc_selected
.Lcc_one_selector:
 .byte 0xbf,0,0x80,0x8b
.Lcc_selected:
 .byte 0x25,cc_mask
 bne .Lcc_blocked
.Lcc_free:
 sep #$30
 lda #1
 rts
.Lcc_blocked:
 sep #$30
 lda #0
 rts
.Lcc_build:
 ; Interior cells have nine valid neighbors; avoid nine bounds checks.
 .byte 0xa5,cc_cell
 .byte 0xc9,32,0
 bcc .Lcc_build_edge
 .byte 0xc9,224,2
 bcs .Lcc_build_edge
 .byte 0x29,31,0
 beq .Lcc_build_edge
 .byte 0xc9,31,0
 beq .Lcc_build_edge
 .byte 0x22
 .short .Lcc_build_interior-0x0b0000
 .byte 0x8b
 rts
.Lcc_build_edge:
 .byte 0xa5,cc_cell
 .byte 0x29,31,0
 .byte 0x85,cc_count
 .byte 0x64,cc_props
 .byte 0x64,cc_stone
 .byte 0x64,cc_offset
 .byte 0xa9,1,0
 .byte 0x85,cc_mask
.Lcc_neighbor:
 .byte 0xa4,cc_offset
 .byte 0xa5,cc_cell
 clc
 adc !cc_neighbors,y
 .byte 0xc9,0,3
 bcs .Lcc_solid
 .byte 0x85,cc_neighbor
 .byte 0x29,31,0
 sec
 .byte 0xe5,cc_count
 clc
 .byte 0x69,1,0
 .byte 0xc9,3,0
 bcs .Lcc_solid
 .byte 0xa6,cc_neighbor
 lda !g+36,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_solid
 .byte 0xc9,2,0
 beq .Lcc_prop
 .byte 0xc9,3,0
 bne .Lcc_next
.Lcc_prop:
 .byte 0xa5,cc_props
 .byte 0x05,cc_mask
 .byte 0x85,cc_props
 bra .Lcc_next
.Lcc_solid:
 .byte 0xa5,cc_stone
 .byte 0x05,cc_mask
 .byte 0x85,cc_stone
 bra .Lcc_prop
.Lcc_next:
 .byte 0x06,cc_mask
 .byte 0xa5,cc_offset
 clc
 .byte 0x69,2,0
 .byte 0x85,cc_offset
 .byte 0xc9,18,0
 bcc .Lcc_neighbor
 .byte 0xa5,cc_cell
 asl a
 tax
 .byte 0xa5,cc_props
 .byte 0x9f,0,0x8c,0x7f
 .byte 0xa5,cc_stone
 .byte 0x9f,0,0x86,0x7f
 lda !collision_revision
 .byte 0x9f,0,0x80,0x7f
 rts
.global native_collision_reset
native_collision_reset:
 rep #$30
 .byte 0xa2,254,5
 .byte 0xa9,0,0
.Lcc_clear:
 .byte 0x9f,0,0x80,0x7f
 dex
 dex
 bpl .Lcc_clear
 .byte 0xa2,190,0
.Lcc_knock_clear:
 .byte 0x9f,0,0xb2,0x7f
 dex
 dex
 bpl .Lcc_knock_clear
 .byte 0xa9,1,0
 sta !collision_revision
 jsr native_world_reset
 sep #$30
 rts

.section .render_helpers,"ax",@progbits
.Lcc_build_interior:
 .byte 0x64,cc_props
 .byte 0x64,cc_stone
 .byte 0xa6,cc_cell
 lda !g+3,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone0
 .byte 0xc9,2,0
 beq .Lcc_interior_prop0
 .byte 0xc9,3,0
 bne .Lcc_interior_next0
.Lcc_interior_prop0:
 .byte 0xa5,cc_props
 .byte 0x09,1,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next0
.Lcc_interior_stone0:
 .byte 0xa5,cc_stone
 .byte 0x09,1,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop0
.Lcc_interior_next0:
 lda !g+4,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone1
 .byte 0xc9,2,0
 beq .Lcc_interior_prop1
 .byte 0xc9,3,0
 bne .Lcc_interior_next1
.Lcc_interior_prop1:
 .byte 0xa5,cc_props
 .byte 0x09,2,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next1
.Lcc_interior_stone1:
 .byte 0xa5,cc_stone
 .byte 0x09,2,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop1
.Lcc_interior_next1:
 lda !g+5,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone2
 .byte 0xc9,2,0
 beq .Lcc_interior_prop2
 .byte 0xc9,3,0
 bne .Lcc_interior_next2
.Lcc_interior_prop2:
 .byte 0xa5,cc_props
 .byte 0x09,4,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next2
.Lcc_interior_stone2:
 .byte 0xa5,cc_stone
 .byte 0x09,4,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop2
.Lcc_interior_next2:
 lda !g+35,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone3
 .byte 0xc9,2,0
 beq .Lcc_interior_prop3
 .byte 0xc9,3,0
 bne .Lcc_interior_next3
.Lcc_interior_prop3:
 .byte 0xa5,cc_props
 .byte 0x09,8,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next3
.Lcc_interior_stone3:
 .byte 0xa5,cc_stone
 .byte 0x09,8,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop3
.Lcc_interior_next3:
 lda !g+36,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone4
 .byte 0xc9,2,0
 beq .Lcc_interior_prop4
 .byte 0xc9,3,0
 bne .Lcc_interior_next4
.Lcc_interior_prop4:
 .byte 0xa5,cc_props
 .byte 0x09,16,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next4
.Lcc_interior_stone4:
 .byte 0xa5,cc_stone
 .byte 0x09,16,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop4
.Lcc_interior_next4:
 lda !g+37,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone5
 .byte 0xc9,2,0
 beq .Lcc_interior_prop5
 .byte 0xc9,3,0
 bne .Lcc_interior_next5
.Lcc_interior_prop5:
 .byte 0xa5,cc_props
 .byte 0x09,32,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next5
.Lcc_interior_stone5:
 .byte 0xa5,cc_stone
 .byte 0x09,32,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop5
.Lcc_interior_next5:
 lda !g+67,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone6
 .byte 0xc9,2,0
 beq .Lcc_interior_prop6
 .byte 0xc9,3,0
 bne .Lcc_interior_next6
.Lcc_interior_prop6:
 .byte 0xa5,cc_props
 .byte 0x09,64,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next6
.Lcc_interior_stone6:
 .byte 0xa5,cc_stone
 .byte 0x09,64,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop6
.Lcc_interior_next6:
 lda !g+68,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone7
 .byte 0xc9,2,0
 beq .Lcc_interior_prop7
 .byte 0xc9,3,0
 bne .Lcc_interior_next7
.Lcc_interior_prop7:
 .byte 0xa5,cc_props
 .byte 0x09,128,0
 .byte 0x85,cc_props
 bra .Lcc_interior_next7
.Lcc_interior_stone7:
 .byte 0xa5,cc_stone
 .byte 0x09,128,0
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop7
.Lcc_interior_next7:
 lda !g+69,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 beq .Lcc_interior_stone8
 .byte 0xc9,2,0
 beq .Lcc_interior_prop8
 .byte 0xc9,3,0
 bne .Lcc_interior_next8
.Lcc_interior_prop8:
 .byte 0xa5,cc_props
 .byte 0x09,0,1
 .byte 0x85,cc_props
 bra .Lcc_interior_next8
.Lcc_interior_stone8:
 .byte 0xa5,cc_stone
 .byte 0x09,0,1
 .byte 0x85,cc_stone
 bra .Lcc_interior_prop8
.Lcc_interior_next8:
 .byte 0xa5,cc_cell
 asl a
 tax
 .byte 0xa5,cc_props
 .byte 0x9f,0,0x8c,0x7f
 .byte 0xa5,cc_stone
 .byte 0x9f,0,0x86,0x7f
 lda !collision_revision
 .byte 0x9f,0,0x80,0x7f
 rtl
