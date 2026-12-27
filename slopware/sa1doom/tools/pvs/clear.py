"""clear.py wad: for each map, 32 x 32 cells from the blockmap's origin in which no line can touch a box of up to 30 units
around a point in the cell; as 8 x 8 cell tiles, each kind once."""
import struct,sys
import numpy as np
R=30; CELL=32
def lumps(w):
    n,d=struct.unpack_from('<2I',w,4); L=[]
    for i in range(n):
        a,s,nm=struct.unpack_from('<2I8s',w,d+16*i); L.append((nm.rstrip(b'\0').decode('latin1'),a,s))
    return L
def cells(w,L,m):
    i=[k for k,l in enumerate(L) if l[0]=='E1M%d'%m][0]; at={l[0]:l for l in L[i+1:i+12]}
    n,a,s=at['LINEDEFS']; b=at['BLOCKMAP'][1]
    ox,oy,bw,bh=struct.unpack_from('<4h',w,b); W,H=bw*4,bh*4
    X0=ox+CELL*np.arange(W)-R-2; X1=X0+CELL+2*R+4; Y0=oy+CELL*np.arange(H)-R-2; Y1=Y0+CELL+2*R+4
    hit=np.zeros((H,W),bool); ls=s//LINE
    for k in range(ls):
        x1,y1,x2,y2=struct.unpack_from('<4h',w,a+k*LINE)
        cx=(X1>=min(x1,x2))&(X0<=max(x1,x2)); cy=(Y1>=min(y1,y2))&(Y0<=max(y1,y2))
        if not cx.any() or not cy.any(): continue
        dx,dy=x2-x1,y2-y1
        f=lambda x,y:(x-x1)*dy-(y-y1)*dx
        c=[f(x[None,:].astype(np.int64),y[:,None].astype(np.int64)) for x in(X0,X1) for y in(Y0,Y1)]
        both=(np.minimum.reduce(c)<=0)&(np.maximum.reduce(c)>=0)
        hit|=both&cy[:,None]&cx[None,:]
    return ox,oy,W,H,~hit
LINE=32
if __name__=='__main__':
    w=open(sys.argv[1],'rb').read(); L=lumps(w); tot=0
    print([(l[0],l[2]) for l in L[[k for k,l in enumerate(L) if l[0]=='E1M1'][0]:][:14]])
    for m in range(1,10):
        ox,oy,W,H,c=cells(w,L,m)
        T={}
        for y in range(0,H,8):
            for x in range(0,W,8):
                t=np.zeros((8,8),bool); p=c[y:y+8,x:x+8]; t[:p.shape[0],:p.shape[1]]=p; T.setdefault(np.packbits(t).tobytes(),0)
        size=((W+7)//8)*((H+7)//8)+8*len(T); tot+=size
        print('E1M%d %dx%d cells, clear %.0f%%, %d kinds of tile, %d bytes'%(m,W,H,100*c.mean(),len(T),size))
    print(tot,'bytes')
