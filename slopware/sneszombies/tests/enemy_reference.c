/* Compare the cartridge's native actor loop against the portable rules. */
#include <stdio.h>
#include "../src/game.c"
int main(int argc,char **argv){
 unsigned test,i,x,y;Game before;FILE *out;
 if(argc!=2||(out=fopen(argv[1],"wb"))==NULL)return 1;
 for(test=0;test<872;test++){
  crowd_stale=1;memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.seed=0x4b1d;g.combo=g.peak=1;g.tick=1+test%4;g.wave=test>=8?35:1;g.mode=test<4?SOLO:COOP;
  g.p[0].x=176;g.p[0].y=168;g.p[0].hp=test>=8?0:100;
  g.p[1].x=328;g.p[1].y=248;g.p[1].hp=test>=4?100:0;
  for(i=0;i<CELLS;i++){x=i%32;y=i/32;flow[i]=(uint8_t)(ab((int)x-11)+ab((int)y-10));if(x==0||x==31||y==0||y==23){g.cells[i]=STONE;flow[i]=255;}}
  for(i=0;i<ENEMIES;i++){
   Enemy *e=&g.e[i];e->x=40+(i%12)*34;e->y=48+(i/12)*36;e->hp=i%11?120:0;e->cool=i%17;
   if(test>=4&&i%7==0){e->flash=3;e->stun=4;e->kx=(i&1)?3:-3;e->ky=(i&2)?2:-2;}
   if(test>=8&&i%9==0){e->type=1;e->cool=0;}
  }
  /* Contact, ties, obstacle attacks, collision and explosive side effects. */
  for(i=0;i<4;i++){g.e[i].hp=120;g.e[i].x=176+i;g.e[i].y=168+i;}
  if(test>=4){
   for(y=5;y<17;y++){g.cells[y*32+15]=WALL;g.health[y*32+15]=8;}
   g.e[20].x=232;g.e[20].y=168;g.e[20].cool=0;
   g.e[21].x=252;g.e[21].y=164;g.e[21].stun=3;g.e[21].kx=-5;
   g.cells[10*32+14]=MINE;g.health[10*32+14]=0x83;
  }
  if(test>=12){
   g.wave=50;g.p[0].hp=g.p[1].hp=100;g.p[0].x=176;g.p[0].y=232;g.p[1].x=328;g.p[1].y=232;
   if(test<16){memset(g.cells,0,sizeof(g.cells));memset(g.health,0,sizeof(g.health));memset(flow,255,sizeof(flow));}
   for(i=0;i<ENEMIES;i++){Enemy *e=&g.e[i];memset(e,0,sizeof(*e));e->hp=120;e->x=(test<16?240:224)+(i%8)*2;e->y=224+((i/8)%8)*2;}
   if(test>=16){g.cells[13*32+13]=MINE;g.health[13*32+13]=0x83;}
  }
  if(test>=20){
   g.p[0].hp=g.p[1].hp=100;g.p[0].x=176;g.p[0].y=168;g.p[1].x=328;g.p[1].y=248;
   for(i=0;i<ENEMIES;i++){
    Enemy *e=&g.e[i];e->type=1;e->x=40+(i%12)*34;e->y=48+(i/12)*36;e->cool=(i*7+test)%101;e->hp=120;
    e->flash=i%3?0:4;e->stun=i%5?0:3;e->kx=i&1?-4:4;e->ky=i&2?-3:3;
   }
  }
  if(test>=28){
   static const int8_t drag[]={0,1,-1,3,-3,7,-7,8,-8,12,-12,127,-128};
   memset(g.cells,0,sizeof(g.cells));memset(g.health,0,sizeof(g.health));memset(flow,255,sizeof(flow));
   for(i=0;i<CELLS;i++){x=i%32;y=i/32;if(x==0||x==31||y==0||y==23)g.cells[i]=STONE;}
   if(test&1)for(y=4;y<20;y+=4){g.cells[y*32+15]=WALL;g.health[y*32+15]=16;}
   for(i=0;i<ENEMIES;i++){
    Enemy *e=&g.e[i];e->hp=120;e->x=40+(i%12)*34;e->y=48+(i/12)*36;
    e->stun=1+i%8;e->flash=i%5;e->kx=drag[(i+test)%13];e->ky=drag[(i*3+test)%13];
   }
  }
  if(test>=40){
   unsigned mask=test-40;
   static const int8_t velocities[]={0,1,-1,3,-3,6,-6,12,-12,127,-128};
   memset(g.e,0,sizeof(g.e));memset(g.cells,0,sizeof(g.cells));memset(g.health,0,sizeof(g.health));
   for(i=0;i<9;i++)if(mask&(1u<<i)){g.cells[(7+i/3)*32+7+i%3]=(i&1)?WALL:STONE;g.health[(7+i/3)*32+7+i%3]=16;}
   g.e[0].hp=120;g.e[0].x=128+(mask*7)%16;g.e[0].y=128+(mask*11)%16;
   g.e[0].stun=5;g.e[0].flash=4;g.e[0].kx=velocities[(mask/16)%11];g.e[0].ky=velocities[mask%11];
  }
  if(test>=552){
   static const int8_t dx[8]={-1,0,1,-1,1,-1,0,1},dy[8]={-1,-1,-1,0,0,1,1,1};
   static const uint8_t waves[5]={1,10,20,35,50},ox[4]={0,3,8,15},oy[4]={0,7,8,15};
   unsigned n=(test-552)%160,group=n/4,dir=group%8,mask=(n*73)%512;
   memset(g.e,0,sizeof(g.e));memset(g.cells,0,sizeof(g.cells));memset(g.health,0,sizeof(g.health));memset(flow,255,sizeof(flow));
   for(i=0;i<9;i++)if(mask&(1u<<i))g.cells[(7+i/3)*32+7+i%3]=STONE;
   g.mode=SOLO;g.tick=n%4==3?28:4;g.wave=waves[group/8];g.e[0].hp=120;g.e[0].type=test>=712;g.e[0].cool=75;g.e[0].x=128+ox[n%4];g.e[0].y=128+oy[n%4];
   g.p[0].hp=100;g.p[1].hp=0;g.p[0].x=g.e[0].x+64*dx[dir];g.p[0].y=g.e[0].y+64*dy[dir];
  }
  flow_head=flow_tail=0;flow_dirty=0;before=g;
  fwrite(&before,sizeof(g),1,out);fwrite(flow,sizeof(flow),1,out);
  enemy_step();fwrite(&g,sizeof(g),1,out);
 }
 fclose(out);printf("Generated 872 native enemy comparison fixtures (%u-byte Game)\n",(unsigned)sizeof(g));return 0;
}
