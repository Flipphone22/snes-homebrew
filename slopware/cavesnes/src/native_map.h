#ifndef CS_NATIVE_MAP_H
#define CS_NATIVE_MAP_H
#include <stdint.h>
extern volatile uint8_t cs_map_active,cs_map_presented;
extern volatile int16_t cs_map_x,cs_map_y;
extern volatile uint16_t cs_map_frames,cs_map_opens;
uint8_t cs_map_color(uint8_t block);
void cs_map_center(void);
void cs_map_pan(int16_t dx,int16_t dy);
void cs_map_row(uint8_t row,uint8_t *tiles);
#endif
