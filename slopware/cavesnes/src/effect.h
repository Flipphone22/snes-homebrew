#ifndef CS_EFFECT_H
#define CS_EFFECT_H
/*
 * Number & Smoke effects, will be more than that eventually
 */

#define MAX_DAMAGE 4
#define MAX_SMOKE 8
#define MAX_MISC 12

enum { 
	EFF_BONKL, EFF_BONKR, EFF_ZZZ, EFF_BOOST8, EFF_BOOST2, EFF_QMARK, 
	EFF_FANL, EFF_FANU, EFF_FANR, EFF_FAND, EFF_SPLASH,
	EFF_PSTAR_HIT, EFF_MGUN_HIT, EFF_BUBB_POP, EFF_FIRETRAIL, EFF_SNAKETRAIL,
    EFF_HIT, EFF_SHOOT, EFF_DISSIPATE, EFF_GIB, EFF_BOOMFLASH, EFF_COUNT,
};

// Only send tiles for 1 damage string per frame
extern uint8_t dqueued;

// Initialize default (0, NULL) values to avoid weird glitches
void effects_init();
// Clear all effects
void effects_clear();
// Just clear the smoke
void effects_clear_smoke();
// Per frame update of effects
void effects_update();

// Creates a damage string (maximum of 4)
// Positive values will be white, negative will be red, zero is ignored
// Magnitudes above 999 are clamped; zero creates no label.
void effect_create_damage(int16_t num, Entity *follow, int16_t xoff, int16_t yoff);
// Creates a single puff of smoke
void effect_create_smoke(int16_t x, int16_t y);
// Freeze labels before a reusable entity slot is released.
void effects_detach(Entity *entity);

void effect_create_misc(uint8_t type, int16_t x, int16_t y, uint8_t only_one);

void effect_smoke_burst(int16_t x,int16_t y,uint16_t w,uint8_t count);

#endif
