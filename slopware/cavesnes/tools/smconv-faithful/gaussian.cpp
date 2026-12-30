#include "gaussian.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace IT2SPC {
GaussianReport CompensateGaussian(s16 *pcm, int frames, int loop, int loopFrames) {
    if (frames < 0 || loopFrames < 0 || (loopFrames &&
        (loop < 0 || loop + loopFrames != frames))) {
        std::fprintf(stderr, "invalid Gaussian compensation loop\n"); std::exit(2);
    }
    // Symmetric 15-tap Tepples/BRRtools treble response. Normalize its DC
    // gain: importing BRRtools' blanket 0.6 attenuation would unbalance
    // native melody against the already compensated percussion buses.
    // See Optiroc/BRRtools src/brr_encoder.c (-g); equivalent to -g -a1/0.6.
    // Use wide intermediates: boosted transients must never wrap a short.
    constexpr double c[] = {.912962,-.16199,-.0153283,.0426783,
                            -.0372004,.023436,-.0105816,.00250474};
    double dc=c[0]; for(int k=1;k<8;++k) dc+=2*c[k];
    std::vector<double> out(frames);
    auto at = [&](int n, bool steady) -> double {
        if (loopFrames && steady) {
            n = loop + ((n-loop)%loopFrames + loopFrames)%loopFrames;
        } else if (loopFrames && n >= frames) {
            n = loop + (n-loop)%loopFrames;
        } else n = std::max(0, std::min(frames-1,n));
        return pcm[n];
    };
    double peak=0;
    for (int i=0;i<frames;++i) {
        double value=pcm[i]*c[0];
        // The loop entry is heard repeatedly; use periodic history there.
        for (int k=1;k<8;++k)
            value += c[k]*(at(i-k,loopFrames && i>=loop)+at(i+k,loopFrames && i>=loop));
        out[i]=value/dc; peak=std::max(peak,std::abs(out[i]));
    }
    double headroom=peak>32767 ? 32767/peak : 1;
    for (int i=0;i<frames;++i) pcm[i]=std::lround(out[i]*headroom);
    std::fprintf(stderr,"gaussian: policy=brrtools-treble-unity-v1 frames=%d peak=%.6f headroom=%.9f loop=%d loop_frames=%d\n",
                 frames,peak,headroom,loop,loopFrames);
    return {peak,headroom,frames};
}
}
