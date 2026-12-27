/* Native C terrain broad phase. Every map cell caches the nine neighbouring
 * obstacle bits. Small ROM masks select the exact footprint at a pixel phase.
 * Only changes to solid terrain update the cache; blood and pickups don't. */
#include "../assets/terrain_masks.h"
static uint16_t terrain_stone[CELLS],terrain_solid[CELLS];
static uint8_t terrain_cache_ready;
static uint8_t terrain_is_solid(uint8_t t){return t==STONE||t==BARREL||t==WALL;}
void game_terrain_reset(void){terrain_cache_ready=0;}
static void terrain_cache_rebuild(void){
 uint16_t c,stone,solid,bit;int cx,cy,dx,dy,nx,ny;uint8_t t;
 for(c=0;c<CELLS;c++){
  cx=c%MAP_W;cy=c/MAP_W;stone=solid=0;bit=1;
  for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++,bit<<=1){
   nx=cx+dx;ny=cy+dy;
   t=(unsigned)nx<MAP_W&&(unsigned)ny<MAP_H?g.cells[ny*MAP_W+nx]:STONE;
   if(t==STONE)stone|=bit;if(terrain_is_solid(t))solid|=bit;
  }
  terrain_stone[c]=stone;terrain_solid[c]=solid;
 }terrain_cache_ready=1;
}
static void terrain_cache_changed(uint16_t c,uint8_t old,uint8_t next){
 int cx,cy,dx,dy,nx,ny;uint16_t at,bit=256;uint8_t stone=next==STONE,solid=terrain_is_solid(next);
 if(!terrain_cache_ready||((old==STONE)==stone&&terrain_is_solid(old)==solid))return;
 cx=c%MAP_W;cy=c/MAP_W;
 for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++,bit>>=1){
  nx=cx+dx;ny=cy+dy;if((unsigned)nx>=MAP_W||(unsigned)ny>=MAP_H)continue;
  at=ny*MAP_W+nx;
  if(stone)terrain_stone[at]|=bit;else terrain_stone[at]&=~bit;
  if(solid)terrain_solid[at]|=bit;else terrain_solid[at]&=~bit;
 }
}
static inline __attribute__((always_inline)) uint8_t terrain_cached_fit(int x,int y,uint8_t props,uint8_t pack){
 uint16_t c,phase,mask;
 if((uint16_t)x<(pack?12:4)||(uint16_t)x>=WORLD_W-(pack?12:4)||
    (uint16_t)y<(pack?11:3)||(uint16_t)y>=WORLD_H-(pack?11:3))return 0;
 if(!terrain_cache_ready)terrain_cache_rebuild();
 c=(((uint16_t)y>>4)*MAP_W)+((uint16_t)x>>4);
 phase=(((uint16_t)y&15)<<4)+((uint16_t)x&15);
 mask=pack?pack_collision_masks[phase]:normal_collision_masks[phase];
 return !(mask&(props?terrain_solid[c]:terrain_stone[c]));
}
