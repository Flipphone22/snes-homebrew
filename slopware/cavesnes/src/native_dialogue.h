#ifndef CS_NATIVE_DIALOGUE_H
#define CS_NATIVE_DIALOGUE_H
#include <stdint.h>
#define CS_DIALOG_WIDTH 208
#define CS_DIALOG_HEIGHT 64
#define CS_DIALOG_TILES 208
extern uint8_t cs_dialog_active,cs_dialog_visible,cs_dialog_top;
extern uint16_t cs_dialog_commits;
void cs_dialog_init(void);
extern const uint8_t cs_dialog_font[1152],cs_dialog_widths[96];
extern const uint8_t cs_dialog_frame[160],cs_dialog_frame_pal[9];
/* cs_dialog_frame_pal for constant tables; convert_dialogue_assets.py checks it. */
#define CS_DIALOG_FRAME_PAL(frame) ((frame)<5?5u:6u)
/* No one has written to scr_txt_font_map since consoleClear. */
extern uint8_t cs_text_map_blank;
extern const uint16_t cs_dialog_palettes[12];
void cs_dialog_open(uint8_t top);
void cs_dialog_close(void);
void cs_dialog_portrait(uint8_t enabled);
void cs_dialog_layout_wait(void);
void cs_dialog_layout_scene(uint16_t frame);
uint8_t cs_dialog_can_swap(uint16_t frame);
uint16_t cs_dialog_atomic_bytes(uint16_t frame);
uint8_t cs_dialog_scene_presented(uint16_t frame);
void cs_dialog_layout_done(void);
void cs_dialog_clear(void);
int16_t cs_dialog_glyph(int16_t x,int16_t y,uint8_t c);
void cs_dialog_erase(int16_t x,int16_t y,uint8_t width,uint8_t height);
void cs_dialog_scroll(uint8_t pixels);
void cs_dialog_vblank(void);
#define CS_DIALOG_NOT_LATE 0xffffu
uint16_t cs_dialog_late_bytes(void);
void cs_dialog_late_commit(void);
/* Foreground planning before each upload field, including forced-blank loops. */
void cs_dialog_prepare(void);
void cs_dialog_map_changed(void);
void cs_dialog_wipe_changed(void);
/* Internal scene-upload contract: caller reserves the full combined DMA. */
void cs_dialog_commit_reserved(void);
void cs_console_commit_reserved(void);
#ifdef CS_NATIVE65816
uint16_t cs_console_late_bytes(void);
void cs_console_release(void);
void cs_console_late_commit(void);
#endif
#endif
