#include "snes.h"
#include "../game.h"
#include "../assets/graphics.h"
#include "../../audio/host/audio.h"
#include "../assets/lighting.h"
#include <string.h>

volatile uint16_t frame_count;
volatile uint8_t boot_stage;
uint16_t bg_map[1024],ui_map[1024],camera_y;
uint8_t oam[544],bg_upload,ui_full_upload,ui_upload;
static uint16_t last_frame;

uint8_t world_read(uint16_t i) {
    REG(0x2181)=(uint8_t)i;REG(0x2182)=(uint8_t)(i>>8);REG(0x2183)=1;
    return REG(0x2180);
}
void world_write(uint16_t i,uint8_t t) {
    REG(0x2181)=(uint8_t)i;REG(0x2182)=(uint8_t)(i>>8);REG(0x2183)=1;
    REG(0x2180)=t;
}
static void dma(uint8_t mode,uint8_t port,uint8_t bank,uint16_t source,uint16_t size) {
    REG(0x4300)=mode;REG(0x4301)=port;REG(0x4302)=(uint8_t)source;
    REG(0x4303)=source>>8;REG(0x4304)=bank;REG(0x4305)=(uint8_t)size;
    REG(0x4306)=size>>8;REG(0x420b)=1;
}
static void vram(uint16_t dest,uint8_t bank,uint16_t source,uint16_t size) {
    REG(0x2115)=0x80;REG(0x2116)=(uint8_t)dest;REG(0x2117)=dest>>8;
    dma(1,0x18,bank,source,size);
}
void snes_init(void) {
    uint16_t i;
    REG(0x4200)=0;REG(0x420c)=0;REG(0x2100)=0x80;
    boot_stage=1;
    for(i=0x2101;i<=0x2133;i++)REG(i)=0;
    for(i=0x210d;i<=0x2114;i++){REG(i)=0;REG(i)=0;}
    REG(0x2130)=0x02;REG(0x2131)=0;REG(0x2132)=0xe0;
    REG(0x2105)=9; // Mode 1, BG3 high priority for HUD and menus.
    REG(0x2107)=0x60; // BG1 map at VRAM word $6000.
    REG(0x2108)=0x68; // BG2 mask map at $6800, separate from main-screen BGs.
    REG(0x2109)=0x64; // BG3 map at $6400.
    REG(0x210b)=0x20; // BG1 chars at $0000, BG2 gradient chars at $2000.
    // OBJ at VRAM word $4000, font at $7000. OBSEL base units: 16 KiB.
    REG(0x2101)=2;REG(0x210c)=7;
    vram(0,2,0x8400,BG_BYTES);
    vram(0x4000,2,0x8400+OBJ_OFFSET,OBJ_BYTES);
    vram(0x7000,2,0x8400+FONT_OFFSET,FONT_BYTES);
    vram(0x2000,10,0x8000,LIGHT_GFX_BYTES);
    lighting_init();vram(0x6800,0x7f,0x5000,2048);
    REG(0x2121)=0;dma(0,0x22,2,0x8400+PAL_OFFSET,512);
    memset(bg_map,0,sizeof(bg_map));memset(ui_map,0,sizeof(ui_map));
    memset(oam,0,sizeof(oam));for(i=0;i<128;i++)oam[i*4+1]=240;
    vram(0x6000,0,(uint16_t)bg_map,2048);vram(0x6400,0,(uint16_t)ui_map,2048);
    REG(0x2102)=0;REG(0x2103)=0;dma(0,4,0,(uint16_t)oam,544);
    boot_stage=2;audio_boot();boot_stage=3;
    REG(0x212c)=0x15; // BG1, BG3 and OBJ.
    REG(0x212d)=0x02; // Only BG2 on the subscreen, used for subtraction.
    (void)REG(0x4210);REG(0x4200)=0x81; // NMI + auto joypad.
    last_frame=frame_count;boot_stage=4;
}
uint16_t snes_present(void) {
    uint16_t scroll,pad;
    // Produce a 30 Hz game tick. Transfers start at a fresh VBlank even if
    // rendering exceeded budget; never write VRAM during active display.
    if((uint16_t)(frame_count-last_frame)>=2) {
        uint16_t now=frame_count;
        while(frame_count==now){}
    } else while((uint16_t)(frame_count-last_frame)<2){}
    last_frame=frame_count;
    if(bg_upload){
        vram(0x6000,0,(uint16_t)bg_map,2048);bg_upload=0;
        // A transition needing all three full maps spans two VBlanks. Ordinary
        // play uploads only HUD rows and fits BG1 + BG2 + UI + OAM in one.
        if(light_upload&&ui_full_upload&&ui_upload) {
            uint16_t now=frame_count;while(frame_count==now){}last_frame=frame_count;
        }
    }
    if(light_upload){vram(0x6800,0x7f,0x5000,2048);light_upload=0;}
    if(ui_upload) {
      if(ui_full_upload)vram(0x6400,0,(uint16_t)ui_map,2048);
      else {
        vram(0x6400,0,(uint16_t)ui_map,192);
        vram(0x64e0,0,(uint16_t)(ui_map+7*32),64);
        vram(0x6700,0,(uint16_t)(ui_map+24*32),256);
      }
      ui_upload=0;
    }
    REG(0x2102)=0;REG(0x2103)=0;dma(0,4,0,(uint16_t)oam,544);
    scroll=(camera_y-1)&255;
    REG(0x210e)=(uint8_t)scroll;REG(0x210e)=scroll>>8;
    scroll=((camera_y&15)-1)&255;
    REG(0x2110)=(uint8_t)scroll;REG(0x2110)=scroll>>8;
    REG(0x2131)=light_enabled?0x81:0; // Subtract BG2 from BG1 only.
    REG(0x2112)=255;REG(0x2112)=255; // Align HUD at y=0.
    REG(0x2100)=15;
    while(REG(0x4212)&1){}
    pad=REG(0x4218);pad|=(uint16_t)REG(0x4219)<<8;
    return pad;
}
