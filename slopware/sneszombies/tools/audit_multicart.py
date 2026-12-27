from pathlib import Path
import hashlib,json,re,subprocess,sys
sys.path.insert(0,str(Path(__file__).resolve().parent));from elf32 import read
r=Path(__file__).resolve().parents[1];s=(r/'multicart/loader.s').read_text();s=re.sub(r'\.L(\w+)',r'audit_\1',s);records=[];lines=[]
for line in s.splitlines():
 m=re.match(r'\s*(b(?:cc|cs|eq|mi|ne|pl|ra|vc|vs))\s+(\w+)\s*$',line)
 if m:label='audit_branch_'+str(len(records));lines.append(label+':');records.append((label,m[2]))
 lines.append(line)
p=r/'build/multicart/audit.s';p.write_text('\n'.join(lines)+'\n');accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text();tool=re.search(r'^toolchain\s*=\s*(.*?)\s{2}',accepted,re.M)[1]
def linux(x):s=str(Path(x).resolve()).replace('\\','/');return'/mnt/'+s[0].lower()+s[2:]
subprocess.run(['wsl','-d','Ubuntu','--cd',linux(r/'multicart'),'--',linux(Path(tool)/'clang'),'--config='+linux(r/'toolchains/native-sdk/bin/zombies-legacy.cfg'),'-mcpu=mosw65816','-c',linux(p),'-o',linux(p.with_suffix('.o'))],check=True)
_,symbols,_=read(p.with_suffix('.o'))
for a,b in records:assert -128<=symbols[b]-symbols[a]-2<=127,(a,b,symbols[b]-symbols[a]-2)
print('PASS',len(records),'launcher/decoder branch distances')
(r/'build/multicart/branch-audit-report.json').write_text(json.dumps({'status':'passed','branches':len(records),'sources':{p:hashlib.sha256((r/p).read_bytes()).hexdigest()for p in ['multicart/loader.s','multicart/meta.inc','tools/audit_multicart.py']}},indent=2)+'\n')
