#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

static void setup(unsigned wave){
 game_init();memset(g.e,0,sizeof(g.e));memset(g.b,0,sizeof(g.b));
 memset(g.cells,FLOOR,sizeof(g.cells));memset(g.health,0,sizeof(g.health));
 g.settings=default_settings;g.settings.devils=0;g.scene=PLAY;g.mode=SOLO;
 g.wave=run_round=wave;g.remaining=g.intermission=g.spawn_timer=0;
 g.p[0].x=256;g.p[0].y=192;g.p[0].hp=100;g.p[0].inv=255;g.p[1].hp=0;
 g.camera_x=128;g.camera_y=104;g.seed=123;
 flow_head=flow_tail=0;flow_targets[0]=flow_targets[1]=NO_CELL;flow_dirty=1;
}
static void spacing(void){
 int xs[384],ys[384];unsigned n=0;
 for(unsigned i=0;i<ENEMIES;i++)if(g.e[i].hp){
  unsigned mask=g.e[i].type>>4;
  for(unsigned m=0;m<(mask?4u:1u);m++)if(!mask||(mask&pack_bits[m])){
   xs[n]=g.e[i].x+(mask?pack_dx[m]:0);ys[n]=g.e[i].y+(mask?pack_dy[m]:0);n++;
  }
 }
 assert(n==game_population());
 for(unsigned i=0;i<n;i++)for(unsigned j=0;j<i;j++){
  assert(game_cell(xs[i],ys[i])!=game_cell(xs[j],ys[j]));
  assert(ab(xs[i]-xs[j])>=12||ab(ys[i]-ys[j])>=12);
 }
}
int main(void){
 setup(1);game_step(0,0);assert(!g.remaining&&!game_population());
 /* Wounded formations retain their bodies instead of consuming all slots. */
 setup(100);
 for(unsigned i=0;i<48;i++)g.e[i]=(Enemy){16+(i%12)*32,16+(i/12)*32,20,0,45,0,0,0,0};
 g.e[95]=(Enemy){400,300,20,240,45,0,0,0,0};pack_entities=1;
 for(unsigned m=0;m<4;m++)pack_hp_set(95,m,m?20:1);
 crowd_begin();pack_hit_member=0;pack_damage(95,1,0,0,0,0);pack_hit_member=255;
 assert(g.e[95].type==224&&pack_entities==1&&game_population()==51&&g.kills==1);spacing();
 /* Populate through real spawning, not a preloaded 384-body fixture. */
 setup(100);unsigned peak=0;
 for(unsigned tick=0;tick<1800;tick++){
  g.p[0].inv=255;
  g.p[0].x=(tick/180&1)?384:128;g.p[0].y=(tick/360&1)?288:96;
  game_step(0,0);unsigned population=game_population();if(population>peak)peak=population;
  assert(population<=game_wave_cap(g.wave));
  if(!(tick%120))spacing();
 }
 assert(peak>96&&g.scene==PLAY);spacing();
 /* Exhausting the initial late-round quota does not starve reinforcements. */
 g.remaining=0;g.spawn_timer=0;round_elapsed=0;game_step(0,0);assert(g.remaining>0);
 setup(255);round_elapsed=2250;game_step(0,0);assert(g.intermission==30);
 for(unsigned t=0;t<30;t++){g.p[0].inv=255;game_step(0,0);}
 assert(g.wave==255&&!g.intermission&&g.remaining>0&&game_population()>0);
 printf("PASS natural horde reaches %u real bodies; reserved entity headroom, independent survivor HP/spacing, late reserve replenishment and rounds continuing at 255\n",peak);
 return 0;
}
