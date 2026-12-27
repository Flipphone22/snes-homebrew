#include <stdio.h>
#include "../src/game.c"
int main(int argc,char **argv){
 unsigned test,i;Game before;FILE *out;
 if(argc!=2||(out=fopen(argv[1],"wb"))==NULL)return 1;
 for(test=0;test<24;test++){
  memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.seed=0x4b1d;g.combo=g.peak=1;g.tick=1+test%4;g.mode=test>=16?test&1?VERSUS:COOP:SOLO;g.settings.friendly=test>=16;
  g.p[0].x=128;g.p[0].y=160;g.p[0].hp=100;g.p[1].x=240;g.p[1].y=160;g.p[1].hp=g.mode==SOLO?0:100;
  for(i=0;i<CELLS;i++)if(i%32==0||i%32==31||i<32||i>=CELLS-32)g.cells[i]=STONE;
  for(i=0;i<ENEMIES;i++){g.e[i].x=64+(i%16)*24;g.e[i].y=96+(i/16)*24;g.e[i].hp=i%7?4:0;}
  g.cells[10*32+15]=WALL;g.health[10*32+15]=1;g.cells[8*32+16]=BARREL;g.health[8*32+16]=1;
  for(i=0;i<BULLETS;i++){
   Bullet *b=&g.b[i];b->x=64+(i%16)*24-8;b->y=96+(i/16)*24;b->dx=i&1?-3:3;b->dy=i%3==0?-3:0;b->damage=1+(i%4);b->life=i%5?6:1;b->age=2;b->kind=(i+test)%3;b->owner=i&1;
   if(test>=8&&test<16){static const uint8_t kinds[5]={GRENADE,RAIL,ROCKET,FRAGMENT,WEAPONS};b->kind=kinds[(i+test)%5];b->life=i%3?2:1;if(b->kind==WEAPONS)b->owner=2;}
   if(i>=6+test%6)b->life=0;
  }
  g.b[0].x=1;g.b[0].y=100;g.b[0].dx=-3;g.b[0].life=4;
  g.b[1].x=240;g.b[1].y=164;g.b[1].dx=3;g.b[1].dy=-1;g.b[1].life=4;
  g.b[2].x=504;g.b[2].y=380;g.b[2].dx=3;g.b[2].dy=3;g.b[2].life=4;
  g.b[3].x=248;g.b[3].y=136;g.b[3].dx=3;g.b[3].dy=0;g.b[3].life=4;
  before=g;fwrite(&before,sizeof(g),1,out);bullets_step();fwrite(&g,sizeof(g),1,out);
 }
 /* Cached-grid pairs: stable cells, within-cell motion, crossing, spawn,
    clock wrap and rewind. Every pair retains the original node order. */
 for(test=0;test<7;test++){
  unsigned step;memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.mode=VERSUS;g.seed=0x4b1d;g.combo=g.peak=1;
  g.p[0].x=128;g.p[0].y=160;g.p[0].hp=100;g.p[1].x=240;g.p[1].y=160;g.p[1].hp=100;
  for(i=0;i<ENEMIES;i++){g.e[i].x=64+(i%16)*24;g.e[i].y=96+(i/16)*24;g.e[i].hp=120;}
  if(test==3)g.e[0].hp=0;
  for(step=0;step<2;step++){
   unsigned target=step&&test==2?3:step&&test==3?0:1;
   g.tick=test==6?100:test==4?(step?0:65535):test==5?(step?1:100):100+step;
   if(step){
    if(test==1)for(i=0;i<ENEMIES;i++){g.e[i].x++;g.e[i].y++;}
    if(test==2||test==5)g.e[target].x+=32;
    if(test==3){g.e[0].x=400;g.e[0].y=240;g.e[0].hp=120;}
   }
   memset(g.b,0,sizeof(g.b));g.b[0].x=g.e[target].x-8;g.b[0].y=g.e[target].y;g.b[0].dx=3;g.b[0].damage=1;g.b[0].life=4;
   before=g;fwrite(&before,sizeof(g),1,out);bullets_step();fwrite(&g,sizeof(g),1,out);
  }
 }
 for(test=0;test<8;test++){
  memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.seed=0x4b1d;g.combo=g.peak=1;g.tick=test+1;g.mode=test>=4?COOP:SOLO;
  g.p[0].x=96;g.p[0].y=128;g.p[0].hp=100;g.p[1].x=200;g.p[1].y=180;g.p[1].hp=test>=4?100:0;
  for(i=0;i<ENEMIES;i++){g.e[i].x=128+(i%12)*2;g.e[i].y=128+(i/12)*2;g.e[i].hp=test&1?4:120;}
  for(i=0;i<24;i++){
   if(i!=0&&i!=1&&i!=23)continue;
   g.b[i].x=120+(i%3)*4;g.b[i].y=128+(i%2)*4;g.b[i].dx=6;g.b[i].dy=test==6?3:0;g.b[i].life=test==0?1:10;g.b[i].kind=RAIL;g.b[i].owner=i&1;g.b[i].damage=test&1?16:4;
   if(test>=2){unsigned j;for(j=0;j<96;j++)if(j%3==0)g.rail_hits[i][j>>3]|=1<<(j&7);}
  }
  if(test==7){g.cells[8*32+8]=BARREL;g.health[8*32+8]=1;}
  before=g;fwrite(&before,sizeof(g),1,out);bullets_step();fwrite(&g,sizeof(g),1,out);
 }
 fclose(out);printf("Generated 46 projectile comparison fixtures\n");return 0;
}
