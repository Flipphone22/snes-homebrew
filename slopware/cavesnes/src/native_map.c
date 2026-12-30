/* GBA pause.c's one-pixel-per-block Map System on native BG3. During this
 * modal screen OBJ tiles are borrowed as a 2bpp bitmap. World maps, stage
 * tiles, dialogue canvases and the OBJ cache in WRAM are retained. */
#ifdef CS_NATIVE65816
#include "native_sprite_direct.h"
#include "native_flash.h"
#include "native_modal_work.h"
#include "native_core.h"
#include "common.h"
#include "native_map.h"
#include "stage.h"
#include "entity.h"
#include "player.h"
#include "gamemode.h"
#include "system.h"
#include "joy.h"
#include "vdp.h"
#include "native_dialogue.h"
#include "native_background.h"
#include "native_inventory.h"
#include "native_obj_cache.h"
#include "snes_video.h"
#include "snes_regs_xc.h"
#include "sfx_cache.h"
#include "data_converted_part1.h"
#include <string.h>

#define MAP_RAM __attribute__((section(".mos.far.bss.map")))
CSModalWork cs_modal_work MAP_RAM;
#define saved_map cs_modal_work.map.map
#define saved_oam cs_modal_work.map.oam
#define row_tiles cs_modal_work.map.scratch.bytes
#define row_map cs_modal_work.map.scratch.words
#define marker_oam cs_modal_work.map.scratch.bytes
static uint16_t saved_colors[5];
/* Modal, once-per-open code: optimise for size so the mostly-C build keeps
   fitting the 6 MiB ROM. The per-block row builder stays speed-optimised. */
#define MAP_COLD __attribute__((minsize))
volatile uint8_t cs_map_active,cs_map_presented;
volatile int16_t cs_map_x,cs_map_y;
volatile uint16_t cs_map_frames,cs_map_opens;
extern uint8_t bg_enabled_state;

/* Same classes as upstream gen_maptile(): non-solid, solid, breakable. */
uint8_t cs_map_color(uint8_t block) {
    switch(block){case 0x01:return 1;case 0x41:return 2;case 0x43:return 3;default:return 0;}
}
static int16_t clamp_origin(int16_t p,uint16_t size,uint16_t screen) {
    if(size<=screen)return (int16_t)((screen/2-size/2)/8*8);
    if(p>0)return 0;
    if(p<(int16_t)(screen-size))return (int16_t)(screen-size);
    return p;
}
void cs_map_center(void) {
    cs_map_x=clamp_origin((SCREEN_HALF_W-sub_to_block(player.x))/8*8,stageWidth,SCREEN_WIDTH);
    cs_map_y=clamp_origin((SCREEN_HALF_H-sub_to_block(player.y))/8*8,stageHeight,SCREEN_HEIGHT);
}
void cs_map_pan(int16_t dx,int16_t dy) {
    cs_map_x=clamp_origin(cs_map_x-dx,stageWidth,SCREEN_WIDTH);
    cs_map_y=clamp_origin(cs_map_y-dy,stageHeight,SCREEN_HEIGHT);
}
/* Columns [first,end) of one bitmap row; the caller clears the row first. */
static void map_row_columns(uint8_t row,uint8_t *tiles,uint8_t first,uint8_t end) {
    uint8_t y;
    /* Same pixels as stage_get_block_type() per block; each map row's block
       pointer and the visible block range are found once per pixel row. */
    for(y=0;y<8;y++) {
        int16_t by=(int16_t)row*8+y-cs_map_y,left=(int16_t)first*8-cs_map_x,right=(int16_t)end*8-cs_map_x;
        const uint8_t *blocks;uint8_t *out;int16_t bx;
        if(by<0 || (uint16_t)by>=stageHeight)continue;
        if(left<0)left=0;
        if(right>(int16_t)stageWidth)right=(int16_t)stageWidth;
        blocks=stageBlocks+stageTable[by];
        for(bx=left;bx<right;bx++) {
            uint16_t px=(uint16_t)(bx+cs_map_x);
            uint8_t c=cs_map_color(stagePXA[blocks[bx]]),bit=0x80u>>(px&7);
            if(!c)continue;
            out=tiles+(px>>3)*16+y*2;
            if(c&1)out[0]|=bit;
            if(c&2)out[1]|=bit;
        }
    }
}
void cs_map_row(uint8_t row,uint8_t *tiles) {
    memset(tiles,0,512);map_row_columns(row,tiles,0,32);
}
MAP_COLD static uint16_t read_color(uint8_t index) {
    uint16_t lo,hi;REG_CGADD=index;lo=REG_CGDATAREAD;hi=REG_CGDATAREAD&127;
    return lo|(hi<<8);
}
MAP_COLD static void snapshot(void) {
    uint16_t i;
    REG_VMAIN=0x80;REG_VMADD=CS_VRAM_TEXT_MAP_WORD;
    /* Prime the buffered VRAM reader before consuming the first word. */
    (void)REG_VMDATAREAD;
    for(i=0;i<896;i++)saved_map[i]=REG_VMDATAREAD;
    REG_OAMADD=0;
    for(i=0;i<544;i++)saved_oam[i]=REG_OAMDATAREAD;
    for(i=0;i<4;i++)saved_colors[i]=read_color(i);
    saved_colors[4]=read_color(129);
}
MAP_COLD static void marker(uint8_t visible) {
    int16_t x=cs_map_x+sub_to_block(player.x)-4,y=cs_map_y+sub_to_block(player.y)-4;
    marker_oam[0]=(uint8_t)x;
    marker_oam[1]=visible&&x>-8&&x<256&&y>-8&&y<224?(uint8_t)y:240;
    marker_oam[512]=x<0?1:0;
    if(!snes_video_can_upload(544))return;
    LoadOAMCopy(marker_oam,0,544);
}
/* An all-zero 2bpp tile just past the bitmap (byte14336, inside the free
   2048 bytes before the marker). Rows not built yet point at it. */
#define MAP_BLANK_TILE 896
/* row_tiles, row_map and marker_oam share one scratch buffer
   (cs_modal_work.map.scratch): each must be consumed before the next is built. */
MAP_COLD static void build_marker_oam(void) {
    uint8_t col;
    /* Live blink changes only coordinates and DMA. */
    memset(marker_oam,0,544);
    /* Keep hidden objects out of the PPU's last visible-line evaluation. */
    for(col=0;col<128;col++)marker_oam[(uint16_t)col*4+1]=240;
    marker_oam[2]=255;marker_oam[3]=0x31;
}
MAP_COLD static void blank_rows(void) {
    uint8_t col,row;
    memset(row_tiles,0,16);dmaCopyVram(row_tiles,MAP_BLANK_TILE*8,16);
    for(col=0;col<32;col++)row_map[col]=MAP_BLANK_TILE;
    for(row=0;row<28;row++)dmaCopyVram(row_map,CS_VRAM_TEXT_MAP_WORD+(uint16_t)row*32,64);
    /* Upload hidden objects while blank, so none shows during the reveal. */
    build_marker_oam();marker(0);
}
/* GBA pause.c do_map() reveals the map one tile row per frame on a visible
   screen. Building all 28 rows with the display off left the screen black
   for up to 1.5 s on large stages. Build each row, then upload it during
   VBlank while the display stays on. */
MAP_COLD static void render(void) {
    uint8_t row,col;
    /* The complete bitmap is14336 bytes, below the16384-byte OBJ area.
       Its last2048 bytes remain free for the marker's4bpp tile. */
    for(row=0;row<28;row++) {
        /* One row is 2,048 block lookups. Service audio every sixteen columns:
           a whole row between polls starved streamed audio (error 12) while
           the C-renderer PAL build drew Labyrinth M. */
        uint8_t part;
        memset(row_tiles,0,512);
        for(part=0;part<32;part+=16){map_row_columns(row,row_tiles,part,part+16);cs_sfx_poll();}
        /* Upload first in the VBlank, then service audio: servicing first
           used up the VBlank and cost a second field per row. The tiles go
           before row_map is filled: both live in the same scratch buffer. */
        do vdp_vsync(); while(!snes_video_can_upload(576));
        dmaCopyVram(row_tiles,(uint16_t)row*256,512);
        for(col=0;col<32;col++)row_map[col]=(uint16_t)row*32+col;
        dmaCopyVram(row_map,CS_VRAM_TEXT_MAP_WORD+(uint16_t)row*32,64);
        cs_sfx_service();
    }
    build_marker_oam();
}
MAP_COLD void do_map(void) {
    uint8_t old_pause=paused,old_display=snes_display_enabled,old_hdma=cs_video_hdma_channels&CS_HDMA_GAME;
    uint16_t colors[4],white=0x7fff,i;
    static const uint8_t marker_tile[32]={0,0,0,0,0x08,0,0x08,0,0x3e,0,0x08,0,0x08,0,0,0};
    static const uint8_t indices[4]={1,9,11,10};
    if(cs_map_active)return;
    /* The map opens inside a gameplay update, whose audio pumps are bounded
       to one checkpoint until the update's service pass. This modal screen
       is not part of the update: release the bound now, or the setup and the
       first row starve streamed audio (error 12, C-renderer PAL, Labyrinth M). */
    cs_sfx_service();
    cs_core_scratch_invalidated();cs_direct_kinds_lost();
    paused=1;cs_map_active=1;cs_map_frames=0;++cs_map_opens;
    vdp_vsync();vdp_set_display(FALSE);cs_hdma_switch(CS_HDMA_GAME,0);REG_TMW=0;
    cs_flash_modal(1);
    snapshot();
    for(i=0;i<4;i++)colors[i]=PAL_Main[indices[i]*2]|((uint16_t)PAL_Main[indices[i]*2+1]<<8);
    LoadCGRam((const unsigned char*)colors,0,8);LoadCGRam((const unsigned char*)&white,258,2);
    dmaCopyVram(marker_tile,0x1ff0,32);
    cs_map_center();blank_rows();bgSetGfxPtr(2,0);bgSetScroll(2,0,0);
    REG_TM=0x14;vdp_vsync();vdp_set_display(TRUE);
    render();marker(1);cs_map_presented=1;
    for(;;) {
        int16_t dx=0,dy=0,old_x=cs_map_x,old_y=cs_map_y;
        /* Observe a fresh input edge; the opening Select must not close it. */
        vdp_vsync();++cs_map_frames;
        if(!(cs_map_frames&15))marker(!(cs_map_frames&16));
        joy_update();system_update();cs_sfx_service();
        if(joy_pressed(btn[cfg_btn_shoot])||joy_pressed(btn[cfg_btn_jump])||joy_pressed(btn[cfg_btn_map]))break;
        if(joy_pressed(BUTTON_LEFT))dx=-16;
        if(joy_pressed(BUTTON_RIGHT))dx=16;
        if(joy_pressed(BUTTON_UP))dy=-16;
        if(joy_pressed(BUTTON_DOWN))dy=16;
        cs_map_pan(dx,dy);
        if(old_x!=cs_map_x || old_y!=cs_map_y) {
            render();marker(!(cs_map_frames&16));
        }
    }
    vdp_set_display(FALSE);cs_map_presented=0;
    /* Rebuild the physical OBJ image from the retained cache. Mark no cache
       rows clean here: any pending gameplay upload must still retire normally. */
    for(i=0;i<16;i++){dmaCopyVram(cs_obj_pixels+i*1024,i*512,1024);cs_sfx_poll();}
    dmaCopyVram(saved_map,CS_VRAM_TEXT_MAP_WORD,sizeof(saved_map));LoadOAMCopy(saved_oam,0,544);
    LoadCGRam((const unsigned char*)saved_colors,0,8);
    LoadCGRam((const unsigned char*)(saved_colors+4),258,2);
    bgSetGfxPtr(2,cs_dialog_visible?CS_VRAM_DIALOG_BASE_WORD:CS_VRAM_FONT_BASE_WORD);bgSetScroll(2,0,0);
    bgSetMainScreen(bg_enabled_state);REG_TMW=cs_inventory_presented?3:0;
    cs_core_restore_window();
    cs_flash_modal(0);
    vdp_vsync();cs_hdma_switch(CS_HDMA_GAME,old_hdma);
    if(old_display)vdp_set_display(TRUE);
    paused=old_pause;cs_map_active=0;
}
#endif
