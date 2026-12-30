/* On the PC: Mario's animation table as the 32-bit bytes it is */
#include <stdio.h>
#include "mario_anim_data.c"
int main(void) { fwrite(&gMarioAnims, 1, sizeof gMarioAnims, stdout); return 0; }
