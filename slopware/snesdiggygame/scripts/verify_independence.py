"""Check the current content boundary; not a legal or clean-room certification."""
import hashlib, json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def check():
    retired = ('assets/original', 'assets/extracted', 'assets/comparison',
               'analysis', 'spc700', 'python/extract_assets.py',
               'python/compare_art.py', 'src/assets/audio.bin', 'src/assets/audio.h')
    for name in retired:
        assert not (ROOT/name).exists(), 'Retired input remains: '+name
    assert not list(ROOT.rglob('*.p8')), 'Cartridge source remains in working tree'
    assert not list(ROOT.rglob('*.p8.png')), 'Cartridge image remains in working tree'
    banned = ('auroralite','incediolite','horrolite','mytholite','toxium','royalite',
              'infernalite','microdigdeep','grandahl','p8_music_data',
              'assets/original','assets/extracted')
    files = []
    for name in ('src','shared','python','audio/engine','audio/host'):
        for path in sorted((ROOT/name).rglob('*')):
            if path.suffix not in ('.c','.h','.s','.inc','.ld','.py'):continue
            data=path.read_bytes()
            text=data.decode('utf-8').lower()
            for token in banned:
                assert token not in text, f'Retired content {token} in {path}'
            files.append({'file':path.relative_to(ROOT).as_posix(),
                          'sha256':hashlib.sha256(data).hexdigest()})
    return {'scope':'Current authored runtime/build sources and retired asset paths; no legal certification.',
            'retired_paths_absent':list(retired),'sources':files}

if __name__=='__main__':
    result=check()
    out=ROOT/'build';out.mkdir(exist_ok=True)
    (out/'independence-check.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS independent content/build boundary:',len(result['sources']),'source files')
