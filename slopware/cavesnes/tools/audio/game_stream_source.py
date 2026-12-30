"""Independent SFX protocol and measured, variable-size BRR halves."""
def adapt(core):
    start=core.index('StreamStart:\n');end=core.index('StreamSetMask:\n',start)
    stream=core[start:end]
    begin=stream.index('  lda music_desc\n');finish=stream.index('_stream_music_allowed:\n',begin)
    stream=stream[:begin]+stream[finish+len('_stream_music_allowed:\n'):]
    stream=stream.replace('  lda cache_size\n  cmp #HALF_BYTES*2','  lda fx_half_bytes\n  asl a\n  asl a\n  sta temporary\n  lda cache_size\n  cmp temporary')
    stream=stream.replace('  lda stream_remaining\n  cmp #HALF_BYTES*2+1','  lda fx_half_bytes\n  asl a\n  asl a\n  inc a\n  sta temporary\n  lda stream_remaining\n  cmp temporary')
    begin=stream.index('  lda mode\n  bne _stream_music_mask')
    finish=stream.index('  sta stream_mask\n',begin)
    stream=stream[:begin]+'''  lda #128
  sta stream_mask
_stream_choose_voice:
  lda $02C5
  and stream_mask
  bne _stream_voice_selected
  lsr stream_mask
  bne _stream_choose_voice
  lda #9
  sta error
  sec
  rts
_stream_voice_selected:
'''+stream[finish:]
    stream=stream.replace('jsr PlayEffect','jsr GameStreamPlay')
    stream=stream.replace('  jsr GetBusy\n','  lda aio_preloaded\n  bne _stream_idle\n  jsr GetBusy\n',1)
    begin=stream.index('  stz stream_half\n');prefill_end=stream.index('  ; Start=A',begin)
    stream=stream[:begin]+'''  stz stream_half
  lda aio_preloaded
  beq _game_stream_prefill
  rep #$20
  .ACCU 16
  lda aio_stream_end
  sta fx_ptr
  lda aio_stream_left
  sta stream_remaining
  sep #$20
  .ACCU 8
  lda aio_stream_end+2
  sta fx_ptr+2
  lda aio_stream_final
  sta stream_final
  stz aio_preloaded
  stz aio_reserved
  bra _game_stream_prefill_done
_game_stream_prefill:
  jsr StreamFill
  bcc +
  jmp _stream_start_failed
+:
  inc stream_half
  lda stream_final
  bne _game_stream_prefill_final
  lda stream_half
  cmp #4
  bcs _game_stream_prefill_done
  jsr MusicUrgent
  jmp _game_stream_prefill
_game_stream_prefill_final:
  lda stream_half
  sta stream_final
_game_stream_prefill_done:
  stz stream_half
'''+stream[prefill_end:]
    stream=stream.replace('  stz param\n  stz param+1\n  jsr WriteWord\n  jsr StreamSetMask',
                          '  lda stream_final\n  sta param\n  stz param+1\n  jsr WriteWord\n  jsr StreamSetMask',1)
    stream=stream.replace('  lda #1\n  sta stream_active','  lda stream_final\n  beq +\n  lda #1\n+:\n  inc a\n  sta stream_active',1)
    stream=stream.replace('cache_start','fx_ring_base')
    assert stream.count('sta ptr')==3
    stream=stream.replace('sta ptr','sta fx_ptr')
    core=core[:start]+stream+core[end:]
    core=core.replace('  and #$C0\n  sta busy','  sta busy',1)
    begin=core.index('StreamDestination:\n');end=core.index('StreamFill:\n',begin)
    core=core[:begin]+'''StreamDestination:
  rep #$20
  .ACCU 16
  lda fx_ring_base
  ldx stream_half
  txa
  and #255
  tax
  lda fx_ring_base
  cpx #0
  beq _game_fx_destination_ready
_game_fx_destination_add:
  clc
  adc fx_half_bytes
  dex
  bne _game_fx_destination_add
_game_fx_destination_ready:
  sta stream_destination
  sta param
  sep #$20
  .ACCU 8
  rts
'''+core[end:]
    core=core.replace('StreamFill:\n','''StreamFill:
  rep #$20
  .ACCU 16
  lda fx_ptr
  sta ptr
  sep #$20
  .ACCU 8
  lda fx_ptr+2
  sta ptr+2
''',1)
    needle='  jsr StreamDestination\n  jsr Pointer\n'
    assert core.count(needle)==1
    core=core.replace(needle,'  jsr StreamDestination\n',1)
    core=core.replace('_stream_source_advanced:\n','''_stream_source_advanced:
  rep #$20
  .ACCU 16
  lda ptr
  sta fx_ptr
  sep #$20
  .ACCU 8
  lda ptr+2
  sta fx_ptr+2
''',1)
    core=core.replace('adc #HALF_BYTES','adc fx_half_bytes')
    core=core.replace('  lda stream_remaining\n  cmp #HALF_BYTES+1','  lda fx_half_bytes\n  inc a\n  sta stream_patch_at\n  lda stream_remaining\n  cmp stream_patch_at')
    core=core.replace('  lda #HALF_BYTES\n','  lda fx_half_bytes\n')
    core=core.replace('  lda #HALF_BYTES-9\n','  sec\n  sbc #9\n')
    needle='  jsr TransferBytes\n  bcs _stream_fill_failed'
    assert core.count(needle)==1
    core=core.replace(needle,'  lda #1\n  sta fx_upload\n  jsr TransferBytes\n  stz fx_upload\n  bcs _stream_fill_failed')
    begin=core.index('  lda stream_patch\n',core.index('_stream_fill_half:\n'))
    end=core.index('_stream_header_patched:\n',begin)
    core=core[:begin]+core[end:]
    begin=core.index('_stream_refill:\n');end=core.index('  jsr StreamFill\n',begin)
    core=core[:begin]+'_stream_refill:\n'+core[end:]
    core=core.replace('  cmp #1\n  beq _stream_single_boundary','  cmp #3\n  bcc _stream_single_boundary',1)
    core=core.replace('_stream_single_boundary:\n','''_stream_single_boundary:
  cmp #2
  bcs _game_fx_budget_ready
  lda fx_half_bytes+1
  cmp #3                     ; only the 1008-byte slots get this limit
  bne _game_fx_budget_ready
  lda fx_service_budget
  bne _game_fx_budget_ready
  rts
_game_fx_budget_ready:
  stz fx_service_budget
''',1)
    core=core.replace('  eor #1\n  sta stream_half','  inc a\n  and #3\n  sta stream_half',1)
    core=core.replace('  cmp stream_generation\n  beq _stream_refill_done','  sec\n  sbc stream_generation\n  cmp #3\n  bcc _stream_refill_done',1)
    core=core.replace('  adc #2\n  sta param\n','  adc #4\n  sta param\n',1)
    needle='  sta burst_left               ; three port transfers per BRR block\n  phy\n'
    assert core.count(needle)==1
    core=core.replace(needle,needle+'''  lda fx_upload
  beq _game_no_patch_flag
  lda stream_patch
  beq _game_no_patch_flag
  rep #$20
  .ACCU 16
  sty temporary
  lda effect_size
  sec
  sbc temporary
  cmp #757
  sep #$20
  .ACCU 8
  bcs _game_no_patch_flag
  lda #128
  sta param+1
_game_no_patch_flag:
''')
    needle='  cmp #127\n  bcc _burst_bytes_known\n  lda #126                    ; 14 BRR blocks per bounded transfer\n'
    assert core.count(needle)==1
    core=core.replace(needle,'''  sep #$20
  .ACCU 8
  pha
  lda fx_upload
  cmp #1
  bne _game_small_burst
  pla
  rep #$20
  .ACCU 16
  cmp #757
  bcc _burst_bytes_known
  lda #756                    ; 84 BRR blocks, 252 triple handshakes
  bra _burst_bytes_known
_game_small_burst:
  pla
  rep #$20
  .ACCU 16
  cmp #127
  bcc _burst_bytes_known
  lda #126
''',1)
    needle='  lda #18\n  jsr Send\n'
    assert core.count(needle)==1
    core=core.replace(needle,'''  lda fx_upload
  beq _game_regular_burst
  cpy #0
  bne _game_regular_burst
  lda param+1
  ora stream_half
  sta param+1
  lda #25
  bra _game_burst_command
_game_regular_burst:
  lda #18
_game_burst_command:
  jsr Send
''',1)
    for suffix in ['MASK','GENERATION','FINAL']:
        core=core.replace('APU_STREAM_'+suffix,'APU_FX_'+suffix)
    begin=core.index('StreamReadGeneration:\n');end=core.index('StreamService:\n',begin)
    core=core[:begin]+'StreamReadGeneration:\n  lda $2142\n  rts\n'+core[end:]
    core=core.replace('  stz param\n  lda #3\n  sta param+1\n  jsr Pointer','  lda #$40\n  sta param\n  lda #3\n  sta param+1\n  jsr Pointer')
    core=core.replace('  lda #2\n  sta param\n  lda #3\n  sta param+1\n  jsr Pointer','  lda #$42\n  sta param\n  lda #3\n  sta param+1\n  jsr Pointer')
    core=core.replace('  beq _upload_burst\n','  bne +\n  jmp _upload_burst\n+:\n')
    core=core.replace('  bcc _upload_burst\n','  bcs +\n  jmp _upload_burst\n+:\n')
    core=core.replace('  jsr MusicUrgent\n','  lda fx_upload\n  beq +\n  jmp _upload_burst\n+:\n  jsr MusicUrgent\n',1)
    # The test ROM stops with error 12 when an effect's ring runs dry. In the
    # game that would also end the music's own transfers (Running Hell's
    # patterns), so only the effect ends and its voice goes back to the music.
    fatal='  lda #12\n  sta error\n  stz stream_active\n  lda #17\n  jmp Send\n'
    assert core.count(fatal)==1
    core=core.replace(fatal,'  lda stream_mask\n  sta $02CE\n  jmp ControlStopVoice\n')
    needle='  cpy effect_size\n  bcs _upload_done\n'
    assert core.count(needle)==1
    core=core.replace(needle,needle+'''  lda fx_upload
  beq +
  jmp _upload_burst
+:
  jsr GameFXTransferUrgent
  bcc +
  rts
+:
''')
    assert 'HALF_BYTES' not in core
    core=core.replace('Send:\n','''Send:
  pha
  cmp #15
  beq _async_raw_keeps_pointer
  cmp #21
  beq _async_raw_keeps_pointer
  lda #1
  sta aio_pointer_dirty
_async_raw_keeps_pointer:
  pla
''',1)
    core=core.replace('StreamService:\n','StreamServiceLegacy:\n',1)
    core=core.replace('  stz stream_half\n','  stz fx_work\n  stz stream_half\n',1)
    return core
