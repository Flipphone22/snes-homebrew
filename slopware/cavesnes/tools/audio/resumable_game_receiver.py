"""Receive game BRR packets from the CPU's scanline stream.

The CPU does not hand over bytes itself: HDMA writes the ports once a scanline
(audio/game/scanline_stream.inc). Port1 numbers the units, the other three
carry data. The receiver says on port1 when it is waiting, and takes a run of
units only if it saw every one of them.
"""

RECEIVER_SIZE = 209


def adapt(source, transfer, release):
    # The legacy streaming code is excluded in the game. Its pointer is free;
    # keep the receiver flag there rather than taking sample or echo RAM.
    old = 'Streaming_Init:\n    mov stream_size, #0\n'
    assert source.count(old) == 1
    source = source.replace(old, old + '    mov stream_write, #0 ; game packet active\n', 1)
    old = 'ProcessComms:\n'
    assert source.count(old) == 1
    source = source.replace(old, old + '''    mov a, stream_write
    beq +
    cmp a, #2
    bne GameReceiveMainPiece
    jmp !GameReceiveFinalize
GameReceiveMainPiece:
    jmp !GameReceivePiece
+:
''', 1)
    old = '    call !GameTickFX\n    mov a, !ForkPendingTicks\n'
    assert release.count(old) == 1
    release = release.replace(old, '''    call !GameTickFX
    bbc stream_write.0, GameReceiveBoundaryReady
    push y
    call !GameReceiveOne
    pop y
GameReceiveBoundaryReady:
    mov a, stream_write
    bne GameYieldDone ; input ports hold packet data, never a new command
    mov a, !ForkPendingTicks
''', 1)

    begin = transfer.index('HarnessBRRTransfer:\n')
    end = transfer.index('HarnessPublishPattern:\n', begin)
    receiver = '''HarnessBRRTransfer:
 mov a, SPC_PORT3
 mov !GameFXPatchFlag, a
HarnessBRRTransferBegin:
 mov a, SPC_PORT2
HarnessBRRTransferCount:
 dec a
 cmp a, #84
 bcc +
 jmp !HarnessBadBurst
+:
 mov stream_write, #1
 jmp !CommandRet
HarnessBadBurst:
 or STATUS, #$10
 jmp !CommandRet
; One run of at most 43 units. Tokens are below $80 here: port1 shows the last
; one taken, with bit 7 while the receiver waits for a run. Every wait is
; bounded, the first one to 37 lines: a run that is missed or cut short changes
; nothing, and the CPU sends it again.
GameReceivePiece:
 mov a, xfer_address
 mov y, xfer_address+1
 mov !GameReceiveStore0+1, a
 mov !GameReceiveStore0+2, y
 mov !GameReceiveStore1+1, a
 mov !GameReceiveStore1+2, y
 mov a, comms_v
 or a, #$80
 mov SPC_PORT1, a
 mov y, #220
GameStreamWait:
 mov a, SPC_PORT1
 bmi GameStreamOffer
 dbnz y, GameStreamWait
 bra GameStreamAgain
; $80 and the place of port0's bytes. The first unit comes at least a line later.
; Place 0 means a run of one byte: port3's then goes where port0's covers it.
GameStreamOffer:
 mov a, SPC_PORT1
 and a, #$7F
 bne GameStreamPlace
 dec !GameReceiveStore1+1
 mov a, !GameReceiveStore1+1
 cmp a, #$FF
 bne +
 dec !GameReceiveStore1+2
+:
 mov a, #0
GameStreamPlace:
 clrc
 adc a, xfer_address
 mov !GameReceiveStore2+1, a
 mov a, #0
 mov x, a
 mov y, a
 adc a, xfer_address+1
 mov !GameReceiveStore2+2, a
 mov stream_write+1, #20
GameStreamFirst:
 cmp x, SPC_PORT1
 beq GameStreamUnit
 dbnz stream_write+1, GameStreamFirst
 bra GameStreamAgain
; At most 59 of a scanline's 65 cycles. The unit number is written last. It must
; still be there after the data was read: a receiver that comes back from its
; other work in the middle of the first unit would mix it with the second.
GameStreamUnit:
 mov a, SPC_PORT2
GameReceiveStore0:
 mov !$8000+y, a
 inc y
 mov a, SPC_PORT3
GameReceiveStore1:
 mov !$8000+y, a
 inc y
 mov a, SPC_PORT0
GameReceiveStore2:
 mov !$8000+x, a
 cmp x, SPC_PORT1
 bne GameStreamAgain
 inc x
 mov stream_write+1, #8
GameStreamNext:
 mov a, SPC_PORT1
 bmi GameStreamEnd
 cmp x, SPC_PORT1
 beq GameStreamUnit
 dbnz stream_write+1, GameStreamNext
GameStreamAgain:
 mov SPC_PORT1, comms_v
 ret
; The closing number: $80, $40 if the packet is complete, and the units sent.
; Read again, now that it stands still. The CPU's next token follows it.
GameStreamEnd:
 mov a, SPC_PORT1
 mov stream_a, a
 mov a, x
 eor a, stream_a
 and a, #$3F
 bne GameStreamAgain
GameStreamToken: ; at most a line away, which the last unit's count covers
 mov a, SPC_PORT1
 bpl GameStreamTaken
 dbnz stream_write+1, GameStreamToken
 bra GameStreamAgain
GameStreamTaken:
 mov comms_v, SPC_PORT1
 mov a, x
 clrc
 adc a, !GameReceiveStore2+1
 mov xfer_address, a
 mov a, #0
 adc a, !GameReceiveStore2+2
 mov xfer_address+1, a
 bbc stream_a.6, GameStreamAgain
GameReceiveFinalize:
 mov stream_write, #0
 call !GamePatchBRR
 jmp !CommandRet
; For the burst receiver: Y more bytes are stored.
GameReceiveYield:
 mov a, y
 clrc
 adc a, xfer_address
 mov xfer_address, a
 bcc +
 inc xfer_address+1
+:
 ret
; Completed-channel checkpoint. Runs are taken by the outer loop only.
GameReceiveOne:
 ret
; Keep the code behind the receiver where the stored songs have it.
GameReceiverEnd:
.DSB RECEIVER_SIZE-(GameReceiverEnd-HarnessBRRTransfer), 0
'''
    receiver = receiver.replace('RECEIVER_SIZE', str(RECEIVER_SIZE))
    return source, transfer[:begin] + receiver + transfer[end:], release
