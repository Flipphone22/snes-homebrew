; Snow (envfx_snow.c), and the flakes that hang in deep water: small sprites, for in the original too they are nearer to the camera than Mario ever is. This processor has the time.
; game/snow.inc tells for each picture how the camera moved; the flakes are kept as the camera sees them: x, y, depth, 256 is 4 units. The original has 140 round a place
; before the camera, of which some 45 can be seen; here only those are, and one that leaves the picture comes in at the other side.
; They have the sprites that a text's canvas has otherwise. Eight flakes at a time, so that Mario's corners need not wait
.segment "ZEROPAGE"
snowat:     .res 2          ; the picture that they are ready for
snowx:      .res 2          ; the next one's place, so far
snowend:    .res 2
snowoam:    .res 2
snowon:     .res 1          ; they are there: 1 snow, 2 in water
snown:      .res 2          ; how many; what kind. As in the mailbox
snowtx:     .res 2
snowty:     .res 2
snowtz:     .res 2
snowyaw:    .res 1
snowpitch:  .res 1
snowys:     .res 1          ; their signs
snowps:     .res 1
snowpiv:    .res 1          ; depth at which a flake does not move when the camera turns
snowmin:    .res 1
snowmax:    .res 1
snowmask:   .res 2          ; how they flutter
snowhalf:   .res 2
snowtiles:  .res 1
snowseed:   .res 2
snowcnt:    .res 1
snowt:      .res 2
snowsign:   .res 1
snowneg:    .res 2
snowsz:     .res 2          ; snowsize or snowdeep
snowdm:     .res 2
.segment "LOWCODE"
FL = $7E6000                ; 48 times x, y, depth
SNOWOAM = 192
.macro PRODUCT signs        ; A: a signed difference whose carry says that it is not negative; 4202 has the other's amount: A = their product, 16 bits
    .local neg, sum
    bcs :+
    eor #$FF
    inc
    clc
:   sta $4203
    lda #0
    sbc #0
    eor signs
    A16
    bmi neg
    nop
    lda $4216
    bra sum
neg:
    lda #0
    sec
    sbc $4216
sum:
    clc
.endmacro
.a8
.i16
snow_none:                  ; the sprites are the canvas's again
    ldx #15
    lda #$AA
:   sta a:oam+512+12,x
    dex
    bpl :-
    lda snowon
    beq @done
    ldx #SNOWOAM
    lda #$F0
:   sta a:oam+1,x
    inx
    inx
    inx
    inx
    cpx #SNOWOAM+256
    bne :-
    lda #1
    sta oamnew
    stz snowon
@done:
    rts
snow_random:                ; A: 16 bits
    .a16
    lda snowseed
    asl
    asl
    adc snowseed
    clc
    adc #$3619
    sta snowseed
    xba
    eor snowseed
    rts
.a8
snow:
    ldx snowx
    cpx snowend
    bcc sn_some
    ldx shown
    cpx snowat
    beq sn_none
    stx snowat
    ldx #0
    stx snowx
    stx snowend
    lda TALK+2              ; its bank only: text_none leaves the rest
    bne sn_none               ; somebody speaks: compose has the sprites
    A16
    lda shown
    and #3
    asl
    sta snowt
    asl
    asl
    adc snowt
    tax
    lda SNOW,x
    sta snown
    lda SNOW+2,x
    sta snowtx
    lda SNOW+4,x
    sta snowty
    lda SNOW+6,x
    sta snowtz
    lda SNOW+8,x
    sta snowyaw
    A8
    lda snown
    bne :+
    lda snowon
    beq sn_none
    jmp snow_none
:   jmp sn_begin
sn_none:
    rts
sn_some:
    lda #8
    sta snowcnt
sn_flake:
    lda snowyaw
    beq sn_noyaw
    sta $4202
    lda f:FL+5,x            ; it goes aside
    sec
    sbc snowpiv
    PRODUCT snowys
    adc f:FL,x
    sta f:FL,x
    A8
    lda snowys              ; and comes nearer
    eor #$FF
    sta snowsign
    lda f:FL+1,x
    cmp #$80
    bcc :+
    clc                     ; negative
    bra :++
:   sec
:   PRODUCT snowsign
    adc f:FL+4,x
    sta f:FL+4,x
    A8
sn_noyaw:
    lda snowpitch
    beq sn_nopitch
    sta $4202
    lda f:FL+5,x
    sec
    sbc snowpiv
    PRODUCT snowps
    adc f:FL+2,x
    sta f:FL+2,x
    A8
sn_nopitch:
    A16
    jsr snow_random
    and snowmask
    sec
    sbc snowhalf
    clc
    adc snowtx
    clc
    adc f:FL,x
    sta f:FL,x
    lda f:FL+2,x
    clc
    adc snowty
    sta f:FL+2,x
    lda f:FL+4,x
    clc
    adc snowtz
    sta f:FL+4,x
    A8
    xba                     ; how deep
    cmp snowmin
    bcc sn_lost
    cmp snowmax
    bcc sn_there
sn_lost:
    jsr snow_anywhere
sn_there:
    ldy #0
    lda f:FL+5,x
    sta snowt
    stz snowt+1
    ldy snowt
    phy
    lda a:snowrec,y
    sta $4202
    A16
    lda f:FL,x
    jsr snow_place
    cmp #124
    bcs sn_outx
    bit snowneg
    bpl :+
    eor #$FFFF
    inc
:   clc
    adc #128-4
    ldy snowoam
    A8
    sta a:oam,y
    A16
    lda f:FL+2,x
    jsr snow_place
    cmp #88
    bcs sn_outy
    bit snowneg             ; up is less
    bmi :+
    eor #$FFFF
    inc
:   clc
    adc #TOP+HEIGHT-4
    A8
    sta a:oam+1,y
    ply
    lda (snowsz),y
    clc
    adc snowtiles
    ldy snowoam
    sta a:oam+2,y
    lda #$3F
    sta a:oam+3,y
    bra sn_next
sn_outx:
    .a16
    lda #0
    sec
    sbc f:FL,x
    sta f:FL,x
    bra sn_hide
sn_outy:
    lda #0
    sec
    sbc f:FL+2,x
    sta f:FL+2,x
sn_hide:
    .a16
    A8
    ply
    ldy snowoam
    lda #$F0
    sta a:oam+1,y
sn_next:
    iny
    iny
    iny
    iny
    sty snowoam
    A16
    txa
    clc
    adc #6
    tax
    A8
    stx snowx
    cpx snowend
    bcs sn_all
    dec snowcnt
    beq :+
    jmp sn_flake
:   rts
sn_all:
    lda #1
    sta oamnew
    rts

sn_begin:                     ; a picture's
    ldy #$3400              ; min, pivot
    lda snown+1
    bpl :+
    ldy #$0000
:   sty snowt
    lda snowt+1
    sta snowpiv
    lda snown+1
    bmi sn_water
    lda #15
    sta snowmin
    lda #120
    sta snowmax
    lda #$E4
    sta snowtiles
    ldy #.loword(snowsize)
    sty snowsz
    ldy #$7F7F
    sty snowdm
    ldy #$7F
    sty snowmask
    ldy #$40
    sty snowhalf
    lda #1
    bra :+
sn_water:
    lda #46
    sta snowmin
    lda #200
    sta snowmax
    lda #$E9
    sta snowtiles
    ldy #.loword(snowdeep)
    sty snowsz
    ldy #$FFFF
    sty snowdm
    ldy #0
    sty snowmask
    sty snowhalf
    lda #2
:   cmp snowon
    beq sn_same
    sta snowon
    ldx #15                 ; 8 x 8
:   stz a:oam+512+12,x
    dex
    bpl :-
    ldx shown
    inx
    stx snowseed
    ldx #0
:   jsr snow_anywhere
    A16
    txa
    clc
    adc #6
    tax
    A8
    cpx #48*6
    bne :-
sn_same:
    stz snowys
    lda snowyaw
    bpl :+
    dec snowys
    eor #$FF
    inc
    sta snowyaw
:   stz snowps
    lda snowpitch
    bpl :+
    dec snowps
    eor #$FF
    inc
    sta snowpitch
:   A16
    lda snown
    and #$FF
    sta snowend
    asl
    adc snowend
    asl
    sta snowend
    lda #SNOWOAM
    sta snowoam
    A8
    rts

snow_place:                 ; A: x or y; 4202: 16 times what 1 is there. A: so many pixels from the middle; snowsign
    .a16
    .i16
    stz snowneg
    bpl :+
    eor #$FFFF
    inc
    dec snowneg
:   sta snowt
    A8
    lda snowt+1
    sta $4203
    lda snowt
    nop
    nop
    ldy $4216
    sta $4203
    nop
    nop
    nop
    lda $4217
    sty snowt
    A16
    and #$FF
    clc
    adc snowt
    lsr
    lsr
    lsr
    lsr
    ldy snowoam
    rts

snow_anywhere:              ; X: a flake: a new place in the picture; more of them farther off, as there is more room
    .a8
    A16
    jsr snow_random
    and snowdm
    sta snowt
    jsr snow_random
    and snowdm
    A8
    cmp snowt
    bcs :+
    lda snowt
:   cmp snowt+1
    bcs :+
    lda snowt+1
:   cmp snowmin             ; the greatest of three
    bcc snow_anywhere
    cmp snowmax
    bcs snow_anywhere
    sta f:FL+5,x
    sta $4202
    lda #0
    sta f:FL+4,x
    A16
    jsr snow_random
    A8
    and #$7F
    sta snowt               ; 9/8 of 1/2: 128 of 225 points
    lsr
    lsr
    lsr
    clc
    adc snowt
    sta $4203
    A16
    nop
    nop
    lda snowseed
    asl
    lda $4216
    bcc :+
    eor #$FFFF
:   sta f:FL,x
    jsr snow_random
    A8
    and #$7F                ; 92 of 225
    sta snowt
    lsr
    lsr
    lsr
    eor #$FF
    sec
    adc snowt
    sta $4203
    A16
    nop
    nop
    lda snowseed
    asl
    lda $4216
    bcc :+
    eor #$FFFF
:   sta f:FL+2,x
    A8
    rts
.segment "CODE"
snowrec:                    ; 225 * 16 / depth
    .repeat 256, n
    .if n < 15
    .byte 255
    .else
    .byte 3600 / n
    .endif
    .endrepeat
snowsize:                   ; its picture: 8, 6, 5, 4, 3 points
    .repeat 256, n
    .byte (n >= 35) + (n >= 48) + (n >= 58) + (n >= 75)
    .endrepeat
snowdeep:                   ; 6, 4, 3, 2
    .repeat 256, n
    .byte (n >= 56) + (n >= 82) + (n >= 120)
    .endrepeat
