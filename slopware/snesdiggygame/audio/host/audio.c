#include "audio.h"
#include "payload.h"
#ifndef AUDIO_ROM_BANK
#define AUDIO_ROM_BANK 1
#define AUDIO_ROM_OFFSET 0xff80
#endif
#define R(a) (*(volatile uint8_t *)(a))
volatile uint8_t audio_ready, audio_status, audio_timeouts;
volatile uint8_t audio_overflow, audio_completed, audio_queued;
volatile uint8_t audio_coalesced;
volatile uint8_t audio_queries,audio_reply_selector,audio_reply_index;
volatile uint8_t audio_reply_lo,audio_reply_hi;
#ifdef AUDIO_TEST_HOOKS
volatile uint8_t audio_fault_ack;
#endif
static uint8_t ops[AUDIO_QUEUE_SIZE], arg0[AUDIO_QUEUE_SIZE],arg1[AUDIO_QUEUE_SIZE];
static uint8_t head,tail,pending,token,buffer[256];
static uint8_t pending_op,pending_a,pending_b;
static uint16_t sent_frame;
static uint8_t wait_port(uint8_t p,uint8_t value) {
    uint16_t limit=65535;
    do { if(R(0x2140+p)==value) return 1; } while(--limit);
    return 0;
}
/* Explicit bank-aware DMA into low WRAM; split at every LoROM bank edge. */
static void read_rom(AudioRom *src,uint16_t n) {
    uint16_t dest=(uint16_t)buffer,part;
    while(n) {
        part=n;
        if(src->offset>0xff00 && part>(uint16_t)(0-src->offset)) part=0-src->offset;
        R(0x2181)=(uint8_t)dest;R(0x2182)=dest>>8;R(0x2183)=0;
        R(0x4300)=0;R(0x4301)=0x80;R(0x4302)=(uint8_t)src->offset;
        R(0x4303)=src->offset>>8;R(0x4304)=src->bank;
        R(0x4305)=(uint8_t)part;R(0x4306)=part>>8;R(0x420b)=1;
        dest+=part;n-=part;src->offset+=part;
        if(!src->offset) { ++src->bank;src->offset=0x8000; }
    }
}
static uint8_t upload(AudioRom *src,uint16_t dest,uint16_t remaining) {
    uint16_t n,i;uint8_t t;
    while(remaining) {
        n=remaining>256?256:remaining;read_rom(src,n);
        R(0x2142)=(uint8_t)dest;R(0x2143)=dest>>8;
        t=R(0x2140)+0x22;if(!t)t=1;
        R(0x2141)=t;R(0x2140)=t;if(!wait_port(0,t))return 0;
        for(i=0;i<n;i++) {
            R(0x2141)=buffer[i];R(0x2140)=(uint8_t)i;
            if(!wait_port(0,(uint8_t)i))return 0;
        }
        dest+=n;remaining-=n;
    }
    return 1;
}
uint8_t audio_boot(void) {
    AudioRom src;uint8_t t;
    src.bank=AUDIO_ROM_BANK;src.offset=AUDIO_ROM_OFFSET;
    if(!wait_port(0,0xaa)||!wait_port(1,0xbb))return 0;
    if(!upload(&src,0x20,0xd0)||!upload(&src,0x200,SPC_PAYLOAD_SIZE))return 0;
    R(0x2142)=(uint8_t)SPC_ENTRY;R(0x2143)=SPC_ENTRY>>8;R(0x2141)=0;
    t=R(0x2140)+2;if(!t)t=2;R(0x2140)=t;
    if(!wait_port(3,AUDIO_VERSION)||!wait_port(0,0))return 0;
    token=0;audio_ready=1;return 1;
}
uint8_t audio_enqueue(uint8_t op,uint8_t a,uint8_t b) {
    uint8_t last=(tail-1)&(AUDIO_QUEUE_SIZE-1);
    if(!audio_ready)return 0;
    /* Never rewrite an in-flight command or cross an intervening stop/event. */
    if(op==AUDIO_SET_DEPTH && audio_queued && ops[last]==AUDIO_SET_DEPTH) {
        arg0[last]=a;arg1[last]=b;++audio_coalesced;return 1;
    }
    if(audio_queued==AUDIO_QUEUE_SIZE) { ++audio_overflow;return 0; }
    ops[tail]=op;arg0[tail]=a;arg1[tail]=b;
    tail=(tail+1)&(AUDIO_QUEUE_SIZE-1);++audio_queued;return 1;
}
uint8_t audio_set_depth(uint16_t row) {return audio_enqueue(AUDIO_SET_DEPTH,(uint8_t)row,row>>8);}
uint8_t audio_query(uint8_t selector,uint8_t index) {return audio_enqueue(AUDIO_QUERY,selector,index);}
uint8_t audio_idle(void) {return audio_ready && !pending && !audio_queued;}
uint8_t audio_machine_state(uint8_t flags) {return audio_enqueue(AUDIO_MACHINE_STATE,flags,0);}
uint8_t audio_set_scene(uint8_t scene) {return audio_enqueue(AUDIO_SET_SCENE,scene,0);}
static void complete(void) {
    audio_status=R(0x2141);
    if(pending_op==AUDIO_QUERY && audio_status==AUDIO_OK) {
        audio_reply_selector=pending_a;audio_reply_index=pending_b;
        audio_reply_lo=R(0x2142);audio_reply_hi=R(0x2143);++audio_queries;
    }
    ++audio_completed;pending=0;
}
void audio_service(uint16_t frame) {
    if(!audio_ready)return;
    if(pending) {
        uint8_t ack=R(0x2140);
#ifdef AUDIO_TEST_HOOKS
        ack^=audio_fault_ack;
#endif
        if(ack!=token) {
            if((uint16_t)(frame-sent_frame)>=AUDIO_ACK_FRAMES) {
                ++audio_timeouts;audio_ready=0;audio_queued=0;head=tail;
            }
            return;
        }
        complete();
    }
    if(!audio_queued)return;
    ++token;
    pending_op=ops[head];pending_a=arg0[head];pending_b=arg1[head];
    R(0x2142)=arg0[head];R(0x2143)=arg1[head];R(0x2141)=ops[head];
    R(0x2140)=token;head=(head+1)&(AUDIO_QUEUE_SIZE-1);--audio_queued;
    pending=1;sent_frame=frame;
}
uint8_t audio_recover(void) {
    if(R(0x2140)!=token)return 0;
    if(pending_op!=AUDIO_QUERY && R(0x2143)!=AUDIO_VERSION)return 0;
    if(pending)complete();
    pending=0;audio_ready=1;return 1;
}
