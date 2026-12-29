; Sprites other than Madeline, added to the bitmap and taken away again (see
; showPicture in c64.c), which the compiler makes several times as slow.
;
; In the bitmap, a cell's eight lines are one after the other, and the cell
; to its right is the next eight bytes. Each cell a sprite is drawn in goes
; on a list, once, and is put back whole from c64Background.

SPRITE_SNOW_SMALL = 130         ; as in common.h
SPRITE_SNOW_BIG = 131
.ifdef OLD_SITE
SPRITE_COUNT = 144
.else
SPRITE_COUNT = 135
.endif
NO_INDEX    = 0xFF
ROOM_SIZE   = 128
COLUMNS     = 16
ROOM_BITMAP = 0xE000 + 4 * 320 + 12 * 8
ROOM_COLOURS = 0xC000 + 4 * 40 + 12
SCREEN_ROW  = 320               ; from a cell of the bitmap to the one below
CPU_PORT    = 0x01
ALL_RAM     = 0x35              ; but for the chips at 0xD000
NO_CHIPS    = 0x34              ; to read the sprites' graphics, which are under them

; Where each row of cells of the room is, in the bitmap and in the colours.
        .section .rodata.c64RoomRows, "a"
bitmapLow:
        .irp row, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
        .byte   <(ROOM_BITMAP + \row * SCREEN_ROW)
        .endr
bitmapHigh:
        .irp row, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
        .byte   >(ROOM_BITMAP + \row * SCREEN_ROW)
        .endr
coloursLow:
        .irp row, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
        .byte   <(ROOM_COLOURS + \row * 40)
        .endr
coloursHigh:
        .irp row, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
        .byte   >(ROOM_COLOURS + \row * 40)
        .endr
pixel:                          ; each of a byte's, from the left
        .byte   0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01

        .section .bss.c64Drawn, "aw", @nobits
drawnCount:
        .byte   0
drawnCells:                     ; at most four for each sprite
        .zero   4 * 48
drawnFlags:                     ; 1 for each cell on the list
        .zero   256

; ---------------------------------------------------------------- erasing

; void c64_eraseSprites(void)
        .section .text.c64_eraseSprites, "ax"
        .global c64_eraseSprites
c64_eraseSprites:
        ldx     drawnCount
        beq     4f
1:
        lda     drawnCells - 1, x
        sta     __rc6                   ; the cell
        tay
        lda     #0
        sta     drawnFlags, y
        tya
        jsr     cellPlaces
        lda     __rc6                   ; c64Background + cell * 8
        sta     __rc4
        lda     #0
        asl     __rc4
        rol
        asl     __rc4
        rol
        asl     __rc4
        rol
        adc     #>c64Background         ; the carry is clear
        sta     __rc5
        lda     __rc4
        clc
        adc     #<c64Background
        sta     __rc4
        bcc     2f
        inc     __rc5
2:
        ldy     #7
3:
        lda     (__rc4), y
        sta     (__rc2), y
        dey
        bpl     3b
        ldy     __rc6
        lda     c64CellColours, y
        ldy     #0
        sta     (__rc8), y
        dex
        bne     1b
        stx     drawnCount
4:
        rts

; Puts where the cell in A is in the bitmap in __rc2 and __rc3, and in the
; colours in __rc8 and __rc9. Keeps X.
cellPlaces:
        pha
        and     #COLUMNS - 1
        sta     __rc19                  ; the column
        pla
        lsr
        lsr
        lsr
        lsr
        tay                             ; the row
        lda     __rc19
        asl
        asl
        asl
        clc
        adc     bitmapLow, y
        sta     __rc2
        lda     bitmapHigh, y
        adc     #0
        sta     __rc3
        lda     __rc19
        clc
        adc     coloursLow, y
        sta     __rc8
        lda     coloursHigh, y
        adc     #0
        sta     __rc9
        rts

; ---------------------------------------------------------------- drawing

; Puts the cell in A on the list, and gives it the colour in __rc16 if it
; is empty. Keeps X and __rc2 to __rc5.
drawnIn:
        tay
        lda     drawnFlags, y
        bne     2f
        lda     #1
        sta     drawnFlags, y
        tya
        ldy     drawnCount
        sta     drawnCells, y
        inc     drawnCount
        tay
        lda     c64CellColours, y
        bne     2f                      ; not empty
        tya
        pha
        lda     __rc2
        pha
        lda     __rc3
        pha
        tya
        jsr     cellPlaces
        lda     __rc16
        ldy     #0
        sta     (__rc8), y
        pla
        sta     __rc3
        pla
        sta     __rc2
        pla
2:
        rts

; void c64_drawSprites(const Sprite *sprites, uint8_t count)
; sprites in __rc2 and __rc3, count in A; each is four bytes, as Sprite in
; c64.c: the sprite, x, y and the way round.
        .section .text.c64_drawSprites, "ax"
        .global c64_drawSprites
c64_drawSprites:
        cmp     #0
        bne     1f
        rts
1:
        sta     __rc10                  ; sprites left
        lda     __rc2
        sta     __rc12
        lda     __rc3
        sta     __rc13
        php
        sei
        lda     #NO_CHIPS
        sta     CPU_PORT
sprite:
        ldy     #0
        lda     (__rc12), y
        tax
        ldy     #3
        lda     (__rc12), y
        and     #1
        beq     2f
        lda     c64SpriteIndex + SPRITE_COUNT, x
        cmp     #NO_INDEX
        bne     3f
2:
        lda     c64SpriteIndex, x
        cmp     #NO_INDEX
        bne     3f
        jmp     nextSprite
3:
        tax                             ; the picture
        lda     c64SpriteColours, x
        asl
        asl
        asl
        asl
        sta     __rc16                  ; its colour, for the set pixels
        ldy     #0
        lda     (__rc12), y
        cmp     #SPRITE_SNOW_SMALL
        bne     1f
        jmp     snow
1:
        cmp     #SPRITE_SNOW_BIG
        bne     shape
        ldy     #1                      ; the big one, unless it is in two cells
        lda     (__rc12), y
        and     #7
        cmp     #7
        beq     shape
        iny
        lda     (__rc12), y
        and     #7
        cmp     #7
        beq     shape
        jmp     snow
shape:
        txa                             ; c64SpriteShapes + picture * 32 + (x & 7) * 4
        sta     __rc4
        lda     #0
        ldy     #5
4:
        asl     __rc4
        rol
        dey
        bne     4b
        sta     __rc5
        ldy     #1
        lda     (__rc12), y
        and     #7
        asl
        asl
        ora     __rc4
        clc
        adc     #<c64SpriteShapes
        sta     __rc4
        lda     __rc5
        adc     #>c64SpriteShapes
        sta     __rc5
        ldy     #0                      ; in = c64Sprites + the offset
        lda     (__rc4), y
        clc
        adc     #<c64Sprites
        sta     __rc6
        iny
        lda     (__rc4), y
        adc     #>c64Sprites
        sta     __rc7
        iny
        lda     (__rc4), y
        tax
        and     #15
        sta     __rc11                  ; lines
        txa
        lsr
        lsr
        lsr
        lsr
        ldy     #2
        clc
        adc     (__rc12), y
        sta     __rc14                  ; the first line
        ldy     #3
        lda     (__rc4), y
        tax
        and     #15
        sta     __rc15                  ; width
        txa
        lsr
        lsr
        lsr
        lsr
        sta     __rc17
        ldy     #1
        lda     (__rc12), y
        lsr
        lsr
        lsr
        clc
        adc     __rc17
        and     #31
        sta     __rc17                  ; the first column

        lda     __rc14                  ; lines outside the room are left out
        cmp     #0xF0
        bcc     6f
5:
        dec     __rc11                  ; above it
        bne     51f
        jmp     nextSprite
51:
        inc     __rc6
        bne     52f
        inc     __rc7
52:
        inc     __rc14
        bmi     5b
        jmp     7f
6:
        cmp     #ROOM_SIZE
        bcc     61f
        jmp     nextSprite
61:
        clc
        adc     __rc11
        cmp     #ROOM_SIZE + 1
        bcc     7f
        lda     #ROOM_SIZE
        sec
        sbc     __rc14
        sta     __rc11
7:
        lda     __rc17                  ; and columns
        cmp     #31
        bne     8f
        lda     __rc15                  ; left of it
        cmp     #2
        bcs     71f
        jmp     nextSprite
71:
        lda     #1
        sta     __rc15
        ldy     #2
        lda     (__rc4), y
        and     #15
        jsr     moveIn
        lda     #0
        sta     __rc17
        beq     9f
8:
        cmp     #COLUMNS
        bcc     81f
        jmp     nextSprite
81:
        clc
        adc     __rc15
        cmp     #COLUMNS + 1
        bcc     9f
        lda     #1
        sta     __rc15

9:
        lda     __rc14                  ; the first cell
        and     #0xF8
        asl
        ora     __rc17
        pha
        jsr     cellPlaces              ; out in __rc2 and __rc3
        ldy     #2
        lda     (__rc4), y
        and     #15
        sta     __rc19                  ; from one column of the data to the next
        lda     __rc11
        sta     __rc18                  ; lines
        lda     __rc14
        and     #7
        sta     __rc8                   ; the line in the cell
        clc
        adc     __rc11
        sta     __rc14                  ; and the one after the last
        jsr     column
        lda     __rc15
        cmp     #2
        bcc     1f
        lda     __rc19
        jsr     moveIn
        lda     __rc2
        clc
        adc     #8
        sta     __rc2
        bcc     2f
        inc     __rc3
2:
        jsr     column
1:
        pla                             ; the cells it is in
        sta     __rc17
        jsr     drawnIn
        lda     __rc15
        cmp     #2
        bcc     1f
        ldx     __rc17
        inx
        txa
        jsr     drawnIn
1:
        lda     __rc14
        cmp     #9
        bcc     nextSprite
        lda     __rc17
        clc
        adc     #COLUMNS
        sta     __rc17
        jsr     drawnIn
        lda     __rc15
        cmp     #2
        bcc     nextSprite
        ldx     __rc17
        inx
        txa
        jsr     drawnIn

nextSprite:
        lda     __rc12
        clc
        adc     #4
        sta     __rc12
        bcc     1f
        inc     __rc13
1:
        dec     __rc10
        beq     2f
        jmp     sprite
2:
        lda     #ALL_RAM
        sta     CPU_PORT
        plp
        rts

; Snow, a pixel or two by two, which is most of the sprites, drawn more quickly.
snow:
        ldy     #2
        lda     (__rc12), y
        bmi     nextSprite              ; outside the room
        sta     __rc14
        ldy     #1
        lda     (__rc12), y
        bmi     nextSprite
        tax
        lsr
        lsr
        lsr
        sta     __rc17                  ; the column
        txa
        and     #7
        tax
        lda     pixel, x
        sta     __rc18
        ldy     #0
        lda     (__rc12), y
        cmp     #SPRITE_SNOW_BIG
        bne     1f
        lda     __rc18
        lsr
        ora     __rc18
        sta     __rc18
1:
        lda     __rc14
        and     #0xF8
        asl
        ora     __rc17
        pha
        jsr     cellPlaces
        lda     __rc14
        and     #7
        tay
        lda     __rc18
        ora     (__rc2), y
        sta     (__rc2), y
        ldy     #0
        lda     (__rc12), y
        cmp     #SPRITE_SNOW_BIG
        bne     2f
        lda     __rc14
        and     #7
        tay
        iny
        lda     __rc18
        ora     (__rc2), y
        sta     (__rc2), y
2:
        pla
        jsr     drawnIn
        jmp     nextSprite

; Moves the sprite's data at __rc6 and __rc7 on by A bytes.
moveIn:
        clc
        adc     __rc6
        sta     __rc6
        bcc     1f
        inc     __rc7
1:
        rts

; Adds a column of the sprite to the bitmap: its lines at __rc6 and __rc7,
; __rc18 of them, from line __rc8 of the cell at __rc2 and __rc3 on, and
; into the cell below if they go past it. Keeps __rc2, __rc3, __rc6 and __rc7.
column:
        lda     __rc2
        pha
        lda     __rc3
        pha
        lda     __rc6                   ; so that the same line of both is at y
        sec
        sbc     __rc8
        sta     __rc4
        lda     __rc7
        sbc     #0
        sta     __rc5
        lda     __rc8
        clc
        adc     __rc18
        sta     __rc9                   ; the line after the last
        ldy     __rc8
        cmp     #9
        bcc     3f
1:
        lda     (__rc4), y
        ora     (__rc2), y
        sta     (__rc2), y
        iny
        cpy     #8
        bne     1b
        lda     __rc2                   ; then the cell below
        clc
        adc     #<SCREEN_ROW
        sta     __rc2
        lda     __rc3
        adc     #>SCREEN_ROW
        sta     __rc3
        lda     __rc4
        clc
        adc     #8
        sta     __rc4
        bcc     2f
        inc     __rc5
2:
        lda     __rc9
        sec
        sbc     #8
        sta     __rc9
        ldy     #0
3:
        lda     (__rc4), y
        ora     (__rc2), y
        sta     (__rc2), y
        iny
        cpy     __rc9
        bne     3b
        pla
        sta     __rc3
        pla
        sta     __rc2
        rts
