"""engine/ from femto-doom's own files: tools/engine.patch holds what differs.
mkengine.py check: makes them apart and compares; make: writes engine/; save: writes the patch from engine/ as it is.
engine/ is edited by hand, so 'save' after that. The scripts that made the 80 x 58 version are in tools/old."""
import sys,os,difflib
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); S=R+'/../ext/femto-doom/src/'; E=R+'/engine/'; P=R+'/tools/engine.patch'
rd=lambda f: open(f,encoding='latin1',newline='').read()
lines=lambda t: t.split('\n')
src=lambda f,lf: lines(rd(S+f).replace('\r\n','\n') if lf else rd(S+f)) if os.path.exists(S+f) else []
def save():
    o=[]
    for f in sorted(os.listdir(E)):
        lf='\r\n' not in rd(E+f); a=src(f,lf); b=lines(rd(E+f)); o.append('F %s %d\n'%(f,lf))
        for op,i,j,k,l in difflib.SequenceMatcher(None,a,b,False).get_opcodes():
            if op!='equal': o.append('@ %d %d %d\n'%(i,j-i,l-k)); o+=['-'+x+'\n' for x in a[i:j]]+['+'+x+'\n' for x in b[k:l]]
    open(P,'w',encoding='latin1',newline='').write(''.join(o)); print(len(os.listdir(E)),'files,',len(o),'lines')
def make():
    out={}; L=rd(P).split('\n')[:-1]; n=0
    while n<len(L):
        assert L[n][:2]=='F ',n; f,lf=L[n][2:].split(); n+=1; a=src(f,int(lf)); b=[]; at=0
        while n<len(L) and L[n][:2]=='@ ':
            i,d,k=map(int,L[n][2:].split()); n+=1; b+=a[at:i]
            assert [x[1:] for x in L[n:n+d]]==a[i:i+d],(f,i,'femto-doom differs from what the patch is for'); n+=d
            b+=[x[1:] for x in L[n:n+k]]; n+=k; at=i+d
        out[f]='\n'.join(b+a[at:])
    return out
c=sys.argv[1] if len(sys.argv)>1 else 'check'
if c=='save': save()
elif c=='make':
    for f,t in make().items(): open(E+f,'w',encoding='latin1',newline='').write(t)
else:
    m=make(); bad=[f for f in os.listdir(E) if m.get(f)!=rd(E+f)]+[f for f in m if not os.path.exists(E+f)]
    print(len(m),'files made,',len(bad),'differ',bad); sys.exit(bool(bad))
