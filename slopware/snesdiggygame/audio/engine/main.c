/* DEEP CORE standalone SPC engine. DSP access and flat voice state descend
 * from snes-Celeste/spc700/main.c. Diagnostic sequence is not a selected song. */
#include <stdint.h>
#include "../protocol.h"
#include "native_data.h"
#include "sfx_data.h"
#define IO(a) (*(volatile uint8_t *)(a))
/* Explicit ABI wrapper for hardware MUL YA; the installed compiler predates
 * the fork's automatic MUL lowering. Both operands here are bounded to 8 bits. */
uint16_t audio_mul8(uint16_t a,uint16_t b);
uint8_t audio_scale64(uint16_t a,uint16_t b);
uint8_t audio_scale128(uint16_t a,uint16_t b);
static void dsp(uint8_t r, uint8_t v) { IO(0xf2)=r; IO(0xf3)=v; }
extern uint8_t __bss_start, __bss_end, __zp_bss_start, __zp_bss_end;
_Alignas(256) volatile uint16_t directory[(NATIVE_SAMPLE_COUNT+SFX_GRAINS)*2];
/* One 16-sample triangular cycle, BRR filter 0, range 10, loop+end. */
static const uint8_t triangle[]={0xa3,0x02,0x46,0x76,0x42,0x0e,0xca,0x9a,0xce};
volatile uint8_t active[8], priority[8], life[8];
volatile uint8_t tick, consumed, errors, max_elapsed, note_count;
volatile uint16_t pending_ticks,max_pending_ticks;
static uint8_t token, music, phase, sfx_gain, loop_id;
uint8_t music_gain,mute;
volatile uint8_t music_levels[129];
volatile uint8_t slot_left[6],slot_right[6];
volatile uint8_t sfx_alpha[2],sfx_levels[9];
/* Snapshot-only configuration byte. Volatile const retains a real linked byte
 * outside BSS, so the builder can produce solo auditions without recompiling. */
const volatile uint8_t snapshot_mute=0;
const volatile uint8_t snapshot_mode=0; /* 0 host-controlled, 1 fixture, 2+ resident index */
static const uint16_t pitches[]={536,675,803,1071,803,675,602,715};
const uint8_t voice_masks[]={1,2,4,8,16,32,64,128};
extern volatile uint8_t native_left[16],native_right[16],native_owner[6];
extern volatile uint8_t slot_gain[6];
static void native_start(uint8_t song);
static uint8_t native_prepare(uint8_t c,uint8_t song);
static uint8_t native_request_slot(uint8_t s,uint8_t c);
volatile uint8_t depth_state;
static uint8_t depth_running;
static uint8_t reply_latched;
static uint8_t status_query(uint8_t selector,uint8_t index);
static void depth_request(uint16_t row);
static void depth_tick(void);
/* Bus gain changes are infrequent commands. Cache all bounded logical gains
 * once per command so every song tick has the same cost at every bus gain. */
static void set_music_gain(uint8_t gain) {
    uint8_t i,level;
    for(i=0;i<129;i++) {
        level=audio_scale64(gain,i);music_levels[i]=level>127?127:level;
    }
    music_gain=gain;
}
static void set_sfx_gain(uint8_t gain) {
    uint8_t i;
    for(i=0;i<9;i++)sfx_levels[i]=audio_scale64(gain,i*8);
    sfx_gain=gain;
}
static void volume(uint8_t v) {
    uint8_t gain=v<6?music_gain:sfx_levels[sfx_alpha[v-6]];
    if (!active[v] || (v<6 && (mute & voice_masks[v]))) gain=0;
    if(v<6 && music==2) {
        uint8_t owner=native_owner[v],left,right;
        if(owner>=16){slot_left[v]=0;slot_right[v]=0;dsp(v*16,0);dsp(v*16+1,0);return;}
        left=gain?music_levels[native_left[owner]]:0;right=gain?music_levels[native_right[owner]]:0;
        slot_left[v]=left;slot_right[v]=right;
        if(slot_gain[v]!=64) {left=audio_scale64(left,slot_gain[v]);right=audio_scale64(right,slot_gain[v]);}
        dsp(v*16,left);dsp(v*16+1,right);
    } else {dsp(v*16,gain); dsp(v*16+1,gain);}
}
static void off(uint8_t v) {
    if(v<6){slot_left[v]=0;slot_right[v]=0;}
    active[v]=0; dsp(v*16,0); dsp(v*16+1,0);
    dsp(v*16+5,0); dsp(v*16+7,0);
}
static void note(uint8_t v,uint16_t pitch) {
    uint8_t base=v*16;
    active[v]=1; dsp(base+2,(uint8_t)pitch); dsp(base+3,pitch>>8);
    dsp(base+4,0); dsp(base+5,0); dsp(base+7,0x7f);
    volume(v); dsp(0x5c,0); dsp(0x4c,1<<v); ++note_count;
}
#include "sfx.inc"
static void stop_music(void) {
    uint8_t i; music=0; depth_state=0;depth_running=0; for(i=0;i<6;i++) off(i);
}
static uint8_t command(uint8_t op,uint8_t a,uint8_t b) {
    uint8_t i;
    switch(op) {
    case AUDIO_PING: return AUDIO_OK;
    case AUDIO_PLAY_FIXTURE:
        if(a) return AUDIO_BAD_ARGUMENT;
        stop_music(); music=1; phase=0; return AUDIO_OK;
    case AUDIO_PLAY_SONG:
        if(a>3)return AUDIO_BAD_ARGUMENT;
        stop_music();music=2;native_start(3-a);return AUDIO_OK;
    case AUDIO_PREPARE_SONG:
        if(music!=2 || depth_state || a>3 || b>1)return AUDIO_BAD_ARGUMENT;
        return native_prepare(b,3-a);
    case AUDIO_ASSIGN_SLOT:
        if(music!=2 || depth_state || a>5 || b>1)return AUDIO_BAD_ARGUMENT;
        return native_request_slot(a,b);
    case AUDIO_SET_DEPTH: depth_request((uint16_t)a|((uint16_t)b<<8));return AUDIO_OK;
    case AUDIO_QUERY: return status_query(a,b);
    case AUDIO_STOP_MUSIC: stop_music(); return AUDIO_OK;
    case AUDIO_STOP_ALL:
        stop_music(); sfx_stop_all(); return AUDIO_OK;
    case AUDIO_SFX:
        if(a>=SFX_COUNT || a==8 || a==9) return AUDIO_BAD_ARGUMENT;
        return sfx_request(a,b);
    case AUDIO_LOOP:
        if(a>2) return AUDIO_BAD_ARGUMENT;
        sfx_machine(a); return AUDIO_OK;
    case AUDIO_MACHINE_STATE:
        if(a>3)return AUDIO_BAD_ARGUMENT;
        sfx_machine(a);return AUDIO_OK;
    case AUDIO_SET_SCENE:
        if(a>5)return AUDIO_BAD_ARGUMENT;
        machine_scene=a;sfx_machine(0);return AUDIO_OK;
    case AUDIO_MUSIC_GAIN:
        if(a>127) return AUDIO_BAD_ARGUMENT;
        set_music_gain(a); for(i=0;i<6;i++) volume(i); return AUDIO_OK;
    case AUDIO_SFX_GAIN:
        if(a>127) return AUDIO_BAD_ARGUMENT;
        set_sfx_gain(a); volume(6); volume(7); return AUDIO_OK;
    case AUDIO_MUTE: mute=a; for(i=0;i<6;i++) volume(i); return AUDIO_OK;
    default: return AUDIO_BAD_COMMAND;
    }
}
static void service(void) {
    uint8_t next=IO(0xf4),result,op;
    if(next==token) return;
    op=IO(0xf5);
    if(op!=AUDIO_QUERY && reply_latched) {
        reply_latched=0;IO(0xf6)=tick;IO(0xf7)=AUDIO_VERSION;
    }
    result=command(op,IO(0xf6),IO(0xf7));
    if(result) ++errors;
    token=next; ++consumed;
    IO(0xf5)=result; IO(0xf4)=token;
}
#include "native.inc"
#include "depth.inc"
static uint8_t status_query(uint8_t selector,uint8_t index) {
    uint16_t value;
    uint8_t lo,hi;
    switch(selector) {
    case AUDIO_QUERY_MODE:lo=AUDIO_VERSION;hi=music;break;
    case AUDIO_QUERY_DEPTH:value=depth_row;goto word_reply;
    case AUDIO_QUERY_PROGRESS:value=depth_progress;goto word_reply;
    case AUDIO_QUERY_TARGET:value=depth_target;goto word_reply;
    case AUDIO_QUERY_CONTEXT:
        if(index>1)return AUDIO_BAD_ARGUMENT;
        lo=music==2 && context_enabled[index]?3-context_song[index]:255;
        hi=index==native_context?native_order:context_order[index];break;
    case AUDIO_QUERY_SLOT:
        if(index>5)return AUDIO_BAD_ARGUMENT;
        if(music!=2){lo=255;hi=0;break;}
        lo=3-context_song[slot_context[index]];
        if(slot_wait[index])lo|=64;if(slot_fresh[index])lo|=128;
        hi=slot_gain[index];break;
    case AUDIO_QUERY_DEBT:value=max_pending_ticks;goto word_reply;
    case AUDIO_QUERY_ERRORS:lo=errors;hi=max_elapsed;break;
    case AUDIO_QUERY_BANKS:lo=15;hi=music==2?context_enabled[0]|(context_enabled[1]<<1):0;break;
    case AUDIO_QUERY_CLOCK:lo=tick;hi=consumed;break;
    case AUDIO_QUERY_TRANSITION:lo=depth_state;hi=depth_state==2?depth_pair:255;break;
    case AUDIO_QUERY_SFX_VOICE:
        if(index>1)return AUDIO_BAD_ARGUMENT;
        lo=sfx_id[index];hi=sfx_alpha[index]|(sfx_mode[index]<<4);break;
    case AUDIO_QUERY_MACHINE:lo=machine_flags;hi=machine_scene|(loop_id<<4);break;
    case AUDIO_QUERY_SFX_POLICY:lo=sfx_merged;hi=sfx_rejected;break;
    case AUDIO_QUERY_SFX_ACTIVITY:lo=sfx_started;hi=sfx_steals;break;
    case AUDIO_QUERY_WATCHDOG:value=machine_watchdog;goto word_reply;
    case AUDIO_QUERY_MACHINE_EXPIRED:lo=machine_expirations;hi=0;break;
    default:return AUDIO_BAD_ARGUMENT;
    }
    goto byte_reply;
word_reply:
    lo=(uint8_t)value;hi=value>>8;
byte_reply:
    reply_latched=1;IO(0xf6)=lo;IO(0xf7)=hi;return AUDIO_OK;
}
static void advance(void) {
    uint8_t v;
    ++tick;if(!reply_latched)IO(0xf6)=tick;
    if(music==2)native_advance();
    else if(music==1) {
        if((phase&63)==0) {
            /* Six separate music slots, intentionally sparse diagnostic chord. */
            for(v=0;v<6;v++) note(v,pitches[((phase>>6)+v)&7]);
        }
        ++phase;
    }
    sfx_advance();
}
int main(void) {
    uint8_t i,t;
    volatile uint8_t *p;
    /* Boot payload includes BSS, but entry also initializes it for snapshots. */
    for(p=&__bss_start;p<&__bss_end;++p) *p=0;
    for(p=&__zp_bss_start;p<&__zp_bss_end;++p) *p=0;
    IO(0xf1)=0x30; /* disable timers/IPL; clear incoming CPU latches */
    dsp(0x6c,0x20); dsp(0x7d,0); dsp(0x6d,0); dsp(0x0d,0);
    dsp(0x4c,0); dsp(0x5c,255); dsp(0x2d,0); dsp(0x3d,0);
    dsp(0x4d,0); dsp(0x2c,0); dsp(0x3c,0);
    directory[0]=(uint16_t)triangle; directory[1]=(uint16_t)triangle;
    for(i=1;i<NATIVE_SAMPLE_COUNT;i++) {
        directory[i*2]=(uint16_t)native_brr+native_sample_starts[i];
        directory[i*2+1]=(uint16_t)native_brr+native_sample_loops[i];
    }
    for(i=0;i<SFX_GRAINS;i++) {
        directory[(NATIVE_SAMPLE_COUNT+i)*2]=(uint16_t)sfx_brr+sfx_offsets[i];
        directory[(NATIVE_SAMPLE_COUNT+i)*2+1]=(uint16_t)sfx_brr+sfx_offsets[i];
    }
    dsp(0x5d,(uint16_t)directory>>8);
    /* Fixed mix headroom, independent of number of music channels. */
    dsp(0x0c,32); dsp(0x1c,32);
    for(i=0;i<8;i++) off(i);
    set_music_gain(64); set_sfx_gain(64); mute=snapshot_mute;
    sfx_id[0]=255;sfx_id[1]=255;sfx_next[0]=255;sfx_next[1]=255;
    for(p=(volatile uint8_t*)0xf600;p<(volatile uint8_t*)0xf620;++p) *p=0xa5;
    IO(0xfc)=250; IO(0xf1)=4; /* 64000/250 = 256 Hz, no PICO-8 prescaler */
    token=0; IO(0xf4)=0; IO(0xf5)=0; IO(0xf6)=0; IO(0xf7)=AUDIO_VERSION;
    if(snapshot_mode==1)music=1;
    else if(snapshot_mode>=2 && snapshot_mode<NATIVE_SONGS+2) {
        music=2;native_start(snapshot_mode-2);
    }
    for(;;) {
        service(); t=IO(0xff);
        if(t>max_elapsed) max_elapsed=t;
        pending_ticks+=t;
        if(pending_ticks>max_pending_ticks)max_pending_ticks=pending_ticks;
        /* Read the four-bit hardware counter after every base update. Draining
         * a whole batch first can overflow it during two-context bursts. */
        if(pending_ticks) {--pending_ticks;advance();}
    }
}
