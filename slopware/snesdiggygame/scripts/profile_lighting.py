"""Measure lighting on the compiled ROM, in emulated frames/CPU cycles."""
from pathlib import Path
import argparse, os, re, subprocess

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument('--mesen', required=True)
ap.add_argument('--variant', choices=('regular', 'ore50x'), default='regular')
ap.add_argument('--label', default='current')
args = ap.parse_args()
stem = 'SNESDiggyGame-50xOre' if args.variant == 'ore50x' else 'SNESDiggyGame'
out = root/'build'/('lighting-profile-'+args.label+'-'+args.variant)
out.mkdir(parents=True, exist_ok=True)
symbols = {}
for line in (root/'build'/(stem+'.map')).read_text().splitlines():
    match = re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$', line)
    if match:
        symbols[match[2]] = int(match[1], 16)
(out/'symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
env = os.environ.copy()
env['DIGGY_OUTPUT'] = str(out).replace('\\', '/')
report = out/'profile.txt'
if report.exists():
    report.unlink()
subprocess.run([args.mesen, '--testRunner', '--doNotSaveSettings', '--timeout=120',
                '--debug.scriptWindow.allowIoOsAccess=true', str(root/'scripts/profile_lighting.lua'),
                str(root/'build'/(stem+'.sfc'))], env=env, timeout=150,
               creationflags=subprocess.CREATE_NO_WINDOW if os.name == 'nt' else 0)
text = report.read_text()
print(text)
if not text.rstrip().endswith('PASS lighting profile'):
    raise SystemExit(1)
