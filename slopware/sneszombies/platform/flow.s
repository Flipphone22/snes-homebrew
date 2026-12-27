; Advance the same 32-node BFS budget as the portable implementation.
; Queue reads/writes use far WRAM directly, avoiding C port-access wrappers.
.section .zp.bss,"aw",@nobits
flow_cell: .zero 2
flow_neighbor: .zero 2
flow_distance: .zero 2
flow_budget: .zero 2
flow_dir: .zero 2
.section .rodata,"a",@progbits
flow_offsets: .short -32,32,-1,1
.section .text,"ax",@progbits
.global native_flow
native_flow:
 .byte 0x22
 .short .Lflow_far
 .byte 0x80
 rts
.Lflow_far:
 jsr .Lflow_run
 rtl
.Lflow_run:
 rep #$30
 lda !flow_head
 cmp !flow_tail
 beq .Lflow_unchanged
 inc !route_dirty
.Lflow_unchanged:
 .byte 0xa9,32,0
 .byte 0x85,flow_budget
 lda !flow_tail
 asl a
 tay
.Lpop:
 lda !flow_head
 asl a
 .byte 0x85,flow_neighbor
 tya
 .byte 0xc5,flow_neighbor
 bne .Lflow_notempty
 jmp .Ldoneflow
.Lflow_notempty:
 bcs .Lnode
 jmp .Ldoneflow
.Lnode:
 .byte 0xa6,flow_neighbor
 .byte 0xbf,0,0x18,0x7f
 inc !flow_head
 tax
 sep #$20
 lda !flow,x
 inc a
 .byte 0x85,flow_distance
 .byte 0xe0,32,0
 bcc .Lflow_after0
 lda !flow-32,x
 cmp #255
 bne .Lflow_after0
 lda !g+36-32,x
 cmp #1
 beq .Lflow_after0
 .byte 0xa5,flow_distance
 sta !flow-32,x
 rep #$20
 txa
 clc
 .byte 0x69,224,255
 phx
 tyx
 .byte 0x9f,0,0x18,0x7f
 plx
 iny
 iny
 sep #$20
.Lflow_after0:
 .byte 0xe0,224,2
 bcs .Lflow_after1
 lda !flow+32,x
 cmp #255
 bne .Lflow_after1
 lda !g+36+32,x
 cmp #1
 beq .Lflow_after1
 .byte 0xa5,flow_distance
 sta !flow+32,x
 rep #$20
 txa
 clc
 .byte 0x69,32,0
 phx
 tyx
 .byte 0x9f,0,0x18,0x7f
 plx
 iny
 iny
 sep #$20
.Lflow_after1:
 txa
 and #31
 beq .Lflow_after2
 lda !flow-1,x
 cmp #255
 bne .Lflow_after2
 lda !g+36-1,x
 cmp #1
 beq .Lflow_after2
 .byte 0xa5,flow_distance
 sta !flow-1,x
 rep #$20
 txa
 clc
 .byte 0x69,255,255
 phx
 tyx
 .byte 0x9f,0,0x18,0x7f
 plx
 iny
 iny
 sep #$20
.Lflow_after2:
 txa
 and #31
 cmp #31
 beq .Lflow_after3
 lda !flow+1,x
 cmp #255
 bne .Lflow_after3
 lda !g+36+1,x
 cmp #1
 beq .Lflow_after3
 .byte 0xa5,flow_distance
 sta !flow+1,x
 rep #$20
 txa
 clc
 .byte 0x69,1,0
 phx
 tyx
 .byte 0x9f,0,0x18,0x7f
 plx
 iny
 iny
 sep #$20
.Lflow_after3:
 rep #$20
 .byte 0xc6,flow_budget
 beq .Ldoneflow
 jmp .Lpop
.Ldoneflow:
 tya
 lsr a
 sta !flow_tail
 sep #$30
 rts

; Keep the exact 768-byte reset out of the C byte loop and resident bank.
.section .text,"ax",@progbits
.global native_flow_reset
native_flow_reset:
 rep #$30
 stz !route_epoch
 sep #$30
 .byte 0x22
 .short .Lflow_reset_far
 .byte 0x8b
 rts
.section .flow_reset,"ax",@progbits
.Lflow_reset_far:
 rep #$30
 .byte 0xa2,240,2
 .byte 0xa9,255,255
.Lflow_reset_loop:
 sta !flow+0,x
 sta !flow+2,x
 sta !flow+4,x
 sta !flow+6,x
 sta !flow+8,x
 sta !flow+10,x
 sta !flow+12,x
 sta !flow+14,x
 txa
 sec
 .byte 0xe9,16,0
 tax
 bmi .Lflow_reset_done
 .byte 0xa9,255,255
 bra .Lflow_reset_loop
.Lflow_reset_done:
 sep #$30
 rtl
