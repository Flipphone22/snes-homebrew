#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

/* Original direction-loop implementation, with separate state and geometry. */
static struct {
 uint8_t field[CELLS],dirty;
 uint16_t queue[CELLS],head,tail,targets[2];
} ref;
static uint16_t reference_cell(unsigned x,unsigned y){
 return x>=WORLD_W||y>=WORLD_H?NO_CELL:(y/16)*MAP_W+x/16;
}
static void reference_flow(void){
 unsigned c,n,i,d,budget=32;
 if(ref.head==ref.tail){
  unsigned a,b;
  if(g.tick&15)return;
  a=g.p[0].hp?reference_cell(g.p[0].x,g.p[0].y):NO_CELL;
  b=g.p[1].hp?reference_cell(g.p[1].x,g.p[1].y):NO_CELL;
  if(!ref.dirty&&a==ref.targets[0]&&b==ref.targets[1])return;
  ref.dirty=0;ref.targets[0]=a;ref.targets[1]=b;
  memset(ref.field,255,sizeof(ref.field));ref.head=ref.tail=0;
  for(i=0;i<2;i++){
   c=ref.targets[i];
   if(c!=NO_CELL&&ref.field[c]){ref.field[c]=0;ref.queue[ref.tail++]=c;}
  }
 }
 while(ref.head<ref.tail&&budget--){
  c=ref.queue[ref.head++];
  for(d=0;d<4;d++){
   int next=(int)c+(d==0?-MAP_W:d==1?MAP_W:d==2?-1:1);
   if(next<0||next>=CELLS)continue;
   n=next;
   if((d==2&&!(c%MAP_W))||(d==3&&c%MAP_W==MAP_W-1))continue;
   if(ref.field[n]!=255||g.cells[n]==STONE)continue;
   ref.field[n]=ref.field[c]+1;
   assert(ref.tail<CELLS);ref.queue[ref.tail++]=n;
  }
 }
}
int main(void){
 unsigned checks=0;
 for(unsigned map=0;map<MAP_COUNT;map++){
  memset(&g,0,sizeof(g));g.settings=default_settings;g.map=map;game_load_map();
  memset(&ref,0,sizeof(ref));memset(ref.field,255,sizeof(ref.field));ref.dirty=1;
  ref.targets[0]=ref.targets[1]=NO_CELL;
  memset(flow,255,sizeof(flow));memset(flow_queue,0,sizeof(flow_queue));
  flow_targets[0]=flow_targets[1]=NO_CELL;flow_head=flow_tail=0;flow_dirty=1;
  for(unsigned t=0;t<384;t++){
   g.tick=t;
   /* Live/dead, duplicate targets, world edges, movement and dirty rebuilds. */
   g.p[0].hp=t<64?0:100;g.p[1].hp=t<32||t>=320?0:100;
   g.p[0].x=(t/64*112)%WORLD_W;g.p[0].y=(t/64*80)%WORLD_H;
   g.p[1].x=t<160?g.p[0].x:WORLD_W-1-g.p[0].x;
   g.p[1].y=t<160?g.p[0].y:WORLD_H-1-g.p[0].y;
   if(!(t%53)){unsigned c=(t*7+map*41)%CELLS;g.cells[c]=g.cells[c]==STONE?FLOOR:STONE;flow_dirty=ref.dirty=1;}
   reference_flow();make_flow();
   assert(flow_head==ref.head&&flow_tail==ref.tail&&flow_dirty==ref.dirty);
   assert(!memcmp(flow_targets,ref.targets,sizeof(flow_targets)));
   assert(!memcmp(flow,ref.field,sizeof(flow)));
   assert(!memcmp(flow_queue,ref.queue,sizeof(flow_queue)));checks++;
  }
 }
 printf("PASS %u flow expansion phases across 18 maps; exact field, queue order, budget, targets and dirty rebuilds\n",checks);
 return 0;
}
