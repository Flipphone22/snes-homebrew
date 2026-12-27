#include "snes.h"
#include "game.h"
#include "cold.h"
#include "../assets/graphics.h"
#include <string.h>
volatile uint16_t frame_count;
volatile uint8_t perf_stage;
uint8_t oam[544],bg_dirty;
uint16_t bg_rows,bg_waited;
uint8_t world_first,world_force;
uint16_t world_cell;
uint16_t particle_x,particle_y;
uint8_t particle_kind;
uint8_t grid_stale=1;
uint16_t grid_actor_event;
uint16_t shot_release_id;
int8_t particle_dx,particle_dy;
uint8_t room_preview,menu_blend;
uint16_t cluster_upload;
uint8_t hud_upload;
uint16_t compose_src,compose_at,compose_dest;
uint16_t collision_x,collision_y,collision_revision;
uint8_t collision_props;
uint16_t enemy_base,enemy_target_x;
uint16_t ui_source,ui_address,ui_attribute,ui_count;
uint16_t steer_enemy,steer_target,steer_wall,steer_cell;
uint8_t steer_speed;
uint16_t transfer_dest,transfer_source,transfer_size;
uint8_t transfer_bank;
uint8_t enemy_start,enemy_anim;
uint8_t scanline_tiles[28],budget_top,budget_bottom,budget_cost;
uint16_t last_frame;
volatile uint8_t async_pending;
uint16_t async_bg_remaining,async_clusters_remaining,async_camera_x,async_camera_y;
uint16_t display_camera_x,display_camera_y;
uint8_t async_hud;
uint16_t present_pad1,present_pad2;
void wram_at(uint16_t a){REG(0x2181)=(uint8_t)a;REG(0x2182)=a>>8;REG(0x2183)=1;}
void wram_word(uint16_t value){REG(0x2180)=(uint8_t)value;REG(0x2180)=value>>8;}
static void dma(uint8_t mode,uint8_t port,uint8_t bank,uint16_t source,uint16_t size){
 REG(0x4300)=mode;REG(0x4301)=port;REG(0x4302)=source;REG(0x4303)=source>>8;REG(0x4304)=bank;REG(0x4305)=size;REG(0x4306)=size>>8;REG(0x420b)=1;
}
static void vram(uint16_t dest,uint8_t bank,uint16_t source,uint16_t size){
 transfer_dest=dest;transfer_bank=bank;transfer_source=source;transfer_size=size;native_vram();
}
void snes_init(void){
 uint16_t i;REG(0x4200)=0;REG(0x4201)=255;REG(0x420c)=0;REG(0x2100)=0x80;
 for(i=0x2101;i<=0x2133;i++)REG(i)=0;
 for(i=0x210d;i<=0x2114;i++){REG(i)=0;REG(i)=0;}
 REG(0x2105)=9;REG(0x2107)=0x61;REG(0x2109)=0x68;
 REG(0x210b)=0;REG(0x210c)=7;REG(0x2101)=0x62;
 vram(0,1,0x8000,BG_BYTES);vram(0x4000,1,0x8000+OBJ_OFFSET,OBJ_BYTES);vram(0x7000,1,0x8000+FONT_OFFSET,FONT_BYTES);
 REG(0x2121)=0;dma(0,0x22,1,0x8000+PAL_OFFSET,512);
 ui_clear();memset(oam,0,sizeof(oam));
 for(i=0;i<128;i++)oam[i*4+1]=240;
 vram(0x6800,0x7f,0x1000,2048);
 /* Full near-code mirror plus the cold overlay, all before display/NMI. */
 REG(0x2181)=0;REG(0x2182)=0x80;REG(0x2183)=0;dma(0,0x80,0,0x8000,32768);
 REG(0x2181)=0;REG(0x2182)=0x20;REG(0x2183)=0;dma(0,0x80,4,0x8000,24576);
 audio_boot();REG(0x212c)=0x15;REG(0x2130)=0;REG(0x2131)=0;
 REG(0x210e)=255;REG(0x210e)=255;REG(0x2112)=255;REG(0x2112)=255;
 (void)REG(0x4210);REG(0x4200)=0x81;last_frame=frame_count;
}
void snes_begin_frame(void){while(async_pending){native_idle();}}
void snes_present(uint16_t *p1,uint16_t *p2){
 if(g.scene==PLAY){
  perf_stage=7;
  async_bg_remaining=bg_dirty?bg_rows:0;async_clusters_remaining=cluster_upload;
  async_camera_x=g.camera_x;async_camera_y=g.camera_y;
  async_hud=ui_full?2:hud_upload?1:0;
  bg_dirty=0;bg_rows=0;cluster_upload=0;hud_upload=0;
  __asm__ volatile("" ::: "memory");async_pending=1;perf_stage=8;
  *p1=REG(0x4218)|((uint16_t)REG(0x4219)<<8);*p2=REG(0x421a)|((uint16_t)REG(0x421b)<<8);
 }else{
  overlay_command=O_PRESENT;overlay_call();*p1=present_pad1;*p2=present_pad2;
 }
}
COLD void snes_present_menu_impl(void){
 perf_stage=7;
 uint16_t now=frame_count,target;
 uint8_t interval=g.settings.speed==0?4:g.settings.speed==2?1:2;
 target=last_frame+interval;
 if((int16_t)(now-target)>=0){if(!native_present_ready())while(frame_count==now){native_idle();}}else while((int16_t)(frame_count-target)<0){native_idle();}
 now=frame_count;last_frame=(uint16_t)(now-target)>interval?now:target;
 perf_stage=8;
 if(bg_dirty){
  uint16_t rows=bg_rows;
  if(rows==65535){vram(0x6000,0x7f,0,4096);now=frame_count;while(frame_count==now){native_idle();}last_frame=frame_count;}
  else {native_bg_rows();if(bg_waited)last_frame=frame_count;}
  bg_dirty=0;bg_rows=0;
 }
 /* Full overlay transfers only when a menu is visible. Gameplay has 4 HUD rows. */
 extern uint8_t ui_full;
 if(cluster_upload)native_clusters();
 if(ui_full)vram(0x6800,0x7f,0x1000,2048);
 else if(hud_upload){vram(0x6800,0x7f,0x1000,256);vram(0x6b40,0x7f,0x1680,128);}
 hud_upload=0;
 native_oam();
 REG(0x212d)=menu_blend?0x11:0;REG(0x2130)=menu_blend?2:0;REG(0x2131)=menu_blend?0x44:0;
 REG(0x210d)=room_preview?0:(uint8_t)g.camera_x;REG(0x210d)=room_preview?0:g.camera_x>>8;
 now=room_preview?65535:g.camera_y-33;REG(0x210e)=(uint8_t)now;REG(0x210e)=now>>8;
 REG(0x2100)=15;while(REG(0x4212)&1){}
 present_pad1=REG(0x4218)|((uint16_t)REG(0x4219)<<8);present_pad2=REG(0x421a)|((uint16_t)REG(0x421b)<<8);
}
