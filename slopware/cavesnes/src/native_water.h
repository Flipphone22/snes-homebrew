#ifndef CS_NATIVE_WATER_H
#define CS_NATIVE_WATER_H
#include <stdint.h>
extern const uint8_t cs_water_tiles[1056];
extern const uint16_t cs_water_palette[16];
extern uint8_t cs_water_map_dirty,cs_water_map_active;
/* Nonzero while map_buffer_bg2 still holds the water rows cs_water_prepare
 * wrote last; every other writer of that buffer clears it (defined with the
 * buffer). */
extern uint8_t cs_water_rows_valid;
void cs_water_init(void);
void cs_water_prepare(int32_t surface,int32_t camera_x);
void cs_water_hide(void);
void cs_water_vblank(void);
#endif
