# tools/apart.bin: for each of the maps 1 to 9 its subsectors, then a group for each, then for each group 18 bytes:
# bit g of row f is set if no trace joins a subsector of g with one of f;
# then 128 bytes: bit x & 1023 is set if a level split along the x axis has x as its y, which Doom takes for on it
import numpy as np, os, struct, sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from group import O, group
out=b''
for lv in range(1,10):
    p=O+'e1m%d.vis'%lv; S=int(os.path.getsize(p)**.5); v=np.fromfile(p,'u1').reshape(S,S); assert (v==v.T).all()
    g,m=group(v,144); assert (m[np.ix_(g,g)]>=v).all() and len(m)<=144
    assert (m==m.T).all() # think.S, .Lrow
    a=np.zeros((len(m),144),'u1'); a[:,:len(m)]=m==0
    out+=struct.pack('<2H',S,len(m))+bytes(g.astype('u1'))+np.packbits(a,axis=1,bitorder='little').tobytes()+open(O+'e1m%d.odd'%lv,'rb').read()
open(os.path.dirname(os.path.abspath(__file__))+'/../../tools/apart.bin','wb').write(out); print(len(out))
