"""Each standalone test resolves symbols from the ROM it actually runs."""
import os,re
def write_symbols(root):
 symbols={}
 for line in (root/'build/optimized/SNESZombies.map').read_text().splitlines():
  m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
  if m:symbols[m[2]]=int(m[1],16)
 p=root/('build/symbols-'+str(os.getpid())+'.tmp');p.write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n');os.replace(p,root/'build/symbols.lua')
