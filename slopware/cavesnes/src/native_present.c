#include "common.h"
#include "native_present.h"
#ifdef CS_NATIVE65816
#include "vdp.h"
#include "snes_regs_xc.h"
#include "snes_video.h"
#include "stage.h"
#include "gamemode.h"
#include "tsc.h"
#include "native_background.h"
#include "native_dialogue.h"
#include "native_current.h"
#include "native_fade.h"
#include "native_water.h"
#include "native_sprite_scene.h"

/* During play the game stays one frame ahead of the display: the next update
 * starts while the finished frame waits for its VBlank. An update that takes
 * longer than a field then costs no frame when the ones around it are short.
 * A waiting frame owns the OAM buffer, which only cs_native_sprite_prepare
 * rewrites, and a copy of its scroll position. New sprite art is uploaded in
 * the same VBlank as OAM: the running update may already have given cells of
 * the frame on screen to its own art. While a script runs, the waiting frame
 * is shown before the next command, and before anything touches the dialogue
 * canvas if the frame has new text. A step of a wipe, and a window that has
 * closed, wait in the text map in the same way. */

uint8_t cs_present_late;
uint8_t cs_present_text;
uint16_t cs_present_blank_open;
uint16_t cs_present_overlaps;
static StageMapRuns late_map_runs;
static uint16_t late_bytes;     /* VBlank time the waiting frame needs */
static StageView late_view;

static void present_late(void) {
    if(!snes_video_can_upload(late_bytes)) return;
    if(cs_present_text) cs_console_late_commit();
    cs_present_text=0;
    cs_native_sprite_upload_released();
    cs_present_late=0;cs_present_blank_open=0;
    cs_background_vblank();
    cs_water_vblank();
    cs_current_vblank();
    stage_update_view(&late_view);
    /* Rows queued by the update now running belong to the next frame. */
    stage_upload_map_runs(&late_map_runs);
}

void cs_present_poll(void) {
    if(!(REG_HVBJOY&0x80)) {cs_present_blank_open=1;return;}
    if(!cs_present_blank_open) return;
    if(cs_present_late) present_late();
}

void cs_present_finish(void) {
    if(!cs_present_late) return;
    cs_present_poll();
    while(cs_present_late) {
        /* The VBlank may have begun since the poll: use it, do not wait for
         * the one after it. Pass it only if it showed a frame or is too short. */
        WaitForVBlank(!cs_present_blank_open);
        present_late();
        cs_present_blank_open=0;
    }
}

uint8_t cs_present_blank_usable(void) {
    return cs_present_blank_open && snes_display_enabled && snes_video_can_upload(6144);
}

void cs_present_done(void) {cs_present_blank_open=0;}

uint8_t cs_present_defer(void) {
    uint16_t bytes,map_bytes,text_bytes=0;
    cs_present_poll();
    if(!snes_display_enabled || (cs_fade_mode && cs_dialog_active)) return 0;
    if(!cs_console_idle()) {
        text_bytes=cs_dialog_active?cs_dialog_late_bytes():cs_console_late_bytes();
        if(text_bytes==CS_DIALOG_NOT_LATE) return 0;
    }
    bytes=cs_native_sprite_deferred_bytes();
    if(!bytes) return 0;
    bytes+=text_bytes;
    /* Tile animation and the water map move with the picture. Their sizes here
     * include the time to set up each transfer. */
    if(cs_current_pending) bytes+=384;
    if(cs_water_map_dirty) bytes+=CS_VRAM_BACK_MAP_BYTES+512;
    /* cs_present_finish waits until the frame fits: it must fit some VBlank. */
    if(!snes_video_fits_blank(bytes)) return 0;
    /* So does its part of the map, unless a short NTSC VBlank has no room for
     * both: then it gets what is left. */
    map_bytes=stage_map_take(&late_map_runs);
    if(snes_video_fits_blank(bytes+map_bytes)) bytes+=map_bytes;
    late_bytes=bytes;
    stage_view(&late_view);
    cs_native_sprite_release();
    if(text_bytes) {
        if(cs_dialog_active) cs_present_text=CS_PRESENT_CANVAS;
        else {cs_present_text=CS_PRESENT_MAP;cs_console_release();}
    }
    cs_present_late=1;++cs_present_overlaps;
    cs_present_poll(); /* Already inside a usable VBlank. */
    return 1;
}
#endif
