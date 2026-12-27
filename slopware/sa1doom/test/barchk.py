# barchk.py folder rom: the bar's tiles in VRAM against the shadow screen and the tile cache, when the run ended
import sys,re
d,b=sys.argv[1:3]; W=open(d+'/wram.bin','rb').read(); V=open(d+'/vram.bin','rb').read()
L={l.split()[2][1:]:int(l.split()[1],16)&0xffffff for l in open('build/%s/snes.lbl'%b) if l.startswith('al')}
w=lambda a:W[a]|W[a+1]<<8
def planar(p): return b''.join(bytes(sum((p[r*2+(k//2)*16+(k&1)]>>(7-x)&1)<<k for k in range(8)) for x in range(8)) for r in range(8))
q,i=w(L['tileq']),w(L['tilei']); pend={w(0x2000+600+256+2*k) for k in range(i,q)}
bad=[]
for t in range(480,600):
    c=W[0x10000+t*64:0x10040+t*64]; v=V[(512+t-480)*64:(513+t-480)*64]
    if planar(v)!=c and not W[0x2000+t] and t not in pend:
        hits=[k for k in range(448) if W[0x8600+k*64:0x8640+k*64]==v]; right=[k for k in range(448) if planar(W[0x8600+k*64:0x8640+k*64])==c]
        bad.append((t,(t%30,t//30),'VRAM is cache place',hits[:3],'right one at',right[:3],'pixels differ',sum(a!=b for a,b in zip(planar(v),c))))
busy='barbusy' in L and W[L['barbusy']]
if busy: print(d,b,'the bar is being drawn: no verdict,',len(bad),'tiles to come'); sys.exit()
print(d,b,'queue',i,q,'busy',W[L['barbusy']] if 'barbusy' in L else '-','bad',len(bad),*bad[:4])
