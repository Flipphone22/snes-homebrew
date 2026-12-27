import re
s=open('../st018doom/snes/main.s').read(); snd=open('../st018doom/snes/sound.inc').read()
def cut(s,a,b,new=''):
    i=s.index(a); j=s.index(b,i); return s[:i]+new+s[j:]
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(a,s.count(a)); s=s.replace(a,b)
s=cut(s,'; StDoom, the SNES side','.p816','''; SaDoom, the SNES side: takes what the SA-1 queues and shows the view it draws.
;
; Main loop: takes commands from the queue in I-RAM (sa1/protocol.h), A and index registers 8 bit,
; DBR 0, D 0. It waits in WRAM, so as not to slow the SA-1's ROM down. V-IRQ at line 216:
; everything that goes to VRAM.
''')
sub('.import column_code\n.export column_done\n\n','')
sub('viewpend:   .res 1\n','viewpend:   .res 1\nviewsrc:    .res 1      ; high byte of the view\'s address in bank $41\narg:        .res 8      ; the command\nqread:      .res 1\n')
sub('objbuf:     .res 544\n','objbuf:     .res 544\nwaitcode:   .res 64\n')
s=cut(s,'dbgcount:','fatal:','')
# start
sub('''    lda #$80
    pha
    plb
    lda #1
    sta $420D               ; FastROM
    lda #1
    sta ARM_STAT            ; hold the ARM
''','''    lda #0
    pha
    plb
    lda #$20
    sta $2200               ; hold the SA-1
''')
sub('''    AX8
    stz ARM_STAT            ; go
    cli
    jmp loop
''','''    ldx #SA1_RESET
    stx $2203
    ldx #.loword(nothing)
    stx $2205
    stx $2207
    stz $2201
    ldx #$0100              ; ROM: the four megabytes in order
    stx $2220
    ldx #$0302
    stx $2222
    stz $2224
    lda #$80
    sta $2226               ; the SNES may write BW-RAM, all of it, and I-RAM
    stz $2228
    lda #$FF
    sta $2229
    ldx #$FF
:   stz SHARED,x
    stz QUEUE,x
    dex
    bpl :-
    ldx #waitend - waitstart - 1
:   lda f:waitstart,x
    sta a:waitcode,x
    dex
    bpl :-
    stz $2200               ; go
    AX8
    cli
    jmp loop

waitstart:                  ; in WRAM: until there is a command
    ldx #20
:   dex
    bne :-
    lda a:Q_WRITE
    cmp z:qread
    beq waitstart
    jml dispatch
waitend:
''')
i=s.index('column_done:'); j=s.index('cmd_view:')
s=s[:i]+'''done:                       ; the command at qread is finished
    lda qread
    clc
    adc #8
    sta qread
    sta a:Q_READ
loop:
    lda a:Q_WRITE
    cmp qread
    bne dispatch
    jmp waitcode
dispatch:
    ldx qread
.repeat 8, i
    lda a:QUEUE+i,x
    sta z:arg+i
.endrepeat
    ldx arg
    jmp (commands,x)

commands:
    .addr done, cmd_view, cmd_patch, cmd_sprite, cmd_screen, cmd_restore, cmd_palette, cmd_frame
    .addr cmd_sound, cmd_song, cmd_fatal

'''+s[j:]
s=cut(s,'cmd_clear:\n','cmd_palette:\n')
s=cut(s,'; ---------------------------------------------------------------- messages','; ---------------------------------------------------------------- tables','''; ---------------------------------------------------------------- messages

.a8
.i8
cmd_fatal:                  ; the text is in BW-RAM
    lda #1
    sta f:$7E0000+fatal
    jsr blank
    sei
    stz $4200
    stz $212C
    stz $2121
    lda #$1F
    sta $2122
    stz $2122
    lda #$0F
    sta $2100
:   bra :-

''')
s=cut(s,'column_lo:','shadow_y:')
s=s.replace(':   jmp loop\n',':   jmp done\n')
s=s.replace('    jmp loop\n','    jmp done\n').replace('    jmp loop\n','    jmp done\n')
# keep the start's jump
s=s.replace('    cli\n    jmp done\n\nwaitstart','    cli\n    jmp loop\n\nwaitstart')
def args(t):
    out=[];n=0
    for b in re.split(r'(?m)^(?=[a-z_]+:)',t):
        if b.startswith('cmd_') or b.startswith('sound'):
            k=[0]
            def r(m): k[0]+=1; return 'arg+%d'%k[0]
            b=re.sub(r'\bARM_DATA\b',r,b)
        out.append(b)
    return ''.join(out).replace('    ENTER\n','')
sub("    lda #$C0\n    sta $4344","    lda #0\n    sta $4344")
s=args(s); snd=args(snd).replace('jmp loop','jmp done')
# the view
sub('''    stz viewdrawn
    sta viewpend
''','''    stz viewdrawn
:   ldx viewpend            ; the last one first
    bne :-
    ldx arg+1
    stx viewsrc
    sta viewpend
''')
s=re.sub(r'cmd_view:\n:   lda viewpend.*?\n    bne :-\n','cmd_view:\n',s,flags=re.S)
sub('''    ldx #VIEWBUF
    stx $4312
    stz $4314
''','''    stz $4312
    lda viewsrc
    sta $4313
    lda #$41
    sta $4314
''')
sub('''    ldx #14
    stx budget
    bra @nobar
''','''    ldx a:VIEWS_SHOWN
    inx
    stx a:VIEWS_SHOWN
    ldx #14
    stx budget
    bra @nobar
''')
sub('''    lda #$80
    sta $2100
    stz viewpend
''','''    lda #$80
    sta $2100
    lda viewpend            ; never shown, but its buffer is free
    beq :+
    inc a:VIEWS_SHOWN
    bne :+
    inc a:VIEWS_SHOWN+1
:   stz viewpend
''')
sub('''    stx tics
:   sta ticacc
    ldx $4218
    stx pad
''','''    stx tics
    stx a:TICS
:   sta ticacc
    ldx $4218
    stx a:PAD
''')
sub('''    ldx frames
    inx
    stx frames
''','''    ldx frames
    inx
    stx frames
    stx a:FRAMES
''')
sub('''    lda #$80
    pha
    plb
    lda $4211
    ldx frames''','''    pha
    plb
    lda $4211
    ldx frames''')
sub('''    lda #0
    tcd
    A8
    pha
    plb''','''    lda #0
    tcd
    A8
    pha
    plb''')
sub('.segment "BANK0"            ; reached through bank 0\n','.segment "BANK0"\n')
sub('"STDOOM               "','"SADOOM               "'); sub('.byte $31               ; HiROM, fast','.byte $23               ; SA-1')
sub('''.byte $F5               ; coprocessor of subtype ...''','.byte $34               ; SA-1, RAM'); sub('    .byte 0\n    .byte 1                 ; NTSC','    .byte 7                 ; 128 KB\n    .byte 1                 ; NTSC')
s=cut(s,'.segment "SUBTYPE"','.segment "VECTORS"')
open('snes/main.s','w',newline='\n').write(s); open('snes/sound.inc','w',newline='\n').write(snd)
print(re.findall(r'.*(?:ARM_|VIEWBUF|fastloop|WAITBYTE|COLUMN|dbg|logbuf|ENTER).*',s+snd))
