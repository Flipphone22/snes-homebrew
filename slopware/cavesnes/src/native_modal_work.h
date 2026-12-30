#ifndef CS_NATIVE_MODAL_WORK_H
#define CS_NATIVE_MODAL_WORK_H
#include "native_core_cache.h"
typedef union {
 struct {uint16_t map[896];uint8_t oam[544];union {uint8_t bytes[544];uint16_t words[272];} scratch;} map;
 CSCoreCache core;
 /* Frontend-only metadata; stageBlocks holds its canvas while no world runs. */
 uint32_t frontend[64];
 /* While a world runs without map or Core: cs_direct_actor's placed kinds. */
 uint16_t kinds[32][32];
} CSModalWork;
_Static_assert(sizeof(CSModalWork)==2880,"Map/Core scratch ownership changed");
extern CSModalWork cs_modal_work;
#endif
