/* Original GBA TS_Break replacement, using a separate SNES BG palette. */
#include "native_breakable.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "vdp.h"
void cs_breakable_load(const uint8_t *attributes,uint16_t blocks) {
    uint16_t block;uint8_t loaded=0;
    if(!blocks)return;
    if(snes_display_enabled||!attributes||blocks>CS_VRAM_STAGE_BYTES/128) {
        cs_video_faults|=CS_VIDEO_LAYOUT;return;
    }
    for(block=0;block<blocks;block++) if(attributes[block]==0x43) {
        if(!loaded) {
            LoadCGRam((const unsigned char*)cs_breakable_palette,CS_BREAK_PALETTE*32,32);
            loaded=1;
        }
        dmaCopyVram(cs_breakable_tiles,CS_VRAM_STAGE_WORD+block*64,128);
    }
}
