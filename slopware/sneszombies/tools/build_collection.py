"""Build the canonical dual cartridge; stop immediately if any phase fails."""
from pathlib import Path
import argparse,subprocess,sys
r=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('--reuse-zombies',action='store_true');args=ap.parse_args()
print(Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text(),flush=True)
phases=[]if args.reuse_zombies else['tools/build_optimized.py']
phases+=['tools/layout_multicart.py','tools/build_dig_overlay.py','tools/build_multicart.py','tools/audit_multicart.py']
for p in phases:subprocess.run([sys.executable,str(r/p)],cwd=r,check=True)
