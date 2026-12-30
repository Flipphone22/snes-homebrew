#ifndef CS_NATIVE_OBJ_CACHE_H
#define CS_NATIVE_OBJ_CACHE_H
#include <stdint.h>
#define CS_OBJ_NO_TILE 0xffffu
#define CS_OBJ_MASKED 0x8000u
#define CS_OBJ_MASKED_FIXED 0xc000u
/* Tile addresses index the 16 KiB OBJ name area. Row DMA is exactly 1024
   bytes (two 8-pixel character rows); no function here starts hardware DMA. */
extern uint8_t cs_obj_pixels[16384];
extern uint16_t cs_obj_dirty_rows;
extern uint16_t cs_obj_cache_misses,cs_obj_cache_evictions,cs_obj_cache_blocked;
void cs_obj_cache_reset(void);
uint8_t cs_obj_cache_reserve_cell(uint8_t cell);
uint8_t cs_obj_cache_seed(const uint8_t *source,uint16_t offset,uint16_t bytes);
void cs_obj_cache_begin(void);
/* A plan starts with begin(): pin every already-resident part first, then
   request missing parts. Keep that plan pinned throughout deferred uploads. */
uint16_t cs_obj_cache_pin(uint16_t block);
/* Retained canonical parts already have a validated, GPU-protected address.
   Large addresses must be the aligned cells returned by this allocator. */
void cs_obj_cache_pin_retained(uint16_t tile,uint8_t large);
uint16_t cs_obj_cache_request(uint16_t block);
uint16_t cs_obj_cache_load(uint16_t block,uint16_t shown_end);
uint16_t cs_obj_cache_request_masked(uint16_t block,int16_t x,int16_t y,uint8_t size,uint8_t flip);
void cs_obj_cache_pin_address(uint16_t tile,uint8_t size);
uint8_t cs_obj_cache_ready(uint16_t block);
/* Call only AFTER the corresponding OAM DMA actually completes. Until then
   every tile used by the old hardware OAM remains protected from eviction. */
void cs_obj_cache_commit(void);
/* Call only AFTER this entire row's VRAM DMA actually completes. */
void cs_obj_cache_uploaded(uint8_t row);
#endif
