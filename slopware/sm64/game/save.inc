/* The four files, in the RAM that a battery keeps: part of objects.c. As in the original each is there twice, and with a sum: one that was being
   written when the power went is not lost. What he has done since he last saved is gone when he stops */
struct Save { u16 magic; u8 taken[ROM_LEVELS], stars[16], coins[16], keys, caps, given, drained, spare[3]; u16 lidless, count, sum; };
#define SAVE_MAGIC 0x4D36
#define SAVES 4
#ifndef ON_PC
#define SAVED ((struct Save *) 0x41BC00)
#else
static struct Save sSaved[2 * SAVES];
#define SAVED sSaved
#endif
typedef char save_fits[sizeof(struct Save) <= 128 && !(sizeof(struct Save) & 1) ? 1 : -1];     /* 8 of them end before 41BF80, where snes/main.s writes what the pad was */
u8 gFile, gSaves;                   /* which; 0: nothing is saved nor asked: the tests */
static u16 save_sum(const struct Save *s) { const u16 *w = (const u16 *) s; u16 a = 0x1234, i; for (i = 0; i < sizeof(struct Save) / 2 - 1; i++) a = (a << 1 | a >> 15) + w[i]; return a; }
static __attribute__((noinline)) const struct Save *saved(u8 file) { /* its good one, or 0 */
    const struct Save *s = SAVED + 2 * file;
    u8 i;
    for (i = 0; i < 2; i++, s++) if (s->magic == SAVE_MAGIC && s->sum == save_sum(s)) return s;
    return 0;
}
static void save_copies(u8 file, const struct Save *from) {
    u8 k; u16 i;
    for (k = 0; k < 2; k++) for (i = 0; i < sizeof(struct Save) / 2; i++) ((u16 *) (SAVED + 2 * file + k))[i] = from ? ((const u16 *) from)[i] : 0;
}
static struct Save sNow_ FAR;
#define NOW sNow_
void save_store(void) {
    struct Save *s = &NOW;
    u8 i;
    s->magic = SAVE_MAGIC;
    for (i = 0; i < ROM_LEVELS; i++) s->taken[i] = sTaken[i];
    for (i = 0; i < 16; i++) { s->stars[i] = sStars[i]; s->coins[i] = sBest[i]; }
    s->keys = sKeys; s->caps = sCaps; s->given = sGiven; s->drained = sDrained; s->lidless = sLidless; s->count = gStarCount; s->spare[0] = sAway[0] & 4 ? hat_goes(0) : sAway[0]; s->spare[1] = s->spare[2] = 0;
    s->sum = save_sum(s);
    save_copies(gFile, s);
}
int save_load(void) { /* gFile: 1 it is there; 0 a new one: nothing is his */
    const struct Save *s = saved(gFile);
    u8 i;
    for (i = 0; i < ROM_LEVELS; i++) sTaken[i] = s ? s->taken[i] : 0;
    for (i = 0; i < 16; i++) { sStars[i] = s ? s->stars[i] : 0; sBest[i] = s ? s->coins[i] : 0; }
    sKeys = s ? s->keys : 0; sCaps = s ? s->caps : 0; sGiven = s ? s->given : 0; sDrained = s ? s->drained : 0; sLidless = s ? s->lidless : 0; gStarCount = s ? s->count : 0;
    sPillars = sDrained ? 3 : 0; sAway[0] = s ? s->spare[0] : 0;
    return s != 0;
}
int save_stars(u8 file) { const struct Save *s = saved(file); return s ? s->count : -1; }
void save_copy(u8 from, u8 to) { const struct Save *s = saved(from); if (s) save_copies(to, s); }
void save_erase(u8 file) { save_copies(file, 0); }
u8 save_course(u8 file, u8 c, u8 *coins) { const struct Save *s = saved(file); *coins = s ? s->coins[c] : 0; return s ? s->stars[c] : 0; }
u8 objects_best(u8 c) { return sBest[c]; }
u8 objects_stars_of(u8 c) { return sStars[c]; }

/* after a star that does not take him out of the course: the original's question; and what is said when he has so many */
extern s16 gSaveOptSelectIndex;
static u8 sAsking;
void objects_after_star(void) {
    struct MarioState *m = gMarioState;
    if ((m->action == ACT_STAR_DANCE_NO_EXIT || m->action == ACT_STAR_DANCE_WATER) && m->actionArg & 1 && m->actionState == 1 && gSaves) {
        if (!sAsking) { gDialogResponse = 0; sAsking = 1; sTalk.done = 0; objects_say(sLast100 ? 13 : 14); }
        else if (sTalk.done) { gDialogResponse = sTalk.done; if (sTalk.done == 1) save_store(); sTalk.done = 0; }
    } else if (sAsking) { sAsking = 0; sLast100 = 0; gDialogResponse = 1; }
    if (m->action == ACT_READING_AUTOMATIC_DIALOG && m->actionState == 9 && m->actionArg >= 141 && m->actionArg <= 146) objects_say((u8) m->actionArg);
}
void save_new(void) { u8 i; for (i = 0; i < ROM_LEVELS; i++) sTaken[i] = 0; for (i = 0; i < 16; i++) sStars[i] = sBest[i] = 0; sPale.n = 0; gShown.how = 0; gShown.was = gShown.wedges = 8; gShown.wait = 0; }
