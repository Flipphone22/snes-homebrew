; Render the unclustered pool in native word mode. No C imaginary registers
; are modified; all per-frame culling and OAM arithmetic remains native.
.section .zp.bss,"aw",@nobits
batch_left: .zero 2
batch_top: .zero 2
batch_tile: .zero 2
batch_attr: .zero 2
batch_pair: .zero 2
batch_leftmask: .zero 2
batch_remaining: .zero 2
.section .rodata,"a",@progbits
.global high_masks
high_masks: .byte 1,4,16,64
.section .text,"ax",@progbits
.global native_enemy_count
native_enemy_count:
 rep #$30
 .byte 0xa2,0,0
 .byte 0xa0,0,0
 sep #$20
.Lpoolcount:
 lda !g+1744,x
 beq .Lcountnext0
 iny
.Lcountnext0:
 lda !g+1755,x
 beq .Lcountnext1
 iny
.Lcountnext1:
 lda !g+1766,x
 beq .Lcountnext2
 iny
.Lcountnext2:
 lda !g+1777,x
 beq .Lcountnext3
 iny
.Lcountnext3:
 rep #$20
 txa
 clc
 .byte 0x69,44,0
 tax
 sep #$20
 .byte 0xe0,0x20,4
 bcc .Lpoolcount
 rep #$20
 tya
 sta !population_alive
 lda !pack_entities
 .byte 0x29,255,0
 beq .Lpool_weighted_done
 .byte 0xa2,0,0
.Lpool_pack_count:
 lda !g+1744,x
 .byte 0x29,255,0
 beq .Lpool_pack_next
 lda !g+1745,x
 .byte 0x29,240,0
 beq .Lpool_pack_next
 lsr a
 lsr a
 lsr a
 lsr a
 phx
 tax
 lda !pack_body_counts,x
 .byte 0x29,255,0
 dec a
 clc
 adc !population_alive
 sta !population_alive
 plx
.Lpool_pack_next:
 txa
 clc
 .byte 0x69,11,0
 tax
 .byte 0xe0,32,4
 bcc .Lpool_pack_count
.Lpool_weighted_done:
 tya
 sep #$30
 rts
.section .rodata,"a",@progbits
pack_body_counts: .byte 0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4
.section .text,"ax",@progbits
.global batch_left,batch_top,batch_tile,batch_pair,batch_attr,batch_leftmask,batch_remaining
.global native_enemy_batch
native_enemy_batch:
 .byte 0x22
 .short native_enemy_fixed-0x0c0000
 .byte 0x8c
 rts
