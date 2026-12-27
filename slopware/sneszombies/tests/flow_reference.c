#include <stdio.h>
#include "../src/game.c"
static void state(FILE *f){fwrite(flow,1,CELLS,f);fwrite(flow_queue,2,CELLS,f);fwrite(&flow_head,2,1,f);fwrite(&flow_tail,2,1,f);}
int main(int argc,char **argv){unsigned map,step,i,x,y;FILE *f;if(argc!=2||!(f=fopen(argv[1],"wb")))return 1;
 for(map=0;map<4;map++){
  memset(&g,0,sizeof(g));memset(flow,255,sizeof(flow));memset(flow_queue,0,sizeof(flow_queue));g.settings=default_settings;g.scene=PLAY;g.intermission=250;g.remaining=1;g.e[0].hp=120;g.e[0].x=g.e[0].y=40;
  g.p[0].x=168;g.p[0].y=184;g.p[0].hp=100;g.p[1].x=344;g.p[1].y=200;g.p[1].hp=100;
  for(i=0;i<CELLS;i++){x=i%32;y=i/32;if(!x||x==31||!y||y==23)g.cells[i]=STONE;
   else if(map==1&&x==14&&y>3&&y<19&&y!=12)g.cells[i]=STONE;
   else if(map==2&&y>3&&y<19){if(x==16)g.cells[i]=BARREL;if(x==20)g.cells[i]=WALL;}
   else if(map==3&&x%5==0&&y%7<5)g.cells[i]=STONE;
  }
  flow_queue[0]=11*32+10;flow_queue[1]=12*32+21;flow[flow_queue[0]]=flow[flow_queue[1]]=0;flow_head=0;flow_tail=2;
  for(step=0;step<8;step++){g.tick=step+1;fwrite(&g,1,sizeof(g),f);state(f);make_flow();state(f);}
 }
 fclose(f);puts("Generated 32 exact partial-BFS fixtures");return 0;
}
