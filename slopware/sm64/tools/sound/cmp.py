# cmp.py SONG SECONDS WAV: the SNES's sound against the original's notes
import sys; sys.path[:0]=['tools/sound']
import numpy as np,samples,notes,wave
import os; rom=os.environ['ROM64']; q=int(sys.argv[1]); sec=int(sys.argv[2])
S=samples.load(rom); ns,tick,_,jt,ju=notes.read('song%d'%q,S); import json; j=json.load(open(notes.OUT+'out/song%d.json'%q)); ratio=j['tempo']/8000/((ju[1]-ju[0])/240/(jt[1]-jt[0])) if q!=25 and len(ju)>1 and len(jt)>1 else 1.; r=notes.render([o for o in ns if o.t0<sec*240],S,samples,sec)
w=wave.open(sys.argv[3]); y=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,2).astype(float); 
def env(x): return np.sqrt(np.add.reduceat(x.sum(1)**2,np.arange(0,len(x),160))+1)
y=y[np.minimum((np.arange(int(len(y)/ratio))*ratio).astype(int),len(y)-1)]; n=min(len(r),len(y)); a,b=env(r[:n]),env(y[:n]); a=a-a.mean(); b=b-b.mean(); c=[(a[:-k or None]*b[k:]).sum() for k in range(0,700)]; k=int(np.argmax(c)); y=y[k*160:]; n=min(len(r),len(y)); r,y=r[:n],y[:n]
def spec(x,N=2048):
    x=x.sum(1); f=np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(x,N)[::1024]*np.hanning(N)))**2; e=np.geomspace(60,12000,24)*N/32000; return np.array([f[:,int(a):max(int(b),int(a)+1)].sum(1) for a,b in zip(e,e[1:])])
A,B=spec(r),spec(y); d=lambda v:10*np.log10(v+1e5); m=A>A.max()*1e-5
print('song',q,'bytes',j['bytes'],'streams',j['streams'],'quality',j['quality'],'dropped',j['dropped'],'of',j['notes'],'tempo %.4f'%ratio,'delay %.0f ms'%(k*5),'peak',abs(r).max().round(),abs(y).max(),'clipped %.4f%%'%(100*(abs(y)>=32700).mean()),'rms dB %.1f'%(10*np.log10((y**2).mean()/(r**2).mean())),'L/R %.2f %.2f'%tuple((v[:,0]**2).mean()/(v[:,1]**2).mean() for v in (r,y)))
print('  corr of levels %.3f'%np.corrcoef(d(A)[m],d(B)[m])[0,1],'bands dB',' '.join('%d:%+.0f'%(f,10*np.log10(b/a)) for f,a,b in zip(np.geomspace(60,12000,24)[::2],A.mean(1)[::2]+1,B.mean(1)[::2]+1)))
t=[10*np.log10(B[:,i:i+300].sum()/A[:,i:i+300].sum()) for i in range(0,A.shape[1]-100,300)]; print('  over time dB',np.round(t,1))
for nm,x in (('ref',r),('snes',y)):
    o=wave.open(notes.OUT+'out/%s%d.wav'%(nm,q),'w'); o.setnchannels(2); o.setsampwidth(2); o.setframerate(32000); o.writeframes(np.clip(x,-32767,32767).astype(np.int16).tobytes()); o.close()
