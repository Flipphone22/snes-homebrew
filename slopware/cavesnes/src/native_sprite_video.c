#include "native_sprite_scene.h"
#include "native_dialogue.h"
#ifdef CS_NATIVE65816
#include "common.h"
#include "initsnes.h"
#include "snes_video.h"
#include "native_obj_cache.h"
#include "native_player_data.h"
#include "data_converted_part1.h"
#include "sfx_cache.h"
#include "native_flash.h"
#include "native_core.h"
#include "native_frontend.h"
#include "native_credits.h"
#include "native_inventory.h"
#include "vdp.h"

extern u8 pal_mode;
extern uint16_t hardware_colors[6][16];
#define PALETTE_BYTES 192u       /* six OBJ palettes from color 144 */

/* Keep this hardware handoff out of the ordinary uploader's entry. Core
   staging happens in the game VBlank hook; only the final map flip belongs
   here, after OAM DMA, before acknowledging the coherent scene. */
void cs_native_sprite_presented(void) {
    if(cs_core_mode)cs_core_commit();
    if(cs_frontend_active)cs_frontend_commit();
    if(cs_inventory_active)cs_inventory_titles_presented();
    if(cs_credits_active)cs_credits_commit();
    cs_native_sprite_phase=CS_SCENE_PRESENTED;
}

uint16_t cs_native_sprite_deferred_bytes(void) {
    uint8_t rows=cs_native_sprite_row_count-cs_native_sprite_row_head;
    uint16_t palette_bytes=cs_native_sprite_palette_dirty?PALETTE_BYTES:0;
    if(cs_native_sprite_phase!=CS_SCENE_PENDING ||
       cs_native_sprite_commit_bytes!=sizeof(cs_native_sprite_oam)+palette_bytes ||
       !cs_native_sprite_platform_ready ||
       cs_flash_pending || cs_flash_visible!=cs_flash_scene_mode ||
       cs_core_mode || cs_frontend_active || cs_inventory_active || cs_credits_active) return 0;
    /* 512: the scroll registers and the setup of OAM and palette. 640: the
     * setup and bookkeeping of a row takes 5,000 clocks, measured. */
    return (uint16_t)rows*(1024+640)+sizeof(cs_native_sprite_oam)+palette_bytes+512;
}
/* The waiting frame's palette is uploaded from the copy made here: the next
 * scene may already be changing cs_native_sprite_colors. */
void cs_native_sprite_release(void) {
    cs_native_sprite_keep_palette();
    cs_native_sprite_phase=CS_SCENE_PRESENTED;
}
void cs_native_sprite_upload_released(void) {
    while(cs_native_sprite_row_head!=cs_native_sprite_row_count) {
        uint8_t row=cs_native_sprite_rows[cs_native_sprite_row_head++];
        dmaCopyVram(cs_obj_pixels+(uint16_t)row*1024,(uint16_t)row*512,1024);
        cs_obj_cache_uploaded(row);
    }
    if(cs_native_sprite_palette_dirty)LoadCGRam((const uint8_t*)hardware_colors,288,PALETTE_BYTES);
    LoadOAMCopy((const uint8_t*)cs_native_sprite_oam,0,sizeof(cs_native_sprite_oam));
}

void cs_native_sprite_upload(void) {
    /* PAL has more than twice the VBlank time of NTSC. */
    uint16_t budget=!snes_display_enabled?16384:pal_mode?6144:2048;
    uint16_t commit_bytes=cs_native_sprite_commit_bytes;
    if(!cs_native_sprite_active || cs_native_sprite_phase!=CS_SCENE_PENDING) return;
    while(cs_native_sprite_row_head<cs_native_sprite_row_count && budget>=1024) {
        uint8_t row=cs_native_sprite_rows[cs_native_sprite_row_head];
        /* Texture rows are safe to stage while old OAM stays pinned. A large
           atomic UI handoff need not fit in this same field: insisting on it
           can prevent even one row from progressing in short NTSC VBlank.
           The independent final preflight below still guards every swap. */
        if(!snes_video_can_upload(1024+commit_bytes)&&
           !snes_video_can_upload(1024+256)) return;
        dmaCopyVram(cs_obj_pixels+(uint16_t)row*1024,(uint16_t)row*512,1024);
        cs_obj_cache_uploaded(row);++cs_native_sprite_row_head;budget-=1024;
        if(!snes_display_enabled) cs_sfx_poll();
    }
    if(cs_native_sprite_row_head!=cs_native_sprite_row_count ||
       !cs_native_sprite_ui_ready || !cs_native_sprite_platform_ready ||
       /* Keep two reservation lines beyond the ordinary transfer/setup
        * guard. UI calls between this check and the last OAM DMA can use
        * nearly all of that old guard on the experimental C compiler. */
       !snes_video_can_upload(cs_native_sprite_commit_total+256)) return;
    if(cs_native_sprite_dialog_bytes) cs_console_commit_reserved();
    if(cs_flash_pending||cs_flash_visible!=cs_flash_scene_mode)cs_flash_commit();
    if(cs_native_sprite_palette_dirty) LoadCGRam((const uint8_t*)cs_native_sprite_colors,288,PALETTE_BYTES);
    LoadOAMCopy((const uint8_t*)cs_native_sprite_oam,0,544);
    cs_native_sprite_presented();
}
void cs_native_sprite_init(void) {
    uint8_t i;
    cs_native_sprite_credits_mode(0);
    cs_obj_cache_reset();
    cs_obj_cache_reserve_cell(0);
    for(i=16;i<36;i++) cs_obj_cache_reserve_cell(i);
    cs_obj_cache_seed(mariogfx,0,256);
    cs_obj_cache_seed(cs_quote_tiles,CS_QUOTE_FIRST_TILE*32,CS_QUOTE_TILE_BYTES);
    dmaCopyVram(cs_obj_pixels,0,16384);
    for(i=0;i<16;i++) cs_obj_cache_uploaded(i);
    cs_native_sprite_clear_scene();
    cs_native_sprite_reset();cs_native_sprite_active=1;
    cs_native_sprite_prepare();cs_native_sprite_upload();cs_native_sprite_begin();
}
void cs_native_sprite_stage(void) {
    uint8_t row;
    if(!cs_native_sprite_active) return;
    /* A forced-blank transition can release old hardware references. Retain
       resident textures across rooms; finish any staged rows before reuse. */
    if(snes_display_enabled) return;
    cs_native_sprite_credits_mode(cs_credits_active);
    for(row=0;row<16;row++) if(cs_obj_dirty_rows&((uint16_t)1<<row)) {
        dmaCopyVram(cs_obj_pixels+(uint16_t)row*1024,(uint16_t)row*512,1024);
        cs_obj_cache_uploaded(row);cs_sfx_poll();
    }
    cs_obj_cache_begin();cs_obj_cache_commit();
    cs_native_sprite_reset();cs_native_sprite_prepare();cs_native_sprite_upload();cs_native_sprite_begin();
}
#else
void cs_native_sprite_init(void) {}
void cs_native_sprite_stage(void) {}
void cs_native_sprite_upload(void) {}
#endif
