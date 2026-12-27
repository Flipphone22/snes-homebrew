"""Compare Python BRR arithmetic and loops with an instrumented pinned S-DSP.

The external emulator's decoder is unchanged: one callback copies its decoded
samples before interpolation. Vendor originals are hash checked and untouched.
"""
import hashlib,json,os,random,struct,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import brr as codec

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    out=ROOT/'build/fidelity/brr-dsp-test';out.mkdir(parents=True,exist_ok=True)
    vendor=ROOT/'build/renderer/vendor'
    manifest=json.loads((ROOT/'tools/renderer-vendor.json').read_text())
    for name,sha in manifest['files'].items():assert digest(vendor/Path(name).name)==sha
    original=vendor/'Spc_Dsp.cpp';source=original.read_text()
    needle='pos [brr_buf_size] = pos [0] = s;'
    assert source.count(needle)==1
    patched=out/'Spc_Dsp.cpp'
    patched.write_text('extern void capture_brr_sample(int);\n'+source.replace(needle,needle+' if (v == m.voices) capture_brr_sample(s);'))
    cc=Path('C:/msys64/mingw64/bin/g++.exe');exe=out/'brr-dsp-probe.exe'
    command=[str(cc),'-O2','-static','-DBLARGG_LITTLE_ENDIAN=1','-DBLARGG_BUILD_DLL=1','-DSPC_MORE_ACCURACY=1','-I'+str(vendor),str(ROOT/'tests/brr_dsp_probe.cpp'),str(patched),'-o',str(exe)]
    env=os.environ.copy();env['PATH']=str(cc.parent)+os.pathsep+env.get('PATH','')
    subprocess.run(command,env=env,check=True)
    # Distinctive filter-zero prefix establishes sample alignment and zero
    # history before each vector, independently of DSP KON startup latency.
    prefix=bytes([0xc2,0x12,0x34,0x56,0x7a,0xbc,0xde,0xf1,0x00])
    prefix_pcm=codec.decode(prefix);rows=[]
    def check(name,data,loop=None):
        decoded=codec.decode(data);expected=prefix_pcm+decoded
        if loop is not None:
            expected+=codec.decode(data[loop:],(decoded[-1],decoded[-2]))*2
        else:
            loop=0;data=bytearray(data);data[-9]|=3;data=bytes(data)
        path=out/(name+'.brr');path.write_bytes(prefix+data)
        pcm=path.with_suffix('.pcm')
        subprocess.run([str(exe),str(path),str(9+loop),str(pcm),str(len(expected))],check=True,env=env)
        actual=list(struct.unpack('<'+'h'*(pcm.stat().st_size//2),pcm.read_bytes()))
        starts=[i for i in range(min(64,len(actual))) if actual[i:i+16]==prefix_pcm]
        assert len(starts)==1,(name,'cannot locate unique KON prefix',starts)
        actual=actual[starts[0]:starts[0]+len(expected)]
        assert actual==expected,(name,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        rows.append(dict(name=name,frames=len(expected),brr_sha256=digest(path),decoded_sha256=hashlib.sha256(struct.pack('<'+'h'*len(expected),*expected)).hexdigest()))
    rng=random.Random(700)
    for kind in range(4):
        for shift in range(16):
            # Vary history, sign, saturation and wrap, including reserved ranges.
            data=bytearray()
            for block in range(24):
                data.append((shift<<4)|(kind<<2)|(3 if block==23 else 2))
                data.extend(rng.randrange(256) for _ in range(8))
            check(f'filter{kind}-range{shift}',bytes(data))
    audit=json.loads((ROOT/'build/artifact-audit.json').read_text())
    for bank in audit['banks']:
        track=bank['track'];report=json.loads((ROOT/'build/converted'/track/'report.json').read_text())
        data=(ROOT/'build/converted'/track/'samples.brr').read_bytes()
        for sample in report['samples']:
            if not sample['bytes']:continue
            start=sample['start'];loop=sample['loop']
            check(f"{track}-{sample['instrument']}-{sample['sample']}",data[start:start+sample['bytes']],None if loop is None else loop-start)
    report=dict(vendor=manifest,compiler_command=command,probe_sha256=digest(exe),original_decoder_sha256=digest(original),instrumented_decoder_sha256=digest(patched),cases=rows,total_frames=sum(r['frames'] for r in rows))
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS independent S-DSP BRR reconstruction:',len(rows),'cases,',report['total_frames'],'samples')

if __name__=='__main__':main()
