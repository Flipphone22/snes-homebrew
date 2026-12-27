#include <stdio.h>
#include "../src/game.c"
int main(int argc,char **argv){
 FILE *f;if(argc!=2||(f=fopen(argv[1],"wb"))==NULL)return 1;
 for(unsigned kind=0;kind<12;kind++)for(unsigned v=0;v<16;v++){
  memset(&g,0,sizeof(g));g.settings=default_settings;g.scene=PLAY;g.intermission=250;g.p[0].hp=100;g.p[0].x=232;g.p[0].y=232;g.combo=g.peak=1;
  uint16_t x=(uint16_t[]){0,255,256,511}[v%4],y=(uint16_t[]){0,127,256,383}[(v/2)%4];uint8_t dir=v%8,owner=v%3;
  if(kind<10)g.flags[kind]=(v&1?F_LONG:0)|(v&2?F_INFINITE:0)|(v&4?F_DOUBLE_DAMAGE:0)|(v&8?F_QUAD_DAMAGE:0);
  for(unsigned i=0;i<24;i++)g.b[i].life=v%4==0?7:v%4==1?0:v%4==2?(i==23?0:7):(i%3?7:0);
  memset(g.rail_hits,165,sizeof(g.rail_hits));fwrite(&g,sizeof(g),1,f);fwrite(&x,2,1,f);fwrite(&y,2,1,f);fwrite(&dir,1,1,f);fwrite(&kind,1,1,f);fwrite(&owner,1,1,f);
  devil_source=(kind*16+v)%96;uint8_t result=shot(x,y,dir,kind,owner);fwrite(&g,sizeof(g),1,f);fwrite(&result,1,1,f);
 }
 fclose(f);puts("Generated 192 projectile allocation fixtures");return 0;
}
