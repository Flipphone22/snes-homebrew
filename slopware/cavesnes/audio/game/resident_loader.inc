/* Included in the cache translation unit so the loader and allocator share
 * the same actual readers. No second sample cache or fixed ARAM reserve. */
_Static_assert(__builtin_offsetof(resident_diagnostics,target)==10,"resident observer ABI");

/* A jingle borrows the sound RAM for a few seconds, then the room's song comes
 * back. r_kept is the song that was complete last and r_changed the pages
 * written since, a bit each: when that song returns, only those are sent.
 * Below KEPT_FIRST the driver itself changes the image while it plays. */
#define KEPT_FIRST 0x2100u
#define SONG_DATA 0x1e00u /* above it all belongs to the song */
static uint8_t r_kept=255,r_playing=255;
static uint8_t r_changed[32] __attribute__((section(".mos.far.bss.audio")));
static uint8_t page_changed(uint8_t page) {return r_changed[page>>3]&(1u<<(page&7));}
static void resident_changed(uint16_t target,uint16_t bytes) {
    uint8_t page=target>>8,last=(uint16_t)(target+bytes-1)>>8;
    for(;;page++){r_changed[page>>3]|=1u<<(page&7);if(page==last)return;}
}
/* The sound RAM no longer holds what the records above say. */
static void resident_forget(void) {r_kept=r_playing=255;}
/* How many of the next bytes the returning song still finds in place. */
static uint16_t resident_intact(uint16_t at,uint16_t left) {
    uint16_t n=0;
    if(r_target!=r_kept || at<KEPT_FIRST)return 0;
    while(n<left && !page_changed((uint16_t)(at+n)>>8))n+=256-(uint8_t)(at+n);
    return n<left?n:left;
}
static void resident_begin(uint8_t target) {
    if(target!=r_kept){
        if(r_playing!=255){r_kept=r_playing;memset(r_changed,0,sizeof(r_changed));}
        resident_changed(cs_res_songs[target].end,0xff00u-cs_res_songs[target].end); /* its echo */
    }
    r_playing=255;
}

static void resident_request(uint8_t target) {
    r_requested=target;++cs_resident_stats.requests;
    if(!r_state){r_target=target;r_state=R_PAUSE;r_part=r_offset=r_config=0;}
}
static void resident_retire(void) {
    if(!r_state || !r_pending || COMPLETION!=r_pending)return;
    COMPLETION=0;r_pending=0;
    if(r_state==R_PAUSE){
        r_release_epoch=*(volatile uint16_t *)(uint32_t)0x029a;
        r_release_seen=0;r_release_last=(*(volatile uint8_t *)(uint32_t)0x4212)&128;
    }
    if(r_state==R_DATA){r_offset+=r_advance;cs_resident_stats.bytes+=r_advance;}
    else if(r_state==R_CONFIG)++r_config;
    else ++r_state;
}
static void resident_word(uint16_t target,uint16_t value) {
    CS_AUDIO_MAILBOX.target=target;CS_AUDIO_MAILBOX.effect_size=value;
    r_pending=15;cs_audio_queue_word();
}
static void resident_command(uint8_t command,uint16_t parameter) {
    CS_AUDIO_MAILBOX.effect_id=command;CS_AUDIO_MAILBOX.target=parameter;
    r_pending=17;cs_audio_queue_command();
}
static void resident_data(uint32_t source,uint16_t target,uint16_t bytes) {
    AIO8(2)=(uint8_t)source;AIO8(3)=(uint8_t)(source>>8);AIO8(4)=(uint8_t)(source>>16);
    CS_AUDIO_MAILBOX.target=target;CS_AUDIO_MAILBOX.effect_size=bytes;
    r_pending=16;cs_audio_queue_data();
}
/* A song's echo buffer must start silent. It takes up to 16 KB: as data that
 * was half of what the shortest jingle had to send. The DSP writes the same
 * silence by itself when no voice and no feedback goes into the echo. A new
 * delay counts only from the end of the old one, at most 240 ms later. */
enum {ECHO_FEEDBACK,ECHO_VOICES,ECHO_DELAY,ECHO_START,ECHO_ON,ECHO_OFF,ECHO_CLEAR};
#define ECHO_OLD_DELAY 16 /* fields */
static uint8_t echo_step;
static uint16_t echo_epoch;
static uint8_t resident_writable(uint16_t target,uint16_t bytes);
static uint8_t echo_delay(uint8_t target) {return (0xff00u-cs_res_songs[target].end)>>11;} /* in 16 ms, 2 KB */
static void dsp_write(uint8_t address,uint8_t value) {r_advance=0;resident_word(0xf2,address|((uint16_t)value<<8));}
/* One step of that. Returns 0 when there is none to take now. */
static uint8_t echo_service(void) {
    uint8_t delay=echo_delay(r_target);
    uint16_t fields=AUDIO_EPOCH-echo_epoch,start=cs_res_songs[r_target].end;
    switch(echo_step){
    case ECHO_FEEDBACK:dsp_write(0x0d,0);break;
    case ECHO_VOICES:dsp_write(0x4d,0);break;
    case ECHO_DELAY:dsp_write(0x7d,delay);break;
    case ECHO_START:dsp_write(0x6d,0xff-delay*8);echo_epoch=AUDIO_EPOCH;break;
    case ECHO_ON:
        if(fields<ECHO_OLD_DELAY)return 0;
        /* The DSP now writes over the effects that were loaded there. Without
         * this they counted as loaded again in a later song with less echo,
         * and a voice looped on what the echo had left. */
        if(!resident_writable(start,0xff00u-start))return AIO8(0)!=0;
        dsp_write(0x6c,0);echo_epoch=AUDIO_EPOCH;break;
    case ECHO_OFF:if(fields<delay+3u)return 0;dsp_write(0x6c,0x20);break;
    default:return 0;
    }
    ++echo_step;return 1;
}

static uint8_t resident_writable(uint16_t target,uint16_t bytes) {
    uint16_t end=target+bytes;
    for(unsigned i=0;i<SLOTS;++i)if(cache[i].valid && target<cache[i].start+cache[i].size && cache[i].start<end){
        if(pinned(i)){
            if(refresh()<0)return 0;
            if(pinned(i)){++cs_resident_stats.pin_waits;return 0;}
        }
        cache[i].valid=0;
    }
    return 1;
}
/* Read-only emulator observers validate the complete new music-owned image
 * at this actual game entry, while cached/streamed FX remain active. */
__attribute__((noinline)) void cs_sfx_resident_ready(void) {
    ++cs_resident_stats.starts;
}
static void resident_service(void) {
    if(!r_state || CS_AUDIO_MAILBOX.error || SONG_PHASE || r_pending || AIO8(0) || COMPLETION)return;
    /* A streamed effect's due refill takes the port first (GameService serves
     * it once the port is free). Queuing the next 756-byte packet as soon as
     * the last one completed starved the ring for twelve fields during a
     * resident song load in First Cave (audio error 12, graphics-bugs.md O6). */
    if(fx_ring_due())return;
    if(r_cancel){
        if(r_cancel==1){
            startup_id=255;startup_ready=startup_need=0;AIO8(39)=0;
            upload_slot=play_slot=-1;upload_left=0;CS_AUDIO_MAILBOX.voice_mask=255;
            cs_audio_queue_stop_voice();r_cancel=2;return;
        }
        int busy=refresh();if(busy<0 || busy)return;
        streaming=0;r_cancel=0;busy_ready=0;return;
    }
    if(upload_slot>=0 || play_slot>=0)return;
    if(r_requested==255 && r_target!=255 && r_state>=R_CONFIG && r_state<=R_PLAY){
        if(r_state<=R_SELECT)r_stopping=1;
        else {r_state=r_stopping=0;return;}
    }else if(r_requested!=r_target){r_target=r_requested;r_state=R_PAUSE;r_part=r_offset=r_config=0;r_stopping=0;}
    cs_resident_stats.target=r_target;cs_resident_stats.state=r_state;
    switch(r_state){
    case R_PAUSE:resident_command(27,0);return;
    case R_TIMER:resident_word(0xf1,0x6c06);return; /* timers1/2, RAM high page visible */
    case R_ECHO:resident_word(0xf2,0x206c);return; /* FLG: disable echo writes, retain FX */
    case R_LEFT:resident_word(0xf2,0x002c);return;
    case R_RIGHT:resident_word(0xf2,0x003c);return;
    case R_ECHO_STOP:resident_word(CS_RES_ECHO_STOP,0);return;
    case R_STREAM_OFF:resident_word(CS_RES_MUSIC_ENABLE,0xff00);return;
    case R_RELEASE:
        /* KOF release is at most256 DSP samples. Two observed field epochs
         * guarantee at least one full NTSC/PAL field, exceeding8.2ms even
         * at the tested -2% SPC/DSP clock. No main-thread wait or busy loop. */
        if(*(volatile uint8_t *)(uint32_t)0x027f){
            if((uint16_t)(*(volatile uint16_t *)(uint32_t)0x029a-r_release_epoch)<2)return;
        }else{
            uint8_t edge=(*(volatile uint8_t *)(uint32_t)0x4212)&128;
            if(edge && !r_release_last)++r_release_seen;
            r_release_last=edge;if(r_release_seen<2)return;
        }
        r_state=R_WAIT_RING;return;
    case R_WAIT_RING:
        if(r_target==255){r_state=0;return;}
        if(startup_id!=255 || startup_need || AIO8(39))return;
        if(streaming){int busy=refresh();if(busy<0 || (busy&streaming))return;streaming=0;}
        /* Cached effects continue. During the short config transaction only
         * voices admitted by both the old and new SPC policies are eligible. */
        CS_AUDIO_MAILBOX.allowed_mask&=cs_res_songs[r_target].allowed;
        r_config=0;r_state=R_CONFIG;return;
    case R_CONFIG:
        if(r_config<CS_RES_CONFIG_COUNT){
            resident_word(cs_res_config_addresses[r_config],cs_res_songs[r_target].config[r_config]);return;
        }
        r_state=R_SELECT;return;
    case R_SELECT:
        CS_AUDIO_MAILBOX.song_index=r_target;cs_audio_select_resident_song();
        effects_moved();
        /* All target-admitted voices are temporarily available while music
         * is stopped. The normal free mask is restored before music starts. */
        CS_AUDIO_MAILBOX.permanent_mask=CS_AUDIO_MAILBOX.allowed_mask;
        r_part=r_offset=0;
        resident_begin(r_target);
        /* The waits count fields, which only the timer interrupt does. */
        echo_step=echo_delay(r_target) && *(volatile uint8_t *)(uint32_t)0x027f?ECHO_FEEDBACK:ECHO_CLEAR;
        if(r_stopping){r_state=r_stopping=0;return;}
        r_state=R_DATA;return;
    case R_DATA:{
        const cs_resident_song *song=&cs_res_songs[r_target];
        if(echo_service())return;
        if(r_part>=song->count){if(echo_step==ECHO_CLEAR)r_state=R_READERS;return;}
        const uint8_t *part=(const uint8_t *)(song->plan+(uint32_t)r_part*8);
        uint8_t kind=part[0];
        uint32_t source=(uint32_t)part[1]|((uint32_t)part[2]<<8)|((uint32_t)part[3]<<16);
        uint16_t size=part[4]|((uint16_t)part[5]<<8),target=part[6]|((uint16_t)part[7]<<8);
        if(target==song->end && echo_delay(r_target) && *(volatile uint8_t *)(uint32_t)0x027f)
            size=(uint8_t)-target; /* up to the echo buffer */
        if(r_offset<size)r_offset+=resident_intact(target+r_offset,size-r_offset);
        if(r_offset>=size){++r_part;r_offset=0;return;}
        /* One transport packet (84 BRR blocks) when only cached FX run.
         * A live refill stream keeps short packets for its slot deadlines. */
        uint16_t limit=streaming?72:756;
        uint16_t left=size-r_offset,n=left>limit?limit:left,at=target+r_offset,value;
        if(kind==2){
            if(!resident_writable(target,2))return;
            r_advance=size;if(r_target!=r_kept)resident_changed(target,2);
            resident_word(target,(uint16_t)source);return;
        }
        /* Packets are multiples of nine bytes. What is left over may take the
         * next bytes along, which the next part then writes, or be sent with
         * bytes before it once more. Only else does it go as single words.
         * Below SONG_DATA the driver runs code ($0300) and counts while the
         * song loads: those bytes must never be anything but right. */
        uint8_t over=n%9;
        uint32_t from=source+r_offset;
        if(over && n==left && n<limit-9 && at>=SONG_DATA && r_part+1<song->count && target+size==(part[14]|((uint16_t)part[15]<<8)) &&
           (r_target!=r_kept || at<KEPT_FIRST-756) && /* else the next part may be skipped */
           (kind || ((uint8_t)from&127)+n+9<=128))n+=9-over;
        else if(over && n<9 && r_offset>=(uint8_t)(9-over)){n=9;at-=9-over;from-=9-over;}
        if(n>=9){
            n-=n%9;
            if(!resident_writable(at,n))return;
            r_advance=n<left?n:left;
            if(r_target!=r_kept)resident_changed(at,n);
            resident_data(kind?cs_res_fill_sources[(uint8_t)source]:from,at,n);return;
        }
        uint16_t offset=r_offset;
        r_advance=left>=2?2:1;
        if(left==1){--offset;--at;}
        if(!resident_writable(at,2))return;
        if(r_target!=r_kept)resident_changed(at,2);
        if(kind)value=(uint16_t)((uint8_t)source)*257u;
        else {
#if CS_AUDIO_VIRTUAL_SOURCES
            value=cs_audio_source_byte(source+offset)|((uint16_t)cs_audio_source_byte(source+offset+1)<<8);
#else
            const uint8_t *p=(const uint8_t *)(source+offset);value=p[0]|((uint16_t)p[1]<<8);
#endif
        }
        resident_word(at,value);return;
    }
    case R_READERS:{
        int busy=refresh();if(busy<0 || (busy&(uint8_t)~cs_res_songs[r_target].allowed))return;
        r_state=R_MARKER;return;
    }
    case R_MARKER:
        resident_word(CS_RES_ECHO_MARKER,cs_res_songs[r_target].marker_word);return;
    case R_FLAG:resident_word(CS_RES_FLAG,0xff01);return;
    case R_VOLUME:resident_command(5,(uint16_t)CS_AUDIO_MAILBOX.module_volume<<8);return;
    case R_PLAY:
        cs_sfx_resident_ready();resident_command(3,0);return;
    case R_FINISH:
        cs_audio_finish_resident_song();++cs_resident_stats.completed;r_playing=r_target;r_state=0;return;
    default:CS_AUDIO_MAILBOX.error=32;return;
    }
}
