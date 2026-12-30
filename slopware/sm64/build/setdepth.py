"""setdepth.py [ground] AREA:UNITS...: game/depths.h, in units (the file has twice that)"""
import re,sys
a=sys.argv[1:]; n='GROUNDS' if a[0]=='ground' else 'DEPTHS'; a=a[a[0]=='ground':]
s=open('game/depths.h').read(); m=re.search(r'#define '+n+r' \{(.*?)\}',s); v=eval('['+m.group(1)+']')
for x in a:
    l,d=x.split(':')
    for k in range(45) if l=='all' else [int(l)]: v[k]=2*int(d)
open('game/depths.h','w').write(s[:m.start(1)]+' '+', '.join(map(str,v))+' '+s[m.end(1):])
