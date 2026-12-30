"""Replace editor markers with exact original breakable-block art."""
from pathlib import Path
import hashlib,json,subprocess
from convert_player_assets import indexed_png
from convert_sprite_assets import encode,decode
ROOT=Path(__file__).resolve().parents[2]
def generate():
    evidence=json.loads((ROOT/'port/upstream/gba-breakable.json').read_text())
    path=ROOT/'res/sprite/breakable.png'
    assert hashlib.sha256(path.read_bytes()).hexdigest()==evidence['png_sha256']
    w,h,rows,palette=indexed_png(path);assert (w,h)==(16,16)
    indices=tuple(v for row in rows for v in row);assert max(indices)<16
    data=encode(indices,16);assert decode(data,16)==indices
    colors=[0]+[(palette[i*3]>>3)|((palette[i*3+1]>>3)<<5)|((palette[i*3+2]>>3)<<10) for i in range(1,16)]
    source='/* Generated from original breakable.png; palette belongs to BG1. */\n#include "native_breakable.h"\n'
    source+='const uint8_t cs_breakable_tiles[128]={'+','.join(map(str,data))+'};\n'
    source+='const uint16_t cs_breakable_palette[16]={'+','.join(map(str,colors))+'};\n'
    target=ROOT/'src/native_breakable_data.c'
    if not target.exists() or target.read_text()!=source:target.write_text(source)
    out=ROOT/'out/native-breakable';out.mkdir(exist_ok=True)
    (out/'tiles.bin').write_bytes(data);(out/'palette.bin').write_bytes(b''.join(c.to_bytes(2,'little') for c in colors))
    result=dict(status='passed',upstream=evidence['commit'],png_sha256=evidence['png_sha256'],indices_verified=256,tiles_bytes=128,palette_bytes=32,c_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
    (out/'assets.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Breakable blocks:256 original indices,128 tile bytes,independent BG palette')
    return result
if __name__=='__main__':generate()
