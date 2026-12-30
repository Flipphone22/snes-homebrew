/* Main-thread resident cache. SPC source 80 is republished only between KONs.
 * All effects are proved nonlooping: each voice latches its start at KON and
 * keeps its own BRR cursor. Changing the directory does not move an active
 * voice. The SPC acknowledges KON only after its startup latch has completed.
 */
#include <string.h>
#include "audio_game.h"
#include "sfx_cache.h"
#include "effect_sizes.h"
#define SLOTS 16
#define REQUESTS 16
typedef struct { uint16_t start,size,age;uint8_t id,valid; } cache_entry;
typedef struct { uint8_t id,priority,valid;uint16_t age; } request_entry;
/* In request_entry.valid beside 1: the effect was looked for and not resident.
 * That holds until effect_loaded() or effects_moved(). */
#define NOT_LOADED 2
static cache_entry cache[SLOTS];
static request_entry requests[REQUESTS];
static uint8_t owner[8],voice_priority[8];
static uint16_t age;
static uint8_t streaming,stream_priority;
static int upload_slot=-1;
/* An effect is uploaded in pieces of whole BRR blocks. Between two of them
 * effects that are already resident can start: a pickup's sample used to keep
 * every other sound waiting for its whole length, often a second. */
#define UPLOAD_PIECE 1008u
static uint16_t upload_left,upload_target;
static uint32_t upload_source;
static uint8_t upload_priority,prepare_priority;
static uint8_t startup_id=255,startup_slot,startup_ready,startup_request,startup_priority,startup_need;
static uint16_t startup_remaining;
static uint32_t startup_source;
static int play_slot=-1;
static uint8_t play_request,play_voice,busy_fresh,busy_ready,busy_snapshot;
static uint8_t request_work;
/* A request that finds no memory lets this many loaded effects pass it. Then
 * they wait too, or the readers they keep alive could shut it out for good. */
#define PASSES 8
static uint8_t passes;
/* next_ready() found nothing, and since then no effect was loaded and none that
 * is resident was requested. */
static uint8_t none_ready;
static __attribute__((noinline)) void effect_loaded(uint8_t id) {
    request_entry *entry=requests;
    none_ready=0;
    for(uint8_t i=REQUESTS;i;--i,++entry)if(entry->id==id)entry->valid&=1;
}
/* The part of sound memory that holds effects is another one now. */
static __attribute__((noinline)) void effects_moved(void) {
    request_entry *entry=requests;
    none_ready=0;
    for(uint8_t i=REQUESTS;i;--i,++entry)entry->valid&=1;
}
static void startup_next(void);
static uint8_t song_data_due(void);
static void upload_next(void);
static int next_ready(void);
static void service(void);
static __attribute__((noinline)) void schedule_pending(void);
#define AIO8(o) (*(volatile uint8_t *)(uint32_t)(0x02d0+(o)))
#define AIO16(o) (*(volatile uint16_t *)(uint32_t)(0x02d0+(o)))
#define IRQ_LOCK (*(volatile uint8_t *)(uint32_t)0x0308)
#define COMPLETION (*(volatile uint8_t *)(uint32_t)0x027e)
#define SONG_PHASE (*(volatile uint8_t *)(uint32_t)0x0298)
#define SONG_NOTICE (*(volatile uint8_t *)(uint32_t)0x029f)
/* CPU bridge flags: D=$0200 plus async_io.inc offset$E7; page state is absolute. */
#define MUSIC_WORK AIO8(23)
#define PAGE_WORK (*(volatile uint8_t *)(uint32_t)0x0304)
#define MUSIC_DESC (*(volatile uint16_t *)(uint32_t)0x024a)
#define MUSIC_GENERATION (*(volatile uint8_t *)(uint32_t)0x0253)
#define MUSIC_TRIGGER (*(volatile uint8_t *)(uint32_t)0x0252)
#define AUDIO_MODE (*(volatile uint8_t *)(uint32_t)0x0224)
/* Songs whose patterns are loaded while they play: page_desc (0 in the other
 * songs) and page_order; the SPC shows its position in port 3. */
#define PAGE_DESC (*(volatile uint16_t *)(uint32_t)0x023f)
#define PAGE_ORDER (*(volatile uint8_t *)(uint32_t)0x0242)
#define SONG_POSITION (*(volatile uint8_t *)(uint32_t)0x2143)
/* audio/testrom/main.asm direct page (D=$0200): stream_active, stream_generation;
   cooperative_stream.inc: fx_work, nonzero while a ring piece is being filled. */
#define STREAM_ACTIVE (*(volatile uint8_t *)(uint32_t)0x022b)
#define STREAM_GENERATION (*(volatile uint8_t *)(uint32_t)0x022d)
#define FX_WORK (*(volatile uint8_t *)(uint32_t)0x02ff)
/* A streamed effect's ring needs the port: a piece still being filled, or a
   quarter the SPC has played since the last one. Same test as the IRQ's
   IRQWorkReady; reading the output latch consumes nothing. */
static inline uint8_t fx_ring_due(void) {
    return FX_WORK || (STREAM_ACTIVE==1 && *(volatile uint8_t *)(uint32_t)0x2142!=STREAM_GENERATION);
}
/* audio_irq.inc: last scanline on which a pump may start new work; 0 = none. */
#define IRQ_DEADLINE (*(volatile uint8_t *)(uint32_t)0x02bb)
/* cooperative_song.inc: advances once per field while the timer IRQ runs. */
#define AUDIO_EPOCH (*(volatile uint16_t *)(uint32_t)0x029a)
/* A gameplay update shares one field with the audio. From cs_sfx_frame()
 * until that update's cs_sfx_service(), checkpoints inside the update only
 * lend an open transfer a few scanlines early in the frame; the timer IRQ,
 * the idle wait and the once-per-update service do the rest. The mode lapses
 * by itself when the update runs past its field (loads, blocking scripts),
 * so long operations keep the complete pump. */
/* audio_irq.inc: timer slots left in which the IRQ pump is held to a few
 * steps. Counted down by the IRQ, so an update that never ends frees it. */
#define IRQ_BUSY_SLOTS (*(volatile uint8_t *)(uint32_t)0x02ae)
#define CHECKPOINT_LINES 4
#define CHECKPOINT_LAST_LINE 120
#define CHECKPOINT_PUMPS 1
/* Choosing a slot and voice for a new request can take 40,000 master clocks.
 * An update that is already past this scanline leaves it to the next one, at
 * most SERVICE_DEFERRALS times in a row. */
#define SERVICE_LAST_LINE 176
#define SERVICE_DEFERRALS 8
#define RESIDENT_DEFERRALS 2
static uint8_t frame_checkpoints,frame_pumps,service_deferred;
static uint16_t frame_epoch;
volatile cs_sfx_diagnostics cs_sfx_stats;
#if CS_RESIDENT_AUDIO
#include "resident_plan.h"
enum {R_PAUSE=1,R_TIMER,R_ECHO,R_LEFT,R_RIGHT,R_ECHO_STOP,R_STREAM_OFF,R_RELEASE,
      R_WAIT_RING,R_CONFIG,R_SELECT,R_DATA,R_READERS,R_MARKER,R_FLAG,R_VOLUME,R_PLAY,R_FINISH};
static uint8_t r_state,r_requested,r_target,r_pending,r_config,r_cancel,r_stopping;
static uint16_t r_part,r_offset,r_advance;
static uint16_t r_release_epoch;
static uint8_t r_release_seen,r_release_last;
typedef struct {uint16_t requests,starts,completed,bytes,pin_waits;uint8_t target,state;} resident_diagnostics;
volatile resident_diagnostics cs_resident_stats;
static void resident_service(void);
static void resident_retire(void);
static void resident_request(uint8_t target);
static void resident_changed(uint16_t target,uint16_t bytes);
static void resident_forget(void);
#else
#define resident_changed(target,bytes)
#define resident_forget()
#endif

static void discard_cache(void) {
    upload_slot=-1;upload_left=0;
    play_slot=-1;busy_fresh=busy_ready=0;
    request_work=none_ready=0;
    startup_id=255;startup_ready=startup_need=0;
    streaming=0;
    for(unsigned i=0;i<SLOTS;++i)cache[i].valid=0;
    for(unsigned i=0;i<REQUESTS;++i)requests[i].valid=0;
    for(unsigned i=0;i<8;++i){owner[i]=255;voice_priority[i]=0;}age=0;
}
void cs_sfx_reset(void) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
    cs_audio_cancel_upload();discard_cache();resident_forget();AIO8(18)=1;
    SONG_NOTICE&=(uint8_t)~6u;
    AIO8(32)=0;AIO8(39)=0;COMPLETION=0;IRQ_LOCK=saved_lock;
#if CS_RESIDENT_AUDIO
    r_state=r_pending=r_cancel=r_stopping=0;
    CS_AUDIO_MAILBOX.song_index=*(volatile uint8_t *)(uint32_t)0x0207;
#endif
}
void cs_sfx_song(void) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
#if CS_RESIDENT_AUDIO
    uint8_t target=CS_AUDIO_MAILBOX.song_index,current=*(volatile uint8_t *)(uint32_t)0x0207;
    if(!SONG_PHASE && current<CS_AUDIO_SONG_COUNT && !cs_music_streaming[current] &&
       (target==255 || (target<CS_AUDIO_SONG_COUNT && !cs_music_streaming[target]))){
        CS_AUDIO_MAILBOX.song_index=current;CS_AUDIO_MAILBOX.module_volume=100;
        SONG_NOTICE&=(uint8_t)~6u;resident_request(target);IRQ_LOCK=saved_lock;return;
    }
    r_state=r_pending=r_cancel=r_stopping=0;
#endif
    discard_cache();resident_forget();CS_AUDIO_MAILBOX.module_volume=100;
    SONG_NOTICE&=(uint8_t)~6u;
    cs_audio_queue_song();IRQ_LOCK=saved_lock;
}
void cs_sfx_music_volume(uint8_t volume) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
    CS_AUDIO_MAILBOX.module_volume=volume;SONG_NOTICE|=2;
    IRQ_LOCK=saved_lock;
}
void cs_sfx_music_stop(void) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
#if CS_RESIDENT_AUDIO
    if(r_state){resident_request(255);IRQ_LOCK=saved_lock;return;}
#endif
    CS_AUDIO_MAILBOX.module_volume=0;SONG_NOTICE=(SONG_NOTICE&~2u)|4;
    IRQ_LOCK=saved_lock;
}
static void music_control(void) {
    if(AIO8(0) || SONG_PHASE || CS_AUDIO_MAILBOX.error)return;
    /* One scheduler owns deadline order, including partially filled slots.
       Explicit service also progresses controls for polling-only callers. */
    if(SONG_NOTICE&6)cs_audio_service();
}
/* Initial uploads, music/pages and ring refills share acknowledged jobs.
 * Cache validity is published only after every byte has arrived. IRQ may
 * finish a job before the main thread retires its C bookkeeping. */
static __attribute__((noinline)) void finish_upload(uint8_t kind) {
    if(kind==1){
        if(upload_slot>=0 && upload_left){
            if(!AIO8(0) && next_ready()<0)upload_next(); /* else service() */
            return;
        }
        if(upload_slot>=0){
            cache[upload_slot].valid=1;cache[upload_slot].age=++age;effect_loaded(cache[upload_slot].id);
            ++cs_sfx_stats.uploads;
        }
        upload_slot=-1;
    }
    if(kind==2){
        uint16_t half=cs_sfx_stream_bytes[CS_AUDIO_MAILBOX.song_index]/4;
        uint16_t bytes=startup_remaining>half?half:startup_remaining;
        startup_source+=bytes;startup_remaining-=bytes;++startup_slot;
        if(!startup_remaining || startup_slot==4){
            AIO8(33)=(uint8_t)startup_source;AIO8(34)=(uint8_t)(startup_source>>8);AIO8(35)=(uint8_t)(startup_source>>16);
            AIO16(36)=startup_remaining;AIO8(38)=startup_remaining?0:startup_slot;
            AIO8(32)=1;startup_ready=1;
        }else{
            /* The initial four slots can otherwise monopolize the port for
             * hundreds of milliseconds. Allow one due music packet between
             * slots, then resume this preload as soon as it is retired. */
            startup_need=1;if(!AIO8(0))cs_audio_service();
        }
    }
    if(startup_need && !AIO8(0) && !song_data_due()
#if CS_RESIDENT_AUDIO
       && !r_cancel
#endif
    ){startup_need=0;startup_next();}
}
/* Keep the frequently called pump path small: cold 24-bit source arithmetic
 * and cache bookkeeping must not impose their register spills on every poll. */
static __attribute__((noinline)) void finish_control(uint8_t kind) {
#if CS_RESIDENT_AUDIO
    if(r_cancel && (kind==7 || kind==11)){
        if(kind==11){streaming=CS_AUDIO_MAILBOX.voice_mask;stream_priority=0;startup_id=255;startup_ready=startup_need=0;}
        else if(play_slot>=0){owner[play_voice]=(uint8_t)play_slot;voice_priority[play_voice]=0;play_slot=-1;}
        ++cs_sfx_stats.played;busy_ready=0;return;
    }
#endif
    if(kind==8){busy_snapshot=CS_AUDIO_MAILBOX.busy_mask;busy_ready=1;}
    else if(kind==11){
        streaming=CS_AUDIO_MAILBOX.voice_mask;stream_priority=startup_priority;
        CS_AUDIO_MAILBOX.busy_mask|=streaming;
        requests[startup_request].valid=0;--request_work;++cs_sfx_stats.played;++cs_sfx_stats.uploads;
        cs_sfx_stats.last_id=startup_id;cs_sfx_stats.last_status=CS_SFX_OK;
        startup_id=255;startup_ready=0;busy_ready=0;
    }
    else if(play_slot>=0){
        CS_AUDIO_MAILBOX.busy_mask|=(uint8_t)(1u<<play_voice);
        if(owner[play_voice]!=255)++cs_sfx_stats.preemptions;
        owner[play_voice]=(uint8_t)play_slot;
        voice_priority[play_voice]=requests[play_request].priority;
        cache[play_slot].age=++age;
        requests[play_request].valid=0;--request_work;++cs_sfx_stats.played;
        cs_sfx_stats.last_status=CS_SFX_OK;play_slot=-1;busy_ready=0;
    }
}
static void poll(void) {
    cs_audio_poll();
    if(CS_AUDIO_MAILBOX.error){cs_sfx_stats.last_status=CS_AUDIO_MAILBOX.error;return;}
#if CS_RESIDENT_AUDIO
    resident_retire();
#endif
    if(SONG_PHASE)return;
    if(SONG_NOTICE&1)SONG_NOTICE&=(uint8_t)~1u;
    uint8_t kind=COMPLETION;COMPLETION=0;
    if(!kind && AIO8(0)==5 && (AIO8(1)==1 || AIO8(1)==2 || AIO8(1)==7 || AIO8(1)==8 || AIO8(1)==11)){
        kind=AIO8(1);AIO8(0)=0;AIO8(1)=0;
    }
    if(kind==7 || kind==8 || kind==11)finish_control(kind);
    if(kind==1 || kind==2 || (!AIO8(0) && startup_need))finish_upload(kind);
    if(!AIO8(0) && !upload_left)upload_slot=-1;
    music_control();
}
static __attribute__((noinline)) void poll_pending(void) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
    uint8_t old_defer=AIO8(55),deferred=request_work!=0 || (SONG_NOTICE&6)!=0;
    if(deferred)AIO8(55)=1;
    poll();
    /* Progress C decisions between acknowledged jobs too. Waiting for the
     * next game frame adds audible latency when gameplay itself is slow.
     * Keep this cold work outside the live graphics VBlank DMA interval. */
    if(!SONG_PHASE && request_work && !AIO8(0) && (!streaming || !(*(volatile uint8_t *)(uint32_t)0x022b)) &&
       !(*(volatile uint8_t *)(uint32_t)0x4212&0x80))schedule_pending();
    AIO8(55)=old_defer;
    if(deferred && !old_defer && !AIO8(0))cs_audio_service();
#if CS_RESIDENT_AUDIO
    resident_service();
    busy_fresh=0;
#endif
    IRQ_LOCK=saved_lock;
}
/* Sound that needs a steady supply keeps the complete pump and the full IRQ
 * budget, as before: streamed (bus) music, a streamed effect that is playing
 * or starting, and pattern pages on their way. They are late if the frame
 * is given priority; ordinary cached effects and controls are not. */
static uint8_t steady_supply(void) {
    return (AUDIO_MODE&0x80) || streaming || startup_id!=255 || startup_need || PAGE_WORK;
}
static uint8_t frame_bounded(void) {
    return frame_checkpoints && *(volatile uint8_t *)(uint32_t)0x027f &&
        (uint16_t)(AUDIO_EPOCH-frame_epoch)<2 && !steady_supply();
}
/* Beam-bounded pump for a checkpoint or the service inside a gameplay
 * update. limit is the last scanline on which it may begin. */
static __attribute__((noinline)) void frame_pump(uint8_t limit) {
    uint8_t saved_lock=IRQ_LOCK,line,high;
    IRQ_LOCK=1;
    (void)*(volatile uint8_t *)(uint32_t)0x213f;
    (void)*(volatile uint8_t *)(uint32_t)0x2137;
    line=*(volatile uint8_t *)(uint32_t)0x213d;high=*(volatile uint8_t *)(uint32_t)0x213d;
    if(!(high&1) && line<limit){
        uint8_t old_defer=AIO8(55),deferred=request_work!=0 || (SONG_NOTICE&6)!=0;
        if(deferred)AIO8(55)=1;
        IRQ_DEADLINE=(uint8_t)(line+CHECKPOINT_LINES);
        cs_audio_poll();
        IRQ_DEADLINE=0;
        AIO8(55)=old_defer;
        if(CS_AUDIO_MAILBOX.error)cs_sfx_stats.last_status=CS_AUDIO_MAILBOX.error;
    }
    IRQ_LOCK=saved_lock;
}
void cs_sfx_frame(void) {
    frame_pumps=0;frame_epoch=AUDIO_EPOCH;
    if(steady_supply()){frame_checkpoints=0;IRQ_BUSY_SLOTS=0;}
    else {frame_checkpoints=1;IRQ_BUSY_SLOTS=8;}
}
/* ring: also treat a streamed effect's due refill as work. cs_sfx_poll passes
   0, so ordinary checkpoints keep their exact behaviour and gameplay timing. */
__attribute__((always_inline)) static inline void poll_checkpoint(uint8_t ring) {
    if(!IRQ_LOCK && frame_bounded()){
        if(frame_pumps<CHECKPOINT_PUMPS && (AIO8(0) || MUSIC_WORK || PAGE_WORK || SONG_PHASE || ring)){
            ++frame_pumps;frame_pump(CHECKPOINT_LAST_LINE);
        }
        return;
    }
    /* With IRQ service running, an idle checkpoint has no transfer to drive.
     * The IRQ retains every leased packet and completion until C can retire
     * it. A completion arriving after these reads remains latched for the
     * next checkpoint; no edge is consumed here. Polling-only callers and
     * callers already holding the audio lock keep the full bounded pump. */
    if(*(volatile uint8_t *)(uint32_t)0x027f && !IRQ_LOCK &&
       !COMPLETION && !request_work && !SONG_PHASE && !(SONG_NOTICE&7) &&
       !startup_need
#if CS_RESIDENT_AUDIO
       && !r_state
#endif
    ){
        /* Pattern/sample jobs retire inside ASM and have no C completion.
         * They still need the foreground bandwidth when the IRQ's bounded
         * budget alone cannot sustain a streamed song. Never drain a job. */
        if(AIO8(0) || MUSIC_WORK || PAGE_WORK || ring)
            cs_audio_poll_idle();
        return;
    }
    poll_pending();
}
__attribute__((always_inline)) void cs_sfx_poll(void) {
    poll_checkpoint(0);
}
void cs_sfx_stream_poll(void) {
    if(fx_ring_due())poll_checkpoint(1);
}
static void upload_next(void) {
    if(song_data_due())return; /* service() resumes the upload */
    uint16_t bytes=upload_left>UPLOAD_PIECE?UPLOAD_PIECE:upload_left;
    AIO8(1)=1;
    AIO8(2)=(uint8_t)upload_source;AIO8(3)=(uint8_t)(upload_source>>8);AIO8(4)=(uint8_t)(upload_source>>16);
    AIO16(5)=upload_target;AIO16(7)=bytes;AIO16(11)=0;AIO16(16)=bytes;
    AIO8(13)=1;AIO8(14)=0;
    AIO8(20)=0;
    AIO8(22)=1;
    AIO8(0)=1;
    resident_changed(upload_target,bytes);
    upload_source+=bytes;upload_target+=bytes;upload_left-=bytes;
}
static void upload_begin(uint8_t id,int slot,uint16_t target,uint16_t bytes) {
    CS_AUDIO_MAILBOX.effect_id=id;CS_AUDIO_MAILBOX.effect_size=bytes;
    upload_slot=slot;
    upload_priority=prepare_priority;
    upload_source=cs_effect_addresses[id];upload_target=target;upload_left=bytes;
    upload_next();
}
static void startup_next(void) {
    uint16_t half=cs_sfx_stream_bytes[CS_AUDIO_MAILBOX.song_index]/4;
    uint16_t bytes=startup_remaining>half?half:startup_remaining;

    AIO8(1)=2;
    AIO8(2)=(uint8_t)startup_source;AIO8(3)=(uint8_t)(startup_source>>8);AIO8(4)=(uint8_t)(startup_source>>16);
    AIO16(5)=cs_sfx_stream_base[CS_AUDIO_MAILBOX.song_index]+(uint16_t)startup_slot*half;
    AIO16(7)=bytes;AIO16(16)=bytes;AIO16(11)=0;
    AIO8(14)=startup_remaining>half;AIO8(20)=0;AIO8(13)=1;
    AIO8(22)=1;
    AIO8(0)=1;
}
static void startup_begin(uint8_t id,uint8_t request) {
    startup_id=id;startup_slot=startup_ready=startup_need=0;startup_request=request;startup_priority=requests[request].priority;
    startup_source=cs_effect_addresses[id];startup_remaining=cs_effect_sizes[id];
    startup_next();
}
static int refresh(void) {
    if(!busy_fresh){
        if(busy_ready){
            busy_ready=0;busy_fresh=1;
        }else{
            if(!AIO8(0))cs_audio_queue_busy();
            return -1;
        }
    }
    uint8_t busy=busy_snapshot;
    CS_AUDIO_MAILBOX.busy_mask=busy;
    for(unsigned v=0;v<8;++v)if(!(busy&(1u<<v)))owner[v]=255;
    return busy;
}
static uint8_t pinned(unsigned slot) {if(play_slot==(int)slot)return 1;for(unsigned v=0;v<8;++v)if(owner[v]==slot)return 1;return 0;}
static uint8_t find_gap_from(uint16_t at,uint16_t size,uint16_t *result);
/* Prefer space above a song's stream ring, so effects placed there survive a
 * streamed effect and keep playing beside it; else anywhere, as before. */
static uint8_t find_gap(uint16_t size,uint16_t *result) {
    uint8_t song=CS_AUDIO_MAILBOX.song_index;
    if(song<CS_AUDIO_SONG_COUNT && cs_sfx_stream_bytes[song]) {
        uint16_t ring_end=cs_sfx_stream_base[song]+cs_sfx_stream_bytes[song];
        if(ring_end>CS_AUDIO_MAILBOX.cache_start && ring_end<CS_AUDIO_MAILBOX.cache_end && find_gap_from(ring_end,size,result))return 1;
    }
    return find_gap_from(CS_AUDIO_MAILBOX.cache_start,size,result);
}
static uint8_t find_gap_from(uint16_t at,uint16_t size,uint16_t *result) {
    uint16_t end=CS_AUDIO_MAILBOX.cache_end;
    for(unsigned step=0;step<=SLOTS;++step){
        if(at>end || size>end-at)return 0;
        uint16_t next=at;
        for(unsigned i=0;i<SLOTS;++i)if(cache[i].valid){
            uint16_t stop=cache[i].start+cache[i].size;
            if(at<stop && cache[i].start<(uint16_t)(at+size) && stop>next)next=stop;
        }
        if(next==at){*result=at;return 1;}at=next;
    }
    return 0;
}
static int resident(uint8_t id) {
    const cache_entry *entry=cache;
    for(uint8_t i=0;i<SLOTS;++i,++entry)if(entry->id==id && entry->valid){
#if CS_RESIDENT_AUDIO
        if(entry->start<CS_AUDIO_MAILBOX.cache_start || entry->start+entry->size>CS_AUDIO_MAILBOX.cache_end)continue;
#endif
        return i;
    }
    return -1;
}
static uint8_t prepare(uint8_t id,int *slot) {
    if(SONG_PHASE)return CS_SFX_PENDING;
    if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;
    if(AIO8(0))return CS_SFX_PENDING;
    if(startup_id!=255)return CS_SFX_PENDING;
    if(upload_slot>=0 && resident(id)<0)return CS_SFX_PENDING;
    if(streaming){
        int busy=refresh();
        if(busy<0)return CS_SFX_PENDING;
        if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;
        if(busy&streaming)return CS_SFX_PENDING;
        streaming=0;
    }
    uint16_t bytes=cs_effect_sizes[id];
    if(!bytes)return CS_SFX_UNKNOWN;
    if(!CS_AUDIO_MAILBOX.allowed_mask)return CS_SFX_NO_VOICE;
    if(bytes>CS_AUDIO_MAILBOX.cache_end-CS_AUDIO_MAILBOX.cache_start)return CS_SFX_TOO_LARGE;
    int found=resident(id);
    if(found>=0){*slot=found;cache[found].age=++age;return CS_SFX_OK;}
    if(refresh()<0)return CS_SFX_PENDING;
    if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;
    uint16_t size=(bytes+1u)&0xfffeu,start=0;
    for(unsigned attempt=0;attempt<=SLOTS;++attempt){
        int empty=-1;
        for(unsigned i=0;i<SLOTS;++i)if(!cache[i].valid){empty=(int)i;break;}
        if(empty>=0 && find_gap(size,&start)){
            cache[empty].start=start;cache[empty].size=size;cache[empty].id=id;
            cache[empty].valid=0;
            upload_begin(id,empty,start,bytes);
            return CS_SFX_PENDING;
        }
        int victim=-1;uint16_t distance=0;
        for(unsigned i=0;i<SLOTS;++i)if(cache[i].valid && !pinned(i)){
            uint16_t d=age-cache[i].age;
            if(victim<0 || d>distance){victim=(int)i;distance=d;}
        }
        if(victim<0)return CS_SFX_PENDING;
        cache[victim].valid=0;++cs_sfx_stats.evictions;
    }
    return CS_SFX_PENDING;
}
uint8_t cs_sfx_prefetch(uint8_t id) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
    int slot;prepare_priority=0;busy_fresh=0;
    cs_sfx_poll();
    uint8_t result=prepare(id,&slot);busy_fresh=0;IRQ_LOCK=saved_lock;return result;
}
void cs_sfx_stop(void) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
#if CS_RESIDENT_AUDIO
    if(r_state){
        r_cancel=1;
        for(unsigned i=0;i<REQUESTS;++i)requests[i].valid=0;
        request_work=0;poll();IRQ_LOCK=saved_lock;return;
    }
#endif
    for(unsigned i=0;i<REQUESTS;++i)requests[i].valid=0;
    request_work=0;
    /* Cancellation can finish a queued KON before issuing KOF. Keep its
     * sample pinned through release, even though the request is discarded. */
    if(play_slot>=0){owner[play_voice]=(uint8_t)play_slot;voice_priority[play_voice]=0;}
    cs_audio_queue_stop_sfx();
    play_slot=-1;busy_fresh=busy_ready=0;
    upload_slot=-1;upload_left=0;
    startup_id=255;startup_ready=startup_need=0;AIO8(39)=0;
    /* Keep ownership until refresh observes ENVX=0. Cached bytes must not
     * become writable merely because the user cancelled a request. */
    cs_sfx_stats.last_status=CS_AUDIO_MAILBOX.error;
    COMPLETION=0;IRQ_LOCK=saved_lock;
}
static uint8_t request(uint8_t id,uint8_t priority) {
    ++cs_sfx_stats.requests;cs_sfx_stats.last_id=id;
    if(!cs_effect_sizes[id])return cs_sfx_stats.last_status=CS_SFX_UNKNOWN;
    if(!SONG_PHASE && !CS_AUDIO_MAILBOX.allowed_mask
#if CS_RESIDENT_AUDIO
       && !r_state
#endif
    )return cs_sfx_stats.last_status=CS_SFX_NO_VOICE;
    /* GBA cancels an effect's previous handle before replaying it. Replace
     * an older queued trigger too, rather than replaying stale dialogue blips
     * long after their characters. A leased play/stream retains its request
     * until ACK retirement; its newest retrigger gets a separate entry. */
    int free=-1;
    for(unsigned i=0;i<REQUESTS;++i) {
        if(!requests[i].valid) {if(free<0)free=(int)i;continue;}
        if(requests[i].id==id && !(play_slot>=0 && play_request==i) &&
           !(startup_id!=255 && startup_request==i)) {
            requests[i].priority=priority;requests[i].age=++age;
            return cs_sfx_stats.last_status=CS_SFX_PENDING;
        }
    }
    if(free>=0){
        requests[free].id=id;requests[free].priority=priority;requests[free].age=++age;requests[free].valid=1;
        if(none_ready && resident(id)>=0)none_ready=0;
        ++request_work;
        return cs_sfx_stats.last_status=CS_SFX_PENDING;
    }
    ++cs_sfx_stats.queue_full;return cs_sfx_stats.last_status=CS_SFX_QUEUE_FULL;
}
uint8_t cs_sfx_request(uint8_t id,uint8_t priority) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
    uint8_t result=request(id,priority);IRQ_LOCK=saved_lock;return result;
}
/* The request to serve next, of all or only of those whose effect is resident:
 * the highest priority, then the oldest. */
static uint8_t loaded(request_entry *request) {
    if(request->valid&NOT_LOADED)return 0;
    if(resident(request->id)>=0)return 1;
    request->valid|=NOT_LOADED;
    return 0;
}
static __attribute__((always_inline)) inline int choose_request(uint8_t ready) {
    int best=-1;
    uint8_t left=request_work,priority=0;
    uint16_t waited=0;
    request_entry *entry=requests;
    for(uint8_t i=0;left && i<REQUESTS;++i,++entry)if(entry->valid){
        uint16_t waits=age-entry->age;
        --left;
        if(best>=0 && (entry->priority<priority || (entry->priority==priority && waits<=waited)))continue;
        if(ready && !loaded(entry))continue;
        best=i;priority=entry->priority;waited=waits;
    }
    return best;
}
static int next_request(void) {return choose_request(0);}
static __attribute__((noinline)) int next_ready(void) {
    int request;
    if(none_ready)return -1;
    request=choose_request(1);
    if(request<0)none_ready=1;
    return request;
}
/* A streamed effect's ring: four slots from cs_sfx_stream_base of the song.
 * Cache entries outside it stay valid and playable while the stream plays. */
static uint8_t overlaps_ring(unsigned slot) {
    uint8_t song=CS_AUDIO_MAILBOX.song_index;
    uint16_t base,end;
    if(song>=CS_AUDIO_SONG_COUNT)return 1;
    base=cs_sfx_stream_base[song];end=base+cs_sfx_stream_bytes[song];
    return cache[slot].start<end && (uint16_t)(cache[slot].start+cache[slot].size)>base;
}
/* The request service() takes next is for an effect already resident. */
static uint8_t next_resident(void) {
    int request;
    if(none_ready)return 0;
    request=next_request();
    if(request<0)return 0;
    if(loaded(&requests[request]))return 1;
    next_ready(); /* sets none_ready when no other one is loaded either */
    return 0;
}
static void queue_cached_play(int slot,int request,int voice) {
    CS_AUDIO_MAILBOX.target=cache[slot].start;CS_AUDIO_MAILBOX.voice_mask=(uint8_t)(1u<<voice);
    CS_AUDIO_MAILBOX.effect_id=requests[request].id;
    play_slot=slot;play_request=(uint8_t)request;play_voice=(uint8_t)voice;
    busy_ready=0;
    cs_audio_queue_play();
    cs_sfx_stats.last_status=CS_SFX_PENDING;
}
/* A streamed (bus) song two or more chunks behind (SPC generation in port 0
 * minus the CPU's, as AsyncMusicUrgent). A new streamed effect then waits:
 * its start (owner 11) and first pieces held the port for several fields
 * while Toroko's theme was just keeping up, and the music missed its
 * deadline (error 15, out/lag-sweep-xt2trace1-lp11e-c-pal, PLAN S0). The
 * effect starts as soon as the music has caught up; nothing is dropped.
 * The effect waits while the music is even one chunk behind: ts37 game.sfc
 * NTSC lost Running Hell (error 15) in 1 of 23 Hell 1 runs, three fields
 * after effect 24's stream started while the music had been behind since
 * the room's first update (out/lag-sweep-bus37-ts37-c-ntsc-rooms). */
static uint8_t music_urgent(void) {
    /* Not AUDIO_MODE&0x80: it reads 1 during Toroko's streamed theme, so
     * this test never fired in lp11g/lp11h (out/lag-sweep-xt2trace*-lp11j). */
    if(!MUSIC_DESC)return 0;
    uint8_t generation=*(volatile uint8_t *)(uint32_t)0x2140;
    return (uint8_t)((generation-MUSIC_GENERATION)&31)!=0;
}
/* The song waits for its next pattern or sample piece. That goes before the
 * next piece of an effect: queued back to back, the pieces kept the port until
 * the song's data was too late and it stopped (error 14 in Onto Grasstown,
 * error 15 in Running Hell). */
static uint8_t song_data_due(void) {
    if(!(AUDIO_MODE&1))return 0;
    return PAGE_WORK || (PAGE_DESC && SONG_POSITION!=PAGE_ORDER) || music_urgent();
}
static void service(void) {
#if CS_RESIDENT_AUDIO
    if(r_cancel)return;
#endif
    if(SONG_PHASE)return;
    if(CS_AUDIO_MAILBOX.error)return;
    if(play_slot>=0)return;
    /* A packet with an outstanding ACK keeps the port lease. Defer voice
     * changes/cancellation to the next packet gap instead of draining it. */
    if(AIO8(0)>=2 && AIO8(0)<=4)return;
#if CS_RESIDENT_AUDIO
    /* Owner16 always contains one packet. Do not replace its initial state
     * or unretired completion while a cached control is waiting to start. */
    if(AIO8(0) && AIO8(1)==16)return;
#endif
    /* Retire an acknowledged music/refill packet before changing its port
     * lease. The next C call can use the gap between complete packets. */
    if(AIO8(0) && (AIO8(1)==3 || AIO8(1)==5 || AIO8(1)==6))return;
    int request=next_request();
    if(upload_slot>=0){
        if(request>=0 && resident(requests[request].id)<0 &&
           requests[request].id!=cache[upload_slot].id && requests[request].priority>upload_priority){
            cs_audio_queue_stop_sfx();upload_slot=-1;upload_left=0;
            return;
        }
        if(AIO8(0))return;
        request=next_ready();
        if(request<0){upload_next();return;}
    }
    if(startup_id!=255){
        if(request>=0 && requests[request].priority>startup_priority){
            cs_audio_queue_stop_sfx();startup_id=255;startup_ready=startup_need=0;return;
        }
        if(startup_ready!=1)return;
        if(music_urgent())return;
        CS_AUDIO_MAILBOX.effect_id=startup_id;cs_audio_queue_stream();
        if(CS_AUDIO_MAILBOX.error){cs_sfx_stats.last_status=CS_AUDIO_MAILBOX.error;return;}
        startup_ready=2;return;
    }
    if(request<0)return;
#if CS_RESIDENT_AUDIO
    if(r_state && !CS_AUDIO_MAILBOX.allowed_mask)return;
#endif
    /* GBA cancels an effect's previous handle before replaying it. When its
     * acknowledged voice still owns this resident slot, restarting that same
     * voice needs neither an ENVX query nor an allocation. A finished voice is
     * equally safe to restart: retain its conservative sample pin until the
     * next real ownership query. Never apply this to streams or other samples.
     * Otherwise repeated dialogue blips require two port round trips, and
     * their throughput depends on how often the renderer happens to poll. */
    if(!AIO8(0) && !streaming){
        int slot=resident(requests[request].id);
        if(slot>=0)for(int v=7;v>=0;--v)
            if(owner[v]==slot && (CS_AUDIO_MAILBOX.allowed_mask&(1u<<v)) &&
               requests[request].priority>=voice_priority[v]){
                queue_cached_play(slot,request,v);return;
            }
    }
    int busy=refresh();if(busy<0 || CS_AUDIO_MAILBOX.error)return;
    if(streaming){
        if(busy&streaming){
            /* Playing a resident effect beside the stream (ts31) took the
             * port from the ring's refills: audio error 12 in ten rooms
             * (out/lag-sweep-full2-ts31-asm-ntsc). Effects wait for the
             * stream as before; those above the ring stay resident. */
            if(requests[request].priority>stream_priority){
                CS_AUDIO_MAILBOX.voice_mask=streaming;cs_audio_queue_stop_voice();
            }
            cs_sfx_stats.last_status=CS_SFX_PENDING;return;
        }
        streaming=0;
    }
    prepare_priority=requests[request].priority;
    int slot=-1;uint8_t result=prepare(requests[request].id,&slot);
    if(slot>=0 || upload_slot>=0)passes=0;
    if(result==CS_SFX_TOO_LARGE && cs_sfx_stream_bytes[CS_AUDIO_MAILBOX.song_index]){
#if CS_RESIDENT_AUDIO
        if(r_state && r_state<=R_SELECT)return; /* Old ring must drain before handoff. */
#endif
        /* A stream owns all four slots. Release every resident reader
         * before invalidating the cache; the SPC retains pins during KOF. */
        if(busy){
            for(unsigned v=0;v<8;++v)if((busy&(1u<<v)) && requests[request].priority<voice_priority[v])return;
            cs_audio_queue_stop_sfx();cs_sfx_stats.last_status=CS_SFX_PENDING;return;
        }
        if(music_urgent()){cs_sfx_stats.last_status=CS_SFX_PENDING;return;}
        /* The ring overwrites only its own four slots. */
        for(unsigned i=0;i<SLOTS;++i)if(cache[i].valid && overlaps_ring(i))cache[i].valid=0;
        resident_changed(cs_sfx_stream_base[CS_AUDIO_MAILBOX.song_index],cs_sfx_stream_bytes[CS_AUDIO_MAILBOX.song_index]);
        startup_begin(requests[request].id,(uint8_t)request);
        cs_sfx_stats.last_status=CS_SFX_PENDING;return;
    }
    cs_sfx_stats.last_id=requests[request].id;cs_sfx_stats.last_status=result;
    if(result==CS_SFX_PENDING){
        /* prepare() has queued a job: the first piece of the upload or a busy
         * query. Stopping a voice now would take its place. The piece was then
         * never sent, yet the effect counted as loaded. */
        if(AIO8(0))return;
        /* Memory pressure may require releasing a lower-priority reader.
         * The SPC keeps it busy until ENVX reaches zero; only then may a
         * later service call evict/reuse its sample bytes. */
        int victim=-1;
        if(upload_slot<0)for(unsigned v=0;v<8;++v)if(owner[v]!=255 && requests[request].priority>voice_priority[v]){
            if(victim<0 || voice_priority[v]<voice_priority[victim])victim=(int)v;
        }
        if(victim>=0){CS_AUDIO_MAILBOX.voice_mask=(uint8_t)(1u<<victim);cs_audio_queue_stop_voice();return;}
        if(upload_slot>=0 || passes>=PASSES)return;
        request=next_ready();
        if(request<0)return;
        ++passes;slot=resident(requests[request].id);result=CS_SFX_OK;
    }
    if(result!=CS_SFX_OK){requests[request].valid=0;--request_work;return;}
    /* Uploading may have outlasted another effect. Re-read ownership now. */
    busy=refresh();if(busy<0 || CS_AUDIO_MAILBOX.error)return;
    int voice=-1;
    uint8_t permanent=CS_AUDIO_MAILBOX.permanent_mask,allowed=CS_AUDIO_MAILBOX.allowed_mask;
    for(int v=7;v>=0;--v)if((permanent&allowed&(1u<<v)) && !(busy&(1u<<v))){voice=v;break;}
    /* At most one music voice is borrowed at a time. Additional effects use
     * genuinely unused voices or replace an existing lower-priority SFX. */
    if(voice<0 && !(busy&(uint8_t)~permanent))
        for(int v=7;v>=0;--v)if((allowed&(1u<<v)) && !(busy&(1u<<v))){voice=v;break;}
    if(voice<0){
        for(unsigned v=0;v<8;++v)if((allowed&(1u<<v)) && (busy&(1u<<v)) && requests[request].priority>=voice_priority[v]){
            if(voice<0 || voice_priority[v]<voice_priority[voice])voice=(int)v;
        }
    }
    if(voice<0){
        cs_sfx_stats.last_status=CS_SFX_PENDING;
        if(upload_left)upload_next();
        return;
    }
    queue_cached_play(slot,request,voice);
}
static __attribute__((noinline)) void schedule_pending(void) {
    busy_fresh=0;service();busy_fresh=0;
}
uint8_t cs_sfx_idle_pending(void) {
    if(request_work || COMPLETION || AIO8(0) || MUSIC_WORK || PAGE_WORK
#if CS_RESIDENT_AUDIO
        || r_state
#endif
        )return 1;
    /* The timer IRQ alone often yields on its first unready ACK; with the
       inventory open nothing else pumped a streamed effect's ring, and the SPC
       ran three quarters ahead (audio error 12, graphics-bugs.md O6). */
    if(fx_ring_due())return 1;
    /* A DSP boundary during VBlank has no visible timer IRQ to create its
       first job. Read the stable output latch; no ACK/token is consumed. */
    if(!(AUDIO_MODE&1) || !MUSIC_DESC)return 0;
    uint8_t generation=*(volatile uint8_t *)(uint32_t)0x2140;
    return (generation&31)!=MUSIC_GENERATION || (generation>>5)!=MUSIC_TRIGGER;
}
void cs_sfx_idle_step(void) {
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
#if CS_RESIDENT_AUDIO
    resident_retire();
#endif
    /* The beam-edge wait may retire cached controls, but must not enter the
     * allocator or the four-slot stream preload. Those remain main work. */
    if(!SONG_PHASE && !CS_AUDIO_MAILBOX.error && startup_id==255 && !startup_need && !streaming){
        uint8_t kind=COMPLETION;
        if(kind==1 || kind==7 || kind==8){
            COMPLETION=0;
            if(kind==1)finish_upload(kind);else finish_control(kind);
        }
        if(!COMPLETION && !AIO8(0) && (upload_slot<0 || upload_left) && play_slot<0 && request_work){
            int request=upload_left?next_ready():next_request();
            if(request<0 && upload_left)upload_next();
            /* A hit guarantees prepare() returns before its eviction/gap
             * loops. All searches here have fixed16-entry/eight-voice bounds. */
            if(request>=0 && CS_AUDIO_MAILBOX.allowed_mask &&
               cs_effect_sizes[requests[request].id]<=CS_AUDIO_MAILBOX.cache_end-CS_AUDIO_MAILBOX.cache_start &&
               resident(requests[request].id)>=0){
                busy_fresh=0;service();busy_fresh=0;
            }
        }
    }
#if CS_RESIDENT_AUDIO
    /* One bounded ownership decision/job, with at most16 cache entries.
     * This performs no allocation or full upload and never waits for ACK.
     * A queued cached SFX above keeps priority over the next music packet. */
    resident_service();busy_fresh=0;
#endif
    IRQ_LOCK=saved_lock;
}
static void cs_sfx_service_pass(void);
static __attribute__((noinline)) void service_frame_pending(void) {
    /* Let requests use an idle port before the bulk scheduler queues more
     * data. Already leased jobs continue to pump normally. */
    uint8_t saved_lock=IRQ_LOCK;IRQ_LOCK=1;
    AIO8(55)=1;busy_fresh=0;
    if(frame_bounded()){
        /* The update's one service pass: retire and decide as always, but
         * give the pump inside poll() a beam deadline (or none of the frame
         * when the beam is already late). */
        uint8_t line,high;
        (void)*(volatile uint8_t *)(uint32_t)0x213f;
        (void)*(volatile uint8_t *)(uint32_t)0x2137;
        line=*(volatile uint8_t *)(uint32_t)0x213d;high=*(volatile uint8_t *)(uint32_t)0x213d;
        IRQ_DEADLINE=(!(high&1) && line<176)?(uint8_t)(line+CHECKPOINT_LINES):1;
        poll();
        IRQ_DEADLINE=0;
        /* Lines 0..175 are the early part of the frame; VBlank and the
         * lines after 255 mean the update is already late. */
        /* A request whose effect is already resident only needs a voice and
         * a play command, not the allocator: never defer it (late updates in
         * busy rooms deferred every effect up to eight updates). While a
         * stream plays the effect waits anyway; then the service pass would
         * only repeat its busy query every late update (ts32: +2% drops).
         * Never deferring cost +1,010 dropped fields over ordinary rooms
         * (ts33 against the water-only ts35): the pass, with its busy query,
         * landed in late updates. A resident effect waits at most
         * RESIDENT_DEFERRALS late updates instead of SERVICE_DEFERRALS. */
        if(request_work && play_slot<0 && upload_slot<0 && ((high&1) || line>=SERVICE_LAST_LINE) &&
           service_deferred<((streaming || !next_resident())?SERVICE_DEFERRALS:RESIDENT_DEFERRALS))++service_deferred;
        else {service_deferred=0;service();}
    } else {
    poll();
    service();
    }
#if CS_RESIDENT_AUDIO
    resident_service();
#endif
    busy_fresh=0;AIO8(55)=0;IRQ_LOCK=saved_lock;
}
void cs_sfx_service(void) {
    cs_sfx_service_pass();
    /* The update's audio pass is done: waits and loads after it pump freely. */
    frame_checkpoints=0;IRQ_BUSY_SLOTS=0;
}
static void cs_sfx_service_pass(void) {
    /* An IRQ-driven idle frame has no C decisions to make. Retain the full
     * polling path for leases, completions, controls, streams and loaders.
     * IRQ completions arriving after these reads remain latched; no state
     * or port edge is consumed by this shortcut. */
    if(*(volatile uint8_t *)(uint32_t)0x027f && !IRQ_LOCK &&
       !COMPLETION && !request_work && !SONG_PHASE && !(SONG_NOTICE&7) &&
       !AIO8(0) && !startup_need && startup_id==255 &&
       upload_slot<0 && play_slot<0 && !streaming && !CS_AUDIO_MAILBOX.error
#if CS_RESIDENT_AUDIO
       && !r_state
#endif
    )return;
    service_frame_pending();
}
#if CS_RESIDENT_AUDIO
#include "resident_loader.inc"
#endif
