; The sound chip's program: music and effects from ready-made streams (tools/sound/convert.py), one for each voice.
; Tracks 0-7: the song's, each its own voice; 8-10: effects', on voices 7, 6, 5, which the song gets back at its next note there.
; The console says: port 0 = a new number, last; port 1 = what: 1 effect, 2 no more of an effect, 3 a place, 4 so many times three bytes,
; 5 song starts (1) or stops (0), or makes room for a jingle (3): the song waits, the echo
; is off, its memory free; or the jingle starts (2): at JINGLE, as a song; when it is over the song goes on where it was; 6 the music's loudness: 0 all, or n / 256;
; 7 as 1, but an effect that plays goes on at that loudness; 8: 0 two sides, 1 one.
; An effect's loudness (port 3): four bits, then three: from which side, -3 left to 3 right.
; The answer is the same number in port 0. Port 3 says: 2 a jingle plays.
; Tables: at EFFECTS and SONG (spc.ld) eight places: tones' pitch low, high, instrument; timings' wait, gate; volumes' left, right; instruments:
; sample, ADSR, how it fades when let go, echo. SONG then: 8 streams, timer, volume, echo, feedback, 8 filter values. EFFECTS then: the place of the
; effects' places; an effect: how important, how many streams, their places.
.set p,0
.set q,2
.set tone_lo,4
.set tone_hi,6
.set tone_ins,8
.set t_wait,10
.set t_gate,12
.set v_left,14
.set v_right,16
.set ins,18
.set kon,20
.set eon,21
.set last,22
.set playing,23
.set to,24
.set n,26
.set reg_,27
.set base,28           ; the song's place, or the jingle's
.set x_,0xEF
.set end_,30
.set eon_was,31
.set at_lo,0x20
.set at_hi,0x2B
.set wait,0x36
.set gate,0x41
.set len,0x4C
.set hold,0x57
.set left,0x62
.set right,0x6D
.set sliding,0x78
.set copying,0x83
.set off,0x8E
.set pitch_lo,0x99
.set pitch_hi,0xA4
.set slide_lo,0xAF
.set slide_hi,0xBA
.set back_lo,0xC5
.set back_hi,0xD0
.set mine,0xDB          ; does the track have its voice
.set fx_id,0xE6-8       ; from track 8 on
.set fx_rank,0xE9-8
.set fx_vol,0xEC-8      ; on the left
.set fx_right,0x1FC-8
.set vol_right,0x1F3
.set mono,0x1FF
.set ports,0xF4
.set fx_age,0x1F0-8     ; not in the zero page
.set age,0x1F4
.set rank,0x1F5
.set count,0x1F6
.set id,0x1F7
.set vol,0x1F8
.set best,0x1F9
.set div,0x1FA          ; the song's tempo
.set music_vol,0x1FB       ; 0: as it is; or so many 256ths of it
.set kept,0xF980        ; where the song was while a jingle plays, and its tempo behind

.section .text.start,"ax",@progbits
.global _start
_start:
 clrp
 mov x,#$ef
 mov sp,x
 mov x,#0
 mov a,x
1:
 mov 0x00+x,a
 inc x
 cmp x,#$f0
 bne 1b
 mov x,#0
2:
 mov a,first_v+x
 mov y,a
 mov a,first+x
 bmi 3f
 movw $f2,ya
 inc x
 bra 2b
3:
 mov x,#10
4:
 mov mine+x,a
 mov y,#$bf
 call quiet
 dec x
 bpl 4b
 mov p,#0
 mov p+1,#$e8
 mov a,#0
 mov music_vol,a
 mov mono,a
 mov y,a
5:
 mov [p]+y,a
 inc y
 bne 5b
 inc p+1
 cmp p+1,#$f8                   ; behind it: our second part
 bne 5b
 mov a,#$5c
 movw $f2,ya
 mov $f1,#0
 mov $fa,#80
 mov $fb,#67
 mov $f1,#$33
 mov x,#30
6:
 mov a,$fe
 beq 6b
 dec x
 bne 6b
 mov a,#$6c
 mov y,#0
 movw $f2,ya
 mov $f4,#0
 mov $f7,#$42
 mov a,listen
 beq 7f
 call song
7:
 mov a,listen+1
 beq main
 mov y,#255
 mov a,listen+2
 call effect

main:
 mov a,$f4
 cmp a,last
 beq 1f
 cmp a,$f4
 bne 1f
 mov last,a
 call command
1:
 mov a,$fd
 beq 4f
 mov n,a
 mov a,playing
 beq 4f
2:
 mov y,#15
9:
 mov a,[base]+y
 mov tone_lo+y,a
 dec y
 bpl 9b
3:
 mov x,#0
 mov end_,#8
 call tracks
 dec n
 bne 3b
 cmp playing,#2
 bne 4f
 call jingle_over
4:
 mov a,$fe
 beq 7f
 mov n,a
 mov a,at_hi+8
 or a,at_hi+9
 or a,at_hi+10
 beq 7f
 mov x,#15
5:
 mov a,EFFECTS+x
 mov tone_lo+x,a
 dec x
 bpl 5b
6:
 mov x,#8
 mov end_,#11
 call tracks
 dec n
 bne 6b
7:
 mov y,eon
 cmp y,eon_was
 beq 8f
 mov eon_was,y
 mov a,#$4d
 movw $f2,ya
8:
 mov y,kon
 beq main
 mov a,#$4c
 movw $f2,ya
 mov kon,#0
 bra main

; from track x to end_: a tick
tracks:
 mov a,at_hi+x
 beq 3f
 mov a,gate+x
 beq 1f
 dec gate+x
 bne 1f
 call release
1:
 dec wait+x
 bne 2f
 call events
2:
 mov a,sliding+x
 beq 3f
 call slide
3:
 inc x
 cmp x,end_
 bne tracks
 ret

release:
 mov a,mine+x
 beq 9f
 mov y,off+x
; track x's voice fades by itself: y
quiet:
 mov a,voice+x
 or a,#7
 movw $f2,ya
 dec a
 dec a
 mov y,#0
 movw $f2,ya
9:
 ret

slide:
 mov a,slide_lo+x
 or a,slide_hi+x
 bne 1f
 mov sliding+x,a
 bra bend
1:
 clrc
 mov a,pitch_lo+x
 adc a,slide_lo+x
 mov pitch_lo+x,a
 mov a,pitch_hi+x
 adc a,slide_hi+x
 mov pitch_hi+x,a
bend:
 mov a,mine+x
 beq 9b
 mov a,voice+x
 or a,#2
 mov y,pitch_lo+x
 movw $f2,ya
 inc a
 mov y,pitch_hi+x
 movw $f2,ya
 ret

volumes:
 mov a,voice+x
 mov reg_,a
 cmp x,#8
 bcs 1f
 mov a,music_vol
 bne 2f
 mov a,reg_
 mov y,left+x
 movw $f2,ya
 inc a
 mov y,right+x
 movw $f2,ya
 ret
2:
 mov y,a
 mov a,left+x
 mul ya
 mov a,reg_
 movw $f2,ya
 mov a,music_vol
 mov y,a
 mov a,right+x
 bra 3f
1:
 mov y,fx_vol+x
 mov a,left+x
 mul ya
 mov a,reg_
 movw $f2,ya
 mov a,fx_right+x
 mov y,a
 mov a,right+x
3:
 mul ya
 mov a,reg_
 inc a
 movw $f2,ya
 ret

; track x plays tone a
note:
 mov y,a
 mov a,[tone_lo]+y
 mov pitch_lo+x,a
 mov a,[tone_hi]+y
 mov pitch_hi+x,a
 mov a,[tone_ins]+y
 mov y,#5
 mul ya
 addw ya,ins
 movw q,ya
 mov y,#3
 mov a,[q]+y
 mov off+x,a
 mov a,#0
 mov sliding+x,a
 mov a,mine+x
 beq 3f
 call volumes
 call bend
 inc a
 mov $f2,a
 mov y,#0
 mov a,[q]+y
 mov $f3,a
 inc $f2
 inc $f2
 inc y
 inc y
 mov a,[q]+y
 mov $f3,a
 dec $f2
 dec y
 mov a,[q]+y
 mov $f3,a
 mov y,#4
 mov a,bit+x
 or a,kon
 mov kon,a
 mov a,[q]+y
 bne 1f
 mov a,bit+x
 eor a,#255
 and a,eon
 bra 2f
1:
 mov a,bit+x
 or a,eon
2:
 mov eon,a
3:
 ret

get:
 mov y,#0
 mov a,[p]+y
 incw p
 ret

events:
 mov a,at_lo+x
 mov p,a
 mov a,at_hi+x
 mov p+1,a
next:
 mov a,copying+x
 beq 1f
 dec copying+x
 bne 1f
 mov a,back_lo+x
 mov p,a
 mov a,back_hi+x
 mov p+1,a
1:
 call get
 cmp a,#$80
 bcs 2f
 call note
noted:
 mov a,hold+x
 mov gate+x,a
 mov a,len+x
waits:
 mov wait+x,a
out:
 mov a,p
 mov at_lo+x,a
 mov a,p+1
 mov at_hi+x,a
 ret
2:
 cmp a,#$c0
 bcs 3f
 and a,#$3f
 mov y,a
 mov a,[t_wait]+y
 mov len+x,a
 mov a,[t_gate]+y
 mov hold+x,a
 bra next
3:
 cmp a,#$f0
 bcs 4f
 and a,#$3f
 mov y,a
 mov a,[v_left]+y
 mov left+x,a
 mov a,[v_right]+y
 mov right+x,a
 call sides
 bra next
4:
 and a,#15
 asl a
 mov x_,x
 mov x,a
 jmp [codes+x]

rest:
 mov x,x_
 call get
 bra waits
timing2:
 mov x,x_
 call get
 mov len+x,a
 call get
 mov hold+x,a
 jmp next
volume2:
 mov x,x_
 call get
 mov left+x,a
 call get
 mov right+x,a
 call sides
 jmp next
slides:
 mov x,x_
 call get
 mov slide_lo+x,a
 call get
 mov slide_hi+x,a
 mov a,#1
 mov sliding+x,a
 jmp next
pitches:
 mov x,x_
 call get
 mov pitch_lo+x,a
 call get
 mov pitch_hi+x,a
 mov a,#0
 mov slide_lo+x,a
 mov slide_hi+x,a
 inc a
 mov sliding+x,a
 jmp next
copy:
 mov x,x_
 call get
 mov q,a
 call get
 mov q+1,a
 call get
 mov copying+x,a
 mov a,p
 mov back_lo+x,a
 mov a,p+1
 mov back_hi+x,a
 bra goes
jumps:
 mov x,x_
 call get
 mov q,a
 call get
 mov q+1,a
goes:
 mov p,q
 mov p+1,q+1
 jmp next
let_go:
 mov x,x_
 call release
 jmp next
tempo:
 mov x,x_
 call get
 mov $fa,a
 mov div,a
 jmp next
swell:
 mov x,x_
 mov a,mine+x
 beq 1f
 call volumes
1:
 jmp next
tone2:
 mov x,x_
 call get
 call note
 jmp noted
ends:
 mov x,x_
; track x is over
end:
 mov a,#0
 mov at_hi+x,a
 cmp x,#8
 bcc 1f
 mov sliding+x,a
 mov y,#$bc
 call quiet
 mov a,#255
 mov fx_id+x,a
 mov a,other+x
 mov y,a
 mov mine+y,a
1:
 ret

; a stream starts: q, on track x
begin:
 mov at_lo+x,a
 mov a,#1
 mov wait+x,a
 mov a,#0
 mov gate+x,a
 mov copying+x,a
 mov sliding+x,a
 ret

command:
 mov x,$f5
 mov a,$f6
 mov y,$f7
 cmp x,#4
 bne 1f
 mov x,last
 mov $f4,x
 mov x,a
 jmp load
1:
 cmp x,#3
 bne 2f
 movw to,ya
2:
 push x
 mov x,last
 mov $f4,x
 pop x
 cmp x,#1
 bne 4f
 jmp effect
4:
 cmp x,#2
 bne 4f
 jmp effect_stop
4:
 cmp x,#5
 beq 3f
 bcc 8f                         ; 3: that was all. Not on to softer: at the start that is not here yet
 cmp x,#7
 beq louder
 bcs 9f
 jmp softer
3:
 jmp song
9:
 mov mono,a
 mov x,#10
1:
 call sides
 dec x
 bpl 1b
8:
 ret

; mono: track x's two sides are the same
sides:
 mov a,mono
 beq 9f
 mov a,left+x
 clrc
 adc a,right+x
 ror a
 mov left+x,a
 mov right+x,a
9:
 ret

; effect a goes on, y loud
louder:
 mov id,a
 push y
 call loudness
 mov a,#0
 mov best,a
 mov x,#10
1:
 mov a,id
 cmp a,fx_id+x
 bne 2f
 inc a
 mov best,a
 call fx_loud
 call volumes
2:
 dec x
 cmp x,#7
 bne 1b
 pop y
 mov a,best
 bne 9b
 mov a,id
 bra effect

loud:
 mov reg_,y
 mov y,a
 mov a,#$0c
 movw $f2,ya
 mov a,#$1c
 movw $f2,ya
 mov y,reg_
 mov a,#$2c
 movw $f2,ya
 mov a,#$3c
 movw $f2,ya
 ret

; x times three bytes from the ports to where `to` says
load:
 mov y,#0
1:
 mov a,$f4
 cmp a,last
 beq 1b
 cmp a,$f4
 bne 1b
 mov last,a
 mov p,$f5                      ; the answer first: the console gets the next three meanwhile
 mov p+1,$f6
 mov q,$f7
 mov $f4,a
 mov a,p
 mov [to]+y,a
 inc y
 mov a,p+1
 mov [to]+y,a
 inc y
 mov a,q
 mov [to]+y,a
 inc y
 dec x
 bne 1b
 mov reg_,y
 mov a,to
 clrc
 adc a,reg_
 mov to,a
 bcc 2f
 inc to+1
2:
 ret

effect_stop:
 mov x,#10
1:
 cmp a,fx_id+x
 bne 2f
 push a
 call end
 pop a
2:
 dec x
 cmp x,#7
 bne 1b
 ret

; effect a, y loud
effect:
 mov id,a
 call loudness
 mov a,id
 call effect_stop
 inc age
 mov a,EFFECTS+16
 mov q,a
 mov a,EFFECTS+17
 mov q+1,a
 mov a,id
 asl a
 mov y,a
 mov a,[q]+y
 mov p,a
 inc y
 mov a,[q]+y
 mov p+1,a
 call get
 mov rank,a
 call get
 mov count,a
1:                              ; a track: a free one, or the least important, or oldest, not more important than this
 mov x,#8
2:
 mov a,at_hi+x
 beq 7f
 inc x
 cmp x,#11
 bne 2b
 mov a,#255
 mov best,a
 mov x,#10
3:
 mov a,fx_age+x
 cmp a,age
 beq 5f
 mov a,rank
 cmp a,fx_rank+x
 bcc 5f
 mov y,best
 bmi 4f
 mov a,fx_rank+y
 cmp a,fx_rank+x
 bcc 5f
 bne 4f
 mov a,fx_age+y                 ; the smaller age - fx_age, the newer
 setc
 sbc a,fx_age+x
 bmi 5f
4:
 mov best,x
5:
 dec x
 cmp x,#7
 bne 3b
 mov x,best
 bpl 7f
 ret
7:
 mov a,other+x
 mov y,a
 mov a,#0
 mov mine+y,a
 mov y,#$bf
 call quiet
 mov a,id
 mov fx_id+x,a
 mov a,rank
 mov fx_rank+x,a
 call fx_loud
 mov a,age
 mov fx_age+x,a
 call get
 push a
 call get
 mov at_hi+x,a
 pop a
 call begin
 dec count
 bne 1b
 ret

fx_loud:
 mov a,vol
 mov fx_vol+x,a
 mov a,vol_right
 mov fx_right+x,a
 ret

.global listen
listen:
 .byte 0,0,0                    ; an .spc file to listen to (convert.py): the song; an effect, which
voice:
 .byte 0,0x10,0x20,0x30,0x40,0x50,0x60,0x70,0x70,0x60,0x50
bit:
 .byte 1,2,4,8,16,32,64,128,128,64,32
other:
 .byte 0,0,0,0,0,0,0,0,7,6,5
codes:
 .short rest,timing2,volume2,slides,copy,jumps,ends,let_go,tempo,pitches,swell,tone2
first:
 .byte 0x6c,0x5c,0x4d,0x2d,0x3d,0x2c,0x3c,0x0c,0x1c,0x0d,0x5d,0x6d,0x7d,0x0f,0x1f,0x2f,0x3f,0x4f,0x5f,0x6f,0x7f,0xff
first_v:
 .byte 0x20,0xff,0,0,0,0,0,127,127,0,2,0xe8,2,127,0,0,0,0,0,0,0

; ---------------------------------------------------------------- behind the echo: comes with the effects
.section .far,"ax",@progbits
; y as asked: vol, vol_right. x stays
loudness:
 mov a,y
 and a,#$f0
 mov reg_,a
 mov a,y
 lsr a
 and a,#7
 push x
 mov x,a
 call gain
 mov vol,a
 mov a,x
 eor a,#7
 inc a
 and a,#7
 mov x,a
 call gain
 mov vol_right,a
 pop x
 ret
gain:
 mov y,reg_
 mov a,pans+x
 mul ya
 mov a,y
 asl a
 bcc 1f
 mov a,#255
1:
 ret
; of 128, on the left: gStereoPanVolume at .5 + n / 18, against that at .5
pans:
 .byte 128,98,70,38,38,166,151,140

song:
 cmp a,#3
 bne 1f
 jmp makes_room
1:
 cmp a,#2
 bne 1f
 mov playing,#2
 mov base+1,#JINGLE_HI
 mov base,#JINGLE_LO
 bra start
1:
 push a
 mov a,playing
 cmp a,#2
 bne 1f
 call echo_back
1:
 call stop
 pop a
 cmp a,#0
 beq 9f
 mov base+1,#SONG_HI
 mov base,#0
 mov playing,#1
; the song at base starts
start:
 call sounds_like
 mov y,#32
 mov a,[base]+y
 mov $fa,a
 mov div,a
 mov x,#7
2:
 mov a,x
 asl a
 clrc
 adc a,#17
 mov y,a
 mov a,[base]+y
 beq 3f
 mov at_hi+x,a
 dec y
 mov a,[base]+y
 call begin
3:
 dec x
 bpl 2b
 mov a,$fd
 mov $f7,playing
9:
 ret

; its loudness and echo
sounds_like:
 mov y,#33
 mov a,[base]+y
 push a
 inc y
 mov a,[base]+y
 mov y,a
 pop a
 call loud
 mov y,#35
 mov a,[base]+y
 mov y,a
 mov a,#$0d
 movw $f2,ya
 mov x,#7
1:
 mov a,x
 clrc
 adc a,#36
 mov y,a
 mov a,[base]+y
 mov y,a
 mov a,voice+x
 or a,#15
 movw $f2,ya
 dec x
 bpl 1b
 ret

stop:
 mov playing,#0
 mov $f7,#0
; no more of the tracks 0-7
hush:
 mov x,#7
1:
 mov a,at_hi+x
 beq 2f
 mov a,mine+x
 beq 2f
 mov y,#$b8
 call quiet
2:
 mov a,#0
 mov at_hi+x,a
 mov sliding+x,a
 dec x
 bpl 1b
 ret

; the music goes on at another loudness: a
softer:
 mov music_vol,a
 mov x,#7
1:
 mov a,at_hi+x
 beq 2f
 mov a,mine+x
 beq 2f
 call volumes
2:
 dec x
 bpl 1b
 ret

makes_room:
 cmp playing,#2                 ; one after the other: the song is kept already
 beq 3f
 mov x,#mine-0x20               ; the song's tracks
2:
 mov a,0x1F+x
 mov kept-1+x,a
 dec x
 bne 2b
 mov a,div
 mov kept+0xC0,a
 mov a,playing
 mov kept+0xC1,a
3:
 call hush
 mov playing,#0
 mov $f7,#2
 mov a,#$2c
 mov y,#0
 movw $f2,ya
 mov a,#$3c
 movw $f2,ya
 mov a,#$6c
 mov y,#$20
 movw $f2,ya
 ret

; what was in the echo's memory would be heard
echo_back:
 mov p,#0
 mov p+1,#$e8
 mov y,#0
 mov a,y
1:
 mov [p]+y,a
 inc y
 bne 1b
 inc p+1
 cmp p+1,#$f8
 bne 1b
 mov a,#$6c
 movw $f2,ya
 ret

jingle_over:
 mov x,#7
1:
 mov a,at_hi+x
 bne 9f
 dec x
 bpl 1b
 call hush
 call echo_back
 mov base+1,#SONG_HI
 mov base,#0
 mov a,kept+0xC1
 mov playing,a
 mov $f7,a
 beq 9f                         ; there was none
 mov x,#0
2:
 mov y,#8                       ; 0-7 of every 11: the others are effects'
3:
 mov a,kept+x
 mov 0x20+x,a
 inc x
 dec y
 bne 3b
 inc x
 inc x
 inc x
 cmp x,#mine-0x20
 bcc 2b
 mov a,kept+0xC0
 mov $fa,a
 mov div,a
 call sounds_like
9:
 ret
