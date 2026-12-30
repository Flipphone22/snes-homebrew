"""Strict six-MiB raw audio allocation; original music bytes remain unchanged."""
from pathlib import Path
import argparse,re,sys
import audio_source_map
import build_game_audio as audio
import build_game_spc as spc
import build_song_receiver as receiver

if __name__=='__main__':
    parser=argparse.ArgumentParser(add_help=False)
    # Current C and ASM builds end belowE7A300. Preserve7KiB of linker
    # growth room while returning one unused4KiB page to raw audio spans.
    parser.add_argument('--native-rom-end',type=lambda value:int(value,0),default=0xe7c000)
    parser.add_argument('--audio-directory',default='audio-game-six-mib')
    a,remaining=parser.parse_known_args();sys.argv=[sys.argv[0],*remaining]
    if not re.fullmatch(r'[A-Za-z0-9_-]+',a.audio_directory):parser.error('invalid audio directory name')
    out=Path(__file__).resolve().parents[2]/'out'/a.audio_directory
    out.mkdir(exist_ok=True);audio.OUT=spc.OUT=receiver.OUT=out
    audio.VIRTUAL_SOURCES=True;audio_source_map.OVERLAP=True
    audio.COMPACT_LAYOUT=dict(rom_bytes=0x600000,native_rom_end=a.native_rom_end,
                             delta_base=0x5f8000,delta_reserved_bytes=19132)
    audio.build_spc=lambda:spc.build(resident_start=True)
    audio.main()
