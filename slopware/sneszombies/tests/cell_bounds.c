#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

static uint16_t reference(int16_t x,int16_t y){
 if(x<0||x>=WORLD_W||y<0||y>=WORLD_H)return NO_CELL;
 return (y/16)*MAP_W+x/16;
}
int main(void){
 unsigned count=0;
 for(int32_t q=-32768;q<=32767;q++){
  assert(game_cell((int16_t)q,8)==reference((int16_t)q,8));
  assert(game_cell(8,(int16_t)q)==reference(8,(int16_t)q));count+=2;
 }
 for(int y=-16;y<WORLD_H+16;y++)for(int x=-16;x<WORLD_W+16;x++){
  assert(game_cell(x,y)==reference(x,y));count++;
 }
 printf("PASS %u cell bounds comparisons; every signed 16-bit axis value and every world pixel plus borders\n",count);
 return 0;
}
