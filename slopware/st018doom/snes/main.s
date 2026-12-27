; StDoom, the SNES side: serves the WAD to the ST018 and draws what it says.
;
; Main loop: takes commands from the ARM (arm/protocol.h), A and index registers 8 bit,
; DBR $80, D 0, empty stack. V-IRQ at line 216: everything that goes to VRAM.
.p816
.smart -
.include "defs.inc"
.include "assets.inc"
.import column_code
.export column_done

LINES_TOP_G = 9         ; first line of the picture in a level
LINES_TOP_F = 32        ; and of a full screen picture
STATUS_TILE = 480       ; the status bar's first tile in the shadow screen
SHADOW = $7F0000        ; the 240 x 160 screen as 600 chunky tiles

LAYOUT_NONE = 0
LAYOUT_G = 1            ; Mode 7: view and status bar
LAYOUT_F = 2            ; Mode 3: full screen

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
barpend:    .res 1
oampend:    .res 1
palpend:    .res 1
pal:        .res 3
objn:       .res 2      ; sprites in the list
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
tptr:       .res 2
colx:       .res 2
songcnt:    .res 1

.segment "LOWRAM"
objbuf:     .res 544

.segment "HIRAM"        ; $7E2000
.org $2000
dirty:      .res 600
objcache:   .res 256    ; first block + 1 of a picture
tilelist:   .res 256
cells:      .res 1024   ; src 3, 0, block 2, 0 0
objsize:    .res 128
logbuf:     .res 128
dbgcount:   .res 2      ; test scripts watch this
dbgbuf:     .res 128
fatal:      .res 2
.res $4000 - *
tilebuf:    .res 128 * 64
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
    lda #$80
    pha
    plb
    lda #1
    sta $420D               ; FastROM
    lda #1
    sta ARM_STAT            ; hold the ARM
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
    lda #$C0
    sta $4344
    sta $4354
    sta $4364
    sta $4374

    lda #$FF
    sta curscreen
    sta skullat
    jsr sound_init

    ldx #216
    stx $4209
    lda #$21
    sta $4200
    lda $4211
    AX8
    stz ARM_STAT            ; go
    cli
    jmp loop

hdma_regs:
    .byte $00, $00          ; INIDISP
    .byte $02, $1B          ; M7A
    .byte $02, $1E          ; M7D
    .byte $02, $0E          ; M7VOFS / BG1VOFS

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
column_done:                ; from the column loops, the stack still in the view
    A16
    lda #MAIN_SP
    tcs
    A8
    cli
loop:
    pea ARM_DATA            ; D is the mailbox while waiting and fetching
    pld
fastloop:
    lda z:ARM_STAT-ARM_DATA
    lsr
    bcc fastloop
    ldx z:0
    jmp (commands,x)

; Fetches of n = 1 to FETCH_MAX bytes: the command is $30 + 2n, then bank, high, low of the
; address less FETCH_MAX - n, which makes one unrolled loop fit all lengths. The data bank stays
; the WAD's; the other commands set theirs with ENTER.
FETCH_MAX = 36
.i8
fast_fetch:
    lda z:0
    pha
    plb
    rep #$10
    .i16
    lda z:0
    xba
    lda z:0
    tay
    jmp (fast_entry - $30 - 2,x)
fast_code:
.repeat FETCH_MAX, i
    lda a:i,y
    sta z:ARM_SEND-ARM_DATA
.endrepeat
    sep #$10
    .i8
    jmp fastloop
fast_entry:
.repeat FETCH_MAX, i
    .addr fast_code + (FETCH_MAX - 1 - i) * 5
.endrepeat

.macro ENTER                ; D and the data bank for everything else; keeps X and Y
    pea 0
    pld
    lda #$80
    pha
    plb
.endmacro

commands:
    .addr loop, cmd_fetch, cmd_sys, cmd_column, cmd_flat, cmd_fuzz, cmd_view, cmd_clear
    .addr cmd_pixel, cmd_patch, cmd_sprite, cmd_screen, cmd_restore, cmd_palette, cmd_frame
    .addr cmd_sound, cmd_song, cmd_log, cmd_fatal, cmd_trap, cmd_debug
    .res $32 - (* - commands), 0
.repeat FETCH_MAX
    .addr fast_fetch
.endrepeat

; A byte the ARM may take its time for.
.macro WAITBYTE
    .local @w
@w: lda ARM_STAT
    lsr
    bcc @w
    lda ARM_DATA
.endmacro

.macro GETSRC               ; a WAD offset to a pointer
    lda ARM_DATA
    sta src
    lda ARM_DATA
    sta src+1
    lda ARM_DATA
    clc
    adc #WAD_BANK
    sta src+2
.endmacro

cmd_fetch:                  ; any length up to 255
    ENTER
    GETSRC
    ldy #0
    ldx ARM_DATA
:   lda [src],y
    sta ARM_SEND
    iny
    dex
    bne :-
    jmp loop

cmd_sys:
    ENTER
    A16
    lda tics
    sta tmp
    lda pad
    sta tmp+2
    A8
    lda tmp
    sta ARM_SEND
    lda tmp+1
    sta ARM_SEND
    nop
    lda tmp+2
    sta ARM_SEND
    nop
    lda tmp+3
    sta ARM_SEND
    jmp loop

.macro COLUMNPTR            ; x and bottom row to sptr
    ldx ARM_DATA
    lda column_lo,x
    clc
    adc ARM_DATA
    sta sptr
    lda column_hi,x
    sta sptr+1
.endmacro

; The ARM has worked out the stack pointer and where to jump. At least 36 clocks between reads.
cmd_column:
    ENTER
    lda ARM_DATA            ; the bottom pixel in the view buffer: high, low
    xba
    lda ARM_DATA
    sei
    ldx ARM_DATA            ; into the loop for the light: low, high
    stx vec
    ldx ARM_DATA
    stx vec+1
    ldx ARM_DATA
    stx src
    ldx ARM_DATA
    stx src+1
    ldx ARM_DATA
    stx src+2
    tcs
    jmp (vec)
.assert .loword(column_code) = 0, lderror, "protocol.h has the column loops at 0"

cmd_flat:                   ; D is still the mailbox
    lda z:0
    xba
    lda z:0
    sei
    tcs
    ldx z:0                 ; twice the count
    nop
    nop
    lda z:0                 ; colour
    jmp (flat_entry - 2,x)
.repeat COLUMN_MAX
    pha
.endrepeat
flat_end:
    A16
    lda #MAIN_SP
    tcs
    A8
    cli
    jmp fastloop
flat_entry:
.repeat COLUMN_MAX, i
    .addr flat_end - 1 - i
.endrepeat

cmd_fuzz:
    ENTER
    COLUMNPTR
    lda ARM_DATA
    sta cnt
    lda ARM_DATA            ; light, always 6
    GETSRC
@next:
    ldy ARM_DATA
    bmi @skip
    lda [src],y
    tax
    lda f:FUZZMAP,x
    sta (sptr)
@skip:
    dec sptr
    dec cnt
    bne @next
    jmp loop

cmd_view:
    ENTER
:   lda viewpend            ; the last view is still being shown from this buffer
    bne :-
    lda #1
    sta viewdrawn
    lda layout
    cmp #LAYOUT_G
    beq :+
    jsr enter_level
:   jsr sprites_reset
    jmp loop

cmd_clear:
    ENTER
    X16
    ldx #VIEWBUF
    stx $2181
    stz $2183
    ldx #VIEWLEN
    jsr wram_zero
    sep #$10
    .i8
    jmp loop

cmd_pixel:
    ENTER
    COLUMNPTR
    lda ARM_DATA
    sta (sptr)
    jmp loop

cmd_palette:
    ENTER
    lda ARM_DATA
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
    jmp loop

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

cmd_patch:
    ENTER
    lda ARM_DATA
    ldx ARM_DATA
    ldy ARM_DATA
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
    A8
    ldy #0
@row:
    jsr row_start
    phy
    lda pw
    sta tmp                 ; pixels left
    ply
@pixel:
    lda [src],y
    cmp #$FF
    beq :+
    sta f:SHADOW,x
:   iny
    dec tmp
    beq @rowdone
    inx
    dec cnt
    bne @pixel
    jsr next_tile
    bra @pixel
@rowdone:
    inc py
    dec ph
    bne @row
    AX8
    jmp loop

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

next_tile:
    A16
    txa
    clc
    adc #56
    tax
    A8
    lda #8
    sta cnt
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
    sta anydirty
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

.a8
.i8
cmd_restore:
    ENTER
    lda ARM_DATA
    sta tmp
    ldx ARM_DATA
    stx px
    ldy ARM_DATA
    sty py
    lda ARM_DATA
    sta pw
    lda ARM_DATA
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
    A8
@row:
    jsr row_start
    lda pw
    sta tmp
@pixel:
    txy
    lda [src],y
    sta f:SHADOW,x
    dec tmp
    beq @rowdone
    inx
    dec cnt
    bne @pixel
    jsr next_tile
    bra @pixel
@rowdone:
    inc py
    dec ph
    bne @row
    AX8
    jmp loop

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

cmd_sprite:
    ENTER
    lda ARM_DATA
    ldx ARM_DATA
    ldy ARM_DATA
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
    jmp loop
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
:   jmp loop

; ---------------------------------------------------------------- screens

.a8
.i8
blank:                      ; the display off and VRAM ours
    sei
    stz layout
    stz show
    stz lit
    stz $420C
    lda #$80
    sta $2100
    stz viewpend
    stz barpend
    stz oampend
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
    ldx #0                  ; 10 x 8 tiles for the view, counted downwards
    stz tmp
@viewrow:
    stx $2116
    lda tmp
    ldy #10
:   sta $2118
    clc
    adc #8
    dey
    bne :-
    A16
    txa
    clc
    adc #128
    tax
    A8
    inc tmp
    lda tmp
    cmp #8
    bne @viewrow
    lda #80                 ; 30 x 4 for the status bar
@barrow:
    stx $2116
    ldy #30
:   sta $2118
    inc
    dey
    bne :-
    pha
    A16
    txa
    clc
    adc #128
    tax
    A8
    pla
    cmp #200
    bne @barrow
    sep #$10
    .i8
    lda #LINES_TOP_G + 1    ; lets the messages' outline show
    sta objy
    lda #$FF
    sta curscreen
    lda #1
    sta barpend
    lda #LAYOUT_G
    sta layout
    rts

cmd_screen:
    ENTER
    ldy ARM_DATA
    cpy #4
    bne @full
    X16                     ; the status bar
    ldx #STATUS_TILE * 64
    stx $2181
    lda #1
    sta $2183
    VDMA $8000, STBAR_CHUNKY, 7680
    AX8
    lda #1
    sta barpend
    jmp loop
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
    jmp loop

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
    ENTER
    lda viewdrawn
    beq :+
    stz viewdrawn
    sta viewpend
:   lda layout
    beq @out
    jsr sprites_finish
    lda anydirty
    beq @nodirty
    lda tileq               ; the last ones have to be gone first
    bne @nodirty
    jsr queue_tiles
@nodirty:
    lda #1
    sta show
    A16
    inc shown
    A8
@out:
    jmp loop

; The list to OAM format: hides the rest, packs the sizes
sprites_finish:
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

; Dirty tiles to the upload list; in Mode 3 they are converted on the way
queue_tiles:
    X16
    ldx #0
    ldy #0
    lda layout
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
    stz anydirty
@stop:
    A16
    tya
    lsr
    sta tileq
    stz tilei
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
    lda layout
    cmp #LAYOUT_G
    beq :+
    jsr convert_tile
:   plx
    iny
    iny
    bra @next

; Tile at 3,s, chunky, to tilebuf slot Y / 2, 8 bitplanes
.a8
.i16
convert_tile:
    phy
    A16
    tya
    asl
    asl
    asl
    asl
    asl
    clc
    adc #tilebuf
    sta tptr
    lda 5,s                 ; the tile, over our return address and Y
    asl
    asl
    asl
    asl
    asl
    asl
    tax
    A8
    lda #8
    sta cnt
@row:
.repeat 8, i
    lda f:SHADOW+i,x
  .repeat 8, p
    asl
    rol planes+7-p
  .endrepeat
.endrepeat
    phx
    ldx tptr
.repeat 4, p
    lda planes+p*2
    sta f:$7E0000+p*16,x
    lda planes+p*2+1
    sta f:$7E0000+p*16+1,x
.endrepeat
    inx
    inx
    stx tptr
    A16
    pla
    clc
    adc #8
    tax
    A8
    dec cnt
    beq :+
    jmp @row
:   ply
    rts

; ---------------------------------------------------------------- vertical blank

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
    lda #$80
    pha
    plb
    lda $4211
    ldx frames
    inx
    stx frames
    lda ticacc              ; 35 tics to 60 frames
    clc
    adc #35
    cmp #60
    bcc :+
    sbc #60
    ldx tics
    inx
    stx tics
:   sta ticacc
    ldx $4218
    stx pad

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
    beq @noview
    stz viewpend
    lda #$88                ; counts down through 8 tiles, then goes one pixel right
    sta $2115
    ldx #0
    stx $2116
    ldx #$1900
    stx $4310
    ldx #VIEWBUF
    stx $4312
    stz $4314
    ldx #VIEWLEN
    stx $4315
    lda #2
    sta $420B
    ldx #14
    stx budget
    bra @nobar
@noview:
    lda barpend
    beq @nobar
    stz barpend
    lda #$80
    sta $2115
    ldx #80 * 64
    stx $2116
    ldx #$1900
    stx $4310
    ldx #STATUS_TILE * 64
    stx $4312
    lda #^SHADOW
    sta $4314
    ldx #7680
    stx $4315
    lda #2
    sta $420B
    ldx #0
    stx budget
@nobar:
    lda #$80
    sta $2115

@cells:                     ; sprites
    ldx cellr
    cpx cellw
    beq @cellsdone
    lda budget
    cmp #3
    bcs *+5
    jmp @tiles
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
    bra @cells
@cellsdone:
    lda oampend
    beq @tiles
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
    bcs @tilesdone
    lda budget
    beq @tilesout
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
    lda layout
    and #$FF
    cmp #LAYOUT_G
    bne @planar
    tya
    asl
    asl
    asl
    asl
    asl
    asl
    sta $4312               ; straight from the shadow screen
    sec
    sbc #(STATUS_TILE - 80) * 64
    sta $2116
    lda #$1900
    sta $4310
    lda #64
    sta $4315
    A8
    lda #^SHADOW
    sta $4314
    lda #2
    sta $420B
    bra @tiles
    .a16
@planar:
    tya
    asl
    asl
    asl
    asl
    asl
    sta $2116
    txa
    asl
    asl
    asl
    asl
    asl
    clc
    adc #tilebuf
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
    stx $4362
    ldx #.loword(hdma_g_vofs)
    stx $4372
    lda #$F0
    sta $420C
@out:
    AX16
    pld
    plb
    ply
    plx
    pla
    rti

VIEW_LINES = 174
hdma_g_inidisp:
    .byte LINES_TOP_G, $80, 127, $0F, VIEW_LINES + 32 - 127, $0F, 1, $80, 0
hdma_g_scale:
    .byte 127
    .word $0055
    .byte LINES_TOP_G + VIEW_LINES - 127
    .word $0055
    .byte 1
    .word $0100
    .byte 0
hdma_g_vofs:
    .byte 127               ; line 0 is not shown, so the picture starts on line LINES_TOP + 1
    .word .loword(-LINES_TOP_G - 1)
    .byte LINES_TOP_G + VIEW_LINES - 127
    .word .loword(-LINES_TOP_G - 1)
    .byte 1
    .word .loword(64 - LINES_TOP_G - VIEW_LINES - 1)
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
cmd_log:
    ENTER
    X16
    WAITBYTE
    sta cnt
    ldx #0
    lda cnt
    beq @end
:   WAITBYTE
    sta f:$7E0000+logbuf,x
    inx
    dec cnt
    bne :-
@end:
    lda #0
    sta f:$7E0000+logbuf,x
    AX8
    jmp loop

cmd_debug:
    ENTER
    X16
    WAITBYTE
    sta cnt
    ldx #0
:   WAITBYTE
    sta f:$7E0000+dbgbuf,x
    inx
    dec cnt
    bne :-
    AX8
    lda f:$7E0000+dbgcount
    inc
    sta f:$7E0000+dbgcount
    jmp loop

cmd_fatal:
    ENTER
    X16
    WAITBYTE
    sta cnt
    ldx #0
:   WAITBYTE
    sta f:$7E0000+logbuf,x
    inx
    dec cnt
    bne :-
    lda #0
    sta f:$7E0000+logbuf,x
    AX8
    lda #1
    bra die
cmd_trap:
    ENTER
    lda #2
die:                        ; red for an error, blue for an ARM exception
    sta f:$7E0000+fatal
    pha
    jsr blank
    sei
    stz $4200
    stz $212C
    stz $2121
    pla
    cmp #2
    beq :+
    lda #$1F
    sta $2122
    stz $2122
    bra :++
:   stz $2122
    lda #$7C
    sta $2122
:   lda #$0F
    sta $2100
:   bra :-

; ---------------------------------------------------------------- tables

column_lo:
.repeat VIEW_W, i
    .byte <(VIEWBUF + i * 64)
.endrepeat
column_hi:
.repeat VIEW_W, i
    .byte >(VIEWBUF + i * 64)
.endrepeat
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

.segment "BANK0"            ; reached through bank 0
start_far:
    jml reset
irq:
    jml irq_far
nothing:
    rti

.segment "HEADER"
    .byte "STDOOM               "
    .byte $31               ; HiROM, fast
    .byte $F5               ; coprocessor of subtype ...
    .byte 12                ; 4 MB
    .byte 0
    .byte 1                 ; NTSC
    .byte 0, 0
    .word 0, 0              ; written by mkrom.py
.segment "SUBTYPE"
    .byte $02               ; ... 2: ST018
.segment "VECTORS"
    .word 0, 0, nothing, nothing, nothing, nothing, 0, irq
    .word 0, 0, nothing, 0, nothing, nothing, start_far, nothing
