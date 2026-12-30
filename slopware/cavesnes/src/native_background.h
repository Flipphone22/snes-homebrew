#ifndef CS_NATIVE_BACKGROUND_H
#define CS_NATIVE_BACKGROUND_H
#include <stdint.h>
typedef struct {
    const uint8_t *tiles;
    const uint16_t *map,*palette;
    uint16_t tile_bytes;
    uint8_t width,height,type,reserved;
} CSNativeBackground;
extern const CSNativeBackground cs_backgrounds[17];
extern uint16_t cs_background_backdrop;
extern uint8_t cs_background_loaded;
uint8_t cs_background_load(uint8_t id);
void cs_background_clear(void);
void cs_background_scroll(uint8_t type,int16_t x,int16_t y);
/* Apply a completed scroll-band table only during VBlank or forced blank. */
void cs_background_vblank(void);
extern uint8_t cs_background_hdma_tables[2][13];
extern uint8_t cs_background_hdma_active,cs_background_hdma_pending;
/* $420c is write-only: this is what was last written there. The audio timer
 * interrupt switches channels 1, 2 and 6, which carry sound data, at any time
 * (audio/game/scanline_stream.inc). Everything else goes through
 * cs_hdma_switch. */
#ifdef CS_NATIVE65816
#define cs_video_hdma_channels (*(volatile uint8_t *)(uint32_t)0x0ff0)
#else
extern uint8_t cs_video_hdma_channels;
#endif
#define CS_HDMA_AUDIO 0x46u
#define CS_HDMA_GAME ((uint8_t)~CS_HDMA_AUDIO)
void cs_hdma_switch(uint8_t off,uint8_t on);
#endif
