#ifndef CS_NATIVE_SPRITE_SCENE_H
#define CS_NATIVE_SPRITE_SCENE_H
#include <stdint.h>
struct Entity;
enum { CS_SCENE_COLLECT=0,CS_SCENE_PENDING=1,CS_SCENE_BLOCKED=2,CS_SCENE_IDLE=3,CS_SCENE_PRESENTED=4 };
extern uint8_t cs_native_sprite_active,cs_native_sprite_phase;
extern uint8_t cs_native_sprite_flash;
extern uint8_t cs_native_sprite_ui_ready;
extern uint8_t cs_native_sprite_platform_ready;
void cs_native_sprite_group_begin_world_effect(uint8_t priority);
/* The OAM buffer and the staged objects lie in the first 8 KiB, which bank 0
 * shows too: cs_direct_publish copies between them by way of the stack and the
 * direct page. The sections' places are in tools/audio/build_game_integration.py. */
#ifdef CS_NATIVE65816
#define CS_LOW_RAM(name) __attribute__((section(".lowram." name)))
#else
#define CS_LOW_RAM(name)
#endif
extern uint8_t cs_native_sprite_oam[544];
extern uint16_t cs_native_sprite_colors[6][16];
extern uint8_t cs_native_sprite_rows[16],cs_native_sprite_row_head,cs_native_sprite_row_count;
extern uint8_t cs_native_sprite_palette_dirty;
extern uint16_t cs_native_sprite_commit_bytes,cs_native_sprite_dialog_bytes,cs_native_sprite_commit_total;
extern uint16_t cs_native_sprite_frames,cs_native_sprite_holds,cs_native_sprite_dropped;
extern uint16_t cs_native_sprite_reused,cs_native_sprite_reuse_moved;
extern uint16_t cs_native_sprite_animation_reused;
extern uint16_t cs_native_sprite_hud_reused,cs_native_sprite_hud_parts_reused;
uint8_t cs_native_sprite_hud_prefix(void);
uint8_t cs_native_sprite_repeat_hud(void);
uint8_t cs_native_sprite_hud_patch_begin(void);
void cs_native_sprite_hud_patch(uint16_t sprite,uint16_t frame,int16_t x,int16_t y);
void cs_native_sprite_hud_patch_seek(uint8_t k);
#ifdef CS_NATIVE_ASM_HOTSPOTS
void cs_native_sprite_hud_show(uint8_t k,uint16_t sprite,uint16_t frame);
void cs_native_sprite_hud_slide(uint8_t k,uint8_t count,int16_t by);
#endif
uint8_t cs_native_sprite_hud_tile(uint8_t k,uint16_t sprite,uint16_t frame,uint8_t m);
void cs_native_sprite_hud_tile_learn(uint8_t k,uint8_t m);
uint8_t cs_native_sprite_can_hide(void);
void cs_native_sprite_fixed_hide(uint8_t id);
uint8_t cs_native_sprite_job_mark(void);
void cs_native_sprite_hide_since(uint8_t mark);
uint8_t cs_native_sprite_hud_patch_end(void);
extern uint16_t cs_native_sprite_palette_failures,cs_native_sprite_missing;
extern volatile uint16_t cs_native_sprite_last_type;
void cs_native_sprite_begin(void);
void cs_native_sprite_group_begin(uint8_t priority);
/* Preserve resource importance while placing world-only high-priority jobs
   below foreground water. HUD/carets/popups retain their hardware priority. */
void cs_native_sprite_group_begin_world(uint8_t priority);
void cs_native_sprite_water(uint8_t enabled);
void cs_native_sprite_group_end(void);
void cs_native_sprite_credits_mode(uint8_t enabled);
void cs_native_sprite_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height);
/* Same contract for a sprite and frame known to be valid. */
/* group_world of cs_native_sprite_group_begin_world_effect. */
#define CS_NATIVE_GROUP_WORLD_EFFECT 0x40u
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* One sprite in a group of its own at priority 3 (direct_hotspots.S). */
void cs_direct_effect(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t world);
void cs_direct_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height);
#define cs_native_sprite_frame_world cs_direct_frame
#else
#define cs_native_sprite_frame_world cs_native_sprite_frame
#endif
void cs_native_sprite_fixed(uint8_t id,int16_t x,int16_t y,uint8_t priority,uint8_t hflip,uint8_t vflip,uint16_t tile,uint8_t palette,uint8_t large);
void cs_native_sprite_prepare(void);
void cs_native_sprite_wait_presented(void);
void cs_native_sprite_committed(void);
void cs_native_sprite_keep_palette(void);
/* Late-frame overlap (native_present.c). The VBlank bytes a prepared scene
 * needs, or zero if it needs more than OAM and at most two rows of art. */
uint16_t cs_native_sprite_deferred_bytes(void);
/* Let the next scene be collected while this one waits for its VBlank. */
void cs_native_sprite_release(void);
/* Upload the released scene; the caller has checked that it fits. */
void cs_native_sprite_upload_released(void);
void cs_native_sprite_clear_scene(void); /* once, at power-on */
void cs_native_sprite_reset(void);
void cs_native_sprite_entity(const struct Entity *e,int16_t x,int16_t y);
void cs_native_sprite_entity_init(struct Entity *e);
uint16_t cs_native_cast_type(uint8_t index);
void cs_native_sprite_init(void);
void cs_native_sprite_stage(void);
void cs_native_sprite_upload(void);
#endif
