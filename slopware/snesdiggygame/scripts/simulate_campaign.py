"""Whole-campaign economic/travel model using native game.c for gameplay rules.

No free money, drill grades, refills or fast travel. Tile movement is
abstract, with paid ladder coverage; not a frame-accurate controller or human.
All per-player timing assumptions are emitted beside the results.
"""
from pathlib import Path
import argparse, collections, ctypes as C, hashlib, heapq, json, math, os, statistics, subprocess
ROOT=Path(__file__).resolve().parents[1]
STATIONS=[88*16,232*16,376*16,520*16]
ORE={}
SURFACE=5*16+8

class Campaign:
    def __init__(self,lib,seed,think,shop):
        self.lib=lib;lib.game_new(seed);self.world=(C.c_uint8*20480).in_dll(lib,'campaign_world')
        self.seed=seed;self.pos=SURFACE;self.deepest=5;self.base=SURFACE
        self.opened={i for i in range(80,96)};self.ladders=set();self.bundle={}
        self.times=collections.Counter();self.count=collections.Counter();self.lamp=0;self.jet_ticks=0
        self.think=think;self.shop_time=shop;self.history=[];self.last_stop='';self.milestones=[]
    def get(self,n):return self.lib.campaign_get(n)
    def elapse(self,ticks,kind,underground=True):
        self.times[kind]+=ticks/30
        if underground:
            self.lamp+=ticks;units,self.lamp=divmod(self.lamp,self.get(11))
            self.lib.campaign_spend_lamp(int(units))
    def hits(self,t):
        if 128<=t<=143:t=2+(t&1)
        if t in (20,254):return None
        if t==30:return 1
        if t in ORE:hp,req,_=ORE[t]
        elif t in (27,28,29):hp,req={27:(13,3),28:(22,5),29:(31,7)}[t]
        elif t in (2,3):hp,req=t+1,0
        else:return 0
        return math.ceil(hp/(self.get(3)+2*self.get(10))) if self.get(3)>=req else None
    def path(self,goals,opened_only=False,farming=False,supplies=False):
        heap=[(0,self.pos)];dist={self.pos:0};prev={};candidates=[]
        # Cache costs once per plan rather than crossing the DLL in each edge.
        costs={t:self.hits(t) for t in set(self.world[:10240])}
        while heap:
            d,p=heapq.heappop(heap)
            if d!=dist[p]:continue
            if p in goals:
                if not farming:return self.unroll(p,prev),d
                candidates.append((d/max(1,ORE[self.world[p]][2]),p,d))
                if len(candidates)>=24:break
            x,y=p%16,p//16
            for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
                xx,yy=x+dx,y+dy
                if not(0<=xx<16 and 5<=yy<639):continue
                q=yy*16+xx
                if opened_only and q not in self.opened:continue
                if dy and not self.get(14) and max(p,q) not in self.ladders:
                    if opened_only:continue
                    if supplies and not self.get(6):
                        remaining,last=self.bundle.get(xx,(0,-100))
                        if not remaining or abs(max(p,q)//16-last)>1:continue
                h=costs[self.world[q]]
                if h is None:continue
                nd=d+8+h*(3 if self.get(10) else 8)
                if nd<dist.get(q,math.inf):dist[q]=nd;prev[q]=p;heapq.heappush(heap,(nd,q))
        if candidates:
            _,p,d=min(candidates);return self.unroll(p,prev),d
        return None,math.inf
    def unroll(self,p,prev):
        result=[]
        while p!=self.pos:result.append(p);p=prev[p]
        return result[::-1]
    def return_path(self):return self.path({self.base},opened_only=True)
    def walk(self,path,outbound=True):
        for q in path:
            h=self.hits(self.world[q]);assert h is not None
            vertical=abs(q-self.pos)==16
            need=vertical and not self.get(14) and max(q,self.pos) not in self.ladders
            x=q%16;y=max(q,self.pos)//16
            remaining,last=self.bundle.get(x,(0,-100))
            if need and (not remaining or abs(y-last)>1):remaining=0
            if outbound:
                back,backticks=self.return_path()
                jet_return=0
                if self.get(14):
                    nodes=[self.pos]+back
                    jet_return=sum(6 for a,b in zip(nodes,nodes[1:]) if b==a-16)/self.get(15)
                reserve=math.ceil((backticks+16)/self.get(11)+jet_return)+12
                charge=math.ceil((h or 0)/self.get(12))+math.ceil(((h or 0)*8+8+30*self.think)/self.get(11))
                if self.get(1)<=reserve+charge:self.last_stop='fuel';return False
                if need and not remaining and not self.get(6):self.last_stop='ladders';return False
            if need:
                if not remaining:
                    if not self.lib.campaign_ladder():raise RuntimeError('Unfunded return ladder')
                    remaining=4;self.count['ladders']+=1
                    self.elapse(12,'building')
                self.bundle[x]=(remaining-1,y);self.ladders.add(max(q,self.pos))
            if h:
                for _ in range(h):
                    assert self.get(1)>0,'Ran out during planned hit'
                    self.lib.campaign_hit(q);self.count['hits']+=1
                    self.elapse(3 if self.get(10) else 8,'mining')
                assert self.hits(self.world[q])==0,(q,self.world[q])
                self.count['blocks']+=1
            fresh=q not in self.opened
            upwards=q==self.pos-16
            self.opened.add(q);self.pos=q;self.lib.campaign_position(q)
            self.deepest=max(self.deepest,q//16)
            move_ticks=6 if upwards and self.get(14) else 8
            if upwards and self.get(14):
                self.jet_ticks+=move_ticks
                units,self.jet_ticks=divmod(self.jet_ticks,self.get(15))
                self.lib.campaign_spend_lamp(units)
            self.elapse(move_ticks,'outbound' if outbound else 'return',q//16>=6)
            if fresh:self.elapse(round(30*self.think),'decisions',q//16>=6)
        return True
    def buy(self,item):
        cost=self.lib.shop_cost(item)
        if self.lib.shop_buy(item):
            self.count['spent']+=cost;self.count['purchases']+=1;self.elapse(60,'shopping',False);return True
        return False
    def shop(self,required):
        if self.pos!=self.base:
            path,_=self.return_path()
            if path is None:raise RuntimeError('No opened return route')
            self.walk(path,False)
        if self.base!=SURFACE:self.elapse(60,'travel',False)
        self.count['visits']+=1;self.elapse(round(self.shop_time*30),'shopping',False)
        before=self.get(0);self.lib.shop_buy(0);self.count['ore_income']+=self.get(0)-before
        if self.get(1)<self.get(2)*.8:self.buy(1)
        while self.get(3)<required and self.get(0)>=self.lib.shop_cost(6)+27:self.buy(6)
        # Buy capacity only after a fuel-limited outing; retain a fuel/ladder reserve.
        if self.last_stop=='fuel' and self.get(2)<280 and self.get(0)>=self.lib.shop_cost(4)+63:self.buy(4)
        if self.get(5)<16 and self.get(3)>=required and self.get(0)>=self.lib.shop_cost(8)+99:self.buy(8)
        if not self.get(14) and self.get(0)>=self.lib.shop_cost(10)+99:self.buy(10)
        ladder_target=32 if self.get(3)>=required else 4
        while not self.get(14) and self.get(6)<ladder_target and self.get(0)>=27:self.buy(3)
        if self.base!=SURFACE:self.elapse(60,'travel',False)
        self.lib.campaign_position(self.base);self.pos=self.base
    def run(self):
        for turn in range(5000):
            stage=self.get(7).bit_count();required=[1,3,5,7,7][stage]
            if self.get(8):
                assert self.lib.campaign_finish();return self.result('complete')
            if self.get(4)==self.get(5) and self.lib.pack_sale_value()>0:
                self.shop(required)
            if self.get(3)<required or (not self.get(6) and not self.get(14)):
                if self.get(0)>=self.lib.shop_cost(6)+27:self.shop(required);continue
                goals={i for i,t in enumerate(self.world[:10240]) if t in ORE and ORE[t][1]<=self.get(3)}
                path,_=self.path(goals,farming=True,supplies=True)
            elif stage<4:
                # This policy chooses optional stops for their return travel.
                path,_=self.path({STATIONS[stage]})
            else:path,_=self.path({612*16+8})
            if path is None:return self.result('no_route')
            old=(self.pos,self.get(0),self.get(1),self.get(6),self.count['blocks'])
            reached=self.walk(path)
            if reached and stage<4 and self.pos==STATIONS[stage]:
                assert self.lib.game_activate_station(stage)
                self.base=self.pos;self.milestones.append(round(sum(self.times.values())/60,2))
                self.shop([1,3,5,7,7][stage+1])
            elif not reached:
                self.count['turnaround_'+self.last_stop]+=1
                self.shop(required)
                # If supplies are unaffordable, farm accessible shallow ore.
                if self.last_stop=='ladders' and not self.get(6) and not self.get(14):
                    goals={i for i,t in enumerate(self.world[:10240]) if t in ORE and ORE[t][1]<=self.get(3)}
                    candidates=[]
                    for goal in goals:
                        if goal//16<=max(14,self.deepest):candidates.append(goal)
                    p,_=self.path(set(candidates),farming=True,supplies=True)
                    if p:self.walk(p)
                    self.shop(required)
                now=(self.pos,self.get(0),self.get(1),self.get(6),self.count['blocks'])
                if old==now:return self.result('supply_deadlock')
            if sum(self.times.values())>6*3600:return self.result('six_hour_limit')
        return self.result('turn_limit')
    def result(self,status):
        return dict(seed=self.seed,status=status,minutes=round(sum(self.times.values())/60,2),
            stage=self.get(7).bit_count(),drill=self.get(3),cash=self.get(0),tank=self.get(2),
            milestones=self.milestones,seconds=dict(self.times),counts=dict(self.count))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--seeds',type=int,default=8);args=ap.parse_args()
    out=ROOT/'build/balance';out.mkdir(parents=True,exist_ok=True)
    cc=os.environ.get('HOST_CC','C:/msys64/mingw64/bin/gcc.exe');env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
    dll=out/'campaign.dll'
    subprocess.run([cc,'-std=c11','-O2','-shared','-Isrc','src/game.c','scripts/campaign_bridge.c','-o',str(dll)],cwd=ROOT,env=env,check=True)
    if os.name=='nt':os.add_dll_directory(str(Path(cc).parent))
    lib=C.CDLL(str(dll))
    for name in ('shop_buy','game_activate_station','game_mine'):getattr(lib,name).restype=C.c_bool
    for name in ('shop_cost','pack_sale_value','campaign_get'):getattr(lib,name).restype=C.c_uint32
    for tile in range(256):
        if lib.campaign_ore(tile,2):ORE[tile]=tuple(lib.campaign_ore(tile,f) for f in range(3))
    runs=[]
    for think,shop,label in [(0,5,'efficient'),(.75,15,'deliberate'),(2,25,'cautious')]:
        for n in range(1,args.seeds+1):
            r=Campaign(lib,n*997,think,shop).run();r['policy']=label;runs.append(r);print(label,n,r['status'],r['minutes'],r['stage'],flush=True)
    result=dict(assumptions={'movement':'8 ticks per adjacent tile; static hazards; paid ladder bundles cover four contiguous vertical cells; perfect map knowledge',
        'clock':'30 game ticks/sec; real mining cooldown; lamp drains during modeled underground elapsed time',
        'rules':'native game.c mining, fuel, inventory, all-ore sales, purchases, optional station grants and core victory',
        'policy_timing':{'efficient':{'new_cell_seconds':0,'shop_seconds':5},'deliberate':{'new_cell_seconds':.75,'shop_seconds':15},'cautious':{'new_cell_seconds':2,'shop_seconds':25}},
        'not_modeled':'frame collision/gravity, boulder movement, searching under limited vision, falls/rescue, optional power drill'},runs=runs,
        sources={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ('src/game.c','src/game.h','scripts/campaign_bridge.c','scripts/simulate_campaign.py')})
    build=json.loads((ROOT/'build/SNESDiggyGame-build.json').read_text())
    result['rom_sha256']=hashlib.sha256((ROOT/'build/SNESDiggyGame.sfc').read_bytes()).hexdigest()
    assert build['rom_sha256']==result['rom_sha256']
    for f in ('src/game.c','src/game.h'):assert build['sources'][f]==result['sources'][f],f
    (out/'campaign.json').write_text(json.dumps(result,indent=2)+'\n')
    for label in ('efficient','deliberate','cautious'):
        a=[r['minutes'] for r in runs if r['policy']==label and r['status']=='complete']
        print(label,'completed',len(a),'range/median', (min(a),statistics.median(a),max(a)) if a else None)

if __name__=='__main__':main()
