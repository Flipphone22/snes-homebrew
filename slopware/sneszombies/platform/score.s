; Native gameplay score/counter formatting. Menu formatting remains shared C.
.section .zp.bss,"aw",@nobits
score_low: .zero 2
score_high: .zero 2
.section .text,"ax",@progbits
.global native_hud_score,native_hud_stats
native_hud_score:
 .byte 0x22
 .short .Lscore_far-0x0b0000
 .byte 0x8b
 rts
native_hud_stats:
 .byte 0x22
 .short .Lstats_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lscore_far:
 rep #$30
 lda !g
 .byte 0x85,score_low
 lda !g+2
 .byte 0x85,score_high
 .byte 0xc9,152,0
 bcc .Lscore_valid
 bne .Lscore_clamp
 .byte 0xa5,score_low
 .byte 0xc9,127,150
 bcc .Lscore_valid
 beq .Lscore_valid
.Lscore_clamp:
 .byte 0xa9,127,150
 .byte 0x85,score_low
 .byte 0xa9,152,0
 .byte 0x85,score_high
.Lscore_valid:
 .byte 0xa0,48,52
.Lscore_digit0:
 .byte 0xa5,score_high
 .byte 0xc9,15,0
 bcc .Lscore_store0
 bne .Lscore_sub0
 .byte 0xa5,score_low
 .byte 0xc9,64,66
 bcc .Lscore_store0
.Lscore_sub0:
 .byte 0xa5,score_low
 sec
 .byte 0xe9,64,66
 .byte 0x85,score_low
 .byte 0xa5,score_high
 .byte 0xe9,15,0
 .byte 0x85,score_high
 iny
 bra .Lscore_digit0
.Lscore_store0:
 tya
 .byte 0x8f,36,16,0x7f
 .byte 0xa0,48,52
.Lscore_digit1:
 .byte 0xa5,score_high
 .byte 0xc9,1,0
 bcc .Lscore_store1
 bne .Lscore_sub1
 .byte 0xa5,score_low
 .byte 0xc9,160,134
 bcc .Lscore_store1
.Lscore_sub1:
 .byte 0xa5,score_low
 sec
 .byte 0xe9,160,134
 .byte 0x85,score_low
 .byte 0xa5,score_high
 .byte 0xe9,1,0
 .byte 0x85,score_high
 iny
 bra .Lscore_digit1
.Lscore_store1:
 tya
 .byte 0x8f,38,16,0x7f
 .byte 0xa0,48,52
.Lscore_digit2:
 .byte 0xa5,score_high
 .byte 0xc9,0,0
 bcc .Lscore_store2
 bne .Lscore_sub2
 .byte 0xa5,score_low
 .byte 0xc9,16,39
 bcc .Lscore_store2
.Lscore_sub2:
 .byte 0xa5,score_low
 sec
 .byte 0xe9,16,39
 .byte 0x85,score_low
 .byte 0xa5,score_high
 .byte 0xe9,0,0
 .byte 0x85,score_high
 iny
 bra .Lscore_digit2
.Lscore_store2:
 tya
 .byte 0x8f,40,16,0x7f
 .byte 0xa0,48,52
.Lscore_digit3:
 .byte 0xa5,score_low
 .byte 0xc9,232,3
 bcc .Lscore_store3
.Lscore_sub3:
 .byte 0xa5,score_low
 sec
 .byte 0xe9,232,3
 .byte 0x85,score_low
 iny
 bra .Lscore_digit3
.Lscore_store3:
 tya
 .byte 0x8f,42,16,0x7f
 .byte 0xa0,48,52
.Lscore_digit4:
 .byte 0xa5,score_low
 .byte 0xc9,100,0
 bcc .Lscore_store4
.Lscore_sub4:
 .byte 0xa5,score_low
 sec
 .byte 0xe9,100,0
 .byte 0x85,score_low
 iny
 bra .Lscore_digit4
.Lscore_store4:
 tya
 .byte 0x8f,44,16,0x7f
 .byte 0xa0,48,52
.Lscore_digit5:
 .byte 0xa5,score_low
 .byte 0xc9,10,0
 bcc .Lscore_store5
.Lscore_sub5:
 .byte 0xa5,score_low
 sec
 .byte 0xe9,10,0
 .byte 0x85,score_low
 iny
 bra .Lscore_digit5
.Lscore_store5:
 tya
 .byte 0x8f,46,16,0x7f
 .byte 0xa5,score_low
 .byte 0x09,48,52
 .byte 0x8f,48,16,0x7f
 sep #$30
 lda #1
 sta !hud_upload
 rtl
.Lstats_far:
 rep #$30
 lda !g+8
 .byte 0xa2,132,16
 .byte 0x20
 .short .Lstats_three-0x0b0000
 lda !g+3580
 .byte 0x29,255,0
 .byte 0xa2,174,16
 .byte 0x20
 .short .Lstats_two-0x0b0000
 lda !population_alive
 clc
 adc !g+25
 .byte 0xa2,184,16
 .byte 0x20
 .short .Lstats_three-0x0b0000
 sep #$30
 lda #1
 sta !hud_upload
 rtl
.Lstats_three:
 .byte 0xc9,232,3
 bcc .Lstats_three_ok
 .byte 0xa9,231,3
.Lstats_three_ok:
 sta $4204
 sep #$20
 lda #100
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 .byte 0x09,48,52
 .byte 0x9f,0,0,0x7f
 inx
 inx
 lda $4216
 bra .Lstats_two_ok
.Lstats_two:
 .byte 0xc9,100,0
 bcc .Lstats_two_ok
 .byte 0xa9,99,0
.Lstats_two_ok:
 sta $4204
 sep #$20
 lda #10
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 .byte 0x09,48,52
 .byte 0x9f,0,0,0x7f
 inx
 inx
 lda $4216
 .byte 0x09,48,52
 .byte 0x9f,0,0,0x7f
 rts
