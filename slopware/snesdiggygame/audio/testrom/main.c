#include <stdint.h>
#include "../host/audio.h"
#include "font.h"
#define R(a) (*(volatile uint8_t *)(a))
volatile uint16_t frame_count;
/* Separate WRAM automation mailbox, exported through linked symbols. */
volatile uint8_t debug[16];
#include "load.inc"
static uint16_t previous_pad;
static uint8_t selected, selected_song=3, loop_on, slot, muted, test_tick;
static uint8_t scene,effect_priority=10,solo,solo_saved;
static uint8_t test_seen_tick,test_effects,test_completed;
static uint16_t test_start;
static uint16_t simulated_depth;
static uint8_t select_used;
static uint8_t status_page,status_seen,status_cycle,status_valid,status_tick;
static uint8_t status_draw;
static uint8_t status_owner[6],status_gain[6],status_wait[6];
static uint8_t status_state,status_pair,status_banks,status_errors,status_elapsed;
static uint8_t status_song[2],status_order[2];
static uint16_t status_progress,status_target,status_debt,status_row;
static void text(uint8_t x,uint8_t y,const char *s) {
    uint16_t a=0x7800+y*32+x;
    R(0x2115)=0x80;R(0x2116)=(uint8_t)a;R(0x2117)=a>>8;
    while(*s) {R(0x2118)=*s++;R(0x2119)=0;}
}
static void hex(uint8_t x,uint8_t y,uint8_t v) {
    const char *h="0123456789ABCDEF";char s[3];
    s[0]=h[v>>4];s[1]=h[v&15];s[2]=0;text(x,y,s);
}
static void instructions(void) {
    uint8_t i;
    for(i=3;i<=12;i++)text(1,i,"                              ");
    text(1,22,"                              ");text(1,23,"                              ");
    if(debug[9]) {
        text(1,3,"SLOT SONG GAIN WAIT");
        for(i=0;i<6;i++)hex(1,4+i,i);
        text(1,10,"STATE PAIR BANKS  DEBT");
        text(1,12,"ERR");text(10,12,"HWMAX");
        text(1,22,"CTX A:   ORD:   B:   ORD:");
        text(1,23,"PROGRESS      TARGET");
    } else {
        text(1,3,"SELECT: CYCLE FOUR SONGS");
        text(1,4,"SEL+A SOLO  SEL+B PRIORITY");
        text(1,5,"A PLAY   X STOP MUSIC");text(1,6,"Y STOP ALL   B EFFECT");
        text(1,7,"LEFT RIGHT EFFECT SELECT");text(1,8,"L DRILL  SELECT+L JET");
        text(1,9,"UP DOWN SLOT  R MUTE");text(1,10,"START COMMAND SELF TEST");
        text(1,11,"HOLD SELECT: UP DOWN DEPTH");text(1,12,"+LEFT SURFACE +RIGHT DEEP");
        text(1,22,"SELECTED SONG");
        text(1,23,"SELECT+X SCENE (WORLD=00)");
    }
}
static uint8_t status_service(uint16_t frame) {
    static const uint8_t selectors[]={5,5,5,5,5,5,10,8,6,7,9,2,3,1,4,4};
    uint8_t i,lo,hi;uint16_t value;
    if(status_seen!=audio_queries) {
        status_seen=audio_queries;lo=audio_reply_lo;hi=audio_reply_hi;value=lo|((uint16_t)hi<<8);
        i=audio_reply_index;
        switch(audio_reply_selector) {
        case AUDIO_QUERY_SLOT:
            if(i<6){status_owner[i]=lo==255?255:lo&3;status_wait[i]=lo==255?0:lo>>6;status_gain[i]=hi;status_valid|=1<<i;}break;
        case AUDIO_QUERY_CONTEXT:if(i<2){status_song[i]=lo;status_order[i]=hi;}break;
        case AUDIO_QUERY_TRANSITION:status_state=lo;status_pair=hi;break;
        case AUDIO_QUERY_BANKS:status_banks=lo;break;
        case AUDIO_QUERY_ERRORS:status_errors=lo;status_elapsed=hi;break;
        case AUDIO_QUERY_CLOCK:status_tick=lo;break;
        case AUDIO_QUERY_PROGRESS:status_progress=value;break;
        case AUDIO_QUERY_TARGET:status_target=value;break;
        case AUDIO_QUERY_DEPTH:status_row=value;break;
        case AUDIO_QUERY_DEBT:status_debt=value;break;
        }
    }
    if(status_page!=debug[9]) {
        status_page=debug[9];R(0x2100)=0x80;instructions();R(0x2100)=15;
        if(!status_page)audio_enqueue(AUDIO_PING,0,0);
        /* A complete page rebuild can cross VBlank. Resume small updates only
         * at a new frame, discarding any old latched NMI flag on the poll host. */
        (void)R(0x4210);return 1;
    }
    if(!status_page)return 0;
    if(!(frame&3) && audio_ready && !audio_queued) {
        i=status_cycle<6?status_cycle:status_cycle>=14?status_cycle-14:0;
        if(audio_query(selectors[status_cycle],i))status_cycle=(status_cycle+1)&15;
    }
    /* One live hex field per frame leaves room for input and protocol service
     * even in the slower host build. Static labels change only on page switch. */
    i=status_draw;if(++status_draw==33)status_draw=0;
    if(i<18) {
        lo=i/3;hi=i-lo*3;
        if(hi==0)hex(6,4+lo,(status_valid&(1<<lo))?status_owner[lo]:255);
        else if(hi==1)hex(11,4+lo,status_gain[lo]);
        else hex(16,4+lo,status_wait[lo]);
    } else switch(i) {
        case 18:hex(1,11,status_state);break;
        case 19:hex(7,11,status_pair);break;
        case 20:hex(12,11,status_banks);break;
        case 21:hex(18,11,status_debt>>8);break;
        case 22:hex(20,11,(uint8_t)status_debt);break;
        case 23:hex(5,12,status_errors);break;
        case 24:hex(16,12,status_elapsed);break;
        case 25:hex(7,22,status_song[0]);break;
        case 26:hex(14,22,status_order[0]);break;
        case 27:hex(19,22,status_song[1]);break;
        case 28:hex(26,22,status_order[1]);break;
        case 29:hex(10,23,status_progress>>8);break;
        case 30:hex(12,23,(uint8_t)status_progress);break;
        case 31:hex(22,23,status_target>>8);break;
        case 32:hex(24,23,(uint8_t)status_target);break;
    }
    return 0;
}
static void display_init(void) {
    uint16_t i;
    R(0x4200)=0;R(0x2100)=0x80;
    for(i=0x2101;i<=0x2133;i++)R(i)=0;
    R(0x2115)=0x80;R(0x2116)=0;R(0x2117)=0;
    for(i=0;i<sizeof(SNESFONT_bin);i++){R(0x2118)=SNESFONT_bin[i];R(0x2119)=0;}
    R(0x2116)=0;R(0x2117)=0x78;
    for(i=0;i<1024;i++){R(0x2118)=32;R(0x2119)=0;}
    R(0x2121)=0;R(0x2122)=0;R(0x2122)=0;R(0x2122)=255;R(0x2122)=127;
    R(0x2105)=0;R(0x2107)=0x78;R(0x212c)=1;
    R(0x210d)=0;R(0x210d)=0;R(0x210e)=255;R(0x210e)=255;
    text(1,1,"DEEP CORE AUDIO LAB");
    instructions();
    text(1,13,"READY  TICK   ACK   STATUS");
    text(1,16,"SFX    SLOT   MUTE  QUEUE");
    text(1,19,"TEST   TIMEOUT  OVERFLOW");
    text(1,22,"SELECTED SONG");
    text(1,24,"TARGET ROW HEX");
    text(1,25,"PRI:   MACH:   SCENE:");
    text(1,26,"SELECT+R: STATUS / HELP");
    text(1,27,"SELECT+START LOAD:   (0-3)");
}
int main(void) {
    uint16_t frame,pad,press,release;uint8_t i;
    display_init();debug[5]=audio_boot();
    (void)R(0x4210);
#ifdef __VBCC__
    R(0x4200)=1;
#else
    R(0x4200)=0x81;
#endif
    R(0x2100)=15;
    for(;;) {
#ifdef __VBCC__
        while(!(R(0x4210)&0x80)){}frame=++frame_count;
#else
        frame=frame_count;while(frame_count==frame){}frame=frame_count;
#endif
        while(R(0x4212)&1){}
        pad=R(0x4218)|((uint16_t)R(0x4219)<<8);press=pad&~previous_pad;release=previous_pad&~pad;previous_pad=pad;
        if(press&0x2000)select_used=0;
        if(pad&0x2000) {
            if(pad&0x0f00)select_used=1;
            if(press&0x0010){select_used=1;debug[9]^=1;}
            if(press&0x0080) {
                select_used=1;solo^=1;
                if(solo){solo_saved=muted;muted=63^(1<<slot);}else muted=solo_saved;
                audio_enqueue(AUDIO_MUTE,muted,0);
            }
            if(press&0x8000){select_used=1;effect_priority=effect_priority==10?50:effect_priority==50?255:effect_priority==255?1:10;}
            if(press&0x0040){select_used=1;scene=(scene+1)%6;loop_on=0;audio_set_scene(scene);}
            if(press&0x0020){select_used=1;loop_on=scene?0:loop_on^2;audio_machine_state(loop_on);}
            if(press&0x1000){select_used=1;host_load_select((host_load_mode+1)&3);}
            if(!(frame&3)) {
                if((pad&0x0800) && simulated_depth){--simulated_depth;audio_set_depth(simulated_depth);}
                if((pad&0x0400) && simulated_depth<65535){++simulated_depth;audio_set_depth(simulated_depth);}
            }
            if(press&0x0200){simulated_depth=0;audio_set_depth(0);}
            if(press&0x0100){simulated_depth=600;audio_set_depth(600);}
        } else {
            if(select_used==0 && (release&0x2000))selected_song=selected_song==0?3:selected_song-1;
            if(press&0x0100)selected=(selected+1)&7;
            if(press&0x0200)selected=(selected-1)&7;
            if(press&0x0800)slot=(slot+1)%6;
            if(press&0x0400)slot=(slot+5)%6;
            if(solo && (press&0x0c00)){muted=63^(1<<slot);audio_enqueue(AUDIO_MUTE,muted,0);}
            if(press&0x0080)audio_enqueue(AUDIO_PLAY_SONG,selected_song,0);
            if(press&0x8000)audio_enqueue(AUDIO_SFX,selected,effect_priority);
            if(press&0x0040)audio_enqueue(AUDIO_STOP_MUSIC,0,0);
            if(press&0x0020){loop_on=scene?0:loop_on^1;audio_machine_state(loop_on);}
        }
        if(press&0x4000){loop_on=0;audio_enqueue(AUDIO_STOP_ALL,0,0);}
        if(loop_on && frame%30==0)audio_machine_state(loop_on);
        if((press&0x0010) && !(pad&0x2000)){solo=0;muted^=1<<slot;audio_enqueue(AUDIO_MUTE,muted,0);}
        if((press&0x1000) && !(pad&0x2000)) {
            debug[4]=1;test_start=frame;test_tick=R(0x2142);test_seen_tick=0;test_effects=0;
            test_completed=audio_completed;debug[9]=0;
            if(!audio_enqueue(AUDIO_PLAY_FIXTURE,0,0))debug[4]=0xee;
        }
        if(debug[4]==1) {
            /* Remember movement; comparing a wrapping heartbeat only at the
             * final deadline can mistake a complete wrap for a stopped SPC. */
            if(audio_completed!=test_completed && R(0x2143)==AUDIO_VERSION && R(0x2142)!=test_tick)test_seen_tick=1;
            if(!test_effects && (uint16_t)(frame-test_start)>=20) {
                test_effects=1;
                if(!audio_enqueue(AUDIO_SFX,1,10) || !audio_enqueue(AUDIO_SFX,1,10))debug[4]=0xee;
            }
            if(debug[4]==1) {
                if(!audio_ready || (audio_completed!=test_completed && audio_status) ||
                        (uint16_t)(frame-test_start)>180)debug[4]=0xee;
                else if((uint16_t)(frame-test_start)>60 && test_seen_tick && test_effects &&
                        (uint8_t)(audio_completed-test_completed)>=3 && audio_idle())debug[4]=0x55;
            }
        }
        if(debug[0]) {
            if(debug[0]==2)debug[7]=audio_recover();
            else if(debug[0]==3) { for(i=0;i<20;i++)audio_enqueue(AUDIO_PING,0,0); }
            else if(debug[0]==4) { for(i=0;i<20;i++)audio_set_depth(600+i); }
            else debug[7]=audio_enqueue(debug[1],debug[2],debug[3]);
            debug[0]=0;
        }
        /* Debug[8] injects delayed servicing; SPC clock must continue. */
        if(debug[10]!=host_load_mode)host_load_select(debug[10]);
        if(!debug[8] && (uint16_t)(frame-host_last_service_frame)>=host_service_stride) {
            audio_service(frame);host_last_service_frame=frame;++host_service_calls;
        }
        debug[6]=(uint8_t)frame;
        if(status_service(frame))continue;
        switch(frame%18) {
        case 0:hex(1,14,audio_ready);break;
        case 1:hex(8,14,status_page?status_tick:R(0x2142));break;
        case 2:hex(15,14,R(0x2140));break;
        case 3:hex(22,14,audio_status);break;
        case 4:hex(1,17,selected);break;
        case 5:hex(8,17,slot);break;
        case 6:hex(15,17,muted);break;
        case 7:hex(22,17,audio_queued);break;
        case 8:text(1,20,debug[4]==0x55?"PASS":debug[4]==0xee?"FAIL":debug[4]==1?"RUN ":"----");break;
        case 9:hex(10,20,audio_timeouts);break;
        case 10:hex(20,20,audio_overflow);break;
        case 11:hex(17,24,(status_page?status_row:simulated_depth)>>8);break;
        case 12:hex(19,24,(uint8_t)(status_page?status_row:simulated_depth));break;
        case 13:if(!status_page)text(16,22,selected_song==0?"MY STREET":selected_song==1?"7BASEMENT":selected_song==2?"DEVHELL1 ":"DEVHELL2 ");break;
        case 14:hex(5,25,effect_priority);break;
        case 15:hex(12,25,loop_on);break;
        case 16:hex(21,25,scene);break;
        case 17:hex(19,27,host_load_mode);break;
        }
        host_load_run();
    }
}
