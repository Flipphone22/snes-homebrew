"""For otherwise held mono voices, changing envelopes only require GAIN writes."""


def adapt(source):
    # Unused direct page follows stream_region atCC; no sample/cache RAM.
    source=source.replace('.ENUM $0344\n','.ENUM $00CD\nGameGainPrefix dsb 8\n.ENDE\n.ENUM $0344\n',1)
    old = ' cmp a, #24\n bne HarnessHoldEarlyNo\n bra HarnessHoldEnvelope\n'
    assert source.count(old) == 1
    source = source.replace(old, ' cmp a, #24\n beq HarnessHoldEnvelope\n', 1)
    old = 'HarnessHoldEnvelope:\n'
    assert source.count(old) == 1
    source = source.replace(old, old + ' inc stream_write+1 ; passed every non-envelope held-note check\n', 1)
    old = '    call !HarnessTryHeld\n'
    assert source.count(old) == 1
    source = source.replace(old, '    mov stream_write+1, #0\n' + old, 1)
    # Reference switch0 retains the original late check. Switch1 can return
    # before copying/evaluating row data proven inert on a nonzero tick.
    old='    call !GameRestoreMusic\n    mov stream_write+1, #0\n    call !HarnessTryHeld\n'
    assert source.count(old)==1
    source=source.replace(old,'''    call !GameRestoreMusic
    mov a, !GameGainOnlyEnabled
    bne _harness_render_audio
    mov stream_write+1, #0
    call !HarnessTryHeld
''',1)
    old='\tmov\tt_flags, #0\n'
    assert source.count(old)==1
    source=source.replace(old,old+'''    mov stream_write+1, #0
    mov a, !GameGainOnlyEnabled
    beq GameEarlyHeldSkipped
    mov a, !HarnessHoldValid+x
    beq GameEarlyHeldSkipped
    call !GameRestoreMusic
    call !HarnessTryHeld
    bcc GameEarlyHeldSkipped
    ret
GameEarlyHeldSkipped:
''',1)
    old='    mov y, ch_instr+x\n'
    assert source.count(old)==1
    source=source.replace(old,'''    mov a, !GameGainOnlyEnabled
    beq GameInstrumentFull
    mov a, mod_tick
    beq GameInstrumentFull
    mov a, !ForkValidInstrument+x
    beq GameInstrumentFull
    mov y, a
    bra _fork_valid_instrument_pointer
GameInstrumentFull:
'''+old,1)
    old='_harness_render_audio:\n.ENDIF\n'
    assert source.count(old)==1
    source=source.replace(old,old+'''    mov a, !GameGainOnlyEnabled
    beq GameGainSampleFull
    mov a, stream_write+1
    beq GameGainSampleFull
    mov a, !MODULE+MOD_COMPANIONMASK
    beq GameGainSampleReady
GameGainSampleFull:
''',1)
    old='    call !ForkSelectOffset\n'
    assert source.count(old)==1
    source=source.replace(old,old+'GameGainSampleReady:\n',1)
    old='_fork_unmuted:\n'
    assert source.count(old)==1
    source=source.replace(old,old+'''    mov a, !GameGainOnlyEnabled
    beq GameGainPrefixFull
    mov a, stream_write+1
    beq GameGainPrefixFull
    mov a, GameGainPrefix+x
    mov y, a
    bra GameGainEnvelopeVolume
GameGainPrefixFull:
''',1)
    old='_fork_mix_full:\n'
    assert source.count(old)==1
    source=source.replace(old,old+'''    mov a, y
    mov GameGainPrefix+x, a
GameGainEnvelopeVolume:
''',1)
    old = '_dont_hack_gain:\n'
    assert source.count(old) == 1
    source = source.replace(old, old + '''    mov a, !GameGainOnlyEnabled
    beq GameGainOnlyFull
    mov a, stream_write+1
    beq GameGainOnlyFull
    mov a, !MODULE+MOD_COMPANIONMASK
    bne GameGainOnlyFull ; stereo companions retain their complete update
    mov a, x
    xcn a
    or a, #DSPV_GAIN
    mov SPC_DSPA, a
    mov SPC_DSPD, m2
    jmp !_harness_no_post_kon
GameGainOnlyFull:
''', 1)
    old = 'GameEchoInitialized:\n    .DB 1\n'
    assert source.count(old) == 1
    return source.replace(old, 'GameGainOnlyEnabled:\n    .DB 1\n' + old, 1)
