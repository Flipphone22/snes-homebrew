/* Direct sprite placement: each submitted sprite is written to a staging copy
 * of OAM at once (port/native/direct_hotspots.S), so an ordinary update has no
 * scene to flatten, compare or edit. Jobs are recorded as well: when a
 * scanline holds too much or a group came out of priority order, they are
 * placed again with that taken care of. Flashes,
 * crossfades and the credits leave the jobs to native_sprite_scene.c. */
#include "native_fill.h"
#include "native_sprite_scene.h"
#ifdef CS_NATIVE_ASM_HOTSPOTS
#include "native_sprite_jobs.h"
#include "native_sprite_direct.h"
#include "native_sprite_data.h"
#include "native_obj_cache.h"
#include "native_present.h"
#include "native_modal_work.h"
#include "native_map.h"
#include "native_core.h"
#include "native_credits.h"
#include "native_frontend.h"
#include "entity.h"
#include "sfx_cache.h"
#include <string.h>

/* The first job of a group has this bit beside the group's priority: in the
 * palette field of an asset job, in the height of a fixed one (whose size is
 * its width). Palette slots are assigned only when a scene is built. */
#define GROUP_MARK 0x80u
#define OBJECT_BYTES 4u
#define MAX_OBJECTS 32u         /* per scanline */
#define MAX_TILES 34u
#define PAIRED_TILES 255u        /* cs_direct_areas_fit counts in bytes */

extern DrawJob jobs[128];
extern DrawGroup groups[128];
extern uint16_t job_count;
extern uint8_t group_count,group_start,group_priority,group_failed,group_world;
extern uint8_t water_foreground,priority2;
extern uint16_t fixed_job_words[64];
extern uint8_t fixed_high;
extern uint8_t trial_objects[28],trial_tiles[28];
extern uint8_t exact_objects[224],exact_tiles[224];
extern uint16_t cs_scene_scratch[14];
/* The staging tables; see direct_hotspots.S. */
typedef struct {
    uint16_t position,attributes;
} StagedObject;
typedef struct {
    uint16_t high,block;
} StagedPart;
typedef struct {
    StagedObject object[128];
    StagedPart part[128];
    union {
        uint16_t wanted[128];
        struct {
            uint16_t few_wanted[68];
            uint8_t cells_used[248]; /* CELLS_USED in direct_hotspots.S */
        };
    };
} __attribute__((may_alias)) Staging;
extern ScenePart scene[128];
#define staging (*(Staging *)scene)

uint8_t cs_direct_open;         /* everything so far has been placed */
uint8_t cs_direct_level;        /* priority of the last group */
uint8_t cs_direct_mark;         /* GROUP_MARK until the group has a job */
uint16_t cs_direct_attributes;  /* priority bits of the group, as in OAM */
uint16_t cs_direct_next;        /* offset of the next staged object */
uint16_t cs_direct_job;         /* offset of jobs[job_count] */
uint16_t cs_direct_tiles;       /* 8-pixel tiles in one row of every object */
uint16_t cs_direct_wanted;      /* bytes used in staging.wanted */
uint16_t cs_direct_sprite_bits;  /* the sprite being placed, as in StagedPart.high */
uint16_t cs_direct_uncolored;    /* a staged sprite whose colors are in no palette */
uint16_t cs_direct_memo[14];     /* see direct_hotspots.S; the first word 0: empty */
/* The memo of the water droplets, kept while other actors come between. */
__attribute__((section(".mos.far.bss.direct"))) uint16_t cs_droplet_memo[14];
/* Runs of droplets that were staged without writing their jobs: only a scene
 * that has to be placed again needs those. See .Leu_droplet. */
#define DROPLET_RUNS 8u
struct {
    uint16_t bytes;              /* used in run[] */
    uint16_t memo[5];            /* the first words of cs_direct_memo */
    struct {uint16_t job,object,count;} run[DROPLET_RUNS]; /* object: staged offset */
} cs_droplet_runs;
_Static_assert(sizeof(cs_droplet_runs)==12+DROPLET_RUNS*6,"droplet runs in entity_hotspots.S");
/* A table of the kinds of actors placed lately, see .Lentity_kind. */
#define KINDS 32u
#define KIND_SPRITE 1u           /* word 0: the key, 0 for a free row */
uint8_t cs_direct_kinds;         /* it may be used in this scene */
static uint8_t kinds_lost=1;     /* and must be emptied first */
uint16_t cs_direct_kind_key,cs_direct_kind_at;
uint16_t cs_direct_one_band;     /* see cs_direct_lines_begin */
uint8_t cs_direct_slots[(CS_NATIVE_SPRITE_COUNT+1)&~1]; /* palette slot*2, 0 unknown */

/* While scanlines overflow, the first staged object of each job is kept too:
 * over groups[], which is restored from the jobs when it is needed. */
#define KEEP_STARTS 32u         /* updates after the last overflow */
extern uint16_t job_starts[128] __asm__("groups");
uint16_t cs_direct_starts_kept;

/* How many jobs of the last scene still have their objects staged where they
 * were placed: an actor that comes in the same slot again only moves them. */
uint16_t cs_direct_repeat_jobs;
static uint16_t placed_jobs;    /* the same for the next scene */
static uint16_t unmoved_jobs;   /* those before the first group left out */

/* The HUD is the first group. While it stays the same its staged objects and
 * jobs do too, from one scene to the next. */
static uint8_t hud_submitted,hud_staged,hud_changed,hud_jobs;
static uint16_t hud_end,hud_tiles;
uint8_t hud_band_objects[28],hud_band_tiles[28];
static uint8_t hud_max_objects,hud_max_tiles;
/* The busiest band of each 16 lines, for cs_direct_areas_fit. */
__attribute__((section(".mos.far.bss.direct"))) uint8_t hud_area_tiles[14];
/* Updates to go before that quick look is tried again after it failed. */
#define AREAS_REST 7u
static __attribute__((section(".mos.far.bss.direct"))) uint8_t areas_rest;
static uint8_t hud_patch_index,hud_patch_failed;

extern void cs_direct_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height);
extern uint8_t cs_direct_retile(uint16_t sprite,uint16_t frame,uint16_t job);
extern void cs_direct_fixed(int16_t x,int16_t y,uint16_t tile,uint8_t flip,uint8_t palette,uint8_t size);
extern void cs_direct_publish(uint16_t from,uint16_t shown);
extern void cs_direct_pin_staged(void);
extern uint8_t cs_direct_bands_fit(uint16_t from);
extern uint8_t cs_direct_areas_fit(uint16_t from);
extern uint8_t cs_direct_tops_fit(uint16_t from);
extern void cs_direct_shift(uint16_t to,uint16_t from,uint16_t end);
extern void cs_direct_replay(uint16_t job,uint16_t count);
extern void cs_direct_lines_begin(void);
extern uint8_t cs_direct_lines_add(uint16_t from,uint16_t check);
extern uint8_t cs_direct_sprites(void);
extern void cs_direct_recolor(void);

_Static_assert(sizeof(DrawJob)==14&&__builtin_offsetof(DrawJob,sprite)==0&&__builtin_offsetof(DrawJob,frame)==2&&
    __builtin_offsetof(DrawJob,tile)==4&&__builtin_offsetof(DrawJob,x)==6&&__builtin_offsetof(DrawJob,y)==8&&
    __builtin_offsetof(DrawJob,flip)==10&&__builtin_offsetof(DrawJob,width)==11&&__builtin_offsetof(DrawJob,height)==12&&
    __builtin_offsetof(DrawJob,palette)==13,"job layout in direct_hotspots.S");
_Static_assert(sizeof(CSNativePart)==6&&__builtin_offsetof(CSNativePart,x)==2&&__builtin_offsetof(CSNativePart,y)==3&&
    __builtin_offsetof(CSNativePart,flags)==4&&__builtin_offsetof(CSNativePart,oam)==5&&
    sizeof(CSNativeFrame)==4&&__builtin_offsetof(CSNativeFrame,count)==2&&__builtin_offsetof(CSNativeFrame,tiles)==3&&
    sizeof(CSNativeSprite)==8&&sizeof(groups)==256+128&&__builtin_offsetof(CSNativeSprite,frames)==2&&__builtin_offsetof(CSNativeSprite,width)==4&&
    __builtin_offsetof(CSNativeSprite,palette)==6,"sprite data layout in direct_hotspots.S");
_Static_assert(__builtin_offsetof(Entity,type)==24&&__builtin_offsetof(Entity,dir)==61&&__builtin_offsetof(Entity,display_box)==72&&
    __builtin_offsetof(Entity,frame)==82&&__builtin_offsetof(Entity,sprite)+__builtin_offsetof(VDPSprite,attr)==96,"entity layout in direct_hotspots.S");
_Static_assert(sizeof(cs_modal_work.kinds)==KINDS*64&&CS_NATIVE_SPRITE_COUNT<=512,"kind table layout in direct_hotspots.S");
_Static_assert(sizeof(Staging)==128*4+128*4+384&&__builtin_offsetof(Staging,cells_used)==1024+136&&sizeof(Staging)<=sizeof(scene),"staging layout in direct_hotspots.S");

static __attribute__((noinline)) void write_droplet_jobs(void) {
    for(uint8_t r=0;r<cs_droplet_runs.bytes/sizeof(cs_droplet_runs.run[0]);r++) {
        DrawJob *job=&jobs[cs_droplet_runs.run[r].job];
        uint16_t at=cs_droplet_runs.run[r].object/OBJECT_BYTES;
        for(uint16_t n=cs_droplet_runs.run[r].count;n;n--,job++,at++) {
            uint16_t place=staging.object[at].position;
            uint8_t y=place>>8;
            job->sprite=cs_droplet_runs.memo[1];job->frame=cs_droplet_runs.memo[2];
            job->tile=cs_droplet_runs.memo[0];
            job->x=(int16_t)(place&255)-(staging.part[at].high&1?256:0);
            job->y=y<224?y:(int16_t)y-256;
            job->flip=(uint8_t)cs_droplet_runs.memo[3];job->width=cs_droplet_runs.memo[3]>>8;
            job->height=(uint8_t)cs_droplet_runs.memo[4];job->palette=cs_droplet_runs.memo[4]>>8;
        }
    }
    cs_droplet_runs.bytes=0;
}
/* Before the jobs are read, or their numbers used again. */
static void fill_droplet_jobs(void) {
    if(cs_droplet_runs.bytes)write_droplet_jobs();
}
static void clear_bands(uint8_t *bands) {
    for(uint8_t i=0;i<28;i+=2)*(volatile uint16_t *)(bands+i)=0;
}
static uint8_t hud_reusable(void) {
    return cs_native_sprite_phase==CS_SCENE_COLLECT&&cs_direct_open&&hud_staged&&!job_count;
}

void cs_direct_palettes_changed(void) {
    fill_words((uint16_t *)cs_direct_slots,0,sizeof(cs_direct_slots)/2);
    cs_direct_repeat_jobs=placed_jobs=0;
    cs_direct_kinds_lost();
}
void cs_direct_kinds_lost(void) {cs_direct_kinds=0;kinds_lost=1;}
/* More sprites are about to get colors. Only the kinds of listed sprites (bit
 * 0) that have theirs already stay true. */
void cs_direct_keep_kinds(void) {
    if(!cs_direct_kinds){cs_direct_kinds_lost();return;}
    for(uint16_t i=0;i<KINDS;i++) {
        uint8_t slot;
        if(!cs_modal_work.kinds[i][0])continue;
        slot=cs_direct_slots[cs_modal_work.kinds[i][KIND_SPRITE]];
        if(!(slot&1)||slot<2)cs_modal_work.kinds[i][0]=0;
    }
}
static void forget_memos(void) {
    cs_direct_memo[0]=cs_direct_memo[11]=cs_droplet_memo[0]=0;
}
/* cs_modal_work belongs to these modes while they are active. */
static uint8_t kinds_usable(void) {
    if(cs_map_active||cs_core_mode||cs_credits_active||cs_frontend_active)return 0;
    if(kinds_lost) {
        for(uint8_t i=0;i<KINDS;i++)cs_modal_work.kinds[i][0]=0;
        kinds_lost=0;
    }
    return 1;
}
void cs_direct_begin(uint8_t allowed) {
    cs_direct_open=allowed;cs_direct_level=3;
    cs_direct_next=cs_direct_job=cs_direct_tiles=cs_direct_wanted=cs_direct_uncolored=0;
    forget_memos();
    cs_direct_kinds=kinds_usable();
    cs_direct_repeat_jobs=placed_jobs;placed_jobs=0;
    cs_droplet_runs.bytes=0;
    if(cs_direct_starts_kept)--cs_direct_starts_kept;
    hud_submitted=0;
}
void cs_direct_hold(void) {forget_memos();cs_direct_kinds=0;}

/* Groups and jobs */
void cs_native_sprite_group_begin(uint8_t priority) {
    if(priority==2)priority=priority2;
    group_start=job_count;group_priority=priority;group_failed=0;group_world=0;
    cs_direct_mark=GROUP_MARK|priority;
    cs_direct_attributes=(uint16_t)priority<<12;
    /* OAM order is priority order. */
    if(priority!=cs_direct_level)cs_direct_memo[0]=cs_droplet_memo[0]=0;
    if(priority>cs_direct_level)cs_direct_open=0;
    cs_direct_level=priority;
}
static void world_group(uint8_t priority,uint8_t world) {
    cs_native_sprite_group_begin(priority);
    group_world=world;
    if(water_foreground&&priority==3)cs_direct_attributes=2u<<12;
}
void cs_native_sprite_group_begin_world(uint8_t priority) {world_group(priority,WATER_COVERED|FLASH_COVERED);}
void cs_native_sprite_group_begin_world_effect(uint8_t priority) {world_group(priority,WATER_COVERED);}
void cs_native_sprite_group_end(void) {
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT||!group_failed)return;
    fill_droplet_jobs();
    job_count=group_start;cs_direct_job=(uint16_t)job_count*sizeof(DrawJob);
    cs_direct_open=0;++cs_native_sprite_dropped;
}
/* Boom flashes can overlap at exactly the same pose for several ticks. An
 * earlier identical draw already supplies every nontransparent pixel. */
static uint8_t duplicate_boomflash(uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    fill_droplet_jobs();
    for(uint8_t j=0;j<job_count;j++) {
        const DrawJob *old=&jobs[j];
        if(old->sprite==CS_SPR_Boomflash&&old->frame==frame&&old->x==x&&old->y==y&&old->flip==flip&&
           old->width==width&&old->height==height&&(old->palette&3)==group_priority)return 1;
    }
    return 0;
}
void cs_native_sprite_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    const CSNativeSprite *s=&cs_native_sprites[sprite];
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT)return;
    if(!sprite||sprite>=CS_NATIVE_SPRITE_COUNT||
       frame<s->first||frame>=s->first+(uint16_t)s->frames*s->animations||
       width>s->width||height>s->height||
       (width&&width!=s->width&&(width&15))||(height&&height!=s->height&&(height&15))) {
        ++cs_native_sprite_missing;group_failed=1;return;
    }
    if(sprite==CS_SPR_Boomflash&&duplicate_boomflash(frame,x,y,(flip&3)|group_world,
       width?width:s->width,height?height:s->height))return;
    cs_direct_frame(sprite,frame,x,y,flip&3,width,height);
}
void cs_native_sprite_fixed(uint8_t id,int16_t x,int16_t y,uint8_t priority,uint8_t hflip,uint8_t vflip,uint16_t tile,uint8_t palette,uint8_t large) {
    uint8_t *fixed_jobs=(uint8_t *)fixed_job_words;
    uint8_t flip=(hflip&1)|((vflip&1)<<1),index;
    DrawJob *job;
    if(cs_native_sprite_phase!=CS_SCENE_COLLECT)return;
    if(id>=128||tile>=512||palette>=8||priority>=4||large>1){++cs_native_sprite_missing;return;}
    index=fixed_jobs[id];
    if(index==255) {
        if(job_count>=128){++cs_native_sprite_dropped;cs_direct_open=0;return;}
        cs_native_sprite_group_begin(priority);
        priority=group_priority;
        index=job_count++;fixed_jobs[id]=index;
        cs_direct_job=(uint16_t)job_count*sizeof(DrawJob);
        if(id>=fixed_high)fixed_high=id+1;
        if(cs_direct_starts_kept)job_starts[index]=cs_direct_next;
        if(cs_direct_open)cs_direct_fixed(x,y,tile,flip,palette,large?16:8);
    } else cs_direct_open=0; /* moves an object already placed */
    job=&jobs[index];
    job->sprite=0;job->tile=tile;job->x=x;job->y=y;job->palette=palette;
    job->flip=FIXED|flip;job->width=large?16:8;job->height=GROUP_MARK|priority;
}
static void restore_groups(void) {
    uint16_t j,total=job_count,count=0;
    fill_droplet_jobs();
    for(j=0;j<total;j++) {
        uint8_t mark=(jobs[j].flip&FIXED)?jobs[j].height:jobs[j].palette;
        if(!(mark&GROUP_MARK))continue;
        groups[count].start=j;groups[count].priority=mark&3;
        ++count;
    }
    group_count=count;
    /* Each group ends where the next one starts. */
    for(j=0;j<count;j++)groups[j].count=(j+1<count?groups[j+1].start:total)-groups[j].start;
}

void cs_direct_abandon(void) {hud_staged=0;restore_groups();cs_direct_palettes_changed();}

/* A blinking object is left out, not hidden: nothing here depends on the
 * objects of the scene before. */
uint8_t cs_native_sprite_can_hide(void) {return 0;}
void cs_native_sprite_fixed_hide(uint8_t id) {(void)id;}
uint8_t cs_native_sprite_job_mark(void) {return job_count;}
void cs_native_sprite_hide_since(uint8_t mark) {(void)mark;}

/* HUD */
uint8_t cs_native_sprite_hud_prefix(void) {
    hud_submitted=hud_staged=cs_native_sprite_phase==CS_SCENE_COLLECT&&cs_direct_open&&job_count&&
        !group_start&&group_priority==3&&!group_world;
    if(!hud_staged)return 0;
    hud_jobs=job_count;hud_end=cs_direct_next;hud_tiles=cs_direct_tiles;hud_changed=1;
    clear_bands(trial_objects);clear_bands(trial_tiles);
    cs_direct_bands_fit(0);
    hud_max_objects=hud_max_tiles=0;
    for(uint8_t band=0;band<28;band++) {
        hud_band_objects[band]=trial_objects[band];hud_band_tiles[band]=trial_tiles[band];
        if(trial_objects[band]>hud_max_objects)hud_max_objects=trial_objects[band];
        if(trial_tiles[band]>hud_max_tiles)hud_max_tiles=trial_tiles[band];
        if(!(band&1)||trial_tiles[band]>hud_area_tiles[band>>1])hud_area_tiles[band>>1]=trial_tiles[band];
    }
    return 1;
}
uint8_t cs_native_sprite_repeat_hud(void) {
    if(!hud_reusable())return 0;
    job_count=hud_jobs;cs_direct_job=(uint16_t)hud_jobs*sizeof(DrawJob);
    cs_direct_next=hud_end;cs_direct_tiles=hud_tiles;
    hud_submitted=1;++cs_native_sprite_hud_reused;
    return 1;
}
/* When only HUD values changed, the parts that differ are placed again over
 * the staged ones. Every HUD job is one object, so job and object numbers
 * agree; anything else fails and the caller submits the whole HUD. */
uint8_t cs_native_sprite_hud_patch_begin(void) {
    if(hud_end!=hud_jobs*OBJECT_BYTES||!cs_native_sprite_repeat_hud())return 0;
    hud_patch_index=hud_patch_failed=0;
    cs_native_sprite_group_begin(3);
    return 1;
}
void cs_native_sprite_hud_patch(uint16_t sprite,uint16_t frame,int16_t x,int16_t y) {
    uint8_t k=hud_patch_index++,mark;
    const CSNativeSprite *s=&cs_native_sprites[sprite];
    DrawJob *job=&jobs[k];
    if(hud_patch_failed)return;
    if(k>=hud_jobs||job->y!=y||job->width!=s->width||job->height!=s->height||cs_native_frames[frame].count!=1) {
        hud_patch_failed=1;return;
    }
    if(job->x==x) {
        if(job->frame==frame&&job->sprite==sprite)return;
        hud_changed=1;
        if(cs_direct_retile(sprite,frame,k))return;
    }
    mark=job->palette;
    job_count=k;cs_direct_job=(uint16_t)k*sizeof(DrawJob);cs_direct_next=(uint16_t)k*OBJECT_BYTES;
    cs_direct_frame(sprite,frame,x,y,0,0,0);
    if(job_count!=k+1||cs_direct_next!=(uint16_t)job_count*OBJECT_BYTES||!cs_direct_open)hud_patch_failed=1;
    job->palette=mark;
    hud_changed=1;
}
/* Another tile of the same size in the place of retained HUD part k. */
void cs_native_sprite_hud_show(uint8_t k,uint16_t sprite,uint16_t frame) {
    uint16_t job=k;
    if(hud_patch_failed||(jobs[job].frame==frame&&jobs[job].sprite==sprite))return;
    hud_changed=1;
    if(cs_direct_retile(sprite,frame,k))return;
    hud_patch_index=k; /* its art is not loaded: place it again */
    cs_native_sprite_hud_patch(sprite,frame,jobs[job].x,jobs[job].y);
}
/* Moves count retained HUD parts from job k on sideways. They must stay wholly
 * on the screen. */
void cs_native_sprite_hud_slide(uint8_t k,uint8_t count,int16_t by) {
    DrawJob *job=&jobs[k];
    uint16_t *place=(uint16_t *)&staging.object[k];
    if(hud_patch_failed)return;
    for(uint16_t n=count;n;n--,job++,place+=OBJECT_BYTES/2) {
        job->x+=by;
        *place+=by; /* x is the low byte */
    }
    hud_changed=1;
}
void cs_native_sprite_hud_patch_seek(uint8_t k) {hud_patch_index=k==255?hud_jobs:k;}
uint8_t cs_native_sprite_hud_patch_end(void) {
    if(!hud_patch_failed&&hud_patch_index==hud_jobs) {
        job_count=hud_jobs;cs_direct_job=(uint16_t)hud_jobs*sizeof(DrawJob);
        cs_direct_next=hud_end;cs_direct_tiles=hud_tiles;
        return 1;
    }
    job_count=0;hud_submitted=hud_staged=0;
    cs_direct_job=cs_direct_next=cs_direct_tiles=cs_direct_wanted=0;
    return 0;
}

/* Finishing the scene */
static uint8_t scanlines_fit(void) {
    uint16_t objects=cs_direct_next/OBJECT_BYTES;
    if(objects<=MAX_OBJECTS&&cs_direct_tiles<=MAX_TILES)return 1;
    if(!hud_submitted) {
        /* No HUD is staged now, so its counts are free to say so. */
        clear_bands(hud_band_objects);clear_bands(hud_band_tiles);
        return cs_direct_tops_fit(0);
    }
    /* No line holds more than the HUD's busiest band and every other object. */
    if(objects-hud_jobs+hud_max_objects<=MAX_OBJECTS&&
       cs_direct_tiles-hud_tiles+hud_max_tiles<=MAX_TILES)return 1;
    if(areas_rest)--areas_rest;
    else {
        if(cs_direct_tiles<=PAIRED_TILES&&cs_direct_areas_fit(hud_end))return 1;
        areas_rest=AREAS_REST;
    }
    CS_PRESENT_POLL();
    return cs_direct_tops_fit(hud_end);
}
/* Load the art no staged object could find. What the screen and the staging
 * table use stays where it is. */
static uint8_t load_wanted(uint16_t shown) {
    uint16_t shown_end=shown*OBJECT_BYTES,count=cs_direct_wanted/2;
    uint8_t pinned=0;
    cs_direct_cells_marked=0;
    for(uint16_t i=0;i<count;i++) {
        uint16_t at=staging.wanted[i]/OBJECT_BYTES,block=staging.part[at].block,tile=CS_OBJ_NO_TILE;
        if(!pinned&&count<=sizeof(staging.few_wanted)/2) {
            tile=cs_obj_cache_load(block,shown_end);
            if(tile!=CS_OBJ_NO_TILE)staging.cells_used[(tile>>1)&0xf7]=1;
        }
        if(tile==CS_OBJ_NO_TILE) {
            /* No whole cell is free: look at every tile. */
            if(!pinned) {
                cs_obj_cache_begin();
                cs_direct_pin_shown(shown_end);cs_direct_pin_staged();
                pinned=1;
            }
            tile=cs_obj_cache_request(block);
            if(tile==CS_OBJ_NO_TILE)return 0;
        }
        staging.object[at].attributes|=tile;
        cs_sfx_poll();cs_present_poll();
    }
    return 1;
}
/* Place one group of recorded jobs. */
static void place_group(const DrawGroup *group) {
    const DrawJob *first=&jobs[group->start];
    uint16_t next=cs_direct_next,tiles=cs_direct_tiles,wanted=cs_direct_wanted;
    uint8_t behind_water=water_foreground&&group->priority==3&&(first->flip&WATER_COVERED);
    cs_direct_attributes=(uint16_t)(behind_water?2:group->priority)<<12;
    cs_direct_open=1;
    /* A fixed job is always a group of its own. */
    if(first->flip&FIXED)cs_direct_fixed(first->x,first->y,first->tile,first->flip&3,first->palette,first->width);
    else cs_direct_replay((uint16_t)group->start*sizeof(DrawJob),group->count);
    if(!cs_direct_open) {
        cs_direct_next=next;cs_direct_tiles=tiles;cs_direct_wanted=wanted;
        ++cs_native_sprite_dropped; /* more than 128 objects */
    }
}
/* Place all recorded jobs again in priority order. limited: leave out each
 * group that would put too much on a scanline, as counted line by line. */
static void place_jobs(uint8_t limited) {
    uint8_t total=job_count;
    uint16_t starts_kept=cs_direct_starts_kept;
    restore_groups();unmoved_jobs=0;
    cs_direct_starts_kept=0; /* they would lie over the groups */
    cs_direct_next=cs_direct_tiles=cs_direct_wanted=0;
    if(limited)cs_direct_lines_begin();
    for(int8_t priority=3;priority>=0;priority--) {
        for(uint16_t g=0,count=group_count;g<count;g++) {
            uint16_t next,tiles,wanted;
            if(groups[g].priority!=priority)continue;
            next=cs_direct_next;tiles=cs_direct_tiles;wanted=cs_direct_wanted;
            place_group(&groups[g]);
            if(limited&&!cs_direct_lines_add(next,1)) {
                cs_direct_next=next;cs_direct_tiles=tiles;cs_direct_wanted=wanted;
                ++cs_native_sprite_dropped;
            }
        }
        cs_sfx_poll();cs_present_poll();
    }
    job_count=total;hud_changed=1;
    cs_direct_starts_kept=starts_kept;
}
/* Find room in the palettes for the sprites that have none. */
static uint8_t color_staged(void) {
    uint8_t count=cs_direct_sprites();
    cs_present_poll();
    if(!count||!cs_direct_assign_palettes((uint16_t *)exact_objects,count))return 0;
    cs_direct_recolor();
    hud_changed=1;
    cs_present_poll();
    return 1;
}
static uint8_t starts_group(const DrawJob *job) {
    return ((job->flip&FIXED)?job->height:job->palette)&GROUP_MARK;
}
/* The same choice of groups for objects that are placed in order: count group
 * after group and close the gaps. */
static void drop_groups(void) {
    uint16_t end=cs_direct_next,out=0;
    uint8_t j=0,total=job_count;
    /* Objects without art are listed in the order they were staged. */
    uint16_t wanted=0,wanted_end=cs_direct_wanted/2,wanted_kept;
    cs_direct_lines_begin();
    if(hud_submitted) {
        j=hud_jobs;out=cs_direct_next=hud_end;
        cs_direct_lines_add(0,0);
    }
    while(wanted<wanted_end&&staging.wanted[wanted]<out)++wanted;
    wanted_kept=wanted;
    while(j<total) {
        uint8_t first=j;
        uint16_t from=job_starts[j],to;
        do ++j; while(j<total&&!starts_group(&jobs[j]));
        to=j<total?job_starts[j]:end;
        if(from==to)continue;
        if(out!=from)cs_direct_shift(out,from,to);
        cs_direct_next=out+(to-from);
        if(cs_direct_lines_add(out,1)) {
            /* The art its objects wait for moves with them. */
            for(;wanted<wanted_end&&staging.wanted[wanted]<to;wanted++) {
                uint16_t at=staging.wanted[wanted],moved=at-(from-out);
                staging.part[moved/OBJECT_BYTES].block=staging.part[at/OBJECT_BYTES].block;
                staging.wanted[wanted_kept++]=moved;
            }
            out=cs_direct_next;
        } else {
            while(wanted<wanted_end&&staging.wanted[wanted]<to)++wanted;
            ++cs_native_sprite_dropped;
            if(first<unmoved_jobs)unmoved_jobs=first;
        }
        cs_present_poll();
    }
    cs_direct_next=out;
    cs_direct_wanted=wanted_kept*2;
}
static void limit_scanlines(uint8_t in_order) {
    uint8_t starts=in_order&&cs_direct_starts_kept&&hud_submitted;
    if(scanlines_fit())return;
    if(starts)drop_groups();else place_jobs(1);
    cs_direct_starts_kept=KEEP_STARTS;
}
uint8_t cs_direct_prepare(uint16_t *shown) {
    uint16_t from=0;
    uint8_t in_order=cs_direct_open;
    if(!hud_submitted)hud_staged=0;
    /* The droplets' jobs still tell of the actors before them. */
    unmoved_jobs=cs_droplet_runs.bytes?cs_droplet_runs.run[0].job:job_count;
    cs_present_poll();
    if(!in_order)place_jobs(0);
    if(cs_direct_uncolored&&!color_staged())return 0;
    limit_scanlines(in_order);
    cs_present_poll();
    if(cs_direct_wanted&&!load_wanted(*shown))return 0;
    if(hud_submitted&&!hud_changed)from=hud_end;
    cs_native_sprite_wait_presented(); /* the OAM buffer may still hold a waiting frame */
    cs_direct_publish(from,*shown*OBJECT_BYTES);
    /* The buffer now holds this HUD, or none. */
    hud_changed=!hud_submitted;
    *shown=cs_direct_next/OBJECT_BYTES;
    placed_jobs=unmoved_jobs;
    return 1;
}
#endif
