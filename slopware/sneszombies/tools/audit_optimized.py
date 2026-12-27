"""Check all native branch displacements using the accepted Linux assembler."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib,json,re,subprocess
from elf32 import read
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/optimized/branch-audit';OUT.mkdir(exist_ok=True)
accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text()
tool=re.search(r'^toolchain\s*=\s*(.*?)\s{2}',accepted,re.M)[1]
def linux(p):
 s=str(Path(p).resolve()).replace('\\','/');return '/mnt/'+s[0].lower()+s[2:]
def check(src):
 text=re.sub(r'\.L(\w+)',r'audit_local_\1',src.read_text());lines=[];branches=[]
 for number,line in enumerate(text.splitlines(),1):
  m=re.match(r'\s*(b(?:cc|cs|eq|mi|ne|pl|ra|vc|vs))\s+(audit_local_\w+)\s*(?:;.*)?$',line)
  if m:
   marker='audit_branch_'+str(len(branches));lines.append(marker+':');branches.append((marker,m[2],number))
  lines.append(line)
 if not branches:return 0
 path=OUT/src.name;path.write_text('\n'.join(lines)+'\n')
 subprocess.run(['wsl','-d','Ubuntu','--cd',linux(ROOT),'--',linux(Path(tool)/'clang'),'--config='+linux(ROOT/'toolchains/native-sdk/bin/zombies-legacy.cfg'),'-mcpu=mosw65816','-c',linux(path),'-o',linux(path.with_suffix('.o'))],capture_output=True,check=True)
 _,symbols,_=read(path.with_suffix('.o'))
 for marker,target,number in branches:
  delta=symbols[target]-symbols[marker]-2
  assert -128<=delta<=127,f'{src.name}:{number}: branch {delta} to {target}'
 return len(branches)
with ThreadPoolExecutor(max_workers=4)as pool:
 count=sum(pool.map(check,sorted((ROOT/'platform').glob('*.s'))+[ROOT/'build/enemy-batch.s']))
print('PASS',count,'native branch displacements')
files=sorted((ROOT/'platform').glob('*.s'))+[ROOT/'build/enemy-batch.s']
(ROOT/'build/optimized/branch-audit-report.json').write_text(json.dumps({'status':'passed','branches':count,'sources':{str(p.relative_to(ROOT)).replace('\\','/'):hashlib.sha256(p.read_bytes()).hexdigest()for p in files}},indent=2)+'\n')
