#ifndef CS_NATIVE_CORE_H
#define CS_NATIVE_CORE_H
#include <stdint.h>
#define CS_CORE_HDMA_CHANNEL 3u
#define CS_CORE_HDMA_MASK 0x08u
extern uint8_t cs_core_mode,cs_core_visible,cs_core_font_borrowed;
extern uint8_t cs_core_scene_active,cs_core_upload_pending;
extern uint8_t cs_core_last_error;
extern uint16_t cs_core_commits,cs_core_fallbacks,cs_core_cache_failures,cs_core_waits;
extern uint16_t cs_core_visible_pose;
extern uint16_t cs_core_map_word;
extern uint8_t cs_core_visible_variant;
extern uint8_t cs_core_visible_tint;
extern int16_t cs_core_visible_x,cs_core_visible_y;
uint8_t cs_core_stage_end(void);
void cs_core_stage_init(uint16_t stage);
uint8_t cs_core_plan_begin(void);
uint8_t cs_core_plan_job(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height,uint8_t priority);
void cs_core_plan_finish(void);
uint8_t cs_core_skip(uint8_t flags);
void cs_core_service(void);
/* Hardware transaction boundaries: keep the Black Space setup out of the
   ordinary scene uploader's VBlank prologue, including under full LTO. */
__attribute__((noinline)) void cs_core_upload(void);
uint8_t cs_core_ready(void);
uint16_t cs_core_atomic_bytes(void);
__attribute__((noinline)) void cs_core_commit(void);
uint8_t cs_core_waiting(void);
uint8_t cs_core_screen_layers(uint8_t layers);
void cs_core_scratch_invalidated(void);
void cs_core_restore_window(void);
void cs_console_restore_font(void);
extern uint8_t cs_console_font2[1536];
#endif
