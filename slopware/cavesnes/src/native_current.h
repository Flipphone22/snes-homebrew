#ifndef CS_NATIVE_CURRENT_H
#define CS_NATIVE_CURRENT_H
#include <stdint.h>
extern const uint8_t cs_current_tiles[16][128];
extern uint8_t cs_current_pending;
extern uint16_t cs_current_upload_bytes;
void cs_current_reset(void);
void cs_current_queue(uint8_t slot,uint16_t block,uint8_t direction,uint8_t timer,uint16_t atlas_blocks);
void cs_current_vblank(void);
#endif
