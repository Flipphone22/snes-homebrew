/* Preserve GBA current cadence and indices; move complete 16x16 tile images
   through the guarded SNES VBlank uploader. Palettes belong to the stage. */
#include "native_current.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "vdp.h"
uint8_t cs_current_pending;
uint16_t cs_current_upload_bytes;
static uint8_t current_blocks[4],current_images[4];
void cs_current_reset(void){cs_current_pending=0;cs_current_upload_bytes=0;}
void cs_current_queue(uint8_t slot,uint16_t block,uint8_t direction,uint8_t timer,uint16_t atlas_blocks){
    uint16_t from_index;
    if(slot>=4||direction>=4||block>=atlas_blocks||block>=CS_VRAM_STAGE_BYTES/128){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    from_index=((timer&31)>>1)&~1;
    if(direction>=2)from_index=14-from_index;
    current_blocks[slot]=(uint8_t)block;
    current_images[slot]=((direction&1)<<3)|(from_index>>1);
    cs_current_pending|=1u<<slot;
}
void cs_current_vblank(void){
    uint8_t slot;
    cs_current_upload_bytes=0;
    if(!cs_current_pending)return;
    for(slot=0;slot<4;slot++)if(cs_current_pending&(1u<<slot)){
        if(!snes_video_can_upload(128))return;
        dmaCopyVram(cs_current_tiles[current_images[slot]],CS_VRAM_STAGE_WORD+((uint16_t)current_blocks[slot]<<6),128);
        cs_current_pending&=~(1u<<slot);cs_current_upload_bytes+=128;
    }
}
