"""Build the transient, stack-free SPC scatter receiver; no song is reencoded."""
from pathlib import Path
import hashlib,re,subprocess
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'out/audio-game'
WLA=ROOT.parent/'reference/wla-build/binaries'
def build():
    source=ROOT/'audio/game/song_receiver.asm'
    subprocess.run([str(WLA/'wla-spc700'),'-o',str(OUT/'song-receiver.o'),str(source)],check=True)
    (OUT/'song-receiver.link').write_text('[objects]\n'+str(OUT/'song-receiver.o')+'\n')
    subprocess.run([str(WLA/'wlalink'),'-b','-S',str(OUT/'song-receiver.link'),str(OUT/'song-receiver.bin')],check=True)
    symbols={name:int(at,16)for at,name in re.findall(r'00:([0-9a-fA-F]+) (\S+)',(OUT/'song-receiver.sym').read_text())}
    body=(OUT/'song-receiver.bin').read_bytes()
    # IPL initializes SP=$EF. Execution is a jump, and the SPC has no timer
    # interrupt stack frames. The receiver never calls/pushes/returns; keep
    # eight top stack bytes untouched until it jumps to the normal driver.
    assert not re.search(r'^\s*(?:call|pcall|tcall|push|pop|brk|ret|reti)\b',source.read_text(),re.M|re.I)
    assert symbols['SongReceiver']==0x100 and symbols['SongReceiverEnd']<=0x1e8
    assert len(body)==symbols['SongReceiverEnd']-0x100
    return dict(start=0x100,end=symbols['SongReceiverEnd'],bytes=len(body),sha256=hashlib.sha256(body).hexdigest(),symbols=symbols)
if __name__=='__main__':print(build())
