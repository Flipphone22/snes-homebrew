# the ROM's packed tables against the full ones
import numpy as np, os, struct
O=os.path.expanduser('~/sadoom/pvs/'); rom=open(os.path.dirname(os.path.abspath(__file__))+'/../../build/v108-game/sadoom.sfc','rb').read()
for lv in range(1,10):
    a,b,c=[x-0xC00000 for x in struct.unpack_from('<3I',rom,0x3DFF00+16*lv)]
    S=int(os.path.getsize(O+'e1m%d.vis'%lv)**.5); v=np.fromfile(O+'e1m%d.vis'%lv,'u1').reshape(S,S)
    g=list(rom[a:a+S]); m=np.array([[rom[b+g[i]*20+(g[j]>>3)]>>(g[j]&7)&1 for j in range(S)] for i in range(S)])
    print(lv,hex(a),hex(b),hex(c),'apart: full %.1f%%, packed %.1f%%, wrong %d'%(100*(v==0).mean(),100*m.mean(),((m==1)&(v==1)).sum()))
