#include "optimization.h"
#include <deque>
#include <map>

namespace {
struct State {
    std::set<int> instrument[64],sample[64],offset[64];
    bool merge(const State &other) {
        bool changed=false;
        for(int c=0;c<64;++c) {
            for(int v:other.instrument[c]) changed|=instrument[c].insert(v).second;
            for(int v:other.sample[c]) changed|=sample[c].insert(v).second;
            for(int v:other.offset[c]) changed|=offset[c].insert(v).second;
        }
        return changed;
    }
};
}

ForkUsage ForkAnalyzeUsage(const ITLoader::Module &mod, int channelLimit) {
    if(channelLimit<1 || channelLimit>64) ForkFatal("invalid inventory channel limit");
    ForkUsage result;
    result.samples.resize(mod.SampleCount,false);result.offsets.resize(mod.SampleCount);
    std::map<int,std::vector<ForkEvent> > events;
    for(const ForkEvent &e:ForkEvents(mod)) events[e.pattern*256+e.row].push_back(e);
    std::map<int,State> incoming;
    std::deque<int> pending;
    auto position=[&](int order,int row)->int {
        for(int tries=0;tries<=mod.Length;++tries) {
            if(order>=mod.Length || mod.Orders[order]==255) {order=0;row=0;}
            if(mod.Orders[order]==254) {++order;continue;}
            if(mod.Orders[order]>=mod.PatternCount) ForkFatal("invalid order in sample-use analysis");
            if(row>=mod.Patterns[mod.Orders[order]]->Rows) {++order;row=0;continue;}
            return order*256+row;
        }
        ForkFatal("order list has no playable pattern");return 0;
    };
    State entry;
    // The player initializes the zero-based instrument/sample selectors to 0.
    for(int c=0;c<channelLimit;++c) {entry.instrument[c].insert(1);entry.sample[c].insert(0);entry.offset[c].insert(0);}
    for(int order=0;order<mod.Length;++order) {
        if(mod.Orders[order]>=254)continue;
        int key=position(order,0);
        if(incoming[key].merge(entry)) pending.push_back(key);
    }
    while(!pending.empty()) {
        int key=pending.front();pending.pop_front();
        int order=key/256,row=key%256,pattern=mod.Orders[order];
        State state=incoming[key];
        std::set<int> successors={position(order,row+1)};
        for(const ForkEvent &e:events[pattern*256+row]) {
            int c=e.channel;
            if(c>=channelLimit) ForkFatal("usage analysis requires a validated channel layout");
            if(e.instrument>0 && e.instrument<=mod.InstrumentCount) {
                state.instrument[c].clear();state.instrument[c].insert(e.instrument);
                // An instrument-only event can select a sample using the old
                // note. Keep all keys plus the old sample as an overestimate.
                if(e.note<0 || e.note>=120)
                    for(int n=0;n<120;++n) {
                        int sample=mod.Instruments[e.instrument-1]->Notemap[n].Sample;
                        if(sample>0)state.sample[c].insert(sample-1);
                    }
            }
            if(e.note>=0 && e.note<120) {
                std::set<int> selected;
                for(int ins:state.instrument[c]) if(ins>0) {
                    int sample=mod.Instruments[ins-1]->Notemap[e.note].Sample;
                    if(sample>0) selected.insert(sample-1);
                }
                // Gxx can keep the previous sample under compatibility rules.
                if(e.command!=7) state.sample[c].clear();
                state.sample[c].insert(selected.begin(),selected.end());
                if(!(mod.ChannelPan[c]&128))
                    for(int sample:state.sample[c]) {result.samples[sample]=true;result.channel_samples[c].insert(sample);}
            }
            if(e.command==15) {
                if(e.parameter) {state.offset[c].clear();state.offset[c].insert(e.parameter);}
                for(int sample:state.sample[c]) for(int offset:state.offset[c])
                    if(offset && !(mod.ChannelPan[c]&128)) result.offsets[sample].insert(offset);
            }
            if((e.command==17 || e.instrument>0) && !(mod.ChannelPan[c]&128))
                for(int sample:state.sample[c])result.samples[sample]=true;
            // Include both jumps and fallthrough: this safely overestimates
            // combinations of Bxx/C00 on different channels and their order.
            if(e.command==2) successors.insert(position(e.parameter,0));
            if(e.command==3) successors.insert(position(order+1,e.parameter));
        }
        for(int next:successors)
            if(incoming[next].merge(state))pending.push_back(next);
    }
    return result;
}
