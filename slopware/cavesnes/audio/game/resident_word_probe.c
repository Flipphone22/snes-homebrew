/* Transport bring-up for the resident loader; no gameplay is replaced. */
#include "audio_game.h"
#include "sfx_cache.h"
typedef struct {uint16_t magic,stage,error,target,polls,negative[2];} word_observation_type;
volatile word_observation_type word_observation;
#define COMPLETION (*(volatile uint8_t *)(uint32_t)0x027e)
static uint8_t word(uint16_t target,uint16_t value){
    CS_AUDIO_MAILBOX.target=target;CS_AUDIO_MAILBOX.effect_size=value;
    COMPLETION=0;cs_audio_queue_word();
    if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;
    for(uint16_t i=0;i<20000;++i){
        cs_audio_poll();++word_observation.polls;
        if(CS_AUDIO_MAILBOX.error)return CS_AUDIO_MAILBOX.error;
        if(COMPLETION==15){COMPLETION=0;return 0;}
    }
    return 0xe1;
}
int main(void){
    word_observation.magic=0xc71d;word_observation.stage=1;
    cs_audio_boot();cs_sfx_reset();
    if((word_observation.error=CS_AUDIO_MAILBOX.error))goto done;
    word_observation.target=CS_AUDIO_MAILBOX.cache_start+18;
    word_observation.stage=2;
    if((word_observation.error=word(word_observation.target,0xa55a)))goto done;
    word_observation.stage=3;
    if((word_observation.error=word(word_observation.target,0x5aa5)))goto done;
    word_observation.stage=4;
    word_observation.negative[0]=word(0x00f4,0x55aa);
    if(word_observation.negative[0]!=2){word_observation.error=0xe2;goto done;}
    /* Rejections remain sticky. The observer independently requires both
       calls to execute the actual range-rejection branch. */
    word_observation.negative[1]=word(0xffdd,0x55aa);
    if(word_observation.negative[1]!=2)word_observation.error=0xe3;
done:
    word_observation.stage=9;
    for(;;){}
}
