; Gather the exact HUD inputs, excluding animation/cooldown clocks. Redraw
; only when their visible values change; keep the opaque layer between draws.
.section .bss,"aw",@nobits
.equ hud_shadow,0x7f6f00
.section .zp.bss,"aw",@nobits
hud_ptr: .zero 2
hud_length: .zero 2
hud_table_at: .zero 2
hud_index: .zero 2
hud_spans_left: .zero 2
hud_different: .zero 2
.section .text,"ax",@progbits
.global native_hud_changed
native_hud_changed:
 .byte 0x22
 .short .Lhud_changed_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lhud_changed_far:
 rep #$30
 .byte 0x64,hud_different
 lda !g
 .byte 0xcf
 .short hud_shadow+0-0x7f0000
 .byte 0x7f
 beq .Lhud_equal0
 .byte 0x8f
 .short hud_shadow+0-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,16,0
 .byte 0x85,hud_different
.Lhud_equal0:
 lda !g+2
 .byte 0xcf
 .short hud_shadow+2-0x7f0000
 .byte 0x7f
 beq .Lhud_equal1
 .byte 0x8f
 .short hud_shadow+2-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,16,0
 .byte 0x85,hud_different
.Lhud_equal1:
 lda !g+20
 .byte 0xcf
 .short hud_shadow+4-0x7f0000
 .byte 0x7f
 beq .Lhud_equal2
 .byte 0x8f
 .short hud_shadow+4-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal2:
 lda !g+22
 .byte 0xcf
 .short hud_shadow+6-0x7f0000
 .byte 0x7f
 beq .Lhud_equal3
 .byte 0x8f
 .short hud_shadow+6-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal3:
 lda !g+24
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+8-0x7f0000
 .byte 0x7f
 beq .Lhud_equal4
 .byte 0x8f
 .short hud_shadow+8-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal4:
 lda !g+25
 .byte 0xcf
 .short hud_shadow+10-0x7f0000
 .byte 0x7f
 beq .Lhud_equal5
 .byte 0x8f
 .short hud_shadow+10-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal5:
 lda !g+1673
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+12-0x7f0000
 .byte 0x7f
 beq .Lhud_equal6
 .byte 0x8f
 .short hud_shadow+12-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,8,0
 .byte 0x85,hud_different
.Lhud_equal6:
 lda !g+1674
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+14-0x7f0000
 .byte 0x7f
 beq .Lhud_equal7
 .byte 0x8f
 .short hud_shadow+14-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal7:
 lda !g+1678
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+16-0x7f0000
 .byte 0x7f
 beq .Lhud_equal8
 .byte 0x8f
 .short hud_shadow+16-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal8:
 lda !g+1679
 .byte 0xcf
 .short hud_shadow+18-0x7f0000
 .byte 0x7f
 beq .Lhud_equal9
 .byte 0x8f
 .short hud_shadow+18-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal9:
 lda !g+1681
 .byte 0xcf
 .short hud_shadow+20-0x7f0000
 .byte 0x7f
 beq .Lhud_equal10
 .byte 0x8f
 .short hud_shadow+20-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal10:
 lda !g+1683
 .byte 0xcf
 .short hud_shadow+22-0x7f0000
 .byte 0x7f
 beq .Lhud_equal11
 .byte 0x8f
 .short hud_shadow+22-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal11:
 lda !g+1685
 .byte 0xcf
 .short hud_shadow+24-0x7f0000
 .byte 0x7f
 beq .Lhud_equal12
 .byte 0x8f
 .short hud_shadow+24-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal12:
 lda !g+1687
 .byte 0xcf
 .short hud_shadow+26-0x7f0000
 .byte 0x7f
 beq .Lhud_equal13
 .byte 0x8f
 .short hud_shadow+26-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal13:
 lda !g+1689
 .byte 0xcf
 .short hud_shadow+28-0x7f0000
 .byte 0x7f
 beq .Lhud_equal14
 .byte 0x8f
 .short hud_shadow+28-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal14:
 lda !g+1691
 .byte 0xcf
 .short hud_shadow+30-0x7f0000
 .byte 0x7f
 beq .Lhud_equal15
 .byte 0x8f
 .short hud_shadow+30-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal15:
 lda !g+1693
 .byte 0xcf
 .short hud_shadow+32-0x7f0000
 .byte 0x7f
 beq .Lhud_equal16
 .byte 0x8f
 .short hud_shadow+32-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal16:
 lda !g+1695
 .byte 0xcf
 .short hud_shadow+34-0x7f0000
 .byte 0x7f
 beq .Lhud_equal17
 .byte 0x8f
 .short hud_shadow+34-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal17:
 lda !g+1697
 .byte 0xcf
 .short hud_shadow+36-0x7f0000
 .byte 0x7f
 beq .Lhud_equal18
 .byte 0x8f
 .short hud_shadow+36-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal18:
 lda !g+1709
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+38-0x7f0000
 .byte 0x7f
 beq .Lhud_equal19
 .byte 0x8f
 .short hud_shadow+38-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,8,0
 .byte 0x85,hud_different
.Lhud_equal19:
 lda !g+1710
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+40-0x7f0000
 .byte 0x7f
 beq .Lhud_equal20
 .byte 0x8f
 .short hud_shadow+40-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal20:
 lda !g+1714
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+42-0x7f0000
 .byte 0x7f
 beq .Lhud_equal21
 .byte 0x8f
 .short hud_shadow+42-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal21:
 lda !g+1715
 .byte 0xcf
 .short hud_shadow+44-0x7f0000
 .byte 0x7f
 beq .Lhud_equal22
 .byte 0x8f
 .short hud_shadow+44-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal22:
 lda !g+1717
 .byte 0xcf
 .short hud_shadow+46-0x7f0000
 .byte 0x7f
 beq .Lhud_equal23
 .byte 0x8f
 .short hud_shadow+46-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal23:
 lda !g+1719
 .byte 0xcf
 .short hud_shadow+48-0x7f0000
 .byte 0x7f
 beq .Lhud_equal24
 .byte 0x8f
 .short hud_shadow+48-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal24:
 lda !g+1721
 .byte 0xcf
 .short hud_shadow+50-0x7f0000
 .byte 0x7f
 beq .Lhud_equal25
 .byte 0x8f
 .short hud_shadow+50-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal25:
 lda !g+1723
 .byte 0xcf
 .short hud_shadow+52-0x7f0000
 .byte 0x7f
 beq .Lhud_equal26
 .byte 0x8f
 .short hud_shadow+52-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal26:
 lda !g+1725
 .byte 0xcf
 .short hud_shadow+54-0x7f0000
 .byte 0x7f
 beq .Lhud_equal27
 .byte 0x8f
 .short hud_shadow+54-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal27:
 lda !g+1727
 .byte 0xcf
 .short hud_shadow+56-0x7f0000
 .byte 0x7f
 beq .Lhud_equal28
 .byte 0x8f
 .short hud_shadow+56-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal28:
 lda !g+1729
 .byte 0xcf
 .short hud_shadow+58-0x7f0000
 .byte 0x7f
 beq .Lhud_equal29
 .byte 0x8f
 .short hud_shadow+58-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal29:
 lda !g+1731
 .byte 0xcf
 .short hud_shadow+60-0x7f0000
 .byte 0x7f
 beq .Lhud_equal30
 .byte 0x8f
 .short hud_shadow+60-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal30:
 lda !g+1733
 .byte 0xcf
 .short hud_shadow+62-0x7f0000
 .byte 0x7f
 beq .Lhud_equal31
 .byte 0x8f
 .short hud_shadow+62-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,2,0
 .byte 0x85,hud_different
.Lhud_equal31:
 lda !g+3575
 .byte 0xcf
 .short hud_shadow+64-0x7f0000
 .byte 0x7f
 beq .Lhud_equal32
 .byte 0x8f
 .short hud_shadow+64-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal32:
 lda !g+3578
 .byte 0xcf
 .short hud_shadow+66-0x7f0000
 .byte 0x7f
 beq .Lhud_equal33
 .byte 0x8f
 .short hud_shadow+66-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal33:
 lda !g+3580
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+68-0x7f0000
 .byte 0x7f
 beq .Lhud_equal34
 .byte 0x8f
 .short hud_shadow+68-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal34:
 lda !g+3258
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+70-0x7f0000
 .byte 0x7f
 beq .Lhud_equal35
 .byte 0x8f
 .short hud_shadow+70-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal35:
 lda !hud_status+0
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+72-0x7f0000
 .byte 0x7f
 beq .Lhud_equal36
 .byte 0x8f
 .short hud_shadow+72-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal36:
 lda !hud_status+1
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+74-0x7f0000
 .byte 0x7f
 beq .Lhud_equal37
 .byte 0x8f
 .short hud_shadow+74-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal37:
 lda !hud_status+2
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+76-0x7f0000
 .byte 0x7f
 beq .Lhud_equal38
 .byte 0x8f
 .short hud_shadow+76-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal38:
 lda !hud_status+3
 .byte 0x29,255,0
 .byte 0xcf
 .short hud_shadow+78-0x7f0000
 .byte 0x7f
 beq .Lhud_equal39
 .byte 0x8f
 .short hud_shadow+78-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal39:
 lda !g+8
 .byte 0xcf
 .short hud_shadow+80-0x7f0000
 .byte 0x7f
 beq .Lhud_equal40
 .byte 0x8f
 .short hud_shadow+80-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,4,0
 .byte 0x85,hud_different
.Lhud_equal40:
 lda !g+1673
 .byte 0x29,255,0
 beq .Lhud_bool41
 .byte 0xa9,1,0
.Lhud_bool41:
 .byte 0xcf
 .short hud_shadow+82-0x7f0000
 .byte 0x7f
 beq .Lhud_equal41
 .byte 0x8f
 .short hud_shadow+82-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal41:
 lda !g+1709
 .byte 0x29,255,0
 beq .Lhud_bool42
 .byte 0xa9,1,0
.Lhud_bool42:
 .byte 0xcf
 .short hud_shadow+84-0x7f0000
 .byte 0x7f
 beq .Lhud_equal42
 .byte 0x8f
 .short hud_shadow+84-0x7f0000
 .byte 0x7f
 .byte 0xa5,hud_different
 .byte 0x09,1,0
 .byte 0x85,hud_different
.Lhud_equal42:
 .byte 0xa5,hud_different
 sep #$30
 rtl

.section .text,"ax",@progbits
.global native_combo_bar
native_combo_bar:
 rep #$30
 lda !g+12
 asl a
 asl a
 .byte 0x85,hud_ptr
 asl a
 asl a
 clc
 .byte 0x65,hud_ptr
 sta $4204
 sep #$20
 lda !hud_status
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 .byte 0xc9,20,0
 bcc .Lhud_barvalue
 .byte 0xa9,20,0
.Lhud_barvalue:
 sep #$20
 sta !hud_status
 sep #$30
 rts

; Admit late presentation only when the current VBlank can hold every upload.
; Cost units are conservative DMA-byte equivalents; latch V after costing.
.section .bss,"aw",@nobits
.global vblank_reuse
vblank_reuse: .zero 2
.section .text,"ax",@progbits
.global native_present_ready
native_present_ready:
 lda $4212
 bmi .Lpresent_blank
.Lpresent_no:
 sep #$30
 lda #0
 rts
.Lpresent_blank:
 lda !ui_full
 bne .Lpresent_no
 rep #$30
 .byte 0xa9,160,3
 .byte 0x85,hud_length
 lda !bg_dirty
 .byte 0x29,255,0
 beq .Lpresent_clusters
 lda !bg_rows
 .byte 0xc9,255,255
 bne .Lpresent_rows
 jmp .Lpresent_no
.Lpresent_rows:
 jsr .Lpresent_popcount
 .byte 0xc0,5,0
 bcc .Lpresent_rowcount
 jmp .Lpresent_no
.Lpresent_rowcount:
 .byte 0xc0,0,0
 beq .Lpresent_clusters
 .byte 0xa5,hud_length
.Lpresent_addrow:
 clc
 .byte 0x69,128,1
 dey
 bne .Lpresent_addrow
 .byte 0x85,hud_length
.Lpresent_clusters:
 lda !cluster_upload
 jsr .Lpresent_popcount
 .byte 0xc0,3,0
 bcc .Lpresent_clustercount
 jmp .Lpresent_no
.Lpresent_clustercount:
 .byte 0xc0,0,0
 beq .Lpresent_hud
 .byte 0xa5,hud_length
.Lpresent_addcluster:
 clc
 .byte 0x69,192,2
 dey
 bne .Lpresent_addcluster
 .byte 0x85,hud_length
.Lpresent_hud:
 lda !hud_upload
 .byte 0x29,255,0
 beq .Lpresent_cost
 .byte 0xa5,hud_length
 clc
 .byte 0x69,192,1
 .byte 0x85,hud_length
.Lpresent_cost:
 .byte 0xa5,hud_length
 sta $4204
 sep #$20
 lda #160
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 clc
 .byte 0x69,3,0
 .byte 0x85,hud_index
 sep #$20
 lda $213f
 lda $2137
 lda $213d
 .byte 0x85,hud_table_at
 lda $213d
 and #1
 .byte 0x85,hud_table_at+1
 lda $4212
 bmi .Lpresent_stillblank
 jmp .Lpresent_no
.Lpresent_stillblank:
 rep #$20
 .byte 0xa5,hud_table_at
 .byte 0xc9,225,0
 bcs .Lpresent_visibleend
 jmp .Lpresent_no
.Lpresent_visibleend:
 clc
 .byte 0x65,hud_index
 .byte 0xc9,6,1
 bcc .Lpresent_yes
 jmp .Lpresent_no
.Lpresent_yes:
 inc !vblank_reuse
 sep #$30
 lda #1
 rts
.Lpresent_popcount:
 .byte 0xa0,0,0
 .byte 0xa2,16,0
.Lpresent_bit:
 lsr a
 bcc .Lpresent_nobit
 iny
.Lpresent_nobit:
 dex
 bne .Lpresent_bit
 rts

; Upload partial terrain rows without C address arithmetic or port wrappers.
; Native eight-row bursts fit a fresh VBlank, including two composites/HUD.
.section .text,"ax",@progbits
.global native_bg_rows
native_bg_rows:
 rep #$30
 lda !bg_rows
 .byte 0x85,hud_length
 stz !bg_waited
 ; Eight rows alone, six with one extra upload class, two with a full
 ; overlay plus composites. Admission to a late VBlank stays stricter.
 .byte 0xa9,8,0
 .byte 0x85,hud_index
 lda !cluster_upload
 beq .Lbg_no_composites
 .byte 0xa9,6,0
 .byte 0x85,hud_index
.Lbg_no_composites:
 lda !ui_full
 .byte 0x29,255,0
 beq .Lbg_burst_ready
 lda !cluster_upload
 beq .Lbg_overlay_only
 .byte 0xa9,2,0
 bra .Lbg_set_burst
.Lbg_overlay_only:
 .byte 0xa9,6,0
.Lbg_set_burst:
 .byte 0x85,hud_index
.Lbg_burst_ready:
 .byte 0x64,hud_spans_left
 .byte 0xa0,0,0
 .byte 0xa9,1,24
 sta $4300
 sep #$20
 lda #128
 sta $2115
 lda #127
 sta $4304
 rep #$20
.Lbg_loop:
 .byte 0x46,hud_length
 bcs .Lbg_upload
 jmp .Lbg_next
.Lbg_upload:
 tya
 sta $4302
 lsr a
 clc
 .byte 0x69,0,96
 sta $2116
 .byte 0xa9,128,0
 sta $4305
 sep #$20
 lda #1
 sta $420b
 rep #$20
 tya
 clc
 .byte 0x69,0,8
 sta $4302
 tya
 lsr a
 clc
 .byte 0x69,0,100
 sta $2116
 .byte 0xa9,128,0
 sta $4305
 sep #$20
 lda #1
 sta $420b
 rep #$20
 .byte 0xe6,hud_spans_left
 .byte 0xa5,hud_spans_left
 .byte 0xc5,hud_index
 bcc .Lbg_next
 .byte 0xa5,hud_length
 beq .Lbg_next
 .byte 0x64,hud_spans_left
 lda !frame_count
 .byte 0x85,hud_table_at
.Lbg_wait:
 lda !frame_count
 .byte 0xc5,hud_table_at
 bne .Lbg_resumed
 jsr native_idle
 bra .Lbg_wait
.Lbg_resumed:
 inc !bg_waited
.Lbg_next:
 .byte 0xa5,hud_length
 beq .Lbg_done
 tya
 clc
 .byte 0x69,128,0
 tay
 jmp .Lbg_loop
.Lbg_done:
 sep #$30
 rts

.section .text,"ax",@progbits
.global native_hud_ammo
native_hud_ammo:
 .byte 0x22
 .short .Lammo_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lammo_far:
 rep #$30
 sep #$20
 lda #1
 sta !hud_upload
 rep #$20
 .byte 0xa2,0,0
.Lammo_player:
 .byte 0x86,hud_table_at
 lda !g+1674,x
 .byte 0x29,255,0
 bne .Lammo_weapon
 .byte 0x4c
 .short .Lammo_next-0x0b0000
.Lammo_weapon:
 asl a
 .byte 0x85,hud_index
 txa
 clc
 .byte 0x65,hud_index
 tay
 lda !g+1679,y
 .byte 0xc9,232,3
 bcc .Lammo_value
 .byte 0xa9,231,3
.Lammo_value:
 sta $4204
 txa
 beq .Lammo_dest_zero
 .byte 0xa2,32,0
 bra .Lammo_dest_ready
.Lammo_dest_zero:
 .byte 0xa2,0,0
.Lammo_dest_ready:
 sep #$20
 lda #100
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 .byte 0x09,48,48
 .byte 0x9f,0x98,0x16,0x7f
 lda $4216
 sta $4204
 sep #$20
 lda #10
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 .byte 0x09,48,48
 .byte 0x9f,0x9a,0x16,0x7f
 lda $4216
 .byte 0x09,48,48
 .byte 0x9f,0x9c,0x16,0x7f
.Lammo_next:
 .byte 0xa5,hud_table_at
 bne .Lammo_done
 lda !g+21
 .byte 0x29,255,0
 beq .Lammo_done
 .byte 0xa2,36,0
 .byte 0x4c
 .short .Lammo_player-0x0b0000
.Lammo_done:
 sep #$30
 rtl

.section .text,"ax",@progbits
.global native_hud_bar
native_hud_bar:
 .byte 0x22
 .short .Lbar_far-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lbar_far:
 rep #$30
 sep #$20
 lda #1
 sta !hud_upload
 lda !hud_status
 sta $4202
 lda #14
 sta $4203
 .rept 4
 nop
 .endr
 rep #$20
 lda $4216
 sta $4204
 sep #$20
 lda #5
 sta $4206
 .rept 8
 nop
 .endr
 rep #$20
 lda $4214
 .byte 0xa2,0,0
 .byte 0xa0,14,0
.Lbar_cell:
 .byte 0xc9,5,0
 bcc .Lbar_partial
 sec
 .byte 0xe9,4,0
 pha
 lda !hud_gauge_word
 clc
 .byte 0x69,4,0
 .byte 0x9f,0x8c,0x10,0x7f
 pla
 bra .Lbar_stored
.Lbar_partial:
 clc
 adc !hud_gauge_word
 .byte 0x9f,0x8c,0x10,0x7f
 .byte 0xa9,0,0
.Lbar_stored:
 inx
 inx
 dey
 bne .Lbar_cell
 sep #$30
 rtl
