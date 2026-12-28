; Drawing a sprite into the room's tiles, for tms9918.c: the work it does
; most. A row of its lines at a time, into the cell its left edge is in and
; the one after.

        .module tms9918_draw
        .globl  _tms_addText, _tms_text, _roomCells, _tmsTileNumber, _tmsTiles
        .globl  _machine_lockVideo, _machine_unlockVideo
        .globl  tms_data, tms_control

MAX_DRAWN = 48

; As tms9918.c's Picture
PICTURE_CELLS = 1
PICTURE_LINES = PICTURE_CELLS + MAX_DRAWN
PICTURE_TILES = PICTURE_LINES + MAX_DRAWN
PICTURE_AT = PICTURE_TILES + MAX_DRAWN * 16

FIRST_COLUMN = 1                ; that the cell a row's left edge is in is in the room
SECOND_COLUMN = 2               ; and the one after

        .area   _DATA
picture:        .ds 2
colours:        .ds 2           ; of the sprite's lines
linesLeft:      .ds 1
column:         .ds 1           ; of the sprite's left edge, -1 for left of the room
rowNumber:      .ds 1           ; of cells, 31 for above the room
rowCell:        .ds 1           ; the cell a row's left edge is in
rowLine:        .ds 1           ; of the cell, the row's first
rowCount:       .ds 1           ; of lines in the row
rowShift:       .ds 1           ; of the sprite's pixels, to the right
rowColumns:     .ds 1
mask:           .ds 1           ; the pixels of a rotated line in the first cell
rotation:       .ds 2
bits:           .ds 16          ; the lines in each cell, a line of one then of the other
any:            .ds 2           ; pixels in each cell
cell:           .ds 1
bitsAt:         .ds 2
linesAt:        .ds 2
drawn:          .ds 1

        .area   _CODE

; void tms_drawLines(Picture *picture, const uint8_t *lines, uint16_t place, uint8_t count)
; Draws lines of a sprite, with their colours eight bytes on, into the
; picture's tiles. place = y << 8 | x, in the room.
; picture in HL, lines in DE, place and count on the stack, which this takes off.
_tms_drawLines::
        ld      (picture), hl
        pop     bc                      ; the return address
        pop     hl
        push    hl
        ld      hl, #2
        add     hl, sp
        ld      a, (hl)
        ld      (linesLeft), a
        pop     hl                      ; place
        inc     sp
        push    bc
        push    iy

        ld      a, l
        and     a, #7
        ld      (rowShift), a
        ld      c, a
        ld      b, #0
        push    hl
        ld      hl, #masks
        add     hl, bc
        ld      a, (hl)
        ld      (mask), a
        ld      hl, #rotations + 7
        or      a, a
        sbc     hl, bc
        ld      (rotation), hl          ; rotates by rowShift
        pop     hl

        ld      a, l
        sra     a
        sra     a
        sra     a
        ld      (column), a
        ld      c, #0
        cp      a, #16
        jr      nc, 30$
        ld      c, #FIRST_COLUMN
30$:
        inc     a
        cp      a, #16
        jr      nc, 31$
        ld      a, (rowShift)
        or      a, a
        jr      z, 31$
        set     1, c
31$:
        ld      a, c
        ld      (rowColumns), a

        ld      a, h
        and     a, #7
        ld      (rowLine), a
        ld      a, h
        rrca
        rrca
        rrca
        and     a, #31
        ld      (rowNumber), a

32$:
        ld      a, (rowLine)
        neg
        add     a, #8
        ld      b, a
        ld      a, (linesLeft)
        cp      a, b
        jr      c, 33$
        ld      a, b
33$:
        ld      (rowCount), a           ; the lines left, or to the end of the cell
        ld      a, (rowNumber)
        cp      a, #16
        jr      nc, 34$
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      b, a
        ld      a, (column)
        add     a, b
        ld      (rowCell), a
        push    de
        call    drawRow
        pop     de
34$:
        ld      a, (rowCount)
        ld      l, a
        ld      h, #0
        add     hl, de
        ex      de, hl
        ld      b, a
        ld      a, (linesLeft)
        sub     a, b
        jr      z, 35$
        ld      (linesLeft), a
        xor     a, a
        ld      (rowLine), a
        ld      a, (rowNumber)
        inc     a
        and     a, #31                  ; from above the room, 31, to 0
        ld      (rowNumber), a
        jr      32$
35$:
        pop     iy
        ret

; A row of the sprite's lines, from DE, into the cell its left edge is in
; and the one after.
drawRow:
        ld      hl, #8
        add     hl, de
        ld      (colours), hl
        ld      iy, (rotation)

        ; Each line rotated, then split between the two cells.
        xor     a, a
        ld      (any), a
        ld      (any + 1), a
        ld      hl, #bits
        ld      a, (rowCount)
        ld      b, a
1$:
        ld      a, (de)
        inc     de
        call    rotate
        ld      c, a
        ld      a, (mask)
        and     a, c
        ld      (hl), a
        inc     hl
        ld      a, (any)
        or      a, c
        ld      (any), a
        ld      a, (mask)
        cpl
        and     a, c
        ld      (hl), a
        inc     hl
        ld      c, a
        ld      a, (any + 1)
        or      a, c
        ld      (any + 1), a
        djnz    1$

        ld      a, (any)
        ld      c, a
        ld      a, (mask)
        and     a, c
        ld      (any), a
        ld      a, (rowColumns)
        and     a, #FIRST_COLUMN
        jr      z, 2$
        ld      a, (any)
        or      a, a
        jr      z, 2$
        ld      a, (rowCell)
        ld      hl, #bits
        call    addToCell
2$:
        ld      a, (rowColumns)
        and     a, #SECOND_COLUMN
        jr      z, 3$
        ld      a, (any + 1)
        or      a, a
        ret     z
        ld      a, (rowCell)
        inc     a
        ld      hl, #bits + 1
        call    addToCell
3$:
        ret

; Rotates A right by rowShift.
rotate:
        jp      (iy)
rotations:
        rrca
        rrca
        rrca
        rrca
        rrca
        rrca
        rrca
        ret

masks:
        .db     0xFF, 0x7F, 0x3F, 0x1F, 0x0F, 0x07, 0x03, 0x01

; Adds the lines at HL, every other byte, to cell A: its tile in the
; picture, made from the room first if it has none yet.
addToCell:
        ld      (bitsAt), hl
        ld      (cell), a
4$:
        ld      hl, (picture)
        ld      bc, #PICTURE_AT
        add     hl, bc
        ld      a, (cell)
        ld      c, a
        ld      b, #0
        add     hl, bc
        ld      a, (hl)
        or      a, a
        jr      nz, 5$
        ex      de, hl
        ld      hl, (picture)
        ld      a, (hl)
        cp      a, #MAX_DRAWN
        ret     z
        inc     a
        ld      (hl), a                 ; count
        ld      (de), a                 ; at[cell]
        dec     a
        ld      c, a
        ld      b, #0
        add     hl, bc
        ld      de, #PICTURE_CELLS
        add     hl, de
        ld      a, (cell)
        ld      (hl), a
        ld      de, #PICTURE_LINES - PICTURE_CELLS
        add     hl, de
        ld      (hl), #0
        call    tileOf
        ex      de, hl
        ld      a, (cell)
        call    _tms_makeBackground
        jr      4$
5$:
        dec     a
        ld      c, a
        ld      b, #0
        ld      hl, (picture)
        add     hl, bc
        ld      de, #PICTURE_LINES
        add     hl, de
        ld      (linesAt), hl
        call    tileOf
        ld      a, (rowLine)
        ld      e, a
        ld      d, #0
        add     hl, de                  ; the first line it goes in
        ld      b, a
        inc     b
        ld      a, #0x80
6$:
        rlca
        djnz    6$
        ld      c, a                    ; the bit for that line
        ld      iy, (colours)
        ld      de, (bitsAt)
        ld      a, (rowCount)
        ld      b, a
        xor     a, a
        ld      (drawn), a
7$:
        ld      a, (de)
        or      a, a
        jr      z, 9$
        ld      a, (hl)
        or      a, a
        jr      nz, 8$
        ; Where the room has nothing on the line, it takes the sprite's colour.
        push    hl
        push    bc
        ld      bc, #8
        add     hl, bc
        ld      a, (hl)
        and     a, #0x0F
        or      a, 0 (iy)
        ld      (hl), a
        pop     bc
        pop     hl
8$:
        ld      a, (de)
        or      a, (hl)
        ld      (hl), a
        ld      a, (drawn)
        or      a, c
        ld      (drawn), a
9$:
        inc     hl
        inc     de
        inc     de
        inc     iy
        rlc     c
        djnz    7$
        ld      hl, (linesAt)
        ld      a, (drawn)
        or      a, (hl)
        ld      (hl), a
        ret

; HL = the tile at index C of the picture.
tileOf:
        ld      l, c
        ld      h, #0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      de, (picture)
        add     hl, de
        ld      de, #PICTURE_TILES
        add     hl, de
        ret

SNOW_BIG = 0x80                 ; with x: two pixels across and down
SNOW_COLOUR = 0xF0              ; white

; bool tms_drawSnow(Picture *picture, uint16_t yx)
; A flake, but not a big one across a cell's edge: false for that.
; picture in HL, y in D, x in E.
_tms_drawSnow::
        ld      (picture), hl
        push    iy
        ld      a, d
        and     a, #7
        ld      (rowLine), a
        ld      b, a
        ld      a, e
        and     a, #7
        ld      c, a
        ld      a, #1
        bit     7, e
        jr      z, 10$
        ld      a, b
        cp      a, #7
        jr      z, 12$
        ld      a, c
        cp      a, #7
        jr      z, 12$
        ld      a, #2
10$:
        ld      (rowCount), a
        ld      b, #0
        ld      hl, #pixels
        add     hl, bc
        ld      a, (hl)
        bit     7, e
        jr      z, 11$
        inc     hl
        or      a, (hl)
11$:
        ld      (bits), a
        ld      (bits + 2), a
        ld      hl, #snowColours
        ld      (colours), hl
        ld      a, d
        and     a, #0x78
        add     a, a
        ld      b, a
        ld      a, e
        and     a, #0x78
        rrca
        rrca
        rrca
        or      a, b                    ; the cell
        ld      hl, #bits
        call    addToCell
        ld      a, #1
        pop     iy
        ret
12$:
        xor     a, a
        pop     iy
        ret

pixels:
        .db     0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01
snowColours:
        .db     SNOW_COLOUR, SNOW_COLOUR

        .area   _DATA
hairTiles:      .ds 2
circleLeft:     .ds 1
circleTop:      .ds 1
leftLimit:      .ds 1
topLimit:       .ds 1
circleCount:    .ds 1
circleAcross:   .ds 1

        .area   _CODE

; void tms_addToHair(uint8_t *tiles, const uint8_t *lines, uint16_t place)
; Adds lines of eight pixels to the sprite of Madeline's hair: its tiles' 16
; left halves, then the right. place = the line it starts at << 8, how many
; << 4, then how far across, under 16.
; tiles in HL, lines in DE, place on the stack, which this takes off.
_tms_addToHair::
        ld      (hairTiles), hl
        ld      hl, #2
        add     hl, sp
        ld      a, (hl)
        rrca
        rrca
        rrca
        rrca
        and     a, #0x0F
        ld      c, a
        inc     hl
        ld      b, (hl)
        dec     hl
        ld      a, (hl)
        and     a, #0x0F
        call    addLines
        pop     hl
        pop     af
        jp      (hl)

; uint16_t tms_addCircles(uint8_t *tiles, const HairCircle *circles, uint16_t yx, uint8_t count)
; Places the sprite of Madeline's hair, for her at yx, to hold as many of
; the circles as fit: at their top left, but no more than 8 pixels above
; and left of her. Adds them, and returns where it is, y << 8 | x.
; tiles in HL, circles (x, y, big) in DE, yx and count on the stack, which
; this takes off.
_tms_addCircles::
        ld      (hairTiles), hl
        ld      hl, #2
        add     hl, sp
        ld      a, (hl)
        xor     a, #0x80                ; so that unsigned compares order them
        ld      (circleLeft), a
        sub     a, #8
        ld      (leftLimit), a
        inc     hl
        ld      a, (hl)
        xor     a, #0x80
        ld      (circleTop), a
        sub     a, #8
        ld      (topLimit), a
        inc     hl
        ld      a, (hl)
        ld      (circleCount), a
        or      a, a
        jr      z, 63$

        push    de
        ld      b, a
60$:
        ld      a, (de)
        inc     de
        xor     a, #0x80
        ld      hl, #circleLeft
        cp      a, (hl)
        jr      nc, 61$
        ld      (hl), a
61$:
        ld      a, (de)
        inc     de
        inc     de
        xor     a, #0x80
        ld      hl, #circleTop
        cp      a, (hl)
        jr      nc, 62$
        ld      (hl), a
62$:
        djnz    60$
        pop     de
63$:
        ld      a, (leftLimit)
        ld      hl, #circleLeft
        cp      a, (hl)
        jr      c, 64$
        ld      (hl), a
64$:
        ld      a, (topLimit)
        ld      hl, #circleTop
        cp      a, (hl)
        jr      c, 65$
        ld      (hl), a
65$:
        ld      a, (circleLeft)
        xor     a, #0x80
        ld      (circleLeft), a
        ld      a, (circleTop)
        xor     a, #0x80
        ld      (circleTop), a

        ld      a, (circleCount)
        or      a, a
        jr      z, 68$
66$:
        ld      a, (de)
        inc     de
        ld      hl, #circleLeft
        sub     a, (hl)
        ld      (circleAcross), a
        ld      a, (de)
        inc     de
        ld      hl, #circleTop
        sub     a, (hl)
        ld      b, a
        ld      a, (de)
        inc     de
        push    de
        or      a, a
        ld      de, #smallCircle
        ld      c, #3
        jr      z, 67$
        ld      de, #bigCircle
        ld      c, #5
67$:
        ld      a, (circleAcross)
        cp      a, #16
        call    c, addLines
        pop     de
        ld      hl, #circleCount
        dec     (hl)
        jr      nz, 66$
68$:
        ld      a, (circleTop)
        ld      d, a
        ld      a, (circleLeft)
        ld      e, a
        pop     hl
        pop     af
        inc     sp
        jp      (hl)

smallCircle:
        .db     0x40, 0xE0, 0x40
bigCircle:
        .db     0x70, 0xF8, 0xF8, 0xF8, 0x70

; Adds C lines from DE to the hair's tiles, from line B, A across.
addLines:
        push    iy
        push    de
        cp      a, #8
        jr      nc, 24$
        add     a, a
        add     a, a
        neg
        add     a, #28
        ld      iy, #shiftsAcross
        jr      25$
24$:
        add     a, a
        neg
        add     a, #30
        ld      iy, #shiftsIntoRight
25$:
        ld      e, a
        ld      d, #0
        add     iy, de                  ; shifts right by how far across
        pop     de
20$:
        ld      a, b
        cp      a, #16
        jr      nc, 22$
        ld      a, (de)
        ld      h, a
        ld      l, #0
        call    shift                   ; the left half's pixels in H, the right's in L
        push    de
        ex      de, hl
        ld      hl, (hairTiles)
        ld      a, b
        add     a, l
        ld      l, a
        jr      nc, 21$
        inc     h
21$:
        ld      a, d
        or      a, (hl)
        ld      (hl), a
        ld      a, l
        add     a, #16
        ld      l, a
        jr      nc, 23$
        inc     h
23$:
        ld      a, e
        or      a, (hl)
        ld      (hl), a
        pop     de
22$:
        inc     de
        inc     b
        dec     c
        jr      nz, 20$
        pop     iy
        ret

shift:
        jp      (iy)
shiftsAcross:                           ; under 8
        .rept   7
        srl     h
        rr      l
        .endm
        ret
shiftsIntoRight:                        ; 8 or more: all in the right half
        .rept   7
        srl     h
        .endm
        ld      l, h
        ld      h, #0
        ret

COLOURS = 0x2000                ; as tms9918.c's
ROOM_TOP = 4
WRITE = 0x40

        .area   _DATA
making:         .ds 2
shown:          .ds 2
index:          .ds 1
tileAt:         .ds 2
tile:           .ds 16
sendCell:       .ds 1
sendCount:      .ds 1

        .area   _CODE

; void tms_makeBackground(uint8_t cell, uint8_t *tile)
; A cell's tile as the room has it: its eight lines, then their colours.
; cell in A, tile in DE.
_tms_makeBackground::
        push    de
        push    af
        ld      l, a
        ld      h, #0
        ld      bc, #_roomCells
        add     hl, bc
        ld      l, (hl)
        ld      h, #0
        ld      bc, #_tmsTileNumber
        add     hl, bc
        ld      l, (hl)
        ld      h, #0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      bc, #_tmsTiles
        add     hl, bc
        ld      bc, #16
        ldir
        pop     af
        pop     de
        ld      l, a
        ld      h, #0
        add     hl, hl
        ld      bc, #_tms_text
        add     hl, bc
        ld      c, a
        ld      a, (hl)
        inc     hl
        or      a, (hl)
        ret     z                       ; no text over it
        ld      a, c
        jp      _tms_addText

; void tms_sendTile(uint8_t cell, const uint8_t *tile, uint8_t lines)
; Sends a cell's tile, from the first to the last of the lines in the mask,
; which is not 0.
; cell in A, tile in DE, lines on the stack, which this takes off.
_tms_sendTile::
        pop     hl
        dec     sp
        pop     bc                      ; lines in B
        push    hl
        ld      (sendCell), a
        ld      l, #0
        ld      a, b
40$:
        rrca
        jr      c, 41$
        inc     l
        jr      40$                     ; L = the first
41$:
        ld      a, b
        ld      h, #8
42$:
        dec     h
        rlca
        jr      nc, 42$                 ; H = the last
        ld      a, h
        sub     a, l
        inc     a
        ld      (sendCount), a
        ld      a, l
        add     a, e
        ld      e, a
        jr      nc, 43$
        inc     d                       ; DE = the first line
43$:
        ; The room's row r = cell / 16 + ROOM_TOP is in third r / 8, where its
        ; tiles start at (r & 7) * 128, and the cell's at column * 8 after.
        ld      a, (sendCell)
        and     a, #15
        add     a, a
        add     a, a
        add     a, a
        or      a, l
        ld      l, a
        ld      a, (sendCell)
        rrca
        rrca
        rrca
        rrca
        and     a, #15
        add     a, #ROOM_TOP
        ld      c, a
        rrca
        jr      nc, 44$
        set     7, l
44$:
        ld      a, c
        and     a, #7
        srl     a
        ld      h, a
        ld      a, c
        and     a, #0xF8
        add     a, h
        ld      h, a                    ; HL = the first line among the patterns
        push    de
        push    hl
        call    sendLines
        pop     hl
        pop     de
        ld      a, h
        add     a, #>COLOURS
        ld      h, a
        ld      a, e
        add     a, #8
        ld      e, a
        jr      nc, sendLines
        inc     d

; Sends sendCount bytes from DE to HL in the chip's memory.
sendLines:
        push    de
        push    hl
        call    _machine_lockVideo
        pop     hl
        ld      c, #<tms_control
        out     (c), l
        ld      a, h
        or      a, #WRITE
        out     (c), a
        call    _machine_unlockVideo
        pop     de
        ld      a, (sendCount)
        ld      b, a
        ld      c, #<tms_data
45$:
        ld      a, (de)
        out     (c), a
        inc     de
        djnz    45$                     ; 38 cycles: the chip takes a byte at most every 29
        ret

; void tms_upload(Picture *making, Picture *shown)
; Sends the tiles of the picture made: the room again where sprites have
; left, and the rest unless they look as they did.
; making in HL, shown in DE.
_tms_upload::
        ld      (making), hl
        ld      (shown), de
        xor     a, a
        ld      (index), a
50$:
        ld      hl, (shown)
        ld      a, (index)
        cp      a, (hl)
        jr      nc, 52$
        ld      c, a
        ld      b, #0
        add     hl, bc
        inc     hl
        ld      e, (hl)                 ; its cell
        ld      bc, #PICTURE_LINES - PICTURE_CELLS
        add     hl, bc
        ld      a, (hl)
        or      a, a
        jr      z, 51$
        ld      d, a                    ; and lines
        ld      hl, (making)
        ld      bc, #PICTURE_AT
        add     hl, bc
        ld      c, e
        ld      b, #0
        add     hl, bc
        ld      a, (hl)
        or      a, a
        jr      nz, 51$
        push    de
        ld      a, e
        ld      de, #tile
        call    _tms_makeBackground
        pop     de
        ld      a, d
        push    af
        inc     sp
        ld      a, e
        ld      de, #tile
        call    _tms_sendTile
51$:
        ld      hl, #index
        inc     (hl)
        jr      50$

52$:
        xor     a, a
        ld      (index), a
53$:
        ld      hl, (making)
        ld      a, (index)
        cp      a, (hl)
        ret     nc
        ld      c, a
        ld      b, #0
        add     hl, bc
        inc     hl
        ld      e, (hl)                 ; its cell
        ld      bc, #PICTURE_LINES - PICTURE_CELLS
        add     hl, bc
        ld      d, (hl)                 ; and lines
        ld      a, (index)
        ld      l, a
        ld      h, #0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      bc, (making)
        add     hl, bc
        ld      bc, #PICTURE_TILES
        add     hl, bc
        ld      (tileAt), hl            ; and tile
        ld      hl, (shown)
        ld      bc, #PICTURE_AT
        add     hl, bc
        ld      c, e
        ld      b, #0
        add     hl, bc
        ld      a, (hl)
        or      a, a
        jr      z, 55$                  ; not shown before
        dec     a
        push    de
        ld      c, a
        ld      l, a
        ld      h, #0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      de, (shown)
        add     hl, de
        ld      de, #PICTURE_TILES
        add     hl, de
        ld      de, (tileAt)
        ld      b, #16
54$:
        ld      a, (de)
        cp      a, (hl)
        jr      nz, 56$
        inc     de
        inc     hl
        djnz    54$
        pop     de
        jr      57$                     ; as it was
56$:
        ld      hl, (shown)
        ld      b, #0
        add     hl, bc
        ld      bc, #PICTURE_LINES
        add     hl, bc
        pop     de
        ld      a, d
        or      a, (hl)                 ; and the lines it had
        ld      d, a
55$:
        ld      a, d
        or      a, a
        jr      z, 57$
        push    af
        inc     sp
        ld      a, e
        ld      de, (tileAt)
        call    _tms_sendTile
57$:
        ld      hl, #index
        inc     (hl)
        jr      53$
