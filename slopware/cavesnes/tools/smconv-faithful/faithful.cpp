#include "faithful.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

void ForkFatal(const char *message) {
    std::fprintf(stderr, "smconv-faithful: ERROR: %s\n", message);
    std::exit(2);
}

std::vector<ForkEvent> ForkEvents(const ITLoader::Module &mod) {
    std::vector<ForkEvent> events;
    for (int pi=0; pi<mod.PatternCount; ++pi) {
        const ITLoader::Pattern &p=*mod.Patterns[pi];
        if (!p.DataLength) continue;
        const u8 *at=p.Data, *end=at+p.DataLength;
        int masks[64]={0}, note[64]={0}, ins[64]={0}, vol[64]={0}, cmd[64]={0}, param[64]={0};
        int initialized[64]={0}, row=0;
        while (at<end) {
            int ch=*at++;
            if (!ch) { ++row; continue; }
            int c=(ch-1)&63;
            if (ch&128) { if(at==end) ForkFatal("truncated pattern mask"); masks[c]=*at++; }
            int mask=masks[c];
            ForkEvent e={pi,row,c,-1,-1,-1,0,0};
            int *values[4]={&note[c],&ins[c],&vol[c],&cmd[c]};
            for(int b=0;b<4;++b) {
                if(mask&(1<<b)) {
                    if(at==end) ForkFatal("truncated pattern event");
                    *values[b]=*at++; initialized[c]|=1<<b;
                    if(b==3) { if(at==end) ForkFatal("truncated effect"); param[c]=*at++; }
                }
                if(mask&(16<<b) && !(initialized[c]&(1<<b))) ForkFatal("uninitialized IT reuse mask");
            }
            if(mask&0x11) e.note=note[c];
            if(mask&0x22) e.instrument=ins[c];
            if(mask&0x44) e.volume=vol[c];
            if(mask&0x88) { e.command=cmd[c]; e.parameter=param[c]; }
            events.push_back(e);
        }
        if(row!=p.Rows) ForkFatal("pattern row count mismatch");
    }
    return events;
}

void ForkValidate(const ITLoader::Module &mod) {
    if(!mod.InstrumentCount || !mod.SampleCount) ForkFatal("module requires at least one instrument and sample");
    if(mod.InitialTempo<80 || !mod.InitialSpeed) ForkFatal("initial tempo below 80 BPM or speed zero needs different timer scheduling");
    if(mod.Length>200 || mod.PatternCount>64 || mod.InstrumentCount>64 || mod.SampleCount>64)
        ForkFatal("module exceeds the exported order/pattern/instrument/sample table capacity");
    if(!(mod.Flags&8)) ForkFatal("Amiga-period slide mode is not implemented; linear slides required");
    if(mod.Flags&16) ForkFatal("IT old-effects mode needs a separate playback implementation");
    if(!(mod.Flags&4)) ForkFatal("sample-only IT mode requires instrument synthesis");
    if(mod.MixingVolume>128 || mod.Sep!=128)
        ForkFatal("out-of-range IT mix volume or non-default stereo separation is not implemented");
    for(int i=0;i<mod.Length;++i) if(mod.Orders[i]<254 && mod.Orders[i]>=mod.PatternCount) ForkFatal("order references an invalid pattern");
    if(mod.GlobalVolume>128) ForkFatal("initial global volume exceeds 128");
    unsigned used=0;
    std::set<unsigned> seen_events;
    for(const ForkEvent &e:ForkEvents(mod)) {
        char message[256];
        const char *why=nullptr;
        unsigned key=(e.pattern<<16)|(e.row<<8)|e.channel;
        if(!seen_events.insert(key).second) why="multiple events for one channel in a row";
        if(e.channel>7) why="more than eight logical channels; rearrange explicitly, no notes are discarded";
        else if(e.note>=0 && e.note<120 && !(mod.ChannelPan[e.channel]&128)) used|=1u<<e.channel;
        if(e.command==2 && e.parameter>=mod.Length) why="position jump outside order list";
        if(e.command==13 && e.parameter>64) why="channel-volume command outside 0..64";
        if(e.command==22 && e.parameter>128) why="global-volume command outside 0..128";
        if(e.note>119 && e.note<253) why="unknown special note value";
        if(e.instrument>mod.InstrumentCount)
            std::printf("IT compatibility: pattern %d row %d channel %d remembers missing instrument %d; pitched notes are suppressed until a valid instrument\n",e.pattern,e.row,e.channel+1,e.instrument);
        if(e.volume>=0 && !(e.volume<=104 || (e.volume>=128 && e.volume<=192)))
            why="unsupported IT volume-column command";
        if(e.command && (e.command>26 || std::strchr("ILRUYZ", 'A'+e.command-1)))
            why="effect has no validated implementation in this driver";
        if(e.command==20 && e.parameter<80) why="tempo below 80 BPM or tempo slides need different timer scheduling";
        if(e.command==3 && e.parameter) why="nonzero pattern-break row is not implemented";
        if(e.command==19) {
            int sub=e.parameter>>4;
            if(e.parameter && sub!=2 && sub!=8 && sub!=12 && sub!=13)
                why="unsupported Sxx command (legacy SNESMOD echo/cue reinterpretations are disabled)";
        }
        if(why) {
            std::snprintf(message,sizeof(message),"%s pattern %d row %d channel %d: %s [effect %c%02X]",
                          mod.Filename.c_str(),e.pattern,e.row,e.channel+1,why,
                          e.command?'A'+e.command-1:'-',e.parameter);
            ForkFatal(message);
        }
    }
    int voices=0, stock=0;
    for(int i=0;i<8;++i) if(!(used&(1u<<i))) { ++voices; if(i>=6) ++stock; }
    std::printf("Voice survey: note mask 0x%02X; permanently unused %d; stock SFX voices free %d\n",used,voices,stock);
    for(int i=0;i<mod.InstrumentCount;++i) {
        const ITLoader::Instrument &in=*mod.Instruments[i];
        if(in.NewNoteAction || in.DuplicateCheckType || in.PPS || in.RandomVolume || in.RandomPanning)
            ForkFatal("instrument NNA/duplicate actions/randomization/pitch-pan separation not implemented");
        if(in.PanningEnvelope->Enabled || in.PitchEnvelope->Enabled)
            ForkFatal("active panning/pitch/filter envelope not implemented");
        if((in.InitialFilterCutoff&128) || (in.InitialFilterResonance&128))
            ForkFatal("instrument filter not implemented");
        const ITLoader::Envelope &env=*in.VolumeEnvelope;
        if(env.Enabled && (env.Length<2 || env.Length>25)) ForkFatal("invalid volume envelope node count");
        if(env.Enabled && env.Sustain && env.SustainStart!=env.SustainEnd)
            ForkFatal("volume envelope sustain range needs loop support; a single sustain point is supported");
        for(int n=0;n<120;++n)
            if(in.Notemap[n].Note>119 || in.Notemap[n].Sample>mod.SampleCount)
                ForkFatal("invalid instrument keyboard map");
    }
    for(int i=0;i<mod.SampleCount;++i) {
        const ITLoader::Sample &s=*mod.Samples[i];
        if(!s.HasSample || !s.Data.Length) continue;
        if(s.Data.Sustain) ForkFatal("sample sustain loops not implemented");
        if(s.VibratoSpeed || s.VibratoDepth || s.VibratoRate)
            ForkFatal("sample automatic vibrato not implemented");
        if(s.Data.Length<0 || s.Data.C5Speed<=0 || (s.Data.Loop &&
           (s.Data.LoopStart<0 || s.Data.LoopEnd>s.Data.Length || s.Data.LoopStart>=s.Data.LoopEnd)))
            ForkFatal("invalid sample length, loop, or tuning");
    }
}
