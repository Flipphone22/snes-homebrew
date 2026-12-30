/* Source background pictures on an independent SNES BG2 palette and map.
 * Stage loads run forced blank; per-frame scrolling performs register writes.
 * Keep ordinary C divisions and the GBA camera/auto-scroll behavior. */
#include "native_background.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "vdp.h"
#include "snes_regs_xc.h"
#include <string.h>
#ifdef CS_NATIVE65816
#include "native_core.h"
#endif
uint16_t cs_background_backdrop;
uint8_t cs_background_loaded;
extern uint16_t map_buffer_bg2[1024];
extern uint8_t cs_water_rows_valid; /* src/native_water.h */
extern int16_t backScrollTable[32];
extern uint16_t backScrollTimer;
uint8_t cs_background_hdma_tables[2][13];
uint8_t cs_background_hdma_active,cs_background_hdma_pending;
#ifdef CS_NATIVE65816
void cs_hdma_switch(uint8_t off,uint8_t on) {
    volatile uint8_t *const audio_lock=(volatile uint8_t *)(uint32_t)0x0308;
    uint8_t saved_lock=*audio_lock,channels;
    *audio_lock=1;
    channels=(cs_video_hdma_channels&(uint8_t)~off)|on;
    cs_video_hdma_channels=channels;REG_HDMAEN=channels;
    *audio_lock=saved_lock;
}
#else
uint8_t cs_video_hdma_channels;
void cs_hdma_switch(uint8_t off,uint8_t on) {
    cs_video_hdma_channels=(cs_video_hdma_channels&(uint8_t)~off)|on;
    REG_HDMAEN=cs_video_hdma_channels;
}
#endif
static uint8_t sky_type;
static void sky_prepare(uint16_t timer) {
    uint8_t *table=cs_background_hdma_tables[cs_background_hdma_active^1];
    uint8_t band;
    uint16_t offsets[4];
    offsets[0]=30;offsets[1]=timer>>1;offsets[2]=timer;offsets[3]=(uint16_t)(timer*2u);
    table[0]=sky_type==1?88:89;table[3]=sky_type==1?22:34;
    table[6]=sky_type==1?31:22;table[9]=sky_type==1?83:79;
    for(band=0;band<4;band++) {
        table[band*3+1]=(uint8_t)offsets[band];
        table[band*3+2]=(uint8_t)(offsets[band]>>8);
    }
    table[12]=0;cs_background_hdma_pending=1;
}
void cs_background_vblank(void) {
    uint8_t next;uint32_t address;
    if(cs_world_swapped)return; /* Water owns the coherent scroll/map commit. */
    /* Reserve the same conservative setup time as a small image transfer;
       zero is deliberately rejected by the shared DMA-window predicate. */
    if((!cs_background_hdma_pending&&!cs_scroll_defer)||!snes_video_can_upload(256))return;
    cs_scroll_commit();
    if(!cs_background_hdma_pending)return;
    next=cs_background_hdma_active^1;
    address=(uint32_t)(uintptr_t)cs_background_hdma_tables[next];
    if((address&65535u)>65523u){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    /* SDK bulk DMA uses channel 0. Channel 7 belongs to this BG2 effect.
       Mode 2 writes low/high bytes to the same write-twice scroll register. */
    cs_hdma_switch(0x80,0);
    REG_DMAP7=2;REG_BBAD7=0x0f;
    REG_A1T7=(uint16_t)address;REG_A1B7=(uint8_t)(address>>16);
    cs_scroll_defer=0;bgSetScroll(1,30,0);cs_scroll_defer=1;
    cs_background_hdma_active=next;cs_background_hdma_pending=0;
    cs_hdma_switch(0,0x80);
}
static void sky_stop(void) {
    cs_hdma_switch(0x80,0);
    cs_scroll_commit();cs_scroll_defer=0;
    sky_type=0;cs_background_hdma_pending=0;
}
void cs_background_clear(void) {
    static const uint8_t blank[32]={0};uint16_t i;
    if(snes_display_enabled){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    sky_stop();
    cs_vdp_world_layout(0);
    cs_background_loaded=0;cs_background_backdrop=0;
    for(i=0;i<1024;i++)map_buffer_bg2[i]=CS_BACK_PALETTE<<10;
    cs_water_rows_valid=0;
    dmaCopyVram(blank,CS_VRAM_BACK_WORD,32);
    dmaCopyVram(map_buffer_bg2,CS_VRAM_BACK_MAP_WORD,CS_VRAM_BACK_MAP_BYTES);
    LoadCGRam((const unsigned char*)&cs_background_backdrop,0,2);
    bgSetScroll(1,0,0);
}
uint8_t cs_background_load(uint8_t id) {
    const CSNativeBackground *bg;
    if(id>=17)return 0;
    bg=&cs_backgrounds[id];
    if(!bg->tiles)return 0; /* Rising water still has its own pending path. */
    if(snes_display_enabled||!bg->tile_bytes||bg->tile_bytes>CS_VRAM_BACK_BYTES){cs_video_faults|=CS_VIDEO_LAYOUT;return 0;}
    sky_stop();
    cs_vdp_world_layout(0);
    dmaCopyVram(bg->tiles,CS_VRAM_BACK_WORD,bg->tile_bytes);
    memcpy(map_buffer_bg2,bg->map,CS_VRAM_BACK_MAP_BYTES);cs_water_rows_valid=0;
    dmaCopyVram(map_buffer_bg2,CS_VRAM_BACK_MAP_WORD,CS_VRAM_BACK_MAP_BYTES);
    LoadCGRam((const unsigned char*)bg->palette,CS_BACK_PALETTE*32,32);
    cs_background_backdrop=bg->palette[0];
    LoadCGRam((const unsigned char*)&cs_background_backdrop,0,2);
    bgSetScroll(1,0,0);cs_background_loaded=1;
    if(bg->type==1||bg->type==5) {
        sky_type=bg->type;backScrollTimer=0;sky_prepare(0);cs_background_vblank();
    }
    return 1;
}
void cs_background_scroll(uint8_t type,int16_t x,int16_t y) {
#ifdef CS_NATIVE65816
    if(cs_core_mode)return; /* Black Space BG is a presented boss snapshot. */
#endif
    if(type==0) {
        bgSetScroll(1,(int16_t)(x/4)-SCREEN_HALF_W,(int16_t)(y/4)-SCREEN_HALF_H);
    } else if(type==3) {
        backScrollTable[0]=(uint16_t)backScrollTable[0]-2u;
        vdp_hscroll(VDP_PLAN_B,backScrollTable[0]);
    } else if((type==1||type==5)&&sky_type==type) {
        ++backScrollTimer;sky_prepare(backScrollTimer);
        vdp_vscroll(VDP_PLAN_B,0);
    }
}
