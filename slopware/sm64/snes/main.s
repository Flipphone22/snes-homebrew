; The SNES side: shows the pictures the SA-1 draws and paints their backgrounds.
;
; A picture is 128 x 92 bytes in BW-RAM, line after line. Mode 7 shows it at twice the size with
; its axes swapped (M7A = M7D = 0), because then the PPU's address translation for 256 colours
; turns the linear bitmap into tiles while one DMA writes it. The screen is off for the 78 lines
; below and above the picture, long enough for all of it: no tearing, and VRAM holds only one.
; The main loop runs in WRAM, so as not to slow the SA-1's ROM down.
.p816
.smart -
.include "defs.inc"
.include "sounds.inc"       ; from tools/pack.py: where the sounds are
.include "skies.inc"        ; from tools/pack.py: where the skies are
.import __LOWCODE_LOAD__, __LOWCODE_RUN__, __LOWCODE_SIZE__
FONT = $C00000 + $6000      ; build.sh: 2 bits, 64 characters from the space on
SKY = $7F0000               ; the level's sky: 185 lines of 128 bytes, the horizon is at 92; it goes on where it ends
CANVAS = $7F8000            ; as in VRAM from $6000 on
.include "fonts.inc"         ; FONTZ: tools/fonts.py, packed; build.sh
LOOSE = $2000                ; bank $7E: what is unpacked: when the power comes on the icons, then for good the letters
FONTS = $7E0000 + LOOSE
SKYBYTES = 128 * 185 / 2
HORIZON = 93                ; the first line that is only below it: each goes on with the next one's begin

.zeropage
cleared:    .res 2
shown:      .res 2
skypic:     .res 2
pals:       .res 2
hud:        .res 2
wiped:      .res 2          ; WIPE, as it is set
holes:      .res 1          ; the lines' windows are on
wait:       .res 2          ; blanks since the last picture
at:         .res 2
left:       .res 2
oamnew:     .res 1
phase:      .res 1          ; 0: the next interrupt is the picture's end, 1: its start
tmp:        .res 4
made:       .res 2          ; Mario's corners, how often
sum:        .res 6
pt:         .res 3
xa:         .res 2          ; one byte each; written as two
ya:         .res 2
xb:         .res 2
yb:         .res 2
xc:         .res 2
yc:         .res 2
bucket:     .res 1
out:        .res 2          ; Mario's rows: where the next one goes
outb:       .res 2          ; their beginning
outmax:     .res 2
shp:        .res 3          ; his triangles' shades
shft:       .res 2
mlook:      .res 2
ordi:       .res 1
colr:       .res 2
corner:     .res 5          ; a triangle's corners, the first two again
ua:         .res 2          ; from the top one on
va:         .res 2
ub:         .res 1
vb:         .res 1
uc:         .res 1
vc:         .res 1
rows1:      .res 1          ; down to b and to c
rows2:      .res 1
pu:         .res 2          ; m_edge: from here to there
qu:         .res 1
part:       .res 2
step:       .res 2
start:      .res 2
ll:         .res 3          ; the two sides, 1/256 pixels, and what a row adds
hh:         .res 3
lls:        .res 2
hhs:        .res 2
rowat:      .res 2
haveia:     .res 1
texts:      .res 2          ; the text that is on the canvas
canvasnew:  .res 1          ; it is not in VRAM yet: so many sprites
attr:       .res 1          ; its sprites' palette
dark:       .res 1          ; not 0: colour 2, nearly black in all levels, for 1, white
slot:       .res 1          ; the next one
fnt:        .res 2          ; 192 for each alphabet
runx:       .res 1
runy:       .res 1
px:         .res 2          ; pixels from there on
lpt:        .res 3
rpt:        .res 3

.segment "LOWRAM"
oam:        .res 544
.include "mariomodel.inc"    ; MV corners, MT triangles, both even
.assert MT <= 128 && MV .mod 2 = 0 && MT .mod 2 = 0, error, "mario: the loops"
cornx:      .res MV         ; his corners in his own space, + 128
corny:      .res MV
cornz:      .res MV
seenx:      .res MV+2       ; and on the screen: pixels from his middle, + 128. This, seeny and order go to BW-RAM
seeny:      .res MV+2
order:      .res MT+2       ; the triangles that are seen, the farthest first; $FF
seenz:      .res MV+2
first:      .res 64
next:       .res MT
ia:         .res MT         ; the triangles' corners
ib:         .res MT
ic:         .res MT
icol:       .res MT         ; their colours
icol2:      .res MT         ; as metal
tables:     .res 576        ; nine factors by each half of a byte

.macro A8
    sep #$20
    .a8
.endmacro
.macro A16
    rep #$20
    .a16
.endmacro

.segment "CODE"
reset:
    sei
    clc
    xce
    jml :+
:   rep #$30
    .a16
    .i16
    lda #$01FF
    tcs
    lda #0
    tcd
    A8
    pha
    plb
    lda #$20
    sta $2200               ; hold the SA-1
    lda #$80
    sta $2100
    stz $4200
    stz $420B
    stz $420C
    ldx #$2101
:   stz a:0,x
    inx
    cpx #$2134
    bne :-
    ldx #$2101              ; the ones written twice
:   stz a:0,x
    inx
    cpx #$2116
    bne :-
    lda #1
    sta $420D               ; fast ROM
    ldx #$01F0              ; WRAM: pages 0 and 1 up to the stack, then the rest
:   stz a:0,x
    dex
    bpl :-
    ldx #$0200
    stx $2181
    stz $2183
    ldx #$FE00
    jsr wram_zero
    ldx #0
    stx $2181
    lda #1
    sta $2183
    jsr wram_zero

    ; VRAM: zeros, then the map of tiles in the low bytes: across it is the picture's y, down its x
    lda #$80
    sta $2115
    ldx #0
    stx $2116
    ldx #$1809
    stx $4300
    ldx #.loword(zero)
    stx $4302
    lda #^zero
    sta $4304
    ldx #0
    stx $4305
    lda #1
    sta $420B
    stz $2115               ; step after the low byte
    ldx #0
    stx $2116
    ldy #0
@map:                       ; Y: the place in the map
    tya
    and #$7F
    cmp #12
    bcs @outside
    asl
    asl
    asl
    asl
    sta tmp
    A16
    tya
    lsr
    lsr
    lsr
    lsr
    lsr
    lsr
    lsr
    A8
    cmp #16
    bcs @outside
    ora tmp
    bra :+
@outside:
    lda #255
:   sta $2118
    iny
    cpy #$4000
    bne @map

; the small characters come after the icons: below
    lda #$03                ; sprites 8 x 8 at $6000
    sta $2101
    lda #7
    sta $2105
    lda #$11
    sta $212C
    lda #$80
    sta $211A               ; nothing outside the map
    stz $211B
    stz $211B
    lda #$80                ; u = y / 2
    sta $211C
    stz $211C
    sta $211D               ; v = x / 2
    stz $211D
    stz $211E
    stz $211E
    lda #<-TOP
    sta $210E
    lda #>-TOP
    sta $210E

    ldx #0
    lda #$F0
:   sta a:oam,x
    inx
    cpx #512
    bne :-
    lda #$0B                ; two windows: outside the first or inside the second one there is neither picture nor sprite
    sta $2123
    lda #$BB                ; nor colour
    sta $2125
    lda #4                  ; a channel for them: four registers, once
    sta $4340
    lda #$26
    sta $4341
    lda #^WIPES
    sta $4344
    lda #$2A                ; all but 15 to 31 are larger
    sta a:oam+512+3
    lda #$AA
    sta a:oam+512
    sta a:oam+512+1
    sta a:oam+512+2
    ldx #19
:   sta a:oam+512+8,x
    dex
    bpl :-
    lda #1
    sta oamnew
    ldx #0
    stx $2102

    ldx #SA1_RESET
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
    lda #$80                ; the icons, for the other 256 sprites
    sta $2115
    ldx #$7000
    stx $2116
    ldx #$1801
    stx $4300
    ldx #LOOSE              ; from WRAM: they are packed
    stx $4302
    ldx #.loword(ICONS)
    lda #^ICONS
    jsr unlz
    lda #$7E
    sta $4304
    ldx #8192
    stx $4305
    lda #1
    sta $420B
    ldx #.loword(FONTZ)
    lda #^FONTZ
    jsr unlz
    ldx #0                  ; behind them 32 small characters: 2 bits a pixel become 4. At the empty ones are snowflakes: tools/icons.py
@char:
    lda f:smalls,x
    beq @last
    cmp #32
    beq @none
    phx
    A16
    txa
    asl
    asl
    asl
    asl
    adc #$7E00
    sta $2116
    lda f:smalls,x
    and #$FF
    sec
    sbc #32
    asl
    asl
    asl
    asl
    tax
    ldy #8
:   lda f:FONT,x
    sta $2118
    inx
    inx
    dey
    bne :-
    ldy #8
:   stz $2118
    dey
    bne :-
    A8
    plx
@none:
    inx
    bra @char
@last:
    lda #$80
    sta $2226               ; the SNES may write BW-RAM, all of it, and I-RAM
    stz $2228
    lda #$FF
    sta $2229
    ldx #$FF
:   stz SHARED,x
    dex
    bpl :-
    ldx #__LOWCODE_SIZE__ - 1
:   lda f:__LOWCODE_LOAD__,x
    sta a:__LOWCODE_RUN__,x
    dex
    bpl :-

    jsr sound_boot
    ldx #BOTTOM-1           ; interrupts by line
    stx $4209
    lda #$21                ; and the pad read automatically
    sta $4200
    lda $4211
    stz $2200               ; go
    cli
    jmp loop

.a8
.i16
wram_zero:                  ; X bytes from $2181 on
    stx $4305
    ldx #$8008
    stx $4300
    ldx #.loword(zero)
    stx $4302
    lda #^zero
    sta $4304
    lda #1
    sta $420B
    rts
zero: .word 0
; tools/lz.py's at A:X to LOOSE: as sa1/head.S's lz. Only when the power comes on
.a8
.i16
unlz:
    stx pt
    sta pt+2
    rep #$30
    .a16
    ldy #0
    ldx #LOOSE
@token:
    lda [pt],y
    iny
    and #$FF
    sta part
    lsr
    lsr
    lsr
    lsr
    beq @far
    jsr @more
    sta step
    A8
:   lda [pt],y
    sta f:$7E0000,x
    iny
    inx
    A16
    dec step
    A8
    bne :-
    A16
@far:
    lda [pt],y
    beq @end
    iny
    iny
    sta start
    lda part
    and #15
    jsr @more
    clc
    adc #4
    sta step
    phy
    txa
    sec
    sbc start
    tay
    A8
    phb
    lda #$7E
    pha
    plb
:   lda a:$0000,y
    sta a:$0000,x
    iny
    inx
    A16
    dec step
    A8
    bne :-
    plb
    A16
    ply
    bra @token
@end:
    A8
    rts
    .a16
@more:                      ; 15: and what follows, while it is 255
    cmp #15
    bne @enough
    sta ll
:   lda [pt],y
    iny
    and #$FF
    pha
    clc
    adc ll
    sta ll
    pla
    cmp #255
    beq :-
    lda ll
@enough:
    rts
.a8
.i16

smalls: .byte " FPS          . 0123456789", 0        ; each at the place its number has from the space on, but the letters: game/main.c

; ---------------------------------------------------------------- in WRAM: the main loop
.segment "LOWCODE"
.a8
.i16
loop:
    ldy #10                 ; not at I-RAM all the time: the SA-1 has its stack there
:   dey
    bne :-
    ldx SKY_PIC
    cpx skypic
    beq :+
    jsr sky
    bra loop
:   ldx CLEAR_REQ
    cpx cleared
    beq :+
    jsr clear
    bra loop
:   ldx MARIO_REQ
    cpx made
    beq :+
    jsr mario
    bra loop
:   ldx HUD_REQ
    cpx hud
    beq :+
    jmp letters
:   jsr sound
    jsr snow
    bra loop

; Another sky: two points a byte in ROM, one in WRAM
sky:
    stx skypic
    ldy #0
    sty $2181
    lda #1
    sta $2183
    A16
    txa
    and #31
    tax
    A8
    cpx #11
    bcs @plain
    A16
    txa
    lda #0
    sta pt
    A8
    lda #$42                ; the SA-1 has put it there: game/items.c, unpack_sky
    sta pt+2
:   lda [pt],y
    and #15
    ora #224
    sta $2180
    lda [pt],y
    lsr
    lsr
    lsr
    lsr
    ora #224
    sta $2180
    iny
    cpy #SKYBYTES
    bne :-
    bra @deep
@plain:
    lda #224
:   sta $2180
    sta $2180
    iny
    cpy #SKYBYTES
    bne :-
@deep:
    ldx skypic              ; + 32: a sea of lava, from the horizon down
    cpx #32
    bcc @done
    ldy #128 * HORIZON
    sty $2181
    lda #1
    sta $2183
    ldy #128 * (185 - HORIZON)
    lda #240
:   sta $2180
    dey
    bne :-
@done:
    rts

; A background: PICTURE bytes from the sky in WRAM to BW-RAM, in pieces so that the interrupt is
; not late by more than a few lines.
clear:
    cpx CLEAR_REQ
    beq :+
    rts                     ; being written
:   stx cleared
    ldx CLEAR_AT
    stx at
    ldx CLEAR_FROM
    stx tmp
    ldx #PICTURE / 736
    stx left
@wait:
    cli
@piece:
    sei                     ; not when an interrupt is due before it ends: 4.3 lines
    lda $213F
    lda $2137
    lda $213D
    sec
    sbc #BOTTOM-7
    cmp #7
    bcc @wait
    sbc #<(TOP-7-(BOTTOM-7))
    cmp #7
    bcc @wait
    ldx tmp
    sei                     ; $2181 and channel 1 in one go
    stx $2181
    lda #1
    sta $2183
    ldx #$8080              ; from $2180 on to the A bus
    stx $4310
    ldx at
    stx $4312
    lda #$41
    sta $4314
    ldx #736
    stx $4315
    lda #2
    sta $420B
    cli
    A16
    lda tmp
    clc
    adc #736
    sta tmp
    lda at
    clc
    adc #736
    sta at
    A8
    ldx left
    dex
    stx left
    bne @piece
    ldx cleared
    stx CLEARED
    rts

; The text at the top as sprites, 32 to a line
letters:
    stx hud
    ldy #0
    ldx #0
@next:
    cpy #15
    bcc @icon
    cpy #32
    bcs @icon
    lda HUD_TEXT,y
    beq @none
    sec
    sbc #<(32 - $E0)
    sta a:oam+2,x
    phy
    A16
    tya
    asl
    asl
    asl
    A8
    clc
    adc #4
    sta a:oam,x
    ply
    lda #BOTTOM - 12
    sta a:oam+1,x
    lda #$3F                ; palette 7, in front
    sta a:oam+3,x
    bra @more
@icon:                      ; 16 x 16, eight in a row of tiles, from tile 256 on
    lda HUD_TEXT,y
    beq @none
    dec
    sta tmp
    and #7
    asl
    sta a:oam+2,x
    lda tmp
    and #$38
    asl
    asl
    ora a:oam+2,x
    sta a:oam+2,x
    lda iconx,y
    sta a:oam,x
    lda icony,y
    cpy #41
    bcc :+
    cpy #45
    bcs :+
    clc
    adc METER_Y
:   sta a:oam+1,x
    lda #$3F
    sta a:oam+3,x
    bra @more
@none:
    lda #$F0
    sta a:oam+1,x
@more:
    inx
    inx
    inx
    inx
    iny
    cpy #48
    beq :+
    jmp @next
:   ldx TEXT_REQ
    cpx texts
    bne compose
    lda #1
    sta oamnew
    jmp loop

; What somebody says, menus, titles: a text in TALK, put together from the original's letters (tools/fonts.py) on a canvas of 64 sprites of
; 16 x 16. In it: 0 its end; 1, x, y: goes on there; 9, y: the same at 16; 10: the next line; 2 to 4: another alphabet; else a character
compose:
    stx texts
    jsr snow_none
    stz canvasnew
    lda #$3E                ; palette 7, in front
    sta attr
    A16                     ; clean
    lda #0
    ldx #8192 - 16
:   .repeat 8, n
    sta f:CANVAS + 2*n,x
    .endrepeat
    txa
    sec
    sbc #16
    tax
    lda #0
    cpx #$8000
    bcc :-
    stz fnt
    A8
    stz slot
    stz dark
    lda TALK+2
    bne :+
    jmp @end
:   sta pt+2
    ldy TALK
    sty pt
    ldy #0
    lda #16
    sta runx
    lda #TOP + 125
    sta runy
    stz px
    stz px+1
@char:
    lda [pt],y
    bne :+
    jmp @end
:   iny
    cmp #32
    bcc :+
    jmp @glyph
:
    cmp #10
    beq @newline
    cmp #9
    beq @at
    cmp #1
    beq @there
    cmp #7                  ; 7: black in the levels
    beq @dark
    cmp #5
    bcc :+
    pha                     ; 5: black for white, 6: as usual
    jsr run_ends
    pla
    asl
    eor #$36                ; $3C, $3A
    cmp #$3A
    bne @ink
    lda #$3E
@ink:
    sta attr
    bra @char
@dark:
    sta dark
    jmp @char
:   dec                     ; 2, 3, 4: 0, 1, 2 times 192
    dec
    A16
    and #3
    xba
    lsr
    lsr
    sta fnt
    asl
    adc fnt
    sta fnt
    A8
    bra @char
@newline:
    jsr run_ends
    lda runy
    clc
    adc #16
    sta runy
    bra @char
@there:
    jsr run_ends
    lda [pt],y
    iny
    bra :+
@at:
    jsr run_ends
    lda #16
:   sta runx
    lda [pt],y
    iny
    clc
    adc #TOP
    sta runy
    bra @char
@end:
    jsr run_ends
    lda slot                ; the others are not there
    A16
    and #$FF
    asl
    asl
    tax
    A8
:   cpx #256
    bcs :+
    lda #$F0
    sta a:oam+192+1,x
    inx
    inx
    inx
    inx
    bra :-
:   sei
    lda #1
    sta oamnew
    lda slot
    beq :+
    sta canvasnew
:   cli
    jmp loop
@glyph:
    phy
    A16
    and #$7F
    sec
    sbc #32
    sta tmp
    asl
    adc fnt
    tax
    lda f:FONTS,x           ; its picture
    sta tmp+2
    lda fnt
    lsr
    adc tmp
    tax
    lda f:FONTS+576,x
    and #$FF
    pha                     ; how wide
    lda px                  ; is there room
    lsr
    lsr
    lsr
    lsr
    sep #$21
    .a8
    adc slot
    cmp #63
    bcs @skip
    ldx tmp+2
    beq @skip
    jsr half
    ldy fnt
    cpy #192
    bne @skip
    A16
    lda px
    pha
    clc
    adc #8
    sta px
    A8
    jsr half
    ply
    sty px
@skip:
    A16
    pla
    clc
    adc px
    sta px
    A8
    ply
    jmp @char

run_ends:                   ; its sprites
    phy
    lda px
    beq @none
    ldx fnt                 ; the coloured ones are 4 wider than they are far apart
    cpx #192
    bne :+
    clc
    adc #4
:   clc
    adc #15                 ; 256 is too wide
    lsr
    lsr
    lsr
    lsr
    sta tmp                 ; so many
    lda slot
    A16
    and #$FF
    asl
    asl
    tax
    A8
    lda runx
    sta tmp+1
@one:
    lda slot
    cmp #64
    bcs @none
    asl
    and #$0E
    sta a:oam+192+2,x
    lda slot
    and #$38
    asl
    asl
    ora a:oam+192+2,x
    sta a:oam+192+2,x
    lda tmp+1
    sta a:oam+192,x
    clc
    adc #16
    sta tmp+1
    lda runy
    sta a:oam+192+1,x
    lda attr
    sta a:oam+192+3,x
    inx
    inx
    inx
    inx
    inc slot
    dec tmp
    bne @one
@none:
    stz px
    stz px+1
    ply
    rts

canvas_at:                  ; A: a column of 8 pixels, 16 bits; to its place in the bank
    .a16
    lsr
    php
    clc
    adc tmp
    pha
    and #$38
    xba                     ; 8 of them: two rows of 16 tiles, 1024 bytes
    lsr
    sta part
    pla
    and #7
    asl
    plp
    adc #0                  ; its right half
    asl
    asl
    asl
    asl
    asl
    adc part
    adc #.loword(CANVAS)
    rts
.a8
half:                       ; eight pixels of a letter at px: X: where they are in FONTS
    stx rowat
    lda #^CANVAS
    sta lpt+2
    sta rpt+2
    A16
    lda slot
    and #$FF
    sta tmp
    lda px
    lsr
    lsr
    lsr
    pha
    jsr canvas_at
    sta lpt
    pla
    inc
    jsr canvas_at
    sta rpt
    lda px
    and #7
    tax
    A8
    lda f:shifts,x
    sta $4202               ; 0: not shifted
    sta part
    ldx rowat
    ldy #0
    jsr rows8
    ldy fnt
    cpy #384                ; the menus' are 8 high
    beq @done
    ldy #512
    jsr rows8
@done:
    rts
rows8:
    lda #8
    sta part+1
@row:
    lda dark
    bne @swapped
    jsr plane
    iny
    jsr plane
@others:
    A16
    tya
    clc
    adc #15
    tay
    A8
    jsr plane
    iny
    jsr plane
    A16
    tya
    sec
    sbc #15
    tay
    A8
    dec part+1
    bne @row
    rts
@swapped:
    iny
    jsr plane
    dey
    jsr plane
    iny
    bra @others
plane:
    lda f:FONTS,x
    inx
    cmp #0
    beq @none
    sta $4203
    pha
    lda part
    beq @whole
    lda $4217
    ora [lpt],y
    sta [lpt],y
    lda $4216
    ora [rpt],y
    sta [rpt],y
    pla
@none:
    rts
@whole:
    pla
    ora [lpt],y
    sta [lpt],y
    rts
shifts: .byte 0, 128, 64, 32, 16, 8, 4, 2

; Mario's head, x, two figures; TIME 0'00"0; then from 32 on star, x, two figures, coin, x, three, the power meter's four, red coin, how many
iconx: .byte 8, 21, 33, 45, 130, 142, 153, 166, 182, 191, 199, 211, 219, 224, 231
    .res 17
    .byte 203, 216, 228, 240, 140, 153, 165, 177, 189, 104, 120, 104, 120, 140, 153, 0
icony: .res 4, TOP+4
    .res 11, TOP+22
    .res 17
    .res 9, TOP+4
    .byte TOP+2, TOP+2, TOP+18, TOP+18, TOP+40, TOP+40, 0

; ---------------------------------------------------------------- in WRAM: Mario's corners for the next picture
; game/render.c, corners() is the same in C. JOB: 9 factors, three for each of x, y and depth; the three sums to begin with;
; where his corners are; the triangles; where to. Tables have a factor times each half of a byte; the carry goes on from sum to sum
.a8
.i16
mario:
    stx made
    lda haveia              ; the triangles never change
    beq @take
    jmp m_have
@take:
    inc haveia
    A16
    lda f:JOB+52
    sta pt
    lda f:JOB+53
    sta pt+1
    ldy #3*MT-2
:   lda [pt],y
    sta ia,y
    dey
    dey
    bpl :-
    lda pt
    sec
    sbc #MB-6
    sta pt
    ldx #0
    ldy #0
    A8
:   lda [pt],y
    sta icol,x
    iny
    lda [pt],y
    sta icol2,x
    dey
    A16
    tya
    clc
    adc #8
    tay
    A8
    inx
    cpx #MT
    bne :-
m_have:
    A16
    lda f:JOB+48
    sta pt
    lda f:JOB+49
    sta pt+1
    lda f:JOB+50
    bpl :+
    jsr m_packed
    bra m_posed
:   ldy #3*MV-2
:   lda [pt],y
    sta cornx,y
    dey
    dey
    bpl :-
m_posed:
    ldx #0                  ; the tables: 32 bytes for the high halves of x's part of x, 32 for the low ones, y's part of x...
    ldy #0
m_table:
    tya                     ; from is in the first of the three
    beq @first
    cmp #6
    beq @first
    cmp #12
    beq @first
    lda #0
    bra @from
@first:
    phx
    tyx
    beq :+
    ldx #2
    cmp #6
    beq :+
    ldx #4
:   lda f:JOB+18,x
    plx
@from:
    sta sum
    phx
    tyx
    lda f:JOB,x
    plx
    sta part
    lda sum
    .repeat 16, i
    sta tables+2*i,x
    .if i < 15
    clc
    adc part
    .endif
    .endrepeat
    lda part
    .repeat 4
    cmp #$8000
    ror
    .endrepeat
    sta part
    lda #0
    .repeat 16, i
    sta tables+32+2*i,x
    .if i < 15
    clc
    adc part
    .endif
    .endrepeat
    txa
    clc
    adc #64
    tax
    iny
    iny
    cpy #18
    beq :+
    jmp m_table
:   sep #$10                ; the halves' places are in ROM, as this bank shows it
    .i8
    ldx #0
m_corner:
    stx corner
    ldy cornx,x
    ldx a:lows,y
    lda a:highs,y
    tay
    clc
    .repeat 3, j
    lda tables+192*j,y
    adc tables+192*j+32,x
    sta sum+2*j
    .endrepeat
    ldx corner
    ldy corny,x
    ldx a:lows,y
    lda a:highs,y
    tay
    .repeat 3, j
    lda sum+2*j
    adc tables+192*j+64,y
    adc tables+192*j+96,x
    sta sum+2*j
    .endrepeat
    ldx corner
    ldy cornz,x
    ldx a:lows,y
    lda a:highs,y
    tay
    .repeat 3, j
    lda sum+2*j
    adc tables+192*j+128,y
    adc tables+192*j+160,x
    sta sum+2*j
    .endrepeat
    ldx corner
    A8
    lda sum+1
    sta seenx,x
    lda sum+3
    sta seeny,x
    lda sum+5
    sta seenz,x
    A16
    lda CLEAR_REQ           ; that is in more of a hurry
    cmp cleared
    beq :+
    jsr meanwhile
:   inx
    cpx #MV
    beq :+
    jmp m_corner
:
    lda #$FFFF
    .repeat 32, n
    sta first+2*n
    .endrepeat
    A8
    ldy #MT-1
    bra m_seen              ; the head, a picture: always there
m_triangle:
    ldx ia,y
    lda seenx,x
    sta xa
    lda seeny,x
    sta ya
    ldx ib,y
    lda seenx,x
    sta xb
    lda seeny,x
    sta yb
    ldx ic,y
    lda seenx,x
    sta xc
    lda seeny,x
    sta yc
    A16                     ; twice its area: xa yb - xa yc + xb yc - xb ya + xc ya - xc yb
    ldx xa
    stx $4202
    ldx yb
    stx $4203
    ldx yc
    nop
    lda $4216
    stx $4203
    ldx xb
    nop
    sec
    sbc $4216
    stx $4202
    ldx yc
    stx $4203
    ldx ya
    nop
    clc
    adc $4216
    stx $4203
    ldx xc
    nop
    sec
    sbc $4216
    stx $4202
    ldx ya
    stx $4203
    ldx yb
    nop
    clc
    adc $4216
    stx $4203
    nop
    nop
    nop
    sec
    sbc $4216
    A8
    bpl m_behind
m_seen:
    ldx ia,y                ; by depth
    lda seenz,x
    ldx ib,y
    clc
    adc seenz,x
    ldx ic,y
    clc
    adc seenz,x
    lsr
    lsr
    tax
    lda first,x
    sta next,y
    tya
    sta first,x
m_behind:
    lda CLEAR_REQ
    cmp cleared
    beq :+
    jsr meanwhile
:   dey
    bmi :+
    jmp m_triangle
:
    ldy #0
    ldx #63
m_bucket:
    lda first,x
    bmi m_empty
    stx bucket
:   sta order,y
    iny
    tax
    lda next,x
    bpl :-
    ldx bucket
m_empty:
    dex
    bpl m_bucket
    lda #$FF
    sta order,y
    rep #$30
    .a16
    .i16
    tya
    and #$00FF
    clc
    adc #2*(MV+2)+2
    lsr
    sta tmp                 ; so many words
    lda f:JOB+56
    tax
    ldy #0
:   lda seenx,y
    sta f:$410000,x
    inx
    inx
    iny
    iny
    dec tmp
    bne :-
    jsr m_spans
    ldx made
    stx MARIO_DONE
    rts

; His triangles' rows, for the picture's painter (sa1/render.S, mario_draw): a word that is not 0 if they are all there, then
; for each row its place, 128 * line + column from where his middle is 128, 128, and twice its width. Other words there: 0, a
; colour follows; 512, his head; 514, the end. As small() in game/render.c
.a16
.i16
m_spans:
    ldx #$2E00              ; behind the pictures there is room
    lda f:JOB+56
    cmp #$C040
    beq :+
    ldx #$6E00
:   stx outb
    lda #0
    sta f:$410000,x
    txa
    clc
    adc #4608 - 1024 - 4*93 - 16     ; the last 512 bytes are game/objects.c's: KEPT, and behind the other picture BITS
    sta outmax
    inx
    inx
    stx out
    lda f:JOB+58
    sta shp
    lda f:JOB+59
    sta shp+1
    lda f:JOB+62
    asl
    sta shft
    lda f:JOB+63            ; how he looks: 1 metal
    and #1
    sta mlook
    sep #$30
    .a8
    .i8
    stz ordi
    stz ll+2
    stz hh+2
    jmp m_span
m_bad:
    rep #$10
    rts
m_spans_end:
    rep #$30
    .a16
    .i16
    ldx out
    lda #514
    sta f:$410002,x
    ldx outb
    lda #1
    sta f:$410000,x
    A8
    rts
m_head:
    rep #$30
    .a16
    .i16
    ldx out
    lda #512
    sta f:$410002,x
    inx
    inx
    inx
    inx
    stx out
    sep #$30
    .a8
    .i8
m_span:
    lda CLEAR_REQ
    cmp cleared
    beq :+
    jsr meanwhile
:   ldx ordi
    inc ordi
    ldy order,x
    cpy #$FF
    beq m_spans_end
    cpy #MT-1
    beq m_head
    lda [shp],y
    ldx shft
    beq :++
:   lsr
    dex
    bne :-
:   and #3
    ldx mlook
    bne @metal
    ora icol,y
    bra @colour
@metal:
    ora icol2,y
@colour:
    sta colr
    sta colr+1
    ldx ia,y
    stx corner
    stx corner+3
    ldx ic,y
    stx corner+2
    ldx ib,y
    stx corner+1
    stx corner+4
    txa                     ; which one is the top one
    tay
    ldx corner
    lda seeny,y
    cmp seeny,x
    bcs :+
    ldx corner+2
    lda seeny,x
    cmp seeny,y
    ldx #1
    bcs :++
    ldx #2
    bra :++
:   ldy corner+2
    lda seeny,y
    cmp seeny,x
    ldx #0
    bcs :+
    ldx #2
:   ldy corner,x
    lda seenx,y
    sta ua
    lda seeny,y
    sta va
    ldy corner+1,x
    lda seenx,y
    sta ub
    lda seeny,y
    sta vb
    ldy corner+2,x
    lda seenx,y
    sta uc
    lda seeny,y
    sta vc
    sec
    sbc va
    sta rows2
    cmp #93
    bcc :+
    jmp m_bad
:
    lda vb
    sec
    sbc va
    sta rows1
    cmp #93
    bcc :+
    jmp m_bad
:
    rep #$30
    .a16
    .i16
    lda out
    cmp outmax
    bcc :+
    A8
    rts
    .a16
:   tax
    lda #0
    sta f:$410002,x
    lda colr
    sta f:$410004,x
    txa
    clc
    adc #6
    sta out
    lda va
    and #$00FF
    xba
    lsr
    sta rowat
    sep #$30
    .a8
    .i8
    lda ua
    sta pu
    ldx rows1
    beq :+
    lda ub
    jsr m_left
:   ldx rows2
    beq :+
    lda uc
    jsr m_right
:   lda rows1               ; as far as the nearer of the two
    cmp rows2
    bcc :+
    lda rows2
:   tax
    beq :+
    jsr m_rows
:   lda rows2
    sec
    sbc rows1
    beq @next
    bcc :+
    tax                     ; then the left side has a corner
    lda ub
    sta pu
    lda uc
    phx
    jsr m_left
    plx
    jsr m_rows
    bra @next
:   eor #$FF                ; or the right one
    inc
    tax
    lda uc
    sta pu
    lda ub
    phx
    jsr m_right
    plx
    jsr m_rows
@next:
    jmp m_span

m_left:
    jsr m_edge
    .a16
    sta ll
    lda step
    sta lls
    A8
    rts
m_right:
    jsr m_edge
    .a16
    sta hh
    lda step
    sta hhs
    A8
    rts
; From pu to A in X rows. Back with 16 bits: where it begins
.a8
.i8
m_edge:
    sec
    sbc pu
    bcs @right
    eor #$FF
    inc
    sta $4202
    lda partl,x
    sta $4203
    A16
    lda #127
    clc
    nop
    adc $4216
    asl
    xba
    and #$00FF
    sta part
    A8
    lda parth,x
    sta $4203
    A16
    nop
    nop
    lda $4216
    asl
    clc
    adc part
    eor #$FFFF
    inc
    bra @both
.a8
@right:
    sta $4202
    lda partl,x
    sta $4203
    A16
    nop
    nop
    nop
    lda $4216
    asl
    xba
    and #$00FF
    sta part
    A8
    lda parth,x
    sta $4203
    A16
    nop
    nop
    lda $4216
    asl
    clc
    adc part
@both:
    sta step
    cmp #$8000
    ror
    clc
    adc #128
    sta start
    lda pu
    and #$00FF
    xba
    clc
    adc start
    rts
.a8
.i8
m_rows:                     ; X of them
    txy
    rep #$30
    .a16
    .i16
    ldx out
@row:
    lda hh+1                ; the byte behind the high one is 0
    sec
    sbc ll+1
    beq @none
    bcc @none
    asl
    sta f:$410002,x
    lda ll+1
    adc rowat               ; no carry: asl
    sta f:$410000,x
    inx
    inx
    inx
    inx
@none:
    lda ll
    clc
    adc lls
    sta ll
    lda hh
    clc
    adc hhs
    sta hh
    lda rowat
    clc
    adc #128
    sta rowat
    dey
    bne @row
    stx out
    sep #$30
    .a8
    .i8
    rts
partl:                      ; 32768 / rows
    .byte <32767, <32767
    .repeat 91, n
    .byte <(32768 / (n + 2))
    .endrepeat
parth:
    .byte >32767, >32767
    .repeat 91, n
    .byte >(32768 / (n + 2))
    .endrepeat
.a8
.i16

; a pose of tools/poses.py that is kept as what it has that another has not: his corners to cornx, his shades to where JOB says
m_packed:
    .a16
    .i16
    stz step
    ldy #18
    lda [pt],y              ; the other's place / 8
    .repeat 3
    asl
    rol step
    .endrepeat
    clc
    adc #.loword(FRAMES+8)
    sta lpt
    lda step
    adc #.hiword(FRAMES+8)
    sep #$20
    .a8
    sta lpt+2
    rep #$20
    .a16
    ldy #3*MV+MT-2          ; its corners and its shades: these over seenx, for now
:   lda [lpt],y
    sta cornx,y
    dey
    dey
    bpl :-
    ldy #20
    ldx #0
:   lda [pt],y              ; four numbers; each comes out as a byte, so that sums of two at once are right
    and #$0F0F
    clc
    adc cornx,x
    sec
    sbc #$0808
    sta cornx,x
    lda [pt],y
    lsr
    lsr
    lsr
    lsr
    and #$0F0F
    clc
    adc cornx+2,x
    sec
    sbc #$0808
    sta cornx+2,x
    iny
    iny
    inx
    inx
    inx
    inx
    cpx #3*MV
    bcc :-
    lda CLEAR_REQ
    cmp cleared
    beq :+
    jsr meanwhile
:   stz start               ; what differs by more
    lda #164
    sta step
    ldy #126
m_differs:
    lda [pt],y
    beq m_same
    phy
    sta sum
    ldx start
    ldy step
@bit:
    lsr sum
    bcc :+
    sep #$20
    .a8
    lda [pt],y
    sta cornx,x
    rep #$20
    .a16
    iny
:   inx
    lda sum
    bne @bit
    sty step
    ply
m_same:
    lda start
    clc
    adc #16
    sta start
    iny
    iny
    cpy #164
    bcc m_differs
    lda f:JOB+58
    tax
    ldy #0
:   lda cornx+3*MV,y
    sta f:$410000,x
    inx
    inx
    iny
    iny
    cpy #MT
    bcc :-
    rts
.assert 3*MV+MT <= seeny+MV+2-cornx, error, "m_packed: over other things"

meanwhile:                  ; a background, in the middle of that
    php
    rep #$30
    .a16
    .i16
    pha
    phx
    phy
    lda tmp
    pha
    A8
    ldx CLEAR_REQ
    jsr clear
    A16
    pla
    sta tmp
    ply
    plx
    pla
    plp
    rts

; ---------------------------------------------------------------- in WRAM: the interrupts
irq_far:
    rep #$30
    .a16
    .i16
    pha
    phx
    phy
    A8
    lda f:$004211
    lda phase
    beq bottom
    ; the picture begins, after this line
:   bit $4212
    bvc :-
    lda SKY_REQ
    beq :+
    lda #$0F
    sta $2100
:   lda holes
    beq :+
    ldx #.loword(WIPES)     ; from here on: at the top of the screen VRAM may still be filled
    stx $4348
    lda #1
    sta $434A
    lda #$10
    sta $420C
:   stz phase
    ldx #BOTTOM-1
    stx $4209
    rep #$30
    ply
    plx
    pla
    rti
.a8
bottom:                     ; and here it ends: time for VRAM
:   bit $4212
    bvc :-
    lda #$80
    sta $2100
    stz $420C
    lda #1
    sta phase
    ldx WIPE
    cpx wiped
    beq :+
    jsr wipe
:                           ; how the film has the picture: game/ending.inc, film_window
    lda f:SEEN              ; every register twice: low, high
    sta $211C
    lda f:SEEN+1
    sta $211C
    lda f:SEEN+2
    sta $211D
    lda f:SEEN+3
    sta $211D
    lda f:SEEN+4
    sta $210D
    lda f:SEEN+5
    sta $210D
    lda f:SEEN+6
    sta $210E
    lda f:SEEN+7
    sta $210E
    ldx #TOP-1
    stx $4209
    ldx wait
    inx
    stx wait
    ldx VBLANKS
    inx
    stx VBLANKS
    ldx BLOCK_REQ
    beq :+
    cpx BLOCK
    beq :+
    txa
    ora #$80                ; the same in the banks $20-$3F
    sta $2221
    stx BLOCK
:   lda canvasnew           ; the picture waits for the next blank then
    beq :+
    jsr canvas
    bra @done
:   ldx PAL_REQ
    cpx pals
    beq :+
    jsr palette
    bra @done
:   ldx SHOW_REQ
    cpx shown
    beq @done
    ldx wait
    cpx #2                  ; the game has 30 pictures a second
    bcc @done
    ldx shown
    inx
    stx shown
    A16
    txa
    and #3
    asl
    tax
    lda SHOW_AT,x
    sta $4302
    A8
    lda #$8C                ; step 1 after the high byte, addresses turned as for 256 colours
    sta $2115
    ldx #0
    stx $2116
    stx wait
    ldx #$1900
    stx $4300
    lda #$41
    sta $4304
    ldx #PICTURE
    stx $4305
    lda #1
    sta $420B
    ldx shown
    stx SHOWN
@done:
    lda oamnew
    beq :+
    stz oamnew
    ldx #0
    stx $2102
    ldx #$0400
    stx $4300
    ldx #.loword(oam)
    stx $4302
    stz $4304
    ldx #544
    stx $4305
    lda #1
    sta $420B
:   lda $4212               ; the pad: read since line 225
    and #1
    bne :-
    ldx $4218
    stx PAD
    lda VBLANKS
    and #15
    asl
    rep #$30
    .a16
    and #$1E
    tay
    txa
    tyx
    sta f:PADS,x
    .a8
    ply
    plx
    pla
    rti

wipe:
    .a8
    .i16
    stx wiped
    stz holes
    stz $212E
    stz $2130
    stz $2131
    lda #$E0
    sta $2132
    lda wiped+1
    beq @end
    dec
    beq @hole
    dec
    beq :+
    lda #$80                ; black: taken away
:   ora #$31                ; the picture, the sprites and what is behind
    sta $2131
    lda wiped
    ora #$E0
    sta $2132
@end:
    rts
@hole:
    lda #$11
    sta $212E
    lda #$80                ; black there
    sta $2130
    inc holes
    lda wiped
    bpl @end
    lda #$20                ; only what is behind
    sta $2131
    lda #$FF
    sta $2132
    rts

; The canvas: 1024 bytes for each eight sprites
.a8
.i16
canvas:
    dec
    lsr
    lsr
    lsr
    inc
    asl
    asl
    sta $4306
    stz $4305
    stz canvasnew
    lda #$80
    sta $2115
    ldx #$6000
    stx $2116
    ldx #$1801
    stx $4300
    ldx #.loword(CANVAS)
    stx $4302
    lda #^CANVAS
    sta $4304
    lda #1
    sta $420B
    rts

; 256 colours
.a8
.i16
palette:
    stx pals
    ldx PAL_AT
    stx $4302
    lda PAL_AT+2
    sta $4304
    stz $2121
    ldx #$2200
    stx $4300
    ldx #512
    stx $4305
    lda #1
    sta $420B
    ldx pals
    stx PALETTES
    rts

.include "sound.s"
.include "snow.s"
.segment "CODE"
lows:                       ; twice a byte's low half, twice its high half
    .repeat 256, n
    .byte (n & 15) * 2
    .endrepeat
highs:
    .repeat 256, n
    .byte (n >> 4) * 2
    .endrepeat
    .byte 0
.segment "BANK0"
start_far:
    jml reset
irq:
    jml irq_go
nothing:
    rti
irq_go = irq_far

.segment "HEADER"
    .byte "SM64 SA-1            "
    .byte $23               ; SA-1
    .byte $35               ; SA-1, RAM with a battery
    .byte 13                ; 8 MB
    .byte 8                 ; 256 KB
    .byte 1                 ; NTSC
    .byte 0, 0
    .word 0, 0              ; written by mkrom.py
.segment "VECTORS"
    .word 0, 0, nothing, nothing, nothing, nothing, 0, irq
    .word 0, 0, nothing, 0, nothing, nothing, start_far, nothing
