/* Supplementary hardware-timing stress; the playable game is tested too. */
#include "audio_game.h"
#include "sfx_cache.h"
#include "echo_probe_tracks.h"
typedef struct {uint16_t magic,stage,error,played,frames;} echo_observation_type;
volatile echo_observation_type echo_observation;
#define PHASE (*(volatile uint8_t *)(uint32_t)0x0298)
static void pump(void){cs_audio_service();cs_sfx_service();cs_sfx_poll();}
static void frame(void){
    volatile uint8_t *beam=(volatile uint8_t *)(uint32_t)0x4212;
    while(*beam&0x80)pump();
    while(!(*beam&0x80))pump();
    ++echo_observation.frames;
}
static uint8_t song(uint8_t id){
    CS_AUDIO_MAILBOX.song_index=id;cs_audio_song();cs_sfx_reset();
    return CS_AUDIO_MAILBOX.error;
}
int main(void){
    echo_observation.magic=0xec40;echo_observation.stage=1;
    cs_audio_boot();cs_sfx_reset();
    if(CS_AUDIO_MAILBOX.error){echo_observation.error=CS_AUDIO_MAILBOX.error;goto done;}
    if((echo_observation.error=song(ECHO_GRAVITY)))goto done;
    for(unsigned i=0;i<20;++i)frame();
    /* Gravity has EDL15. Safety disables echo, but its old delay line must
       still settle while FX and the next music request can be serviced. */
    echo_observation.stage=2;
    if((echo_observation.error=song(ECHO_SAFETY)))goto done;
    cs_sfx_request(ECHO_EFFECT,120);
    for(unsigned i=0;i<60000 && !cs_sfx_stats.played;++i){
        pump();if(CS_AUDIO_MAILBOX.error)break;
    }
    echo_observation.played=cs_sfx_stats.played;
    if(!echo_observation.played){echo_observation.error=0xe1;goto done;}
    echo_observation.stage=3;
    CS_AUDIO_MAILBOX.song_index=ECHO_GRASSTOWN;
    /* Exercise the retained IPL/reset fallback deliberately. Ordinary
       resident transitions no longer reboot the SPC, so cs_sfx_song would
       skip the reset edge this supplementary probe is meant to test. */
    cs_audio_queue_song();cs_sfx_reset();
    for(unsigned i=0;i<600 && PHASE;++i)frame();
    if(PHASE||CS_AUDIO_MAILBOX.error){echo_observation.error=CS_AUDIO_MAILBOX.error?CS_AUDIO_MAILBOX.error:0xe2;goto done;}
    for(unsigned i=0;i<20;++i)frame();
done:
    echo_observation.stage=9;
    for(;;)frame();
}
