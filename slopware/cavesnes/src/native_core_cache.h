#ifndef CS_NATIVE_CORE_CACHE_H
#define CS_NATIVE_CORE_CACHE_H
#include <stdint.h>
#define CS_CORE_CACHE_SLOTS 512u
#define CS_CORE_NONE 0xffffu
typedef struct {
 uint16_t head[256],key[512],next[512],cursor;
 uint8_t plan[64],dirty[64];
} CSCoreCache;
void cs_core_cache_reset(CSCoreCache *c);
uint16_t cs_core_cache_find(const CSCoreCache *c,uint16_t key);
void cs_core_cache_seed(CSCoreCache *c,uint16_t slot,uint16_t key);
uint8_t cs_core_cache_plan(CSCoreCache *c,const uint8_t *gpu,const uint16_t *map);
#endif
