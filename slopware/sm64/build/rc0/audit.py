"""audit.py decomp.bin: what in the stripped source still are numbers of models, textures, collision, paths, or longer texts"""
import re, struct, sys, collections
d=open(sys.argv[1],'rb').read(); i=0; V=collections.Counter(); T=collections.Counter(); H=collections.Counter(); S=[]; ex={}
while i<len(d):
    j=d.index(b'\0',i); n,=struct.unpack_from('<I',d,j+1); name=d[i:j].decode(); t=d[j+5:j+5+n].decode('utf8'); i=j+5+n
    c=re.sub(r'/\*.*?\*/|//[^\n]*','',t,flags=re.S)
    v=len(re.findall(r'\{\s*\{\s*\{\s*-?\w+,\s*-?\w+,\s*-?\w+\s*\},',c)); V[name]+=v
    if v and name not in ex: ex[name]=re.search(r'\{\s*\{\s*\{\s*-?\w+,\s*-?\w+,\s*-?\w+\s*\},.*',c).group(0)[:80]
    T[name]+=len(re.findall(r'gs(?:SP1Triangle|SP2Triangles)\(|COL_TRI\(|COL_VERTEX\(',c)); T[name]+=0
    for m in re.finditer(r'(?:-?(?:0x)?[0-9a-fA-F]+\s*,\s*){24,}',c): H[name]+=m.group(0).count(',')
    if not name.endswith('.json'): S+= [(len(q),name,q[:70]) for q in re.findall(r'"((?:[^"\\\n]|\\.){40,})"',c)]
for n,k in (('vertices',V),('triangles, corners',T),('numbers in rows of 24 or more',H)):
    print(n,sum(k.values())); [print('   ',q,f,ex.get(f,'') if k is V else '') for f,q in k.most_common(12) if q]
S.sort(reverse=True); print('texts of 40 letters or more',len(S)); [print('   ',*q) for q in S[:12]]
