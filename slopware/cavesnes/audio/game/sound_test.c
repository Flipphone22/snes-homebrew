/* Interactive, polling-only harness for the same native game audio core. */
#include "audio_game.h"
#include "sfx_cache.h"
#include "effect_sizes.h"
#include "ui_assets.h"
#define REG8(a) (*(volatile uint8_t *)(uint32_t)(a))
#define REG16(a) (*(volatile uint16_t *)(uint32_t)(a))
static uint16_t screen[32*28];
static uint8_t font_tiles[2032];
static uint8_t selected,loaded=CS_AUDIO_SOLO_INDEX,effect=15,last_error,automatic,auto_case;
static uint16_t previous_keys,frames,auto_before;
static const uint8_t cases[]={17,18,26,31,36};

static void dma(const void *source,uint16_t size,uint16_t target) {
    uint32_t address=(uint32_t)source;
    REG8(0x2115)=0x80;REG16(0x2116)=target;
    REG8(0x4300)=1;REG8(0x4301)=0x18;
    REG16(0x4302)=(uint16_t)address;REG8(0x4304)=address>>16;
    REG16(0x4305)=size;REG8(0x420b)=1;
}
static void text(unsigned x,unsigned y,const char *s,unsigned width) {
    for(unsigned i=0;i<width;++i){uint8_t c=*s;if(c)++s;screen[y*32+x+i]=c?c:32;}
}
static void hex(unsigned x,unsigned y,uint16_t value,unsigned digits) {
    for(unsigned i=0;i<digits;++i){unsigned n=value&15;screen[y*32+x+digits-1-i]=n<10?'0'+n:'A'+n-10;value>>=4;}
}
static void remember_error(void) {if(CS_AUDIO_MAILBOX.error)last_error=CS_AUDIO_MAILBOX.error;}
static void load(uint8_t song) {
    CS_AUDIO_MAILBOX.song_index=song;cs_audio_song();remember_error();cs_sfx_reset();
    loaded=song;CS_AUDIO_MAILBOX.module_volume=100;cs_audio_volume();remember_error();
}
static void request(uint8_t id) {cs_sfx_request(id,128);}
static void next_case(void) {
    selected=cases[auto_case];load(selected);auto_before=cs_sfx_stats.played;request(101);
}
static void draw(void) {
    text(2,8,cs_song_names[selected],28);text(2,11,cs_song_names[loaded],28);
    hex(10,13,effect,2);hex(22,13,cs_effect_sizes[effect],4);
    hex(8,15,CS_AUDIO_MAILBOX.cache_end-CS_AUDIO_MAILBOX.cache_start,4);
    hex(22,15,cs_sfx_stream_bytes[loaded]/4,4);
    unsigned free=0;for(uint8_t bits=CS_AUDIO_MAILBOX.permanent_mask;bits;bits>>=1)free+=bits&1;
    hex(8,16,CS_AUDIO_MAILBOX.allowed_mask,2);hex(18,16,free,1);
    hex(25,16,CS_AUDIO_MAILBOX.busy_mask,2);
    hex(7,18,cs_sfx_stats.played,4);hex(23,18,cs_sfx_stats.uploads,4);
    hex(8,19,cs_sfx_stats.evictions,4);hex(24,19,cs_sfx_stats.preemptions,4);
    hex(8,21,last_error,2);hex(23,21,cs_sfx_stats.last_status,2);
    text(2,23,automatic==1?"AUTO TEST RUNNING":automatic==2?"AUTO TEST PASS 5/5":automatic==3?"AUTO TEST FAILED":"AUTO TEST IDLE",28);
}
int main(void) {
    REG8(0x4200)=0;REG8(0x2100)=0x80;REG8(0x420c)=0;
    for(unsigned i=0;i<32*28;++i)screen[i]=32;
    for(unsigned i=0;i<1016;++i){font_tiles[2*i]=cs_ui_font[i];font_tiles[2*i+1]=0;}
    dma(font_tiles,sizeof(font_tiles),0);
    REG8(0x2121)=0;REG8(0x2122)=0;REG8(0x2122)=0;
    REG8(0x2122)=255;REG8(0x2122)=127;
    REG8(0x2105)=0;REG8(0x2107)=0x78;REG8(0x210b)=0;
    REG8(0x210d)=0;REG8(0x210d)=0;REG8(0x210e)=0;REG8(0x210e)=0;
    REG8(0x2133)=0;REG8(0x212c)=1;
    text(2,2,"CAVE STORY SOUND TEST",28);
    text(2,4,"UP/DN SONG  LEFT/RIGHT SFX",28);
    text(2,5,"A LOAD  B PLAY  X STOP FX",28);
    text(2,6,"Y SOLO  L JUMP  R LIGHTNING",28);
    text(2,7,"SELECTED:",28);text(2,10,"LOADED:",28);
    text(2,13,"SFX HEX:",8);text(16,13,"BYTES:",6);
    text(2,15,"CACHE:        HALF: ",28);
    text(2,16,"ALLOW:    FREE:    BUSY:",28);
    text(2,18,"PLAY:",5);text(16,18,"UPLOAD:",7);
    text(2,19,"EVICT:",6);text(16,19,"PREEMPT:",8);
    text(2,21,"ERROR:",6);text(16,21,"STATUS:",7);
    text(2,25,"START: FIVE-SONG STREAM TEST",28);
    cs_audio_boot();remember_error();cs_sfx_reset();CS_AUDIO_MAILBOX.song_index=CS_AUDIO_SOLO_INDEX;cs_audio_busy();remember_error();
    draw();dma(screen,sizeof(screen),0x7800);REG8(0x4200)=1;REG8(0x2100)=15;
    for(;;){
        cs_audio_service();remember_error();cs_sfx_service();remember_error();
        if(automatic==1){
            cs_audio_busy();remember_error();
            if(last_error || cs_sfx_stats.last_status>1)automatic=3;
            else if(cs_sfx_stats.played>auto_before && !CS_AUDIO_MAILBOX.busy_mask){
                if(++auto_case==5)automatic=2;else next_case();
            }
        }
        uint8_t redraw=(frames&7)==0;
        if(redraw){cs_audio_busy();remember_error();draw();}
        while(REG8(0x4212)&0x80)cs_sfx_poll();
        while(!(REG8(0x4212)&0x80))cs_sfx_poll();
        /* A new vblank already starts automatic sampling. A pump pass covers
         * its startup; waiting for another busy edge can miss the short
         * window and unnecessarily delay the UI by a complete frame. */
        cs_sfx_poll();
        while(REG8(0x4212)&1)cs_sfx_poll();
        if(redraw)dma(screen,sizeof(screen),0x7800);
        ++frames;uint16_t keys=REG16(0x4218),edge=keys&~previous_keys;previous_keys=keys;
        if(!edge)continue;
        if(edge&~0x1000u)automatic=0;
        if(edge&0x0800)selected=selected?selected-1:CS_AUDIO_SONG_COUNT-1;
        if(edge&0x0400)selected=selected==CS_AUDIO_SONG_COUNT-1?0:selected+1;
        if(edge&0x0200){do{--effect;}while(!cs_effect_sizes[effect]);}
        if(edge&0x0100){do{++effect;}while(!cs_effect_sizes[effect]);}
        if(edge&0x0080)load(selected);
        if(edge&0x8000)request(effect);
        if(edge&0x0040)cs_sfx_stop();
        if(edge&0x4000){selected=CS_AUDIO_SOLO_INDEX;load(CS_AUDIO_SOLO_INDEX);}
        if(edge&0x0020)request(15);
        if(edge&0x0010)request(101);
        if(edge&0x1000){last_error=0;automatic=1;auto_case=0;next_case();}
    }
}
