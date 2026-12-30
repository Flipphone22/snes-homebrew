#ifndef CAVESNES_FAITHFUL_H
#define CAVESNES_FAITHFUL_H
#include "itloader.h"
#include <set>
#include <vector>

struct ForkEvent {
    int pattern, row, channel, note, instrument, volume, command, parameter;
};
std::vector<ForkEvent> ForkEvents(const ITLoader::Module &module);
void ForkValidate(const ITLoader::Module &module);
void ForkFatal(const char *message);
#endif
