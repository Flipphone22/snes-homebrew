#include <stdio.h>
#include "../src/game.c"
static FILE *out;static uint32_t count;
static void globals(void){fwrite(&round_elapsed,2,1,out);fwrite(&run_round,1,1,out);fwrite(&shake_ticks,1,1,out);fwrite(&devil_source,1,1,out);}
static void emit(uint16_t pad){uint16_t zero=0;fwrite(&g,sizeof(g),1,out);globals();fwrite(&pad,2,1,out);fwrite(&zero,2,1,out);game_step(pad,0);fwrite(&g,sizeof(g),1,out);globals();count++;}
static void setup(void){game_init();game_start();memset(g.e,0,sizeof(g.e));memset(g.b,0,sizeof(g.b));memset(g.cells,0,sizeof(g.cells));g.scene=PLAY;g.wave=1;g.tick=3;g.p[0].x=256;g.p[0].y=192;g.p[0].hp=100;g.p[0].inv=255;g.p[1].hp=0;g.intermission=250;g.remaining=1;flow_head=flow_tail=pending_count=pending_head=pending_tail=0;flow_dirty=1;crowd_stale=1;memset(flow,255,sizeof(flow));game_camera();}
int main(int argc,char **argv){unsigned d,r,s,m,v,i,j;uint32_t zero=0;if(argc!=2||!(out=fopen(argv[1],"wb")))return 1;fwrite(&zero,4,1,out);
 for(d=0;d<4;d++)for(r=1;r<=6;r++)for(s=0;s<32;s++){
  static const uint8_t starts[]={1,10,20,35};setup();g.settings.difficulty=d;g.wave=starts[d]+r-2;run_round=r-1;g.intermission=1;g.remaining=0;g.seed=1+s*1877;emit(0);
  if(r<6)for(i=0;i<ENEMIES;i++)if(g.e[i].hp&&g.e[i].type)return 2;
 }
 for(m=0;m<MAP_COUNT;m++)for(v=0;v<4;v++){setup();g.map=m;game_load_map();g.camera_x=(v&1)?256:0;g.camera_y=(v&2)?208:0;g.intermission=0;g.spawn_timer=0;g.remaining=100;emit(0);}
 setup();g.intermission=0;g.remaining=0;round_elapsed=599;g.e[0].x=400;g.e[0].y=300;g.e[0].hp=255;g.e[0].stun=255;emit(0);
 setup();g.intermission=0;g.remaining=100;round_elapsed=2249;emit(0);
 setup();g.p[0].x=170;g.p[0].y=120;g.e[0].x=92;g.e[0].y=120;g.e[0].hp=255;g.e[1].x=104;g.e[1].y=120;g.e[1].hp=255;g.e[1].stun=255;g.tick=15;g.cells[game_cell(124,120)]=WALL;g.health[game_cell(124,120)]=16;emit(0);
 setup();g.p[0].x=170;g.p[0].y=120;g.e[0].x=92;g.e[0].y=120;g.e[0].hp=255;g.e[1].x=104;g.e[1].y=120;g.e[1].hp=255;g.e[1].stun=255;g.tick=15;g.cells[game_cell(124,120)]=BARREL;g.health[game_cell(124,120)]=2;emit(0);
 setup();g.p[0].x=88;g.p[0].y=120;g.p[0].dir=2;g.p[0].weapon=GRENADE;g.unlocked=GRENADE;g.p[0].ammo[GRENADE]=20;g.p[0].charge=60;emit(0);for(i=0;i<49;i++)emit(0);
 setup();g.p[0].weapon=ROCKET;g.unlocked=ROCKET;g.p[0].ammo[ROCKET]=20;g.flags[ROCKET]=F_UNLOCK|F_RAPID;emit(Y);for(i=0;i<16;i++)emit(Y);
 setup();g.p[0].x=88;g.p[0].y=120;g.p[0].dir=2;g.p[0].weapon=MINES;g.unlocked=MINES;g.p[0].charge=1;g.cells[game_cell(104,120)]=MINE;g.health[game_cell(104,120)]=2;emit(Y);
 setup();g.b[0]=(Bullet){256,192,0,0,1,ROCKET,0,0,1};emit(0);
 for(d=0;d<4;d++){setup();g.wave=1+d*10;g.p[0].inv=0;g.e[0].x=256;g.e[0].y=192;g.e[0].hp=255;emit(0);}
 {static const int vectors[][2]={{200,37},{37,150},{-200,37},{-37,150},{200,-37},{37,-150},{-200,-37},{-37,-150},{121,83},{83,121},{-121,83},{83,-121}};
 for(i=0;i<12;i++){setup();g.e[0].x=256;g.e[0].y=192;g.e[0].hp=20;g.e[0].type=1;g.e[0].cool=0;g.p[0].x=256+vectors[i][0];g.p[0].y=192+vectors[i][1];emit(0);g.p[0].x=8;g.p[0].y=8;g.e[0].stun=255;for(j=0;j<6;j++)emit(0);}}
 setup();g.p[0].x=160;g.p[0].y=120;g.e[0].x=88;g.e[0].y=120;g.e[0].hp=20;g.e[0].type=1;g.e[0].stun=255;g.e[1].x=120;g.e[1].y=120;g.e[1].hp=4;g.e[1].stun=255;fire_devil(0,0);for(i=0;i<8;i++)emit(0);
 {static const uint8_t waves[]={1,9,10,20,30,40,255},powers[]={PISTOL,UZI,SHOTGUN,RAIL};
 for(i=0;i<7;i++)for(j=0;j<4;j++){setup();g.wave=waves[i];g.p[0].x=200;g.p[0].y=120;g.e[0].x=88;g.e[0].y=120;g.e[0].hp=255;g.e[0].stun=255;g.b[0]=(Bullet){80,120,4,0,30,powers[j],0,0,1};emit(0);}}
 fseek(out,0,SEEK_SET);fwrite(&count,4,1,out);fclose(out);printf("Generated %u full-update cartridge laundry fixtures\n",(unsigned)count);return 0;
}
