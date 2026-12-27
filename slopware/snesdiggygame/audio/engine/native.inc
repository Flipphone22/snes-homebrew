/* Resident XM-derived sequencer. Deliberately flat arrays for custom SPC backend.
 * Volumes, period slides and instrument automation advance at each song tick.
 * No XM parsing, dynamic allocation or host-frame dependence on SPC. */
#define NATIVE_WORD(name,index) ((uint16_t)name##_lo[index] | ((uint16_t)name##_hi[index]<<8))
/* Narrow byte indexes avoid generic 16-bit pointer arithmetic on this backend.
 * SPC700 words are little-endian; all channel arrays contain sixteen words. */
#define NATIVE_GET(name,index) ((uint16_t)((volatile uint8_t *)(name))[(uint8_t)((index)*2)] | ((uint16_t)((volatile uint8_t *)(name))[(uint8_t)((index)*2+1)]<<8))
#define NATIVE_SET(name,index,value) do { \
    uint16_t native_word_value=(value); \
    ((volatile uint8_t *)(name))[(uint8_t)((index)*2)]=(uint8_t)native_word_value; \
    ((volatile uint8_t *)(name))[(uint8_t)((index)*2+1)]=native_word_value>>8; \
} while(0)
volatile uint8_t native_song,native_order,native_row,native_subtick,native_loops;
volatile uint16_t native_ticks;
volatile uint8_t native_trace_token;
volatile uint8_t native_busy;
volatile uint8_t native_stage;
volatile uint8_t native_inst[16],native_vol[16],native_pan[16],native_released[16];
volatile uint8_t native_fx[16],native_param[16],native_up[16],native_down[16];
volatile uint8_t native_porta[16],native_manual_vib_speed[16];
volatile uint8_t native_keyons[6];
volatile uint8_t native_owner[6],native_triggers[16];
uint8_t native_pending[16];
uint8_t native_dsp_inst[6];
volatile uint16_t native_target[16];
static uint8_t native_delay_note[16],native_delay_inst[16],native_delay_vol[16];
volatile uint16_t native_period[16],native_env_tick[16],native_fade[16];
volatile uint8_t native_vib_pos[16],native_vib_done[16];
volatile uint16_t native_vib_amp[16];
volatile uint8_t native_left[16],native_right[16];
volatile uint16_t native_output_pitch[16];
volatile uint16_t native_render_period[16];
volatile uint8_t native_global_volume;
static uint8_t native_global_slide[16],native_manual_depth[16],native_manual_pos[16];
int16_t native_manual_offset[16];
static uint8_t native_loop_row[16],native_loop_count[16];
uint8_t native_jump,native_jump_row;
static uint16_t native_loop_cursor[16];
uint16_t native_jump_cursor,native_cursor,native_rows;
volatile uint8_t native_context,native_base,native_switch_busy,native_fade_busy;
volatile uint8_t context_enabled[2],context_song[2],context_bpm[2];
volatile uint8_t context_order[2],context_row[2],context_subtick[2],context_loops[2];
volatile uint8_t context_global_volume[2],context_jump[2],context_jump_row[2];
volatile uint16_t context_ticks[2],context_cursor[2],context_rows[2],context_jump_cursor[2],context_clock[2];
volatile uint8_t slot_context[6],slot_target[6],slot_gain[6],slot_goal[6],slot_wait[6],slot_fresh[6];
volatile uint8_t native_needed[16],native_fresh[16],native_fading;
uint8_t native_needed_dirty;
uint8_t slot_source_a[6],slot_source_b[6];
static uint8_t context_fresh_dirty[2];
static uint8_t fade_phase;
extern void native_save(void);
extern void native_select(uint8_t c);
static void native_recompute_needed(void) {
    uint8_t v,s,c,index,a,b;
    for(v=0;v<16;v++)native_needed[v]=0;
    for(s=0;s<6;s++) {
        c=slot_context[s];index=context_song[c]*6+s;
        a=native_slot_a[index];b=native_slot_b[index];
        if(a!=255)a+=c*8;
        if(b!=255)b+=c*8;
        slot_source_a[s]=a;slot_source_b[s]=b;
        if(slot_gain[s] || slot_goal[s]) {
            if(a!=255)native_needed[a]=1;
            if(b!=255)native_needed[b]=1;
        } else {
            if(active[s])off(s);
            native_owner[s]=255;
        }
    }
    native_needed_dirty=0;
}
static void native_position(void) {
    uint8_t p=native_orders[native_order_offsets[native_song]+native_order]+native_pattern_bases[native_song];
    native_cursor=(uint16_t)native_events+NATIVE_WORD(native_pattern_offsets,p);native_rows=NATIVE_WORD(native_pattern_rows,p);
}
static void native_initialize(uint8_t song) {
    uint8_t v,end=native_base+8;
    native_song=song;native_order=0;native_row=0;native_subtick=0;native_loops=0;native_ticks=0;
    context_song[native_context]=song;context_bpm[native_context]=native_bpms[song];
    NATIVE_SET(context_clock,native_context,640-native_bpms[song]);native_position();
    native_global_volume=64;native_jump=0;
    context_fresh_dirty[native_context]=0;
    for(v=native_base;v!=end;v++) {
        native_inst[v]=0;native_vol[v]=0;native_left[v]=0;native_right[v]=0;
        NATIVE_SET(native_period,v,4608);native_pan[v]=128;native_fx[v]=0;native_param[v]=0;
        NATIVE_SET(native_render_period,v,65535);
        native_up[v]=0;native_down[v]=0;native_released[v]=0;
        native_porta[v]=0;NATIVE_SET(native_target,v,4608);native_manual_vib_speed[v]=0;
        native_triggers[v]=0;native_pending[v]=0;native_fresh[v]=0;native_global_slide[v]=0;
        native_manual_depth[v]=0;native_manual_pos[v]=0;NATIVE_SET(native_manual_offset,v,0);
        native_loop_row[v]=0;native_loop_count[v]=0;native_loop_cursor[v]=native_cursor;
    }
}
static void native_start_gain(uint8_t song,uint8_t gain) {
    uint8_t v;
    native_context=0;native_base=0;context_enabled[0]=1;context_enabled[1]=0;
    native_initialize(song);native_save();native_fading=gain==64?0:63;fade_phase=0;
    for(v=0;v<6;v++) {
        native_owner[v]=255;native_keyons[v]=0;native_dsp_inst[v]=0;
        slot_context[v]=0;slot_target[v]=0;slot_gain[v]=gain;slot_goal[v]=64;
        slot_wait[v]=gain?0:2;slot_fresh[v]=gain?0:1;
    }
    native_recompute_needed();
    if(!gain)for(v=0;v<6;v++)if(slot_source_a[v]==255)slot_fresh[v]=0;
}
static void native_start(uint8_t song) {native_start_gain(song,64);}
static uint8_t native_prepare(uint8_t c,uint8_t song) {
    uint8_t s;
    for(s=0;s<6;s++)if(slot_context[s]==c)return AUDIO_BAD_ARGUMENT;
    native_select(c);native_initialize(song);native_save();context_enabled[c]=1;
    return AUDIO_OK;
}
static uint8_t native_request_slot(uint8_t s,uint8_t c) {
    if(!context_enabled[c])return AUDIO_BAD_ARGUMENT;
    slot_target[s]=c;native_fading|=voice_masks[s];return AUDIO_OK;
}
static void native_instrument(uint8_t v,uint8_t inst) {
    native_inst[v]=inst;native_vol[v]=native_sample_vol[inst];native_pan[v]=native_sample_pan[inst];
    NATIVE_SET(native_env_tick,v,0);native_released[v]=0;NATIVE_SET(native_fade,v,32768);
    if(native_vib_depth[inst]) {
        native_vib_pos[v]=0;native_vib_done[v]=NATIVE_WORD(native_vib_sweep,inst)==0;
        NATIVE_SET(native_vib_amp,v,native_vib_done[v]?(uint16_t)native_vib_depth[inst]<<8:0);
    }
    native_manual_pos[v]=0;NATIVE_SET(native_manual_offset,v,0);
}
static void native_trigger(uint8_t v,uint8_t n,uint8_t inst,uint8_t vol,uint8_t fx) {
    uint16_t target;
    /* Instrument-only and portamento cells retrigger the currently sounding
     * instrument's automation; FT2 does not replace its sample in these cells.
     * Every note-on in the selected scores explicitly supplies its instrument. */
    if(inst) {
        if(!n || fx==3)inst=native_inst[v];
        if(inst)native_instrument(v,inst);
    }
    /* Keep the zero-note test before the volatile instrument load. The installed
     * backend can otherwise test stale NZ flags after preserving n with POP A
     * (SPC700 POP A does not set NZ), retriggering effect-only rows as note zero. */
    if(n) {
        inst=native_inst[v];
        if(n==97) {
            native_released[v]=1;
            if(!(native_env_flags[inst]&1))native_vol[v]=0;
        } else if(inst) {
            target=7680-(uint16_t)(n-1)*64-NATIVE_WORD(native_sample_tune,inst);
            if(fx==3)NATIVE_SET(native_target,v,target);
            else {NATIVE_SET(native_period,v,target);native_pending[v]=1;native_fresh[v]=1;context_fresh_dirty[native_context]=1;++native_triggers[v];}
        }
    }
    if(vol>=0x10 && vol<=0x50)native_vol[v]=vol-0x10;
    if((vol&0xf0)==0xa0)native_manual_vib_speed[v]=(vol&15)<<2;
}
static __attribute__((noinline)) void native_row_events(void) {
    uint8_t count,tag,v,n,inst,vol,fx,param,end=native_base+8;
    uint16_t row_start=native_cursor;
    for(v=native_base;v!=end;v++){native_fx[v]=0;native_param[v]=0;}
    /* Cache an absolute event pointer; each byte read need not add the bank
     * base again. Context and E6 loop cursors use the same address form. */
    count=*(const uint8_t *)native_cursor++;
    while(count--) {
        tag=*(const uint8_t *)native_cursor++;v=tag&7;
        n=(tag&8)?*(const uint8_t *)native_cursor++:0;
        inst=(tag&16)?*(const uint8_t *)native_cursor++:0;
        vol=(tag&32)?*(const uint8_t *)native_cursor++:0;
        fx=(tag&64)?*(const uint8_t *)native_cursor++:0;
        param=(tag&128)?*(const uint8_t *)native_cursor++:0;
        if(v>=native_channels[native_song]) {++errors;continue;}
        v+=native_base;
        if(inst)inst+=native_instrument_bases[native_song];
        if(fx==14 && (param&0xf0)==0xd0 && (param&15)) {
            native_delay_note[v]=n;native_delay_inst[v]=inst;native_delay_vol[v]=vol;
        } else native_trigger(v,n,inst,vol,fx);
        if(fx==8)native_pan[v]=param;
        native_fx[v]=fx;
        if(fx==1){if(param)native_up[v]=param;param=native_up[v];}
        if(fx==2){if(param)native_down[v]=param;param=native_down[v];}
        if(fx==3){if(param)native_porta[v]=param;param=native_porta[v];}
        if(fx==17){if(param)native_global_slide[v]=param;param=native_global_slide[v];}
        if(fx==14 && (param&0xf0)==0x60) {
            n=param&15;
            if(!n){native_loop_row[v]=native_row;native_loop_cursor[v]=row_start;}
            else {
                if(!native_loop_count[v])native_loop_count[v]=n;
                else --native_loop_count[v];
                if(native_loop_count[v]) {
                    native_jump=1;native_jump_row=native_loop_row[v];native_jump_cursor=native_loop_cursor[v];
                }
            }
        }
        native_param[v]=param;
    }
    for(v=native_base;v!=end;v++)if(native_fx[v]!=4){NATIVE_SET(native_manual_offset,v,0);}
}
static __attribute__((noinline)) void native_effects(uint8_t v) {
    uint8_t fx=native_fx[v],param=native_param[v],sub=native_subtick,pos;
    uint16_t delta,period,age;
    /* FT2 applies global volume in source-channel order, before updating that
     * channel's automation. Earlier channels observe Hxx on the following tick. */
    if(!sub && fx==16)native_global_volume=param>64?64:param;
    if(sub && fx==17) {
        delta=param>>4;
        if(delta)native_global_volume=native_global_volume+delta>64?64:native_global_volume+delta;
        else {delta=param&15;native_global_volume=native_global_volume>delta?native_global_volume-delta:0;}
    }
    if(fx==14 && (param&0xf0)==0xd0 && sub==(param&15) && sub)
        native_trigger(v,native_delay_note[v],native_delay_inst[v],native_delay_vol[v],0);
    if(sub && fx>=1 && fx<=3) {
        period=NATIVE_GET(native_period,v);
        delta=(uint16_t)param<<2;
        if(fx==1)period=period>delta?period-delta:1;
        if(fx==2)period=period+delta>7679?7679:period+delta;
        if(fx==3) {
            age=NATIVE_GET(native_target,v);
            if(period<age)period=age-period>delta?period+delta:age;
            else if(period>age)period=period-age>delta?period-delta:age;
        }
        NATIVE_SET(native_period,v,period);
    }
    if(sub && fx==4) {
            pos=param;
            if(pos&15)native_manual_depth[v]=pos&15;
            if(pos&0xf0)native_manual_vib_speed[v]=(pos&0xf0)>>2;
            pos=native_manual_pos[v];
            delta=audio_mul8(native_manual_sine[(pos>>2)&31],native_manual_depth[v])>>5;
            NATIVE_SET(native_manual_offset,v,(pos&128)?-(int16_t)delta:delta);
            native_manual_pos[v]=pos+native_manual_vib_speed[v];
    }
}
/* Assembly hot loop has the same FT2 age/sustain/loop/fade semantics as the
 * reference trace, without generic pointer arithmetic on the SPC700. */
extern uint8_t native_envelope(uint8_t v,uint8_t inst,uint8_t render);
extern int16_t native_vibrato(uint8_t v,uint8_t inst,uint8_t render);
extern void native_mix(uint8_t v,uint8_t envelope);
extern uint16_t native_pitch(uint16_t period);
extern void native_silent(uint8_t v,uint8_t inst);
extern void native_channel(uint8_t v,uint8_t inst);
extern void native_output(uint8_t slot,uint8_t voice,uint8_t key);
extern void native_render_all(void);
static __attribute__((noinline)) void native_tick(void) {
    uint8_t v,inst,end=native_base+8;
    native_busy=1;
    if(context_fresh_dirty[native_context]) {
        for(v=native_base;v!=end;v++)native_fresh[v]=0;
        context_fresh_dirty[native_context]=0;
    }
    if(!native_subtick)native_row_events();
    end=native_base+native_channels[native_song];
    for(v=native_base;v!=end;v++) {
        if(native_fx[v])native_effects(v);
        inst=native_inst[v];
        if(inst) {
            if(native_needed[v])native_channel(v,inst);
            else native_silent(v,inst);
        }
    }
    native_render_all();
    ++native_ticks;
    native_stage=0;
    __asm__ volatile("" ::: "memory");
    native_busy=0;
    ++native_trace_token; /* atomic completion marker for emulator trace capture */
    if(++native_subtick==native_speeds[native_song]) {
        native_subtick=0;
        if(native_jump) {native_jump=0;native_row=native_jump_row;native_cursor=native_jump_cursor;}
        else if(++native_row==native_rows) {
            native_row=0;
            if(++native_order==native_order_counts[native_song]) {
                native_order=native_restarts[native_song];++native_loops;
                if(native_restart_gain[native_song])native_global_volume=native_restart_gain[native_song];
            }
            native_position();
        }
    }
}

extern void native_fade_volume(uint8_t slot);
extern void native_drain_tick(void);
extern void native_fade_tick(void);
/* Ownership changes and fresh-note waits use the general path. The common
 * settled-owner ramp is dispatched in output.s without C loop bookkeeping. */
void native_fade_slow(void) {
    uint8_t s,goal,again=0,mask=native_fading,bit;
    if(!native_fading)return;
    /* native_fade_tick has already opened the profiling interval. */
    for(s=0;s<6;s++) {
        bit=voice_masks[s];if(!(mask&bit))continue;
        goal=slot_target[s]==slot_context[s]?slot_goal[s]:0;
        if(slot_wait[s]) {--slot_wait[s];again|=bit;continue;}
        if(slot_fresh[s])goal=0;
        if(slot_gain[s]!=goal) {
            if(slot_gain[s]<goal)++slot_gain[s];else --slot_gain[s];
            if(!slot_gain[s])native_needed_dirty=1;
            native_fade_volume(s);
            if(slot_gain[s]!=goal)again|=bit;
        }
        if(!slot_gain[s] && slot_target[s]!=slot_context[s]) {
            off(s);native_owner[s]=255;slot_wait[s]=1;
            slot_context[s]=slot_target[s];native_recompute_needed();again|=bit;
            slot_fresh[s]=slot_source_a[s]!=255;
        }
    }
    native_fading=again;native_fade_busy=0;
}
static __attribute__((always_inline)) inline void native_poll(uint8_t c) {
    uint16_t clock=NATIVE_GET(context_clock,c)+context_bpm[c];
    if(clock>=640) {
        clock-=640;NATIVE_SET(context_clock,c,clock);
        native_select(c);native_tick();
    } else NATIVE_SET(context_clock,c,clock);
}
static void native_advance(void) {
    if(native_needed_dirty)native_recompute_needed();
    if(context_enabled[0])native_poll(0);
    if(context_enabled[1])native_poll(1);
    if((native_fading || depth_running) && !(++fade_phase&1)) {
        if(depth_running)depth_tick();
        if(native_fading) {
            if(depth_state==3)native_drain_tick();
            else native_fade_tick();
        }
    }
}
