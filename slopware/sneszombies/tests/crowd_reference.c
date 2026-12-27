#include <assert.h>
#include <stdio.h>
#include "../src/game.c"
static void check(void){int i,j;for(i=0;i<ENEMIES;i++)if(g.e[i].hp)for(j=0;j<i;j++)if(g.e[j].hp){assert(game_cell(g.e[i].x,g.e[i].y)!=game_cell(g.e[j].x,g.e[j].y));assert(ab(g.e[i].x-g.e[j].x)>=12||ab(g.e[i].y-g.e[j].y)>=12);}}
int main(void){int i,t;memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.wave=20;g.seed=123;g.p[0].hp=100;g.p[0].x=256;g.p[0].y=192;memset(flow,255,sizeof(flow));flow_dirty=0;crowd_stale=1;
for(i=0;i<ENEMIES;i++){g.e[i].x=256;g.e[i].y=192;g.e[i].hp=255;g.e[i].cool=0;}
crowd_begin();check();
for(t=0;t<1200;t++){g.tick=t;g.p[0].inv=90;g.p[0].x=128+(t/120%2)*256;g.p[0].y=96+(t/180%2)*192;if(t%13==0)game_hit_enemy(t%96,1,0,1,-1,8);enemy_step();check();for(i=0;i<BULLETS;i++)assert(!g.b[i].life||g.b[i].owner!=2);}
memset(g.b,0,sizeof(g.b));for(i=0;i<ENEMIES;i++){g.e[i].type=i<4;g.e[i].cool=0;g.e[i].stun=0;}for(t=0;t<120;t++){g.tick=t;enemy_step();}t=0;for(i=0;i<BULLETS;i++)if(g.b[i].life&&g.b[i].owner==2)t++;assert(t>0);
puts("PASS 96 overlapping actors repaired; 1200 pursuit/recoil updates retain unique tiles and 12px body clearance; normal zombies never fire, devils fire");return 0;}
