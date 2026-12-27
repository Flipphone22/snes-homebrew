from pathlib import Path
import hashlib,json,os,re,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';rom=(out/'optimized/SNESZombies.sfc').read_bytes();symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
def offset(address):return((address>>16)&127)*32768+(address&32767)
a=offset(symbols['vector_groups']);groups=rom[a:a+120];data=bytearray()
for i in range(40):
 address=int.from_bytes(groups[i*3:i*3+3],'little');start=offset(address);assert 0x8000<=address&65535<=0xfa00;data+=rom[start:start+1536]
assert len(data)==61440
a=offset(symbols['axis_groups']);groups=rom[a:a+144]
for i in range(48):
 address=int.from_bytes(groups[i*3:i*3+3],'little');start=offset(address);assert 0x8000<=address&65535<=0xfe00;data+=rom[start:start+512]
assert len(data)==86016;(out/'movement-tables.bin').write_bytes(data)
cc='C:/msys64/mingw64/bin/gcc.exe';env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O2','tests/movement_reference.c','-o',str(out/'movement_reference.exe')],cwd=ROOT,env=env,check=True)
result=subprocess.run([str(out/'movement_reference.exe'),str(out/'movement-tables.bin')],env=env,text=True,capture_output=True,check=True);print(result.stdout,end='')
(out/'movement-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':hashlib.sha256(rom).hexdigest(),'result':result.stdout.strip(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in ['platform/movement.s','platform/steer.s','tools/movement.py','tests/movement_reference.c','tests/run_movement_reference.py']}},indent=2)+'\n')
