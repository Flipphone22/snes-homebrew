#ifndef CS_NATIVE_TELEPORT_H
#define CS_NATIVE_TELEPORT_H
#include <stdint.h>
extern uint8_t teleMenuActive,teleMenuSlotCount,teleMenuSelection;
extern uint16_t teleMenuEvent[8];
extern uint8_t cs_teleport_slots[8];
void cs_teleport_build(void);
uint16_t cs_teleport_name_event(void);
void cs_teleport_move(int8_t direction);
void cs_teleport_draw(void);
#endif
