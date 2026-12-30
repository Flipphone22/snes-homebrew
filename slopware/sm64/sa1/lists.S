// unfold(), pick() of game/render.c: a list from its differences to another. The format: tools/lists.c
#include "rommap.h"
// Variables at $80 in the direct page (struct Scan's place), set by game/render.c, struct Unfold
#define ptr   0x80      /* 3 bytes: the next bits */
#define bits  <0x84     /* what is left of a word, a 1 and zeros */
#define endx  <0x86     /* where the other list ends */
#define endy  <0x88     /* where this one will */
#define from  <0x8a     /* where the other one starts */
#define width <0x8c     /* of a place in it */
#define acc   <0x8e
#define tmp   <0x90
#define cnt   <0x92
#define six0  <0x94
#define wpow  <0x96     /* 1 << width, and that - 1 */
#define wmask <0x98
#define MA >0x002251
#define MB >0x002253
#define P0 >0x002306
#define PH >0x002308
.section .mos.dbr.bss.lists,"aw",@nobits
.globl list_ids, list_sixths, list_draw
        .zero 2                 // before the first
list_ids:    .zero 3072         // two lists, 2 * polygon
        .zero 2
list_sixths: .zero 3072
list_draw:   .zero 1536
#define ids list_ids
#define six list_sixths

.section .text.unfold_one,"0x20000006",@progbits
.globl unfold_one
.Lrefill:                       // the first bit of the next word to carry
  lda [ptr]
  inc <ptr
  inc <ptr
  bne 1f
  inc <ptr+2
1:
  sec
  rol
  sta bits
  rts
.macro BIT                      // to carry; A goes when a word is empty
  asl bits
  bne .Lok\@
  jsr .Lrefill
.Lok\@:
.endm
.Ltake:                         // A bits to A
  sta cnt
  stz acc
1:
  BIT
  rol acc
  dec cnt
  bne 1b
  lda acc
  rts
.macro TAKE n                   // the same, all at once: the multiplier shifts them out. Nothing left then, not even the 1: not all were there
  lda #mos16(1<<\n)
  sta MA
  lda bits
  sta MB
  nop
  nop
  lda P0
  beq 8f
  sta bits
  lda PH
  and #mos16((1<<\n)-1)
  bra 9f
8:
  lda #mos16(\n)
  jsr .Ltake
9:
.endm
.Lbits:                          // tools/lists.c, cbits, cbase
  .short 1, 1, 2, 3
.Lbase:
  .short 0, 2, 4, 8
.Lbits2:
  .short 1, 2, 3
.Lbase2:
  .short 1025, 1027, 1031
.Lother6:                       // six0 changed: the first table; X stays
  phx
  ldx #mos16(0)
1:
  BIT
  bcc 2f
  inx
  inx
  cpx #mos16(8)
  bne 1b
.Lall:
  TAKE 6                        // themselves
  sta six0
  plx
  rts
2:
  lda >.Lbits, x
  jsr .Ltake
  clc
  adc >.Lbase, x
  bra .Llook
.Lafter6:                       // the second table, not 0
  phx
  ldx #mos16(0)
1:
  BIT
  bcc 2f
  inx
  inx
  cpx #mos16(6)
  bne 1b
  bra .Lall
2:
  lda >.Lbits2, x
  jsr .Ltake
  clc
  adc >.Lbase2, x
.Llook:
  sta acc
  lda six0
  asl
  asl
  asl
  asl
  adc acc
  tax
  lda >ROM_SIXTHS, x
  and #mos16(0xff)
  sta six0
  plx
  rts

unfold_one:                     // X: from; Y: to
  phb
  pea 0x4040
  plb
  plb
  ldx from
  ldy tmp
  lda #mos16(-2)                // before the first: number -1, nothing
  sta mos16(ids-2), y
  lda #mos16(0)
  sta mos16(six-2), y
  lda #mos16(0x8000)            // empty
  sta bits
  phx
  lda #mos16(1)
  ldx width
  beq 2f
1:
  asl
  dex
  bne 1b
2:
  plx
  sta wpow
  dec
  sta wmask
  jmp .Laftermoved              // which bits say what depends on what was before: tools/lists.c, opcode
.macro MORE                     // is there more of this list, and of the other
  cpy endy
  bcc 6f
  jmp .Ldone
6:
.endm
.macro REST
  cpx endx
  bcc 6f
  jmp .Ltail
6:
.endm
.Lsame:
  lda mos16(ids), x
  sta mos16(ids), y
  lda mos16(six), x
  sta mos16(six), y
  inx
  inx
  iny
  iny
.Laftersame:
  MORE
  REST
  BIT
  bcs .Lsame
  BIT
  bcc 5f
  BIT
  bcs .Lother
  jmp .Lgone
5:
  BIT
  bcc 5f
  jmp .Lnew
5:
  jmp .Lelse
.Lother:
  lda mos16(ids), x
  sta mos16(ids), y
  lda mos16(six), x
  sta six0
  jsr .Lother6
  lda six0
  sta mos16(six), y
  inx
  inx
  iny
  iny
  MORE
  REST
  BIT
  bcc 5f
  BIT
  bcc .Lother
  jmp .Lsame
5:
  BIT
  bcs .Lgone
  BIT
  bcc 5f
  jmp .Lnew
5:
  jmp .Lelse
.Lgone:
  inx
  inx
  REST
  BIT
  bcs .Lgone
  BIT
  bcc 5f
  jmp .Lsame
5:
  jmp .Lother
.Ltail:
  BIT
  bcc .Lelse
  jmp .Lnew
.Lelse:
  lda width                     // from elsewhere
  beq 1f
  lda wpow
  sta MA
  lda bits
  sta MB
  nop
  nop
  lda P0
  beq 2f
  sta bits
  lda PH
  and wmask
  bra 1f
2:
  lda width
  jsr .Ltake
1:
  asl
  adc from
  phx
  tax
  lda mos16(ids), x
  sta mos16(ids), y
  lda mos16(six), x
  sta six0
  plx
  BIT
  bcc 1f
  jsr .Lafter6
1:
  lda six0
  sta mos16(six), y
  iny
  iny
.Laftermoved:
  MORE
  REST
  BIT
  bcc 5f
  BIT
  bcc .Lelse
  jmp .Lsame
5:
  BIT
  bcc 5f
  jmp .Lnew
5:
  BIT
  bcs 5f
  jmp .Lgone
5:
  jmp .Lother
.Ldone:
  plb
  rtl
.Lnew:
  BIT
  bcs 1f
  TAKE 3
  inc
  bra 3f
1:
  BIT
  bcs 1f
  TAKE 5
  clc
  adc #mos16(9)
  bra 3f
1:
  BIT
  bcs 1f
  TAKE 8
  clc
  adc #mos16(41)
3:
  asl
  adc mos16(ids-2), y
  bra 4f
1:
  TAKE 12
  asl
4:
  sta mos16(ids), y
  lda mos16(six-2), y
  sta six0
  BIT
  bcc 1f
  jsr .Lafter6
1:
  lda six0
  sta mos16(six), y
  iny
  iny
  MORE
  REST
  BIT
  bcc 5f
  jmp .Lnew
5:
  BIT
  bcc 5f
  jmp .Lsame
5:
  BIT
  bcc 5f
  jmp .Lother
5:
  BIT
  bcc 5f
  jmp .Lgone
5:
  jmp .Lelse

.section .text.pick_list,"0x20000006",@progbits
.globl pick_list
pick_list:                         // from: the list, endx: its end, tmp: the sixth's bit; to list_draw
  phb
  pea 0x4040
  plb
  plb
  ldx from
  ldy #mos16(0)
  bra 2f
1:
  lda mos16(six), x
  and tmp
  beq 3f
  lda mos16(ids), x
  sta mos16(list_draw), y
  iny
  iny
3:
  inx
  inx
2:
  cpx endx
  bcc 1b
  lda #mos16(0xffff)
  sta mos16(list_draw), y
  plb
  rtl
