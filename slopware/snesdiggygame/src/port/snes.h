#pragma once
#include <stdint.h>
#define REG(a) (*(volatile uint8_t *)(a))
extern volatile uint16_t frame_count;
extern volatile uint8_t boot_stage,audio_ready;
extern volatile uint8_t perf_stage;
void clear_ui(void);
void fill_ui_panel(void);
void read_view(void);
void draw_view(void);
extern uint8_t view_tiles[256];
extern uint16_t view_index;
extern uint16_t bg_map[1024],ui_map[1024],camera_y;
extern uint8_t oam[544],bg_upload;
extern uint8_t light_upload,light_enabled,ui_full_upload,ui_upload;
void lighting_init(void);
void lighting_render(uint8_t force);
void snes_init(void);
uint16_t snes_present(void);
void render(void);
