/* Native inventory presentation. BG3 owns text/frame; window1 masks world
 * BGs inside the panel and leaves its OBJ icons in front. HDMA5 is separate
 * from sound HDMA1, 2 and 6, DMA0 and sky HDMA7. */
#include "common.h"
#include "native_inventory.h"
#include "native_dialogue.h"
#include "native_fade.h"
#include "native_sprite_scene.h"
#include "native_sprite_data.h"
#include "native_background.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "snes_regs_xc.h"
#include "player.h"
#include "weapon.h"
#include "system.h"
#include "window.h"
#include "vdp.h"
#include "sfx_cache.h"
uint8_t cs_inventory_active,cs_inventory_presented;
static uint8_t title_remaining,title_staged;
static void glyph(uint16_t *map,uint8_t x,uint8_t y,uint8_t glyph) {
    map[(uint16_t)y*32+x]=(CS_VRAM_MENU_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+glyph+(7u<<10);
}
static void number(uint16_t *map,uint8_t x,uint8_t y,uint16_t value) {
    if(value>999)value=999;
    if(value>=100)glyph(map,x,y,value/100);
    if(value>=10)glyph(map,x+1,y,(value/10)%10);
    glyph(map,x+2,y,value%10);
}
void cs_inventory_init(void) {
    cs_inventory_active=cs_inventory_presented=0;
    title_remaining=0;title_staged=255;
    dmaCopyVram(cs_inventory_glyphs,CS_VRAM_MENU_WORD,sizeof(cs_inventory_glyphs));
    LoadCGRam((const unsigned char*)cs_inventory_palette,56,8);
}
void cs_inventory_map(uint16_t *map) {
    uint8_t row,col,i;
    if(!cs_inventory_active)return;
    for(row=0;row<20;row++)for(col=0;col<28;col++) {
        uint8_t frame=row==0?(col==0?0:col==27?2:1):row==19?(col==0?6:col==27?8:7):(col==0?3:col==27?5:4);
        map[(uint16_t)row*32+col+2]=(CS_VRAM_DIALOG_FRAME_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+frame+((uint16_t)cs_dialog_frame_pal[frame]<<10);
    }
    for(i=0;i<MAX_WEAPONS;i++)if(playerWeapon[i].type) {
        Weapon *w=&playerWeapon[i];uint8_t x=4+i*5;
        if(w->maxammo) {number(map,x+1,5,w->ammo);number(map,x+1,6,w->maxammo);glyph(map,x,6,12);}
        else {glyph(map,x+2,5,13);glyph(map,x+3,5,13);glyph(map,x+2,6,13);glyph(map,x+3,6,13);}
        glyph(map,x,7,10);glyph(map,x+1,7,11);glyph(map,x+2,7,w->level<10?w->level:9);
    }
    {uint8_t x,y,w,h;
     if(selectedItem<0){x=3+(selectedItem+6)*5;y=2;w=4;h=5;}
     else {x=3+(selectedItem%6)*4;y=10+(selectedItem/6)*2;w=4;h=2;}
     glyph(map,x,y,14);glyph(map,x+w,y,15);glyph(map,x,y+h,16);glyph(map,x+w,y+h,17);}
}
static void sprite(uint16_t id,uint16_t frame,int16_t x,int16_t y) {
    cs_native_sprite_frame(id,cs_native_sprites[id].first+frame,x,y,0,0,0);
}
void cs_inventory_draw(void) {
    uint8_t i,offset=title_remaining?title_remaining-1:0;int16_t x,y;
    title_staged=title_remaining?offset:255;
    cs_native_sprite_group_begin(3);
    sprite(cfg_language==LANG_JA?CS_SPR_MenuArmsJ:CS_SPR_MenuArmsE,0,32,8+offset);
    sprite(cfg_language==LANG_JA?CS_SPR_MenuItemsJ:CS_SPR_MenuItemsE,0,32,72+offset);
    if(selectedItem<0){x=32+(selectedItem+6)*40;y=24;}
    else {x=32+(selectedItem%6)*32;y=88+(selectedItem/6)*16;}
    sprite(CS_SPR_Pointer,0,x-15,y);
    for(i=0;i<MAX_WEAPONS;i++)if(playerWeapon[i].type&&playerWeapon[i].type<WEAPON_COUNT)
        sprite(CS_SPR_ArmsImage,playerWeapon[i].type,32+i*40,24);
    for(i=0;i<MAX_ITEMS;i++)if(playerInventory[i]&&playerInventory[i]<40)
        sprite(ITEM_PAL[playerInventory[i]]?CS_SPR_ItemImageG:CS_SPR_ItemImage,playerInventory[i],32+(i%6)*32,88+(i/6)*16);
    sprite(CS_SPR_WindowCorner,0,16,152);
    cs_native_sprite_group_end();
}
/* The original CampLoop starts headings eight pixels low, then decrements
 * before drawing. A deferred/replayed scene must not consume another step. */
void cs_inventory_titles_presented(void) {
    if(cs_inventory_active && title_remaining && title_staged==title_remaining-1) {
        title_remaining=title_staged;title_staged=255;
    }
}
void cs_inventory_prepare_window(void) {
    uint32_t address;
    /* This dedicated channel is disabled and TMW is zero. Configure it in
       foreground; only the enable writes belong to the atomic UI handoff. */
    if(cs_inventory_presented)return;
    title_remaining=8;title_staged=255;
    address=(uint32_t)(uintptr_t)cs_inventory_window;
    if((cs_video_hdma_channels&0x20)||(address&65535u)>64512u){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    REG_W12SEL=0x22;
    REG_DMAP5=1;REG_BBAD5=0x26;REG_A1T5=(uint16_t)address;REG_A1B5=(uint8_t)(address>>16);
    REG_WH0=cs_inventory_window[1];REG_WH1=cs_inventory_window[2];
}
void cs_inventory_commit(void) {
    if(cs_inventory_active==cs_inventory_presented)return;
    /* Open/close follows the upstream forced-blank transition. Start HDMA
       during a new blank so its internal table pointer initializes normally. */
    if(snes_display_enabled){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    vdp_vsync();
    cs_fade_inventory_palette(cs_inventory_active);
    REG_TMW=cs_inventory_active?3:0;cs_hdma_switch(0x20,cs_inventory_active?0x20:0);
    cs_inventory_presented=cs_inventory_active;
}
void cs_inventory_begin_transition(void) {
    vdp_vsync();vdp_set_display(FALSE);
    cs_dialog_layout_done();
    /* The old menu and the world need not fit in the OBJ cache together.
       Forced blank releases old hardware pins without changing world maps. */
    cs_native_sprite_stage();
}
void cs_inventory_finish_transition(void) {
    cs_native_sprite_prepare();
    while(!cs_dialog_can_swap(cs_native_sprite_frames+1)) {
        cs_dialog_prepare();
        cs_dialog_vblank();cs_sfx_poll();
    }
    cs_native_sprite_upload();
    /* Leave PRESENTED for the normal end-of-frame cache bookkeeping. */
    vdp_vsync();vdp_set_display(TRUE);
}
