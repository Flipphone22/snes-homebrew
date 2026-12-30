; Temporary loader at $0100. No calls or stack use; IPL SP=$EF is above it.
; Song images occupy $0200..$FFDD and cannot overwrite the receiver.
.MEMORYMAP
 DEFAULTSLOT 0
 SLOTSIZE $10000
 SLOT 0 $0000
.ENDME
.ROMBANKMAP
 BANKSTOTAL 1
 BANKSIZE $10000
 BANKS 1
.ENDRO
.DEFINE P0 $F4
.DEFINE P1 $F5
.DEFINE P2 $F6
.DEFINE P3 $F7
.DEFINE address $E0
.DEFINE remaining $E2
.DEFINE token $E4
.DEFINE limit $E5
.BANK 0 SLOT 0
.ORG $0100
.SECTION "SONG_RECEIVER" FORCE
SongReceiver:
 mov token, #0
 mov P1, #0
ReceiverCommand:
 mov a, P1
 cmp a, token
 beq ReceiverCommand
 mov token, a
 mov a, P0
 cmp a, #2
 beq ReceiverPointer
 cmp a, #3
 beq ReceiverExecute
 mov remaining, P2
 mov remaining+1, P3
 cmp a, #1
 beq ReceiverFillWait
 jmp !ReceiverLiteralBlock
ReceiverLiteralWait:
 mov a, P1
 cmp a, token
 beq ReceiverLiteralWait
 mov token, a
 mov a, P0
 mov [address]+y, a
 dec remaining
 beq ReceiverLiteralDone
 inc y
 mov a, P2
 mov [address]+y, a
 mov y, #0
ReceiverLiteralDone:
 mov P1, token
 bra ReceiverCommand
ReceiverPointer:
 mov address, P2
 mov address+1, P3
 mov P1, token
 bra ReceiverCommand
ReceiverFillWait:
 mov P1, token
ReceiverFillToken:
 mov a, P1
 cmp a, token
 beq ReceiverFillToken
 mov token, a
 mov y, #0
 mov a, P0
ReceiverFill:
 mov x, remaining+1
 beq ReceiverFillTail
ReceiverFillPage:
 mov [address]+y, a
 inc y
 bne ReceiverFillPage
 inc address+1
 dec x
 bne ReceiverFillPage
ReceiverFillTail:
 mov x, remaining
 beq ReceiverFillDone
ReceiverFillByte:
 mov [address]+y, a
 inc y
 dec x
 bne ReceiverFillByte
ReceiverFillDone:
 mov P1, token
 bra ReceiverCommand
ReceiverExecute:
 mov P0, #0
 mov P1, token
ReceiverRelease:
 mov a, P0
 cmp a, #4
 bne ReceiverRelease
 jmp !$0400
; Full252-byte blocks need no per-byte pointer/length updates. Each incoming
; triple is still acknowledged only after its bytes have reached SPC RAM.
; A shorter block rounds down to a whole triple; the scalar path handles
; only the exact final one/two bytes. Y never wraps, even when the
; unaligned base crosses a page; [address]+Y adds the complete16-bit address.
ReceiverLiteralBlock:
 mov a, remaining+1
 bne ReceiverLiteralMax
 mov x, #3
 mov y, #0
 mov a, remaining
 div ya, x
 mov limit, y
 mov a, remaining
 setc
 sbc a, limit
 mov limit, a
 bne ReceiverLiteralFull
 mov y, #0
 mov P1, token
 jmp !ReceiverLiteralWait
ReceiverLiteralMax:
 mov limit, #252
ReceiverLiteralFull:
 mov y, #0
 mov x, token
 mov P1, x
ReceiverLiteralTriple:
 cmp x, P1
 beq ReceiverLiteralTriple
 mov x, P1
 mov a, P0
 mov [address]+y, a
 inc y
 mov a, P2
 mov [address]+y, a
 inc y
 mov a, P3
 mov [address]+y, a
 inc y
 mov P1, x
 cmp y, limit
 bne ReceiverLiteralTriple
 mov token, x
 mov a, limit
 mov y, #0
 addw ya, address
 movw address, ya
 mov y, #0
 mov a, remaining
 setc
 sbc a, limit
 mov remaining, a
 bcs +
 dec remaining+1
+:
 or a, remaining+1
 bne ReceiverLiteralBlock
 jmp !ReceiverCommand
SongReceiverEnd:
.ENDS
