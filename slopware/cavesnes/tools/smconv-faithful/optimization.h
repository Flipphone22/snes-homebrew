#ifndef CAVESNES_OPTIMIZATION_H
#define CAVESNES_OPTIMIZATION_H
#include "faithful.h"
struct ForkUsage {
    std::vector<bool> samples;
    std::vector<std::set<int> > offsets;
    std::set<int> channel_samples[64];
};
// Conservative fixed point, including loop-carried instruments and O00 memory.
// Every order is an entry point, preserving spcPlay(startPos) behavior.
// Conversion defaults to eight; inventory may explicitly inspect all 64 IT channels.
ForkUsage ForkAnalyzeUsage(const ITLoader::Module &module, int channelLimit=8);
#endif
