#ifndef CS_NATIVE_FLASH_H
#define CS_NATIVE_FLASH_H
#include <stdint.h>
extern uint8_t cs_flash_active,cs_flash_count,cs_flash_pending,cs_flash_visible;
extern uint8_t cs_flash_presented_count;
extern uint8_t cs_flash_scene_mode;
extern uint16_t cs_flash_starts,cs_flash_commits;
void cs_flash_init(void);
void cs_flash_begin(void);
void cs_flash_cross_begin(int32_t x,int32_t y);
void cs_flash_reset(void);
void cs_flash_update(void);
void cs_flash_prepare(void);
void cs_flash_commit(void);
void cs_flash_modal(uint8_t suspend);
#endif
