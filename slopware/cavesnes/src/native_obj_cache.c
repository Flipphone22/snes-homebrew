/* Bounded OBJ cache. Resident lookup is constant-time; replacement scans at
   most 16 cell-bitmap bytes or 64 tile-bitmap bytes. Sparse 8x8 parts share
   physical 16x16 cells. Hardware OAM pins and pending OAM pins are separate. */
#include "native_obj_cache.h"
#include "native_sprite_data.h"
#include "native_cross.h"
#include "native_sprite_direct.h"
#include <string.h>
_Static_assert(CS_NATIVE_BLOCK_COUNT<0x4000u,"Canonical blocks must not overlap transient mask IDs");
#ifdef CS_NATIVE65816
#define CS_FAR_CACHE __attribute__((section(".mos.far.bss.objcache")))
#define CS_NEAR_CACHE __attribute__((section(".mos.dbr.bss.objcache")))
#else
#define CS_FAR_CACHE
#define CS_NEAR_CACHE
#endif
uint8_t cs_obj_pixels[16384] CS_NEAR_CACHE;
/* The optional assembly re-pin (cs_scene_repin_asm) writes the plan bitmap. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
#define CS_CACHE_STATE
#define plan cs_obj_plan
#define cells_dirty cs_obj_cells_dirty
#define gpu cs_obj_gpu
#define resident cs_obj_resident
#define reserved cs_obj_reserved
#else
#define CS_CACHE_STATE static
#endif
/* The rebuild's assembly pin pass (cs_scene_pin_scene_asm) reads it too. */
CS_CACHE_STATE uint16_t resident[CS_NATIVE_BLOCK_COUNT] CS_FAR_CACHE;
static uint16_t keys[512];
static uint8_t ready[64],empty[64];
CS_CACHE_STATE uint8_t plan[64],gpu[64],reserved[64];
static uint8_t cells[16],empty_cells[16];
CS_CACHE_STATE uint8_t cells_dirty;
static uint8_t tile_cursor,cell_cursor;
static uint16_t empty_count;
uint16_t cs_obj_dirty_rows;
uint16_t cs_obj_cache_misses,cs_obj_cache_evictions,cs_obj_cache_blocked;

static uint8_t first_bit(uint8_t mask) {
    uint8_t bit=0;
    if(!(mask&15)) {mask>>=4;bit=4;}
    if(!(mask&3)) {mask>>=2;bit+=2;}
    if(!(mask&1)) ++bit;
    return bit;
}
static uint16_t cell_base(uint8_t cell) {
    return ((uint16_t)(cell>>3)<<5)+((cell&7)<<1);
}
static uint8_t tile_cell(uint16_t tile) {
    return ((tile>>5)<<3)+((tile&15)>>1);
}
static uint8_t free_pairs(uint8_t occupied) {
    uint8_t bits=(uint8_t)~(occupied|(occupied>>1))&0x55;
    return (bits&1)|((bits>>1)&2)|((bits>>2)&4)|((bits>>3)&8);
}
/* free_pairs(o) and free_pairs(o)<<4 for every byte: prepare_cells rebuilt
 * the 16-row cell map with the expression above 32 times when an art load
 * needed a free 16x16 cell (about 70k master clocks). */
#define CS_FP(o) ((uint8_t)(((uint8_t)~((o)|((o)>>1))&1)|(((uint8_t)~((o)|((o)>>1))>>1)&2)|\
    (((uint8_t)~((o)|((o)>>1))>>2)&4)|(((uint8_t)~((o)|((o)>>1))>>3)&8)))
#define CS_FP4(o) CS_FP(o),CS_FP((o)+1),CS_FP((o)+2),CS_FP((o)+3)
#define CS_FP16(o) CS_FP4(o),CS_FP4((o)+4),CS_FP4((o)+8),CS_FP4((o)+12)
#define CS_FP64(o) CS_FP16(o),CS_FP16((o)+16),CS_FP16((o)+32),CS_FP16((o)+48)
static const uint8_t free_pairs_low[256]={CS_FP64(0),CS_FP64(64),CS_FP64(128),CS_FP64(192)};
#define CS_FPH(o) ((uint8_t)(CS_FP(o)<<4))
#define CS_FPH4(o) CS_FPH(o),CS_FPH((o)+1),CS_FPH((o)+2),CS_FPH((o)+3)
#define CS_FPH16(o) CS_FPH4(o),CS_FPH4((o)+4),CS_FPH4((o)+8),CS_FPH4((o)+12)
#define CS_FPH64(o) CS_FPH16(o),CS_FPH16((o)+16),CS_FPH16((o)+32),CS_FPH16((o)+48)
static const uint8_t free_pairs_high[256]={CS_FPH64(0),CS_FPH64(64),CS_FPH64(128),CS_FPH64(192)};
static void refresh_cell(uint8_t cell) {
    uint16_t base=cell_base(cell);
    uint8_t byte=base>>3,mask=3<<(base&7),bit=1<<(cell&7);
    uint8_t occupied=reserved[byte]|gpu[byte]|plan[byte]|
        reserved[byte+2]|gpu[byte+2]|plan[byte+2];
    if(!cells_dirty) {
        if(occupied&mask) cells[cell>>3]&=(uint8_t)~bit;
        else cells[cell>>3]|=bit;
    }
    if((empty[byte]&empty[byte+2]&mask)==mask) empty_cells[cell>>3]|=bit;
    else empty_cells[cell>>3]&=(uint8_t)~bit;
}
static void pin_tile(uint16_t tile) {
    plan[tile>>3]|=1<<(tile&7);
    if(!cells_dirty)cells[tile_cell(tile)>>3]&=(uint8_t)~(1<<(tile_cell(tile)&7));
}
static void clear_tile(uint16_t tile) {
    uint8_t byte=tile>>3,bit=1<<(tile&7);
    keys[tile]=0;ready[byte]&=(uint8_t)~bit;empty[byte]|=bit;++empty_count;
}
static void evict_tile(uint16_t tile) {
    uint16_t key=keys[tile],base;
    if(!key) return;
    base=(key&0x8000u)?key&511u:(uint16_t)(resident[key-1]-1);
    if((key&0x8000u)?(key&0x4000u)!=0:key<=CS_NATIVE_LARGE_BLOCK_COUNT) {
        clear_tile(base);clear_tile(base+1);clear_tile(base+16);clear_tile(base+17);
    } else clear_tile(base);
    if(!(key&0x8000u))resident[key-1]=0;
    ++cs_obj_cache_evictions;
    refresh_cell(tile_cell(base));
}
static void own_tile(uint16_t tile,uint16_t block) {
    uint8_t byte=tile>>3,bit=1<<(tile&7);
    keys[tile]=block+1;ready[byte]&=(uint8_t)~bit;empty[byte]&=(uint8_t)~bit;--empty_count;
    plan[byte]|=bit;
}

void cs_obj_cache_reset(void) {
    memset(cs_obj_pixels,0,sizeof(cs_obj_pixels));memset(resident,0,sizeof(resident));
    memset(keys,0,sizeof(keys));memset(reserved,0,sizeof(reserved));
    memset(gpu,0,sizeof(gpu));memset(plan,0,sizeof(plan));memset(ready,0,sizeof(ready));
    memset(empty,255,sizeof(empty));memset(cells,255,sizeof(cells));memset(empty_cells,255,sizeof(empty_cells));
    empty_count=512;tile_cursor=cell_cursor=0;cells_dirty=0;cs_obj_dirty_rows=0;
    cs_obj_cache_misses=cs_obj_cache_evictions=cs_obj_cache_blocked=0;
}
uint8_t cs_obj_cache_reserve_cell(uint8_t cell) {
    uint16_t base;uint8_t i;
    static const uint8_t offsets[4]={0,1,16,17};
    if(cell>=128) return 0;
    base=cell_base(cell);
    for(i=0;i<4;i++) if(keys[base+offsets[i]]) return 0;
    for(i=0;i<4;i++) {
        uint16_t tile=base+offsets[i];uint8_t byte=tile>>3,bit=1<<(tile&7);
        reserved[byte]|=bit;
        if(empty[byte]&bit) {empty[byte]&=(uint8_t)~bit;--empty_count;}
    }
    refresh_cell(cell);return 1;
}
uint8_t cs_obj_cache_seed(const uint8_t *source,uint16_t offset,uint16_t bytes) {
    uint16_t tile,last;
    if(!bytes || offset>=16384 || bytes>16384-offset) return 0;
    last=(offset+bytes-1)>>5;
    for(tile=offset>>5;tile<=last;tile++) if(keys[tile]) return 0;
    memcpy(cs_obj_pixels+offset,source,bytes);
    for(tile=offset>>10;tile<=(offset+bytes-1)>>10;tile++) cs_obj_dirty_rows|=(uint16_t)1<<tile;
    return 1;
}
void cs_obj_cache_begin(void) {
    memset(plan,0,sizeof(plan));cells_dirty=1;
}
/* Most frames only pin resident art. Derive the large-cell allocation map
 * only when a missing16x16 part needs it, including all pins accumulated
 * since begin(). The tile maps remain authoritative throughout. */
static void prepare_cells(void) {
    uint8_t row;
    if(!cells_dirty)return;
    for(row=0;row<16;row++) {
        uint8_t byte=row*4;
        cells[row]=free_pairs_low[(uint8_t)(reserved[byte]|gpu[byte]|plan[byte]|reserved[byte+2]|gpu[byte+2]|plan[byte+2])]|
            free_pairs_high[(uint8_t)(reserved[byte+1]|gpu[byte+1]|plan[byte+1]|reserved[byte+3]|gpu[byte+3]|plan[byte+3])];
    }
    cells_dirty=0;
}
uint16_t cs_obj_cache_pin(uint16_t block) {
    uint16_t tile;
    if(block>=CS_NATIVE_BLOCK_COUNT || !resident[block]) return CS_OBJ_NO_TILE;
    tile=resident[block]-1;
    if(block<CS_NATIVE_LARGE_BLOCK_COUNT) {
        uint8_t byte=tile>>3,mask=3<<(tile&7),cell=tile_cell(tile);
        plan[byte]|=mask;plan[byte+2]|=mask;
        if(!cells_dirty)cells[cell>>3]&=(uint8_t)~(1<<(cell&7));
    } else pin_tile(tile);
    return tile;
}
void cs_obj_cache_pin_retained(uint16_t tile,uint8_t large) {
    static const uint8_t bits[8]={1,2,4,8,16,32,64,128};
    uint8_t byte=tile>>3,mask=bits[tile&7];
    /* GPU ownership already excludes this cell from allocation. Only the
       next plan needs updating; no resident lookup or free-cell refresh. */
    if(large) {mask|=mask<<1;plan[byte]|=mask;plan[byte+2]|=mask;}
    else plan[byte]|=mask;
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* 16x16 art: two rows of 64 bytes, the second 512 bytes further on in the
 * target. 8x8 art: 32 bytes. `to` is an address in cs_obj_pixels' bank. */
void cs_obj_copy_large_asm(uint16_t to,const uint8_t *from);
void cs_obj_copy_small_asm(uint16_t to,const uint8_t *from);
#define copy_large(to,from) cs_obj_copy_large_asm((uint16_t)(uintptr_t)(to),from)
#define copy_small(to,from) cs_obj_copy_small_asm((uint16_t)(uintptr_t)(to),from)
#else
static void copy_large(uint8_t *to,const uint8_t *from) {memcpy(to,from,64);memcpy(to+512,from+64,64);}
static void copy_small(uint8_t *to,const uint8_t *from) {memcpy(to,from,32);}
#endif
/* own_tile for the four tiles of an empty cell, and refresh_cell after it. */
static void own_cell(uint16_t tile,uint16_t block) {
    uint8_t byte=tile>>3,mask=3<<(tile&7),cell=tile_cell(tile),others=(uint8_t)~(1<<(cell&7));
    uint16_t *key=&keys[tile];
    key[0]=key[1]=key[16]=key[17]=block+1;
    ready[byte]&=(uint8_t)~mask;ready[byte+2]&=(uint8_t)~mask;
    empty[byte]&=(uint8_t)~mask;empty[byte+2]&=(uint8_t)~mask;empty_count-=4;
    plan[byte]|=mask;plan[byte+2]|=mask;
    if(!cells_dirty)cells[cell>>3]&=others;
    empty_cells[cell>>3]&=others;
}
/* Put a block's art at a tile the caller chose, in place of what is there. */
static uint16_t store_block(uint16_t tile,uint16_t block) {
    uint8_t *to=cs_obj_pixels+((uint16_t)tile<<5);
    if(keys[tile])evict_tile(tile);
    if(block<CS_NATIVE_LARGE_BLOCK_COUNT) {
        if(keys[tile+1])evict_tile(tile+1);
        if(keys[tile+16])evict_tile(tile+16);
        if(keys[tile+17])evict_tile(tile+17);
        own_cell(tile,block);
        copy_large(to,cs_native_pixels+((uint32_t)block<<7));
    } else {
        own_tile(tile,block);refresh_cell(tile_cell(tile));
        copy_small(to,cs_native_pixels+CS_NATIVE_SMALL_BLOCK_BASE+((uint32_t)(block-CS_NATIVE_LARGE_BLOCK_COUNT)<<5));
    }
    resident[block]=tile+1;
    cs_obj_dirty_rows|=(uint16_t)1<<(tile>>5);
    ++cs_obj_cache_misses;return tile;
}
uint16_t cs_obj_cache_request(uint16_t block) {
    uint16_t tile=cs_obj_cache_pin(block);uint8_t step,phase,found=0;
    if(tile!=CS_OBJ_NO_TILE) return tile;
    if(block>=CS_NATIVE_BLOCK_COUNT) return CS_OBJ_NO_TILE;
    if(block<CS_NATIVE_LARGE_BLOCK_COUNT) {
        prepare_cells();
        for(phase=0;phase<2 && !found;phase++) for(step=0;step<16;step++) {
            uint8_t byte=(cell_cursor+step)&15,mask=cells[byte];
            if(!phase) mask&=empty_cells[byte];
            if(mask) {tile=cell_base(byte*8+first_bit(mask));cell_cursor=byte;found=1;break;}
        }
    } else {
        for(step=0;step<64;step++) {
            uint8_t byte=(tile_cursor+step)&63;
            uint8_t mask=(uint8_t)~(reserved[byte]|gpu[byte]|plan[byte]);
            if(empty_count) mask&=empty[byte];
            if(mask) {tile=(uint16_t)byte*8+first_bit(mask);tile_cursor=byte;found=1;break;}
        }
    }
    if(!found) {++cs_obj_cache_blocked;return CS_OBJ_NO_TILE;}
    return store_block(tile,block);
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
uint8_t cs_direct_cells_marked;
uint16_t cs_direct_cell_cursor;
/* cs_obj_cache_request for the direct renderer, without a plan. Nothing on
 * screen or staged uses an empty tile. Only when there is none are the cells
 * in use marked, and a whole unused one is emptied. CS_OBJ_NO_TILE: every
 * cell is in use, if only in part. The caller marks the tile's cell. */
uint16_t cs_obj_cache_load(uint16_t block,uint16_t shown_end) {
    uint8_t large=block<CS_NATIVE_LARGE_BLOCK_COUNT;
    uint16_t tile=CS_OBJ_NO_TILE;
    if(resident[block])return resident[block]-1;
    if(large) {
        for(uint8_t step=0;step<16;step++) {
            uint8_t byte=(cell_cursor+step)&15,mask=empty_cells[byte];
            if(mask){tile=cell_base(byte*8+first_bit(mask));cell_cursor=byte;break;}
        }
    } else if(empty_count) {
        for(uint8_t step=0;step<64;step++) {
            uint8_t byte=(tile_cursor+step)&63,mask=empty[byte];
            if(mask){tile=(uint16_t)byte*8+first_bit(mask);tile_cursor=byte;break;}
        }
    }
    if(tile==CS_OBJ_NO_TILE) {
        if(!cs_direct_cells_marked){cs_direct_mark_cells(shown_end);cs_direct_cells_marked=1;}
        tile=cs_direct_unused_cell();
        if(tile==CS_OBJ_NO_TILE)return tile;
        if(!large) { /* its other tiles are for the next small blocks */
            evict_tile(tile+1);evict_tile(tile+16);evict_tile(tile+17);
            tile_cursor=tile>>3;
        }
    }
    return store_block(tile,block);
}
#endif
uint8_t cs_obj_cache_ready(uint16_t block) {
    uint16_t tile;
    if(block>=CS_NATIVE_BLOCK_COUNT || !resident[block]) return 0;
    tile=resident[block]-1;return (ready[tile>>3]>>(tile&7))&1;
}
void cs_obj_cache_pin_address(uint16_t tile,uint8_t size) {
    pin_tile(tile);
    if(size==16){pin_tile(tile+1);pin_tile(tile+16);pin_tile(tile+17);}
}
uint16_t cs_obj_cache_request_masked(uint16_t block,int16_t x,int16_t y,uint8_t size,uint8_t flip) {
    uint16_t tile=CS_OBJ_NO_TILE,key;uint8_t step,phase,found=0;
    const uint8_t *source;
    if((block&0xc000u)==CS_OBJ_MASKED_FIXED) {
        uint16_t original=block&511u;
        if(size==16&&(original+17>=512||(original&15)==15))return CS_OBJ_NO_TILE;
        source=cs_obj_pixels+(original<<5);
    } else {
        uint16_t original=block&0x7fffu;uint32_t offset;
        if(original>=CS_NATIVE_BLOCK_COUNT)return CS_OBJ_NO_TILE;
        offset=original<CS_NATIVE_LARGE_BLOCK_COUNT?(uint32_t)original<<7:
            CS_NATIVE_SMALL_BLOCK_BASE+((uint32_t)(original-CS_NATIVE_LARGE_BLOCK_COUNT)<<5);
        source=cs_native_pixels+offset;
    }
    if(size==16) {
        prepare_cells();
        for(phase=0;phase<2&&!found;phase++)for(step=0;step<16;step++) {
            uint8_t byte=(cell_cursor+step)&15,mask=cells[byte];
            if(!phase)mask&=empty_cells[byte];
            if(mask){tile=cell_base(byte*8+first_bit(mask));cell_cursor=byte;found=1;break;}
        }
    } else {
        for(step=0;step<64;step++) {
            uint8_t byte=(tile_cursor+step)&63,mask=(uint8_t)~(reserved[byte]|gpu[byte]|plan[byte]);
            if(empty_count)mask&=empty[byte];
            if(mask){tile=(uint16_t)byte*8+first_bit(mask);tile_cursor=byte;found=1;break;}
        }
    }
    if(!found){++cs_obj_cache_blocked;return CS_OBJ_NO_TILE;}
    evict_tile(tile);
    if(size==16){evict_tile(tile+1);evict_tile(tile+16);evict_tile(tile+17);}
    key=0x8000u|(size==16?0x4000u:0)|tile;own_tile(tile,key-1);
    if(size==16) {
        own_tile(tile+1,key-1);own_tile(tile+16,key-1);own_tile(tile+17,key-1);
        memcpy(cs_obj_pixels+(tile<<5),source,64);
        memcpy(cs_obj_pixels+(tile<<5)+512,source+((block&0xc000u)==CS_OBJ_MASKED_FIXED?512:64),64);
    } else memcpy(cs_obj_pixels+(tile<<5),source,32);
    cs_cross_mask(cs_obj_pixels+(tile<<5),x,y,size,flip);
    refresh_cell(tile_cell(tile));cs_obj_dirty_rows|=(uint16_t)1<<(tile>>5);
    ++cs_obj_cache_misses;return tile;
}
void cs_obj_cache_uploaded(uint8_t row) {
    uint8_t byte;
    if(row>=16) return;
    /* Nonresident readiness bits are irrelevant: own_tile clears its bit
       before staging new data. Avoid scanning 32 keys inside a VBlank. */
    byte=row*4;ready[byte]=ready[byte+1]=ready[byte+2]=ready[byte+3]=255;
    cs_obj_dirty_rows&=(uint16_t)~((uint16_t)1<<row);
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* cs_direct_pin_shown reads the tiles on screen from OAM when art must load. */
void cs_obj_cache_commit(void) {}
#else
void cs_obj_cache_commit(void) {memcpy(gpu,plan,sizeof(gpu));}
#endif
