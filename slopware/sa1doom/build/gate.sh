# gate.sh: tools/frames.py on the last builds, and on a copy in which x84's overlap is made again
export TOOLS=$HOME/v340-sa1; R=$(cd "$(dirname "$0")/.." && pwd); D=~/sadoom
for d in v108-game v108-demo1-views v108-demo2-views v108-demo3-views; do echo "$d: $(python3 $R/tools/frames.py check $D/$d/opt.s $D/$d/sadoom.elf $TOOLS/llvm-objdump $R/sa1/*.S | tail -1)"; done
python3 - <<'P'
import re,os
t=open(os.path.expanduser('~/sadoom/v108-game/opt.s'),encoding='latin1').read()
m=re.search(r'^\.LP_CrossBlock_sstk = (.*)$',t,re.M); n=re.search(r'^\.LP_RunThinkers_sstk = (.*)$',t,re.M)
print('P_CrossBlock',m and m.group(1),'; P_RunThinkers',n and n.group(1))
if m and n: open('/tmp/seeded.s','w',encoding='latin1').write(t[:n.start(1)]+m.group(1)+t[n.end(1):])
P
echo "seeded: "; python3 $R/tools/frames.py check /tmp/seeded.s $D/v108-game/sadoom.elf $TOOLS/llvm-objdump $R/sa1/*.S | cut -c1-220 | tail -4
