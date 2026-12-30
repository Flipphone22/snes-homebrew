; Sound: what the SA-1 asks for, for the program in the sound chip (snd/driver.s). A step of it whenever the main loop has nothing else to do:
; one command, or up to 60 bytes of what is being sent: a song, or an effect that is not always there (its slot has one at a time).
; What is sent (tools/sound/convert.py): how many times 3 bytes, 0, where to, themselves; or not 0 but the bank of where they are, where to, the rest of that; again; 0. + 128: then its effect begins, before the rest is there
PORT = $2140

.zeropage
sndtoken:   .res 1
snddead:    .res 1          ; not 0: the chip does not answer, or is not ready
sending:    .res 1          ; 0 nothing, 1 the effects that are always there, 2 a song, 3 an effect, 4 the rest of one that has begun
sndfrom:    .res 3
sndsrc:     .res 3          ; the bytes themselves
song:       .res 2          ; the one that plays or comes
sndtail:    .res 2          ; effects taken from the ring
looping:    .res 2          ; the one that goes on: number, loudness
want:       .res 2          ; the one whose slot is being filled
slothas:    .res 4          ; each slot's, 255: none (words, for the index)
slotplays:  .res 4          ; and the effect that last played from it
gowait:     .res 2
mapped:     .res 2
sndhow:     .res 1          ; 1 an effect starts, 7 it goes on
soft:       .res 1          ; how loud the chip has the music

.segment "CODE"
; At the start, before the SA-1 runs: the program, with the chip's own loader
.a8
.i16
sound_boot:
    lda #1
    sta snddead
    ldx #$FFFF
    stx looping
    stx slothas
    stx slothas+2
    stx slotplays
    stx slotplays+2
    ldx #0
:   dex                     ; it is not there: silence
    beq @no
    ldy PORT
    cpy #$BBAA
    bne :-
    ldx #DRIVER_AT
    stx PORT+2
    lda #1
    sta PORT+1
    lda #$CC
    sta PORT
:   cmp PORT
    bne :-
    ldx #0
@byte:
    lda f:DRIVER,x
    sta PORT+1
    txa
    sta PORT
:   cmp PORT
    bne :-
    inx
    cpx #DRIVER_SIZE
    bne @byte
    ldy #DRIVER_AT
    sty PORT+2
    stz PORT+1
    txa                     ; more than one more than the last, and not 0
    inc
    bne :+
    inc
:
    sta PORT
:   cmp PORT
    bne :-
    stz PORT                ; the program begins with 0; it says 42 when it is ready
    lda #1
    sta sending
    ldx #.loword(EFFECTS)
    stx sndfrom
    lda #^EFFECTS
    sta sndfrom+2
    lda #2                  ; it is coming
    sta snddead
@no:
    rts

.segment "LOWCODE"
.a8
.i16
; port 1: a, port 2 and 3: x; then waits for the answer
say:
    sta PORT+1
    stx PORT+2
    inc sndtoken
    lda sndtoken
    sta PORT
    ldx #0
:   cmp PORT
    beq :+
    dex
    bne :-
    lda #1                  ; it is dead: the game goes on
    sta snddead
:   rts

; x: our number of an effect becomes the driver's: tools/sound/convert.py
driven:
    stx mapped
    A16
    txa
    and #$01FF
    tax
    A8
    lda f:effect_driver,x
    sta mapped
    ldx mapped
    rts

sound:
    lda snddead
    beq @on
    dec
    beq @rts
    lda PORT+3
    cmp #$42
    bne @rts
    lda PORT
    bne @rts
    stz snddead
@rts:
    rts
@on:
    lda SND_SONG            ; the high byte: how loud
    cmp song
    beq @same
    lda sending             ; the song first, once nothing else is on its way
    beq :+
    jmp @send
:
    lda SND_SONG
    sta song
    stz song+1
    lda #5                  ; what plays stops
    ldx #0
    jsr say
    ldx song
    beq @silent
    A16
    txa
    dec
    asl
    asl
    tax
    lda f:songs,x
    sta sndfrom
    lda f:songs+1,x
    sta sndfrom+1
    A8
    lda #2
    sta sending
@silent:
    rts
@same:
    lda sending
    bne :+
    jmp ask
:   cmp #3
    beq @send               ; its effect waits, the others behind it, too
    dec                     ; the effects are not there yet
    beq @send
    jsr ask                 ; while a long one is on its way: what needs no sending
@send:
    ldy #0
    lda [sndfrom],y
    bne :+
    jmp @sent
:   pha
    iny
    lda [sndfrom],y
    sta sndsrc+2
    iny
    lda [sndfrom],y
    sta gowait
    iny
    lda [sndfrom],y
    sta gowait+1
    ldx gowait
    lda #3
    jsr say
    lda 1,s
    and #$7F
    sta PORT+2              ; say, with one byte
    lda #4
    sta PORT+1
    inc sndtoken
    lda sndtoken
    sta PORT
    ldx #0
:   cmp PORT
    beq :+
    dex
    bne :-
    bra @dead
:   A16
    lda sndfrom             ; where the next ones are said
    clc
    adc #4
    sta sndfrom
    A8
    ldy #0
    lda sndsrc+2
    beq @here
    A16
    lda [sndfrom],y
    sta sndsrc
    lda sndfrom
    inc
    inc
    sta sndfrom
    A8
    bra @three
@here:
    lda sndfrom+2
    sta sndsrc+2
    ldx sndfrom
    stx sndsrc
@three:
    lda [sndsrc],y
    sta PORT+1
    iny
    lda [sndsrc],y
    sta PORT+2
    iny
    lda [sndsrc],y
    sta PORT+3
    iny
    inc sndtoken
    lda sndtoken
    sta PORT
    ldx #0
:   cmp PORT
    beq :+
    dex
    bne :-
@dead:
    lda #1
    sta snddead
    pla
    rts
:   lda 1,s
    dec
    sta 1,s
    and #$7F
    bne @three
    A16
    lda sndsrc              ; it stood here itself
    cmp sndfrom
    bne :+
    tya
    clc
    adc sndfrom
    sta sndfrom
:   A8
    pla
    beq @rts2
    lda #4
    sta sending
    ldx want
    jsr driven
    A16
    lda want
    and #$01FF
    cmp #JINGLES
    A8
    lda #1
    bcc :+
    lda #5
    ldx #2
:   jmp say
@sent:
    lda sending
    stz sending
    cmp #2
    bne @rts2
@song:
    ldx song
    stx SND_DONE
    ldx #1
    lda #5
    jmp say
@rts2:
    rts

; An effect, if one is wanted
ask:
    lda SND_SONG+1
    cmp soft
    beq :+
    sta soft
    stz mapped+1
    sta mapped
    ldx mapped
    lda #6
    jmp say
:   ldx SND_LOOP            ; one that goes on, or no more
    cpx looping
    beq @ring
    A16
    lda looping
    eor SND_LOOP
    and #$01FF
    beq @other
    lda looping
    inc
    beq @louder
    A8
    ldx looping
    jsr driven
    lda #2
    jsr say
    bra @louder
@other:                     ; the same at another loudness, or from another side
    A8
    ldx SND_LOOP
    stx want
    lda #7
    sta sndhow
    jsr effect_so
    bcs @no
    bra @loops
@louder:
    A8
    ldx SND_LOOP
    stx want
    cpx #$FFFF
    beq @loops
    jsr effect
    bcs @no
@loops:
    ldx want
    stx looping
@no:
    rts
@ring:
    A16
    lda SND_HEAD
    sec
    sbc sndtail
    beq @none
    cmp #9                  ; too late for the oldest
    bcc :+
    lda SND_HEAD
    sbc #8
    sta sndtail
:   lda sndtail
    and #7
    asl
    tax
    lda SND_RING,x
    sta want
    A8
    jsr effect
    bcs @no
    ldx sndtail
    inx
    stx sndtail
    rts
@none:
    A8
    rts

; the effect in want: plays now, or is sent first and plays then; carry: not now, something else is being sent
effect:
    lda #1
    sta sndhow
effect_so:
    A16
    lda want
    and #$01FF
    cmp #JINGLES
    A8
    bcc @usual
    cmp #<510               ; both sides the same?
    bne :+
    lda want+1
    lsr
    lsr
    lsr
    lsr
    ldx #0
    stx mapped
    sta mapped
    ldx mapped
    lda #8
    jsr say
    clc
    rts
:
    lda sending             ; the song waits, the jingle comes, to slot B and the echo's memory
    beq :+
    sec
    rts
:   ldx #3
    lda #5
    jsr say
    ldx #$FFFF
    stx slothas+2
    stx slotplays+2
    A16
    lda want
    and #$01FF
    tax
    A8
    lda f:effect_blobs,x
    pha
    bra @send
@usual:
    A16
    lda want
    and #$01FF
    tax
    A8
    lda f:effect_blobs,x
    cmp #255
    beq @plays
    A16
    and #$00FF
    tay
    tax
    A8
    lda f:blob_slots,x
    A16
    and #$00FF
    tax
    A8
    tya
    cmp slothas,x
    beq @there
    lda sending
    beq :+
    sec
    rts
:   cpx #2                  ; a jingle has slot B: none of its others meanwhile
    bne :+
    lda PORT+3
    cmp #2
    bne :+
    clc
    rts
:   tya
    sta slothas,x
    pha
    A16
    lda slotplays,x         ; what plays from there is over
    tay
    lda want
    sta slotplays,x
    A8
    tyx
    cpx #$FFFF
    beq @send
    jsr driven
    lda #2
    jsr say
@send:
    pla
    A16
    and #$00FF
    asl
    asl
    tax
    lda f:blobs,x
    sta sndfrom
    lda f:blobs+1,x
    sta sndfrom+1
    A8
    lda #3
    sta sending
    clc
    rts
@there:
    A16
    lda want
    sta slotplays,x
    A8
@plays:
    ldx want
    jsr driven
    lda sndhow
    jsr say
    clc
    rts

.segment "CODE"
songs: SONGS
blobs: BLOBS
effect_blobs: EFFECT_BLOBS
effect_driver: EFFECT_DRIVER
blob_slots: BLOB_SLOTS
