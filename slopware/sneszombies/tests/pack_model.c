#include <assert.h>
#include <stdio.h>
#include "../src/game.c"
static void setup(void){
 game_init();game_start();memset(g.e,0,sizeof(g.e));memset(g.cells,0,sizeof(g.cells));memset(g.health,0,sizeof(g.health));
#ifdef NATIVE_C
 game_terrain_reset();
#endif
 g.wave=12;run_round=12;g.camera_x=128;g.camera_y=100;g.seed=123;g.combo=g.peak=1;
 pack_entities=pack_defer_split=0;pack_hit_member=255;crowd_stale=1;
 g.e[0]=(Enemy){8,184,20,0,45,0,0,0,0};crowd_begin();
}
static void check_bodies(void){
 uint16_t xs[384],ys[384],cells[384];unsigned i,m,j,n=0;
 for(i=0;i<ENEMIES;i++)if(g.e[i].hp){unsigned mask=g.e[i].type>>4;if(!mask){xs[n]=g.e[i].x;ys[n]=g.e[i].y;cells[n]=game_cell(xs[n],ys[n]);n++;}else for(m=0;m<4;m++)if(mask&(1<<m)){xs[n]=g.e[i].x+pack_dx[m];ys[n]=g.e[i].y+pack_dy[m];cells[n]=game_cell(xs[n],ys[n]);n++;}}
 assert(n==game_population());for(i=0;i<n;i++){assert(cells[i]!=NO_CELL&&fits(xs[i],ys[i]));for(j=0;j<i;j++){assert(cells[i]!=cells[j]);assert(ab((int)xs[i]-xs[j])>=12||ab((int)ys[i]-ys[j])>=12);}}
}
int main(void){unsigned i,j;uint16_t cells[4];
 setup();assert(pack_spawn(0,4)==4);pack_claim(0);assert(pack_entities==1&&game_population()==4&&g.e[0].type==240);
 for(i=0;i<4;i++){int x=g.e[0].x+pack_dx[i],y=g.e[0].y+pack_dy[i];cells[i]=game_cell(x,y);assert(CROWD_OWNER(cells[i])==0);assert(pack_point(0,x,y)==i+1);for(j=0;j<i;j++)assert(cells[i]!=cells[j]);}
 assert(!pack_point(0,g.e[0].x,g.e[0].y));
 pack_hit_member=3;pack_damage(0,3,0,1,0,8);assert(pack_hp_get(0,3)==17);for(i=0;i<3;i++)assert(pack_hp_get(0,i)==20);assert(game_population()==4&&g.kills==0);
 pack_hit_member=3;pack_damage(0,17,0,1,0,8);assert(game_population()==3&&g.kills==1&&pack_entities==0);for(i=0;i<3;i++)assert(g.e[i].hp==20&&g.e[i].type==0);
 setup();assert(pack_spawn(0,4)==4);pack_claim(0);pack_blast(0,16,192,32,20,0);assert(game_population()==0&&g.kills==4&&pack_entities==0);for(i=0;i<4;i++)assert(CROWD_OWNER(cells[i])==255);
 setup();assert(pack_spawn(0,4)==4);pack_claim(0);pack_rail_clear(0);for(i=0;i<4;i++){assert(pack_rail_test(0,0,i));assert(!pack_rail_test(0,0,i));}pack_rail_clear(0);assert(pack_rail_test(0,0,0));
 setup();g.camera_x=g.camera_y=0;assert(pack_spawn(0,4)==1&&g.e[0].type==0&&pack_entities==0);
 setup();memset(g.e,0,sizeof(g.e));crowd_stale=1;pack_entities=96;g.wave=80;g.intermission=250;g.p[0].x=480;g.p[0].y=360;g.p[1].hp=0;
 for(i=0;i<96;i++){g.e[i]=(Enemy){32+(i%10)*32,32+(i/10)*32,200,240,0,0,0,0,0};for(j=0;j<4;j++)pack_hp_set(i,j,200);}crowd_begin();assert(game_population()==384);check_bodies();
 for(i=0;i<240;i++){g.p[0].inv=255;game_step(0,0);assert(game_population()==384);if(!(i%8))check_bodies();}
 assert(game_wave_cap(50)>96&&game_wave_cap(100)>game_wave_cap(50)&&game_wave_cap(255)==384&&game_wave_quota(255)>1000);
 puts("PASS pack model: four real bodies and separate HP; weighted population; independent projectile and rail hits; survivor splitting; four explosion kills; entrance visibility");return 0;
}
