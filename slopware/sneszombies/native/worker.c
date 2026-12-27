#include "game.h"
void native_enemy_tick(void);
/* The frontend supplies flow distances and the same live Game state. */
void native_game_step(void){native_enemy_tick();}
