"""Separate game SPC build: explicit voice selection and music preemption.

Commands 23/24 select/release a safe mono voice, including a music voice.
The tracker helper moves into the already reserved $FF00 page. The qualified
standalone player and its assets are left unchanged.
"""
from pathlib import Path
import hashlib,json,re,subprocess
from build_harness import fast_transfer_source
from compact_pitch_table import compact
from spc_held_audio import assembly as held_audio
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'out/audio-game';WLA=ROOT.parent/'reference/wla-build/binaries'

def build(resident_start=False):
    source=(ROOT/'audio/driver/sm_spc.asm').read_text()
    # One clock check per channel bounds tracker latency without paying for
    # every obsolete streaming checkpoint inside the envelope/pitch math.
    old='\tcall !Module_UpdateChannel\n'
    assert source.count(old)==1
    source=source.replace(old,old+'    TCALL 0\n',1)
    old='_rp_nextchannel:\n'
    assert source.count(old)==1
    source=source.replace(old,old+'    call !GameClockPreserved\n',1)
    # Full IPL images already initialize the owned echo region to zero while
    # CMD_RES holds DSP reset/mute/echo-write-disable. Consume that guarantee
    # once; restarting an existing module must still clear its dirty echo.
    begin=source.index('\tmov\tm0+1, a\t\t\t; clear memory region used by echo')
    end=source.index('\tsetc\t\t\t\t; copy FIR coefficients',begin)
    address_setup,clearing=source[begin:end].split('\n',1)
    source=source[:begin]+address_setup+'\n'+'''    mov a, !GameEchoInitialized
    beq GameClearEcho
    mov a, #0
    mov !GameEchoInitialized, a
    bra GameEchoMemoryReady
GameClearEcho:
'''+clearing+'''GameEchoMemoryReady:
'''+source[end:]
    # Native banks are complete IPL images. Explicitly refuse the obsolete
    # module/source upload commands and reclaim their unused loader bodies.
    begin=source.index('CMD_LOAD:\n');end=source.index('StartTransfer:\n',begin)
    source=source[:begin]+'''CMD_LOAD:
CMD_LOADE:
    or STATUS, #$10
    jmp !CommandRet
'''+source[end:]
    begin=source.index('CMD_LOADE:\n',source.index('StartTransfer:\n'));end=source.index('CMD_VOL:\n',begin)
    source=source[:begin]+source[end:]
    # Native command14 writes exactly one word; module/source bulk commands
    # are rejected above. Inline that word receiver to reclaim the unused
    # generic transfer loop without taking RAM from music or SFX.
    begin=source.index('StartTransfer:\n');end=source.index('CMD_VOL:\n',begin)
    source=source[:begin]+source[end:]
    old='    mov a, SPC_COUNTER0\n    beq _no_tick\n    mov !ForkPendingTicks, a\n'
    assert source.count(old)==1
    source=source.replace(old,'    call !HarnessTransferMusic\n    mov a, !ForkPendingTicks\n    beq _no_tick\n',1)
    # A transfer accepted at a channel boundary can queue several ticks.
    # Drain that backlog before accepting another packet: accepting one at
    # every channel/tick boundary otherwise starves the tracker indefinitely.
    # The outer driver loop still dispatches commands after the queue drains.
    old='    call !SFX_Update\n    call !ProcessComms\n    mov a, mod_active\n'
    assert source.count(old)==1
    source=source.replace(old,'    call !SFX_Update\n    mov a, mod_active\n',1)
    old='    mov !ForkTickCounterLow, a\n    mov !ForkTickCounterHigh, a\n'
    assert source.count(old)==1
    source=source.replace(old,old+'    mov !ForkPendingTicks, a\n',1)
    # Publish the active order before accepting a page command mid-tick.
    source=source.replace('Module_OnTick:\n','Module_OnTick:\n    mov a, mod_position\n    mov SPC_PORT3, a\n',1)
    source=source.replace('\tcall !Module_UpdateChannels\n','\tcall !Module_UpdateChannels\n    cmp mod_active, #0\n    beq _exit_tick\n',1)
    old='\tpop\ta\n\t\n\tinc\tx\n\tcmp\tx, #8\n\tbne\t_muc_loop\n\t\n\tret'
    assert old in source
    source=source.replace(old,'\tpop a\n    cmp mod_active, #0\n    beq GameChannelsStopped\n\tinc x\n\tcmp x, #8\n\tbne _muc_loop\nGameChannelsStopped:\n\tret',1)
    begin=source.index('CMD_SSIZE:\n');end=source.index('CMD_PAUSE:\n',begin)
    source=source[:begin]+'''CMD_SSIZE:
    or STATUS, #$10 ; obsolete stream-resize command is outside the game ABI
    jmp !CommandRet
'''+source[end:]
    begin=source.index('Streaming_Init:\n');end=source.index('.IFNDEF CAVESNES_HARNESS\nStreaming_Activate:',begin)
    source=source[:begin]+'''Streaming_Init:
    mov stream_size, #0
    mov stream_region, #255 ; echo clearing must remain below reservedFF00 code
    mov a, #(GameTickPreserved&255)
    mov !$FFDE, a
    mov a, #(GameTickPreserved>>8)
    mov !$FFDF, a
    ret
'''+source[end:]
    # Game callers obtain status through command responses. Reserve the
    # independent SPC-to-CPU PORT2 latch for SFX generation publication;
    # CPU-to-SPC command parameters use the separate input latch.
    source,count=re.subn(r'^\s*mov\s+SPC_PORT2, STATUS[^\n]*\n','\n',source,flags=re.M)
    assert count==6,count
    marker='\tmov\tSPC_PORT3, mod_position'
    assert source.count(marker)==1
    source=source.replace(marker,'''    mov a, !GameFXCountdown
    bne GamePort2Streaming
    mov SPC_PORT2, STATUS
GamePort2Streaming:
'''+marker,1)
    # PLAY acknowledges before Module_Start returns. Publish the requested
    # initial order to the independent SPC-to-CPU latch first: a resident
    # restart otherwise exposes the previous song's order to PageService.
    # The timer/echo start remains cooperative; no wait or ACK is removed.
    begin=source.index('CMD_PLAY:');end=source.index('CMD_STOP:',begin)
    play=source[begin:end]
    play=play.replace('\tmov\ta, SPC_PORT3\n','\tmov\ta, SPC_PORT3\n    mov SPC_PORT3, a\n',1)
    assert play.count('    mov SPC_PORT3, a\n')==1
    source=source[:begin]+play+source[end:]
    source,pitch,values=compact(source)
    from game_pitch_table import accelerate
    pitch=accelerate(pitch)
    begin=source.index('SFX_Play:\n');end=source.index('SFX_Update:\n',begin)
    source=source[:begin]+'SFX_Play:\n    or STATUS, #$10 ; legacy command 7 is not part of the game API\n    ret\n\n'+source[end:]
    source=source.replace('_harness_used_audio:\n','_harness_used_audio:\n    call !GameRestoreMusic\n',1)
    source,count=re.subn(r'(\s+and\s+a, sfx_mask\n\s+bne\s+_sfx_override)',r'\1\n    mov a, !BITS+x\n    and a, stream_initial\n    bne _sfx_override',source,count=1)
    assert count==1
    source=source.replace('SFX_Update:\n','SFX_Update:\n    call !GamePollReleases\n',1)
    source=source.replace('SFX_Update:\n','SFX_Update:\n    call !GameTickFX\n',1)
    source=source.replace('    eor a, #255\n    and a, m4\n','    or a, !GameFXMask\n    eor a, #255\n    and a, m4\n    and a, !GameHoldInverse\n',1)
    source=source.replace('ResetSound:\n','ResetSound:\n    mov stream_rate, #0\n    mov stream_initial, #0\n',1)
    source=source.replace('ResetSound:\n','ResetSound:\n    mov SPC_TIMER2, #0\n',1)
    source=source.replace('ResetSound:\n','ResetSound:\n    mov a, #0\n    mov !GameFXMask, a\n    mov !GameFXCountdown, a\n',1)
    # Keep SFX dry without losing music echo changes during preemption.
    begin=source.index('SCommand_Echo:\n');end=source.index('SCommand_Panning:\n',begin)
    echo=source[begin:end]
    echo=echo.replace('or\ta, SPC_DSPD','or\ta, !GameDesiredEcho').replace('and\ta, SPC_DSPD','and\ta, !GameDesiredEcho')
    echo=echo.replace('mov\tSPC_DSPD, a','call !GameSetEcho')
    echo=echo.replace('mov\tSPC_DSPD, #$0FF','mov a, #255\n    call !GameSetEcho').replace('mov\tSPC_DSPD, #0','mov a, #0\n    call !GameSetEcho')
    source=source[:begin]+echo+source[end:]
    api=(ROOT/'audio/testrom/apu_api.inc').read_text().replace('HarnessHighEnd:','HarnessApiEnd:')
    # SRCN 80 occupies the obsolete legacy StreamAddress word pair at
    # $0340..$0343. SRCN 64 at $0300 overlaps Running Hell's immutable attack.
    old='    mov SPC_DSPD, #64\n    inc SPC_DSPA\n    mov SPC_DSPD, #0'
    assert api.count(old)==1
    api=api.replace(old,old.replace('#64','#80'))
    api=api.replace('HarnessWrite:\n','''HarnessWrite:
    mov a, xfer_address
    cmp a, #(GameFXMask&255)
    bne GameWriteNotArm
    mov a, xfer_address+1
    cmp a, #(GameFXMask>>8)
    bne GameWriteNotArm
    mov a, #0
    mov !GameFXCountdown, a
GameWriteNotArm:
''',1)
    begin=api.index('    ; CPU terminates each bounded burst')
    end=api.index('HarnessPeek:\n',begin)
    api=api[:begin]+'''    ; Single-word game ABI. ACK only after both stores and pointer advance.
    mov x, comms_v
    mov SPC_PORT1, x
GameWaitWord:
    cmp x, SPC_PORT1
    beq GameWaitWord
    mov x, SPC_PORT1
    mov y, #0
    mov a, SPC_PORT2
    mov [xfer_address]+y, a
    inc y
    mov a, SPC_PORT3
    mov [xfer_address]+y, a
    mov comms_v, x
    incw xfer_address
    incw xfer_address
    jmp !CommandRet
'''+api[end:]
    api=api.replace('cmp a, #23','cmp a, #28',1)
    api=api.replace('    .DW HarnessCachedCopy','    .DW HarnessCachedCopy, GameVoicedFX, GameStopVoiced, GameFXTransfer, GameReservePiano, GameStopMusic',1)
    api=api.replace('HarnessFX:\n','HarnessFX:\n    mov stream_gain, #0\nGameFXDispatch:\n',1)
    old='''    bne _harness_fx_allowed
    or STATUS'''
    assert old in api
    api=api.replace(old,'''    bne _harness_fx_allowed
_game_no_sfx_voice:
    or STATUS''',1)
    old='''    mov m0, a
    mov a, sfx_mask'''
    assert old in api
    api=api.replace(old,'''    mov m0, a
    mov a, stream_gain
    beq GameLegacyVoice
    and a, !GameAllowedMask
    cmp a, stream_gain
    bne _game_no_sfx_voice
    mov a, stream_gain
    dec a
    and a, stream_gain
    bne _game_no_sfx_voice
    mov a, stream_gain
    mov m0, a
    mov x, #0
GameVoiceIndex:
    lsr a
    bcs GameVoiceReady
    push a
    mov a, x
    clrc
    adc a, #16
    mov x, a
    pop a
    bra GameVoiceIndex
GameVoiceReady:
    mov a, !MODULE+MOD_FREEMASK
    eor a, #255
    and a, m0
    or a, stream_initial
    mov stream_initial, a
    bra _harness_fx_setup
GameLegacyVoice:
    mov a, SPC_PORT3
    and a, #$C0
    beq _game_auto_voice
    and a, m0
    beq _game_no_sfx_voice
    bra _harness_free_fx
_game_auto_voice:
    mov a, sfx_mask''',1)
    # A requested borrowed voice must be considered before the legacy
    # permanent-voice mask refuses a song with all eight voices in use.
    api=api.replace('    mov a, mod_active\n','    mov a, stream_gain\n    bne _harness_fx_allowed\n    mov a, mod_active\n',1)
    api=api.replace('    mov SPC_DSPD, SPC_PORT2','''    mov a, stream_gain
    beq GameLegacyPitch
    mov a, #0
    bra GamePitchReady
GameLegacyPitch:
    mov a, SPC_PORT2
GamePitchReady:
    mov SPC_DSPD, a''',1)
    api=api.replace('_harness_fx_setup:\n','''_harness_fx_setup:
    mov a, m0
    eor a, #255
    mov m1, a
    mov SPC_DSPA, #DSP_EON
    mov a, SPC_DSPD
    and a, m1
    mov SPC_DSPD, a
    mov a, m0
    eor a, #255
    and a, stream_rate
    mov stream_rate, a
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, #0
''',1)
    begin=api.index('HarnessStopFX:\n');end=api.index('HarnessStreamMask:\n',begin)
    api=api[:begin]+'''HarnessStopFX:
    mov a, SPC_PORT3
    and a, #$C0
    bne GameStopSelected
    mov a, sfx_mask
GameStopSelected:
GameReleaseSelected:
    push a
    mov a, #255
    mov !GameHoldInverse, a
    pop a
    and a, sfx_mask
    or a, stream_rate
    mov stream_rate, a
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, a
    jmp !CommandRet
'''+api[end:]
    release='''GamePollReleases:
    ; Streaming owns the voice until its clock finishes or KOF releases it.
    ; ENVX retirement need only run once per timer-2 count (4 ms). Keep the
    ; ENDX/directory chaining below SFX_Update on every polling pass.
    mov a, !GameFXMask
    beq GamePollEnvelope
    mov a, !GameFXElapsed
    beq GameReleaseDone
GamePollEnvelope:
    mov a, stream_rate
    or a, sfx_mask
    and a, !GameHoldInverse
    mov !GameReleaseMask, a
    beq GameReleaseDone
    push x
    push y
    mov x, #8
    mov y, #1
GameReleaseLoop:
    mov a, y
    and a, !GameReleaseMask
    beq GameReleaseNext
    mov SPC_DSPA, x
    mov a, SPC_DSPD
    bne GameReleaseNext
    mov a, y
    eor a, #255
    and a, sfx_mask
    mov sfx_mask, a
    mov a, y
    eor a, #255
    and a, stream_rate
    mov stream_rate, a
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, stream_rate
    mov a, y
    eor a, #255
    and a, !GameFXMask
    mov !GameFXMask, a
    bne GameReleaseNext
    mov a, !GameFXFinal
    beq GameReleaseNext
    mov !GameFXGeneration, a
    mov SPC_PORT2, a
GameReleaseNext:
    mov a, x
    clrc
    adc a, #16
    mov x, a
    mov a, y
    asl a
    mov y, a
    bne GameReleaseLoop
    pop y
    pop x
GameReleaseDone:
    ret
GameVoicedFX:
    mov a, SPC_PORT2
    mov stream_gain, a
    bne GameVoicedValid
    jmp !_game_no_sfx_voice
GameVoicedValid:
    jmp !GameFXDispatch
GameStopVoiced:
    mov a, SPC_PORT2
    jmp !GameReleaseSelected
GameStopMusic:
    ; Do not call ResetSound: active SFX and their timer/ring must survive.
    mov mod_active, #0
    mov x, #0
    mov a, sfx_mask
    eor a, #255
    jmp !GameStopMusicTail
GameReservePiano:
    mov a, #254
    mov !GameHoldInverse, a
    or sfx_mask, #1
    or stream_initial, #1
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, #1
    mov SPC_DSPA, #8
GameWaitPianoRelease:
    mov a, SPC_DSPD
    bne GameWaitPianoRelease
    mov !HarnessStreamMask, a
    jmp !CommandRet
GameFXTransfer:
    mov a, SPC_PORT3
    and a, #128
    mov !GameFXPatchFlag, a
    mov a, SPC_PORT3
    dec a
    and a, #3
    asl a
    mov x, a
    mov a, !GameFXRing+x
    mov xfer_address, a
    mov a, !GameFXRing+1+x
    mov xfer_address+1, a
    jmp !HarnessBRRTransferBegin
GameRestoreMusic:
    mov a, !BITS+x
    mov m0, a
    and a, stream_initial
    beq GameRestoreDone
    and a, sfx_mask
    bne GameRestoreDone
    mov a, t_flags
    and a, #TF_START
    bne GameRestoreKey
    mov a, !ch_alias_dir+x
    cmp a, #64
    bcs GameRestoreDone
    push x
    mov x, a
    and a, #7
    mov y, a
    mov a, !BITS+y
    mov m1, a
    mov a, x
    lsr a
    lsr a
    lsr a
    mov y, a
    mov a, !GameLoopDirs+y
    and a, m1
    pop x
    beq GameRestoreDone
GameRestoreKey:
    mov a, m0
    eor a, #255
    and a, stream_initial
    mov stream_initial, a
    or t_flags, #TF_START
    mov a, !GameDesiredEcho
    call !GameSetEcho
GameRestoreDone:
    ret
GameSetEcho:
    mov !GameDesiredEcho, a
    mov m1, a
    mov a, sfx_mask
    or a, stream_initial
    eor a, #255
    and a, m1
    mov SPC_DSPA, #DSP_EON
    mov SPC_DSPD, a
    ret
HarnessCachedCopy:
    or STATUS, #$10
    jmp !CommandRet
HarnessCopyBlocks:
    .DW 0
GameAllowedMask:
    .DB 0
GameLoopDirs:
    .DSB 8,0
GameDesiredEcho:
    .DB 0
; Timer 2 uses the same oscillator as the DSP: target 0 gives one count
; per 128 DSP samples. At pitch $0700, halves of 252/504/1008 bytes last
; exactly 8/16/32 counts. Reset only timer 2 after the existing KON latch
; delay; timers 0/1 keep running. No CPU-frame frequency assumption is used.
GameClockPreserved:
    ; Pattern-mask scratch remains live here: clock only, no port dispatch.
    push psw
    push a
    call !GameTickFX
    pop a
    pop psw
    ret
GameTickPreserved:
    ; Called only at completed channel boundaries: tracker scratch is dead.
    ; Preserve the loop's registers/flags. BRR receivers do not recurse
    ; into the tracker, so data tokens cannot reach this command path.
    push psw
    push a
    call !GameTickFX
    mov a, !ForkPendingTicks
    cmp a, #2
    bcs GameYieldDone
    mov a, SPC_PORT1
    cmp a, comms_v
    beq GameYieldDone
    mov a, SPC_PORT0
    cmp a, #12
    bcs GameYieldCommand
    cmp a, #5
    beq GameYieldCommand
    cmp a, #4
    bne GameYieldDone
GameYieldCommand:
    push x
    push y
    call !ProcessComms
    pop y
    pop x
GameYieldDone:
    pop a
    pop psw
    ret
GameTickFX:
    mov a, SPC_COUNTER2
    mov !GameFXElapsed, a
    mov a, !GameFXMask
    beq GameFXTickDone
    mov a, !GameFXCountdown
    beq GameFXTickDone
    mov a, !GameFXFinal
    beq GameFXTickLoop
    mov a, !GameFXMask
    or a, stream_rate
    mov stream_rate, a
GameFXTickLoop:
    mov a, !GameFXElapsed
    cmp a, !GameFXCountdown
    bcc GameFXTickPartial
    setc
    sbc a, !GameFXCountdown
    mov !GameFXElapsed, a
    mov a, !GameFXPeriod
    mov !GameFXCountdown, a
    inc !GameFXGeneration
    push x
    mov a, !GameFXGeneration
    mov SPC_PORT2, a
    and a, #3
    asl a
    mov x, a
    mov a, !GameFXRing+x
    mov !$0342, a
    mov a, !GameFXRing+1+x
    mov !$0343, a
    pop x
    mov a, !GameFXFinal
    beq GameFXTickLoop
    cmp a, !GameFXGeneration
    bne GameFXTickLoop
    mov a, #0
    mov !GameFXMask, a
    ret
GameFXTickPartial:
    mov a, !GameFXCountdown
    setc
    sbc a, !GameFXElapsed
    mov !GameFXCountdown, a
GameFXTickDone:
    ret
GameStartFXClock:
    mov a, !GameFXMask
    beq GameFXTickDone
    mov a, mod_active
    beq GameFXStoppedClock
    mov SPC_CONTROL, #3
    mov SPC_CONTROL, #7
    bra GameFXClockReady
GameFXStoppedClock:
    mov SPC_CONTROL, #2
    mov SPC_CONTROL, #6
GameFXClockReady:
    mov a, SPC_COUNTER2
    mov a, #0
    mov !GameFXGeneration, a
    mov SPC_PORT2, a
    mov a, #255
    mov !GameHoldInverse, a
    mov a, !GameFXPeriod
    mov !GameFXCountdown, a
    ret
GamePatchBRR:
    mov a, !GameFXPatchFlag
    beq GamePatchDone
    mov a, xfer_address
    setc
    sbc a, #9
    mov m0, a
    mov a, xfer_address+1
    sbc a, #0
    mov m0+1, a
    mov y, #0
    mov a, [m0]+y
    or a, #3
    mov [m0]+y, a
GamePatchDone:
    ret
GameFXMask:
    .DB 0
GameFXGeneration:
    .DB 0
GameFXFinal:
    .DB 0,0 ; CPU publishes final generation with a word transfer
GameFXPeriod:
    .DB 32
GameFXCountdown:
    .DB 0
GameFXElapsed:
    .DB 0
GameFXRing:
    .DW 0,0,0,0
GameFXPatchFlag:
    .DB 0
GameReleaseMask:
    .DB 0
GameFastPitch:
    .DB 1
GameHoldInverse:
    .DB 255
'''
    begin=release.index('GameAllowedMask:\n');end=release.index('; Timer 2',begin)
    policy_data=release[begin:end];release=release[:begin]+release[end:]
    release,fx_data=release.split('GameFXMask:\n',1)
    fx_data='GameFXMask:\n'+fx_data+policy_data
    release=release.replace('HarnessCopyBlocks:\n    .DW 0\n','')
    fx_data+='HarnessCopyBlocks:\n    .DW 0\n'
    transfer=fast_transfer_source().replace(' dbnz y, HarnessFXKonLatch\n',' dbnz y, HarnessFXKonLatch\n call !GameStartFXClock\n',1)
    # Acknowledge only after all three input ports have been latched. The
    # final store can overlap the CPU preparing its next packet safely.
    for i in [2,5,8]:
        old=f' mov a, SPC_PORT3\nHarnessStore{i}:\n mov !$8000+y, a\n mov SPC_PORT1, x'
        assert transfer.count(old)==1
        transfer=transfer.replace(old,f' mov a, SPC_PORT3\n mov SPC_PORT1, x\nHarnessStore{i}:\n mov !$8000+y, a')
    # A CPU packet has a finite byte count, but recursive tracker catch-up
    # here did not: queued ticks could hold one BRR ACK for >200ms. Keep
    # SFX work at the existing checkpoints. Harvest timer0 there as well:
    # its four-bit counter can wrap while a full music tick is suspended in
    # the receiver. Accumulate without recursively processing a tracker tick;
    # Module_Update consumes this queue after returning from the receiver.
    begin=transfer.index('HarnessTransferMusic:\n')
    end=transfer.index('HarnessMusicTransfer:\n',begin)
    transfer=transfer[:begin]+'''HarnessTransferMusic:
 mov a, SPC_COUNTER0
 clrc
 adc a, !ForkPendingTicks
 bcc GameStorePendingTicks
 or STATUS, #$10
 mov a, #255
GameStorePendingTicks:
 mov !ForkPendingTicks, a
 ret
'''+transfer[end:]
    transfer=transfer.replace('HarnessBRRTransfer:\n','HarnessBRRTransfer:\n mov a, SPC_PORT3\n mov !GameFXPatchFlag, a\n',1)
    transfer=transfer.replace(' mov a, SPC_PORT2\nHarnessBRRTransferCount:', 'HarnessBRRTransferBegin:\n mov a, SPC_PORT2\nHarnessBRRTransferCount:',1)
    transfer=transfer.replace(' mov comms_v, x\n jmp !CommandRet',' mov comms_v, x\n call !GamePatchBRR\n jmp !CommandRet',1)
    transfer=transfer.replace('HarnessMusicTransfer:\n','HarnessMusicTransfer:\n mov a, #0\n mov !GameFXPatchFlag, a\n',1)
    from resumable_game_receiver import adapt as resumable_receiver
    source,transfer,release=resumable_receiver(source,transfer,release)
    source=source.replace('\n.END\n','\n'+transfer+pitch+api+release+'''
GameEchoInitialized:
    .DB 1
GameSpcLowEnd:
.ENDS
.ORG $FF00
.SECTION "GAME_HELD" FORCE
'''+held_audio()+fx_data+'''
GameStopMusicTail:
    mov !HarnessStreamMask, x
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, a
    jmp !CommandRet
GameSpcHighEnd:
.END
''')
    from game_echo_settling import adapt as adapt_echo_settling
    source=adapt_echo_settling(source)
    from gain_only_envelope import adapt as gain_only_envelope
    source=gain_only_envelope(source)
    from game_aux_code import adapt as auxiliary_code
    source=auxiliary_code(source)
    # Hold boot-ready on Port0 until the CPU's first command. A zero-echo
    # streamed bus can otherwise publish its generation before phase17 sees
    # C7, leaving the CPU waiting while the initial eight rows run dry.
    # ProcessComms clears this existing latch when it accepts that command.
    pending='HarnessResponsePending:\n .DB 0'
    assert source.count(pending)==1
    source=source.replace(pending,'HarnessResponsePending:\n .DB 1',1)
    if resident_start:
        from game_resident_start import adapt as adapt_resident_start
        source=adapt_resident_start(source)
    from zero_fill_game import adapt as zero_fill
    source=zero_fill(source)
    exports=re.findall(r'^\s*(\w+)\s+dsb\s+',source,re.M)
    source='.DEFINE CAVESNES_HARNESS 1\n'+source+'\n.EXPORT '+','.join(exports)+'\n'
    (OUT/'spc.asm').write_text(source)
    subprocess.run(list(map(str,[WLA/'wla-spc700','-o',OUT/'spc.o',OUT/'spc.asm'])),check=True)
    (OUT/'spc.link').write_text('[objects]\n'+str(OUT/'spc.o')+'\n')
    subprocess.run(list(map(str,[WLA/'wlalink','-b','-S',OUT/'spc.link',OUT/'spc.bin'])),check=True)
    sym=(OUT/'spc.sym').read_text();symbols={n:int(a,16) for a,n in re.findall(r'00:([0-9a-fA-F]+) (\S+)',sym)}
    symbols.update({n:int(a,16) for a,n in re.findall(r'^([0-9a-fA-F]{8}) (\S+)$',sym,re.M) if n in exports})
    low=symbols['GameSpcLowEnd'];high=symbols['GameSpcHighEnd'];raw=(OUT/'spc.bin').read_bytes()
    assert 0x300<symbols['GameAuxEnd']<=0x340
    auxiliary=raw[:symbols['GameAuxEnd']-0x300]
    assert 0xfe04<symbols['GameZeroFillEnd']<=0xff00
    assert 0xffe0<symbols['GameZeroFillGuardEnd']<=0x10000
    fill=raw[0xfe04-0x300:symbols['GameZeroFillEnd']-0x300]
    guard=raw[0xffe0-0x300:symbols['GameZeroFillGuardEnd']-0x300]
    blob=raw[0x100:];(OUT/'spc.bin').write_bytes(blob)
    assert low<=0x1e00 and high<=0xffde
    clock_probe=symbols['standalone_patch']-0x400
    assert blob[clock_probe:clock_probe+2]==bytes(2),'SPC instruction-clock observer requires the two startup NOPs'
    report=dict(module_base=0x1e00,low_end=low,high_end=high,symbols=symbols,
                auxiliary_program=dict(start=0x300,end=symbols['GameAuxEnd'],data_hex=auxiliary.hex(),sha256=hashlib.sha256(auxiliary).hexdigest()),
                zero_fill_program=dict(start=0xfe04,end=symbols['GameZeroFillEnd'],data_hex=fill.hex(),guard_start=0xffe0,guard_end=symbols['GameZeroFillGuardEnd'],guard_hex=guard.hex()),
                pitch_mid_anchors=values[8::16],pitch_midpoint_ranges=[[0x1ff8,0x2028],[0x2038,0x2068]],
                binary_sha256=hashlib.sha256(blob).hexdigest(),generated_source_sha256=hashlib.sha256(source.encode()).hexdigest(),
                protocol='game v2: commands 23/24 select/release a mono voice; one music voice may be borrowed; command 22 unsupported; shared directory only for proved nonlooping effects')
    if resident_start:
        report['resident_start']=dict(flag=symbols['stream_size'],value=1,
            contract='Stop music and timer0, disable echo writes, upload only checked unpinned module/config bytes, then arm before PLAY. CPU loader and execution validation remain required.')
        report['protocol']+='; experimental resident start; CPU loader required'
    source_paths=['audio/driver/sm_spc.asm','audio/testrom/apu_api.inc']+[
        'tools/audio/'+name+'.py' for name in ['build_game_spc','build_harness',
        'compact_pitch_table','spc_held_audio','game_pitch_table','game_echo_settling','game_resident_start','resumable_game_receiver','gain_only_envelope','game_aux_code','zero_fill_game']]
    report['source_inputs']={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest()for name in source_paths}
    report['boot_ready_latch']=dict(address=symbols['HarnessResponsePending'],initial=1,
        release='ProcessComms accepts first CPU command',port0=0xc7)
    (OUT/'apu.json').write_text(json.dumps(report,indent=2)+'\n')
    return report,blob
