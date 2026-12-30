#ifndef CS_NATIVE_BREAKABLE_H
#define CS_NATIVE_BREAKABLE_H
#include <stdint.h>
extern const uint8_t cs_breakable_tiles[128];
extern const uint16_t cs_breakable_palette[16];
void cs_breakable_load(const uint8_t *attributes,uint16_t blocks);
#endif
