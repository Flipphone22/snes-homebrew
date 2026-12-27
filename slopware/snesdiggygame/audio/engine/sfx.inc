/* Project-authored impact, chime and machine sounds. All times
 * are autonomous 256 Hz base ticks. Voices 6/7 never borrow a music slot. */
#define SFX_LOOP_PRIORITY 4
volatile uint8_t sfx_id[2],sfx_next[2],sfx_mode[2],sfx_wait[2],sfx_cooldown[2];
volatile uint8_t sfx_merged,sfx_rejected,sfx_started,sfx_steals;
volatile uint8_t machine_flags,machine_scene,machine_expirations;
volatile uint16_t machine_watchdog;
static uint8_t sfx_busy;
static uint8_t sfx_age[2];
static uint8_t sfx_is_loop(uint8_t id) { return id==8 || id==9; }
static const uint8_t sfx_bits[]={1,2};
static void sfx_volume(uint8_t s) {
    uint8_t gain=sfx_levels[sfx_alpha[s]],base=0x60+s*16;
    dsp(base,gain);dsp(base+1,gain);
}
/* Modes: 0 idle, 1 attack/playing, 2 release, 3 silent reuse delay. */
static void sfx_begin(uint8_t s,uint8_t id,uint8_t pri) {
    uint8_t v=s+6;
    sfx_id[s]=id;sfx_next[s]=255;sfx_mode[s]=1;sfx_alpha[s]=0;
    sfx_cooldown[s]=8;priority[v]=pri;life[v]=sfx_is_loop(id)?0:(8<<sfx_shift[id]);
    sfx_age[s]=0;active[v]=1;
    dsp(v*16+2,(uint8_t)sfx_pitches[id*8]);dsp(v*16+3,sfx_pitches[id*8]>>8);
    dsp(v*16+4,NATIVE_SAMPLE_COUNT+sfx_grain[id]);
    dsp(v*16+5,0);dsp(v*16+7,0x7f);
    sfx_volume(s);dsp(0x5c,0);dsp(0x4c,voice_masks[v]);++note_count;
    sfx_busy|=sfx_bits[s];++sfx_started;
}
static void sfx_machine_reconcile(void) {
    uint8_t wanted=loop_id?loop_id+7:255;
    if(sfx_mode[1]==0 && wanted!=255)sfx_begin(1,wanted,SFX_LOOP_PRIORITY);
    else if(sfx_mode[1]==1 && sfx_is_loop(sfx_id[1]) && sfx_id[1]!=wanted) {
        sfx_mode[1]=2;sfx_next[1]=255;sfx_busy|=2;
    }
}
static void sfx_machine(uint8_t flags) {
    if(machine_scene!=AUDIO_SCENE_WORLD)flags=0;
    machine_flags=flags;loop_id=(flags&2)?2:(flags&1)?1:0;
    machine_watchdog=flags?512:0;sfx_machine_reconcile();
}
static void sfx_stop_all(void) {
    uint8_t s,v;
    machine_flags=0;loop_id=0;machine_watchdog=0;
    for(s=0;s<2;s++) {
        v=s+6;off(v);priority[v]=0;life[v]=0;sfx_id[s]=255;
        sfx_next[s]=255;sfx_alpha[s]=0;sfx_mode[s]=3;sfx_wait[s]=2;sfx_cooldown[s]=0;
    }
    sfx_busy=3;
}
static uint8_t sfx_request(uint8_t id,uint8_t pri) {
    uint8_t s,v;
    for(s=0;s<2;s++) {
        if(sfx_cooldown[s] && ((sfx_mode[s]==1 && sfx_id[s]==id) || sfx_next[s]==id)) {
            if(pri>priority[s+6])priority[s+6]=pri;
            ++sfx_merged;return AUDIO_OK;
        }
    }
    if(sfx_mode[0]==0 || (sfx_mode[0]==3 && sfx_next[0]==255))s=0;
    else if(sfx_mode[1]==0 || (sfx_mode[1]==3 && sfx_next[1]==255))s=1;
    else {
        s=priority[6]<=priority[7]?0:1;
        if(pri<priority[s+6]){++sfx_rejected;return AUDIO_PRIORITY_REJECTED;}
        ++sfx_steals;
    }
    v=s+6;
    if(sfx_mode[s]==0)sfx_begin(s,id,pri);
    else {
        /* Reserve incoming priority while the old voice fades, so a weaker
         * request cannot replace an accepted high-priority pending event. */
        priority[v]=pri;sfx_next[s]=id;sfx_cooldown[s]=8;
        if(sfx_mode[s]!=3)sfx_mode[s]=2;
        sfx_busy|=sfx_bits[s];
    }
    return AUDIO_OK;
}
static void sfx_voice_tick(uint8_t s) {
    uint8_t v=s+6,id,step,target;uint16_t pitch;
    if(sfx_cooldown[s])--sfx_cooldown[s];
    if(sfx_mode[s]==3) {
        if(sfx_wait[s]){--sfx_wait[s];return;}
        if(sfx_next[s]!=255)sfx_begin(s,sfx_next[s],priority[v]);
        else if(s==1 && loop_id)sfx_begin(1,loop_id+7,SFX_LOOP_PRIORITY);
        else {sfx_mode[s]=0;sfx_id[s]=255;sfx_busy&=~sfx_bits[s];}
        return;
    }
    if(sfx_mode[s]==1) {
        if(life[v]){--life[v];if(!life[v])sfx_mode[s]=2;}
        if(sfx_mode[s]==1) {
            id=sfx_id[s];step=(sfx_age[s]>>sfx_shift[id])&7;
            target=sfx_envelopes[id*8+step];
            if(sfx_alpha[s]<target)++sfx_alpha[s];
            else if(sfx_alpha[s]>target)--sfx_alpha[s];
            sfx_volume(s);
            if(!(sfx_age[s]&3)) {
                pitch=sfx_pitches[id*8+step];
                dsp(v*16+2,(uint8_t)pitch);dsp(v*16+3,pitch>>8);
            }
            ++sfx_age[s];
            return;
        }
    }
    if(sfx_alpha[s]){--sfx_alpha[s];sfx_volume(s);}
    if(!sfx_alpha[s]){off(v);sfx_id[s]=255;sfx_mode[s]=3;sfx_wait[s]=2;}
}
static void sfx_advance(void) {
    if(machine_flags) {
        --machine_watchdog;
        if(!machine_watchdog){++machine_expirations;machine_flags=0;loop_id=0;sfx_machine_reconcile();}
    }
    if(sfx_busy&1)sfx_voice_tick(0);
    if(sfx_busy&2)sfx_voice_tick(1);
}
