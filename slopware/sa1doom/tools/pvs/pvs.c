// pvs wad outdir samples sightfiles...: for each map, which subsectors no trace can join, because one-sided lines are
// in the way of all of them. Tries every line through two corners; then random traces in the game's own arithmetic.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
typedef double D; typedef struct {D x,y;} P2;
static uint8_t* w; static int S,NN,NL,NW,NS;
static uint8_t *nod,*lin,*seg,*sub,*rej,*sec;
#define H(p,o) (*(int16_t*)((p)+(o)))
typedef struct {int n; P2 p[64];} Poly; static Poly poly[1024];
static int wall[2048][2], wline[2048]; static P2 vt[4096]; static int nv;
static uint8_t* vis; // S*S
static D TOL=1.25;
static int vert(D x,D y){for(int i=0;i<nv;i++)if(vt[i].x==x&&vt[i].y==y)return i;vt[nv].x=x;vt[nv].y=y;return nv++;}
static void clip(Poly*p,D x,D y,D dx,D dy,int side){ // keep the right side (0) or the left
  Poly o;o.n=0;
  for(int i=0;i<p->n;i++){P2 a=p->p[i],b=p->p[(i+1)%p->n];
    D l=sqrt(dx*dx+dy*dy),da=((a.y-y)*dx-(a.x-x)*dy)/l,db=((b.y-y)*dx-(b.x-x)*dy)/l; if(!side){da=-da;db=-db;}
    if(da>=-1e-7)o.p[o.n++]=a;
    if((da>1e-7&&db<-1e-7)||(da<-1e-7&&db>1e-7)){D t=da/(da-db);o.p[o.n].x=a.x+t*(b.x-a.x);o.p[o.n++].y=a.y+t*(b.y-a.y);}
  } *p=o;}
static void split(int n,Poly p){
  if(n&0x8000){n=(uint16_t)n==0xffff?0:n&0x7fff;
    int c=H(sub+4*n,0),f=H(sub+4*n,2);
    for(int i=f;i<f+c;i++){uint8_t*s=seg+18*i;clip(&p,H(s,0),H(s,2),H(s,4)-H(s,0),H(s,6)-H(s,2),0);}
    poly[n]=p;return;}
  uint8_t*q=nod+32*n;Poly a=p,b=p;
  clip(&a,H(q,0),H(q,2),H(q,4),H(q,6),0);clip(&b,H(q,0),H(q,2),H(q,4),H(q,6),1);
  split((uint16_t)H(q,24),a);split((uint16_t)H(q,26),b);}
// ---- the game's arithmetic
typedef int32_t F;
static _Thread_local F tx,ty,tdx,tdy,ux,uy;
static int dside(F x,F y,F nx,F ny,F ndx,F ndy){F l,r;
  return !ndx?x==nx?2:x<=nx?ndy>0:ndy<0:!ndy?x==ny?2:y<=ny?ndx<0:ndx>0:
  (r=((F)((uint32_t)y-ny)>>16)*(ndx>>16))<(l=((F)((uint32_t)x-nx)>>16)*(ndy>>16))?0:r==l?2:1;}
static int segcross(uint8_t*l){F a=H(l,0)*65536,b=H(l,2)*65536,c=H(l,4)*65536,d=H(l,6)*65536;
  if(dside(a,b,tx,ty,tdx,tdy)==dside(c,d,tx,ty,tdx,tdy))return 0;
  return dside(tx,ty,a,b,c-a,d-b)!=dside(ux,uy,a,b,c-a,d-b);}
static int walk(int n){ // 1 if no one-sided line blocks
  while(!(n&0x8000)){uint8_t*q=nod+32*n;F a=H(q,0)*65536,b=H(q,2)*65536,c=H(q,4)*65536,d=H(q,6)*65536;
    int s=dside(tx,ty,a,b,c,d)&1,e=dside(ux,uy,a,b,c,d);
    if(s!=e&&!walk((uint16_t)H(q,24+2*(s^1))))return 0; n=(uint16_t)H(q,24+2*s);}
  n=n==0xffff?0:n&0x7fff;int c=H(sub+4*n,0),f=H(sub+4*n,2);
  for(int i=f;i<f+c;i++){uint8_t*l=lin+32*(uint16_t)H(seg+18*i,14);if(!(l[28]&4)&&segcross(l))return 0;}
  return 1;}
static int locate(F x,F y){int n=NN-1;while(!(n&0x8000)){uint8_t*q=nod+32*n;F a=H(q,0)*65536,b=H(q,2)*65536;int dx=H(q,4),dy=H(q,6);
   int s; if(!dx)s=x<=a?dy>0:dy<0;else if(!dy)s=y<=b?dx<0:dx>0;else{ // R_PointOnSide
     F ex=x-a,ey=y-b; if((dy^dx^(ex>>16)^(ey>>16))&0x8000)s=((dy^(ex>>16))&0x8000)!=0;else s=(int64_t)(ey>>16)*dx>=(int64_t)dy*(ex>>16);}
   n=(uint16_t)H(q,24+2*s);} return n==0xffff?0:n&0x7fff;}
static int near(F x,F y){ // within 5 units (the least radius is 6) of a one-sided line, as a box
  D X=x/65536.,Y=y/65536.,r=5;for(int k=0;k<NW;k++){P2 a=vt[wall[k][0]],b=vt[wall[k][1]];
   if(fmin(a.x,b.x)>X+r||fmax(a.x,b.x)<X-r||fmin(a.y,b.y)>Y+r||fmax(a.y,b.y)<Y-r)continue;
   D dx=b.x-a.x,dy=b.y-a.y,c=(Y-a.y)*dx-(X-a.x)*dy;if(fabs(c)<r*(fabs(dx)+fabs(dy)))return 1;}return 0;}
static uint8_t odd[65536]; // x that a level split has as its y
static _Thread_local uint64_t rs=88172645463325252ull;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>7;rs^=rs<<17;return rs>>16;}
static void pt(int s,F*x,F*y){Poly*p=&poly[s];D a[64],t=0;int sharp=rnd()%3;
  for(int i=0;i<p->n;i++){a[i]=(rnd()%1000+1)/1000.;if(sharp)a[i]=pow(a[i],sharp*12);t+=a[i];}
  D u=0,v=0;for(int i=0;i<p->n;i++){u+=p->p[i].x*a[i]/t;v+=p->p[i].y*a[i]/t;}
  *x=(F)floor(u*65536)+(F)(rnd()%65536)-32768;*y=(F)floor(v*65536)+(F)(rnd()%65536)-32768;if(rnd()%4==0){*x&=~65535;*y&=~65535;}}
static void lines(void){
  static P2 c[8192];int nc=0;
  for(int i=0;i<nv;i++)c[nc++]=vt[i];
  for(int s=0;s<S;s++)for(int i=0;i<poly[s].n;i++){P2 q=poly[s].p[i];int k;for(k=0;k<nc;k++)if(fabs(c[k].x-q.x)<.05&&fabs(c[k].y-q.y)<.05)break;if(k==nc)c[nc++]=q;}
  #pragma omp parallel for schedule(dynamic,4)
  for(int i=0;i<nc;i++){
    D*d=malloc(nv*sizeof(D)),*t=malloc(nv*sizeof(D));int*g=malloc(nv*sizeof(int));int8_t*sd=malloc(nv);
    D (*bl)[2]=malloc(16*4096),(*iv)[2]=malloc(16*1024);int*is=malloc(4*1024);
    D*lo=malloc(nv*sizeof(D)),*hi=malloc(nv*sizeof(D));int*m=malloc(nv*sizeof(int));
    for(int j=i+1;j<nc;j++){
      D dx=c[j].x-c[i].x,dy=c[j].y-c[i].y,l=sqrt(dx*dx+dy*dy);dx/=l;dy/=l;int nb=0,z=0;
      for(int k=0;k<nv;k++){D a=vt[k].x-c[i].x,b=vt[k].y-c[i].y;d[k]=b*dx-a*dy;t[k]=a*dx+b*dy;sd[k]=d[k]>TOL?1:d[k]<-TOL?-1:0;if(!sd[k]){g[k]=k;lo[k]=hi[k]=t[k];m[k]=0;z++;}}
      #define R(k) ({int q=k;while(g[q]!=q)q=g[q];q;})
      for(int k=0;k<NW;k++){int a=wall[k][0],b=wall[k][1];
        if(sd[a]*sd[b]<0){bl[nb][0]=bl[nb][1]=t[a]+(t[b]-t[a])*d[a]/(d[a]-d[b]);nb++;}
        else if(!sd[a]&&!sd[b]){int p=R(a),q=R(b);if(p!=q){g[p]=q;if(lo[p]<lo[q])lo[q]=lo[p];if(hi[p]>hi[q])hi[q]=hi[p];m[q]|=m[p];}}}
      for(int k=0;k<NW;k++){int a=wall[k][0],b=wall[k][1];if(!sd[a]&&sd[b])m[R(a)]|=sd[b]>0?1:2;else if(sd[a]&&!sd[b])m[R(b)]|=sd[a]>0?1:2;}
      for(int k=0;k<nv;k++)if(!sd[k]&&g[k]==k&&m[k]==3){bl[nb][0]=lo[k];bl[nb++][1]=hi[k];}
      int ni=0;
      for(int s=0;s<S;s++){Poly*p=&poly[s];D a0=1e9,a1=-1e9,n0=1e9,n1=-1e9;int pos=0,neg=0;D pd=0,pt=0;
        for(int k=0;k<=p->n;k++){P2 q=p->p[k%p->n];D a=q.x-c[i].x,b=q.y-c[i].y,e=b*dx-a*dy,u=a*dx+b*dy;
          if(fabs(e)<=TOL){if(u<n0)n0=u;if(u>n1)n1=u;} if(e>1e-6)pos=1;if(e<-1e-6)neg=1;
          if(fabs(e)<=1e-6){if(u<a0)a0=u;if(u>a1)a1=u;}
          if(k&&pd*e<0){D v=pt+(u-pt)*pd/(pd-e);if(v<a0)a0=v;if(v>a1)a1=v;} pd=e;pt=u;}
        if(!(pos&&neg)){if(n0<a0)a0=n0;if(n1>a1)a1=n1;}
        if(a0<=a1){iv[ni][0]=a0;iv[ni][1]=a1;is[ni++]=s;}}
      for(int a=0;a<ni;a++)for(int b=0;b<ni;b++)if(!vis[is[a]*S+is[b]]){D e=iv[a][1],f=iv[b][0];if(e>iv[b][1]&&a!=b)continue; int k;
        for(k=0;k<nb;k++)if(bl[k][0]>=e-1.5&&bl[k][1]<=f+1.5&&bl[k][1]>=iv[a][0]&&bl[k][0]<=iv[b][1])break;
        if(k==nb)vis[is[a]*S+is[b]]=vis[is[b]*S+is[a]]=1;}
    }
    free(d);free(t);free(g);free(sd);free(bl);free(iv);free(is);free(lo);free(hi);free(m);}
}
int main(int ac,char**av){
  FILE*f=fopen(av[1],"rb");fseek(f,0,2);long n=ftell(f);w=malloc(n);rewind(f);fread(w,1,n,f);
  int cnt=*(int*)(w+4),dir=*(int*)(w+8),lv=0;long smp=atol(av[3]);if(getenv("TOL"))TOL=atof(getenv("TOL"));
  for(int i=0;i<cnt;i++){uint8_t*e=w+dir+16*i;int a=*(int*)e,sz=*(int*)(e+4);char nm[9]={0};memcpy(nm,e+8,8);
    if(!strncmp(nm,"E1M",3)&&nm[3]>='1'&&nm[3]<='9'&&!nm[4])lv=nm[3]-'0'; if(!lv)continue;
    #define G(s,v,c,z) if(!strcmp(nm,s)){v=w+a;c=sz/z;}
    int dm;G("LINEDEFS",lin,NL,32)G("SEGS",seg,NS,18)G("SSECTORS",sub,S,4)G("NODES",nod,NN,32)G("SECTORS",sec,dm,1)G("REJECT",rej,dm,1)
    if(strcmp(nm,"BLOCKMAP"))continue;
    nv=NW=0;for(int k=0;k<NL;k++){uint8_t*l=lin+32*k;if(l[28]&4)continue;wall[NW][0]=vert(H(l,0),H(l,2));wall[NW][1]=vert(H(l,4),H(l,6));NW++;}
    Poly b={4,{{-20000,-20000},{-20000,20000},{20000,20000},{20000,-20000}}};split(NN-1,b);
    int bad=0;for(int s=0;s<S;s++)if(poly[s].n<3)bad++;
    vis=calloc(S,S);for(int s=0;s<S;s++)vis[s*S+s]=1;
    memset(odd,0,65536);{int c=0;for(int k=0;k<NN;k++)if(!H(nod+32*k,6))odd[(uint16_t)H(nod+32*k,2)]=1;for(int k=0;k<65536;k++)c+=odd[k];printf("%d heights of level splits\n",c);}
    lines();long v=0;for(int k=0;k<S*S;k++)v+=vis[k];
    long early=0,tried=0,wrong=0;static int wp[1<<20];
    for(int half=0;half<2;half++){
    #pragma omp parallel for schedule(static) reduction(+:tried,early,wrong)
    for(int th=0;th<16;th++){rs=88172645463325252ull*(2*(th+16*half)+1)+lv;for(int z=0;z<20;z++)rnd();
     for(long k=0;k<smp/32;k++){int p=rnd()%S,q=rnd()%S;if(vis[p*S+q]||poly[p].n<3||poly[q].n<3)continue;pt(p,&tx,&ty);pt(q,&ux,&uy);
      if(!(tx&65535)&&odd[(uint16_t)(tx>>16)]&&((ty<=tx)!=(uy<=tx)||ty==tx||uy==tx))continue;tdx=ux-tx;tdy=uy-ty;if(!tdx||!tdy)continue;if(locate(tx,ty)!=p||locate(ux,uy)!=q)continue;tried++;
      if(walk(NN-1)&&!near(tx,ty)&&!near(ux,uy)){if(!half){vis[p*S+q]=vis[q*S+p]=1;early++;}else {wrong++;vis[p*S+q]=vis[q*S+p]=1;if(wrong<3)printf("  %d %d: %.3f,%.3f to %.3f,%.3f\n",p,q,tx/65536.,ty/65536.,ux/65536.,uy/65536.);}}}}}
    printf("E1M%d: %d subsectors (%d without area), %d walls, joined %.1f%%; %ld traces between others, %ld pairs opened by the first half, then %ld get through\n",lv,S,bad,NW,100.*v/S/S,tried,early,wrong);
    for(int k=4;k<ac;k++){FILE*g=fopen(av[k],"rb");int o[8];long q=0,open=0,byv=0,err=0,axis=0,rj=0;
      while(fread(o,4,8,g)==8)if(o[0]==lv){q++;int p1=o[1],p2=o[2];int s1=seg[18*H(sub+4*p1,2)+16],s2=seg[18*H(sub+4*p2,2)+16];
        int ns=0;extern int nsec;ns=nsec;int pn=s1*ns+s2;
        open+=o[7];if(o[3]==o[5]||o[4]==o[6])axis++;if(!vis[p1*S+p2]){byv++;err+=o[7];}}
      fclose(g);if(q)printf("  %s: %ld checks, %ld see; table says no to %ld, wrongly %ld; %ld along an axis\n",strrchr(av[k],'/')+1,q,open,byv,err,axis);}
    char o[256];sprintf(o,"%s/e1m%d.vis",av[2],lv);FILE*g=fopen(o,"wb");fwrite(vis,S,S,g);fclose(g);{uint8_t o2[128]={0};for(int k=0;k<65536;k++)if(odd[k])o2[(k&1023)>>3]|=1<<(k&7);sprintf(o,"%s/e1m%d.odd",av[2],lv);g=fopen(o,"wb");fwrite(o2,1,128,g);fclose(g);}free(vis);fflush(stdout);}
}
int nsec=0;
