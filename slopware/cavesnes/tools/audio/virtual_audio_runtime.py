"""Opt-in raw source mapping and ACK-overlapped triple prefetch.

The existing sender remains the default. This adapter asserts the exact input
sites, preserves the port protocol and exact tails, and retains the scanner.
"""


def once(source, old, new):
    assert source.count(old)==1, ('virtual sender input changed',old[:80],source.count(old))
    return source.replace(old,new,1)


def adapt(source, root, out):
    source=(out/'virtual_sources.inc').read_text()+source
    start=source.index('  lda #$FFFF\n  sta aio_packet_end\n')
    start=source.rfind('  rep #$20\n',0,start)
    end=source.index('_aio_patch_position_ready:\n',start)
    source=source[:start]+'''  lda aio_owner
  cmp #5
  bne _vm_patch_owner
  lda aio_patch
  bit #$20
  bne _aio_patch_position_ready ; music burst packet: any length, no patch byte
_vm_patch_owner:
  lda aio_patch
  bit #$40
  bne _aio_patch_position_ready
  rep #$20
  .ACCU 16
  lda temporary
  cmp aio_remaining
  sep #$20
  .ACCU 8
  bne _vm_not_last_packet
  lda aio_patch
  and #1
  beq _aio_patch_position_ready
  ora #128
  sta aio_patch
  bra _aio_patch_position_ready
_vm_not_last_packet:
  lda aio_patch
  and #1
  sta aio_patch
'''+source[end:]
    start=source.index('SongSendLiteral:\n')
    end=source.index('SongLiteralAck:\n',start)
    source=source[:start]+'''SongSendLiteral:
  ldy draw_cursor
  jsr VMMapPtr
  rep #$20
  .ACCU 16
  lda ipl_length
  sec
  sbc draw_cursor
  cmp #3
  sep #$20
  .ACCU 8
  bcc VMSongTail
  jsr VMPrefetchPtr
  lda #3
  sta aio_triples
  lda #13
  sta.w song_phase
  jmp VMSongEmit
VMSongTail:
  jsr VMReadPtr8
  sta $2140
  lda #1
  sta aio_triples
  iny
  cpy ipl_length
  bcs _song_literal_pad
  jsr VMReadPtr8
  sta $2142
  inc aio_triples
  bra _song_literal_pad_last
_song_literal_pad:
  stz $2142
_song_literal_pad_last:
  stz $2143
_song_literal_ready:
  jsr AsyncCommandToken
  lda #13
  sta.w song_phase
  jmp SongAgain
VMSongEmit:
  lda vm_prefetch0
  sta $2140
  lda vm_prefetch1
  sta $2142
  lda vm_prefetch2
  sta $2143
  lda #3
  sta aio_triples
  inc sequence
  bne +
  inc sequence
+:
  lda sequence
  sta $2141
  rep #$20
  .ACCU 16
  lda ipl_length
  sec
  sbc draw_cursor
  cmp #6
  sep #$20
  .ACCU 8
  bcc VMSongNoNext
  rep #$20
  .ACCU 16
  tya
  clc
  adc #3
  tay
  sep #$20
  .ACCU 8
  jsr VMPrefetchPtr
VMSongNoNext:
  ldx #64
  lda sequence
-:
  cmp $2141
  bne +
  jmp SongLiteralRetire
+:
  dex
  bne -
  jmp SongReturn
'''+source[end:]
    start=source.index('  ldy draw_cursor\n  lda [ptr],y\n',source.index('SongLiteralRetire:\n'))
    end=source.index('SongFillAck:\n',start)
    source=source[:start]+'  ldy draw_cursor\n  jmp VMSongEmit\n'+source[end:]

    # Preserve the legacy raw APIs as well. Metadata reads keep their ordinary
    # direct path; only these routines read payload bytes through ptr.
    for begin,end in [('TransferBytes:\n','StreamFill:\n'),('StreamFill:\n','MusicInit:\n')]:
        if begin not in source:
            continue
        start=source.index(begin)
        stop=source.find(end,start)
        assert stop>=0, ('legacy source reader extent changed',begin,end)
        segment=source[start:stop]
        segment=segment.replace('  lda [ptr],y\n','  jsr VMReadPtr8\n')
        source=source[:start]+segment+source[stop:]
    for label in ['front','back']:
        old=f'_music_compare_{label}_words:\n  lda [ptr],y\n  cmp [music_previous],y\n'
        new=f'''_music_compare_{label}_words:
  sep #$20
  .ACCU 8
  jsr AsyncScanTimeRemaining
  bcc +
  jmp _music_scan_pending
+:
  rep #$20
  .ACCU 16
  jsr VMCompareWord
'''
        source=once(source,old,new)
    assert source.count('  lda [ptr],y\n  cmp [music_previous],y\n')==2
    source=source.replace('  lda [ptr],y\n  cmp [music_previous],y\n','''  jsr AsyncScanTimeRemaining
  bcc +
  jmp _music_scan_pending
+:
  jsr VMCompareByte
''')
    source=once(source,'_packed_literal:\n  lda [ptr],y\n','_packed_literal:\n  jsr VMReadPtr8\n')
    stop=source.rfind('.ENDS\n')
    assert stop>=0
    return source[:stop]+(root/'audio/game/virtual_sources.inc').read_text()+'\n'+source[stop:]
