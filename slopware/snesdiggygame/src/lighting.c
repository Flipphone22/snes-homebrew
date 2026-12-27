#include "game.h"
#include "port/snes.h"
#include "assets/lighting.h"

// The mask and immutable decoded stamps live outside scarce near RAM.
// $7F:5000-57FF: BG2 map; $7F:6000-F93F: stamp maps.
// $7E:2000-27FF: cached daylight + static sources (above the hardware stack).
uint16_t light_src,light_dst,light_width,light_height,light_src_skip,light_dst_skip;
uint16_t light_day_bytes,light_dark,light_rom_offset,light_end;
uint16_t light_equal,light_cache_bytes;
uint8_t light_upload,light_enabled;
void light_unpack(void);
void light_clear(void);
void light_stamp(void);
void light_copy(void);
void light_cache_save(void);
void light_cache_load(void);
void light_cache_shift(void);
static int16_t last_x=-1,last_y=-1,last_first=-1;
static uint8_t last_radius,static_sources,clip_top,clip_bottom=32;
// World-row ring, used to distinguish terrain edits from light-source changes.
static uint8_t cached_sources[256];

void lighting_init(void) {
    light_rom_offset=LIGHT_GFX_BYTES;light_end=0x6000+LIGHT_MAP_WORDS*2;
    light_unpack();light_dark=LIGHT_DARK_TILE;light_day_bytes=0;light_clear();
}
static void stamp(int16_t px,int16_t py,uint8_t radius,uint8_t copy) {
    int16_t left=(px>>3)-(radius+1)*2,top=(py>>3)-(radius+1)*2;
    uint8_t side=(radius+1)*4+1,sx=0,sy=0,w=side,h=side;
    uint8_t day_top=light_day_bytes>>6;
    uint8_t variant=(radius-1)*4+((py&4)?2:0)+((px&4)?1:0);
    if(day_top<clip_top)day_top=clip_top;
    if(day_top>=clip_bottom)return;
    if(left>=32||top>=clip_bottom||left+side<=0||top+side<=day_top)return;
    if(left<0){sx=-left;w-=sx;left=0;}
    if(top<day_top){sy=day_top-top;h-=sy;top=day_top;}
    if(left+w>32)w=32-left;if(top+h>clip_bottom)h=clip_bottom-top;
    light_src=0x6000+light_offsets[variant]+((uint16_t)sy*side+sx)*2;
    light_dst=0x5000+((uint16_t)top*32+left)*2;
    light_width=w;light_height=h;light_src_skip=(side-w)*2;light_dst_skip=(32-w)*2;
    if(copy)light_copy();else light_stamp();
}
void lighting_render(uint8_t force) {
    int16_t px=(g.x+8)&~3,py=(g.y+9)&~3,first=camera_y>>4,day,delta=first-last_first;
    uint8_t radius=g.fuel?2+g.lamp:1,at=0,t,slot=(uint8_t)(first<<4),changed=last_first<0;
    light_enabled=g.state!=TITLE&&g.state!=WIN;
    if(!light_enabled){last_first=-1;return;}
    if(!force&&px==last_x&&py==last_y&&first==last_first&&radius==last_radius)return;
    if(force||first!=last_first) {
        day=(SURFACE+1)*2-first*2;if(day<0)day=0;if(day>32)day=32;
        light_day_bytes=day*64;static_sources=0;
        do {
            t=view_tiles[at];
            if(t!=TORCH&&t!=234&&t!=CORE&&(t!=STATION||first+(at>>4)<SURFACE))t=0;
            if(t!=cached_sources[slot])changed=1;
            // Entering/leaving sources must invalidate even if the ring slot
            // happens to contain the same type at a different world position.
            if((t||cached_sources[slot])&&
               (first+(at>>4)<last_first||first+(at>>4)>=last_first+16))changed=1;
            cached_sources[slot++]=t;if(t)static_sources=1;
        } while(++at);
    }
    if(!static_sources)light_clear();
    else if(changed||delta) {
        light_clear();light_equal=1;
        if(!changed&&delta>-16&&delta<16) {
            // Retained lights have identical world-space masks. Copy the
            // overlapping rows and stamp only the newly exposed edge.
            uint16_t shift=(delta<0?-delta:delta)*128;
            light_src=0x2000+(delta>0?shift:0);
            light_dst=0x5000+(delta<0?shift:0);
            light_cache_bytes=2048-shift;light_cache_shift();
            if(delta>0)clip_top=32-delta*2;
            else clip_bottom=-delta*2;
        }
        do {
            t=view_tiles[at];
            if(t==TORCH||t==234||t==CORE||(t==STATION&&first+(at>>4)>=SURFACE))
                stamp((at&15)*16+8,(at>>4)*16+8,t==CORE?5:(t==TORCH||t==234)?4:2,0);
        } while(++at);
        clip_top=0;clip_bottom=32;light_cache_save();
    } else light_cache_load();
    // The old order stamped the player first, so static lights win equal-rank
    // ties. Retain that exact result when merging the player into their cache.
    light_equal=0;
    stamp(px,py-first*16,radius,!static_sources);
    last_x=px;last_y=py;last_first=first;last_radius=radius;
    light_upload=1;
}
