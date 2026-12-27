"""Keep standalone validation separate from the public dual cartridge."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
for p in (r/'tests').glob('run_*.py'):
 s=p.read_text()
 for prefix in ['out','ROOT','r']:
  for suffix in ['sfc','map']:
   s=s.replace(prefix+"/'SNESZombies."+suffix+"'",prefix+"/'optimized/SNESZombies."+suffix+"'")
   s=s.replace(prefix+"/'build/SNESZombies."+suffix+"'",prefix+"/'build/optimized/SNESZombies."+suffix+"'")
 if "str(ROOT/'tests/" in s and '/symbols.lua' not in s and 'write_symbols(' not in s:
  # Drivers whose Lua scripts use the shared symbols file must prepare it.
  marker="env=os.environ.copy();"
  if marker in s:s=s.replace(marker,"from _symbols import write_symbols\nwrite_symbols(ROOT)\n"+marker,1)
 if p.name in ['run_enemy_reference.py','run_enemy_rules.py'] and 'write_symbols(' not in s:
  marker="env=os.environ.copy();";s=s.replace(marker,"from _symbols import write_symbols\nwrite_symbols(ROOT)\n"+marker,1)
 p.write_text(s)
