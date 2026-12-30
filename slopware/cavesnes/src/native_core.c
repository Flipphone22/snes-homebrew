/* Exact offline boss composites on logical BG2 (physical BG1).
 * Stage uses physical BG2: its high tiles remain above actors and its low
 * tiles below the boss. Cache updates never overwrite the visible map's pins.
 * The console font area is borrowed only while its plane is hidden; restore
 * completes before logical game execution resumes after the boss disappears. */
#ifdef CS_NATIVE65816
#include "common.h"
#include "native_core.h"
#include "native_core_data.h"
#include "native_modal_work.h"
#include "native_sprite_scene.h"
#include "native_sprite_direct.h"
#include "native_sprite_data.h"
#include "native_background.h"
#include "native_inventory.h"
#include "native_map.h"
#include "native_dialogue.h"
#include "native_fade.h"
#include "snes_video.h"
#include "snes_regs_xc.h"
#include "entity.h"
#include "npc.h"
#include "camera.h"
#include "stage.h"
#include "tsc.h"
#include "vdp.h"
#include "sfx_cache.h"
#include <string.h>
#define cache (cs_modal_work.core)
extern uint16_t map_buffer_bg2[1024],bg_gfx_addr[4];
extern uint8_t cs_water_rows_valid; /* src/native_water.h */
extern uint8_t bg_enabled_state;
uint8_t cs_core_mode,cs_core_visible,cs_core_font_borrowed;
uint8_t cs_core_scene_active,cs_core_upload_pending;
#define next_active cs_core_scene_active
uint8_t cs_core_last_error;
uint16_t cs_core_commits,cs_core_fallbacks,cs_core_cache_failures,cs_core_waits;
uint16_t cs_core_visible_pose;
uint16_t cs_core_map_word;
uint8_t cs_core_visible_variant;
uint8_t cs_core_visible_tint;
int16_t cs_core_visible_x,cs_core_visible_y;
static uint8_t gpu[64],tables[2][16],table_front;
static uint8_t candidate,attempted,collect,next_variant,next_tint,layout_seen,map_ready,map_staged,chunk_ready,cache_invalid;
static uint16_t next_pose,seen,expected,chunk_slot,chunk_count,restore_at;
static int16_t next_x,next_y;
static void window_table(uint8_t *p,int16_t x,int16_t y);
static uint16_t next_map(void){return cs_core_map_word==CS_VRAM_BACK_MAP_WORD?CS_VRAM_CORE_MAP_B_WORD:CS_VRAM_BACK_MAP_WORD;}
static uint8_t bit(const uint8_t *p,uint16_t n){return (p[n>>3]>>(n&7))&1;}
static void pin(uint8_t *p,uint16_t n){p[n>>3]|=(uint8_t)(1u<<(n&7));}
static uint8_t visible(int16_t x,int16_t y,uint8_t w,uint8_t h){return x<256&&y<224&&x>-(int16_t)w&&y>-(int16_t)h;}
static uint8_t core_sprite(uint16_t s){return s==CS_SPR_UCoreFront||s==CS_SPR_UCoreBack||s==CS_SPR_UCoreFrontHurt||s==CS_SPR_UCoreBackHurt||s==CS_SPR_MUCoreFront||s==CS_SPR_MUCoreBack||s==CS_SPR_MUCoreBottom;}
static void rect(uint8_t role,int16_t *x,int16_t *y,uint8_t *w,uint8_t *h,uint16_t *sprite,uint16_t *frame){
 const CSCorePose *p=&cs_core_poses[next_pose];
 if(role<2){*x=next_x+(role?64:0);*y=next_y+48;*w=role?80:64;*h=96;*sprite=role?CS_SPR_UCoreBack:CS_SPR_UCoreFront;*frame=cs_native_sprites[*sprite].first+(role?0:(next_variant&1));}
 else{
  uint8_t n=(role-2)/3,part=(role-2)%3;
  *x=next_x+p->xy[n*2]+(part==0?48:part==1?80:56);*y=next_y+p->xy[n*2+1]+(part==2?112:80);
  *w=part==1?24:32;*h=part==2?8:32;
  *sprite=part==0?CS_SPR_MUCoreFront:part==1?CS_SPR_MUCoreBack:CS_SPR_MUCoreBottom;
  *frame=cs_native_sprites[*sprite].first+(part==0?((next_variant&2)?2:3):1);
 }
}
static void global_map(void){
 const CSCorePose *p=&cs_core_poses[next_pose];uint16_t y;
 memset(map_buffer_bg2,0,2048);cs_water_rows_valid=0;
 for(y=0;y<26;y++){
  uint16_t row=cs_core_map_row(p->rows[next_variant]+y);
  cs_core_decode_row(row,map_buffer_bg2+y*32);
 }
}
static uint8_t prepare_cache(void){
 if(cache_invalid){
  uint16_t y,x,decoded[20];
  cs_core_cache_reset(&cache);
  /* Modal close read back the displayed physical map while forced blank.
     Recover its keys before replacing that shadow with the next pose. */
  if(cs_core_visible){
   const CSCorePose *old=&cs_core_poses[cs_core_visible_pose];
   for(y=0;y<26;y++){
    uint16_t row=cs_core_map_row(old->rows[cs_core_visible_variant]+y);
    cs_core_decode_row(row,decoded);
    for(x=0;x<20;x++){
     uint16_t slot=map_buffer_bg2[y*32+x]&1023u;
     if(slot&&cache.key[slot]==CS_CORE_NONE)cs_core_cache_seed(&cache,slot,decoded[x]&16383u);
    }
   }
  }
  cache_invalid=0;
 }
 global_map();map_ready=map_staged=chunk_ready=cs_core_upload_pending=cs_native_sprite_platform_ready=0;
 if(!cs_core_cache_plan(&cache,gpu,map_buffer_bg2)){++cs_core_cache_failures;return 0;}
 return 1;
}
uint8_t cs_core_plan_begin(void){
 Entity *e,*front=NULL,*back=NULL,*rot=NULL;uint8_t count=0,rotation_frame=255,phase,fx,fy,i;
 attempted=candidate=collect=next_active=layout_seen=0;seen=expected=0;
 cs_native_sprite_platform_ready=1;
 if(!cs_core_mode||cs_map_active||cs_inventory_active||cs_dialog_active||cs_dialog_visible||cs_fade_mode||cs_fade_held||!bossEntity||bossEntity->type!=360+BOSS_UNDEADCORE)return 0;
 for(e=entityList;e;e=e->next){
  if(e->type==OBJ_UDCORE_FRONT)front=e;
  if(e->type==OBJ_UDCORE_BACK)back=e;
  if(e->type==OBJ_UDMINI_ROTATOR){if(e->frame!=2&&e->frame!=3)return 0;if(count&&rotation_frame!=e->frame)return 0;rotation_frame=e->frame;++count;if(e->hit_box.top==0&&!rot)rot=e;}
 }
 if(!front||!back||front->frame>1||!rot||count!=4)return 0;
 if(((front->sprite[0].attr>>13)&3)!=((back->sprite[0].attr>>13)&3))return 0;
 next_tint=((front->sprite[0].attr>>13)&3)==PAL3;
 phase=rot->jump_time>>1;fx=(uint8_t)((bossEntity->x>>4)&31);fy=(uint8_t)((bossEntity->y>>4)&31);
 next_pose=cs_core_phase_base[phase]+(uint16_t)cs_core_xclass[(uint16_t)phase*32+fx]*cs_core_ycount[phase]+cs_core_yclass[(uint16_t)phase*32+fy];
 next_variant=front->frame+(rotation_frame==2?2:0);next_x=(int16_t)(bossEntity->x>>CSF)-camera.x_shifted-64;next_y=(int16_t)(bossEntity->y>>CSF)-camera.y_shifted-96;
 for(i=0;i<14;i++){
  int16_t x,y;uint8_t w,h;uint16_t s,f;rect(i,&x,&y,&w,&h,&s,&f);
  if(visible(x,y,w,h))expected|=(uint16_t)1u<<i;
 }
 attempted=candidate=1;cs_core_last_error=0;return 1;
}
uint8_t cs_core_plan_job(uint16_t s,uint16_t f,int16_t x,int16_t y,uint8_t flip,uint8_t w,uint8_t h,uint8_t priority){
 uint8_t i;
 if(!candidate)return 0;
 if(s==CS_SPR_UCoreFrontHurt||s==CS_SPR_UCoreBackHurt){
  uint16_t base=s==CS_SPR_UCoreFrontHurt?CS_SPR_UCoreFront:CS_SPR_UCoreBack;
  if(!next_tint){candidate=0;cs_core_last_error=5;return 0;}
  f=cs_native_sprites[base].first+(f-cs_native_sprites[s].first);s=base;
 }else if(next_tint&&(s==CS_SPR_UCoreFront||s==CS_SPR_UCoreBack)){candidate=0;cs_core_last_error=5;return 0;}
 if(core_sprite(s)){
  for(i=0;i<14;i++){
   int16_t xx,yy;uint8_t ww,hh;uint16_t ss,ff;rect(i,&xx,&yy,&ww,&hh,&ss,&ff);
   if(s==ss&&f==ff&&x==xx&&y==yy&&w==ww&&h==hh&&!(flip&3)&&priority==2&&!(seen&((uint16_t)1u<<i))){seen|=(uint16_t)1u<<i;layout_seen=1;return 1;}
  }
  /* Rideable minicores share these sheets with the four orbiters. Only
     exact role matches belong to the composite; retain other jobs as OBJ.
     Missing/misaligned orbiters still fail the complete expected-role mask. */
  if(s==CS_SPR_UCoreFront||s==CS_SPR_UCoreBack){candidate=0;cs_core_last_error=1;return 0;}
 }
 /* The retained face never overlaps front rotators (generator proof).
    Refuse to change layering if another lower OAM actor overlaps the boss. */
 if(priority==2&&layout_seen&&s!=CS_SPR_UCoreMouth&&x<next_x+160&&x+w>next_x&&y<next_y+208&&y+h>next_y){candidate=0;cs_core_last_error=2;}
 return 0;
}
void cs_core_plan_finish(void){
 if(candidate&&seen==expected&&prepare_cache()){collect=next_active=1;return;}
 if(attempted){++cs_core_fallbacks;if(!cs_core_last_error)cs_core_last_error=seen!=expected?3:4;}
 collect=next_active=0;map_ready=map_staged=chunk_ready=0;cs_core_upload_pending=restore_at!=0;cs_native_sprite_platform_ready=1;
}
uint8_t cs_core_skip(uint8_t flags){return collect&&(flags&0x10u);}
void cs_core_service(void){
 uint16_t at,n,i;
 if(!cs_core_mode||cs_map_active||!next_active||chunk_ready||map_ready)return;
 if(cache_invalid&&!prepare_cache()){next_active=collect=0;cs_native_sprite_platform_ready=1;return;}
 for(at=0;at<CS_CORE_CACHE_SLOTS&&!bit(cache.dirty,at);at++);
 if(at<CS_CORE_CACHE_SLOTS){
  for(n=0;n<64&&at+n<CS_CORE_CACHE_SLOTS&&bit(cache.dirty,at+n);n++);
  memset(map_buffer_bg2,0,(uint16_t)(n*32));
  for(i=0;i<n;i++){
   memcpy((uint8_t*)map_buffer_bg2+i*32,cs_core_pixels+((uint32_t)cache.key[at+i]<<5),32);
   if(!(i&7))cs_sfx_poll();
  }
  chunk_slot=at;chunk_count=n;chunk_ready=cs_core_upload_pending=1;return;
 }
 global_map();
 for(i=0;i<1024;i++){
  uint16_t word=map_buffer_bg2[i],slot;
  if(!word){map_buffer_bg2[i]=CS_BACK_PALETTE<<10;continue;}
  slot=cs_core_cache_find(&cache,word&16383u);
  if(slot==CS_CORE_NONE){++cs_core_cache_failures;next_active=collect=0;cs_native_sprite_platform_ready=1;return;}
  map_buffer_bg2[i]=(word&0xc000u)|(CS_BACK_PALETTE<<10)|slot;
 }
 window_table(tables[table_front^1],next_x,next_y);map_ready=cs_core_upload_pending=1;
}
uint8_t cs_core_ready(void){return !next_active||map_staged;}
/* Tile/map DMAs are already staged. The existing eight-line setup guard
   covers register writes; account for the small additional handoff here. */
uint16_t cs_core_atomic_bytes(void){return cs_core_mode?64u:0;}
uint8_t cs_core_screen_layers(uint8_t layers){
 if(cs_core_mode&&!cs_core_visible)layers&=(uint8_t)~2u;
 if(cs_core_font_borrowed&&bg_gfx_addr[2]==CS_VRAM_FONT_BASE_WORD)layers&=(uint8_t)~4u;
 return layers;
}
void cs_core_upload(void){
 uint16_t i;
 if(!cs_core_mode)return;
 if(restore_at){
  if(!snes_video_can_upload(1024+256))return;
  if(restore_at==1){dmaCopyVram(cs_console_font2,CS_VRAM_FONT_WORD,1024);restore_at=1025;}
  else if(restore_at==1025){dmaCopyVram(cs_console_font2+1024,CS_VRAM_FONT_WORD+512,512);restore_at=1537;}
  else{dmaCopyVram(cs_fade_tiles,CS_VRAM_FADE_CONSOLE_WORD,1024);restore_at=0;cs_core_font_borrowed=cs_core_upload_pending=0;cache_invalid=1;bgSetMainScreen(bg_enabled_state);}
  return;
 }
 if(next_active&&map_ready&&!map_staged){
  if(!snes_video_can_upload(2048+256))return;
  if(!cs_core_font_borrowed){cs_core_font_borrowed=1;bgSetMainScreen(bg_enabled_state);}
  dmaCopyVram(map_buffer_bg2,next_map(),2048);map_staged=cs_native_sprite_platform_ready=1;cs_core_upload_pending=0;return;
 }
 if(!chunk_ready||!snes_video_can_upload(chunk_count*32+256))return;
 if(chunk_slot+chunk_count>384&&!cs_core_font_borrowed){cs_core_font_borrowed=1;bgSetMainScreen(bg_enabled_state);}
 dmaCopyVram(map_buffer_bg2,CS_VRAM_BACK_WORD+chunk_slot*16,chunk_count*32);
 for(i=chunk_slot;i<chunk_slot+chunk_count;i++)cache.dirty[i>>3]&=(uint8_t)~(1u<<(i&7));
 chunk_ready=cs_core_upload_pending=0;
}
static uint8_t segment(uint8_t *p,uint8_t at,uint16_t lines,uint8_t l,uint8_t r){
 while(lines){uint8_t n=lines>127?127:(uint8_t)lines;p[at++]=n;p[at++]=l;p[at++]=r;lines-=n;}return at;
}
static void window_table(uint8_t *p,int16_t x,int16_t y){
 uint8_t at=0;int16_t top,bottom,left,right;
 if(x<=-160||x>=256||y<=-208||y>=224){at=segment(p,at,224,1,0);p[at]=0;return;}
 top=y<0?0:y;bottom=y+208>224?224:y+208;left=x<0?0:x;right=x+159>255?255:x+159;
 at=segment(p,at,(uint16_t)top,1,0);at=segment(p,at,(uint16_t)(bottom-top),(uint8_t)left,(uint8_t)right);at=segment(p,at,(uint16_t)(224-bottom),1,0);p[at]=0;
}
static void window_restore(void){
 uint32_t address=(uint32_t)(uintptr_t)tables[table_front];
 cs_hdma_switch(CS_CORE_HDMA_MASK,0);
 if(cs_inventory_active){REG_W12SEL=0x22;REG_TMW=cs_inventory_presented?3:0;return;}
 if(cs_core_visible){
  REG_DMAP3=1;REG_BBAD3=0x26;REG_A1T3=(uint16_t)address;REG_A1B3=(uint8_t)(address>>16);
  REG_W12SEL=3;REG_TMW=1;cs_hdma_switch(0,CS_CORE_HDMA_MASK);
 }else{REG_W12SEL=0x22;REG_TMW=0;}
}
void cs_core_commit(void){
 if(!cs_core_mode)return;
 if(!next_active&&!cs_core_visible){cs_scroll_commit();return;}
 if(next_active){
  if(!cs_core_visible||cs_core_visible_tint!=next_tint)LoadCGRam((const unsigned char*)(next_tint?cs_core_hurt_palette:cs_core_palette),CS_BACK_PALETTE*32,32);
  cs_core_map_word=next_map();bgSetMapPtr(1,cs_core_map_word,0);
  cs_core_visible_pose=next_pose;cs_core_visible_variant=next_variant;cs_core_visible_tint=next_tint;cs_core_visible_x=next_x;cs_core_visible_y=next_y;
  cs_core_visible=1;table_front^=1;
  memcpy(gpu,cache.plan,64);bgSetScroll(1,(uint16_t)-next_x,(uint16_t)-next_y);
 }else{
  cs_core_visible=0;memset(gpu,0,64);gpu[0]=1;
  if(cs_core_font_borrowed&&!restore_at){restore_at=1;cs_core_upload_pending=1;}
 }
 window_restore();cs_scroll_commit();bgSetMainScreen(bg_enabled_state);++cs_core_commits;
}
uint8_t cs_core_waiting(void){return restore_at||((next_active||cs_core_visible)&&cs_native_sprite_phase==CS_SCENE_PENDING);}
void cs_core_scratch_invalidated(void){if(cs_core_mode){cache_invalid=1;chunk_ready=map_ready=map_staged=cs_core_upload_pending=0;cs_native_sprite_platform_ready=!next_active;}}
void cs_core_restore_window(void){
 if(cs_core_mode){
  if(cache_invalid&&cs_core_visible){
   uint16_t i;REG_VMAIN=0x80;REG_VMADD=cs_core_map_word;(void)REG_VMDATAREAD;
   for(i=0;i<1024;i++)map_buffer_bg2[i]=REG_VMDATAREAD;
  }
  window_restore();bgSetMainScreen(bg_enabled_state);
 }
}
uint8_t cs_core_stage_end(void){
 uint8_t old=cs_core_mode;
 if(!old)return 0;
 if(cs_core_font_borrowed){cs_console_restore_font();dmaCopyVram(cs_fade_tiles,CS_VRAM_FADE_CONSOLE_WORD,1024);}
 cs_core_visible=cs_core_font_borrowed=next_active=collect=restore_at=cs_core_upload_pending=0;
 cs_native_sprite_platform_ready=1;
 window_restore();cs_core_mode=0;cs_scroll_defer=0;cs_vdp_world_layout(0);return 1;
}
void cs_core_stage_init(uint16_t stage){
 uint16_t at,i;
 if(stage!=STAGE_BLACK_SPACE)return;
 cs_direct_kinds_lost();
 cs_core_mode=1;cs_core_visible=cs_core_font_borrowed=next_active=collect=restore_at=cs_core_upload_pending=0;cache_invalid=0;
 cs_core_map_word=CS_VRAM_BACK_MAP_WORD;cs_core_visible_tint=0;
 cs_core_cache_reset(&cache);memset(gpu,0,64);gpu[0]=1;
 /* Warm the ordinary12KiB area. Borrowed font/fade bytes remain intact. */
 for(at=0;at<384;at+=64){
  memset(map_buffer_bg2,0,2048);cs_water_rows_valid=0;
  for(i=0;i<64;i++){memcpy((uint8_t*)map_buffer_bg2+i*32,cs_core_pixels+((uint32_t)(at+i)<<5),32);if(at+i)cs_core_cache_seed(&cache,at+i,at+i);}
  dmaCopyVram(map_buffer_bg2,CS_VRAM_BACK_WORD+at*16,2048);cs_sfx_poll();
 }
 cache.cursor=384;memset(map_buffer_bg2,0,2048);cs_water_rows_valid=0;dmaCopyVram(map_buffer_bg2,CS_VRAM_BACK_MAP_WORD,2048);
 LoadCGRam((const unsigned char*)cs_core_palette,CS_BACK_PALETTE*32,32);
 cs_vdp_world_layout(1);cs_native_sprite_water(0);cs_scroll_defer=1;bgSetMainScreen(bg_enabled_state);
}
#endif
