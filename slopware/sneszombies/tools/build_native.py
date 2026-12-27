"""Build the native gameplay worker with the lead's accepted compiler only.
The SDK copy and every output stay in this workspace. No lead-owned file is written.
"""
from pathlib import Path
import hashlib,json,re,subprocess,sys,shutil,struct
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/native';SDK=ROOT/'toolchains/native-sdk';BASE=ROOT/'build/native-base'
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def linux(p):
 s=str(Path(p).resolve()).replace('\\','/');return '/mnt/'+s[0].lower()+s[2:]
def wsl(*args,capture=False):
 p=subprocess.run(['wsl','-d','Ubuntu','--cd',linux(ROOT),'--',*map(str,args)],cwd=ROOT,text=True,capture_output=capture,check=True)
 return p.stdout if capture else None
accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text();print(accepted,flush=True)
fields={}
for line in accepted.splitlines():
 if '=' in line:
  k,v=line.split('=',1);fields[k.strip()]=v.strip().split('  ')[0]
tool=Path(fields['toolchain']);pins=json.loads(Path(fields['toolchain_pins']).read_text())
for name in ['clang','ld.lld','llvm-nm','llvm-objdump']:
 p=tool/name;key=linux(p);assert sha(p)==pins[key],name
assert Path(fields['snes_sdk_prefix']).name=='sdk-prefix-v93','Refresh the local SDK copy before changing the accepted prefix'
assert sha(SDK/'mos-platform/native65816-snes/lib/libcrt.a')==sha(Path(fields['snes_sdk_prefix'])/'mos-platform/native65816-snes/lib/libcrt.a')
OUT.mkdir(exist_ok=True)
# Read private frontend labels from the frozen cartridge's actual link map.
symbols={}
for line in (BASE/'SNESZombies.map').read_text().splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+([\w.]+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
shared=['g','flow','flow_head','flow_tail','flow_dirty','crowd_stale','pending_head','pending_tail','pending_count','enemy_head','enemy_next','enemy_base_speed','enemy_skip_diagonal','grid_stale','enemy_visual_dirty','perf_stage','overlay_arg','overlay_command','async_pending','collision_revision']
assert symbols['menu_pad.1']==symbols['menu_pad.0']+2
lines=[f'{n} = 0x{symbols[n]:x};' for n in shared]
lines += [f'native_actor_addresses = 0x{symbols["enemy_addresses"]|0x800000:x};']
lines += [f'menu_pad = 0x{symbols["menu_pad.0"]:x};','flow_queue = 0x7f1800;','pending_cells = 0x7f2000;','crowd_map = 0x7fd000;']
(OUT/'shared.ld').write_text('\n'.join(lines)+'\n')
s=(ROOT/'src/game.c').read_text().replace('Game g;','extern Game g;')
for decl in ['uint8_t flow[CELLS];','uint8_t enemy_head[192],enemy_next[ENEMIES];','uint16_t flow_head,flow_tail;','uint8_t enemy_base_speed,enemy_skip_diagonal;']:
 s=s.replace(decl,'extern '+decl,1)
s=s.replace('uint8_t flow_dirty=1;','extern uint8_t flow_dirty;').replace('uint8_t crowd_stale=1;','extern uint8_t crowd_stale;').replace('static uint16_t pending_head,pending_tail,pending_count;','extern uint16_t pending_head,pending_tail,pending_count;').replace('static uint16_t flow_queue[CELLS];','extern uint16_t flow_queue[CELLS];').replace('static uint16_t pending_cells[CELLS];','extern uint16_t pending_cells[CELLS];').replace('static uint8_t crowd_map[CELLS];','extern uint8_t crowd_map[CELLS];')
s=s.replace('#define PERF(v) ((void)0)', 'extern volatile uint8_t perf_stage;\n#define PERF(v) do{perf_stage=(v);__asm__ volatile("" ::: "memory");}while(0)')
# Existing C frontend retains input, projectiles, effects and wave scheduling.
# Only the hot actor loop is rooted in the native object.
s=s.replace('static void cell_set(uint16_t c,uint8_t t,uint8_t hp){',
 'extern uint16_t collision_revision;\nstatic void cell_set(uint16_t c,uint8_t t,uint8_t hp){\n uint8_t prior=g.cells[c];((volatile uint8_t *)0x7f2a00)[c>>5]=1;\n if(prior!=t&&((prior>=STONE&&prior<=WALL)||(t>=STONE&&t<=WALL))){if(!++collision_revision){memset((void*)0x7f8000,0,1536);collision_revision=1;}}')
# Keep the frontend compositor and spawn clearance metadata synchronized.
s=s.replace('static void crowd_move(uint8_t i,uint16_t oldx,uint16_t oldy){',
 'extern uint8_t enemy_visual_dirty[96],grid_stale;\nstatic void crowd_move(uint8_t i,uint16_t oldx,uint16_t oldy){')
s=s.replace('e->x=x;e->y=y;\n}',
 'e->x=x;e->y=y;if(x!=oldx||y!=oldy){enemy_visual_dirty[i]=1;if(((x^oldx)|(y^oldy))&0xffe0)grid_stale=1;if(newcell!=NO_CELL){((volatile uint8_t*)0x7fd300)[newcell]=x;((volatile uint8_t*)0x7fd600)[newcell]=y;}((volatile uint16_t*)0x7fd900)[i]=g.tick;}\n}',1)
s=s.replace('if(e->flash)e->flash--;', 'if(e->flash){e->flash--;enemy_visual_dirty[i]=1;}')
# Exact four-corner terrain test, avoiding duplicate reads inside one tile.
start=s.index('static uint8_t fits_props(int x,int y,uint8_t props){uint16_t c[4]')
end=s.index('\n#endif',start)
s=s[:start]+'''static uint8_t native_cell_blocks(uint16_t c,uint8_t props){uint8_t k=g.cells[c];return k==STONE||(props&&(k==BARREL||k==WALL));}
static uint8_t fits_props(int x,int y,uint8_t props){
 uint16_t top,bottom,left,right;
 if(x<4||x>=WORLD_W-4||y<3||y>=WORLD_H-3)return 0;
 top=((uint16_t)(y-3)>>4)*MAP_W;bottom=((uint16_t)(y+3)>>4)*MAP_W;left=(uint16_t)(x-4)>>4;right=(uint16_t)(x+4)>>4;
 if(native_cell_blocks(top+left,props))return 0;
 if(right!=left&&native_cell_blocks(top+right,props))return 0;
 if(bottom!=top){if(native_cell_blocks(bottom+left,props))return 0;if(right!=left&&native_cell_blocks(bottom+right,props))return 0;}
 return 1;
}'''+s[end:]
# The existing 96-entry actor-address table removes native pointer scaling.
s=s.replace('extern Game g;', 'extern Game g;\nextern const uint16_t native_actor_addresses[96];\nstatic Enemy *actor_at(uint8_t i){return (Enemy *)(uint32_t)native_actor_addresses[i];}')
s=s.replace('g.e[owner].x','actor_at(owner)->x').replace('g.e[owner].y','actor_at(owner)->y').replace('Enemy *e=&g.e[i];uint16_t oldx','Enemy *e=actor_at(i);uint16_t oldx')
s+='\nvoid native_enemy_tick(void){uint8_t i;for(i=0;i<ENEMIES;i++)if(g.e[i].hp)step_enemy(i,enemy_base_speed); }\n'
(OUT/'game-worker.c').write_text(s)
# Keep the linker in the copied SDK, with a LoROM worker region and independent
# DP context, stack and frame reservations. The compiler/runtime stay pinned.
shutil.copyfile(ROOT/'native/worker.ld',SDK/'mos-platform/native65816-snes/lib/link.ld')
flags=['--config='+linux(SDK/'bin/mos-native65816-snes.cfg'),'-Os','-flto=full','-fno-vectorize','-fno-slp-vectorize','-ffunction-sections','-fdata-sections','-fno-builtin','-Isrc','-Inative','-include','native/layout.h']
clang=linux(tool/'clang');objects=[]
for src,name in [('build/native/game-worker.c','game-worker'),('native/worker.c','worker'),('native/bridge.s','bridge'),('toolchains/native-sdk/mos-platform/native65816-snes/lib/native65816-snes-near-globals.s','near-init')]:
 obj='build/native/'+name+'.o';wsl(clang,*flags,'-c',src,'-o',obj);objects.append(obj)
link=['-nostdlib','-nostartfiles','-Wl,--gc-sections','-Wl,-L,'+linux(OUT),'-Wl,-Map,build/native/worker.map','-Wl,--undefined=native_overlay_shim','-Wl,--undefined=native_worker_bridge','-Wl,--undefined=native_worker_reset']
wsl(clang,*flags,*link,*objects,linux(SDK/'mos-platform/native65816-snes/lib/libcrt0.a'),linux(SDK/'mos-platform/native65816-snes/lib/libcrt.a'),'-o','build/native/worker.elf')
nm=wsl(linux(tool/'llvm-nm'),'-n','--defined-only','build/native/worker.elf',capture=True);(OUT/'symbols.txt').write_text(nm)
report={'accepted':fields,'accepted_file_sha256':sha(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')),'base_rom_sha256':sha(BASE/'SNESZombies.sfc'),'elf_sha256':sha(OUT/'worker.elf'),'tool_pins_sha256':sha(fields['toolchain_pins']),'sources':{p:sha(ROOT/p)for p in ['src/game.c','src/game_ui.c','src/game.h','native/layout.h','native/worker.c','native/progression.c','native/bridge.s','native/worker.ld','tools/build_native.py','build/native/game-worker.c']}}
(OUT/'build-report.json').write_text(json.dumps(report,indent=2)+'\n');print('Built native gameplay ELF',flush=True)
