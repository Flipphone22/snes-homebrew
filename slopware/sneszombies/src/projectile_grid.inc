/* Native C projectile snapshot. Changes are queued until the next bullet phase;
 * ordered insertion preserves the reference rebuild's descending slot order. */
static uint8_t projectile_grid_invalid=1;
static uint8_t projectile_grid_bucket[ENEMIES],projectile_grid_prev[ENEMIES];
static uint8_t projectile_grid_dirty[ENEMIES],projectile_grid_queue[ENEMIES];
static uint16_t projectile_grid_count;

static void projectile_grid_reset(void){projectile_grid_invalid=1;projectile_grid_count=0;}
static void projectile_grid_mark(uint8_t i){
 if(projectile_grid_invalid||projectile_grid_dirty[i])return;
 projectile_grid_dirty[i]=1;projectile_grid_queue[projectile_grid_count++]=i;
}
static void projectile_grid_remove(uint8_t i,uint8_t c){
 uint8_t before=projectile_grid_prev[i],after=enemy_next[i];
 if(before==255)enemy_head[c]=after;else enemy_next[before]=after;
 if(after!=255)projectile_grid_prev[after]=before;
 projectile_grid_bucket[i]=projectile_grid_prev[i]=enemy_next[i]=255;
}
static void projectile_grid_insert(uint8_t i,uint8_t c){
 uint8_t before=255,after=enemy_head[c];
 while(after!=255&&after>i){before=after;after=enemy_next[after];}
 projectile_grid_prev[i]=before;enemy_next[i]=after;
 if(after!=255)projectile_grid_prev[after]=i;
 if(before==255)enemy_head[c]=i;else enemy_next[before]=i;
 projectile_grid_bucket[i]=c;
}
static void projectile_grid_prepare(void){
 uint16_t c,n;uint8_t i,old,next;
 if(crowd_stale)projectile_grid_invalid=1;
 if(projectile_grid_invalid){
  memset(enemy_head,255,sizeof(enemy_head));
  for(i=0;i<ENEMIES;i++){
   projectile_grid_dirty[i]=0;projectile_grid_prev[i]=projectile_grid_bucket[i]=enemy_next[i]=255;
   if(g.e[i].hp){
    c=(g.e[i].y>>5)*16+(g.e[i].x>>5);
    if(c<192){
     next=enemy_head[c];enemy_next[i]=next;
     if(next!=255)projectile_grid_prev[next]=i;
     enemy_head[c]=i;projectile_grid_bucket[i]=c;
    }
   }
  }
  projectile_grid_count=0;projectile_grid_invalid=0;return;
 }
 for(n=0;n<projectile_grid_count;n++){
  Enemy *e;
  i=projectile_grid_queue[n];projectile_grid_dirty[i]=0;
  e=&ENEMY(i);old=projectile_grid_bucket[i];next=255;
  if(e->hp){c=(e->y>>5)*16+(e->x>>5);if(c<192)next=c;}
  if(old==next)continue;
  if(old!=255)projectile_grid_remove(i,old);
  if(next!=255)projectile_grid_insert(i,next);
 }
 projectile_grid_count=0;
}
