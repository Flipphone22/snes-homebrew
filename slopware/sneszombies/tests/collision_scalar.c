#include <assert.h>
#include <stdio.h>
#include "../src/game.c"
static uint8_t original(int x,int y,uint8_t props){
 uint16_t c[4]={game_cell(x-4,y-3),game_cell(x+4,y-3),game_cell(x-4,y+3),game_cell(x+4,y+3)};
 for(uint8_t i=0;i<4;i++)if(c[i]==NO_CELL||g.cells[c[i]]==STONE||(props&&(g.cells[c[i]]==BARREL||g.cells[c[i]]==WALL)))return 0;
 return 1;
}
int main(void){
 unsigned checks=0;
 for(uint8_t pattern=0;pattern<3;pattern++){
  for(uint16_t i=0;i<CELLS;i++)g.cells[i]=pattern==0?FLOOR:pattern==1?i%8:(i*17+(i>>5)*11)%8;
  for(int y=-16;y<=400;y++)for(int x=-16;x<=528;x++)for(uint8_t props=0;props<2;props++){
   assert(fits_props(x,y,props)==original(x,y,props));checks++;
  }
 }
 printf("PASS %u scalar collision comparisons, including every tile phase and world edge\n",checks);
 return 0;
}
