import sys
a=open(sys.argv[1] if len(sys.argv)>1 else 'web/out/out.sfc','rb').read(); b=open('../../playtest/sm64-sa1-RC0.sfc','rb').read(); d=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y]; print(len(a),len(b),len(d),'bytes differ', [hex(x) for x in d[:5]])
