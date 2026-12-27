#pragma pack(push,1)
#include "game.h"
#pragma pack(pop)
_Static_assert(sizeof(Game)==3786,"shared cartridge Game layout");
_Static_assert(sizeof(Player)==36&&sizeof(Enemy)==11,"shared actors");
