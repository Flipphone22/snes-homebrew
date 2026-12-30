#ifndef CS_BOSS_BAR_H
#define CS_BOSS_BAR_H
#include <stdint.h>
struct Entity;
extern struct Entity *bossBarEntity;
extern uint16_t bossMaxHealth,bossHealth;
extern uint8_t showingBossHealth;
/* The script-facing entry points remain declared in tsc.h. */
#endif
