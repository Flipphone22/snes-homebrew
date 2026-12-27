; SaDoom, the SNES side: takes what the SA-1 queues and shows the view it draws.
;
; Main loop: takes commands from the queue in I-RAM (sa1/protocol.h), A and index registers 8 bit,
; DBR 0, D 0. It waits in WRAM, so as not to slow the SA-1's ROM down. V-IRQ at line 216:
; everything that goes to VRAM.
.p816
.smart -
.include "defs.inc"
.include "assets.inc"
.import __LOWCODE_LOAD__, __LOWCODE_RUN__, __LOWCODE_SIZE__
.import __RUNCODE_LOAD__, __RUNCODE_RUN__, __RUNCODE_SIZE__
.import __BARCODE_LOAD__, __BARCODE_RUN__, __BARCODE_SIZE__
COLORMAPS = $C16880     ; mkrom.py checks it
; Bank $7F behind the shadow screen: a byte for each step of the shadows' random numbers, $80 to darken a pixel
NOISES = $7F9600
NOISEN = 6302
; Converted tiles, since most come again: digits, faces. For what a tile adds up to 2048 places for that and its address
TC_N    = 448
TCACHE  = $8C00         ; bank $7E
TC_OF   = TCACHE + TC_N * 64    ; its place's number * 2, for each / 32
TC_1    = $7FB000
TC_2    = $7FC000
TC_AT   = $7FD000
.assert NOISES + NOISEN + 128 <= TC_1 .and TC_OF + TC_N * 2 <= $10000, error
LINES_TOP_G = 24        ; first line of the picture in a level
LINES_TOP_F = 32        ; and of a full screen picture
STATUS_TILE = 480       ; the status bar's first tile in the shadow screen
SHADOW = $7F0000        ; the 240 x 160 screen as 600 chunky tiles

LAYOUT_NONE = 0
LAYOUT_G = 1            ; Mode 7: view and status bar
LAYOUT_F = 2            ; Mode 3: full screen

BARDP = $1E00           ; the bar's thread: its direct page, where only what these routines need is,
BARSTACK = $1FFF        ; and its stack
.ifndef BARCREDIT
BARCREDIT = 16          ; so many rows a frame at least
.endif

.zeropage
src:        .res 3
sptr:       .res 3
vec:        .res 2
tmp:        .res 6
px:         .res 2
py:         .res 2
pw:         .res 2
ph:         .res 2
cnt:        .res 2
tics:       .res 2
ticacc:     .res 2
pad:        .res 2
frames:     .res 2      ; vblanks
shown:      .res 2      ; frames finished by the ARM
layout:     .res 1
show:       .res 1
lit:        .res 1
curscreen:  .res 1
viewdrawn:  .res 1
viewpend:   .res 1
viewlow:    .res 1      ; 0
viewsrc:    .res 1      ; high byte of the view's address in bank $41
arg:        .res 8      ; the command
qread:      .res 1
barpend:    .res 1
oampend:    .res 1
palpend:    .res 1
pal:        .res 3
objn:       .res 2      ; sprites in the list
objlast:    .res 1      ; and in the one last made ready; $FF: none
objtouch:   .res 1      ; something was placed since
objblocks:  .res 2      ; 16 x 16 blocks of sprite VRAM in use
objy:       .res 2
skullat:    .res 1
cellr:      .res 2      ; cell queue: read, write (offsets)
cellw:      .res 2
tileq:      .res 2      ; tiles queued (count)
tilei:      .res 2      ; and uploaded
budget:     .res 2
anydirty:   .res 1
itmp:       .res 6
planes:     .res 8
turned:     .res 2
rowx:       .res 2          ; the row being drawn of a picture
rowcnt:     .res 2
left:       .res 2
run:        .res 2
tptr:       .res 2
colx:       .res 2
songcnt:    .res 1
lsrc:       .res 4      ; the column list: texels, count
lcm:        .res 3      ; light table, in WRAM
lfrac:      .res 2
lstep:      .res 2
lvec:       .res 2
lback:      .res 2      ; the fast loop: its step down the texture,
lfa:        .res 2      ; the places of the pixels with an even number to go, >> 1,
lfb:        .res 2      ; and of the odd ones
lptr:       .res 2      ; the last entry taken
qstep:      .res 2      ; the quick loop: the step, downwards in the texture
qrow:       .res 2      ; the lowest pixel's row in TEXELS
qlow:       .res 2
qto:        .res 2      ; where it goes, in the window
qlight:     .res 2      ; the light table, in bank 0
qd1:        .res 2      ; the two steps that take turns, in rows * 256
qsp:        .res 2
qtop:       .res 2      ; runs: S after the last pixel,
rtexel:     .res 2      ; the first texel's place in TEXELS,
rmore:      .res 2      ; its pixels - 1,
ru:         .res 2      ; and what it leaves of its fraction
rrem:       .res 2
rfix:       .res 2
rkeep:      .res 2      ; close:
rother:     .res 2
liststart:  .res 2      ; the view's list, downwards from here in bank $41
listend:    .res 2
ldone:      .res 2      ; columns drawn, and those there were
lseen:      .res 2
letat:      .res 3      ; a list of letters: the next one,
letn:       .res 1      ; and how many there still are
noise:      .res 2      ; where in NOISES the shadows are
tcnext:     .res 2      ; the tile cache: the next one to be filled,
tck1:       .res 2      ; what a tile adds up to, in two ways
tck2:       .res 2
tcslot:     .res 2

barsp:      .res 2      ; the status bar's thread: its stack pointer and the main one's while the other runs,
mainsp:     .res 2
barforce:   .res 2      ; how often it goes on although there is something else to do; $FFFF: always
barbusy:    .res 2      ; whether it has something to do
barr:       .res 2      ; what it has to do: read, write (offsets)
barw:       .res 2
barnew:     .res 1      ; there is some since the last frame's end

.segment "LOWRAM"
objbuf:     .res 544

.segment "HIRAM"        ; $7E2000
.org $2000
dirty:      .res 600
objcache:   .res 256    ; first block + 1 of a picture
tilelist:   .res 256
tilefrom:   .res 256
cells:      .res 1024   ; src 3, 0, block 2, 0 0
objsize:    .res 128
logbuf:     .res 128
fatal:      .res 2
.res $2B00 - *
.res $1500              ; RUNCODE
            .res $2600      ; BARCODE, LOWCODE
cmaps:      .res 34 * 256 ; the light tables
barq:       .res 512    ; 64 times a command's first 6 bytes
.reloc

.segment "CODE"

.macro A8
    sep #$20
    .a8
.endmacro
.macro A16
    rep #$20
    .a16
.endmacro
.macro AX8
    sep #$30
    .a8
    .i8
.endmacro
.macro AX16
    rep #$30
    .a16
    .i16
.endmacro
.macro X16
    rep #$10
    .i16
.endmacro

; ---------------------------------------------------------------- start

reset:
    sei
    clc
    xce
    jml :+
:   AX16
    lda #MAIN_SP
    tcs
    lda #0
    tcd
    A8
    lda #0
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
    stz $2121

    ldx #$01F0              ; WRAM: page 0 and 2 up, then the rest
:   stz a:0,x
    dex
    bpl :-
    ldx #$0200
    stx $2181
    stz $2183
    ldx #$1E00
    jsr wram_zero
    ldx #$2000
    stx $2181
    ldx #$E000
    jsr wram_zero

    lda #$03                ; sprites 8 and 16 wide, at $6000
    sta $2101
    lda #$11
    sta $212C
    lda #$80
    sta $211A               ; Mode 7: nothing outside the map
    lda #$5C
    sta $2107
    lda #<-8
    sta $210D
    lda #>-8
    sta $210D

    ldx #0                  ; HDMA channels 4 to 7: registers
:   lda f:hdma_regs,x
    sta $4300+4*16,x
    lda f:hdma_regs+2,x
    sta $4310+4*16,x
    lda f:hdma_regs+4,x
    sta $4320+4*16,x
    lda f:hdma_regs+6,x
    sta $4330+4*16,x
    inx
    cpx #2
    bne :-
    lda #0
    sta $4344
    sta $4354
    sta $4364
    sta $4374

    lda #$FF
    sta curscreen
    sta skullat
    jsr sound_init

    ldx #202                ; below a level's picture
    stx $4209
    lda #$21
    sta $4200
    lda $4211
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
    ldx #0
    stx LIST_N
    stx LIST_DONE
    ldx #__LOWCODE_SIZE__ - 1
:   lda f:__LOWCODE_LOAD__,x
    sta f:$7E0000+__LOWCODE_RUN__,x
    dex
    bpl :-
    ldx #__BARCODE_SIZE__ - 1
:   lda f:__BARCODE_LOAD__,x
    sta f:$7E0000+__BARCODE_RUN__,x
    dex
    bpl :-
    ldx #__RUNCODE_SIZE__ - 1
:   lda f:__RUNCODE_LOAD__,x
    sta f:$7E0000+__RUNCODE_RUN__,x
    dex
    bpl :-
    ldx #$8000              ; texelsat
    stx $4320
    ldx #.loword(cmaps)     ; the light tables
    stx $2181
    stz $2183
    ldx #$8000
    stx $4300
    ldx #.loword(COLORMAPS)
    stx $4302
    lda #^COLORMAPS
    sta $4304
    ldx #34 * 256
    stx $4305
    lda #1
    sta $420B
    ldx #LIGHTLOW
    stx $2181
    stz $2183
    ldx #.loword(COLORMAPS)
    stx $4302
    ldx #LIGHTN * 256
    stx $4305
    lda #1
    sta $420B
    lda #$7E
    sta lcm+2
    stz $2200               ; go
    jsr noise_init
    ldx #0
    stx noise
    ldx #TCACHE
    stx tcnext
    A16
    tsc
    sta mainsp
    lda #BARSTACK
    tcs
    pea .loword(bar_task) - 1
    pea 0
    pea 0
    phb
    tsc
    sta barsp
    lda mainsp
    tcs
    A8
    A16
    lda #0
    ldx #4094
:   sta f:TC_AT,x
    dex
    dex
    bpl :-
    ldx #TC_N * 2 - 2
:   sta f:$7E0000+TC_OF,x
    dex
    dex
    bpl :-
    A8
    AX8
    cli
    jmp loop

; n = n * 5 + $3619, n ^= n >> 7 goes round in NOISEN steps
.a8
.i16
noise_init:
    A16
    lda #$5EED
    sta tmp
    ldx #0
@step:
    A8
    lda tmp
    and #$80
    sta f:NOISES,x
    A16
    lda tmp
    asl
    asl
    clc
    adc tmp
    clc
    adc #$3619
    sta tmp
    asl
    xba
    and #$FF
    bcc :+
    ora #$100
:   eor tmp
    sta tmp
    inx
    cpx #NOISEN + 128
    bne @step
    A8
    rts

hdma_regs:
    .byte $00, $00          ; INIDISP
    .byte $03, $0D          ; M7HOFS / BG1HOFS and M7VOFS / BG1VOFS
    .byte $00, $05          ; BGMODE
    .byte $02, $0E          ; BG1VOFS, for a full screen

zero: .word 0
ones: .word $FFFF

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

; ---------------------------------------------------------------- commands

.a8
.i8
done:                       ; the command at qread is finished
    lda qread
    clc
    adc #8
    sta qread
    sta a:Q_READ
loop:
    lda a:Q_WRITE
    cmp qread
    bne dispatch
    jml $7E0000+.loword(waiting)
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
    .addr cmd_sound, cmd_song, cmd_fatal, cmd_keep, cmd_letters

; What there is to do besides commands: the view's columns, sa1/segs.S. LIST_N is read before the
; queue is looked at: then all of these columns belong to the view that is being drawn.
.segment "LOWCODE"
.a8
.i8
waiting:
    X16
    ldx a:LIST_N
    cpx a:LIST_N            ; the SA-1 may be writing it
    bne waiting
    stx lseen
    lda a:Q_WRITE
    cmp z:qread
    bne @command
    cpx z:ldone
    beq @nothing
    jsr column
    bra waiting
@nothing:
    lda barbusy
    beq :+
    jsl $7E0000+.loword(bar_resume)
    bra waiting
:   ldy #12
:   dey
    bne :-
    bra waiting
@command:
    sep #$10
    jml dispatch

; Draws one column of the list: the pixel at the bottom's address, the light table, its place in
; the texture (7 bits of row, 9 of fraction), the step to the one above, the texels, the count.
; The registers of DMA channel 3, which nothing else uses: memory that takes 6 clocks a byte, not 8
qops        = $4332         ; qd1 or qd2, the other, and the first again: so words from the odd places on are
qop1        = qops + 1      ; the high byte of one and the low byte of the other
qop0        = qops + 3
frem        = $4338         ; rrem and rfix for the loops
ffix        = $433A
QUICK = 12                  ; pixels from which on it is worth it
QUICKALL = 32               ; and with twice all of the texels
TEXELS = $1D00              ; 256 bytes in low WRAM, above the code
LIGHTLOW = $0500            ; the first light tables, in low WRAM
LIGHTN = 24
.assert LIGHTLOW + LIGHTN * 256 <= TEXELS, error
LIGHTS = $D000              ; tools/mkrom.py
.a8
.i16
far_column:
    jsr column
    rtl
column:
    phb                     ; the data bank is 0 but where single pixels are drawn
    pea 0
    plb
    plb
    A16
    tsc
    sta qsp                 ; the loops push pixels
columnfrom:                 ; after 256 columns from the top again: ldone is a multiple of 8 then, cmd_view
    lda lptr
    cmp listend
    bne columnnext
    lda liststart
    sta lptr
columnnext:
    lda lptr
    sec
    sbc #12
    sta lptr
    tax
    lda f:$410000+10,x
    sta lsrc+2
    and #$FF
    bne c_texels
    lda lsrc+3              ; no texels: a shadow
    and #$FF
    asl
    tay
    jmp shadow
; By a copy of the texels in low WRAM and pushes to the window at $6000. In the loop A is a row, and
; in its high byte the fraction, one step ahead: its borrow goes to the row with the next step.
c_texels:
    lda lsrc+3
    and #$FF
    asl
    tay
    cpy #QUICK * 2
    bcs :+
c_noquick:
    jmp plain
:   lda f:$410000+8,x
    sta lsrc
    cmp #$FF80              ; all in one bank?
    bcs c_noquick
    lda f:$410000+2,x
    clc
    adc #.loword(LIGHTLOW - COLORMAPS)
    cmp #LIGHTLOW + LIGHTN * 256
    bcc :+
    adc #LIGHTS - LIGHTLOW - 1  ; the carry is set
:   sta qlight
    lda f:$410000+6,x
    eor #$FFFF
    inc
    bmi c_noquick
    sta qstep
    cmp #RUNSTEP + 1        ; the same texel for several pixels?
    bcs c_general
    cmp #CLOSEST
    bcc c_general
    jmp runs
c_general:
    lda f:$410000+0,x
    sta qto
    tya
    lsr
    dec
    sep #$20
    .a8
    sta a:$4202
    lda qstep+1
    inc
    sta a:$4203             ; so many half rows are enough
    rep #$20
    .a16
    lda f:$410000+4,x       ; meanwhile it multiplies
    sta lfrac
    xba
    lsr
    and #127
    sta qrow
    lda a:$4216
    lsr
    eor #$FFFF              ; qrow - (A + 1)
    clc
    adc qrow
    bmi :+
    jmp c_straight
:
    clc
    adc #128
    bmi c_all
    sei                     ; rows A to 127, and 0 to qrow behind them, where the WRAM's address and the bank are right already
    tay
    ora #TEXELS
    sta $2181
    stz $2183
    tya
    clc
    adc lsrc
    sta $4322
    ldx lsrc+2
    stx $4324
    tya
    eor #$FFFF
    clc
    adc #129                ; 128 - A
    sta $4325
    ldx #$0400              ; as in texelsat
    stx $420A
    lda lsrc
    sta $4322
    lda qrow
    inc
    sta $4325
    stx $420A
    clc
    adc #127
    sta qrow
    bra c_copied
c_all:                      ; more than once around: the rows are copied so that qrow is the last of 256, and none wraps in the loops
    cpy #QUICKALL * 2
    bcc @plain
    clc                     ; A is qrow + 128 - the rows needed; those may be 255
    adc #127
    sec
    sbc qrow
    bpl :+
@plain:
    jmp plain
:   sei
    lda #TEXELS
    sta $2181
    stz $2183
    ldx lsrc+2
    stx $4324
    ldx #$0400              ; as in texelsat
    lda #127
    sec
    sbc qrow
    beq :+                  ; rows qrow + 1 to 127
    sta $4325
    lda lsrc                ; the carry is set
    adc qrow
    sta $4322
    stx $420A
:   lda lsrc                ; all of them
    sta $4322
    lda #128
    sta $4325
    stx $420A
    lda lsrc                ; 0 to qrow
    sta $4322
    lda qrow
    inc
    sta $4325
    stx $420A
    lda #255
    sta qrow
    bra c_copied
c_straight:                 ; from row A on to qrow
    sei
    tax
    eor #$FFFF
    sec
    adc qrow
    inc
    jsr texels
c_copied:                   ; an odd number of pixels: the first of the steps is qop0
    lda lsrc+3
    and #$FF
    asl
    tax
    and #2
    bne @odd
    lsr lfrac
    lda qstep               ; two steps by turns: (the step + 1 if the fraction's lowest bit is set) / 2, and the rest
    adc #0
    lsr
    sta qops+2
    lda qstep
    sec
    sbc qops+2
    sta qops
    sta qops+4
    bra @start
@odd:
    lsr lfrac
    lda qstep
    adc #0
    lsr
    sta qops
    sta qops+4
    lda qstep
    sec
    sbc qops
    sta qops+2
@start:                     ; A is the rest
    sta qd1
    lda qto
    and #$1FFF
    ora #$6000
    tcs
    sep #$30
    .a8
    .i8
    lda qto+1               ; its block
    lsr
    lsr
    lsr
    lsr
    lsr
    ora #8
    sta $2224
    lda lfrac
    sec
    sbc qd1
    xba
    lda qrow
    rep #$20
    .a16
    pei (qlight)
    pld
    jmp (quicks,x)
quicks:
    .addr quick127
.repeat 127, i
    .addr .ident(.sprintf("quick%d", i))
.endrepeat
.repeat 128, i
.ident(.sprintf("quick%d", 127 - i)):
    tay
    ldx a:TEXELS,y
    ldy z:0,x
    phy
  .if i < 127
  .if (127 - i) & 1
    sbc a:qop1
  .else
    sbc a:qop0
  .endif
  .endif
.endrepeat
    rep #$10
    .i16
quickdone:
    lda #0
    tcd
    lda qsp
    tcs
    cli
    jmp drawn
.a16
.i16
; The same for a step of 3/4 texels at most, where a texel gets several pixels: sa1/segs.S's .Lruns. X is the entry, Y 2 * rows
RUNSTEP = 384
.ifdef NOCLOSE
CLOSEST = 86
.else
CLOSEST = 6
.endif
.ifdef NOAROUND
.else
runsaround:                 ; from the texture's top on to its bottom: rows qlow to 127, and behind them 0 to the lowest pixel's
    lda lfrac
    sec
    sbc a:$4216
    sec
    sbc rfix
    xba
    lsr
    and #127
    tax
    eor #127
    inc
    sta rtexel              ; 128 - A
    ldy #0
    sei
    jsr texelsat
    ldy rtexel
    lda lfrac
    xba
    lsr
    and #127
    pha
    clc
    adc rtexel
    sta rtexel
    pla
    inc
    ldx #0
    jsr texelsat
    bra runscopied
.endif
runs:
    lda f:$410000+4,x
    sta lfrac
    lda f:$410000+0,x
    sta qto
    tya
    lsr
    dec
    sta rmore
    sep #$20
    .a8
    sta a:$4202
    lda qstep
    sta a:$4203
    stz rfix
    lda qstep+1             ; 0 or 1
    beq :+
    lda rmore
:   sta rfix+1
    rep #$20
    .a16
    lda lfrac               ; the topmost pixel's place
    sec
    sbc a:$4216
    bcc @around
    sbc rfix
    bcs :+
@around:                    ; past the texture's top
.ifdef NOAROUND
    ldx lptr
    jmp c_general
.else
    bra runsaround
.endif
:   xba
    lsr
    and #127
    sta qlow
    lda lfrac
    xba
    lsr
    and #127
    sec
    sbc qlow
    sta rtexel
    sei
    inc
    ldx qlow
    ldy #0
    jsr texelsat            ; the topmost pixel's first
runscopied:
    lda qto
    and #$1FFF
    ora #$6000
    sta qrow
    clc                     ; rows - 1 and 1 more for the borrow
    sbc rmore
    sta qtop
    sep #$20
    .a8
    lda qto+1               ; its block
    lsr
    lsr
    lsr
    lsr
    lsr
    ora #8
    sta $2224
    rep #$20
    .a16
    lda lfrac
    and #511
    ldx #0
:   cmp qstep
    bcc :+
    sbc qstep
    inx
    bra :-
:   sta ru
    stx rmore
    lda qstep
    jml $7E0000+.loword(runs2)

.segment "RUNCODE"
; Of up to one texel (512) and not below a 6th, K = 512 / step. With u, below step, the rest of the first texel's fraction, a texel
; has K + 1 pixels if u + 512 - K * step >= step, and u is then that less step. A has u + 256 - step, or for K = 1 that of
; 512, << 7, so that the carry tells. rrem: 512 - K * step, rfix: 256 - step or 512 - step, less 1 for the carry
.macro RUNS k, texels
.local at, last
  .if k = 1
    eor #$FFFF
    sec
    adc #512
    xba                     ; << 7; it is below 256
    lsr
    sta rrem
    sta frem
    dec
    sta rfix
    sta ffix
    lda ru                  ; up to 511
    xba
    lsr
    bcc :+
    ora #$8000
:   clc
    adc rrem
    sta ru
  .else
  .if k = 2
    asl
  .elseif k = 3
    asl
    adc qstep
  .elseif k = 4
    asl
    asl
  .else
    asl
    asl
    adc qstep
  .endif
    eor #$FFFF
    sec
    adc #512
    sta rrem
    sta frem
    lda #255
    sec
    sbc qstep
    sta rfix
    sta ffix
    sec
    adc ru
    sta ru
  .endif
    lda qrow
    tcs
    pei (qlight)
    pld
  .if k = 1
    sep #$10
    .i8
  .else
    sep #$30
    .a8
    .i8
  .endif
    ldx a:rtexel
    lda a:TEXELS,x
    tax
    ldy z:0,x
    ldx a:rmore
:   phy
    dex
    bpl :-
    lda a:rtexel
    asl
    tax
    lda a:ru
    clc
    jmp (.loword(at),x)
at:
    .addr 0
  .repeat texels, i
    .addr .loword(last - i * (12 + k + 2))
  .endrepeat
  .repeat texels - 1, i
    ldx a:TEXELS + texels - 1 - i
    ldy z:0,x
    .repeat k
    phy
    .endrepeat
    adc a:frem
    bcc :+
    phy
    adc a:ffix
:
  .endrepeat
last:
    jmp .loword(runlast)
    .a16
    .i16
.endmacro
.a16
.i16
runs2:
    cmp #257
    bcs @one
    cmp #171
    bcs @two
    cmp #129
    bcs @three
    cmp #103
    bcs @four
    jmp .loword(@five)
@one:
    jmp .loword(run1)
@two:
    jmp .loword(run2)
@three:
    jmp .loword(run3)
@four:
    jmp .loword(run4)
@five:
.ifndef NOCLOSE
    cmp #86
    bcs :+
    jmp .loword(close)
:
.endif
    RUNS 5, 28
run4:
    RUNS 4, 34
run3:
    RUNS 3, 45
run2:
    RUNS 2, 66
run1:
    RUNS 1, 98
.i8
runlast:                    ; the last texel has what is left, 1 to K + 1
    ldx a:TEXELS
    ldy z:0,x
    rep #$20
    .a16
    tsc
    sec
    sbc a:qtop
    asl
    tax
    jmp (.loword(@at),x)
@at:
.repeat 8, i
    .addr .loword(@end - i)
.endrepeat
.repeat 7
    phy
.endrepeat
@end:
    rep #$10
    .i16
    jml $7E0000+.loword(quickdone)
.segment "CODE"
closetab:                   ; K = 512 / step, and 256 times the rest
    .word 0, 0, 0, 0, 0, 0, 597, 329, 64, 2104, 563, 1582, 2090, 1319, 2084, 546
    .word 32, 542, 2076, 4634, 3097, 2072, 1559, 1558, 2069, 3092, 4627, 6674, 2066, 4881, 529, 4112
    .word 16, 4367, 527, 5646, 2062, 7949, 4621, 1293, 8204, 5132, 2060, 9995, 7179, 4363, 1547, 10762
    .word 8202, 5642, 3082, 522, 11273, 8969, 6665, 4361, 2057, 14344, 12296, 10248, 8200, 6152, 4104, 2056
    .word 8, 14599, 12807, 11015, 9223, 7431, 5639, 3847, 2055, 263, 17414, 15878, 14342, 12806, 11270, 9734
    .word 8198, 6662, 5126, 3590, 2054, 518
.segment "LOWCODE"
.a16
.i16
.ifndef NOCLOSE
; Of a step below 86 K is 6 to 85: sa1/segs.S's .Lnear. rkeep: where K pushes begin, rother: as many as the first texel or the last has
close:
    asl
    tax
    lda f:closetab,x
    sta rrem                ; only its low byte counts
    and #$FF
    eor #$FFFF
    sec
    adc #.loword(keepend)
    sta rkeep
    lda rrem
    xba
    sta frem
    lda #255
    sec
    sbc qstep
    sta ffix
    sec
    adc ru
    sta ru
    lda rtexel
    bne :+
    lda qrow                ; one texel for all of them
    sec
    sbc qtop
    bra :++
:   lda rmore
    inc
:   eor #$FFFF
    sec
    adc #.loword(otherend)
    sta rother
    lda qrow
    tcs
    pei (qlight)
    pld
    sep #$30
    .a8
    .i8
    ldx a:rtexel
    ldy a:TEXELS,x
    tyx
    ldy z:0,x
    lda a:ru
    jmp (rother)
closelast:
    ldx a:TEXELS
    ldy z:0,x
    rep #$20
    .a16
    tsc
    sec
    sbc a:qtop
    eor #$FFFF
    sec
    adc #.loword(otherend)
    sta a:rother
    sep #$20
    .a8
    jmp (rother)
.repeat 128
    phy
.endrepeat
otherend:
    clc
    ldx a:rtexel
    bne closenext
    rep #$30
    .a16
    .i16
    jmp quickdone
    .a8
    .i8
closenext:
    dec a:rtexel
    beq @last
    ldx a:rtexel
    ldy a:TEXELS,x
    tyx
    ldy z:0,x
    jmp (rkeep)
@last:
    jmp closelast
.repeat 85
    phy
.endrepeat
keepend:
    adc a:frem
    bcc closenext
    phy
    adc a:ffix
    bra closenext
.endif
.a16
.i16
texels:                     ; A rows of the texture from X on, to the same place in TEXELS, or to Y
    txy
texelsat:                   ; channel 2 is for this alone: $4320 stays as it is
    pha
    txa
    clc
    adc lsrc
    sta $4322
    tya
    ora #TEXELS
    sta $2181
    ldx lsrc+2
    stx $4324
    pla
    sta $4325
    stz $2183
    lda #$0400              ; $420A is the high byte of the line of the interrupt: 0
    sta $420A
    rts
plain:
    tyx
    lda f:$7E0000+.loword(pixels)-2,x
    sta lvec
    pea $4141
    plb
    plb
    ldx lptr
    lda a:2,x
    clc
    adc #.loword(cmaps - COLORMAPS)
    sta lcm
    lda a:6,x
    sta lstep
    lda a:8,x
    sta lsrc
    lda a:4,x
    sta lfrac
    tya                     ; the topmost pixel's address
    lsr
    dec
    eor #$FFFF
    sec
    adc a:0,x
    tax
    lda lfrac               ; the first one's row
    xba
    lsr
    and #127
    tay
    A8                      ; and the high byte of A stays 0
    jmp (lvec)
.repeat 128, i
.ident(.sprintf("pixel%d", 127 - i)):
    lda [lsrc],y
    tay
    lda [lcm],y
    sta a:127 - i,x
  .if i < 127
    clc
    lda lfrac
    adc lstep
    sta lfrac
    lda lfrac+1
    adc lstep+1
    sta lfrac+1
    lsr
    tay
  .endif
.endrepeat
    A16
    pea 0
    plb
    plb
drawn:                      ; on to the next one if there is one. After eight of them a look at the queue
    lda ldone
    inc
    sta ldone
    sta a:LIST_DONE
    cmp lseen
    beq @look
    and #7
    beq @look
    jmp columnnext
@look:                      ; as in waiting: LIST_N first, then the queue
    lda a:LIST_N
    cmp a:LIST_N            ; the SA-1 may be writing it
    bne @look
    tax
    sep #$20
    .a8
    lda a:Q_WRITE
    cmp z:qread
    bne @out
    cpx z:ldone
    beq @out
    stx lseen
    A16
    jmp columnfrom
@out:
    A8
    plb
    rts
.a16
shadow:                     ; from the top down; some pixels get darker
.ifdef NOSHADOW
    jmp drawn
.endif
    pea $4141
    plb
    plb
    lda a:0,x
    pha
    tya
    lsr
    sta lfrac               ; how many
    lda #.loword(cmaps + 6 * 256)
    sta lcm
    lda noise
    tax
    clc
    adc lfrac
    cmp #NOISEN
    bcc :+
    sbc #NOISEN
:   sta noise
    ply
.assert <(cmaps + 6 * 256) = 0, error
    sep #$20
    .a8
    lda lfrac
@eight:
    cmp #8
    bcs :+
    jmp @rest
:   sec
    sbc #8
    sta lfrac
.repeat 8, i
    lda f:NOISES+i,x
    bpl :+
    lda a:i,y
    sta lcm
    lda [lcm]
    sta a:i,y
:
.endrepeat
    rep #$21
    .a16
    txa
    adc #8
    tax
    tya
    adc #8
    tay
    sep #$20
    .a8
    lda lfrac
    jmp @eight
@rest:
    cmp #0
    beq @out
@pixel:
    lda f:NOISES,x
    bpl :+
    lda a:0,y
    sta lcm
    lda [lcm]
    sta a:0,y
:   inx
    iny
    dec lfrac
    bne @pixel
@out:
    rep #$20
    .a16
    pea 0
    plb
    plb
    jmp drawn
pixels:
.repeat 128, i
    .addr .ident(.sprintf("pixel%d", i))
.endrepeat
.segment "CODE"

.a8
.i8
cmd_view:
    A16                     ; the view's list, in bank $41
    lda arg+2
    sta lptr
    sta liststart
    sec
    sbc #LISTLEN
    sta listend
    lda ldone
    clc
    adc #7
    and #$FFF8
    sta ldone
    sta a:LIST_DONE
    A8
    lda #1
    sta viewdrawn
    lda layout
    cmp #LAYOUT_G
    beq :+
    jsr enter_level
:   jsr sprites_reset
    jmp done

cmd_palette:
    lda arg+1
    sta tmp
    stz tmp+1
    stz palpend
    A16
    lda tmp
    asl
    asl
    X16
    tax
    lda f:PALETTES,x
    sta pal
    A8
    lda f:PALETTES+2,x
    sta pal+2
    sep #$10
    .i8
    lda #1
    sta palpend
    jmp done

; ---------------------------------------------------------------- pictures

; A = id: its record's offset to X
.macro RECORD
    sta tmp
    stz tmp+1
    AX16
    lda tmp
    asl
    asl
    asl
    tax
    A8
.endmacro

; In a level the pictures are the bar's: for its thread, later
.macro BARWORK
.local direct
    lda layout
    cmp #LAYOUT_G
    bne direct
    jsr bar_push
    jmp done
direct:
.endmacro
bar_push:
    AX16
    lda barw
    clc
    adc #8
    and #$1FF
    cmp barr
    bne :+
    jsr bar_drain           ; no room
:   ldx barw
    lda arg
    sta f:$7E0000+barq,x
    lda arg+2
    sta f:$7E0000+barq+2,x
    lda arg+4
    sta f:$7E0000+barq+4,x
    txa
    clc
    adc #8
    and #$1FF
    sta barw
    lda #1
    sta barbusy
    AX8
    sta barnew
    rts

; All it has to do, now. Any widths
bar_drain:
    php
    AX16
    lda #$FFFF
    sta barforce
    A8
:   lda barbusy
    beq :+
    jsl $7E0000+.loword(bar_resume)
    bra :-
:   A16
    stz barforce
    plp
    rts

; What the bar's thread uses runs in bank $7E, where nothing slows the SA-1's ROM down
.segment "BARCODE"
.a8
.i8
far_patch:
    jsr do_patch
    rtl
far_restore:
    jsr do_restore
    rtl
far_tiles:
    jsr queue_tiles
    rtl
; On with it; until bar_switch
.a8
.i16
bar_resume:
    A16
    tsc
    sta mainsp
    lda barsp
    tcs
    lda #BARDP
    tcd
    plb
    ply
    plx
    rts
.a16
.i16
; Between two pieces of its work: back to the main thread if there is something for that. A gets lost. Not for the main thread itself
bar_yield:
    tdc
    beq @on
    lda f:barforce
    bmi @on
    beq :+
    dec
    sta f:barforce
@on:
    rts
:   lda f:LIST_N
    cmp f:LIST_DONE
    bne bar_switch
    lda f:Q_WRITE
    eor f:Q_READ
    and #$FF
    beq @on
bar_switch:
    phx
    phy
    phb
    tsc
    sta f:barsp
    lda f:mainsp
    tcs
    lda #0
    tcd
    pea 0
    plb
    plb
    A8
    rtl

; The thread. arg here is in its own direct page
.a16
.i16
bar_task:
@next:
    ldx a:barr
    cpx a:barw
    bne :+
    stz a:barbusy
    jsr bar_switch
    .a16
    bra @next
:   lda f:$7E0000+barq,x
    sta z:arg
    lda f:$7E0000+barq+2,x
    sta z:arg+2
    lda f:$7E0000+barq+4,x
    sta z:arg+4
    txa
    clc
    adc #8
    and #$1FF
    sta a:barr
    lda z:arg
    and #$FF
    beq @commit
    cmp #4
    AX8
    beq :+
    jsr do_restore
    bra :++
:   jsr do_patch
:   AX16
    bra @next
@commit:                    ; a frame's end: what has changed goes to VRAM
    lda a:anydirty
    and #$FF
    beq @next
@wait:                      ; the last tiles have to be gone first
    lda a:tileq
    beq :+
    lda a:barforce
    bmi @wait
    jsr bar_switch
    .a16
    bra @wait
:   A8
    jsr queue_tiles
    AX16
    bra @commit

.segment "CODE"
.a8
.i8
cmd_patch:
.ifdef NOBAR
    jmp done
.endif
    BARWORK
    jsl $7E0000+.loword(far_patch)
    jmp done
.segment "BARCODE"
do_patch:
    lda arg+1
    ldx arg+2
    ldy arg+3
    stx px
    sty py
    stz px+1
    stz py+1
    RECORD
    lda f:PATCHES,x
    sta pw
    stz pw+1
    lda f:PATCHES+1,x
    sta ph
    stz ph+1
    lda f:PATCHES+4,x
    sta src+2
    A16
    lda f:PATCHES+2,x
    sta src
    jsr mark_dirty
    ldy #0
    phb                     ; in runs up to a tile's edge
    pea $7F7F
    plb
    plb
@tiles:
    jsr row_start
    A16
    stx rowx
    lda cnt
    and #$FF
    sta cnt
    sta rowcnt
@row:
    lda pw
    sta left
@run:
    lda cnt
    cmp left
    bcc :+
    lda left
:   sta run
    cmp #8
    bne @part
    A8
.repeat 8, i
    lda [src],y
    cmp #$FF
    beq :+
    sta a:i,x
:   iny
.endrepeat
    A16
    txa
    clc
    adc #64
    tax
    lda left
    sec
    sbc #8
    beq @rowdone
    sta left
    bra @run
@part:
    pha
    A8
@pixel:
    lda [src],y
    cmp #$FF
    beq :+
    sta a:0,x
:   iny
    inx
    dec run
    bne @pixel
    A16
    pla
    eor #$FFFF
    sec
    adc left
    beq @rowdone
    sta left
    txa
    clc
    adc #56
    tax
    lda #8
    sta cnt
    jmp @run
@rowdone:
    dec ph
    beq @end
    jsr bar_yield
    lda rowcnt
    sta cnt
    inc py
    lda py
    and #7
    bne :+
    jmp @tiles
:
    lda rowx
    clc
    adc #8                  ; the row below in the same tile
    sta rowx
    tax
    jmp @row
@end:
    plb
    AX8
    rts

.a8
.i16
; X = where px, py is in the shadow screen, cnt = pixels to the tile's end
row_start:
    phy
    A16
    lda py
    asl
    tax
    lda f:shadow_y,x
    sta tptr
    lda px
    asl
    tax
    lda f:shadow_x,x
    clc
    adc tptr
    tax
    A8
    lda px
    and #7
    eor #7
    inc
    sta cnt
    ply
    rts

; Marks the tiles under px, py, pw, ph
.a16
.i16
mark_dirty:
    lda px
    lsr
    lsr
    lsr
    sta tmp                 ; first column
    lda px
    clc
    adc pw
    dec
    lsr
    lsr
    lsr
    sec
    sbc tmp
    inc
    sta tmp+2               ; columns
    lda py
    and #$F8
    lsr
    lsr
    tax                     ; row * 2
    lda py
    clc
    adc ph
    dec
    and #$F8
    lsr
    lsr
    sta tmp+4               ; last row * 2
@row:
    phx
    lda f:row_tile,x
    clc
    adc tmp
    tax
    ldy tmp+2
    A8
    lda #1
    sta a:anydirty
:   sta f:$7E0000+dirty,x
    inx
    dey
    bne :-
    A16
    plx
    inx
    inx
    cpx tmp+4
    beq @row
    bcc @row
    rts

.segment "CODE"
.a8
.i8
cmd_restore:
.ifdef NOBAR
    jmp done
.endif
    BARWORK
    jsl $7E0000+.loword(far_restore)
    jmp done
.segment "BARCODE"
do_restore:
    lda arg+1
    sta tmp
    ldx arg+2
    stx px
    ldy arg+3
    sty py
    lda arg+4
    sta pw
    lda arg+5
    sta ph
    stz px+1
    stz py+1
    stz pw+1
    stz ph+1
    lda tmp
    asl
    asl
    tax
    lda screens+2,x
    sta src+2
    A16
    lda screens,x
    sta src
    X16
    jsr mark_dirty
    phb                     ; in runs up to a tile's edge
    pea $7F7F
    plb
    plb
@tiles:
    jsr row_start
    A16
    stx rowx
    lda cnt
    and #$FF
    sta cnt
    sta rowcnt
@row:
    lda pw
    sta left
@run:
    lda cnt
    cmp left
    bcc :+
    lda left
:   sta run
    cmp #8
    bne @part
    txy
    lda [src],y
    sta a:0,x
    iny
    iny
    lda [src],y
    sta a:2,x
    iny
    iny
    lda [src],y
    sta a:4,x
    iny
    iny
    lda [src],y
    sta a:6,x
    txa
    clc
    adc #64
    tax
    lda left
    sec
    sbc #8
    beq @rowdone
    sta left
    bra @run
@part:
    pha
    txy
    lsr
    beq @odd                ; the carry stays: an odd one
    sta run
@words:
    lda [src],y
    sta a:0,x
    inx
    inx
    iny
    iny
    dec run
    bne @words
@odd:
    bcc :+
    A8
    lda [src],y
    sta a:0,x
    A16
    inx
:
    pla
    eor #$FFFF
    sec
    adc left
    beq @rowdone
    sta left
    txa
    clc
    adc #56
    tax
    lda #8
    sta cnt
    jmp @run
@rowdone:
    dec ph
    beq @end
    jsr bar_yield
    lda rowcnt
    sta cnt
    inc py
    lda py
    and #7
    bne :+
    jmp @tiles
:
    lda rowx
    clc
    adc #8                  ; the row below in the same tile
    sta rowx
    tax
    jmp @row
@end:
    plb
    AX8
    rts

.segment "CODE"
screens:                    ; chunky, as if they were whole screens
    .dword TITLE_CHUNKY, HELP_CHUNKY, WIMAP_CHUNKY, FLOOR_CHUNKY, STBAR_CHUNKY - STATUS_TILE * 64
screens_planar:
    .dword TITLE_PLANAR, HELP_PLANAR, WIMAP_PLANAR, FLOOR_PLANAR

; ---------------------------------------------------------------- sprites

.a8
.i8
sprites_reset:
    stz objn
    stz objn+1
    lda #$FF
    sta skullat
    lda objblocks
    cmp #72                 ; start over before it gets tight
    bcc :+
    jsr sprites_flush
:   rts

sprites_flush:
    phx
    stz objblocks
    ldx #0
    lda #0
:   sta f:$7E0000+objcache,x
    inx
    bne :-
    plx
    rts

; The sprites are those of the last frame
cmd_keep:
    lda objlast
    sta objn
    jmp done

; A message's letters, from BW-RAM
cmd_letters:
    lda arg+1
    sta letn
    ldx arg+2
    stx letat
    ldx arg+3
    stx letat+1
    ldx arg+4
    stx letat+2
@letter:
    ldy #2
:   lda [letat],y
    sta arg+1,y
    dey
    bpl :-
    A16
    lda letat
    clc
    adc #3
    sta letat
    A8
    jsr place_sprite
    dec letn
    bne @letter
    jmp done

cmd_sprite:
    jsr place_sprite
    jmp done
place_sprite:
    lda #1
    sta objtouch
    lda arg+1
    ldx arg+2
    ldy arg+3
    stx px
    sty py
    stz px+1
    stz py+1
    pha
    ldx objn
    cmp #SKULL1             ; one skull replaces the other
    beq @skull
    cmp #SKULL2
    bne @place
@skull:
    lda skullat
    bmi :+
    tax
    bra @place
:   stx skullat
@place:
    stx tmp+2               ; index in the list
    stz tmp+3
    lda 1,s
    RECORD
    lda f:PATCHES+7,x
    sta src+2
    A16
    lda f:PATCHES+5,x
    sta src
    A8
    pla
    sta tmp
    ldy #0
    lda [src],y
    sta pw
    iny
    lda [src],y
    sta ph
    iny
    lda [src],y
    sta tmp+4               ; attributes
    iny
    lda [src],y
    sta tmp+5               ; size
    sep #$10
    .i8
    ldx tmp
    lda f:$7E0000+objcache,x
    bne @cached

    lda objblocks           ; queue its cells
    pha
    lda pw
    sta cnt
    lda #0
    clc
    ldx ph
:   adc cnt
    dex
    bne :-
    sta cnt                 ; cells
    clc
    adc objblocks
    bcs @full
    cmp #129
    bcc @room
@full:
    pla
    rts
@room:
    X16
    ldx cellw
@cell:
    A16
    lda src
    clc
    adc #4
    sta f:$7E0000+cells,x
    lda src
    clc
    adc #128
    sta src
    A8
    lda src+2
    sta f:$7E0000+cells+2,x
    lda objblocks
    sta f:$7E0000+cells+4,x
    inc objblocks
    A16
    txa
    clc
    adc #8
    and #$3FF
    tax
    A8
    dec cnt
    bne @cell
    stx cellw
    sep #$10
    .i8
    pla
    inc
    ldx tmp
    sta f:$7E0000+objcache,x
@cached:
    dec
    sta cnt                 ; block
    lda px
    clc
    adc #8
    sta px
    sta cnt+1
    lda py
    clc
    adc objy
    sta py
    X16
@row:
    lda pw
    sta tmp
@col:
    ldx tmp+2
    cpx #128
    bcs @out
    lda tmp+5
    sta f:$7E0000+objsize,x
    A16
    txa
    asl
    asl
    tax
    A8
    lda px
    sta a:objbuf,x
    lda py
    sta a:objbuf+1,x
    lda cnt                 ; block to tile: (b & $38) << 2 | (b & 7) << 1, bit 6 to the attributes
    and #7
    asl
    sta tmp+1
    lda cnt
    and #$38
    asl
    asl
    ora tmp+1
    sta a:objbuf+2,x
    lda cnt
    asl
    asl
    lda #0
    rol
    ora tmp+4
    sta a:objbuf+3,x
    inc cnt
    inc tmp+2
    lda px
    clc
    adc #16
    sta px
    dec tmp
    bne @col
    lda cnt+1
    sta px
    lda py
    clc
    adc #16
    sta py
    dec ph
    bne @row
@out:
    AX8
    lda tmp+2
    cmp objn
    bcc :+
    sta objn
:   rts

; ---------------------------------------------------------------- screens

.a8
.i8
blank:                      ; the display off and VRAM ours
    jsr bar_drain
    sei
    stz layout
    stz show
    stz lit
    stz $420C
    lda #$80
    sta $2100
    lda viewpend            ; never shown, but its buffer is free
    beq :+
    inc a:VIEWS_SHOWN
    bne :+
    inc a:VIEWS_SHOWN+1
:   stz viewpend
    stz barpend
    stz oampend
    lda #$FF
    sta objlast
    stz tileq
    stz tilei
    cli
    rts

.i16
; DMA channel 0 to VRAM: mode and register in A (16 bit), then go
.macro VDMA control, source, length
    ldx #control
    stx $4300
    ldx #.loword(source)
    stx $4302
    lda #^(source)
    sta $4304
    ldx #length
    stx $4305
    lda #1
    sta $420B
.endmacro

.a8
.i8
enter_level:
    jsr blank
    X16
    ldx #0
    stx $2116
    stz $2115
    VDMA $1808, ones, $4000 ; the map: all tile 255
    ldx #0
    stx $2116
    lda #$80
    sta $2115
    VDMA $1908, zero, $4000 ; and no pixels
    stz $2115
    ldx #0                  ; 7 x 18 tiles for the view: protocol.h
    stz tmp
@viewrow:
    stx $2116
    lda tmp
    ldy #7
:   sta $2118
    clc
    adc #16
    dey
    bne :-
    jsr @nextrow
    lda tmp
    cmp #16
    bne @viewrow
    lda #112
@lowrow:
    stx $2116
    pha
    ldy #4
:   sta $2118
    clc
    adc #4
    dey
    bne :-
    pla
    pha
    clc
    adc #2
    ldy #3
:   sta $2118
    clc
    adc #4
    dey
    bne :-
    jsr @nextrow
    pla
    inc
    cmp #114
    bne @lowrow
    lda #$80
    sta $2115
    ldx #$5C00              ; 30 x 4 for the status bar
    stx $2116
    A16
    lda #BAR_TILE
@barrow:
    ldy #30
:   sta $2118
    inc
    dey
    bne :-
    pha
    lda #BAR_TILE - 1       ; an empty one
    sta $2118
    sta $2118
    pla
    cmp #BAR_TILE + 120
    bne @barrow
    lda #BAR_TILE - 1
    ldy #4 * 32             ; and nothing below it
:   sta $2118
    dey
    bne :-
    ldx #(BAR_TILE - 1) * 32
    stx $2116
    A8
    VDMA $1809, zero, 64
    bra @mapped
@nextrow:
    A16
    txa
    clc
    adc #128
    tax
    A8
    inc tmp
    rts
@mapped:
    sep #$10
    .i8
    lda #LINES_TOP_G + 1    ; lets the messages' outline show
    sta objy
    lda #$FF
    sta curscreen
    jsr bar_dirty
    lda #LAYOUT_G
    sta layout
    rts

cmd_screen:
    jsr bar_drain
    ldy arg+1
    cpy #4
    bne @full
    X16                     ; the status bar
    ldx #STATUS_TILE * 64
    stx $2181
    lda #1
    sta $2183
    VDMA $8000, STBAR_CHUNKY, 7680
    AX8
    jsr bar_dirty
    jmp done
@full:
    sty tmp
    jsr sprites_reset
    cpy #2
    bcs @load
    cpy curscreen           ; nothing ever draws on these two
    bne *+5
    jmp @done
@load:
    jsr blank
    lda tmp
    sta curscreen
    asl
    asl
    tax
    lda screens_planar+2,x
    sta $4304
    A16
    lda screens_planar,x
    sta $4302
    stz $2116
    lda #$1801
    sta $4300
    lda #38400
    sta $4305
    A8
    lda #$80
    sta $2115
    lda #1
    sta $420B
    lda screens+2,x         ; into the shadow screen, for what is drawn on it
    sta $4304
    lda #1
    sta $2183
    A16
    lda screens,x
    sta $4302
    stz $2181
    lda #$8000
    sta $4300
    lda #38400
    sta $4305
    A8
    lda #1
    sta $420B
    jsr clear_dirty
    X16
    ldx #600 * 32           ; tile 600 is empty
    stx $2116
    VDMA $1809, zero, 64
    ldx #$5C00
    stx $2116
    A16
    lda #0
@maprow:
    ldy #30
:   sta $2118
    inc
    dey
    bne :-
    pha
    lda #600
    sta $2118
    sta $2118
    pla
    cmp #600
    bne @maprow
    AX8
    lda #LINES_TOP_F
    sta objy
    lda #LAYOUT_F
    sta layout
@done:
    stz viewdrawn
    jmp done

bar_dirty:
    X16
    ldx #119
    lda #1
:   sta f:$7E0000+dirty+STATUS_TILE,x
    dex
    bpl :-
    sta anydirty
    sep #$10
    .i8
    rts
    .a8
    .i8
clear_dirty:
    X16
    ldx #dirty
    stx $2181
    stz $2183
    ldx #600
    jsr wram_zero
    sep #$10
    .i8
    stz anydirty
    rts

; ---------------------------------------------------------------- the end of a frame

.a8
.i8
cmd_frame:
    X16
    ldx arg+2
    stx lseen
:   ldx ldone               ; the rest of its columns
    cpx arg+2
    beq :+
    jsl $7E0000+.loword(far_column)
    bra :-
:   sep #$10
    .i8
    lda viewdrawn
    beq :+
    stz viewdrawn
:   ldx viewpend            ; the last one first
    bne :-
    ldx arg+1
    stx viewsrc
    sta viewpend
:   lda layout
    beq @out
    jsr sprites_finish
    lda layout
    cmp #LAYOUT_G
    bne @full
    lda anydirty            ; the bar's thread sends it
    ora barnew
    beq :+
    stz barnew
    stz arg
    jsr bar_push
    stz barnew
:   lda show
    bne @some
    jsr bar_drain           ; the first frame: it has to be there
:   lda tileq
    bne :-
    bra @nodirty
@some:
    lda barbusy
    beq @nodirty
    lda #BARCREDIT
    sta barforce
    X16
    jsl $7E0000+.loword(bar_resume)
    stz barforce
    sep #$10
    .i8
    bra @nodirty
@full:
    lda anydirty
    beq @nodirty
    lda tileq               ; the last ones have to be gone first
    bne @nodirty
    jsl $7E0000+.loword(far_tiles)
@nodirty:
    lda #1
    sta show
    A16
    inc shown
    A8
@out:
    jmp done

; The list to OAM format: hides the rest, packs the sizes
sprites_finish:
    lda objtouch
    bne :+
    lda objn                ; the list is as it was
    cmp objlast
    bne :+
    rts
:   stz objtouch
    lda objn
    sta objlast
    stz oampend
    X16
    A16
    lda objn
    and #$FF
    asl
    asl
    tax
    A8
    lda #$F0
:   cpx #512
    bcs :+
    sta a:objbuf+1,x
    inx
    inx
    inx
    inx
    bra :-
:   ldx #0
    txy
@four:
    lda f:$7E0000+objsize+3,x
    asl
    asl
    ora f:$7E0000+objsize+2,x
    asl
    asl
    ora f:$7E0000+objsize+1,x
    asl
    asl
    ora f:$7E0000+objsize,x
    sta a:objbuf+512,y
    inx
    inx
    inx
    inx
    iny
    cpy #32
    bne @four
    sep #$10
    .i8
    lda #1
    sta oampend
    rts

.segment "BARCODE"
.a8
.i8
; Dirty tiles to the upload list; in Mode 3 they are converted on the way
queue_tiles:
    X16
    ldx #0
    ldy #0
    lda a:layout
    cmp #LAYOUT_G
    bne @scan
    ldx #STATUS_TILE
@scan:
    lda f:$7E0000+dirty,x
    bne @found
@next:
    inx
    cpx #600
    bne @scan
    stz a:anydirty
@stop:
    A16
    tya
    lsr
    sta a:tileq
    stz a:tilei
    AX8
    rts
    .a8
    .i16
@found:
    cpy #64 * 2
    beq @stop
    lda #0
    sta f:$7E0000+dirty,x
    phx
    tyx
    A16
    lda 1,s
    sta f:$7E0000+tilelist,x
    A8
    jsr cached_tile
    tyx
    sta f:$7E0000+tilefrom,x
    A8
    plx
    iny
    iny
    bra @next

; Tile at 3,s, chunky: A is where it is as 8 bitplanes in bank $7E, 16 bit. Keeps Y
.a8
.i16
cached_tile:
    A16
    lda 3,s
    asl
    asl
    asl
    asl
    asl
    asl
    tax
    lda #0
    clc
.repeat 32, i
    asl
    adc f:SHADOW+i*2,x
.endrepeat
    sta tck1
    lda #0
    clc
.repeat 32, i
    asl
    adc f:SHADOW+62-i*2,x
.endrepeat
    sta tck2
    eor tck1
    and #$7FF
    asl
    tax
    stx tcslot
    lda f:TC_1,x
    cmp tck1
    bne @miss
    lda f:TC_2,x
    cmp tck2
    bne @miss
    lda f:TC_AT,x
    beq @miss
    sec                     ; not one that may be filled anew before this is sent
    sbc a:tcnext
    bcs :+
    adc #TC_N * 64
:   cmp #64 * 64
    bcc @miss
    lda f:TC_AT,x
    rts
@miss:
    lda a:tcnext              ; forgets what was here
    sta tptr
    sec
    sbc #TCACHE
    lsr
    lsr
    lsr
    lsr
    lsr
    tax
    lda f:$7E0000+TC_OF,x
    phx
    tax
    lda f:TC_AT,x
    cmp tptr
    bne :+
    lda #0
    sta f:TC_AT,x
:   plx
    lda tcslot
    sta f:$7E0000+TC_OF,x
    tax
    lda tck1
    sta f:TC_1,x
    lda tck2
    sta f:TC_2,x
    lda tptr
    sta f:TC_AT,x
    clc
    adc #64
    cmp #TCACHE + TC_N * 64
    bne :+
    lda #TCACHE
:   sta a:tcnext
    lda 3,s
    pha
    lda tptr
    pha
    jsr convert_tile
    A16
    pla
    plx
    rts
; The tile at 5,s, chunky, to tptr, 8 bitplanes
.a16
convert_tile:
    phy
    lda 7,s                 ; the tile, over Y, our return address and what cached_tile has put there
    asl
    asl
    asl
    asl
    asl
    asl
    tax
@row:
    jsr bar_yield
    phx                     ; w0..w3 are the row's pixels in twos: the 8 x 8 bits are turned over
.repeat 4, i
    lda f:SHADOW+i*2,x
    sta planes+i*2
.endrepeat
.macro SWAP one, two, by, bits
    lda planes+two*2
  .repeat by
    lsr
  .endrepeat
    eor planes+one*2
    and #bits
    sta turned
    eor planes+one*2
    sta planes+one*2
    lda turned
  .repeat by
    asl
  .endrepeat
    eor planes+two*2
    sta planes+two*2
.endmacro
    SWAP 0, 2, 4, $0F0F
    SWAP 1, 3, 4, $0F0F
    SWAP 0, 1, 2, $3333
    SWAP 2, 3, 2, $3333
    ldx tptr
.repeat 4, p                ; planes 0 and 1 are in w3
    lda planes+(3-p)*2
    xba
    lsr
    eor planes+(3-p)*2
    and #$0055
    sta turned
    asl
    xba
    ora turned
    eor planes+(3-p)*2
    xba
    sta f:$7E0000+p*16,x
.endrepeat
    inx
    inx
    stx tptr
    pla
    clc
    adc #8
    tax
    lda tptr
    and #15                 ; a tile's place is a multiple of 64
    beq :+
    jmp @row
:   ply
    rts

; ---------------------------------------------------------------- vertical blank

.segment "BARCODE"
; Is there time for so many lines before the picture begins? To "late" if not. The line's low byte: 202 to 255, 0 to 5 for 256 on,
; and 0 to 23 before the picture; so all from LINES_TOP_G - lines to 201 are too late
.macro INTIME lines, late
    lda a:$213F             ; the low byte comes first
    lda a:$2137
    lda a:$213D
    cmp #202
    bcs *+9                 ; over these three; a label would end the scope of the @ ones
    cmp #LINES_TOP_G - lines
    bcc *+5
    jmp late
.endmacro
irq_far:
    AX16
    pha
    phx
    phy
    phb
    phd
    lda #0
    tcd
    A8
    pha
    plb
    lda $4211
    lda #$80
    sta $2100
    ldx frames
    inx
    stx frames
    stx a:FRAMES
    lda ticacc              ; 35 tics to 60 frames
    clc
    adc #35
    cmp #60
    bcc :+
    sbc #60
    ldx tics
    inx
    stx tics
    stx a:TICS
:   sta ticacc
    ldx $4218
    stx a:PAD

    lda palpend
    beq :+
    stz palpend
    stz $2121
    ldx #$2202
    stx $4310
    ldx pal
    stx $4312
    lda pal+2
    sta $4314
    ldx #512
    stx $4315
    lda #2
    sta $420B
    stz $2121               ; the border stays black
    stz $2122
    stz $2122
:
    lda layout
    bne :+
    jmp @out
:   ldx #48                 ; tiles there is time for
    stx budget
    lda viewpend
    bne :+
    jmp @noview
:   stz viewpend
    lda #$8C                ; counts down through 16 tiles, then goes one pixel right
    sta $2115
    ldx #0
    stx $2116
    ldx #$1900
    stx $4310
    lda #$41
    sta $4314
    ldy #$0002              ; to $420B, and with it $420C as it is
    lda lit
    beq :+
    ldy #$7002
:   A16
    lda viewlow
    pha
    lda #$4300
    tcd
    pla
    ldx #128                ; the upper 128 rows of each column
    clc
.repeat 54, i
    sta z:$12
    stx z:$15
    sty a:$420B
  .if i < 53
    adc #VIEW_LINES
  .endif
.endrepeat
    sec                     ; the other 16, through 2 of 4 tiles, and those of the column 32 on through the next 2
    sbc #53 * VIEW_LINES - 128
    A8
    xba
    pha
    xba
    pha
    lda #$84
    sta a:$2115
    ldx #$1C00
    stx a:$2116
    A16
    pla
    ldx #16
.repeat 22, i
    sta z:$12
    stx z:$15
    sty a:$420B
    clc
    adc #32 * VIEW_LINES
    sta z:$12
    stx z:$15
    sty a:$420B
    sec
    sbc #31 * VIEW_LINES
.endrepeat
    clc
.repeat 10, i
    ldx #$1C00 + (22 + i) * 32
    stx a:$2116
    ldx #16
    sta z:$12
    stx z:$15
    sty a:$420B
    adc #VIEW_LINES
.endrepeat
    lda #0
    tcd
    A8
    ldx a:VIEWS_SHOWN
    inx
    stx a:VIEWS_SHOWN
    ldx #12                 ; beside a view
    stx budget
    bra @nobar
@noview:
@nobar:
    lda #$80
    sta $2115

@cells:                     ; sprites
    ldx cellr
    cpx cellw
    bne *+5
    jmp @cellsdone
    lda budget
    cmp #3
    bcs *+5
    jmp @tiles
    INTIME 5, @tilesout
    lda budget
    sec
    sbc #3
    sta budget
    lda #$01
    sta $4310
    lda #$18
    sta $4311
    lda f:$7E0000+cells+2,x
    sta $4314
    A16
    lda f:$7E0000+cells,x
    sta $4312
    lda #64
    sta $4315
    lda f:$7E0000+cells+4,x ; block to VRAM: $6000 + (b & $78) << 6 | (b & 7) << 5
    and #$78
    xba
    lsr
    lsr
    sta itmp
    lda f:$7E0000+cells+4,x
    and #7
    asl
    asl
    asl
    asl
    asl
    ora itmp
    ora #$6000
    sta $2116
    tay
    txa
    clc
    adc #8
    and #$3FF
    sta cellr
    A8
    lda #2
    sta $420B
    A16
    tya
    ora #$100
    sta $2116
    lda #64
    sta $4315
    A8
    lda #2
    sta $420B
    jmp @cells
@cellsdone:
    lda oampend
    beq @tiles
    INTIME 6, @tilesout
    stz oampend
    ldx #0
    stx $2102
    ldx #$0400
    stx $4310
    ldx #objbuf
    stx $4312
    stz $4314
    ldx #544
    stx $4315
    lda #2
    sta $420B

@tiles:
    ldx tilei
    cpx tileq
    bcc :+
    jmp @tilesdone
:   lda budget
    bne :+
    jmp @tilesout
:   INTIME 3, @tilesout
    dec budget
    A16
    txa
    inc
    sta tilei
    dec
    asl
    tax
    lda f:$7E0000+tilelist,x
    tay                     ; the tile
@planar:
    tya
    asl
    asl
    asl
    asl
    asl
    pha
    lda layout
    and #$FF
    cmp #LAYOUT_G
    bne :+
    pla
    clc
    adc #(BAR_TILE - STATUS_TILE) * 32
    pha
:   pla
    sta $2116
    lda f:$7E0000+tilefrom,x
    sta $4312
    lda #$1801
    sta $4310
    lda #64
    sta $4315
    A8
    lda #$7E
    sta $4314
    lda #2
    sta $420B
    bra @tiles
@tilesdone:
    ldx #0
    stx tileq
    stx tilei
@tilesout:

    lda show                ; the first frame in a new layout: display on
    beq @out
    lda lit
    bne @out
    inc lit
    lda layout
    cmp #LAYOUT_G
    beq @level
    lda #3
    sta $2105
    ldx #.loword(hdma_f_inidisp)
    stx $4342
    ldx #.loword(hdma_f_vofs)
    stx $4372
    lda #$90
    sta $420C
    bra @out
@level:
    lda #7
    sta $2105
    ldx #.loword(hdma_g_inidisp)
    stx $4342
    ldx #.loword(hdma_g_scale)
    stx $4352
    ldx #.loword(hdma_g_mode)
    stx $4362
    ldx #$0040              ; a pixel is 4 of the screen wide
    A16
    txa
    A8
    sta $211B
    xba
    sta $211B
    stz $211E
    lda #1
    sta $211E
    lda #$70
    sta $420C
@out:
    AX16
    pld
    plb
    ply
    plx
    pla
    rti

.segment "CODE"
VIEW_LINES = 144
BAR_TILE = 512          ; where the bar's tiles are in VRAM, which the view leaves free
; A channel takes 8 clocks a line until its table ends, so these are few and end early: irq_far turns the display off,
; and until it does there are empty tiles below the bar
hdma_g_inidisp:
    .byte LINES_TOP_G, $80, 1, $0F, 0
hdma_g_scale:               ; its left margin and the bar's, and
    .byte 127               ; line 0 is not shown, so the picture starts on line LINES_TOP + 1
    .word .loword(-20), .loword(-LINES_TOP_G - 1)
    .byte LINES_TOP_G + VIEW_LINES - 127
    .word .loword(-20), .loword(-LINES_TOP_G - 1)
    .byte 1
    .word .loword(-8), .loword(-LINES_TOP_G - VIEW_LINES - 1)
    .byte 0
hdma_g_mode:
    .byte 127, 7
    .byte LINES_TOP_G + VIEW_LINES - 127, 7
    .byte 1, 3
    .byte 0
hdma_f_inidisp:
    .byte LINES_TOP_F, $80, 127, $0F, 160 - 127, $0F, 1, $80, 0
hdma_f_vofs:
    .byte 1
    .word .loword(-LINES_TOP_F - 1)
    .byte 0

; ---------------------------------------------------------------- messages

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

; ---------------------------------------------------------------- tables

shadow_y:
.repeat 160, j
    .word (j / 8) * 1920 + (j .mod 8) * 8
.endrepeat
shadow_x:
.repeat 240, j
    .word (j / 8) * 64 + (j .mod 8)
.endrepeat
row_tile:
.repeat 20, j
    .word j * 30
.endrepeat

.include "sound.inc"

.segment "BANK0"
start_far:
    jml reset
irq:
    jml $7E0000+.loword(irq_far)
nothing:
    rti

.segment "HEADER"
    .byte "SADOOM               "
    .byte $23               ; SA-1
    .byte $34               ; SA-1, RAM
    .byte 12                ; 4 MB
    .byte 7                 ; 128 KB
    .byte 1                 ; NTSC
    .byte 0, 0
    .word 0, 0              ; written by mkrom.py
.segment "VECTORS"
    .word 0, 0, nothing, nothing, nothing, nothing, 0, irq
    .word 0, 0, nothing, 0, nothing, nothing, start_far, nothing
