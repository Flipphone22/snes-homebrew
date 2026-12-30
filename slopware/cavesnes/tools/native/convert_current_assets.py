"""Preserve upstream current indices in complete native 16x16 4bpp images."""
from pathlib import Path
from PIL import Image
import hashlib,json
from convert_sprite_assets import encode,decode
ROOT=Path(__file__).resolve().parents[2]
def generate():
    provenance=json.loads((ROOT/'port/upstream/gba-wind.json').read_text());frames=[];inputs={};pixels=0
    for name in ['wind_h.png','wind_v.png']:
        path=ROOT/'res'/name;relative=path.relative_to(ROOT).as_posix()
        inputs[relative]=hashlib.sha256(path.read_bytes()).hexdigest();assert inputs[relative]==provenance['inputs'][relative]
        image=Image.open(path);assert image.mode=='P' and image.size==(128,16)
        raw=list(image.getdata());assert max(raw)<16
        for frame in range(8):
            indices=tuple(raw[y*128+frame*16+x] for y in range(16) for x in range(16))
            data=encode(indices,16);assert decode(data,16)==indices
            frames.append(data);pixels+=256
    text='/* Generated from pinned GBA wind art; use the stage palette. */\n#include "native_current.h"\nconst uint8_t cs_current_tiles[16][128]={\n'
    text+=',\n'.join('{'+','.join(map(str,data))+'}' for data in frames)+'\n};\n'
    target=ROOT/'src/native_current_data.c'
    if not target.exists() or target.read_text()!=text:target.write_text(text)
    out=ROOT/'out/native-currents';out.mkdir(exist_ok=True)
    (out/'assets.json').write_text(json.dumps(dict(status='passed',upstream=provenance['commit'],inputs=inputs,frames=16,bytes=2048,indices_verified=pixels,c_sha256=hashlib.sha256(target.read_bytes()).hexdigest()),indent=2)+'\n')
    print('Currents:16 exact-index frames,2048 ROM bytes,4096 indices verified; existing stage palette')
if __name__=='__main__':generate()
