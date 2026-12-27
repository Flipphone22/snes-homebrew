#include "game.h"
#include "cold.h"
extern uint16_t overlay_arg;
void game_progression(uint16_t n){overlay_arg=n;progression_impl();}
