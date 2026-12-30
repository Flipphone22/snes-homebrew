/* CPU-side scene preparation; no MMIO or DMA occurs in this file. */
#include "native_sprite_scene.h"
#include "native_sprite_jobs.h"
#include "native_sprite_direct.h"
#include "native_present.h"
#include "native_fill.h"
#include "native_sprite_data.h"
#include "native_dialogue.h"
#include "window.h"
#include "native_obj_cache.h"
#include "native_cross.h"
#include <string.h>
#ifdef CS_NATIVE65816
#include "sfx_cache.h"
#include "native_flash.h"
#include "native_core.h"
#include "native_frontend.h"
#include "native_credits.h"
#define POLL_SOUND() cs_sfx_poll()
#else
#define POLL_SOUND() ((void)0)
#endif
#define ACCEPTED 0x80u
_Static_assert(WATER_COVERED==CS_NATIVE_GROUP_WORLD_EFFECT,"effect group flag in the header");
#define CORE_COMPOSITE 0x10u
#define PALETTE_COUNT (sizeof(cs_native_palettes)/sizeof(cs_native_palettes[0]))
/* The optional assembly paths (port/native/entity_hotspots.S) read and update
 * the retained scene directly, so that build gives this state external names.
 * The layout asserts beside the assembly declarations pin every offset. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
#define CS_SCENE_STATE
#else
#define CS_SCENE_STATE static
#endif
/* Fixed-size WRAM descriptors move when an actor enters/leaves the scene.
 * Explicit volatile field stores keep these small overlapping-array moves
 * inline rather than routing each record through the generic copy runtime.
 * No descriptor fields, array strides, or traversal orders change. */
static __attribute__((always_inline)) inline void copy_scene_part(volatile ScenePart *dst,const ScenePart *src) {
    dst->block=src->block;dst->tile=src->tile;
    dst->x=src->x;dst->y=src->y;
    dst->properties=src->properties;dst->large=src->large;dst->job=src->job;
}
static __attribute__((always_inline)) inline void copy_draw_job(volatile DrawJob *dst,const DrawJob *src) {
    dst->sprite=src->sprite;dst->frame=src->frame;dst->tile=src->tile;
    dst->x=src->x;dst->y=src->y;
    dst->flip=src->flip;dst->width=src->width;dst->height=src->height;dst->palette=src->palette;
}
static __attribute__((always_inline)) inline void copy_draw_group(volatile DrawGroup *dst,const DrawGroup *src) {
    dst->start=src->start;dst->count=src->count;dst->priority=src->priority;
}
CS_SCENE_STATE ScenePart scene[128] CS_LOW_RAM("scene");
CS_SCENE_STATE uint8_t scene_count;
CS_SCENE_STATE uint16_t scene_tile_total;
CS_SCENE_STATE DrawJob jobs[128];
CS_SCENE_STATE DrawGroup groups[128];
CS_SCENE_STATE uint16_t job_count;
CS_SCENE_STATE uint8_t group_count,group_start,group_priority,group_failed;
CS_SCENE_STATE uint8_t group_world,water_foreground;
CS_SCENE_STATE uint8_t priority2=2;
uint8_t cs_native_sprite_flash;
uint8_t cs_native_sprite_ui_ready;
CS_SCENE_STATE uint16_t fixed_job_words[64];
#define fixed_jobs ((uint8_t *)fixed_job_words)
/* One past the highest fixed ID set since the map was last reset. */
CS_SCENE_STATE uint8_t fixed_high=128;
static uint8_t bands_objects[28],bands_tiles[28];
CS_SCENE_STATE uint8_t trial_objects[28],trial_tiles[28];
CS_SCENE_STATE uint8_t exact_objects[224],exact_tiles[224];
CS_SCENE_STATE uint16_t palette_masks[6];
uint16_t hardware_colors[6][16]; /* on screen, or of the frame that waits */
static uint8_t hardware_palette_valid;
CS_SCENE_STATE uint8_t palette_owner[6];
CS_SCENE_STATE uint8_t palette_preferred[PALETTE_COUNT];
static uint8_t palette_failed;
static uint16_t previous_objects;
/* The 8-line band range of the parts counted in trial_objects/trial_tiles. */
CS_SCENE_STATE uint8_t trial_first,trial_last;
#ifdef CS_NATIVE65816
#define CS_SCENE_FAR __attribute__((section(".mos.far.bss.scenereuse")))
#else
#define CS_SCENE_FAR
#endif
/* Keep the previous flattened descriptors, as the MD renderer does. These
 * two bounded maps refer into scene[]; no second pixel/OAM/scene buffer. */
CS_SCENE_STATE uint8_t cached_first[128] CS_SCENE_FAR,cached_count[128] CS_SCENE_FAR;
/* Art bits: 1 = refreshed descriptors, 2 = changed tile ownership.
 * Only vertical geometry/size changes invalidate a retained scanline budget. */
CS_SCENE_STATE uint8_t scene_cache_valid,scene_cache_eligible,scene_jobs_changed,scene_moved,scene_art_changed,scene_vertical_changed;
CS_SCENE_STATE uint8_t scene_structural_changed;
CS_SCENE_STATE uint8_t last_job_count,last_group_count,last_water_foreground;
static uint8_t hud_submitted,last_hud_submitted,hud_replayed,hud_prefix_jobs,hud_prefix_parts;
static uint8_t hud_band_objects[28] CS_SCENE_FAR,hud_band_tiles[28] CS_SCENE_FAR;
/* Largest HUD object/tile count in any band, and the HUD prefix's tile total. */
static uint8_t hud_max_objects,hud_max_tiles,hud_prefix_tiles;
/* The last 8-line band that holds a HUD part. */
static uint8_t hud_bottom_band;
/* The current scene starts with that HUD prefix (bands above are its own). */
static uint8_t scene_hud_bounded;
/* Groups the last rebuild left out for a scanline limit. Such a scene is
 * retained like any other (Jenka's ending maze: a still row of sleepers over
 * the limit rebuilt on every update, 1.3M master clocks each), with the left
 * out jobs holding no parts. Admission depends on the scanline shares of
 * every visible part, so whatever may change one (a vertical move, a frame
 * with other rows, a part crossing the screen edge, a job or group coming or
 * going) rebuilds, and the rebuild decides again. After a vertical change
 * with one group left out, dropped_group_stays() asks the rebuild's own
 * question first. */
static uint8_t scene_dropped,dropped_group;
static uint16_t hud_palette_masks[6] CS_SCENE_FAR;
uint8_t cs_native_sprite_active,cs_native_sprite_phase;
uint8_t cs_native_sprite_platform_ready=1;
uint8_t cs_native_sprite_oam[544] CS_LOW_RAM("oam");
uint16_t cs_native_sprite_colors[6][16];
uint8_t cs_native_sprite_rows[16],cs_native_sprite_row_head,cs_native_sprite_row_count;
uint8_t cs_native_sprite_palette_dirty;
uint16_t cs_native_sprite_commit_bytes,cs_native_sprite_dialog_bytes,cs_native_sprite_commit_total;
uint16_t cs_native_sprite_frames,cs_native_sprite_holds,cs_native_sprite_dropped;
uint16_t cs_native_sprite_palette_failures,cs_native_sprite_missing;
volatile uint16_t cs_native_sprite_last_type;
uint16_t cs_native_sprite_reused,cs_native_sprite_reuse_moved;
uint16_t cs_native_sprite_animation_reused;
uint16_t cs_native_sprite_hud_reused,cs_native_sprite_hud_parts_reused;

#ifdef CS_NATIVE_ASM_HOTSPOTS
_Static_assert(sizeof(DrawJob)==14 && __builtin_offsetof(DrawJob,sprite)==0 && __builtin_offsetof(DrawJob,frame)==2 &&
    __builtin_offsetof(DrawJob,tile)==4 && __builtin_offsetof(DrawJob,x)==6 && __builtin_offsetof(DrawJob,y)==8 &&
    __builtin_offsetof(DrawJob,flip)==10 && __builtin_offsetof(DrawJob,width)==11 && __builtin_offsetof(DrawJob,height)==12,"DrawJob assembly layout");
_Static_assert(sizeof(DrawGroup)==3 && __builtin_offsetof(DrawGroup,start)==0 && __builtin_offsetof(DrawGroup,count)==1 &&
    __builtin_offsetof(DrawGroup,priority)==2,"DrawGroup assembly layout");
_Static_assert(sizeof(ScenePart)==11 && __builtin_offsetof(ScenePart,x)==4 && __builtin_offsetof(ScenePart,y)==6,"ScenePart assembly layout");
_Static_assert(sizeof(CSNativeSprite)==8 && __builtin_offsetof(CSNativeSprite,first)==0 && __builtin_offsetof(CSNativeSprite,frames)==2 &&
    __builtin_offsetof(CSNativeSprite,width)==4,"sprite table assembly layout");
_Static_assert(CS_SCENE_COLLECT==0,"assembly constants");
_Static_assert(__builtin_offsetof(ScenePart,block)==0 && __builtin_offsetof(ScenePart,tile)==2 &&
    __builtin_offsetof(ScenePart,large)==9 && CS_OBJ_MASKED==0x8000u && CS_OBJ_NO_TILE==0xffffu,"re-pin assembly layout");
extern uint8_t cs_scene_repin_asm(void);
_Static_assert(sizeof(CSNativeFrame)==4 && __builtin_offsetof(CSNativeFrame,first)==0 && __builtin_offsetof(CSNativeFrame,count)==2 &&
    sizeof(CSNativePart)==6 && __builtin_offsetof(CSNativePart,block)==0 && __builtin_offsetof(CSNativePart,x)==2 &&
    __builtin_offsetof(CSNativePart,y)==3 && __builtin_offsetof(CSNativePart,flags)==4 &&
    __builtin_offsetof(ScenePart,properties)==8 && __builtin_offsetof(ScenePart,job)==10 &&
    __builtin_offsetof(CSNativeSprite,height)==5 && sizeof(scene_tile_total)==2,"animation assembly layout");
/* Working storage of the assembly actor submission; nothing persists in it. */
uint16_t cs_scene_scratch[14]; /* word 13 (+26): entity_hotspots.S's sprite record offset */
const uint16_t cs_native_block_count=CS_NATIVE_BLOCK_COUNT;
const uint16_t cs_native_large_block_count=CS_NATIVE_LARGE_BLOCK_COUNT;
/* cs_native_sprite_frame_asm (entity_hotspots.S): sprite bound, DrawJob
 * width/height/tile offsets and the byte-sized state it reads. */
const uint16_t cs_native_sprite_count=CS_NATIVE_SPRITE_COUNT;
_Static_assert(__builtin_offsetof(DrawJob,tile)==4&&__builtin_offsetof(DrawJob,width)==11&&__builtin_offsetof(DrawJob,height)==12&&
    sizeof(group_world)==1&&sizeof(job_count)==2&&sizeof(cached_first[0])==1&&sizeof(cached_count[0])==1&&CS_SCENE_COLLECT==0,
    "retained frame assembly layout");
extern uint8_t cs_native_sprite_frame_asm(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height);
/* cs_native_sprite_fixed's retained-move block (entity_hotspots.S): 1 when
 * done, 0 having written nothing. mapped is the priority after priority2,
 * flags FIXED|hflip|vflip<<1, size 8 or 16. */
extern uint8_t cs_native_sprite_fixed_asm(int16_t x,int16_t y,uint16_t tile,uint8_t id,uint8_t mapped,
    uint8_t flags,uint8_t palette,uint8_t size);
_Static_assert(sizeof(fixed_job_words)==128&&sizeof(fixed_high)==1&&sizeof(group_count)==1&&
    sizeof(last_group_count)==1&&sizeof(scene_cache_valid)==1&&__builtin_offsetof(DrawJob,palette)==13&&
    FIXED==0x80u,"fixed job assembly layout");
extern uint8_t cs_scene_exact_add_asm(uint8_t first,uint8_t end,uint8_t mode);
_Static_assert(sizeof(exact_objects)==224 && sizeof(exact_tiles)==224 && sizeof(exact_objects[0])==1 && __builtin_offsetof(ScenePart,y)==6 && __builtin_offsetof(ScenePart,large)==9,"exact scanline assembly layout");
_Static_assert(__builtin_offsetof(CSNativeSprite,palette)==6 && sizeof(cs_native_palettes[0])==32 &&
    sizeof(cs_native_sprite_colors[0])==32 && sizeof(cs_native_used_colors[0])==2 &&
    __builtin_offsetof(DrawJob,palette)==13,"insertion assembly layout");
extern void cs_scene_remove_job_asm(uint8_t index,uint8_t first,uint8_t g);
extern void cs_scene_insert_job_asm(uint8_t index,uint8_t first,uint8_t g);
extern void cs_scene_open_part_asm(uint8_t first);
/* moved_scene_fits' band scan (entity_hotspots.S): two 28-band counters,
 * 32 objects and 34 tiles per band, 8-line bands over 224 lines. */
extern uint8_t cs_scene_bands_fit_asm(void);
extern uint8_t cs_scene_bands_from_asm(uint8_t first);
extern uint8_t cs_scene_window_fits_asm(void);
_Static_assert(sizeof(trial_first)==1&&sizeof(trial_last)==1,"band window layout");
_Static_assert(sizeof(trial_objects)==28&&sizeof(trial_tiles)==28&&sizeof(trial_objects[0])==1,"band counter layout");
/* The colour comparison of the --asm-hotspots overlay (cs_scene_palette_equal_asm):
 * every colour selected by the mask, from index 1, must be equal. */
extern uint8_t cs_scene_palette_equal_asm(const uint16_t*,const uint16_t*,uint16_t);
#define cs_scene_reconcile_palette_asm cs_scene_palette_equal_asm
#endif
/* Sprites an insertion could not place because their colours were not in the
 * hardware palettes (the first bullet of a burst, a hit caret). The rebuild
 * that follows, and every later one, gives them a palette slot after its own
 * jobs when one is free, so the next such sprite is an insertion. */
static uint16_t wanted_sprites[4];
static uint8_t wanted_next;
static void want_palette(uint16_t sprite) {
    uint8_t w;
    for(w=0;w<4;w++)if(wanted_sprites[w]==sprite)return;
    wanted_sprites[wanted_next]=sprite;wanted_next=(wanted_next+1)&3;
}
/* Jobs submitted but not shown this update (see cs_native_sprite_hide_since). */
#define HIDDEN_JOBS 8
static uint8_t hidden_jobs[HIDDEN_JOBS],hidden_count,last_hidden_count;
/* A rebuild leaves a hidden group out, as when it is not submitted: it then
 * takes no scanline share or palette from a group that is shown. The jobs
 * left out are remembered; any other hidden set needs the next rebuild. */
static uint8_t hidden_excluded,excluded_jobs[HIDDEN_JOBS],excluded_count;
static uint8_t group_hidden(const DrawGroup *group) {
    uint16_t j;uint8_t k;
    for(j=group->start;j<(uint16_t)group->start+group->count;j++) {
        for(k=0;k<hidden_count;k++)if(hidden_jobs[k]==j)break;
        if(k==hidden_count)return 0;
    }
    return 1;
}
static uint8_t reusable_context(void) {
#ifdef CS_NATIVE65816
    if(cs_core_mode||cs_frontend_active)return 0;
#endif
    return !cs_cross_enabled&&!cs_native_sprite_flash;
}

static uint8_t whole_job_visible(int16_t x,int16_t y,uint8_t width,uint8_t height) {
    return x>=0&&y>=0&&(uint16_t)x+width<=256u&&(uint16_t)y+height<=224u;
}
#ifndef CS_NATIVE_ASM_HOTSPOTS /* the retained scene */
static uint8_t reconcile_single_group(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height);
static uint8_t swap_cached_sprite(uint16_t sprite,uint8_t width,uint8_t height);
static uint8_t swap_job_sprite(uint8_t index,uint16_t sprite,uint8_t world,uint8_t width,uint8_t height);
static void set_cached_sprite(uint8_t index,uint16_t sprite,uint8_t slot);
static uint8_t resident_palette_slot(uint16_t sprite);
static uint8_t remove_absent_groups(uint8_t fixed,uint16_t sprite,uint8_t flags,uint8_t width,uint8_t height);
static uint8_t reflatten_job(uint16_t index,uint16_t frame,int16_t x,int16_t y,uint8_t flip);
/* Out of line: keeps cs_native_sprite_fixed's common path as compact as it was. */
static __attribute__((noinline)) void fixed_absent_groups(uint8_t large) {
    remove_absent_groups(1,0,0,large?16:8,large?16:8);
}
/* The group this update opened by insertion; later jobs of it are inserted
 * after its earlier ones (a damage number's digits). */
static uint8_t inserted_group=255;
/* As on MD, a frame change need not rebuild unrelated actors. Reuse the
 * existing flattened range when its length is stable and nothing clips.
 * assign_palette reserves colors for the whole sprite, across all frames,
 * so retaining this sprite's palette slot cannot introduce a new conflict.
 * Changed tiles still go through the normal pending/GPU pin transaction. */
static uint8_t animate_cached_job(uint8_t index,uint16_t frame,int16_t x,int16_t y,uint8_t flip) {
    const DrawJob *job=&jobs[index];
    const CSNativeFrame *next=&cs_native_frames[frame];
    uint16_t first=cached_first[index],p;
    if(next->count!=cached_count[index] || first+next->count>scene_count ||
       !whole_job_visible(job->x,job->y,job->width,job->height) ||
       !whole_job_visible(x,y,job->width,job->height))return 0;
    for(p=0;p<next->count;p++) {
        const CSNativePart *part=&cs_native_parts[next->first+p];
        uint8_t size=(part->flags&4)?8:16;
        if((uint16_t)part->x+size>job->width || (uint16_t)part->y+size>job->height)return 0;
    }
    for(p=0;p<next->count;p++) {
        const CSNativePart *part=&cs_native_parts[next->first+p];
        ScenePart *retained=&scene[first+p];uint8_t size=(part->flags&4)?8:16;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        /* As in the assembly path: resident art is pinned in the current plan
         * at once, and only a miss asks prepare for the re-pin and request. */
        if(retained->block!=part->block){
            retained->tile=cs_obj_cache_pin(part->block);
            if(retained->tile==CS_OBJ_NO_TILE)scene_art_changed|=2;
        }
#else
        if(retained->block!=part->block){retained->tile=CS_OBJ_NO_TILE;scene_art_changed|=2;}
#endif
        retained->block=part->block;
        retained->x=x+((flip&1)?job->width-part->x-size:part->x);
        { int16_t next_y=y+((flip&2)?job->height-part->y-size:part->y);
          if(retained->y!=next_y||retained->large!=(size==16))scene_vertical_changed=1;
          scene_tile_total=scene_tile_total-retained->large+(size==16);
          retained->y=next_y;
        }
        retained->properties=(retained->properties&63)|(((part->flags^flip)&3)<<6);
        retained->large=size==16;
    }
    scene_art_changed|=1;scene_moved=1;return 1;
}
static uint8_t same_visible_parts(uint8_t index,int16_t x,int16_t y);
static void move_cached_job(uint8_t index,int16_t x,int16_t y) {
    const DrawJob *job=&jobs[index];uint16_t p,end;
    int16_t dx,dy;
    if(x==job->x&&y==job->y)return;
    /* A job crossing the screen edge keeps its flattened parts when exactly
     * the same parts are visible before and after the move: a rebuild would
     * collect those parts, in that order, at the moved positions. */
    if((!whole_job_visible(job->x,job->y,job->width,job->height)||
        !whole_job_visible(x,y,job->width,job->height))&&!same_visible_parts(index,x,y)) {
        /* Other parts are visible at the new position: replace the job's
         * parts in place, as for a new pose; a rebuild only if that fails. */
        if(!reflatten_job(index,job->frame,x,y,job->flip&3))scene_jobs_changed=1;
        return;
    }
    p=cached_first[index];end=p+cached_count[index];
    if(end>scene_count){scene_jobs_changed=1;return;}
    dx=x-job->x;dy=y-job->y;
    if(dy)scene_vertical_changed=1;
    { ScenePart *part=scene+p;
      for(;p<end;p++,part++){part->x+=dx;part->y+=dy;}
    }
    scene_moved=1;
}

#endif
static uint8_t visible(int16_t x,int16_t y,uint8_t size) {
    return (uint16_t)((uint16_t)x+size-1)<(uint16_t)(255+size) && (uint16_t)((uint16_t)y+size-1)<(uint16_t)(223+size);
}
static void position(const DrawJob *job,const CSNativePart *part,int16_t *x,int16_t *y) {
    uint8_t size=(part->flags&4)?8:16;
    *x=job->x+((job->flip&1)?job->width-part->x-size:part->x);
    *y=job->y+((job->flip&2)?job->height-part->y-size:part->y);
}
static uint8_t part_visible(const DrawJob *job,const CSNativePart *part,int16_t *x,int16_t *y) {
    if(part->x>=job->width || part->y>=job->height) return 0;
    position(job,part,x,y);return visible(*x,*y,(part->flags&4)?8:16);
}
static void add_band(int16_t y,uint8_t size) {
    uint8_t first=y<0?0:(uint16_t)y>>3;
    int16_t last=y+size-1;uint8_t band;
    if(last>223) last=223;
    last=(uint16_t)last>>3;
    if(first<trial_first) trial_first=first;
    if(last>trial_last) trial_last=last;
    for(band=first;band<=last;band++) {
        ++trial_objects[band];trial_tiles[band]+=size>>3;
    }
}
#ifndef CS_NATIVE_ASM_HOTSPOTS
/* (After add_band: the --asm-hotspots overlay replaces part_visible.) */
/* Out of line: the edge case must not cost move_cached_job's common path. */
static __attribute__((noinline)) uint8_t same_visible_parts(uint8_t index,int16_t x,int16_t y) {
    const DrawJob *job=&jobs[index];DrawJob moved;
    const CSNativeFrame *f;uint16_t p,count=0;int16_t px,py;
    if(job->flip&FIXED) {
        uint8_t now=visible(x,y,job->width)!=0;
        return (visible(job->x,job->y,job->width)!=0)==now&&cached_count[index]==now;
    }
    copy_draw_job(&moved,job);moved.x=x;moved.y=y;
    f=&cs_native_frames[job->frame];
    for(p=0;p<f->count;p++) {
        const CSNativePart *part=&cs_native_parts[f->first+p];
        uint8_t before=part_visible(job,part,&px,&py)!=0;
        if(before!=(part_visible(&moved,part,&px,&py)!=0))return 0;
        count+=before;
    }
    return count==cached_count[index];
}
static uint8_t scene_exact_fits(void);
static uint8_t moved_scene_fits(void) {
    uint16_t p;uint8_t band,first,last,size;
    /* A whole scene within one scanline budget fits every vertical layout. */
    if(scene_count<=32&&scene_tile_total<=34)return 1;
    /* The HUD prefix does not move: its busiest band plus every other part
     * bounds any scanline. The HUD alone is about 28 objects in four bands. */
    if(scene_hud_bounded&&scene_count>=hud_prefix_parts&&
       (uint16_t)(scene_count-hud_prefix_parts)+hud_max_objects<=32&&
       (uint16_t)(scene_tile_total-hud_prefix_tiles)+hud_max_tiles<=34)return 1;
    /* The world's parts alone are within one scanline budget, so every line
     * the HUD does not reach fits; a line it reaches holds at most the HUD's
     * busiest band plus the world parts that start above the HUD's bottom. */
    if(scene_hud_bounded&&scene_count>=hud_prefix_parts&&
       (uint16_t)(scene_count-hud_prefix_parts)<=32&&(uint16_t)(scene_tile_total-hud_prefix_tiles)<=34) {
        uint8_t objects=hud_max_objects,tiles=hud_max_tiles;
        int16_t bottom=((int16_t)hud_bottom_band+1)*8;
        const ScenePart *part=scene+hud_prefix_parts;
        uint16_t q;
        for(q=hud_prefix_parts;q<scene_count;q++,part++)if(part->y<bottom){++objects;tiles+=1+part->large;}
        if(objects<=32&&tiles<=34)return 1;
    }
#ifdef CS_NATIVE_ASM_HOTSPOTS
    /* Every vertical move of a crowded scene (over 32 objects) rescans all
     * parts here; the assembly does the same scan (entity_hotspots.S). */
    /* The HUD prefix does not move: start from its bands and scan the rest. */
    if(scene_hud_bounded&&hud_prefix_parts&&scene_count>=hud_prefix_parts) {
        memcpy(trial_objects,hud_band_objects,sizeof(trial_objects));memcpy(trial_tiles,hud_band_tiles,sizeof(trial_tiles));
        if(cs_scene_bands_from_asm(hud_prefix_parts))return 1;
    } else if(cs_scene_bands_fit_asm())return 1;
    (void)p;(void)band;(void)first;(void)last;(void)size;
    /* The scan counted every band and left the first and last band over a
     * limit in trial_first/trial_last: only lines between them can be over
     * (Hell's crowded scenes recounted all 224 lines on every vertical move).
     * Each run of adjacent over bands is counted on its own: Hell B1's over
     * bands lie apart, and one window between them was most of the screen. */
    {
        uint8_t b=trial_first,last=trial_last;
        while(b<=last) {
            uint8_t end=b;
            if(trial_objects[b]<=32&&trial_tiles[b]<=34){++b;continue;}
            while(end<last&&(trial_objects[end+1]>32||trial_tiles[end+1]>34))++end;
            trial_first=b;trial_last=end;
            if(!cs_scene_window_fits_asm())return 0;
            b=end+1;
        }
        return 1;
    }
#else
    memset(trial_objects,0,sizeof(trial_objects));memset(trial_tiles,0,sizeof(trial_tiles));
    for(p=0;p<scene_count;p++) {
        int16_t bottom;
        size=scene[p].large?16:8;
        first=scene[p].y<0?0:(uint16_t)scene[p].y>>3;
        bottom=scene[p].y+size-1;if(bottom>223)bottom=223;
        last=(uint16_t)bottom>>3;
        for(band=first;band<=last;band++) {
            if(++trial_objects[band]>32)goto exact;
            trial_tiles[band]+=size>>3;if(trial_tiles[band]>34)goto exact;
        }
    }
    return 1;
exact:
#endif
    /* 8-line bands overestimate: check the exact scanlines before rebuilding. */
    return scene_exact_fits();
}
/* The retained scene's exact per-scanline budget (32 objects, 34 tiles), as
 * exact_fits counts it for a rebuild. When the coarse 8-line band check of a
 * moved scene fails but every line fits, a rebuild would admit every group in
 * the same order and produce this same scene, so the scene is kept. A rebuild
 * asks the same question of its accepted parts plus the candidate group:
 * they are exactly scene[0..scene_count) then (the order of counting cannot
 * change whether some line ends over a limit). */
#ifdef CS_NATIVE_ASM_HOTSPOTS
extern uint8_t cs_scene_scanline_add_asm(uint8_t*,uint8_t*,uint16_t,uint16_t,uint8_t);
#endif
static uint8_t scene_exact_fits(void) {
    uint16_t p;
    memset(exact_objects,0,sizeof(exact_objects));memset(exact_tiles,0,sizeof(exact_tiles));
    for(p=0;p<scene_count;p++) {
        int16_t y=scene[p].y,end;uint8_t size=scene[p].large?16:8;
        end=y+size;if(end>224)end=224;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        if(!cs_scene_scanline_add_asm(exact_objects,exact_tiles,y<0?0:(uint16_t)y,(uint16_t)end,size>>3))return 0;
#else
        { uint16_t line;
          for(line=y<0?0:(uint16_t)y;line<(uint16_t)end;line++) {
              if(++exact_objects[line]>32)return 0;
              exact_tiles[line]+=size>>3;if(exact_tiles[line]>34)return 0;
          }
        }
#endif
    }
    return 1;
}
#endif
static uint8_t compatible(uint8_t slot,uint8_t palette,uint16_t mask) {
    uint8_t color;
    if(palette_owner[slot]==palette) return 1;
    mask=(mask&palette_masks[slot])>>1;
    for(color=1;mask;color++,mask>>=1) if(mask&1)
        if(cs_native_sprite_colors[slot][color]!=cs_native_palettes[palette][color]) return 0;
    return 1;
}
static uint8_t assign_palette(uint16_t sprite) {
    uint8_t palette=cs_native_sprites[sprite].palette,slot,pass,color;
    uint16_t mask=cs_native_used_colors[sprite];
    for(pass=0;pass<7;pass++) {
        slot=pass==0?palette_preferred[palette]:pass-1;
        if(slot>=6 || !compatible(slot,palette,mask)) continue;
        if(!palette_masks[slot]) {
            memcpy(cs_native_sprite_colors[slot],cs_native_palettes[palette],32);
            palette_owner[slot]=palette;
        } else if(palette_owner[slot]!=palette) {
            uint16_t remaining=mask>>1;
            for(color=1;remaining;color++,remaining>>=1) if(remaining&1)
                cs_native_sprite_colors[slot][color]=cs_native_palettes[palette][color];
            palette_owner[slot]=255;
        }
        palette_masks[slot]|=mask;palette_preferred[palette]=slot;
        return slot+1; /* OBJ palette 0 is the existing bullet placeholder; 7 is Quote. */
    }
    ++cs_native_sprite_palette_failures;return 255;
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
static uint8_t direct_palettes_assigned;
/* Palettes for the listed sprites, which are the whole scene: into colors no
 * other sprite of it uses, else all six anew. Uses up the list, and the bit
 * that marks its sprites in cs_direct_slots. */
uint8_t cs_direct_assign_palettes(uint16_t *sprites,uint8_t count) {
    uint8_t n,anew;
    direct_palettes_assigned=1;
    for(anew=0;;anew=1) {
        memset(palette_masks,0,sizeof(palette_masks));memset(palette_owner,255,sizeof(palette_owner));
        if(anew) {
            memcpy(cs_native_sprite_colors,hardware_colors,sizeof(hardware_colors));
            cs_direct_palettes_changed();
        } else cs_direct_keep_kinds();
        for(n=0;n<count;n++) {
            uint8_t slot=cs_direct_slots[sprites[n]]>>1;
            if(slot)palette_masks[slot-1]|=cs_native_used_colors[sprites[n]];
        }
        for(n=0;n<count;n++)if(cs_direct_slots[sprites[n]]<2) {
            uint8_t slot=assign_palette(sprites[n]);
            if(slot==255)break;
            cs_direct_slots[sprites[n]]=slot<<1;
            cs_present_poll();
        }
        if(n==count)break;
        if(anew)return 0;
    }
    /* Sprites not in this scene may have lost their colors. */
    for(n=0;n<count;n++)sprites[n]|=(uint16_t)(cs_direct_slots[sprites[n]]&0xfe)<<12;
    fill_words((uint16_t *)cs_direct_slots,0,(CS_NATIVE_SPRITE_COUNT+1)/2);
    for(n=0;n<count;n++)cs_direct_slots[sprites[n]&0xfff]=(uint8_t)(sprites[n]>>12);
    return 1;
}
#endif
static void emit(uint8_t id,int16_t x,int16_t y,uint16_t tile,uint8_t properties,uint8_t large) {
    uint16_t offset=(uint16_t)id*4;
    cs_native_sprite_oam[offset]=(uint8_t)x;cs_native_sprite_oam[offset+1]=(uint8_t)y;
    cs_native_sprite_oam[offset+2]=(uint8_t)tile;
    cs_native_sprite_oam[offset+3]=properties|((tile>>8)&1);
    cs_native_sprite_oam[512+(id>>2)]|=((x<0?1:0)|(large?2:0))<<((id&3)*2);
}
void cs_native_sprite_begin(void) {
    if(cs_native_sprite_phase==CS_SCENE_PRESENTED) cs_native_sprite_committed();
    if(cs_native_sprite_phase==CS_SCENE_PENDING || cs_native_sprite_phase==CS_SCENE_BLOCKED) {
        ++cs_native_sprite_holds;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        cs_direct_hold();
#endif
        return;
    }
    cs_native_sprite_phase=CS_SCENE_COLLECT;job_count=group_count=0;
    scene_jobs_changed=scene_moved=scene_art_changed=scene_vertical_changed=0;
    scene_structural_changed=0;hidden_count=0;
#ifndef CS_NATIVE_ASM_HOTSPOTS
    inserted_group=255;
#endif
    hud_submitted=hud_replayed=0;
    palette_failed=0;
    /* Each word is real WRAM storage; byte aliases retain the fixed-ID map.
     * Only the words holding IDs set since the last reset need resetting:
     * every entry from fixed_high on is still 255 (fixed_high starts at 128,
     * so the first reset clears the whole map). Volatile word stores keep
     * this from becoming a generic memset call. */
    { uint8_t words=(uint8_t)((fixed_high+1)>>1);
      for(uint8_t i=0;i<words;i++)((volatile uint16_t *)fixed_job_words)[i]=0xffffu;
      fixed_high=0; }
#ifdef CS_NATIVE_ASM_HOTSPOTS
    direct_palettes_assigned=0;
    cs_direct_begin(reusable_context());
#endif
}
void cs_native_sprite_clear_scene(void) {
    /* The startup code does not clear this part of RAM. */
    memset(scene,0,sizeof(scene));
}
void cs_native_sprite_reset(void) {
    uint16_t id;
    cs_native_sprite_phase=CS_SCENE_IDLE;
    scene_cache_valid=scene_cache_eligible=0;
    last_hud_submitted=hud_submitted=hud_replayed=0;
    memset(cs_native_sprite_oam,0,sizeof(cs_native_sprite_oam));
    for(id=0;id<128;id++) cs_native_sprite_oam[id*4+1]=240;
    previous_objects=0;
    hardware_palette_valid=0;
    memset(hardware_colors,0,sizeof(hardware_colors));
    memset(palette_preferred,255,sizeof(palette_preferred));
#ifdef CS_NATIVE_ASM_HOTSPOTS
    /* The stage's sheets may give the same actors other art. */
    memset(cs_native_sprite_colors,0,sizeof(cs_native_sprite_colors));
    for(id=0;id<128;id++)jobs[id].tile=0;
    cs_direct_palettes_changed();
#endif
    wanted_sprites[0]=wanted_sprites[1]=wanted_sprites[2]=wanted_sprites[3]=0;wanted_next=0;
    cs_native_sprite_begin();
}
#ifndef CS_NATIVE_ASM_HOTSPOTS
void cs_native_sprite_group_begin(uint8_t priority) {
    if(priority==2)priority=priority2;
    group_start=job_count;group_priority=priority;group_failed=0;group_world=0;
}
void cs_native_sprite_group_begin_world(uint8_t priority){cs_native_sprite_group_begin(priority);group_world=WATER_COVERED|FLASH_COVERED;}
void cs_native_sprite_group_begin_world_effect(uint8_t priority){cs_native_sprite_group_begin(priority);group_world=WATER_COVERED;}
#endif
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* Sprites already placed had their priority from the old setting. */
void cs_native_sprite_water(uint8_t enabled) {
    if(water_foreground!=enabled)cs_direct_open=0;
    water_foreground=enabled;
}
#else
void cs_native_sprite_water(uint8_t enabled){water_foreground=enabled;}
#endif
#ifndef CS_NATIVE_ASM_HOTSPOTS
static void scene_close(uint8_t at,uint8_t n);
static void jobs_close(uint16_t index);
/* The old group here has the same first jobs and more after them (a bullet
 * losing its trail): its extra last jobs leave the scene as a whole old group
 * does in remove_old_group. On any doubt nothing is touched and group_end
 * marks the scene changed. */
static __attribute__((noinline)) void shrink_group(uint8_t keep) {
    uint16_t g=group_count,first_job=(uint16_t)group_start+keep,extra=groups[g].count-keep,j,p;
    if(!reusable_context()||(uint16_t)group_start+groups[g].count>last_job_count)return;
    for(j=first_job;j<first_job+extra;j++) {
        if(jobs[j].flip&FIXED)return;
        if((uint16_t)cached_first[j]+cached_count[j]>scene_count)return;
        for(p=cached_first[j];p<(uint16_t)cached_first[j]+cached_count[j];p++)if(scene[p].job!=j)return;
    }
    for(j=0;j<extra;j++) {
        uint8_t first=cached_first[first_job],n=cached_count[first_job];
        for(p=first;p<(uint16_t)first+n;p++)scene_tile_total-=1+scene[p].large;
        scene_close(first,n);jobs_close(first_job);
    }
    groups[g].count=keep;
    for(j=g+1;j<last_group_count;j++)groups[j].start-=extra;
    scene_structural_changed=1;scene_moved=scene_vertical_changed=1;
}
void cs_native_sprite_group_end(void) {
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT) return;
    if(group_failed) {scene_jobs_changed=1;job_count=group_start;++cs_native_sprite_dropped;return;}
    if(job_count>group_start) {
        /* One address computation for the group record (3-byte stride). */
        DrawGroup *g=&groups[group_count];
        uint8_t count=(uint8_t)(job_count-group_start);
        if(scene_cache_valid&&!scene_jobs_changed&&group_count<last_group_count&&
           g->start==group_start&&g->count>count&&(g->priority&3)==group_priority)shrink_group(count);
        if(scene_cache_valid&&!scene_jobs_changed&&(group_count>=last_group_count||
           g->start!=group_start||g->count!=count||(g->priority&3)!=group_priority))scene_jobs_changed=1;
        g->start=group_start;g->count=count;g->priority=group_priority;++group_count;
    }
}
#endif
/* Map source world priority before comparing retained descriptors. Changing
 * submitted groups afterward would invalidate an otherwise identical scene. */
void cs_native_sprite_credits_mode(uint8_t enabled) {
    uint8_t mapped=enabled?1:2;
    if(priority2!=mapped) {
        priority2=mapped;scene_cache_valid=0;
        cs_direct_kinds_lost(); /* they were placed with the old one */
    }
#ifdef CS_NATIVE_ASM_HOTSPOTS
    cs_direct_hold();
#endif
}
#ifndef CS_NATIVE_ASM_HOTSPOTS
uint8_t cs_native_sprite_hud_prefix(void) {
    hud_replayed=0;
    hud_submitted=cs_native_sprite_phase==CS_SCENE_COLLECT&&group_count==1&&
        groups[0].start==0&&groups[0].count==job_count&&groups[0].priority==3&&!group_world;
    if(hud_submitted)hud_prefix_jobs=job_count;
    return hud_submitted;
}
uint8_t cs_native_sprite_repeat_hud(void) {
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT||!scene_cache_valid||!last_hud_submitted||
       job_count||group_count||!hud_prefix_jobs||hud_prefix_jobs>last_job_count||!reusable_context())return 0;
    job_count=hud_prefix_jobs;group_count=1;
    groups[0].start=0;groups[0].count=job_count;groups[0].priority=3;
    hud_submitted=hud_replayed=1;++cs_native_sprite_hud_reused;return 1;
}
/* HUD patch: when only HUD values changed (ammo, energy, health digits and
 * bars), replay the retained HUD jobs and compare each part the HUD would
 * submit with the retained job at the same position: a changed frame is an
 * animation step, a changed x a move. Anything else (another sprite, another
 * job count, a vertical change, which would leave the HUD band statistics of
 * moved_scene_fits stale) fails, and the caller submits the HUD normally. */
static uint8_t hud_patch_index,hud_patch_failed;
/* Jobs submitted but not shown this update: the off phase of a blink (the
 * player after a hit, a wall-bump caret). A hidden job keeps its place,
 * palette and scanline share in the retained scene, so the blink is no
 * structural change; only its OAM entries are parked on line 240 after
 * emission. A caller asks can_hide first and leaves the job out when it gets
 * 0 (no retained scene in this context, or the list is full). */
uint8_t cs_native_sprite_can_hide(void) {
    return cs_native_sprite_phase==CS_SCENE_COLLECT&&hidden_count<HIDDEN_JOBS&&reusable_context();
}
void cs_native_sprite_fixed_hide(uint8_t id) {
    if(cs_native_sprite_phase==CS_SCENE_COLLECT&&id<128&&fixed_jobs[id]!=255&&hidden_count<HIDDEN_JOBS)
        hidden_jobs[hidden_count++]=fixed_jobs[id];
}
uint8_t cs_native_sprite_job_mark(void) {return (uint8_t)job_count;}
/* Hides the jobs submitted since the mark (job indices follow submission
 * order, and later edits of the scene only touch later jobs). */
void cs_native_sprite_hide_since(uint8_t mark) {
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT)return;
    for(;mark<job_count&&hidden_count<HIDDEN_JOBS;mark++)hidden_jobs[hidden_count++]=mark;
}
uint8_t cs_native_sprite_hud_patch_begin(void) {
    if(!cs_native_sprite_repeat_hud())return 0;
    hud_patch_index=0;hud_patch_failed=0;return 1;
}
/* The common HUD change, written out for one part: a one-part job takes
 * another one-part frame (and, for the experience bar, another sprite of the
 * same box) whose part lies where the retained one does. Then neither the
 * position, the size nor any scanline share changes, and the result is what
 * swap_job_sprite and animate_cached_job leave: the sprite and palette slot,
 * the block and its pinned tile, the flip bits. Anything else: 0, untouched.
 * The job may also move along its row (x): the ammo count's spare first digit
 * steps 8 pixels when the count crosses 99/100. A horizontal move of a wholly
 * visible job changes no scanline share, as in move_cached_job. */
static uint8_t hud_retile(uint8_t k,uint16_t sprite,uint16_t frame,int16_t x) {
    DrawJob *job=&jobs[k];const CSNativeSprite *s;const CSNativePart *part;ScenePart *r;
    uint8_t first=cached_first[k],slot,size;
    if(cached_count[k]!=1||first>=scene_count||!sprite||sprite>=CS_NATIVE_SPRITE_COUNT)return 0;
    r=&scene[first];s=&cs_native_sprites[sprite];
    if(r->job!=k||frame<s->first||frame>=s->first+(uint16_t)s->frames*s->animations||
       cs_native_frames[frame].count!=1||s->width!=job->width||s->height!=job->height)return 0;
    part=&cs_native_parts[cs_native_frames[frame].first];size=(part->flags&4)?8:16;
    if(r->x!=job->x+part->x||r->y!=job->y+part->y||r->large!=(size==16)||
       (uint16_t)part->x+size>job->width||(uint16_t)part->y+size>job->height||
       !whole_job_visible(job->x,job->y,job->width,job->height)||
       !whole_job_visible(x,job->y,job->width,job->height))return 0;
    if(job->sprite!=sprite) {
        if(job->flip&~3u)return 0;
        /* The slot the job has holds this sprite's whole palette, or the
         * colours are resident somewhere, as for any incremental sprite. */
        slot=job->palette;
        if(slot<1||slot>6||palette_owner[slot-1]!=s->palette) {
            slot=resident_palette_slot(sprite);
            if(slot==255)return 0;
        }
        job->sprite=sprite;job->palette=slot;
        r->properties=(r->properties&~0x0eu)|(slot<<1);
    }
    if(r->block!=part->block) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
        r->tile=cs_obj_cache_pin(part->block);
        if(r->tile==CS_OBJ_NO_TILE)scene_art_changed|=2;
#else
        r->tile=CS_OBJ_NO_TILE;scene_art_changed|=2;
#endif
        r->block=part->block;
    }
    r->properties=(r->properties&63)|((part->flags&3)<<6);
    r->x+=x-job->x;job->x=x;
    job->frame=frame;scene_art_changed|=1;scene_moved=1;
    return 1;
}
/* The experience bar alternates between the same few tiles (fill, flash, fill
 * while experience is counted): what hud_retile left for a (job, sprite,
 * frame) is remembered and written back on the next request, as long as no
 * rebuild has reassigned palettes or jobs since (every rebuild clears
 * hud_tile_memo_valid, one bit per memo). */
typedef struct { uint16_t sprite,frame,block; uint8_t properties,slot,job; } HudTileMemo;
#define HUD_TILE_MEMOS 10
static HudTileMemo hud_tile_memo[HUD_TILE_MEMOS] CS_SCENE_FAR;
static uint16_t hud_tile_memo_valid;
/* 1: retained HUD job k shows sprite/frame now (already, or from memo m);
 * 0: the caller patches it through cs_native_sprite_hud_patch and then
 * calls cs_native_sprite_hud_tile_learn. */
uint8_t cs_native_sprite_hud_tile(uint8_t k,uint16_t sprite,uint16_t frame,uint8_t m) {
    DrawJob *job=&jobs[k];HudTileMemo *e;ScenePart *r;
    if(hud_patch_failed||scene_jobs_changed||k>=hud_prefix_jobs||m>=HUD_TILE_MEMOS)return 0;
    if(job->sprite==sprite&&job->frame==frame)return 1;
    e=&hud_tile_memo[m];
    if(!(hud_tile_memo_valid&(1u<<m))||e->job!=k||e->sprite!=sprite||e->frame!=frame||
       cached_count[k]!=1||cached_first[k]>=scene_count)return 0;
    r=&scene[cached_first[k]];
    if(r->job!=k)return 0;
    if(r->block!=e->block) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
        r->tile=cs_obj_cache_pin(e->block);
        if(r->tile==CS_OBJ_NO_TILE)scene_art_changed|=2;
#else
        r->tile=CS_OBJ_NO_TILE;scene_art_changed|=2;
#endif
        r->block=e->block;
    }
    r->properties=e->properties;
    job->sprite=sprite;job->frame=frame;job->palette=e->slot;
    scene_art_changed|=1;scene_moved=1;
    return 1;
}
void cs_native_sprite_hud_tile_learn(uint8_t k,uint8_t m) {
    HudTileMemo *e;const DrawJob *job=&jobs[k];const ScenePart *r;
    if(hud_patch_failed||scene_jobs_changed||k>=hud_prefix_jobs||m>=HUD_TILE_MEMOS||
       cached_count[k]!=1||cached_first[k]>=scene_count)return;
    r=&scene[cached_first[k]];
    if(r->job!=k)return;
    e=&hud_tile_memo[m];
    e->sprite=job->sprite;e->frame=job->frame;e->block=r->block;e->properties=r->properties;
    e->slot=job->palette;e->job=k;hud_tile_memo_valid|=1u<<m;
}
void cs_native_sprite_hud_patch(uint16_t sprite,uint16_t frame,int16_t x,int16_t y) {
    uint8_t k=hud_patch_index++,vertical=scene_vertical_changed;
    DrawJob *job;
    if(hud_patch_failed)return;
    job=&jobs[k];
    if(k>=hud_prefix_jobs||(job->flip&(FIXED|3))||!job->tile||job->y!=y||scene_jobs_changed) {hud_patch_failed=1;return;}
    if((job->sprite!=sprite||job->frame!=frame)&&hud_retile(k,sprite,frame,x))return;
    if(job->sprite!=sprite) {
        /* Another sprite of the same box (the experience bar's fill, flash
         * and MAX tiles): as submit_changed_frame's swap_cached_sprite and
         * animation step, only with the same part count. */
        const CSNativeSprite *s=&cs_native_sprites[sprite];
        uint16_t old=job->sprite;uint8_t old_slot=job->palette;
        if(!sprite||sprite>=CS_NATIVE_SPRITE_COUNT||frame<s->first||frame>=s->first+(uint16_t)s->frames*s->animations||
           cs_native_frames[frame].count!=cached_count[k]||!swap_job_sprite(k,sprite,0,s->width,s->height)) {hud_patch_failed=1;return;}
        if(!animate_cached_job(k,frame,x,y,0)) {set_cached_sprite(k,old,old_slot);hud_patch_failed=1;return;}
        job->frame=frame;job->x=x;
        if(scene_vertical_changed!=vertical)hud_patch_failed=1;
        return;
    }
    if(job->frame!=frame) {
        if(!animate_cached_job(k,frame,x,y,0)) {hud_patch_failed=1;return;}
        job->frame=frame;job->x=x;
        if(scene_vertical_changed!=vertical) {hud_patch_failed=1;return;}
    } else if(job->x!=x) {
        move_cached_job(k,x,y);
        if(scene_jobs_changed) {hud_patch_failed=1;return;}
    }
    job->x=x;
}
/* Continue the patch at retained HUD job k; 255: past the last one, for a
 * caller that patched only the jobs it knows to have changed. */
void cs_native_sprite_hud_patch_seek(uint8_t k) {hud_patch_index=k==255?hud_prefix_jobs:k;}
uint8_t cs_native_sprite_hud_patch_end(void) {
    /* A patched HUD is not a replay: prepare must emit its changed parts
     * (a replay keeps the HUD's OAM entries, emit_first) and a rebuild must
     * collect it again rather than preserve its old prefix. */
    if(!hud_patch_failed&&hud_patch_index==hud_prefix_jobs){hud_replayed=0;return 1;}
    /* Patched jobs and their parts stay consistent with each other; restart
     * this update's collection for the ordinary HUD submission. */
    job_count=group_count=0;hud_submitted=hud_replayed=0;
    return 0;
}
/* Boom flashes can overlap at exactly the same pose for several ticks.
   An earlier identical draw already supplies every nontransparent pixel.
   Keep the source effects/AI alive, but avoid spending OBJ fetch slots twice.
   Restrict the search to this effect so ordinary actors incur no list walk. */
static uint8_t duplicate_boomflash(uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    uint16_t g,j;
    for(g=0;g<=group_count;g++) {
        uint16_t first,last;
        if(g==group_count){first=group_start;last=job_count;}
        else{
            if(groups[g].priority!=group_priority)continue;
            first=groups[g].start;last=first+groups[g].count;
        }
        for(j=first;j<last;j++) {
            const DrawJob *old=&jobs[j];
            if(old->sprite==CS_SPR_Boomflash&&old->frame==frame&&old->x==x&&old->y==y&&old->flip==flip&&old->width==width&&old->height==height)return 1;
        }
    }
    return 0;
}
/* Keep validation and scene reconstruction out of the retained-frame path.
 * Both paths submit the same descriptors; the call boundary limits live
 * temporaries while ordinary actors only move their previous parts. */
/* The old group that starts where the submitted one does ends here: this job
 * is new at its end, even when the next old group's first job looks the same
 * (a bullet gaining its trail in front of another bullet of its kind). */
static uint8_t past_old_group(void) {
    return job_count>group_start&&group_count<last_group_count&&groups[group_count].start==group_start&&
        job_count==(uint16_t)group_start+groups[group_count].count;
}
static __attribute__((noinline)) void submit_changed_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    DrawJob *job;const CSNativeSprite *s;
    uint8_t natural_size=!width&&!height;
    if(!sprite || sprite>=CS_NATIVE_SPRITE_COUNT) {++cs_native_sprite_missing;group_failed=1;return;}
    s=&cs_native_sprites[sprite];
    if(frame<s->first || frame>=s->first+(uint16_t)s->frames*s->animations) {++cs_native_sprite_missing;group_failed=1;return;}
    if(!width) width=s->width;
    if(!height) height=s->height;
    if(width>s->width || height>s->height || (width!=s->width && (width&15)) || (height!=s->height && (height&15))) {
        ++cs_native_sprite_missing;group_failed=1;return;
    }
    if((uint16_t)((uint16_t)x+width-1)>=(uint16_t)(255+width) || (uint16_t)((uint16_t)y+height-1)>=(uint16_t)(223+height) || !cs_native_frames[frame].count) return;
    if(sprite==CS_SPR_Boomflash&&duplicate_boomflash(frame,x,y,(flip&3)|group_world,width,height))return;
    if(job_count>=128) {group_failed=1;return;}
    job=&jobs[job_count];
    if(scene_cache_valid&&!scene_jobs_changed) {
        if(job_count>=last_job_count||job->sprite!=sprite||
           (job->flip&~3u)!=group_world||job->width!=width||job->height!=height||past_old_group()) {
            /* Births and deaths first: a swap there would morph every later
             * job of the same box instead of one insertion or removal. */
            if(!reconcile_single_group(sprite,frame,x,y,flip,width,height)&&
               !(job_count<last_job_count&&job->sprite!=sprite&&swap_cached_sprite(sprite,width,height)))scene_jobs_changed=1;
            job=&jobs[job_count];
        }
        if(!scene_jobs_changed) {
            if(job->frame!=frame || (job->flip&3)!=(flip&3)) {
                if(!animate_cached_job(job_count,frame,x,y,flip)&&!reflatten_job(job_count,frame,x,y,flip))scene_jobs_changed=1;
            } else move_cached_job(job_count,x,y);
        }
    }
    ++job_count;job->sprite=sprite;job->frame=frame;job->tile=natural_size;job->x=x;job->y=y;
    job->flip=(flip&3)|group_world;job->width=width;job->height=height;
}
void cs_native_sprite_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    DrawJob *job;
    uint8_t natural_size=!width&&!height;
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT) return;
    /* Immutable asset bounds/count/dimensions were checked when this exact
     * descriptor was accepted. Retain those results and its palette; only
     * position changes. The normal path still owns every changed request.
     * Boom flashes retain their cross-group duplicate search. */
    if(natural_size&&scene_cache_valid&&!scene_jobs_changed&&job_count<last_job_count&&
       sprite&&sprite<CS_NATIVE_SPRITE_COUNT&&sprite!=CS_SPR_Boomflash) {
        job=&jobs[job_count];
        if(job->sprite==sprite&&job->frame==frame&&job->tile&&
           job->flip==((flip&3)|group_world)&&
           (uint16_t)((uint16_t)x+job->width-1)<(uint16_t)(255+job->width)&&
           (uint16_t)((uint16_t)y+job->height-1)<(uint16_t)(223+job->height)&&
           (job_count==group_start||!past_old_group())) {
            move_cached_job(job_count,x,y);
            job->x=x;job->y=y;++job_count;return;
        }
    }
    submit_changed_frame(sprite,frame,x,y,flip,width,height);
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The retained move of cs_native_sprite_frame for effects and the HUD: the
 * assembly leaf places a wholly visible retained job, the C does the rest.
 * Only for callers the C call graph reaches from game_main (effect_draw, the
 * HUD): this wrapper keeps its arguments in static-stack slots across the
 * call, and the compiler cannot see calls made from assembly (the entity loop
 * reaches cs_native_sprite_entity_c), so a wrapper reachable from there could
 * share slots with locals game_main holds across entities_update. */
void cs_native_sprite_frame_world(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    if(cs_native_sprite_frame_asm(sprite,frame,x,y,flip,width,height))return;
    cs_native_sprite_frame(sprite,frame,x,y,flip,width,height);
}
#endif
void cs_native_sprite_fixed(uint8_t id,int16_t x,int16_t y,uint8_t priority,uint8_t hflip,uint8_t vflip,uint16_t tile,uint8_t palette,uint8_t large) {
    DrawJob *job;uint8_t index;
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT) return;
    if(id>=128 || tile>=512 || palette>=8 || priority>=4 || large>1) {++cs_native_sprite_missing;return;}
#ifdef CS_NATIVE_ASM_HOTSPOTS
    /* The retained fixed job that only moves, wholly visible (the player on
     * most updates): the block below and move_cached_job in assembly. */
    if(cs_native_sprite_fixed_asm(x,y,tile,id,priority==2?priority2:priority,
           FIXED|(hflip&1)|((vflip&1)<<1),palette,large?16:8))return;
#endif
    index=fixed_jobs[id];
    /* The retained fixed job that only moves (the player on most updates):
     * what the code below does with group_begin, the job and group_end when
     * the old job and its one-job group are here unchanged. */
    if(index==255&&scene_cache_valid&&!scene_jobs_changed&&job_count<last_job_count&&group_count<last_group_count) {
        uint8_t mapped=priority==2?priority2:priority,size=large?16:8;
        DrawGroup *g=&groups[group_count];
        job=&jobs[job_count];
        if(!job->sprite&&g->start==job_count&&g->count==1&&(g->priority&3)==mapped&&
           job->tile==tile&&job->flip==(FIXED|(hflip&1)|((vflip&1)<<1))&&job->palette==palette&&
           job->width==size&&job->height==size) {
            group_start=job_count;group_priority=mapped;group_failed=0;group_world=0;
            fixed_jobs[id]=job_count;
            if(id>=fixed_high)fixed_high=id+1;
            move_cached_job(job_count,x,y);
            job->x=x;job->y=y;
            ++job_count;g->priority=mapped;++group_count;
            return;
        }
    }
    if(index==255) {
        if(job_count>=128) {++cs_native_sprite_dropped;return;}
        cs_native_sprite_group_begin(priority);
        /* Groups that left the scene just before this fixed job. */
        /* Only fixed jobs have sprite 0: the retained job here is this kind. */
        if(scene_cache_valid&&!scene_jobs_changed&&job_count<last_job_count&&jobs[job_count].sprite)fixed_absent_groups(large);
        index=job_count++;fixed_jobs[id]=index;
        if(id>=fixed_high)fixed_high=id+1;
        cs_native_sprite_group_end();
    } else {
        uint16_t group;
        for(group=0;group<group_count;group++) if(groups[group].start==index && groups[group].count==1) {
            if((groups[group].priority&3)!=priority)scene_jobs_changed=1;
            groups[group].priority=priority;break;
        }
    }
    job=&jobs[index];
    if(scene_cache_valid&&!scene_jobs_changed) {
        uint8_t flags=FIXED|(hflip&1)|((vflip&1)<<1),size=large?16:8;
        if(index>=last_job_count||job->sprite||job->palette!=palette||
           job->width!=size||job->height!=size)scene_jobs_changed=1;
        else {
            if(job->tile!=tile||job->flip!=flags) {
                uint16_t first=cached_first[index];
                /* Fixed art already owns its VRAM addresses. A tile/flip
                 * change leaves geometry, palette ownership and admission
                 * unchanged; retain its one flattened hardware object. */
                if(cached_count[index]!=1||first>=scene_count||
                   scene[first].job!=index||scene[first].block!=CS_OBJ_NO_TILE)scene_jobs_changed=1;
                else {
                    scene[first].tile=tile;
                    scene[first].properties=(scene[first].properties&63)|((flags&3)<<6);
                    scene_art_changed|=1;scene_moved=1;
                }
            }
            if(!scene_jobs_changed)move_cached_job(index,x,y);
        }
    }
    job->sprite=0;job->tile=tile;job->x=x;job->y=y;job->palette=palette;
    job->flip=FIXED|(hflip&1)|((vflip&1)<<1);job->width=job->height=large?16:8;
}
#endif
/* Flatten source geometry once. Reuse these positions and cache addresses
   during pinning, deferred loading and OAM emission. */
static uint8_t append_part(uint16_t block,uint16_t tile,int16_t x,int16_t y,uint8_t size,uint8_t flip,uint8_t priority,uint8_t job) {
    ScenePart *part;
    if(cs_cross_enabled&&(priority<3||(jobs[job].flip&FLASH_COVERED))) {
        uint8_t covered=cs_cross_cover(x,y,size);
        if(covered==2)return 1;
        if(covered){block=block==CS_OBJ_NO_TILE?CS_OBJ_MASKED_FIXED|tile:CS_OBJ_MASKED|block;tile=CS_OBJ_NO_TILE;}
    }
    if(scene_count>=128) return 0;
    part=&scene[scene_count++];part->block=block;part->tile=tile;part->x=x;part->y=y;
    if(water_foreground&&(jobs[job].flip&WATER_COVERED)&&priority==3)priority=2;
    part->properties=((flip&1)<<6)|((flip&2)<<6)|(priority<<4);part->large=size==16;part->job=job;
    return 1;
}
#ifndef CS_NATIVE_ASM_HOTSPOTS
/* Births and deaths of small world groups need not invalidate unrelated HUD,
 * actor geometry or palettes. Each edit leaves the retained scene exactly as a
 * complete rebuild would order it (priority 3 to 0, then submission order);
 * every other case retains the complete normal rebuild path. */
/* General structural edits, in C for any number of parts and jobs. Positions
 * are scene indices; cached_first/cached_count keep each job's flattened range.
 * Close n parts at 'at': later parts move down. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The block moves of scene_close/scene_open (one call: close 'old' parts at
 * 'first', then open n there, keeping job 'keep'), jobs_close and jobs_open
 * (entity_hotspots.S). Waterway's reflattened actors moved every later part
 * twice, a field at a time, and renumbered every job twice. */
extern void cs_scene_resize_asm(uint8_t first,uint8_t old,uint8_t n,uint8_t keep);
extern void cs_jobs_close_asm(uint8_t index);
extern void cs_jobs_open_asm(uint8_t index);
_Static_assert(sizeof(ScenePart)==11&&__builtin_offsetof(ScenePart,job)==10&&sizeof(DrawJob)==14&&
    sizeof(scene_count)==1&&sizeof(last_job_count)==1&&sizeof(cached_first[0])==1&&sizeof(cached_count[0])==1,
    "scene resize assembly layout");
#endif
static void scene_close(uint8_t at,uint8_t n) {
    uint16_t p,j;
    if(!n)return;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    (void)p;(void)j;cs_scene_resize_asm(at,n,0,255);
#else
    for(p=at;p+n<scene_count;p++)copy_scene_part(&scene[p],&scene[p+n]);
    scene_count-=n;
    for(j=0;j<last_job_count;j++)if(cached_first[j]>at)cached_first[j]=cached_first[j]>=at+n?cached_first[j]-n:at;
#endif
}
/* Open n part slots at 'at': later parts move up; every job's range at or
 * after it moves too, except job 'keep' (the one being placed). */
static void scene_open(uint8_t at,uint8_t n,uint16_t keep) {
    uint16_t p,j;
    if(!n)return;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    (void)p;(void)j;cs_scene_resize_asm(at,0,n,(uint8_t)keep);
#else
    for(p=scene_count+n-1;p>=(uint16_t)at+n;p--)copy_scene_part(&scene[p],&scene[p-n]);
    scene_count+=n;
    for(j=0;j<last_job_count;j++)if(j!=keep&&cached_first[j]>=at)cached_first[j]+=n;
#endif
}
/* Remove old job 'index' from the job list (its parts already closed). */
static void jobs_close(uint16_t index) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
    cs_jobs_close_asm((uint8_t)index);
#else
    uint16_t j,p;
    for(j=index;j+1<last_job_count;j++) {
        copy_draw_job(&jobs[j],&jobs[j+1]);cached_first[j]=cached_first[j+1];cached_count[j]=cached_count[j+1];
    }
    --last_job_count;
    for(p=0;p<scene_count;p++)if(scene[p].job>index)--scene[p].job;
#endif
}
/* Open job slot 'index' in the old job list. */
static void jobs_open(uint16_t index) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
    cs_jobs_open_asm((uint8_t)index);
#else
    uint16_t j,p;
    for(j=last_job_count;j>index;j--) {
        copy_draw_job(&jobs[j],&jobs[j-1]);cached_first[j]=cached_first[j-1];cached_count[j]=cached_count[j-1];
    }
    ++last_job_count;
    for(p=0;p<scene_count;p++)if(scene[p].job>=index)++scene[p].job;
#endif
}
/* Visible parts of a job, as collect_group counts them. */
static uint8_t visible_part_count(const DrawJob *job) {
    const CSNativeFrame *f=&cs_native_frames[job->frame];
    uint16_t p;uint8_t n=0;int16_t x,y;
    for(p=0;p<f->count;p++)if(part_visible(job,&cs_native_parts[f->first+p],&x,&y))++n;
    return n;
}
/* Write job 'index''s visible parts into opened slots from 'at', as
 * collect_group and append_part do, with the job's palette slot. */
static void fill_parts(uint8_t at,uint8_t index,uint8_t priority) {
    const DrawJob *job=&jobs[index];
    const CSNativeFrame *f=&cs_native_frames[job->frame];
    uint16_t p;int16_t x,y;
    if(water_foreground&&(job->flip&WATER_COVERED)&&priority==3)priority=2;
    for(p=0;p<f->count;p++) {
        const CSNativePart *part=&cs_native_parts[f->first+p];
        ScenePart *s;uint8_t flags;
        if(!part_visible(job,part,&x,&y))continue;
        s=&scene[at++];flags=part->flags^job->flip;
        s->block=part->block;s->tile=CS_OBJ_NO_TILE;s->x=x;s->y=y;
        s->properties=((flags&1)<<6)|((flags&2)<<6)|(priority<<4)|(job->palette<<1);
        s->large=(part->flags&4)?0:1;s->job=index;
        scene_tile_total+=1+s->large;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        /* Resident art is pinned in the current plan at once; a miss asks
         * prepare for the complete re-pin and request pass. */
        s->tile=cs_obj_cache_pin(s->block);
        if(s->tile==CS_OBJ_NO_TILE)scene_art_changed|=2;
#endif
    }
#ifndef CS_NATIVE_ASM_HOTSPOTS
    scene_art_changed|=2; /* Re-pin the complete changed scene before requests. */
#endif
}
/* The palette slot a complete rebuild could reuse for this sprite without
 * writing any color: every used color already present in one hardware slot.
 * No new palette write/reservation can disturb the retained scene. */
static uint8_t resident_palette_slot(uint16_t sprite) {
    uint8_t pass,color,palette=cs_native_sprites[sprite].palette;
    uint16_t mask=cs_native_used_colors[sprite];
    for(pass=0;pass<7;pass++) {
        uint8_t candidate=pass==0?palette_preferred[palette]:pass-1;
        uint16_t remaining=mask>>1;
        if(candidate>=6)continue;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        (void)color;
        if(cs_scene_reconcile_palette_asm(cs_native_sprite_colors[candidate],cs_native_palettes[palette],remaining))return candidate+1;
#else
        for(color=1;remaining;color++,remaining>>=1)if((remaining&1)&&
           cs_native_sprite_colors[candidate][color]!=cs_native_palettes[palette][color])break;
        if(!remaining)return candidate+1;
#endif
    }
    return 255;
}
/* An old group g has left the scene: its parts, jobs, cached ranges and the
 * group itself are removed and later entries renumbered. Fixed jobs keep the
 * ordinary path. One job with one part uses the assembly block moves. */
static uint8_t remove_old_group(uint16_t g) {
    uint16_t start,count,j,p;
    if(g>=last_group_count)return 0;
    start=groups[g].start;count=groups[g].count;
    if(!count||start+count>last_job_count)return 0;
    for(j=start;j<start+count;j++) {
        if(jobs[j].flip&FIXED)return 0;
        if((uint16_t)cached_first[j]+cached_count[j]>scene_count)return 0;
        for(p=cached_first[j];p<(uint16_t)cached_first[j]+cached_count[j];p++)if(scene[p].job!=j)return 0;
    }
#ifdef CS_NATIVE_ASM_HOTSPOTS
    if(count==1&&cached_count[start]==1) {
        uint8_t first=cached_first[start];
        scene_tile_total-=1+scene[first].large;
        cs_scene_remove_job_asm((uint8_t)start,first,(uint8_t)g);
        scene_structural_changed=1;scene_moved=scene_vertical_changed=1;
        return 1;
    }
#endif
    for(j=0;j<count;j++) {
        uint8_t first=cached_first[start],n=cached_count[start];
        for(p=first;p<(uint16_t)first+n;p++)scene_tile_total-=1+scene[p].large;
        scene_close(first,n);jobs_close(start);
    }
    for(j=g;j+1<last_group_count;j++)copy_draw_group(&groups[j],&groups[j+1]);
    --last_group_count;
    for(j=g;j<last_group_count;j++)groups[j].start-=count;
    scene_structural_changed=1;scene_moved=scene_vertical_changed=1;
    return 1;
}
#define REMOVE_LOOKAHEAD 4
/* Up to REMOVE_LOOKAHEAD old groups before the requested job have left the
 * scene: a later old group starts with the requested job (match). Every group
 * before it must be removable; then all are removed. */
static uint8_t remove_absent_groups(uint8_t fixed,uint16_t sprite,uint8_t flags,uint8_t width,uint8_t height) {
    uint16_t g=group_count,index=job_count,k,j;
    if(!reusable_context()||index!=group_start||g>=last_group_count||groups[g].start!=index)return 0;
    for(k=1;k<=REMOVE_LOOKAHEAD;k++) {
        uint16_t old=g+k;const DrawJob *job;
        if(old>=last_group_count)return 0;
        for(j=groups[old-1].start;j<(uint16_t)groups[old-1].start+groups[old-1].count;j++)if(jobs[j].flip&FIXED)return 0;
        j=groups[old].start;
        if(j>=last_job_count)return 0;
        if((groups[old].priority&3)!=group_priority)continue;
        job=&jobs[j];
        if(fixed?((job->flip&FIXED)&&!job->sprite&&job->width==width&&job->height==height&&groups[old].count==1):
                 (job->sprite==sprite&&!(job->flip&FIXED)&&(job->flip&~3u)==flags&&job->width==width&&job->height==height)) {
            while(k--)if(!remove_old_group(g))return 0;
            return 1;
        }
    }
    return 0;
}
/* Where a complete rebuild would put the first part of a new group g of this
 * priority: after every part of each old group of higher priority and of each
 * earlier old group of the same priority. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* insert_position in assembly (scene_hotspots.S); the C below is the reference. */
extern uint8_t cs_scene_insert_position_asm(uint8_t g,uint8_t priority);
_Static_assert(sizeof(DrawGroup)==3 && __builtin_offsetof(DrawGroup,start)==0 && __builtin_offsetof(DrawGroup,count)==1 &&
    __builtin_offsetof(DrawGroup,priority)==2 && sizeof(last_group_count)==1 && sizeof(cached_first[0])==1 && sizeof(cached_count[0])==1,"insert_position assembly layout");
#define insert_position(g,priority) cs_scene_insert_position_asm((uint8_t)(g),(uint8_t)(priority))
#else
static uint8_t insert_position(uint16_t g,uint8_t priority) {
    uint16_t k,j;uint8_t at=0;
    for(k=0;k<last_group_count;k++) {
        uint8_t level=groups[k].priority&3;
        if(level<priority||(level==priority&&k>=g))continue;
        for(j=groups[k].start;j<(uint16_t)groups[k].start+groups[k].count;j++)
            if(cached_count[j]&&(uint16_t)cached_first[j]+cached_count[j]>at)at=cached_first[j]+cached_count[j];
    }
    return at;
}
#endif
/* Where the parts of job 'index' of the group being submitted (old group g)
 * begin in scene order: after every part of the groups before g and of the
 * group's earlier jobs. cached_first is exact only for a job that has parts:
 * one without (off screen, hidden at the rebuild, left out for a scanline
 * limit) is moved along with the jobs after it when one of them grows at the
 * same place, and then points past that job's parts. */
static uint8_t job_position(uint16_t index,uint16_t g) {
    uint16_t j;uint8_t at=insert_position(g,group_priority);
    for(j=group_start;j<index;j++)
        if(cached_count[j]&&(uint16_t)cached_first[j]+cached_count[j]>at)at=cached_first[j]+cached_count[j];
    return at;
}
/* Old groups at the end of the list that were not submitted again. */
static uint8_t remove_trailing_groups(void) {
    if(!reusable_context()||job_count>=last_job_count||group_count>=last_group_count)return 0;
    if(groups[group_count].start!=job_count)return 0;
    while(last_group_count>group_count)if(!remove_old_group(group_count))return 0;
    return last_job_count==job_count;
}
/* A new non-fixed job at old position 'index' (= job_count), its parts from
 * scene position 'at'. new_group: it opens group g (= group_count) before the
 * old group there; otherwise it joins group g, which this update inserted. */
static uint8_t insert_job(uint16_t index,uint8_t at,uint8_t new_group,uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    uint16_t j,g=group_count;DrawJob job;uint8_t n,slot;
    if(last_job_count>=128||last_group_count>=128||at>scene_count)return 0;
    slot=resident_palette_slot(sprite);
    if(slot==255){want_palette(sprite);return 0;}
    job=(DrawJob){.sprite=sprite,.frame=frame,.x=x,.y=y,.flip=(flip&3)|group_world,.width=width,.height=height,.palette=slot};
    n=visible_part_count(&job);
    if((uint16_t)scene_count+n>128)return 0;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    /* One part opening a group: the assembly block moves open the job, its
     * cached range and the group, then one scene part. */
    if(n==1&&new_group) {
        cs_scene_insert_job_asm((uint8_t)index,at,(uint8_t)g);
        groups[g]=(DrawGroup){(uint8_t)index,1,group_priority};
        copy_draw_job(&jobs[index],&job);cached_first[index]=at;cached_count[index]=1;
        ++scene_count;cs_scene_open_part_asm(at);
        fill_parts(at,(uint8_t)index,group_priority);
        return 1;
    }
#endif
    jobs_open(index);copy_draw_job(&jobs[index],&job);
    cached_first[index]=at;cached_count[index]=n;
    scene_open(at,n,index);
    if(new_group) {
        for(j=last_group_count;j>g;j--)copy_draw_group(&groups[j],&groups[j-1]);
        ++last_group_count;
        groups[g]=(DrawGroup){(uint8_t)index,1,group_priority};
    } else ++groups[g].count;
    for(j=g+1;j<last_group_count;j++)++groups[j].start;
    fill_parts(at,(uint8_t)index,group_priority);
    return 1;
}
/* A retained job's new frame or flip that animate_cached_job refused (another
 * part count, or the job crossing the screen edge): its parts are replaced in
 * place by the visible parts of the new pose, as a rebuild flattens them. */
static __attribute__((noinline)) uint8_t reflatten_job(uint16_t index,uint16_t frame,int16_t x,int16_t y,uint8_t flip) {
    DrawJob *job=&jobs[index];DrawJob next;uint8_t first,old,n;uint16_t p;
    if(!reusable_context()||index>=last_job_count||(job->flip&FIXED))return 0;
    first=cached_first[index];old=cached_count[index];
    if(!old) {
        if(index<group_start||(group_priority!=2&&group_priority!=3))return 0;
        first=job_position(index,group_count);
    }
    if((uint16_t)first+old>scene_count)return 0;
    for(p=first;p<(uint16_t)first+old;p++)if(scene[p].job!=index)return 0;
    copy_draw_job(&next,job);next.frame=frame;next.x=x;next.y=y;next.flip=(job->flip&~3u)|(flip&3);
    n=visible_part_count(&next);
    if((uint16_t)scene_count-old+n>128)return 0;
    for(p=first;p<(uint16_t)first+old;p++)scene_tile_total-=1+scene[p].large;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    /* scene_close then scene_open in one move; job 'index' is set below. */
    if(old||n)cs_scene_resize_asm(first,old,n,(uint8_t)index);
    copy_draw_job(job,&next);cached_first[index]=first;cached_count[index]=n;
#else
    scene_close(first,old);
    copy_draw_job(job,&next);cached_first[index]=first;cached_count[index]=n;
    scene_open(first,n,index);
#endif
    fill_parts(first,(uint8_t)index,group_priority);
    scene_moved=scene_vertical_changed=1;
    return 1;
}
/* The retained job here shows another sprite of the same box (the HUD's
 * experience bar alternating with its flash): it becomes this sprite in a
 * palette slot that already holds every color it uses, as insert_job places a
 * new sprite. The caller's frame-change path (animate_cached_job, else
 * reflatten_job) then rewrites its parts as a rebuild would. */
static void set_cached_sprite(uint8_t index,uint16_t sprite,uint8_t slot) {
    uint16_t p,first=cached_first[index];
    jobs[index].sprite=sprite;jobs[index].palette=slot;
    for(p=first;p<first+cached_count[index];p++)scene[p].properties=(scene[p].properties&~0x0eu)|(slot<<1);
}
static uint8_t swap_job_sprite(uint8_t index,uint16_t sprite,uint8_t world,uint8_t width,uint8_t height) {
    uint16_t p;DrawJob *job=&jobs[index];uint8_t slot,first,n;
    if(!reusable_context()||index>=last_job_count||(job->flip&FIXED)||(job->flip&~3u)!=world||
       job->width!=width||job->height!=height)return 0;
    first=cached_first[index];n=cached_count[index];
    if((uint16_t)first+n>scene_count)return 0;
    for(p=first;p<(uint16_t)first+n;p++)if(scene[p].job!=index)return 0;
    slot=resident_palette_slot(sprite);
    if(slot==255)return 0;
    set_cached_sprite(index,sprite,slot);
    return 1;
}
static __attribute__((noinline)) uint8_t swap_cached_sprite(uint16_t sprite,uint8_t width,uint8_t height) {
    return swap_job_sprite((uint8_t)job_count,sprite,group_world,width,height);
}
static __attribute__((noinline)) uint8_t reconcile_single_group(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    uint16_t g=group_count,index=job_count;
    if(!reusable_context()||(group_priority!=2&&group_priority!=3))return 0;
    if(index!=group_start) {
        /* The next job of a group this update inserted, or a new last job of
         * the old group that starts where this one does (a bullet gaining its
         * trail on its second update): after the group's last job. */
        if(!index||index!=(uint16_t)groups[g].start+groups[g].count||
           (inserted_group!=g&&(g>=last_group_count||groups[g].start!=group_start)))return 0;
        if(!insert_job(index,job_position(index,g),0,sprite,frame,x,y,flip,width,height))return 0;
    } else if(remove_absent_groups(0,sprite,group_world,width,height)) {
        /* Absent groups: a later old group is the requested one. Different
         * poses/positions are processed by the ordinary cache code. */
    } else {
        /* The old lists line up here: the old group g starts at this job, or
         * both lists end (an append). */
        if(index<last_job_count?(g>=last_group_count||groups[g].start!=index):(index!=last_job_count||g!=last_group_count))return 0;
        if(!insert_job(index,insert_position(g,group_priority),1,sprite,frame,x,y,flip,width,height))return 0;
        inserted_group=(uint8_t)g;
    }
    scene_structural_changed=1;scene_moved=scene_vertical_changed=1;
    /* The assembly build leaves the plan a superset: a removed part's tile
     * stays protected until the next complete re-pin, which always runs
     * before any request for new art. */
    return 1;
}
#endif
static uint8_t collect_group(uint16_t g,uint8_t priority) {
    uint16_t j,p;int16_t x,y;
    const DrawGroup *group=&groups[g];
    for(j=group->start;j<(uint16_t)group->start+group->count;j++) {
        const DrawJob *job=&jobs[j];
        cached_first[j]=scene_count;cached_count[j]=0;
#ifdef CS_NATIVE65816
        if(cs_core_skip(job->flip))continue;
#endif
        if(cs_native_sprite_flash&&(priority<3||(job->flip&FLASH_COVERED)))continue;
        if(job->flip&FIXED) {
            if(visible(job->x,job->y,job->width) &&
               !append_part(CS_OBJ_NO_TILE,job->tile,job->x,job->y,job->width,job->flip,priority,j)) return 0;
        } else {
            const CSNativeFrame *frame=&cs_native_frames[job->frame];
            for(p=0;p<frame->count;p++) {
                const CSNativePart *part=&cs_native_parts[frame->first+p];
                if(part_visible(job,part,&x,&y) &&
                   !append_part(part->block,CS_OBJ_NO_TILE,x,y,(part->flags&4)?8:16,part->flags^job->flip,priority,j)) return 0;
            }
        }
        cached_count[j]=scene_count-cached_first[j];
    }
    return 1;
}
static void drop_scene_group(uint8_t job) {
    uint16_t g,p,next=0;uint8_t first=job,last=job+1;
    for(g=0;g<group_count;g++)if(job>=groups[g].start&&job<(uint16_t)groups[g].start+groups[g].count) {
        first=groups[g].start;last=first+groups[g].count;break;
    }
    for(p=0;p<scene_count;p++)if(scene[p].job<first||scene[p].job>=last)copy_scene_part(&scene[next++],&scene[p]);
    scene_count=(uint8_t)next;++cs_native_sprite_dropped;
}
#ifndef CS_NATIVE_ASM_HOTSPOTS
/* The retained scene left one group out and something moved vertically:
 * would a rebuild leave it out again? A rebuild admits groups in scene order,
 * so the group is tried on top of exactly the parts before its place; with
 * the same verdict (and moved_scene_fits for the retained parts, which the
 * caller asks next) the rebuild's scene is the retained one. The group's
 * parts are flattened behind the scene for the count and taken away again.
 * 1: still left out. 0: it fits now, or no answer: rebuild. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* A line known to end over a limit with the dropped group in, as an offset
 * from the top of the group's first part in dropped_witness_line
 * (dropped_witness 0: known, 255: not looked for yet, 254: looked for, none). Only a hint: the line is
 * counted again before it decides anything. */
static uint8_t dropped_witness=255;static int16_t dropped_witness_line;
/* Does this line hold more than 32 objects or 34 tile fetches, counting the
 * parts before 'at' and from 'count' on (the prefix a rebuild has admitted
 * when it tries the group, and the group flattened behind the scene)? The
 * same lines per part as cs_scene_exact_add_asm: y..y+size-1 within 0..223. */
static __attribute__((noinline)) uint8_t line_over(uint8_t at,uint8_t count,int16_t line) {
    uint8_t objects=0,tiles=0;uint16_t p;const ScenePart *part=scene;
    if(line<0||line>223)return 0;
    for(p=0;p<scene_count;p++,part++) {
        if(p>=at&&p<count)continue;
        if((uint16_t)(line-part->y)<(part->large?16u:8u)){++objects;tiles+=1+(part->large?1:0);}
    }
    return objects>32||tiles>34;
}
#endif
static uint8_t dropped_group_stays(void) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
    uint8_t g=dropped_group,priority,at,count=scene_count,fits;uint16_t j;
    if(scene_dropped!=1||g>=group_count||cs_cross_enabled||cs_native_sprite_flash||cs_core_mode)return 0;
    priority=groups[g].priority&3;
    if(groups[g].priority&ACCEPTED)return 0;
    at=insert_position(g,priority);
    if(at>count)return 0;
    fits=collect_group(g,priority);
    if(fits) {
        /* One line over a limit is the whole verdict: a scene whose overflow
         * stays on the same line of the group (a crowded row scrolling with
         * the camera) is answered by counting that line alone, not all 224
         * (335k clocks a update in Labyrinth E). */
        if(dropped_witness<254&&scene_count>count&&line_over(at,count,scene[count].y+dropped_witness_line))fits=0;
        else {
            cs_scene_exact_add_asm(0,at,2);
            fits=cs_scene_exact_add_asm(count,scene_count,1);
            if(!fits&&scene_count>count&&dropped_witness!=254) {
                /* The tables hold the prefix again: look for an over-limit
                 * line on the whole screen, kept relative to the group's
                 * first part; once per rebuilt scene and again when a found
                 * line stops deciding. */
                int16_t line;
                dropped_witness=254;
                for(line=0;line<224&&dropped_witness==254;line++) {
                    uint8_t objects=exact_objects[line],tiles=exact_tiles[line];uint16_t q;
                    for(q=count;q<scene_count;q++)
                        if((uint16_t)(line-scene[q].y)<(scene[q].large?16u:8u)){++objects;tiles+=1+(scene[q].large?1:0);}
                    if(objects>32||tiles>34){dropped_witness=0;dropped_witness_line=line-scene[count].y;}
                }
            }
        }
    } else fits=1;
    scene_count=count;
    for(j=groups[g].start;j<(uint16_t)groups[g].start+groups[g].count;j++){cached_first[j]=count;cached_count[j]=0;}
    return !fits;
#else
    return 0;
#endif
}
#endif
/* The scene is decided: plan what its VBlank has to carry. */
static void scene_ready(uint8_t reused) {
    uint16_t p;uint8_t band;
    for(band=0;band<hidden_count;band++) {
        uint8_t j=hidden_jobs[band];
        uint16_t end=(uint16_t)cached_first[j]+cached_count[j];
        if(end>scene_count)continue;
        for(p=cached_first[j];p<end;p++)if(scene[p].job==j)cs_native_sprite_oam[p*4+1]=240;
    }
    last_hidden_count=hidden_count;
    if(!reused) {
        scene_tile_total=scene_count;
        for(p=0;p<scene_count;p++)scene_tile_total+=scene[p].large;
    }
    cs_native_sprite_palette_dirty=reused?0:!hardware_palette_valid || memcmp(hardware_colors,cs_native_sprite_colors,sizeof(hardware_colors))!=0;
    cs_native_sprite_row_head=cs_native_sprite_row_count=0;
    { uint16_t dirty=cs_obj_dirty_rows;
      for(band=0;dirty;band++,dirty>>=1) if(dirty&1) cs_native_sprite_rows[cs_native_sprite_row_count++]=band;
    }
    /* Plan transaction sizes before VBlank. The upload path only checks the
       current beam and readiness; short NTSC blanks cannot afford layout
       accounting between their preflight and the hardware handoff. */
    cs_native_sprite_commit_bytes=544+(cs_native_sprite_palette_dirty?192:0);
#ifdef CS_NATIVE65816
    /* Fixed-color/layer writes and the flash acknowledgement share OAM's
     * handoff. Include their small setup allowance in its beam preflight. */
    if(cs_flash_pending)cs_native_sprite_commit_bytes+=cs_flash_scene_mode==2||cs_flash_visible==2?192:32;
    cs_native_sprite_commit_bytes+=cs_core_atomic_bytes();
    cs_native_sprite_commit_bytes+=cs_frontend_atomic_bytes();
    cs_native_sprite_commit_bytes+=cs_credits_atomic_bytes();
    cs_native_sprite_dialog_bytes=cs_dialog_atomic_bytes(cs_native_sprite_frames+1);
#else
    cs_native_sprite_dialog_bytes=0;
#endif
    cs_native_sprite_commit_total=cs_native_sprite_commit_bytes+cs_native_sprite_dialog_bytes;
#ifdef CS_NATIVE65816
    /* UI setup has a fixed cost even when the OBJ palette stays resident.
     * Reserve the full palette/OAM slot for every atomic UI handoff rather
     * than allowing a no-palette text commit to start two lines later. */
    if(cs_native_sprite_dialog_bytes&&!cs_native_sprite_palette_dirty)
        cs_native_sprite_commit_total+=192;
#endif
    cs_native_sprite_phase=CS_SCENE_PENDING;
#ifdef CS_NATIVE65816
    if(cs_core_mode)cs_core_service();
#endif
}
/* Collect, admit, colour and emit the scene from its jobs. */
static __attribute__((noinline)) void build_scene(void) {
    uint16_t g,j,p;int16_t priority;uint8_t band,reused=0,preserve_hud,emit_first=0,detailed_budget=0,hud_known;
    uint16_t admitted_tiles=0;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    /* Running exact scanline counts of the admitted parts (assembly): set up
     * at the first group that needs them, then kept with every admission. */
    uint8_t exact_ready=0,exact_added=0;
#endif
    if(cs_native_sprite_phase==CS_SCENE_COLLECT) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
        cs_native_sprite_wait_presented();
        cs_direct_abandon();
        cs_direct_pin_shown(previous_objects*4);
        (void)scene_moved;
#else
        /* Showing or hiding the fixed job changes its OAM entry: emit. */
        if(hidden_count||last_hidden_count)scene_moved=1;
        if(hidden_excluded) {
            uint8_t k,same=hidden_count==excluded_count;
            for(k=0;same&&k<hidden_count;k++)if(hidden_jobs[k]!=excluded_jobs[k])same=0;
            if(!same)scene_jobs_changed=1;
        }
        if(scene_dropped&&!scene_jobs_changed&&(job_count!=last_job_count||group_count!=last_group_count||scene_structural_changed||
           (scene_vertical_changed&&!dropped_group_stays())))scene_jobs_changed=1;
        if(scene_cache_valid&&!scene_jobs_changed&&job_count<last_job_count)remove_trailing_groups();
        /* A retained scene last rebuilt without the HUD (inventory, map, a
         * cutscene) has no HUD prefix statistics; reusing it with the HUD back
         * would skip no HUD parts in emission and lose moved_scene_fits' HUD
         * bound for good. Rebuild once to establish them. */
        if(scene_cache_valid&&!scene_jobs_changed&&job_count==last_job_count&&group_count==last_group_count&&
           (!hud_submitted||scene_hud_bounded)&&
           water_foreground==last_water_foreground&&
           !cs_cross_enabled&&!cs_native_sprite_flash&&!cs_obj_dirty_rows
#ifdef CS_NATIVE65816
           &&!cs_core_mode&&!cs_frontend_active
#endif
           /* Horizontal translation preserves every scanline overlap. */
           &&(!scene_vertical_changed||moved_scene_fits())) {
            reused=1;++cs_native_sprite_reused;if(scene_moved)++cs_native_sprite_reuse_moved;
            cs_native_sprite_dropped+=scene_dropped;
            cs_native_sprite_phase=CS_SCENE_BLOCKED;
            if(!scene_moved){scene_ready(1);return;}
            if(hud_replayed)emit_first=hud_prefix_parts;
            if(scene_art_changed)++cs_native_sprite_animation_reused;
            if(scene_art_changed&2){
#ifdef CS_NATIVE_ASM_HOTSPOTS
                /* Same pins in one pass. With every tile present the request
                 * loop below has nothing to do: this path excludes crossfades
                 * and the scene is already marked blocked. */
                if(!cs_scene_repin_asm())goto emit_scene;
#else
                cs_obj_cache_begin();
                for(p=0;p<scene_count;p++)if(scene[p].block<CS_OBJ_MASKED) {
                    if(scene[p].tile==CS_OBJ_NO_TILE)scene[p].tile=cs_obj_cache_pin(scene[p].block);
                    else cs_obj_cache_pin_retained(scene[p].tile,scene[p].large);
                }
#endif
                goto request_scene;
            }
            goto emit_scene;
        }
#endif
        preserve_hud=hud_replayed&&scene_cache_valid&&last_hud_submitted&&reusable_context();
        scene_cache_valid=0;scene_cache_eligible=reusable_context();hidden_excluded=0;scene_dropped=0;
#ifndef CS_NATIVE_ASM_HOTSPOTS
        hud_tile_memo_valid=0;
#endif
        scene_count=preserve_hud?hud_prefix_parts:0;
        memset(bands_objects,0,sizeof(bands_objects));memset(bands_tiles,0,sizeof(bands_tiles));
        memset(palette_masks,0,sizeof(palette_masks));memset(palette_owner,255,sizeof(palette_owner));
        memcpy(cs_native_sprite_colors,hardware_colors,sizeof(hardware_colors));
        if(preserve_hud) {
            emit_first=hud_prefix_parts;
            memcpy(bands_objects,hud_band_objects,sizeof(bands_objects));
            memcpy(bands_tiles,hud_band_tiles,sizeof(bands_tiles));
            memcpy(palette_masks,hud_palette_masks,sizeof(palette_masks));
            /* Later world palettes may have merged into the hardware bank.
             * Compare its actual protected HUD colors instead of claiming a
             * whole logical palette owns those otherwise-unused indices. */
            groups[0].priority|=ACCEPTED;++cs_native_sprite_hud_parts_reused;
        }
        /* A scene totaling at most32 objects and34 tile fetches cannot exceed
         * a scanline limit. Defer per-band accounting until a group could
         * cross either total; then reconstruct every admitted prefix part. */
        admitted_tiles=scene_count;
        for(p=0;p<scene_count;p++)admitted_tiles+=scene[p].large;
        hud_known=preserve_hud;
        for(priority=3;priority>=0;priority--) for(g=0;g<group_count;g++) {
            DrawGroup *group=&groups[g];uint8_t first=scene_count,fits;
            uint16_t group_tiles,objects,tiles;
            if(preserve_hud&&g==0)continue;
            if(group->priority!=priority) continue;
            if(hidden_count&&group_hidden(group)) {
                for(j=group->start;j<(uint16_t)group->start+group->count;j++){cached_first[j]=scene_count;cached_count[j]=0;}
                hidden_excluded=1;
                for(excluded_count=0;excluded_count<hidden_count;excluded_count++)excluded_jobs[excluded_count]=hidden_jobs[excluded_count];
                continue;
            }
            fits=collect_group(g,priority);POLL_SOUND();
#ifdef CS_NATIVE_ASM_HOTSPOTS
            exact_added=0;
#endif
            group_tiles=scene_count-first;
            for(p=first;p<scene_count;p++)group_tiles+=scene[p].large;
            /* Once the HUD prefix's bands are known, no scanline can carry
             * more than the HUD's busiest band plus every other object, a
             * tighter bound than the scene totals (the HUD alone is about 28
             * objects spread over four bands). */
            objects=scene_count;tiles=admitted_tiles+group_tiles;
            if(hud_known){objects=objects-hud_prefix_parts+hud_max_objects;tiles=tiles-hud_prefix_tiles+hud_max_tiles;}
            if(fits&&(detailed_budget||objects>32||tiles>34)) {
                if(!detailed_budget) {
                    trial_first=28;trial_last=0;
                    memset(trial_objects,0,sizeof(trial_objects));memset(trial_tiles,0,sizeof(trial_tiles));
                    for(p=0;p<first;p++)add_band(scene[p].y,scene[p].large?16:8);
                    /* Byte arrays of 28: the compiled per-band loop cost about
                     * 1,250 clocks a band (35k per update, Jenka's maze). */
                    memcpy(bands_objects,trial_objects,sizeof(bands_objects));
                    memcpy(bands_tiles,trial_tiles,sizeof(bands_tiles));
                    detailed_budget=1;
                }
                trial_first=28;trial_last=0;
                memset(trial_objects,0,sizeof(trial_objects));memset(trial_tiles,0,sizeof(trial_tiles));
                for(p=first;p<scene_count;p++)add_band(scene[p].y,scene[p].large?16:8);
                for(band=trial_first;band<=trial_last;band++) if((uint16_t)bands_objects[band]+trial_objects[band]>32 ||
                    (uint16_t)bands_tiles[band]+trial_tiles[band]>34) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
                    if(!exact_ready){cs_scene_exact_add_asm(0,first,2);exact_ready=1;}
                    fits=exact_added=cs_scene_exact_add_asm(first,scene_count,1);
#else
                    fits=scene_exact_fits();
#endif
                    break;}
            }
            if(!fits) {
                scene_count=first;++cs_native_sprite_dropped;++scene_dropped;dropped_group=(uint8_t)g;
                for(j=group->start;j<(uint16_t)group->start+group->count;j++){cached_first[j]=scene_count;cached_count[j]=0;}
                continue;
            }
            admitted_tiles+=group_tiles;
            for(j=group->start;j<(uint16_t)group->start+group->count;j++) if(!(jobs[j].flip&FIXED)) {
                if(cs_native_sprite_flash&&(priority<3||(jobs[j].flip&FLASH_COVERED)))continue;
                if(cs_cross_enabled
#ifdef CS_NATIVE65816
                   ||cs_core_mode
#endif
                ){for(p=first;p<scene_count&&scene[p].job!=j;p++);if(p==scene_count)continue;}
                jobs[j].palette=assign_palette(jobs[j].sprite);
                if(jobs[j].palette==255) {palette_failed=1;cs_native_sprite_phase=CS_SCENE_BLOCKED;return;}
            }
            for(p=first;p<scene_count;p++) scene[p].properties|=jobs[scene[p].job].palette<<1;
            group->priority|=ACCEPTED;
#ifdef CS_NATIVE_ASM_HOTSPOTS
            if(exact_ready&&!exact_added)cs_scene_exact_add_asm(first,scene_count,0);
#endif
            if(detailed_budget)for(band=trial_first;band<=trial_last;band++) {bands_objects[band]+=trial_objects[band];bands_tiles[band]+=trial_tiles[band];}
            if(hud_submitted&&g==0&&priority==3) {
                hud_prefix_parts=scene_count;
                if(!detailed_budget) {
                    trial_first=28;trial_last=0;
                    memset(trial_objects,0,sizeof(trial_objects));memset(trial_tiles,0,sizeof(trial_tiles));
                    for(p=0;p<scene_count;p++)add_band(scene[p].y,scene[p].large?16:8);
                }
                memcpy(hud_band_objects,detailed_budget?bands_objects:trial_objects,sizeof(bands_objects));
                memcpy(hud_band_tiles,detailed_budget?bands_tiles:trial_tiles,sizeof(bands_tiles));
                hud_max_objects=hud_max_tiles=0;hud_prefix_tiles=scene_count;
                for(p=0;p<scene_count;p++)hud_prefix_tiles+=scene[p].large;
                hud_bottom_band=0;
                for(band=0;band<28;band++){
                    if(hud_band_objects[band])hud_bottom_band=band;
                    if(hud_band_objects[band]>hud_max_objects)hud_max_objects=hud_band_objects[band];
                    if(hud_band_tiles[band]>hud_max_tiles)hud_max_tiles=hud_band_tiles[band];
                }
                hud_known=1;
                memcpy(hud_palette_masks,palette_masks,sizeof(palette_masks));
            }
        }
        scene_hud_bounded=hud_known;
        if(scene_cache_eligible) {
            /* After every job has its slot: no admission or colour of this
             * scene depends on these, and a refusal is no failure. */
            uint16_t failures=cs_native_sprite_palette_failures;uint8_t w;
            for(w=0;w<4;w++)if(wanted_sprites[w])assign_palette(wanted_sprites[w]);
            cs_native_sprite_palette_failures=failures;
        }
        cs_obj_cache_begin();
        /* Pin the complete next scene before allocating any missing blocks. */
        for(p=0;p<scene_count;p++) if(scene[p].block<CS_OBJ_MASKED) scene[p].tile=cs_obj_cache_pin(scene[p].block);
    }
request_scene:
    cs_native_sprite_phase=CS_SCENE_BLOCKED;
    if(!cs_cross_enabled) {
        for(p=0;p<scene_count;p++) if(scene[p].block!=CS_OBJ_NO_TILE&&scene[p].tile==CS_OBJ_NO_TILE) {
            scene[p].tile=cs_obj_cache_request(scene[p].block);
            if(scene[p].tile==CS_OBJ_NO_TILE)return;
            POLL_SOUND();
        }
    } else {
        /* Pin/request canonical art before transient masks. If an actor's
         * old and new masks cannot coexist, reject that whole group instead
         * of waiting forever for its still-visible hardware pins to clear. */
        for(band=0;band<2;band++)for(p=0;p<scene_count;) {
            ScenePart *part=&scene[p];
            if(part->block==CS_OBJ_NO_TILE||part->tile!=CS_OBJ_NO_TILE||((part->block&CS_OBJ_MASKED)!=0)!=band){p++;continue;}
            part->tile=band?cs_obj_cache_request_masked(part->block,part->x,part->y,part->large?16:8,part->properties>>6):cs_obj_cache_request(part->block);
            if(part->tile==CS_OBJ_NO_TILE){drop_scene_group(part->job);p=0;continue;}
            POLL_SOUND();p++;
        }
        /* Discard pins from any rejected group; retain every actual next
         * part until the OAM handoff, independently of the old hardware. */
        cs_obj_cache_begin();
        for(p=0;p<scene_count;p++)if(scene[p].block!=CS_OBJ_NO_TILE)cs_obj_cache_pin_address(scene[p].tile,scene[p].large?16:8);
    }
emit_scene:
    /* Keep unchanged HUD low entries and their packed high bits. The first
     * world object may share a high-OAM byte with the last HUD object. */
    if(emit_first<128) {
        uint8_t high=emit_first>>2;
        cs_native_sprite_oam[512+high]&=(uint8_t)((1u<<((emit_first&3)*2))-1u);
        /* This hardware table is only32 bytes. A bounded unroll avoids the
         * generic far-pointer memset setup while preserving the HUD prefix. */
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
        for(uint8_t n=1;n<32;n++)if(n>high)
            ((volatile uint8_t *)cs_native_sprite_oam)[512+n]=0;
    }
    for(p=emit_first;p<scene_count;p++) emit(p,scene[p].x,scene[p].y,scene[p].tile,scene[p].properties,scene[p].large);
    for(p=scene_count;p<previous_objects;p++) cs_native_sprite_oam[p*4+1]=240;
    previous_objects=scene_count;
    scene_ready(reused);
}
#ifdef CS_NATIVE65816
/* Waits until the waiting frame is shown. If the text of the next one had to
 * wait for that too it is drawn now, before the scene reserves its uploads. */
void cs_native_sprite_wait_presented(void) {
    cs_present_finish();
    if(window_text_due) {
        window_update_text();
        cs_native_sprite_ui_ready=cs_dialog_can_swap(cs_native_sprite_frames+1);
    }
}
#endif
void cs_native_sprite_prepare(void) {
    uint16_t g,j;
#ifdef CS_NATIVE65816
    /* Snapshot readiness in foreground, including while an older scene is
     * pending. The final VBlank preflight must not evaluate UI state. */
    cs_native_sprite_ui_ready=cs_dialog_can_swap(cs_native_sprite_frames+1);
#endif
#ifdef CS_NATIVE65816
    if(cs_core_mode)cs_core_service(); /* a no-op outside the Core: skip the far call */
#endif
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT && cs_native_sprite_phase!=CS_SCENE_BLOCKED) return;
    if(palette_failed) return;
    if(cs_native_sprite_phase==CS_SCENE_COLLECT) {
#ifdef CS_NATIVE65816
        cs_flash_prepare();
        if(cs_core_plan_begin()){
#ifdef CS_NATIVE_ASM_HOTSPOTS
            cs_native_sprite_wait_presented();
            cs_direct_abandon();
#endif
            for(g=0;g<group_count;g++)for(j=groups[g].start;j<(uint16_t)groups[g].start+groups[g].count;j++){
                DrawJob *job=&jobs[j];
                job->flip&=(uint8_t)~CORE_COMPOSITE;
                if(cs_core_plan_job(job->sprite,job->frame,job->x,job->y,job->flip,job->width,job->height,groups[g].priority))job->flip|=CORE_COMPOSITE;
            }
        }
        cs_core_plan_finish();
#endif
#ifdef CS_NATIVE_ASM_HOTSPOTS
        if(reusable_context()&&cs_direct_prepare(&previous_objects)) {
            ++cs_native_sprite_reused;scene_count=0;
            scene_ready(!direct_palettes_assigned&&hardware_palette_valid);
            return;
        }
#endif
    }
    build_scene();
}
/* Only mark the hardware handoff in VBlank. Snapshot copying and cache
   bookkeeping run in begin(), after the stage map's guarded DMA window. */
#ifndef CS_NATIVE65816
void cs_native_sprite_presented(void) {cs_native_sprite_phase=CS_SCENE_PRESENTED;}
#endif
void cs_native_sprite_keep_palette(void) {
    if(!cs_native_sprite_palette_dirty)return;
    memcpy(hardware_colors,cs_native_sprite_colors,sizeof(hardware_colors));
    hardware_palette_valid=1;
}
void cs_native_sprite_committed(void) {
    cs_obj_cache_commit();
    cs_native_sprite_keep_palette();
    cs_native_sprite_phase=CS_SCENE_IDLE;++cs_native_sprite_frames;
    last_job_count=job_count;last_group_count=group_count;last_water_foreground=water_foreground;scene_cache_valid=scene_cache_eligible;
    last_hud_submitted=hud_submitted;
}
