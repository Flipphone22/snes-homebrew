#pragma once
#include <stdint.h>
#ifdef SNES
#define COLD __attribute__((section(".overlay.text"),noinline,used))
#else
#define COLD
#endif
enum { O_PROGRESS, O_INPUT, O_DRAW, O_LOAD_MAP, O_START, O_SAVE_LOAD, O_SAVE_FLUSH, O_STEP, O_PRESENT, O_CROWD, O_DEVIL_SHOT, O_BULLET_STEP };
extern uint8_t overlay_command;
extern uint16_t overlay_arg,menu_pad[2];
void overlay_call(void);
void game_menu_step(uint16_t p1,uint16_t p2);
void game_render_menu(void);
void save_load(void);
void save_flush(void);
COLD void game_start_impl(void);
COLD void progression_impl(void);
COLD void menu_input_impl(void);
COLD void menu_draw_impl(void);
COLD void load_map_impl(void);
COLD void save_load_impl(void);
COLD void save_flush_impl(void);
COLD void game_step_impl(void);
COLD void snes_present_menu_impl(void);
COLD void game_enemy_unstack(void);
COLD void game_devil_fire_impl(void);
COLD void game_bullet_step_impl(void);
void ui_text(uint8_t x,uint8_t y,const char *s,uint8_t palette);
void ui_number(uint8_t x,uint8_t y,uint16_t n,uint8_t digits,uint8_t palette);
void ui_panel(uint8_t x,uint8_t y,uint8_t w,uint8_t h);
void ui_large(uint8_t x,uint8_t y,const char *s,uint8_t palette);
void ui_score(uint8_t x,uint8_t y,uint32_t score);
void ui_icon(uint8_t x,uint8_t y,uint8_t icon,uint8_t palette);
