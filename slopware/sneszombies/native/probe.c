#pragma pack(push,1)
#include "game.h"
#pragma pack(pop)
_Static_assert(sizeof(Game)==3786,"Game layout");
_Static_assert(sizeof(int)==2,"native word int");
_Static_assert(sizeof(void*)==4,"native pointers");
unsigned probe(volatile unsigned *p,unsigned n){unsigned s=0;while(n--)s+=*p++;return s;}
