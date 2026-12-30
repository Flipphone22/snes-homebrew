"""Build resident-start development assets without replacing game/test assets.

The opt-in CPU runtime loads ordinary music cooperatively and retains the
IPL fallback for streamed-music transitions. These development artifacts
remain separate from the qualified playable release.
"""
from pathlib import Path
import sys
import build_game_audio as audio
import build_game_spc as spc
import build_song_receiver as receiver

if __name__=='__main__':
    assert len(sys.argv[1:])==len(set(sys.argv[1:])) and set(sys.argv[1:])<=set(['--bonus-tracks','--runtime-only']),'unsupported audio build option'
    out=Path(__file__).resolve().parents[2]/'out/audio-game-resident'
    out.mkdir(exist_ok=True)
    audio.OUT=spc.OUT=receiver.OUT=out
    audio.build_spc=lambda:spc.build(resident_start=True)
    audio.main()
