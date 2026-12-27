#include "cold.h"
#include "game.h"
#ifdef SNES
#include "snes.h"
#endif
uint8_t overlay_command;
uint16_t overlay_arg,menu_pad[2];
#ifdef SNES
COLD void overlay_main(void){
 switch(overlay_command){
 case O_PROGRESS:progression_impl();break;
 case O_INPUT:menu_input_impl();break;
 case O_DRAW:menu_draw_impl();break;
 case O_LOAD_MAP:load_map_impl();break;
 case O_START:game_start_impl();break;
 case O_SAVE_LOAD:save_load_impl();break;
 case O_SAVE_FLUSH:save_flush_impl();break;
 case O_STEP:game_step_impl();break;
 case O_PRESENT:snes_present_menu_impl();break;
 case O_CROWD:game_enemy_unstack();break;
 case O_DEVIL_SHOT:game_devil_fire_impl();break;
 case O_BULLET_STEP:game_bullet_step_impl();break;
 }
}
#endif
void game_step(uint16_t p1,uint16_t p2){menu_pad[0]=p1;menu_pad[1]=p2;
#ifdef SNES
 overlay_command=O_STEP;overlay_call();
#else
 game_step_impl();
#endif
}
void game_progression(uint16_t multiplier){overlay_arg=multiplier;
#ifdef SNES
 overlay_command=O_PROGRESS;overlay_call();
#else
 progression_impl();
#endif
}
void game_menu_step(uint16_t p1,uint16_t p2){menu_pad[0]=p1;menu_pad[1]=p2;
#ifdef SNES
 overlay_command=O_INPUT;overlay_call();
#else
 menu_input_impl();
#endif
}
void game_render_menu(void){
#ifdef SNES
 overlay_command=O_DRAW;overlay_call();
#endif
}
void game_load_map(void){flow_dirty=1;
#ifdef SNES
 overlay_command=O_LOAD_MAP;overlay_call();native_collision_reset();
#else
 load_map_impl();
#ifdef NATIVE_C
 game_terrain_reset();
#endif
#endif
}
void game_start(void){
#ifdef SNES
 overlay_command=O_START;overlay_call();
#else
 game_start_impl();
#endif
}
void save_load(void){
#ifdef SNES
 overlay_command=O_SAVE_LOAD;overlay_call();
#endif
}
void save_flush(void){if(!g.save_dirty)return;
#ifdef SNES
 overlay_command=O_SAVE_FLUSH;overlay_call();
#endif
 g.save_dirty=0;
}
