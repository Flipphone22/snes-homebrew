/* Depth policy owns slot targets, never the tracker clock or DSP voices.
 * State: 0 direct/manual, 1 one song, 2 adjacent pair, 3 draining, 4 quiet wait.
 * All samples are resident. Context reuse occurs only after every DSP voice is
 * off and an additional 128 Hz step has elapsed. */
volatile uint16_t depth_row,depth_progress,depth_target;
volatile uint8_t depth_pair,depth_single,depth_lower,depth_upper;
volatile uint8_t depth_wanted_pair,depth_wanted_song,depth_generation;
static uint16_t depth_wanted_progress;
static uint8_t depth_dirty,depth_wait;

static void depth_decode(void) {
    uint8_t p;
    uint16_t row=depth_row;
    depth_wanted_pair=255;depth_wanted_song=3;depth_wanted_progress=0;
    for(p=0;p<3;p++) {
        if(row<depth_band_start[p]) {depth_wanted_song=p;return;}
        if(row<depth_band_start[p]+48) {
            depth_wanted_pair=p;depth_wanted_song=p;
            depth_wanted_progress=(row-depth_band_start[p])*16;return;
        }
    }
}
static void depth_drain(void) {
    uint8_t s;
    for(s=0;s<6;s++){slot_target[s]=slot_context[s];slot_goal[s]=0;}
    native_fading=63;depth_state=3;
}
static void depth_request(uint16_t row) {
    uint8_t s,c;
    depth_row=row;depth_dirty=1;depth_running=1;
    if(depth_state)return;
    if(music==2) {
        c=slot_context[0];
        for(s=0;s<6;s++)if(slot_context[s]!=c || slot_target[s]!=c)break;
        if(s==6) {
            depth_single=3-context_song[c];depth_lower=c;depth_state=1;
            depth_pair=255;depth_progress=0;depth_target=0;
            context_enabled[c^1]=0;return;
        }
        depth_drain();return;
    }
    stop_music();music=2;depth_running=1;
    /* The fixture may just have been stopped. Do not reuse its oscillators in
     * this command; let the normal silent-wait path initialize the new song. */
    context_enabled[0]=0;context_enabled[1]=0;
    for(s=0;s<6;s++){slot_gain[s]=0;slot_goal[s]=0;slot_wait[s]=0;}
    native_fading=0;depth_state=4;depth_wait=2;
}
static void depth_retarget(void) {
    uint8_t pair=depth_wanted_pair,c;
    if(depth_state==2) {
        if(pair==depth_pair) {depth_target=depth_wanted_progress;return;}
        if(pair==255 && depth_wanted_song==depth_pair) {depth_target=0;return;}
        if(pair==255 && depth_wanted_song==depth_pair+1) {depth_target=768;return;}
        depth_drain();return;
    }
    if(pair==255 && depth_single==depth_wanted_song)return;
    if(pair==255 && (depth_wanted_song==depth_single+1 || depth_single==depth_wanted_song+1)) {
        pair=depth_wanted_song<depth_single?depth_wanted_song:depth_single;
        depth_wanted_progress=depth_wanted_song<depth_single?0:768;
    }
    if(pair!=255 && (depth_single==pair || depth_single==pair+1)) {
        c=depth_lower;
        depth_pair=pair;depth_state=2;
        if(depth_single==pair) {
            depth_lower=c;depth_upper=c^1;depth_progress=0;
            native_prepare(depth_upper,3-(pair+1));
        } else {
            depth_lower=c^1;depth_upper=c;depth_progress=768;
            native_prepare(depth_lower,3-pair);
        }
        depth_target=depth_wanted_progress;return;
    }
    depth_drain();
}
static __attribute__((always_inline)) inline void depth_slot_goal(uint8_t s,uint8_t c,uint8_t gain) {
    uint8_t wake=!slot_goal[s] && gain;
    slot_target[s]=c;slot_goal[s]=gain;
    if(wake) {
        native_needed_dirty=1;
        if(!slot_gain[s] && slot_context[s]==c) {
            /* A zero-gain part has stopped writing the DSP. Re-enter on a new
             * note, even if a reversal kept this same silent context owner. */
            off(s);native_owner[s]=255;slot_wait[s]=1;
            slot_fresh[s]=slot_source_a[s]!=255;
        }
    } else if(!gain && !slot_gain[s])native_needed_dirty=1;
    native_fading|=voice_masks[s];
}
static __attribute__((noinline)) void depth_tick(void) {
    uint8_t s,c,part,segment;
    uint16_t previous;
    if(depth_dirty){depth_dirty=0;depth_decode();if(depth_state<3)depth_retarget();}
    if(depth_state==3) {
        for(s=0;s<6;s++)if(slot_gain[s])return;
        for(s=0;s<6;s++){off(s);native_owner[s]=255;}
        context_enabled[0]=0;context_enabled[1]=0;native_fading=0;
        depth_state=4;depth_wait=2;return;
    }
    if(depth_state==4) {
        if(--depth_wait)return;
        depth_decode();depth_single=depth_wanted_song;
        native_start_gain(3-depth_single,0);depth_lower=0;depth_state=1;
        depth_pair=255;depth_progress=0;depth_target=0;++depth_generation;
        depth_retarget();return;
    }
    if(depth_state!=2){depth_running=0;return;}
    previous=depth_progress;
    if(previous!=depth_target) {
        if(previous<depth_target) {
            segment=previous>>6;part=(previous&63)+1;++depth_progress;
        } else {
            --depth_progress;segment=depth_progress>>6;part=depth_progress&63;
        }
        segment+=depth_pair*12;
        /* Authored outgoing/incoming legs leave a sparse percussion bridge.
         * A silent gap retains its owner until the next audible leg asks for
         * reuse; the normal fade path still supplies KOFF, delay and fresh note.
         * At most two slots change targets in one 128 Hz step. */
        s=depth_lower_down[segment];
        if(s<6)depth_slot_goal(s,depth_lower,64-part);
        s=depth_upper_up[segment];
        if(s<6)depth_slot_goal(s,depth_upper,part);
        return;
    }
    /* Retire an unused context only beyond the four-row endpoint hysteresis.
     * Fresh-note waits may outlast the ramp; the new context remains running. */
    if((previous==0 && depth_row+4<=depth_band_start[depth_pair]) ||
       (previous==768 && depth_row>=depth_band_start[depth_pair]+52)) {
        c=previous==0?depth_lower:depth_upper;
        for(s=0;s<6;s++)if(slot_context[s]!=c)return;
        context_enabled[c^1]=0;depth_single=previous==0?depth_pair:depth_pair+1;
        depth_lower=c;depth_state=1;depth_pair=255;
    }
    depth_running=0;
}
