#ifndef CS_PAUSE_H
#define CS_PAUSE_H
#include <stdint.h>
void draw_itemmenu(uint8_t resetCursor);
uint8_t update_pause(void);
void itemcursor_move(int8_t oldindex,int8_t index);
#endif
