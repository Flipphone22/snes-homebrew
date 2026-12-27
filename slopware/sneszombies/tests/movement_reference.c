#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
static unsigned fits(unsigned mask,int x,int y){
 int xx,yy,a,b;for(yy=-3;yy<=3;yy+=6)for(xx=-4;xx<=4;xx+=8){a=x+xx;b=y+yy;a=a<0?-1:a/16;b=b<0?-1:b/16;if(a<-1||a>1||b<-1||b>1)return 0;if(mask&(1u<<((b+1)*3+a+1)))return 0;}return 1;
}
int main(int argc,char**argv){
 static const int dx[4]={-1,1,-1,1},dy[4]={-1,-1,1,1};unsigned g,p,m,count=0;unsigned char raw[86016];FILE*f;
 if(argc!=2||!(f=fopen(argv[1],"rb"))||fread(raw,1,sizeof(raw),f)!=sizeof(raw))return 1;fclose(f);
 for(g=0;g<40;g++)for(p=0;p<256;p++){
  unsigned sel[3],i;int x=p%16,y=p/16,s=1+g/4,sx=dx[g%4]*s,sy=dy[g%4]*s;
  for(i=0;i<3;i++){unsigned a=g*1536+i*512+p*2;sel[i]=raw[a]|raw[a+1]<<8;}
  for(m=0;m<512;m++){
   int wantX=x,wantY=y,gotX=x,gotY=y;unsigned accepted;
   if(sx&&fits(m,x+sx,y))wantX+=sx;if(sy&&fits(m,wantX,y+sy))wantY+=sy;
   accepted=!(sel[0]&m);if(accepted)gotX+=sx;if(!(sel[accepted?1:2]&m))gotY+=sy;
   if(wantX!=gotX||wantY!=gotY){fprintf(stderr,"movement selector group %u point %u mask %u\n",g,p,m);return 2;}count++;
  }
 }
 for(g=0;g<48;g++)for(p=0;p<256;p++){
  int delta=(int)(g%24)-12,x=p%16,y=p/16;unsigned a=61440+g*512+p*2,sel=raw[a]|raw[a+1]<<8;
  if(delta>=0)delta++;
  for(m=0;m<512;m++){unsigned want=fits(m,x+(g<24?delta:0),y+(g>=24?delta:0));if(want!=!(sel&m)){fprintf(stderr,"axis selector group %u point %u mask %u\n",g,p,m);return 3;}count++;}
 }
 printf("PASS %u ordered/axis moves from cartridge tables match independent four-corner collision\n",count);return 0;
}
