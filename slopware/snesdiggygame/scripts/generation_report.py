"""Measure generated mines and draw a categorical before/after map overview."""
from pathlib import Path
import argparse, collections, ctypes as C, hashlib, json, os, subprocess
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[1]
ORE=list(range(4,16))+list(range(21,27))
ap=argparse.ArgumentParser()
ap.add_argument('--seeds',type=int,default=32)
ap.add_argument('--before',type=Path)
args=ap.parse_args()
out=ROOT/'build/generation';out.mkdir(parents=True,exist_ok=True)
cc=os.environ.get('HOST_CC','C:/msys64/mingw64/bin/gcc.exe')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
libpath=out/'generation.dll'
subprocess.run([cc,'-shared','-O2','-Isrc','src/game.c','scripts/campaign_bridge.c','-o',str(libpath)],cwd=ROOT,check=True)
libs={'after':C.CDLL(str(libpath))}
if args.before:libs={'before':C.CDLL(str(args.before.resolve())),**libs}
results={};snapshots={}

def reachable(world,lib,grade):
    req={t:lib.campaign_ore(t,1) for t in ORE}
    req.update({27:3,28:5,29:7})
    seen={88};queue=collections.deque(seen)
    while queue:
        pos=queue.popleft();x=pos%16
        neighbors=[pos-16,pos+16]
        if x:neighbors.append(pos-1)
        if x<15:neighbors.append(pos+1)
        for n in neighbors:
            if 0<=n<10240 and n not in seen and world[n] not in (20,254) and req.get(world[n],0)<=grade:
                seen.add(n);queue.append(n)
    return seen

for label,lib in libs.items():
    rows=[]
    for n in range(1,args.seeds+1):
        seed=n*997;lib.game_new(seed)
        world=bytes((C.c_uint8*20480).in_dll(lib,'campaign_world'))[:10240]
        if n<=3:snapshots[label,n]=world
        ores=[i for i,t in enumerate(world) if t in ORE]
        linked=sum(any(0<=j<10240 and world[j]==world[i] for j in (i-16,i+16)) for i in ores)
        if label=='after':
            for grade,row in ((1,88),(3,232),(5,376),(7,520)):
                seen=reachable(world,lib,grade)
                assert row*16 in seen,(seed,grade,'station blocked')
                if grade==7:assert 612*16+8 in seen,(seed,'core blocked')
            for row,tile in ((176,27),(336,28),(496,29)):
                assert set(world[row*16:(row+1)*16])=={tile},(seed,'broken gate')
        rows.append(dict(seed=seed,ore_percent=round(len(ores)/102.4,2),
            vertically_connected_ore_percent=round(linked*100/len(ores),2),
            tunnel_percent=round(world.count(18)/102.4,2),sha256=hashlib.sha256(world).hexdigest()))
    results[label]=dict(seeds=len(rows),mean={k:round(sum(r[k] for r in rows)/len(rows),2)
        for k in ('ore_percent','vertically_connected_ore_percent','tunnel_percent')},runs=rows)
    assert len({r['sha256'] for r in rows})==len(rows)
    print(label,results[label]['mean'])

# Four depth bands side by side, three seeds vertically. This is a map plot,
# not in-game art: cyan marks ore, black empty passages and gray boulders.
scale=3;gap=10;bands=((16,176),(177,337),(337,497),(497,640))
width=len(libs)*(4*(16*scale+gap)+20)
canvas=Image.new('RGB',(width,3*510+26),(15,18,24));draw=ImageDraw.Draw(canvas)
for col,label in enumerate(libs):
    left=col*(4*(16*scale+gap)+20)
    draw.text((left+4,6),label.upper(),fill='white')
    for seed in range(1,min(3,args.seeds)+1):
        top=26+(seed-1)*510;draw.text((left+4,top),'Seed '+str(seed*997),fill='white')
        world=snapshots[label,seed]
        for region,(first,last) in enumerate(bands):
            base=left+region*(16*scale+gap)
            for y in range(first,last):
                for x in range(16):
                    t=world[y*16+x];hard=t==3 or (128<=t<=143 and t&1)
                    colors=((106,65,48),(52,81,107),(49,93,64),(120,57,44))
                    color=colors[region]
                    if hard:color=tuple(min(255,v+40) for v in color)
                    if t==18:color=(0,0,0)
                    elif t in ORE:color=(90,230,226)
                    elif t in (20,254):color=(160,160,160)
                    elif t in (27,28,29):color=(232,190,70)
                    elif t in (30,48,112):color=(255,250,180)
                    xx=base+x*scale;yy=top+16+(y-first)*scale
                    draw.rectangle((xx,yy,xx+scale-1,yy+scale-1),fill=color)
canvas.save(out/'comparison.png')
results['scope']='Static diggable reachability at required drill grades; not collision, fuel or human pacing validation.'
results['sources']={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ('src/game.c','src/game.h','scripts/generation_report.py')}
(out/'report.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS seeded variation, protected gates and staged diggable routes to every station and the core')
