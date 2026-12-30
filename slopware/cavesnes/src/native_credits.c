/* Complete credit command stream and TSC scenes, using an exclusive Mode5
 * profile. Existing map/Core storage owns every working buffer. */
#ifdef CS_NATIVE65816
#include "native_credits.h"
#include "native_modal_work.h"
#include "native_core.h"
#include "native_sprite_scene.h"
#include "native_sprite_direct.h"
#include "native_sprite_data.h"
#include "native_dialogue.h"
#include "native_fade.h"
#include "native_flash.h"
#include "native_inventory.h"
#include "native_background.h"
#include "native_obj_cache.h"
#include "native_player_data.h"
#include "common.h"
#include "entity.h"
#include "npc.h"
#include "effect.h"
#include "stage.h"
#include "sheet.h"
#include "camera.h"
#include "system.h"
#include "gamemode.h"
#include "audio.h"
#include "audio_data.h"
#include "audio_game.h"
#include "sfx_cache.h"
#include "tsc.h"
#include "joy.h"
#include "window.h"
#include "tables.h"
#include "vdp.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "snes_regs_xc.h"
#include "data_converted_part1.h"
#include <string.h>
extern uint16_t map_buffer_bg1[2048],map_buffer_bg2[1024];
extern uint8_t music,old_music,paused,pal_mode;
extern uint16_t scr_txt_font_map[1024];
extern volatile uint8_t scr_txt_dirty;
typedef struct {int16_t x,y;uint16_t frame;uint8_t active;} CreditIcon;
typedef struct {
 union {uint8_t bytes[1024];uint16_t words[512];} io;
 uint16_t palette[224];
 CreditIcon icons[16];
 uint8_t gpu[64];
 const CSCreditImage *image;
 const uint8_t *input;
 uint32_t dirty;
 uint16_t pc,back,text_y,text_x,wait,selector,remaining,chunk_slot,chunk_count,input_left;
 uint16_t lz_position,lz_distance;
 int16_t illustration;
 uint8_t run,repeat,value,chunk_ready,ack,ended,skip,scene,fade,fade_dir,fade_time,pal_pending;
 uint8_t lz_flags,lz_bits;
 uint8_t dirty_rows[4],dirty_count;
 uint8_t decor_pose,decor_next,decor_pending;
} CreditState;
_Static_assert(sizeof(CreditState)<=2048,"credits exceed borrowed BG2 map storage");
#define s (*(CreditState *)(void*)map_buffer_bg2)
#define cache (cs_modal_work.core)
#define semantic map_buffer_bg1
#define actual (map_buffer_bg1+1024)
uint8_t cs_credits_active,cs_credits_error,cs_credits_infirmary;
uint16_t cs_credits_ticks,cs_credits_commits,cs_credits_text_commits,cs_credits_images,cs_credits_vm_pc,cs_credits_back;
static const uint16_t text_colors[4]={0,0x7fff,0,0};
static int8_t illustration_direction;
static void fail(uint8_t error){cs_credits_error=error;cs_video_faults|=CS_VIDEO_LAYOUT;}
static uint8_t bit(const uint8_t *p,uint16_t n){return(p[n>>3]>>(n&7))&1;}
static void pin(uint8_t *p,uint16_t n){p[n>>3]|=1u<<(n&7);}
static void mark_row(uint8_t row){
 uint32_t mask=(uint32_t)1<<row;
 if(s.dirty&mask)return;
 if(s.dirty_count==4){fail(9);return;}
 s.dirty|=mask;s.dirty_rows[s.dirty_count++]=row;
}
static void service(void){
 if(music!=old_music){play_music_track((MusicId)music);old_music=music;}
 cs_audio_service();cs_sfx_service();
}
static void input(const uint8_t *p,uint16_t bytes){s.input=p;s.input_left=bytes;s.run=0;}
/* Credits maps are audited below this tail. It is not an additional WRAM
   allocation, and only image decoding owns it while gameplay is inactive. */
#define history (stageBlocks+STAGE_BLOCK_CAPACITY+8-4096)
static uint8_t image_byte(void){
 if(!s.input_left){fail(1);return 0;}--s.input_left;return *s.input++;
}
static uint8_t unpack_image(uint8_t *p,uint16_t bytes){
 while(bytes--&&!cs_credits_error){
  uint8_t v;
  if(!s.run){
   if(!s.lz_bits){s.lz_flags=image_byte();s.lz_bits=8;}
   if(s.lz_flags&1){uint16_t word=image_byte();word|=(uint16_t)image_byte()<<8;
    s.lz_distance=(word&4095)+1;s.run=(word>>12)+3;
    if(s.lz_distance>s.lz_position){fail(1);return 0;}
   }else{s.lz_distance=0;s.run=1;}
   s.lz_flags>>=1;--s.lz_bits;
  }
  v=s.lz_distance?history[(s.lz_position-s.lz_distance)&4095]:image_byte();
  history[s.lz_position&4095]=v;++s.lz_position;*p++=v;--s.run;
 }
 return !cs_credits_error;
}
static uint8_t unpack(uint8_t *p,uint16_t bytes){
 while(bytes--){
  if(!s.run){uint8_t c;if(!s.input_left){fail(1);return 0;}c=*s.input++;--s.input_left;s.run=(c&127)+1;s.repeat=c&128;
   if(s.repeat){if(!s.input_left){fail(1);return 0;}s.value=*s.input++;--s.input_left;}
  }
  if(s.repeat)*p++=s.value;
  else{if(!s.input_left){fail(1);return 0;}*p++=*s.input++;--s.input_left;}
  --s.run;
 }
 return 1;
}
static void window(uint8_t scene){
 REG_W12SEL=3;REG_WH0=scene?128:0;REG_WH1=scene?255:159;
 REG_WBGLOG=0;REG_TMW=REG_TSW=1;
}
static void clear_scene_map(void){
 uint16_t at;memset(s.io.bytes,0,1024);
 for(at=0;at<2048;at+=512)dmaCopyVram(s.io.bytes,CS_CREDITS_SCENE_MAP_WORD+at,1024);
}
static void load_image(const CSCreditImage *im,uint8_t scene){
 uint16_t at,row;vdp_set_display(FALSE);s.image=im;s.scene=scene;
 if(!scene)cs_credits_infirmary=0;
 s.decor_pose=s.decor_next=s.decor_pending=0;
 if(im&&im->packed){
  if(im->tile_bytes>CS_CREDITS_SCENE_BYTES){fail(2);return;}
  input(im->packed,im->packed_bytes);
  s.lz_bits=0;s.lz_position=0;
  for(at=0;at<im->tile_bytes;){uint16_t n=im->tile_bytes-at;if(n>1024)n=1024;
   if(!unpack_image(s.io.bytes,n))return;
   dmaCopyVram(s.io.bytes,CS_CREDITS_SCENE_WORD+(at>>1),n);at+=n;cs_sfx_poll();
  }
  if(s.run||s.input_left){fail(1);return;}
 }else{
  /* Blank map entries always name a blank pair, including the first scene
     after the gameplay VRAM profile relinquishes this character address. */
  memset(s.io.bytes,0,64);dmaCopyVram(s.io.bytes,CS_CREDITS_SCENE_WORD,64);
 }
 clear_scene_map();
 if(im&&im->map)for(row=0;row<30;row++){
  uint16_t x;memset(s.io.bytes,0,128);
  for(x=0;x<20;x++)s.io.words[(scene?20:44)+x]=im->map[row*20+x];
  dmaCopyVram(s.io.bytes,CS_CREDITS_SCENE_MAP_WORD+row*32,64);
  dmaCopyVram(s.io.bytes+64,CS_CREDITS_SCENE_MAP_WORD+1024+row*32,64);
  cs_sfx_poll();
 }
 window(scene);bgSetScroll(0,scene?48:-s.illustration,scene?0:8);
 s.pal_pending=1;bgSetMainScreen(0x13);REG_TS=0x13;
}
void credits_show_image(uint16_t id){
 if(!cs_credits_active)return;
 if(id>=20||!cs_credit_images[id].packed){fail(3);return;}
 s.illustration=0;load_image(cs_credit_images+id,0);s.fade_dir=0;s.fade=0;s.pal_pending=1;
 /* Positive scrolling is represented by a separate signed direction. */
 ++cs_credits_images;
 illustration_direction=8;
}
void credits_clear_image(void){if(cs_credits_active)illustration_direction=-8;}
void cs_credits_fade(uint8_t out){
 if(!cs_credits_active)return;
 s.fade=out?0:8;s.fade_dir=out?1:2;s.fade_time=0;s.pal_pending=1;
}
void cs_credits_load_stage(uint16_t id){
 uint8_t i;
 cs_credits_infirmary=id==74;
 vdp_set_display(FALSE);entities_clear();vdp_sprites_clear();cs_native_sprite_stage();
 s.illustration=0;illustration_direction=0;
 if(!id){stageID=0;stageWidth=stageHeight=0;stage_map_changed();load_image(0,1);return;}
 for(i=0;i<7&&cs_credit_stage_ids[i]!=id;i++);
 if(i==7){fail(4);return;}
 stageID=id;stageTileset=stage_info[id].tileset;stagePXA=tileset_info[stageTileset].PXA;stage_map_changed();
 stage_load_blocks();
 if((uint32_t)stageWidth*stageHeight+8>STAGE_BLOCK_CAPACITY+8-4096){fail(4);return;}
 sheets_load_stage(id,FALSE,TRUE);stage_load_entities();tsc_load_stage(id);
 load_image(cs_credit_stages+i,1);
}
static void gpu_ack(void){
 uint16_t i;memset(s.gpu,0,64);s.gpu[0]=1;
 for(i=CS_CREDITS_TEXT_SLOTS;i<512;i++)pin(s.gpu,i);
 for(i=0;i<1024;i++)pin(s.gpu,(actual[i]&1023)>>1);
}
static uint8_t plan_text(void){
 uint16_t i,slot;
 if(!s.dirty)return 1;
 if(!cs_core_cache_plan(&cache,s.gpu,semantic)){fail(5);return 0;}
 s.remaining=0;
 for(slot=0;slot<512;slot++)if(bit(cache.dirty,slot)){
  if(slot>=CS_CREDITS_TEXT_SLOTS){fail(5);return 0;}++s.remaining;
 }
 for(i=0;i<1024;i++){
  uint16_t k=semantic[i]&16383;slot=k?cs_core_cache_find(&cache,k):0;
  if(slot==CS_CORE_NONE){fail(5);return 0;}
  actual[i]=(slot<<1)|(semantic[i]&49152)|0x3000;
 }
 return 1;
}
static void prepare_chunk(void){
 uint16_t slot,n;
 if(s.chunk_ready||!s.remaining)return;
 for(slot=1;slot<CS_CREDITS_TEXT_SLOTS&&!bit(cache.dirty,slot);slot++);
 s.chunk_slot=slot;s.chunk_count=0;
 while(slot<CS_CREDITS_TEXT_SLOTS&&bit(cache.dirty,slot)&&s.chunk_count<32){
  uint16_t k=cache.key[slot];uint32_t start=cs_credit_text_offsets[k],end=cs_credit_text_offsets[k+1];
  if(end-start>65535){fail(1);return;}input(cs_credit_text_data+start,(uint16_t)(end-start));
  if(!unpack(s.io.bytes+s.chunk_count*32,32)||s.run||s.input_left){fail(1);return;}
  ++s.chunk_count;++slot;
 }
 n=s.chunk_count;if(!n){fail(5);return;}s.chunk_ready=1;
}
static void upload_chunk(void){
 uint16_t i,bytes=s.chunk_count*32;
 if(!s.chunk_ready||!snes_video_can_upload(bytes+cs_native_sprite_commit_total+256))return;
 dmaCopyVram(s.io.bytes,CS_CREDITS_TEXT_WORD+s.chunk_slot*16,bytes);
 for(i=s.chunk_slot;i<s.chunk_slot+s.chunk_count;i++)cache.dirty[i>>3]&=(uint8_t)~(1u<<(i&7));
 s.remaining-=s.chunk_count;s.chunk_ready=0;cs_native_sprite_platform_ready=!s.remaining;
}
static uint16_t fade_color(uint16_t c){
 uint8_t f=s.fade,n=8-f;
 return((c&31)*n>>3)|((((c>>5)&31)*n>>3)<<5)|(((((c>>10)&31)*n+4*f)>>3)<<10);
}
static void prepare_palette(void){
 uint16_t i;
 if(!s.pal_pending&&!cs_native_sprite_palette_dirty)return;
 for(i=0;i<16;i++)s.palette[i]=fade_color(s.image&&s.image->palette?s.image->palette[i]:0x1000);
 for(i=0;i<96;i++)s.palette[16+i]=fade_color(((const uint16_t*)cs_native_sprite_colors)[i]);
 for(i=0;i<16;i++)s.palette[112+i]=fade_color(cs_quote_palette[i]);
 if(cs_credits_infirmary)for(i=0;i<(uint16_t)cs_credit_infirmary_pal_count*16;i++)s.palette[128+i]=fade_color(cs_credit_infirmary_pal[i]);
 s.pal_pending=1;
}
static void prepare_decor(void){
 Entity *e;uint8_t found=0,pose=0;
 if(!cs_credits_infirmary)return;
 for(e=entityList;e;e=e->next)if(e->type==OBJ_BALROG_MEDIC){
  if(found||e->x!=pixel_to_sub(264)||e->y!=pixel_to_sub(196)||e->frame>1||e->dir>1){fail(10);return;}
  pose=e->frame+(e->dir<<1);found=1;
 }
 if(!found){fail(10);return;}
 if(pose!=s.decor_pose){
  memcpy(history,cs_credit_infirmary_map+(uint16_t)pose*192,384);
  s.decor_next=pose;s.decor_pending=1;
 }
}
uint16_t cs_credits_atomic_bytes(void){
 uint16_t bytes;
 if(!cs_credits_active)return 0;
 bytes=32+(uint16_t)s.dirty_count*64;
 /* Include a changed OBJ palette even before foreground palette preparation. */
 if(s.pal_pending||cs_native_sprite_palette_dirty)bytes+=256+(cs_credits_infirmary?(uint16_t)cs_credit_infirmary_pal_count*32:0);
 /* Six short BG transfers include their C/port setup, not just payload. */
 if(s.decor_pending)bytes+=384+1024;
 return bytes+256;
}
void cs_credits_commit(void){
 uint8_t i;
 if(s.decor_pending){
  for(i=0;i<3;i++){
   uint16_t row=(uint16_t)(23+i)*32;
   dmaCopyVram(history+(uint16_t)i*128,CS_CREDITS_SCENE_MAP_WORD+row,64);
   dmaCopyVram(history+(uint16_t)i*128+64,CS_CREDITS_SCENE_MAP_WORD+1024+row,64);
  }
  s.decor_pose=s.decor_next;s.decor_pending=0;
 }
 for(i=0;i<s.dirty_count;i++){
  uint16_t offset=(uint16_t)s.dirty_rows[i]*32;
  dmaCopyVram(actual+offset,CS_CREDITS_TEXT_MAP_WORD+offset,64);
 }
 if(s.dirty_count){++cs_credits_text_commits;s.ack=1;}
 if(s.pal_pending){
  if(cs_credits_infirmary){
   LoadCGRam((const uint8_t*)(s.palette+128),0,32);
   if(cs_credit_infirmary_pal_count>1)LoadCGRam((const uint8_t*)(s.palette+144),96,(uint16_t)(cs_credit_infirmary_pal_count-1)*32);
  }
  LoadCGRam((const uint8_t*)s.palette,64,32);
  LoadCGRam((const uint8_t*)(s.palette+16),288,192);
  LoadCGRam((const uint8_t*)(s.palette+112),480,32);
 }
 bgSetScroll(1,0,s.back>>1);bgSetScroll(0,s.scene?48:-s.illustration,s.scene?0:8);
 s.dirty=0;s.dirty_count=0;s.pal_pending=0;++cs_credits_commits;
}
static void credit_commands(void){
 uint16_t guard=0;
 while(!s.wait&&!s.ended&&!cs_credits_error){
  const CSCreditCommand *c;
  if(s.pc>=cs_credit_command_count||++guard>cs_credit_command_count){fail(6);return;}
  c=cs_credit_commands+s.pc;
  switch(c->cmd){
  case CCR_TEXT:{uint16_t id=cs_credit_text_indices[(uint32_t)s.selector*cs_credit_command_count+s.pc];
   if(id){const CSCreditPatch*p=cs_credit_patches+id;uint16_t row=s.text_y&31;
    if(p->y!=row){fail(7);return;}
    uint16_t first=cs_credit_row_offsets[p->row0],end=cs_credit_row_offsets[p->row0+1];
    input(cs_credit_row_data+first,end-first);
    if(!unpack((uint8_t*)(semantic+row*32),64)||s.run||s.input_left){fail(1);return;}
    first=cs_credit_row_offsets[p->row1];end=cs_credit_row_offsets[p->row1+1];
    input(cs_credit_row_data+first,end-first);
    if(!unpack((uint8_t*)(semantic+((row+1)&31)*32),64)||s.run||s.input_left){fail(1);return;}
    mark_row(row);mark_row((row+1)&31);
   }break;}
  case CCR_ICON:{uint8_t i;for(i=0;i<16&&s.icons[i].active;i++);
   if(i==16){fail(8);return;}
   /* MOVE coordinates remain source pixels; icon geometry is native art. */
   s.icons[i].active=1;s.icons[i].x=(int16_t)s.text_x-22;s.icons[i].y=218;
   s.icons[i].frame=cs_native_sprites[CS_SPR_Casts].first+c->a;break;}
  case CCR_WAIT:s.wait=c->a;break;
  case CCR_MOVE:s.text_x=(c->a>>3)*8;break;
  case CCR_SONG:song_play(c->a);break;
  case CCR_SONG_FADE:song_fade_init();break;
  case CCR_FLAG_JUMP:if(!system_get_flag(c->a))break;/* fallthrough */
  case CCR_JUMP:{uint16_t label=c->cmd==CCR_FLAG_JUMP?c->b:c->a;
   do{if(++s.pc>=cs_credit_command_count){fail(6);return;}}while(cs_credit_commands[s.pc].cmd!=CCR_LABEL||cs_credit_commands[s.pc].a!=label);break;}
  case CCR_LABEL:break;
  case CCR_LOADPXE:stageID=0;stage_load_entities_from(PXE_0);break;
  case CCR_END:s.ended=1;break;
  default:fail(6);return;
  }
  ++s.pc;cs_credits_vm_pc=s.pc;
 }
}
static void draw_icons(uint8_t move){
 uint8_t i;
 for(i=0;i<16;i++)if(s.icons[i].active){
  if(move&&--s.icons[i].y < -22){s.icons[i].active=0;continue;}
  cs_native_sprite_group_begin(3);
  cs_native_sprite_frame(CS_SPR_Casts,s.icons[i].frame,s.icons[i].x,s.icons[i].y,0,0,0);
  cs_native_sprite_group_end();
 }
}
void credits_main(void){
 uint8_t i,scrolled;
 vdp_vsync();vdp_set_display(FALSE);cs_core_stage_end();window_close();cs_dialog_close();cs_fade_cancel();cs_dialog_layout_done();scr_txt_dirty=0;
 cs_fade_pending=0;inFade=FALSE;
 cs_flash_init();cs_hdma_switch(CS_HDMA_GAME,0);cs_vdp_world_layout(0);
 memset(&s,0,sizeof(s));memset(semantic,0,4096);cs_direct_kinds_lost();cs_core_cache_reset(&cache);gpu_ack();
 cs_credits_active=1;cs_credits_error=cs_credits_infirmary=0;cs_credits_ticks=cs_credits_commits=cs_credits_text_commits=cs_credits_images=cs_credits_vm_pc=cs_credits_back=0;
 gamemode=GM_CREDITS;paused=0;pal_mode=!!(REG_STAT78&16);s.selector=system_get_flag(2000)?4:0;
 if(cfg_language>=LANG_JA&&cfg_language<=LANG_KO)s.selector+=1+cfg_language-LANG_JA;
 s.text_y=29;illustration_direction=0;
 entities_clear();effects_init();cs_native_sprite_stage();cs_native_sprite_water(0);
 camera.target=0;camera.x=pixel_to_sub(SCREEN_HALF_W+48);camera.y=pixel_to_sub(SCREEN_HALF_H);
 camera.x_shifted=48;camera.y_shifted=0;camera.x_offset=camera.y_offset=0;
 stageBackground=stageBackgroundType=0;
 stageWidth=stageHeight=0;stage_map_changed();
 setMode(5,0);bgSetGfxPtr(0,CS_CREDITS_SCENE_WORD);bgSetMapPtr(0,CS_CREDITS_SCENE_MAP_WORD,1);
 bgSetGfxPtr(1,CS_CREDITS_TEXT_WORD);bgSetMapPtr(1,CS_CREDITS_TEXT_MAP_WORD,0);
 REG_CGWSEL=REG_CGADSUB=0;REG_SETINI=0;
 memset(s.io.bytes,0,1024);dmaCopyVram(s.io.bytes,CS_CREDITS_TEXT_WORD,32);
 for(i=0;i<2;i++)dmaCopyVram(s.io.bytes,CS_CREDITS_TEXT_MAP_WORD+i*512,1024);
 LoadCGRam((const uint8_t*)text_colors,32,8);setPaletteColor(0,0x1000);load_image(0,0);
 tsc_load_stage(ID_CREDITS);tsc_call_event(100);
 /* Keep an explicit modal-state exit in the control-flow graph. Native
    hardware-stack verification must also see a balanced return path; normal
    ending scripts leave this state active permanently. */
 while(cs_credits_active){
  cs_native_sprite_begin();song_fade_update();joystate=oldstate=0;tsc_update();scrolled=0;
  if(!s.ended&&!cs_credits_error){
   ++s.back;
   if(!pal_mode&&!cfg_60fps&&++s.skip==6){--s.back;++s.wait;s.skip=0;scrolled=1;}
   if(!(s.back&15)&&!scrolled){uint16_t row=(++s.text_y+1)&31;memset(semantic+row*32,0,64);mark_row(row);}
   if(s.wait)--s.wait;credit_commands();
  }
  if(illustration_direction){s.illustration+=illustration_direction;if(s.illustration<=0){s.illustration=0;illustration_direction=0;}if(s.illustration>=160){s.illustration=160;illustration_direction=0;}}
  if(s.fade_dir&&++s.fade_time>=2){s.fade_time=0;if(s.fade_dir==1){if(s.fade<8)++s.fade;else s.fade_dir=0;}else{if(s.fade)--s.fade;else s.fade_dir=0;}s.pal_pending=1;}
  effects_update();entities_update(TRUE);
  if(!s.ended)draw_icons(!(s.back&1)&&!scrolled);
  if(!plan_text())s.ended=1;
  prepare_decor();cs_native_sprite_prepare();prepare_palette();cs_native_sprite_platform_ready=!s.remaining;s.ack=0;
  do{
   service();prepare_chunk();vdp_vsync();upload_chunk();cs_native_sprite_upload();
  }while(cs_native_sprite_phase!=CS_SCENE_PRESENTED);
  /* Publish loaded art, its palette, text and OAM together at a field edge. */
  if(!snes_display_enabled){service();vdp_vsync();vdp_set_display(TRUE);}
  if(s.ack)gpu_ack();cs_credits_back=s.back;++cs_credits_ticks;
 }
}
#endif
