"""Reject 65816 short branches that LLVM's assembler silently truncates.

Retain named local labels in temporary objects and measure their distances.
No cartridge source or binary is modified by this check.
"""
from pathlib import Path
import argparse,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
def check(sdk):
    out=ROOT/'build/branch-audit';out.mkdir(parents=True,exist_ok=True)
    cc=sdk/'bin/mos-common-clang.bat';nm=sdk/'bin/llvm-nm.exe'
    failures=[];count=0
    for src in sorted(list((ROOT/'platform').glob('*.s'))+list((ROOT/'build').glob('enemy-batch.s'))):
        text=src.read_text();branches=[];lines=[]
        text=re.sub(r'\.L(\w+)',r'audit_local_\1',text)
        for number,line in enumerate(text.splitlines(),1):
            m=re.match(r'\s*(b(?:cc|cs|eq|mi|ne|pl|ra|vc|vs))\s+(audit_local_\w+)\s*(?:;.*)?$',line)
            if m:
                marker='audit_branch_'+str(len(branches));lines.append(marker+':');branches.append((marker,m[2],number))
            lines.append(line)
        if not branches:continue
        temp=out/src.name;temp.write_text('\n'.join(lines)+'\n');obj=temp.with_suffix('.o')
        subprocess.run([str(cc),'-mcpu=mosw65816','-c',str(temp),'-o',str(obj)],cwd=ROOT,check=True,capture_output=True)
        result=subprocess.run([str(nm),'--format=posix',str(obj)],capture_output=True,text=True,check=True)
        symbols={parts[0]:int(parts[2],16) for line in result.stdout.splitlines() if len(parts:=line.split())>=3 and parts[1].lower()!='u'}
        for marker,target,number in branches:
            delta=symbols[target]-symbols[marker]-2;count+=1
            if not -128<=delta<=127:failures.append(f'{src.name}:{number}: short branch displacement {delta} to {target}')
    if failures:raise SystemExit('\n'.join(failures))
    print(f'PASS {count} native named branch distances fit signed 8-bit range')
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--sdk',type=Path,default=Path('C:/llvm-mos'));check(ap.parse_args().sdk)
