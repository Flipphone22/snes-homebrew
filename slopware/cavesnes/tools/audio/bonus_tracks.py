"""Prepare GBA bonus music without changing the canonical harness package."""
from pathlib import Path
import hashlib,json,re,subprocess
from gaussian_policy import POLICY,inspect
from percussion_image import prepare

ROOT=Path(__file__).resolve().parents[2]
NAMES=('PierWalk','PeopleOfTheRoot','WindFortress')

def append(manifest,apu,out):
    provenance=json.loads((ROOT/'audio/bonus-sources.json').read_text())
    for name in NAMES:
        assert hashlib.sha256((ROOT/'res'/f'{name}.it').read_bytes()).hexdigest()==provenance['tracks'][name]['sha256']
    assert not any(r['name'] in NAMES for r in manifest['songs'])
    assert manifest['songs'][41]['name']=='SFX ONLY' # retain existing indices
    for name in NAMES:
        directory=out/'bonus'/name;directory.mkdir(parents=True,exist_ok=True)
        if name!='WindFortress':
            source=ROOT/'out/audio-percussion'/name
            plan=json.loads((source/'plan.json').read_text())['report']
            encoded=json.loads((source/'encoded.json').read_text())
            assert plan['steady_loop_bit_exact'] and plan['stereo_difference']==0
            assert encoded['gaussian_policy']==POLICY
            assert encoded['encoder_source_sha256']==hashlib.sha256((ROOT/'tools/audio/encode_percussion.cpp').read_bytes()).hexdigest()
            assert encoded['source_clip_samples']==0 and encoded['constrained_fit_frames']==0
            assert encoded['pool_sha256']==hashlib.sha256((source/'percussion-pool.bin').read_bytes()).hexdigest()
            assert encoded['input_pcm_sha256']==hashlib.sha256((source/'percussion.f32').read_bytes()).hexdigest()
            for file in ('melody.it','encoded.json','plan.json','percussion.brr-rows','percussion-pool.bin'):
                (directory/file).write_bytes((source/file).read_bytes())
            image,music=prepare(name,apu,directory)
            budget=music['spc_bytes']
            record=dict(name=name,status='experimental',music_stream=music,bonus_adaptation=dict(
                native_channels=plan['native_melody_channels'],bus_channels=plan['percussion_channels'],
                mono_difference=0,steady_loop_bit_exact=True,gaussian_policy=POLICY,
                pool_sha256=encoded['pool_sha256'],source_clip_samples=0,constrained_fit_frames=0))
        else:
            target=directory/'music.spc'
            result=subprocess.run([str(ROOT/'tools/smconv-faithful/smconv'),'-V','-o',str(target),
                str(ROOT/'res'/f'{name}.it')],capture_output=True,text=True)
            log=result.stdout+result.stderr;(directory/'conversion.log').write_text(log)
            assert result.returncode==0,log
            policy=inspect(log)
            match=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=0 free=(-?\d+)',log)
            assert match,log
            budget=dict(zip(('module','sources','echo','free'),map(int,match.groups())))
            image=bytearray(target.read_bytes()[256:65792])
            record=dict(name=name,status='converted',gaussian=policy)
        top=0xff00-budget['echo']
        path=directory/'source-image.bin';path.write_bytes(image)
        record.update(bank=193+len(manifest['songs']),cache_start=(top-budget['free']+17)&~1,
            cache_end=top-16,free_mask=image[0x1e00+0x26c],bonus_source=str(path),
            source_sha256=hashlib.sha256((ROOT/'res'/f'{name}.it').read_bytes()).hexdigest(),
            image_sha256=hashlib.sha256(image).hexdigest())
        manifest['songs'].append(record)
    manifest['bonus_tracks']=list(NAMES)
