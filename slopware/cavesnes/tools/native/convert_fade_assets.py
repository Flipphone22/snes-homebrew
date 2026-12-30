"""Losslessly encode the original 16 diamond frames as SNES BG3 2bpp tiles."""
from pathlib import Path
import hashlib,json
from convert_player_assets import indexed_png
ROOT=Path(__file__).resolve().parents[2]

def generate():
    source=ROOT/'res/sprite/fade.png';w,h,pixels,palette=indexed_png(source)
    provenance=json.loads((ROOT/'port/upstream/gba-fade.json').read_text())
    assert hashlib.sha256(source.read_bytes()).hexdigest()==provenance['sha256']
    assert (w,h)==(256,16) and max(map(max,pixels))==1
    assert palette[3:6]==bytes([0,0,32])
    data=bytearray()
    for frame in range(16):
        for ty in range(2):
            for tx in range(2):
                for y in range(8):
                    data.extend([sum(pixels[ty*8+y][frame*16+tx*8+x]<<(7-x)for x in range(8)),0])
    assert len(data)==1024
    for frame in range(16):
        for y in range(16):
            for x in range(16):
                at=(frame*4+(y//8)*2+x//8)*16+(y%8)*2
                assert ((data[at]>>(7-x%8))&1)==pixels[y][frame*16+x]
    text='/* Generated losslessly from res/sprite/fade.png. */\n#include "native_fade.h"\nconst uint8_t cs_fade_tiles[1024]={\n'
    text+='\n'.join(','.join(map(str,data[i:i+32]))+','for i in range(0,len(data),32))+'\n};\n'
    target=ROOT/'src/native_fade_data.c'
    if not target.exists()or target.read_text()!=text:target.write_text(text)
    report=dict(status='passed',frames=16,tile_bytes=len(data),indices_verified=4096,cover_color=4096,source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),c_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
    out=ROOT/'out/native-fades';out.mkdir(exist_ok=True,parents=True)
    (out/'assets.json').write_text(json.dumps(report,indent=2)+'\n')
    return report
if __name__=='__main__':print(generate())
