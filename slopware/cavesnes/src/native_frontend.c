/* Upstream title/file actions, presented with SNES BG/OBJ transactions.
 * Canvas and cached file data borrow existing unloaded-world storage. */
#ifdef CS_NATIVE65816
#include "common.h"
#include "entity.h"
#include "player.h"
#include "weapon.h"
#include "system.h"
#include "stage.h"
#include "tables.h"
#include "audio.h"
#include "audio_data.h"
#include "joy.h"
#include "window.h"
#include "gamemode.h"
#include "vdp.h"
#include "native_frontend.h"
#include "native_modal_work.h"
#include "native_sprite_scene.h"
#include "native_sprite_direct.h"
#include "native_sprite_data.h"
#include "native_dialogue.h"
#include "native_fade.h"
#include "native_flash.h"
#include "native_core.h"
#include "native_inventory.h"
#include "native_background.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "snes_regs_xc.h"
#include "audio_game.h"
#include "sfx_cache.h"
#include "sram.h"
#include "data_converted_part1.h"
#include <string.h>
#define ALL_ROWS 0x1fffffffUL
#define FIRST_SOUND 0x80u
#define LAST_SOUND (FIRST_SOUND+SOUND_COUNT-1)
enum {CM_LOAD,CM_COPY,CM_PASTE,CM_DELETE,CM_CONFIRM};
typedef struct {
 SaveEntry files[SRAM_FILE_MAX];
 uint32_t dirty[2],best;
 char text[48];
 uint16_t cursor_sprite;
 uint8_t frame,time,pending_bank,source,title_song,track,playing,config_page,binding,format_starts;
} FrontCache;
_Static_assert(sizeof(FrontCache)<=CS_FRONTEND_CACHE_BYTES,"frontend metadata exceeds exclusive modal scratch");
_Static_assert(STAGE_BLOCK_CAPACITY>=CS_FRONTEND_CANVAS_BYTES,"frontend canvas exceeds unloaded stage buffer");
#define cache (*(FrontCache *)(void *)cs_modal_work.frontend)
extern uint16_t scr_txt_font_map[1024];
extern volatile uint8_t scr_txt_dirty;
extern uint8_t music,old_music,stageTileset;
uint8_t cs_frontend_active,cs_frontend_page,cs_frontend_cursor,cs_frontend_mode;
uint8_t cs_frontend_bank,cs_frontend_pending;
uint16_t cs_frontend_commits;
static const uint16_t text_colors[4]={0,0x7fff,0,0};
static const uint8_t walk[4]={1,0,2,0};
static const uint8_t title_y[3]={80,112,128};
static const char *const title_options[3]={"Start Game","Sound Test","Config"};
static const char *const file_modes[5]={"Load Save Data","Copy Save Data","Paste Save Data","Delete Save Data","Are you sure?"};
static const char *const game_labels[4]={"Enable Fast Forward","Use Up to Interact","Screen Shake in Hell","Vulnerable After Pause"};
static uint8_t *const game_values[4]={&cfg_ffwd,&cfg_updoor,&cfg_hellquake,&cfg_iframebug};
static const char *const control_labels[7]={"Jump / Confirm","Shoot / Cancel","Fast Forward","Next Weapon","Previous Weapon","Map System","Pause Menu"};
static uint8_t *const control_values[7]={&cfg_btn_jump,&cfg_btn_shoot,&cfg_btn_ffwd,&cfg_btn_rswap,&cfg_btn_lswap,&cfg_btn_map,&cfg_btn_pause};
static const char *const native_buttons[12]={"Up","Down","Left","Right","B","A","X","Start","R","L","Select","Y"};
static void service(void) {
 if(music!=old_music){play_music_track((MusicId)music);old_music=music;}
 cs_audio_service();cs_sfx_service();song_fade_update();
}
static void pixel(uint16_t x,uint16_t y,uint8_t color) {
 uint16_t at;uint8_t mask;
 if(x>=256||y>=224)return;
 at=((y>>3)*32+(x>>3))*16+(y&7)*2;mask=(uint8_t)(0x80u>>(x&7));
 if(color&1)stageBlocks[at]|=mask;else stageBlocks[at]&=(uint8_t)~mask;
 if(color&2)stageBlocks[at+1]|=mask;else stageBlocks[at+1]&=(uint8_t)~mask;
}
/* The same guarded idle pump WaitForVBlank uses on visible lines: hold the
   audio lock across the beam read, and start nothing after scanline 176. */
void cs_audio_idle_poll(void); /* src/vdp.c */
static void music_idle(void) {
 if(REG_HVBJOY&0x80)return;
 if(*(volatile uint8_t *)(uint32_t)0x0298||cs_sfx_idle_pending()) {
  volatile uint8_t *const audio_lock=(volatile uint8_t *)(uint32_t)0x0308;
  uint8_t line,high,saved_lock=*audio_lock;*audio_lock=1;
  (void)REG_STAT78;(void)REG_SLHV;line=REG_OPVCT;high=REG_OPVCT;
  if(!(high&1)&&line<176)cs_audio_idle_poll();
  *audio_lock=saved_lock;
 }
}
static void text(uint16_t x,uint16_t y,const char *str) {
 uint8_t pass,shadow=cs_frontend_page==CS_FRONT_SOUND;
 for(pass=0;pass<=shadow;pass++) {
  uint16_t at=x;const char *s=str;
  while(*s) {
   uint8_t c=(uint8_t)*s++,row,col,offset=shadow&&!pass;
   if(c<32||c>127)c='?';c-=32;
   for(row=0;row<12;row++){uint8_t bits=cs_dialog_font[(uint16_t)c*12+row];
    for(col=0;col<8;col++)if(bits&(0x80u>>col))pixel(at+col+offset,y+row+offset,offset?2:1);
   }
   at+=cs_dialog_widths[c];
  }
 }
 /* A repaint takes tens of fields. Let streamed music refill between
    strings; the timer interrupt alone cannot carry a dense bus song. */
 music_idle();
}
static void footer_text(uint16_t x,uint16_t y,const char *str) {
 while(*str) {
  uint8_t c=(uint8_t)*str++,row,col;
  if(c<32||c>127)c='?';c-=32;
  for(row=0;row<8;row++) {
   uint16_t at=(uint16_t)c*32+row*2;
   uint8_t bits=snesfont[at]|snesfont[at+1];
   for(col=0;col<8;col++)if(bits&(0x80u>>col))pixel(x+col,y+row,1);
  }
  x+=8;
 }
}
static char *decimal(char *p,uint16_t value,uint8_t digits) {
 uint16_t divisor=digits==3?100:10;
 while(divisor){*p++=(char)('0'+value/divisor%10);divisor/=10;}
 return p;
}
static void file_text(uint8_t i) {
 SaveEntry *f=&cache.files[i];uint16_t y=16+i*32;
 if(f->used) {
  char *p=cache.text;
  text(40,y,f->stage_id<STAGE_COUNT?stage_info[f->stage_id].name:"Invalid stage");
  if(f->hour>=100){p=decimal(p,f->hour,3);}else p=decimal(p,f->hour,2);
  *p++=':';p=decimal(p,f->minute,2);*p++=':';p=decimal(p,f->second,2);*p=0;text(168,y,cache.text);
 }else text(40,y,"New Game");
}
static void paint(void) {
 uint8_t i;memset(stageBlocks,0,CS_FRONTEND_CANVAS_BYTES);stage_map_changed();
 if(cs_frontend_page==CS_FRONT_TITLE){
  for(i=0;i<3;i++)text(96,title_y[i],title_options[i]);
  footer_text(16,208,"SNES port");
  if(cache.best>0&&cache.best<300000UL){
   char *p=cache.text;p=decimal(p,(uint16_t)(cache.best/3000),2);*p++=':';
   p=decimal(p,(uint16_t)(cache.best/50%60),2);*p++='.';
   *p++=(char)('0'+cache.best%50/5);*p=0;text(16,8,cache.text);
  }
 }else if(cs_frontend_page==CS_FRONT_FILES){
  text(56,0,file_modes[cs_frontend_mode]);
  for(i=0;i<SRAM_FILE_MAX;i++)file_text(i);
  text(48,144,"Copy");text(128,144,"Delete");
 }else if(cs_frontend_page==CS_FRONT_SOUND){
  static const char hex[]="0123456789ABCDEF";
  text(80,16,"Sound Test");text(16,32,cache.playing?"Playing":"Stopped");text(16,48,"Track:");
  cache.text[0]=hex[cache.track>>4];cache.text[1]=hex[cache.track&15];cache.text[2]=0;text(72,48,cache.text);
  if(cache.track<MOD_COUNT)text(16,64,cs_frontend_song_names[cache.track]);
  else{char *p=cache.text;memcpy(p,"Sound ",6);p+=6;p=decimal(p,cache.track-FIRST_SOUND,3);*p=0;text(16,64,cache.text);}
  text(16,168,"Left/Right: Track");
  text(16,184,native_buttons[cfg_btn_jump]);text(48,184,": Play");
  text(104,184,native_buttons[cfg_btn_shoot]);text(136,184,": Stop");
  text(16,200,native_buttons[cfg_btn_pause]);text(56,200,": Return");
 }else{
  static const char *const pages[4]={"Gameplay","Audio","Controls","Save Data"};
  text(80,0,pages[cache.config_page]);
  if(cache.binding)text(40,168,"Press a button...");
  if(cs_frontend_mode==CM_CONFIRM){
   text(32,72,"Are you sure?");text(32,96,"Press Start three times");text(32,120,"B: Cancel");
  }else{
   for(i=0;i<(cache.config_page==0?4:cache.config_page==1?3:cache.config_page==2?7:2);i++) {
    uint16_t y=24+i*16;
    if(cache.config_page==0){text(32,y,game_labels[i]);text(216,y,*game_values[i]?"ON":"OFF");}
    else if(cache.config_page==1){text(32,y,i==2?"Message Blip Sound":i?"Mute Sound Effects":"Mute Music");text(216,y,(i==2?cfg_msg_blip:i?cfg_sfx_mute:cfg_music_mute)?"ON":"OFF");}
    else if(cache.config_page==2){text(32,y,control_labels[i]);text(200,y,native_buttons[*control_values[i]<12?*control_values[i]:5]);}
    else text(32,y,i?"Erase All Save Data (!):":"Erase Counter");
   }
   text(16,184,"Left/Right: Page   A: Change");text(16,200,native_buttons[cfg_btn_shoot]);text(56,200,": Save and Return");
  }
 }
}
static void part(uint16_t sprite,uint8_t frame,int16_t x,int16_t y,uint8_t flip) {
 cs_native_sprite_frame(sprite,cs_native_sprites[sprite].first+frame,x,y,flip,0,0);
}
static void objects(void) {
 int16_t x=76,y=76;uint8_t i;
 cs_native_sprite_group_begin(3);
 if(cs_frontend_page==CS_FRONT_TITLE)y=title_y[cs_frontend_cursor]-4;
 else if(cs_frontend_page==CS_FRONT_FILES){
  uint8_t at=cs_frontend_mode==CM_PASTE&&(cache.time&1)?cache.source:cs_frontend_cursor;
  x=at<4?24:at==4?32:112;y=at<4?14+at*32:142;
  for(i=0;i<4;i++)if(cache.files[i].used) {
   SaveEntry *f=&cache.files[i];uint8_t j,fill=(uint16_t)40*f->health/(f->max_health?f->max_health:1);int16_t py=32+i*32;
   if(fill>40)fill=40;
   if(f->health>=10)part(CS_SPR_DamageGlyphs,f->health/10%10,48,py,0);
   part(CS_SPR_DamageGlyphs,f->health%10,56,py,0);
   for(j=0;j<3;j++)part(CS_SPR_HudSymbols,12+j,40+j*8,py,0);
   for(j=0;j<5;j++){uint8_t n=fill>j*8?fill-j*8:0;if(n>8)n=8;part(CS_SPR_HudHealthTile,n*9+n,64+j*8,py,0);}
   for(j=0;j<5;j++)if(f->weapon[j]&&f->weapon[j]<WEAPON_COUNT)part(CS_SPR_ArmsImage,f->weapon[j],120+j*16,py,0);
  }
 }else if(cs_frontend_page==CS_FRONT_CONFIG){x=12;y=20+cs_frontend_cursor*16;}
 else x=-32;
 if(x>=0)part(cache.cursor_sprite,walk[cache.frame],x,y,1);
 cs_native_sprite_group_end();
}
uint16_t cs_frontend_atomic_bytes(void){return cs_frontend_active?64:0;}
void cs_frontend_commit(void) {
 if(!cs_frontend_pending)return;
 cs_frontend_bank=cache.pending_bank;cs_frontend_pending=0;
 bgSetGfxPtr(2,cs_frontend_bank?CS_FRONTEND_B_WORD:CS_FRONTEND_A_WORD);
 bgSetMainScreen(cs_frontend_page==CS_FRONT_TITLE||cs_frontend_page==CS_FRONT_SOUND?0x16:0x14);
 ++cs_frontend_commits;
}
static void present_objects(void) {
 cs_native_sprite_begin();objects();cs_native_sprite_prepare();
 if(cs_native_sprite_phase!=CS_SCENE_PENDING){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
 while(cs_native_sprite_phase==CS_SCENE_PENDING){service();if(snes_display_enabled)vdp_vsync();cs_native_sprite_upload();}
 cs_native_sprite_begin();
}
static void render(uint32_t rows) {
 uint8_t row,bank=cs_frontend_bank^1;uint16_t base=bank?CS_FRONTEND_B_WORD:CS_FRONTEND_A_WORD;
 paint();cache.dirty[0]|=rows;cache.dirty[1]|=rows;
 for(row=0;row<29;row++)if(cache.dirty[bank]&((uint32_t)1u<<row)) {
  uint16_t bytes=row==28?16:512;
  if(row<27&&(cache.dirty[bank]&((uint32_t)1u<<(row+1))))bytes=1024;
  if(snes_display_enabled){do{service();vdp_vsync();}while(!snes_video_can_upload(bytes+256));}
  dmaCopyVram(stageBlocks+(uint16_t)row*512,base+(uint16_t)row*256,bytes);
  cs_sfx_poll();if(bytes==1024)++row;
 }
 cache.dirty[bank]=0;cache.pending_bank=bank;cs_frontend_pending=1;present_objects();
}
static uint8_t sound_scene_presented;
static void page(uint8_t value) {
 const CSFrontendImage *image;uint16_t black=0;
 vdp_vsync();vdp_set_display(FALSE);cs_native_sprite_stage();cs_frontend_page=value;sound_scene_presented=0;
 image=&cs_frontend_images[value==CS_FRONT_SOUND?2:cfg_language==LANG_JA?1:0];
 if(value==CS_FRONT_TITLE||value==CS_FRONT_SOUND){dmaCopyVram(image->tiles,CS_FRONTEND_IMAGE_WORD,image->bytes);dmaCopyVram(image->map,CS_FRONTEND_IMAGE_MAP_WORD,2048);LoadCGRam((const uint8_t*)image->palette,0,32);}
 else LoadCGRam((const uint8_t*)&black,0,2);
 render(ALL_ROWS);vdp_vsync();vdp_set_display(TRUE);oldstate=joystate=0xffff;
}
/* The Sound Test page shows no objects and its cursor never moves, so the
   committed empty scene stays valid. Rebuilding it every field cost about
   78 scanlines that streamed music needs for its transfers. */
static void tick(void) {
 if(--cache.time==0){cache.time=7;cache.frame=(cache.frame+1)&3;}
 if(cs_frontend_page==CS_FRONT_SOUND&&sound_scene_presented){service();if(snes_display_enabled)vdp_vsync();}
 else{present_objects();sound_scene_presented=cs_frontend_page==CS_FRONT_SOUND;}
 service();joy_update();
}
static void refresh_files(void){uint8_t i;for(i=0;i<4;i++)system_peekdata(i,&cache.files[i]);}
static void title_setup(void) {
 uint32_t best=system_load_counter();cache.best=best;cache.cursor_sprite=CS_SPR_Quote;cache.title_song=SONG_TITLE;
 if(best<=3*3000UL){cache.cursor_sprite=CS_SPR_Sue;cache.title_song=2;}
 else if(best<=4*3000UL){cache.cursor_sprite=CS_SPR_King;cache.title_song=41;}
 else if(best<=5*3000UL){cache.cursor_sprite=CS_SPR_Toroko;cache.title_song=40;}
 else if(best<=6*3000UL){cache.cursor_sprite=CS_SPR_Curly;cache.title_song=36;}
 gamemode=GM_TITLE;cs_frontend_cursor=cs_frontend_mode=0;song_play(cache.title_song);page(CS_FRONT_TITLE);
}
static uint8_t files(void) {
 gamemode=GM_SAVESEL;refresh_files();cs_frontend_cursor=cs_frontend_mode=0;page(CS_FRONT_FILES);
 for(;;){
  tick();
  if(joy_pressed(btn[cfg_btn_jump])||joy_pressed(btn[cfg_btn_pause])) {
   uint8_t at=cs_frontend_cursor;
   if(at<4)switch(cs_frontend_mode){
    case CM_LOAD:sound_play(SND_MENU_SELECT,0);sram_file=at;return cache.files[at].used;
    case CM_COPY:sound_play(SND_MENU_MOVE,0);cache.source=at;cs_frontend_mode=CM_PASTE;break;
    case CM_PASTE:sound_play(SND_MENU_MOVE,0);if(cache.source!=at)system_copy(cache.source,at);refresh_files();cs_frontend_mode=CM_LOAD;break;
    case CM_DELETE:sound_play(SND_MENU_PROMPT,0);cs_frontend_mode=CM_CONFIRM;break;
    case CM_CONFIRM:sound_play(SND_PLAYER_DIE,0);system_delete(at);refresh_files();cs_frontend_mode=CM_LOAD;break;
   }else{sound_play(SND_MENU_MOVE,0);cs_frontend_mode=at==4?CM_COPY:CM_DELETE;}
   render(at<4?3u|((uint32_t)3u<<(2+at*4)):3u);
  }else if(joy_pressed(btn[cfg_btn_shoot])){if(cs_frontend_mode){cs_frontend_mode=CM_LOAD;render(3);}else return 255;}
  if(joy_pressed(BUTTON_UP)||joy_pressed(BUTTON_LEFT)){cs_frontend_cursor=cs_frontend_cursor?cs_frontend_cursor-1:5;sound_play(SND_MENU_MOVE,0);}
  else if(joy_pressed(BUTTON_DOWN)||joy_pressed(BUTTON_RIGHT)){cs_frontend_cursor=cs_frontend_cursor==5?0:cs_frontend_cursor+1;sound_play(SND_MENU_MOVE,0);}
 }
}
static uint8_t next_track(uint8_t track,int8_t direction) {
 do{
  if(direction<0)track=track==0?LAST_SOUND:track==FIRST_SOUND?MOD_COUNT-1:track-1;
  else track=track==LAST_SOUND?0:track==MOD_COUNT-1?FIRST_SOUND:track+1;
 }while(track<MOD_COUNT&&!cs_frontend_song_available[track]);
 return track;
}
static void sound_test(void) {
 gamemode=GM_SOUNDTEST;cache.track=cache.playing=0;song_stop();page(CS_FRONT_SOUND);
 for(;;){uint8_t changed=0;tick();
  if(joy_pressed(btn[cfg_btn_pause]))return;
  if(joy_pressed(BUTTON_LEFT)){cache.track=next_track(cache.track,-1);changed=1;}
  else if(joy_pressed(BUTTON_RIGHT)){cache.track=next_track(cache.track,1);changed=1;}
  if(joy_pressed(btn[cfg_btn_jump])){if(cache.track<MOD_COUNT){song_play(cache.track);cache.playing=cache.track!=0;changed=1;}else sound_play(cache.track-FIRST_SOUND,5);}
  else if(joy_pressed(btn[cfg_btn_shoot])){song_stop();cs_sfx_stop();cache.playing=0;changed=1;}
  /* Issue a stop or song change before the long repaint, not after it. */
  if(changed){service();render((uint32_t)0xffu<<4);}
 }
}
static uint8_t config_count(void){return cache.config_page==0?4:cache.config_page==1?3:cache.config_page==2?7:2;}
static void default_config(void) {
 static const uint8_t values[7]={5,4,8,8,9,10,7};uint8_t i;
 for(i=0;i<7;i++)*control_values[i]=values[i];
 cfg_ffwd=cfg_hellquake=cfg_iframebug=cfg_msg_blip=cfg_60fps=1;
 cfg_updoor=cfg_music_mute=cfg_sfx_mute=cfg_force_btn=0;
}
static void config(void) {
 gamemode=GM_CONFIG;cache.config_page=cache.binding=cache.format_starts=0;cs_frontend_cursor=cs_frontend_mode=0;page(CS_FRONT_CONFIG);
 for(;;){uint8_t changed=0;tick();
  if(cache.binding){
   uint8_t i;for(i=0;i<12;i++)if(joy_pressed(btn[i])){*control_values[cs_frontend_cursor]=i;cache.binding=0;changed=1;break;}
  }else if(cs_frontend_mode==CM_CONFIRM){
   if(joy_pressed(KEY_B)){cs_frontend_mode=0;changed=1;song_resume();}
   else if(joy_pressed(KEY_START)){
    if(++cache.format_starts==3){system_format_sram();system_checkdata();default_config();cs_frontend_mode=0;sound_play(0x65,15);
     {uint16_t wait=150;while(wait--)tick();}return;}
   }else if((cache.time&3)==0)sound_play(59+cache.format_starts,5);
  }else if(joy_pressed(btn[cfg_btn_shoot])){system_save_config();return;}
  else if(joy_pressed(BUTTON_LEFT)||joy_pressed(BUTTON_RIGHT)){
   cache.config_page=(cache.config_page+(joy_pressed(BUTTON_LEFT)?3:1))&3;cs_frontend_cursor=0;changed=1;
  }else if(joy_pressed(BUTTON_UP)||joy_pressed(BUTTON_DOWN)){
   uint8_t n=config_count();cs_frontend_cursor=joy_pressed(BUTTON_UP)?(cs_frontend_cursor?cs_frontend_cursor-1:n-1):(cs_frontend_cursor+1)%n;sound_play(SND_MENU_MOVE,0);
  }else if(joy_pressed(btn[cfg_btn_jump])){
   if(cache.config_page==0)*game_values[cs_frontend_cursor]^=1;
   else if(cache.config_page==1){if(cs_frontend_cursor==2)cfg_msg_blip^=1;else if(cs_frontend_cursor)cfg_sfx_mute^=1;else{cfg_music_mute^=1;if(cfg_music_mute)song_stop();else song_play(cache.title_song);}}
   else if(cache.config_page==2)cache.binding=1;
   else if(cs_frontend_cursor==0)system_save_counter(0xffffffffUL);
   else{song_stop();cs_frontend_mode=CM_CONFIRM;cache.format_starts=0;}
   changed=1;
  }
  if(changed)render(ALL_ROWS);
 }
}
static void enter(void) {
 vdp_vsync();vdp_set_display(FALSE);cs_core_stage_end();window_close();cs_dialog_close();cs_fade_cancel();cs_dialog_layout_done();scr_txt_dirty=0;cs_flash_init();
 cs_hdma_switch(CS_HDMA_GAME,0);REG_TMW=0;cs_vdp_world_layout(0);
 cs_direct_kinds_lost();cs_frontend_active=1;cs_frontend_pending=0;cs_frontend_commits=0;memset(&cache,0,sizeof(cache));cache.time=7;
 bgSetGfxPtr(1,CS_FRONTEND_IMAGE_WORD);bgSetMapPtr(1,CS_FRONTEND_IMAGE_MAP_WORD,0);bgSetMapPtr(2,CS_FRONTEND_TEXT_MAP_WORD,0);bgSetScroll(1,0,0);bgSetScroll(2,0,0);
 dmaCopyVram(cs_frontend_text_map,CS_FRONTEND_TEXT_MAP_WORD,2048);LoadCGRam((const uint8_t*)text_colors,32,8);
 cs_native_sprite_water(0);cs_native_sprite_stage();joy_init();
}
static void leave(void) {
 vdp_vsync();vdp_set_display(FALSE);cs_frontend_active=cs_frontend_page=cs_frontend_pending=0;
 cs_console_restore_font();cs_inventory_init();cs_fade_init();cs_dialog_init();cs_dialog_layout_done();scr_txt_dirty=0;
 bgSetGfxPtr(0,CS_VRAM_STAGE_WORD);bgSetMapPtr(0,CS_VRAM_STAGE_MAP_WORD,1);bgSetGfxPtr(1,CS_VRAM_BACK_WORD);bgSetMapPtr(1,CS_VRAM_BACK_MAP_WORD,0);
 bgSetGfxPtr(2,CS_VRAM_FONT_BASE_WORD);bgSetMapPtr(2,CS_VRAM_TEXT_MAP_WORD,0);bgSetScroll(2,0,0);consoleClear();dmaCopyVram(scr_txt_font_map,CS_VRAM_TEXT_MAP_WORD,2048);scr_txt_dirty=0;
 stageTileset=stageBackground=255;cs_background_loaded=0;bgSetMainScreen(0x17);cs_native_sprite_stage();
}
uint8_t cs_frontend_main(void) {
 enter();title_setup();
 for(;;){tick();
  if(joy_pressed(btn[cfg_btn_jump])||joy_pressed(btn[cfg_btn_pause])){
   sound_play(SND_MENU_SELECT,0);
   if(cs_frontend_cursor==0){uint8_t load=files();if(load<4){leave();return load;}}
   else if(cs_frontend_cursor==1)sound_test();else config();
   title_setup();
  }else if(joy_pressed(BUTTON_UP)||joy_pressed(BUTTON_DOWN)){
   cs_frontend_cursor=joy_pressed(BUTTON_UP)?(cs_frontend_cursor?cs_frontend_cursor-1:2):(cs_frontend_cursor+1)%3;sound_play(SND_MENU_MOVE,0);
  }
 }
}
#endif
