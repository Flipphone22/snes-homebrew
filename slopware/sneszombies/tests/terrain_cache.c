#include <assert.h>
#include <stdio.h>
#include "../src/game.c"
#include "../src/terrain.inc"
static uint8_t full_reference(int x,int y,uint8_t props){
 return fits_props(x-8,y-8,props)&&fits_props(x+8,y-8,props)&&
        fits_props(x-8,y+8,props)&&fits_props(x+8,y+8,props);
}
static uint32_t state=12345;
static uint32_t next(void){state=state*1664525u+1013904223u;return state;}
int main(void){
 unsigned count=0;
 for(uint8_t pattern=0;pattern<3;pattern++){
  for(uint16_t c=0;c<CELLS;c++)g.cells[c]=pattern==0?FLOOR:pattern==1?c%8:(c*17+(c>>5)*11)%8;
  game_terrain_reset();terrain_cache_rebuild();
  for(int y=-16;y<=400;y++)for(int x=-16;x<=528;x++)for(uint8_t props=0;props<2;props++){
   assert(terrain_cached_fit(x,y,props,0)==fits_props(x,y,props));
   assert(terrain_cached_fit(x,y,props,1)==full_reference(x,y,props));count+=2;
  }
 }
 for(unsigned n=0;n<10000;n++){
  uint16_t c=next()%CELLS;uint8_t t=next()%8;
  terrain_cache_changed(c,g.cells[c],t);g.cells[c]=t;
  for(int dy=-12;dy<=28;dy+=4)for(int dx=-12;dx<=28;dx+=4){
   int x=(c%MAP_W)*16+dx,y=(c/MAP_W)*16+dy;uint8_t props=next()&1;
   assert(terrain_cached_fit(x,y,props,0)==fits_props(x,y,props));
   assert(terrain_cached_fit(x,y,props,1)==full_reference(x,y,props));count+=2;
  }
 }
 printf("PASS %u terrain-cache comparisons: all phases/edges, single and four-body footprints, 10000 terrain edits\n",count);
 return 0;
}
