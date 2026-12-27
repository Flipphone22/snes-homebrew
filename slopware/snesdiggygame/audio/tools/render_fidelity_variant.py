"""Patch experimental equal-size BRR banks into real SPC snapshots and execute them."""
import argparse,hashlib,json,os,subprocess
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser();p.add_argument('--banks',type=Path,required=True);p.add_argument('--name',required=True);p.add_argument('--solos',action='store_true');p.add_argument('--music-gain',type=int,choices=range(128));args=p.parse_args()
    audit=json.loads((BUILD/'artifact-audit.json').read_text())
    assert digest(BUILD/'engine.spc')==audit['engine_sha256'],'audit current baseline before variants'
    out=BUILD/'fidelity'/args.name;out.mkdir(parents=True,exist_ok=True)
    renderer=ROOT.parent.parent/'snes-Celeste/spc700/spc2wav.exe'
    if args.music_gain is not None:
        renderer=BUILD/'renderer/spc-host-render.exe'
        trace=out/'gain.csv'
        trace.write_text(f'half_cycle,port,value\n0,2,{args.music_gain}\n0,3,0\n0,1,7\n0,0,1\n')
    env=os.environ.copy();env['PATH']='C:/cygwin64/bin;'+env['PATH']
    captures=[]
    for track,seconds in [('my-street',220),('ognomo-7basement',35),('devhell1',50),('devhell2',25)]:
        names=[track]+([track+'-slot'+str(s) for s in range(6)] if args.solos else [])
        for name in names:
            source=BUILD/(name+'.spc');raw=bytearray(source.read_bytes());banks=[]
            for bank in audit['banks']:
                path=args.banks/(bank['track']+'.brr');data=path.read_bytes()
                original=(BUILD/'converted'/bank['track']/'samples.brr').read_bytes()
                assert len(data)==len(original)<=bank['bytes']
                address=256+bank['ram_start'];assert raw[address:address+len(data)]==original
                raw[address:address+len(data)]=data
                banks.append(dict(track=bank['track'],sha256=digest(path),bytes=len(data),ram_start=bank['ram_start']))
            spc=out/(name+'.spc');spc.write_bytes(raw);wav=out/(name+'.wav')
            cmd=[str(renderer),str(spc),*([str(trace)] if args.music_gain is not None else []),str(wav),str(seconds)]
            subprocess.run(cmd,env=env,check=True,timeout=60)
            captures.append(dict(track=track,name=name,baseline_spc_sha256=digest(source),spc_sha256=digest(spc),wav_sha256=digest(wav),banks=banks,command=cmd,renderer_sha256=digest(renderer)))
    (out/'captures.json').write_text(json.dumps(dict(captures=captures,listened=False,scope='Actual SPC/S-DSP playback; only equal-size resident sample banks patched, all engine bytes retained.'),indent=2)+'\n')

if __name__=='__main__':main()
