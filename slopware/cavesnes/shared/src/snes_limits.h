#ifndef CS_SNES_LIMITS_H
#define CS_SNES_LIMITS_H
#include <stdint.h>

enum { CS_VIDEO_VRAM=1, CS_VIDEO_CGRAM=2, CS_VIDEO_OAM=4, CS_VIDEO_ENTITY=8, CS_VIDEO_STAGE=16, CS_VIDEO_LAYOUT=32 };
extern volatile uint8_t cs_video_faults;

/* Deliberately budget only 128 bytes per scanline (1024 DMA clocks out of
   1364), plus eight lines for beam phase, setup and return overhead. The
   native renderer uses 224 visible lines in both NTSC and PAL modes. */
static inline uint8_t snes_vblank_fits(uint16_t line,uint16_t bytes,uint16_t frame_lines) {
    uint16_t lines=(bytes>>7)+((bytes&127)!=0);
    return bytes && line>=225 && line<frame_lines && lines+8<frame_lines-line;
}

/* DMA length zero means 65536 bytes in the SNES DMA registers. */
static inline uint8_t snes_dma_fits(uint16_t start, uint16_t size, uint32_t capacity) {
    uint32_t bytes=size ? size : 65536UL;
    return bytes<=capacity && (uint32_t)start<=capacity-bytes;
}
static inline uint8_t snes_vram_fits(uint16_t start, uint16_t size) {
    return !(start&1) && !(size&1) && snes_dma_fits(start,size,65536UL);
}
static inline uint8_t snes_vram_word_fits(uint16_t start, uint16_t size) {
    return start<0x8000u && snes_vram_fits(start<<1,size);
}
/* Single-port VRAM transfers advance one word per source byte. */
static inline uint8_t snes_vram_plane_fits(uint16_t start, uint16_t size) {
    return !(start&1) && snes_dma_fits(start>>1,size,32768UL);
}
static inline uint8_t snes_cgram_fits(uint16_t start, uint16_t size) {
    return !(start&1) && !(size&1) && snes_dma_fits(start,size,512UL);
}
#endif
