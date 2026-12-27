#ifdef SNES
#define PACK_RULE __attribute__((noinline))
#else
#define PACK_RULE
#endif
/* Included after the ordinary game rules so both reference C and native
 * dispatch use precisely the same member health, scoring and split rules.
 * These arrays use spare far WRAM on SNES, not the near C/stack region. */
uint8_t pack_entities,pack_motion_mask,pack_hit_member=255,pack_defer_split;
uint16_t population_alive;
uint8_t pack_cursor;
#ifndef SNES
static uint8_t pack_hp[ENEMIES][4],pack_rail[BULLETS][ENEMIES],pack_rail_ready[BULLETS];
static uint16_t pack_stamp[ENEMIES];
#endif
static const int8_t pack_dx[4]={-8,8,-8,8},pack_dy[4]={-8,-8,8,8};
static const uint8_t pack_bits[4]={1,2,4,8};
static uint8_t pack_size(uint8_t mask){return (mask&1)+((mask>>1)&1)+((mask>>2)&1)+((mask>>3)&1);}
#ifdef SNES
static void pack_port(uint16_t address){REG(0x2181)=(uint8_t)address;REG(0x2182)=address>>8;REG(0x2183)=1;}
#endif
static uint8_t pack_hp_get(uint8_t i,uint8_t member){
#ifdef SNES
 pack_port(0x6400+(uint16_t)i*4+member);return REG(0x2180);
#else
 return pack_hp[i][member];
#endif
}
static void pack_hp_set(uint8_t i,uint8_t member,uint8_t hp){
#ifdef SNES
 pack_port(0x6400+(uint16_t)i*4+member);REG(0x2180)=hp;
#else
 pack_hp[i][member]=hp;
#endif
}
static void pack_rail_clear(uint8_t shot){
#ifdef SNES
 pack_port(0x6f60+(uint16_t)shot*2);REG(0x2180)=255;REG(0x2180)=255;
#else
 pack_rail_ready[shot]=0;
#endif
}
static uint8_t pack_rail_test(uint8_t shot,uint8_t i,uint8_t member){uint8_t bits,n;
#ifdef SNES
 uint16_t at=0x6600+(uint16_t)shot*ENEMIES+i;pack_port(0x6f60+(uint16_t)shot*2);if(REG(0x2180)==255){pack_port(0x6600+(uint16_t)shot*ENEMIES);for(n=0;n<ENEMIES;n++)REG(0x2180)=0;pack_port(0x6f60+(uint16_t)shot*2);REG(0x2180)=0;REG(0x2180)=0;}pack_port(at);bits=REG(0x2180);if(bits&pack_bits[member])return 0;pack_port(at);REG(0x2180)=bits|pack_bits[member];
#else
 if(!pack_rail_ready[shot]){for(n=0;n<ENEMIES;n++)pack_rail[shot][n]=0;pack_rail_ready[shot]=1;}
 bits=pack_rail[shot][i];if(bits&pack_bits[member])return 0;pack_rail[shot][i]=bits|pack_bits[member];
#endif
 return 1;
}
static uint8_t pack_contact(uint8_t i,uint8_t target){uint8_t m,mask=ENEMY(i).type>>4;for(m=0;m<4;m++)if((mask&pack_bits[m])&&ab((int)ENEMY(i).x+pack_dx[m]-PLAYER(target).x)<11&&ab((int)ENEMY(i).y+pack_dy[m]-PLAYER(target).y)<10)return 1;return 0;}
static PACK_RULE uint8_t pack_fits(uint8_t i,int x,int y){uint8_t m,mask=ENEMY(i).type>>4;
#ifndef SNES
 if(mask==15)return crowd_fits_pack(i,x,y);
#endif
#ifdef SNES
 if(mask==15){crowd_actor=i;crowd_x=x;crowd_y=y;return native_pack_fits();}
#endif
 for(m=0;m<4;m++)if(mask&pack_bits[m]){
#ifdef SNES
  crowd_actor=i;crowd_x=x+pack_dx[m];crowd_y=y+pack_dy[m];if(!native_crowd_fits_one()){crowd_x=x;crowd_y=y;return 0;}
#else
  if(!crowd_fits_one(i,x+pack_dx[m],y+pack_dy[m]))return 0;
#endif
 }
#ifdef SNES
 crowd_x=x;crowd_y=y;
#endif
 return 1;
}
static PACK_RULE void pack_claim(uint8_t i){
#ifdef SNES
 crowd_actor=i;native_pack_claim();
#else
 Enemy *e=&ENEMY(i);uint16_t x=e->x,y=e->y;uint8_t m,mask=e->type>>4;
 for(m=0;m<4;m++)if(mask&pack_bits[m]){e->x=x+pack_dx[m];e->y=y+pack_dy[m];
  crowd_claim_one(i);
 }e->x=x;e->y=y;
 pack_stamp[i]=g.tick;
#endif
}
static PACK_RULE void pack_release(uint8_t i){
#ifdef SNES
 crowd_actor=i;native_pack_release();
#else
 Enemy *e=&ENEMY(i);uint16_t x=e->x,y=e->y;uint8_t m,mask=e->type>>4;
 for(m=0;m<4;m++)if(mask&pack_bits[m]){e->x=x+pack_dx[m];e->y=y+pack_dy[m];
  crowd_release_one(i);
 }e->x=x;e->y=y;
#endif
}
static PACK_RULE uint8_t pack_terrain(uint8_t mask,int x,int y,uint8_t props){uint8_t m;
#ifndef SNES
 if(mask==15)return pack_terrain_full(x,y,props);
#endif
 for(m=0;m<4;m++)if(mask&pack_bits[m]){
#ifdef SNES
  collision_x=x+pack_dx[m];collision_y=y+pack_dy[m];collision_props=props;if(!native_fits_one())return 0;
#else
  if(!fits_props(x+pack_dx[m],y+pack_dy[m],props))return 0;
#endif
 }return 1;
}
static PACK_RULE uint8_t pack_spawn(uint8_t i,uint8_t amount){Enemy *e=&ENEMY(i);uint16_t x=e->x,y=e->y,ax,ay;uint8_t m,mask;
 if(amount<2||e->type||run_round<12)return 1;if(amount>4)amount=4;mask=(1<<amount)-1;
 ax=x==8?16:x==504?496:256;ay=y==8?16:y==376?368:192;
 for(m=0;m<4;m++)if(mask&pack_bits[m]){int xx=ax+pack_dx[m],yy=ay+pack_dy[m];if(xx>=(int)g.camera_x-16&&xx<(int)g.camera_x+272&&yy>=(int)g.camera_y-16&&yy<(int)g.camera_y+192)return 1;}
 e->type=mask<<4;if(!pack_terrain(mask,ax,ay,1)||!pack_fits(i,ax,ay)){e->type=0;return 1;}
 e->x=ax;e->y=ay;for(m=0;m<4;m++)pack_hp_set(i,m,(mask&pack_bits[m])?e->hp:0);pack_entities++;
#ifdef NATIVE_C
 if(population_valid)population_alive+=amount-1;
 projectile_grid_mark(i);
#endif
 return amount;
}
static PACK_RULE uint8_t pack_point(uint8_t i,int x,int y){uint8_t m,mask=ENEMY(i).type>>4;for(m=0;m<4;m++)if((mask&pack_bits[m])&&ab((int)ENEMY(i).x+pack_dx[m]-x)<7&&ab((int)ENEMY(i).y+pack_dy[m]-y)<8)return m+1;return 0;}
static void pack_commit(uint8_t i,uint16_t oldx,uint16_t oldy,uint16_t x,uint16_t y){ENEMY(i).x=oldx;ENEMY(i).y=oldy;pack_release(i);ENEMY(i).x=x;ENEMY(i).y=y;pack_claim(i);
#ifdef NATIVE_C
 if(((x^oldx)|(y^oldy))&0xffe0u)projectile_grid_mark(i);
#endif
}
static PACK_RULE void pack_move(uint8_t i,uint16_t oldx,uint16_t oldy){Enemy *e=&ENEMY(i);uint16_t x=e->x,y=e->y;if(x==oldx&&y==oldy)return;
 if(!pack_fits(i,x,y)){if(x!=oldx&&y!=oldy&&pack_fits(i,x,oldy))y=oldy;else if(x!=oldx&&y!=oldy&&pack_terrain(e->type>>4,oldx,y,1)&&pack_fits(i,oldx,y))x=oldx;else{x=oldx;y=oldy;}}
 if(x!=oldx||y!=oldy)pack_commit(i,oldx,oldy,x,y);else{e->x=x;e->y=y;}
}
static uint16_t game_population(void){uint8_t i;uint16_t n=0;
#ifdef NATIVE_C
 if(population_valid&&!crowd_stale)return population_alive;
#endif
 for(i=0;i<ENEMIES;i++)if(g.e[i].hp)n+=g.e[i].type>=16?pack_size(g.e[i].type>>4):1;
#ifdef NATIVE_C
 population_alive=n;population_valid=1;
#endif
 return n;
}
/* Dissolve injured packs when slots are available. Each survivor keeps its
 * exact body position and HP; no zombie is duplicated or lost. */
static PACK_RULE void pack_split(uint8_t i,uint8_t force){Enemy base=ENEMY(i);uint8_t mask=base.type>>4,m,j,free=0,first=1,needed=pack_size(mask);if(!needed||(needed==4&&!force))return;
 /* A live rail retains per-member identity until it expires. */
 for(j=0;j<BULLETS;j++)if(BULLET(j).life&&BULLET(j).kind==RAIL)return;
 for(j=0;j<ENEMIES;j++)if(!ENEMY(j).hp)free++;
 /* Do not spend the whole pool dissolving bodies back into single entities.
  * Keep at least half the slots available for incoming formations. */
 if(free+1<needed||ENEMIES-free+needed-1>ENEMIES/2)return;
 pack_release(i);pack_entities--;
 for(m=0;m<4;m++)if(mask&pack_bits[m]){if(first){j=i;first=0;}else for(j=0;j<ENEMIES;j++)if(!ENEMY(j).hp)break;ENEMY(j)=base;ENEMY(j).x=base.x+pack_dx[m];ENEMY(j).y=base.y+pack_dy[m];ENEMY(j).hp=pack_hp_get(i,m);ENEMY(j).type=0;crowd_claim(j);
#ifdef NATIVE_C
  projectile_grid_mark(j);
#endif
#ifdef SNES
  enemy_visual_dirty[j]=1;grid_actor_event=j;native_grid_enqueue();
#endif
 }
}
static PACK_RULE void pack_damage(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power){Enemy *e=&ENEMY(i);uint16_t x=e->x,y=e->y;uint8_t m=pack_hit_member,mask=e->type>>4,hp,oldmask=mask;
 if(m>=4){for(m=0;m<4;m++)if(mask&pack_bits[m])break;}if(m>=4||!(mask&pack_bits[m]))return;
 e->x=x+pack_dx[m];e->y=y+pack_dy[m];e->hp=pack_hp_get(i,m);
#ifdef SNES
 hit_index=i;hit_damage=damage;hit_owner=owner;hit_dx=dx;hit_dy=dy;hit_power=power;native_damage();
#else
 game_hit_enemy_one(i,damage,owner,dx,dy,power);
#endif
 hp=e->hp;pack_hp_set(i,m,hp);e->x=x;e->y=y;if(!hp)mask&=~pack_bits[m];
 if(mask!=oldmask){e->type=oldmask<<4;pack_release(i);}e->type=mask<<4;e->hp=0;
 for(m=0;m<4;m++)if(mask&pack_bits[m]){e->hp=pack_hp_get(i,m);break;}
 if(mask!=oldmask){if(mask)pack_claim(i);else{e->type=0;pack_entities--;}}
 if(mask&&!pack_defer_split)pack_split(i,0);
}
static PACK_RULE void pack_blast(uint8_t i,uint16_t x,uint16_t y,uint8_t radius,uint8_t damage,uint8_t owner){uint8_t m,mask=ENEMY(i).type>>4,prior=pack_defer_split;int xx,yy;pack_defer_split=1;
 for(m=0;m<4;m++)if(mask&pack_bits[m]){xx=(int)ENEMY(i).x+pack_dx[m];yy=(int)ENEMY(i).y+pack_dy[m];if(ab(xx-x)<radius&&ab(yy-y)<radius){pack_hit_member=m;pack_damage(i,damage,owner,sign(xx-x),sign(yy-y),8);}}
 pack_hit_member=255;pack_defer_split=prior;if(!prior&&ENEMY(i).hp&&ENEMY(i).type>=16)pack_split(i,0);
}
static PACK_RULE void pack_settle(void){uint8_t i=pack_cursor;uint16_t last;if(++pack_cursor==ENEMIES)pack_cursor=0;if(!ENEMY(i).hp||ENEMY(i).type<16)return;
 if(ENEMY(i).type!=240){pack_split(i,0);return;}
#ifdef SNES
 pack_port(0xd900+(uint16_t)i*2);last=REG(0x2180);last|=(uint16_t)REG(0x2180)<<8;
#else
 last=pack_stamp[i];
#endif
 if((uint16_t)(g.tick-last)>=60)pack_split(i,1);
}
#ifdef SNES
extern uint16_t collision_open;
uint8_t game_pack_fits_impl(void){return pack_fits(crowd_actor,crowd_x,crowd_y);}
uint8_t game_pack_terrain_impl(void){uint16_t x=collision_x,y=collision_y;uint8_t result=pack_terrain(pack_motion_mask,x,y,collision_props);collision_x=x;collision_y=y;collision_open=0;return result;}
void game_pack_claim_impl(void){pack_claim(crowd_actor);}
void game_pack_release_impl(void){pack_release(crowd_actor);}
void game_pack_commit_impl(void){pack_commit(crowd_actor,crowd_old_x,crowd_old_y,crowd_x,crowd_y);steer_cell=game_cell(crowd_x,crowd_y);}
void game_pack_damage_impl(void){pack_damage(hit_index,hit_damage,hit_owner,hit_dx,hit_dy,hit_power);pack_hit_member=255;}
void game_pack_blast_impl(void){pack_blast(blast_index,blast_x,blast_y,blast_radius,blast_damage,blast_owner);}
void game_pack_rail_clear_impl(void){pack_rail_clear(shot_cursor-1);}
extern uint16_t sim_id,sim_target;
uint8_t game_pack_contact_impl(void){return pack_contact(sim_id,sim_target==(uint16_t)&PLAYER(1));}
extern uint16_t bp_id,bp_enemy;
uint8_t game_pack_rail_test_impl(void){uint8_t hit=pack_rail_test(bp_id,bp_enemy,pack_hit_member);if(!hit)pack_hit_member=255;return hit;}
#endif
