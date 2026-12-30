/* Original FLA blink timing, with a white backdrop behind the retained
 * carets/HUD/dialogue. Native scene preparation omits covered world OBJs.
 * Fixed-color addition supplies white without changing any source palette. */
#ifdef CS_NATIVE65816
#include "native_flash.h"
#include "native_sprite_scene.h"
#include "native_inventory.h"
#include "native_cross.h"
#include "native_background.h"
#include "snes_video.h"
#include "snes_regs_xc.h"
extern uint8_t paused,bg_enabled_state;
uint8_t cs_flash_active,cs_flash_count,cs_flash_pending,cs_flash_visible;
uint8_t cs_flash_presented_count;
uint8_t cs_flash_scene_mode;
uint16_t cs_flash_starts,cs_flash_commits;
static uint16_t request,prepared;
static uint8_t prepared_count,modal_white;
static uint8_t tables[2][16],visible_table,prepared_table;
void cs_flash_init(void) {
    cs_flash_active=cs_flash_count=cs_flash_pending=cs_flash_visible=0;
    cs_flash_presented_count=prepared_count=modal_white=0;
    cs_flash_scene_mode=cs_cross_enabled=visible_table=prepared_table=0;
    request=prepared=cs_flash_starts=cs_flash_commits=0;
    REG_CGWSEL=0;REG_CGADSUB=0x20;REG_COLDATA=0xe0;
}
void cs_flash_update(void) {
    if(!cs_flash_active||cs_flash_pending||paused||cs_inventory_active)return;
    ++cs_flash_count;
    if(cs_flash_active==2){if(!cs_cross_step())cs_flash_active=0;}
    else if(cs_flash_count>20)cs_flash_active=0;
    cs_flash_pending=1;++request;
}
void cs_flash_begin(void) {
    cs_flash_active=1;cs_flash_count=cs_flash_pending=0;++cs_flash_starts;
    cs_flash_update();
}
void cs_flash_cross_begin(int32_t x,int32_t y) {
    cs_cross_start(x,y);cs_flash_active=2;
    cs_flash_count=cs_flash_pending=0;++cs_flash_starts;cs_flash_update();
}
void cs_flash_reset(void) {
    if(!cs_flash_active&&!cs_flash_pending&&!cs_flash_visible)return;
    cs_flash_active=cs_flash_count=0;cs_flash_pending=1;++request;
}
void cs_flash_prepare(void) {
    cs_native_sprite_flash=cs_flash_active==1&&((cs_flash_count/2)%2)&&!cs_inventory_active;
    cs_cross_enabled=cs_flash_active==2&&!cs_inventory_active;
    cs_flash_scene_mode=cs_cross_enabled?2:cs_native_sprite_flash;
    if(cs_cross_enabled){cs_cross_prepare_frame();prepared_table=visible_table^1;cs_cross_table(tables[prepared_table]);}
    prepared=request;prepared_count=cs_flash_count;
}
static void apply(uint8_t white) {
    uint32_t address;uint8_t old=cs_flash_visible;
    cs_flash_visible=white;
    if(white==2||old==2) {
    cs_hdma_switch(CS_CROSS_HDMA_MASK,0);
    REG_WOBJSEL=0;REG_CGWSEL=0;REG_CGADSUB=0x20;
    if(white==2) {
        address=(uint32_t)(uintptr_t)tables[visible_table];
        REG_DMAP4=1;REG_BBAD4=0x28;REG_A1T4=(uint16_t)address;REG_A1B4=(uint8_t)(address>>16);
        REG_WH2=tables[visible_table][1];REG_WH3=tables[visible_table][2];
        REG_WOBJSEL=0x80;REG_WOBJLOG=0;REG_CGWSEL=0x10;REG_CGADSUB=0x23;
        cs_hdma_switch(0,CS_CROSS_HDMA_MASK);
    }
    }
    REG_COLDATA=white?0xff:0xe0;
    bgSetMainScreen(bg_enabled_state);
}
void cs_flash_commit(void) {
    if(cs_flash_scene_mode==2)visible_table=prepared_table;
    if(cs_flash_visible!=cs_flash_scene_mode||cs_flash_scene_mode==2)apply(cs_flash_scene_mode);
    if(cs_flash_pending&&prepared==request&&!cs_inventory_active) {
        cs_flash_pending=0;cs_flash_presented_count=prepared_count;++cs_flash_commits;
    }
}
void cs_flash_modal(uint8_t suspend) {
    /* Map System owns a forced-blank transition and a private modal loop. */
    if(suspend){modal_white=cs_flash_visible;apply(0);}
    else apply(modal_white);
}
#endif
