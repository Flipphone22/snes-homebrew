"""Exact bounded BRR zero fills in the disabled echo page of bus songs."""


def adapt(source):
    # Give ProcessComms the first turn after a tracker tick: a waiting burst
    # offer is then answered before the port and SFX housekeeping.
    old='\tSPROC2\n\tcall !ProcessComms\n\tSPROC\n\tcall !ProcessFade\n\tSPROC\n\tcall !Module_Update\n'
    assert source.count(old)==1
    source=source.replace(old,'\tSPROC2\n\tcall !Module_Update\n\tSPROC\n\tcall !ProcessComms\n\tSPROC\n\tcall !ProcessFade\n',1)
    # While a burst packet is open (stream_write 7) the per-channel
    # checkpoint inside a tracker tick reaches GameZeroFillCheckpoint below
    # (bit 0 and bit 1 are set), which takes one waiting burst offer. Ticks
    # last 40 to 200 lines; an offer that arrived during one used to wait for
    # the main loop, and a quarter of the CPU's offers timed out (S2 trace).
    # Command7 already reports unsupported in the game. Share its reject
    # handler instead of retaining the old discarded FX argument setup.
    old='CMD_FX:\n;********************************************************\n\tmovw\tya, SPC_PORT2\n\tmovw\tm0, ya\n\tmov\tSPC_PORT1, comms_v\n\tjmp !SFX_Play\n'
    assert source.count(old)==1
    source=source.replace(old,'',1).replace('.DW CMD_FX','.DW GameRejectCommand')
    old='GameClearEcho:\n'
    assert source.count(old)==1
    source=source.replace(old,old+'''    mov a, !MODULE+MOD_EDL
    bne GameClearEchoFull
    jmp !GameZeroEchoClear
GameClearEchoFull:
''',1)
    old='''    cmp a, #2
    bne GameReceiveMainPiece
    jmp !GameReceiveFinalize
GameReceiveMainPiece:
    jmp !GameReceivePiece
'''
    assert source.count(old)==1
    source=source.replace(old,'''    lsr a
    bcc GameReceiveFinalDispatch
    bne GameReceiveFillDispatch
    jmp !GameReceivePiece
GameReceiveFinalDispatch:
    jmp !GameReceiveFinalize
GameReceiveFillDispatch:
    jmp !GameZeroFillPiece
''',1)
    old='GameReceiveOne:\n'
    assert source.count(old)==1
    # stream_write 3 (zero fill) and 7 (burst) both have bit1 set; raw is 1.
    source=source.replace(old,old+''' bbc stream_write.1, GameReceiveRawCheckpoint
 jmp !GameZeroFillCheckpoint
GameReceiveRawCheckpoint:
''',1)
    old='    cmp a, #28\n'
    assert source.count(old)==1
    source=source.replace(old,'    cmp a, #29\n',1)
    old='GameReservePiano, GameStopMusic\n'
    assert source.count(old)==1
    source=source.replace(old,'GameReservePiano, GameStopMusic, GameZeroFillGuard\n',1)
    program='''.ORG $FE04
.SECTION "GAME_ZERO_FILL" FORCE
GameZeroFill:
 mov a, SPC_PORT3
 bne GameBurstBegin
 mov a, SPC_PORT2
 dec a
 cmp a, #84
 bcc +
 jmp !GameRejectCommand
+:
 inc a
 mov stream_a, a
 mov stream_write, #3
 ret ; ACK only when the complete bounded fill has finished
GameBurstBegin:
 mov stream_write, #7
 jmp !CommandRet
GameZeroFillPiece:
 cmp stream_write, #7
 beq GameBurstPiece
 mov m0, #27
 bra GameZeroFillRun
GameZeroFillCheckpoint:
 cmp stream_write, #7
 bne GameZeroFillCheckpointRun
 ; A completed channel boundary inside a tracker tick (GameTickPreserved:
 ; tracker scratch dead, A/PSW/Y saved there). Take one burst if the CPU
 ; offers one; no chain, since ForkPendingTicks is nonzero during a tick.
 push x
 call !GameBurstPiece
 pop x
 ret
GameZeroFillCheckpointRun:
 mov m0, #2
GameZeroFillRun:
 mov y, #0
GameZeroFillBlock:
 mov a, #$C0
 mov [xfer_address]+y, a
 inc y
 mov a, #0
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 mov [xfer_address]+y, a
 inc y
 dec stream_a
 beq GameZeroFillDone
 dbnz m0, GameZeroFillBlock
 jmp !GameReceiveYield
GameZeroFillDone:
 mov stream_write, #0
 call !GameReceiveYield
 jmp !CommandRet
; Burst receiver: a lead triple plus k four-byte units per token (k = 0..24).
; The CPU offers a token with the lead triple on ports 0/2/3. The receiver
; echoes it and proceeds only if the CPU then answers (token^$80)+k, which
; proves it is inside its uninterruptible sender; k = 31 closes the packet.
; From there the receiver free-runs: it acknowledges each unit after
; latching it, and the CPU must replace all four ports before the next unit
; is read 27 cycles later. The last value on port1 becomes the shared token.
GameBurstPiece:
 mov a, SPC_PORT1
 cmp a, comms_v
 beq GameBurstReturn
GameBurstOffered:
 mov comms_v, a
 mov SPC_PORT1, a
 mov y, #18 ; the sender sizes the burst from the beam before answering
GameBurstConfirmWindow:
 dbnz y, GameBurstConfirmWindow
 mov a, SPC_PORT1
 eor a, #$80
 setc
 sbc a, comms_v
 cmp a, #32
 bcs GameBurstReturn ; sender absent: its next offer uses a fresh token
 mov m0, a
 mov stream_write+1, comms_v
 inc stream_write+1
 cmp a, #31
 beq GameBurstClose
 mov a, SPC_PORT0
 mov [xfer_address]+y, a
 mov a, SPC_PORT2
 mov x, SPC_PORT3
 mov SPC_PORT1, stream_write+1
 inc y
 mov [xfer_address]+y, a
 inc y
 mov a, x
 mov [xfer_address]+y, a
 inc y
 mov a, m0
 beq GameBurstTail
GameBurstQuad:
 mov a, SPC_PORT0
 mov [xfer_address]+y, a
 inc y
 mov a, SPC_PORT1
 mov [xfer_address]+y, a
 inc y
 mov a, SPC_PORT2
 mov x, SPC_PORT3
 inc stream_write+1
 mov SPC_PORT1, stream_write+1
 mov [xfer_address]+y, a
 inc y
 mov a, x
 mov [xfer_address]+y, a
 inc y
 dbnz m0, GameBurstQuad
GameBurstTail:
 mov a, y
 clrc
 adc a, xfer_address
 mov xfer_address, a
 bcc GameBurstEcho
 inc xfer_address+1
GameBurstEcho:
 mov a, SPC_PORT1
 mov comms_v, a
 mov SPC_PORT1, a
 ; Chain the next burst without a main-loop pass while the packet is open
 ; and no tracker tick is due. Wait about 35 lines (16 cycles a poll): the
 ; CPU sends from timer slots 32 lines apart, and with a 40-poll wait its
 ; next offer came about 2 lines after the SPC had left for a 7-line
 ; SFX_Update pass (S2 trace). A tick that falls due meanwhile runs after
 ; the wait, at most about 2.3 ms late; tempo is unchanged.
 mov a, stream_write
 beq GameBurstReturn
 call !HarnessTransferMusic
 mov a, !ForkPendingTicks
 bne GameBurstReturn
 mov y, #144
GameBurstChain:
 mov a, SPC_PORT1
 cmp a, comms_v
 beq GameBurstChainNext
 jmp !GameBurstOffered
GameBurstChainNext:
 dbnz y, GameBurstChain
GameBurstReturn:
 ret
GameBurstClose:
 mov stream_write, #0
 bra GameBurstEcho
GameZeroFillEnd:
.ENDS
.ORG $FFE0
.SECTION "GAME_ZERO_FILL_GUARD" FORCE
GameZeroFillGuard:
 mov a, !MODULE+MOD_EDL
 bne GameZeroFillReject
 mov a, !HarnessMusicEnabled
 bpl GameZeroFillReject
 jmp !GameZeroFill
GameZeroFillReject:
 jmp !GameRejectCommand
; EDL0 repeatedly addresses exactly four echo bytes. The rest of its
; allocated page can retain the bus-only fill routine across restarts.
GameZeroEchoClear:
 mov a, #0
 mov y, #3
GameZeroEchoByte:
 mov !$FE00+y, a
 dec y
 bpl GameZeroEchoByte
 jmp !GameEchoMemoryReady
GameZeroFillGuardEnd:
.ENDS
'''
    anchor='.ORG $FF00\n'
    assert source.count(anchor)==1
    return source.replace(anchor,program+anchor,1)
