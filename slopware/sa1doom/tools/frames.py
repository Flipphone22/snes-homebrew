"""frames.py apart opt.s: gives each fixed frame in .Lstatic_stack bytes of its own. The compiler lets two functions share
bytes when neither can be running while the other does, but it does not know what the assembly calls.
frames.py check opt.s elf objdump *.S: the frames that stay shared, those in the direct page: is one of them reachable, through
the assembly, from a function that shares its bytes, or any frame's function from itself?"""
import re,sys,subprocess
from collections import deque
DEF=re.compile(r'^(\.L(\w+)_sstk) = (?:(\.Lstatic_stack)(?:\+(\d+))?|(\d+))\n\t\.size\t\1, (\d+)$',re.M)
cmd,opt=sys.argv[1:3]; t=open(opt,encoding='latin1').read()
if cmd=='apart':
    top=0
    def place(m):
        global top
        if not m.group(3): return m.group(0)
        at=top; top+=int(m.group(6)); return '%s = .Lstatic_stack+%d\n\t.size\t%s, %s'%(m.group(1),at,m.group(1),m.group(6))
    n=len(re.findall(r'^\.L\w+_sstk = \.Lstatic_stack',t,re.M)); t=DEF.sub(place,t)
    t,k=re.subn(r'(\n\.Lstatic_stack:\n\t\.zero\t)(\d+)(\n\t\.size\t\.Lstatic_stack, )\d+',lambda m:m.group(1)+str(max(top,1))+m.group(3)+str(max(top,1)),t)
    assert k==1 or not n
    open(opt,'w',encoding='latin1',newline='\n').write(t); print('%d frames, %d bytes'%(n,top)); sys.exit()
elf,od=sys.argv[3:5]; asm=set()
for p in sys.argv[5:]:
    s=open(p,encoding='latin1').read(); asm|=set(re.findall(r'^FN\s+(\w+)',s,re.M))|set(re.findall(r'^(\w+):',s,re.M))
F={}
for m in DEF.finditer(t):
    a=int(m.group(4) or m.group(5) or 0); F[m.group(2)]=(m.group(3) or 'dp',a,a+int(m.group(6)))
assert len(F)==len(re.findall(r'^\.L\w+_sstk = ',t,re.M))
f=None; calls={}; ind=set(); last=None; before=''
END=('rtl','rts','jml','jmp','bra','brl','rti')
for l in subprocess.run([od,'-d',elf],stdout=subprocess.PIPE,universal_newlines=True).stdout.split('\n'):
    m=re.match(r'[0-9a-f]+ <([^>+]+)>:',l)
    if m:
        if not m.group(1).startswith('.L'):
            # assembly without a return before the next label runs into it
            g=m.group(1)
            if f in asm and last not in END: calls.setdefault(f,set()).add(g)
            f=g
        continue
    m=re.match(r'\s*[0-9a-f]+:\s+((?:[0-9a-f]{2} )+)\s*\t(\w+)\t?([^;]*)',l)
    if not m: continue
    op=m.group(2); b=m.group(1).replace(' ',''); before=(before+b)[-32:]
    # a table of the words 1, 2, 4 to 128 is no code: its 32 and 64 would be a jsr to $4000
    if b=='200040' and before.endswith('01000200040008001000200040'): continue
    if op=='brk' and last in END: continue      # what fills up a bank, behind the last jump in it
    last=op
    n=re.search(r'<([^>+]+)',l) if op in('jsl','jml','jsr','jmp') or op[0]=='b' and op!='bit' else None
    if op in('jsl','jml','jsr','jmp') and ('[' in m.group(3) or '(' in m.group(3) or n and 'indir' in n.group(1)): ind.add(f)
    elif n and n.group(1) not in(f,'main'): calls.setdefault(f,set()).add(n.group(1))
names=set(calls)|set(F)|asm
def some(p): return set(g for g in names if g and re.match('(%s)_'%p,g))
ALL=some('A|PIT|PTR|T')
IND={'P_SetMobjStateFast':some('A'),'P_SetPsprite':some('A'),'sa1_newstate':some('A'),'P_BlockThingsIterator':some('PIT'),
 'D_DoAdvanceDemo':names&{'D_DrawTitle1','G_DeferedPlayDemo'},'M_Responder':some('M'),'M_Drawer':some('M'),'C_Responder':some('cheat'),
 'P_VisitLoadThing':some('PIT'),'P_VisitRest':some('PIT'),'P_TraverseIntercepts':some('PTR'),'P_TraverseSoFar':some('PTR'),'P_TraverseSleeper':some('PTR')}
ind-={'__mos_native_call_indirect','sa1_segs','sa1_seen'}      # jump tables of their own
def nxt(x): return calls.get(x,set())|(IND.get(x,ALL) if x in ind else set())
bad=0
for f in sorted(F):
    q=deque([(f,False)]); P={(f,False):None}
    while q:
        x=q.popleft()
        for y in sorted(nxt(x[0])):
            k=(y,x[1] or y in asm)
            if k in P and not (y==f and k[1] and P[k] is None): continue
            P[k]=x; q.append(k)
            a,b=F[f],F.get(y)
            if k[1] and b and y not in asm and a[0]==b[0] and a[1]<b[2] and b[1]<a[2]:
                p=[k]
                while P[p[-1]] and len(p)<30 and (len(p)<2 or p[-1]!=(f,False)): p.append(P[p[-1]])
                bad+=1; print('%s %s %d-%d: %d-%d by %s'%(f,a[0],a[1],a[2]-1,b[1],b[2]-1,' > '.join(z[0] for z in p[-2::-1])))
print(bad,'overlaps of',len(F),'frames'); sys.exit(bad>0)
