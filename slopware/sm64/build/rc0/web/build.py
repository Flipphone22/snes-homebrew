"""build.py OUT.html SHA1: everything in one file. web/ship: delta.py's files; web/pack/plan.json; ../py: Pyodide; ../wasm/*.js"""
import base64, glob, os, struct, sys, zlib
H = os.path.dirname(os.path.abspath(__file__)); rd = lambda p: open(os.path.join(H, p), 'rb').read(); tx = lambda p: rd(p).decode('utf8').replace('\r', '')
f = {}
for p in glob.glob(H + '/ship/*'): n = os.path.basename(p); f['c/' + n if n.endswith('.wasm') else n] = open(p, 'rb').read()
for n in list(f):
    if n.endswith('.wasm'): f[n[:-4] + 'js'] = rd('../wasm/' + n[2:-4] + 'js')
f['plan.json'] = rd('pack/plan.json')
for p in glob.glob(H + '/../py/*'):
    n = os.path.basename(p)
    if n.endswith(('.whl', '.zip', '.wasm', 'asm.js', 'pyodide.js', '.json')): f['py/' + n] = open(p, 'rb').read()
b = b''.join(n.encode() + b'\0' + struct.pack('<I', len(x)) + x for n, x in sorted(f.items())); c = zlib.compressobj(9, zlib.DEFLATED, 31); z = c.compress(b) + c.flush()
t = tx('page.html')
for k, v in (('//ENGINE', tx('engine.js')), ('//WORKER', tx('worker.js')), ('//PAGE', tx('page.js').replace('//SHA', sys.argv[2])), ('//PACK', base64.b64encode(z).decode())):
    assert t.count(k) == 1, k
    assert '</script' not in v, k
    t = t.replace(k, v)
open(sys.argv[1], 'w', encoding='utf8', newline='\n').write(t)
print('%.1f MB; packed %.1f of %.1f MB' % (len(t) / 1e6, len(z) / 1e6, len(b) / 1e6), sorted(((len(zlib.compress(x)) >> 10, n) for n, x in f.items()), reverse=True)[:9])
