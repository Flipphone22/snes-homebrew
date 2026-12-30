#ifndef CS_NATIVE_CROSS_H
#define CS_NATIVE_CROSS_H
#include <stdint.h>
#define CS_CROSS_HDMA_CHANNEL 4
#define CS_CROSS_HDMA_MASK 0x10u
/* Half-open screen bounds: union of the vertical and horizontal strips. */
typedef struct {int16_t left,right,top,bottom;} CSCrossRect;
extern CSCrossRect cs_cross_rect;
extern uint8_t cs_cross_enabled,cs_cross_phase;
extern int32_t cs_cross_width,cs_cross_acceleration,cs_cross_extent;
void cs_cross_start(int32_t x,int32_t y);
uint8_t cs_cross_step(void);
void cs_cross_prepare_at(int32_t camera_left,int32_t camera_top);
void cs_cross_prepare_frame(void);
uint8_t cs_cross_cover(int16_t x,int16_t y,uint8_t size);
void cs_cross_mask(uint8_t *pixels,int16_t x,int16_t y,uint8_t size,uint8_t flip);
void cs_cross_table(uint8_t *table);
#endif
