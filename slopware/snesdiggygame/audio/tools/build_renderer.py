"""Build the test-only SPC emulator host-replay renderer from pinned sources."""
import hashlib,json,os,subprocess,urllib.request
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build/renderer'

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def build_renderer():
    BUILD.mkdir(parents=True,exist_ok=True)
    manifest=json.loads((ROOT/'tools/renderer-vendor.json').read_text())
    vendor=BUILD/'vendor';vendor.mkdir(exist_ok=True)
    files={}
    for name,expected in manifest['files'].items():
        dest=vendor/Path(name).name
        if not dest.exists():
            url=f"https://raw.githubusercontent.com/libgme/game-music-emu/{manifest['revision']}/{name}"
            with urllib.request.urlopen(url,timeout=30) as response:body=response.read()
            assert hashlib.sha256(body).hexdigest()==expected,(name,'download hash mismatch')
            dest.write_bytes(body)
        assert digest(dest)==expected,(dest,'cached vendor source hash mismatch')
        files[str(dest)]=expected
    cc=Path(os.environ.get('SPC_RENDER_CXX','C:/msys64/mingw64/bin/g++.exe'))
    sources=[ROOT/'tools/host_render.cpp',*[vendor/n for n in ('Snes_Spc.cpp','Spc_Cpu.cpp','Spc_Dsp.cpp','Spc_Filter.cpp')]]
    exe=BUILD/'spc-host-render.exe'
    cmd=[str(cc),'-O2','-std=c++11','-static','-DBLARGG_LITTLE_ENDIAN=1','-DBLARGG_BUILD_DLL=1','-DSPC_MORE_ACCURACY=1',
        '-I'+str(vendor),*[str(p) for p in sources],'-o',str(exe)]
    env=os.environ.copy();env['PATH']=str(cc.parent)+os.pathsep+env.get('PATH','')
    subprocess.run(cmd,check=True,env=env)
    files[str(sources[0])]=digest(sources[0])
    report=dict(command=cmd,compiler_version=subprocess.check_output([cc,'--version'],text=True,env=env),
        compiler_sha256=digest(cc),renderer_sha256=digest(exe),files=files,vendor=manifest,
        emulation='Game_Music_Emu SPC700 with SPC_MORE_ACCURACY=1 and its fast S-DSP, plus SPC_Filter')
    (BUILD/'build-report.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Built actual-SPC host replay renderer:',exe)
    return exe

if __name__=='__main__':build_renderer()
