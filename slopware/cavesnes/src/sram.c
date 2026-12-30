#include "common.h"

#include "sram.h"

//#include "gba.h"

#ifdef CS_NATIVE65816
/* ExHiROM battery RAM occupies $30:6000-7FFF. Preserve the inherited
 * big-endian save serialization; the cartridge window itself is byte-wide. */
#ifndef CS_SRAM_MEMORY
#define CS_SRAM_MEMORY ((volatile uint8_t *)(uintptr_t)SRAM_BASE)
#endif
static uint8_t writable;
void SRAM_enable(void) { writable=1; }
void SRAM_enableRO(void) { writable=0; }
void SRAM_disable(void) { writable=0; }
uint8_t SRAM_readByte(uint32_t offset) {
    return offset<SRAM_BYTES?CS_SRAM_MEMORY[offset]:255;
}
void SRAM_writeByte(uint32_t offset,uint8_t val) {
    if(writable&&offset<SRAM_BYTES)CS_SRAM_MEMORY[offset]=val;
}
#else
void SRAM_enable()
{
	return;
    *(volatile uint8_t*)SRAM_CONTROL = 1;
}

void SRAM_enableRO()
{
	return;
    *(volatile uint8_t*)SRAM_CONTROL = 3;
}

void SRAM_disable()
{
	return;
    *(volatile uint8_t*)SRAM_CONTROL = 0;
}


uint8_t SRAM_readByte(uint32_t offset)
{
  //  return *(volatile uint8_t*)(SRAM + (offset));
}

void SRAM_writeByte(uint32_t offset, uint8_t val)
{
 //   *(volatile uint8_t*)(SRAM + (offset)) = val;
}

#endif

uint16_t SRAM_readWord(uint32_t offset)
{ 
	return (SRAM_readByte(offset) << 8) + SRAM_readByte(offset+1);
}
uint32_t SRAM_readLong(uint32_t offset) 
{ 
	return (((uint32_t)(SRAM_readWord(offset))) << 16) + SRAM_readWord(offset+2);
}
void SRAM_writeWord(uint32_t offset, uint16_t val) 
{
    SRAM_writeByte(offset, val >> 8); SRAM_writeByte(offset+1, val & 0xFF); 
}
void SRAM_writeLong(uint32_t offset, uint32_t val) 
{
	SRAM_writeWord(offset, val >> 16); SRAM_writeWord(offset+2, val & 0xFFFF); 
}

#ifdef CS_NATIVE65816
/* A stored word: big endian, inside the save memory. */
static inline uint16_t stored_word(uint16_t offset) {
	uint16_t word = *(volatile uint16_t *)&CS_SRAM_MEMORY[offset];
	return (uint16_t)((word << 8) | (word >> 8));
}
uint32_t SRAM_sum(uint16_t offset, uint16_t bytes) {
	uint16_t high = 0, low = 0;
	for(uint16_t end = offset + bytes; offset != end; offset += 4) {
		uint16_t word = stored_word(offset + 2);
		high += stored_word(offset);
		low += word;
		if(low < word) high++; // the carry
	}
	return ((uint32_t)high << 16) | low;
}
void SRAM_readLongs(uint16_t offset, uint32_t *to, uint8_t count) {
	for(; count; count--, offset += 4)
		*to++ = ((uint32_t)stored_word(offset) << 16) | stored_word(offset + 2);
}
#else
uint32_t SRAM_sum(uint16_t offset, uint16_t bytes) {
	uint32_t sum = 0;
	for(uint16_t end = offset + bytes; offset != end; offset += 4) sum += SRAM_readLong(offset);
	return sum;
}
void SRAM_readLongs(uint16_t offset, uint32_t *to, uint8_t count) {
	for(; count; count--, offset += 4) *to++ = SRAM_readLong(offset);
}
#endif
