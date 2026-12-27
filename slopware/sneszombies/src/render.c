#include "game.h"
#include "packs.h"
#include "snes.h"
#include "cold.h"
#include <string.h>
#include <stddef.h>
#include "../assets/hud.h"

#define CLUSTERS 8
typedef struct {uint16_t x,y;uint8_t member[8],count,valid;} Cluster;
_Static_assert(sizeof(Cluster)==14,"native cluster layout");
_Static_assert(ENEMIES+BULLETS+2+6<=128,"complete gameplay sprite pool must fit OAM");
Cluster clusters[CLUSTERS];
uint16_t cluster_cache_x[64],cluster_cache_y[64],cluster_cache_target[8];
uint8_t cluster_cache_phase[8],cluster_dirty[8],cluster_phase_valid[8],cluster_refresh_slot;
uint8_t used[ENEMIES],sprites;
uint8_t cluster_next[ENEMIES];
uint8_t enemy_visual_dirty[ENEMIES];
static uint8_t last_scene=255,last_row=255,last_map=255,last_preview=255;
uint8_t cluster_cursor;
uint8_t render_alive;
uint8_t ui_full,render_row[32];
uint16_t render_grouped,render_clusters,row_at,row_pal;
uint8_t hud_status[4];
const uint16_t hud_gauge_word=HUD_GAUGE_BASE|0x3400;
_Static_assert(offsetof(Game,p)==1668&&sizeof(Player)==36&&offsetof(Game,settings)==3252&&offsetof(Game,upgrade_cursor)==3575&&offsetof(Game,notice_type)==3578,"native HUD snapshot requires the declared Game layout");

void ui_text(uint8_t x,uint8_t y,const char *s,uint8_t pal){
 ui_address=0x1000+y*64+x*2;ui_source=(uint16_t)s;ui_attribute=((uint16_t)pal<<10)|0x2000;ui_count=32-x;native_ui_text();
}
void ui_number(uint8_t x,uint8_t y,uint16_t v,uint8_t digits,uint8_t pal){static const uint16_t powers[5]={10000,1000,100,10,1};char buf[6];uint8_t n;if(digits<5&&v>=powers[4-digits])v=powers[4-digits]-1;buf[digits]=0;for(n=0;n<digits;n++){uint16_t power=powers[5-digits+n];buf[n]='0';while(v>=power){v-=power;buf[n]++;}}ui_text(x,y,buf,pal);}
void ui_score(uint8_t x,uint8_t y,uint32_t v){
 static const uint32_t powers[7]={1000000,100000,10000,1000,100,10,1};char buf[8];uint8_t i;if(v>9999999)v=9999999;
 for(i=0;i<7;i++){buf[i]='0';while(v>=powers[i]){v-=powers[i];buf[i]++;}}buf[7]=0;ui_text(x,y,buf,5);
}
void ui_panel(uint8_t x,uint8_t y,uint8_t w,uint8_t h){uint8_t b;ui_attribute=127|(4<<10)|0x2000;if(!x&&w==32){ui_address=0x1000+y*64;ui_count=(uint16_t)w*h;native_ui_fill();return;}for(b=y;b<y+h;b++){ui_address=0x1000+b*64+x*2;ui_count=w;native_ui_fill();}}
void ui_large(uint8_t x,uint8_t y,const char *s,uint8_t pal){
 uint16_t tile;while(*s){if(*s>='A'&&*s<='Z'){tile=128+(*s-'A')*4;wram_at(0x1000+y*64+x*2);wram_word(tile|(pal<<10)|0x2000);wram_word((tile+1)|(pal<<10)|0x2000);wram_at(0x1000+(y+1)*64+x*2);wram_word((tile+2)|(pal<<10)|0x2000);wram_word((tile+3)|(pal<<10)|0x2000);}x+=2;s++;}
}
#define text ui_text
#define number ui_number
#define panel ui_panel
#define large ui_large
static uint8_t object(int x,int y,uint16_t tile,uint8_t pal,uint8_t big){
 uint16_t at;int left=x-(big?0:8),top=y-(big?0:8),bottom=top+(big?31:15);uint8_t high;
 if(sprites>=128||left<=-32||left>=256||top<=0||top>=208)return 0;
 if(bottom>223)bottom=223;budget_top=top>>3;budget_bottom=(bottom>>3)+1;budget_cost=big?4:2;if(!sprite_budget())return 0;
 at=sprites*4;oam[at]=(uint8_t)left;oam[at+1]=(uint8_t)top;oam[at+2]=(uint8_t)tile;oam[at+3]=0x30|(pal<<1)|((tile>>8)&1);
 high=((uint16_t)left&256)?1:0;if(big)high|=2;oam[512+sprites/4]|=high<<((sprites%4)*2);sprites++;return 1;
}
static void world(void){
 uint8_t first=g.scene==TITLE?0:g.camera_y>>4;
 row_pal=(uint16_t)((g.map&3)+4)<<10;
 if(room_preview){native_room_preview();bg_rows=65535;}else{world_first=first;world_force=last_map!=g.map||last_row==255||last_preview!=room_preview;native_world();}
 bg_dirty=bg_rows!=0;g.dirty=0;last_row=first;last_map=g.map;last_preview=room_preview;
}
static void character_preview(uint8_t player,uint8_t row){
 uint8_t y;for(y=row;y<row+2;y++){wram_at(0x1000+(uint16_t)y*64+26*2);wram_word(0);wram_word(0);}
 object(216,row*8+8,32+((g.tick>>4)&1)*2,character_palettes[g.settings.skin[player]],0);
}
void ui_icon(uint8_t x,uint8_t y,uint8_t icon,uint8_t pal){
 uint16_t tile=HUD_ICON_BASE+(uint16_t)icon*4,attr=((uint16_t)pal<<10)|0x2000;
 wram_at(0x1000+y*64+x*2);wram_word(tile|attr);wram_word((tile+1)|attr);wram_at(0x1000+(y+1)*64+x*2);wram_word((tile+2)|attr);wram_word((tile+3)|attr);
}
static void gauge(uint8_t x,uint8_t y,uint8_t cells,uint8_t value,uint8_t pal){
 uint8_t i,fill;wram_at(0x1000+y*64+x*2);for(i=0;i<cells;i++){fill=value>4?4:value;wram_word((HUD_GAUGE_BASE+fill)|((uint16_t)pal<<10)|0x2000);value-=fill;}
}
static void health_bar(uint8_t i){
 uint8_t x=i*8+4,row,col,empty,damage=32-((uint16_t)g.p[i].hp*32+99)/100;
 for(row=0;row<2;row++){
  wram_at(0x1000+(uint16_t)row*64+x*2);
  for(col=0;col<4;col++){
   empty=damage>4?4:damage;damage-=empty;
   /* Mirror partial ticks so damage also moves left to right within a tick. */
   wram_word((HUD_GAUGE_BASE+4-empty)|0x7c00);
  }
 }
}

static const char *upgrade_short(void){
 switch(upgrade_rules[g.last_upgrade].flag){case F_UNLOCK:return "UNLOCK";case F_FAST:return "FAST";case F_RAPID:return "RAPID";case F_DOUBLE_DAMAGE:return "DMG X2";case F_QUAD_DAMAGE:return "DMG X4";case F_DOUBLE_AMMO:return "AMMO X2";case F_QUAD_AMMO:return "AMMO X4";case F_LONG:return "RANGE +";case F_INFINITE:return "NO LIMIT";case F_WIDE:case F_WIDER:return "SPREAD +";case F_BIG:case F_BIGGER:return "BLAST +";default:return "CLUSTER";}
}
static void weapon_hud(uint8_t i){
 Player *p=&g.p[i];uint8_t x=i*16,pal=i?5:6;char prompt[]="REVIVE A";
 ui_icon(x,26,p->weapon,pal);text(x+2,26,weapon_names[p->weapon],pal);ui_icon(x+10,26,ICON_AMMO,4);
 if(!p->weapon)ui_icon(x+12,26,ICON_INFINITY,4);else number(x+12,26,p->ammo[p->weapon],3,4);
 if(g.mode==VERSUS){text(x+2,27,"F",pal);number(x+3,27,p->frags,2,pal);text(x+5,27,"/",4);number(x+6,27,match_targets[g.settings.target],2,4);}
 else if(g.notice_timer&&g.notice_type==1)text(x+2,27,upgrade_short(),5);
 else if(g.notice_timer&&g.notice_type>=2)text(x+2,27,g.notice_type==2?"EMPTY":"AMMO +",5);
 else if(g.intermission)text(x+2,27,g.wave?"REARM":"READY",5);
 else if(g.mode==COOP&&!g.p[i^1].hp){prompt[7]="YBAX"[g.settings.bindings[i][2]];text(x+2,27,prompt,5);}
 else if(g.upgrade_cursor<UPGRADE_COUNT){text(x+2,27,"NEXT",4);number(x+7,27,upgrade_rules[g.upgrade_cursor].multiplier,3,5);}else text(x+2,27,"MAX",5);
}
static void hud(void){
 uint8_t i;hud_upload=1;panel(0,0,32,4);panel(0,26,32,2);
 for(i=0;i<2;i++)if(!i||g.mode!=SOLO){uint8_t x=i*8;ui_icon(x,0,i?ICON_PLAYER2:ICON_PLAYER1,i?5:6);ui_icon(x+2,0,ICON_HEALTH,7);health_bar(i);}
 ui_icon(16,0,ICON_SCORE,5);native_hud_score();ui_icon(27,0,ICON_WAVE,5);number(29,0,g.wave,2,5);
 ui_icon(0,2,g.mode==VERSUS?ICON_TARGET:ICON_COMBO,5);number(2,2,g.mode==VERSUS?match_targets[g.settings.target]:g.combo,3,5);
 if(g.mode!=VERSUS)gauge(6,2,14,(uint16_t)hud_status[0]*14/5,5);
 text(6,3,map_names[g.map],4);ui_icon(21,2,ICON_FRAGS,g.mode==VERSUS?6:5);number(23,2,g.mode==VERSUS?g.p[0].frags:g.multikill,2,5);
 ui_icon(26,2,g.mode==VERSUS?ICON_FRAGS:ICON_ENEMIES,g.mode==VERSUS?5:4);number(28,2,g.mode==VERSUS?g.p[1].frags:population_alive+g.remaining,3,5);
 weapon_hud(0);if(g.mode!=SOLO)weapon_hud(1);else if(g.notice_timer&&g.notice_type==1){ui_icon(17,26,upgrade_rules[g.last_upgrade].weapon,5);text(19,26,weapon_names[upgrade_rules[g.last_upgrade].weapon],5);text(19,27,upgrade_short(),4);}else{ui_icon(17,26,ICON_NEXT,5);if(g.upgrade_cursor<UPGRADE_COUNT){ui_icon(20,26,upgrade_rules[g.upgrade_cursor].weapon,4);number(23,26,upgrade_rules[g.upgrade_cursor].multiplier,3,5);text(23,27,"TO UNLOCK",4);}else text(20,26,"MAX ARSENAL",5);}
}
static void hud_stats(void){
 hud_upload=1;
 if(g.mode!=VERSUS){native_hud_stats();native_hud_bar();return;}
 number(2,2,g.mode==VERSUS?match_targets[g.settings.target]:g.combo,3,5);
 if(g.mode!=VERSUS)native_hud_bar();
 number(23,2,g.mode==VERSUS?g.p[0].frags:g.multikill,2,5);
 number(28,2,g.mode==VERSUS?g.p[1].frags:population_alive+g.remaining,3,5);
 if(g.mode==VERSUS){number(3,27,g.p[0].frags,2,6);number(19,27,g.p[1].frags,2,5);}
}
static void hud_health(void){
 uint8_t i;hud_upload=1;
 for(i=0;i<2;i++)if(!i||g.mode!=SOLO)health_bar(i);
}
static void horde(void){
 perf_stage=4;

 render_grouped=render_clusters=0;
 /* Pack drawing already submitted every live entity in this case. */
 if(pack_entities&&pack_entities==render_alive){native_cluster_reset();return;}
 /* Small crowds fit the native batch; reserve composition work for hordes. */
 if(render_alive<40){native_cluster_reset();if(!render_alive)return;goto individuals;}
 native_cluster_prepare();
 native_cluster_build();
 /* Refresh one texture per tick; other dirty groups draw individually. */
 perf_stage=5;if(g.scene==PLAY)native_cluster_budget();
 perf_stage=6;native_cluster_draw();
individuals:
 native_enemy_batch();
}
void render(void){
 perf_stage=1;
 uint8_t transition=last_scene!=g.scene;
 room_preview=g.scene==TITLE||g.scene==ROOMS||(g.scene>=OPTIONS&&g.return_scene==TITLE);
 menu_blend=g.scene!=PLAY&&g.scene!=OVER;
 if(room_preview)g.camera_x=g.camera_y=0;
 if(transition){g.dirty=1;last_scene=g.scene;if(g.scene==TITLE||g.tick<3){memset(clusters,0,sizeof(clusters));cluster_cursor=0;}}
 ui_full=g.scene!=PLAY||transition;if(ui_full)ui_clear();oam_hide();sprites=0;render_alive=native_enemy_count();
 if(g.dirty||last_row!=(g.camera_y>>4)||last_preview!=room_preview){perf_stage=2;world();}if(g.scene==TITLE||g.scene>=OPTIONS){game_render_menu();if(g.scene==TITLE){character_preview(0,13);character_preview(1,15);}return;}perf_stage=3;
 hud_status[0]=game_combo_duration(g.combo);native_combo_bar();hud_status[1]=g.notice_timer!=0;hud_status[2]=g.intermission!=0;hud_status[3]=render_alive;
 {uint8_t changes=native_hud_changed();if(ui_full||(changes&1))hud();else{
  if(changes&2)native_hud_ammo();if(changes&4)hud_stats();if(changes&8)hud_health();if(changes&16){hud_upload=1;native_hud_score();}
 }}
 native_misc();
 native_pack_draw();
 horde();
 if(g.scene==PAUSE)game_render_menu();
 if(g.scene==OVER){panel(3,7,26,14);large(8,9,"GAMEOVER",7);if(g.mode==VERSUS){text(8,13,"WINNER: PLAYER",4);number(23,13,g.winner,1,5);}else{text(8,13,"ZOMBIES",4);number(20,13,g.kills,4,5);text(8,15,"BEST COMBO",4);number(21,15,g.peak,3,5);}text(7,18,"START: TITLE",6);}
}

/* Intact packs use the native single-sprite path. Injured formations retain
 * only their surviving bodies until a free entity slot permits splitting. */
extern uint16_t pack_draw_index,render_pack_members;
extern uint8_t pack_extra_oam;
void game_draw_partial_pack_impl(void){
 Enemy *e=&g.e[pack_draw_index];uint8_t m,k,first=1,mask=e->type>>4,pal=e->flash?4:2;
 uint16_t target=g.p[0].hp?g.p[0].x:g.p[1].x;
 for(k=0;k<4;k++){m=(k+(g.tick>>1))&3;if((mask&(1<<m))&&(first||pack_extra_oam)){
  uint8_t frame=(e->x<target?20:28)+((enemy_anim+pack_draw_index+m)&1);
  uint16_t tile=(frame/8)*32+(frame%8)*2;
  if(object((int)e->x+(m&1?8:-8)-g.camera_x,(int)e->y+(m&2?8:-8)-g.camera_y+32,tile,pal,0)){if(!first)pack_extra_oam--;first=0;render_pack_members++;}
 }}
}
