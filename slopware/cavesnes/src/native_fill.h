#ifndef CS_NATIVE_FILL_H
#define CS_NATIVE_FILL_H
#include <stdint.h>
/* Set count 16-bit words of near memory (bank $7E only: not the dialogue
 * canvas or other far arrays, whose bank is dropped here). The compiled loop takes about 230
 * clocks a word, the assembly 25. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/scene_hotspots.S: an address in bank $7E. */
void cs_fill_words_asm(uint16_t address,uint16_t word,uint16_t count);
static inline void fill_words(uint16_t *to,uint16_t word,uint16_t count) {
    cs_fill_words_asm((uint16_t)(uintptr_t)to,word,count);
}
#else
static inline void fill_words(uint16_t *to,uint16_t word,uint16_t count) {
    while(count--)*to++=word;
}
#endif
#endif
