"""Add fixed pack artwork/rendering without enlarging the sprite VRAM bank."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
p=r/'tools/assets.py';s=p.read_text();a=s.index('def actors():');b=s.index('\ndef hud_icons()',a);part=s[a:b];assert 'pack_phase'not in part
part=part.replace('    return im', '''    # Move two diagonal Uzi frames to unused cells, freeing two 32x32 blocks.
    for old,new in [(18,48),(19,49)]:
        tile=im.crop(((old%8)*16,(old//8)*16,(old%8)*16+16,(old//8)*16+16))
        im.paste(tile,((new%8)*16,(new//8)*16))
    for pack_phase,origin in enumerate([(32,32),(96,48)]):
        for member in range(4):
            frame=20+((pack_phase+member)%2)
            tile=im.crop(((frame%8)*16,(frame//8)*16,(frame%8)*16+16,(frame//8)*16+16))
            im.paste(tile,(origin[0]+(member%2)*16,origin[1]+(member//2)*16))
    return im''');p.write_text(s[:a]+part+s[b:])

p=r/'platform/objects.s';s=p.read_text();needle=' .byte 0x65,obj_tmp\n .byte 0x85,obj_tmp\n ; Reverse the rocket';assert needle in s
s=s.replace(needle,''' .byte 0x65,obj_tmp
 .byte 0x85,obj_tmp
 lda 7,x
 .byte 0x29,255,0
 .byte 0xc9,1,0
 bne .Lmi_uzi_remapped
 .byte 0xa5,obj_tmp
 .byte 0xc9,18,0
 bcc .Lmi_uzi_remapped
 clc
 .byte 0x69,30,0
 .byte 0x85,obj_tmp
.Lmi_uzi_remapped:
 ; Reverse the rocket''');p.write_text(s)

p=r/'src/render.c';s=p.read_text();s=s.replace(' native_misc();\n horde();',' native_misc();\n native_pack_draw();\n horde();')
s+='''
/* Intact packs use the native single-sprite path. Injured formations retain
 * only their surviving bodies until a free entity slot permits splitting. */
extern uint16_t pack_draw_index,render_pack_members;
void game_draw_partial_pack_impl(void){
 Enemy *e=&g.e[pack_draw_index];uint8_t m,mask=e->type>>4,pal=e->flash?4:2;
 uint16_t target=g.p[0].hp?g.p[0].x:g.p[1].x;
 for(m=0;m<4;m++)if(mask&(1<<m)){
  uint8_t frame=(e->x<target?20:28)+((enemy_anim+pack_draw_index+m)&1);
  uint16_t tile=(frame/8)*32+(frame%8)*2;
  if(object((int)e->x+(m&1?8:-8)-g.camera_x,(int)e->y+(m&2?8:-8)-g.camera_y+32,tile,pal,0))render_pack_members++;
 }
}
''';p.write_text(s)
p=r/'src/snes.h';s=p.read_text().replace('void native_misc(void);','void native_misc(void);\nvoid native_pack_draw(void);');p.write_text(s)

p=r/'platform/enemy_batch.template';s=p.read_text();s=s.replace('.Lspace:\n', '''.Lspace:
 lda !sprites
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lspace_available
 jmp .Lnext
.Lspace_available:
''');s=s.replace('; The complete pool plus two players, 24 shots and six effects is <=128.', '; Partial packs can emit several bodies; enforce the OAM limit explicitly.');p.write_text(s)
p=r/'tools/batch.py';s=p.read_text();s=s.replace(' lda !g+{1744+i*11}\n beq .Ldead\n rep #$20', ' lda !g+{1744+i*11}\n beq .Ldead\n lda !g+{1745+i*11}\n cmp #16\n bcs .Ldead\n rep #$20');p.write_text(s)

p=r/'tests/weapon_identity.lua';s=p.read_text();s=s.replace('local tile=math.floor(frameId/8)*32', 'if kind==1 and frameId>=18 then frameId=frameId+30 end\n  local tile=math.floor(frameId/8)*32');p.write_text(s)
p=r/'tests/run_weapon_identity.py';s=p.read_text().replace('projectile_frames={16,17,18,19,','projectile_frames={16,17,48,49,');p.write_text(s)

p=r/'src/game.c';s=p.read_text().replace('uint16_t kills_at_start=g.kills;', 'uint16_t kills_at_start=g.kills,population_at_start=pack_entities?population_alive:render_alive;').replace('alive=pack_entities?population_alive:render_alive;alive=deaths<alive?alive-deaths:0;', 'alive=population_at_start;alive=deaths<alive?alive-deaths:0;');p.write_text(s)

p=r/'tools/build_optimized.py';s=p.read_text();needle="sources=[p for p in sources if p.endswith(('.c','.s'))]";assert needle in s
s=s.replace(needle,needle+'''
for generator in ['tools/pack_assets.py','tools/batch.py']:
 subprocess.run([__import__('sys').executable,str(ROOT/generator)],cwd=ROOT,check=True)
sources+=['platform/packs.s','build/pack-selectors.s']
''').replace("['platform/link.ld','src/game.h','tools/build_optimized.py']", "['platform/link.ld','src/game.h','src/packs.h','src/packs.inc','tools/batch.py','tools/pack_assets.py','tools/build_optimized.py']")
p.write_text(s)
print('Added fixed pack sprites, survivor drawing and explicit OAM budget')
