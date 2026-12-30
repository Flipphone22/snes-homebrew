; FamiStudio's sound engine, built from famistudio_config.s and famistudio_ca65.s:
;   ca65 -g famistudio_config.s -o engine.o
;   ld65 -C famistudio_link.cfg engine.o -o famistudio_engine.bin -Ln famistudio_engine.labels
; It has to be at the start of the bank, at $8000. Its variables are at $F0-$F7 and
; from $0100, at the bottom of the hardware stack's page.

.section .prg_rom_5,"a"

.globl famistudio_engine_start
famistudio_engine_start:
.incbin "src/assets/famistudio_engine.bin"

; Its functions, from the labels file
.globl famistudio_init
.set famistudio_init, famistudio_engine_start + 0x0000

.globl famistudio_music_stop
.set famistudio_music_stop, famistudio_engine_start + 0x0058

.globl famistudio_music_play
.set famistudio_music_play, famistudio_engine_start + 0x00BA

.globl famistudio_music_pause
.set famistudio_music_pause, famistudio_engine_start + 0x0127

.globl famistudio_update
.set famistudio_update, famistudio_engine_start + 0x0181

.globl famistudio_sfx_init
.set famistudio_sfx_init, famistudio_engine_start + 0x05E0

.globl famistudio_sfx_play
.set famistudio_sfx_play, famistudio_engine_start + 0x061A
