#include <assert.h>
#include <stdio.h>
#include "../src/game.c"
static void setup(int diagonal,int devil){
 crowd_stale=1;memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.wave=1;g.seed=123;g.combo=g.peak=1;
 memset(flow,255,sizeof(flow));flow_dirty=0;flow_head=flow_tail=0;
 g.p[0].hp=100;g.p[0].x=440;g.p[0].y=diagonal?320:120;
 flow_targets[0]=game_cell(g.p[0].x,g.p[0].y);flow_targets[1]=NO_CELL;
 g.e[0].x=g.e[0].y=120;g.e[0].hp=250;g.e[0].type=devil;g.e[0].cool=255;crowd_begin();
}
int main(void){
 int t,i;static const int kind[]={PISTOL,UZI,SHOTGUN,RAIL};static const int displacement[]={21,28,36,55};static const int events[]={1,6,7,9};
 setup(0,0);for(t=1;t<=120;t++){g.tick=t;enemy_step();}assert(g.e[0].x==150&&g.e[0].y==120);
 setup(0,1);for(t=1;t<=120;t++){g.tick=t;enemy_step();}assert(g.e[0].x==180&&g.e[0].y==120);
 setup(1,0);for(t=1;t<=120;t++){g.tick=t;enemy_step();}assert(g.e[0].x==141&&g.e[0].y==141);
 for(i=0;i<4;i++){
  setup(0,0);g.p[0].weapon=kind[i];g.p[0].ammo[kind[i]]=100;fire(0,0);
  game_hit_enemy(0,1,0,1,0,bullet_kick(kind[i]));assert(g.sound==events[i]);
  assert(g.e[0].stun>=18);t=g.e[0].stun;while(t--)step_enemy(0,1);
  assert(g.e[0].x==120+displacement[i]&&g.e[0].kx==0&&g.e[0].stun==0);
 }
 setup(0,0);g.cells[7*32+8]=STONE;game_hit_enemy(0,1,0,1,0,6);t=g.e[0].stun;while(t--)step_enemy(0,1);assert(g.e[0].x<=123);
 puts("PASS initial zombie/player speed ratio 1:8, double-speed devils, normalized diagonal pursuit, weapon-specific 21/28/36/55-pixel recoil and recovery, wall collision, firing sound priority");return 0;
}
