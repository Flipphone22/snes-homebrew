"""Execute all Balrog start orders and prove the bounded tail is unheard."""
from pathlib import Path
import hashlib,json,subprocess,math
from itfile import ITFile
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'out/audio-views';BASE=0x1e00

def main():
    report=json.loads((OUT/'BalrogTheme.json').read_text())
    module=ITFile(ROOT/'res/BalrogTheme.it');orders=[p for p in module.order_list if p<254]
    trimmed=(OUT/'BalrogTheme.ram').read_bytes();full=(OUT/'BalrogTheme-untrimmed.ram').read_bytes()
    header=(OUT/'BalrogTheme.paging-input').read_bytes()[:256]
    seconds=2*sum(len(module.patterns[p]) for p in orders)*module.initial_speed*2.5/module.initial_tempo+.5
    blocks=math.ceil(seconds*32000/1024);checks=[]
    for entry in range(len(orders)):
        outputs=[]
        for label,data in [('trimmed',trimmed),('full',full)]:
            ram=bytearray(data)
            # Dry comparison removes the deliberately oversized reference's
            # echo/sample overlap. The shipped image retains its full echo.
            ram[BASE+0x13:BASE+0x16]=bytes(3);ram[BASE+0x1f]=0
            rotated=orders[entry:]+orders[:entry]
            ram[BASE+0x20:BASE+0x20+200]=bytes(rotated+[255]*(200-len(rotated)))
            spc=OUT/('%s-entry%d.spc'%(label,entry));spc.write_bytes(header+ram+bytes(256))
            target=spc.with_suffix('.ram')
            subprocess.run([str(ROOT/'out/audio-driver/spc-runner'),str(spc),str(target),str(blocks)],check=True)
            outputs.append(Path(str(target)+'.pcm').read_bytes())
        assert outputs[0]==outputs[1],('audible bounded-tail difference',entry)
        assert any(outputs[0]),'silent comparison'
        checks.append(dict(start_order=entry,seconds=blocks*1024/32000,stereo_frames=blocks*1024,
                           max_pcm_error=0,pcm_sha256=hashlib.sha256(outputs[0]).hexdigest()))
    report.update(status='tail-bound-and-shared-views-qualified',dry_all_order_comparisons=checks,
                  limitations='The dry equality checks isolate removal of the unused hat tail. Offset-entry encoding preserves the PCM loop sequence before normal BRR quantization; it is not a claim of bit-identical audio against the previous independently encoded aliases. Hardware echo is retained in the shipped snapshot.')
    (OUT/'qualification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(status=report['status'],saved_bytes=report['saved_bytes'],free_bytes=report['spc_bytes']['free'],comparisons=checks),indent=2))

if __name__=='__main__':main()
