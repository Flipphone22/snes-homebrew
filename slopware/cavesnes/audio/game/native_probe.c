#include "audio_game.h"
#include "sfx_cache.h"
#include "effect_sizes.h"
typedef struct {
    uint16_t magic,stage,error,service_calls;
    uint16_t before,after;
    uint16_t long_running;
    uint16_t blockers_only;
    uint16_t foreground_lines;
} probe_observation;
#define OBS (*(volatile probe_observation *)(uint32_t)0x7f8000)

static void wait_frame(void) {
    volatile uint8_t *state=(volatile uint8_t *)(uint32_t)0x4212;
    while(*state&0x80){cs_audio_service();cs_sfx_poll();}
    while(!(*state&0x80)){cs_audio_service();cs_sfx_poll();}
}
static uint8_t finish_prefetch(uint8_t id) {
    for(unsigned i=0;i<60000;++i){uint8_t result=cs_sfx_prefetch(id);if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;if(result!=CS_SFX_PENDING)return result;}
    return 0xfa;
}
static uint8_t finish_request(unsigned goal) {
    for(unsigned i=0;i<60000;++i){
        cs_sfx_service();
        if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;
        if(cs_sfx_stats.last_status>CS_SFX_PENDING)return cs_sfx_stats.last_status;
        if(cs_sfx_stats.played==goal)return 0;
    }
    return 0xfb;
}
static uint8_t fresh_busy(void) {
    /* busy() conservatively returns its cached mask while a packet owns the
     * ports. Wait for a packet gap, then sample once; do not wait for ENV=0. */
    for(unsigned i=0;i<60000;++i){
        uint8_t state=*(volatile uint8_t *)(uint32_t)0x02d0;
        if(state<2 || state==5){cs_audio_busy();return CS_AUDIO_MAILBOX.busy_mask;}
        cs_sfx_poll();
        if(CS_AUDIO_MAILBOX.error)return 255;
    }
    return 255;
}
static void wait_game_frame(void) {
    volatile uint8_t *state=(volatile uint8_t *)(uint32_t)0x4212;
    /* Model ~10 ms of foreground work, with the same cooperative checkpoints
     * used by entity iteration. Poll every 16 scanlines (~1 ms on NTSC). */
    for(unsigned line=0;line<OBS.foreground_lines;++line){
        while(*state&0x40){}
        while(!(*state&0x40)){}
        if((line&15)==15)cs_sfx_poll();
    }
    while(*state&0x80)cs_sfx_poll();
    while(!(*state&0x80))cs_sfx_poll();
}
int main(void) {
    OBS.magic=0x6581;OBS.stage=1;OBS.long_running=0;OBS.blockers_only=0;OBS.foreground_lines=0;
    cs_audio_boot();OBS.error=CS_AUDIO_MAILBOX.error;
    if(OBS.error)goto failed;
    if(OBS.blockers_only)goto blocker_tests;
    OBS.stage=2;CS_AUDIO_MAILBOX.song_index=0;cs_audio_song();
    OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    CS_AUDIO_MAILBOX.module_volume=180;cs_audio_volume();
    OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    cs_sfx_reset();
    OBS.error=finish_prefetch(15);if(OBS.error)goto failed;
    OBS.error=finish_prefetch(16);if(OBS.error)goto failed;
    OBS.stage=3;
    cs_sfx_request(15,100);cs_sfx_service();
    OBS.error=finish_request(cs_sfx_stats.played+(cs_sfx_stats.last_status==CS_SFX_PENDING));if(OBS.error)goto failed;
    cs_sfx_request(16,110);cs_sfx_service();
    OBS.error=finish_request(2);if(OBS.error)goto failed;
    OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    if(cs_sfx_stats.played!=2){OBS.error=0xf1;goto failed;}
    for(unsigned i=0;i<90;++i){cs_audio_service();++OBS.service_calls;wait_frame();}
    OBS.stage=4;cs_audio_stop_sfx();
    OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    OBS.stage=5;
    /* The observer runs at endFrame, whereas wait_frame returns at the start
     * of VBlank. Keep this inspection stage across a complete field even
     * when the preceding SDK calls finish inside the current VBlank. */
    wait_frame();
    wait_frame();
    cs_audio_stop_music();
    OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    {
        static const uint8_t songs[]={36,25,31};
        for(unsigned j=0;j<3;++j){
            OBS.stage=6+j;CS_AUDIO_MAILBOX.song_index=songs[j];cs_audio_song();
            OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
            for(unsigned i=0;i<120;++i){cs_audio_service();++OBS.service_calls;wait_frame();}
        }
    }
    OBS.stage=10;CS_AUDIO_MAILBOX.song_index=10;cs_audio_song();cs_sfx_reset();
    OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    if(CS_AUDIO_MAILBOX.permanent_mask){OBS.error=0xf2;goto failed;}
    cs_sfx_request(15,100);cs_sfx_service();
    OBS.error=finish_request(cs_sfx_stats.played+(cs_sfx_stats.last_status==CS_SFX_PENDING));if(OBS.error)goto failed;
    if(cs_sfx_stats.last_status){OBS.error=cs_sfx_stats.last_status;goto failed;}
    for(unsigned i=0;i<180;++i){cs_audio_service();++OBS.service_calls;wait_frame();}
    OBS.stage=11;
    wait_frame();
    OBS.stage=13;
    OBS.after=cs_sfx_stats.played;
    cs_sfx_request(17,120);
    for(unsigned i=0;i<300;++i){
        cs_audio_service();cs_sfx_service();++OBS.service_calls;wait_frame();
        OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
    }
    if(cs_sfx_stats.played!=OBS.after+1 || cs_sfx_stats.last_status){OBS.error=0xf5;goto failed;}
    cs_audio_busy();if(CS_AUDIO_MAILBOX.busy_mask){OBS.error=0xf6;goto failed;}
    /* A completed stream must not strand standalone prefetch in PENDING. */
    OBS.error=finish_prefetch(15);if(OBS.error)goto failed;
    OBS.stage=14;wait_frame();
blocker_tests:
    {
        static const uint8_t blockers[]={17,18,26,31,36};
        for(unsigned j=0;j<5;++j){
            OBS.stage=15;OBS.before=blockers[j];
            CS_AUDIO_MAILBOX.song_index=blockers[j];cs_audio_song();cs_sfx_reset();
            OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
            OBS.after=cs_sfx_stats.played;cs_sfx_request(101,120);
            unsigned expected=1,limit=blockers[j]==31 && OBS.long_running?5000:240;
            unsigned next_effect=1;
            for(unsigned i=0;i<limit;++i){
                if(limit>240 && cs_sfx_stats.played==OBS.after+expected && next_effect<256){
                    cs_audio_busy();
                    if(!CS_AUDIO_MAILBOX.busy_mask){
                        while(next_effect<256 && !cs_effect_sizes[next_effect])++next_effect;
                        if(next_effect<256){cs_sfx_request(next_effect++,120);++expected;}
                    }
                }
                cs_audio_service();cs_sfx_service();++OBS.service_calls;
                OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
                wait_game_frame();
            }
            if(cs_sfx_stats.played!=OBS.after+expected || cs_sfx_stats.last_status){OBS.error=0xf7;goto failed;}
            if(limit>240 && expected!=86){OBS.error=0xf9;goto failed;}
            if(fresh_busy()){OBS.error=0xf8;goto failed;}
        }
    }
    OBS.stage=16;wait_frame();
    for(unsigned song=0;song<CS_AUDIO_SONG_COUNT;++song){
        if(song==CS_AUDIO_SOLO_INDEX)continue;
        OBS.stage=12;OBS.before=song;CS_AUDIO_MAILBOX.song_index=song;cs_audio_song();cs_sfx_reset();
        OBS.error=CS_AUDIO_MAILBOX.error;if(OBS.error)goto failed;
        unsigned capacity=CS_AUDIO_MAILBOX.cache_end-CS_AUDIO_MAILBOX.cache_start;
        uint8_t effect=capacity>=351?15:59;
        unsigned previous=cs_sfx_stats.played;
        cs_sfx_request(effect,100);cs_sfx_service();
        OBS.error=finish_request(previous+1);if(OBS.error)goto failed;
        if(capacity<135 && !cs_sfx_stream_bytes[song]){
            if(cs_sfx_stats.last_status!=CS_SFX_TOO_LARGE){OBS.error=0xf3;goto failed;}
        }else if(cs_sfx_stats.last_status || cs_sfx_stats.played!=previous+1){
            OBS.error=cs_sfx_stats.last_status?cs_sfx_stats.last_status:0xf4;goto failed;
        }
        for(unsigned i=0;i<20;++i){cs_audio_service();++OBS.service_calls;wait_frame();}
    }
    OBS.stage=9;
    for(;;){cs_audio_service();++OBS.service_calls;wait_frame();}
failed:
    OBS.stage=0xee;for(;;){}
}
