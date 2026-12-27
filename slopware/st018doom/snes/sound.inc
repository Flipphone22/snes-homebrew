; The SPC700 has every sound and song in its RAM (tools/spc.py); here are only the upload
; through its boot ROM and the commands.

.a8
.i16
sound_init:
    ldx #$BBAA
:   cpx $2140
    bne :-
    ldx #.loword(SPC_IMAGE)
    stx src
    lda #^SPC_IMAGE
    sta src+2
    lda #1
    sta $2141
    ldx #SPC_ORG
    stx $2142
    lda #$CC
    sta $2140
:   cmp $2140
    bne :-
    ldy #0
@byte:
    lda [src],y
    sta $2141
    tya
    sta $2140
:   cmp $2140
    bne :-
    iny
    cpy #SPC_LENGTH
    bne @byte
    stz $2141               ; run it
    ldx #SPC_ORG
    stx $2142
    tya
    inc
    ora #1
    sta $2140
:   cmp $2140
    bne :-
    ldx #0                  ; the driver takes over once it answers 0
    stx $2142
    stz $2141
    stz $2140
:   lda $2140
    bne :-
    stz songcnt
    rts

.a8
.i8
; Waits a moment for the driver to have taken the last command
.macro SOUNDREADY
    .local @wait, @go
    lda songcnt
@wait:
    cmp $2140
    beq @go
    iny
    bne @wait
@go:
.endmacro

cmd_sound:
    ENTER
    lda ARM_DATA
    sta tmp
    lda ARM_DATA
    sta tmp+1
    lda ARM_DATA
    and #$7F
    sta tmp+2
    bra sound_send
cmd_song:
    ENTER
    lda ARM_DATA
    sta tmp
    stz tmp+1
    lda ARM_DATA
    ora #$80
    sta tmp+2
sound_send:
    ldy #0
    SOUNDREADY
    lda tmp
    sta $2141
    lda tmp+1
    sta $2142
    lda tmp+2
    sta $2143
    inc songcnt
    lda songcnt
    sta $2140
    jmp loop
