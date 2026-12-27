#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

static unsigned comparisons;
static void compare_reference(void){
 uint8_t heads[192],next[ENEMIES],seen[ENEMIES]={0};
 memset(heads,255,sizeof(heads));memset(next,255,sizeof(next));
 for(unsigned i=0;i<ENEMIES;i++)if(g.e[i].hp){
  unsigned c=(g.e[i].y>>5)*16+(g.e[i].x>>5);
  if(c<192){next[i]=heads[c];heads[c]=i;}
 }
 for(unsigned c=0;c<192;c++){
  unsigned previous=255,j=heads[c],cached=enemy_head[c];
  assert(j==cached);comparisons++;
  while(j!=255){
   assert(j==cached&&!seen[j]);seen[j]=1;
   assert(projectile_grid_bucket[j]==c&&projectile_grid_prev[j]==previous);
   assert(j<previous);previous=j;
   j=next[j];cached=enemy_next[cached];comparisons++;
  }
  assert(cached==255);
 }
}
static void flat(void){
 game_init();game_start();memset(g.e,0,sizeof(g.e));memset(g.cells,0,sizeof(g.cells));
 memset(g.health,0,sizeof(g.health));game_terrain_reset();
 g.p[0].x=256;g.p[0].y=192;g.p[0].hp=100;g.p[0].inv=255;g.p[1].hp=0;
 g.settings.devils=0;g.camera_x=128;g.camera_y=100;g.wave=20;run_round=12;
 g.remaining=1000;pack_entities=0;crowd_stale=1;
}
static uint32_t random_state=123456789u;
static uint32_t next_random(void){random_state=random_state*1664525u+1013904223u;return random_state;}
int main(void){
 uint8_t frozen_heads[192],frozen_next[ENEMIES];
 flat();crowd_begin();projectile_grid_prepare();compare_reference();
 /* Maximum queue occupancy, duplicate notifications and reset with pending
  * work must remain safe. Dense insertion also stresses every list link. */
 for(unsigned n=0;n<ENEMIES;n++){
  unsigned i=(n*37)%ENEMIES;
  g.e[i]=(Enemy){64+i%4,64+i%4,20,0,0,0,0,0,0};
  projectile_grid_mark(i);projectile_grid_mark(i);
 }
 assert(projectile_grid_count==ENEMIES);projectile_grid_prepare();compare_reference();
 for(unsigned i=0;i<ENEMIES;i++)projectile_grid_mark(i);
 assert(projectile_grid_count==ENEMIES);projectile_grid_reset();
 for(unsigned i=0;i<ENEMIES;i++)projectile_grid_mark(i);
 assert(!projectile_grid_count);projectile_grid_prepare();compare_reference();
 /* Arbitrary queue order, duplicates, dead/reused slots, invalid coordinates,
  * and multiple moves before a flush must equal an independent full rebuild. */
 for(unsigned t=0;t<6000;t++){
  memcpy(frozen_heads,enemy_head,sizeof(frozen_heads));memcpy(frozen_next,enemy_next,sizeof(frozen_next));
  for(unsigned n=0;n<17;n++){
   unsigned i=(next_random()>>16)%ENEMIES;
   g.e[i].x=(int)((next_random()>>16)%544)-16;g.e[i].y=(int)((next_random()>>16)%416)-16;
   g.e[i].hp=((next_random()>>16)&3)?20:0;
   projectile_grid_mark(i);projectile_grid_mark(i);
   assert(projectile_grid_count<=ENEMIES);
  }
  assert(!memcmp(frozen_heads,enemy_head,sizeof(frozen_heads)));
  assert(!memcmp(frozen_next,enemy_next,sizeof(frozen_next)));
  projectile_grid_prepare();compare_reference();
 }
 /* Exercise actual movement, kill and spawn hooks, rather than manually
  * marking dirty slots. Bucket membership must remain frozen until prepare. */
 flat();for(unsigned i=0;i<64;i++)g.e[i]=(Enemy){32+(i%8)*48,32+(i/8)*48,8,0,45,0,0,0,0};
 crowd_begin();projectile_grid_prepare();compare_reference();
 for(unsigned t=0;t<600;t++){
  memcpy(frozen_heads,enemy_head,sizeof(frozen_heads));memcpy(frozen_next,enemy_next,sizeof(frozen_next));
  g.tick=t;g.p[0].inv=255;g.p[0].x=160+t%64;g.p[0].y=120+t%80;
  enemy_step();
  if(!(t%11))game_hit_enemy((t/11)%64,8,0,1,-1,8);
  if(!(t%17))spawn();
  assert(!memcmp(frozen_heads,enemy_head,sizeof(frozen_heads)));
  assert(!memcmp(frozen_next,enemy_next,sizeof(frozen_next)));
  projectile_grid_prepare();compare_reference();
 }
 /* Converting a normal actor into a pack changes its centre bucket. */
 flat();g.e[0]=(Enemy){8,184,20,0,45,0,0,0,0};crowd_begin();projectile_grid_prepare();
 memcpy(frozen_heads,enemy_head,sizeof(frozen_heads));memcpy(frozen_next,enemy_next,sizeof(frozen_next));
 assert(pack_spawn(0,4)==4);pack_claim(0);
 assert(!memcmp(frozen_heads,enemy_head,sizeof(frozen_heads)));
 assert(!memcmp(frozen_next,enemy_next,sizeof(frozen_next)));
 projectile_grid_prepare();compare_reference();
 /* A member death splits survivors into reused slots during the bullet phase.
  * The snapshot stays unchanged until the following update, even though the
  * survivors now have different positions, buckets and entity indices. */
 memcpy(frozen_heads,enemy_head,sizeof(frozen_heads));memcpy(frozen_next,enemy_next,sizeof(frozen_next));
 pack_hit_member=3;pack_damage(0,20,0,1,0,8);
 assert(!pack_entities&&game_population()==3);
 assert(!memcmp(frozen_heads,enemy_head,sizeof(frozen_heads)));
 assert(!memcmp(frozen_next,enemy_next,sizeof(frozen_next)));
 projectile_grid_prepare();compare_reference();
 printf("PASS %u projectile-grid reference comparisons; ordered buckets, deferred movement/death/spawn, pack conversion and survivor splitting\n",comparisons);
 return 0;
}
