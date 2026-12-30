/* Native adapter for the original PutFront water: 16px surface, repeating
   32px body, transparent zero. GBA controller/physics remain unchanged. */
#include "native_water.h"
#include "native_background.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "vdp.h"
#include <limits.h>
#ifdef CS_NATIVE65816
#include "native_core.h"
#include "../audio/game/sfx_cache.h"
#define WATER_POLL() cs_sfx_poll()
#else
#define WATER_POLL() ((void)0)
#endif
extern uint16_t map_buffer_bg2[1024];
uint8_t cs_water_map_dirty,cs_water_map_active;
static uint8_t water_registers_pending;
static int32_t first_row;
static int16_t next_h,next_v;
static const uint16_t map_images[2]={CS_VRAM_BACK_MAP_WORD,CS_VRAM_WATER_MAP_B_WORD};
void cs_water_init(void){
    if(snes_display_enabled){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    cs_background_clear();
    dmaCopyVram(cs_water_tiles,CS_VRAM_BACK_WORD,sizeof(cs_water_tiles));
    LoadCGRam((const unsigned char*)cs_water_palette,CS_BACK_PALETTE*32,32);
    /* B is a water-only suballocation of the background tile area. */
    dmaCopyVram(map_buffer_bg2,CS_VRAM_WATER_MAP_B_WORD,CS_VRAM_BACK_MAP_BYTES);
    cs_water_map_dirty=cs_water_map_active=water_registers_pending=0;
    first_row=INT32_MIN;next_h=next_v=0;cs_water_rows_valid=0;
    cs_vdp_world_layout(1);cs_scroll_defer=1;
    cs_background_loaded=1;
}
void cs_water_prepare(int32_t surface,int32_t camera_x){
    int32_t first;
    uint16_t y,x;
    if(!cs_world_swapped)return;
    /* floor(-surface/8), without negating INT32_MIN. */
    first=-(surface>>3)-((surface&7)!=0);
    if(first!=first_row){
        /* Map row (relative&31) holds water row 'relative', whose content
         * depends on relative alone. With the rows of first_row still in
         * place (cs_water_rows_valid: nothing else wrote the buffer since),
         * only rows not already shown are written: the surface crossing a
         * row rewrote all 32 (about 440k clocks, Almond). */
        int32_t delta=first-first_row;
        uint16_t from=0,to=32;
        if(cs_water_rows_valid&&first_row!=INT32_MIN&&delta>-32&&delta<32){
            if(delta>0)from=(uint16_t)(32-delta);else to=(uint16_t)(-delta);
        }
        for(y=from;y<to;y++){
            int32_t relative=first+y;
            uint16_t base=0;
            uint16_t destination=((uint16_t)relative&31)*32;
            if(relative>=0){
                base=relative<2?25+(uint16_t)relative*4:1+(2+(relative&3))*4;
            }
            for(x=0;x<32;x++)map_buffer_bg2[destination+x]=(CS_BACK_PALETTE<<10)|0x2000|(base?base+(x&3):0);
            WATER_POLL();
        }
        first_row=first;cs_water_map_dirty=1;cs_water_rows_valid=1;
    }
    next_h=(int16_t)((uint16_t)camera_x-SCREEN_HALF_W);
    next_v=(int16_t)(0u-(uint16_t)surface);water_registers_pending=1;
}
void cs_water_hide(void){
    uint16_t i;
    if(!cs_world_swapped||first_row==INT32_MIN)return;
    for(i=0;i<1024;i++)map_buffer_bg2[i]=(CS_BACK_PALETTE<<10)|0x2000;
    first_row=INT32_MIN;next_h=next_v=0;cs_water_rows_valid=0;
    cs_water_map_dirty=water_registers_pending=1;
}
void cs_water_vblank(void){
    uint8_t next;
#ifdef CS_NATIVE65816
    if(cs_core_mode)return; /* Core exclusively owns the swapped BG/map. */
#endif
    if(!cs_world_swapped)return;
    if(!water_registers_pending){if(snes_video_can_upload(256))cs_scroll_commit();return;}
    if(!snes_video_can_upload(cs_water_map_dirty?2304:256))return;
    if(cs_water_map_dirty){
        next=cs_water_map_active^1;
        dmaCopyVram(map_buffer_bg2,map_images[next],CS_VRAM_BACK_MAP_BYTES);
        bgSetMapPtr(1,map_images[next],0);
        cs_water_map_active=next;cs_water_map_dirty=0;
    }
    cs_scroll_commit();
    cs_scroll_defer=0;bgSetScroll(1,next_h,next_v);cs_scroll_defer=1;
    water_registers_pending=0;
}
