# all effects, the driver's sound against the original's: level by band and in time
import sys,subprocess,os; sys.path[:0]=['tools/sound']
import numpy as np,samples,notes,convert,wave,json
from concurrent.futures import ThreadPoolExecutor as TP
import os; rom=os.environ['ROM64']; O=notes.OUT+'out/'; ids=json.load(open(O+'effects.json'))['ids']; S=samples.load(rom)
L=[x for x in convert.effect_list() if len(sys.argv)<2 or x[0] in sys.argv[1:]]
def sp(x,N=512): x=np.concatenate([x.sum(1),np.zeros(N)]); f=np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(x,N)[::256]*np.hanning(N)))**2; e=np.array([1,4,8,16,32,64,128,250]); return np.array([f[:,a:b].sum(1) for a,b in zip(e,e[1:])])
def one(l):
    n,k,b,num,loop,rank=l; nm=n+('+%d'%k if k else ''); subprocess.run([sys.executable,'tools/sound/convert.py',rom,'spc','snd/driver.bin','0','0x7800',nm]); subprocess.run([notes.OUT+'play',O+'fx-%s.spc'%nm,O+'fx-%s.wav'%nm,'5'])
    w=wave.open(O+'fx-%s.wav'%nm); y=np.frombuffer(w.readframes(10**7),np.int16).reshape(-1,2).astype(float); a=np.flatnonzero(abs(y).sum(1)>30); y=y[a[0] if len(a) else 0:]
    ns=[o for o in notes.read('sfx-%d-%d'%(b,num),S)[0]]; f=ns[0].t0
    for o in ns: o.t0-=f
    r=notes.render(ns,S,samples,4); a=np.flatnonzero(abs(r).sum(1)>30); r=r[a[0]:]; m=min(len(r),len(y),2*32000); A,B=sp(r[:m]),sp(y[:m]); d=lambda v:10*np.log10(v+1e4)
    return nm,'%-16s dB %+5.1f  corr %.2f bands %s  long %.2f %.2f'%(nm,10*np.log10(B.sum()/A.sum()+1e-9),np.corrcoef(d(A).ravel(),d(B).ravel())[0,1],' '.join('%+4.0f'%(10*np.log10((b+1)/(a+1))) for a,b in zip(A.mean(1),B.mean(1))),*[np.flatnonzero(x.sum(0)>=x.sum(0).max()*.003)[-1]*256/32000 for x in (A,B)])
with TP(12) as p: 
    for n,t in p.map(one,L): print(t)
