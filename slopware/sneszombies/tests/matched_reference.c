#include <stdio.h>
#include <stdlib.h>
#include "../src/game.c"
int main(int argc,char**argv){
 FILE *in,*out,*renders,*trace=NULL;int c,t,moving=getenv("SNES_BENCH_MOVING")!=NULL,stress=getenv("SNES_BENCH_STRESS")!=NULL;
 if(getenv("SNES_BENCH_TRACE_FILE"))trace=fopen(getenv("SNES_BENCH_TRACE_FILE"),"wb");
 if(argc!=4||!(in=fopen(argv[1],"rb"))||!(out=fopen(argv[2],"wb"))||!(renders=fopen(argv[3],"rb")))return 1;
 for(c=0;c<2;c++){
  if(fread(&g,sizeof(g),1,in)!=1)return 2;
  round_elapsed=0;run_round=1;shake_ticks=0;devil_source=255;
  flow_targets[0]=flow_targets[1]=NO_CELL;crowd_stale=1;memset(flow,255,sizeof(flow));flow_dirty=1;flow_head=flow_tail=0;
  pending_count=pending_head=pending_tail=0;
  for(t=0;t<480;t++){uint16_t pad=Y|B;g.p[0].inv=g.p[1].inv=90;if(fgetc(renders))g.dirty=0;if(stress)for(int i=0;i<96;i++)g.e[i].hp=255;if(moving){static const uint16_t dirs[4]={RIGHT,DOWN,LEFT,UP};pad|=dirs[(g.tick/120)%4];}game_step(pad,pad);if(trace&&c==1)fwrite(&g,sizeof(g),1,trace);}
  fwrite(&g,sizeof(g),1,out);
 }
 fclose(in);fclose(out);fclose(renders);if(trace)fclose(trace);return 0;
}
