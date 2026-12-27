# Historical survey-route sensitivity model; sample itineraries are NOT current game objectives.
"""Reproducible fuel/economy audit of production game.c; no ROM edits.

The C probe runs real controller ticks. Graph routes are explicitly optimistic:
perfect map knowledge, unrestricted adjacent-cell movement, no hazard dynamics,
no pack limit, no searching or ladder/jet cost. They are NOT campaign playtimes.
"""
from pathlib import Path
import argparse, collections, hashlib, heapq, json, math, os, statistics, subprocess

ROOT=Path(__file__).resolve().parents[1]
def distribution(values):
    a=sorted(values)
    return dict(min=a[0],median=statistics.median(a),p90=a[math.ceil(.9*len(a))-1],max=a[-1])

def route(world,start,goals,ore,level,power=0):
    """Least drilling hits, then least steps. Rock gates remain enforced."""
    def cost(t):
        if 128<=t<=143:t=2+(t&1)
        if t in (20,254):return None
        if t in (27,28,29):hp,req={27:(13,3),28:(22,5),29:(31,7)}[t]
        elif t==30:return None
        elif t in ore:hp,req=ore[t]['hardness'],ore[t]['required']
        elif t in (2,3):hp,req=t+1,0
        else:return 0
        return math.ceil(hp/(level+2*power)) if level>=req else None
    heap=[(0,0,start)];dist={start:(0,0)};parent={}
    while heap:
        hits,steps,pos=heapq.heappop(heap)
        if dist[pos]!=(hits,steps):continue
        if pos in goals:
            path=[];end=pos
            while pos!=start:path.append(pos);pos=parent[pos]
            return hits,list(reversed(path)),end
        x,y=pos%16,pos//16
        for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
            xx,yy=x+dx,y+dy
            if not (0<=xx<16 and 5<=yy<639):continue
            q=yy*16+xx;c=cost(world[q])
            if c is None:continue
            d=(hits+c,steps+1)
            if d<dist.get(q,(math.inf,math.inf)):
                dist[q]=d;parent[q]=pos;heapq.heappush(heap,(*d,q))
    raise RuntimeError('No route')

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--seeds',type=int,default=64);args=ap.parse_args()
    assert 1<=args.seeds<=65
    out=ROOT/'build/balance';out.mkdir(parents=True,exist_ok=True)
    cc=os.environ.get('HOST_CC','C:/msys64/mingw64/bin/gcc.exe' if os.name=='nt' else 'cc')
    env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
    exe=out/('balance_probe.exe' if os.name=='nt' else 'balance_probe')
    subprocess.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Wno-misleading-indentation','-Isrc',
                    'src/game.c','scripts/balance_probe.c','-o',str(exe)],cwd=ROOT,env=env,check=True)
    raw=subprocess.check_output([str(exe),str(args.seeds)],cwd=ROOT,env=env)
    data=json.loads(raw);(out/'probe.json').write_bytes(raw)
    ore={o['id']:o for o in data['ore']};rows=[]
    districts=[(88,[4,5,6],1),(232,[8,9,10],3),(376,[13,14,15],5),(520,[23,24,25],7)]
    for w in data['worlds']:
        original=list(bytes.fromhex(w['map_hex']));r={'seed':w['seed'],'first_station':{},'districts':[]}
        for level in (1,2,3):
            hits,path,_=route(original,5*16+8,{88*16},ore,level)
            r['first_station'][str(level)]={'minimum_drilling_fuel':math.ceil(hits/data['drill_hits_per_fuel']),'hits':hits,'steps':len(path)}
        for index,(depth,samples,level) in enumerate(districts):
            world=original.copy();pos=5*16+8 if not index else districts[index-1][0]*16
            total_hits=steps=income=blocks=0;found=set();legs=[]
            while len(found)<3:
                goals={i for i,t in enumerate(world) if t in samples and t not in found}
                hits,path,pos=route(world,pos,goals,ore,level)
                for q in path:
                    t=world[q]
                    if t in ore:
                        if t in samples and t not in found:found.add(t)
                        else:income+=ore[t]['value']
                    if t in ore or t in (2,3,27,28,29) or 128<=t<=143:blocks+=1;world[q]=18
                total_hits+=hits;steps+=len(path);legs.append(hits)
            hits,path,pos=route(world,pos,{depth*16},ore,level)
            for q in path:
                t=world[q]
                if t in ore:income+=ore[t]['value']
                if t in ore or t in (2,3,27,28,29) or 128<=t<=143:blocks+=1;world[q]=18
            total_hits+=hits;steps+=len(path)
            # A workload estimate, not a controller runtime: 8 ticks per hit,
            # plus 8 ticks per tile, with neither overlapped movement nor pauses.
            work_ticks=total_hits*8+steps*8
            drill_fuel=math.ceil(total_hits/data['drill_hits_per_fuel'])
            r['districts'].append(dict(station=depth,level=level,drilling_fuel=drill_fuel,drilling_hits=total_hits,
                steps=steps,blocks=blocks,unlimited_pack_surplus=income,
                workload_minutes=work_ticks/1800,lamp_allowance=work_ticks/90,
                total_fuel_with_allowance=drill_fuel+work_ticks/90))
        rows.append(r)
    summary={'seeds':args.seeds,'starting_fuel':data['starting_fuel'],'drill_hits_per_fuel':data['drill_hits_per_fuel'],'first_station':{},'shaft':{},'districts':[],
             'upgrade_costs':data['upgrade_costs'],'tank_costs':data['tank_costs'],
             'jet_ascent':data['jet_ascent'],'mining':data['mining']}
    for level in ('1','2','3'):
        values=[r['first_station'][level]['minimum_drilling_fuel'] for r in rows]
        summary['first_station'][level]=dict(fuel=distribution(values),over_starting_tank=sum(v>data['starting_fuel'] for v in values))
    for k,label in enumerate(('starter','drill2','drill3','drill3_tank200','power7_tank200')):
        runs=[w['shafts'][k] for w in data['worlds']]
        summary['shaft'][label]={key:distribution([r[key] for r in runs]) for key in ('depth','ticks','sale','fuel_left')}
        summary['shaft'][label]['stops']=dict(collections.Counter(r['reason'] for r in runs))
        fuel_runs=[r for r in runs if r['reason']=='fuel']
        if fuel_runs:summary['shaft'][label]['fuel_stops_only']={key:distribution([r[key] for r in fuel_runs]) for key in ('depth','ticks','sale')}
    for i in range(4):
        summary['districts'].append({k:distribution([r['districts'][i][k] for r in rows]) for k in
            ('drilling_fuel','total_fuel_with_allowance','workload_minutes','unlimited_pack_surplus')})
    summary['drilling_rate_sensitivity']=[]
    for hits_per_fuel in (1,2,3,4):
        # Round charges up, retain the current lamp rate and use the same
        # sample-collection routes. These are projections, not alternate ROMs.
        fuels=[math.ceil(r['districts'][0]['drilling_hits']/hits_per_fuel)+math.ceil(r['districts'][0]['lamp_allowance']) for r in rows]
        summary['drilling_rate_sensitivity'].append(dict(hits_per_fuel=hits_per_fuel,
            fuel=distribution(fuels),fits120=sum(v<=120 for v in fuels),fits160=sum(v<=160 for v in fuels),
            fits160_with_25percent_extra_work=sum(math.ceil(v*1.25)<=160 for v in fuels)))
    # Minimum gate costs, using the actual shop price table. Grants are only
    # available after sample submission, so show each gate's preceding grants.
    summary['gate_economy']=[dict(level=level,drill_cost=sum(data['upgrade_costs'][:level-1]),
        grants_before_gate=grants,starting_cash=24,
        minimum_ore_revenue=max(0,sum(data['upgrade_costs'][:level-1])-grants-24))
        for level,grants in ((3,120),(5,540),(7,1440))]
    summary['sources']={str(p):hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in
        ('src/game.c','src/game.h','scripts/balance_probe.c','scripts/simulate_balance.py')}
    summary['rom_sha256']=hashlib.sha256((ROOT/'build/SNESDiggyGame.sfc').read_bytes()).hexdigest()
    build=json.loads((ROOT/'build/SNESDiggyGame-build.json').read_text())
    assert build['rom_sha256']==summary['rom_sha256']
    for f in ('src/game.c','src/game.h'):assert build['sources'][f]==summary['sources'][f],f
    (out/'routes.json').write_text(json.dumps(rows,indent=2)+'\n')
    (out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary,indent=2))

if __name__=='__main__':main()
