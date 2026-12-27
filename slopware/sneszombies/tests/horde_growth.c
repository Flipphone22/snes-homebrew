#define main horde_unit_main
#include "horde_rules.c"
#undef main

int main(int argc,char **argv){
 if(argc!=2)return 1;FILE *out=fopen(argv[1],"wb");if(!out)return 2;
 uint32_t updates=1800;fwrite(&updates,4,1,out);setup(100);fwrite(&g,sizeof(g),1,out);
 for(unsigned tick=0;tick<updates;tick++){
  g.p[0].inv=255;g.p[0].x=(tick/180&1)?384:128;g.p[0].y=(tick/360&1)?288:96;g.dirty=0;
  game_step(0,0);fwrite(&g,sizeof(g),1,out);fwrite(pack_hp,sizeof(pack_hp),1,out);
  fwrite(crowd_map,sizeof(crowd_map),1,out);fwrite(pack_stamp,sizeof(pack_stamp),1,out);
 }
 fclose(out);return 0;
}
