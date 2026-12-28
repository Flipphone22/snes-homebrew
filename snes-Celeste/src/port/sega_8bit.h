#ifndef PORT_SEGA_8BIT_H
#define PORT_SEGA_8BIT_H

// What the Master System and the Game Gear have in common: banked data,
// the frame interrupt, colours, the pad, the sprite list and the sound chip.

#include <sms/sms.h>

#define SEGA_NO_SPRITE 0xFFu
#define VRAM_WRITE 0x4000u // the video chip wants this bit set in addresses to write to

void sega_startFrameInterrupt(void);
void sega_copyFromBank(uint8_t bank, void *destination, const void *source, uint16_t size);
void sega_copyToVram(uint16_t address, const uint8_t *source, uint16_t size);
void sega_loadTiles(uint16_t first, uint8_t count, uint8_t bank, const uint8_t *source);
void sega_setColour(uint8_t palette, uint8_t entry, palette_color_t colour); // at the next vertical blank
void sega_addSprite(uint8_t tile, uint8_t x, uint8_t y); // in screen pixels, SEGA_NO_SPRITE is ignored

#endif // PORT_SEGA_8BIT_H
