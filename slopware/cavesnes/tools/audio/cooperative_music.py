"""Keep exact music ring uploads resumable at complete BRR packets."""
def adapt(source):
    def replace(old,new):
        nonlocal source
        assert source.count(old)==1,old
        source=source.replace(old,new,1)
    replace('MusicInit:\n','MusicInit:\n  stz music_work\n  stz music_partial\n')
    # The initial status can still be the boot signature or the previous
    # song's generation. Do not interpret its low bits as consumed new slots.
    # A real KON publishes a new trigger and resets the existing path to zero.
    replace('  lda $2140\n  lsr a\n  lsr a\n  lsr a\n  lsr a\n  lsr a\n  sta music_trigger\n',
            '  lda $2140\n  sta music_snapshot\n  and #31\n  sta music_generation\n  lda music_snapshot\n  lsr a\n  lsr a\n  lsr a\n  lsr a\n  lsr a\n  sta music_trigger\n')
    replace('  sta music_trigger\n  stz music_generation\n','  sta music_trigger\n  stz music_work\n  stz music_partial\n  stz music_generation\n')
    replace('_music_same_note:\n','''_music_same_note:
  lda music_work
  cmp #2
  bne +
  jmp _music_continue_refill
+:
''')
    replace('  bcs _music_prefilled\n  sta music_half\n  jsr MusicFill\n','  bcs _music_prefilled\n  sta music_half\n  lda #1\n  sta music_work\n  jsr MusicFill\n')
    replace('_music_prefill_ok:\n  inc music_prefill','''_music_prefill_ok:
  lda music_partial
  beq +
  rts
+:
  stz music_work
  inc music_prefill''')
    replace('  sta music_half\n  jsr MusicFill\n','  sta music_half\n  lda #2\n  sta music_work\n_music_continue_refill:\n  jsr MusicFill\n')
    replace('_music_refill_ok:\n  inc music_next_half','''_music_refill_ok:
  lda music_partial
  beq +
  rts
+:
  stz music_work
  inc music_next_half''')
    replace('_music_restart:\n  jmp MusicService','_music_restart:\n_music_piece_return:\n  rts')
    replace('  lda music_cache,x\n  cmp ptr\n','''  lda music_partial
  beq +
  ldy music_offset
  jmp _music_begin_burst
+:
  lda music_cache,x
  cmp ptr
''')
    replace('  jsr MusicChangedRange\n','''  lda music_previous
  ora music_previous+1
  ora music_previous+2
  bne +
  stz music_resident_table
  stz music_resident_table+1
  jmp _music_has_changes
+:
  jsr MusicChangedRange
''')
    replace('_music_has_changes:\n','''_music_has_changes:
  ; A partly replaced slot has no valid complete ROM image. Invalidate it
  ; before the first write so a retrigger cannot compare against stale bytes.
  ldx music_cache_index
  lda #0
  sta music_cache,x
  sta music_cache+1,x
  sta music_cache+2,x
  lda #1
  sta music_partial
''')
    replace('  cmp #65\n  bcc _music_burst_count_ready\n  lda #64','  cmp #10\n  bcc _music_burst_count_ready\n  lda #9')
    replace('''  jsr GameFXUrgent
  bcc +
  jmp _music_fill_return
+:
''','''  ; Return with a free port after one whole packet. The scheduler services
  ; SFX before the next packet, without recursively draining a music chunk.
  rep #$20
  .ACCU 16
  sty music_offset
  sep #$20
  .ACCU 8
''')
    replace('  jmp _music_begin_burst\n_music_upload_done:', '  clc\n  rts\n_music_upload_done:\n  stz music_partial')
    # The shared byte pump retains a whole packet while the SPC runs tracker
    # work, returning on a pending ACK instead of blocking the main thread.
    begin=source.index('_music_has_changes:\n');end=source.index('_music_cache_commit:\n',begin)
    source=source[:begin]+"""_music_has_changes:
  ldx music_cache_index
  lda #0
  sta music_cache,x
  sta music_cache+1,x
  sta music_cache+2,x
  lda ptr
  sta music_previous
  lda ptr+1
  sta music_previous+1
  lda ptr+2
  sta music_previous+2
  rep #$20
  .ACCU 16
  lda music_run_start
  sta music_offset
  sep #$20
  .ACCU 8
  lda #1
  sta music_partial
_music_begin_burst:
  jsr QueueMusicPacket
  clc
  rts
"""+source[end:]
    source=source.replace('MusicService:\n','MusicService:\n  lda aio_state\n  beq +\n  rts\n+:\n',1)
    replace('_music_blocks_ready:\n', '''_music_blocks_ready:
  stz music_run_start
  lda effect_size
  sta music_run_end
''')
    # A ring can contain 340 BRR blocks. Comparing both ends in one IRQ
    # exceeded its next timer deadline even though the byte pump was bounded.
    # States 2/3 retain the front/back scan; state 1 retains an upload.
    replace('  lda music_partial\n  beq +\n  ldy music_offset\n', '''  lda music_partial
  bpl +
  jmp _music_retry_delta
+:
  cmp #2
  bcc _music_scan_not_pending
  jsr MusicScanRange
  lda music_partial
  beq +
  jmp _music_scan_yield
+:
  bcs +
  jmp _music_has_changes
+:
  jmp _music_cache_commit
_music_scan_not_pending:
  lda music_partial
  beq +
  ldy music_offset
''')
    replace('  jsr MusicChangedRange\n  bcc _music_has_changes\n', '''_music_retry_delta:
  jsr MusicChangedRange
  lda music_partial
  bne _music_scan_yield
  bcc _music_has_changes
''')
    replace('_music_has_changes:\n', '''_music_scan_yield:
  clc
  rts
_music_has_changes:
''')
    begin=source.index('MusicChangedRange:\n')
    end=source.index('MusicFindResident:\n',begin)
    source=source[:begin]+'''MusicChangedRange:
  jsr MusicDeltaRange
  lda music_partial
  bpl +
  clc
  rts
+:
  bcs _music_delta_fallback
  stz music_partial
  rep #$20
  .ACCU 16
  lda music_run_blocks
  sep #$20
  .ACCU 8
  beq _music_scan_identical
  clc
  rts
_music_delta_fallback:
  stz music_resident_table
  stz music_resident_table+1
  rep #$20
  .ACCU 16
  stz music_run_start
  ldy #MUSIC_SIZE
  lda (music_desc),y
  sta music_run_end
  sep #$20
  .ACCU 8
  lda #2
  sta music_partial
MusicScanRange:
  ; This scratch counter has no live resident-copy owner during a scan.
  lda #16
  sta music_resident_left
  lda music_partial
  cmp #3
  beq _music_scan_back
  ldy music_run_start
_music_scan_front:
  jsr AsyncTimeRemaining
  bcs _music_scan_pending
  rep #$20
  .ACCU 16
  ldx #4
_music_compare_front_words:
  lda [ptr],y
  cmp [music_previous],y
  bne _music_front_word_difference
  iny
  iny
  dex
  bne _music_compare_front_words
  sep #$20
  .ACCU 8
  lda [ptr],y
  cmp [music_previous],y
  bne _music_front_difference
  iny
  rep #$20
  .ACCU 16
  lda music_run_start
  clc
  adc #9
  sta music_run_start
  dec music_run_blocks
  sep #$20
  .ACCU 8
  beq _music_scan_identical
  dec music_resident_left
  bne _music_scan_front
_music_scan_pending:
  clc
  rts
_music_scan_identical:
  stz music_partial
  sec
  rts
_music_front_word_difference:
  sep #$20
  .ACCU 8
_music_front_difference:
  lda #3
  sta music_partial
_music_scan_back:
  jsr AsyncTimeRemaining
  bcs _music_scan_pending
  rep #$20
  .ACCU 16
  lda music_run_end
  sec
  sbc #9
  tay
  sep #$20
  .ACCU 8
  rep #$20
  .ACCU 16
  ldx #4
_music_compare_back_words:
  lda [ptr],y
  cmp [music_previous],y
  bne _music_back_word_difference
  iny
  iny
  dex
  bne _music_compare_back_words
  sep #$20
  .ACCU 8
  lda [ptr],y
  cmp [music_previous],y
  bne _music_range_ready
  iny
  rep #$20
  .ACCU 16
  lda music_run_end
  sec
  sbc #9
  sta music_run_end
  dec music_run_blocks
  sep #$20
  .ACCU 8
  dec music_resident_left
  bne _music_scan_back
  bra _music_scan_pending
_music_back_word_difference:
  sep #$20
  .ACCU 8
_music_range_ready:
  stz music_partial
  clc
  rts

'''+source[end:]
    replace('  lda #4\n  jsr Send\n  rts\n','  jmp ControlStopMusic ; queue the fault stop, never wait inside an IRQ\n')
    return source
