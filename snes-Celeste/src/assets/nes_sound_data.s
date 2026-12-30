; Made by python/convertNesSound.py. Do not edit.
.section .prg_rom_fixed.sound,"a"
nesSongs_fixed:
	.byte 2
	.word .Lfixed_instruments
	.word .Lfixed_samples-4
	.word .Lfixed_song0ch0
	.word .Lfixed_song0ch1
	.word .Lfixed_song0ch2
	.word .Lfixed_song0ch3
	.word .Lfixed_song0ch4
	.byte .Lfixed_tempo_env_1_mid@mos16lo, .Lfixed_tempo_env_1_mid@mos16hi, 0, 0
	.word .Lfixed_song1ch0
	.word .Lfixed_song1ch1
	.word .Lfixed_song1ch2
	.word .Lfixed_song1ch3
	.word .Lfixed_song1ch4
	.byte .Lfixed_tempo_env_1_mid@mos16lo, .Lfixed_tempo_env_1_mid@mos16hi, 0, 0
.Lfixed_instruments:
	.word .Lfixed_env17,.Lfixed_env14,.Lfixed_env19,.Lfixed_env8 ; 00 : level Drums low V
	.word .Lfixed_env28,.Lfixed_env14,.Lfixed_env19,.Lfixed_env0 ; 01 : level Drums
	.word .Lfixed_env24,.Lfixed_env14,.Lfixed_env19,.Lfixed_env0 ; 02 : level Drums loud
	.word .Lfixed_env30,.Lfixed_env14,.Lfixed_env18,.Lfixed_env0 ; 03 : level Celeste title lead
	.word .Lfixed_env22,.Lfixed_env14,.Lfixed_env18,.Lfixed_env0 ; 04 : title Celeste title lead soft
	.word .Lfixed_env12,.Lfixed_env14,.Lfixed_env19,.Lfixed_env16 ; 05 : level Lead Bright softer
	.word .Lfixed_env9,.Lfixed_env14,.Lfixed_env19,.Lfixed_env5 ; 06 : level Lead Bright
	.word .Lfixed_env6,.Lfixed_env14,.Lfixed_env3,.Lfixed_env0 ; 07 : level Bass Drum
	.word .Lfixed_env27,.Lfixed_env14,.Lfixed_env18,.Lfixed_env0 ; 08 : level Drums Short
	.word .Lfixed_env10,.Lfixed_env14,.Lfixed_env19,.Lfixed_env0 ; 09 : title Drums loud
	.word .Lfixed_env7,.Lfixed_env14,.Lfixed_env19,.Lfixed_env16 ; 0a : level Lead Bright softest
	.word .Lfixed_env23,.Lfixed_env14,.Lfixed_env3,.Lfixed_env0 ; 0b : title Bass Drum
	.word .Lfixed_env25,.Lfixed_env14,.Lfixed_env21,.Lfixed_env2 ; 0c : level Wavey lead Low V
	.word .Lfixed_env29,.Lfixed_env14,.Lfixed_env20,.Lfixed_env1 ; 0d : level Bass line
	.word .Lfixed_env11,.Lfixed_env14,.Lfixed_env4,.Lfixed_env26 ; 0e : level Picked lead
	.word .Lfixed_env31,.Lfixed_env14,.Lfixed_env18,.Lfixed_env15 ; 0f : level Lead
	.word .Lfixed_env13,.Lfixed_env14,.Lfixed_env4,.Lfixed_env26 ; 10 : level Picked lead 1
.Lfixed_env0:
	.byte $00,$c0,$7f,$00,$02
.Lfixed_env1:
	.byte $80,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$bf,$bf,$bf,$c0,$c0,$c0,$c1,$c1,$c1,$c0,$c0,$c0,$00,$14
.Lfixed_env2:
	.byte $00,$c0,$03,$c0,$c1,$c2,$02,$c1,$c0,$02,$bf,$be,$02,$bf,$c0,$c0,$00,$03
.Lfixed_env3:
	.byte $c3,$7f,$00,$00
.Lfixed_env4:
	.byte $c0,$c0,$c1,$00,$02
.Lfixed_env5:
	.byte $80,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c1,$c1,$c1,$c1,$c0,$c0,$bf,$bf,$bf,$bf,$c0,$c0,$c0,$c1,$c2,$c2,$c1,$bf,$be,$be,$bf,$c1,$c2,$c2,$c1,$bf,$be,$be,$bf,$00,$21
.Lfixed_env6:
	.byte $00,$c7,$c8,$c8,$c7,$c7,$c6,$c5,$c4,$c3,$c2,$c1,$c0,$09,$c1,$c2,$c4,$c5,$02,$c4,$c2,$00,$14
.Lfixed_env7:
	.byte $00,$c5,$7f,$00,$02
.Lfixed_env8:
	.byte $00,$c0,$c3,$c9,$cf,$d4,$d9,$e2,$ee,$ff,$00,$09
.Lfixed_env9:
	.byte $00,$cf,$7f,$00,$02
.Lfixed_env10:
	.byte $00,$cf,$02,$ce,$cc,$ca,$c7,$c4,$c2,$c0,$00,$09
.Lfixed_env11:
	.byte $00,$c5,$ca,$04,$c5,$00,$04
.Lfixed_env12:
	.byte $00,$ca,$7f,$00,$02
.Lfixed_env13:
	.byte $00,$c3,$c6,$04,$c3,$00,$04
.Lfixed_env14:
	.byte $c0,$7f,$00,$01
.Lfixed_env15:
	.byte $80,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c1,$c2,$c2,$c1,$c0,$c0,$bf,$be,$be,$bf,$c0,$c0,$00,$14
.Lfixed_env16:
	.byte $80,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c0,$c1,$c1,$c1,$c0,$c0,$c0,$bf,$bf,$bf,$c0,$c0,$c0,$00,$14
.Lfixed_env17:
	.byte $00,$c4,$c4,$c3,$c3,$c2,$c2,$c1,$c1,$c0,$00,$09
.Lfixed_env18:
	.byte $7f,$00,$00
.Lfixed_env19:
	.byte $c2,$7f,$00,$00
.Lfixed_env20:
	.byte $c1,$7f,$00,$00
.Lfixed_env21:
	.byte $c0,$c2,$00,$01
.Lfixed_env22:
	.byte $00,$c6,$c6,$c5,$c2,$c1,$06,$c0,$04,$c1,$c4,$c4,$c3,$c2,$c1,$c0,$00,$0f
.Lfixed_env23:
	.byte $00,$cd,$02,$cc,$cb,$c9,$c7,$c5,$c3,$c2,$c2,$c1,$05,$c0,$03,$c1,$c2,$c4,$c5,$02,$c4,$c2,$00,$15
.Lfixed_env24:
	.byte $00,$cb,$cd,$02,$cc,$ca,$c8,$c6,$c4,$c3,$c2,$c1,$c1,$c0,$00,$0d
.Lfixed_env25:
	.byte $00,$c4,$c5,$c6,$c7,$c9,$cb,$cc,$00,$07
.Lfixed_env26:
	.byte $00,$c0,$03,$c0,$be,$bd,$bc,$bd,$be,$c0,$02,$c2,$c3,$c4,$c3,$c2,$c0,$c0,$00,$03
.Lfixed_env27:
	.byte $00,$ce,$c7,$c4,$c1,$c0,$c1,$c3,$c1,$c0,$00,$09
.Lfixed_env28:
	.byte $00,$c6,$c6,$c5,$c4,$c3,$c1,$c0,$00,$07
.Lfixed_env29:
	.byte $00,$cd,$7f,$00,$02
.Lfixed_env30:
	.byte $00,$cf,$cd,$c9,$c5,$c2,$c1,$05,$c0,$04,$c3,$c8,$c8,$c6,$c3,$c1,$c0,$00,$10
.Lfixed_env31:
	.byte $00,$c1,$c6,$c9,$cb,$0d,$c9,$0f,$c7,$0f,$c5,$0f,$c3,$14,$c2,$00,$0e
.Lfixed_samples:
.Lfixed_tempo_env_1_mid:
	.byte $03,$05,$80
.Lfixed_song0ch0:
.Lfixed_song0ch0loop:
	.byte $47, .Lfixed_tempo_env_1_mid@mos16lo, .Lfixed_tempo_env_1_mid@mos16hi, $86
.Lfixed_song0ref6:
	.byte $3d, $ad, $00, $8d, $3d, $9d, $38, $9d, $3b, $ad, $00, $8d, $3b, $ad, $00, $8d, $48, $36, $bd, $36, $bd, $00, $9d, $34
	.byte $bd, $34, $9d, $48, $36, $bd, $36, $bd, $38, $9d, $34, $9d, $34, $ad, $00, $8d, $48, $3b, $bd, $3b, $9d, $34, $cd, $00
	.byte $8d, $34, $ad, $00, $8d, $48
	.byte $41, $32
	.word .Lfixed_song0ref6
	.byte $48
	.byte $41, $32
	.word .Lfixed_song0ref6
	.byte $48
	.byte $41, $32
	.word .Lfixed_song0ref6
	.byte $42
	.word .Lfixed_song0ch0loop
.Lfixed_song0ch1:
.Lfixed_song0ch1loop:
.Lfixed_song0ref75:
	.byte $00, $8d, $86, $3d, $9d, $88, $31, $ad, $00, $8d, $86, $38, $8d, $00, $8d, $3b, $9d, $88, $2f, $9d, $86, $3b, $9d, $88
	.byte $2f, $8d, $00, $8d, $86, $36, $9d, $88, $2a, $9d, $86, $36, $ad, $00, $8d, $36, $9d, $34, $9d, $88, $28, $ad, $00, $8d
	.byte $86, $36, $9d, $88, $2a, $9d, $86, $36, $ad, $00, $8d, $38, $8d, $00, $8d, $34, $9d, $34, $9d, $88, $28, $8d, $00, $8d
	.byte $86, $3b, $9d, $3b, $9d, $2f, $9d, $34, $9d, $34, $9d, $88, $28, $9d, $86, $34, $9d, $88, $28, $8d
	.byte $41, $4a
	.word .Lfixed_song0ref75
	.byte $41, $4a
	.word .Lfixed_song0ref75
	.byte $41, $4a
	.word .Lfixed_song0ref75
	.byte $42
	.word .Lfixed_song0ch1loop
.Lfixed_song0ch2:
.Lfixed_song0ch2loop:
	.byte $9a
.Lfixed_song0ref181:
	.byte $19, $ed, $00, $8d, $19, $ed, $00, $8d, $1e, $cd, $00, $8d, $17, $cd, $00, $8d, $17, $bd, $12, $cd, $00, $8d, $14, $cd
	.byte $00, $8d, $1c, $bd, $19, $ff, $ad, $00, $8d, $19, $ad, $00, $8d
	.byte $41, $25
	.word .Lfixed_song0ref181
	.byte $41, $25
	.word .Lfixed_song0ref181
	.byte $41, $25
	.word .Lfixed_song0ref181
	.byte $42
	.word .Lfixed_song0ch2loop
.Lfixed_song0ch3:
.Lfixed_song0ch3loop:
	.byte $80
.Lfixed_song0ref232:
	.byte $22, $8d, $1c, $8d, $82, $20, $8d, $22, $8d, $1b, $8d, $80, $23, $8d, $82, $18, $8d, $00, $9d, $1c, $8d, $1e, $8d, $1c
	.byte $8d, $18, $8d, $00, $8d, $22, $8d, $80, $23, $8d, $92, $18, $8d, $80, $23, $8d, $92, $18, $8d, $00, $8d, $80, $23, $8d
	.byte $82, $1d, $8d, $16, $8d, $80, $1f, $8d, $82, $18, $8d, $00, $8d, $96, $14, $bd, $82, $1e, $8d, $80, $20, $8d
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $41, $38
	.word .Lfixed_song0ref232
	.byte $42
	.word .Lfixed_song0ch3loop
.Lfixed_song0ch4:
.Lfixed_song0ch4loop:
.Lfixed_song0ref327:
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff
	.byte $41, $10
	.word .Lfixed_song0ref327
	.byte $42
	.word .Lfixed_song0ch4loop
.Lfixed_song1ch0:
.Lfixed_song1ch0loop:
	.byte $47, .Lfixed_tempo_env_1_mid@mos16lo, .Lfixed_tempo_env_1_mid@mos16hi, $9e, $0b, $dd, $12, $dd, $1c, $bd, $48, $19, $dd, $14, $ff
	.byte $8d, $00, $8d, $48, $10, $dd, $12, $dd, $17, $bd, $48, $14, $ff, $ed, $00, $8d, $48, $ff, $ff, $48, $ff, $ff, $48, $ff
	.byte $ff, $48, $ff, $ff, $48, $a0, $1e, $fd, $19, $fd, $48, $1c, $bd, $23, $a5, $1e, $85, $23, $85, $1e, $85, $20, $95, $00
	.byte $85, $20, $9d, $19, $bd, $48, $00, $9d, $86, $10, $dd, $12, $dd, $17, $9d, $48, $00, $9d, $14, $bd, $14, $bd, $08, $bd
	.byte $00, $9d, $48, $9c, $23, $ed, $50, $0c, $2f, $2c, $8d, $25, $bd, $28, $9d, $23, $9d, $48
.Lfixed_song1ref107:
	.byte $2c, $9d, $23, $9d, $28, $9d, $23, $9d, $2a, $f5, $00, $85, $48
.Lfixed_song1ref120:
	.byte $23, $bd, $2c, $9d, $20, $9d, $25, $bd, $28, $9d, $1c, $9d, $48, $1e, $bd, $20, $cd, $50, $03, $2c, $2a, $bd, $1e, $ad
	.byte $48, $00, $ff, $fd, $48, $ff, $ff, $48, $ff, $ff, $48, $ff, $ff, $48, $98, $2a, $89, $00, $81, $2a, $8d, $2a, $8d, $1e
	.byte $8d, $23, $9d, $19, $9d, $00, $9d, $19, $b5, $17, $a5, $48, $28, $8d, $28, $89, $00, $81, $28, $8d, $28, $89, $00, $81
	.byte $23, $9d, $25, $9d, $8a, $19, $8d, $98, $2a, $8d, $2f, $8d, $25, $8d, $1e, $9d, $17, $99, $00, $81, $42
	.word .Lfixed_song1ch0loop
.Lfixed_song1ch1:
.Lfixed_song1ch1loop:
	.byte $86, $0b, $dd, $12, $dd, $1c, $bd, $19, $dd, $14, $ff, $8d, $00, $8d, $10, $dd, $12, $dd, $17, $bd, $14, $ff, $ed, $00
.Lfixed_song1ref240:
	.byte $8d, $8c
.Lfixed_song1ref242:
	.byte $2f, $8d, $38, $8d, $8a, $2f, $8d, $38, $8d, $94, $2f, $8d, $38, $8d, $2f, $8d, $38, $8d, $8c, $23, $8d, $2c, $8d, $8a
	.byte $23, $8d, $2c, $8d, $8c, $19, $8d, $25, $8d, $8a, $19, $8d, $25, $8d, $8c, $1c, $8d, $28, $8d, $8a, $1c, $8d, $28, $8d
	.byte $94, $1c, $8d, $28, $8d, $8c, $2a, $8d, $31, $8d, $8a, $2a, $8d, $31, $8d, $2a, $8d, $31, $8d, $94, $2a, $8d, $31, $8d
	.byte $2a, $8d, $31
	.byte $41, $40
	.word .Lfixed_song1ref240
	.byte $8d, $8c, $1e, $fd, $19, $fd, $1c, $bd, $23, $a5, $8a, $1e, $85, $8c, $23, $85, $8a, $1e, $85, $8c, $20, $95, $00, $85
	.byte $20, $9d, $19, $bd, $1e, $cd, $00, $ad, $19, $cd, $00, $9d, $1e, $8d, $25, $9d, $23, $9d, $17, $9d, $12, $9d, $1e, $9d
	.byte $1c, $9d, $19, $ad, $00, $8d, $23, $ed, $50, $0c, $2f, $2c, $8d, $25, $bd, $28, $9d, $23, $9d
	.byte $41, $0c
	.word .Lfixed_song1ref107
	.byte $41, $0c
	.word .Lfixed_song1ref120
	.byte $1e, $bd, $20, $cd, $50, $03, $2c, $2a, $bd, $1e, $ad
	.byte $41, $3f
	.word .Lfixed_song1ref242
	.byte $41, $40
	.word .Lfixed_song1ref240
	.byte $8d, $36, $89, $00, $81, $8a, $36, $89, $00, $81, $36, $89, $00, $81, $8c, $2a, $8d, $2f, $9d, $25, $9d, $00, $9d, $25
	.byte $b5, $23, $a5, $94, $34, $89, $00, $81, $8a, $34, $89, $00, $81, $34, $89, $00, $81, $8c, $34, $89, $00, $81, $2f, $9d
	.byte $94, $19, $9d, $00, $8d, $8c, $36, $8d, $2f, $8d, $25, $8d, $2a, $9d, $8a, $23, $99, $00, $81, $42
	.word .Lfixed_song1ch1loop
.Lfixed_song1ch2:
.Lfixed_song1ch2loop:
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $9a
.Lfixed_song1ref490:
	.byte $14, $ad, $00, $8d, $14, $ad, $19, $8d, $1e, $ad, $00, $8d, $1e, $ad, $00, $8d, $10, $a5, $00, $85, $14, $8d, $19, $9d
	.byte $25, $ad, $14, $8d, $17, $8d, $19, $8d, $17, $8d, $1c, $ab, $00
	.byte $41, $25
	.word .Lfixed_song1ref490
	.byte $41, $25
	.word .Lfixed_song1ref490
	.byte $ff, $ff, $ff, $ff
.Lfixed_song1ref537:
	.byte $17, $9d, $1c, $9d, $17, $9d, $1e, $9d, $00, $9d, $1e, $9d, $1c, $9d, $19, $9d, $17, $9d, $1c, $9d, $17, $9d, $1e, $9d
	.byte $00, $9d, $20, $9d, $1e, $9d, $1c, $9d
	.byte $41, $20
	.word .Lfixed_song1ref537
	.byte $41, $25
	.word .Lfixed_song1ref490
	.byte $41, $25
	.word .Lfixed_song1ref490
	.byte $41, $25
	.word .Lfixed_song1ref490
	.byte $42
	.word .Lfixed_song1ch2loop
.Lfixed_song1ch3:
.Lfixed_song1ch3loop:
.Lfixed_song1ref585:
	.byte $82, $14, $8d, $00, $8d, $80, $14, $8d, $00, $8d, $84, $19, $9d, $80, $14, $8d, $00, $8d, $82, $14, $8d, $00, $ad, $84
	.byte $19, $9d, $80, $14, $8d, $00, $8d
	.byte $41, $16
	.word .Lfixed_song1ref585
	.byte $84, $19, $8d
	.byte $41, $18
	.word .Lfixed_song1ref585
	.byte $41, $16
	.word .Lfixed_song1ref585
	.byte $84
.Lfixed_song1ref629:
	.byte $19
.Lfixed_song1ref630:
	.byte $8d, $8e, $14, $9d, $00, $9d, $84, $19, $9d, $00, $8d, $80, $14, $8d, $8e, $14, $9d, $14, $9d, $84, $19, $9d, $80, $14
	.byte $8d, $00, $8d, $8e, $14, $9d, $00, $8d, $80, $14, $8d, $84, $19, $9d, $8e, $14, $9d, $00, $9d, $14, $9d, $84, $19, $9d
	.byte $00, $8d
	.byte $41, $28
	.word .Lfixed_song1ref629
	.byte $41, $28
	.word .Lfixed_song1ref629
	.byte $19, $8d
	.byte $41, $18
	.word .Lfixed_song1ref585
	.byte $41, $16
	.word .Lfixed_song1ref585
	.byte $84, $19
.Lfixed_song1ref696:
	.byte $8d, $82, $14, $8d, $90, $1b, $8d, $00, $8d, $1b, $8d, $84, $19, $9d, $90, $1b, $8d, $00, $8d, $82, $14, $8d, $00, $8d
	.byte $90, $1b, $8d, $1b, $8d, $84, $19, $9d, $90, $1b, $8d, $00
	.byte $41, $1c
	.word .Lfixed_song1ref696
	.byte $41, $1c
	.word .Lfixed_song1ref696
	.byte $41, $1c
	.word .Lfixed_song1ref696
	.byte $41, $27
	.word .Lfixed_song1ref630
	.byte $41, $28
	.word .Lfixed_song1ref629
	.byte $19, $8d
	.byte $41, $18
	.word .Lfixed_song1ref585
	.byte $41, $16
	.word .Lfixed_song1ref585
	.byte $84, $19, $8d, $42
	.word .Lfixed_song1ch3loop
.Lfixed_song1ch4:
.Lfixed_song1ch4loop:
.Lfixed_song1ref762:
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff
	.byte $41, $0c
	.word .Lfixed_song1ref762
	.byte $41, $0c
	.word .Lfixed_song1ref762
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $42
	.word .Lfixed_song1ch4loop
.section .prg_rom_5.sound,"a"
nesSongs_engine:
	.byte 4
	.word .Lengine_instruments
	.word .Lengine_samples-4
	.word .Lengine_song0ch0
	.word .Lengine_song0ch1
	.word .Lengine_song0ch2
	.word .Lengine_song0ch3
	.word .Lengine_song0ch4
	.byte .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi, 0, 0
	.word .Lengine_song1ch0
	.word .Lengine_song1ch1
	.word .Lengine_song1ch2
	.word .Lengine_song1ch3
	.word .Lengine_song1ch4
	.byte .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi, 0, 0
	.word .Lengine_song2ch0
	.word .Lengine_song2ch1
	.word .Lengine_song2ch2
	.word .Lengine_song2ch3
	.word .Lengine_song2ch4
	.byte .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi, 0, 0
	.word .Lengine_song3ch0
	.word .Lengine_song3ch1
	.word .Lengine_song3ch2
	.word .Lengine_song3ch3
	.word .Lengine_song3ch4
	.byte .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi, 0, 0
.Lengine_instruments:
	.word .Lengine_env22,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 00 : PICO-8 1
	.word .Lengine_env18,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 01 : PICO-8 29
	.word .Lengine_env2,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 02 : PICO-8 27
	.word .Lengine_env29,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 03 : PICO-8 31
	.word .Lengine_env25,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 04 : PICO-8 30
	.word .Lengine_env2,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 05 : PICO-8 35
	.word .Lengine_env34,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 06 : PICO-8 6
	.word .Lengine_env5,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 07 : PICO-8 36
	.word .Lengine_env22,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 08 : PICO-8 3
	.word .Lengine_env16,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 09 : PICO-8 34
	.word .Lengine_env4,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 0a : PICO-8 2
	.word .Lengine_env4,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 0b : PICO-8 7
	.word .Lengine_env8,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 0c : PICO-8 0
	.word .Lengine_env6,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 0d : PICO-8 4
	.word .Lengine_env14,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 0e : PICO-8 32
	.word .Lengine_env4,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 0f : PICO-8 39
	.word .Lengine_env8,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 10 : PICO-8 8
	.word .Lengine_env28,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 11 : PICO-8 5
	.word .Lengine_env32,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 12 : PICO-8 22
	.word .Lengine_env1,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 13 : PICO-8 23
	.word .Lengine_env17,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 14 : PICO-8 33
	.word .Lengine_env6,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 15 : PICO-8 38
	.word .Lengine_env22,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 16 : PICO-8 10
	.word .Lengine_env8,.Lengine_env10,.Lengine_env19,.Lengine_env23 ; 17 : PICO-8 9
	.word .Lengine_env8,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 18 : PICO-8 40
	.word .Lengine_env30,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 19 : PICO-8 43
	.word .Lengine_env15,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 1a : PICO-8 42
	.word .Lengine_env22,.Lengine_env10,.Lengine_env19,.Lengine_env27 ; 1b : PICO-8 14
	.word .Lengine_env4,.Lengine_env10,.Lengine_env19,.Lengine_env27 ; 1c : PICO-8 13
	.word .Lengine_env26,.Lengine_env10,.Lengine_env21,.Lengine_env0 ; 1d : PICO-8 41
	.word .Lengine_env18,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 1e : PICO-8 37
	.word .Lengine_env6,.Lengine_env10,.Lengine_env19,.Lengine_env23 ; 1f : PICO-8 18
	.word .Lengine_env22,.Lengine_env10,.Lengine_env21,.Lengine_env23 ; 20 : PICO-8 12
	.word .Lengine_env7,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 21 : PICO-8 46
	.word .Lengine_env20,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 22 : PICO-8 47
	.word .Lengine_env6,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 23 : PICO-8 25
	.word .Lengine_env8,.Lengine_env10,.Lengine_env19,.Lengine_env13 ; 24 : PICO-8 11
	.word .Lengine_env4,.Lengine_env10,.Lengine_env19,.Lengine_env33 ; 25 : PICO-8 15
	.word .Lengine_env8,.Lengine_env10,.Lengine_env19,.Lengine_env27 ; 26 : PICO-8 17
	.word .Lengine_env4,.Lengine_env10,.Lengine_env24,.Lengine_env33 ; 27 : PICO-8 26
	.word .Lengine_env12,.Lengine_env10,.Lengine_env24,.Lengine_env0 ; 28 : PICO-8 24
	.word .Lengine_env22,.Lengine_env10,.Lengine_env19,.Lengine_env33 ; 29 : PICO-8 16
	.word .Lengine_env6,.Lengine_env10,.Lengine_env24,.Lengine_env27 ; 2a : PICO-8 44
	.word .Lengine_env8,.Lengine_env10,.Lengine_env24,.Lengine_env27 ; 2b : PICO-8 45
	.word .Lengine_env31,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 2c : PICO-8 28
	.word .Lengine_env6,.Lengine_env10,.Lengine_env19,.Lengine_env13 ; 2d : PICO-8 19
	.word .Lengine_env4,.Lengine_env10,.Lengine_env19,.Lengine_env23 ; 2e : PICO-8 20
	.word .Lengine_env3,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 2f : start Celeste title lead soft
	.word .Lengine_env22,.Lengine_env10,.Lengine_env19,.Lengine_env23 ; 30 : PICO-8 21
	.word .Lengine_env35,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 31 : start Celeste title lead
	.word .Lengine_env9,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 32 : start Celeste title medium
	.word .Lengine_env11,.Lengine_env10,.Lengine_env19,.Lengine_env0 ; 33 : start Celeste title lead soft 2
.Lengine_env0:
	.byte $00,$c0,$7f,$00,$02
.Lengine_env1:
	.byte $00,$c5,$03,$c4,$02,$c3,$02,$c2,$02,$c1,$02,$c0,$00,$0b
.Lengine_env2:
	.byte $00,$c9,$c8,$c7,$c6,$c5,$c4,$c3,$c2,$c0,$00,$09
.Lengine_env3:
	.byte $00,$c6,$c5,$c4,$c2,$c1,$06,$c0,$04,$c1,$c4,$c4,$c3,$c2,$c1,$c0,$00,$0f
.Lengine_env4:
	.byte $00,$c5,$7f,$00,$02
.Lengine_env5:
	.byte $00,$c5,$c5,$c4,$c4,$c3,$c2,$c2,$c1,$c0,$00,$09
.Lengine_env6:
	.byte $00,$cc,$7f,$00,$02
.Lengine_env7:
	.byte $00,$c5,$06,$c4,$05,$c3,$06,$c2,$05,$c1,$05,$c0,$00,$0b
.Lengine_env8:
	.byte $00,$c9,$7f,$00,$02
.Lengine_env9:
	.byte $00,$ca,$c8,$c6,$c3,$c1,$06,$c0,$04,$c2,$c6,$c6,$c4,$c2,$c1,$c0,$00,$0f
.Lengine_env10:
	.byte $c0,$7f,$00,$01
.Lengine_env11:
	.byte $00,$c4,$c3,$c2,$c1,$07,$c0,$04,$c1,$c3,$c3,$c2,$c1,$c0,$00,$0d
.Lengine_env12:
	.byte $00,$c2,$07,$c1,$07,$c0,$00,$05
.Lengine_env13:
	.byte $00,$c0,$03,$be,$02,$be,$00,$01
.Lengine_env14:
	.byte $00,$c9,$c7,$c5,$c3,$c0,$00,$05
.Lengine_env15:
	.byte $00,$c0,$02,$c1,$02,$c2,$02,$c3,$02,$c4,$02,$c5,$00,$0b
.Lengine_env16:
	.byte $00,$cc,$cb,$c9,$c8,$c6,$c5,$c3,$c2,$c0,$00,$09
.Lengine_env17:
	.byte $00,$c2,$c2,$c1,$c1,$c0,$00,$05
.Lengine_env18:
	.byte $00,$c2,$03,$c1,$03,$c0,$00,$05
.Lengine_env19:
	.byte $7f,$00,$00
.Lengine_env20:
	.byte $00,$c2,$0f,$c1,$0f,$c0,$00,$05
.Lengine_env21:
	.byte $c2,$7f,$00,$00
.Lengine_env22:
	.byte $00,$c2,$7f,$00,$02
.Lengine_env23:
	.byte $00,$c0,$03,$bf,$02,$bf,$00,$01
.Lengine_env24:
	.byte $c1,$7f,$00,$00
.Lengine_env25:
	.byte $00,$cc,$c9,$c6,$c3,$c0,$00,$05
.Lengine_env26:
	.byte $00,$c0,$06,$c1,$07,$c2,$00,$05
.Lengine_env27:
	.byte $00,$c0,$03,$bd,$02,$bd,$00,$01
.Lengine_env28:
	.byte $00,$c5,$c5,$c4,$c3,$c2,$c1,$c0,$00,$07
.Lengine_env29:
	.byte $00,$c5,$c4,$c3,$c2,$c0,$00,$05
.Lengine_env30:
	.byte $00,$cc,$cc,$cb,$ca,$c9,$c9,$c8,$c7,$c6,$c6,$c5,$c4,$c3,$c3,$c2,$c1,$c0,$00,$11
.Lengine_env31:
	.byte $00,$cf,$05,$c0,$00,$03
.Lengine_env32:
	.byte $00,$c9,$c9,$c8,$c8,$c7,$c7,$c6,$c6,$c5,$c4,$c4,$c3,$c3,$c2,$c2,$c1,$c0,$00,$11
.Lengine_env33:
	.byte $00,$c0,$03,$bc,$02,$bc,$00,$01
.Lengine_env34:
	.byte $00,$c2,$02,$c1,$02,$c0,$00,$05
.Lengine_env35:
	.byte $00,$cf,$cd,$c9,$c5,$c2,$c1,$05,$c0,$04,$c3,$c8,$c8,$c6,$c3,$c1,$c0,$00,$10
.Lengine_samples:
.Lengine_tempo_env_1_mid:
	.byte $03,$05,$80
.Lengine_song0ch0:
.Lengine_song0ch0loop:
	.byte $47, .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi
.Lengine_song0ref5:
	.byte $98, $2a, $95, $80, $36, $95, $94, $2a, $95, $80, $36, $95, $94, $2a, $95, $80, $38, $85, $48, $8f, $90, $2a, $95, $80
	.byte $38, $95, $98, $23, $95, $80, $36, $95, $94, $23, $8d, $48, $87, $98, $28, $95, $80, $3d, $95, $94, $28, $95, $80, $3d
	.byte $95, $90, $28, $95, $48, $98, $2f, $95, $80, $36, $95, $94, $2f, $95, $80, $36, $95, $94, $2f, $95, $80, $38, $85, $48
	.byte $8f, $90, $2f, $95, $80, $38, $95, $90, $2f, $95, $94, $25, $95, $98, $2c, $8d, $48, $87, $80, $36, $95, $98, $2a, $95
	.byte $80, $3d, $95, $94, $2a, $95, $80, $3d, $95, $48
	.byte $41, $44
	.word .Lengine_song0ref5
.Lengine_song0ref114:
	.byte $48, $98, $25, $89, $80, $31, $89, $98, $2c, $89, $80, $31, $89, $94, $25, $89, $00, $89, $2c, $89, $00, $89, $90, $25
	.byte $89, $80, $3b, $89, $90, $2c, $85, $48, $83, $80, $3b, $89, $90, $25, $89, $80, $36, $89, $90, $2c, $89, $80, $36, $89
	.byte $98, $1e, $89, $80, $34, $89, $98, $25, $89, $80, $3d, $89, $94, $1e, $89, $80, $38, $81, $48, $87, $94, $25, $89, $00
	.byte $89, $90, $1e, $89, $00, $89, $25, $89, $80, $2f, $89, $90, $1e, $89, $80, $2f, $89, $90, $25, $89, $00, $89
	.byte $41, $42
	.word .Lengine_song0ref114
	.byte $41, $42
	.word .Lengine_song0ref114
	.byte $41, $42
	.word .Lengine_song0ref114
.Lengine_song0ref217:
	.byte $48, $9a, $25, $95, $ae, $25, $95, $ac, $3b, $95, $a0, $19, $89, $ac, $3b, $89, $36, $95, $a0, $19, $85, $48, $83, $ac
	.byte $36, $89, $a0, $19, $89, $00, $a1, $9a, $20, $95, $c8, $20, $95, $00, $8d, $48, $87, $a0, $19, $89, $00, $89, $9a, $23
	.byte $95, $ae, $23, $95, $c0, $38, $a1, $00, $89
	.byte $41, $28
	.word .Lengine_song0ref217
	.byte $48, $9a, $25, $95, $ae, $25, $95, $ac, $3b, $95, $cc, $19, $89, $ac, $3b, $89, $36, $95, $cc, $19, $85, $48, $83, $ac
	.byte $36, $89, $a0, $19, $89, $00, $a1, $9a, $23, $89, $be, $23, $89, $ae, $23, $89, $00, $89, $9a, $20, $89, $da, $20, $81
	.byte $48, $87, $c8, $20, $89, $00, $89, $9a, $23, $89, $be, $23, $89, $ae, $23, $89, $00, $89, $9a, $28, $89, $be, $28, $89
	.byte $ae, $28, $89, $00, $89, $48, $9a, $25, $95, $be, $25, $95, $ae, $25, $95, $dc, $25, $95, $e0, $25, $95, $00, $85, $48
	.byte $d7, $ac, $2f, $95, $36, $8d, $48, $87, $50, $04, $42, $40, $89, $34, $89, $2c, $a1, $00, $89, $31, $89, $c0, $31, $a1
	.byte $42
	.word .Lengine_song0ch0loop
.Lengine_song0ch4:
.Lengine_song0ch1:
.Lengine_song0ch1loop:
.Lengine_song0ref402:
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff
	.byte $41, $12
	.word .Lengine_song0ref402
	.byte $42
	.word .Lengine_song0ch1loop
.Lengine_song0ch2:
.Lengine_song0ch2loop:
	.byte $9a
.Lengine_song0ref428:
	.byte $12, $f5, $00, $85, $8f, $12, $95, $14, $95, $17, $bd, $87, $00, $95, $17, $95, $00, $95, $17, $95, $10, $95, $12, $c5
	.byte $00, $95, $12, $9d, $a7, $00, $95, $17, $95, $14, $95, $19, $8d, $9f, $1c, $95, $00, $95, $17, $95, $14, $95
	.byte $41, $2e
	.word .Lengine_song0ref428
.Lengine_song0ref477:
	.byte $19, $95, $a0, $19, $ad, $00, $95, $9a, $1e, $95, $a0, $1e, $85, $a7, $00, $95, $9a, $19, $95, $a0, $19, $95, $9a, $50
	.byte $f4, $25, $28, $8d, $87, $a0, $1c, $95, $9a, $20, $95, $a0, $20, $95, $9a, $17, $95, $a0, $17, $95, $9a, $19, $95, $a0
	.byte $19, $ad, $00, $95, $9a, $1c, $95, $a0, $1c, $85, $a7, $00, $95, $9a, $17, $95, $a0, $17, $a5, $87, $00, $95, $9a, $1e
	.byte $95, $a0, $1e, $95, $9a, $17, $95, $a0, $17, $95, $9a
	.byte $41, $1a
	.word .Lengine_song0ref477
	.byte $9a, $1c, $95, $a0, $1c, $95, $9a, $19, $ad, $a0, $19, $c5, $96, $19, $85, $8f, $00, $ed, $ff
.Lengine_song0ref582:
	.byte $b8, $19, $95, $b6, $19, $b9, $00, $89, $b8, $19, $95, $b6, $19, $85, $b3, $00, $89, $ca, $14, $95, $d2, $14, $a5, $93
	.byte $00, $89, $b8, $17, $95, $b6, $17, $b9, $00, $89
	.byte $41, $1a
	.word .Lengine_song0ref582
	.byte $96, $19, $95, $80, $19, $b9, $00, $89, $96, $19, $95, $80, $19, $85, $b3, $00, $89, $96, $17, $89, $80, $17, $89, $96
	.byte $20, $89, $80, $20, $89, $96, $14, $89, $80, $14, $81, $93, $00, $89, $96, $17, $89, $80, $17, $95, $00, $89, $96, $1c
	.byte $89, $80, $1c, $95, $00, $89, $96, $19, $a1, $80, $19, $d1, $00, $85, $ff, $cf, $96, $17, $95, $80, $50, $50, $23, $1c
	.byte $89, $10, $89, $42
	.word .Lengine_song0ch2loop
.Lengine_song0ch3:
.Lengine_song0ch3loop:
.Lengine_song0ref698:
	.byte $a2, $13, $89, $00, $89, $8c, $13, $89, $00, $89, $13, $89, $00, $a1, $96, $11, $95, $80, $11, $85, $9b, $00, $89, $8c
	.byte $13, $89, $00, $89, $a2, $13, $89, $00, $89, $8c, $13, $89, $00, $89, $13, $89, $00, $81, $9f, $96, $11, $95, $80, $11
	.byte $a1, $00, $89, $8c, $13, $89, $00, $89
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $41, $2e
	.word .Lengine_song0ref698
	.byte $42
	.word .Lengine_song0ch3loop
.Lengine_song1ch0:
.Lengine_song1ch0loop:
	.byte $47, .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi
.Lengine_song1ref5:
	.byte $88, $25, $85, $31, $85, $86, $25, $85, $31, $85, $9c, $1c, $85, $28, $85, $88, $20, $85, $2c, $85, $86, $20, $85, $2c
	.byte $85, $20, $85, $2c, $85, $a8, $20, $85, $2c, $85, $20, $85, $2c, $85, $48, $88, $1c, $85, $28, $85, $86, $1c, $85, $28
	.byte $85, $1c, $85, $28, $85, $88, $1e, $85, $2a, $85, $86, $1e, $85, $2a, $85, $1e, $85, $2a, $85, $88, $20, $85, $2c, $85
	.byte $86, $20, $85, $2c, $85, $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
.Lengine_song1ref118:
	.byte $48, $aa, $20, $85, $2c, $85, $9e, $20, $85, $2c, $85, $b0, $19, $85, $25, $85, $aa, $1c, $85, $28, $85, $9e, $1c, $85
	.byte $28, $85, $aa, $19, $85, $25, $85, $9e, $19, $85, $25, $85, $19, $85, $25, $85, $48, $aa, $1c, $85, $28, $85, $9e, $1c
	.byte $85, $28, $85, $1e, $85, $2a, $85, $ac, $1e, $85, $2a, $85, $aa, $20, $85, $2c, $85, $9e, $20, $85, $2c, $85, $20, $85
	.byte $2c, $85, $b0, $1c, $85, $28, $85
	.byte $41, $40
	.word .Lengine_song1ref118
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref5
	.byte $41, $40
	.word .Lengine_song1ref118
	.byte $41, $40
	.word .Lengine_song1ref118
	.byte $48, $9e, $2a, $dd, $50, $fd, $36, $38, $9d, $48, $ba, $2a, $9d, $ac, $50, $fd, $36, $38, $9d, $ba, $2a, $9d, $ac, $50
	.byte $fd, $36, $38, $9d, $48, $b4, $34, $9d, $9e, $50, $03, $40, $3d, $9d, $b4, $2f, $9d, $9e, $2f, $9d, $48, $b4, $31, $9d
	.byte $9e, $31, $9d, $50, $05, $3d, $38, $9d, $2c, $9d, $48, $b4, $2f, $9d, $9e, $2f, $bd, $50, $fe, $3b, $3d, $9d, $48, $ba
	.byte $2f, $9d, $ac, $50, $fe, $3b, $3d, $9d, $ba, $2f, $9d, $ac, $50, $fe, $3b, $3d, $9d, $48, $b4, $2c, $9d, $9e, $50, $fd
	.byte $38, $3b, $9d, $b4, $2c, $9d, $ac, $50, $fd, $38, $3b, $9d, $48, $b4, $2c, $9d, $9e, $2c, $9d, $50, $03, $38, $36, $9d
	.byte $c0, $2a, $9d, $48, $a8
.Lengine_song1ref339:
	.byte $25, $85, $25, $85, $25, $85, $25, $85, $86, $25, $85, $25, $85, $25, $85, $25, $85, $9c, $25, $85, $25, $85, $25, $85
	.byte $25, $85, $88, $25, $85, $00, $85, $25, $85, $00, $85, $48, $9c, $25, $85, $00, $85, $25, $85, $00, $85, $25, $85, $00
	.byte $85, $25, $85, $00, $85, $86, $25, $85, $00, $85, $25, $85, $00, $85, $a8, $25, $85, $00, $85, $25, $85, $00, $85, $48
	.byte $41, $40
	.word .Lengine_song1ref339
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref339
	.byte $48
	.byte $41, $40
	.word .Lengine_song1ref339
.Lengine_song1ref422:
	.byte $48, $20, $85, $20, $85, $20, $85, $20, $85, $86, $20, $85, $20, $85, $20, $85, $20, $85, $9c, $20, $85, $20, $85, $20
	.byte $85, $20, $85, $88, $20, $85, $00, $85, $20, $85, $00, $85, $48, $9c, $20, $85, $00, $85, $20, $85, $00, $85, $20, $85
	.byte $00, $85, $20, $85, $00, $85, $86, $20, $85, $00, $85, $20, $85, $00, $85, $a8, $20, $85, $00, $85, $20, $85, $00, $85
	.byte $41, $40
	.word .Lengine_song1ref422
	.byte $41, $40
	.word .Lengine_song1ref422
	.byte $41, $40
	.word .Lengine_song1ref422
	.byte $42
	.word .Lengine_song1ch0loop
.Lengine_song1ch1:
.Lengine_song1ch1loop:
.Lengine_song1ref507:
	.byte $a4, $0d, $9d, $0d, $9d, $0d, $9d, $0d, $9d, $a6, $0d, $9d, $0d, $9d, $0d, $9d, $94, $50, $0e, $19, $17, $9d, $a4, $10
	.byte $9d, $10, $9d, $10, $9d, $10, $9d, $a6, $10, $9d, $10, $9d, $10, $9d, $94, $50, $e2, $1c, $23, $9d, $a4, $14, $9d, $14
	.byte $9d, $14, $9d, $14, $9d, $a6, $14, $9d, $14, $9d, $14, $9d, $14, $9d, $d0, $14, $9d, $94, $08, $9d, $c6, $17, $9d, $98
	.byte $50, $0c, $23, $20, $9d, $14, $9d, $ce, $14, $9d, $98, $10, $bd
	.byte $41, $3e
	.word .Lengine_song1ref507
.Lengine_song1ref595:
	.byte $92, $08, $8d, $8a, $08, $8d, $08, $8d, $8e, $08, $8d, $8a, $10, $8d, $10, $8d, $92, $0d, $8d, $8a, $0d, $8d, $0d, $8d
	.byte $8e, $0d, $8d, $0d, $8d, $bc, $0d, $8d, $92, $08, $8d, $8a, $08, $8d, $08, $8d, $8e, $08, $8d, $92, $08, $8d, $8a, $08
	.byte $8d, $08, $8d, $8e, $08, $8d, $8a, $0d, $8d, $0d
.Lengine_song1ref653:
	.byte $8d
.Lengine_song1ref654:
	.byte $92, $12, $8d, $8a, $12, $8d, $12, $8d, $8e, $12, $8d, $8a, $14, $8d, $14, $8d, $92, $17, $8d, $8a, $17, $8d, $17, $8d
	.byte $8e, $17, $8d
	.byte $41, $40
	.word .Lengine_song1ref595
	.byte $41, $40
	.word .Lengine_song1ref595
	.byte $41, $40
	.word .Lengine_song1ref595
	.byte $41, $0c
	.word .Lengine_song1ref654
.Lengine_song1ref693:
	.byte $92, $19, $8d, $8a, $19, $8d, $19, $8d, $8e, $19, $8d, $8a, $1e, $8d, $1e, $8d, $10, $8d, $8e, $19, $8d, $92, $14, $8d
	.byte $8a, $17, $8d, $92, $10, $8d, $8a, $10, $8d, $10, $8d, $8e, $10, $8d, $8a, $12, $8d, $12, $8d, $92, $17, $8d, $8a, $17
	.byte $8d, $17, $8d, $8e, $17, $8d, $8a, $1c, $8d, $1c, $8d, $92, $23, $8d, $8e, $20, $8d, $8a, $19, $8d, $8e, $14
	.byte $41, $0d
	.word .Lengine_song1ref653
	.byte $41, $33
	.word .Lengine_song1ref693
	.byte $8d
.Lengine_song1ref770:
	.byte $b2, $0d, $9d, $a4, $0d, $9d, $0d, $9d, $a6, $0d, $9d, $0d, $9d, $a4, $0b, $9d, $0b, $9d, $a6, $0b, $9d, $b2, $10, $9d
	.byte $a4, $10, $9d, $10, $9d, $a6, $10, $9d, $10, $9d, $a4, $0d, $9d, $0d, $9d, $a6, $0d, $9d
	.byte $41, $1a
	.word .Lengine_song1ref770
	.byte $a4, $12, $9d, $12, $9d, $a6, $12
.Lengine_song1ref822:
	.byte $9d, $b2, $14, $9d, $a4, $14, $9d, $14, $9d, $a6, $14, $9d, $14, $9d, $a4, $12, $9d, $12, $9d, $a6, $12, $9d, $b2, $17
	.byte $9d, $a4, $17, $9d, $17, $9d, $a6, $17, $9d, $17, $9d, $a4, $14, $9d, $14, $9d, $a6, $14
	.byte $41, $0b
	.word .Lengine_song1ref822
	.byte $a4, $10, $9d, $10, $9d, $a6, $10, $9d, $98, $0d, $9d, $94, $50, $e5, $19, $1e, $9d, $a4, $17, $9d, $a6, $10, $9d, $d4
	.byte $17, $9d, $d6, $17, $9d, $c6, $0d, $9d, $a4, $0d, $9d, $42
	.word .Lengine_song1ch1loop
.Lengine_song1ch2:
.Lengine_song1ch2loop:
	.byte $8f, $d8
.Lengine_song1ref908:
	.byte $0e, $8d, $0e, $8d, $00, $8d, $0e, $8d, $00, $9d, $0e
.Lengine_song1ref919:
	.byte $8d
.Lengine_song1ref920:
	.byte $0e, $8d, $00, $8d, $0e, $8d, $00, $ad, $0e, $8d, $00, $8d, $8f
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $18
	.word .Lengine_song1ref908
.Lengine_song1ref954:
	.byte $0e, $8d, $0e, $8d, $0e, $8d, $00, $bd, $0e, $8d, $0e, $8d, $00, $8d, $0e, $8d, $00, $cd
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $12
	.word .Lengine_song1ref954
	.byte $41, $0c
	.word .Lengine_song1ref920
.Lengine_song1ref996:
	.byte $0e, $8d, $00, $9d, $0e, $8d, $00, $9d, $0e, $8d, $00
	.byte $41, $0d
	.word .Lengine_song1ref919
	.byte $41, $0b
	.word .Lengine_song1ref996
	.byte $41, $0d
	.word .Lengine_song1ref919
	.byte $41, $0b
	.word .Lengine_song1ref996
	.byte $41, $0d
	.word .Lengine_song1ref919
	.byte $41, $0b
	.word .Lengine_song1ref996
	.byte $8d, $8f
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $19
	.word .Lengine_song1ref908
	.byte $41, $18
	.word .Lengine_song1ref908
	.byte $42
	.word .Lengine_song1ch2loop
.Lengine_song1ch3:
.Lengine_song1ch3loop:
.Lengine_song1ref1055:
	.byte $84, $10, $8d, $00, $9d, $82, $13, $8d, $00, $8d, $13, $8d, $84, $10, $8d, $00, $8d, $8f, $82, $13, $8d, $00, $8d, $13
	.byte $8d, $84, $10, $8d, $82, $13, $8d, $00, $8d, $13, $8d
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
.Lengine_song1ref1111:
	.byte $00, $ad, $13, $8d, $84, $10, $8d, $82, $13, $8d, $13, $8d, $00, $8d, $8f, $13, $8d, $00, $8d, $13, $8d, $84, $10, $8d
	.byte $82, $13, $8d, $84, $10, $8d, $82, $13, $8d
	.byte $41, $1b
	.word .Lengine_song1ref1111
	.byte $41, $1b
	.word .Lengine_song1ref1111
	.byte $41, $1b
	.word .Lengine_song1ref1111
	.byte $41, $1b
	.word .Lengine_song1ref1111
	.byte $41, $1b
	.word .Lengine_song1ref1111
	.byte $41, $1b
	.word .Lengine_song1ref1111
	.byte $41, $1b
	.word .Lengine_song1ref1111
.Lengine_song1ref1165:
	.byte $00, $8d, $84, $10, $8d, $00, $8d, $82, $13, $8d, $84, $10, $8d, $82, $13, $8d, $00, $8d, $13, $8d, $00, $8d, $13, $8d
	.byte $84, $10, $8d, $00, $8d, $10, $8d, $82, $13, $8d, $00, $8d, $13, $8d
	.byte $41, $20
	.word .Lengine_song1ref1165
	.byte $41, $20
	.word .Lengine_song1ref1165
	.byte $41, $20
	.word .Lengine_song1ref1165
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $41, $1d
	.word .Lengine_song1ref1055
	.byte $42
	.word .Lengine_song1ch3loop
.Lengine_song1ch4:
.Lengine_song1ch4loop:
.Lengine_song1ref1240:
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff
	.byte $41, $0b
	.word .Lengine_song1ref1240
	.byte $41, $0b
	.word .Lengine_song1ref1240
	.byte $41, $0b
	.word .Lengine_song1ref1240
	.byte $41, $0b
	.word .Lengine_song1ref1240
	.byte $ff, $42
	.word .Lengine_song1ch4loop
.Lengine_song2ch0:
.Lengine_song2ch0loop:
	.byte $47, .Lengine_tempo_env_1_mid@mos16lo, .Lengine_tempo_env_1_mid@mos16hi, $ff, $48, $ff, $48, $ff, $48, $ff, $48, $ff, $48, $ff, $48
	.byte $ff, $48, $ff, $48, $ff, $48, $ff, $48, $ff, $48, $ff, $48, $c2, $31, $bd, $00, $bd, $48, $31, $bd, $c4, $34, $bd, $48
	.byte $c2, $2c, $bd, $00, $bd, $48, $c4, $31, $bd, $00, $bd, $48, $bf, $31, $bd, $48, $00, $fd, $48, $31, $bd, $00, $bd, $48
	.byte $bf, $31, $bd, $48, $c2, $2c, $bd, $00, $bd, $48, $2c, $bd, $c4, $28, $bd, $48, $c2, $2a, $bd, $00, $bd, $48, $c4, $2c
	.byte $bd, $00, $bd, $48, $bf, $2c, $bd, $48, $00, $fd, $48, $2c, $bd, $00, $bd, $48, $bf, $2c, $bd, $42
	.word .Lengine_song2ch0loop
.Lengine_song2ch4:
.Lengine_song2ch2:
.Lengine_song2ch1:
.Lengine_song2ch1loop:
.Lengine_song2ref114:
	.byte $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff, $ff
	.byte $41, $0e
	.word .Lengine_song2ref114
	.byte $42
	.word .Lengine_song2ch1loop
.Lengine_song2ch3:
.Lengine_song2ch3loop:
	.byte $80
.Lengine_song2ref136:
	.byte $11, $ed, $10, $8d, $0f, $8d, $0e, $8d, $0b, $8d, $09, $8d, $08, $bd, $bf, $0a, $8d, $0c, $8d, $0e, $8d, $0f, $8d, $10
	.byte $8d, $11, $bd, $12, $ad
	.byte $41, $1d
	.word .Lengine_song2ref136
	.byte $41, $1d
	.word .Lengine_song2ref136
	.byte $41, $1d
	.word .Lengine_song2ref136
	.byte $41, $1d
	.word .Lengine_song2ref136
	.byte $41, $1d
	.word .Lengine_song2ref136
	.byte $41, $1d
	.word .Lengine_song2ref136
	.byte $42
	.word .Lengine_song2ch3loop
.Lengine_song3ch0:
	.byte $e2
.Lengine_song3ref2:
	.byte $25, $89, $2c, $89, $31, $89, $25, $89, $2c, $89, $31, $89, $e4
	.byte $41, $0c
	.word .Lengine_song3ref2
	.byte $de
	.byte $41, $0c
	.word .Lengine_song3ref2
	.byte $e6, $25, $89, $2c, $89, $31, $89, $00, $ff, $81, $44, $00
.Lengine_song3ch4:
.Lengine_song3ch3:
.Lengine_song3ch2:
.Lengine_song3ch1:
	.byte $ff, $ff, $ff, $44, $00
.globl nesEffectData
nesEffectData:
	.word .Leffect_ntsc
	.word .Leffect_ntsc
.Leffect_ntsc:
	.word .Leffect_sfx_ntsc_effect0
	.word .Leffect_sfx_ntsc_effect1
	.word .Leffect_sfx_ntsc_effect2
	.word .Leffect_sfx_ntsc_effect3
	.word .Leffect_sfx_ntsc_effect4
	.word .Leffect_sfx_ntsc_effect5
	.word .Leffect_sfx_ntsc_effect6
	.word .Leffect_sfx_ntsc_effect7
	.word .Leffect_sfx_ntsc_effect8
	.word .Leffect_sfx_ntsc_effect9
	.word .Leffect_sfx_ntsc_effect13
	.word .Leffect_sfx_ntsc_effect14
	.word .Leffect_sfx_ntsc_effect15
	.word .Leffect_sfx_ntsc_effect16
	.word .Leffect_sfx_ntsc_effect23
	.word .Leffect_sfx_ntsc_effect35
	.word .Leffect_sfx_ntsc_effect37
	.word .Leffect_sfx_ntsc_effect51
	.word .Leffect_sfx_ntsc_effect54
	.word .Leffect_sfx_ntsc_effect55
.Leffect_sfx_ntsc_effect0:
	.byte $87,$95,$88,$00,$89,$f0,$01,$87,$9d,$86,$83,$01,$87,$6b,$86,$85
	.byte $01,$87,$79,$01,$87,$26,$86,$82,$01,$87,$34,$86,$85,$01,$87,$c3
	.byte $86,$89,$01,$87,$d1,$86,$86,$01,$87,$44,$86,$82,$01,$87,$52,$86
	.byte $86,$01,$87,$a7,$86,$8a,$01,$87,$b5,$86,$86,$01,$87,$e8,$86,$82
	.byte $01,$87,$f6,$86,$86,$01,$87,$c5,$86,$8a,$01,$87,$d3,$86,$85,$01
	.byte $87,$80,$86,$82,$01,$87,$8e,$86,$85,$01,$87,$1d,$88,$01,$86,$89
	.byte $01,$87,$2b,$86,$85,$01,$87,$70,$88,$00,$86,$82,$01,$87,$7e,$86
	.byte $85,$01,$87,$3b,$88,$01,$86,$88,$01,$87,$49,$86,$85,$01,$87,$8e
	.byte $88,$00,$86,$82,$01,$87,$9c,$86,$85,$01,$87,$59,$88,$01,$86,$87
	.byte $01,$87,$67,$86,$85,$01,$87,$ac,$88,$00,$86,$82,$01,$87,$b2,$86
	.byte $85,$01,$87,$ce,$88,$02,$86,$80,$01,$86,$83,$01,$00
.Leffect_sfx_ntsc_effect1:
	.byte $87,$9f,$88,$01,$86,$8f,$89,$f0,$01,$87,$5f,$01,$87,$20,$01,$87
	.byte $e6,$88,$00,$01,$87,$98,$01,$87,$b3,$01,$87,$77,$02,$00
.Leffect_sfx_ntsc_effect2:
	.byte $84,$26,$85,$03,$83,$bf,$89,$f0,$01,$84,$a6,$85,$02,$02,$84,$df
	.byte $85,$01,$01,$84,$ef,$85,$00,$02,$00
.Leffect_sfx_ntsc_effect3:
	.byte $8a,$0f,$01,$89,$32,$04,$8a,$0e,$01,$8a,$09,$89,$34,$01,$89,$3f
	.byte $03,$89,$3e,$01,$89,$3c,$01,$89,$3a,$01,$89,$38,$01,$89,$36,$01
	.byte $89,$35,$01,$89,$34,$01,$89,$33,$01,$89,$32,$02,$89,$31,$02,$00
.Leffect_sfx_ntsc_effect4:
	.byte $87,$b8,$88,$01,$89,$f0,$01,$87,$af,$86,$8f,$01,$87,$4d,$01,$87
	.byte $4a,$01,$87,$8d,$86,$80,$01,$87,$8a,$86,$8f,$01,$87,$1b,$01,$87
	.byte $18,$01,$87,$4c,$86,$80,$01,$87,$49,$86,$8f,$01,$87,$e4,$88,$00
	.byte $01,$87,$e1,$01,$87,$02,$88,$01,$86,$80,$01,$87,$ff,$88,$00,$86
	.byte $8f,$01,$87,$ce,$01,$87,$cb,$01,$87,$04,$88,$01,$86,$80,$01,$87
	.byte $01,$86,$8f,$01,$87,$bd,$88,$00,$01,$87,$ba,$01,$87,$fd,$86,$80
	.byte $01,$87,$fa,$86,$8f,$01,$87,$99,$01,$87,$96,$01,$87,$d9,$86,$80
	.byte $01,$87,$d6,$86,$8f,$01,$87,$75,$01,$87,$72,$01,$87,$b5,$86,$80
	.byte $01,$87,$b2,$86,$8f,$01,$87,$59,$86,$85,$02,$87,$46,$02,$87,$3b
	.byte $02,$87,$2c,$02,$87,$23,$02,$87,$1d,$02,$87,$15,$02,$87,$12,$02
	.byte $87,$15,$01,$00
.Leffect_sfx_ntsc_effect5:
	.byte $84,$f8,$85,$03,$83,$3f,$89,$f0,$03,$83,$3d,$01,$83,$3b,$02,$84
	.byte $34,$85,$04,$83,$39,$01,$84,$74,$83,$37,$02,$84,$b8,$83,$35,$01
	.byte $84,$00,$85,$05,$83,$33,$01,$83,$32,$01,$00
.Leffect_sfx_ntsc_effect6:
	.byte $84,$d5,$85,$00,$83,$7f,$89,$f0,$01,$84,$f9,$85,$02,$02,$84,$7e
	.byte $85,$00,$01,$84,$df,$85,$01,$02,$84,$54,$85,$00,$01,$84,$0c,$85
	.byte $01,$83,$7d,$02,$84,$38,$85,$00,$01,$84,$a9,$83,$7b,$02,$84,$2c
	.byte $83,$79,$01,$84,$70,$83,$75,$02,$84,$a9,$83,$73,$01,$84,$3f,$85
	.byte $01,$02,$84,$a6,$85,$02,$01,$84,$9d,$85,$05,$02,$00
.Leffect_sfx_ntsc_effect7:
	.byte $84,$a6,$85,$02,$83,$73,$89,$f0,$01,$84,$5c,$01,$84,$1a,$01,$84
	.byte $df,$85,$01,$01,$84,$7c,$83,$75,$01,$84,$0c,$01,$84,$bd,$85,$00
	.byte $83,$77,$01,$84,$5e,$83,$79,$02,$00
.Leffect_sfx_ntsc_effect8:
	.byte $84,$74,$85,$04,$83,$bf,$89,$f0,$01,$84,$bf,$85,$03,$02,$84,$f9
	.byte $85,$02,$01,$84,$a6,$02,$84,$df,$85,$01,$01,$84,$ef,$85,$00,$02
	.byte $84,$70,$01,$83,$bd,$02,$84,$86,$01,$83,$bb,$02,$84,$70,$01,$83
	.byte $b9,$02,$84,$86,$01,$83,$b7,$02,$84,$70,$83,$b5,$01,$83,$b3,$02
	.byte $00
.Leffect_sfx_ntsc_effect9:
	.byte $84,$00,$85,$05,$83,$73,$89,$f0,$01,$84,$74,$85,$04,$83,$77,$02
	.byte $83,$70,$8a,$00,$89,$39,$03,$89,$37,$01,$89,$35,$02,$89,$33,$02
	.byte $89,$32,$01,$00
.Leffect_sfx_ntsc_effect13:
	.byte $84,$56,$85,$03,$83,$bb,$89,$f0,$02,$84,$52,$85,$01,$83,$bd,$02
	.byte $84,$a6,$85,$02,$83,$bf,$02,$84,$e1,$85,$00,$02,$84,$93,$85,$01
	.byte $02,$84,$86,$85,$00,$02,$84,$fd,$02,$84,$46,$02,$84,$a9,$02,$84
	.byte $38,$02,$84,$86,$02,$84,$2f,$83,$bd,$02,$84,$64,$83,$bb,$02,$84
	.byte $2f,$83,$b9,$02,$84,$64,$83,$b7,$02,$84,$2f,$02,$84,$64,$83,$b5
	.byte $02,$84,$2c,$02,$84,$64,$02,$84,$2c,$02,$84,$64,$83,$b3,$02,$84
	.byte $2c,$02,$84,$64,$02,$84,$2c,$02,$84,$64,$02,$84,$2c,$02,$84,$64
	.byte $02,$00
.Leffect_sfx_ntsc_effect14:
	.byte $84,$70,$85,$00,$83,$39,$89,$f0,$02,$84,$8e,$83,$3d,$02,$84,$bd
	.byte $83,$3f,$02,$84,$3f,$85,$01,$02,$84,$fb,$04,$84,$93,$02,$84,$52
	.byte $83,$3b,$02,$84,$c4,$83,$37,$02,$00
.Leffect_sfx_ntsc_effect15:
	.byte $8a,$0c,$89,$36,$01,$89,$33,$01,$89,$3a,$01,$89,$34,$01,$89,$3b
	.byte $01,$89,$34,$01,$89,$3c,$01,$89,$34,$01,$89,$3c,$01,$89,$34,$01
	.byte $89,$3b,$01,$89,$34,$01,$89,$3a,$01,$89,$33,$01,$89,$3a,$01,$89
	.byte $33,$01,$89,$3a,$01,$89,$33,$01,$89,$39,$01,$89,$32,$01,$89,$39
	.byte $01,$89,$32,$01,$89,$38,$01,$89,$32,$01,$89,$38,$01,$89,$32,$01
	.byte $89,$37,$01,$89,$32,$01,$89,$37,$01,$89,$32,$01,$89,$37,$01,$89
	.byte $32,$01,$89,$37,$01,$89,$32,$01,$89,$37,$01,$89,$32,$00
.Leffect_sfx_ntsc_effect16:
	.byte $84,$1c,$85,$01,$83,$bf,$89,$f0,$01,$83,$be,$01,$83,$bc,$01,$83
	.byte $ba,$01,$83,$b8,$01,$83,$b6,$01,$83,$b4,$01,$83,$b2,$01,$84,$ab
	.byte $83,$bf,$01,$83,$be,$01,$83,$bc,$01,$83,$ba,$01,$83,$b8,$01,$83
	.byte $b6,$01,$83,$b4,$01,$83,$b2,$01,$84,$b3,$85,$00,$83,$bf,$01,$83
	.byte $be,$01,$83,$bc,$01,$83,$ba,$01,$83,$b8,$01,$83,$b6,$01,$83,$b4
	.byte $01,$83,$b2,$01,$00
.Leffect_sfx_ntsc_effect23:
	.byte $84,$ab,$85,$01,$83,$3f,$89,$f0,$03,$84,$4f,$85,$00,$06,$83,$3d
	.byte $03,$83,$3b,$03,$83,$39,$03,$83,$37,$03,$83,$35,$03,$83,$33,$03
	.byte $00
.Leffect_sfx_ntsc_effect35:
	.byte $8a,$02,$89,$35,$01,$89,$33,$01,$00
.Leffect_sfx_ntsc_effect37:
	.byte $84,$56,$85,$03,$83,$bb,$89,$f0,$08,$83,$b9,$08,$83,$b7,$08,$83
	.byte $b5,$08,$84,$ce,$85,$02,$83,$bb,$08,$83,$b9,$08,$83,$b7,$08,$83
	.byte $b5,$08,$84,$ab,$85,$01,$83,$bb,$08,$83,$b9,$08,$84,$3a,$85,$02
	.byte $83,$bb,$08,$83,$b9,$08,$84,$ab,$85,$01,$83,$bb,$08,$84,$3a,$85
	.byte $02,$08,$84,$df,$85,$01,$83,$b9,$08,$84,$3f,$83,$bd,$08,$84,$ef
	.byte $85,$00,$83,$bf,$10,$83,$bd,$08,$83,$bb,$08,$83,$b9,$08,$83,$b5
	.byte $07,$00
.Leffect_sfx_ntsc_effect51:
	.byte $84,$9d,$85,$05,$83,$37,$89,$f0,$02,$84,$68,$01,$84,$34,$01,$84
	.byte $00,$01,$84,$c0,$85,$04,$83,$39,$01,$84,$80,$01,$84,$34,$01,$84
	.byte $f4,$85,$03,$01,$84,$b4,$01,$84,$16,$83,$3b,$01,$84,$d6,$85,$02
	.byte $01,$84,$fa,$85,$01,$83,$3d,$01,$84,$ba,$01,$84,$7a,$01,$84,$d5
	.byte $85,$00,$83,$bf,$02,$84,$b1,$01,$84,$8d,$01,$84,$6a,$01,$84,$b3
	.byte $02,$84,$9f,$01,$84,$8b,$01,$84,$77,$01,$84,$d5,$02,$84,$b1,$01
	.byte $84,$8d,$01,$84,$6a,$01,$84,$b3,$02,$84,$9f,$01,$84,$8b,$01,$84
	.byte $77,$01,$84,$d5,$83,$bd,$02,$84,$b1,$01,$84,$8d,$01,$84,$6a,$01
	.byte $84,$b3,$02,$84,$9f,$01,$84,$8b,$01,$84,$77,$01,$84,$d5,$83,$bb
	.byte $02,$84,$b1,$01,$84,$8d,$01,$84,$6a,$01,$84,$b3,$02,$84,$9f,$01
	.byte $84,$8b,$01,$84,$77,$01,$84,$d5,$83,$b9,$02,$84,$b1,$01,$84,$8d
	.byte $01,$84,$6a,$01,$84,$b3,$02,$84,$9f,$01,$84,$8b,$01,$84,$77,$01
	.byte $84,$d5,$83,$b7,$02,$84,$b1,$01,$84,$8d,$01,$84,$6a,$01,$84,$b3
	.byte $83,$b5,$02,$84,$9f,$01,$84,$8b,$01,$84,$77,$01,$84,$d5,$83,$b3
	.byte $02,$84,$b1,$01,$84,$8d,$01,$84,$6a,$00
.Leffect_sfx_ntsc_effect54:
	.byte $84,$1c,$85,$01,$83,$b7,$89,$f0,$01,$84,$8e,$85,$00,$02,$84,$ef
	.byte $01,$84,$9f,$02,$84,$1c,$85,$01,$83,$b5,$01,$84,$8e,$85,$00,$02
	.byte $84,$ef,$01,$84,$9f,$02,$84,$1c,$85,$01,$83,$b3,$01,$84,$8e,$85
	.byte $00,$02,$84,$ef,$01,$84,$9f,$02,$00
.Leffect_sfx_ntsc_effect55:
	.byte $84,$9f,$85,$00,$83,$bb,$89,$f0,$01,$83,$b9,$01,$83,$b7,$01,$83
	.byte $b5,$01,$83,$b3,$01,$83,$b0,$06,$83,$b9,$01,$83,$b8,$01,$83,$b6
	.byte $01,$83,$b4,$01,$83,$b2,$01,$84,$6a,$83,$bf,$06,$83,$bd,$05,$83
	.byte $bb,$01,$83,$ba,$01,$83,$b8,$01,$83,$b6,$01,$83,$b4,$01,$83,$b2
	.byte $01,$00
.globl nesSongCount
nesSongCount:
	.byte 6
.globl nesSongPatterns
nesSongPatterns:
	.byte 40, 0, 10, 20, 30, 38
.globl nesSongDataLow
nesSongDataLow:
	.byte nesSongs_fixed@mos16lo, nesSongs_fixed@mos16lo, nesSongs_engine@mos16lo, nesSongs_engine@mos16lo, nesSongs_engine@mos16lo, nesSongs_engine@mos16lo
.globl nesSongDataHigh
nesSongDataHigh:
	.byte nesSongs_fixed@mos16hi, nesSongs_fixed@mos16hi, nesSongs_engine@mos16hi, nesSongs_engine@mos16hi, nesSongs_engine@mos16hi, nesSongs_engine@mos16hi
.globl nesSongIndexes
nesSongIndexes:
	.byte 0, 1, 0, 1, 2, 3
.globl nesEffectCount
nesEffectCount:
	.byte 20
.globl nesEffectNumbers
nesEffectNumbers:
	.byte 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 13, 14, 15, 16, 23, 35, 37, 51, 54, 55
.globl nesEffectHolds
nesEffectHolds:
	.byte 24, 0, 0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 0, 40, 20, 0, 0, 0, 0, 60
