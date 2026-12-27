"""Apply the pack rules to the preserved ordinary simulation, with assertions."""
from pathlib import Path
r=Path(__file__).resolve().parents[1];p=r/'src/game.c';s=p.read_text();assert '#include "packs.inc"'not in s
s=s.replace('#include "game.h"','#include "game.h"\n#include "packs.h"',1)
s=s.replace('static uint8_t fits(int x,int y){return fits_props(x,y,1);}', 'static uint8_t fits(int x,int y){return fits_props(x,y,1);}\nstatic uint8_t enemy_fits(Enemy *e,int x,int y){return e->type>=16?pack_terrain(e->type>>4,x,y,1):fits(x,y);}')
a=s.index('#else\nstatic uint8_t crowd_map');b=s.index('static void crowd_begin(void);',a)
part=s[a:b]
for name in ['crowd_fits','crowd_claim','crowd_release','crowd_move']:
    part=part.replace('static uint8_t '+name+'(', 'static uint8_t '+name+'_one(').replace('static void '+name+'(', 'static void '+name+'_one(')
part=part.replace('&&ab((int)g.e[owner].x-x)<12&&ab((int)g.e[owner].y-y)<12', '&&(g.e[owner].type>=16?pack_overlap(owner,x,y):(ab((int)g.e[owner].x-x)<12&&ab((int)g.e[owner].y-y)<12))')
# Forward wrappers are used by the original move predicate as well.
part=part.replace('static uint8_t crowd_map[CELLS];','''static uint8_t crowd_map[CELLS];
static uint8_t crowd_fits(uint8_t i,int x,int y);
static void crowd_claim(uint8_t i),crowd_release(uint8_t i);
''')
part+='''static uint8_t crowd_fits(uint8_t i,int x,int y){return g.e[i].type>=16?pack_fits(i,x,y):crowd_fits_one(i,x,y);}
static void crowd_claim(uint8_t i){if(g.e[i].type>=16)pack_claim(i);else crowd_claim_one(i);}
static void crowd_release(uint8_t i){if(g.e[i].type>=16)pack_release(i);else crowd_release_one(i);}
static void crowd_move(uint8_t i,uint16_t x,uint16_t y){if(g.e[i].type>=16)pack_move(i,x,y);else crowd_move_one(i,x,y);}
'''
s=s[:a]+part+s[b:]
s=s.replace('round_elapsed=0;shake_ticks=0;devil_source=255;run_round=0;', 'round_elapsed=0;shake_ticks=0;devil_source=255;run_round=0;pack_entities=pack_motion_mask=pack_defer_split=0;pack_hit_member=255;population_alive=0;')
s=s.replace(' crowd_release(i);\n#ifdef SNES', ' if(e->type<16)crowd_release(i);\n#ifdef SNES',1)
old='void game_hit_enemy(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power){'
assert old in s
s=s.replace(old,'''void game_hit_enemy(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power){
 if(g.e[i].type>=16)pack_damage(i,damage,owner,dx,dy,power);else game_hit_enemy_one(i,damage,owner,dx,dy,power);
}
static void game_hit_enemy_one(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power){''')
old='for(i=0;i<ENEMIES;i++)if(g.e[i].hp&&ab(g.e[i].x-x)<radius&&ab(g.e[i].y-y)<radius)game_hit_enemy(i,damage,owner,sign(g.e[i].x-x),sign(g.e[i].y-y),8);'
assert old in s
s=s.replace(old,'for(i=0;i<ENEMIES;i++)if(g.e[i].hp){if(g.e[i].type>=16)pack_blast(i,x,y,radius,damage,owner);else if(ab(g.e[i].x-x)<radius&&ab(g.e[i].y-y)<radius)game_hit_enemy(i,damage,owner,sign(g.e[i].x-x),sign(g.e[i].y-y),8);}')
s=s.replace('if(kind==RAIL)memset(g.rail_hits[i],0,ENEMIES/8);', 'if(kind==RAIL){memset(g.rail_hits[i],0,ENEMIES/8);pack_rail_clear(i);}')
s=s.replace('g.e[i].cool=45;g.remaining--;crowd_claim(i);','g.e[i].cool=45;{uint16_t room=game_wave_cap(g.wave)+1-game_population();uint8_t amount=room<4?room:4;if(amount>g.remaining)amount=g.remaining;g.remaining-=pack_spawn(i,amount);}crowd_claim(i);')
s=s.replace('((wave?wave:1)>60?59:(wave?wave:1)-1)', '((wave?wave:1)-1)')
s=s.replace('uint8_t game_wave_cap(uint8_t wave)', 'uint16_t game_wave_cap(uint8_t wave)').replace('return n>ENEMIES?ENEMIES:n;', 'return n>ENEMIES*4?ENEMIES*4:n;')
s=s.replace('begin_wave(uint8_t alive)', 'begin_wave(uint16_t alive)').replace('if(g.remaining<before)alive++;', 'alive+=before-g.remaining;')
s=s.replace('if(e->type)speed*=2;', 'if(e->type==1)speed*=2;')
a=s.index('static void step_enemy(');b=s.index('\n#ifdef SNES\nuint16_t enemy_event_actor;',a)
import re
s=s[:a]+re.sub(r'(?<!\w)fits\(', 'enemy_fits(e,',s[a:b])+s[b:]
s=s.replace('if(ab(e->x-g.p[target].x)<11&&ab(e->y-g.p[target].y)<10)', 'if(e->type>=16?pack_contact(i,target):(ab(e->x-g.p[target].x)<11&&ab(e->y-g.p[target].y)<10))')
s=s.replace('uint8_t i,alive=0;g.prev[0]', 'uint8_t i;uint16_t alive=0;g.prev[0]')
s=s.replace('alive=deaths<render_alive?render_alive-deaths:0;', 'alive=pack_entities?population_alive:render_alive;alive=deaths<alive?alive-deaths:0;')
s=s.replace('for(i=0;i<ENEMIES;i++)if(g.e[i].hp)alive++;','alive=game_population();')
s=s.replace('uint8_t cap=game_wave_cap(g.wave);', 'uint16_t cap=game_wave_cap(g.wave);')
# Widen broad phase only while real packs exist. Exact member tests retain
# ordinary hit order and allow rail to hit each member once.
old='x0=b->x<6?0:(b->x-6)>>5;x1=b->x>WORLD_W-7?15:(b->x+6)>>5;y0=b->y<7?0:(b->y-7)>>5;y1=b->y>WORLD_H-8?11:(b->y+7)>>5;'
new='{uint8_t rx=pack_entities?14:6,ry=pack_entities?15:7;x0=b->x<rx?0:(b->x-rx)>>5;x1=b->x>WORLD_W-rx-1?15:(b->x+rx)>>5;y0=b->y<ry?0:(b->y-ry)>>5;y1=b->y>WORLD_H-ry-1?11:(b->y+ry)>>5;}'
assert s.count(old)==2;s=s.replace(old,new)
old='if(g.e[j].hp&&(uint16_t)(g.e[j].x-b->x+6)<13&&(uint16_t)(g.e[j].y-b->y+7)<15&&!(b->kind==RAIL&&(g.rail_hits[i][j>>3]&(1<<(j&7))))){if(b->kind==RAIL)g.rail_hits[i][j>>3]|=1<<(j&7);game_hit_enemy(j,b->damage,b->owner,sign(b->dx),sign(b->dy),bullet_kick(b->kind));if(b->kind!=RAIL)b->life=0;}'
new='''if(g.e[j].hp){uint8_t member=g.e[j].type>=16?pack_point(j,b->x,b->y):0;uint8_t hit=g.e[j].type>=16?member!=0:((uint16_t)(g.e[j].x-b->x+6)<13&&(uint16_t)(g.e[j].y-b->y+7)<15);if(hit&&b->kind==RAIL){if(member)hit=pack_rail_test(i,j,member-1);else if(g.rail_hits[i][j>>3]&(1<<(j&7)))hit=0;else g.rail_hits[i][j>>3]|=1<<(j&7);}if(hit){pack_hit_member=member?member-1:255;game_hit_enemy(j,b->damage,b->owner,sign(b->dx),sign(b->dy),bullet_kick(b->kind));pack_hit_member=255;if(b->kind!=RAIL)b->life=0;}}'''
assert old in s;s=s.replace(old,new)
old='if(j!=g.rail_hits[i][0]&&g.e[j].hp&&ab((int)g.e[j].x-b->x)<7&&ab((int)g.e[j].y-b->y)<8){game_hit_enemy(j,b->damage,2,sign(b->dx),sign(b->dy),4);b->life=0;}'
new='''if(j!=g.rail_hits[i][0]&&g.e[j].hp){uint8_t member=g.e[j].type>=16?pack_point(j,b->x,b->y):0;if(g.e[j].type>=16?member!=0:(ab((int)g.e[j].x-b->x)<7&&ab((int)g.e[j].y-b->y)<8)){pack_hit_member=member?member-1:255;game_hit_enemy(j,b->damage,2,sign(b->dx),sign(b->dy),4);pack_hit_member=255;b->life=0;}}'''
assert old in s;s=s.replace(old,new)
s+='\n#include "packs.inc"\n';p.write_text(s)
p=r/'src/game.h';p.write_text(p.read_text().replace('uint8_t game_wave_cap(', 'uint16_t game_wave_cap('))
p=r/'tests/pack_model.c';s=p.read_text();a=s.index('#define crowd_fits_one');b=s.index('static void setup',a);p.write_text(s[:a]+s[b:])
print('Integrated portable pack bodies, health, bullets, rail, explosions, population and spawning')
