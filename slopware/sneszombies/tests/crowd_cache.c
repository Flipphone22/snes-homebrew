#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

static uint8_t reference_overlap(uint8_t i,int x,int y){uint8_t m,mask=g.e[i].type>>4;for(m=0;m<4;m++)if((mask&pack_bits[m])&&ab((int)g.e[i].x+pack_dx[m]-x)<12&&ab((int)g.e[i].y+pack_dy[m]-y)<12)return 1;return 0;}

static uint8_t uncached(uint8_t i,int x,int y){
 int cx,cy,x0,x1,y0,y1;uint16_t c=game_cell(x,y);uint8_t owner;
 if(c==NO_CELL)return 0;owner=CROWD_OWNER(c);if(owner!=255&&owner!=i)return 0;
 x0=x<11?0:(x-11)>>4;x1=x>WORLD_W-12?MAP_W-1:(x+11)>>4;
 y0=y<11?0:(y-11)>>4;y1=y>WORLD_H-12?MAP_H-1:(y+11)>>4;
 for(cy=y0;cy<=y1;cy++)for(cx=x0;cx<=x1;cx++){
  owner=CROWD_OWNER(cy*MAP_W+cx);
  if(owner!=255&&owner!=i&&(g.e[owner].type>=16?reference_overlap(owner,x,y):
     ab((int)g.e[owner].x-x)<12&&ab((int)g.e[owner].y-y)<12))return 0;
 }
 return 1;
}
/* Independent geometry oracle for the row tail and wider query footprints. */
static uint8_t reference_window(uint8_t actor,int x,int y,uint8_t radius){
 for(unsigned i=0;i<ENEMIES;i++)if(i!=actor&&g.e[i].hp){
  unsigned mask=g.e[i].type>>4;
  for(unsigned m=0;m<(mask?4u:1u);m++)if(!mask||(mask&pack_bits[m])){
   int px=g.e[i].x+(mask?pack_dx[m]:0),py=g.e[i].y+(mask?pack_dy[m]:0);
   uint16_t c=game_cell(px,py);
   if(c!=NO_CELL&&CROWD_OWNER(c)==i&&ab(px-x)<=radius&&ab(py-y)<=radius)return 0;
  }
 }return 1;
}
static uint32_t random_state=123456789u;
static uint32_t next(void){random_state=random_state*1664525u+1013904223u;return random_state;}
int main(void){
 unsigned count=0;
 memset(&g,0,sizeof(g));crowd_clear();crowd_stale=0;
 g.e[0]=(Enemy){8,8,100,0,0,0,0,0,0};crowd_claim(0);
 assert(!crowd_fits_one(1,19,8));
 assert(!crowd_fits_one(1,19,8)); /* repeated blocking tile */
#ifdef NATIVE_C
 assert(crowd_blockers[1]==0&&crowd_claimed[0]);
 crowd_release(0);g.e[0].x=1;crowd_claim(0);
 assert(crowd_fits_one(1,19,8)); /* blocker moved inside its cached tile */
 assert(crowd_blockers[1]==NO_CELL); /* the miss expires the hint */
 crowd_release(0);g.e[0].x=8;crowd_claim(0);
 assert(!crowd_fits_one(1,19,8));
#endif
 assert(crowd_fits_one(1,275,8)); /* same low-byte difference, distant world tile */
 assert(crowd_fits_one(1,8,275));
 crowd_release(0);assert(crowd_fits_one(1,19,8)); /* alive, but released */
 g.e[2]=(Enemy){8,8,100,0,0,0,0,0,0};crowd_claim(2);
 assert(!crowd_fits_one(1,19,8)); /* cached cell reused by another actor */
 crowd_release(2);g.e[1]=(Enemy){8,8,100,0,0,0,0,0,0};crowd_claim(1);
 assert(crowd_fits_one(1,19,8)); /* cached cell now belongs to the querying actor */
 crowd_release(1);
#ifdef NATIVE_C
 /* Crowd ownership must remain exact at world-page edges and after the
  * same slot becomes a pack, loses a member, or becomes ordinary again. */
 crowd_clear();memset(g.e,0,sizeof(g.e));
 g.e[0]=(Enemy){255,255,100,0,0,0,0,0,0};crowd_claim(0);
 assert(!crowd_fits_one(1,266,255));
 assert(crowd_fits_one(1,267,255));assert(crowd_fits_one(1,10,255));
 assert(crowd_fits_one(1,266,11));
 crowd_release(0);g.e[0].hp=0;
 assert(crowd_fits_one(1,266,255));
 g.e[0]=(Enemy){256,256,100,240,0,0,0,0,0};pack_claim(0);
 for(int y=236;y<280;y++)for(int x=236;x<280;x++)
  assert(crowd_fits_one(1,x,y)==uncached(1,x,y));
 pack_release(0);g.e[0].type=224;pack_claim(0);
 for(int y=236;y<280;y++)for(int x=236;x<280;x++)
  assert(crowd_fits_one(1,x,y)==uncached(1,x,y));
 pack_release(0);g.e[0].type=0;crowd_claim(0);
 assert(!crowd_fits_one(1,267,256));
 crowd_clear();
#endif
 for(unsigned i=0;i<ENEMIES;i++){
  g.e[i]=(Enemy){32+(i%12)*32,32+(i/12)*32,100,i<4?240:0,0,0,0,0,0};
 }
 crowd_stale=1;crowd_begin();
 for(unsigned t=0;t<300000;t++){
  uint8_t i=next()%ENEMIES;
  int x=(int)(next()%544)-16,y=(int)(next()%416)-16;
  if(!(t%7))next();
  assert(crowd_fits_one(i,x,y)==uncached(i,x,y));count++;
  if(g.e[i].type==240){
   uint8_t full=uncached(i,x-8,y-8)&&uncached(i,x+8,y-8)&&uncached(i,x-8,y+8)&&uncached(i,x+8,y+8);
   assert(pack_fits(i,x,y)==full);count++;
  }
  if(!(t%101)){
   uint8_t j=next()%ENEMIES;uint16_t oldx=g.e[j].x,oldy=g.e[j].y;crowd_release(j);
   g.e[j].x=16+next()%480;g.e[j].y=16+next()%352;
   assert(crowd_fits_one(i,x,y)==uncached(i,x,y));count++;
   if(!crowd_fits(j,g.e[j].x,g.e[j].y)){g.e[j].x=oldx;g.e[j].y=oldy;}
   crowd_claim(j);
  }
 }
 static const uint8_t radii[]={0,1,4,11,19,27,39,63};
 for(unsigned r=0;r<sizeof(radii);r++)for(unsigned q=0;q<512;q++){
  uint8_t i=(next()>>16)%ENEMIES;int x=(next()>>16)%WORLD_W,y=(next()>>16)%WORLD_H;
  assert(crowd_window_clear(i,x,y,radii[r])==reference_window(i,x,y,radii[r]));count++;
 }
 printf("PASS %u cached/uncached crowd comparisons, including release, slot changes, packs and wider row tails\n",count);
 return 0;
}
