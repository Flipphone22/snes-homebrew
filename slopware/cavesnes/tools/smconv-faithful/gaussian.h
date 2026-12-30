#pragma once
#include "it2spc.h"

namespace IT2SPC {
// Every encoder entry must name the compensation already applied to its PCM.
// There is deliberately no uncompensated/default mode.
enum class GaussianDomain { TrebleFIR, FixedPitchInverse };
struct GaussianReport { double peak, headroom; int frames; };
GaussianReport CompensateGaussian(s16 *pcm, int frames, int loop, int loopFrames);
int GenerateBRR(const s16*, u8*, int, int, int, int, int, double, GaussianDomain);
}
