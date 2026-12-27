#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

static unsigned blocked(int x,int y){
 if(x<0||x>=WORLD_W||y<0||y>=WORLD_H)return 1;
 return g.cells[(y/16)*MAP_W+x/16]==STONE;
}
int main(void){
 static const int xs[]={-8,-1,0,1,6,7,15,16,31,32,255,256,504,510,511,512,520};
 static const int ys[]={-8,-1,0,1,7,8,15,16,31,32,255,256,376,382,383,384,392};
 static const unsigned lives[]={0,1,2,8};
 unsigned checks=0;
 memset(&g,0,sizeof(g));g.settings=default_settings;g.mode=SOLO;
 memset(enemy_head,255,sizeof(enemy_head));memset(enemy_next,255,sizeof(enemy_next));
 for(unsigned walls=0;walls<2;walls++){
  for(unsigned c=0;c<CELLS;c++)g.cells[c]=walls&&(c<MAP_W||c>=CELLS-MAP_W||c%MAP_W==0||c%MAP_W==MAP_W-1)?STONE:FLOOR;
  for(unsigned x=0;x<sizeof(xs)/sizeof(*xs);x++)for(unsigned y=0;y<sizeof(ys)/sizeof(*ys);y++)
  for(unsigned direction=0;direction<8;direction++)for(unsigned owner=0;owner<=2;owner+=2)
  for(unsigned l=0;l<sizeof(lives)/sizeof(*lives);l++){
   Bullet expected={xs[x],ys[y],vx[direction],vy[direction],lives[l],owner==2?WEAPONS:PISTOL,owner,2,1};
   g.b[0]=expected;memset(g.rail_hits[0],0,sizeof(g.rail_hits[0]));
   if(expected.life){
    expected.life--;expected.age++;
    for(unsigned step=0;step<2&&expected.life;step++){
     expected.x+=expected.dx;expected.y+=expected.dy;
     if(blocked(expected.x,expected.y))expected.life=0;
    }
   }
   step_bullet(0);
   assert(!memcmp(&g.b[0],&expected,sizeof(expected)));checks++;
  }
 }
 printf("PASS %u projectile edge/lifetime comparisons; player/devil shots, open/stone borders, zero life and both movement substeps\n",checks);
 return 0;
}
