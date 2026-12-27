# how much of the demos' checks n groups of subsectors still say no to
import numpy as np, os, sys
O=os.path.expanduser('~/sadoom/pvs/')
logs=np.concatenate([np.fromfile(O+'demo%d.sight'%d,'<i4').reshape(-1,8) for d in (1,2,3)])
def group(v,n):
    S=len(v); v=v.astype(np.int32); size=np.ones(S,int); of=np.arange(S); alive=np.ones(S,bool)
    m=v.copy()                       # group x group
    while alive.sum()>n:
        ids=np.flatnonzero(alive); a=m[np.ix_(ids,ids)].astype(np.int64); s=size[ids]
        w=a*s                        # weight of columns
        # cost of joining i and j: pairs newly joined = si*(sum s_k (a_jk & ~a_ik)) + sj*(...)
        both=w@a.T; tot=w.sum(1)
        only=tot[:,None]-both        # in i, not in j
        c=only*s[None,:]+only.T*s[:,None]; np.fill_diagonal(c,1<<60)
        used=np.zeros(len(ids),bool); k=0; want=max(1,(alive.sum()-n)//8)
        for q in np.argsort(c,axis=None)[:len(ids)*4]:
            i,j=divmod(int(q),len(ids))
            if used[i] or used[j]: continue
            used[i]=used[j]=True; I,J=ids[i],ids[j]
            m[I]|=m[J]; m[:,I]|=m[:,J]; size[I]+=size[J]; of[of==J]=I; alive[J]=False; k+=1
            if k>=want: break
    ids=np.flatnonzero(alive); back={x:i for i,x in enumerate(ids)}
    return np.array([back[x] for x in of]), m[np.ix_(ids,ids)]
if __name__=='__main__':
  for n in (128,160,192,224,1000):
    r=[];kb=0
    for lv in range(1,10):
        p=O+'e1m%d.vis'%lv; S=int(os.path.getsize(p)**.5); v=np.fromfile(p,'u1').reshape(S,S)
        g,m=group(v,n); assert (m[np.ix_(g,g)]>=v).all(); k=len(m); kb+=k*((k+7)//8)
        l=logs[logs[:,0]==lv]
        if len(l): r.append('E1M%d %.1f%%'%(lv,100*(m[g[l[:,1]],g[l[:,2]]]==0).mean()))
        if n in(160,1000): print(lv,S,'%.1f%% -> %.1f%%'%(100*v.mean(),100*m[np.ix_(g,g)].mean()))
    print(n,'groups %.1f KB'%(kb/1024),r,flush=True)
