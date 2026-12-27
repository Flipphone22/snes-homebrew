#include "game.h"
#define PACK_RULES_IMPL
#include "packs.h"
#include "cold.h"
#include <string.h>
#include <stddef.h>
#ifdef SNES
#include "snes.h"
#define PERF(v) (perf_stage=(v))
#elif defined(NATIVE_C_PROFILE)
extern volatile uint8_t native_perf_stage;
#define PERF(v) (native_perf_stage=(v))
#else
#define PERF(v) ((void)0)
#endif
#ifdef NATIVE_C
/* Bound register pressure inside each hot kernel. The native ABI has a small
 * register file; spilling an entire inlined update can exceed call overhead. */
#define C_KERNEL __attribute__((noinline))
#else
#define C_KERNEL
#endif

Game g;
#ifdef NATIVE_C
static uint8_t population_valid;
static uint16_t effect_scan;
#endif

/* v136 handles bounded odd-stride indexing, but these lookup tables still
 * beat computed actor addresses in the complete native C replays. */
#ifdef NATIVE_C
#include "../assets/state_pointers.h"
#define ENEMY(i) (*enemy_addresses[(i)])
#define BULLET(i) (g.b[(i)])
#define PLAYER(i) (*player_addresses[(i)])
#define RAIL_ROW(i) (*rail_addresses[(i)])
#define BINDING_ROW(i) (*binding_addresses[(i)])
#else
#define ENEMY(i) (g.e[(i)])
#define BULLET(i) (g.b[(i)])
#define PLAYER(i) (g.p[(i)])
#define RAIL_ROW(i) (g.rail_hits[(i)])
#define BINDING_ROW(i) (g.settings.bindings[(i)])
#endif

uint16_t round_elapsed;
uint8_t shake_ticks,devil_source,run_round;
const char *const weapon_names[WEAPONS]={"PISTOL","UZI","SHOTGUN","BARRELS","GRENADE","WALLS","CLAYMORE","ROCKET","CHARGES","RAILGUN"};
static const int8_t vx[8]={0,1,1,1,0,-1,-1,-1},vy[8]={-1,-1,0,1,1,1,0,-1};
uint8_t flow[CELLS];
#ifdef SNES
#define clear_flow() native_flow_reset()
#else
#define clear_flow() memset(flow,255,sizeof(flow))
#endif
uint8_t enemy_head[192],enemy_next[ENEMIES];
uint16_t flow_head,flow_tail;
uint8_t flow_dirty=1;
uint8_t enemy_base_speed,enemy_skip_diagonal;
static uint16_t flow_targets[2];
static uint16_t pending_head,pending_tail,pending_count;
#ifndef SNES
static uint16_t flow_queue[CELLS];
static uint16_t pending_cells[CELLS];
#endif
#ifdef NATIVE_C
/* Exact word remainders avoid the general division runtime for fixed divisors. */
static uint16_t native_mod3(uint16_t value){
 uint16_t r=(value&255u)+(value>>8);
 r=(r&15u)+(r>>4);r=(r&3u)+(r>>2);r=(r&3u)+(r>>2);
 return r>=3?r-3:r;
}
static uint16_t native_mod10(uint16_t value){
 /* 16 is 1 modulo 5. Fold value/2, then restore the original low bit. */
 uint16_t half=value>>1,r=(half&255u)+(half>>8);
 r=(r&15u)+(r>>4);r=(r&15u)+(r>>4);
 if(r>=10)r-=10;if(r>=5)r-=5;
 return (r<<1)+(value&1u);
}
#endif
static uint16_t rnd(void){g.seed^=g.seed<<7;g.seed^=g.seed>>9;g.seed^=g.seed<<8;return g.seed;}
static int ab(int x){return x<0?-x:x;}
static int8_t sign(int x){return x>0?1:x<0?-1:0;}
uint16_t game_cell(int16_t x,int16_t y){
#ifdef NATIVE_C
 /* Casting also rejects negative coordinates, using two word comparisons. */
 if((uint16_t)x>=WORLD_W||(uint16_t)y>=WORLD_H)return NO_CELL;
#else
 if(x<0||x>=WORLD_W||y<0||y>=WORLD_H)return NO_CELL;
#endif
 return ((uint16_t)y>>4)*MAP_W+((uint16_t)x>>4);
}
static uint8_t solid(uint16_t c){return c==NO_CELL||g.cells[c]==STONE||g.cells[c]==BARREL||g.cells[c]==WALL;}
#ifdef NATIVE_C
#include "terrain.inc"
#endif
#ifdef SNES
_Static_assert(offsetof(Game,cells)==36,"native_fits requires the declared Game layout");
_Static_assert(offsetof(Game,rail_hits)==3287,"native rail hit masks require the declared Game layout");
_Static_assert(offsetof(Game,e)==1740,"native enemy count requires the declared Game layout");
_Static_assert(offsetof(Game,blood)==1572,"native world renderer requires the declared Game layout");
_Static_assert(offsetof(Game,blood_more)==3594,"native blood planes require the declared Game layout");
_Static_assert(sizeof(Enemy)==11&&offsetof(Enemy,flash)==10,"native enemy renderer requires the declared Enemy layout");
static uint8_t fits_props(int x,int y,uint8_t props){collision_x=x;collision_y=y;collision_props=props;return native_fits();}
#else
/* Validate the whole rectangle once; then test scalar corner addresses.
 * This avoids constructing and walking a temporary far-pointer array. */
static uint8_t fits_cell(uint16_t c,uint8_t props){uint8_t t=g.cells[c];return t!=STONE&&(!props||(t!=BARREL&&t!=WALL));}
static uint8_t fits_props(int x,int y,uint8_t props){
#ifdef NATIVE_C
 return terrain_cached_fit(x,y,props,0);
#else
 uint16_t left,right,top,bottom;
 if((uint16_t)x<4||(uint16_t)x>=WORLD_W-4||(uint16_t)y<3||(uint16_t)y>=WORLD_H-3)return 0;
 left=((uint16_t)x-4)>>4;right=((uint16_t)x+4)>>4;
 top=(((uint16_t)y-3)>>4)*MAP_W;bottom=(((uint16_t)y+3)>>4)*MAP_W;
 if(!fits_cell(top+left,props))return 0;
 if(right!=left&&!fits_cell(top+right,props))return 0;
 if(bottom!=top){if(!fits_cell(bottom+left,props))return 0;if(right!=left&&!fits_cell(bottom+right,props))return 0;}
 return 1;
#endif
}
#endif
static uint8_t fits(int x,int y){return fits_props(x,y,1);}
static uint8_t enemy_fits(Enemy *e,int x,int y){return e->type>=16?pack_terrain(e->type>>4,x,y,1):fits(x,y);}
/* One reserved world tile per enemy, plus a twelve-pixel body clearance. */
uint8_t crowd_stale=1;
#ifdef NATIVE_C
#include "projectile_grid.inc"
#endif
#ifdef SNES
uint16_t crowd_actor,crowd_x,crowd_y,crowd_old_x,crowd_old_y;
void native_crowd_begin(void),native_crowd_move(void),native_crowd_claim(void),native_crowd_release(void);
uint8_t native_crowd_fits(void);
static void crowd_begin(void){native_crowd_begin();}
static uint8_t crowd_fits(uint8_t i,int x,int y){crowd_actor=i;crowd_x=x;crowd_y=y;return native_crowd_fits();}
static void crowd_claim(uint8_t i){crowd_actor=i;native_crowd_claim();}
static void crowd_release(uint8_t i){crowd_actor=i;native_crowd_release();}
static void crowd_move(uint8_t i,uint16_t x,uint16_t y){crowd_actor=i;crowd_old_x=x;crowd_old_y=y;crowd_x=ENEMY(i).x;crowd_y=ENEMY(i).y;native_crowd_move();}
#else
/* Coordinates belong to occupied tiles, not actor slots. Movement publishes
 * them even within the same tile. This avoids reconstructing an eleven-byte
 * actor pointer for each neighbour checked by the crowd broad phase. The
 * tile window bounds coordinate differences well below 256, so the low-byte
 * clearance test is exact even when a coordinate crosses 255/256. */
#ifdef NATIVE_C
/* Keep the three values read by a tile probe on one pointer induction. Four
 * bytes per tile avoids general multiplication when materializing a record. */
typedef struct { uint16_t owner,position; } CrowdCell;
_Static_assert(sizeof(CrowdCell)==4,"crowd record stride");
static CrowdCell crowd_cells[CELLS];
static uint16_t crowd_blockers[ENEMIES];
static uint8_t crowd_claimed[ENEMIES];
#define CROWD_OWNER(c) (crowd_cells[(c)].owner)
#define CROWD_X(c) ((uint8_t)crowd_cells[(c)].position)
#define CROWD_Y(c) ((uint8_t)(crowd_cells[(c)].position>>8))
#else
static uint8_t crowd_map[CELLS],crowd_position_x[CELLS],crowd_position_y[CELLS];
#define CROWD_OWNER(c) (crowd_map[(c)])
#define CROWD_X(c) (crowd_position_x[(c)])
#define CROWD_Y(c) (crowd_position_y[(c)])
#endif
static void crowd_publish(uint16_t c,uint8_t i,uint16_t x,uint16_t y){
#ifdef NATIVE_C
 crowd_cells[c].owner=i;
 crowd_cells[c].position=(uint16_t)(uint8_t)x|((uint16_t)(uint8_t)y<<8);
#else
 CROWD_OWNER(c)=i;CROWD_X(c)=x;CROWD_Y(c)=y;
#endif
}
static void crowd_clear(void){
#ifdef NATIVE_C
 uint16_t c;for(c=0;c<CELLS;c++)CROWD_OWNER(c)=255;
 memset(crowd_blockers,255,sizeof(crowd_blockers));
 memset(crowd_claimed,0,sizeof(crowd_claimed));
#else
 memset(crowd_map,255,sizeof(crowd_map));
#endif
}
static uint8_t crowd_fits(uint8_t i,int x,int y);
static void crowd_claim(uint8_t i),crowd_release(uint8_t i);

#ifdef NATIVE_C
static inline __attribute__((always_inline)) uint8_t crowd_record_clear(const CrowdCell *cell,uint16_t actor,uint16_t low_x,uint16_t low_y,uint16_t span){
 uint16_t position;
 if(cell->owner==255||cell->owner==actor)return 1;
 position=cell->position;
 return ((position-low_x)&255u)>=span||(((position>>8)-low_y)&255u)>=span;
}
/* Like the assembly shortcut, cached ordinary actors get a fresh full-world
 * bounds check; packs use the complete tile scan. Claim/release tracking
 * rejects a released actor even before its position changes. A hint expires
 * on its first miss, avoiding repeated checks of a distant former blocker. */
static inline __attribute__((always_inline)) uint8_t crowd_blocker_clear(uint16_t blocker,int x,int y){
 Enemy *e;
 if(!crowd_claimed[blocker])return 1;
 e=&ENEMY(blocker);
 if(!e->hp||e->type>=16)return 1;
 if((unsigned)(e->x-x+11)>22||(unsigned)(e->y-y+11)>22)return 1;
 return 0;
}
static uint8_t crowd_remember(uint16_t actor,const CrowdCell *cell){
 uint16_t c=cell->owner;
 if(ENEMY(c).type>=16)return 0;
 crowd_blockers[actor]=c;
 return 0;
}
#endif
#ifdef NATIVE_C
/* Native calls keep scalar arguments in the CPU's word mode. */
static uint8_t crowd_window_clear(uint16_t i,int x,int y,uint16_t radius){
#else
static uint8_t crowd_window_clear(uint8_t i,int x,int y,uint8_t radius){
#endif
 unsigned cy,x0,x1,y0,y1;
#ifndef NATIVE_C
 unsigned cx;uint16_t at;
#endif
#ifdef NATIVE_C
 uint16_t actor=i,span=(uint8_t)(radius*2+1),low_x=(uint8_t)(x-radius),low_y=(uint8_t)(y-radius);
#else
 uint8_t owner,span=radius*2+1,low_x=x-radius,low_y=y-radius;
#endif
 x0=x<radius?0:(x-radius)>>4;x1=x>WORLD_W-radius-1?MAP_W-1:(x+radius)>>4;
 y0=y<radius?0:(y-radius)>>4;y1=y>WORLD_H-radius-1?MAP_H-1:(y+radius)>>4;
#ifdef NATIVE_C
 for(cy=y0;cy<=y1;cy++){
  const CrowdCell *row=&crowd_cells[cy*MAP_W+x0];uint16_t width=x1-x0;
  if(!crowd_record_clear(row,actor,low_x,low_y,span))return crowd_remember(actor,row);
  if(width>0&&!crowd_record_clear(row+1,actor,low_x,low_y,span))return crowd_remember(actor,row+1);
  if(width>1&&!crowd_record_clear(row+2,actor,low_x,low_y,span))return crowd_remember(actor,row+2);
  if(width>2&&!crowd_record_clear(row+3,actor,low_x,low_y,span))return crowd_remember(actor,row+3);
  /* Current body radii span at most four columns; retain the general tail
   * so larger future query footprints remain correct. */
  for(uint16_t n=4;n<=width;n++)if(!crowd_record_clear(row+n,actor,low_x,low_y,span))return crowd_remember(actor,row+n);
 }
#else
 for(cy=y0;cy<=y1;cy++){at=cy*MAP_W+x0;for(cx=x0;cx<=x1;cx++,at++){
  owner=CROWD_OWNER(at);if(owner!=255&&owner!=i&&
   (uint8_t)(CROWD_X(at)-low_x)<span&&
   (uint8_t)(CROWD_Y(at)-low_y)<span)return 0;
 }}
#endif
 return 1;
}
static uint8_t crowd_tile_clear(uint8_t i,uint16_t c){return CROWD_OWNER(c)==255||CROWD_OWNER(c)==i;}
static uint8_t crowd_fits_one(uint8_t i,int x,int y){uint16_t c=game_cell(x,y);
 if(c==NO_CELL||!crowd_tile_clear(i,c))return 0;
#ifdef NATIVE_C
 {uint16_t blocker=crowd_blockers[i];if(blocker!=NO_CELL){
  if(!crowd_blocker_clear(blocker,x,y))return 0;
  crowd_blockers[i]=NO_CELL;
 }}
#endif
 return crowd_window_clear(i,x,y,11);
}
/* Four overlapping 23x23 body-clearance boxes form one 39x39 box. */
static uint8_t crowd_fits_pack(uint8_t i,int x,int y){
 uint16_t left,right,top,bottom;
 if((uint16_t)x<8||(uint16_t)x>=WORLD_W-8||(uint16_t)y<8||(uint16_t)y>=WORLD_H-8)return 0;
 left=((uint16_t)x-8)>>4;right=((uint16_t)x+8)>>4;
 top=(((uint16_t)y-8)>>4)*MAP_W;bottom=(((uint16_t)y+8)>>4)*MAP_W;
 return crowd_tile_clear(i,top+left)&&crowd_tile_clear(i,top+right)&&
  crowd_tile_clear(i,bottom+left)&&crowd_tile_clear(i,bottom+right)&&crowd_window_clear(i,x,y,19);
}
static uint8_t pack_terrain_full(int x,int y,uint8_t props){
#ifdef NATIVE_C
 return terrain_cached_fit(x,y,props,1);
#else
 uint16_t cx,cy,left,right,top,bottom,at;
 if((uint16_t)x<12||(uint16_t)x>=WORLD_W-12||(uint16_t)y<11||(uint16_t)y>=WORLD_H-11)return 0;
 left=((uint16_t)x-12)>>4;right=((uint16_t)x+12)>>4;
 top=((uint16_t)y-11)>>4;bottom=((uint16_t)y+11)>>4;
 for(cy=top;cy<=bottom;cy++){at=cy*MAP_W+left;for(cx=left;cx<=right;cx++,at++)if(!fits_cell(at,props))return 0;}
 return 1;
#endif
}
static void crowd_claim_one(uint8_t i){Enemy *e=&ENEMY(i);uint16_t c=game_cell(e->x,e->y);if(c!=NO_CELL){crowd_publish(c,i,e->x,e->y);
#ifdef NATIVE_C
 crowd_claimed[i]=1;
#endif
}}
static void crowd_release_one(uint8_t i){uint16_t c=game_cell(ENEMY(i).x,ENEMY(i).y);if(!crowd_stale&&c!=NO_CELL&&CROWD_OWNER(c)==i)CROWD_OWNER(c)=255;
#ifdef NATIVE_C
 crowd_claimed[i]=0;
#endif
}
static void crowd_move_one(uint8_t i,uint16_t oldx,uint16_t oldy){
 Enemy *e=&ENEMY(i);uint16_t x=e->x,y=e->y,oldcell,newcell;if(x==oldx&&y==oldy)return;
 if(!crowd_fits_one(i,x,y)){
  if(x!=oldx&&y!=oldy&&crowd_fits_one(i,x,oldy))y=oldy;
  else if(x!=oldx&&y!=oldy&&fits(oldx,y)&&crowd_fits_one(i,oldx,y))x=oldx;
  else{x=oldx;y=oldy;}
 }
 newcell=game_cell(x,y);
#ifdef NATIVE_C
 /* Movement within one tile only updates its published coordinates. */
 if(((x^oldx)|(y^oldy))&0xfff0u){
  oldcell=game_cell(oldx,oldy);
  if(oldcell!=newcell&&oldcell!=NO_CELL&&CROWD_OWNER(oldcell)==i)CROWD_OWNER(oldcell)=255;
 }
#else
 oldcell=game_cell(oldx,oldy);
 if(oldcell!=newcell&&oldcell!=NO_CELL&&CROWD_OWNER(oldcell)==i)CROWD_OWNER(oldcell)=255;
#endif
 if(newcell!=NO_CELL){crowd_publish(newcell,i,x,y);}e->x=x;e->y=y;
#ifdef NATIVE_C
 if(((x^oldx)|(y^oldy))&0xffe0u)projectile_grid_mark(i);
#endif
}
static uint8_t crowd_fits(uint8_t i,int x,int y){return ENEMY(i).type>=16?pack_fits(i,x,y):crowd_fits_one(i,x,y);}
static void crowd_claim(uint8_t i){if(ENEMY(i).type>=16)pack_claim(i);else crowd_claim_one(i);}
static void crowd_release(uint8_t i){if(ENEMY(i).type>=16)pack_release(i);else crowd_release_one(i);}
static void crowd_move(uint8_t i,uint16_t x,uint16_t y){if(ENEMY(i).type>=16)pack_move(i,x,y);else crowd_move_one(i,x,y);}
static void crowd_begin(void);
#endif
static COLD uint8_t crowd_rehome(uint8_t i){
 Enemy *e=&ENEMY(i);int cx=e->x>>4,cy=e->y>>4,r,dy,dx,x,y;
 if(cx>=MAP_W)cx=MAP_W-1;if(cy>=MAP_H)cy=MAP_H-1;
 for(r=0;r<MAP_W+MAP_H;r++)for(dy=-r;dy<=r;dy++){
  dx=r-ab(dy);y=(cy+dy)*16+8;x=(cx-dx)*16+8;
  if(!solid(game_cell(x,y))&&crowd_fits(i,x,y)){e->x=x;e->y=y;return 1;}
  x=(cx+dx)*16+8;if(dx&&!solid(game_cell(x,y))&&crowd_fits(i,x,y)){e->x=x;e->y=y;return 1;}
 }
 return 0;
}
#ifdef SNES
COLD void game_enemy_unstack(void){uint8_t i=crowd_actor;crowd_rehome(i);enemy_visual_dirty[i]=1;grid_actor_event=i;native_grid_enqueue();}
#else
static void crowd_begin(void){uint8_t i;if(!crowd_stale)return;
#ifdef NATIVE_C
 projectile_grid_reset();
#endif
 crowd_clear();crowd_stale=0;for(i=0;i<ENEMIES;i++)if(ENEMY(i).hp){if(!crowd_fits(i,ENEMY(i).x,ENEMY(i).y))crowd_rehome(i);crowd_claim(i);}}
#endif
static void sound(uint8_t s){static const uint8_t priority[14]={0,3,2,5,4,6,3,3,3,3,1,3,1,3};if(priority[s]>=priority[g.sound])g.sound=s;}
static void cell_set(uint16_t c,uint8_t t,uint8_t hp){
#ifdef NATIVE_C
 terrain_cache_changed(c,g.cells[c],t);
#endif
#ifdef SNES
 uint8_t old=g.cells[c];if(old!=t&&((old>=STONE&&old<=WALL)||(t>=STONE&&t<=WALL))){if(!++collision_revision)native_collision_reset();}
#endif
if(g.cells[c]==BARREL||g.cells[c]==WALL||t==BARREL||t==WALL)flow_dirty=1;g.cells[c]=t;g.health[c]=hp;
#ifdef SNES
 world_cell=c;native_world_dirty();
#endif
 g.dirty=1;}
uint8_t game_blood_level(uint16_t c){uint8_t mask;if(c>=CELLS)return 0;mask=1<<(c&7);if(!(g.blood[c>>3]&mask))return 0;return 1+((g.blood_more[c>>3]&mask)?1:0)+((g.blood_more[CELLS/8+(c>>3)]&mask)?2:0);}
#ifdef SNES
static void stain(uint16_t x,uint16_t y){particle_x=x;particle_y=y;native_stain();}
static void effect(uint16_t x,uint16_t y,uint8_t kind,int8_t dx,int8_t dy){particle_x=x;particle_y=y;particle_kind=kind;particle_dx=dx;particle_dy=dy;native_effect_spawn();}
#else
static void stain(uint16_t x,uint16_t y){uint16_t c=game_cell(x,y);uint8_t level,mask;if(c==NO_CELL)return;level=game_blood_level(c);if(level==4)return;mask=1<<(c&7);g.blood[c>>3]|=mask;g.blood_more[c>>3]=(g.blood_more[c>>3]&~mask)|((level&1)?mask:0);g.blood_more[CELLS/8+(c>>3)]=(g.blood_more[CELLS/8+(c>>3)]&~mask)|((level&2)?mask:0);
#ifdef SNES
 world_cell=c;native_world_dirty();
#endif
 g.dirty=1;}
static void effect(uint16_t x,uint16_t y,uint8_t kind,int8_t dx,int8_t dy){
#ifdef NATIVE_C
 /* Earlier slots remain occupied until the next effect update. Remembering
  * the next unchecked slot preserves first-free order and avoids rescanning
  * full slots for every particle spawned during the same update. */
 uint16_t i=effect_scan;
#else
 uint8_t i=0;
#endif
 for(;i<FX;i++)if(!g.fx[i].life){Effect *f=&g.fx[i];f->x=x;f->y=y;f->kind=kind;f->dx=dx;f->dy=dy;f->life=kind?16:10;
#ifdef NATIVE_C
  effect_scan=i+1;
#endif
  return;
 }
#ifdef NATIVE_C
 effect_scan=FX;
#endif
}
#endif
static void supply(Player *p){uint8_t j;for(j=1;j<=g.unlocked;j++)p->ammo[j]=game_capacity(j);}
static COLD void revive(uint8_t i,uint8_t rearm){
 Player *p=&PLAYER(i),*other=&PLAYER(i^1);p->x=i?280:232;p->y=200;
 if(g.tick&&other->hp){p->x=other->x;p->y=other->y;if(fits(p->x+(i?24:-24),p->y))p->x+=i?24:-24;else if(fits(p->x,p->y+24))p->y+=24;}
 p->hp=100;p->inv=90;p->revive=p->stun=p->charge=p->diag=p->cool=0;p->kx=p->ky=0;if(rearm)supply(p);
}
void game_camera(void){
#ifdef SNES
 native_camera();
#else
 int x,y;Player *p=&PLAYER(0);if(!p->hp&&PLAYER(1).hp)p=&PLAYER(1);
 x=p->x;y=p->y;if(g.mode!=SOLO&&PLAYER(0).hp&&PLAYER(1).hp){x=(PLAYER(0).x+PLAYER(1).x)/2;y=(PLAYER(0).y+PLAYER(1).y)/2;}
 x-=128;y-=88;if(x<0)x=0;if(x>WORLD_W-256)x=WORLD_W-256;if(y<0)y=0;if(y>WORLD_H-176)y=WORLD_H-176;
 g.camera_x=x;g.camera_y=y;
#endif
 if(shake_ticks&&g.scene==PLAY){int x=(int)g.camera_x+((g.tick&1)?2:-2),y=(int)g.camera_y+((g.tick&2)?1:-1);g.camera_x=x<0?0:x>256?256:x;g.camera_y=y<0?0:y>208?208:y;}
}
void game_init(void){
#ifdef NATIVE_C
 population_valid=0;effect_scan=0;projectile_grid_reset();
#endif
 round_elapsed=0;shake_ticks=0;devil_source=255;run_round=0;pack_cursor=pack_entities=pack_motion_mask=pack_defer_split=0;pack_hit_member=255;population_alive=0;
 crowd_stale=1;
#ifdef SNES
 grid_stale=1;effect_cursor=0;shot_cursor=0;
#endif
memset(&g,0,sizeof(g));g.settings=default_settings;g.seed=0x4b1d;g.scene=TITLE;g.combo=g.peak=1;g.last_upgrade=255;g.dirty=1;game_load_map();}
COLD void game_start_impl(void){
#ifdef NATIVE_C
 population_valid=0;effect_scan=0;projectile_grid_reset();
#endif
 round_elapsed=0;shake_ticks=0;devil_source=255;run_round=0;pack_cursor=pack_entities=pack_motion_mask=pack_defer_split=0;pack_hit_member=255;population_alive=0;
 crowd_stale=1;
#ifdef SNES
 grid_stale=1;effect_cursor=0;shot_cursor=0;
#endif
 static const uint8_t waves[4]={1,10,20,35},multipliers[4]={1,10,30,50};
 uint8_t mode=g.mode>COOP?SOLO:g.mode,map=g.map,best_wave=g.best_wave;uint16_t seed=g.seed,best_combo=g.best_combo;uint32_t highscore=g.highscore;Settings settings=g.settings;
 memset(&g,0,sizeof(g));g.mode=mode;g.map=map;g.settings=settings;g.best_wave=best_wave;g.best_combo=best_combo;g.highscore=highscore;g.seed=seed?seed:0x4b1d;g.scene=PLAY;g.dirty=1;g.combo=g.peak=1;g.flags[PISTOL]=F_UNLOCK;
 game_load_map();game_progression(multipliers[settings.difficulty]);g.wave=waves[settings.difficulty]-1;
 revive(0,1);if(mode!=SOLO)revive(1,1);PLAYER(0).dir=6;PLAYER(1).dir=2;g.intermission=15;g.notice_timer=0;
 if(settings.difficulty&&mode!=VERSUS){PLAYER(0).weapon=g.unlocked;PLAYER(1).weapon=g.unlocked;}
 clear_flow();flow_head=flow_tail=pending_head=pending_tail=pending_count=0;game_camera();
}
void game_record(void){if(g.mode!=VERSUS){if(g.score>g.highscore)g.highscore=g.score;if(g.peak>g.best_combo)g.best_combo=g.peak;if(g.wave>g.best_wave)g.best_wave=g.wave;}g.save_dirty=1;}
static void kill_enemy(uint8_t i,uint8_t owner){
 Enemy *e=&ENEMY(i);uint16_t c;
#ifdef NATIVE_C
 if(population_valid){if(population_alive)population_alive--;else population_valid=0;}
#endif
 if(e->type<16)crowd_release(i);
#ifdef SNES
 grid_actor_event=i;native_grid_enqueue();
#endif
 e->hp=0;
#ifdef NATIVE_C
 projectile_grid_mark(i);
#endif
 g.kills++;game_progression(g.combo<999?g.combo+1:999);g.score+=(uint16_t)(10*g.combo);if(g.multikill<99)g.multikill++;g.multikill_time=game_combo_duration(g.combo)/6+1;
 stain(e->x,e->y);effect(e->x,e->y,1,-2,-1);effect(e->x,e->y,1,2,1);
 c=game_cell(e->x,e->y);if(c!=NO_CELL&&!g.cells[c]&&(rnd()&7)==0)cell_set(c,(rnd()&1)?MEDKIT:AMMO,0);(void)owner;sound(2);
}
#ifdef SNES
uint16_t hit_index,hit_damage;
int8_t hit_dx,hit_dy;
uint8_t hit_power,hit_owner;
void native_damage(void);
void game_finish_hit(void){kill_enemy(hit_index,hit_owner);}
#endif
static uint8_t recoil_power(uint8_t power){
#ifdef NATIVE_C
 /* Keep the same rounded scale while exposing constant multipliers to the
  * native backend, which otherwise calls the general 16-bit multiply. */
 if(g.wave<10)return power;
 if(g.wave<20)return ((uint16_t)power*7+4)>>3;
 if(g.wave<30)return ((uint16_t)power*6+4)>>3;
 if(g.wave<40)return ((uint16_t)power*5+4)>>3;
 return ((uint16_t)power*4+4)>>3;
#else
 uint8_t scale=g.wave<10?8:g.wave<20?7:g.wave<30?6:g.wave<40?5:4;
 return ((uint16_t)power*scale+4)>>3;
#endif
}
void game_hit_enemy(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power){
 if(ENEMY(i).type>=16)pack_damage(i,damage,owner,dx,dy,power);else game_hit_enemy_one(i,damage,owner,dx,dy,power);
}
static void game_hit_enemy_one(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power){
#ifdef SNES
 hit_index=i;hit_damage=damage;hit_dx=dx;hit_dy=dy;hit_power=power;hit_owner=owner;native_damage();
#else
 Enemy *e=&ENEMY(i);if(!e->hp)return;
#ifdef NATIVE_C
 effect(e->x,e->y,1,dx*2+(int8_t)native_mod3(rnd())-1,dy*2-1);
#else
 effect(e->x,e->y,1,dx*2+(int8_t)(rnd()%3)-1,dy*2-1);
#endif
 effect(e->x,e->y,1,-dx,1);stain(e->x,e->y);
 if(e->hp<=damage){kill_enemy(i,owner);return;}power=recoil_power(power);if(dx&&dy)power=(power*3+2)/4;e->hp-=damage;e->kx=dx*power;e->ky=dy*power;e->stun=(uint8_t)(power+12);e->flash=4;sound(2);
#endif
}

static void hurt(uint8_t i,uint8_t damage,uint8_t owner){
 Player *p=&PLAYER(i);if(!p->hp||p->inv)return;p->hp=p->hp>damage?p->hp-damage:0;p->inv=20;sound(3);
 if(!p->hp){p->cool=240;p->revive=p->charge=0;}(void)owner;
}
static void arm(uint16_t c,uint8_t owner){
 if(!(g.health[c]&127))return;g.health[c]=(owner&1)<<7;
#ifdef SNES
 {uint16_t a=0x2000+pending_tail*2;REG(0x2181)=(uint8_t)a;REG(0x2182)=a>>8;REG(0x2183)=1;REG(0x2180)=(uint8_t)c;REG(0x2180)=c>>8;}
#else
 pending_cells[pending_tail]=c;
#endif
 if(++pending_tail==CELLS)pending_tail=0;pending_count++;
}
static uint16_t pop_blast(void){uint16_t c;
#ifdef SNES
 uint16_t a=0x2000+pending_head*2;REG(0x2181)=(uint8_t)a;REG(0x2182)=a>>8;REG(0x2183)=1;c=REG(0x2180);c|=(uint16_t)REG(0x2180)<<8;
#else
 c=pending_cells[pending_head];
#endif
 if(++pending_head==CELLS)pending_head=0;pending_count--;return c;
}
#ifdef SNES
uint16_t shot_x,shot_y;
uint8_t shot_dir,shot_kind,shot_owner;
uint8_t native_shot(void);
#endif
static uint8_t shot(uint16_t x,uint16_t y,uint8_t dir,uint8_t kind,uint8_t owner);
#ifdef SNES
uint16_t blast_x,blast_y,blast_radius,blast_index;
uint8_t blast_damage,blast_owner;
void native_blast_enemies(void);
void native_blast_props(void);
uint16_t blast_cell;
void game_blast_prop(void){if(g.cells[blast_cell]==WALL)cell_set(blast_cell,FLOOR,0);else arm(blast_cell,blast_owner);}
void game_blast_hit(void){Enemy *e=&ENEMY(blast_index);game_hit_enemy(blast_index,blast_damage,blast_owner,sign(e->x-blast_x),sign(e->y-blast_y),8);}
#endif
static void blast(uint16_t x,uint16_t y,uint8_t owner,uint8_t weapon){
 uint8_t i,radius=weapon==FRAGMENT?16:weapon==MINES?24:32,damage=weapon==FRAGMENT?3:weapon==ROCKET?10:8;uint16_t c,flags=weapon<WEAPONS?g.flags[weapon]:0;int dx,dy,reach;
 if(flags&F_BIGGER)radius*=2;else if(flags&F_BIG)radius+=radius/2;effect(x,y,0,0,0);
 if(weapon!=FRAGMENT)shake_ticks=8;
#ifdef SNES
 blast_x=x;blast_y=y;blast_radius=radius;blast_damage=damage;blast_owner=owner;native_blast_enemies();
#else
 pack_defer_split=1;for(i=0;i<ENEMIES;i++){Enemy *e=&g.e[i];if(e->hp){if(e->type>=16)pack_blast(i,x,y,radius,damage,owner);else if(ab(e->x-x)<radius&&ab(e->y-y)<radius)game_hit_enemy(i,damage,owner,sign(e->x-x),sign(e->y-y),8);}}pack_defer_split=0;
#endif
 if(g.mode==VERSUS||g.settings.friendly)for(i=0;i<2;i++)if((g.mode!=SOLO||!i)&&ab(PLAYER(i).x-x)<radius-8&&ab(PLAYER(i).y-y)<radius-8){uint8_t before=PLAYER(i).inv;hurt(i,30,owner);if(!before){PLAYER(i).kx=sign(PLAYER(i).x-x)*5;PLAYER(i).ky=sign(PLAYER(i).y-y)*5;PLAYER(i).stun=5;}}
#ifdef SNES
 if(x<WORLD_W&&y<WORLD_H)native_blast_props();else
#endif
 {reach=(radius+15)/16;for(dy=-reach;dy<=reach;dy++)for(dx=-reach;dx<=reach;dx++){c=game_cell((int)x+dx*16,(int)y+dy*16);if(c==NO_CELL)continue;if(g.cells[c]==BARREL||g.cells[c]==MINE||g.cells[c]==CHARGE)arm(c,owner);else if(g.cells[c]==WALL)cell_set(c,FLOOR,0);}}
 if(flags&F_CLUSTER)for(i=0;i<8;i++)shot(x,y,i,FRAGMENT,owner);sound(5);
}
void game_blast(uint16_t x,uint16_t y,uint8_t owner){blast(x,y,owner,BARRELS);}
static void tile_hit(uint16_t c,uint8_t damage,uint8_t owner){
 uint8_t hp;if(c==NO_CELL)return;hp=g.health[c]&127;if(g.cells[c]==BARREL||g.cells[c]==WALL){if(hp>damage){uint8_t next=(hp-damage)|((owner&1)<<7);if(g.cells[c]==WALL&&((hp-1)>>2)!=((hp-damage-1)>>2))cell_set(c,WALL,next);else g.health[c]=next;}else if(g.cells[c]==BARREL)arm(c,owner);else cell_set(c,FLOOR,0);}
}
static void break_blocked_prop(Enemy *e,Player *target){
 uint8_t d,n;uint16_t c;int distance=ab((int)e->x-target->x)+ab((int)e->y-target->y);
 for(d=0;d<8;d+=2)for(n=1;n<=2;n++){
  int x=(int)e->x+vx[d]*16*n,y=(int)e->y+vy[d]*16*n;c=game_cell(x,y);
  if(c==NO_CELL||g.cells[c]==STONE)break;
  if(g.cells[c]!=WALL&&g.cells[c]!=BARREL)continue;
  if(ab(x-target->x)+ab(y-target->y)<distance){tile_hit(c,1,0);e->cool=12;return;}break;
 }
}
static uint8_t shot(uint16_t x,uint16_t y,uint8_t dir,uint8_t kind,uint8_t owner){
#ifdef SNES
 shot_x=x;shot_y=y;shot_dir=dir;shot_kind=kind;shot_owner=owner;return native_shot();
#else

 uint8_t i,speed=kind==RAIL?6:3,life=kind==FRAGMENT?8:kind==GRENADE?20:kind==SHOTGUN?18:kind==RAIL?16:kind==ROCKET?60:22,damage=kind==SHOTGUN?2:kind==RAIL?4:kind==FRAGMENT?3:kind==WEAPONS?2:1;uint16_t flags=kind<WEAPONS?g.flags[kind]:0;
 if(flags&F_INFINITE)life=100;else if(flags&F_LONG)life+=life/2;if(flags&F_QUAD_DAMAGE)damage*=4;else if(flags&F_DOUBLE_DAMAGE)damage*=2;
 for(i=0;i<BULLETS;i++)if(!BULLET(i).life){Bullet *b=&BULLET(i);b->x=x;b->y=y;b->dx=vx[dir]*speed;b->dy=vy[dir]*speed;b->life=kind==GRENADE?90:life;b->kind=kind;b->owner=owner;b->age=0;b->damage=damage;if(kind==RAIL){memset(RAIL_ROW(i),0,ENEMIES/8);pack_rail_clear(i);}else if(owner==2){RAIL_ROW(i)[0]=devil_source;RAIL_ROW(i)[7]=0;}return i+1;}return 0;
#endif
}
static COLD uint16_t aim_length(uint32_t n){uint32_t result=0,bit=1UL<<30;while(bit>n)bit>>=2;while(bit){if(n>=result+bit){n-=result+bit;result=(result>>1)+bit;}else result>>=1;bit>>=2;}return result;}
COLD void game_devil_fire_impl(void){
 uint8_t i=overlay_arg&255,target=overlay_arg>>8,made;Enemy *e=&ENEMY(i);int dx=(int)PLAYER(target).x-e->x,dy=(int)PLAYER(target).y-e->y;uint16_t length=aim_length((uint32_t)((int32_t)dx*dx)+(uint32_t)((int32_t)dy*dy));int16_t fx,fy;uint8_t *row;
 if(!length)return;devil_source=i;made=shot(e->x,e->y,0,WEAPONS,2);if(!made)return;
 fx=(int32_t)dx*768/length;fy=(int32_t)dy*768/length;row=RAIL_ROW(made-1);row[0]=i;row[1]=row[2]=0;row[3]=(uint8_t)fx;row[4]=(uint16_t)fx>>8;row[5]=(uint8_t)fy;row[6]=(uint16_t)fy>>8;row[7]=0xd7;
 BULLET(made-1).dx=sign(dx);BULLET(made-1).dy=sign(dy);
}
static void fire_devil(uint8_t i,uint8_t target){overlay_arg=i|((uint16_t)target<<8);
#ifdef SNES
 overlay_command=O_DEVIL_SHOT;overlay_call();
#else
 game_devil_fire_impl();
#endif
}
static COLD void fire(uint8_t i,uint8_t held){
 Player *p=&PLAYER(i);uint8_t w=p->weapon,j,made,rays;int8_t spread;uint16_t c;if(p->cool)return;
 if(w==CHARGES||(w==MINES&&p->charge)){p->charge=0;j=0;for(c=0;c<CELLS;c++)if(g.cells[c]==(w==MINES?MINE:CHARGE)&&(g.health[c]>>7)==i){arm(c,i);j=1;}if(j){p->cool=8;sound(10);return;}}
 if(w&&!p->ammo[w]){g.notice_type=2;g.notice_weapon=w;g.notice_timer=80;sound(11);p->weapon=PISTOL;return;}
 if(w==BARRELS||w==WALLS||w==MINES||w==CHARGES){c=game_cell(p->x+vx[p->dir]*16,p->y+vy[p->dir]*16);if(c==NO_CELL||g.cells[c])return;
  for(j=0;j<2;j++)if(PLAYER(j).hp&&ab(PLAYER(j).x-((c%MAP_W)*16+8))<12&&ab(PLAYER(j).y-((c/MAP_W)*16+8))<12)return;
  cell_set(c,w==BARRELS?BARREL:w==WALLS?WALL:w==CHARGES?CHARGE:MINE,(w==WALLS?16:2)|(i<<7));if(w==MINES)p->charge=1;sound(10);
 }else{
  made=shot(p->x,p->y,p->dir,w,i);if(!made)return;
  if(w==SHOTGUN){rays=g.flags[w]&F_WIDER?3:g.flags[w]&F_WIDE?2:1;for(spread=1;spread<=(int8_t)rays;spread++)for(j=0;j<2;j++){uint8_t index=shot(p->x,p->y,p->dir,w,i);if(index){int8_t offset=j?spread:-spread;BULLET(index-1).dx=vx[p->dir]*3-vy[p->dir]*offset;BULLET(index-1).dy=vy[p->dir]*3+vx[p->dir]*offset;}}}
  if(w==GRENADE){uint8_t speed=2+held/20;BULLET(made-1).dx=vx[p->dir]*speed;BULLET(made-1).dy=vy[p->dir]*speed;}
  sound(w==UZI?6:w==SHOTGUN?7:w==ROCKET?8:w==RAIL?9:1);
 }if(w)p->ammo[w]--;p->cool=game_fire_delay(w);
}
static COLD uint8_t clear_partner(uint8_t i,int x,int y){Player *other=&PLAYER(i^1),*p=&PLAYER(i);if(g.mode==SOLO||!g.settings.objects||!other->hp||ab(x-other->x)>=10||ab(y-other->y)>=8)return 1;return ab(x-other->x)+ab(y-other->y)>ab(p->x-other->x)+ab(p->y-other->y);}
static void cycle_weapon(Player *p,uint8_t reverse){
 do{p->weapon=reverse?(p->weapon?p->weapon-1:g.unlocked):(p->weapon+1)%(g.unlocked+1);}while(p->weapon&&!p->ammo[p->weapon]);p->charge=0;
}
static void player_step(uint8_t i,uint16_t pad,uint16_t edge){
 Player *p=&PLAYER(i),*other=&PLAYER(i^1);int dx=0,dy=0,nx,ny;uint8_t speed=2,*bind=BINDING_ROW(i),extra=6-bind[0]-bind[1]-bind[2];uint16_t c,fire_button=face_buttons[bind[0]],aim=face_buttons[bind[1]],revive_button=face_buttons[bind[2]];if(!p->hp)return;if(p->inv)p->inv--;if(p->cool)p->cool--;
 if(p->stun){p->stun--;p->charge=0;if(fits_props(p->x+p->kx,p->y,g.settings.objects))p->x+=p->kx;if(fits_props(p->x,p->y+p->ky,g.settings.objects))p->y+=p->ky;p->kx-=sign(p->kx);p->ky-=sign(p->ky);return;}
 if(edge&(R|face_buttons[extra]))cycle_weapon(p,0);if(edge&L)cycle_weapon(p,1);
 if(pad&LEFT)dx=-1;if(pad&RIGHT)dx=1;if(pad&UP)dy=-1;if(pad&DOWN)dy=1;
 if((dx||dy)&&!(pad&aim)){uint8_t d;for(d=0;d<8;d++)if(vx[d]==dx&&vy[d]==dy)p->dir=d;}
 if(dx&&dy){p->diag+=4;speed=1;if(p->diag>=10){p->diag-=10;speed=2;}}
 nx=p->x+dx*speed;ny=p->y+dy*speed;if(g.mode!=SOLO&&other->hp){if(ab(nx-other->x)>208)nx=p->x;if(ab(ny-other->y)>144)ny=p->y;}
 if(nx!=(int)p->x&&clear_partner(i,nx,p->y)&&fits_props(nx,p->y,g.settings.objects))p->x=nx;if(ny!=(int)p->y&&clear_partner(i,p->x,ny)&&fits_props(p->x,ny,g.settings.objects))p->y=ny;
 if(p->weapon==GRENADE){if(pad&fire_button){if(p->charge<60)p->charge++;}else if(p->charge){fire(i,p->charge);p->charge=0;}}
 else if((pad&fire_button)&&((p->weapon!=CHARGES&&p->weapon!=MINES)||(edge&fire_button)))fire(i,0);
 c=game_cell(p->x,p->y);if(c!=NO_CELL){if(g.cells[c]==MEDKIT&&p->hp<100){p->hp=100;cell_set(c,FLOOR,0);sound(4);}else if(g.cells[c]==AMMO&&g.unlocked){uint8_t w=1+rnd()%g.unlocked;p->ammo[w]=game_capacity(w);cell_set(c,FLOOR,0);g.notice_type=3;g.notice_weapon=w;g.notice_timer=60;sound(4);}}

 if(g.mode==COOP&&!other->hp&&ab(p->x-other->x)<20&&ab(p->y-other->y)<20){if(pad&revive_button){if(++other->revive>=60){other->hp=50;other->inv=90;other->revive=other->cool=other->stun=other->charge=0;other->kx=other->ky=0;flow_dirty=1;sound(4);}}else other->revive=0;}
}
static void queue_put(uint16_t at,uint16_t value){
#ifdef SNES
 uint16_t a=0x1800+at*2;REG(0x2181)=a;REG(0x2182)=a>>8;REG(0x2183)=1;REG(0x2180)=value;REG(0x2180)=value>>8;
#else
 flow_queue[at]=value;
#endif
}
#ifndef SNES
static uint16_t queue_get(uint16_t at){return flow_queue[at];}
#endif
#ifdef NATIVE_C
static inline __attribute__((always_inline)) void flow_discover(uint16_t n,uint8_t distance){
 if(flow[n]!=255||g.cells[n]==STONE)return;
 flow[n]=distance;queue_put(flow_tail++,n);
}
#endif
static void make_flow(void){
 uint16_t c;uint8_t i;
 if(flow_head==flow_tail){uint16_t a,b;if(g.tick&15)return;a=PLAYER(0).hp?game_cell(PLAYER(0).x,PLAYER(0).y):NO_CELL;b=PLAYER(1).hp?game_cell(PLAYER(1).x,PLAYER(1).y):NO_CELL;if(!flow_dirty&&a==flow_targets[0]&&b==flow_targets[1])return;flow_dirty=0;flow_targets[0]=a;flow_targets[1]=b;clear_flow();flow_head=flow_tail=0;for(i=0;i<2;i++){c=flow_targets[i];if(c!=NO_CELL&&flow[c]){flow[c]=0;queue_put(flow_tail++,c);}}}
#ifdef SNES
 native_flow();
#else
#ifdef NATIVE_C
 uint16_t budget=32;uint8_t distance;
 while(flow_head<flow_tail&&budget--){
  c=queue_get(flow_head++);distance=flow[c]+1;
  /* Preserve the reference up/down/left/right queue order. */
  if(c>=MAP_W)flow_discover(c-MAP_W,distance);
  if(c<CELLS-MAP_W)flow_discover(c+MAP_W,distance);
  if(c%MAP_W)flow_discover(c-1,distance);
  if(c%MAP_W<MAP_W-1)flow_discover(c+1,distance);
 }
#else
 uint16_t n;int next;uint8_t d,budget=32;
 while(flow_head<flow_tail&&budget--){c=queue_get(flow_head++);for(d=0;d<4;d++){next=(int)c+(d==0?-MAP_W:d==1?MAP_W:d==2?-1:1);if(next<0||next>=CELLS)continue;n=next;if((d==2&&!(c%MAP_W))||(d==3&&c%MAP_W==MAP_W-1))continue;if(flow[n]!=255||g.cells[n]==STONE)continue;flow[n]=flow[c]+1;queue_put(flow_tail++,n);}}
#endif
#endif
}
static COLD void spawn(void){
 uint8_t i,k,gate,first;int x,y;uint16_t c;static const uint16_t sx[8]={248,264,248,264,8,8,504,504},sy[8]={8,8,376,376,184,200,184,200};
 crowd_begin();
 for(i=0;i<ENEMIES;i++)if(!ENEMY(i).hp){first=rnd()&7;for(k=0;k<8;k++){gate=(first+k)&7;x=sx[gate];y=sy[gate];if(x>=(int)g.camera_x-16&&x<(int)g.camera_x+272&&y>=(int)g.camera_y-16&&y<(int)g.camera_y+192)continue;c=game_cell(x,y);if(!solid(c)&&crowd_fits(i,x,y))break;}if(k==8)return;memset(&ENEMY(i),0,sizeof(Enemy));ENEMY(i).x=x;ENEMY(i).y=y;ENEMY(i).type=g.settings.devils&&g.wave>=6&&run_round>=6&&(rnd()&(g.wave<15?15:7))==0?1:0;ENEMY(i).hp=game_enemy_health(ENEMY(i).type,g.wave);ENEMY(i).cool=45;
#ifdef NATIVE_C
 population_valid=0;
#endif
 {uint16_t room=game_wave_cap(g.wave)+1-game_population();uint8_t amount=room<4?room:4;if(amount>g.remaining)amount=g.remaining;g.remaining-=pack_spawn(i,amount);}crowd_claim(i);
#ifdef NATIVE_C
 projectile_grid_mark(i);
#endif
#ifdef SNES
 grid_actor_event=i;native_grid_enqueue();
#endif
 return;}
}
uint16_t game_wave_quota(uint8_t wave){uint16_t n=12+(uint16_t)((wave?wave:1)-1)*4;return g.mode==COOP?n+n/2:n;}
uint16_t game_wave_cap(uint8_t wave){uint16_t n=10+(uint16_t)((wave?wave:1)-1)*2+(g.mode==COOP?2:0);return n>ENEMIES*4?ENEMIES*4:n;}
uint8_t game_enemy_health(uint8_t type,uint8_t wave){uint16_t hp=type?20+(uint16_t)(wave>6?(wave-6)/6:0)*4:4+(uint16_t)(wave?wave-1:0)/5*2;return hp>240?240:hp;}
uint8_t game_enemy_damage(uint8_t projectile){uint8_t stage=(g.wave?g.wave-1:0)/5;if(stage>10)stage=10;return projectile?15+stage*3:10+stage*2;}
static COLD void begin_wave(uint16_t alive){
 uint8_t i,j,burst;uint16_t refill;
 if(g.wave<255)g.wave++;if(run_round<255)run_round++;round_elapsed=0;g.remaining=game_wave_quota(g.wave);g.spawn_timer=24;
 for(i=0;i<2;i++)if((!i||g.mode==COOP)&&PLAYER(i).hp){if(!alive){PLAYER(i).hp=100;supply(&PLAYER(i));}else{PLAYER(i).hp=PLAYER(i).hp>80?100:PLAYER(i).hp+20;for(j=1;j<=g.unlocked;j++){refill=game_capacity(j)/2;if(PLAYER(i).ammo[j]<refill)PLAYER(i).ammo[j]=refill;}}}
 burst=g.mode==COOP?6:4;while(burst--&&alive<game_wave_cap(g.wave)&&g.remaining){uint16_t before=g.remaining;spawn();alive+=before-g.remaining;}
 sound(13);
}
/* Keep scheduling resident: the gameplay overlay has a fixed 24 KiB window. */
static __attribute__((noinline)) void reinforce(uint16_t alive){
 uint16_t cap=game_wave_cap(g.wave);
 /* Late rounds retain an offscreen reserve after the initial quota is spent. */
 if(!g.remaining&&cap>ENEMIES)g.remaining=game_wave_quota(g.wave);
 if(!g.remaining)return;
 if(g.spawn_timer)g.spawn_timer--;
 else if(alive<cap){spawn();g.spawn_timer=g.wave<6?18:g.wave<12?16:g.wave<24?12:8;}
}
static C_KERNEL void step_enemy(uint8_t i,uint8_t speed){
 uint8_t target;uint16_t blocked;
#ifndef SNES
 int dx,dy,mx,my;
 uint8_t dist;uint16_t c,n,best;
#ifndef NATIVE_C
 uint8_t j;
#endif
#endif
 Enemy *e=&ENEMY(i);uint16_t oldx=e->x,oldy=e->y;if(e->type==1)speed*=2;if(e->flash)e->flash--;
  if(e->stun){e->stun--;if(e->kx){if(enemy_fits(e,e->x+e->kx,e->y))e->x+=e->kx;e->kx-=sign(e->kx);}if(e->ky){if(enemy_fits(e,e->x,e->y+e->ky))e->y+=e->ky;e->ky-=sign(e->ky);}crowd_move(i,oldx,oldy);return;}
  if((g.tick+i)&3)return;if(e->cool)e->cool=e->cool>4?e->cool-4:0;target=0;
#ifdef NATIVE_C
  /* Keep the selected relative position instead of loading it again through
   * the dynamic player pointer for contact and the no-flow steering case. */
  dx=PLAYER(0).x-oldx;dy=PLAYER(0).y-oldy;
  if(!PLAYER(0).hp){target=1;dx=PLAYER(1).x-oldx;dy=PLAYER(1).y-oldy;}
  else if(PLAYER(1).hp){int tx=PLAYER(1).x-oldx,ty=PLAYER(1).y-oldy;if(ab(tx)+ab(ty)<ab(dx)+ab(dy)){target=1;dx=tx;dy=ty;}}
  if(e->type>=16?pack_contact(i,target):(ab(dx)<11&&ab(dy)<10)){
#else
  if(!PLAYER(0).hp||(PLAYER(1).hp&&ab(e->x-PLAYER(1).x)+ab(e->y-PLAYER(1).y)<ab(e->x-PLAYER(0).x)+ab(e->y-PLAYER(0).y)))target=1;
  if(e->type>=16?pack_contact(i,target):(ab(e->x-PLAYER(target).x)<11&&ab(e->y-PLAYER(target).y)<10)){
#endif
   if(!PLAYER(target).inv&&PLAYER(target).hp){hurt(target,game_enemy_damage(0),target);if(PLAYER(target).hp){PLAYER(target).kx=sign(PLAYER(target).x-e->x)*3;PLAYER(target).ky=sign(PLAYER(target).y-e->y)*3;PLAYER(target).stun=4;}}return;
  }
  if(e->type==1&&!e->cool){fire_devil(i,target);e->cool=90;}
#ifdef SNES
  steer_enemy=(uint16_t)e;steer_target=(uint16_t)&PLAYER(target);steer_speed=speed;native_steer();blocked=steer_wall;if(blocked!=NO_CELL){if(!e->cool){tile_hit(blocked,1,0);e->cool=12;}return;}
#else
#ifndef NATIVE_C
  dx=PLAYER(target).x-e->x;dy=PLAYER(target).y-e->y;
#endif
  c=game_cell(e->x,e->y);if(c==NO_CELL)return;best=c;dist=flow[c];
#ifdef NATIVE_C
  /* Preserve up/down/left/right priority while avoiding the dynamic direction
   * selection and wrapped-column checks on every neighbour. */
  if(c>=MAP_W){n=c-MAP_W;if(flow[n]<dist){best=n;dist=flow[n];}}
  if(c<CELLS-MAP_W){n=c+MAP_W;if(flow[n]<dist){best=n;dist=flow[n];}}
  if(c%MAP_W){n=c-1;if(flow[n]<dist){best=n;dist=flow[n];}}
  if(c%MAP_W<MAP_W-1){n=c+1;if(flow[n]<dist){best=n;dist=flow[n];}}
#else
  for(j=0;j<4;j++){int nn=(int)c+(j==0?-MAP_W:j==1?MAP_W:j==2?-1:1);if(nn<0||nn>=CELLS)continue;n=nn;if(ab((int)(n%MAP_W)-(c%MAP_W))>1)continue;if(flow[n]<dist){best=n;dist=flow[n];}}
#endif
  if(best!=c){dx=(best%MAP_W)*16+8-e->x;dy=(best/MAP_W)*16+8-e->y;}dx=sign(dx);dy=sign(dy);
  /* dx/dy are exactly -1, 0 or +1 here. Select a signed step instead of
   * calling the general multiplier four times for a movement proposal. */
  mx=dx>0?speed:dx<0?-(int)speed:0;my=dy>0?speed:dy<0?-(int)speed:0;
  blocked=game_cell(e->x+mx+dx*4,e->y+my+dy*4);if(blocked!=NO_CELL&&(g.cells[blocked]==WALL||g.cells[blocked]==BARREL)){if(!e->cool){tile_hit(blocked,1,0);e->cool=12;}return;}
  if(!(dx&&dy&&enemy_skip_diagonal)){if(mx&&enemy_fits(e,e->x+mx,e->y))e->x+=mx;if(my&&enemy_fits(e,e->x,e->y+my))e->y+=my;}
  c=game_cell(e->x,e->y);
#endif
  crowd_move(i,oldx,oldy);
  if(e->x==oldx&&e->y==oldy&&!e->cool&&!((g.tick+i)&15))break_blocked_prop(e,&PLAYER(target));
}
#ifdef SNES
uint16_t enemy_event_actor;
uint8_t enemy_event_kind,enemy_event_index;
void game_enemy_event(void){
 Enemy *e=(Enemy *)enemy_event_actor;
 if(enemy_event_kind==3){uint8_t target=steer_target==(uint16_t)&PLAYER(1);Player *p=&PLAYER(target);uint8_t before=p->inv;hurt(target,game_enemy_damage(0),target);if(!before&&p->hp){p->kx=sign(p->x-e->x)*3;p->ky=sign(p->y-e->y)*3;p->stun=4;}return;}
 if(enemy_event_kind==1){if(!e->cool){tile_hit(steer_wall,1,0);e->cool=12;}return;}
 if(enemy_event_kind==4){if(!e->cool)break_blocked_prop(e,(Player *)steer_target);return;}
 if(enemy_event_kind==2){uint16_t c=steer_cell;uint8_t owner=g.health[c]>>7;cell_set(c,FLOOR,0);blast(e->x,e->y,owner,MINES);return;}
 step_enemy(enemy_event_index,enemy_base_speed);
}
#endif
static void enemy_step(void){
 PERF(12);make_flow();PERF(13);
#ifdef SNES
 __asm__ volatile("" ::: "memory");
#endif
 crowd_begin();
 enemy_base_speed=1+(g.wave>=12)+(g.wave>=24)+(g.wave>=40)+(g.wave>=60);
#ifdef NATIVE_C
 enemy_skip_diagonal=native_mod10(g.tick>>2)>=7;
#else
 enemy_skip_diagonal=((g.tick>>2)%10)>=7;
#endif
#ifdef SNES
 steer_speed=enemy_base_speed;native_enemy_simulate();
#else
 uint8_t i,speed=enemy_base_speed;
 for(i=0;i<ENEMIES;i++)if(g.e[i].hp){
  if(g.e[i].stun||!((g.tick+i)&3))step_enemy(i,speed);
  else if(g.e[i].flash)g.e[i].flash--;
 }
#endif
}
#ifdef SNES
static void bullet_player_hit(Bullet *b){
 uint8_t j;
 if(b->owner<2){if(g.mode==VERSUS||(g.mode==COOP&&g.settings.friendly)){j=b->owner^1;if(ab(PLAYER(j).x-b->x)<7&&ab(PLAYER(j).y-b->y)<8){hurt(j,b->damage*12,b->owner);b->life=0;}}}
 else for(j=0;j<2;j++)if(PLAYER(j).hp&&ab(PLAYER(j).x-b->x)<7&&ab(PLAYER(j).y-b->y)<8){hurt(j,game_enemy_damage(1),j);b->life=0;}
}
#endif
static void finish_bullet(uint8_t index,Bullet *b){
#ifdef SNES
 if(!b->life){shot_release_id=index;native_shot_release();}
#else
 (void)index;
#endif
 if(!b->life&&(b->kind==ROCKET||b->kind==GRENADE||b->kind==FRAGMENT)&&b->x>=0&&b->x<WORLD_W&&b->y>=0&&b->y<WORLD_H)blast(b->x,b->y,b->owner,b->kind);}
static uint8_t bullet_kick(uint8_t kind){return kind==SHOTGUN?8:kind==RAIL?10:kind==UZI?7:kind==ROCKET||kind==GRENADE?8:6;}
static COLD void step_grenade(uint8_t i,Bullet *b){
 uint8_t s;b->life--;b->age++;
 if(b->age==16||b->age==24){b->dx/=2;b->dy/=2;}
 if(b->age>=30){b->dx=b->dy=0;if(b->life>18)b->life=18;}
 for(s=0;s<2&&b->life;s++){
  int x=b->x+b->dx,y=b->y+b->dy;
  if(!solid(game_cell(x,b->y)))b->x=x;else b->dx=-b->dx/2;
  if(!solid(game_cell(b->x,y)))b->y=y;else b->dy=-b->dy/2;
 }finish_bullet(i,b);
}
static COLD void step_bullet(uint8_t i){
#ifdef NATIVE_C
 /* Loop indices remain words on the native 16-bit CPU; actor fields retain
  * their compact storage. All indices here stay within their byte ranges. */
 uint16_t j,s,cx,cy,x0,x1,y0,y1,c;
#else
 uint8_t j,s,cx,cy,x0,x1,y0,y1;uint16_t c;
#endif
 if(BULLET(i).life){Bullet *b=&BULLET(i);if(b->kind==GRENADE){step_grenade(i,b);return;}b->life--;b->age++;
  for(s=0;s<2&&b->life;s++){
   if(b->owner==2&&RAIL_ROW(i)[7]==0xd7){uint8_t *row=RAIL_ROW(i);int16_t fx=(int16_t)((uint16_t)row[3]|(uint16_t)row[4]<<8),fy=(int16_t)((uint16_t)row[5]|(uint16_t)row[6]<<8);int x=(int)row[1]+fx,y=(int)row[2]+fy;row[1]=(uint8_t)x;row[2]=(uint8_t)y;b->x+=x<0?-((-x+255)/256):x/256;b->y+=y<0?-((-y+255)/256):y/256;}
   else{b->x+=b->dx;b->y+=b->dy;}
   c=game_cell(b->x,b->y);if(solid(c)){tile_hit(c,1,b->owner);b->life=0;}
   /* solid(NO_CELL) above kills out-of-world shots before these queries. */
   if(b->owner<2){
    if(b->life){{uint8_t rx=pack_entities?14:6,ry=pack_entities?15:7;x0=b->x<rx?0:(b->x-rx)>>5;x1=b->x>WORLD_W-rx-1?15:(b->x+rx)>>5;y0=b->y<ry?0:(b->y-ry)>>5;y1=b->y>WORLD_H-ry-1?11:(b->y+ry)>>5;}
     for(cy=y0;cy<=y1;cy++)for(cx=x0;cx<=x1;cx++){j=enemy_head[cy*16+cx];while(j!=255&&b->life){if(ENEMY(j).hp){uint8_t member=ENEMY(j).type>=16?pack_point(j,b->x,b->y):0;uint8_t hit=ENEMY(j).type>=16?member!=0:((uint16_t)(ENEMY(j).x-b->x+6)<13&&(uint16_t)(ENEMY(j).y-b->y+7)<15);if(hit&&b->kind==RAIL){if(member)hit=pack_rail_test(i,j,member-1);else if(RAIL_ROW(i)[j>>3]&(1<<(j&7)))hit=0;else RAIL_ROW(i)[j>>3]|=1<<(j&7);}if(hit){pack_hit_member=member?member-1:255;game_hit_enemy(j,b->damage,b->owner,sign(b->dx),sign(b->dy),bullet_kick(b->kind));pack_hit_member=255;if(b->kind!=RAIL)b->life=0;}}j=enemy_next[j];}}
    }
    if(g.mode==VERSUS||(g.mode==COOP&&g.settings.friendly)){j=b->owner^1;if(ab(PLAYER(j).x-b->x)<7&&ab(PLAYER(j).y-b->y)<8){hurt(j,b->damage*12,b->owner);b->life=0;}}
   }else{
    if(b->age>1&&b->life){{uint8_t rx=pack_entities?14:6,ry=pack_entities?15:7;x0=b->x<rx?0:(b->x-rx)>>5;x1=b->x>WORLD_W-rx-1?15:(b->x+rx)>>5;y0=b->y<ry?0:(b->y-ry)>>5;y1=b->y>WORLD_H-ry-1?11:(b->y+ry)>>5;}
     for(cy=y0;cy<=y1;cy++)for(cx=x0;cx<=x1;cx++){j=enemy_head[cy*16+cx];while(j!=255&&b->life){if(j!=RAIL_ROW(i)[0]&&ENEMY(j).hp){uint8_t member=ENEMY(j).type>=16?pack_point(j,b->x,b->y):0;if(ENEMY(j).type>=16?member!=0:(ab((int)ENEMY(j).x-b->x)<7&&ab((int)ENEMY(j).y-b->y)<8)){pack_hit_member=member?member-1:255;game_hit_enemy(j,b->damage,2,sign(b->dx),sign(b->dy),4);pack_hit_member=255;b->life=0;}}j=enemy_next[j];}}
    }
    if(b->life)for(j=0;j<2;j++)if(PLAYER(j).hp&&ab(PLAYER(j).x-b->x)<7&&ab(PLAYER(j).y-b->y)<8){hurt(j,game_enemy_damage(1),j);b->life=0;}
   }
  }finish_bullet(i,b);
 }
}
#ifdef SNES
uint16_t bullet_event_ptr,bullet_event_cell;
uint8_t bullet_event_kind,bullet_event_enemy,bullet_event_index;
void game_bullet_event(void){
 Bullet *b=(Bullet *)bullet_event_ptr;
 if(bullet_event_kind==1){tile_hit(bullet_event_cell,1,b->owner);b->life=0;bullet_player_hit(b);finish_bullet(bullet_event_index,b);return;}
 if(bullet_event_kind==5){bullet_player_hit(b);finish_bullet(bullet_event_index,b);return;}
 if(bullet_event_kind==4){finish_bullet(bullet_event_index,b);return;}
 if(bullet_event_kind==3){game_hit_enemy(bullet_event_enemy,b->damage,b->owner,sign(b->dx),sign(b->dy),10);return;}
 if(bullet_event_kind==2){game_hit_enemy(bullet_event_enemy,b->damage,b->owner,sign(b->dx),sign(b->dy),bullet_kick(b->kind));b->life=0;bullet_player_hit(b);finish_bullet(bullet_event_index,b);return;}
 overlay_command=O_BULLET_STEP;overlay_call();
}
COLD void game_bullet_step_impl(void){step_bullet(bullet_event_index);}
#endif
static void bullets_step(void){
#ifdef SNES
 native_bullets();
#else
 uint8_t i;
#ifndef NATIVE_C
 uint16_t c;
#endif
 for(i=0;i<BULLETS;i++)if(BULLET(i).life)break;
 if(i==BULLETS)return;
#ifdef NATIVE_C
 projectile_grid_prepare();
#else
 memset(enemy_head,255,sizeof(enemy_head));
 for(i=0;i<ENEMIES;i++)if(g.e[i].hp){c=(g.e[i].y>>5)*16+(g.e[i].x>>5);if(c<192){enemy_next[i]=enemy_head[c];enemy_head[c]=i;}}
#endif
 for(i=0;i<BULLETS;i++)if(BULLET(i).life)step_bullet(i);
#endif
}
COLD void game_step_impl(void){
 PERF(10);
#ifdef SNES
 uint16_t kills_at_start=g.kills,population_at_start=pack_entities?population_alive:render_alive;
#endif
 uint16_t p1=menu_pad[0],p2=menu_pad[1],edge0=p1&~g.prev[0],edge1=p2&~g.prev[1],c;uint8_t i;uint16_t alive=0;g.prev[0]=p1;g.prev[1]=p2;g.sound=0;
 if(g.scene==TITLE){g.tick++;g.seed+=g.tick;}
 if(g.scene!=PLAY&&g.scene!=OVER){if(edge0|edge1)sound(12);game_menu_step(edge0,edge1);g.prev[0]=p1;g.prev[1]=p2;return;}
 if(g.scene==OVER){if((edge0|edge1)&START){g.scene=TITLE;g.menu=0;game_load_map();g.dirty=1;}return;}
 if((edge0|edge1)&START){g.scene=PAUSE;g.menu=0;g.dirty=1;return;}g.tick++;
 if(shake_ticks)shake_ticks--;
 if(!g.intermission)round_elapsed+=g.settings.speed==0?2:g.settings.speed==2?!(g.tick&1):1;
#ifdef SNES
 native_effects();
#else
#ifdef NATIVE_C
 effect_scan=0;
#endif
 for(i=0;i<FX;i++)if(g.fx[i].life){Effect *f=&g.fx[i];f->life--;if(f->kind){int x=f->x+f->dx,y=f->y+f->dy;if(x>=0&&x<WORLD_W)f->x=x;if(y>=0&&y<WORLD_H)f->y=y;if(!(g.tick&3)){f->dx-=sign(f->dx);f->dy-=sign(f->dy);}}}
#endif
 if(!g.intermission){if(g.combo_time)g.combo_time--;else if(g.combo>1){g.combo--;g.combo_time=game_combo_duration(g.combo);}}if(g.notice_timer)g.notice_timer--;if(g.multikill_time)g.multikill_time--;else g.multikill=0;
 if(g.mode==COOP)for(i=0;i<2;i++)if(!PLAYER(i).hp&&PLAYER(i^1).hp){
  Player *dead=&PLAYER(i);uint8_t elapsed=g.settings.speed==0?2:g.settings.speed==2?!(g.tick&1):1;
  /* A dead player's unused firing cooldown counts 240 Normal-speed ticks. */
  if(!dead->cool)dead->cool=240;
  if(dead->cool<=elapsed){revive(i,0);dead->hp=50;flow_dirty=1;sound(4);}else dead->cool-=elapsed;
 }
 for(i=0;i<2;i++)if(!i||g.mode!=SOLO)player_step(i,i?p2:p1,i?edge1:edge0);
 if(pending_count){c=pop_blast();if((g.cells[c]==BARREL||g.cells[c]==MINE||g.cells[c]==CHARGE)&&!(g.health[c]&127)){uint8_t owner=g.health[c]>>7,weapon=g.cells[c]==MINE?MINES:g.cells[c]==CHARGE?CHARGES:BARRELS;cell_set(c,FLOOR,0);blast((c%MAP_W)*16+8,(c/MAP_W)*16+8,owner,weapon);}}
 PERF(11);bullets_step();if(pack_entities)pack_settle();PERF(9);if(g.mode!=VERSUS){
#ifdef SNES
  {uint16_t deaths=g.kills-kills_at_start;alive=population_at_start;alive=deaths<alive?alive-deaths:0;}
#else
  alive=game_population();
#endif
  if(alive)enemy_step();PERF(14);
  if(g.intermission){if(!--g.intermission)begin_wave(alive);}
  else{
   if(round_elapsed>=2250||(!g.remaining&&round_elapsed>=600&&alive<=game_wave_quota(g.wave)/4))g.intermission=30;
   else reinforce(alive);
  }
  if(!PLAYER(0).hp&&!PLAYER(1).hp){g.scene=OVER;g.dirty=1;game_record();}
 }game_camera();
}

#include "packs.inc"
