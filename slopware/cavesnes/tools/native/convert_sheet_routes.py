"""Adapt pinned upstream sheet selection to native ROM frame-offset tables.

Keep stage/weapon/language conditions; discard legacy tile allocation. Every
animation/frame pair is validated against the original PNG grid. The native
lookup stores a ROM pointer, not a copy of sixteen frame indices per sheet.
"""
from pathlib import Path
import argparse,hashlib,json,re,subprocess
from run_upstream_checks import function
ROOT=Path(__file__).resolve().parents[2]

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def comments(source):
    tokens=re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\r\n]*',re.S)
    return tokens.sub(lambda m:m[0] if m[0][0] in ('"',"'") else '',source)

def end_brace(text,start):
    end=text.index('{',start)+1;depth=1
    while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return end

def npc_reach(npcs,calls,sprites,direct):
    """How far from its position the art of each object type can lie, in pixels.

    An object is drawn from its display box's corner on, or mirrored from the
    other side, so its art stays within the larger of that box and its sprite's
    size. 0: no art. 255: several sprites, or a place of their own.
    """
    routed={}
    for call in calls:routed.setdefault(call['sheet'],set()).update(call['sprites'])
    inert=[r['id'] for r in npcs['rows'] if r['sprite']=='NULL' and r['sheet']=='NOSHEET' and r['update']=='&ai_null']
    result=[]
    for r in npcs['rows']:
        names=set(routed.get(r['sheet'],()))
        if r['sprite']!='NULL':names={r['sprite'].lstrip('&')}
        if r['id'] in direct:names={direct[r['id']]}
        if r['id']==1:names|=routed['SHEET_ENERGYL']          # large energy
        if r['id']==271:names.add('SPR_IronhBlkSmall')          # Ironhead's small bricks
        if r['objects']==0 or r['id'] in inert:result.append(0)
        elif r['id']==332 or r['id']>=352 or r['sheet']=='SHEET_MUCORE' or not names:result.append(255)
        else:result.append(max(max(sprites[n]['width'],sprites[n]['height']) for n in names))
    return result,inert

def generate(refresh=False):
    source_path=ROOT/'port/upstream/gba-sheet.c.txt';pin=source_path.with_suffix('.json')
    if refresh:
        commit=subprocess.check_output(['git','rev-parse','gba-upstream/master'],cwd=ROOT,text=True).strip()
        source_path.write_bytes(subprocess.check_output(['git','show',commit+':src/sheet.c'],cwd=ROOT))
        pin.write_text(json.dumps(dict(commit=commit,path='src/sheet.c',sha256=sha(source_path)),indent=2)+'\n')
    upstream=json.loads(pin.read_text());assert sha(source_path)==upstream['sha256']
    npcs=json.loads((ROOT/'res/native-npc-bindings.json').read_text());assert npcs['commit']==upstream['commit']
    assert not any(r['sprite']!='NULL' and r['sheet']!='NOSHEET' for r in npcs['rows'])
    assets=json.loads((ROOT/'out/native-sprites/assets.json').read_text())
    assert assets['c_sha256']==sha(ROOT/'src/native_sprite_data.c') and assets['h_sha256']==sha(ROOT/'src/native_sprite_data.h')
    sprites={a['name']:dict(a,id=i+1) for i,a in enumerate(assets['inventory'])}
    text=comments(source_path.read_text())
    load=function(text,'void sheets_load_weapon(')
    refresh_body=function(text,'void sheets_refresh_weapon(')
    start=refresh_body.index('if(w->sheet == NOSHEET)')
    refresh_body=refresh_body[:start]+refresh_body[end_brace(refresh_body,start):]
    stage=function(text,'void sheets_load_stage(')
    base=stage[stage.index('SHEET_ADD(SHEET_HEART'):stage.index('} else {')]
    body=stage[stage.index('switch(sid)'):stage.rfind('if(init_tiloc)')]
    body=re.sub(r'\bstageID\b','sid',body)
    stage='void sheets_load_stage(uint16_t sid,uint8_t init_base,uint8_t init_tiloc) {\n'+\
        ' (void)init_base;(void)init_tiloc;cs_native_sheets_clear();\n'+base+'\n'+body+'\n}\n'
    text='\n'.join([load,refresh_body,stage])
    text=re.sub(r'w->sheet\s*=\s*[^;]+;','(void)0;',text)
    text=re.sub(r'\bsheets_(load_weapon|refresh_weapon|load_stage)\b',r'cs_native_sheets_\1',text)
    text=text.replace('(Weapon *w)','(const Weapon *w)')
    assert 'sheet_num' not in text and 'tiloc_index' not in text
    calls=[];overrides=[]
    # Credits rooms instantiate the same original devices/flowers as these
    # gameplay rooms. They must load their own routes after the room reset.
    for original,alias,stage_id,reason in [
        ('case 0x19:','case STAGE_ENDING_POWER_ROOM:',76,'Malco credits PXE creates power screen101 and wave102'),
        ('case 0x11:','case STAGE_ENDING_GRAVEYARD:',77,'Graveyard credits PXE creates all six flower76 variants')]:
        assert text.count(original)==1
        text=text.replace(original,alias+'\n\t\t'+original,1)
        overrides.append(dict(stage=stage_id,reason=reason))
    # Misery fires NPC11 three times in Ring3's original intro. The upstream
    # stage list omits its sheet, so it cannot inherit another room's route.
    black=text.index('case 0x44:')
    opening=text.index('{',black)+1
    text=text[:opening]+'\n            SHEET_ADD(SHEET_IGORSHOT, &SPR_EnergyShot, 2,2,2, 0,0, 0,1);'+text[opening:]
    overrides.append(dict(stage=68,sheet='SHEET_IGORSHOT',reason='Original Ring3 Misery ANP0040 spawns NPC11; load both existing EnergyShot frames explicitly'))
    # Deserted House's original PXE places an active down fan (NPC99,
    # OPTION2) at block 15,3. Upstream lists no sheets for this room, so the
    # fan had no art. Load the same three vertical frames as Grasstown's room.
    assert 'case 0x22:' not in text
    switch=text.index('switch(sid) {')+len('switch(sid) {')
    text=text[:switch]+'\n\t\tcase 0x22:\n\t\t{\tSHEET_ADD(SHEET_FAN, &SPR_Fan, 3,2,2, 3,0, 3,1, 3,2);\n\t\t} break;'+text[switch:]
    overrides.append(dict(stage=34,sheet='SHEET_FAN',reason='Original Dark PXE creates fan NPC99 at block 15,3; upstream loads no sheet for the room'))
    raw_sheets=dict(TILE_SLASHINDEX='SHEET_BLADES',TILE_NEMINDEX='SHEET_NEMESV',
                    TILE_CLOUDINDEX='CS_SHEET_CLOUD1',TILE_CLOUD2INDEX='CS_SHEET_CLOUD2',
                    TILE_CLOUD3INDEX='CS_SHEET_CLOUD3',TILE_CLOUD4INDEX='CS_SHEET_CLOUD4')
    result=[];cursor=0
    while True:
        match=re.search(r'\bSHEET_(ADD|MOD|LOAD)\(',text[cursor:])
        if not match:result.append(text[cursor:]);break
        start=cursor+match.start();open_=cursor+match.end();end=open_;depth=1
        while depth:depth+=(text[end]=='(')-(text[end]==')');end+=1
        args=[a.strip() for a in text[open_:end-1].split(',')]
        kind=match[1]
        if kind=='LOAD':
            sprite,count,index=args[0],int(args[1],0),args[3]
            sid=raw_sheets[index];pairs=args[5:]
        else:sid,sprite,count=args[0],args[1],int(args[2],0);pairs=args[5:]
        candidates=re.findall(r'\bSPR_\w+',sprite);assert candidates,(kind,args)
        if sid=='SHEET_WSTAR':
            assert pairs==['0','1','2'];pairs=['0','0','0','1','0','2']
            overrides.append(dict(sheet=sid,reason='Three horizontal star frames require three animation/frame pairs'))
        if not pairs:
            assert kind=='LOAD' and count==2
            pairs=[str(v) for i in range(count) for v in (0,i)]
            overrides.append(dict(sheet=sid,reason='Explicitly select both horizontal frames; upstream omitted the frame list'))
        pairs=list(map(lambda x:int(x,0),pairs));assert len(pairs)==count*2 and 0<count<=16,(sid,pairs,count)
        vectors=[]
        for name in candidates:
            a=sprites[name];offsets=[]
            for animation,frame in zip(pairs[::2],pairs[1::2]):
                assert animation<a['animations'] and frame<a['frames'],(sid,name,animation,frame,a['animations'],a['frames'])
                offsets.append(animation*a['frames']+frame)
            vectors.append(offsets)
        assert all(v==vectors[0] for v in vectors),(sid,candidates,vectors)
        expression=re.sub(r'&SPR_(\w+)',r'CS_SPR_\1',sprite)
        replacement='{ static const uint16_t offsets['+str(count)+']={'+','.join(map(str,vectors[0]))+'}; '+\
            'cs_native_route_set('+sid+','+expression+','+str(count)+',offsets); }'
        result.append(text[cursor:start]);result.append(replacement);cursor=end
        calls.append(dict(kind=kind,sheet=sid,sprites=candidates,pairs=pairs,offsets=vectors[0]))
    source='''/* Generated from pinned upstream sheet selection; see convert_sheet_routes.py. */
#include "native_sheet_routes.h"
#include "player.h"
#include "stage.h"
#include "system.h"
#include <string.h>
#undef SHEET_FIND
#define SHEET_FIND(index,sid) do { (index)=cs_native_sheets[sid].sprite ? (sid) : NOSHEET; } while(0)
#define WEP_FIND_SHEET(sid) do { if(cs_native_sheets[sid].sprite) return; } while(0)
'''+''.join(result)+'\n'
    # Upstream's shared CORES4 route contains only a32x32 blast. These
    # independent actors use the original Almo2 rectangles, not that sheet's
    # frame stride. Keep the upstream stage loads and AI unchanged.
    projectile_art={285:'SPR_UCoreSpinner',286:'SPR_UCoreTrail',287:'SPR_UCoreSmoke',293:'SPR_UCoreBlast'}
    for npc,name in projectile_art.items():
        assert npcs['rows'][npc]['sheet']=='SHEET_CORES4' and name in sprites
        overrides.append(dict(npc=npc,sprite=name,reason='Original Almo2 source rectangle; shared CORES4 is an unrelated single-frame blast'))
    source+='const uint16_t cs_native_npc_sprites[409]={\n'+','.join('CS_'+projectile_art[r['id']] if r['id']in projectile_art else 'CS_'+r['sprite'].lstrip('&') if r['sprite']!='NULL' else '0' for r in npcs['rows'])+'\n};\n'
    reach,inert=npc_reach(npcs,calls,sprites,projectile_art)
    source+='/* 0: no art; else see npc_reach there. */\n'
    source+='const uint8_t cs_native_npc_visible[409]={\n'+','.join(map(str,reach))+'\n};\n'
    source+='const uint8_t cs_native_npc_sheets[409]={\n'+','.join(r['sheet'] for r in npcs['rows'])+'\n};\n'
    path=ROOT/'src/native_sheet_routes.c'
    if not path.exists() or path.read_text()!=source:path.write_text(source)
    out=ROOT/'out/native-routing';out.mkdir(exist_ok=True)
    report=dict(status='passed',inert_controllers=inert,upstream=upstream,source_sha256=sha(path),calls=calls,explicit_repairs=overrides,
                inputs={str(p.relative_to(ROOT)):sha(p) for p in [source_path,pin,ROOT/'res/native-npc-bindings.json',Path(__file__)]})
    (out/'routes.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS',len(calls),'upstream sheet bindings validated;',len(overrides),'explicit frame-list repairs')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--refresh',action='store_true');generate(parser.parse_args().refresh)
