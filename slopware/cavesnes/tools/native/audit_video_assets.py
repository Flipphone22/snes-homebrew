"""Check the native VRAM ownership map and source asset extents before linking."""
from pathlib import Path
import hashlib,json,re
from audit_stage_assets import decode
from convert_player_assets import generate
ROOT=Path(__file__).resolve().parents[2]

def audit(output):
    header=(ROOT/'src/snes_video.h').read_text()
    constants={n:int(v,0) for n,v in re.findall(r'^#define (CS_\w+)\s+(0x[\da-fA-F]+|\d+)u?',header,re.M)}
    regions=[]
    for name,base,size in [('OBJ','OBJ','OBJ'),('stage','STAGE','STAGE'),('background','BACK','BACK'),
                           ('font','FONT','FONT'),('stage-map','STAGE_MAP','STAGE_MAP'),
                           ('text-map','TEXT_MAP','TEXT_MAP'),('background-map','BACK_MAP','BACK_MAP'),
                           ('dialogue-a','DIALOG_A','DIALOG_A'),('dialogue-b0','DIALOG_B0','DIALOG_B0'),
                           ('dialogue-b1','DIALOG_B1','DIALOG_B1'),('dialogue-frame','DIALOG_FRAME','DIALOG_FRAME'),
                           ('inventory-glyphs','MENU','MENU'),
                           ('fade-console','FADE_CONSOLE','FADE_CONSOLE'),
                           ('fade-dialogue','FADE_DIALOG','FADE_DIALOG')]:
        begin=constants['CS_VRAM_'+base+'_WORD']*2;end=begin+constants['CS_VRAM_'+size+'_BYTES']
        assert 0<=begin<end<=65536,(name,begin,end)
        regions.append(dict(name=name,start=begin,end=end,bytes=end-begin))
    ordered=sorted(regions,key=lambda r:r['start'])
    assert all(a['end']<=b['start'] for a,b in zip(ordered,ordered[1:])),'VRAM allocations overlap'
    core_begin=constants['CS_VRAM_CORE_WORD']*2
    core_end=core_begin+constants['CS_VRAM_CORE_BYTES']
    borrowed=[r['name'] for r in regions if r['start']<core_end and r['end']>core_begin]
    assert core_begin==0x8000 and core_end==0xc000
    assert set(borrowed)=={'background','font','fade-console'},borrowed
    core=json.loads((ROOT/'out/core-background/assets.json').read_text())
    assert core['status']=='passed' and core['max_transition_tiles']<=constants['CS_VRAM_CORE_TILE_BYTES']//32
    core_map=constants['CS_VRAM_CORE_MAP_B_WORD']*2
    assert constants['CS_VRAM_CORE_TILE_BYTES']==0x4000
    assert core_map==0x6000 and core_map%2048==0
    assert constants['CS_VRAM_STAGE_WORD']*2<=core_map and core_map+2048<=constants['CS_VRAM_STAGE_WORD']*2+constants['CS_VRAM_STAGE_BYTES']
    for key,path in [('c_sha256','src/native_core_data.c'),('h_sha256','src/native_core_data.h')]:
        assert hashlib.sha256((ROOT/path).read_bytes()).hexdigest()==core[key]
    for path,digest in core['inputs'].items():assert hashlib.sha256((ROOT/path).read_bytes()).hexdigest()==digest,path
    data=(ROOT/'src/data_converted_part1.c').read_text()
    arrays={n:bytes(int(v,16) for v in re.findall(r'0x([\da-fA-F]{2})',b))
            for n,b in re.findall(r'const unsigned char (\w+)\[\] = \{(.*?)\};',data,re.S)}
    sizes=[]
    for n,declared in re.findall(r'\{\s*(\d+),\s*UFTC_(\w+),',(ROOT/'src/tileset.c').read_text()):
        body=arrays['UFTC_'+declared];used=int(n)*128
        assert used<=len(body) and used<=constants['CS_VRAM_STAGE_BYTES'],('tileset exceeds VRAM/source',declared)
        sizes.append(dict(name=declared,source_bytes=len(body),uploaded_bytes=used))
    assert len(sizes)==28
    ring3=next(s for s in sizes if s['name']=='Ring3')
    assert constants['CS_VRAM_STAGE_WORD']*2+ring3['uploaded_bytes']<=core_map,'Core alternate map overwrites live Ring3 graphics'
    backgrounds={n:len(b) for n,b in arrays.items() if n.startswith('BG_')}
    assert all(n<=constants['CS_VRAM_BACK_BYTES'] for n in backgrounds.values())
    from convert_background_assets import generate as background_assets
    background_assets()
    native_backgrounds=json.loads((ROOT/'out/native-backgrounds/assets.json').read_text())
    assert len(native_backgrounds['inventory'])==16
    assert all(row['tile_bytes']<=constants['CS_VRAM_BACK_BYTES'] for row in native_backgrounds['inventory'])
    from convert_current_assets import generate as current_assets
    current_assets()
    native_currents=json.loads((ROOT/'out/native-currents/assets.json').read_text())
    assert native_currents['frames']==16 and native_currents['bytes']==2048
    from convert_water_assets import generate as water_assets
    water_assets()
    native_water=json.loads((ROOT/'out/native-water/assets.json').read_text())
    water_map_begin=constants['CS_VRAM_WATER_MAP_B_WORD']*2
    assert constants['CS_VRAM_BACK_WORD']*2+native_water['tile_bytes']<=water_map_begin
    assert water_map_begin+constants['CS_VRAM_BACK_MAP_BYTES']<=constants['CS_VRAM_BACK_WORD']*2+constants['CS_VRAM_BACK_BYTES']
    from convert_breakable_assets import generate as breakable_assets
    native_breakable=breakable_assets()
    from convert_inventory_assets import generate as inventory_assets
    native_inventory=inventory_assets()
    from convert_fade_assets import generate as fade_assets
    native_fades=fade_assets()
    assert native_fades['tile_bytes']==constants['CS_VRAM_FADE_CONSOLE_BYTES']==constants['CS_VRAM_FADE_DIALOG_BYTES']
    assert (constants['CS_VRAM_FADE_DIALOG_WORD']-constants['CS_VRAM_DIALOG_BASE_WORD'])//8+64<=1024
    assert (constants['CS_VRAM_FADE_CONSOLE_WORD']-constants['CS_VRAM_FONT_BASE_WORD'])//8+64<=1024
    assert native_inventory['glyph_bytes']==constants['CS_VRAM_MENU_BYTES']
    assert native_inventory['window_lines']==224 and native_inventory['window_bytes']<=768
    begin=constants['CS_BREAK_PALETTE']*16;end=begin+16
    assert end<=128 and begin>=48,'breakable BG palette overlaps stage/font/dialogue/background colors'
    replacements=[]
    for count,name,attributes in re.findall(r'\{\s*(\d+),\s*UFTC_(\w+),\s*PAL_\w+,\s*(PXA_\w+)',(ROOT/'src/tileset.c').read_text()):
        size=int(count);assert size<=128
        blocks=[i for i,v in enumerate(arrays[attributes][:size]) if v==0x43]
        assert all((i+1)*128<=constants['CS_VRAM_STAGE_BYTES'] for i in blocks)
        replacements.append(dict(tileset=name,blocks=blocks))
    assert len(replacements)==28
    native_breakable.update(palette_colors=[begin,end],replacements=replacements)
    native_water['alternate_map']=dict(start=water_map_begin,bytes=constants['CS_VRAM_BACK_MAP_BYTES'],policy='Water-only suballocation of BACK tiles; normal scenery and this map are mutually exclusive')
    font=arrays['snesfont'];assert len(font)==3072
    assert all(not any(font[i+16:i+32]) for i in range(0,len(font),32)),'font exceeds the two BG3 bitplanes'
    assert len(font)//2==constants['CS_VRAM_FONT_BYTES']
    player=generate()
    assert player['status']=='passed' and player['vram_byte_end']<=constants['CS_VRAM_OBJ_BYTES']
    palette=arrays['snespal'];assert len(palette)>=8
    packed={}
    for p in (ROOT/'src').glob('data_converted_part*.c'):
        for n,b in re.findall(r'const unsigned char PXM_(\w+)\[\] = \{(.*?)\};',p.read_text(),re.S):
            packed[n]=bytes(int(v,16) for v in re.findall(r'0x([\da-fA-F]{2})',b))
    counts=[0]+[s['uploaded_bytes']//128 for s in sizes]
    atlas_maps=[]
    for n,t in re.findall(r'\{\s*PXM_(\w+),\s*PXE_\w+,\s*[^,]+,\s*(\d+),',(ROOT/'src/db/stagedb.c').read_text()):
        blocks=decode(packed[n])[8:];capacity=counts[int(t)]
        outside=sorted({b for b in blocks if b>=capacity})
        if outside:
            assert n=='Fall' and outside==[65],('map references absent graphics',n,outside)
            assert not any(arrays['UFTC_Fall']),'Ending fallback requires a transparent atlas'
        atlas_maps.append(dict(map=n,maximum_block=max(blocks),atlas_blocks=capacity,collision_only_markers=outside))
    report=dict(status='passed',regions=regions,tilesets=sizes,static_background_bytes=backgrounds,native_backgrounds=native_backgrounds,native_currents=native_currents,native_water=native_water,native_breakable=native_breakable,native_inventory=native_inventory,player=player,
                native_font_bytes=len(font)//2,font_sha256=hashlib.sha256(font).hexdigest(),atlas_maps=atlas_maps)
    # The frontend owns these allocations only while no world is loaded.
    fh=(ROOT/'src/native_frontend.h').read_text()
    fc={n:int(v,0)for n,v in re.findall(r'^#define (CS_FRONTEND_\w+)\s+(0x[\da-fA-F]+|\d+)u?',fh,re.M)}
    front=[]
    for name,base,size in [('canvas-a','A',fc['CS_FRONTEND_CANVAS_BYTES']),('canvas-b','B',fc['CS_FRONTEND_CANVAS_BYTES']),('image','IMAGE',fc['CS_FRONTEND_IMAGE_BYTES']),('text-map','TEXT_MAP',2048),('image-map','IMAGE_MAP',2048)]:
        begin=fc['CS_FRONTEND_'+base+'_WORD']*2
        assert constants['CS_VRAM_OBJ_BYTES']<=begin<begin+size<=65536
        front.append(dict(name=name,start=begin,end=begin+size,bytes=size))
    front.sort(key=lambda r:r['start'])
    assert all(a['end']<=b['start']for a,b in zip(front,front[1:]))
    assets=json.loads((ROOT/'out/native-frontend/assets.json').read_text())
    assert assets['status']=='passed'
    for path,digest in assets['inputs'].items():assert hashlib.sha256((ROOT/path).read_bytes()).hexdigest()==digest,path
    assert hashlib.sha256((ROOT/'src/native_frontend_data.c').read_bytes()).hexdigest()==assets['c_sha256']
    assert all(i['tile_bytes']<=fc['CS_FRONTEND_IMAGE_BYTES']for i in assets['images'])
    assert fc['CS_FRONTEND_CANVAS_BYTES']<=18008 and fc['CS_FRONTEND_CACHE_BYTES']<=2880
    report['frontend_profile']=dict(regions=front,assets=assets,policy='Exclusive unloaded-world profile. Canvas borrows stageBlocks; metadata borrows modal union. Entry ends Core/dialogue/fade/HDMA; exit restores font/inventory/fade/dialogue and invalidates world tiles/background before stage load. OBJ allocation remains unchanged.')
    report['native_fades']=native_fades
    report['core_profile']=dict(start=core_begin,end=core_end,borrowed=borrowed,assets=core,
        alternate_map=dict(start=core_map,end=core_map+2048,stage_uploaded_end=constants['CS_VRAM_STAGE_WORD']*2+ring3['uploaded_bytes']),
        policy='Black Space only;512 tile cells. Alternate map occupies the proven unused Ring3 stage-graphics tail, beyond every source map tile. Hide console plane while font/fade cells are borrowed; restore them before reuse. Stage maps and dialogue allocations remain disjoint.')
    Path(output).write_text(json.dumps(report,indent=2)+'\n')
    print('Video allocation audit:',len(regions),'disjoint VRAM regions, 28 tilesets, native 2bpp font')
    return report

if __name__=='__main__':
    out=ROOT/'out/upstream-checks';out.mkdir(parents=True,exist_ok=True);audit(out/'video-assets.json')
