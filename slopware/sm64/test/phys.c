// The physics on the SA-1: sm64-gba's harness reads one of its scripts at $F20000 (test/phys.sh puts
// it there); the log goes to the test runner, and the cycles that each frame took to its trace
extern unsigned short scan_mario;
#include <PR/ultratypes.h>
#include "sm64.h"
#include "types.h"
#include "game/game_init.h"
#include "game/mario.h"
#include "game/level_update.h"
#include "platform.h"
static const char *at = (const char *) 0xF20000;
int plat_read_line(char *buf, int max) {
    int n = 0;
    if ((unsigned char) *at == 0xFF) return -1;
    for (; (unsigned char) *at != 0xFF && *at != '\n'; at++) if (*at != '\r' && n < max - 1) buf[n++] = *at;
    if (*at == '\n') at++;
    buf[n] = 0;
    return n;
}
void plat_write(const char *s, int n) { while (n--) DEBUG_PORT(0) = *s++; }
int gLevel;                                     // the game's, which its parts ask for
u32 save_file_get_flags(void) { return 0; }
void mario_blow_off_cap(struct MarioState *m, f32 speed) {}
void plat_write_err(const char *s, int n) {}
void plat_init(void) {
}
static void word(unsigned int t) { for (int i = 0; i < 4; i++, t >>= 8) DEBUG_PORT(1) = (unsigned char) t; }
// times.txt: V where a frame begins, T where it ends
void plat_frame_begin(void) { scan_mario = 1; DEBUG_PORT(3) = 0; } // sa1/scan.S's short lists, as in the game
void plat_frame_end(void) {
    DEBUG_PORT(2) = 0;
#ifdef SHOW
    struct Controller *c = gPlayer1Controller;
    word(c->rawStickX); word(c->rawStickY); word(*(int *) &c->stickX); word(*(int *) &c->stickY); word(*(int *) &c->stickMag); word(c->buttonDown); word(*(int *) &gMarioState->intendedMag); word(gMarioState->intendedYaw); word(gMarioState->input);
#endif
}
void plat_finish(void) {
    const char *s = "FATAL done\n"; // ends the run
    while (*s) DEBUG_PORT(0) = *s++;

}
