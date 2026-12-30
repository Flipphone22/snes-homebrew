// What tools/crunch.c compresses: bits, the lowest of a byte first. Variables at $80 in the direct page (struct Scan's place): from, 3 bytes; to, 3 bytes at $84
#define from <0x80
#define to   <0x84
#define back   <0x92
#define STUB 0x0000dc           /* a block move in I-RAM, its banks are part of the instruction: made anew each time, as sa1/block.S does there. 5D2, where it was, reaches into sa1/texture.h: tfar */
#define firsts <0x88           /* codes.bin's table of the first tree, */
#define seconds <0x8a          /* of the second, */
#define longer <0x8c           /* and of the longer codes: in the bank of gCodes */
#define sym    <0x8e
#define many   <0x90
.section .text.unpack,"0x20000006",@progbits
// The SA-1 reads bits itself: 00230C: the next 16, the lowest one first; so many are done: 002258. It is always one behind, so that
// "and #0x3fe" is an index of words
#define CODES 0x410000          /* game/items.c, tables() */
#define WINDOW 0x00230c
#define DONE   0x002258
.macro SKIP                     // a bits
  sep #32
  sta >DONE
  rep #32
.endm
.globl unpack
unpack:
  phb
  sep #32
  lda #0x54                     // mvn
  sta >STUB
  lda #0x6b                     // rtl
  sta >STUB+3
  lda #0
  sta >DONE
  lda to+2
  sta >STUB+1
  sta >STUB+2
  pha
  plb
  rep #32
  lda from
  sta >0x002259
  sep #32
  lda from+2
  sta >0x00225b
  rep #32
  ldy to
  lda #mos16(1)
  sta back
.Lnext:
  lda >WINDOW
  and #mos16(0x3fe)
  ora firsts
  tax
  lda >CODES, x
  bmi .Lspecial
.Lbyte:
  sep #32
  sta mos16(0), y
  iny
  xba
  sta >DONE
  rep #32
  bra .Lnext
.Llong:                         // 9 bits and up to 3 more
  and #mos16(0x3fff)
  clc
  adc longer
  sta sym
  lda >WINDOW
  xba
  and #mos16(0x1c)
  lsr
  adc sym
  tax
  lda >CODES, x
  bpl .Lbyte
  bra 1f
.Lspecial:
  bit #mos16(0x4000)
  bne .Llong
1:
  sta sym
  xba
  and #mos16(15)
  SKIP
  lda sym
  and #mos16(0xff)
  bne 1f
  plb
  rtl
1:
  asl
  tax
  lda >.Llengths-2, x           // the length less 1
  sta many
  lda >.Lextra-2, x             // more bits, times 2
  beq 3f
  tax
  lda >WINDOW
  lsr
  and >.Lmasks, x
  clc
  adc many
  sta many
  txa
  lsr
  SKIP
3:
  lda >WINDOW
  and #mos16(0x3fe)
  ora seconds
  tax
  lda >CODES, x
  bpl 4f
  and #mos16(0x3fff)
  clc
  adc longer
  sta sym
  lda >WINDOW
  xba
  and #mos16(0x1c)
  lsr
  adc sym
  tax
  lda >CODES, x
4:
  sta sym
  xba
  SKIP
  lda sym
  and #mos16(0xff)
  cmp #mos16(32)
  beq .Lcopy
  asl
  tax
  lda >.Ldistances, x
  sta back
  lda >.Ldextra, x              // times 2
  beq .Lcopy
  tax
  lda >WINDOW
  lsr
  and >.Lmasks, x
  clc
  adc back
  sta back
  txa
  lsr
  SKIP
.Lcopy:
  tya
  sec
  sbc back
  tax
  lda many
  jsl STUB
  brl .Lnext
.Llengths:
  .short 2,3,4,5,6,7,8,9,10,12,14,16,18,22,26,30,34,42,50,58,66,82,98,114,130,162,194,226,257
.Lextra:
  .short 0,0,0,0,0,0,0,0,2,2,2,2,4,4,4,4,6,6,6,6,8,8,8,8,10,10,10,10,0
.Lmasks:
  .short 0,1,3,7,15,31,63,127,255,511,1023,2047,4095,8191,16383
.Ldistances:
  .short 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577,32769,49153
.Ldextra:
  .short 0,0,0,0,2,2,4,4,6,6,8,8,10,10,12,12,14,14,16,16,18,18,20,20,22,22,24,24,26,26,28,28

// A texture: n x n texels, two in a byte from from on, their colours at to, to bank 42 as sa1/texture.h reads them: four times; from place
// on, step further for each, down for each line
#define place <0x88
#define texn  <0x8a
#define tstep <0x8c
#define tdown <0x8e
#define rows  <0x90
#define cols  <0x92
.section .text.texture_words,"0x20000006",@progbits
.globl texture_words_go
texture_words_go:
  lda texn
  sta rows
  ldy #mos16(0)
1:
  ldx place
  lda texn
  lsr
  sta cols
2:
  lda [0x80], y
  phy
  pha
  and #mos16(15)
  tay
  lda [0x84], y
  sep #32
  sta >0x420000, x
  sta >0x420100, x
  sta >0x428000, x
  sta >0x428100, x
  rep #32
  txa
  clc
  adc tstep
  tax
  pla
  lsr
  lsr
  lsr
  lsr
  and #mos16(15)
  tay
  lda [0x84], y
  sep #32
  sta >0x420000, x
  sta >0x420100, x
  sta >0x428000, x
  sta >0x428100, x
  rep #32
  txa
  clc
  adc tstep
  tax
  ply
  iny
  dec cols
  bne 2b
  lda place
  clc
  adc tdown
  sta place
  dec rows
  bne 1b
  rtl
