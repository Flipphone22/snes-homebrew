/* Test-only driver around unmodified BSD FT2 automation. Never linked into SPC. */
#include <string.h>
#include "reference/ft2_automation.c"
static instr_t instruments[16];
#define channels channel
static uint8_t effect[8],parameter[8];
static uint8_t delayed_note[8],delayed_inst[8],delayed_vol[8],keyons[8];
static uint8_t playing_inst[8];
__declspec(dllexport) void ref_reset(void) {
    memset(instruments,0,sizeof(instruments));memset(channels,0,sizeof(channels));
    memset(effect,0,sizeof(effect));memset(parameter,0,sizeof(parameter));
    memset(keyons,0,sizeof(keyons));
    memset(playing_inst,0,sizeof(playing_inst));
    memset(&song,0,sizeof(song));song.globalVolume=64;song.numChannels=8;
}
__declspec(dllexport) void ref_position(int row) {song.row=row;}
__declspec(dllexport) void ref_global(int volume) {song.globalVolume=volume;}
__declspec(dllexport) int ref_jump(void) {
    int result=song.pBreakFlag?song.pBreakPos:-1;song.pBreakFlag=false;return result;
}
__declspec(dllexport) void ref_instrument(int id,const int *m,const int *points) {
    instr_t *i=&instruments[id];
    i->volEnvFlags=m[0];i->volEnvLength=m[1];i->volEnvSustain=m[2];i->volEnvLoopStart=m[3];i->volEnvLoopEnd=m[4];
    i->panEnvFlags=m[5];i->panEnvLength=m[6];i->panEnvSustain=m[7];i->panEnvLoopStart=m[8];i->panEnvLoopEnd=m[9];
    i->autoVibType=m[10];i->autoVibSweep=m[11];i->autoVibDepth=m[12];i->autoVibRate=m[13];i->fadeout=m[14];
    i->smp[0].volume=m[15];i->smp[0].panning=m[16];i->smp[0].relativeNote=m[17];i->smp[0].finetune=m[18];
    for(int n=0;n<24;n++){i->volEnvPoints[n/2][n%2]=points[n];i->panEnvPoints[n/2][n%2]=points[n+24];}
}
static void apply_note(int v,int note,int inst,int vol,int fx) {
    channel_t *c=&channels[v];
    if(inst)c->instrNum=inst;
    if(note && note!=97 && fx!=3) {c->instrPtr=&instruments[c->instrNum];playing_inst[v]=c->instrNum;}
    if(!c->instrPtr)return;
    sample_t *s=&c->instrPtr->smp[0];
    if(note==97)keyOff(c);
    else if(note) {
        uint16_t period=7680-(note-1+s->relativeNote)*64-(s->finetune>>3)*4;
        if(fx==3) {
            c->portamentoTargetPeriod=period;
            c->portamentoDirection=period==c->realPeriod?0:period>c->realPeriod?1:2;
        } else {c->realPeriod=period;c->outPeriod=period;keyons[v]++;}
    }
    if(inst) {
        c->outVol=s->volume;c->realVol=s->volume;c->outPan=s->panning;
        if(note!=97)triggerInstrument(c);
    }
    if(vol>=0x10 && vol<=0x50)c->outVol=c->realVol=vol-0x10;
    if((vol&0xf0)==0xa0)c->vibratoSpeed=(vol&15)*4;
}
__declspec(dllexport) void ref_row(int v,int note,int inst,int vol,int fx,int param) {
    channel_t *c=&channels[v];
    if(effect[v]==4 && fx!=4)c->outPeriod=c->realPeriod;
    effect[v]=fx;parameter[v]=param;
    if(fx==14 && (param&0xf0)==0xd0 && (param&15)) {
        delayed_note[v]=note;delayed_inst[v]=inst;delayed_vol[v]=vol;
    } else apply_note(v,note,inst,vol,fx);
    if(fx==8)c->outPan=param;
    if(fx==3 && param)c->portamentoSpeed=param*4;
    if(fx==14 && (param&0xf0)==0x60)patternLoop(c,param&15);
}
__declspec(dllexport) void ref_step(int subtick) {
    for(int v=0;v<8;v++) {
        channel_t *c=&channels[v];
        if(!subtick && effect[v]==16)setGlobalVolume(c,parameter[v]);
        if(subtick && effect[v]==17)globalVolSlide(c,parameter[v]);
        if(effect[v]==14 && (parameter[v]&0xf0)==0xd0 && subtick==(parameter[v]&15) && subtick)
            apply_note(v,delayed_note[v],delayed_inst[v],delayed_vol[v],0);
        if(!c->instrPtr)continue;
        if(subtick) {
            if(effect[v]==1)pitchSlideUp(c,parameter[v]);
            if(effect[v]==2)pitchSlideDown(c,parameter[v]);
            if(effect[v]==3)portamento(c,parameter[v]);
            if(effect[v]==4)vibrato(c,parameter[v]);
        }
        updateVolPanAutoVib(c);
    }
}
__declspec(dllexport) double ref_get(int v,int field) {
    channel_t *c=&channels[v];
    switch(field) {
    case 0:return c->realPeriod;
    case 1:return c->finalPeriod;
    case 2:return c->fFinalVol;
    case 3:return c->fadeoutVol;
    case 4:return c->finalPan;
    case 5:return playing_inst[v];
    case 7:return c->vibratoSpeed;
    case 8:return keyons[v];
    case 9:return song.globalVolume;
    case 10:return c->autoVibPos;
    default:return c->volEnvValue>>8;
    }
}
