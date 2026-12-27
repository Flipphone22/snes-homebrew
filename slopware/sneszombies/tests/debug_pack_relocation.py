"""Two-update byte oracle for native code relocation (fast debugging only)."""
from pathlib import Path
import hashlib,os,shutil,subprocess
from run_multicart_perf import ROOT,mapping,lua_symbols,run
p=ROOT/'build/relocation-check';p.mkdir(exist_ok=True)
lua_symbols(p/'symbols.lua',mapping(ROOT/'build/optimized/SNESZombies.map'))
s=(ROOT/'tests/matched_perf.lua').read_text().replace("root..'/build/matched-symbols.lua'",repr((p/'symbols.lua').as_posix()))
s=s.replace('==480','==2').replace('#flags==480','#flags==2')
s=s.replace("root..'/build/'..output[1]",repr(p.as_posix()+'/')+'..output[1]')
s=s.replace('frame=frame+1;assert',"if r(s.ready)==1 then frame=frame+1 end;assert")
(p/'fixture.lua').write_text(s);shutil.copyfile(ROOT/'build/optimized/SNESZombies.sfc',p/'quick.sfc')
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=ROOT.as_posix();run(p/'fixture.lua',p/'quick.sfc',env)
src=(ROOT/'tests/matched_reference.c').read_text().replace('t<480','t<2');(p/'ref.c').write_text(src.replace('#include "../src/game.c"','#include "../../src/game.c"'))
cc='C:/msys64/mingw64/bin/gcc.exe';env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc',str(p/'ref.c'),'src/game_ui.c','src/cold.c','src/save.c','-o',str(p/'ref.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(p/'ref.exe'),str(p/'matched-initial.bin'),str(p/'portable.bin'),str(p/'matched-renders.bin')],env=env,check=True)
a=(p/'matched-states.bin').read_bytes();b=(p/'portable.bin').read_bytes();diff=[(i//3786,i%3786,x,b[i])for i,x in enumerate(a)if x!=b[i]]
print('differing bytes',len(diff),diff[:70]);assert not diff
print('PASS two-update native relocation oracle')
