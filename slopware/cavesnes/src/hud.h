#ifndef CS_HUD_H
#define CS_HUD_H
#include "common.h"
void hud_create(void);
void hud_force_redraw(void);
void hud_force_energy(void);
void hud_show(void);
void hud_hide(void);
void hud_update(void);
void hud_swap_weapon(uint8_t dir);
void hud_refresh_swap(uint8_t force);
#endif
